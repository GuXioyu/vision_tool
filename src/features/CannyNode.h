#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QJsonObject>
#include "PythonProcessEnvironment.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QWidget;

class CannyNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    CannyNode();
    ~CannyNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    QString portCaption(QtNodes::PortType portType, QtNodes::PortIndex portIndex) const override;
    bool portCaptionVisible(QtNodes::PortType portType, QtNodes::PortIndex portIndex) const override;
    unsigned int nPorts(QtNodes::PortType portType) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;

private:
    void requestEdges();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void invalidateOutput();

    QWidget *widget_ = nullptr;
    QPushButton *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QSlider *threshold1_ = nullptr;
    QSlider *threshold2_ = nullptr;
    QLabel *threshold1Value_ = nullptr;
    QLabel *threshold2Value_ = nullptr;
    QComboBox *apertureSize_ = nullptr;
    QCheckBox *l2Gradient_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;
    QImage inputImage_;
    QImage outputImage_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
    bool inputIsVideoFrame_ = false;
};
