#include "recognition/OcrNode.h"
#include "PythonProcessEnvironment.h"

#include "media/MediaNodes.h"

#include <QBuffer>
#include <QCheckBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QProcessEnvironment>
#include <QVBoxLayout>

#include <utility>

OcrTextsData::OcrTextsData(QStringList texts)
    : texts_(std::move(texts))
{}

QtNodes::NodeDataType OcrTextsData::type() const
{
    return {QStringLiteral("string_list"), QStringLiteral("Texts")};
}

const QStringList &OcrTextsData::texts() const
{
    return texts_;
}

OcrBoxesData::OcrBoxesData(QVector<QVector<QPointF>> boxes)
    : boxes_(std::move(boxes))
{}

QtNodes::NodeDataType OcrBoxesData::type() const
{
    return {QStringLiteral("quadrilateral_list"), QStringLiteral("Text boxes")};
}

const QVector<QVector<QPointF>> &OcrBoxesData::boxes() const
{
    return boxes_;
}

OcrScoresData::OcrScoresData(QVector<double> scores)
    : scores_(std::move(scores))
{}

QtNodes::NodeDataType OcrScoresData::type() const
{
    return {QStringLiteral("float_list"), QStringLiteral("Confidence scores")};
}

const QVector<double> &OcrScoresData::scores() const
{
    return scores_;
}

OcrNode::OcrNode()
{
    widget_ = new QWidget();
    showTexts_ = new QCheckBox(QStringLiteral("识别文本"));
    showBoxes_ = new QCheckBox(QStringLiteral("文字位置"));
    showScores_ = new QCheckBox(QStringLiteral("置信度"));
    status_ = new QLabel(QStringLiteral("等待图像"));
    process_ = new QProcess(this);

    showTexts_->setChecked(true);
    showBoxes_->setChecked(true);
    showScores_->setChecked(true);
    status_->setWordWrap(true);


    auto *outputs = new QHBoxLayout();
    outputs->addWidget(showTexts_);
    outputs->addWidget(showBoxes_);
    outputs->addWidget(showScores_);

    auto *layout = new QVBoxLayout(widget_);
    layout->addLayout(outputs);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    QObject::connect(showTexts_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(showBoxes_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(showScores_, &QCheckBox::toggled, widget_, [this] {
        updateOutputPorts();
    });
    QObject::connect(process_, &QProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                     this,
                     &OcrNode::processFinished);
    QObject::connect(process_, &QProcess::errorOccurred, this, &OcrNode::processError);

    updateOutputPorts();
}

OcrNode::~OcrNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString OcrNode::Name()
{
    return QStringLiteral("OCR");
}

QString OcrNode::caption() const
{
    return QStringLiteral("文字识别");
}

QString OcrNode::name() const
{
    return Name();
}

QString OcrNode::portCaption(QtNodes::PortType portType, QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        return portIndex == 0 ? QStringLiteral("image") : QString();
    }
    if (portIndex >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(portIndex))) {
    case OutputPort::Texts:
        return QStringLiteral("texts");
    case OutputPort::Boxes:
        return QStringLiteral("boxes");
    case OutputPort::Scores:
        return QStringLiteral("scores");
    }
    return {};
}

bool OcrNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int OcrNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::In ? 1U
                                             : static_cast<unsigned int>(outputPorts_.size());
}

QtNodes::NodeDataType OcrNode::dataType(QtNodes::PortType portType,
                                        QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        return ImageData().type();
    }
    if (portIndex >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(portIndex))) {
    case OutputPort::Texts:
        return OcrTextsData().type();
    case OutputPort::Boxes:
        return OcrBoxesData().type();
    case OutputPort::Scores:
        return OcrScoresData().type();
    }
    return {};
}

