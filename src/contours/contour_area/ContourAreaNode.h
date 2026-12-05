#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QJsonObject>
#include <QPointF>
#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QVector>
#include <QPoint>

#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QWidget;

class ContourMomentsData final : public QtNodes::NodeData
{
public:
    explicit ContourMomentsData(QJsonObject moments = {});
    QtNodes::NodeDataType type() const override;
    const QJsonObject &moments() const;

private:
    QJsonObject moments_;
};

class ContourAreaNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    ContourAreaNode();
    ~ContourAreaNode() override;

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
    QCheckBox *oriented_ = nullptr;
    PythonWorkerProcess process_;
    QVector<QVector<QPoint>> contours_;
    double outputArea_ = 0.0;
    std::optional<QPointF> centroid_;
    QJsonObject moments_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool hasContoursInput_ = false;
    bool outputIsValid_ = false;
    bool requestSuperseded_ = false;
};
