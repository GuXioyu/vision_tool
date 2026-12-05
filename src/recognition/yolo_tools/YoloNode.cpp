#include "YoloNode.h"

#include "scripting/LogicNode.h"
#include "media/MediaNodes.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>

YoloNode::YoloNode()
{
    widget_ = new QWidget();
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    preview_ = new QLabel(widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    layout->addWidget(preview_);
    status_ = new QLabel(QStringLiteral("请选择本地 .pt 权重"), widget_);
    status_->setWordWrap(true);
    status_->setMaximumWidth(240);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *form = new QFormLayout(propertyWidget_);
    auto *modelRow = new QHBoxLayout();
    model_ = new QLineEdit(propertyWidget_);
    model_->setReadOnly(true);
    auto *browse = new QPushButton(QStringLiteral("浏览…"), propertyWidget_);
    browse->setToolTip(QStringLiteral("只打开来源可信的 .pt 权重"));
    modelRow->addWidget(model_);
    modelRow->addWidget(browse);
    form->addRow(QStringLiteral("模型权重"), modelRow);
    confidence_ = new QDoubleSpinBox(propertyWidget_);
    confidence_->setRange(0.0, 1.0);
    confidence_->setSingleStep(0.05);
    confidence_->setValue(0.25);
    confidence_->setKeyboardTracking(false);
    form->addRow(QStringLiteral("置信度"), confidence_);
    imageSize_ = new QSpinBox(propertyWidget_);
    imageSize_->setRange(32, 4096);
    imageSize_->setSingleStep(32);
    imageSize_->setValue(640);
    imageSize_->setKeyboardTracking(false);
    form->addRow(QStringLiteral("推理尺寸"), imageSize_);
    propertyWidget_->hide();
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(
            propertyWidget_, QStringLiteral("选择可信的 YOLO 权重"), model_->text(), QStringLiteral("YOLO 权重 (*.pt)"));
        if (!path.isEmpty()) {
            model_->setText(path);
            requestProcessing(true);
        }
    });
    connect(confidence_, &QDoubleSpinBox::valueChanged, this, [this] { requestProcessing(true); });
    connect(imageSize_, &QSpinBox::valueChanged, this, [this] { requestProcessing(true); });

    connect(&worker_, &QProcess::started, this, &YoloNode::dispatch);
    connect(&worker_, &QProcess::readyReadStandardOutput, this, &YoloNode::readResponse);
    connect(&worker_, &QProcess::readyReadStandardError, this, [this] {
        workerError_.append(worker_.readAllStandardError());
        workerError_ = workerError_.right(2048);
    });
    connect(&worker_, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        const QString detail = QString::fromUtf8(workerError_).trimmed().right(300);
        workerFailed(detail.isEmpty() ? QStringLiteral("Python 进程已退出") : detail);
    });
    connect(&worker_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            workerFailed(QStringLiteral("无法启动 YOLO Python：%1").arg(worker_.errorString()));
        }
    });
}

YoloNode::~YoloNode()
{
    worker_.disconnect(this);
    if (worker_.state() != QProcess::NotRunning) {
        worker_.kill();
        worker_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString YoloNode::Name() { return QStringLiteral("UltralyticsYolo"); }
QString YoloNode::name() const { return Name(); }
QString YoloNode::caption() const { return QStringLiteral("YOLO 推理"); }

QString YoloNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return QStringLiteral("image");
    }
    return QStringList{QStringLiteral("preview"), QStringLiteral("detections"), QStringLiteral("polygons")}.value(port);
}

bool YoloNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const { return true; }

unsigned int YoloNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1;
    }
    return type == QtNodes::PortType::Out ? outputs_.size() : 0;
}

QtNodes::NodeDataType YoloNode::dataType(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In || port == 0) {
        return ImageData().type();
    }
    return LogicValueData(QStringLiteral("list"), QJsonArray()).type();
}

std::shared_ptr<QtNodes::NodeData> YoloNode::outData(QtNodes::PortIndex port)
{
    return port < outputs_.size() ? outputs_[port] : nullptr;
}

void YoloNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex)
{
    const auto picture = std::dynamic_pointer_cast<ImageData>(data);
    const auto frame = std::dynamic_pointer_cast<VideoFrameData>(data);
    const QImage next = picture ? picture->image() : frame ? frame->image() : QImage();
    const bool invalidate = !frame || next.isNull() || next.size() != image_.size();
    image_ = next;
    requestProcessing(invalidate);
}

