#include "FloodFillNode.h"

#include "measurement/MeasurementNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <limits>

using QtNodes::NodeProcessingStatus;

FloodFillNode::FloodFillNode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_ = new QLabel(widget_);
    status_->setWordWrap(true);
    setStatus(QStringLiteral("等待图像"), NodeProcessingStatus::Empty);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    const auto addSpinBox = [this, parameters](const QString &label, int maximum) {
        auto *spinBox = new QSpinBox(propertyWidget_);
        spinBox->setRange(0, maximum);
        spinBox->setKeyboardTracking(false);
        parameters->addRow(label, spinBox);
        QObject::connect(spinBox, qOverload<int>(&QSpinBox::valueChanged),
                         this, &FloodFillNode::requestProcessing);
        return spinBox;
    };
    seedX_ = addSpinBox(QStringLiteral("seedPoint.x（种子横坐标）"), std::numeric_limits<int>::max());
    seedY_ = addSpinBox(QStringLiteral("seedPoint.y（种子纵坐标）"), std::numeric_limits<int>::max());

    colorButton_ = new QPushButton(propertyWidget_);
    colorButton_->setFixedSize(28, 24);
    parameters->addRow(QStringLiteral("newVal（填充颜色）"), colorButton_);
    updateColorButton();
    QObject::connect(colorButton_, &QPushButton::clicked, this, [this] {
        const QColor selected = QColorDialog::getColor(color_, propertyWidget_);
        if (selected.isValid()) {
            color_ = selected;
            updateColorButton();
            requestProcessing();
        }
    });

    loDiff_ = addSpinBox(QStringLiteral("loDiff（允许降低的像素值）"), 255);
    upDiff_ = addSpinBox(QStringLiteral("upDiff（允许升高的像素值）"), 255);
    connectivity_ = new QComboBox(propertyWidget_);
    connectivity_->addItem(QStringLiteral("4"), 4);
    connectivity_->addItem(QStringLiteral("8"), 8);
    parameters->addRow(QStringLiteral("connectivity（邻域连通性）"), connectivity_);
    QObject::connect(connectivity_, qOverload<int>(&QComboBox::currentIndexChanged),
                     this, &FloodFillNode::requestProcessing);
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &FloodFillNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setStatus(QStringLiteral("无法启动配置的 Python 解释器"), NodeProcessingStatus::Failed);
        }
    });
}

FloodFillNode::~FloodFillNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString FloodFillNode::Name() { return QStringLiteral("FloodFill"); }
QString FloodFillNode::name() const { return Name(); }

QJsonObject FloodFillNode::save() const
{
    QJsonObject state = NodeDelegateModel::save();
    state.insert(QStringLiteral("color"), color_.name());
    return state;
}

void FloodFillNode::load(const QJsonObject &state)
{
    NodeDelegateModel::load(state);
    const QColor restoredColor(state.value(QStringLiteral("color")).toString());
    if (restoredColor.isValid()) {
        color_ = restoredColor;
        updateColorButton();
    }
}
QString FloodFillNode::caption() const { return QStringLiteral("泛洪填充"); }

QString FloodFillNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return QStringLiteral("image");
    }
    switch (port) {
    case 0: return QStringLiteral("image");
    case 1: return QStringLiteral("mask");
    case 2: return QStringLiteral("count");
    case 3: return QStringLiteral("rect");
    case 4: return QStringLiteral("alignedMask");
    default: return {};
    }
}

bool FloodFillNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int FloodFillNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1;
    }
    return type == QtNodes::PortType::Out ? static_cast<unsigned int>(outputs_.size()) : 0;
}

QtNodes::NodeDataType FloodFillNode::dataType(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out && port == 2) {
        return MeasurementValueData().type();
    }
    if (type == QtNodes::PortType::Out && port == 3) {
        return FloodFillRectData().type();
    }
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> FloodFillNode::outData(QtNodes::PortIndex port)
{
    return port < outputs_.size() ? outputs_[port] : nullptr;
}

void FloodFillNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        inputImage_ = image ? image->image() : QImage();
        requestProcessing();
    }
}

QWidget *FloodFillNode::embeddedWidget() { return widget_; }
QWidget *FloodFillNode::propertyWidget() { return propertyWidget_; }

void FloodFillNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void FloodFillNode::setStatus(const QString &message, NodeProcessingStatus status)
{
    status_->setText(message);
    setNodeProcessingStatus(status);
    using State = QtNodes::NodeValidationState::State;
    setValidationState({status == NodeProcessingStatus::Failed ? State::Error : State::Valid,
                        message});
    Q_EMIT requestNodeUpdate();
}

void FloodFillNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (outputs_[0]) {
        outputs_.fill(nullptr);
        // The graph propagates cleared values through dataUpdated.
        for (QtNodes::PortIndex port = 0; port < outputs_.size(); ++port) {
            Q_EMIT dataUpdated(port);
        }
    }
    preview_->clear();
    if (inputImage_.isNull()) {
        setStatus(QStringLiteral("等待图像"), NodeProcessingStatus::Empty);
        return;
    }
    if (seedX_->value() >= inputImage_.width() || seedY_->value() >= inputImage_.height()) {
        setStatus(QStringLiteral("种子点必须位于图像内"), NodeProcessingStatus::Failed);
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        setStatus(QStringLiteral("无法编码输入图像"), NodeProcessingStatus::Failed);
        return;
    }
    const QJsonObject request{
        {QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64())},
        {QStringLiteral("seedPoint"), QJsonArray{seedX_->value(), seedY_->value()}},
        {QStringLiteral("newVal"), QJsonArray{color_.blue(), color_.green(), color_.red()}},
        {QStringLiteral("loDiff"), loDiff_->value()},
        {QStringLiteral("upDiff"), upDiff_->value()},
        {QStringLiteral("connectivity"), connectivity_->currentData().toInt()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    setStatus(QStringLiteral("正在填充"), NodeProcessingStatus::Processing);
    if (!requestSuperseded_) {
        startProcess();
    }
}

void FloodFillNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/segmentation/flood_fill/flood_fill.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到泛洪填充脚本"), NodeProcessingStatus::Failed);
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void FloodFillNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_.readAllStandardOutput();
    const QByteArray error = process_.readAllStandardError().trimmed();
    if (requestSuperseded_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        setStatus(QStringLiteral("泛洪填充失败：%1").arg(QString::fromUtf8(error)),
                  NodeProcessingStatus::Failed);
        return;
    }
    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const auto decodeImage = [&result](const QString &key) {
        const QByteArray bytes = QByteArray::fromBase64(result.value(key).toString().toLatin1());
        return QImage::fromData(bytes, "PNG");
    };
    const QImage image = decodeImage(QStringLiteral("image"));
    const QImage mask = decodeImage(QStringLiteral("mask"));
    const QJsonArray rectValues = result.value(QStringLiteral("rect")).toArray();
    const QJsonValue count = result.value(QStringLiteral("count"));
    if (image.isNull() || mask.isNull() || rectValues.size() != 4 || !count.isDouble()) {
        setStatus(QStringLiteral("Python 返回了无效的填充结果"), NodeProcessingStatus::Failed);
        return;
    }
    const QRect rect(rectValues[0].toInt(), rectValues[1].toInt(),
                     rectValues[2].toInt(), rectValues[3].toInt());
    outputs_[0] = std::make_shared<ImageData>(image);
    outputs_[1] = std::make_shared<ImageData>(mask);
    outputs_[2] = std::make_shared<MeasurementValueData>(count.toInt());
    outputs_[3] = std::make_shared<FloodFillRectData>(rect);
    // OpenCV pads the raw mask with a one-pixel border.
    outputs_[4] = std::make_shared<ImageData>(mask.copy(1, 1, image.width(), image.height()));
    preview_->setPixmap(QPixmap::fromImage(image).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    setStatus(QStringLiteral("填充 %1 像素；矩形 (%2, %3, %4, %5)")
                  .arg(count.toInt()).arg(rect.x()).arg(rect.y())
                  .arg(rect.width()).arg(rect.height()),
              NodeProcessingStatus::Updated);
    for (QtNodes::PortIndex port = 0; port < outputs_.size(); ++port) {
        Q_EMIT dataUpdated(port);
    }
}

void FloodFillNode::updateColorButton()
{
    colorButton_->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: %1; border:1px solid #64727a; }").arg(color_.name()));
    colorButton_->setToolTip(QStringLiteral("填充颜色：BGR (%1, %2, %3)")
                                .arg(color_.blue()).arg(color_.green()).arg(color_.red()));
}
