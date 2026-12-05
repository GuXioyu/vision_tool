#include "MotionToolsNode.h"

#include "features/GeometryLocatorNode.h"
#include "scripting/LogicNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"
#include "features/float_response/FloatResponseNode.h"

#include <QBuffer>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>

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
}

MotionToolsNode::MotionToolsNode() : MotionToolsNode(Operation::Farneback) {}
PyramidLkNode::PyramidLkNode() : MotionToolsNode(Operation::Lk) {}
Mog2Node::Mog2Node() : MotionToolsNode(Operation::Mog2) {}

MotionToolsNode::MotionToolsNode(Operation operation) : operation_(operation)
{
    widget_ = new QWidget();
    status_ = new QLabel(widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    if (operation_ != Operation::Lk) {
        preview_ = new QLabel(widget_);
        preview_->setAlignment(Qt::AlignCenter);
        preview_->setFixedSize(240, 160);
        preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
        layout->addWidget(preview_);
    }
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *form = new QFormLayout(propertyWidget_);
    const auto addInteger = [this, form](const QString &label, int minimum, int maximum, int value) {
        auto *control = new QSpinBox(propertyWidget_);
        control->setRange(minimum, maximum);
        control->setValue(value);
        control->setKeyboardTracking(false);
        form->addRow(label, control);
        QObject::connect(control, &QSpinBox::valueChanged, this, [this] { requestProcessing(true); });
        return control;
    };
    const auto addDecimal = [this, form](const QString &label, double minimum, double maximum, double value) {
        auto *control = new QDoubleSpinBox(propertyWidget_);
        control->setDecimals(4);
        control->setRange(minimum, maximum);
        control->setValue(value);
        control->setKeyboardTracking(false);
        form->addRow(label, control);
        QObject::connect(control, &QDoubleSpinBox::valueChanged, this, [this] { requestProcessing(true); });
        return control;
    };
    if (operation_ == Operation::Mog2) {
        history_ = addInteger(QStringLiteral("history（学习帧数）"), 1, 100000, 500);
        variance_ = addDecimal(QStringLiteral("varThreshold（背景匹配阈值）"), 0.01, 1000.0, 16.0);
        learningRate_ = addDecimal(QStringLiteral("learningRate（负值为自动）"), -1.0, 1.0, -1.0);
        detectShadows_ = new QCheckBox(QStringLiteral("检测阴影（掩膜 127）"), propertyWidget_);
        detectShadows_->setChecked(true);
        form->addRow(detectShadows_);
        QObject::connect(detectShadows_, &QCheckBox::toggled, this, [this] { requestProcessing(true); });
        auto *reset = new QPushButton(QStringLiteral("重置背景"), propertyWidget_);
        form->addRow(reset);
        QObject::connect(reset, &QPushButton::clicked, this, [this] {
            resetModel_ = true;
            requestProcessing(true);
        });
    } else {
        const bool isLk = operation_ == Operation::Lk;
        window_ = addInteger(QStringLiteral("winSize（窗口像素）"), 3, 255, isLk ? 21 : 15);
        if (isLk) {
            levels_ = addInteger(QStringLiteral("maxLevel（最高金字塔层）"), 0, 8, 3);
        }
    }
    propertyWidget_->hide();

    QObject::connect(&process_, &QProcess::started, this, &MotionToolsNode::dispatch);
    QObject::connect(&process_, &QProcess::readyReadStandardOutput, this, &MotionToolsNode::readResponse);
    QObject::connect(&process_, &QProcess::readyReadStandardError, this, [this] {
        error_.append(process_.readAllStandardError());
        error_ = error_.right(1024);
    });
    QObject::connect(&process_, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        workerFailed(QString::fromUtf8(error_).trimmed().left(360));
    });
    QObject::connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            workerFailed(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
    requestProcessing(false);
}

MotionToolsNode::~MotionToolsNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString MotionToolsNode::Name() { return QStringLiteral("OpticalFlowFarneback"); }
QString MotionToolsNode::name() const { return Name(); }
QString PyramidLkNode::Name() { return QStringLiteral("OpticalFlowPyrLK"); }
QString PyramidLkNode::name() const { return Name(); }
QString Mog2Node::Name() { return QStringLiteral("BackgroundSubtractorMog2"); }
QString Mog2Node::name() const { return Name(); }

QString MotionToolsNode::caption() const
{
    if (operation_ == Operation::Mog2) {
        return QStringLiteral("MOG2 背景分离");
    }
    if (operation_ == Operation::Lk) {
        return QStringLiteral("LK 稀疏光流");
    }
    return QStringLiteral("Farneback 稠密光流");
}

QString MotionToolsNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (operation_ == Operation::Mog2) {
            return QStringLiteral("image");
        }
        if (port == 2) {
            return QStringLiteral("previous points");
        }
        return port == 0 ? QStringLiteral("previous") : QStringLiteral("next");
    }
    if (operation_ == Operation::Mog2) {
        return QStringLiteral("mask");
    }
    if (operation_ == Operation::Lk) {
        return QStringList{QStringLiteral("next points"), QStringLiteral("status"), QStringLiteral("err")}.value(port);
    }
    return port == 0 ? QStringLiteral("preview") : QStringLiteral("flow");
}

