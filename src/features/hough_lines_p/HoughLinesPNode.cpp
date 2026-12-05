#include "HoughLinesPNode.h"

#include "contours/CvContoursNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <limits>
#include <utility>

HoughLinesPNode::HoughLinesPNode()
{
    widget_ = new QWidget();
    status_ = new QLabel(QStringLiteral("等待边缘图"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    const auto addParameter = [this, parameters](const QString &label, int min, int value) {
        auto *spin = new QSpinBox(propertyWidget_);
        spin->setRange(min, std::numeric_limits<int>::max());
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        parameters->addRow(label, spin);
        QObject::connect(spin, qOverload<int>(&QSpinBox::valueChanged),
                         this, &HoughLinesPNode::requestProcessing);
        return spin;
    };
    threshold_ = addParameter(QStringLiteral("threshold（投票阈值）"), 1, 50);
    minLineLength_ = addParameter(QStringLiteral("minLineLength（最短线长，像素）"), 0, 50);
    maxLineGap_ = addParameter(QStringLiteral("maxLineGap（最大间隙，像素）"), 0, 10);
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &HoughLinesPNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

HoughLinesPNode::~HoughLinesPNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString HoughLinesPNode::Name() { return QStringLiteral("HoughLinesP"); }
QString HoughLinesPNode::caption() const { return QStringLiteral("霍夫线段检测"); }
QString HoughLinesPNode::name() const { return Name(); }

QString HoughLinesPNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex) const
{
    return type == QtNodes::PortType::In ? QStringLiteral("edges") : QStringLiteral("segments");
}

bool HoughLinesPNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int HoughLinesPNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType HoughLinesPNode::dataType(QtNodes::PortType type, QtNodes::PortIndex) const
{
    return type == QtNodes::PortType::In ? ImageData().type() : ContoursData().type();
}

std::shared_ptr<QtNodes::NodeData> HoughLinesPNode::outData(QtNodes::PortIndex port)
{
    return port == 0 ? output_ : nullptr;
}

void HoughLinesPNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        inputImage_ = image ? image->image() : QImage();
        requestProcessing();
    }
}

QWidget *HoughLinesPNode::embeddedWidget() { return widget_; }
QWidget *HoughLinesPNode::propertyWidget() { return propertyWidget_; }

void HoughLinesPNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void HoughLinesPNode::requestProcessing()
{
    pendingRequest_.clear();
    superseded_ = process_.state() != QProcess::NotRunning;
    if (output_) {
        output_.reset();
        Q_EMIT dataUpdated(0);
    }
    if (inputImage_.isNull()) {
        status_->setText(QStringLiteral("等待边缘图"));
        return;
    }

    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码边缘图"));
        return;
    }
    const QJsonObject request{
        {QStringLiteral("image"), QString::fromLatin1(bytes.toBase64())},
        {QStringLiteral("threshold"), threshold_->value()},
        {QStringLiteral("minLineLength"), minLineLength_->value()},
        {QStringLiteral("maxLineGap"), maxLineGap_->value()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在检测线段"));
    if (!superseded_) {
        startProcess();
    }
}

void HoughLinesPNode::startProcess()
{
    superseded_ = false;
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/features/hough_lines_p/hough_lines_p.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到线段检测脚本"));
        return;
    }
    runningRequest_ = std::exchange(pendingRequest_, QByteArray());
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void HoughLinesPNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray bytes = process_.readAllStandardOutput();
    const QByteArray error = process_.readAllStandardError().trimmed();
    if (superseded_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        status_->setText(QStringLiteral("线段检测失败：%1").arg(QString::fromUtf8(error)));
        return;
    }
    const QJsonValue value = QJsonDocument::fromJson(bytes).object().value(QStringLiteral("segments"));
    if (!value.isArray()) {
        status_->setText(QStringLiteral("Python 返回了无效的线段数据"));
        return;
    }
    QVector<QVector<QPoint>> segments;
    const QJsonArray segmentValues = value.toArray();
    for (const QJsonValue &segment : segmentValues) {
        QVector<QPoint> points;
        const QJsonArray endpoints = segment.toArray();
        for (const QJsonValue &endpoint : endpoints) {
            const QJsonArray xy = endpoint.toArray();
            points.append(QPoint(xy.at(0).toInt(), xy.at(1).toInt()));
        }
        segments.append(points);
    }
    status_->setText(QStringLiteral("检出 %1 条线段").arg(segments.size()));
    output_ = std::make_shared<ContoursData>(std::move(segments), inputImage_);
    Q_EMIT dataUpdated(0);
}
