#include "CvtColorNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

CvtColorNode::CvtColorNode()
{
    widget_ = new QWidget();

    preview_ = new QLabel(QStringLiteral("等待图像"), widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_ = new QLabel(QStringLiteral("等待图像"), widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    mode_ = new QComboBox(propertyWidget_);
    mode_->addItem(QStringLiteral("BGR → RGB 通道换序"), QStringLiteral("bgr_to_rgb"));
    mode_->addItem(QStringLiteral("BGR → 灰度图"), QStringLiteral("bgr_to_gray"));
    mode_->addItem(QStringLiteral("BGR → HSV"), QStringLiteral("bgr_to_hsv"));
    mode_->addItem(QStringLiteral("HSV → BGR"), QStringLiteral("hsv_to_bgr"));
    mode_->addItem(QStringLiteral("BGR → HLS"), QStringLiteral("bgr_to_hls"));
    mode_->addItem(QStringLiteral("BGR → YCrCb"), QStringLiteral("bgr_to_ycrcb"));
    mode_->addItem(QStringLiteral("BGR → Lab"), QStringLiteral("bgr_to_lab"));
    mode_->setMaxVisibleItems(7);
    mode_->setToolTip(QStringLiteral("选择 cvtColor 的常用颜色空间转换方式。"));
    parameters->addRow(QStringLiteral("转换 code（转换方式）"), mode_);
    propertyWidget_->hide();

    QObject::connect(mode_,
                     qOverload<int>(&QComboBox::currentIndexChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &CvtColorNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

CvtColorNode::~CvtColorNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString CvtColorNode::Name() { return QStringLiteral("CvtColor"); }
QString CvtColorNode::name() const { return Name(); }
QString CvtColorNode::caption() const { return QStringLiteral("颜色空间转换"); }

QString CvtColorNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (port != 0) {
        return {};
    }
    return type == QtNodes::PortType::In ? QStringLiteral("src") : QStringLiteral("dst");
}

bool CvtColorNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int CvtColorNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType CvtColorNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> CvtColorNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    if (sourceIsVideoFrame_) {
        return std::make_shared<VideoFrameData>(outputImage_);
    }
    return std::make_shared<ImageData>(outputImage_);
}

void CvtColorNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    inputImage_ = videoFrame ? videoFrame->image()
                             : imageData ? imageData->image() : QImage();
    sourceIsVideoFrame_ = videoFrame != nullptr;
    requestProcessing();
}

QWidget *CvtColorNode::embeddedWidget() { return widget_; }
QWidget *CvtColorNode::propertyWidget() { return propertyWidget_; }

void CvtColorNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void CvtColorNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputImage_.isNull()) {
        outputImage_ = {};
        preview_->clear();
        Q_EMIT dataInvalidated(0);
    }
    if (inputImage_.isNull()) {
        preview_->setText(QStringLiteral("等待图像"));
        status_->setText(QStringLiteral("等待图像"));
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonObject request{
        {QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64())},
        {QStringLiteral("mode"), mode_->currentData().toString()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(QStringLiteral("正在转换颜色空间"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void CvtColorNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/color/cvt_color/cvt_color.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到颜色空间转换脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void CvtColorNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("颜色空间转换失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的图像"));
        return;
    }

    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2，%3 通道 %4")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height())
                         .arg(result.value(QStringLiteral("channels")).toInt())
                         .arg(result.value(QStringLiteral("dtype")).toString()));
    Q_EMIT dataUpdated(0);
}
