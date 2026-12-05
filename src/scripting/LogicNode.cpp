#include "scripting/LogicNode.h"
#include "PythonProcessEnvironment.h"

#include "calibration/CameraCalibrationNode.h"
#include "contours/CvContoursNode.h"
#include "contours/contour_area/ContourAreaNode.h"
#include "features/float_response/FloatResponseNode.h"
#include "features/GeometryLocatorNode.h"
#include "media/MediaNodes.h"
#include "measurement/MeasurementNode.h"
#include "recognition/OcrNode.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <utility>

namespace {

QString normalizedName(QString name, const QString &fallback)
{
    name = name.trimmed();
    if (name.isEmpty()) {
        return fallback;
    }

    for (int index = 0; index < name.size(); ++index) {
        const QChar character = name.at(index);
        if (!character.isLetterOrNumber() && character != QLatin1Char('_')) {
            name[index] = QLatin1Char('_');
        }
    }
    if (name.at(0).isDigit()) {
        name.prepend(QLatin1Char('_'));
    }
    return name;
}

QJsonValue nodeDataToJson(const std::shared_ptr<QtNodes::NodeData> &data)
{
    if (const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data)) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        if (!buffer.open(QIODevice::WriteOnly) || !videoFrame->image().save(&buffer, "PNG")) {
            return {};
        }
        return QJsonObject{{QStringLiteral("__vision_image_png__"),
                            QString::fromLatin1(bytes.toBase64())}};
    }
    if (const auto image = std::dynamic_pointer_cast<ImageData>(data)) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        if (!buffer.open(QIODevice::WriteOnly) || !image->image().save(&buffer, "PNG")) {
            return {};
        }
        return QJsonObject{{QStringLiteral("__vision_image_png__"),
                            QString::fromLatin1(bytes.toBase64())}};
    }
    if (const auto point = std::dynamic_pointer_cast<PointData>(data)) {
        return QJsonArray{point->point().x(), point->point().y()};
    }
    if (const auto contour = std::dynamic_pointer_cast<ContourData>(data)) {
        QJsonArray points;
        for (const QPoint &point : contour->points()) {
            points.append(QJsonArray{point.x(), point.y()});
        }
        return points;
    }
    if (const auto contours = std::dynamic_pointer_cast<ContoursData>(data)) {
        QJsonArray groups;
        for (const auto &poly : contours->contours()) {
            QJsonArray points;
            for (const QPoint &point : poly) {
                points.append(QJsonArray{point.x(), point.y()});
            }
            groups.append(points);
        }
        return groups;
    }
    if (const auto number = std::dynamic_pointer_cast<MeasurementValueData>(data)) {
        return number->value();
    }
    if (const auto moments = std::dynamic_pointer_cast<ContourMomentsData>(data)) {
        return moments->moments();
    }
    if (const auto response = std::dynamic_pointer_cast<FloatResponseData>(data)) {
        return response->payload();
    }
    if (const auto corners = std::dynamic_pointer_cast<LocatorCornersData>(data)) {
        QJsonArray points;
        for (const QPointF &point : corners->corners()) {
            points.append(QJsonArray{point.x(), point.y()});
        }
        return points;
    }
    if (const auto score = std::dynamic_pointer_cast<LocatorScoreData>(data)) {
        return score->score();
    }
    if (const auto texts = std::dynamic_pointer_cast<OcrTextsData>(data)) {
        QJsonArray values;
        for (const QString &text : texts->texts()) {
            values.append(text);
        }
        return values;
    }
    if (const auto boxes = std::dynamic_pointer_cast<OcrBoxesData>(data)) {
        QJsonArray values;
        for (const auto &box : boxes->boxes()) {
            QJsonArray points;
            for (const QPointF &point : box) {
                points.append(QJsonArray{point.x(), point.y()});
            }
            values.append(points);
        }
        return values;
    }
    if (const auto scores = std::dynamic_pointer_cast<OcrScoresData>(data)) {
        QJsonArray values;
        for (double score : scores->scores()) {
            values.append(score);
        }
        return values;
    }
    if (const auto matrix = std::dynamic_pointer_cast<CameraMatrixData>(data)) {
        QJsonArray values;
        for (double value : matrix->values()) {
            values.append(value);
        }
        return QJsonObject{{QStringLiteral("values"), values},
                           {QStringLiteral("width"), matrix->imageSize().width()},
                           {QStringLiteral("height"), matrix->imageSize().height()}};
    }
    if (const auto coefficients = std::dynamic_pointer_cast<DistortionCoefficientsData>(data)) {
        QJsonArray values;
        for (double value : coefficients->values()) {
            values.append(value);
        }
        return values;
    }
    if (const auto error = std::dynamic_pointer_cast<ReprojectionErrorData>(data)) {
        return error->error();
    }
    if (const auto logicValue = std::dynamic_pointer_cast<LogicValueData>(data)) {
        return logicValue->value();
    }
    return QJsonValue();
}

