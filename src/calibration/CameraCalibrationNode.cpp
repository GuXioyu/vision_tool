#include "calibration/CameraCalibrationNode.h"
#include "PythonProcessEnvironment.h"

#include "media/MediaNodes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

CameraMatrixData::CameraMatrixData(QVector<double> values, QSize imageSize)
    : values_(std::move(values))
    , imageSize_(imageSize)
{}

QtNodes::NodeDataType CameraMatrixData::type() const
{
    return {QStringLiteral("camera_matrix"), QStringLiteral("Camera matrix")};
}

const QVector<double> &CameraMatrixData::values() const
{
    return values_;
}

QSize CameraMatrixData::imageSize() const
{
    return imageSize_;
}

DistortionCoefficientsData::DistortionCoefficientsData(QVector<double> values)
    : values_(std::move(values))
{}

QtNodes::NodeDataType DistortionCoefficientsData::type() const
{
    return {QStringLiteral("distortion_coefficients"),
            QStringLiteral("Distortion coefficients")};
}

const QVector<double> &DistortionCoefficientsData::values() const
{
    return values_;
}

ReprojectionErrorData::ReprojectionErrorData(double error)
    : error_(error)
{}

QtNodes::NodeDataType ReprojectionErrorData::type() const
{
    return {QStringLiteral("reprojection_error"), QStringLiteral("RMS reprojection error")};
}

double ReprojectionErrorData::error() const
{
    return error_;
}

CameraCalibrationNode::CameraCalibrationNode()
{
    widget_ = new QWidget();
    selectImagesButton_ = new QPushButton(QStringLiteral("选择棋盘格图片"));
    calibrateButton_ = new QPushButton(QStringLiteral("开始标定"));
    imageStatus_ = new QLabel(QStringLiteral("未选择图片"));
    status_ = new QLabel(QStringLiteral("填写棋盘格参数后开始标定"));
    columns_ = new QSpinBox();
    rows_ = new QSpinBox();
    squareSize_ = new QDoubleSpinBox();
    unit_ = new QComboBox();
    showCameraMatrix_ = new QCheckBox(QStringLiteral("相机矩阵 K"));
    showDistortionCoefficients_ = new QCheckBox(QStringLiteral("畸变系数"));
    showReprojectionError_ = new QCheckBox(QStringLiteral("RMS 重投影误差"));
    process_ = new PythonWorkerProcess(this);

    columns_->setRange(0, 100);
    columns_->setSpecialValueText(QStringLiteral("输入列数"));
    rows_->setRange(0, 100);
    rows_->setSpecialValueText(QStringLiteral("输入行数"));
    squareSize_->setRange(0.0, 1000000.0);
    squareSize_->setDecimals(4);
    squareSize_->setSpecialValueText(QStringLiteral("输入边长"));
    unit_->addItem(QStringLiteral("选择单位"), QString());
    unit_->addItem(QStringLiteral("mm"), QStringLiteral("mm"));
    unit_->addItem(QStringLiteral("cm"), QStringLiteral("cm"));
    unit_->addItem(QStringLiteral("m"), QStringLiteral("m"));
    showCameraMatrix_->setChecked(true);
    showDistortionCoefficients_->setChecked(true);
    showReprojectionError_->setChecked(true);
    imageStatus_->setWordWrap(true);
    status_->setWordWrap(true);


    auto *parameters = new QFormLayout();
    parameters->addRow(QStringLiteral("内角点列数"), columns_);
    parameters->addRow(QStringLiteral("内角点行数"), rows_);
    auto *squareSizeRow = new QHBoxLayout();
    squareSizeRow->addWidget(squareSize_);
    squareSizeRow->addWidget(unit_);
    parameters->addRow(QStringLiteral("格子边长"), squareSizeRow);

    auto *outputs = new QHBoxLayout();
    outputs->addWidget(showCameraMatrix_);
    outputs->addWidget(showDistortionCoefficients_);
    outputs->addWidget(showReprojectionError_);

    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(selectImagesButton_);
    layout->addWidget(imageStatus_);
    layout->addLayout(parameters);
    layout->addWidget(calibrateButton_);
    layout->addLayout(outputs);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    QObject::connect(selectImagesButton_, &QPushButton::clicked, widget_, [this] {
        selectImages();
    });
    QObject::connect(calibrateButton_, &QPushButton::clicked, widget_, [this] {
        requestCalibration();
    });
    QObject::connect(showCameraMatrix_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(showDistortionCoefficients_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(showReprojectionError_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &CameraCalibrationNode::processFinished);
    QObject::connect(process_,
                     &PythonWorkerProcess::errorOccurred,
                     this,
                     &CameraCalibrationNode::processError);

    updateOutputPorts();
}

CameraCalibrationNode::~CameraCalibrationNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString CameraCalibrationNode::Name()
{
    return QStringLiteral("CameraCalibration");
}

QString CameraCalibrationNode::caption() const
{
    return QStringLiteral("相机标定");
}

QString CameraCalibrationNode::name() const
{
    return Name();
}

QJsonObject CameraCalibrationNode::save() const
{
    QJsonObject state = NodeDelegateModel::save();
    state.insert(QStringLiteral("image-paths"), QJsonArray::fromStringList(imagePaths_));
    return state;
}

void CameraCalibrationNode::load(const QJsonObject &state)
{
    NodeDelegateModel::load(state);
    const QJsonValue paths = state.value(QStringLiteral("image-paths"));
    if (!paths.isArray()) {
        return;
    }
    imagePaths_.clear();
    for (const QJsonValue &path : paths.toArray()) {
        if (path.isString() && !path.toString().isEmpty()) {
            imagePaths_.append(path.toString());
        }
    }
    if (imagePaths_.isEmpty()) {
        imageStatus_->setText(QStringLiteral("未选择棋盘格图片"));
    } else {
        imageStatus_->setText(QStringLiteral("已恢复 %1 张图片").arg(imagePaths_.size()));
    }
}

QString CameraCalibrationNode::portCaption(QtNodes::PortType portType,
                                           QtNodes::PortIndex portIndex) const
{
    if (portIndex >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }
    if (portType == QtNodes::PortType::In) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(portIndex))) {
    case OutputPort::CameraMatrix:
        return QStringLiteral("K");
    case OutputPort::DistortionCoefficients:
        return QStringLiteral("dist");
    case OutputPort::ReprojectionError:
        return QStringLiteral("RMS px");
    }
    return {};
}

