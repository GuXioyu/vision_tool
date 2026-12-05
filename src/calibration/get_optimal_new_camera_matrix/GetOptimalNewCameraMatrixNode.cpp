#include "GetOptimalNewCameraMatrixNode.h"

#include "calibration/CameraCalibrationNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QCoreApplication>
#include <QDoubleSpinBox>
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
#include <utility>

ValidPixelRoiData::ValidPixelRoiData(QVector<int> values)
    : values_(std::move(values))
{}

QtNodes::NodeDataType ValidPixelRoiData::type() const
{
    return {QStringLiteral("valid_pixel_roi"), QStringLiteral("Valid pixel ROI")};
}

const QVector<int> &ValidPixelRoiData::values() const
{
    return values_;
}

GetOptimalNewCameraMatrixNode::GetOptimalNewCameraMatrixNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("连接 src、cameraMatrix 和 distCoeffs"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    alpha_ = new QDoubleSpinBox(propertyWidget_);
    alpha_->setRange(0.0, 1.0);
    alpha_->setDecimals(2);
    alpha_->setSingleStep(0.1);
    alpha_->setValue(0.0);
    alpha_->setToolTip(QStringLiteral("0 倾向去除黑边；1 保留视野，可能出现黑边。"));
    parameters->addRow(QStringLiteral("alpha（视野保留比例）"), alpha_);
    propertyWidget_->hide();

    QObject::connect(alpha_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &GetOptimalNewCameraMatrixNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

GetOptimalNewCameraMatrixNode::~GetOptimalNewCameraMatrixNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString GetOptimalNewCameraMatrixNode::Name()
{
    return QStringLiteral("GetOptimalNewCameraMatrix");
}

QString GetOptimalNewCameraMatrixNode::name() const { return Name(); }
QString GetOptimalNewCameraMatrixNode::caption() const
{
    return QStringLiteral("计算新相机矩阵");
}

QString GetOptimalNewCameraMatrixNode::portCaption(QtNodes::PortType type,
                                                   QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        static const std::array<QString, 3> captions = {
            QStringLiteral("src"),
            QStringLiteral("cameraMatrix"),
            QStringLiteral("distCoeffs"),
        };
        return port < captions.size() ? captions[port] : QString();
    }
    static const std::array<QString, 2> captions = {
        QStringLiteral("newCameraMatrix"),
        QStringLiteral("validPixROI"),
    };
    return port < captions.size() ? captions[port] : QString();
}

bool GetOptimalNewCameraMatrixNode::portCaptionVisible(QtNodes::PortType,
                                                       QtNodes::PortIndex) const
{
    return true;
}

unsigned int GetOptimalNewCameraMatrixNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 3U;
    }
    return type == QtNodes::PortType::Out ? 2U : 0U;
}

QtNodes::NodeDataType GetOptimalNewCameraMatrixNode::dataType(QtNodes::PortType type,
                                                              QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 1) {
            return CameraMatrixData().type();
        }
        if (port == 2) {
            return DistortionCoefficientsData().type();
        }
        return port == 0 ? ImageData().type() : QtNodes::NodeDataType{};
    }
    if (port == 0) {
        return CameraMatrixData().type();
    }
    return port == 1 ? ValidPixelRoiData().type() : QtNodes::NodeDataType{};
}

std::shared_ptr<QtNodes::NodeData> GetOptimalNewCameraMatrixNode::outData(
    QtNodes::PortIndex port)
{
    if (port == 0 && !outputCameraMatrix_.isEmpty()) {
        return std::make_shared<CameraMatrixData>(
            outputCameraMatrix_,
            sourceImage_.size());
    }
    if (port == 1 && !validPixelRoi_.isEmpty()) {
        return std::make_shared<ValidPixelRoiData>(validPixelRoi_);
    }
    return {};
}

void GetOptimalNewCameraMatrixNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                              QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        sourceImage_ = image ? image->image() : QImage();
    } else if (port == 1) {
        const auto matrix = std::dynamic_pointer_cast<CameraMatrixData>(data);
        cameraMatrix_ = matrix ? matrix->values() : QVector<double>();
    } else if (port == 2) {
        const auto coefficients = std::dynamic_pointer_cast<DistortionCoefficientsData>(data);
        distortionCoefficients_ = coefficients ? coefficients->values() : QVector<double>();
    } else {
        return;
    }
    requestProcessing();
}

QWidget *GetOptimalNewCameraMatrixNode::embeddedWidget() { return widget_; }
QWidget *GetOptimalNewCameraMatrixNode::propertyWidget() { return propertyWidget_; }

void GetOptimalNewCameraMatrixNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void GetOptimalNewCameraMatrixNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputCameraMatrix_.isEmpty() || !validPixelRoi_.isEmpty()) {
        outputCameraMatrix_.clear();
        validPixelRoi_.clear();
        Q_EMIT dataInvalidated(0);
        Q_EMIT dataInvalidated(1);
    }
    if (sourceImage_.isNull() || cameraMatrix_.isEmpty()
        || distortionCoefficients_.isEmpty()) {
        status_->setText(QStringLiteral("连接 src、cameraMatrix 和 distCoeffs"));
        return;
    }

    QJsonArray cameraMatrixValues;
    for (double value : cameraMatrix_) {
        cameraMatrixValues.append(value);
    }
    QJsonArray distortionValues;
    for (double value : distortionCoefficients_) {
        distortionValues.append(value);
    }
    QJsonObject request{
        {QStringLiteral("camera_matrix"), cameraMatrixValues},
        {QStringLiteral("dist_coeffs"), distortionValues},
        {QStringLiteral("image_size"),
         QJsonArray{sourceImage_.width(), sourceImage_.height()}},
        {QStringLiteral("alpha"), alpha_->value()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在计算新相机矩阵与有效区域"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void GetOptimalNewCameraMatrixNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath()
        + QStringLiteral("/calibration/get_optimal_new_camera_matrix/get_optimal_new_camera_matrix.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到新相机矩阵计算脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void GetOptimalNewCameraMatrixNode::processFinished(int exitCode,
                                                    QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("新相机矩阵计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QJsonArray matrixRows = result.value(QStringLiteral("new_camera_matrix")).toArray();
    outputCameraMatrix_.clear();
    for (const QJsonValue &rowValue : matrixRows) {
        for (const QJsonValue &value : rowValue.toArray()) {
            outputCameraMatrix_.append(value.toDouble());
        }
    }
    const QJsonArray roiValues = result.value(QStringLiteral("valid_pixel_roi")).toArray();
    validPixelRoi_.clear();
    for (const QJsonValue &value : roiValues) {
        validPixelRoi_.append(value.toInt());
    }
    status_->setText(QStringLiteral("已计算新相机矩阵；有效区域 x=%1, y=%2, w=%3, h=%4")
                         .arg(validPixelRoi_.value(0))
                         .arg(validPixelRoi_.value(1))
                         .arg(validPixelRoi_.value(2))
                         .arg(validPixelRoi_.value(3)));
    Q_EMIT dataUpdated(0);
    Q_EMIT dataUpdated(1);
}
