#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointF>
#include <QProcess>
#include <QStringList>
#include <QVector>

class QCheckBox;
class QLabel;
class QPushButton;
class QWidget;

class OcrTextsData final : public QtNodes::NodeData
{
public:
    explicit OcrTextsData(QStringList texts = {});

    QtNodes::NodeDataType type() const override;
    const QStringList &texts() const;

private:
    QStringList texts_;
};

class OcrBoxesData final : public QtNodes::NodeData
{
public:
    explicit OcrBoxesData(QVector<QVector<QPointF>> boxes = {});

    QtNodes::NodeDataType type() const override;
    const QVector<QVector<QPointF>> &boxes() const;

private:
    QVector<QVector<QPointF>> boxes_;
};

class OcrScoresData final : public QtNodes::NodeData
{
public:
    explicit OcrScoresData(QVector<double> scores = {});

    QtNodes::NodeDataType type() const override;
    const QVector<double> &scores() const;

private:
    QVector<double> scores_;
};

class OcrNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    OcrNode();
    ~OcrNode() override;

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
        Texts,
        Boxes,
        Scores,
    };

    void updateOutputPorts();
    void requestOcr();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void invalidateOutputs();
    void setStatus(const QString &text);

    QWidget *widget_ = nullptr;
    QCheckBox *showTexts_ = nullptr;
    QCheckBox *showBoxes_ = nullptr;
    QCheckBox *showScores_ = nullptr;
    QLabel *status_ = nullptr;
    QProcess *process_ = nullptr;

    QImage image_;
    QVector<OutputPort> outputPorts_;
    QStringList texts_;
    QVector<QVector<QPointF>> boxes_;
    QVector<double> scores_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
};