QJsonValue jsonToPythonOutput(const QJsonValue &value, const QString &type)
{
    if (type == QStringLiteral("bool")) {
        return value.toBool();
    }
    if (type == QStringLiteral("int") || type == QStringLiteral("float")) {
        return value.toDouble();
    }
    if (type == QStringLiteral("str")) {
        return value.toString();
    }
    return value;
}

} // namespace

LogicValueData::LogicValueData(QString type, QJsonValue value)
    : type_(std::move(type))
    , value_(std::move(value))
{}

QtNodes::NodeDataType LogicValueData::type() const
{
    if (type_ == QStringLiteral("bool")) {
        return {QStringLiteral("bool"), QStringLiteral("Boolean")};
    }
    if (type_ == QStringLiteral("float")) {
        return MeasurementValueData().type();
    }
    if (type_ == QStringLiteral("int")) {
        return {QStringLiteral("integer"), QStringLiteral("Integer")};
    }
    if (type_ == QStringLiteral("str")) {
        return {QStringLiteral("string"), QStringLiteral("Text")};
    }
    return {QStringLiteral("python_list"), QStringLiteral("List")};
}

QString LogicValueData::valueType() const
{
    return type_;
}

QJsonValue LogicValueData::value() const
{
    return value_;
}

LogicNode::LogicNode()
{
    widget_ = new QWidget();
    code_ = new QPlainTextEdit();
    status_ = new QLabel(QStringLiteral("等待输入"));
    process_ = new QProcess(this);
    evaluationTimer_ = new QTimer(this);

    code_->setPlainText(QStringLiteral(
        "import cv2\n"
        "import numpy as np\n\n"
        "passed = False\n"
        "label = 'low'"));
    code_->setMinimumSize(320, 160);
    code_->setTabStopDistance(4 * code_->fontMetrics().horizontalAdvance(QLatin1Char(' ')));
    status_->setWordWrap(true);
    evaluationTimer_->setSingleShot(true);
    evaluationTimer_->setInterval(200);

    auto *header = new QHBoxLayout();
    auto *title = new QLabel(QStringLiteral("逻辑与结果"));
    auto *addInputButton = new QPushButton(QStringLiteral("+ 输入"));
    auto *addOutputButton = new QPushButton(QStringLiteral("+ 输出"));
    auto *runButton = new QPushButton(QStringLiteral("运行脚本"));
    header->addWidget(title);
    header->addStretch();
    header->addWidget(addInputButton);
    header->addWidget(addOutputButton);

    inputLayout_ = new QVBoxLayout();
    outputLayout_ = new QVBoxLayout();
    auto *layout = new QVBoxLayout(widget_);
    layout->addLayout(header);
    layout->addWidget(new QLabel(QStringLiteral("输入")));
    layout->addLayout(inputLayout_);
    layout->addWidget(new QLabel(QStringLiteral("输出")));
    layout->addLayout(outputLayout_);
    layout->addWidget(new QLabel(QStringLiteral("Python：可用 cv2、np；输出变量名需与端口名称一致")));
    layout->addWidget(code_);
    layout->addWidget(runButton);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    QObject::connect(addInputButton, &QPushButton::clicked, this, &LogicNode::appendInputPort);
    QObject::connect(addOutputButton, &QPushButton::clicked, this, &LogicNode::appendOutputPort);
    QObject::connect(runButton, &QPushButton::clicked, this, [this] {
        requiresRun_ = false;
        evaluationTimer_->stop();
        requestEvaluation();
    });
    QObject::connect(code_, &QPlainTextEdit::textChanged, this, [this] {
        evaluationTimer_->start();
    });
    QObject::connect(evaluationTimer_, &QTimer::timeout, this, &LogicNode::requestEvaluation);
    QObject::connect(process_, &QProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                     this,
                     &LogicNode::processFinished);
    QObject::connect(process_, &QProcess::errorOccurred, this, &LogicNode::processError);

    appendInputPort();
    appendOutputPort();
    appendOutputPort();
    const QSignalBlocker passedNameBlocker(outputs_[0].name);
    const QSignalBlocker labelNameBlocker(outputs_[1].name);
    const QSignalBlocker labelTypeBlocker(outputs_[1].type);
    outputs_[0].name->setText(QStringLiteral("passed"));
    outputs_[1].name->setText(QStringLiteral("label"));
    outputs_[1].type->setCurrentIndex(3);
    requestNodeUpdate();
    evaluationTimer_->start();
}

