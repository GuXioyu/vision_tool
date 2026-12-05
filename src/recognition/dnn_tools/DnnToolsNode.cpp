#include "DnnToolsNode.h"

#include "scripting/LogicNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"
#include "features/float_response/FloatResponseNode.h"

#include <QBuffer>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <utility>

DnnToolsNode::DnnToolsNode() : DnnToolsNode(false) {}
DnnNmsNode::DnnNmsNode() : DnnToolsNode(true) {}

DnnToolsNode::DnnToolsNode(bool nms) : nms_(nms)
{
    widget_ = new QWidget();
    status_ = new QLabel(widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *form = new QFormLayout(propertyWidget_);
    const auto addDecimal = [this, form](const QString &label, double min, double max,
                                         int decimals, double value) {
        auto *spin = new QDoubleSpinBox(propertyWidget_);
        spin->setDecimals(decimals);
        spin->setRange(min, max);
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        form->addRow(label, spin);
        QObject::connect(spin, &QDoubleSpinBox::valueChanged, this, &DnnToolsNode::requestProcessing);
        return spin;
    };
    if (nms_) {
        score_ = addDecimal(QStringLiteral("分数阈值"), 0.0, 1.0, 2, 0.25);
        iou_ = addDecimal(QStringLiteral("IoU 阈值"), 0.0, 1.0, 2, 0.45);
    } else {
        model_ = new QLineEdit(propertyWidget_);
        auto *browse = new QPushButton(QStringLiteral("选择"), propertyWidget_);
        auto *path = new QHBoxLayout();
        path->addWidget(model_);
        path->addWidget(browse);
        form->addRow(QStringLiteral("ONNX 模型"), path);
        QObject::connect(browse, &QPushButton::clicked, this, [this] {
            const QString file = QFileDialog::getOpenFileName(
                widget_, QStringLiteral("选择 ONNX 模型"), {}, QStringLiteral("ONNX (*.onnx)"));
            if (!file.isEmpty()) {
                model_->setText(file);
                requestProcessing();
            }
        });
        QObject::connect(model_, &QLineEdit::editingFinished, this, &DnnToolsNode::requestProcessing);
        const auto addSize = [this, form](const QString &label) {
            auto *spin = new QSpinBox(propertyWidget_);
            spin->setRange(1, 8192);
            spin->setValue(640);
            spin->setKeyboardTracking(false);
            form->addRow(label, spin);
            QObject::connect(spin, &QSpinBox::valueChanged, this, &DnnToolsNode::requestProcessing);
            return spin;
        };
        width_ = addSize(QStringLiteral("输入宽"));
        height_ = addSize(QStringLiteral("输入高"));
        scale_ = addDecimal(QStringLiteral("缩放系数"), -1000.0, 1000.0, 10, 1.0 / 255.0);
        scale_->setSingleStep(0.001);
        mean_ = new QLineEdit(QStringLiteral("0 0 0"), propertyWidget_);
        outputName_ = new QLineEdit(propertyWidget_);
        swap_ = new QCheckBox(QStringLiteral("交换红蓝通道"), propertyWidget_);
        swap_->setChecked(true);
        form->addRow(QStringLiteral("通道均值"), mean_);
        form->addRow(QStringLiteral("输出层名（可选）"), outputName_);
        form->addRow(swap_);
        QObject::connect(mean_, &QLineEdit::editingFinished, this, &DnnToolsNode::requestProcessing);
        QObject::connect(outputName_, &QLineEdit::editingFinished, this, &DnnToolsNode::requestProcessing);
        QObject::connect(swap_, &QCheckBox::toggled, this, &DnnToolsNode::requestProcessing);
    }
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &DnnToolsNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
    requestProcessing();
}

DnnToolsNode::~DnnToolsNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString DnnToolsNode::Name() { return QStringLiteral("DnnOnnx"); }
QString DnnToolsNode::name() const { return Name(); }
QString DnnNmsNode::Name() { return QStringLiteral("DnnNms"); }
QString DnnNmsNode::name() const { return Name(); }
QString DnnToolsNode::caption() const
{
    return nms_ ? QStringLiteral("检测框 NMS") : QStringLiteral("ONNX 推理");
}

QString DnnToolsNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex) const
{
    if (type == QtNodes::PortType::In) {
        return nms_ ? QStringLiteral("xywh + score") : QStringLiteral("image");
    }
    return nms_ ? QStringLiteral("indices") : QStringLiteral("tensor");
}

bool DnnToolsNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const { return true; }

unsigned int DnnToolsNode::nPorts(QtNodes::PortType type) const
{
    return (type == QtNodes::PortType::In || type == QtNodes::PortType::Out) ? 1U : 0U;
}

