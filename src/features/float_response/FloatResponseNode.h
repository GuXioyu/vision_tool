#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QJsonObject>
#include <QPointer>
#include "PythonProcessEnvironment.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QStackedWidget;

class FloatResponseData final : public QtNodes::NodeData
{
public:
    explicit FloatResponseData(QJsonObject payload = {});
    QtNodes::NodeDataType type() const override;
    const QJsonObject &payload() const;

private:
    QJsonObject payload_;
};

class FloatResponseNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    FloatResponseNode();
    ~FloatResponseNode() override;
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

private:
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *status_ = nullptr;
    QComboBox *mode_ = nullptr;
    QComboBox *axis_ = nullptr;
    QLineEdit *kernel_ = nullptr;
    QSpinBox *blockSize_ = nullptr;
    QDoubleSpinBox *k_ = nullptr;
    QImage input_;
    QImage preview_;
    QJsonObject response_;
    PythonWorkerProcess process_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool superseded_ = false;
};