LogicNode::~LogicNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString LogicNode::Name()
{
    return QStringLiteral("Logic");
}

QString LogicNode::caption() const
{
    return QStringLiteral("逻辑与结果");
}

QString LogicNode::name() const
{
    return Name();
}

QJsonObject LogicNode::save() const
{
    QJsonObject state = NodeDelegateModel::save();
    QJsonArray outputs;
    for (const Output &output : outputs_) {
        outputs.append(QJsonObject{
            {QStringLiteral("name"), output.name->text()},
            {QStringLiteral("type"), output.type->currentData().toString()},
        });
    }
    state.insert(QStringLiteral("input-count"), static_cast<int>(inputLabels_.size()));
    state.insert(QStringLiteral("outputs"), outputs);
    state.insert(QStringLiteral("code"), code_->toPlainText());
    return state;
}

void LogicNode::load(const QJsonObject &state)
{
    NodeDelegateModel::load(state);
    requiresRun_ = true;
    evaluationTimer_->stop();
    pendingRun_ = false;
    pendingRequest_.clear();
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
    }
    invalidateOutputs();
    for (int index = 0; index < outputValues_.size(); ++index) {
        outputValues_[index].reset();
        outputIsValid_[index] = false;
    }

    // Restore the port shape here, before the graph reconnects its edges.
    const int inputCount = state.value(QStringLiteral("input-count")).toInt(-1);
    if (inputCount >= 0 && inputCount <= 1024) {
        while (inputLabels_.size() > inputCount) {
            removeLastInputPort();
        }
        while (inputLabels_.size() < inputCount) {
            appendInputPort();
        }
    }
    const QJsonValue outputs = state.value(QStringLiteral("outputs"));
    if (outputs.isArray() && outputs.toArray().size() <= 1024) {
        const QJsonArray definitions = outputs.toArray();
        while (outputs_.size() > definitions.size()) {
            removeOutputPort(static_cast<int>(outputs_.size()) - 1);
        }
        while (outputs_.size() < definitions.size()) {
            appendOutputPort();
        }
        for (int index = 0; index < outputs_.size(); ++index) {
            const QJsonObject definition = definitions.at(index).toObject();
            Output &output = outputs_[index];
            const QSignalBlocker nameBlocker(output.name);
            const QSignalBlocker typeBlocker(output.type);
            output.name->setText(definition.value(QStringLiteral("name")).toString(output.name->text()));
            const int typeIndex = output.type->findData(definition.value(QStringLiteral("type")).toString());
            if (typeIndex >= 0) {
                output.type->setCurrentIndex(typeIndex);
            }
        }
    }
    if (state.value(QStringLiteral("code")).isString()) {
        const QSignalBlocker codeBlocker(code_);
        code_->setPlainText(state.value(QStringLiteral("code")).toString());
    }
    setStatus(QStringLiteral("已载入，等待运行脚本"));
    requestNodeUpdate();
}