bool CameraCalibrationNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int CameraCalibrationNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::Out
               ? static_cast<unsigned int>(outputPorts_.size())
               : 0U;
}

QtNodes::NodeDataType CameraCalibrationNode::dataType(QtNodes::PortType portType,
                                                      QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In
        || portIndex >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(portIndex))) {
    case OutputPort::CameraMatrix:
        return CameraMatrixData().type();
    case OutputPort::DistortionCoefficients:
        return DistortionCoefficientsData().type();
    case OutputPort::ReprojectionError:
        return ReprojectionErrorData().type();
    }
    return {};
}

std::shared_ptr<QtNodes::NodeData> CameraCalibrationNode::outData(QtNodes::PortIndex port)
{
    if (port >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(port))) {
    case OutputPort::CameraMatrix:
        return cameraMatrix_.isEmpty()
                   ? nullptr
                   : std::make_shared<CameraMatrixData>(cameraMatrix_, calibrationImageSize_);
    case OutputPort::DistortionCoefficients:
        return distortionCoefficients_.isEmpty()
                   ? nullptr
                   : std::make_shared<DistortionCoefficientsData>(distortionCoefficients_);
    case OutputPort::ReprojectionError:
        return cameraMatrix_.isEmpty()
                   ? nullptr
                   : std::make_shared<ReprojectionErrorData>(reprojectionError_);
    }
    return {};
}

void CameraCalibrationNode::setInData(std::shared_ptr<QtNodes::NodeData>, QtNodes::PortIndex)
{}

QWidget *CameraCalibrationNode::embeddedWidget()
{
    return widget_;
}

void CameraCalibrationNode::selectImages()
{
    const QStringList selectedPaths = QFileDialog::getOpenFileNames(
        widget_,
        QStringLiteral("选择棋盘格标定图片"),
        QDir::homePath(),
        QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp *.tif *.tiff)"));
    if (selectedPaths.isEmpty()) {
        return;
    }

    imagePaths_ = selectedPaths;
    imageStatus_->setText(QStringLiteral("已选择 %1 张图片").arg(imagePaths_.size()));
    setStatus(QStringLiteral("填写参数后开始标定"));
}

void CameraCalibrationNode::updateOutputPorts()
{
    QVector<OutputPort> desiredPorts;
    if (showCameraMatrix_->isChecked()) {
        desiredPorts.append(OutputPort::CameraMatrix);
    }
    if (showDistortionCoefficients_->isChecked()) {
        desiredPorts.append(OutputPort::DistortionCoefficients);
    }
    if (showReprojectionError_->isChecked()) {
        desiredPorts.append(OutputPort::ReprojectionError);
    }

    for (int index = outputPorts_.size() - 1; index >= 0; --index) {
        if (desiredPorts.contains(outputPorts_.at(index))) {
            continue;
        }
        portsAboutToBeDeleted(QtNodes::PortType::Out,
                              static_cast<QtNodes::PortIndex>(index),
                              static_cast<QtNodes::PortIndex>(index));
        outputPorts_.removeAt(index);
        portsDeleted();
    }

    for (int index = 0; index < desiredPorts.size(); ++index) {
        if (index < outputPorts_.size() && outputPorts_.at(index) == desiredPorts.at(index)) {
            continue;
        }
        const auto portIndex = static_cast<QtNodes::PortIndex>(index);
        portsAboutToBeInserted(QtNodes::PortType::Out, portIndex, portIndex);
        outputPorts_.insert(index, desiredPorts.at(index));
        portsInserted();
    }
}

