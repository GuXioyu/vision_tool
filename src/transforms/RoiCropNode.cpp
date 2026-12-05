#include "transforms/RoiCropNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

RoiCropNode::RoiCropNode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(QStringLiteral("等待图像"), widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_ = new QLabel(QStringLiteral("等待图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    const auto addCoordinate = [this, parameters](const QString &label, bool isStop) {
        auto *input = new QLineEdit(propertyWidget_);
        const QString boundary = isStop ? QStringLiteral("图像末边") : QStringLiteral("0");
        input->setPlaceholderText(boundary);
        input->setToolTip(QStringLiteral("整数像素坐标，负数从末尾倒数；留空使用默认边界。"));
        parameters->addRow(label, input);
        QObject::connect(input, &QLineEdit::editingFinished, this, &RoiCropNode::requestProcessing);
        return input;
    };
    xStart_ = addCoordinate(QStringLiteral("横向起点 x_start"), false);
    xStop_ = addCoordinate(QStringLiteral("横向终点 x_stop（不含）"), true);
    yStart_ = addCoordinate(QStringLiteral("纵向起点 y_start"), false);
    yStop_ = addCoordinate(QStringLiteral("纵向终点 y_stop（不含）"), true);
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &RoiCropNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

RoiCropNode::~RoiCropNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString RoiCropNode::Name() { return QStringLiteral("RoiCrop"); }
QString RoiCropNode::name() const { return Name(); }
QString RoiCropNode::caption() const { return QStringLiteral("ROI 裁剪"); }

QString RoiCropNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex) const
{
    return type == QtNodes::PortType::In ? QStringLiteral("src") : QStringLiteral("roi");
}

bool RoiCropNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int RoiCropNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType RoiCropNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> RoiCropNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (inputIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void RoiCropNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    inputIsVideoFrame_ = videoFrame != nullptr;
    if (videoFrame) {
        inputImage_ = videoFrame->image();
    } else {
        inputImage_ = imageData ? imageData->image() : QImage();
    }
    requestProcessing();
}

QWidget *RoiCropNode::embeddedWidget() { return widget_; }
QWidget *RoiCropNode::propertyWidget() { return propertyWidget_; }

void RoiCropNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void RoiCropNode::requestProcessing()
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

    QJsonObject request{{QStringLiteral("operation"), QStringLiteral("crop_roi")}};
    const auto addCoordinate = [&request](const QString &key, QLineEdit *input) {
        const QString text = input->text().trimmed();
        if (text.isEmpty()) {
            request.insert(key, QJsonValue::Null);
            return true;
        }
        bool isInteger = false;
        const int coordinate = text.toInt(&isInteger);
        if (isInteger) {
            request.insert(key, coordinate);
        }
        return isInteger;
    };
    if (!addCoordinate(QStringLiteral("x_start"), xStart_)
        || !addCoordinate(QStringLiteral("x_stop"), xStop_)
        || !addCoordinate(QStringLiteral("y_start"), yStart_)
        || !addCoordinate(QStringLiteral("y_stop"), yStop_)) {
        status_->setText(QStringLiteral("裁剪坐标必须是整数或留空"));
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(QStringLiteral("正在裁剪图像…"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void RoiCropNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/shared/cv_image_ops.py");
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void RoiCropNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_.readAllStandardOutput();
    const QByteArray error = process_.readAllStandardError().trimmed();
    // A changed input or coordinate invalidates the response already in flight.
    if (requestSuperseded_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        status_->setText(QStringLiteral("ROI 裁剪失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的裁剪图像"));
        return;
    }

    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height()));
    Q_EMIT dataUpdated(0);
}