bool MotionToolsNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const { return true; }

unsigned int MotionToolsNode::nPorts(QtNodes::PortType type) const
{
    if (type != QtNodes::PortType::In && type != QtNodes::PortType::Out) {
        return 0;
    }
    if (operation_ == Operation::Mog2) {
        return 1;
    }
    return operation_ == Operation::Lk ? 3 : 2;
}

QtNodes::NodeDataType MotionToolsNode::dataType(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port == 2 ? LocatorCornersData().type() : ImageData().type();
    }
    if (operation_ == Operation::Lk) {
        return LogicValueData(QStringLiteral("list"), QJsonArray()).type();
    }
    return port == 1 ? FloatResponseData().type() : ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> MotionToolsNode::outData(QtNodes::PortIndex port)
{
    return port < outputs_.size() ? outputs_[port] : nullptr;
}

void MotionToolsNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port >= nPorts(QtNodes::PortType::In)) {
        return;
    }
    if (port == 2) {
        const auto corners = std::dynamic_pointer_cast<LocatorCornersData>(data);
        hasPoints_ = static_cast<bool>(corners);
        points_ = {};
        if (corners) {
            for (const auto &point : corners->corners()) {
                points_.append(QJsonArray{point.x(), point.y()});
            }
        }
        // A live detector can clear and replace its points repeatedly while LK is busy.
        requestProcessing(!previousIsVideo_);
        return;
    }
    const auto picture = std::dynamic_pointer_cast<ImageData>(data);
    const auto frame = std::dynamic_pointer_cast<VideoFrameData>(data);
    const QImage image = picture ? picture->image() : frame ? frame->image() : QImage();
    const bool isSizeChanged = !images_[port].isNull() && images_[port].size() != image.size();
    images_[port] = image;
    if (port == 0) {
        previousIsVideo_ = static_cast<bool>(frame);
    }
    if (operation_ == Operation::Mog2 && images_[port].isNull()) {
        resetModel_ = true;
    }
    // Video updates can arrive faster than the worker; still publish a completed frame.
    requestProcessing(!frame || image.isNull() || isSizeChanged);
}

void MotionToolsNode::inputConnectionDeleted(const QtNodes::ConnectionId &connection)
{
    if (connection.inPortIndex == 2 && previousIsVideo_) {
        hasPoints_ = false;
        points_ = {};
        requestProcessing(true);
    }
}

QWidget *MotionToolsNode::embeddedWidget() { return widget_; }
QWidget *MotionToolsNode::propertyWidget() { return propertyWidget_; }

void MotionToolsNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void MotionToolsNode::requestProcessing(bool invalidate)
{
    if (invalidate) {
        ++revision_;
        clearOutputs();
    }
    pending_ = !images_[0].isNull() && (operation_ == Operation::Mog2 || !images_[1].isNull())
            && (operation_ != Operation::Lk || hasPoints_);
    if (!pending_) {
        if (operation_ == Operation::Mog2) {
            status_->setText(QStringLiteral("等待图像或视频帧"));
        } else {
            status_->setText(operation_ == Operation::Lk ? QStringLiteral("等待相邻两帧和角点")
                                                        : QStringLiteral("等待相邻两帧"));
        }
        return;
    }
    if (process_.state() == QProcess::NotRunning) {
        error_.clear();
        status_->setText(QStringLiteral("正在启动 Python"));
        const QString script = QCoreApplication::applicationDirPath() + QStringLiteral("/motion/motion_tools/motion_tools.py");
        process_.setProcessEnvironment(pythonProcessEnvironment());
        process_.start(pythonWorkerExecutable(),
                       {QStringLiteral("-B"), QStringLiteral("-X"), QStringLiteral("utf8"), script});
    } else {
        dispatch();
    }
}

