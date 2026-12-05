#include "SegmentationToolsNode.h"

#include "scripting/LogicNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <limits>
#include <utility>

namespace {
QString encodeImage(const QImage &image)
{
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        return {};
    }
    return QString::fromLatin1(png.toBase64());
}

QImage decodeImage(const QJsonObject &result, const QString &key)
{
    return QImage::fromData(
        QByteArray::fromBase64(result.value(key).toString().toLatin1()), "PNG");
}
} // namespace

SegmentationLabelsData::SegmentationLabelsData(QJsonObject labels) : labels_(std::move(labels)) {}

QtNodes::NodeDataType SegmentationLabelsData::type() const
{
    return {QStringLiteral("segmentation_labels"), QStringLiteral("Int32 labels")};
}

const QJsonObject &SegmentationLabelsData::labels() const { return labels_; }

ConnectedComponentsNode::ConnectedComponentsNode() : SegmentationToolsNode(Operation::Components) {}
GrabCutNode::GrabCutNode() : SegmentationToolsNode(Operation::GrabCut) {}
WatershedNode::WatershedNode() : SegmentationToolsNode(Operation::Watershed) {}

QString ConnectedComponentsNode::Name() { return QStringLiteral("ConnectedComponents"); }
QString GrabCutNode::Name() { return QStringLiteral("GrabCut"); }
QString WatershedNode::Name() { return QStringLiteral("Watershed"); }

SegmentationToolsNode::SegmentationToolsNode(Operation operation) : operation_(operation)
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("等待图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    preview_ = new QLabel(propertyWidget_);
    preview_->setFixedSize(240, 160);
    preview_->setAlignment(Qt::AlignCenter);
    parameters->addRow(preview_);

    if (operation_ == Operation::Components) {
        connectivity_ = new QComboBox(propertyWidget_);
        connectivity_->addItem(QStringLiteral("8"), 8);
        connectivity_->addItem(QStringLiteral("4"), 4);
        parameters->addRow(QStringLiteral("connectivity（邻域连通性）"), connectivity_);
        QObject::connect(connectivity_, &QComboBox::currentIndexChanged,
                         this, [this] { requestProcessing(); });
    } else if (operation_ == Operation::GrabCut) {
        const auto addNumber = [this, parameters](const QString &label, int min, int value) {
            auto *spin = new QSpinBox(propertyWidget_);
            spin->setRange(min, std::numeric_limits<int>::max());
            spin->setValue(value);
            spin->setKeyboardTracking(false);
            parameters->addRow(label, spin);
            QObject::connect(spin, &QSpinBox::valueChanged,
                             this, [this] { requestProcessing(); });
            return spin;
        };
        x_ = addNumber(QStringLiteral("rect.x（左侧）"), 0, 1);
        y_ = addNumber(QStringLiteral("rect.y（顶部）"), 0, 1);
        width_ = addNumber(QStringLiteral("rect.width（宽度）"), 0, 0);
        height_ = addNumber(QStringLiteral("rect.height（高度）"), 0, 0);
        width_->setSpecialValueText(QStringLiteral("距右边缘 1 像素"));
        height_->setSpecialValueText(QStringLiteral("距下边缘 1 像素"));
        iterations_ = addNumber(QStringLiteral("iterCount（迭代次数）"), 1, 1);
    }
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &SegmentationToolsNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

SegmentationToolsNode::~SegmentationToolsNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString SegmentationToolsNode::name() const
{
    switch (operation_) {
    case Operation::Components: return ConnectedComponentsNode::Name();
    case Operation::GrabCut: return GrabCutNode::Name();
    case Operation::Watershed: return WatershedNode::Name();
    }
    return {};
}

QString SegmentationToolsNode::caption() const
{
    switch (operation_) {
    case Operation::Components: return QStringLiteral("连通域统计");
    case Operation::GrabCut: return QStringLiteral("GrabCut 前景分割");
    case Operation::Watershed: return QStringLiteral("分水岭分割");
    }
    return {};
}

QString SegmentationToolsNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return operation_ == Operation::Components ? QStringLiteral("mask")
                                                       : QStringLiteral("image");
        }
        return port == 1 ? QStringLiteral("seed_labels") : QStringLiteral("seed_image");
    }
    switch (port) {
    case 0: return operation_ == Operation::GrabCut ? QStringLiteral("foreground")
                                                    : QStringLiteral("preview");
    case 1: return QStringLiteral("labels");
    case 2: return operation_ == Operation::GrabCut ? QStringLiteral("mask")
                                                    : QStringLiteral("count");
    case 3: return QStringLiteral("stats");
    case 4: return QStringLiteral("centroids");
    default: return {};
    }
}

bool SegmentationToolsNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int SegmentationToolsNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return operation_ == Operation::Watershed ? 3 : 1;
    }
    if (type == QtNodes::PortType::Out) {
        switch (operation_) {
        case Operation::Components: return 5;
        case Operation::GrabCut: return 3;
        case Operation::Watershed: return 2;
        }
    }
    return 0;
}

