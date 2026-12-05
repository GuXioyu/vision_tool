#include "UndistortNode.h"

#include "calibration/CameraCalibrationNode.h"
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

#include <array>

UndistortNode::UndistortNode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(QStringLiteral("等待图像与标定参数"), widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_ = new QLabel(QStringLiteral("连接 src、cameraMatrix 和 distCoeffs"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QVBoxLayout(propertyWidget_);
    auto *methodForm = new QFormLayout();
    method_ = new QComboBox(propertyWidget_);
    method_->addItem(QStringLiteral("直接校正"), false);
    method_->addItem(QStringLiteral("映射重采样"), true);
    methodForm->addRow(QStringLiteral("校正方式"), method_);
    parameters->addLayout(methodForm);
    auto *description = new QLabel(
        QStringLiteral("src：待校正图像\n"
                       "cameraMatrix：3×3 相机内参\n"
                       "distCoeffs：镜头畸变系数\n"
                       "dst：可选输出图像缓冲区\n"
                       "newCameraMatrix：可选新相机内参"),
        propertyWidget_);
    description->setWordWrap(true);
    parameters->addWidget(description);
    propertyWidget_->hide();

    QObject::connect(method_, &QComboBox::currentIndexChanged,
                     this, &UndistortNode::requestProcessing);
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &UndistortNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

UndistortNode::~UndistortNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString UndistortNode::Name() { return QStringLiteral("Undistort"); }
QString UndistortNode::name() const { return Name(); }
QString UndistortNode::caption() const { return QStringLiteral("图像去畸变"); }

QString UndistortNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out) {
        return port == 0 ? QStringLiteral("undistorted") : QString();
    }
    static const std::array<QString, 5> captions = {
        QStringLiteral("src"),
        QStringLiteral("cameraMatrix"),
        QStringLiteral("distCoeffs"),
        QStringLiteral("dst"),
        QStringLiteral("newCameraMatrix"),
    };
    return port < captions.size() ? captions[port] : QString();
}

bool UndistortNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int UndistortNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 5U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType UndistortNode::dataType(QtNodes::PortType type,
                                               QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out) {
        return port == 0 ? ImageData().type() : QtNodes::NodeDataType{};
    }
    if (port == 1 || port == 4) {
        return CameraMatrixData().type();
    }
    if (port == 2) {
        return DistortionCoefficientsData().type();
    }
    return (port == 0 || port == 3) ? ImageData().type() : QtNodes::NodeDataType{};
}

std::shared_ptr<QtNodes::NodeData> UndistortNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (sourceIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void UndistortNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port == 0 || port == 3) {
        const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data);
        const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
        const QImage image = videoFrame ? videoFrame->image()
                                       : imageData ? imageData->image() : QImage();
        if (port == 0) {
            sourceImage_ = image;
            sourceIsVideoFrame_ = videoFrame != nullptr;
        } else {
            destinationImage_ = image;
        }
    } else if (port == 1 || port == 4) {
        const auto matrix = std::dynamic_pointer_cast<CameraMatrixData>(data);
        if (port == 1) {
            cameraMatrix_ = matrix ? matrix->values() : QVector<double>();
        } else {
            newCameraMatrix_ = matrix ? matrix->values() : QVector<double>();
        }
    } else if (port == 2) {
        const auto coefficients = std::dynamic_pointer_cast<DistortionCoefficientsData>(data);
        distortionCoefficients_ =
            coefficients ? coefficients->values() : QVector<double>();
    } else {
        return;
    }
    requestProcessing();
}

QWidget *UndistortNode::embeddedWidget() { return widget_; }
QWidget *UndistortNode::propertyWidget() { return propertyWidget_; }

void UndistortNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void UndistortNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputImage_.isNull()) {
        outputImage_ = {};
        preview_->clear();
        Q_EMIT dataInvalidated(0);
    }
    if (sourceImage_.isNull() || cameraMatrix_.isEmpty()
        || distortionCoefficients_.isEmpty()) {
        preview_->setText(QStringLiteral("等待图像与标定参数"));
        status_->setText(QStringLiteral("连接 src、cameraMatrix 和 distCoeffs"));
        return;
    }

    QByteArray sourceBytes;
    QBuffer sourceBuffer(&sourceBytes);
    if (!sourceBuffer.open(QIODevice::WriteOnly) || !sourceImage_.save(&sourceBuffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }
    QJsonObject request{
        {QStringLiteral("src"), QString::fromLatin1(sourceBytes.toBase64())},
        {QStringLiteral("use_remap"), method_->currentData().toBool()},
    };
    if (!destinationImage_.isNull()) {
        QByteArray destinationBytes;
        QBuffer destinationBuffer(&destinationBytes);
        if (!destinationBuffer.open(QIODevice::WriteOnly)
            || !destinationImage_.save(&destinationBuffer, "PNG")) {
            status_->setText(QStringLiteral("无法编码 dst 图像"));
            return;
        }
        request.insert(QStringLiteral("dst"),
                       QString::fromLatin1(destinationBytes.toBase64()));
    }
    QJsonArray cameraMatrixValues;
    for (double value : cameraMatrix_) {
        cameraMatrixValues.append(value);
    }
    request.insert(QStringLiteral("camera_matrix"), cameraMatrixValues);

    QJsonArray distortionValues;
    for (double value : distortionCoefficients_) {
        distortionValues.append(value);
    }
    request.insert(QStringLiteral("dist_coeffs"), distortionValues);
    if (!newCameraMatrix_.isEmpty()) {
        QJsonArray newCameraMatrixValues;
        for (double value : newCameraMatrix_) {
            newCameraMatrixValues.append(value);
        }
        request.insert(QStringLiteral("new_camera_matrix"), newCameraMatrixValues);
    }

    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(QStringLiteral("正在进行图像去畸变"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void UndistortNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/calibration/undistort/undistort.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到去畸变处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void UndistortNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("图像去畸变失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的校正图像"));
        return;
    }
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height()));
    Q_EMIT dataUpdated(0);
}
