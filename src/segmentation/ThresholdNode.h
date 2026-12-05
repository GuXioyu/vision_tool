#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QWidget;

class ThresholdNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    ThresholdNode();
    ~ThresholdNode() override;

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
    QWidget *propertyWidget();
    void restorePropertyWidget();

private:
    void updateParameterVisibility();
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void invalidateOutput();
    void setStatus(const QString &text);

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QWidget *globalParameters_ = nullptr;
    QWidget *adaptiveParameters_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QComboBox *mode_ = nullptr;
    QComboBox *thresholdType_ = nullptr;
    QComboBox *automaticMethod_ = nullptr;
    QComboBox *adaptiveMethod_ = nullptr;
    QSpinBox *threshold_ = nullptr;
    QSpinBox *maxValue_ = nullptr;
    QSpinBox *blockSize_ = nullptr;
    QDoubleSpinBox *adaptiveConstant_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;
    QImage inputImage_;
    QImage outputImage_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
    bool inputIsVideoFrame_ = false;
};
