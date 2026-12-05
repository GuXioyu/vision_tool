#include "segmentation/ThresholdNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QStandardItemModel>
#include <QSpinBox>
#include <QVBoxLayout>

ThresholdNode::ThresholdNode()
{
    widget_ = new QWidget();
    preview_ = new QLabel(QStringLiteral("等待图像"));
    status_ = new QLabel(QStringLiteral("等待图像"));
    process_ = new PythonWorkerProcess(this);

    preview_->setAlignment(Qt::AlignCenter);
    preview_->setMinimumSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_->setWordWrap(true);

    auto *nodeLayout = new QVBoxLayout(widget_);
    nodeLayout->addWidget(preview_);
    nodeLayout->addWidget(status_);
    nodeLayout->setContentsMargins(8, 8, 8, 8);

    propertyWidget_ = new QWidget(widget_);
    auto *propertyLayout = new QVBoxLayout(propertyWidget_);
    auto *commonParameters = new QFormLayout();
    mode_ = new QComboBox(propertyWidget_);
    mode_->addItem(QStringLiteral("固定全局阈值"), QStringLiteral("global"));
    mode_->addItem(QStringLiteral("自适应局部阈值"), QStringLiteral("adaptive"));
    thresholdType_ = new QComboBox(propertyWidget_);
    thresholdType_->addItem(QStringLiteral("二值化"), QStringLiteral("binary"));
    thresholdType_->addItem(QStringLiteral("反向二值化"), QStringLiteral("binary_inverse"));
    thresholdType_->addItem(QStringLiteral("截断"), QStringLiteral("truncate"));
    thresholdType_->addItem(QStringLiteral("低于阈值置零"), QStringLiteral("to_zero"));
    thresholdType_->addItem(QStringLiteral("高于阈值置零"), QStringLiteral("to_zero_inverse"));
    automaticMethod_ = new QComboBox(propertyWidget_);
    automaticMethod_->addItem(QStringLiteral("手动阈值"), QStringLiteral("none"));
    automaticMethod_->addItem(QStringLiteral("Otsu 自动阈值"), QStringLiteral("otsu"));
    automaticMethod_->addItem(QStringLiteral("Triangle 自动阈值"), QStringLiteral("triangle"));
    threshold_ = new QSpinBox(propertyWidget_);
    threshold_->setRange(0, 65535);
    threshold_->setValue(127);
    maxValue_ = new QSpinBox(propertyWidget_);
    maxValue_->setRange(0, 65535);
    maxValue_->setValue(255);
    commonParameters->addRow(QStringLiteral("处理方式"), mode_);
    commonParameters->addRow(QStringLiteral("阈值类型"), thresholdType_);
    commonParameters->addRow(QStringLiteral("最大输出值"), maxValue_);
    propertyLayout->addLayout(commonParameters);

    globalParameters_ = new QWidget(propertyWidget_);
    auto *globalLayout = new QFormLayout(globalParameters_);
    globalLayout->addRow(QStringLiteral("自动阈值"), automaticMethod_);
    globalLayout->addRow(QStringLiteral("阈值"), threshold_);
    propertyLayout->addWidget(globalParameters_);

    adaptiveParameters_ = new QWidget(propertyWidget_);
    auto *adaptiveLayout = new QFormLayout(adaptiveParameters_);
    adaptiveMethod_ = new QComboBox(adaptiveParameters_);
    adaptiveMethod_->addItem(QStringLiteral("邻域均值"), QStringLiteral("mean"));
    adaptiveMethod_->addItem(QStringLiteral("高斯加权均值"), QStringLiteral("gaussian"));
    blockSize_ = new QSpinBox(adaptiveParameters_);
    blockSize_->setRange(3, 99);
    blockSize_->setSingleStep(2);
    blockSize_->setValue(11);
    adaptiveConstant_ = new QDoubleSpinBox(adaptiveParameters_);
    adaptiveConstant_->setRange(-255.0, 255.0);
    adaptiveConstant_->setDecimals(2);
    adaptiveConstant_->setValue(2.0);
    adaptiveLayout->addRow(QStringLiteral("邻域算法"), adaptiveMethod_);
    adaptiveLayout->addRow(QStringLiteral("邻域大小（奇数）"), blockSize_);
    adaptiveLayout->addRow(QStringLiteral("减去常数 C"), adaptiveConstant_);
    propertyLayout->addWidget(adaptiveParameters_);
    propertyLayout->addStretch();
    propertyWidget_->hide();

    const auto rerun = [this] { requestProcessing(); };
    QObject::connect(mode_, qOverload<int>(&QComboBox::currentIndexChanged), widget_, [this] {
        updateParameterVisibility();
        requestProcessing();
    });
    QObject::connect(thresholdType_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     rerun);
    QObject::connect(automaticMethod_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     [this] {
                         threshold_->setEnabled(
                             automaticMethod_->currentData().toString() == QStringLiteral("none"));
                         requestProcessing();
                     });
    QObject::connect(threshold_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(maxValue_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(adaptiveMethod_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     rerun);
    QObject::connect(blockSize_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(adaptiveConstant_,
                     qOverload<double>(&QDoubleSpinBox::valueChanged),
                     widget_,
                     rerun);
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &ThresholdNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &ThresholdNode::processError);
    updateParameterVisibility();
}

ThresholdNode::~ThresholdNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString ThresholdNode::Name() { return QStringLiteral("Threshold"); }
QString ThresholdNode::caption() const { return QStringLiteral("阈值处理"); }
QString ThresholdNode::name() const { return Name(); }

QString ThresholdNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port != 0) {
        return {};
    }
    return type == QtNodes::PortType::In ? QStringLiteral("image")
                                          : QStringLiteral("threshold");
}

