#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include "PythonProcessEnvironment.h"
#include <QSize>
#include <QStringList>
#include <QVector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QWidget;

class CameraMatrixData final : public QtNodes::NodeData
{
public:
    explicit CameraMatrixData(QVector<double> values = {}, QSize imageSize = {});

    QtNodes::NodeDataType type() const override;
    const QVector<double> &values() const;
    QSize imageSize() const;

private:
    QVector<double> values_;
    QSize imageSize_;
};

class DistortionCoefficientsData final : public QtNodes::NodeData
{
public:
    explicit DistortionCoefficientsData(QVector<double> values = {});

    QtNodes::NodeDataType type() const override;
    const QVector<double> &values() const;

private:
    QVector<double> values_;
};

class ReprojectionErrorData final : public QtNodes::NodeData
{
public:
    explicit ReprojectionErrorData(double error = 0.0);

    QtNodes::NodeDataType type() const override;
    double error() const;

private:
    double error_;
};

class CameraCalibrationNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    CameraCalibrationNode();
    ~CameraCalibrationNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    QJsonObject save() const override;
    void load(const QJsonObject &state) override;
    QString portCaption(QtNodes::PortType portType,
                        QtNodes::PortIndex portIndex) const override;
    bool portCaptionVisible(QtNodes::PortType portType,
                            QtNodes::PortIndex portIndex) const override;
    unsigned int nPorts(QtNodes::PortType portType) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data,
                   QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;

private:
    enum class OutputPort {
        CameraMatrix,
        DistortionCoefficients,
        ReprojectionError,
    };

    void selectImages();
    void updateOutputPorts();
    void requestCalibration();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void invalidateOutputs();
    void setStatus(const QString &text);

    QWidget *widget_ = nullptr;
    QPushButton *selectImagesButton_ = nullptr;
    QPushButton *calibrateButton_ = nullptr;
    QLabel *imageStatus_ = nullptr;
    QLabel *status_ = nullptr;
    QSpinBox *columns_ = nullptr;
    QSpinBox *rows_ = nullptr;
    QDoubleSpinBox *squareSize_ = nullptr;
    QComboBox *unit_ = nullptr;
    QCheckBox *showCameraMatrix_ = nullptr;
    QCheckBox *showDistortionCoefficients_ = nullptr;
    QCheckBox *showReprojectionError_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;

    QStringList imagePaths_;
    QVector<OutputPort> outputPorts_;
    QVector<double> cameraMatrix_;
    QVector<double> distortionCoefficients_;
    double reprojectionError_ = 0.0;
    QSize calibrationImageSize_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
};