QString LogicNode::portCaption(QtNodes::PortType portType, QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        return portIndex < static_cast<QtNodes::PortIndex>(inputLabels_.size())
                   ? inputLabels_.at(static_cast<int>(portIndex))->text()
                   : QString();
    }
    return portIndex < static_cast<QtNodes::PortIndex>(outputs_.size())
               ? normalizedName(outputs_.at(static_cast<int>(portIndex)).name->text(),
                                QStringLiteral("result_%1").arg(portIndex))
               : QString();
}

bool LogicNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int LogicNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::In
               ? static_cast<unsigned int>(inputLabels_.size())
               : static_cast<unsigned int>(outputs_.size());
}

QtNodes::NodeDataType LogicNode::dataType(QtNodes::PortType portType,
                                          QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        return {QStringLiteral("any"), QStringLiteral("Python value")};
    }
    if (portIndex >= static_cast<QtNodes::PortIndex>(outputs_.size())) {
        return {};
    }
    const QString type = outputs_.at(static_cast<int>(portIndex)).type->currentData().toString();
    return LogicValueData(type, {}).type();
}

std::shared_ptr<QtNodes::NodeData> LogicNode::outData(QtNodes::PortIndex port)
{
    if (port >= static_cast<QtNodes::PortIndex>(outputValues_.size())
        || !outputIsValid_.at(static_cast<int>(port))) {
        return {};
    }
    return outputValues_.at(static_cast<int>(port));
}

void LogicNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port >= static_cast<QtNodes::PortIndex>(inputs_.size())) {
        return;
    }
    inputs_[static_cast<int>(port)] = std::move(data);
    requestEvaluation();
}

QWidget *LogicNode::embeddedWidget()
{
    return widget_;
}

void LogicNode::inputConnectionDeleted(const QtNodes::ConnectionId &connection)
{
    if (connection.inPortIndex < static_cast<QtNodes::PortIndex>(inputs_.size())) {
        inputs_[static_cast<int>(connection.inPortIndex)].reset();
        requestEvaluation();
    }
}

void LogicNode::setInputName(QtNodes::PortIndex port, const QString &name)
{
    if (port >= static_cast<QtNodes::PortIndex>(inputLabels_.size())) {
        return;
    }
    inputLabels_[static_cast<int>(port)]->setText(name.trimmed().isEmpty()
                                                      ? QStringLiteral("input_%1").arg(port)
                                                      : normalizedName(name,
                                                                       QStringLiteral("input")));
    requestNodeUpdate();
    requestEvaluation();
}

void LogicNode::appendInputPort()
{
    const int index = inputLabels_.size();
    const auto port = static_cast<QtNodes::PortIndex>(index);
    portsAboutToBeInserted(QtNodes::PortType::In, port, port);
    auto *row = new QWidget(widget_);
    auto *rowLayout = new QHBoxLayout(row);
    auto *label = new QLabel(QStringLiteral("input_%1").arg(index), row);
    auto *removeButton = new QPushButton(QStringLiteral("×"), row);
    removeButton->setFixedSize(20, 20);
    rowLayout->addWidget(label);
    rowLayout->addStretch();
    rowLayout->addWidget(removeButton);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    inputLayout_->addWidget(row);
    inputLabels_.append(label);
    inputs_.append(std::shared_ptr<QtNodes::NodeData>{});
    portsInserted();
    QObject::connect(removeButton, &QPushButton::clicked, this, [this, index] {
        if (index != inputLabels_.size() - 1 || inputs_.at(index)) {
            setStatus(QStringLiteral("只能删除末尾且未连接的输入"));
            return;
        }
        removeLastInputPort();
        for (int current = 0; current < inputLabels_.size(); ++current) {
            if (inputLabels_.at(current)->text().startsWith(QStringLiteral("input_"))) {
                inputLabels_[current]->setText(QStringLiteral("input_%1").arg(current));
            }
        }
        requestEvaluation();
    });
}

