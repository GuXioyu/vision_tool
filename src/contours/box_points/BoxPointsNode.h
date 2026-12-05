#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QPointF>
#include "PythonProcessEnvironment.h"
#include <QVector>

class QLabel;
class QWidget;

class BoxPointsNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    BoxPointsNode();
    ~BoxPointsNode() override;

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

    QWidget *widget_ = nullptr;
    QLabel *status_ = nullptr;
    PythonWorkerProcess process_;
    QPointF center_;
    double width_ = 0.0;
    double height_ = 0.0;
    double angle_ = 0.0;
    QVector<QPointF> outputPoints_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool hasInputs_[4] = {};
    bool outputIsValid_ = false;
    bool requestSuperseded_ = false;
};
