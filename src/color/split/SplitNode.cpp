#include "SplitNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

using QtNodes::NodeProcessingStatus;

SplitNode::SplitNode()
{
    widget_ = new QWidget();

    status_ = new QLabel(widget_);
    status_->setWordWrap(true);
    setStatus(QStringLiteral("连接三通道 BGR 图像"), NodeProcessingStatus::Empty);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QVBoxLayout(propertyWidget_);
    auto *description = new QLabel(
        QStringLiteral("输入：三通道 BGR 图像\n输出：B、G、R 三张单通道灰度图"),
        propertyWidget_);
    description->setWordWrap(true);
    parameters->addWidget(description);
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &SplitNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            setStatus(QStringLiteral("无法启动配置的 Python 解释器"), NodeProcessingStatus::Failed);
        }
    });
}

SplitNode::~SplitNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString SplitNode::Name() { return QStringLiteral("Split"); }
QString SplitNode::name() const { return Name(); }
QString SplitNode::caption() const { return QStringLiteral("通道拆分"); }

QString SplitNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port == 0 ? QStringLiteral("src") : QString();
    }
    static const std::array<QString, 3> outputNames = {
        QStringLiteral("B"),
        QStringLiteral("G"),
        QStringLiteral("R"),
    };
    return port < outputNames.size() ? outputNames[port] : QString();
}

bool SplitNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int SplitNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1U;
    }
    return type == QtNodes::PortType::Out ? 3U : 0U;
}

QtNodes::NodeDataType SplitNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> SplitNode::outData(QtNodes::PortIndex port)
{
    if (port >= outputImages_.size() || outputImages_[port].isNull()) {
        return {};
    }
    if (sourceIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImages_[port]);
    }
    return std::make_shared<ImageData>(outputImages_[port]);
}

void SplitNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    sourceIsVideoFrame_ = videoFrame != nullptr;
    inputImage_ = videoFrame ? videoFrame->image() : imageData ? imageData->image() : QImage();
    requestProcessing();
}

QWidget *SplitNode::embeddedWidget() { return widget_; }
QWidget *SplitNode::propertyWidget() { return propertyWidget_; }

void SplitNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void SplitNode::setStatus(const QString &message, NodeProcessingStatus status)
{
    status_->setText(message);
    setNodeProcessingStatus(status);
    using State = QtNodes::NodeValidationState::State;
    setValidationState({status == NodeProcessingStatus::Failed ? State::Error : State::Valid,
                        message});
    Q_EMIT requestNodeUpdate();
}

void SplitNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    for (QtNodes::PortIndex port = 0; port < outputImages_.size(); ++port) {
        if (!outputImages_[port].isNull()) {
            outputImages_[port] = {};
            Q_EMIT dataInvalidated(port);
        }
    }
    if (inputImage_.isNull()) {
        setStatus(QStringLiteral("连接三通道 BGR 图像"), NodeProcessingStatus::Empty);
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        setStatus(QStringLiteral("无法编码输入图像"), NodeProcessingStatus::Failed);
        return;
    }
    pendingRequest_ =
        QJsonDocument(QJsonObject{{QStringLiteral("image"),
                                   QString::fromLatin1(imageBytes.toBase64())}})
            .toJson(QJsonDocument::Compact);
    setStatus(QStringLiteral("正在拆分 B、G、R 三个通道"), NodeProcessingStatus::Processing);
    if (!requestSuperseded_) {
        startProcess();
    }
}

void SplitNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/color/split/split.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到通道拆分处理脚本"), NodeProcessingStatus::Failed);
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void SplitNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("通道拆分失败：%1").arg(QString::fromUtf8(error)),
                  NodeProcessingStatus::Failed);
        return;
    }

    const QJsonArray channels =
        QJsonDocument::fromJson(output).object().value(QStringLiteral("channels")).toArray();
    for (QtNodes::PortIndex port = 0; port < outputImages_.size(); ++port) {
        const QByteArray imageBytes =
            QByteArray::fromBase64(channels.at(static_cast<int>(port)).toString().toLatin1());
        outputImages_[port] = QImage::fromData(imageBytes, "PNG");
        if (outputImages_[port].isNull()) {
            outputImages_.fill({});
            setStatus(QStringLiteral("Python 返回了无效的通道图像"), NodeProcessingStatus::Failed);
            return;
        }
    }
    setStatus(QStringLiteral("已输出 B、G、R 三个单通道图像"), NodeProcessingStatus::Updated);
    for (QtNodes::PortIndex port = 0; port < outputImages_.size(); ++port) {
        Q_EMIT dataUpdated(port);
    }
}
