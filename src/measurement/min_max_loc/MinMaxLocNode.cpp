#include "MinMaxLocNode.h"

#include "media/MediaNodes.h"
#include "measurement/MeasurementNode.h"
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
#include <QStringList>
#include <QVBoxLayout>

MinMaxLocNode::MinMaxLocNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("连接 src 单通道图像；mask 可选"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(status_);

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &MinMaxLocNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
            invalidateOutputs();
        }
    });
}

MinMaxLocNode::~MinMaxLocNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete widget_;
}

QString MinMaxLocNode::Name() { return QStringLiteral("MinMaxLoc"); }
QString MinMaxLocNode::name() const { return Name(); }
QString MinMaxLocNode::caption() const { return QStringLiteral("图像极值位置"); }

QString MinMaxLocNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return QStringLiteral("src");
        }
        return port == 1 ? QStringLiteral("mask") : QString();
    }

    static const QStringList outputNames = {
        QStringLiteral("minVal"),
        QStringLiteral("maxVal"),
        QStringLiteral("minLoc"),
        QStringLiteral("maxLoc"),
    };
    return port < static_cast<QtNodes::PortIndex>(outputNames.size())
               ? outputNames.at(static_cast<int>(port))
               : QString();
}

bool MinMaxLocNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int MinMaxLocNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 4U : 0U;
}

QtNodes::NodeDataType MinMaxLocNode::dataType(QtNodes::PortType type,
                                              QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port < 2 ? ImageData().type() : QtNodes::NodeDataType();
    }
    if (port < 2) {
        return MeasurementValueData().type();
    }
    return port < 4 ? PointData().type() : QtNodes::NodeDataType();
}

std::shared_ptr<QtNodes::NodeData> MinMaxLocNode::outData(QtNodes::PortIndex port)
{
    if (!outputIsValid_) {
        return {};
    }
    switch (port) {
    case 0:
        return std::make_shared<MeasurementValueData>(minValue_);
    case 1:
        return std::make_shared<MeasurementValueData>(maxValue_);
    case 2:
        return std::make_shared<PointData>(minLocation_);
    case 3:
        return std::make_shared<PointData>(maxLocation_);
    default:
        return {};
    }
}

void MinMaxLocNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                              QtNodes::PortIndex port)
{
    if (port > 1) {
        return;
    }
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    const auto videoData = std::dynamic_pointer_cast<VideoFrameData>(data);
    const QImage image = imageData ? imageData->image()
                                   : videoData ? videoData->image() : QImage();
    if (port == 0) {
        srcImage_ = image;
    } else {
        maskImage_ = image;
    }
    requestProcessing();
}

QWidget *MinMaxLocNode::embeddedWidget() { return widget_; }

void MinMaxLocNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    invalidateOutputs();
    if (srcImage_.isNull()) {
        status_->setText(QStringLiteral("连接 src 单通道图像；mask 可选"));
        return;
    }

    QJsonObject request;
    const auto encodeImage = [](const QImage &image) -> QString {
        QByteArray imageBytes;
        QBuffer buffer(&imageBytes);
        if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
            return {};
        }
        return QString::fromLatin1(imageBytes.toBase64());
    };
    const QString encodedSource = encodeImage(srcImage_);
    if (encodedSource.isEmpty()) {
        status_->setText(QStringLiteral("无法编码 src 图像"));
        return;
    }
    request.insert(QStringLiteral("src"), encodedSource);
    if (!maskImage_.isNull()) {
        const QString encodedMask = encodeImage(maskImage_);
        if (encodedMask.isEmpty()) {
            status_->setText(QStringLiteral("无法编码 mask 图像"));
            return;
        }
        request.insert(QStringLiteral("mask"), encodedMask);
    }

    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在查找单通道图像极值"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void MinMaxLocNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/measurement/min_max_loc/min_max_loc.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到图像极值处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void MinMaxLocNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("图像极值计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QJsonArray minLocation = result.value(QStringLiteral("min_location")).toArray();
    const QJsonArray maxLocation = result.value(QStringLiteral("max_location")).toArray();
    if (minLocation.size() != 2 || maxLocation.size() != 2) {
        status_->setText(QStringLiteral("Python 返回了无效的极值位置"));
        return;
    }
    minValue_ = result.value(QStringLiteral("min_value")).toDouble();
    maxValue_ = result.value(QStringLiteral("max_value")).toDouble();
    minLocation_ = QPointF(minLocation.at(0).toInt(), minLocation.at(1).toInt());
    maxLocation_ = QPointF(maxLocation.at(0).toInt(), maxLocation.at(1).toInt());
    outputIsValid_ = true;
    status_->setText(QStringLiteral("min=%1 @ (%2,%3)，max=%4 @ (%5,%6)")
                         .arg(minValue_, 0, 'g', 12)
                         .arg(minLocation_.x())
                         .arg(minLocation_.y())
                         .arg(maxValue_, 0, 'g', 12)
                         .arg(maxLocation_.x())
                         .arg(maxLocation_.y()));
    for (QtNodes::PortIndex port = 0; port < 4; ++port) {
        Q_EMIT dataUpdated(port);
    }
}

void MinMaxLocNode::invalidateOutputs()
{
    if (!outputIsValid_) {
        return;
    }
    outputIsValid_ = false;
    for (QtNodes::PortIndex port = 0; port < 4; ++port) {
        Q_EMIT dataInvalidated(port);
    }
}
