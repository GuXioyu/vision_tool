#include "transforms/ImageResizeNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

ImageResizeNode::ImageResizeNode()
{
    widget_ = new QWidget();
    preview_ = new QLabel(QStringLiteral("等待图像"));
    status_ = new QLabel(QStringLiteral("等待图像"));
    process_ = new PythonWorkerProcess(this);

    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_->setWordWrap(true);

    auto *nodeLayout = new QVBoxLayout(widget_);
    nodeLayout->addWidget(preview_);
    nodeLayout->addWidget(status_);
    nodeLayout->setContentsMargins(8, 8, 8, 8);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    sizeMode_ = new QComboBox(propertyWidget_);
    sizeMode_->addItem(QStringLiteral("指定目标尺寸 dsize"), QStringLiteral("size"));
    sizeMode_->addItem(QStringLiteral("按比例 fx / fy"), QStringLiteral("scale"));
    width_ = new QSpinBox(propertyWidget_);
    width_->setRange(1, 32768);
    width_->setValue(640);
    height_ = new QSpinBox(propertyWidget_);
    height_->setRange(1, 32768);
    height_->setValue(480);
    horizontalScale_ = new QDoubleSpinBox(propertyWidget_);
    horizontalScale_->setRange(0.001, 100.0);
    horizontalScale_->setDecimals(3);
    horizontalScale_->setSingleStep(0.1);
    horizontalScale_->setValue(0.5);
    verticalScale_ = new QDoubleSpinBox(propertyWidget_);
    verticalScale_->setRange(0.001, 100.0);
    verticalScale_->setDecimals(3);
    verticalScale_->setSingleStep(0.1);
    verticalScale_->setValue(0.5);
    interpolation_ = new QComboBox(propertyWidget_);
    interpolation_->addItem(QStringLiteral("最近邻 INTER_NEAREST"), 0);
    interpolation_->addItem(QStringLiteral("线性 INTER_LINEAR"), 1);
    interpolation_->addItem(QStringLiteral("三次立方 INTER_CUBIC"), 2);
    interpolation_->addItem(QStringLiteral("区域 INTER_AREA"), 3);
    interpolation_->addItem(QStringLiteral("Lanczos4 INTER_LANCZOS4"), 4);
    interpolation_->addItem(QStringLiteral("精确线性 INTER_LINEAR_EXACT"), 5);
    interpolation_->addItem(QStringLiteral("精确最近邻 INTER_NEAREST_EXACT"), 6);
    interpolation_->setCurrentIndex(1);
    interpolation_->setToolTip(QStringLiteral(
        "缩小时通常选区域插值；放大时通常选线性或三次立方。"));
    parameters->addRow(QStringLiteral("尺寸模式"), sizeMode_);
    parameters->addRow(QStringLiteral("目标宽度 dsize.width"), width_);
    parameters->addRow(QStringLiteral("目标高度 dsize.height"), height_);
    parameters->addRow(QStringLiteral("横向比例 fx"), horizontalScale_);
    parameters->addRow(QStringLiteral("纵向比例 fy"), verticalScale_);
    parameters->addRow(QStringLiteral("插值方式 interpolation"), interpolation_);
    propertyWidget_->hide();

    const auto rerun = [this] { requestProcessing(); };
    QObject::connect(sizeMode_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     [this] {
                         const bool useTargetSize =
                             sizeMode_->currentData().toString() == QStringLiteral("size");
                         width_->setEnabled(useTargetSize);
                         height_->setEnabled(useTargetSize);
                         horizontalScale_->setEnabled(!useTargetSize);
                         verticalScale_->setEnabled(!useTargetSize);
                         requestProcessing();
                     });
    QObject::connect(width_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(height_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(horizontalScale_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     widget_,
                     rerun);
    QObject::connect(verticalScale_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     widget_,
                     rerun);
    QObject::connect(interpolation_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     rerun);
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &ImageResizeNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &ImageResizeNode::processError);
}

ImageResizeNode::~ImageResizeNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString ImageResizeNode::Name()
{
    return QStringLiteral("ImageResize");
}

QString ImageResizeNode::caption() const
{
    return QStringLiteral("图像缩放");
}

QString ImageResizeNode::name() const
{
    return Name();
}

QString ImageResizeNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return QStringLiteral("src");
        }
        if (port == 1) {
            return QStringLiteral("dst");
        }
        return {};
    }
    return port == 0 ? QStringLiteral("resized") : QString();
}

