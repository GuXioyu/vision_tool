#include "GoodFeaturesToTrackNode.h"

#include "features/GeometryLocatorNode.h"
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
#include <QPushButton>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>

#include <limits>

GoodFeaturesToTrackNode::GoodFeaturesToTrackNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("连接灰度 image；mask 可选"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    maxCorners_ = new QSpinBox(propertyWidget_);
    maxCorners_->setRange(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
    maxCorners_->setValue(100);
    qualityLevel_ = new QDoubleSpinBox(propertyWidget_);
    qualityLevel_->setRange(0.000001, 1.0);
    qualityLevel_->setDecimals(6);
    qualityLevel_->setSingleStep(0.01);
    qualityLevel_->setValue(0.01);
    minDistance_ = new QDoubleSpinBox(propertyWidget_);
    minDistance_->setRange(0.0, std::numeric_limits<double>::max());
    minDistance_->setDecimals(std::numeric_limits<double>::digits10);
    minDistance_->setSingleStep(1.0);
    minDistance_->setValue(10.0);
    parameters->addRow(QStringLiteral("maxCorners（最多角点数）"), maxCorners_);
    parameters->addRow(QStringLiteral("qualityLevel（相对质量阈值）"), qualityLevel_);
    parameters->addRow(QStringLiteral("minDistance（最小点距像素）"), minDistance_);
    propertyWidget_->hide();

    QObject::connect(maxCorners_, qOverload<int>(&QSpinBox::valueChanged), this, [this] {
        requestProcessing();
    });
    QObject::connect(qualityLevel_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(minDistance_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(&process_, &QProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_,
                     &QProcess::finished,
                     this,
                     &GoodFeaturesToTrackNode::processFinished);
    QObject::connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

GoodFeaturesToTrackNode::~GoodFeaturesToTrackNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString GoodFeaturesToTrackNode::Name() { return QStringLiteral("GoodFeaturesToTrack"); }
QString GoodFeaturesToTrackNode::name() const { return Name(); }
QString GoodFeaturesToTrackNode::caption() const { return QStringLiteral("Shi-Tomasi 角点"); }

QString GoodFeaturesToTrackNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return QStringLiteral("image");
        }
        return port == 1 ? QStringLiteral("mask") : QString();
    }
    return port == 0 ? QStringLiteral("corners") : QString();
}

bool GoodFeaturesToTrackNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int GoodFeaturesToTrackNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType GoodFeaturesToTrackNode::dataType(QtNodes::PortType type,
                                                         QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port < 2 ? ImageData().type() : QtNodes::NodeDataType();
    }
    return port == 0 ? LocatorCornersData().type() : QtNodes::NodeDataType();
}

std::shared_ptr<QtNodes::NodeData> GoodFeaturesToTrackNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || !outputIsValid_) {
        return {};
    }
    return std::make_shared<LocatorCornersData>(outputCorners_);
}

void GoodFeaturesToTrackNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                        QtNodes::PortIndex port)
{
    if (port > 1) {
        return;
    }
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    const auto videoData = std::dynamic_pointer_cast<VideoFrameData>(data);
    inputImages_[port] = imageData ? imageData->image()
                                   : videoData ? videoData->image() : QImage();
    requestProcessing();
}

QWidget *GoodFeaturesToTrackNode::embeddedWidget() { return widget_; }
QWidget *GoodFeaturesToTrackNode::propertyWidget() { return propertyWidget_; }

void GoodFeaturesToTrackNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void GoodFeaturesToTrackNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (outputIsValid_) {
        outputCorners_.clear();
        outputIsValid_ = false;
        Q_EMIT dataInvalidated(0);
    }
    if (inputImages_[0].isNull()) {
        status_->setText(QStringLiteral("连接灰度 image；mask 可选"));
        return;
    }

    QJsonObject request;
    const QStringList keys = {QStringLiteral("image"), QStringLiteral("mask")};
    for (int index = 0; index < 2; ++index) {
        if (inputImages_[index].isNull()) {
            continue;
        }
        QByteArray imageBytes;
        QBuffer buffer(&imageBytes);
        if (!buffer.open(QIODevice::WriteOnly) || !inputImages_[index].save(&buffer, "PNG")) {
            status_->setText(QStringLiteral("无法编码输入图像"));
            return;
        }
        request.insert(keys.at(index), QString::fromLatin1(imageBytes.toBase64()));
    }
    request.insert(QStringLiteral("max_corners"), maxCorners_->value());
    request.insert(QStringLiteral("quality_level"), qualityLevel_->value());
    request.insert(QStringLiteral("min_distance"), minDistance_->value());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在检测角点"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void GoodFeaturesToTrackNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath()
        + QStringLiteral("/features/good_features_to_track/good_features_to_track.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到角点检测处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void GoodFeaturesToTrackNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("角点检测失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonArray corners = QJsonDocument::fromJson(output).object()
                                   .value(QStringLiteral("corners"))
                                   .toArray();
    outputCorners_.clear();
    for (const QJsonValue &cornerValue : corners) {
        const QJsonArray corner = cornerValue.toArray();
        if (corner.size() == 2) {
            outputCorners_.append(QPointF(corner.at(0).toDouble(), corner.at(1).toDouble()));
        }
    }
    outputIsValid_ = true;
    status_->setText(QStringLiteral("检测到 %1 个角点（像素坐标）").arg(outputCorners_.size()));
    Q_EMIT dataUpdated(0);
}
