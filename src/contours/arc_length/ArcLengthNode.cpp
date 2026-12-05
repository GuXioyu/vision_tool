#include "ArcLengthNode.h"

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

ArcLengthNode::ArcLengthNode()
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
    closed_ = new QCheckBox(QStringLiteral("闭合曲线"), propertyWidget_);
    closed_->setChecked(true);
    parameters->addRow(QStringLiteral("轮廓索引"), contourIndex_);
    parameters->addRow(QStringLiteral("closed（包含首尾连线）"), closed_);
    propertyWidget_->hide();

    QObject::connect(contourIndex_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(closed_, &QCheckBox::toggled, this, [this] {
        requestProcessing();
    });
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &ArcLengthNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

ArcLengthNode::~ArcLengthNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString ArcLengthNode::Name() { return QStringLiteral("ArcLength"); }
QString ArcLengthNode::name() const { return Name(); }
QString ArcLengthNode::caption() const { return QStringLiteral("轮廓周长"); }

QString ArcLengthNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port != 0) {
        return {};
    }
    return type == QtNodes::PortType::In ? QStringLiteral("contours")
                                         : QStringLiteral("length");
}

bool ArcLengthNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int ArcLengthNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 1U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType ArcLengthNode::dataType(QtNodes::PortType type,
                                               QtNodes::PortIndex port) const
{
    if (port != 0) {
        return {};
    }
    return type == QtNodes::PortType::In ? ContoursData().type()
                                         : MeasurementValueData().type();
}

std::shared_ptr<QtNodes::NodeData> ArcLengthNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || !outputIsValid_) {
        return {};
    }
    return std::make_shared<MeasurementValueData>(outputLength_);
}

void ArcLengthNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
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

QWidget *ArcLengthNode::embeddedWidget() { return widget_; }
QWidget *ArcLengthNode::propertyWidget() { return propertyWidget_; }

void ArcLengthNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void ArcLengthNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (outputIsValid_) {
        outputIsValid_ = false;
        Q_EMIT dataInvalidated(0);
    }
    const int index = contourIndex_->currentIndex();
    if (!hasContoursInput_ || index < 0) {
        status_->setText(QStringLiteral("连接 contours 轮廓组"));
        return;
    }

    QJsonArray curvePoints;
    for (const QPoint &point : contours_.at(index)) {
        curvePoints.append(QJsonArray{point.x(), point.y()});
    }
    QJsonObject request{
        {QStringLiteral("curve"), curvePoints},
        {QStringLiteral("closed"), closed_->isChecked()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在计算第 %1 条轮廓周长").arg(index));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void ArcLengthNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/contours/arc_length/arc_length.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到轮廓周长处理脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void ArcLengthNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("轮廓周长计算失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    outputLength_ = result.value(QStringLiteral("length")).toDouble();
    outputIsValid_ = true;
    status_->setText(QStringLiteral("周长：%1 像素").arg(outputLength_, 0, 'g', 12));
    Q_EMIT dataUpdated(0);
}
