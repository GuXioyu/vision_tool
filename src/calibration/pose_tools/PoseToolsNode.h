#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QJsonObject>
#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QVector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;

class PoseToolsNode : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    PoseToolsNode();
    ~PoseToolsNode() override;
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
    enum class Operation { Solve, Ransac, Rodrigues, Project, DrawAxes };
    explicit PoseToolsNode(Operation operation);

private:
    enum class Data { List, Points, CameraMatrix, Distortion, Boolean, Image };
    struct Port {
        const char *key;
        const char *caption;
        Data data;
    };

    const QVector<Port> &ports(QtNodes::PortType type) const;
    void requestProcessing();
    void queueProcessing(bool newVideoFrame);
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void publishResult(const QByteArray &output, const QByteArray &error,
                       int exitCode, QProcess::ExitStatus exitStatus);

    const Operation operation_;
    QVector<Port> inputs_;
    QVector<Port> outputs_;
    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *status_ = nullptr;
    QLabel *preview_ = nullptr;
    QLineEdit *cameraMatrix_ = nullptr;
    QLineEdit *distortion_ = nullptr;
    QLineEdit *imagePoints_ = nullptr;
    QComboBox *method_ = nullptr;
    QSpinBox *iterations_ = nullptr;
    QDoubleSpinBox *reprojectionError_ = nullptr;
    QDoubleSpinBox *confidence_ = nullptr;
    QDoubleSpinBox *length_ = nullptr;
    QSpinBox *thickness_ = nullptr;
    QJsonObject values_;
    QJsonObject result_;
    QImage inputImage_;
    QImage outputImage_;
    PythonWorkerProcess process_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool superseded_ = false;
};

class SolvePnPRansacNode final : public PoseToolsNode
{
public:
    SolvePnPRansacNode();
    static QString Name();
    QString name() const override;
};

class RodriguesNode final : public PoseToolsNode
{
public:
    RodriguesNode();
    static QString Name();
    QString name() const override;
};

class ProjectPointsNode final : public PoseToolsNode
{
public:
    ProjectPointsNode();
    static QString Name();
    QString name() const override;
};

class DrawFrameAxesNode final : public PoseToolsNode
{
public:
    DrawFrameAxesNode();
    static QString Name();
    QString name() const override;
};
