#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointF>
#include "PythonProcessEnvironment.h"

class QLabel;
class QWidget;

class MinMaxLocNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    MinMaxLocNode();
    ~MinMaxLocNode() override;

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

private:
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void invalidateOutputs();

    QWidget *widget_ = nullptr;
    QLabel *status_ = nullptr;
    PythonWorkerProcess process_;
    QImage srcImage_;
    QImage maskImage_;
    double minValue_ = 0.0;
    double maxValue_ = 0.0;
    QPointF minLocation_;
    QPointF maxLocation_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool outputIsValid_ = false;
    bool requestSuperseded_ = false;
};
