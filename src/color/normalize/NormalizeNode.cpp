#include "NormalizeNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

#include <limits>

NormalizeNode::NormalizeNode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(QStringLiteral("等待图像"), widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#172027; color:#d9e0e4; }"));
    status_ = new QLabel(QStringLiteral("等待图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    alpha_ = new QDoubleSpinBox(propertyWidget_);
    beta_ = new QDoubleSpinBox(propertyWidget_);
    alpha_->setRange(std::numeric_limits<double>::lowest(),
                     std::numeric_limits<double>::max());
    beta_->setRange(std::numeric_limits<double>::lowest(),
                    std::numeric_limits<double>::max());
    alpha_->setDecimals(6);
    beta_->setDecimals(6);
    alpha_->setSingleStep(1.0);
    beta_->setSingleStep(1.0);
    alpha_->setValue(0.0);
    beta_->setValue(255.0);
    parameters->addRow(QStringLiteral("alpha（输出最小值）"), alpha_);
    parameters->addRow(QStringLiteral("beta（输出最大值）"), beta_);
    propertyWidget_->hide();

    QObject::connect(alpha_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(beta_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(&process_, &QProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &QProcess::finished, this, &NormalizeNode::processFinished);
    QObject::connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

NormalizeNode::~NormalizeNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString NormalizeNode::Name() { return QStringLiteral("Normalize"); }
QString NormalizeNode::name() const { return Name(); }
QString NormalizeNode::caption() const { return QStringLiteral("范围归一化"); }

QString NormalizeNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port != 0) {
        return {};
    }
    return type == QtNodes::PortType::In ? QStringLiteral("src") : QStringLiteral("dst");
}

bool NormalizeNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int NormalizeNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType NormalizeNode::dataType(QtNodes::PortType, QtNodes::PortIndex port) const
{
    return port == 0 ? ImageData().type() : QtNodes::NodeDataType{};
}

std::shared_ptr<QtNodes::NodeData> NormalizeNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (sourceIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void NormalizeNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                              QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    inputImage_ = videoFrame ? videoFrame->image()
                             : imageData ? imageData->image() : QImage();
    sourceIsVideoFrame_ = videoFrame != nullptr;
    requestProcessing();
}

QWidget *NormalizeNode::embeddedWidget() { return widget_; }
QWidget *NormalizeNode::propertyWidget() { return propertyWidget_; }

void NormalizeNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void NormalizeNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputImage_.isNull()) {
        outputImage_ = {};
        preview_->clear();
        Q_EMIT dataInvalidated(0);
    }
    if (inputImage_.isNull()) {
        preview_->setText(QStringLiteral("等待图像"));
        status_->setText(QStringLiteral("等待图像"));
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }
    QJsonObject request{
        {QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64())},
        {QStringLiteral("alpha"), alpha_->value()},
        {QStringLiteral("beta"), beta_->value()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(QStringLiteral("正在按范围拉伸图像"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void NormalizeNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/color/normalize/normalize.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到范围归一化处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void NormalizeNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("范围归一化失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的归一化图像"));
        return;
    }
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height()));
    Q_EMIT dataUpdated(0);
}
