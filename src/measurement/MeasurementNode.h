#pragma once

#include <QtNodes/NodeDelegateModel>

#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QVector>

#include <array>
#include <memory>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QWidget;

class PointData final : public QtNodes::NodeData
{
public:
    explicit PointData(QPointF point = {});

    QtNodes::NodeDataType type() const override;
    QPointF point() const;

private:
    QPointF point_;
};

class ContourData final : public QtNodes::NodeData
{
public:
    explicit ContourData(QVector<QPoint> points = {});

    QtNodes::NodeDataType type() const override;
    const QVector<QPoint> &points() const;

private:
    QVector<QPoint> points_;
};

class MeasurementValueData final : public QtNodes::NodeData
{
public:
    explicit MeasurementValueData(double value = 0.0);

    QtNodes::NodeDataType type() const override;
    double value() const;

private:
    double value_;
};

class MeasurementNode final : public QtNodes::NodeDelegateModel
{
    Q_OBJECT

public:
    MeasurementNode();
    ~MeasurementNode() override;

    static QString Name();
    QString caption() const override;
    QString name() const override;
    QString portCaption(QtNodes::PortType portType,
                        QtNodes::PortIndex portIndex) const override;
    bool portCaptionVisible(QtNodes::PortType portType,
                            QtNodes::PortIndex portIndex) const override;
    unsigned int nPorts(QtNodes::PortType portType) const override;
    QtNodes::NodeDataType dataType(QtNodes::PortType portType,
                                   QtNodes::PortIndex portIndex) const override;
    std::shared_ptr<QtNodes::NodeData> outData(QtNodes::PortIndex port) override;
    void setInData(std::shared_ptr<QtNodes::NodeData> data,
                   QtNodes::PortIndex port) override;
    QWidget *embeddedWidget() override;

private:
    enum class OutputPort {
        DistancePx,
        DistanceMm,
        DistanceCm,
        WidthPx,
        WidthMm,
        WidthCm,
        HeightPx,
        HeightMm,
        HeightCm,
        DiameterPx,
        DiameterMm,
        DiameterCm,
    };

    void updateMode();
    void updateOutputPorts();
    void updatePointPreview();
    void setManualPoint(int pointIndex, const QPointF &point);
    void requestMeasurement();
    void invalidateOutputs();
    void setStatus(const QString &text);

    QWidget *widget_ = nullptr;
    QLabel *preview_ = nullptr;
    QLabel *status_ = nullptr;
    QComboBox *mode_ = nullptr;
    QComboBox *activePoint_ = nullptr;
    std::array<QDoubleSpinBox *, 2> pointX_ = {};
    std::array<QDoubleSpinBox *, 2> pointY_ = {};
    QDoubleSpinBox *mmPerPixel_ = nullptr;
    std::array<QCheckBox *, 12> outputChecks_ = {};

    QImage image_;
    std::array<std::shared_ptr<PointData>, 2> connectedPoints_ = {};
    std::shared_ptr<ContourData> contour_;
    QVector<OutputPort> outputPorts_;
    QVector<double> outputValues_;
    QVector<bool> outputIsValid_;
};
