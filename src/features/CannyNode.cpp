#include "features/CannyNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

CannyNode::CannyNode()
{
    widget_ = new QWidget();
    preview_ = new QPushButton(QStringLiteral("等待图像"));
    status_ = new QLabel(QStringLiteral("等待图像"));
    threshold1_ = new QSlider(Qt::Horizontal);
    threshold2_ = new QSlider(Qt::Horizontal);
    threshold1Value_ = new QLabel(QStringLiteral("50"));
    threshold2Value_ = new QLabel(QStringLiteral("150"));
    apertureSize_ = new QComboBox();
    l2Gradient_ = new QCheckBox(QStringLiteral("L2Gradient"));
    process_ = new PythonWorkerProcess(this);

    preview_->setFlat(true);
    preview_->setMinimumSize(240, 160);
    preview_->setIconSize(QSize(240, 160));
    preview_->setStyleSheet(QStringLiteral(
        "QPushButton { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"
        "QPushButton:hover { background:#E8EDF5; }"));
    status_->setWordWrap(true);
    threshold1_->setRange(0, 1000);
    threshold1_->setValue(50);
    threshold2_->setRange(0, 1000);
    threshold2_->setValue(150);
    apertureSize_->addItems({QStringLiteral("3"), QStringLiteral("5"), QStringLiteral("7")});

    auto *parameters = new QFormLayout();
    auto *threshold1Control = new QWidget();
    auto *threshold1Layout = new QHBoxLayout(threshold1Control);
    threshold1Layout->addWidget(threshold1_, 1);
    threshold1Layout->addWidget(threshold1Value_);
    threshold1Layout->setContentsMargins(0, 0, 0, 0);
    auto *threshold2Control = new QWidget();
    auto *threshold2Layout = new QHBoxLayout(threshold2Control);
    threshold2Layout->addWidget(threshold2_, 1);
    threshold2Layout->addWidget(threshold2Value_);
    threshold2Layout->setContentsMargins(0, 0, 0, 0);
    parameters->addRow(QStringLiteral("threshold1（低阈值）"), threshold1Control);
    parameters->addRow(QStringLiteral("threshold2（高阈值）"), threshold2Control);
    parameters->addRow(QStringLiteral("apertureSize（算子尺寸）"), apertureSize_);
    l2Gradient_->setText(QStringLiteral("L2Gradient（精确梯度）"));
    parameters->addRow(l2Gradient_);
    auto *layout = new QVBoxLayout(widget_);
    layout->addLayout(parameters);
    layout->addWidget(preview_);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    const auto rerun = [this] { requestEdges(); };
    QObject::connect(threshold1_, &QSlider::valueChanged, widget_, [this, rerun](int value) {
        threshold1Value_->setText(QString::number(value));
        rerun();
    });
    QObject::connect(threshold2_, &QSlider::valueChanged, widget_, [this, rerun](int value) {
        threshold2Value_->setText(QString::number(value));
        rerun();
    });
    QObject::connect(apertureSize_, qOverload<int>(&QComboBox::currentIndexChanged), widget_, rerun);
    QObject::connect(l2Gradient_, &QCheckBox::toggled, widget_, rerun);
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &CannyNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &CannyNode::processError);
}

CannyNode::~CannyNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString CannyNode::Name() { return QStringLiteral("Canny"); }
QString CannyNode::caption() const { return QStringLiteral("Canny 边缘"); }
QString CannyNode::name() const { return Name(); }

QString CannyNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port != 0) return {};
    return type == QtNodes::PortType::In ? QStringLiteral("image") : QStringLiteral("edges");
}

bool CannyNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const { return true; }
unsigned int CannyNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}
QtNodes::NodeDataType CannyNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> CannyNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) return {};
    if (inputIsVideoFrame_) return std::make_shared<VideoFrameData>(outputImage_);
    return std::make_shared<ImageData>(outputImage_);
}

void CannyNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) return;
    const auto video = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto image = std::dynamic_pointer_cast<ImageData>(data);
    inputIsVideoFrame_ = video != nullptr;
    inputImage_ = video ? video->image() : image ? image->image() : QImage();
    requestEdges();
}

QWidget *CannyNode::embeddedWidget() { return widget_; }

void CannyNode::requestEdges()
{
    invalidateOutput();
    outputImage_ = {};
    if (inputImage_.isNull()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        preview_->setIcon({});
        preview_->setText(QStringLiteral("等待图像"));
        status_->setText(QStringLiteral("等待图像"));
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("threshold1"), threshold1_->value());
    request.insert(QStringLiteral("threshold2"), threshold2_->value());
    request.insert(QStringLiteral("aperture_size"), apertureSize_->currentText().toInt());
    request.insert(QStringLiteral("l2_gradient"), l2Gradient_->isChecked());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    if (process_->state() == QProcess::NotRunning) startProcess();
    else pendingRun_ = true;
    status_->setText(QStringLiteral("正在计算 Canny 边缘…"));
}

void CannyNode::startProcess()
{
    if (pendingRequest_.isEmpty()) return;
    const QString path = QCoreApplication::applicationDirPath() + QStringLiteral("/shared/cv_image_ops.py");
    if (!QFileInfo::exists(path)) {
        status_->setText(QStringLiteral("找不到 CV 函数脚本：%1").arg(path));
        invalidateOutput();
        return;
    }
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    process_->setProcessEnvironment(pythonProcessEnvironment());
    process_->start(pythonWorkerExecutable(), {QStringLiteral("-B"), path});
}

void CannyNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_->readAllStandardOutput();
    const QByteArray error = process_->readAllStandardError().trimmed();
    if (pendingRun_) {
        if (!pendingRequest_.isEmpty()) startProcess();
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        status_->setText(QStringLiteral("Canny 处理失败：%1").arg(QString::fromUtf8(error)));
        invalidateOutput();
        return;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(output, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        status_->setText(QStringLiteral("Python 返回了无效结果"));
        invalidateOutput();
        return;
    }
    const auto result = document.object();
    const auto bytes = QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    const QImage image = QImage::fromData(bytes, "PNG");
    const auto shape = result.value(QStringLiteral("shape")).toArray();
    if (image.isNull() || shape.size() != 2 || result.value(QStringLiteral("channels")).toInt() != 1
        || image.format() != QImage::Format_Grayscale8) {
        status_->setText(QStringLiteral("Python 返回了无效边缘图"));
        invalidateOutput();
        return;
    }
    outputImage_ = image;
    preview_->setText({});
    preview_->setIcon(QPixmap::fromImage(image).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2，单通道 uint8 边缘图")
                         .arg(image.width()).arg(image.height()));
    Q_EMIT dataUpdated(0);
}

void CannyNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        status_->setText(QStringLiteral("无法启动 Python，请确认 python 在 PATH 中"));
        invalidateOutput();
    }
}

void CannyNode::invalidateOutput() { Q_EMIT dataInvalidated(0); }