void CameraCalibrationNode::requestCalibration()
{
    pendingRequest_.clear();
    pendingRun_ = process_->state() != QProcess::NotRunning;
    invalidateOutputs();
    cameraMatrix_.clear();
    distortionCoefficients_.clear();
    reprojectionError_ = 0.0;
    calibrationImageSize_ = {};

    if (imagePaths_.size() < 3) {
        setStatus(QStringLiteral("请至少选择 3 张棋盘格图片"));
        return;
    }
    if (columns_->value() < 2 || rows_->value() < 2) {
        setStatus(QStringLiteral("请输入有效的棋盘格内角点行列数"));
        return;
    }
    if (squareSize_->value() <= 0.0 || unit_->currentData().toString().isEmpty()) {
        setStatus(QStringLiteral("请输入大于 0 的格子边长并选择单位"));
        return;
    }

    QJsonArray imagePaths;
    for (const QString &path : imagePaths_) {
        imagePaths.append(path);
    }
    QJsonObject request;
    request.insert(QStringLiteral("image_paths"), imagePaths);
    request.insert(QStringLiteral("columns"), columns_->value());
    request.insert(QStringLiteral("rows"), rows_->value());
    request.insert(QStringLiteral("square_size"), squareSize_->value());
    request.insert(QStringLiteral("unit"), unit_->currentData().toString());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在标定…"));
}

void CameraCalibrationNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }

    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/calibration/camera_calibration.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到 Python 标定脚本：%1").arg(scriptPath));
        invalidateOutputs();
        return;
    }

    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString packageDirectory =
        QCoreApplication::applicationDirPath() + QStringLiteral("/python_packages");
    const QString existingPythonPath = environment.value(QStringLiteral("PYTHONPATH"));
    const QString pythonPath = existingPythonPath.isEmpty()
                                   ? packageDirectory
                                   : packageDirectory + QDir::listSeparator() + existingPythonPath;
    environment.insert(QStringLiteral("PYTHONPATH"), pythonPath);
    process_->setProcessEnvironment(environment);
    process_->start(pythonWorkerExecutable(),
                    {QStringLiteral("-B"), scriptPath});
}

void CameraCalibrationNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("标定失败：%1").arg(QString::fromUtf8(error)));
        invalidateOutputs();
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(output, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setStatus(QStringLiteral("Python 返回了无效标定结果"));
        invalidateOutputs();
        return;
    }

    const QJsonObject result = document.object();
    const QJsonArray matrixRows = result.value(QStringLiteral("camera_matrix")).toArray();
    const QJsonArray distortionValues =
        result.value(QStringLiteral("distortion_coefficients")).toArray();
    const QJsonArray imageSize = result.value(QStringLiteral("image_size")).toArray();
    QVector<double> cameraMatrix;
    QVector<double> distortionCoefficients;
    for (const QJsonValue &rowValue : matrixRows) {
        const QJsonArray row = rowValue.toArray();
        if (row.size() != 3) {
            cameraMatrix.clear();
            break;
        }
        for (const QJsonValue &value : row) {
            cameraMatrix.append(value.toDouble(std::numeric_limits<double>::quiet_NaN()));
        }
    }
    for (const QJsonValue &value : distortionValues) {
        distortionCoefficients.append(value.toDouble(std::numeric_limits<double>::quiet_NaN()));
    }
    const double reprojectionError =
        result.value(QStringLiteral("reprojection_error"))
            .toDouble(std::numeric_limits<double>::quiet_NaN());
    const int imageCount = result.value(QStringLiteral("image_count")).toInt();
    const QSize calibrationImageSize(
        imageSize.size() == 2 ? imageSize.at(0).toInt() : 0,
        imageSize.size() == 2 ? imageSize.at(1).toInt() : 0);
    if (cameraMatrix.size() != 9 || distortionCoefficients.size() < 4
        || calibrationImageSize.isEmpty() || imageCount < 3
        || !std::isfinite(reprojectionError)
        || std::any_of(cameraMatrix.cbegin(), cameraMatrix.cend(),
                       [](double value) { return !std::isfinite(value); })
        || std::any_of(distortionCoefficients.cbegin(),
                       distortionCoefficients.cend(),
                       [](double value) { return !std::isfinite(value); })) {
        setStatus(QStringLiteral("Python 返回了无效标定数据"));
        invalidateOutputs();
        return;
    }

    cameraMatrix_ = cameraMatrix;
    distortionCoefficients_ = distortionCoefficients;
    reprojectionError_ = reprojectionError;
    calibrationImageSize_ = calibrationImageSize;
    setStatus(QStringLiteral("使用 %1 张有效图片完成标定，RMS：%2 px")
                  .arg(imageCount)
                  .arg(reprojectionError_, 0, 'f', 4));
    for (int index = 0; index < outputPorts_.size(); ++index) {
        Q_EMIT dataUpdated(static_cast<QtNodes::PortIndex>(index));
    }
}

void CameraCalibrationNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动 Python，请确认 python 在 PATH 中"));
        invalidateOutputs();
    }
}

void CameraCalibrationNode::invalidateOutputs()
{
    for (int index = 0; index < outputPorts_.size(); ++index) {
        Q_EMIT dataInvalidated(static_cast<QtNodes::PortIndex>(index));
    }
}

void CameraCalibrationNode::setStatus(const QString &text)
{
    status_->setText(text);
}
