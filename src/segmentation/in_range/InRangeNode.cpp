#include "InRangeNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

InRangeNode::InRangeNode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(QStringLiteral("等待图像"), widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_ = new QLabel(QStringLiteral("连接 src 图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    bounds_[0] = new QLineEdit(QStringLiteral("0, 80, 60"), propertyWidget_);
    bounds_[1] = new QLineEdit(QStringLiteral("15, 255, 255"), propertyWidget_);
    bounds_[0]->setToolTip(QStringLiteral("各通道下界，使用逗号分隔；灰度图填写一个数值。"));
    bounds_[1]->setToolTip(QStringLiteral("各通道上界，使用逗号分隔；灰度图填写一个数值。"));
    parameters->addRow(QStringLiteral("lowerb（包含的下界）"), bounds_[0]);
    parameters->addRow(QStringLiteral("upperb（包含的上界）"), bounds_[1]);
    propertyWidget_->hide();

    for (QLineEdit *bound : bounds_) {
        QObject::connect(bound, &QLineEdit::editingFinished, this, [this] {
            requestProcessing();
        });
    }
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &InRangeNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

InRangeNode::~InRangeNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString InRangeNode::Name() { return QStringLiteral("InRange"); }
QString InRangeNode::name() const { return Name(); }
QString InRangeNode::caption() const { return QStringLiteral("范围掩膜"); }

QString InRangeNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out) {
        return port == 0 ? QStringLiteral("dst") : QString();
    }
    static const std::array<QString, 2> captions = {
        QStringLiteral("src"),
        QStringLiteral("dst"),
    };
    return port < captions.size() ? captions[port] : QString();
}

bool InRangeNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int InRangeNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType InRangeNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> InRangeNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (sourceIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void InRangeNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port >= inputImages_.size()) {
        return;
    }
    const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    inputImages_[port] = videoFrame ? videoFrame->image()
                                    : imageData ? imageData->image() : QImage();
    if (port == 0) {
        sourceIsVideoFrame_ = videoFrame != nullptr;
    }
    requestProcessing();
}

QWidget *InRangeNode::embeddedWidget() { return widget_; }
QWidget *InRangeNode::propertyWidget() { return propertyWidget_; }

void InRangeNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void InRangeNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputImage_.isNull()) {
        outputImage_ = {};
        preview_->clear();
        Q_EMIT dataInvalidated(0);
    }
    if (inputImages_[0].isNull()) {
        preview_->setText(QStringLiteral("等待 src 图像"));
        status_->setText(QStringLiteral("连接 src 图像"));
        return;
    }

    QJsonArray lowerBound;
    QJsonArray upperBound;
    for (QLineEdit *bound : bounds_) {
        const QStringList values = bound->text().split(',', Qt::SkipEmptyParts);
        QJsonArray *array = bound == bounds_[0] ? &lowerBound : &upperBound;
        for (const QString &value : values) {
            bool valid = false;
            const double number = value.trimmed().toDouble(&valid);
            if (!valid) {
                status_->setText(QStringLiteral("范围值需填写数字，并用逗号分隔"));
                return;
            }
            array->append(number);
        }
        if (array->isEmpty()) {
            status_->setText(QStringLiteral("上下界至少各填写一个数字"));
            return;
        }
    }

    QJsonObject request{
        {QStringLiteral("lowerb"), lowerBound},
        {QStringLiteral("upperb"), upperBound},
    };
    const std::array<QString, 2> keys = {
        QStringLiteral("src"),
        QStringLiteral("destination_image"),
    };
    for (size_t index = 0; index < inputImages_.size(); ++index) {
        if (inputImages_[index].isNull()) {
            continue;
        }
        QByteArray imageBytes;
        QBuffer buffer(&imageBytes);
        if (!buffer.open(QIODevice::WriteOnly) || !inputImages_[index].save(&buffer, "PNG")) {
            status_->setText(QStringLiteral("无法编码输入图像"));
            return;
        }
        request.insert(keys[index], QString::fromLatin1(imageBytes.toBase64()));
    }

    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(QStringLiteral("正在生成范围掩膜"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void InRangeNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/segmentation/in_range/in_range.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到范围掩膜处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void InRangeNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_.readAllStandardOutput();
    const QByteArray error = process_.readAllStandardError().trimmed();
    if (requestSuperseded_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        status_->setText(QStringLiteral("范围掩膜失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的掩膜图像"));
        return;
    }

    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2，单通道 %3 掩膜")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height())
                         .arg(result.value(QStringLiteral("dtype")).toString()));
    Q_EMIT dataUpdated(0);
}