QWidget *YoloNode::embeddedWidget() { return widget_; }
QWidget *YoloNode::propertyWidget() { return propertyWidget_; }

void YoloNode::restorePropertyWidget()
{
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

void YoloNode::requestProcessing(bool invalidate)
{
    if (invalidate) {
        ++revision_;
        clearOutputs();
    }
    pending_ = !model_->text().isEmpty() && !image_.isNull();
    if (!pending_) {
        status_->setText(model_->text().isEmpty() ? QStringLiteral("请选择本地 .pt 权重")
                                                  : QStringLiteral("等待图像或视频帧"));
        return;
    }
    if (worker_.state() != QProcess::NotRunning) {
        if (invalidate) {
            status_->setText(QStringLiteral("正在推理"));
        }
        dispatch();
        return;
    }

    const QString interpreter = QStringLiteral(YOLO_PYTHON_EXECUTABLE);
    auto environment = QProcessEnvironment::systemEnvironment();
#ifdef Q_OS_WIN
    const QString libraryBin = QFileInfo(interpreter).absolutePath() + QStringLiteral("/Library/bin");
    if (QDir(libraryBin).exists()) {
        environment.insert(QStringLiteral("PATH"),
                           QDir::toNativeSeparators(libraryBin) + QDir::listSeparator()
                               + environment.value(QStringLiteral("PATH")));
    }
#endif
    workerError_.clear();
    worker_.setProcessEnvironment(environment);
    const QString script = QCoreApplication::applicationDirPath() + QStringLiteral("/recognition/yolo_tools/yolo_tools.py");
    status_->setText(QStringLiteral("正在启动 YOLO"));
    worker_.start(interpreter, {QStringLiteral("-I"), QStringLiteral("-B"), QStringLiteral("-X"),
                                QStringLiteral("utf8"), QStringLiteral("-u"), script});
}

void YoloNode::dispatch()
{
    // Keep one request in flight; subsequent video frames replace the pending frame.
    if (busy_ || !pending_ || worker_.state() != QProcess::Running) {
        return;
    }
    pending_ = false;
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image_.save(&buffer, "PNG")) {
        workerFailed(QStringLiteral("无法编码输入图像"));
        return;
    }

    const QJsonObject request{
        {QStringLiteral("model"), model_->text()},
        {QStringLiteral("image"), QString::fromLatin1(png.toBase64())},
        {QStringLiteral("conf"), confidence_->value()},
        {QStringLiteral("imgsz"), imageSize_->value()},
    };
    busy_ = true;
    runningRevision_ = revision_;
    if (worker_.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n') < 0) {
        workerFailed(QStringLiteral("无法发送输入图像"));
    }
}

void YoloNode::readResponse()
{
    if (!worker_.canReadLine()) {
        return;
    }
    const auto response = QJsonDocument::fromJson(worker_.readLine()).object();
    busy_ = false;
    if (runningRevision_ != revision_) {
        dispatch();
        return;
    }

    const auto image = QImage::fromData(
        QByteArray::fromBase64(response.value(QStringLiteral("image")).toString().toLatin1()), "PNG");
    const auto detections = response.value(QStringLiteral("detections"));
    const auto polygons = response.value(QStringLiteral("polygons"));
    if (image.isNull() || !detections.isArray() || !polygons.isArray()) {
        clearOutputs();
        status_->setText(QStringLiteral("推理失败：%1").arg(
            response.value(QStringLiteral("error")).toString(QStringLiteral("无效的 Python 响应")).left(300)));
    } else {
        outputs_[0] = std::make_shared<ImageData>(image);
        outputs_[1] = std::make_shared<LogicValueData>(QStringLiteral("list"), detections);
        outputs_[2] = std::make_shared<LogicValueData>(QStringLiteral("list"), polygons);
        preview_->setPixmap(QPixmap::fromImage(image).scaled(
            preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        status_->setText(QStringLiteral("检测到 %1 个目标").arg(detections.toArray().size()));
        for (QtNodes::PortIndex port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
            Q_EMIT dataUpdated(port);
        }
    }
    dispatch();
}

void YoloNode::clearOutputs()
{
    preview_->clear();
    for (QtNodes::PortIndex port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
        if (outputs_[port]) {
            outputs_[port].reset();
            Q_EMIT dataUpdated(port);
        }
    }
}

void YoloNode::workerFailed(const QString &detail)
{
    busy_ = false;
    pending_ = false;
    clearOutputs();
    status_->setText(QStringLiteral("推理失败：%1").arg(detail));
}
