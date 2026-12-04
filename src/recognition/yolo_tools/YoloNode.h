#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPointer>
#include <QProcess>

#include <array>
#include <memory>

class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;

class YoloNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    YoloNode();
    ~YoloNode() override;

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
    void requestProcessing(bool invalidate);
    void dispatch();
    void readResponse();
    void clearOutputs();
    void workerFailed(const QString &detail);

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QLineEdit *model_ = nullptr;
    QDoubleSpinBox *confidence_ = nullptr;
    QSpinBox *imageSize_ = nullptr;
    QImage image_;
    std::array<std::shared_ptr<QtNodes::NodeData>, 3> outputs_;
    QProcess worker_;
    QByteArray workerError_;
    quint64 revision_ = 0;
    quint64 runningRevision_ = 0;
    bool pending_ = false;
    bool busy_ = false;
};
