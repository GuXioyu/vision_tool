#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QWidget;

class CopyMakeBorderNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    CopyMakeBorderNode();
    ~CopyMakeBorderNode() override;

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
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void invalidateOutput();
    void setStatus(const QString &text);

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QSpinBox *top_ = nullptr;
    QSpinBox *bottom_ = nullptr;
    QSpinBox *left_ = nullptr;
    QSpinBox *right_ = nullptr;
    QComboBox *borderType_ = nullptr;
    QCheckBox *isolated_ = nullptr;
    QSpinBox *valueBlue_ = nullptr;
    QSpinBox *valueGreen_ = nullptr;
    QSpinBox *valueRed_ = nullptr;
    QSpinBox *valueAlpha_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;
    QImage inputImage_;
    QImage destinationImage_;
    QImage outputImage_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
    bool inputIsVideoFrame_ = false;
};
