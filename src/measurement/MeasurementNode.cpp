#include <Python.h>

#include "measurement/MeasurementNode.h"

#include "contours/CvContoursNode.h"
#include "media/MediaNodes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QDir>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygon>
#include <QPushButton>
#include <QStringList>
#include <QVBoxLayout>

#include <cmath>
#include <functional>
#include <string>
#include <utility>

namespace {

const std::array<QString, 12> outputNames = {
    QStringLiteral("distance_px"),
    QStringLiteral("distance_mm"),
    QStringLiteral("distance_cm"),
    QStringLiteral("width_px"),
    QStringLiteral("width_mm"),
    QStringLiteral("width_cm"),
    QStringLiteral("height_px"),
    QStringLiteral("height_mm"),
    QStringLiteral("height_cm"),
    QStringLiteral("diameter_px"),
    QStringLiteral("diameter_mm"),
    QStringLiteral("diameter_cm"),
};

const std::array<QString, 12> outputLabels = {
    QStringLiteral("点距 px"),
    QStringLiteral("点距 mm"),
    QStringLiteral("点距 cm"),
    QStringLiteral("轮廓宽 px"),
    QStringLiteral("轮廓宽 mm"),
    QStringLiteral("轮廓宽 cm"),
    QStringLiteral("轮廓高 px"),
    QStringLiteral("轮廓高 mm"),
    QStringLiteral("轮廓高 cm"),
    QStringLiteral("外接圆直径 px"),
    QStringLiteral("外接圆直径 mm"),
    QStringLiteral("外接圆直径 cm"),
};

class ClickableImagePreview final : public QLabel
{
public:
    using ClickHandler = std::function<void(QPointF)>;

    explicit ClickableImagePreview(QWidget *parent = nullptr)
        : QLabel(parent)
    {
        setAlignment(Qt::AlignCenter);
        setMinimumSize(240, 160);
        setStyleSheet(QStringLiteral("background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px;"));
    }

    void setImage(const QImage &image,
                  const QPointF &pointA,
                  bool hasPointA,
                  const QPointF &pointB,
                  bool hasPointB)
    {
        image_ = image;
        pointA_ = pointA;
        pointB_ = pointB;
        hasPointA_ = hasPointA;
        hasPointB_ = hasPointB;
        update();
    }

    void setClickHandler(ClickHandler handler)
    {
        clickHandler_ = std::move(handler);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(QStringLiteral("#F2F4F8")));
        if (image_.isNull()) {
            painter.setPen(QColor(QStringLiteral("#6E7482")));
            painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("等待图像"));
            return;
        }

        const QRectF target = imageRect();
        painter.drawImage(target, image_);
        drawPoint(painter, target, pointA_, hasPointA_, QColor(QStringLiteral("#e84e4e")), "A");
        drawPoint(painter, target, pointB_, hasPointB_, QColor(QStringLiteral("#43bd83")), "B");
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (!image_.isNull() && event->button() == Qt::LeftButton) {
            const QRectF target = imageRect();
            const QPointF click = event->position();
            if (target.contains(click) && clickHandler_) {
                const QPointF relative = click - target.topLeft();
                const qreal x = relative.x() / target.width() * (image_.width() - 1);
                const qreal y = relative.y() / target.height() * (image_.height() - 1);
                clickHandler_(QPointF(x, y));
                event->accept();
                return;
            }
        }
        QLabel::mousePressEvent(event);
    }

private:
    QRectF imageRect() const
    {
        const QSizeF fittedSize = image_.size().scaled(size(), Qt::KeepAspectRatio);
        const qreal left = (width() - fittedSize.width()) / 2.0;
        const qreal top = (height() - fittedSize.height()) / 2.0;
        return QRectF(left, top, fittedSize.width(), fittedSize.height());
    }

    void drawPoint(QPainter &painter,
                   const QRectF &target,
                   const QPointF &point,
                   bool isVisible,
                   const QColor &color,
                   const QString &label)
    {
        if (!isVisible) {
            return;
        }

        const qreal imageX = image_.width() > 1 ? point.x() / (image_.width() - 1) : 0.0;
        const qreal imageY = image_.height() > 1 ? point.y() / (image_.height() - 1) : 0.0;
        const qreal x = target.left() + imageX * target.width();
        const qreal y = target.top() + imageY * target.height();
        painter.setPen(QPen(color, 2));
        painter.setBrush(color);
        painter.drawEllipse(QPointF(x, y), 4, 4);
        painter.drawText(QPointF(x + 6, y - 6), label);
    }

    QImage image_;
    QPointF pointA_;
    QPointF pointB_;
    ClickHandler clickHandler_;
    bool hasPointA_ = false;
    bool hasPointB_ = false;
};

