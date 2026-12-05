#include "ContourAreaNode.h"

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

#include <utility>

ContourMomentsData::ContourMomentsData(QJsonObject moments) : moments_(std::move(moments)) {}

QtNodes::NodeDataType ContourMomentsData::type() const
{
    return {QStringLiteral("contour_moments"), QStringLiteral("Contour moments")};
}

const QJsonObject &ContourMomentsData::moments() const { return moments_; }

ContourAreaNode::ContourAreaNode()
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
    oriented_ = new QCheckBox(QStringLiteral("保留点序方向符号"), propertyWidget_);
    parameters->addRow(QStringLiteral("轮廓索引"), contourIndex_);
    parameters->addRow(QStringLiteral("oriented（有向面积）"), oriented_);
    propertyWidget_->hide();

    QObject::connect(contourIndex_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(oriented_, &QCheckBox::toggled, this, [this] {
        requestProcessing();
    });
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &ContourAreaNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

ContourAreaNode::~ContourAreaNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString ContourAreaNode::Name() { return QStringLiteral("ContourArea"); }
QString ContourAreaNode::name() const { return Name(); }
QString ContourAreaNode::caption() const { return QStringLiteral("轮廓面积"); }

QString ContourAreaNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port == 0 ? QStringLiteral("contours") : QString();
    }
    switch (port) {
    case 0: return QStringLiteral("area");
    case 1: return QStringLiteral("centroid");
    case 2: return QStringLiteral("moments");
    default: return {};
    }
}

bool ContourAreaNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int ContourAreaNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1U;
    }
    return type == QtNodes::PortType::Out ? 3U : 0U;
}

QtNodes::NodeDataType ContourAreaNode::dataType(QtNodes::PortType type,
                                                QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        return port == 0 ? ContoursData().type() : QtNodes::NodeDataType{};
    }
    switch (port) {
    case 0: return MeasurementValueData().type();
    case 1: return PointData().type();
    case 2: return ContourMomentsData().type();
    default: return {};
    }
}

std::shared_ptr<QtNodes::NodeData> ContourAreaNode::outData(QtNodes::PortIndex port)
{
    if (!outputIsValid_) {
        return {};
    }
    switch (port) {
    case 0: return std::make_shared<MeasurementValueData>(outputArea_);
    case 1: return centroid_ ? std::make_shared<PointData>(*centroid_) : nullptr;
    case 2: return std::make_shared<ContourMomentsData>(moments_);
    default: return {};
    }
}

void ContourAreaNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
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

QWidget *ContourAreaNode::embeddedWidget() { return widget_; }
QWidget *ContourAreaNode::propertyWidget() { return propertyWidget_; }

void ContourAreaNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void ContourAreaNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (outputIsValid_) {
        outputIsValid_ = false;
        for (QtNodes::PortIndex port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
            Q_EMIT dataUpdated(port);
        }
    }
    const int index = contourIndex_->currentIndex();
    if (!hasContoursInput_ || index < 0) {
        status_->setText(QStringLiteral("连接 contours 轮廓组"));
        return;
    }

    QJsonArray contourPoints;
    for (const QPoint &point : contours_.at(index)) {
        contourPoints.append(QJsonArray{point.x(), point.y()});
    }
    QJsonObject request{
        {QStringLiteral("contour"), contourPoints},
        {QStringLiteral("oriented"), oriented_->isChecked()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在计算第 %1 条轮廓面积").arg(index));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void ContourAreaNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/contours/contour_area/contour_area.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到轮廓面积处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void ContourAreaNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("轮廓面积计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    if (!result.value(QStringLiteral("area")).isDouble()
        || !result.value(QStringLiteral("moments")).isObject()) {
        status_->setText(QStringLiteral("Python 返回了无效的轮廓结果"));
        return;
    }
    outputArea_ = result.value(QStringLiteral("area")).toDouble();
    moments_ = result.value(QStringLiteral("moments")).toObject();
    const QJsonArray centroid = result.value(QStringLiteral("centroid")).toArray();
    centroid_.reset();
    if (centroid.size() == 2) {
        centroid_ = QPointF(centroid.at(0).toDouble(), centroid.at(1).toDouble());
    }
    outputIsValid_ = true;
    QString status = QStringLiteral("面积：%1 平方像素").arg(outputArea_, 0, 'g', 12);
    if (centroid_) {
        status += QStringLiteral("\n质心：(%1, %2)")
                      .arg(centroid_->x(), 0, 'g', 6).arg(centroid_->y(), 0, 'g', 6);
    }
    status_->setText(status);
    for (QtNodes::PortIndex port = 0; port < nPorts(QtNodes::PortType::Out); ++port) {
        Q_EMIT dataUpdated(port);
    }
}