bool ImageResizeNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int ImageResizeNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType ImageResizeNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> ImageResizeNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (inputIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void ImageResizeNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                QtNodes::PortIndex port)
{
    if (port > 1) {
        return;
    }

    const auto video = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto image = std::dynamic_pointer_cast<ImageData>(data);
    const QImage connectedImage = video ? video->image() : image ? image->image() : QImage();
    if (port == 0) {
        inputIsVideoFrame_ = video != nullptr;
        inputImage_ = connectedImage;
    } else {
        destinationImage_ = connectedImage;
    }
    requestProcessing();
}

QWidget *ImageResizeNode::embeddedWidget()
{
    return widget_;
}

QWidget *ImageResizeNode::propertyWidget()
{
    return propertyWidget_;
}

void ImageResizeNode::restorePropertyWidget()
{
    if (!propertyWidget_) {
        return;
    }
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

void ImageResizeNode::requestProcessing()
{
    invalidateOutput();
    outputImage_ = {};
    if (inputImage_.isNull()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        preview_->clear();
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
    request.insert(QStringLiteral("operation"), QStringLiteral("resize_image"));
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("destination_image"), QString());
    if (!destinationImage_.isNull()) {
        QByteArray destinationBytes;
        QBuffer destinationBuffer(&destinationBytes);
        if (!destinationBuffer.open(QIODevice::WriteOnly)
            || !destinationImage_.save(&destinationBuffer, "PNG")) {
            pendingRequest_.clear();
            pendingRun_ = process_->state() != QProcess::NotRunning;
            setStatus(QStringLiteral("无法编码可选目标图像 dst"));
            return;
        }
        request.insert(QStringLiteral("destination_image"),
                       QString::fromLatin1(destinationBytes.toBase64()));
    }

    QJsonArray outputSize;
    const bool useTargetSize = sizeMode_->currentData().toString() == QStringLiteral("size");
    outputSize.append(useTargetSize ? width_->value() : 0);
    outputSize.append(useTargetSize ? height_->value() : 0);
    request.insert(QStringLiteral("dsize"), outputSize);
    request.insert(QStringLiteral("fx"), horizontalScale_->value());
    request.insert(QStringLiteral("fy"), verticalScale_->value());
    request.insert(QStringLiteral("interpolation"), interpolation_->currentData().toInt());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在缩放图像…"));
}

void ImageResizeNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }

    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/shared/cv_image_ops.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到图像处理脚本：%1").arg(scriptPath));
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

void ImageResizeNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("图像缩放失败：%1").arg(QString::fromUtf8(error)));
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
    if (resultImage.isNull() || (shape.size() != 2 && shape.size() != 3)
        || shape.at(0).toInt() != resultImage.height()
        || shape.at(1).toInt() != resultImage.width()
        || channels < 1 || channels > 4) {
        setStatus(QStringLiteral("Python 返回了无效的缩放结果图像"));
        invalidateOutput();
        return;
    }

    outputImage_ = resultImage;
    preview_->setText({});
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    setStatus(QStringLiteral("输出：%1 × %2，%3 通道 %4")
                  .arg(outputImage_.width())
                  .arg(outputImage_.height())
                  .arg(channels)
                  .arg(result.value(QStringLiteral("dtype")).toString()));
    Q_EMIT dataUpdated(0);
}

void ImageResizeNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动配置的 Python 解释器"));
        invalidateOutput();
    }
}

void ImageResizeNode::invalidateOutput()
{
    Q_EMIT dataInvalidated(0);
}

void ImageResizeNode::setStatus(const QString &text)
{
    status_->setText(text);
}
