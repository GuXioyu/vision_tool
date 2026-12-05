#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QVector>

class QDoubleSpinBox;
class QLabel;
class QWidget;

class ValidPixelRoiData final : public QtNodes::NodeData
{
public:
    explicit ValidPixelRoiData(QVector<int> values = {});

    QtNodes::NodeDataType type() const override;
    const QVector<int> &values() const;

private:
    QVector<int> values_;
};

class GetOptimalNewCameraMatrixNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    GetOptimalNewCameraMatrixNode();
    ~GetOptimalNewCameraMatrixNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    QString portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    bool portCaptionVisible(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    unsigned int nPorts(QtNodes::PortType type) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;
    QWidget *propertyWidget();
    void restorePropertyWidget();

private:
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *status_ = nullptr;
    QDoubleSpinBox *alpha_ = nullptr;
    PythonWorkerProcess process_;
    QImage sourceImage_;
    QVector<double> cameraMatrix_;
    QVector<double> distortionCoefficients_;
    QVector<double> outputCameraMatrix_;
    QVector<int> validPixelRoi_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool requestSuperseded_ = false;
};