class PythonObject final
{
public:
    explicit PythonObject(PyObject *object = nullptr)
        : object_(object)
    {}

    ~PythonObject()
    {
        Py_XDECREF(object_);
    }

    PythonObject(const PythonObject &) = delete;
    PythonObject &operator=(const PythonObject &) = delete;

    PyObject *get() const
    {
        return object_;
    }

private:
    PyObject *object_;
};

class PythonGilLock final
{
public:
    PythonGilLock()
        : state_(PyGILState_Ensure())
    {}

    ~PythonGilLock()
    {
        PyGILState_Release(state_);
    }

private:
    PyGILState_STATE state_;
};

QString pythonErrorMessage()
{
    if (!PyErr_Occurred()) {
        return QStringLiteral("Python 调用失败");
    }

    PyObject *type = nullptr;
    PyObject *value = nullptr;
    PyObject *traceback = nullptr;
    PyErr_Fetch(&type, &value, &traceback);
    PythonObject errorValue(value);
    PythonObject errorText(value ? PyObject_Str(value) : nullptr);
    const char *text = errorText.get() ? PyUnicode_AsUTF8(errorText.get()) : nullptr;
    const QString message = text ? QString::fromUtf8(text) : QStringLiteral("Python 调用失败");
    Py_XDECREF(type);
    Py_XDECREF(traceback);
    return message;
}

bool initializePython(QString &error)
{
    if (!Py_IsInitialized()) {
        const QString appDirectory = QCoreApplication::applicationDirPath();
        const QString runtimeDirectory = appDirectory + QStringLiteral("/python_runtime");
        const QStringList modulePaths = {
            runtimeDirectory + QStringLiteral("/python313.zip"),
            runtimeDirectory + QStringLiteral("/DLLs"),
            appDirectory + QStringLiteral("/python_packages"),
            appDirectory,
        };

        PyConfig config;
        PyConfig_InitIsolatedConfig(&config);
        config.module_search_paths_set = 1;
        config.site_import = 0;
        config.write_bytecode = 0;
        config.use_environment = 0;

        const std::wstring pythonHome = QDir::toNativeSeparators(runtimeDirectory).toStdWString();
        PyStatus status = PyConfig_SetString(&config, &config.home, pythonHome.c_str());
        for (const QString &modulePath : modulePaths) {
            if (PyStatus_Exception(status)) {
                break;
            }
            const std::wstring pythonModulePath =
                QDir::toNativeSeparators(modulePath).toStdWString();
            status = PyWideStringList_Append(&config.module_search_paths,
                                             pythonModulePath.c_str());
        }

        if (!PyStatus_Exception(status)) {
            status = Py_InitializeFromConfig(&config);
        }
        if (PyStatus_Exception(status)) {
            error = QString::fromUtf8(status.err_msg ? status.err_msg : "Python initialization failed");
            PyConfig_Clear(&config);
            return false;
        }
        PyConfig_Clear(&config);
    }

    if (!Py_IsInitialized()) {
        error = QStringLiteral("无法初始化嵌入式 Python");
        return false;
    }

    return true;
}

PyObject *makeContourList(const QVector<QPoint> &points)
{
    PythonObject list(PyList_New(points.size()));
    if (!list.get()) {
        return nullptr;
    }

    for (int index = 0; index < points.size(); ++index) {
        const QPoint point = points.at(index);
        PyObject *tuple = Py_BuildValue("(ii)", point.x(), point.y());
        if (!tuple) {
            return nullptr;
        }
        PyList_SET_ITEM(list.get(), index, tuple);
    }

    return Py_NewRef(list.get());
}

