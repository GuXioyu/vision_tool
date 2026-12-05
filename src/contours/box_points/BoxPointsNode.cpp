#include "BoxPointsNode.h"

#include "features/GeometryLocatorNode.h"
#include "measurement/MeasurementNode.h"
#include "PythonProcessEnvironment.h"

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

BoxPointsNode::BoxPointsNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("连接 minAreaRect 的 center、width、height、angle"), widget_);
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
                     &BoxPointsNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

BoxPointsNode::~BoxPointsNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete widget_;
}

QString BoxPointsNode::Name() { return QStringLiteral("BoxPoints"); }
QString BoxPointsNode::name() const { return Name(); }
QString BoxPointsNode::caption() const { return QStringLiteral("旋转矩形顶点"); }

QString BoxPointsNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        static const QStringList inputNames = {
            QStringLiteral("center"),
            QStringLiteral("width"),
            QStringLiteral("height"),
            QStringLiteral("angle"),
        };
        return port < static_cast<QtNodes::PortIndex>(inputNames.size())
                   ? inputNames.at(static_cast<int>(port))
                   : QString();
    }
    return port == 0 ? QStringLiteral("points") : QString();
}

bool BoxPointsNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int BoxPointsNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 4U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType BoxPointsNode::dataType(QtNodes::PortType type,
                                               QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return PointData().type();
        }
        return port < 4 ? MeasurementValueData().type() : QtNodes::NodeDataType();
    }
    return port == 0 ? LocatorCornersData().type() : QtNodes::NodeDataType();
}

std::shared_ptr<QtNodes::NodeData> BoxPointsNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || !outputIsValid_) {
        return {};
    }
    return std::make_shared<LocatorCornersData>(outputPoints_);
}

void BoxPointsNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                              QtNodes::PortIndex port)
{
    if (port >= 4) {
        return;
    }
    if (port == 0) {
        const auto pointData = std::dynamic_pointer_cast<PointData>(data);
        hasInputs_[port] = pointData != nullptr;
        center_ = pointData ? pointData->point() : QPointF();
    } else {
        const auto valueData = std::dynamic_pointer_cast<MeasurementValueData>(data);
        hasInputs_[port] = valueData != nullptr;
        const double value = valueData ? valueData->value() : 0.0;
        if (port == 1) {
            width_ = value;
        } else if (port == 2) {
            height_ = value;
        } else {
            angle_ = value;
        }
    }
    requestProcessing();
}

QWidget *BoxPointsNode::embeddedWidget() { return widget_; }

void BoxPointsNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (outputIsValid_) {
        outputIsValid_ = false;
        Q_EMIT dataInvalidated(0);
    }
    if (!hasInputs_[0] || !hasInputs_[1] || !hasInputs_[2] || !hasInputs_[3]) {
        status_->setText(QStringLiteral("连接 minAreaRect 的 center、width、height、angle"));
        return;
    }

    pendingRequest_ =
        QJsonDocument(QJsonObject{
                          {QStringLiteral("box"),
                           QJsonArray{
                               QJsonArray{center_.x(), center_.y()},
                               QJsonArray{width_, height_},
                               angle_,
                           }},
                      })
            .toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在计算四个浮点顶点"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void BoxPointsNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/contours/box_points/box_points.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到旋转矩形顶点处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void BoxPointsNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("旋转矩形顶点计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonArray points = QJsonDocument::fromJson(output).object()
                                  .value(QStringLiteral("points"))
                                  .toArray();
    outputPoints_.clear();
    for (const QJsonValue &pointValue : points) {
        const QJsonArray point = pointValue.toArray();
        if (point.size() == 2) {
            outputPoints_.append(QPointF(point.at(0).toDouble(), point.at(1).toDouble()));
        }
    }
    outputIsValid_ = outputPoints_.size() == 4;
    if (!outputIsValid_) {
        status_->setText(QStringLiteral("Python 返回的顶点数量不是 4"));
        return;
    }
    status_->setText(QStringLiteral("已生成 4 个浮点坐标；顺序沿用 OpenCV 返回值"));
    Q_EMIT dataUpdated(0);
}