std::shared_ptr<QtNodes::NodeData> OcrNode::outData(QtNodes::PortIndex port)
{
    if (port >= static_cast<QtNodes::PortIndex>(outputPorts_.size())) {
        return {};
    }

    switch (outputPorts_.at(static_cast<int>(port))) {
    case OutputPort::Texts:
        return std::make_shared<OcrTextsData>(texts_);
    case OutputPort::Boxes:
        return std::make_shared<OcrBoxesData>(boxes_);
    case OutputPort::Scores:
        return std::make_shared<OcrScoresData>(scores_);
    }
    return {};
}

void OcrNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }

    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    image_ = imageData ? imageData->image() : QImage();
    requestOcr();
}

QWidget *OcrNode::embeddedWidget()
{
    return widget_;
}

void OcrNode::updateOutputPorts()
{
    QVector<OutputPort> desiredPorts;
    if (showTexts_->isChecked()) {
        desiredPorts.append(OutputPort::Texts);
    }
    if (showBoxes_->isChecked()) {
        desiredPorts.append(OutputPort::Boxes);
    }
    if (showScores_->isChecked()) {
        desiredPorts.append(OutputPort::Scores);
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

    requestOcr();
}

void OcrNode::requestOcr()
{
    invalidateOutputs();
    texts_.clear();
    boxes_.clear();
    scores_.clear();

    if (image_.isNull()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("等待图像"));
        return;
    }

    QByteArray imageBytes;
    QBuffer imageBuffer(&imageBytes);
    if (!imageBuffer.open(QIODevice::WriteOnly) || !image_.save(&imageBuffer, "PNG")) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在识别文字…"));
}

void OcrNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }

    const QString scriptPath = QCoreApplication::applicationDirPath() + QStringLiteral("/recognition/ocr.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到 Python OCR 脚本：%1").arg(scriptPath));
        invalidateOutputs();
        return;
    }

    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    const QString packageDirectory = QCoreApplication::applicationDirPath()
                                     + QStringLiteral("/python_packages");
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("PYTHONPATH"), packageDirectory);
    process_->setProcessEnvironment(environment);
    process_->start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void OcrNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("OCR 失败：%1").arg(QString::fromLocal8Bit(error)));
        invalidateOutputs();
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(output, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setStatus(QStringLiteral("Python 返回了无效 OCR 结果"));
        invalidateOutputs();
        return;
    }

    QStringList texts;
    QVector<QVector<QPointF>> boxes;
    QVector<double> scores;
    for (const QJsonValue &value : document.array()) {
        const QJsonObject item = value.toObject();
        const QJsonArray polygon = item.value(QStringLiteral("polygon")).toArray();
        if (polygon.size() != 4) {
            setStatus(QStringLiteral("Python 返回了无效文字位置"));
            invalidateOutputs();
            return;
        }

        QVector<QPointF> box;
        for (const QJsonValue &pointValue : polygon) {
            const QJsonArray point = pointValue.toArray();
            if (point.size() != 2) {
                setStatus(QStringLiteral("Python 返回了无效文字位置"));
                invalidateOutputs();
                return;
            }
            box.append(QPointF(point.at(0).toDouble(), point.at(1).toDouble()));
        }
        texts.append(item.value(QStringLiteral("text")).toString());
        boxes.append(box);
        scores.append(item.value(QStringLiteral("score")).toDouble());
    }

    texts_ = texts;
    boxes_ = boxes;
    scores_ = scores;
    setStatus(texts_.isEmpty() ? QStringLiteral("未识别到文字")
                               : QStringLiteral("识别到 %1 条文字").arg(texts_.size()));
    for (int index = 0; index < outputPorts_.size(); ++index) {
        Q_EMIT dataUpdated(static_cast<QtNodes::PortIndex>(index));
    }
}

void OcrNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动 CMake 配置的 Python 解释器"));
        invalidateOutputs();
    }
}

void OcrNode::invalidateOutputs()
{
    for (int index = 0; index < outputPorts_.size(); ++index) {
        Q_EMIT dataInvalidated(static_cast<QtNodes::PortIndex>(index));
    }
}

void OcrNode::setStatus(const QString &text)
{
    status_->setText(text);
}
