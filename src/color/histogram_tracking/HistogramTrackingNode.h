#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QJsonArray>
#include <QList>
#include <QPointer>
#include "PythonProcessEnvironment.h"

class QComboBox;
class QLabel;
class QSpinBox;

class HistogramTrackingNode : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    HistogramTrackingNode();
    ~HistogramTrackingNode() override;
    static QString Name();
    QString name() const override;
    QString caption() const override;
    QString portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    bool portCaptionVisible(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    unsigned int nPorts(QtNodes::PortType type) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;
    QWidget *propertyWidget();
    void restorePropertyWidget();

protected:
    enum class Operation { Histogram, BackProject, CamShift, Circles };
    explicit HistogramTrackingNode(Operation operation);

private:
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);

    const Operation operation_;
    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *status_ = nullptr;
    QLabel *preview_ = nullptr;
    QComboBox *channel_ = nullptr;
    QList<QSpinBox *> params_;
    QImage image_;
    QImage outputImage_;
    QJsonArray histogram_;
    QJsonArray trackingWindow_;
    QJsonArray outputValues_;
    bool hasValues_ = false;
    bool videoInput_ = false;
    bool hasTrackingWindow_ = false;
    PythonWorkerProcess process_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool superseded_ = false;
};

class BackProjectNode final : public HistogramTrackingNode
{
public:
    BackProjectNode();
    static QString Name();
    QString name() const override;
};

class CamShiftNode final : public HistogramTrackingNode
{
public:
    CamShiftNode();
    static QString Name();
    QString name() const override;
};

class HoughCirclesNode final : public HistogramTrackingNode
{
public:
    HoughCirclesNode();
    static QString Name();
    QString name() const override;
};
