#include "features/GeometryLocatorNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <utility>

LocatorCornersData::LocatorCornersData(QVector<QPointF> corners)
    : corners_(std::move(corners))
{}

QtNodes::NodeDataType LocatorCornersData::type() const
{
    return {QStringLiteral("points4"), QStringLiteral("Four corners")};
}

const QVector<QPointF> &LocatorCornersData::corners() const
{
    return corners_;
}

LocatorScoreData::LocatorScoreData(double score)
    : score_(score)
{}

QtNodes::NodeDataType LocatorScoreData::type() const
{
    return {QStringLiteral("float"), QStringLiteral("Match score")};
}

double LocatorScoreData::score() const
{
    return score_;
}

GeometryLocatorNode::GeometryLocatorNode()
{
    widget_ = new QWidget();
    method_ = new QComboBox();
    visualization_ = new QComboBox();
    threshold_ = new QDoubleSpinBox();
    showCorners_ = new QCheckBox(QStringLiteral("位置四角点"));
    showScore_ = new QCheckBox(QStringLiteral("匹配分数"));
    showRectified_ = new QCheckBox(QStringLiteral("校正后的定位区域"));
    status_ = new QLabel(QStringLiteral("等待两张图像"));
    process_ = new PythonWorkerProcess(this);

    method_->addItem(QStringLiteral("模板匹配"), QStringLiteral("template"));
    method_->addItem(QStringLiteral("ORB 特征匹配"), QStringLiteral("orb"));
    method_->addItem(QStringLiteral("SIFT 特征匹配"), QStringLiteral("sift"));
    visualization_->addItem(QStringLiteral("不输出匹配图"), QString());
    visualization_->addItem(QStringLiteral("筛选后的匹配图"), QStringLiteral("filtered"));
    visualization_->addItem(QStringLiteral("KNN 候选匹配图"), QStringLiteral("knn"));
    threshold_->setDecimals(2);
    threshold_->setSingleStep(0.05);
    threshold_->setRange(-1.0, 1.0);
    threshold_->setValue(0.8);
    status_->setWordWrap(true);


    auto *settings = new QHBoxLayout();
    settings->addWidget(method_);
    settings->addWidget(new QLabel(QStringLiteral("匹配阈值")));
    settings->addWidget(threshold_);

    auto *layout = new QVBoxLayout(widget_);
    layout->addLayout(settings);
    layout->addWidget(showCorners_);
    layout->addWidget(showScore_);
    layout->addWidget(visualization_);
    layout->addWidget(showRectified_);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    QObject::connect(method_, qOverload<int>(&QComboBox::currentIndexChanged), widget_, [this] {
        updateMethod();
    });
    QObject::connect(threshold_, qOverload<double>(&QDoubleSpinBox::valueChanged), widget_, [this] {
        requestMatching();
    });
    QObject::connect(showCorners_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(showScore_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(visualization_, &QComboBox::currentIndexChanged,
                     this, &GeometryLocatorNode::updateOutputPorts);
    QObject::connect(showRectified_, &QCheckBox::toggled,
                     this, &GeometryLocatorNode::updateOutputPorts);
    QObject::connect(process_,
                     &PythonWorkerProcess::started,
                     this,
                     [this] {
                         process_->write(runningRequest_);
                         process_->closeWriteChannel();
                     });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &GeometryLocatorNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &GeometryLocatorNode::processError);

    updateMethod();
}

GeometryLocatorNode::~GeometryLocatorNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString GeometryLocatorNode::Name()
{
    return QStringLiteral("Geometry Locator");
}

QString GeometryLocatorNode::caption() const
{
    return QStringLiteral("几何定位");
}

QString GeometryLocatorNode::name() const
{
    return Name();
}

QString GeometryLocatorNode::portCaption(QtNodes::PortType portType,
                                         QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        return portIndex == 0 ? QStringLiteral("image") : QStringLiteral("template");
    }

    if (portIndex >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(portIndex))) {
    case OutputPort::Corners: return QStringLiteral("corners");
    case OutputPort::Score: return QStringLiteral("score");
    case OutputPort::MatchImage: return QStringLiteral("matches");
    case OutputPort::RectifiedImage: return QStringLiteral("rectified");
    }
    return {};
}

