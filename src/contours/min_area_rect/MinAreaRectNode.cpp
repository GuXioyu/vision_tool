#include "MinAreaRectNode.h"

#include "contours/CvContoursNode.h"
#include "measurement/MeasurementNode.h"
#include "PythonProcessEnvironment.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QVBoxLayout>

MinAreaRectNode::MinAreaRectNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("连接 contours 轮廓组"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    contourIndex_ = new QComboBox(propertyWidget_);
    parameters->addRow(QStringLiteral("轮廓索引"), contourIndex_);
    propertyWidget_->hide();

    QObject::connect(contourIndex_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &MinAreaRectNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

MinAreaRectNode::~MinAreaRectNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString MinAreaRectNode::Name() { return QStringLiteral("MinAreaRect"); }
QString MinAreaRectNode::name() const { return Name(); }
QString MinAreaRectNode::caption() const { return QStringLiteral("最小外接旋转矩形"); }

QString MinAreaRectNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port == 0 ? QStringLiteral("contours") : QString();
    }
    static const QStringList outputNames = {
        QStringLiteral("center"),
        QStringLiteral("width"),
        QStringLiteral("height"),
        QStringLiteral("angle"),
    };
    return port < static_cast<QtNodes::PortIndex>(outputNames.size())
               ? outputNames.at(static_cast<int>(port))
               : QString();
}

bool MinAreaRectNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int MinAreaRectNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1U;
    }
    return type == QtNodes::PortType::Out ? 4U : 0U;
}

QtNodes::NodeDataType MinAreaRectNode::dataType(QtNodes::PortType type,
                                                 QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port == 0 ? ContoursData().type() : QtNodes::NodeDataType();
    }
    if (port == 0) {
        return PointData().type();
    }
    return port < 4 ? MeasurementValueData().type() : QtNodes::NodeDataType();
}

std::shared_ptr<QtNodes::NodeData> MinAreaRectNode::outData(QtNodes::PortIndex port)
{
    if (!outputIsValid_) {
        return {};
    }
    switch (port) {
    case 0:
        return std::make_shared<PointData>(center_);
    case 1:
        return std::make_shared<MeasurementValueData>(width_);
    case 2:
        return std::make_shared<MeasurementValueData>(height_);
    case 3:
        return std::make_shared<MeasurementValueData>(angle_);
    default:
        return {};
    }
}

void MinAreaRectNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    const auto contoursData = std::dynamic_pointer_cast<ContoursData>(data);
    hasContoursInput_ = contoursData != nullptr;
    contours_ = contoursData ? contoursData->contours() : QVector<QVector<QPoint>>();
    {
        const QSignalBlocker blockIndexChanges(contourIndex_);
        const int previousIndex = contourIndex_->currentIndex();
        contourIndex_->clear();
        for (int index = 0; index < contours_.size(); ++index) {
            contourIndex_->addItem(QString::number(index), index);
        }
        if (previousIndex >= 0 && previousIndex < contourIndex_->count()) {
            contourIndex_->setCurrentIndex(previousIndex);
        }
    }
    requestProcessing();
}

QWidget *MinAreaRectNode::embeddedWidget() { return widget_; }
QWidget *MinAreaRectNode::propertyWidget() { return propertyWidget_; }

void MinAreaRectNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void MinAreaRectNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (outputIsValid_) {
        outputIsValid_ = false;
        for (QtNodes::PortIndex port = 0; port < 4; ++port) {
            Q_EMIT dataInvalidated(port);
        }
    }
    const int index = contourIndex_->currentIndex();
    if (!hasContoursInput_ || index < 0) {
        status_->setText(QStringLiteral("连接 contours 轮廓组"));
        return;
    }

    QJsonArray points;
    for (const QPoint &point : contours_.at(index)) {
        points.append(QJsonArray{point.x(), point.y()});
    }
    pendingRequest_ = QJsonDocument(
                         QJsonObject{{QStringLiteral("points"), points}})
                         .toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在计算第 %1 条轮廓的最小外接旋转矩形")
                         .arg(index));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void MinAreaRectNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/contours/min_area_rect/min_area_rect.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到最小外接矩形处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void MinAreaRectNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("最小外接矩形计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QJsonArray center = result.value(QStringLiteral("center")).toArray();
    if (center.size() != 2) {
        status_->setText(QStringLiteral("Python 返回了无效的矩形中心"));
        return;
    }
    center_ = QPointF(center.at(0).toDouble(), center.at(1).toDouble());
    width_ = result.value(QStringLiteral("width")).toDouble();
    height_ = result.value(QStringLiteral("height")).toDouble();
    angle_ = result.value(QStringLiteral("angle")).toDouble();
    outputIsValid_ = true;
    status_->setText(QStringLiteral("中心 (%1,%2)，边长 %3 × %4，角度 %5°")
                         .arg(center_.x(), 0, 'g', 8)
                         .arg(center_.y(), 0, 'g', 8)
                         .arg(width_, 0, 'g', 8)
                         .arg(height_, 0, 'g', 8)
                         .arg(angle_, 0, 'g', 8));
    for (QtNodes::PortIndex port = 0; port < 4; ++port) {
        Q_EMIT dataUpdated(port);
    }
}
