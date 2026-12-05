#include "QrDecodeNode.h"

#include "features/GeometryLocatorNode.h"
#include "media/MediaNodes.h"
#include "recognition/OcrNode.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <utility>

using QtNodes::NodeProcessingStatus;

namespace {

QVector<QPointF> readCorners(const QJsonArray &points)
{
    QVector<QPointF> corners;
    for (const QJsonValue &point : points) {
        const QJsonArray xy = point.toArray();
        corners.append(QPointF(xy.at(0).toDouble(), xy.at(1).toDouble()));
    }
    return corners;
}

QImage readCodeImage(const QJsonValue &value)
{
    return QImage::fromData(QByteArray::fromBase64(value.toString().toLatin1()), "PNG");
}

} // namespace

QrCodeImagesData::QrCodeImagesData(QVector<QImage> images) : images_(std::move(images)) {}

QtNodes::NodeDataType QrCodeImagesData::type() const
{
    return {QStringLiteral("qr_code_images"), QStringLiteral("二维码图像组")};
}

const QVector<QImage> &QrCodeImagesData::images() const { return images_; }

QrDecodeNode::QrDecodeNode() : QrDecodeNode(false) {}

QrDecodeMultiNode::QrDecodeMultiNode() : QrDecodeNode(true) {}

QrDecodeNode::QrDecodeNode(bool multi) : multi_(multi)
{
    widget_ = new QWidget();
    status_ = new QLabel(widget_);
    status_->setMaximumWidth(240);
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    setStatus(QStringLiteral("等待图像"), NodeProcessingStatus::Empty);
    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(status_);
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &QrDecodeNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setStatus(QStringLiteral("无法启动配置的 Python 解释器"), NodeProcessingStatus::Failed);
        }
    });
}

QrDecodeNode::~QrDecodeNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete widget_;
}

QString QrDecodeNode::Name() { return QStringLiteral("QrDecode"); }
QString QrDecodeNode::name() const { return Name(); }
QString QrDecodeMultiNode::Name() { return QStringLiteral("QrDecodeMulti"); }
QString QrDecodeMultiNode::name() const { return Name(); }

QString QrDecodeNode::caption() const
{
    return multi_ ? QStringLiteral("多码二维码识别") : QStringLiteral("单码二维码识别");
}

QString QrDecodeNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return QStringLiteral("image");
    }
    switch (port) {
    case 0: return multi_ ? QStringLiteral("texts") : QStringLiteral("text");
    case 1: return multi_ ? QStringLiteral("boxes") : QStringLiteral("points");
    case 2: return multi_ ? QStringLiteral("straights") : QStringLiteral("straight");
    default: return {};
    }
}

bool QrDecodeNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int QrDecodeNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1U;
    }
    return type == QtNodes::PortType::Out ? 3U : 0U;
}

QtNodes::NodeDataType QrDecodeNode::dataType(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out && port == 0) {
        return OcrTextsData().type();
    }
    if (type == QtNodes::PortType::Out && port == 1) {
        return multi_ ? OcrBoxesData().type() : LocatorCornersData().type();
    }
    if (type == QtNodes::PortType::Out && port == 2 && multi_) {
        return QrCodeImagesData().type();
    }
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> QrDecodeNode::outData(QtNodes::PortIndex port)
{
    return port < outputs_.size() ? outputs_[port] : nullptr;
}

void QrDecodeNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    pendingRequest_.clear();
    superseded_ = process_.state() != QProcess::NotRunning;
    if (outputs_[0]) {
        outputs_.fill(nullptr);
        for (QtNodes::PortIndex index = 0; index < outputs_.size(); ++index) {
            Q_EMIT dataUpdated(index);
        }
    }

    const auto image = std::dynamic_pointer_cast<ImageData>(data);
    if (!image || image->image().isNull()) {
        setStatus(QStringLiteral("等待图像"), NodeProcessingStatus::Empty);
        return;
    }
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image->image().save(&buffer, "PNG")) {
        setStatus(QStringLiteral("无法编码输入图像"), NodeProcessingStatus::Failed);
        return;
    }
    const QJsonObject request{{QStringLiteral("image"), QString::fromLatin1(png.toBase64())},
                              {QStringLiteral("multi"), multi_}};
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    setStatus(QStringLiteral("正在识别二维码"), NodeProcessingStatus::Processing);
    if (!superseded_) {
        startProcess();
    }
}