bool GeometryLocatorNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int GeometryLocatorNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::In ? 2U
                                             : static_cast<unsigned int>(outputPorts_.size());
}

QtNodes::NodeDataType GeometryLocatorNode::dataType(QtNodes::PortType portType,
                                                    QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        return ImageData().type();
    }
    if (portIndex >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(portIndex))) {
    case OutputPort::Corners: return LocatorCornersData().type();
    case OutputPort::Score: return LocatorScoreData().type();
    case OutputPort::MatchImage: return ImageData().type();
    case OutputPort::RectifiedImage: return ImageData().type();
    }
    return {};
}

std::shared_ptr<QtNodes::NodeData> GeometryLocatorNode::outData(QtNodes::PortIndex port)
{
    if (port >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(port))) {
    case OutputPort::Corners:
        return corners_.isEmpty() ? nullptr : std::make_shared<LocatorCornersData>(corners_);
    case OutputPort::Score:
        return std::make_shared<LocatorScoreData>(score_);
    case OutputPort::MatchImage:
        return matchImage_.isNull() ? nullptr : std::make_shared<ImageData>(matchImage_);
    case OutputPort::RectifiedImage:
        return rectifiedImage_.isNull() ? nullptr : std::make_shared<ImageData>(rectifiedImage_);
    }
    return {};
}

void GeometryLocatorNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                    QtNodes::PortIndex port)
{
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    if (port == 0) {
        image_ = imageData ? imageData->image() : QImage();
    } else if (port == 1) {
        template_ = imageData ? imageData->image() : QImage();
    } else {
        return;
    }

    requestMatching();
}

QWidget *GeometryLocatorNode::embeddedWidget()
{
    return widget_;
}

void GeometryLocatorNode::updateMethod()
{
    const bool featureMatching = method_->currentData().toString() != QStringLiteral("template");
    const QSignalBlocker blocker(threshold_);
    threshold_->setRange(featureMatching ? 0.0 : -1.0, 1.0);
    threshold_->setValue(featureMatching ? 0.5 : 0.8);
    visualization_->setEnabled(featureMatching);
    updateOutputPorts();
}

void GeometryLocatorNode::updateOutputPorts()
{
    QVector<OutputPort> desiredPorts;
    if (showCorners_->isChecked()) {
        desiredPorts.append(OutputPort::Corners);
    }
    if (showScore_->isChecked()) {
        desiredPorts.append(OutputPort::Score);
    }
    if (visualization_->isEnabled() && !visualization_->currentData().toString().isEmpty()) {
        desiredPorts.append(OutputPort::MatchImage);
    }
    if (showRectified_->isChecked()) {
        desiredPorts.append(OutputPort::RectifiedImage);
    }

    for (int index = outputPorts_.size() - 1; index >= 0; --index) {
        if (desiredPorts.contains(outputPorts_.at(index))) {
            continue;
        }
        portsAboutToBeDeleted(QtNodes::PortType::Out,
                              static_cast<QtNodes::PortIndex>(index),
                              static_cast<QtNodes::PortIndex>(index));
        outputPorts_.removeAt(index);
        portsDeleted();
    }

    for (int index = 0; index < desiredPorts.size(); ++index) {
        if (index < outputPorts_.size() && outputPorts_.at(index) == desiredPorts.at(index)) {
            continue;
        }
        const auto portIndex = static_cast<QtNodes::PortIndex>(index);
        portsAboutToBeInserted(QtNodes::PortType::Out, portIndex, portIndex);
        outputPorts_.insert(index, desiredPorts.at(index));
        portsInserted();
    }

    requestMatching();
}

