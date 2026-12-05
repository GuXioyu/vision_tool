#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QJsonObject>
#include <QPointer>
#include "PythonProcessEnvironment.h"

#include <array>

class QComboBox;
class QLabel;
class QSpinBox;

class SegmentationLabelsData final : public QtNodes::NodeData
{
public:
    explicit SegmentationLabelsData(QJsonObject labels = {});
    QtNodes::NodeDataType type() const override;
    const QJsonObject &labels() const;

private:
    QJsonObject labels_;
};

class SegmentationToolsNode : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    ~SegmentationToolsNode() override;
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
    enum class Operation { Components, GrabCut, Watershed };
    explicit SegmentationToolsNode(Operation operation);

private:
    void requestProcessing();
    void requestProcessing(bool newVideoFrame);
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void publish();

    Operation operation_;
    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *status_ = nullptr;
    QLabel *preview_ = nullptr;
    QComboBox *connectivity_ = nullptr;
    QSpinBox *x_ = nullptr;
    QSpinBox *y_ = nullptr;
    QSpinBox *width_ = nullptr;
    QSpinBox *height_ = nullptr;
    QSpinBox *iterations_ = nullptr;
    QImage input_;
    QImage markerImage_;
    QJsonObject markers_;
    std::array<std::shared_ptr<QtNodes::NodeData>, 5> outputs_;
    PythonWorkerProcess process_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool superseded_ = false;
};

class ConnectedComponentsNode final : public SegmentationToolsNode
{
public:
    ConnectedComponentsNode();
    static QString Name();
};

class GrabCutNode final : public SegmentationToolsNode
{
public:
    GrabCutNode();
    static QString Name();
};

class WatershedNode final : public SegmentationToolsNode
{
public:
    WatershedNode();
    static QString Name();
};