void LogicNode::removeLastInputPort()
{
    const auto port = static_cast<QtNodes::PortIndex>(inputLabels_.size() - 1);
    portsAboutToBeDeleted(QtNodes::PortType::In, port, port);
    QWidget *row = inputLabels_.takeLast()->parentWidget();
    inputs_.removeLast();
    inputLayout_->removeWidget(row);
    row->hide();
    row->deleteLater();
    portsDeleted();
}

void LogicNode::appendOutputPort()
{
    const auto port = static_cast<QtNodes::PortIndex>(outputs_.size());
    portsAboutToBeInserted(QtNodes::PortType::Out, port, port);
    auto *row = new QWidget(widget_);
    auto *rowLayout = new QHBoxLayout(row);
    auto *name = new QLineEdit(row);
    auto *type = new QComboBox(row);
    auto *removeButton = new QPushButton(QStringLiteral("×"), row);
    name->setPlaceholderText(QStringLiteral("Python 输出变量名"));
    type->addItem(QStringLiteral("真假"), QStringLiteral("bool"));
    type->addItem(QStringLiteral("整数"), QStringLiteral("int"));
    type->addItem(QStringLiteral("浮点数"), QStringLiteral("float"));
    type->addItem(QStringLiteral("文本"), QStringLiteral("str"));
    type->addItem(QStringLiteral("列表"), QStringLiteral("list"));
    name->setText(QStringLiteral("result_%1").arg(outputs_.size()));
    removeButton->setFixedSize(20, 20);
    rowLayout->addWidget(name, 1);
    rowLayout->addWidget(type);
    rowLayout->addWidget(removeButton);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    outputLayout_->addWidget(row);

    outputs_.append({name, type});
    outputValues_.append(std::shared_ptr<LogicValueData>{});
    outputIsValid_.append(false);
    portsInserted();

    QObject::connect(name, &QLineEdit::textChanged, this, [this, name] {
        for (int index = 0; index < outputs_.size(); ++index) {
            if (outputs_.at(index).name == name) {
                Q_EMIT outputNameChanged(
                    static_cast<QtNodes::PortIndex>(index),
                    normalizedName(name->text(), QStringLiteral("result_%1").arg(index)));
                break;
            }
        }
        requestNodeUpdate();
        requestEvaluation();
    });
    QObject::connect(type,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     this,
                     [this] {
                         requestNodeUpdate();
                         requestEvaluation();
                     });
    QObject::connect(removeButton, &QPushButton::clicked, this, [this, name] {
        int index = -1;
        for (int current = 0; current < outputs_.size(); ++current) {
            if (outputs_.at(current).name == name) {
                index = current;
                break;
            }
        }
        if (index < 0) {
            return;
        }
        removeOutputPort(index);
        requestEvaluation();
    });
}

void LogicNode::removeOutputPort(int index)
{
    const auto port = static_cast<QtNodes::PortIndex>(index);
    portsAboutToBeDeleted(QtNodes::PortType::Out, port, port);
    QWidget *row = outputs_.takeAt(index).name->parentWidget();
    outputValues_.removeAt(index);
    outputIsValid_.removeAt(index);
    outputLayout_->removeWidget(row);
    row->hide();
    row->deleteLater();
    portsDeleted();
}

