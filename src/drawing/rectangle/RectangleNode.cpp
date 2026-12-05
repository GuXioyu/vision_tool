#include "RectangleNode.h"

#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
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

#include <array>
#include <limits>

RectangleNode::RectangleNode()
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
    const std::array<QString, 4> coordinateNames = {
        QStringLiteral("x1（点1横坐标）"),
        QStringLiteral("y1（点1纵坐标）"),
        QStringLiteral("x2（点2横坐标）"),
        QStringLiteral("y2（点2纵坐标）"),
    };
    for (int index = 0; index < 4; ++index) {
        coordinates_[index] = new QSpinBox(propertyWidget_);
        coordinates_[index]->setRange(std::numeric_limits<int>::min(),
                                      std::numeric_limits<int>::max());
        coordinates_[index]->setKeyboardTracking(false);
        coordinates_[index]->setValue(index < 2 ? 0 : 100);
        parameters->addRow(coordinateNames[index], coordinates_[index]);
        QObject::connect(coordinates_[index],
                         qOverload<int>(&QSpinBox::valueChanged),
                         this,
                         [this] { requestProcessing(); });
    }

    auto *colorButton = new QPushButton(propertyWidget_);
    colorButton->setFixedSize(28, 24);
    colorButton_ = colorButton;
    parameters->addRow(QStringLiteral("color（BGR 绘制颜色）"), colorButton);
    updateColorButton();
    QObject::connect(colorButton, &QPushButton::clicked, this, [this] {
        const QColor selected = QColorDialog::getColor(color_, propertyWidget_);
        if (selected.isValid()) {
            color_ = selected;
            updateColorButton();
            requestProcessing();
        }
    });

    thickness_ = new QSpinBox(propertyWidget_);
    thickness_->setRange(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
    thickness_->setKeyboardTracking(false);
    thickness_->setValue(2);
    thickness_->setToolTip(QStringLiteral("负值填充矩形；正值为边框线宽。"));
    parameters->addRow(QStringLiteral("thickness（边框线宽）"), thickness_);
    QObject::connect(thickness_,
                     qOverload<int>(&QSpinBox::valueChanged),
                     this,
                     [this] { requestProcessing(); });
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &RectangleNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
}

RectangleNode::~RectangleNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString RectangleNode::Name() { return QStringLiteral("Rectangle"); }
QString RectangleNode::name() const { return Name(); }

QJsonObject RectangleNode::save() const
{
    QJsonObject state = NodeDelegateModel::save();
    state.insert(QStringLiteral("color"), color_.name());
    return state;
}

void RectangleNode::load(const QJsonObject &state)
{
    NodeDelegateModel::load(state);
    const QColor restoredColor(state.value(QStringLiteral("color")).toString());
    if (restoredColor.isValid()) {
        color_ = restoredColor;
        updateColorButton();
    }
}
QString RectangleNode::caption() const { return QStringLiteral("绘制矩形"); }

QString RectangleNode::portCaption(QtNodes::PortType, QtNodes::PortIndex port) const
{
    return port == 0 ? QStringLiteral("img") : QString();
}

bool RectangleNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int RectangleNode::nPorts(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In || type == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType RectangleNode::dataType(QtNodes::PortType, QtNodes::PortIndex) const
{
    return ImageData().type();
}

std::shared_ptr<QtNodes::NodeData> RectangleNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || outputImage_.isNull()) {
        return {};
    }
    return std::make_shared<ImageData>(outputImage_);
}

void RectangleNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }
    const auto image = std::dynamic_pointer_cast<ImageData>(data);
    inputImage_ = image ? image->image() : QImage();
    requestProcessing();
}

QWidget *RectangleNode::embeddedWidget() { return widget_; }
QWidget *RectangleNode::propertyWidget() { return propertyWidget_; }

void RectangleNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void RectangleNode::requestProcessing()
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

    QJsonArray pt1{coordinates_[0]->value(), coordinates_[1]->value()};
    QJsonArray pt2{coordinates_[2]->value(), coordinates_[3]->value()};
    QJsonArray color{color_.blue(), color_.green(), color_.red()};
    QJsonObject request{
        {QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64())},
        {QStringLiteral("pt1"), pt1},
        {QStringLiteral("pt2"), pt2},
        {QStringLiteral("color"), color},
        {QStringLiteral("thickness"), thickness_->value()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    preview_->clear();
    status_->setText(QStringLiteral("正在绘制矩形"));
    if (!requestSuperseded_) {
        startProcess();
    }
}

void RectangleNode::startProcess()
{
    requestSuperseded_ = false;
    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    const QString scriptPath =
        QCoreApplication::applicationDirPath() + QStringLiteral("/drawing/rectangle/rectangle.py");
    if (!QFileInfo::exists(scriptPath)) {
        status_->setText(QStringLiteral("找不到矩形绘制脚本"));
        return;
    }
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(), {QStringLiteral("-B"), scriptPath});
}

void RectangleNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("矩形绘制失败：%1").arg(QString::fromUtf8(error)));
        return;
    }

    const QJsonObject result = QJsonDocument::fromJson(output).object();
    const QByteArray imageBytes =
        QByteArray::fromBase64(result.value(QStringLiteral("image")).toString().toLatin1());
    outputImage_ = QImage::fromData(imageBytes, "PNG");
    if (outputImage_.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效的矩形图像"));
        return;
    }
    preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    status_->setText(QStringLiteral("输出：%1 × %2")
                         .arg(outputImage_.width())
                         .arg(outputImage_.height()));
    Q_EMIT dataUpdated(0);
}

void RectangleNode::updateColorButton()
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