bool runMeasurement(const QPointF &pointA,
                    const QPointF &pointB,
                    const QVector<QPoint> &contourPoints,
                    bool hasContour,
                    double mmPerPixel,
                    const std::array<QString, 12> &names,
                    QVector<double> &values,
                    QVector<bool> &isValid,
                    QString &error)
{
    if (!initializePython(error)) {
        return false;
    }

    PythonGilLock gilLock;
    PythonObject module(PyImport_ImportModule("measurement.geometry_measurement"));
    PythonObject function(module.get() ? PyObject_GetAttrString(
                                            module.get(), "calculate_measurements")
                                      : nullptr);
    PythonObject pointATuple(Py_BuildValue("(dd)", pointA.x(), pointA.y()));
    PythonObject pointBTuple(Py_BuildValue("(dd)", pointB.x(), pointB.y()));
    PythonObject contourList(makeContourList(hasContour ? contourPoints : QVector<QPoint>()));
    PythonObject scale(PyFloat_FromDouble(mmPerPixel));
    PythonObject arguments(PyTuple_Pack(4,
                                        pointATuple.get(),
                                        pointBTuple.get(),
                                        contourList.get(),
                                        scale.get()));
    PythonObject result(function.get() && arguments.get()
                            ? PyObject_CallObject(function.get(), arguments.get())
                            : nullptr);
    if (!result.get() || !PyDict_Check(result.get())) {
        error = pythonErrorMessage();
        return false;
    }

    values.clear();
    isValid.clear();
    for (const QString &name : names) {
        PythonObject value(PyDict_GetItemString(result.get(), name.toUtf8().constData())
                               ? Py_NewRef(PyDict_GetItemString(result.get(),
                                                                name.toUtf8().constData()))
                               : nullptr);
        if (!value.get() || value.get() == Py_None) {
            values.append(0.0);
            isValid.append(false);
            continue;
        }

        const double number = PyFloat_AsDouble(value.get());
        if (PyErr_Occurred() || !std::isfinite(number)) {
            error = pythonErrorMessage();
            return false;
        }
        values.append(number);
        isValid.append(true);
    }

    return true;
}

} // namespace

PointData::PointData(QPointF point)
    : point_(point)
{}

QtNodes::NodeDataType PointData::type() const
{
    return {QStringLiteral("point"), QStringLiteral("Point")};
}

QPointF PointData::point() const
{
    return point_;
}

ContourData::ContourData(QVector<QPoint> points)
    : points_(std::move(points))
{}

QtNodes::NodeDataType ContourData::type() const
{
    return {QStringLiteral("contour"), QStringLiteral("Contour")};
}

const QVector<QPoint> &ContourData::points() const
{
    return points_;
}

MeasurementValueData::MeasurementValueData(double value)
    : value_(value)
{}

QtNodes::NodeDataType MeasurementValueData::type() const
{
    return {QStringLiteral("float"), QStringLiteral("Measurement")};
}

double MeasurementValueData::value() const
{
    return value_;
}

MeasurementNode::MeasurementNode()
{
    widget_ = new QWidget();
    preview_ = new ClickableImagePreview();
    status_ = new QLabel(QStringLiteral("等待图像"));
    mode_ = new QComboBox();
    activePoint_ = new QComboBox();
    mmPerPixel_ = new QDoubleSpinBox();

    mode_->addItem(QStringLiteral("手动点位"), false);
    mode_->addItem(QStringLiteral("连接点位"), true);
    activePoint_->addItems({QStringLiteral("编辑 A 点"), QStringLiteral("编辑 B 点")});
    mmPerPixel_->setRange(0.0, 1000000.0);
    mmPerPixel_->setDecimals(6);
    mmPerPixel_->setSingleStep(0.1);
    mmPerPixel_->setValue(1.0);
    status_->setWordWrap(true);


    auto *settings = new QGridLayout();
    settings->addWidget(new QLabel(QStringLiteral("点位模式")), 0, 0);
    settings->addWidget(mode_, 0, 1);
    settings->addWidget(new QLabel(QStringLiteral("预览点击设置")), 1, 0);
    settings->addWidget(activePoint_, 1, 1);
    settings->addWidget(new QLabel(QStringLiteral("A (x, y)")), 2, 0);
    settings->addWidget(new QLabel(QStringLiteral("B (x, y)")), 3, 0);

    for (int pointIndex = 0; pointIndex < 2; ++pointIndex) {
        pointX_[pointIndex] = new QDoubleSpinBox();
        pointY_[pointIndex] = new QDoubleSpinBox();
        pointX_[pointIndex]->setRange(-1000000.0, 1000000.0);
        pointY_[pointIndex]->setRange(-1000000.0, 1000000.0);
        pointX_[pointIndex]->setDecimals(2);
        pointY_[pointIndex]->setDecimals(2);
        settings->addWidget(pointX_[pointIndex], pointIndex + 2, 1);
        settings->addWidget(pointY_[pointIndex], pointIndex + 2, 2);
        QObject::connect(pointX_[pointIndex],
                         qOverload<double>(&QDoubleSpinBox::valueChanged),
                         widget_,
                         [this] { requestMeasurement(); });
        QObject::connect(pointY_[pointIndex],
                         qOverload<double>(&QDoubleSpinBox::valueChanged),
                         widget_,
                         [this] { requestMeasurement(); });
    }

    settings->addWidget(new QLabel(QStringLiteral("比例尺 mm/px")), 4, 0);
    settings->addWidget(mmPerPixel_, 4, 1, 1, 2);

    auto *outputGrid = new QGridLayout();
    for (int index = 0; index < static_cast<int>(outputChecks_.size()); ++index) {
        outputChecks_[index] = new QCheckBox(outputLabels[index]);
        outputGrid->addWidget(outputChecks_[index], index / 3, index % 3);
        QObject::connect(outputChecks_[index], &QCheckBox::toggled, widget_, [this] {
            updateOutputPorts();
        });
    }
    outputChecks_[0]->setChecked(true);

    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(preview_);
    layout->addLayout(settings);
    layout->addLayout(outputGrid);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    auto *preview = static_cast<ClickableImagePreview *>(preview_);
    preview->setClickHandler([this](QPointF point) {
        if (mode_->currentIndex() == 0) {
            setManualPoint(activePoint_->currentIndex(), point);
        }
    });
    QObject::connect(mode_, qOverload<int>(&QComboBox::currentIndexChanged), widget_, [this] {
        updateMode();
    });
    QObject::connect(mmPerPixel_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     widget_,
                     [this] { requestMeasurement(); });

    updateMode();
    updateOutputPorts();
}

