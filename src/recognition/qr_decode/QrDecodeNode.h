#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include "PythonProcessEnvironment.h"
#include <QVector>

#include <array>

class QLabel;
class QJsonObject;
class QWidget;

class QrCodeImagesData final : public QtNodes::NodeData
{
public:
    explicit QrCodeImagesData(QVector<QImage> images = {});
    QtNodes::NodeDataType type() const override;
    const QVector<QImage> &images() const;

private:
    QVector<QImage> images_;
};

class QrDecodeNode : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    QrDecodeNode();
    ~QrDecodeNode() override;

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

protected:
    explicit QrDecodeNode(bool multi);

private:
    void setStatus(const QString &message, QtNodes::NodeProcessingStatus status);
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    bool publishMultiResult(const QJsonObject &result);

    const bool multi_;
    QWidget *widget_ = nullptr;
    QLabel *status_ = nullptr;
    PythonWorkerProcess process_;
    std::array<std::shared_ptr<QtNodes::NodeData>, 3> outputs_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool superseded_ = false;
};

class QrDecodeMultiNode final : public QrDecodeNode
{
public:
    QrDecodeMultiNode();
    static QString Name();
    QString name() const override;
};
