#include "FloatResponseNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <utility>

FloatResponseData::FloatResponseData(QJsonObject payload) : payload_(std::move(payload)) {}

QtNodes::NodeDataType FloatResponseData::type() const
{
    return {QStringLiteral("float_response"), QStringLiteral("Float32 response")};
}

const QJsonObject &FloatResponseData::payload() const { return payload_; }

FloatResponseNode::FloatResponseNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("等待图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    mode_ = new QComboBox(propertyWidget_);
    mode_->addItem(QStringLiteral("Sobel 导数"), QStringLiteral("sobel"));
    mode_->addItem(QStringLiteral("自定义卷积核"), QStringLiteral("filter"));
    mode_->addItem(QStringLiteral("Harris 角点响应"), QStringLiteral("harris"));
    mode_->addItem(QStringLiteral("欧氏距离变换"), QStringLiteral("distance"));
    parameters->addRow(QStringLiteral("算子"), mode_);

    auto *options = new QStackedWidget(propertyWidget_);
    axis_ = new QComboBox();
    axis_->addItem(QStringLiteral("X 方向"), QStringLiteral("x"));
    axis_->addItem(QStringLiteral("Y 方向"), QStringLiteral("y"));
    options->addWidget(axis_);
    kernel_ = new QLineEdit(QStringLiteral("0 0 0; 0 1 0; 0 0 0"));
    kernel_->setToolTip(QStringLiteral("每行数字以空格分隔，行与行以分号分隔"));
    options->addWidget(kernel_);
    auto *harris = new QWidget();
    auto *harrisForm = new QFormLayout(harris);
    harrisForm->setContentsMargins(0, 0, 0, 0);
    blockSize_ = new QSpinBox(harris);
    blockSize_->setRange(2, 99);
    k_ = new QDoubleSpinBox(harris);
    k_->setRange(0.0, 0.25);
    k_->setDecimals(3);
    k_->setSingleStep(0.001);
    k_->setValue(0.04);
    blockSize_->setKeyboardTracking(false);
    k_->setKeyboardTracking(false);
    harrisForm->addRow(QStringLiteral("邻域大小"), blockSize_);
    harrisForm->addRow(QStringLiteral("k"), k_);
    options->addWidget(harris);
    options->addWidget(new QWidget());
    parameters->addRow(options);
    propertyWidget_->hide();

    QObject::connect(mode_, &QComboBox::currentIndexChanged, this, [this, options](int index) {
        options->setCurrentIndex(index);
        requestProcessing();
    });
    QObject::connect(axis_, &QComboBox::currentIndexChanged, this, &FloatResponseNode::requestProcessing);
    QObject::connect(kernel_, &QLineEdit::editingFinished, this, &FloatResponseNode::requestProcessing);
    QObject::connect(blockSize_, &QSpinBox::valueChanged, this, &FloatResponseNode::requestProcessing);
    QObject::connect(k_, &QDoubleSpinBox::valueChanged, this, &FloatResponseNode::requestProcessing);
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &FloatResponseNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

FloatResponseNode::~FloatResponseNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString FloatResponseNode::Name() { return QStringLiteral("FloatResponse"); }
QString FloatResponseNode::name() const { return Name(); }
QString FloatResponseNode::caption() const { return QStringLiteral("图像浮点响应"); }

QString FloatResponseNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return QStringLiteral("image");
    }
    return port == 0 ? QStringLiteral("preview") : QStringLiteral("float32");
}

bool FloatResponseNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const { return true; }

unsigned int FloatResponseNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1;
    }
    return type == QtNodes::PortType::Out ? 2 : 0;
}

QtNodes::NodeDataType FloatResponseNode::dataType(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    return type == QtNodes::PortType::Out && port == 1 ? FloatResponseData().type() : ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> FloatResponseNode::outData(QtNodes::PortIndex port)
{
    if (port == 0 && !preview_.isNull()) {
        return std::make_shared<ImageData>(preview_);
    }
    if (port == 1 && !response_.isEmpty()) {
        return std::make_shared<FloatResponseData>(response_);
    }
    return {};
}

void FloatResponseNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        const auto frame = std::dynamic_pointer_cast<VideoFrameData>(data);
        input_ = image ? image->image() : frame ? frame->image() : QImage();
        requestProcessing();
    }
}

QWidget *FloatResponseNode::embeddedWidget() { return widget_; }
QWidget *FloatResponseNode::propertyWidget() { return propertyWidget_; }

void FloatResponseNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void FloatResponseNode::requestProcessing()
{
    pendingRequest_.clear();
    superseded_ = process_.state() != QProcess::NotRunning;
    if (!response_.isEmpty()) {
        response_ = {};
        preview_ = {};
        Q_EMIT dataUpdated(0);
        Q_EMIT dataUpdated(1);
    }
    if (input_.isNull()) {
        status_->setText(QStringLiteral("等待图像"));
        return;
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !input_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }
    const QJsonObject request{
        {QStringLiteral("image"), QString::fromLatin1(bytes.toBase64())},
        {QStringLiteral("mode"), mode_->currentData().toString()},
        {QStringLiteral("axis"), axis_->currentData().toString()},
        {QStringLiteral("kernel"), kernel_->text()},
        {QStringLiteral("block_size"), blockSize_->value()},
        {QStringLiteral("k"), k_->value()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在计算：%1").arg(mode_->currentText()));
    if (!superseded_) {
        startProcess();
    }
}

void FloatResponseNode::startProcess()
{
    superseded_ = false;
    runningRequest_ = std::exchange(pendingRequest_, QByteArray());
    const QString script = QCoreApplication::applicationDirPath()
                           + QStringLiteral("/features/float_response/float_response.py");
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), script});
}

void FloatResponseNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }
    const auto result = QJsonDocument::fromJson(bytes).object();
    const auto preview = QImage::fromData(
        QByteArray::fromBase64(result.value(QStringLiteral("preview")).toString().toLatin1()), "PNG");
    const auto response = result.value(QStringLiteral("response")).toObject();
    if (preview.isNull() || response.isEmpty()) {
        status_->setText(QStringLiteral("Python 返回了无效的响应"));
        return;
    }
    preview_ = preview;
    response_ = response;
    status_->setText(QStringLiteral("%1：%2 × %3").arg(mode_->currentText())
                         .arg(preview_.width()).arg(preview_.height()));
    Q_EMIT dataUpdated(0);
    Q_EMIT dataUpdated(1);
}
