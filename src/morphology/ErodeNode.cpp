#include "morphology/ErodeNode.h"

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
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

ErodeNode::ErodeNode()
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
    kernelWidth_ = new QSpinBox(propertyWidget_);
    kernelHeight_ = new QSpinBox(propertyWidget_);
    iterations_ = new QSpinBox(propertyWidget_);
    kernelWidth_->setRange(1, 99);
    kernelHeight_->setRange(1, 99);
    iterations_->setRange(1, 99);
    kernelWidth_->setValue(3);
    kernelHeight_->setValue(3);
    iterations_->setValue(1);
    kernelWidth_->setToolTip(QStringLiteral("矩形结构元素的宽度，单位为像素。"));
    kernelHeight_->setToolTip(QStringLiteral("矩形结构元素的高度，单位为像素。"));
    iterations_->setToolTip(QStringLiteral("连续执行腐蚀的次数。"));
    parameters->addRow(QStringLiteral("核宽 kernel.width"), kernelWidth_);
    parameters->addRow(QStringLiteral("核高 kernel.height"), kernelHeight_);
    parameters->addRow(QStringLiteral("腐蚀次数 iterations"), iterations_);
    propertyWidget_->setToolTip(QStringLiteral(
        "矩形核覆盖区域取局部最小值；白色前景通常会缩小。"));
    propertyWidget_->hide();

    const auto parameterChanged = [this] {
        requestProcessing();
    };
    QObject::connect(kernelWidth_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     widget_,
                     parameterChanged);
    QObject::connect(kernelHeight_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     widget_,
                     parameterChanged);
    QObject::connect(iterations_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     widget_,
                     parameterChanged);
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &ErodeNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &ErodeNode::processError);
}

ErodeNode::~ErodeNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString ErodeNode::Name()
{
    return QStringLiteral("Erode");
}

QString ErodeNode::caption() const
{
    return QStringLiteral("腐蚀");
}

QString ErodeNode::name() const
{
    return Name();
}

QString ErodeNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port != 0) {
        return {};
    }
    return type == QtNodes::PortType::In ? QStringLiteral("image")
                                          : QStringLiteral("eroded");
}

bool ErodeNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int ErodeNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType ErodeNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> ErodeNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (inputIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void ErodeNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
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

QWidget *ErodeNode::embeddedWidget()
{
    return widget_;
}

QWidget *ErodeNode::propertyWidget()
{
    return propertyWidget_;
}

void ErodeNode::restorePropertyWidget()
{
    if (!propertyWidget_) {
        return;
    }
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

void ErodeNode::requestProcessing()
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
    request.insert(QStringLiteral("operation"), QStringLiteral("erode"));
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("kernel_width"), kernelWidth_->value());
    request.insert(QStringLiteral("kernel_height"), kernelHeight_->value());
    request.insert(QStringLiteral("iterations"), iterations_->value());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在进行腐蚀…"));
}

void ErodeNode::startProcess()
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

void ErodeNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("腐蚀失败：%1").arg(QString::fromUtf8(error)));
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
    const QByteArray resultBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    const QImage resultImage = QImage::fromData(resultBytes, "PNG");
    const QJsonArray shape = result.value(QStringLiteral("shape")).toArray();
    const int channels = result.value(QStringLiteral("channels")).toInt();
    if (resultImage.isNull() || (shape.size() != 2 && shape.size() != 3)
        || shape.at(0).toInt() != resultImage.height()
        || shape.at(1).toInt() != resultImage.width()
        || channels < 1 || channels > 4) {
        setStatus(QStringLiteral("Python 返回了无效的腐蚀图像"));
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

void ErodeNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动配置的 Python 解释器"));
        invalidateOutput();
    }
}

void ErodeNode::invalidateOutput()
{
    Q_EMIT dataInvalidated(0);
}

void ErodeNode::setStatus(const QString &text)
{
    status_->setText(text);
}