void GeometryLocatorNode::requestMatching()
{
    corners_.clear();
    score_ = 0.0;
    matchImage_ = {};
    rectifiedImage_ = {};
    invalidateOutputs();

    if (image_.isNull() || template_.isNull()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("等待两张图像"));
        return;
    }

    QByteArray imageBytes;
    QByteArray templateBytes;
    QBuffer imageBuffer(&imageBytes);
    QBuffer templateBuffer(&templateBytes);
    if (!imageBuffer.open(QIODevice::WriteOnly) || !image_.save(&imageBuffer, "PNG")
        || !templateBuffer.open(QIODevice::WriteOnly) || !template_.save(&templateBuffer, "PNG")) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("method"), method_->currentData().toString());
    request.insert(QStringLiteral("threshold"), threshold_->value());
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("template"), QString::fromLatin1(templateBytes.toBase64()));
    if (outputPorts_.contains(OutputPort::MatchImage)) {
        request.insert(QStringLiteral("visualization"), visualization_->currentData().toString());
    }
    if (showRectified_->isChecked()) {
        request.insert(QStringLiteral("rectify"), true);
    }
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在定位…"));
}

void GeometryLocatorNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }

    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/features/geometry_locator.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到 Python 定位脚本：%1").arg(scriptPath));
        invalidateOutputs();
        return;
    }

    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    process_->setProcessEnvironment(pythonProcessEnvironment());
    process_->start(pythonWorkerExecutable(),
                    {QStringLiteral("-B"), scriptPath});
}

void GeometryLocatorNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_->readAllStandardOutput();
    const QByteArray error = process_->readAllStandardError().trimmed();

    if (pendingRun_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }

    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        setStatus(QStringLiteral("Python 定位失败：%1")
                      .arg(QString::fromUtf8(error)));
        invalidateOutputs();
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(output, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setStatus(QStringLiteral("Python 返回了无效结果"));
        invalidateOutputs();
        return;
    }

    const QJsonObject result = document.object();
    const QJsonArray points = result.value(QStringLiteral("corners")).toArray();
    QVector<QPointF> corners;
    for (const QJsonValue &pointValue : points) {
        const QJsonArray point = pointValue.toArray();
        if (point.size() != 2) {
            corners.clear();
            break;
        }
        corners.append(QPointF(point.at(0).toDouble(), point.at(1).toDouble()));
    }

    if (corners.size() != 4) {
        corners.clear();
    }

    const bool matched = result.value(QStringLiteral("matched")).toBool() && corners.size() == 4;
    const double score = result.value(QStringLiteral("score")).toDouble();
    const QByteArray matchPng = result.value(QStringLiteral("match_image")).toString().toLatin1();
    if (!matchPng.isEmpty()) {
        matchImage_ = QImage::fromData(QByteArray::fromBase64(matchPng), "PNG");
    }
    const QByteArray rectifiedPng = result.value(QStringLiteral("rectified_image")).toString().toLatin1();
    if (!rectifiedPng.isEmpty()) {
        rectifiedImage_ = QImage::fromData(QByteArray::fromBase64(rectifiedPng), "PNG");
    }
    updateOutputs(matched, score, corners);
    setStatus(matched ? QStringLiteral("已匹配，分数：%1").arg(score, 0, 'f', 3)
                      : QStringLiteral("未达到匹配阈值，分数：%1").arg(score, 0, 'f', 3));
}

void GeometryLocatorNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动 Python，请确认 python 在 PATH 中"));
        invalidateOutputs();
    }
}

void GeometryLocatorNode::updateOutputs(bool matched,
                                        double score,
                                        const QVector<QPointF> &corners)
{
    score_ = score;
    corners_ = matched ? corners : QVector<QPointF>();
    for (int index = 0; index < outputPorts_.size(); ++index) {
        const OutputPort port = outputPorts_.at(index);
        if (port == OutputPort::Corners && !matched) {
            Q_EMIT dataInvalidated(static_cast<QtNodes::PortIndex>(index));
        } else {
            Q_EMIT dataUpdated(static_cast<QtNodes::PortIndex>(index));
        }
    }
}

void GeometryLocatorNode::invalidateOutputs()
{
    for (int index = 0; index < outputPorts_.size(); ++index) {
        const auto portIndex = static_cast<QtNodes::PortIndex>(index);
        const auto port = outputPorts_.at(index);
        if (port == OutputPort::MatchImage || port == OutputPort::RectifiedImage) {
            Q_EMIT dataUpdated(portIndex);
        } else {
            Q_EMIT dataInvalidated(portIndex);
        }
    }
}

void GeometryLocatorNode::setStatus(const QString &text)
{
    status_->setText(text);
}
