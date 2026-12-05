#include "UndistortPointsNode.h"

#include "calibration/CameraCalibrationNode.h"
#include "features/GeometryLocatorNode.h"
#include "PythonProcessEnvironment.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <array>

UndistortPointsNode::UndistortPointsNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("连接 points 与 cameraMatrix"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    auto *description = new QLabel(
        QStringLiteral("points：原始像素坐标多点\n"
                       "cameraMatrix：原始相机内参\n"
                       "distCoeffs：可选畸变系数\n"
                       "P：可选新内参；连接后输出像素坐标\n"
                       "未连接 P：输出归一化坐标"),
        propertyWidget_);
    description->setWordWrap(true);
    parameters->addRow(description);
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &UndistortPointsNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

UndistortPointsNode::~UndistortPointsNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString UndistortPointsNode::Name() { return QStringLiteral("UndistortPoints"); }
QString UndistortPointsNode::name() const { return Name(); }
QString UndistortPointsNode::caption() const { return QStringLiteral("点去畸变"); }

QString UndistortPointsNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        static const std::array<QString, 4> captions = {
            QStringLiteral("points"),
            QStringLiteral("cameraMatrix"),
            QStringLiteral("distCoeffs"),
            QStringLiteral("P"),
        };
        return port < captions.size() ? captions[port] : QString();
    }
    return port == 0 ? QStringLiteral("points") : QString();
}

bool UndistortPointsNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int UndistortPointsNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 4U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType UndistortPointsNode::dataType(QtNodes::PortType type,
                                                    QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out) {
        return port == 0 ? LocatorCornersData().type() : QtNodes::NodeDataType{};
    }
    if (port == 0) {
        return LocatorCornersData().type();
    }
    if (port == 1 || port == 3) {
        return CameraMatrixData().type();
    }
    return port == 2 ? DistortionCoefficientsData().type() : QtNodes::NodeDataType{};
}

std::shared_ptr<QtNodes::NodeData> UndistortPointsNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputPoints_.isEmpty()) {
        return {};
    }
    return std::make_shared<LocatorCornersData>(outputPoints_);
}

void UndistortPointsNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                    QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto points = std::dynamic_pointer_cast<LocatorCornersData>(data);
        sourcePoints_ = points ? points->corners() : QVector<QPointF>();
    } else if (port == 1 || port == 3) {
        const auto matrix = std::dynamic_pointer_cast<CameraMatrixData>(data);
        if (port == 1) {
            cameraMatrix_ = matrix ? matrix->values() : QVector<double>();
        } else {
            projectionMatrix_ = matrix ? matrix->values() : QVector<double>();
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

QWidget *UndistortPointsNode::embeddedWidget() { return widget_; }
QWidget *UndistortPointsNode::propertyWidget() { return propertyWidget_; }

void UndistortPointsNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void UndistortPointsNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputPoints_.isEmpty()) {
        outputPoints_.clear();
        Q_EMIT dataInvalidated(0);
    }
    if (sourcePoints_.isEmpty() || cameraMatrix_.isEmpty()) {
        status_->setText(QStringLiteral("连接 points 与 cameraMatrix"));
        return;
    }

    QJsonArray pointValues;
    for (const QPointF &point : sourcePoints_) {
        pointValues.append(QJsonArray{point.x(), point.y()});
    }
    QJsonArray cameraMatrixValues;
    for (double value : cameraMatrix_) {
        cameraMatrixValues.append(value);
    }
    QJsonValue distortionValues = QJsonValue::Null;
    if (!distortionCoefficients_.isEmpty()) {
        QJsonArray values;
        for (double value : distortionCoefficients_) {
            values.append(value);
        }
        distortionValues = values;
    }
    QJsonObject request{
        {QStringLiteral("src"), pointValues},
        {QStringLiteral("camera_matrix"), cameraMatrixValues},
        {QStringLiteral("dist_coeffs"), distortionValues},
    };
    if (!projectionMatrix_.isEmpty()) {
        QJsonArray projectionValues;
        for (double value : projectionMatrix_) {
            projectionValues.append(value);
        }
        request.insert(QStringLiteral("projection_matrix"), projectionValues);
    }
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在校正 %1 个点").arg(sourcePoints_.size()));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void UndistortPointsNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/calibration/undistort_points/undistort_points.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到点去畸变处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void UndistortPointsNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("点去畸变失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    outputPoints_.clear();
    for (const QJsonValue &pointValue : result.value(QStringLiteral("points")).toArray()) {
        const QJsonArray coordinates = pointValue.toArray();
        outputPoints_.append(QPointF(coordinates.at(0).toDouble(),
                                     coordinates.at(1).toDouble()));
    }
    status_->setText(QStringLiteral("已校正 %1 个点").arg(outputPoints_.size()));
    Q_EMIT dataUpdated(0);
}
