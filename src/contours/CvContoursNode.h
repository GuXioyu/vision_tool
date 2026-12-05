#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPoint>
#include "PythonProcessEnvironment.h"
#include <QVector>

#include <memory>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QSlider;
class QWidget;

class ContoursData final : public QtNodes::NodeData
{
public:
    explicit ContoursData(QVector<QVector<QPoint>> contours = {}, QImage sourceImage = {});

    QtNodes::NodeDataType type() const override;
    const QVector<QVector<QPoint>> &contours() const;
    const QImage &sourceImage() const;

private:
    QVector<QVector<QPoint>> contours_;
    QImage sourceImage_;
};

class ContourHierarchyData final : public QtNodes::NodeData
{
public:
    explicit ContourHierarchyData(QVector<QVector<int>> hierarchy = {});

    QtNodes::NodeDataType type() const override;
    const QVector<QVector<int>> &hierarchy() const;

private:
    QVector<QVector<int>> hierarchy_;
};

class FindContoursNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    FindContoursNode();
    ~FindContoursNode() override;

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
    const QImage &resultPreview() const;

Q_SIGNALS:
    void previewChanged();

private:
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void invalidateOutputs();
    void updatePreview();

    QWidget *widget_ = nullptr;
    QComboBox *mode_ = nullptr;
    QComboBox *method_ = nullptr;
    QSpinBox *threshold_ = nullptr;
    QSlider *thresholdSlider_ = nullptr;
    QLabel *thresholdValue_ = nullptr;
    QPushButton *preview_ = nullptr;
    QPushButton *toggleOverlay_ = nullptr;
    QLabel *status_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;
    QImage inputImage_;
    QImage overlayImage_;
    QVector<QVector<QPoint>> contours_;
    QVector<QVector<int>> hierarchy_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
    bool hasOutput_ = false;
    bool showOverlay_ = true;
};

class ApproxPolyDPNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    ApproxPolyDPNode();
    ~ApproxPolyDPNode() override;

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
    QImage resultPreview() const;

private:
    void requestProcessing();
    void startProcess();
    void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void processError(QProcess::ProcessError error);
    void invalidateOutput();

    QWidget *widget_ = nullptr;
    QDoubleSpinBox *epsilon_ = nullptr;
    QSlider *epsilonSlider_ = nullptr;
    QLabel *epsilonValue_ = nullptr;
    QComboBox *closed_ = nullptr;
    QLabel *status_ = nullptr;
    PythonWorkerProcess *process_ = nullptr;
    QVector<QVector<QPoint>> inputContours_;
    QImage sourceImage_;
    QVector<QVector<QPoint>> polygons_;
    QByteArray pendingRequest_;
    QByteArray runningRequest_;
    bool pendingRun_ = false;
    bool hasInput_ = false;
    bool hasOutput_ = false;
};
