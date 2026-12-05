#include "PointPolygonTestNode.h"

#include "contours/CvContoursNode.h"
#include "measurement/MeasurementNode.h"
#include "PythonProcessEnvironment.h"

#include <QCheckBox>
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
#include <QVBoxLayout>

PointPolygonTestNode::PointPolygonTestNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("连接 contours 和 pt"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    contourIndex_ = new QComboBox(propertyWidget_);
    measureDistance_ = new QCheckBox(QStringLiteral("有符号边界距离"), propertyWidget_);
    parameters->addRow(QStringLiteral("轮廓索引"), contourIndex_);
    parameters->addRow(QStringLiteral("measureDist（计算边界距离）"), measureDistance_);
    propertyWidget_->hide();

    QObject::connect(contourIndex_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(measureDistance_, &QCheckBox::toggled, this, [this] {
        requestProcessing();
    });
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &PointPolygonTestNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

PointPolygonTestNode::~PointPolygonTestNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString PointPolygonTestNode::Name() { return QStringLiteral("PointPolygonTest"); }
QString PointPolygonTestNode::name() const { return Name(); }
QString PointPolygonTestNode::caption() const { return QStringLiteral("点在轮廓内"); }

QString PointPolygonTestNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return QStringLiteral("contours");
        }
        return port == 1 ? QStringLiteral("pt") : QString();
    }
    return port == 0 ? QStringLiteral("result") : QString();
}

bool PointPolygonTestNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int PointPolygonTestNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType PointPolygonTestNode::dataType(QtNodes::PortType type,
                                                      QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return ContoursData().type();
        }
        return port == 1 ? PointData().type() : QtNodes::NodeDataType();
    }
    return port == 0 ? MeasurementValueData().type() : QtNodes::NodeDataType();
}

std::shared_ptr<QtNodes::NodeData> PointPolygonTestNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || !outputIsValid_) {
        return {};
    }
    return std::make_shared<MeasurementValueData>(outputResult_);
}

void PointPolygonTestNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                     QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto contoursData = std::dynamic_pointer_cast<ContoursData>(data);
        hasContoursInput_ = contoursData != nullptr;
        contours_ = contoursData ? contoursData->contours() : QVector<QVector<QPoint>>();
        const QSignalBlocker blockIndexChanges(contourIndex_);
        const int previousIndex = contourIndex_->currentIndex();
        contourIndex_->clear();
        for (int index = 0; index < contours_.size(); ++index) {
            contourIndex_->addItem(QString::number(index), index);
        }
        if (previousIndex >= 0 && previousIndex < contourIndex_->count()) {
            contourIndex_->setCurrentIndex(previousIndex);
        }
    } else if (port == 1) {
        const auto pointData = std::dynamic_pointer_cast<PointData>(data);
        hasPointInput_ = pointData != nullptr;
        point_ = pointData ? pointData->point() : QPointF();
    } else {
        return;
    }
    requestProcessing();
}

QWidget *PointPolygonTestNode::embeddedWidget() { return widget_; }
QWidget *PointPolygonTestNode::propertyWidget() { return propertyWidget_; }

void PointPolygonTestNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void PointPolygonTestNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (outputIsValid_) {
        outputIsValid_ = false;
        Q_EMIT dataInvalidated(0);
    }
    const int index = contourIndex_->currentIndex();
    if (!hasContoursInput_ || !hasPointInput_ || index < 0) {
        status_->setText(QStringLiteral("连接 contours 和 pt"));
        return;
    }

    QJsonArray contourPoints;
    for (const QPoint &point : contours_.at(index)) {
        contourPoints.append(QJsonArray{point.x(), point.y()});
    }
    QJsonObject request{
        {QStringLiteral("contour"), contourPoints},
        {QStringLiteral("point"), QJsonArray{point_.x(), point_.y()}},
        {QStringLiteral("measure_distance"), measureDistance_->isChecked()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在判断点与轮廓关系"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void PointPolygonTestNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath()
        + QStringLiteral("/contours/point_polygon_test/point_polygon_test.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到点在轮廓内处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void PointPolygonTestNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("点在轮廓内计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    outputResult_ = result.value(QStringLiteral("result")).toDouble();
    outputIsValid_ = true;
    if (measureDistance_->isChecked()) {
        status_->setText(QStringLiteral("带符号距离：%1（坐标单位）")
                             .arg(outputResult_, 0, 'g', 12));
    } else if (outputResult_ > 0.0) {
        status_->setText(QStringLiteral("点在轮廓内"));
    } else if (outputResult_ < 0.0) {
        status_->setText(QStringLiteral("点在轮廓外"));
    } else {
        status_->setText(QStringLiteral("点在轮廓边界上"));
    }
    Q_EMIT dataUpdated(0);
}