MeasurementNode::~MeasurementNode()
{
    delete widget_;
}

QString MeasurementNode::Name()
{
    return QStringLiteral("Measurement");
}

QString MeasurementNode::caption() const
{
    return QStringLiteral("尺寸测量");
}

QString MeasurementNode::name() const
{
    return Name();
}

QString MeasurementNode::portCaption(QtNodes::PortType portType,
                                     QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        static const std::array<QString, 4> inputNames = {
            QStringLiteral("image"),
            QStringLiteral("point_a"),
            QStringLiteral("point_b"),
            QStringLiteral("contour"),
        };
        return portIndex < inputNames.size() ? inputNames[portIndex] : QString();
    }

    return portIndex < static_cast<QtNodes::PortIndex>(outputPorts_.size())
               ? outputNames[static_cast<int>(outputPorts_.at(portIndex))]
               : QString();
}

bool MeasurementNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int MeasurementNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::In ? 4U
                                             : static_cast<unsigned int>(outputPorts_.size());
}

QtNodes::NodeDataType MeasurementNode::dataType(QtNodes::PortType portType,
                                                QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        if (portIndex == 0) {
            return ImageData().type();
        }
        if (portIndex == 1 || portIndex == 2) {
            return PointData().type();
        }
        return ContoursData().type();
    }

    return portIndex < static_cast<QtNodes::PortIndex>(outputPorts_.size())
               ? MeasurementValueData().type()
               : QtNodes::NodeDataType();
}

std::shared_ptr<QtNodes::NodeData> MeasurementNode::outData(QtNodes::PortIndex port)
{
    if (port >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    const int valueIndex = static_cast<int>(outputPorts_.at(port));
    if (valueIndex >= outputIsValid_.size() || !outputIsValid_.at(valueIndex)) {
        return {};
    }
    return std::make_shared<MeasurementValueData>(outputValues_.at(valueIndex));
}

void MeasurementNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto videoData = std::dynamic_pointer_cast<VideoFrameData>(data);
        const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
        image_ = videoData ? videoData->image() : (imageData ? imageData->image() : QImage());
        updatePointPreview();
    } else if (port == 1 || port == 2) {
        connectedPoints_[port - 1] = std::dynamic_pointer_cast<PointData>(data);
    } else if (port == 3) {
        if (const auto contoursGroup = std::dynamic_pointer_cast<ContoursData>(data)) {
            QVector<QPoint> bestContour;
            qint64 bestArea = -1;
            for (const auto &pts : contoursGroup->contours()) {
                if (pts.isEmpty()) continue;
                const QRect box = QPolygon(pts).boundingRect();
                const qint64 area = static_cast<qint64>(box.width()) * box.height();
                if (area > bestArea) {
                    bestArea = area;
                    bestContour = pts;
                }
            }
            contour_ = bestContour.isEmpty() ? nullptr : std::make_shared<ContourData>(bestContour);
        } else {
            contour_ = std::dynamic_pointer_cast<ContourData>(data);
        }
    } else {
        return;
    }

    requestMeasurement();
}

QWidget *MeasurementNode::embeddedWidget()
{
    return widget_;
}