QWidget *QrDecodeNode::embeddedWidget() { return widget_; }

void QrDecodeNode::setStatus(const QString &message, NodeProcessingStatus status)
{
    status_->setText(message);
    setNodeProcessingStatus(status);
    using State = QtNodes::NodeValidationState::State;
    setValidationState({status == NodeProcessingStatus::Failed ? State::Error : State::Valid,
                        message});
    Q_EMIT requestNodeUpdate();
}

void QrDecodeNode::startProcess()
{
    superseded_ = false;
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/recognition/qr_decode/qr_decode.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到二维码识别脚本"), NodeProcessingStatus::Failed);
        return;
    }
    runningRequest_ = std::exchange(pendingRequest_, QByteArray());
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void QrDecodeNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray bytes = process_.readAllStandardOutput();
    const QByteArray error = process_.readAllStandardError().trimmed();
    if (superseded_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        setStatus(QStringLiteral("二维码识别失败：%1").arg(QString::fromUtf8(error)),
                  NodeProcessingStatus::Failed);
        return;
    }
    const QJsonObject result = QJsonDocument::fromJson(bytes).object();
    if (multi_) {
        if (!publishMultiResult(result)) {
            setStatus(QStringLiteral("Python 返回了无效的多码结果"), NodeProcessingStatus::Failed);
            return;
        }
        for (QtNodes::PortIndex index = 0; index < outputs_.size(); ++index) {
            Q_EMIT dataUpdated(index);
        }
        return;
    }
    const QJsonValue textValue = result.value(QStringLiteral("text"));
    if (!textValue.isString()) {
        setStatus(QStringLiteral("Python 返回了无效的二维码结果"), NodeProcessingStatus::Failed);
        return;
    }
    const QString text = textValue.toString();
    outputs_[0] = std::make_shared<OcrTextsData>(QStringList{text});

    const auto corners = readCorners(result.value(QStringLiteral("corners")).toArray());
    if (!corners.isEmpty()) {
        outputs_[1] = std::make_shared<LocatorCornersData>(corners);
    }
    const QImage code = readCodeImage(result.value(QStringLiteral("straight")));
    if (!code.isNull()) {
        outputs_[2] = std::make_shared<ImageData>(code);
    }
    if (!text.isEmpty()) {
        setStatus(text.left(120), NodeProcessingStatus::Updated);
    } else if (corners.isEmpty()) {
        setStatus(QStringLiteral("未检测到二维码"), NodeProcessingStatus::Updated);
    } else {
        setStatus(QStringLiteral("检测到二维码，但未能解码"), NodeProcessingStatus::Partial);
    }
    for (QtNodes::PortIndex index = 0; index < outputs_.size(); ++index) {
        Q_EMIT dataUpdated(index);
    }
}

bool QrDecodeNode::publishMultiResult(const QJsonObject &result)
{
    const QJsonValue textValues = result.value(QStringLiteral("texts"));
    const QJsonValue boxValues = result.value(QStringLiteral("boxes"));
    const QJsonValue imageValues = result.value(QStringLiteral("straights"));
    if (!textValues.isArray() || !boxValues.isArray() || !imageValues.isArray()) {
        return false;
    }

    QStringList texts;
    qsizetype decodedCount = 0;
    for (const QJsonValue &value : textValues.toArray()) {
        const QString text = value.toString();
        texts.append(text);
        if (!text.isEmpty()) {
            ++decodedCount;
        }
    }
    QVector<QVector<QPointF>> boxes;
    for (const QJsonValue &value : boxValues.toArray()) {
        boxes.append(readCorners(value.toArray()));
    }
    QVector<QImage> images;
    for (const QJsonValue &value : imageValues.toArray()) {
        images.append(readCodeImage(value));
    }
    const qsizetype detectedCount = boxes.size();
    outputs_[0] = std::make_shared<OcrTextsData>(std::move(texts));
    outputs_[1] = std::make_shared<OcrBoxesData>(std::move(boxes));
    outputs_[2] = std::make_shared<QrCodeImagesData>(std::move(images));
    if (detectedCount == 0) {
        setStatus(QStringLiteral("未检测到二维码"), NodeProcessingStatus::Updated);
    } else {
        setStatus(QStringLiteral("已解码 %1 / %2").arg(decodedCount).arg(detectedCount),
                  decodedCount < detectedCount ? NodeProcessingStatus::Partial
                                               : NodeProcessingStatus::Updated);
    }
    return true;
}
