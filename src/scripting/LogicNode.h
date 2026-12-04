#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QByteArray>
#include <QJsonValue>
#include <QProcess>
#include <QString>
#include <QVector>

#include <memory>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTimer;
class QWidget;

class LogicValueData final : public QtNodes::NodeData
{
public:
    LogicValueData(QString type, QJsonValue value);

    QtNodes::NodeDataType type() const override;
    QString valueType() const;
    QJsonValue value() const;

private:
    QString type_;
    QJsonValue value_;
};

class LogicNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    LogicNode();
    ~LogicNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    QJsonObject save() const override;
    void load(const QJsonObject &state) override;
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
    void inputConnectionDeleted(const QtNodes::ConnectionId &connection) override;

    void setInputName(QtNodes::PortIndex port, const QString &name);

Q_SIGNALS:
    void outputNameChanged(QtNodes::PortIndex port, const QString &name);

private:
    struct Output {
        QLineEdit *name = nullptr;
        QComboBox *type = nullptr;
    };

    void requestEvaluation();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void appendInputPort();
    void appendOutputPort();
    void removeLastInputPort();
    void removeOutputPort(int index);
    void invalidateOutputs();
    void setStatus(const QString &text);

    QWidget *widget_ = nullptr;
    class QVBoxLayout *inputLayout_ = nullptr;
    class QVBoxLayout *outputLayout_ = nullptr;
    QPlainTextEdit *code_ = nullptr;
    QLabel *status_ = nullptr;
    QVector<QLabel *> inputLabels_;
    QVector<std::shared_ptr<QtNodes::NodeData>> inputs_;
    QVector<Output> outputs_;
    QVector<std::shared_ptr<LogicValueData>> outputValues_;
    QVector<bool> outputIsValid_;
    QProcess *process_ = nullptr;
    QTimer *evaluationTimer_ = nullptr;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
    bool requiresRun_ = false;
};
