#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"

#include <array>

class QLabel;
class QDoubleSpinBox;
class QSpinBox;
class QWidget;

class CLAHENode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    CLAHENode();
    ~CLAHENode() override;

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
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QDoubleSpinBox *clipLimit_ = nullptr;
    QSpinBox *gridColumns_ = nullptr;
    QSpinBox *gridRows_ = nullptr;
    PythonWorkerProcess process_;
    std::array<QImage, 2> inputImages_;
    QImage outputImage_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool requestSuperseded_ = false;
};
