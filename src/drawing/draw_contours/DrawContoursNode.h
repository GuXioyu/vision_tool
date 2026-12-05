#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QVector>

class QCheckBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QWidget;

class DrawContoursNode : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    DrawContoursNode();
    ~DrawContoursNode() override;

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

protected:
    explicit DrawContoursNode(bool drawPolylines);

private:
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void updateColorButton();

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QCheckBox *isClosed_ = nullptr;
    QSpinBox *thickness_ = nullptr;
    QPushButton *colorButton_ = nullptr;
    QColor color_ = Qt::green;
    PythonWorkerProcess process_;
    QImage inputImage_;
    QImage outputImage_;
    QVector<QVector<QPoint>> contours_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool hasContoursInput_ = false;
    bool requestSuperseded_ = false;
};
