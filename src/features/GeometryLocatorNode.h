#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QByteArray>
#include <QImage>
#include <QPointF>
#include "PythonProcessEnvironment.h"
#include <QVector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QWidget;

class LocatorCornersData final : public QtNodes::NodeData
{
public:
    explicit LocatorCornersData(QVector<QPointF> corners = {});

    QtNodes::NodeDataType type() const override;
    const QVector<QPointF> &corners() const;

private:
    QVector<QPointF> corners_;
};

class LocatorScoreData final : public QtNodes::NodeData
{
public:
    explicit LocatorScoreData(double score = 0.0);

    QtNodes::NodeDataType type() const override;
    double score() const;

private:
    double score_;
};

class GeometryLocatorNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    GeometryLocatorNode();
    ~GeometryLocatorNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    QString portCaption(QtNodes::PortType portType, QtNodes::PortIndex portIndex) const override;
    bool portCaptionVisible(QtNodes::PortType portType,
                            QtNodes::PortIndex portIndex) const override;
    unsigned int nPorts(QtNodes::PortType portType) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data,
                   QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;

private:
    enum class OutputPort {
        Corners,
        Score,
        MatchImage,
        RectifiedImage,
    };

    void updateMethod();
    void updateOutputPorts();
    void requestMatching();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void updateOutputs(bool matched, double score, const QVector<QPointF> &corners);
    void invalidateOutputs();
    void setStatus(const QString &text);

    QWidget *widget_ = nullptr;
    QComboBox *method_ = nullptr;
    QComboBox *visualization_ = nullptr;
    QDoubleSpinBox *threshold_ = nullptr;
    QCheckBox *showCorners_ = nullptr;
    QCheckBox *showScore_ = nullptr;
    QCheckBox *showRectified_ = nullptr;
    QLabel *status_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;

    QImage image_;
    QImage template_;
    QImage matchImage_;
    QImage rectifiedImage_;
    QVector<OutputPort> outputPorts_;
    QVector<QPointF> corners_;
    double score_ = 0.0;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
};
