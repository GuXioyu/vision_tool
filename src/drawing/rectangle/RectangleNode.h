#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QColor>
#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"

class QLabel;
class QPushButton;
class QSpinBox;
class QWidget;

class RectangleNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    RectangleNode();
    ~RectangleNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    QJsonObject save() const override;
    void load(const QJsonObject &state) override;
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
    void updateColorButton();

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QSpinBox *coordinates_[4] = {};
    QSpinBox *thickness_ = nullptr;
    QPushButton *colorButton_ = nullptr;
    QColor color_ = Qt::green;
    PythonWorkerProcess process_;
    QImage inputImage_;
    QImage outputImage_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool requestSuperseded_ = false;
};
