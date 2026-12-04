#include "CLAHENode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDoubleSpinBox>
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

CLAHENode::CLAHENode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(QStringLiteral("等待单通道图像"), widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#172027; color:#d9e0e4; }"));
    status_ = new QLabel(QStringLiteral("连接 8/16 位单通道 src 图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    clipLimit_ = new QDoubleSpinBox(propertyWidget_);
    clipLimit_->setRange(std::numeric_limits<double>::lowest(),
                         std::numeric_limits<double>::max());
    clipLimit_->setDecimals(std::numeric_limits<double>::digits10);
    clipLimit_->setSingleStep(1.0);
    clipLimit_->setValue(40.0);
    clipLimit_->setToolTip(QStringLiteral("限制局部对比度增强；较大值可能让噪声更明显。"));
    gridColumns_ = new QSpinBox(propertyWidget_);
    gridColumns_->setRange(1, std::numeric_limits<int>::max());
    gridColumns_->setValue(8);
    gridRows_ = new QSpinBox(propertyWidget_);
    gridRows_->setRange(1, std::numeric_limits<int>::max());
    gridRows_->setValue(8);
    parameters->addRow(QStringLiteral("clipLimit（对比度限制）"), clipLimit_);
    parameters->addRow(QStringLiteral("tileGridSize 列数"), gridColumns_);
    parameters->addRow(QStringLiteral("tileGridSize 行数"), gridRows_);
    propertyWidget_->hide();

    QObject::connect(clipLimit_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(gridColumns_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(gridRows_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(&process_, &QProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &QProcess::finished, this, &CLAHENode::processFinished);
    QObject::connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

CLAHENode::~CLAHENode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString CLAHENode::Name() { return QStringLiteral("CLAHE"); }
QString CLAHENode::name() const { return Name(); }
QString CLAHENode::caption() const { return QStringLiteral("局部直方图均衡"); }

QString CLAHENode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::Out) {
        return port == 0 ? QStringLiteral("dst") : QString();
    }
    static const std::array<QString, 2> captions = {
        QStringLiteral("src"),
        QStringLiteral("dst"),
    };
    return port < captions.size() ? captions[port] : QString();
}

bool CLAHENode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int CLAHENode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType CLAHENode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> CLAHENode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    return std::make_shared<ImageData>(outputImage_);
}

void CLAHENode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port >= inputImages_.size()) {
        return;
    }
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    inputImages_[port] = imageData ? imageData->image() : QImage();
    requestProcessing();
}

QWidget *CLAHENode::embeddedWidget() { return widget_; }
QWidget *CLAHENode::propertyWidget() { return propertyWidget_; }

void CLAHENode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void CLAHENode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputImage_.isNull()) {
        outputImage_ = {};
        preview_->clear();
        Q_EMIT dataInvalidated(0);
    }
    if (inputImages_[0].isNull()) {
        preview_->setText(QStringLiteral("等待 src 单通道图像"));
        status_->setText(QStringLiteral("连接 8/16 位单通道 src 图像"));
        return;
    }

    QJsonObject request;
    const std::array<QString, 2> keys = {
        QStringLiteral("src"),
        QStringLiteral("destination_image"),
    };
    for (size_t index = 0; index < inputImages_.size(); ++index) {
        if (inputImages_[index].isNull()) {
            continue;
        }
        QByteArray imageBytes;
        QBuffer buffer(&imageBytes);
        if (!buffer.open(QIODevice::WriteOnly) || !inputImages_[index].save(&buffer, "PNG")) {
            status_->setText(QStringLiteral("无法编码输入图像"));
            return;
        }
        request.insert(keys[index], QString::fromLatin1(imageBytes.toBase64()));
    }
    request.insert(QStringLiteral("clip_limit"), clipLimit_->value());
    request.insert(QStringLiteral("tile_grid_size"),
                   QJsonArray{gridColumns_->value(), gridRows_->value()});

    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(QStringLiteral("正在进行局部直方图均衡"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void CLAHENode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/color/clahe/clahe.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到 CLAHE 处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void CLAHENode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("局部直方图均衡失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的 CLAHE 图像"));
        return;
    }

    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2，单通道 %3")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height())
                         .arg(result.value(QStringLiteral("dtype")).toString()));
    Q_EMIT dataUpdated(0);
}
