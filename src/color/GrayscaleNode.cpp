#include "color/GrayscaleNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSize>
#include <QVBoxLayout>

GrayscaleNode::GrayscaleNode()
{
    widget_ = new QWidget();
    preview_ = new QLabel(QStringLiteral("等待图像"));
    status_ = new QLabel(QStringLiteral("等待图像"));
    process_ = new PythonWorkerProcess(this);

    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumSize(240, 160);
    preview_->setStyleSheet(QStringLiteral(
        "QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_->setWordWrap(true);
    status_->setMinimumWidth(240);


    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(preview_);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    mode_ = new QComboBox(propertyWidget_);
    mode_->addItem(QStringLiteral("灰度图"), QStringLiteral("grayscale"));
    mode_->addItem(QStringLiteral("黑白二值图"), QStringLiteral("binary"));
    threshold_ = new QSpinBox(propertyWidget_);
    threshold_->setRange(0, 255);
    threshold_->setValue(127);
    threshold_->setEnabled(false);
    parameters->addRow(QStringLiteral("输出模式"), mode_);
    threshold_->setToolTip(QStringLiteral(
        "像素值高于阈值时输出白色，否则输出黑色；范围随输入位深变化。"));
    parameters->addRow(QStringLiteral("阈值"), threshold_);
    propertyWidget_->hide();

    QObject::connect(mode_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     [this] {
                         threshold_->setEnabled(
                             mode_->currentData().toString() == QStringLiteral("binary"));
                         requestGrayscale();
                     });
    QObject::connect(threshold_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     widget_,
                     [this] { requestGrayscale(); });
    QObject::connect(process_,
                     &PythonWorkerProcess::started,
                     this,
                     [this] {
                         process_->write(runningRequest_);
                         process_->closeWriteChannel();
                     });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &GrayscaleNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &GrayscaleNode::processError);
}

GrayscaleNode::~GrayscaleNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString GrayscaleNode::Name()
{
    return QStringLiteral("Grayscale");
}

QString GrayscaleNode::caption() const
{
    return QStringLiteral("转灰度");
}

QString GrayscaleNode::name() const
{
    return Name();
}

QString GrayscaleNode::portCaption(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const
{
    if (portIndex != 0) {
        return {};
    }
    return portType == QtNodes::PortType::In ? QStringLiteral("image")
                                              : QStringLiteral("gray");
}

bool GrayscaleNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int GrayscaleNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::In || portType == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType GrayscaleNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> GrayscaleNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (inputIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void GrayscaleNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                              QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }

    const auto videoFrameData = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    inputIsVideoFrame_ = videoFrameData != nullptr;
    inputImage_ = videoFrameData ? videoFrameData->image()
                                 : imageData ? imageData->image() : QImage();
    const int thresholdMaximum =
        inputImage_.format() == QImage::Format_Grayscale16 || inputImage_.depth() > 32
            ? 65535
            : 255;
    {
        const QSignalBlocker blockThresholdChanges(threshold_);
        threshold_->setMaximum(thresholdMaximum);
    }
    requestGrayscale();
}

QWidget *GrayscaleNode::embeddedWidget()
{
    return widget_;
}

QWidget *GrayscaleNode::propertyWidget()
{
    return propertyWidget_;
}

void GrayscaleNode::restorePropertyWidget()
{
    if (!propertyWidget_) {
        return;
    }
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

void GrayscaleNode::requestGrayscale()
{
    invalidateOutput();
    outputImage_ = {};

    if (inputImage_.isNull()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        preview_->setPixmap({});
        preview_->setText(QStringLiteral("等待图像"));
        setStatus(QStringLiteral("等待图像"));
        return;
    }

    QByteArray imageBytes;
    QBuffer imageBuffer(&imageBytes);
    if (!imageBuffer.open(QIODevice::WriteOnly) || !inputImage_.save(&imageBuffer, "PNG")) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("mode"), mode_->currentData().toString());
    request.insert(QStringLiteral("threshold"), threshold_->value());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(mode_->currentData().toString() == QStringLiteral("binary")
                  ? QStringLiteral("正在二值化…")
                  : QStringLiteral("正在转灰度…"));
}

void GrayscaleNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }

    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/color/grayscale.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到 Python 灰度处理脚本：%1").arg(scriptPath));
        invalidateOutput();
        return;
    }

    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    process_->setProcessEnvironment(pythonProcessEnvironment());
    process_->start(pythonWorkerExecutable(),
                    {QStringLiteral("-B"), scriptPath});
}

void GrayscaleNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_->readAllStandardOutput();
    const QByteArray error = process_->readAllStandardError().trimmed();

    if (pendingRun_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }

    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        setStatus(QStringLiteral("Python 灰度处理失败：%1")
                      .arg(QString::fromUtf8(error)));
        invalidateOutput();
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(output, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setStatus(QStringLiteral("Python 返回了无效结果"));
        invalidateOutput();
        return;
    }

    const QJsonObject result = document.object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    const QImage resultImage = QImage::fromData(imageBytes, "PNG");
    const QJsonArray shape = result.value(QStringLiteral("shape")).toArray();
    const int channels = result.value(QStringLiteral("channels")).toInt();
    const QString dtype = result.value(QStringLiteral("dtype")).toString();
    const bool isGray8 = dtype == QStringLiteral("uint8")
                         && resultImage.format() == QImage::Format_Grayscale8;
    const bool isGray16 = dtype == QStringLiteral("uint16")
                          && resultImage.format() == QImage::Format_Grayscale16;
    if (resultImage.isNull() || shape.size() != 2 || channels != 1 || (!isGray8 && !isGray16)) {
        setStatus(QStringLiteral("Python 返回了无效的灰度图"));
        invalidateOutput();
        return;
    }

    outputImage_ = resultImage;
    preview_->setText({});
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    setStatus(QStringLiteral("输出：%1 × %2，单通道 %3")
                  .arg(outputImage_.width())
                  .arg(outputImage_.height())
                  .arg(result.value(QStringLiteral("dtype")).toString()));
    Q_EMIT dataUpdated(0);
}

void GrayscaleNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动配置的 Python 解释器"));
        invalidateOutput();
    }
}

void GrayscaleNode::invalidateOutput()
{
    Q_EMIT dataInvalidated(0);
}

void GrayscaleNode::setStatus(const QString &text)
{
    status_->setText(text);
}
