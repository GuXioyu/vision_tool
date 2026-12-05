#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QColor>
#include <QImage>
#include <QPointer>
#include "PythonProcessEnvironment.h"
#include <QRect>

#include <array>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QWidget;

class FloodFillRectData final : public QtNodes::NodeData
{
public:
    explicit FloodFillRectData(QRect rect = {}) : rect_(rect) {}
    QtNodes::NodeDataType type() const override
    {
        return {QStringLiteral("flood_fill_rect"), QStringLiteral("Bounding rectangle")};
    }
    QRect rect() const { return rect_; }

private:
    QRect rect_;
};

class FloodFillNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    FloodFillNode();
    ~FloodFillNode() override;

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
    void setStatus(const QString &message, QtNodes::NodeProcessingStatus status);
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void updateColorButton();

    QWidget *widget_ = nullptr;
    QPointer<QWidget> propertyWidget_;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QSpinBox *seedX_ = nullptr;
    QSpinBox *seedY_ = nullptr;
    QSpinBox *loDiff_ = nullptr;
    QSpinBox *upDiff_ = nullptr;
    QComboBox *connectivity_ = nullptr;
    QPushButton *colorButton_ = nullptr;
    QColor color_ = Qt::green;
    PythonWorkerProcess process_;
    QImage inputImage_;
    std::array<std::shared_ptr<QtNodes::NodeData>, 5> outputs_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool requestSuperseded_ = false;
};