QtNodes::NodeDataType DnnToolsNode::dataType(QtNodes::PortType type, QtNodes::PortIndex) const
{
    if (nms_) {
        return LogicValueData(QStringLiteral("list"), QJsonArray()).type();
    }
    return type == QtNodes::PortType::In ? ImageData().type() : FloatResponseData().type();
}

std::shared_ptr<QtNodes::NodeData> DnnToolsNode::outData(QtNodes::PortIndex port)
{
    return port == 0 ? output_ : nullptr;
}

void DnnToolsNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    if (nms_) {
        const auto list = std::dynamic_pointer_cast<LogicValueData>(data);
        boxes_ = list ? list->value() : QJsonValue();
    } else {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        const auto frame = std::dynamic_pointer_cast<VideoFrameData>(data);
        image_ = image ? image->image() : frame ? frame->image() : QImage();
        videoInput_ = bool(frame);
        queueProcessing(videoInput_);
        return;
    }
    requestProcessing();
}

QWidget *DnnToolsNode::embeddedWidget() { return widget_; }
QWidget *DnnToolsNode::propertyWidget() { return propertyWidget_; }

void DnnToolsNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void DnnToolsNode::requestProcessing()
{
    queueProcessing(false);
}

void DnnToolsNode::queueProcessing(bool newVideoFrame)
{
    pendingRequest_.clear();
    const bool busy = process_.state() != QProcess::NotRunning;
    if (busy && !newVideoFrame) {
        superseded_ = true;
    }
    if (!newVideoFrame && output_) {
        output_.reset();
        Q_EMIT dataUpdated(0);
    }
    QJsonObject request;
    if (nms_) {
        if (!boxes_.isArray()) {
            status_->setText(QStringLiteral("等待检测框列表"));
            return;
        }
        request = {
            {QStringLiteral("operation"), QStringLiteral("nms")},
            {QStringLiteral("boxes"), boxes_},
            {QStringLiteral("score"), score_->value()},
            {QStringLiteral("iou"), iou_->value()},
        };
    } else {
        if (image_.isNull() || model_->text().trimmed().isEmpty()) {
            status_->setText(QStringLiteral("等待图像和 ONNX 模型"));
            return;
        }
        QByteArray png;
        QBuffer buffer(&png);
        if (!buffer.open(QIODevice::WriteOnly) || !image_.save(&buffer, "PNG")) {
            status_->setText(QStringLiteral("无法编码输入图像"));
            return;
        }
        request = {
            {QStringLiteral("operation"), QStringLiteral("infer")},
            {QStringLiteral("image"), QString::fromLatin1(png.toBase64())},
            {QStringLiteral("model"), model_->text().trimmed()},
            {QStringLiteral("width"), width_->value()},
            {QStringLiteral("height"), height_->value()},
            {QStringLiteral("scale"), scale_->value()},
            {QStringLiteral("mean"), mean_->text()},
            {QStringLiteral("swap_rb"), swap_->isChecked()},
            {QStringLiteral("output_name"), outputName_->text().trimmed()},
        };
    }
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在处理"));
    if (!busy) {
        startProcess();
    }
}

void DnnToolsNode::startProcess()
{
    superseded_ = false;
    runningRequest_ = std::exchange(pendingRequest_, QByteArray());
    const QString script = QCoreApplication::applicationDirPath()
                           + QStringLiteral("/recognition/dnn_tools/dnn_tools.py");
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(),
                   {QStringLiteral("-B"), QStringLiteral("-X"), QStringLiteral("utf8"), script});
}

void DnnToolsNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
    if (nms_ && result.value(QStringLiteral("indices")).isArray()) {
        const auto indices = result.value(QStringLiteral("indices")).toArray();
        output_ = std::make_shared<LogicValueData>(QStringLiteral("list"), indices);
        status_->setText(QStringLiteral("保留 %1 个框").arg(indices.size()));
    } else if (!nms_ && result.value(QStringLiteral("tensor")).isObject()) {
        const auto tensor = result.value(QStringLiteral("tensor")).toObject();
        const auto shape = QJsonDocument(tensor.value(QStringLiteral("shape")).toArray())
                               .toJson(QJsonDocument::Compact);
        output_ = std::make_shared<FloatResponseData>(tensor);
        status_->setText(QStringLiteral("输出张量 %1").arg(QString::fromUtf8(shape)));
    } else {
        status_->setText(QStringLiteral("Python 返回了无效结果"));
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    Q_EMIT dataUpdated(0);
    if (!pendingRequest_.isEmpty()) {
        startProcess();
    }
}
