#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QVector>

class QComboBox;
class QLabel;
class QWidget;

class UndistortNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    UndistortNode();
    ~UndistortNode() override;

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
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QComboBox *method_ = nullptr;
    PythonWorkerProcess process_;
    QImage sourceImage_;
    QImage destinationImage_;
    QImage outputImage_;
    QVector<double> cameraMatrix_;
    QVector<double> distortionCoefficients_;
    QVector<double> newCameraMatrix_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool sourceIsVideoFrame_ = false;
    bool requestSuperseded_ = false;
};
