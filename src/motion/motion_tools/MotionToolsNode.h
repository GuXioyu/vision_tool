#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QJsonArray>
#include <QPointer>
#include <QProcess>

#include <array>
#include <memory>

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QSpinBox;

class MotionToolsNode : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    MotionToolsNode();
    ~MotionToolsNode() override;

    static QString Name();
    QString name() const override;
    QString caption() const override;
    QString portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    bool portCaptionVisible(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    unsigned int nPorts(QtNodes::PortType type) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType type, QtNodes::PortIndex port) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port) override;
    void inputConnectionDeleted(const QtNodes::ConnectionId &connection) override;
    QWidget *embeddedWidget() override;
    QWidget *propertyWidget();
    void restorePropertyWidget();

protected:
    enum class Operation { Farneback, Lk, Mog2 };
    explicit MotionToolsNode(Operation operation);

private:
    void requestProcessing(bool invalidate);
    void dispatch();
    void readResponse();
    void clearOutputs();
    void workerFailed(const QString &detail);

    const Operation operation_;
    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QSpinBox *window_ = nullptr;
    QSpinBox *levels_ = nullptr;
    QSpinBox *history_ = nullptr;
    QDoubleSpinBox *variance_ = nullptr;
    QDoubleSpinBox *learningRate_ = nullptr;
    QCheckBox *detectShadows_ = nullptr;
    std::array<QImage, 2> images_;
    QJsonArray points_;
    bool previousIsVideo_ = false;
    bool hasPoints_ = false;
    std::array<std::shared_ptr<QtNodes::NodeData>, 3> outputs_;
    QProcess process_;
    QByteArray error_;
    quint64 revision_ = 0;
    quint64 runningRevision_ = 0;
    bool pending_ = false;
    bool busy_ = false;
    bool resetModel_ = false;
};

class PyramidLkNode final : public MotionToolsNode
{
public:
    PyramidLkNode();
    static QString Name();
    QString name() const override;
};

class Mog2Node final : public MotionToolsNode
{
public:
    Mog2Node();
    static QString Name();
    QString name() const override;
};