void MotionToolsNode::dispatch()
{
    if (!pending_ || busy_ || process_.state() != QProcess::Running) {
        return;
    }
    pending_ = false;
    const bool isMog2 = operation_ == Operation::Mog2;
    const QString current = encodeImage(images_[isMog2 ? 0 : 1]);
    if (current.isEmpty()) {
        workerFailed(QStringLiteral("无法编码当前帧"));
        return;
    }

    QJsonObject request{{QStringLiteral("image"), current}};
    if (isMog2) {
        request.insert(QStringLiteral("operation"), QStringLiteral("mog2"));
        request.insert(QStringLiteral("history"), history_->value());
        request.insert(QStringLiteral("variance"), variance_->value());
        request.insert(QStringLiteral("detect_shadows"), detectShadows_->isChecked());
        request.insert(QStringLiteral("learning_rate"), learningRate_->value());
        request.insert(QStringLiteral("reset"), resetModel_);
        resetModel_ = false;
    } else {
        const QString previous = encodeImage(images_[0]);
        if (previous.isEmpty()) {
            workerFailed(QStringLiteral("无法编码上一帧"));
            return;
        }
        const bool isLk = operation_ == Operation::Lk;
        request.insert(QStringLiteral("operation"), isLk ? QStringLiteral("lk") : QStringLiteral("farneback"));
        request.insert(QStringLiteral("previous"), previous);
        request.insert(QStringLiteral("window"), window_->value());
        if (isLk) {
            request.insert(QStringLiteral("levels"), levels_->value());
            request.insert(QStringLiteral("points"), points_);
        }
    }

    // Keep at most one request in flight; newer frames replace the pending frame.
    runningRevision_ = revision_;
    busy_ = true;
    if (!outputs_[0]) {
        status_->setText(QStringLiteral("正在处理"));
    }
    if (process_.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n') < 0) {
        workerFailed(QStringLiteral("无法发送图像给 Python"));
    }
}

void MotionToolsNode::readResponse()
{
    if (!process_.canReadLine()) {
        return;
    }
    const auto response = QJsonDocument::fromJson(process_.readLine()).object();
    busy_ = false;
    if (runningRevision_ != revision_) {
        dispatch();
        return;
    }
    if (response.isEmpty() || response.contains(QStringLiteral("error"))) {
        clearOutputs();
        status_->setText(QStringLiteral("处理失败：%1").arg(
            response.value(QStringLiteral("error")).toString(QStringLiteral("无效的 Python 响应")).left(360)));
        dispatch();
        return;
    }
    if (operation_ == Operation::Lk) {
        const QStringList keys{QStringLiteral("points"), QStringLiteral("status"), QStringLiteral("errors")};
        for (const auto &key : keys) {
            if (!response.value(key).isArray()) {
                workerFailed(QStringLiteral("无效的跟踪结果"));
                return;
            }
        }
        for (int index = 0; index < keys.size(); ++index) {
            outputs_[index] = std::make_shared<LogicValueData>(QStringLiteral("list"), response.value(keys[index]));
        }
        status_->setText(QStringLiteral("已处理 %1 个角点")
                             .arg(response.value(QStringLiteral("status")).toArray().size()));
    } else {
        const auto image = QImage::fromData(
            QByteArray::fromBase64(response.value(QStringLiteral("image")).toString().toLatin1()), "PNG");
        const auto flow = response.value(QStringLiteral("response")).toObject();
        if (image.isNull() || (operation_ == Operation::Farneback && flow.isEmpty())) {
            workerFailed(QStringLiteral("无效的运动分析结果"));
            return;
        }
        outputs_[0] = std::make_shared<ImageData>(image);
        if (operation_ == Operation::Farneback) {
            outputs_[1] = std::make_shared<FloatResponseData>(flow);
        }
        preview_->setPixmap(QPixmap::fromImage(image).scaled(
            preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        status_->setText(QStringLiteral("%1 × %2").arg(image.width()).arg(image.height()));
    }
    for (QtNodes::PortIndex port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
        Q_EMIT dataUpdated(port);
    }
    dispatch();
}

void MotionToolsNode::clearOutputs()
{
    if (preview_) {
        preview_->clear();
    }
    for (QtNodes::PortIndex port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
        if (outputs_[port]) {
            outputs_[port].reset();
            Q_EMIT dataUpdated(port);
        }
    }
}

void MotionToolsNode::workerFailed(const QString &detail)
{
    busy_ = false;
    pending_ = false;
    clearOutputs();
    status_->setText(QStringLiteral("处理失败：%1").arg(
        detail.isEmpty() ? QStringLiteral("Python 进程已退出") : detail));
}
