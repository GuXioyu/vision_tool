#include "transforms/ImageRotateNode.h"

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
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

ImageRotateNode::ImageRotateNode()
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
    rotation_ = new QComboBox(propertyWidget_);
    rotation_->addItem(QStringLiteral("顺时针 90°"), 0);
    rotation_->addItem(QStringLiteral("旋转 180°"), 1);
    rotation_->addItem(QStringLiteral("逆时针 90°"), 2);
    rotation_->setToolTip(QStringLiteral(
        "按 OpenCV 的固定角度旋转；旋转 90° 时图像宽高会交换。"));
    parameters->addRow(QStringLiteral("旋转方向 rotateCode"), rotation_);
    propertyWidget_->hide();

    QObject::connect(rotation_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     [this] { requestProcessing(); });
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &ImageRotateNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &ImageRotateNode::processError);
}

ImageRotateNode::~ImageRotateNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString ImageRotateNode::Name()
{
    return QStringLiteral("ImageRotate");
}

QString ImageRotateNode::caption() const
{
    return QStringLiteral("图像旋转");
}

QString ImageRotateNode::name() const
{
    return Name();
}

QString ImageRotateNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port != 0) {
        return {};
    }
    return type == QtNodes::PortType::In ? QStringLiteral("image")
                                          : QStringLiteral("rotated");
}

bool ImageRotateNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int ImageRotateNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType ImageRotateNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> ImageRotateNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (inputIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void ImageRotateNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }

    const auto video = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto image = std::dynamic_pointer_cast<ImageData>(data);
    inputIsVideoFrame_ = video != nullptr;
    inputImage_ = video ? video->image() : image ? image->image() : QImage();
    requestProcessing();
}

QWidget *ImageRotateNode::embeddedWidget()
{
    return widget_;
}

QWidget *ImageRotateNode::propertyWidget()
{
    return propertyWidget_;
}

void ImageRotateNode::restorePropertyWidget()
{
    if (!propertyWidget_) {
        return;
    }
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

void ImageRotateNode::requestProcessing()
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
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("operation"), QStringLiteral("rotate_image"));
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("rotation_code"), rotation_->currentData().toInt());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在旋转图像…"));
}

void ImageRotateNode::startProcess()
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

void ImageRotateNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("图像旋转失败：%1").arg(QString::fromUtf8(error)));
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
        setStatus(QStringLiteral("Python 返回了无效的旋转结果图像"));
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

void ImageRotateNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动配置的 Python 解释器"));
        invalidateOutput();
    }
}

void ImageRotateNode::invalidateOutput()
{
    Q_EMIT dataInvalidated(0);
}

void ImageRotateNode::setStatus(const QString &text)
{
    status_->setText(text);
}
