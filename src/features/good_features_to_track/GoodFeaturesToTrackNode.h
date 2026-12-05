#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QVector>
#include <QPointF>

class QDoubleSpinBox;
class QLabel;
class QSpinBox;
class QWidget;

class GoodFeaturesToTrackNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    GoodFeaturesToTrackNode();
    ~GoodFeaturesToTrackNode() override;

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
    QSpinBox *maxCorners_ = nullptr;
    QDoubleSpinBox *qualityLevel_ = nullptr;
    QDoubleSpinBox *minDistance_ = nullptr;
    PythonWorkerProcess process_;
    QImage inputImages_[2];
    QVector<QPointF> outputCorners_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool outputIsValid_ = false;
    bool requestSuperseded_ = false;
};
