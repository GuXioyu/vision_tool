#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"

class QLabel;
class QSpinBox;
class QWidget;

class HoughLinesPNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    HoughLinesPNode();
    ~HoughLinesPNode() override;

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
    QSpinBox *threshold_ = nullptr;
    QSpinBox *minLineLength_ = nullptr;
    QSpinBox *maxLineGap_ = nullptr;
    PythonWorkerProcess process_;
    QImage inputImage_;
    std::shared_ptr<QtNodes::NodeData> output_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool superseded_ = false;
};