void MeasurementNode::updateMode()
{
    const bool isManual = mode_->currentIndex() == 0;
    activePoint_->setEnabled(isManual);
    for (int pointIndex = 0; pointIndex < 2; ++pointIndex) {
        pointX_[pointIndex]->setEnabled(isManual);
        pointY_[pointIndex]->setEnabled(isManual);
    }
    requestMeasurement();
}

void MeasurementNode::updateOutputPorts()
{
    QVector<OutputPort> desiredPorts;
    for (int index = 0; index < static_cast<int>(outputChecks_.size()); ++index) {
        if (outputChecks_[index]->isChecked()) {
            desiredPorts.append(static_cast<OutputPort>(index));
        }
    }

    for (int index = outputPorts_.size() - 1; index >= 0; --index) {
        if (desiredPorts.contains(outputPorts_.at(index))) {
            continue;
        }
        portsAboutToBeDeleted(QtNodes::PortType::Out,
                              static_cast<QtNodes::PortIndex>(index),
                              static_cast<QtNodes::PortIndex>(index));
        outputPorts_.removeAt(index);
        portsDeleted();
    }

    for (int index = 0; index < desiredPorts.size(); ++index) {
        if (index < outputPorts_.size() && outputPorts_.at(index) == desiredPorts.at(index)) {
            continue;
        }
        const auto portIndex = static_cast<QtNodes::PortIndex>(index);
        portsAboutToBeInserted(QtNodes::PortType::Out, portIndex, portIndex);
        outputPorts_.insert(index, desiredPorts.at(index));
        portsInserted();
    }

    requestMeasurement();
}

void MeasurementNode::updatePointPreview()
{
    const bool isManual = mode_->currentIndex() == 0;
    const QPointF pointA = isManual
                              ? QPointF(pointX_[0]->value(), pointY_[0]->value())
                              : connectedPoints_[0] ? connectedPoints_[0]->point() : QPointF();
    const QPointF pointB = isManual
                              ? QPointF(pointX_[1]->value(), pointY_[1]->value())
                              : connectedPoints_[1] ? connectedPoints_[1]->point() : QPointF();
    static_cast<ClickableImagePreview *>(preview_)->setImage(
        image_,
        pointA,
        isManual || connectedPoints_[0] != nullptr,
        pointB,
        isManual || connectedPoints_[1] != nullptr);
}

void MeasurementNode::setManualPoint(int pointIndex, const QPointF &point)
{
    if (pointIndex < 0 || pointIndex >= 2) {
        return;
    }

    pointX_[pointIndex]->setValue(point.x());
    pointY_[pointIndex]->setValue(point.y());
    updatePointPreview();
}

void MeasurementNode::requestMeasurement()
{
    invalidateOutputs();
    outputValues_.clear();
    outputIsValid_.clear();
    updatePointPreview();

    if (image_.isNull()) {
        setStatus(QStringLiteral("等待图像"));
        return;
    }

    QPointF pointA;
    QPointF pointB;
    if (mode_->currentIndex() == 0) {
        pointA = QPointF(pointX_[0]->value(), pointY_[0]->value());
        pointB = QPointF(pointX_[1]->value(), pointY_[1]->value());
    } else if (connectedPoints_[0] && connectedPoints_[1]) {
        pointA = connectedPoints_[0]->point();
        pointB = connectedPoints_[1]->point();
    } else {
        setStatus(QStringLiteral("等待 A、B 点输入"));
        return;
    }

    const QVector<QPoint> contourPoints = contour_ ? contour_->points() : QVector<QPoint>();
    QString error;
    if (!runMeasurement(pointA,
                        pointB,
                        contourPoints,
                        contour_ != nullptr,
                        mmPerPixel_->value(),
                        outputNames,
                        outputValues_,
                        outputIsValid_,
                        error)) {
        setStatus(QStringLiteral("测量失败：%1").arg(error));
        return;
    }

    setStatus(QStringLiteral("点距：%1 px").arg(outputValues_.at(0), 0, 'f', 2));
    for (int index = 0; index < outputPorts_.size(); ++index) {
        const int valueIndex = static_cast<int>(outputPorts_.at(index));
        if (outputIsValid_.at(valueIndex)) {
            Q_EMIT dataUpdated(static_cast<QtNodes::PortIndex>(index));
        }
    }
}

void MeasurementNode::invalidateOutputs()
{
    for (int index = 0; index < outputPorts_.size(); ++index) {
        Q_EMIT dataInvalidated(static_cast<QtNodes::PortIndex>(index));
    }
}

void MeasurementNode::setStatus(const QString &text)
{
    status_->setText(text);
}