bool ThresholdNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int ThresholdNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType ThresholdNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> ThresholdNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (inputIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void ThresholdNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }

    const auto video = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto image = std::dynamic_pointer_cast<ImageData>(data);
    inputIsVideoFrame_ = video != nullptr;
    inputImage_ = video ? video->image() : image ? image->image() : QImage();
    requestProcessing();
}

QWidget *ThresholdNode::embeddedWidget() { return widget_; }
QWidget *ThresholdNode::propertyWidget() { return propertyWidget_; }

void ThresholdNode::restorePropertyWidget()
{
    if (!propertyWidget_) {
        return;
    }
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

void ThresholdNode::updateParameterVisibility()
{
    const bool adaptive = mode_->currentData().toString() == QStringLiteral("adaptive");
    globalParameters_->setVisible(!adaptive);
    adaptiveParameters_->setVisible(adaptive);
    automaticMethod_->setEnabled(!adaptive);
    threshold_->setEnabled(!adaptive
                           && automaticMethod_->currentData().toString() == QStringLiteral("none"));
    if (auto *model = qobject_cast<QStandardItemModel *>(thresholdType_->model())) {
        model->item(2)->setEnabled(!adaptive);
        model->item(3)->setEnabled(!adaptive);
        model->item(4)->setEnabled(!adaptive);
    }
    if (adaptive && thresholdType_->currentData().toString() != QStringLiteral("binary")
        && thresholdType_->currentData().toString() != QStringLiteral("binary_inverse")) {
        thresholdType_->setCurrentIndex(0);
    }
}

void ThresholdNode::requestProcessing()
{
    invalidateOutput();
    outputImage_ = {};
    if (inputImage_.isNull()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        preview_->clear();
        preview_->setText(QStringLiteral("等待图像"));
        setStatus(QStringLiteral("等待图像"));
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("mode"), mode_->currentData().toString());
    request.insert(QStringLiteral("threshold_type"), thresholdType_->currentData().toString());
    request.insert(QStringLiteral("automatic_method"),
                   automaticMethod_->currentData().toString());
    request.insert(QStringLiteral("threshold"), threshold_->value());
    request.insert(QStringLiteral("max_value"), maxValue_->value());
    request.insert(QStringLiteral("adaptive_method"), adaptiveMethod_->currentData().toString());
    request.insert(QStringLiteral("block_size"), blockSize_->value());
    request.insert(QStringLiteral("c"), adaptiveConstant_->value());
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在处理阈值…"));
}

void ThresholdNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }

    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/segmentation/cv_threshold.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到阈值处理脚本：%1").arg(scriptPath));
        invalidateOutput();
        return;
    }

    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    process_->setProcessEnvironment(pythonProcessEnvironment());
    process_->start(pythonWorkerExecutable(),
                    {QStringLiteral("-B"), scriptPath});
}

void ThresholdNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("阈值处理失败：%1").arg(QString::fromUtf8(error)));
        invalidateOutput();
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(output, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setStatus(QStringLiteral("Python 返回了无效结果"));
        invalidateOutput();
        return;
    }

    const QJsonObject result = document.object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    const QImage resultImage = QImage::fromData(imageBytes, "PNG");
    const QJsonArray shape = result.value(QStringLiteral("shape")).toArray();
    const int channels = result.value(QStringLiteral("channels")).toInt();
    if (resultImage.isNull() || (shape.size() != 2 && shape.size() != 3)
        || channels < 1 || channels > 4 || shape.at(0).toInt() != resultImage.height()
        || shape.at(1).toInt() != resultImage.width()) {
        setStatus(QStringLiteral("Python 返回了无效的阈值图"));
        invalidateOutput();
        return;
    }

    outputImage_ = resultImage;
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    setStatus(QStringLiteral("输出：%1 × %2，%3 通道 %4")
                  .arg(outputImage_.width())
                  .arg(outputImage_.height())
                  .arg(channels)
                  .arg(result.value(QStringLiteral("dtype")).toString()));
    Q_EMIT dataUpdated(0);
}

void ThresholdNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动配置的 Python 解释器"));
        invalidateOutput();
    }
}

void ThresholdNode::invalidateOutput() { Q_EMIT dataInvalidated(0); }
void ThresholdNode::setStatus(const QString &text) { status_->setText(text); }