void LogicNode::requestEvaluation()
{
    if (requiresRun_) {
        return;
    }
    invalidateOutputs();
    for (int index = 0; index < outputValues_.size(); ++index) {
        outputValues_[index].reset();
        outputIsValid_[index] = false;
    }
    QJsonObject inputValues;
    for (int index = 0; index < inputs_.size(); ++index) {
        if (!inputs_.at(index)) {
            continue;
        }
        const QString baseName = normalizedName(inputLabels_.at(index)->text(),
                                                QStringLiteral("input_%1").arg(index));
        QString uniqueName = baseName;
        int suffix = 2;
        while (inputValues.contains(uniqueName)) {
            uniqueName = QStringLiteral("%1_%2").arg(baseName).arg(suffix++);
        }
        inputLabels_.at(index)->setText(uniqueName);
        inputValues.insert(uniqueName, nodeDataToJson(inputs_.at(index)));
    }

    QJsonArray outputDefinitions;
    for (const Output &output : outputs_) {
        const QString name = normalizedName(output.name->text(), QStringLiteral("result"));
        outputDefinitions.append(QJsonObject{
            {QStringLiteral("name"), name},
            {QStringLiteral("type"), output.type->currentData().toString()},
        });
    }
    QJsonObject request{
        {QStringLiteral("code"), code_->toPlainText()},
        {QStringLiteral("inputs"), inputValues},
        {QStringLiteral("outputs"), outputDefinitions},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在执行 Python…"));
}

void LogicNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }
    const QString script = QCoreApplication::applicationDirPath() + QStringLiteral("/scripting/logic.py");
    if (!QFileInfo::exists(script)) {
        setStatus(QStringLiteral("找不到逻辑节点 Python 脚本"));
        return;
    }
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString packages =
        QCoreApplication::applicationDirPath() + QStringLiteral("/python_packages");
    environment.insert(QStringLiteral("PYTHONPATH"),
                       packages + QDir::listSeparator()
                           + environment.value(QStringLiteral("PYTHONPATH")));
    process_->setProcessEnvironment(environment);
    process_->start(pythonWorkerExecutable(), {QStringLiteral("-B"), script});
}

void LogicNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_->readAllStandardOutput();
    const QByteArray error = process_->readAllStandardError().trimmed();
    if (requiresRun_) {
        return;
    }
    if (pendingRun_) {
        if (!pendingRequest_.isEmpty()) {
            startProcess();
        }
        return;
    }
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        setStatus(QStringLiteral("Python 执行失败：%1").arg(QString::fromLocal8Bit(error)));
        invalidateOutputs();
        return;
    }

    const QJsonDocument document = QJsonDocument::fromJson(output);
    if (!document.isObject()) {
        setStatus(QStringLiteral("Python 返回了无效结果"));
        return;
    }
    const QJsonObject values = document.object();
    QSet<QString> outputNames;
    for (int index = 0; index < outputs_.size(); ++index) {
        const QString name = normalizedName(outputs_.at(index).name->text(),
                                            QStringLiteral("result"));
        if (outputNames.contains(name)) {
            setStatus(QStringLiteral("输出变量名重复：%1").arg(name));
            invalidateOutputs();
            return;
        }
        outputNames.insert(name);
        if (!values.contains(name)) {
            setStatus(QStringLiteral("未定义输出变量：%1").arg(name));
            invalidateOutputs();
            return;
        }
        outputValues_[index] = std::make_shared<LogicValueData>(
            outputs_.at(index).type->currentData().toString(),
            jsonToPythonOutput(values.value(name), outputs_.at(index).type->currentData().toString()));
        outputIsValid_[index] = true;
    }
    setStatus(QStringLiteral("执行完成"));
    for (int index = 0; index < outputs_.size(); ++index) {
        Q_EMIT dataUpdated(static_cast<QtNodes::PortIndex>(index));
    }
}

void LogicNode::processError(QProcess::ProcessError error)
{
    if (!requiresRun_ && error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动 Python 解释器"));
        invalidateOutputs();
    }
}

void LogicNode::invalidateOutputs()
{
    for (int index = 0; index < outputs_.size(); ++index) {
        Q_EMIT dataInvalidated(static_cast<QtNodes::PortIndex>(index));
    }
}

void LogicNode::setStatus(const QString &text)
{
    status_->setText(text);
}
