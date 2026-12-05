#include "segmentation/BitwiseAndNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

BitwiseAndNode::BitwiseAndNode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(QStringLiteral("等待图像"), widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_ = new QLabel(QStringLiteral("连接 src1 与 src2 图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QVBoxLayout(propertyWidget_);
    auto *description = new QLabel(
        QStringLiteral("src1、src2：逐位 AND 的图像\n"
                       "dst：可选输出缓冲图像；mask 未选处保留 dst 原值\n"
                       "mask：可选单通道 uint8 掩膜，非零位置执行运算\n"
                       "输出：dst 图像"),
        propertyWidget_);
    description->setWordWrap(true);
    parameters->addWidget(description);
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &BitwiseAndNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

BitwiseAndNode::~BitwiseAndNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString BitwiseAndNode::Name() { return QStringLiteral("BitwiseAnd"); }
QString BitwiseAndNode::name() const { return Name(); }
QString BitwiseAndNode::caption() const { return QStringLiteral("逐位与"); }

QString BitwiseAndNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out) {
        return QStringLiteral("dst");
    }
    static const std::array<QString, 4> captions = {
        QStringLiteral("src1"),
        QStringLiteral("src2"),
        QStringLiteral("dst"),
        QStringLiteral("mask"),
    };
    return port < captions.size() ? captions[port] : QString();
}

bool BitwiseAndNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int BitwiseAndNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 4U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType BitwiseAndNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> BitwiseAndNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (sourceIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void BitwiseAndNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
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

QWidget *BitwiseAndNode::embeddedWidget() { return widget_; }
QWidget *BitwiseAndNode::propertyWidget() { return propertyWidget_; }

void BitwiseAndNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void BitwiseAndNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputImage_.isNull()) {
        outputImage_ = {};
        preview_->clear();
        Q_EMIT dataInvalidated(0);
    }
    if (inputImages_[0].isNull() || inputImages_[1].isNull()) {
        preview_->setText(QStringLiteral("等待 src1、src2 图像"));
        status_->setText(QStringLiteral("连接 src1 与 src2 图像"));
        return;
    }

    QJsonObject request{{QStringLiteral("operation"), QStringLiteral("bitwise_and")}};
    const std::array<QString, 4> keys = {
        QStringLiteral("src1"),
        QStringLiteral("src2"),
        QStringLiteral("destination_image"),
        QStringLiteral("mask_image"),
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
    status_->setText(QStringLiteral("正在执行逐位 AND"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void BitwiseAndNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/shared/cv_image_ops.py");
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void BitwiseAndNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("逐位 AND 失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的图像"));
        return;
    }

    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2，%3 通道 %4")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height())
                         .arg(result.value(QStringLiteral("channels")).toInt())
                         .arg(outputImage_.depth() == 8 ? QStringLiteral("uint8")
                                                       : QStringLiteral("图像")));
    Q_EMIT dataUpdated(0);
}
