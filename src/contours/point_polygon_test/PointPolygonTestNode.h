#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QVector>
#include <QPoint>
#include <QPointF>

class QCheckBox;
class QComboBox;
class QLabel;
class QWidget;

class PointPolygonTestNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    PointPolygonTestNode();
    ~PointPolygonTestNode() override;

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
    QComboBox *contourIndex_ = nullptr;
    QCheckBox *measureDistance_ = nullptr;
    PythonWorkerProcess process_;
    QVector<QVector<QPoint>> contours_;
    QPointF point_;
    double outputResult_ = 0.0;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool hasContoursInput_ = false;
    bool hasPointInput_ = false;
    bool outputIsValid_ = false;
    bool requestSuperseded_ = false;
};