QtNodes::NodeDataType SegmentationToolsNode::dataType(QtNodes::PortType type,
                                                     QtNodes::PortIndex port) const
{
    if ((type == QtNodes::PortType::In && port == 1) ||
        (type == QtNodes::PortType::Out && port == 1 && operation_ != Operation::GrabCut)) {
        return SegmentationLabelsData().type();
    }
    if (type == QtNodes::PortType::Out && operation_ == Operation::Components) {
        if (port == 2) {
            return LogicValueData(QStringLiteral("int"), {}).type();
        }
        if (port >= 3) {
            return LogicValueData(QStringLiteral("list"), {}).type();
        }
    }
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> SegmentationToolsNode::outData(QtNodes::PortIndex port)
{
    return port < outputs_.size() ? outputs_[port] : nullptr;
}

void SegmentationToolsNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                     QtNodes::PortIndex port)
{
    if (port == 1) {
        const auto labels = std::dynamic_pointer_cast<SegmentationLabelsData>(data);
        markers_ = labels ? labels->labels() : QJsonObject();
    } else {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        const auto frame = std::dynamic_pointer_cast<VideoFrameData>(data);
        QImage &destination = port == 0 ? input_ : markerImage_;
        destination = image ? image->image() : frame ? frame->image() : QImage();
        requestProcessing(port == 0 && bool(frame));
        return;
    }
    requestProcessing();
}

QWidget *SegmentationToolsNode::embeddedWidget() { return widget_; }
QWidget *SegmentationToolsNode::propertyWidget() { return propertyWidget_.data(); }

void SegmentationToolsNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void SegmentationToolsNode::publish()
{
    for (QtNodes::PortIndex port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
        Q_EMIT dataUpdated(port);
    }
}

void SegmentationToolsNode::requestProcessing()
{
    requestProcessing(false);
}

void SegmentationToolsNode::requestProcessing(bool newVideoFrame)
{
    pendingRequest_.clear();
    const bool busy = process_.state() != QProcess::NotRunning;
    if (busy && !newVideoFrame) {
        superseded_ = true;
    }
    if (!newVideoFrame && outputs_[0]) {
        outputs_.fill(nullptr);
        publish();
    }
    if (!newVideoFrame) {
        preview_->clear();
    }
    if (input_.isNull()) {
        status_->setText(QStringLiteral("等待图像"));
        return;
    }
    const auto image = encodeImage(input_);
    if (image.isEmpty()) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }
    QJsonObject request{{QStringLiteral("image"), image}};
    if (operation_ == Operation::Components) {
        request.insert(QStringLiteral("operation"), QStringLiteral("components"));
        request.insert(QStringLiteral("connectivity"), connectivity_->currentData().toInt());
    } else if (operation_ == Operation::GrabCut) {
        request.insert(QStringLiteral("operation"), QStringLiteral("grabcut"));
        request.insert(QStringLiteral("rect"),
                       QJsonArray{x_->value(), y_->value(), width_->value(), height_->value()});
        request.insert(QStringLiteral("iterations"), iterations_->value());
    } else {
        if (markerImage_.isNull() == markers_.isEmpty()) {
            status_->setText(QStringLiteral("seed_labels 和 seed_image 只接其中一个"));
            return;
        }
        request.insert(QStringLiteral("operation"), QStringLiteral("watershed"));
        if (markerImage_.isNull()) {
            request.insert(QStringLiteral("markers"), markers_);
        } else {
            const auto seedImage = encodeImage(markerImage_);
            if (seedImage.isEmpty()) {
                status_->setText(QStringLiteral("无法编码种子图像"));
                return;
            }
            request.insert(QStringLiteral("marker_image"), seedImage);
        }
    }
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在处理"));
    if (!busy) {
        startProcess();
    }
}

void SegmentationToolsNode::startProcess()
{
    superseded_ = false;
    runningRequest_ = std::exchange(pendingRequest_, QByteArray());
    const auto script = QCoreApplication::applicationDirPath()
                        + QStringLiteral("/segmentation/segmentation_tools/segmentation_tools.py");
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(),
                   {QStringLiteral("-B"), QStringLiteral("-X"), QStringLiteral("utf8"), script});
}

void SegmentationToolsNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
    const auto view = decodeImage(result, QStringLiteral("preview"));
    if (view.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的预览"));
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (operation_ == Operation::GrabCut) {
        const auto labels = decodeImage(result, QStringLiteral("labels_png"));
        const auto mask = decodeImage(result, QStringLiteral("mask"));
        if (labels.isNull() || mask.isNull()) {
            status_->setText(QStringLiteral("Python 返回了无效的标签或掩膜"));
            return;
        }
        outputs_[1] = std::make_shared<ImageData>(labels);
        outputs_[2] = std::make_shared<ImageData>(mask);
    } else {
        const auto labels = result.value(QStringLiteral("labels")).toObject();
        if (labels.isEmpty()) {
            status_->setText(QStringLiteral("Python 返回了无效的标签"));
            return;
        }
        outputs_[1] = std::make_shared<SegmentationLabelsData>(labels);
        if (operation_ == Operation::Components) {
            outputs_[2] = std::make_shared<LogicValueData>(QStringLiteral("int"),
                                                          result.value(QStringLiteral("count")));
            outputs_[3] = std::make_shared<LogicValueData>(QStringLiteral("list"),
                                                          result.value(QStringLiteral("stats")));
            outputs_[4] = std::make_shared<LogicValueData>(QStringLiteral("list"),
                                                          result.value(QStringLiteral("centroids")));
        }
    }
    outputs_[0] = std::make_shared<ImageData>(view);
    preview_->setPixmap(QPixmap::fromImage(view).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    if (operation_ == Operation::Components) {
        status_->setText(QStringLiteral("前景区域：%1").arg(
            result.value(QStringLiteral("count")).toInt() - 1));
    } else {
        status_->setText(QStringLiteral("%1 × %2").arg(view.width()).arg(view.height()));
    }
    publish();
    if (!pendingRequest_.isEmpty()) {
        startProcess();
    }
}
