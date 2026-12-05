#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QJsonValue>
#include <QPointer>
#include "PythonProcessEnvironment.h"

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;

class DnnToolsNode : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    DnnToolsNode();
    ~DnnToolsNode() override;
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
    explicit DnnToolsNode(bool nms);

private:
    void requestProcessing();
    void queueProcessing(bool newVideoFrame);
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);

    const bool nms_;
    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *status_ = nullptr;
    QLineEdit *model_ = nullptr;
    QSpinBox *width_ = nullptr;
    QSpinBox *height_ = nullptr;
    QLineEdit *mean_ = nullptr;
    QDoubleSpinBox *scale_ = nullptr;
    QCheckBox *swap_ = nullptr;
    QLineEdit *outputName_ = nullptr;
    QDoubleSpinBox *score_ = nullptr;
    QDoubleSpinBox *iou_ = nullptr;
    QImage image_;
    bool videoInput_ = false;
    QJsonValue boxes_;
    std::shared_ptr<QtNodes::NodeData> output_;
    PythonWorkerProcess process_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool superseded_ = false;
};

class DnnNmsNode final : public DnnToolsNode
{
public:
    DnnNmsNode();
    static QString Name();
    QString name() const override;
};
