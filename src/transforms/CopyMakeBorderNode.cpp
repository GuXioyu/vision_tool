#include "transforms/CopyMakeBorderNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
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
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

CopyMakeBorderNode::CopyMakeBorderNode()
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
    auto *parameters = new QFormLayout(propertyWidget_);
    const auto createBorderWidth = [this](int initialValue) {
        auto *width = new QSpinBox(propertyWidget_);
        width->setRange(0, 32768);
        width->setValue(initialValue);
        return width;
    };
    top_ = createBorderWidth(20);
    bottom_ = createBorderWidth(20);
    left_ = createBorderWidth(20);
    right_ = createBorderWidth(20);
    borderType_ = new QComboBox(propertyWidget_);
    borderType_->addItem(QStringLiteral("固定颜色 BORDER_CONSTANT"), 0);
    borderType_->addItem(QStringLiteral("复制边缘 BORDER_REPLICATE"), 1);
    borderType_->addItem(QStringLiteral("镜像 BORDER_REFLECT"), 2);
    borderType_->addItem(QStringLiteral("循环 BORDER_WRAP"), 3);
    borderType_->addItem(QStringLiteral("镜像 BORDER_REFLECT_101"), 4);
    isolated_ = new QCheckBox(QStringLiteral("按 src 区域独立扩展 BORDER_ISOLATED"),
                              propertyWidget_);
    valueBlue_ = createBorderWidth(0);
    valueGreen_ = createBorderWidth(0);
    valueRed_ = createBorderWidth(0);
    valueAlpha_ = createBorderWidth(0);
    for (QSpinBox *channel : {valueBlue_, valueGreen_, valueRed_, valueAlpha_}) {
        channel->setRange(0, 255);
    }

    parameters->addRow(QStringLiteral("上侧像素 top"), top_);
    parameters->addRow(QStringLiteral("下侧像素 bottom"), bottom_);
    parameters->addRow(QStringLiteral("左侧像素 left"), left_);
    parameters->addRow(QStringLiteral("右侧像素 right"), right_);
    parameters->addRow(QStringLiteral("边界类型 borderType"), borderType_);
    parameters->addRow(QStringLiteral("边界标志"), isolated_);
    parameters->addRow(QStringLiteral("常量颜色 B"), valueBlue_);
    parameters->addRow(QStringLiteral("常量颜色 G"), valueGreen_);
    parameters->addRow(QStringLiteral("常量颜色 R"), valueRed_);
    parameters->addRow(QStringLiteral("常量颜色 A"), valueAlpha_);
    propertyWidget_->hide();

    const auto rerun = [this] { requestProcessing(); };
    QObject::connect(top_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(bottom_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(left_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(right_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(borderType_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     widget_,
                     rerun);
    QObject::connect(isolated_, &QCheckBox::toggled, widget_, rerun);
    QObject::connect(valueBlue_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(valueGreen_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(valueRed_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(valueAlpha_, qOverload<int>(&QSpinBox::valueChanged), widget_, rerun);
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &CopyMakeBorderNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &CopyMakeBorderNode::processError);
}

CopyMakeBorderNode::~CopyMakeBorderNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString CopyMakeBorderNode::Name()
{
    return QStringLiteral("CopyMakeBorder");
}

QString CopyMakeBorderNode::caption() const
{
    return QStringLiteral("图像边界扩展");
}

QString CopyMakeBorderNode::name() const
{
    return Name();
}

QString CopyMakeBorderNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return QStringLiteral("src");
        }
        if (port == 1) {
            return QStringLiteral("dst");
        }
        return {};
    }
    return port == 0 ? QStringLiteral("bordered") : QString();
}

bool CopyMakeBorderNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int CopyMakeBorderNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType CopyMakeBorderNode::dataType(QtNodes::PortType,
                                                    QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> CopyMakeBorderNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (inputIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void CopyMakeBorderNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                   QtNodes::PortIndex port)
{
    if (port > 1) {
        return;
    }

    const auto video = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto image = std::dynamic_pointer_cast<ImageData>(data);
    const QImage connectedImage = video ? video->image() : image ? image->image() : QImage();
    if (port == 0) {
        inputIsVideoFrame_ = video != nullptr;
        inputImage_ = connectedImage;
    } else {
        destinationImage_ = connectedImage;
    }
    requestProcessing();
}

QWidget *CopyMakeBorderNode::embeddedWidget()
{
    return widget_;
}

QWidget *CopyMakeBorderNode::propertyWidget()
{
    return propertyWidget_;
}

void CopyMakeBorderNode::restorePropertyWidget()
{
    if (!propertyWidget_) {
        return;
    }
    propertyWidget_->setParent(widget_);
    propertyWidget_->hide();
}

void CopyMakeBorderNode::requestProcessing()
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
    QBuffer imageBuffer(&imageBytes);
    if (!imageBuffer.open(QIODevice::WriteOnly) || !inputImage_.save(&imageBuffer, "PNG")) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        setStatus(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request;
    request.insert(QStringLiteral("operation"), QStringLiteral("copy_make_border"));
    request.insert(QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64()));
    request.insert(QStringLiteral("destination_image"), QString());
    if (!destinationImage_.isNull()) {
        QByteArray destinationBytes;
        QBuffer destinationBuffer(&destinationBytes);
        if (!destinationBuffer.open(QIODevice::WriteOnly)
            || !destinationImage_.save(&destinationBuffer, "PNG")) {
            pendingRequest_.clear();
            pendingRun_ = process_->state() != QProcess::NotRunning;
            setStatus(QStringLiteral("无法编码可选目标图像 dst"));
            return;
        }
        request.insert(QStringLiteral("destination_image"),
                       QString::fromLatin1(destinationBytes.toBase64()));
    }
    request.insert(QStringLiteral("top"), top_->value());
    request.insert(QStringLiteral("bottom"), bottom_->value());
    request.insert(QStringLiteral("left"), left_->value());
    request.insert(QStringLiteral("right"), right_->value());
    request.insert(QStringLiteral("border_type"), borderType_->currentData().toInt());
    request.insert(QStringLiteral("isolated"), isolated_->isChecked());
    QJsonArray value;
    value.append(valueBlue_->value());
    value.append(valueGreen_->value());
    value.append(valueRed_->value());
    value.append(valueAlpha_->value());
    request.insert(QStringLiteral("value"), value);
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);

    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    setStatus(QStringLiteral("正在扩展图像边界…"));
}

void CopyMakeBorderNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }

    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/shared/cv_image_ops.py");
    if (!QFileInfo::exists(scriptPath)) {
        setStatus(QStringLiteral("找不到图像处理脚本：%1").arg(scriptPath));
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

void CopyMakeBorderNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        setStatus(QStringLiteral("图像边界扩展失败：%1").arg(QString::fromUtf8(error)));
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
        || shape.at(0).toInt() != resultImage.height()
        || shape.at(1).toInt() != resultImage.width()
        || channels < 1 || channels > 4) {
        setStatus(QStringLiteral("Python 返回了无效的边界扩展图像"));
        invalidateOutput();
        return;
    }

    outputImage_ = resultImage;
    preview_->setText({});
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    setStatus(QStringLiteral("输出：%1 × %2，%3 通道 %4")
                  .arg(outputImage_.width())
                  .arg(outputImage_.height())
                  .arg(channels)
                  .arg(result.value(QStringLiteral("dtype")).toString()));
    Q_EMIT dataUpdated(0);
}

void CopyMakeBorderNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        setStatus(QStringLiteral("无法启动配置的 Python 解释器"));
        invalidateOutput();
    }
}

void CopyMakeBorderNode::invalidateOutput()
{
    Q_EMIT dataInvalidated(0);
}

void CopyMakeBorderNode::setStatus(const QString &text)
{
    status_->setText(text);
}
