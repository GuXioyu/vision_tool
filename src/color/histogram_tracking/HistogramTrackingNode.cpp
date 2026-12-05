#include "HistogramTrackingNode.h"

#include "scripting/LogicNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <utility>

HistogramTrackingNode::HistogramTrackingNode() : HistogramTrackingNode(Operation::Histogram) {}
BackProjectNode::BackProjectNode() : HistogramTrackingNode(Operation::BackProject) {}
CamShiftNode::CamShiftNode() : HistogramTrackingNode(Operation::CamShift) {}
HoughCirclesNode::HoughCirclesNode() : HistogramTrackingNode(Operation::Circles) {}

HistogramTrackingNode::HistogramTrackingNode(Operation operation) : operation_(operation)
{
    widget_ = new QWidget();
    auto *layout = new QVBoxLayout(widget_);
    status_ = new QLabel(QStringLiteral("等待输入"), widget_);
    status_->setWordWrap(true);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *form = new QFormLayout(propertyWidget_);
    if (operation_ != Operation::Histogram) {
        preview_ = new QLabel(propertyWidget_);
        preview_->setAlignment(Qt::AlignCenter);
        preview_->setFixedSize(240, 160);
        form->addRow(preview_);
    }
    const auto addNumber = [this, form](const QString &label, int minimum, int maximum, int value) {
        auto *spin = new QSpinBox(propertyWidget_);
        spin->setRange(minimum, maximum);
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        params_.append(spin);
        form->addRow(label, spin);
        connect(spin, &QSpinBox::valueChanged, this, [this] {
            hasTrackingWindow_ = false;
            requestProcessing();
        });
    };
    switch (operation_) {
    case Operation::Histogram:
        channel_ = new QComboBox(propertyWidget_);
        channel_->addItem(QStringLiteral("灰度"), QStringLiteral("gray"));
        channel_->addItem(QStringLiteral("HSV 色相"), QStringLiteral("hue"));
        form->addRow(QStringLiteral("通道"), channel_);
        addNumber(QStringLiteral("分箱数"), 1, 256, 32);
        connect(channel_, &QComboBox::currentIndexChanged, this, &HistogramTrackingNode::requestProcessing);
        break;
    case Operation::CamShift:
        addNumber(QStringLiteral("起点 X"), 0, 65535, 0);
        addNumber(QStringLiteral("起点 Y"), 0, 65535, 0);
        addNumber(QStringLiteral("窗口宽"), 1, 65535, 50);
        addNumber(QStringLiteral("窗口高"), 1, 65535, 50);
        break;
    case Operation::Circles:
        addNumber(QStringLiteral("圆心最小间距"), 1, 65535, 20);
        addNumber(QStringLiteral("Canny 高阈值"), 1, 1000, 100);
        addNumber(QStringLiteral("圆心累加阈值"), 1, 1000, 30);
        addNumber(QStringLiteral("最小半径"), 0, 65535, 0);
        addNumber(QStringLiteral("最大半径（0 自动）"), 0, 65535, 0);
        break;
    case Operation::BackProject:
        break;
    }
    propertyWidget_->hide();

    connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    connect(&process_, &PythonWorkerProcess::finished, this, &HistogramTrackingNode::processFinished);
    connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

HistogramTrackingNode::~HistogramTrackingNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString HistogramTrackingNode::Name() { return QStringLiteral("CalcHist"); }
QString HistogramTrackingNode::name() const { return Name(); }
QString BackProjectNode::Name() { return QStringLiteral("CalcBackProject"); }
QString BackProjectNode::name() const { return Name(); }
QString CamShiftNode::Name() { return QStringLiteral("CamShift"); }
QString CamShiftNode::name() const { return Name(); }
QString HoughCirclesNode::Name() { return QStringLiteral("HoughCircles"); }
QString HoughCirclesNode::name() const { return Name(); }

QString HistogramTrackingNode::caption() const
{
    switch (operation_) {
    case Operation::Histogram: return QStringLiteral("图像直方图");
    case Operation::BackProject: return QStringLiteral("直方图反向投影");
    case Operation::CamShift: return QStringLiteral("CamShift 跟踪");
    case Operation::Circles: return QStringLiteral("霍夫圆检测");
    }
    return {};
}

QString HistogramTrackingNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 1) {
            return QStringLiteral("histogram");
        }
        return operation_ == Operation::CamShift ? QStringLiteral("probability") : QStringLiteral("image");
    }
    if (operation_ == Operation::Histogram) {
        return QStringLiteral("histogram");
    }
    if (port == 0) {
        return operation_ == Operation::BackProject ? QStringLiteral("probability") : QStringLiteral("preview");
    }
    return operation_ == Operation::CamShift ? QStringLiteral("window + box") : QStringLiteral("circles");
}

bool HistogramTrackingNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const { return true; }

unsigned int HistogramTrackingNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return operation_ == Operation::BackProject ? 2U : 1U;
    }
    if (type == QtNodes::PortType::Out) {
        return operation_ == Operation::CamShift || operation_ == Operation::Circles ? 2U : 1U;
    }
    return 0;
}

QtNodes::NodeDataType HistogramTrackingNode::dataType(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port == 1 || (type == QtNodes::PortType::Out && operation_ == Operation::Histogram)) {
        return LogicValueData(QStringLiteral("list"), QJsonArray()).type();
    }
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> HistogramTrackingNode::outData(QtNodes::PortIndex port)
{
    if (port == 1 || operation_ == Operation::Histogram) {
        return hasValues_ ? std::make_shared<LogicValueData>(QStringLiteral("list"), outputValues_) : nullptr;
    }
    return outputImage_.isNull() ? nullptr : std::make_shared<ImageData>(outputImage_);
}

void HistogramTrackingNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        const auto frame = std::dynamic_pointer_cast<VideoFrameData>(data);
        const QSize previousSize = image_.size();
        image_ = image ? image->image() : frame ? frame->image() : QImage();
        videoInput_ = bool(frame);
        if (image_.isNull() || previousSize != image_.size()) {
            hasTrackingWindow_ = false;
        }
    } else if (port == 1 && operation_ == Operation::BackProject) {
        const auto list = std::dynamic_pointer_cast<LogicValueData>(data);
        histogram_ = list ? list->value().toArray() : QJsonArray();
    } else {
        return;
    }
    requestProcessing();
}

QWidget *HistogramTrackingNode::embeddedWidget() { return widget_; }
QWidget *HistogramTrackingNode::propertyWidget() { return propertyWidget_; }

void HistogramTrackingNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void HistogramTrackingNode::requestProcessing()
{
    pendingRequest_.clear();
    const bool busy = process_.state() != QProcess::NotRunning;
    const bool keepCompletedFrame = !image_.isNull()
                                    && (videoInput_ || operation_ == Operation::CamShift);
    if (busy && !keepCompletedFrame) {
        superseded_ = true;
    }
    if (!keepCompletedFrame && (hasValues_ || !outputImage_.isNull())) {
        outputImage_ = QImage();
        if (preview_) {
            preview_->clear();
        }
        outputValues_ = QJsonArray();
        hasValues_ = false;
        for (unsigned int port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
            Q_EMIT dataUpdated(port);
        }
    }
    if (image_.isNull() || (operation_ == Operation::BackProject && histogram_.isEmpty())) {
        status_->setText(QStringLiteral("等待输入"));
        return;
    }
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }
    QJsonObject request{{QStringLiteral("image"), QString::fromLatin1(png.toBase64())}};
    switch (operation_) {
    case Operation::Histogram:
        request.insert(QStringLiteral("operation"), QStringLiteral("histogram"));
        request.insert(QStringLiteral("channel"), channel_->currentData().toString());
        request.insert(QStringLiteral("bins"), params_[0]->value());
        break;
    case Operation::BackProject:
        request.insert(QStringLiteral("operation"), QStringLiteral("backproject"));
        request.insert(QStringLiteral("histogram"), histogram_);
        break;
    case Operation::CamShift:
        request.insert(QStringLiteral("operation"), QStringLiteral("camshift"));
        if (videoInput_ && hasTrackingWindow_) {
            request.insert(QStringLiteral("window"), trackingWindow_);
        } else {
            request.insert(QStringLiteral("window"), QJsonArray{
                params_[0]->value(), params_[1]->value(), params_[2]->value(), params_[3]->value(),
            });
        }
        break;
    case Operation::Circles:
        request.insert(QStringLiteral("operation"), QStringLiteral("circles"));
        request.insert(QStringLiteral("min_distance"), params_[0]->value());
        request.insert(QStringLiteral("edge_threshold"), params_[1]->value());
        request.insert(QStringLiteral("center_threshold"), params_[2]->value());
        request.insert(QStringLiteral("radii"), QJsonArray{params_[3]->value(), params_[4]->value()});
        break;
    }
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在处理"));
    if (!busy) {
        startProcess();
    }
}

void HistogramTrackingNode::startProcess()
{
    superseded_ = false;
    runningRequest_ = std::exchange(pendingRequest_, QByteArray());
    const QString script = QCoreApplication::applicationDirPath()
                           + QStringLiteral("/color/histogram_tracking/histogram_tracking.py");
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(),
                   {QStringLiteral("-B"), QStringLiteral("-X"), QStringLiteral("utf8"), script});
}

void HistogramTrackingNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const auto bytes = process_.readAllStandardOutput();
    const auto error = process_.readAllStandardError().trimmed();
    if (superseded_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        status_->setText(QStringLiteral("处理失败：%1").arg(QString::fromUtf8(error).left(360)));
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    const auto result = QJsonDocument::fromJson(bytes).object();
    const auto values = result.value(QStringLiteral("values"));
    const auto image = QImage::fromData(QByteArray::fromBase64(
        result.value(QStringLiteral("image")).toString().toLatin1()), "PNG");
    if ((operation_ != Operation::Histogram && image.isNull())
        || (operation_ != Operation::BackProject && !values.isArray())) {
        status_->setText(QStringLiteral("Python 返回了无效结果"));
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    outputImage_ = image;
    if (preview_) {
        preview_->setPixmap(QPixmap::fromImage(image).scaled(
            preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    hasValues_ = values.isArray();
    outputValues_ = values.toArray();
    if (operation_ == Operation::CamShift && outputValues_.size() == 4) {
        trackingWindow_ = outputValues_.at(0).toArray();
        hasTrackingWindow_ = true;
    }
    status_->setText(operation_ == Operation::Circles
                         ? QStringLiteral("检测到 %1 个圆").arg(outputValues_.size())
                         : QStringLiteral("处理完成"));
    for (unsigned int port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
        Q_EMIT dataUpdated(port);
    }
    if (!pendingRequest_.isEmpty()) {
        startProcess();
    }
}
