#include "DrawContoursNode.h"

#include "contours/CvContoursNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QCheckBox>
#include <QColorDialog>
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

#include <limits>

DrawContoursNode::DrawContoursNode() : DrawContoursNode(false) {}

DrawContoursNode::DrawContoursNode(bool drawPolylines)
{
    widget_ = new QWidget();

    preview_ = new QLabel(widget_);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setFixedSize(240, 160);
    preview_->setStyleSheet(QStringLiteral("QLabel { background:#F2F4F8; color:#6E7482; border: 1px solid rgba(15,23,42,18); border-radius:8px; }"));
    status_ = new QLabel(widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->addWidget(preview_);
    layout->addWidget(status_);

    propertyWidget_ = new QWidget(widget_);
    auto *parameters = new QFormLayout(propertyWidget_);
    colorButton_ = new QPushButton(propertyWidget_);
    colorButton_->setFixedSize(28, 24);
    updateColorButton();
    parameters->addRow(QStringLiteral("color（BGR 绘制颜色）"), colorButton_);
    thickness_ = new QSpinBox(propertyWidget_);
    if (drawPolylines) {
        isClosed_ = new QCheckBox(propertyWidget_);
        parameters->addRow(QStringLiteral("isClosed（连接末点与首点）"), isClosed_);
        QObject::connect(isClosed_, &QCheckBox::toggled, this, &DrawContoursNode::requestProcessing);
        thickness_->setRange(1, 32767); // OpenCV's drawing thickness limit.
    } else {
        thickness_->setRange(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
        thickness_->setValue(2);
        thickness_->setToolTip(QStringLiteral("负值填充轮廓内部；正值设置线宽。"));
    }
    parameters->addRow(QStringLiteral("thickness（线宽）"), thickness_);
    propertyWidget_->hide();

    QObject::connect(colorButton_, &QPushButton::clicked, this, [this] {
        const QColor selected = QColorDialog::getColor(color_, propertyWidget_);
        if (selected.isValid()) {
            color_ = selected;
            updateColorButton();
            requestProcessing();
        }
    });
    QObject::connect(thickness_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &DrawContoursNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
    requestProcessing();
}

DrawContoursNode::~DrawContoursNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString DrawContoursNode::Name() { return QStringLiteral("DrawContours"); }
QString DrawContoursNode::name() const { return Name(); }

QJsonObject DrawContoursNode::save() const
{
    QJsonObject state = NodeDelegateModel::save();
    state.insert(QStringLiteral("color"), color_.name());
    return state;
}

void DrawContoursNode::load(const QJsonObject &state)
{
    NodeDelegateModel::load(state);
    const QColor restoredColor(state.value(QStringLiteral("color")).toString());
    if (restoredColor.isValid()) {
        color_ = restoredColor;
        updateColorButton();
    }
}
QString DrawContoursNode::caption() const { return QStringLiteral("绘制轮廓"); }

QString DrawContoursNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In) {
        if (port == 0) {
            return QStringLiteral("image");
        }
        if (port == 1) {
            return isClosed_ ? QStringLiteral("pts") : QStringLiteral("contours");
        }
        return {};
    }
    return port == 0 ? QStringLiteral("image") : QString();
}

bool DrawContoursNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int DrawContoursNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::In) {
        return 2U;
    }
    return type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType DrawContoursNode::dataType(QtNodes::PortType type,
                                                 QtNodes::PortIndex port) const
{
    if (type == QtNodes::PortType::In && port == 1) {
        return ContoursData().type();
    }
    if ((type == QtNodes::PortType::In && port == 0)
        || (type == QtNodes::PortType::Out && port == 0)) {
        return ImageData().type();
    }
    return {};
}

std::shared_ptr<QtNodes::NodeData> DrawContoursNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    return std::make_shared<ImageData>(outputImage_);
}

void DrawContoursNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                 QtNodes::PortIndex port)
{
    if (port == 0) {
        const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
        inputImage_ = imageData ? imageData->image() : QImage();
    } else if (port == 1) {
        const auto contoursData = std::dynamic_pointer_cast<ContoursData>(data);
        hasContoursInput_ = contoursData != nullptr;
        contours_ = contoursData ? contoursData->contours() : QVector<QVector<QPoint>>();
    } else {
        return;
    }
    requestProcessing();
}

QWidget *DrawContoursNode::embeddedWidget() { return widget_; }
QWidget *DrawContoursNode::propertyWidget() { return propertyWidget_; }

void DrawContoursNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void DrawContoursNode::requestProcessing()
{
    pendingRequest_.clear();
    requestSuperseded_ = process_.state() != QProcess::NotRunning;
    if (!outputImage_.isNull()) {
        outputImage_ = {};
        preview_->clear();
        if (isClosed_) {
            Q_EMIT dataUpdated(0);
        } else {
            Q_EMIT dataInvalidated(0);
        }
    }
    if (inputImage_.isNull() || !hasContoursInput_) {
        preview_->setText(isClosed_ ? QStringLiteral("等待图像和顶点组") : QStringLiteral("等待图像和轮廓"));
        status_->setText(isClosed_ ? QStringLiteral("连接 image 和 pts") : QStringLiteral("连接 image 图像和 contours 轮廓"));
        return;
    }

    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }

    QJsonArray contourValues;
    for (const QVector<QPoint> &contour : contours_) {
        QJsonArray points;
        for (const QPoint &point : contour) {
            points.append(QJsonArray{point.x(), point.y()});
        }
        contourValues.append(points);
    }
    QJsonObject request{
        {QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64())},
        {QStringLiteral("contours"), contourValues},
        {QStringLiteral("color"), QJsonArray{color_.blue(), color_.green(), color_.red()}},
        {QStringLiteral("thickness"), thickness_->value()},
    };
    if (isClosed_) {
        request.insert(QStringLiteral("isClosed"), isClosed_->isChecked());
    }
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(isClosed_ ? QStringLiteral("正在绘制折线") : QStringLiteral("正在绘制全部轮廓"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void DrawContoursNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath = QCoreApplication::applicationDirPath()
        + (isClosed_ ? QStringLiteral("/drawing/polylines/polylines.py")
                     : QStringLiteral("/drawing/draw_contours/draw_contours.py"));
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(isClosed_ ? QStringLiteral("找不到折线绘制脚本") : QStringLiteral("找不到轮廓绘制脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void DrawContoursNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        const QString message = isClosed_ ? QStringLiteral("折线绘制失败：%1")
                                          : QStringLiteral("轮廓绘制失败：%1");
        status_->setText(message.arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的绘制图像"));
        return;
    }
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height()));
    Q_EMIT dataUpdated(0);
}

void DrawContoursNode::updateColorButton()
{
    colorButton_->setStyleSheet(QStringLiteral(
                                    "QPushButton { background-color: rgb(%1,%2,%3); border:1px solid #64727a; }")
                                    .arg(color_.red())
                                    .arg(color_.green())
                                    .arg(color_.blue()));
    colorButton_->setToolTip(QStringLiteral("绘制颜色：BGR (%1, %2, %3)")
                                 .arg(color_.blue())
                                 .arg(color_.green())
                                 .arg(color_.red()));
}
