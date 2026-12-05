#include "contours/CvContoursNode.h"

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
#include <QJsonObject>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

namespace {

void addAdvancedParameters(QVBoxLayout *layout,
                           QFormLayout *parameters,
                           QtNodes::NodeDelegateModel *node)
{
    auto *button = new QToolButton();
    button->setText(QStringLiteral("高级"));
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setArrowType(Qt::RightArrow);
    button->setCheckable(true);

    auto *section = new QWidget();
    parameters->setContentsMargins(0, 0, 0, 0);
    parameters->setRowWrapPolicy(QFormLayout::WrapLongRows);
    section->setLayout(parameters);
    layout->addWidget(button, 0, Qt::AlignLeft);
    layout->addWidget(section);
    section->hide();

    QObject::connect(button, &QToolButton::toggled, section,
                     [button, section, layout, node](bool expanded) {
                         button->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
                         section->setVisible(expanded);
                         auto *widget = layout->parentWidget();
                         if (widget->graphicsProxyWidget()) {
                             widget->adjustSize();
                             Q_EMIT node->requestNodeUpdate();
                         }
                     });
}

QJsonArray contoursToJson(const QVector<QVector<QPoint>> &contours)
{
    QJsonArray result;
    for (const QVector<QPoint> &contour : contours) {
        QJsonArray points;
        for (const QPoint &point : contour) {
            points.append(QJsonArray{point.x(), point.y()});
        }
        result.append(points);
    }
    return result;
}

bool contoursFromJson(const QJsonValue &value, QVector<QVector<QPoint>> &contours)
{
    if (!value.isArray()) {
        return false;
    }

    contours.clear();
    for (const QJsonValue &contourValue : value.toArray()) {
        if (!contourValue.isArray()) {
            return false;
        }
        QVector<QPoint> contour;
        for (const QJsonValue &pointValue : contourValue.toArray()) {
            if (!pointValue.isArray()) {
                return false;
            }
            const QJsonArray point = pointValue.toArray();
            if (point.size() != 2 || !point.at(0).isDouble() || !point.at(1).isDouble()) {
                return false;
            }
            contour.append(QPoint(point.at(0).toInt(), point.at(1).toInt()));
        }
        contours.append(contour);
    }
    return true;
}

bool hierarchyFromJson(const QJsonValue &value, QVector<QVector<int>> &hierarchy)
{
    if (!value.isArray()) {
        return false;
    }

    hierarchy.clear();
    for (const QJsonValue &itemValue : value.toArray()) {
        if (!itemValue.isArray()) {
            return false;
        }
        const QJsonArray item = itemValue.toArray();
        if (item.size() != 4) {
            return false;
        }
        QVector<int> links;
        for (const QJsonValue &link : item) {
            if (!link.isDouble()) {
                return false;
            }
            links.append(link.toInt());
        }
        hierarchy.append(links);
    }
    return true;
}

QByteArray encodeImage(const QImage &image)
{
    QByteArray imageBytes;
    QBuffer buffer(&imageBytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        return {};
    }
    return imageBytes;
}

bool parseObject(const QByteArray &bytes, QJsonObject &object)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return false;
    }
    object = document.object();
    return true;
}

QString cvScriptPath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/contours/cv_contours.py");
}

} // namespace

ContoursData::ContoursData(QVector<QVector<QPoint>> contours, QImage sourceImage)
    : contours_(std::move(contours))
    , sourceImage_(std::move(sourceImage))
{}

QtNodes::NodeDataType ContoursData::type() const
{
    return {QStringLiteral("contours"), QStringLiteral("Contours")};
}

const QVector<QVector<QPoint>> &ContoursData::contours() const
{
    return contours_;
}

const QImage &ContoursData::sourceImage() const
{
    return sourceImage_;
}

ContourHierarchyData::ContourHierarchyData(QVector<QVector<int>> hierarchy)
    : hierarchy_(std::move(hierarchy))
{}

QtNodes::NodeDataType ContourHierarchyData::type() const
{
    return {QStringLiteral("contour_hierarchy"), QStringLiteral("Contour hierarchy")};
}

const QVector<QVector<int>> &ContourHierarchyData::hierarchy() const
{
    return hierarchy_;
}

FindContoursNode::FindContoursNode()
{
    widget_ = new QWidget();
    mode_ = new QComboBox();
    method_ = new QComboBox();
    threshold_ = new QSpinBox();
    thresholdSlider_ = new QSlider(Qt::Horizontal);
    thresholdValue_ = new QLabel(QStringLiteral("127"));
    preview_ = new QPushButton(QStringLiteral("等待图像"));
    toggleOverlay_ = new QPushButton(QStringLiteral("隐藏轮廓"));
    status_ = new QLabel(QStringLiteral("等待图像"));
    process_ = new PythonWorkerProcess(this);

    mode_->addItem(QStringLiteral("RETR_EXTERNAL（仅外层轮廓）"), 0);
    mode_->addItem(QStringLiteral("RETR_LIST（全部轮廓，不分层级）"), 1);
    mode_->addItem(QStringLiteral("RETR_CCOMP（两级轮廓层级）"), 2);
    mode_->addItem(QStringLiteral("RETR_TREE（完整轮廓层级）"), 3);
    method_->addItem(QStringLiteral("CHAIN_APPROX_SIMPLE（压缩直线点）"), 2);
    method_->addItem(QStringLiteral("CHAIN_APPROX_NONE（保留全部边界点）"), 1);
    method_->addItem(QStringLiteral("CHAIN_APPROX_TC89_L1（Teh-Chin 简化 L1）"), 3);
    method_->addItem(QStringLiteral("CHAIN_APPROX_TC89_KCOS（Teh-Chin 简化 KCOS）"), 4);
    threshold_->setRange(0, 255);
    threshold_->setValue(127);
    threshold_->hide();
    thresholdSlider_->setRange(0, 255);
    thresholdSlider_->setValue(127);
    preview_->setFlat(true);
    preview_->setObjectName(QStringLiteral("canvasThumbnail"));
    preview_->setMinimumSize(240, 160);
    preview_->setIconSize(QSize(240, 160));
    toggleOverlay_->setFixedSize(76, 24);
    toggleOverlay_->setToolTip(QStringLiteral("切换原图与轮廓叠加"));
    status_->setWordWrap(true);

    auto *header = new QHBoxLayout();
    header->addWidget(new QLabel(QStringLiteral("cv2.findContours")));
    header->addStretch();

    auto *parameters = new QFormLayout();
    parameters->setRowWrapPolicy(QFormLayout::WrapLongRows);
    parameters->addRow(QStringLiteral("检索模式"), mode_);
    auto *thresholdControl = new QWidget();
    auto *thresholdLayout = new QHBoxLayout(thresholdControl);
    thresholdLayout->addWidget(thresholdSlider_, 1);
    thresholdLayout->addWidget(thresholdValue_);
    thresholdLayout->setContentsMargins(0, 0, 0, 0);
    thresholdSlider_->setToolTip(QStringLiteral("像素亮度大于此值时视为前景，范围 0–255"));
    parameters->addRow(QStringLiteral("二值阈值"), thresholdControl);

    auto *advanced = new QFormLayout();
    method_->setToolTip(QStringLiteral("选择轮廓边界点的保留或简化方式"));
    advanced->addRow(QStringLiteral("轮廓逼近"), method_);

    auto *layout = new QVBoxLayout(widget_);
    layout->addLayout(header);
    layout->addWidget(new QLabel(QStringLiteral("常用")));
    layout->addLayout(parameters);
    addAdvancedParameters(layout, advanced, this);
    layout->addWidget(toggleOverlay_, 0, Qt::AlignRight);
    layout->addWidget(preview_);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    QObject::connect(mode_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        requestProcessing();
    });
    QObject::connect(method_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        requestProcessing();
    });
    QObject::connect(threshold_, qOverload<int>(&QSpinBox::valueChanged), this, [this] {
        requestProcessing();
    });
    QObject::connect(thresholdSlider_, &QSlider::valueChanged, this, [this](int value) {
        threshold_->setValue(value);
        thresholdValue_->setText(QString::number(value));
        requestProcessing();
    });
    QObject::connect(toggleOverlay_, &QPushButton::clicked, this, [this] {
        showOverlay_ = !showOverlay_;
        toggleOverlay_->setText(showOverlay_ ? QStringLiteral("隐藏轮廓")
                                             : QStringLiteral("显示轮廓"));
        updatePreview();
        Q_EMIT previewChanged();
    });
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &FindContoursNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &FindContoursNode::processError);
}

FindContoursNode::~FindContoursNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString FindContoursNode::Name()
{
    return QStringLiteral("FindContours");
}

QString FindContoursNode::caption() const
{
    return QStringLiteral("查找轮廓");
}

QString FindContoursNode::name() const
{
    return Name();
}

QString FindContoursNode::portCaption(QtNodes::PortType portType,
                                      QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In) {
        return portIndex == 0 ? QStringLiteral("image") : QString();
    }
    if (portIndex == 0) {
        return QStringLiteral("contours");
    }
    if (portIndex == 1) {
        return QStringLiteral("hierarchy");
    }
    return {};
}

bool FindContoursNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int FindContoursNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::In ? 1U : 2U;
}

QtNodes::NodeDataType FindContoursNode::dataType(QtNodes::PortType portType,
                                                 QtNodes::PortIndex portIndex) const
{
    if (portType == QtNodes::PortType::In && portIndex == 0) {
        return ImageData().type();
    }
    if (portType == QtNodes::PortType::Out && portIndex == 0) {
        return ContoursData().type();
    }
    if (portType == QtNodes::PortType::Out && portIndex == 1) {
        return ContourHierarchyData().type();
    }
    return {};
}

std::shared_ptr<QtNodes::NodeData> FindContoursNode::outData(QtNodes::PortIndex port)
{
    if (!hasOutput_) {
        return {};
    }
    if (port == 0) {
        return std::make_shared<ContoursData>(contours_, inputImage_);
    }
    if (port == 1) {
        return std::make_shared<ContourHierarchyData>(hierarchy_);
    }
    return {};
}

void FindContoursNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                 QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }

    const auto videoFrameData = std::dynamic_pointer_cast<VideoFrameData>(data);
    const auto imageData = std::dynamic_pointer_cast<ImageData>(data);
    inputImage_ = videoFrameData ? videoFrameData->image()
                                 : imageData ? imageData->image() : QImage();
    requestProcessing();
}

QWidget *FindContoursNode::embeddedWidget()
{
    return widget_;
}

void FindContoursNode::requestProcessing()
{
    hasOutput_ = false;
    contours_.clear();
    hierarchy_.clear();
    overlayImage_ = {};
    invalidateOutputs();
    updatePreview();

    if (inputImage_.isNull()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        status_->setText(QStringLiteral("等待图像"));
        preview_->setText(QStringLiteral("等待图像"));
        preview_->setIcon({});
        return;
    }
    preview_->setText({});
    preview_->setIcon(QPixmap::fromImage(inputImage_).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));

    const QByteArray imageBytes = encodeImage(inputImage_);
    if (imageBytes.isEmpty()) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        status_->setText(QStringLiteral("无法编码输入图像"));
        return;
    }

    const QJsonObject request{
        {QStringLiteral("operation"), QStringLiteral("find_contours")},
        {QStringLiteral("image"), QString::fromLatin1(imageBytes.toBase64())},
        {QStringLiteral("mode"), mode_->currentData().toInt()},
        {QStringLiteral("method"), method_->currentData().toInt()},
        {QStringLiteral("threshold"), threshold_->value()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    status_->setText(QStringLiteral("正在查找轮廓…"));
}

const QImage &FindContoursNode::resultPreview() const
{
    return showOverlay_ ? overlayImage_ : inputImage_;
}

void FindContoursNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }
    if (!QFileInfo::exists(cvScriptPath())) {
        status_->setText(QStringLiteral("找不到 Python CV 脚本：%1").arg(cvScriptPath()));
        invalidateOutputs();
        return;
    }

    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    process_->setProcessEnvironment(pythonProcessEnvironment());
    process_->start(pythonWorkerExecutable(),
                    {QStringLiteral("-B"), cvScriptPath()});
}

void FindContoursNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("Python 查找轮廓失败：%1")
                             .arg(QString::fromUtf8(error)));
        invalidateOutputs();
        return;
    }

    QJsonObject result;
    QVector<QVector<QPoint>> contours;
    QVector<QVector<int>> hierarchy;
    if (!parseObject(output, result)
        || !contoursFromJson(result.value(QStringLiteral("contours")), contours)
        || !hierarchyFromJson(result.value(QStringLiteral("hierarchy")), hierarchy)) {
        status_->setText(QStringLiteral("Python 返回了无效轮廓数据"));
        invalidateOutputs();
        return;
    }

    const QImage overlayImage = QImage::fromData(
        QByteArray::fromBase64(result.value(QStringLiteral("overlay")).toString().toLatin1()),
        "PNG");
    if (overlayImage.isNull()) {
        status_->setText(QStringLiteral("Python 返回了无效轮廓预览"));
        invalidateOutputs();
        return;
    }
    contours_ = std::move(contours);
    hierarchy_ = std::move(hierarchy);
    overlayImage_ = overlayImage;
    updatePreview();
    hasOutput_ = true;
    status_->setText(QStringLiteral("找到 %1 个轮廓").arg(contours_.size()));
    Q_EMIT dataUpdated(0);
    Q_EMIT dataUpdated(1);
}

void FindContoursNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        status_->setText(QStringLiteral("无法启动 Python，请确认 python 在 PATH 中"));
        invalidateOutputs();
    }
}

void FindContoursNode::invalidateOutputs()
{
    Q_EMIT dataInvalidated(0);
    Q_EMIT dataInvalidated(1);
    // QtNodes forwards output data only on dataUpdated, including empty output.
    Q_EMIT dataUpdated(0);
    Q_EMIT dataUpdated(1);
}

void FindContoursNode::updatePreview()
{
    const QImage &image = showOverlay_ && !overlayImage_.isNull() ? overlayImage_ : inputImage_;
    if (image.isNull()) {
        preview_->setText(QStringLiteral("等待图像"));
        preview_->setIcon({});
        return;
    }
    preview_->setText({});
    preview_->setIcon(QPixmap::fromImage(image).scaled(
        preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

ApproxPolyDPNode::ApproxPolyDPNode()
{
    widget_ = new QWidget();
    epsilon_ = new QDoubleSpinBox();
    epsilonSlider_ = new QSlider(Qt::Horizontal);
    epsilonValue_ = new QLabel(QStringLiteral("2.0"));
    closed_ = new QComboBox();
    status_ = new QLabel(QStringLiteral("等待轮廓"));
    process_ = new PythonWorkerProcess(this);

    epsilon_->setRange(0.0, 10000.0);
    epsilon_->setValue(2.0);
    epsilon_->setSingleStep(0.5);
    epsilon_->setDecimals(2);
    epsilon_->hide();
    epsilonSlider_->setRange(0, 1000);
    epsilonSlider_->setValue(20);
    closed_->addItem(QStringLiteral("闭合轮廓"), true);
    closed_->addItem(QStringLiteral("开放曲线"), false);
    status_->setWordWrap(true);

    auto *header = new QHBoxLayout();
    header->addWidget(new QLabel(QStringLiteral("cv2.approxPolyDP")));
    header->addStretch();

    auto *parameters = new QFormLayout();
    auto *epsilonControl = new QWidget();
    auto *epsilonLayout = new QHBoxLayout(epsilonControl);
    epsilonLayout->addWidget(epsilonSlider_, 1);
    epsilonLayout->addWidget(epsilonValue_);
    epsilonLayout->setContentsMargins(0, 0, 0, 0);
    epsilonSlider_->setToolTip(QStringLiteral("原轮廓与近似曲线之间的最大距离；值越大，通常保留的顶点越少"));
    parameters->addRow(QStringLiteral("近似容差 (px)"), epsilonControl);

    auto *advanced = new QFormLayout();
    advanced->addRow(QStringLiteral("首尾处理"), closed_);

    auto *layout = new QVBoxLayout(widget_);
    layout->addLayout(header);
    layout->addWidget(new QLabel(QStringLiteral("常用")));
    layout->addLayout(parameters);
    addAdvancedParameters(layout, advanced, this);
    layout->addWidget(status_);
    layout->setContentsMargins(8, 8, 8, 8);

    QObject::connect(epsilon_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] {
        requestProcessing();
    });
    QObject::connect(epsilonSlider_, &QSlider::valueChanged, this, [this](int value) {
        const double epsilon = value / 10.0;
        epsilonValue_->setText(QString::number(epsilon, 'f', 1));
        epsilon_->setValue(epsilon);
        requestProcessing();
    });
    QObject::connect(closed_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        requestProcessing();
    });
    QObject::connect(process_, &PythonWorkerProcess::started, this, [this] {
        process_->write(runningRequest_);
        process_->closeWriteChannel();
    });
    QObject::connect(process_,
                     &PythonWorkerProcess::finished,
                     this,
                     &ApproxPolyDPNode::processFinished);
    QObject::connect(process_, &PythonWorkerProcess::errorOccurred, this, &ApproxPolyDPNode::processError);
}

ApproxPolyDPNode::~ApproxPolyDPNode()
{
    if (process_->state() != QProcess::NotRunning) {
        process_->kill();
        process_->waitForFinished(1000);
    }
    delete widget_;
}

QString ApproxPolyDPNode::Name()
{
    return QStringLiteral("ApproxPolyDP");
}

QString ApproxPolyDPNode::caption() const
{
    return QStringLiteral("多边形近似");
}

QString ApproxPolyDPNode::name() const
{
    return Name();
}

QString ApproxPolyDPNode::portCaption(QtNodes::PortType portType,
                                     QtNodes::PortIndex portIndex) const
{
    if (portIndex != 0) {
        return {};
    }
    return portType == QtNodes::PortType::In ? QStringLiteral("contours")
                                              : QStringLiteral("polygons");
}

bool ApproxPolyDPNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const
{
    return true;
}

unsigned int ApproxPolyDPNode::nPorts(QtNodes::PortType portType) const
{
    return portType == QtNodes::PortType::In || portType == QtNodes::PortType::Out ? 1U : 0U;
}

QtNodes::NodeDataType ApproxPolyDPNode::dataType(QtNodes::PortType portType,
                                                 QtNodes::PortIndex portIndex) const
{
    if ((portType == QtNodes::PortType::In || portType == QtNodes::PortType::Out)
        && portIndex == 0) {
        return ContoursData().type();
    }
    return {};
}

std::shared_ptr<QtNodes::NodeData> ApproxPolyDPNode::outData(QtNodes::PortIndex port)
{
    if (port != 0 || !hasOutput_) {
        return {};
    }
    return std::make_shared<ContoursData>(polygons_, sourceImage_);
}

void ApproxPolyDPNode::setInData(std::shared_ptr<QtNodes::NodeData> data,
                                 QtNodes::PortIndex port)
{
    if (port != 0) {
        return;
    }

    const auto contoursData = std::dynamic_pointer_cast<ContoursData>(data);
    hasInput_ = contoursData != nullptr;
    inputContours_ = contoursData ? contoursData->contours() : QVector<QVector<QPoint>>();
    sourceImage_ = contoursData ? contoursData->sourceImage() : QImage{};
    requestProcessing();
}

QWidget *ApproxPolyDPNode::embeddedWidget()
{
    return widget_;
}

QImage ApproxPolyDPNode::resultPreview() const
{
    if (!hasOutput_ || sourceImage_.isNull()) return {};
    auto image = sourceImage_.convertToFormat(QImage::Format_RGB32);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(0, 255, 0), 2));
    for (const auto &polygon : polygons_) {
        if (polygon.size() == 1) {
            painter.drawPoint(polygon.front());
        } else if (polygon.size() > 1) {
            painter.drawPolyline(polygon.constData(), polygon.size());
            if (closed_->currentData().toBool()) {
                painter.drawLine(polygon.front(), polygon.back());
            }
        }
    }
    painter.end();
    return image;
}

void ApproxPolyDPNode::requestProcessing()
{
    hasOutput_ = false;
    polygons_.clear();
    invalidateOutput();

    if (!hasInput_) {
        pendingRequest_.clear();
        pendingRun_ = process_->state() != QProcess::NotRunning;
        status_->setText(QStringLiteral("等待轮廓"));
        return;
    }

    const QJsonObject request{
        {QStringLiteral("operation"), QStringLiteral("approx_poly_dp")},
        {QStringLiteral("contours"), contoursToJson(inputContours_)},
        {QStringLiteral("epsilon"), epsilon_->value()},
        {QStringLiteral("closed"), closed_->currentData().toBool()},
    };
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    if (process_->state() == QProcess::NotRunning) {
        startProcess();
    } else {
        pendingRun_ = true;
    }
    status_->setText(QStringLiteral("正在近似多边形…"));
}

void ApproxPolyDPNode::startProcess()
{
    if (pendingRequest_.isEmpty()) {
        return;
    }
    if (!QFileInfo::exists(cvScriptPath())) {
        status_->setText(QStringLiteral("找不到 Python CV 脚本：%1").arg(cvScriptPath()));
        invalidateOutput();
        return;
    }

    runningRequest_ = pendingRequest_;
    pendingRequest_.clear();
    pendingRun_ = false;
    process_->setProcessEnvironment(pythonProcessEnvironment());
    process_->start(pythonWorkerExecutable(),
                    {QStringLiteral("-B"), cvScriptPath()});
}

void ApproxPolyDPNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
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
        status_->setText(QStringLiteral("Python 多边形近似失败：%1")
                             .arg(QString::fromUtf8(error)));
        invalidateOutput();
        return;
    }

    QJsonObject result;
    QVector<QVector<QPoint>> polygons;
    if (!parseObject(output, result)
        || !contoursFromJson(result.value(QStringLiteral("polygons")), polygons)) {
        status_->setText(QStringLiteral("Python 返回了无效多边形数据"));
        invalidateOutput();
        return;
    }

    polygons_ = std::move(polygons);
    hasOutput_ = true;
    int vertexCount = 0;
    for (const QVector<QPoint> &polygon : polygons_) {
        vertexCount += polygon.size();
    }
    status_->setText(QStringLiteral("%1 个轮廓，%2 个顶点")
                         .arg(polygons_.size())
                         .arg(vertexCount));
    Q_EMIT dataUpdated(0);
}

void ApproxPolyDPNode::processError(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        pendingRun_ = false;
        pendingRequest_.clear();
        status_->setText(QStringLiteral("无法启动 Python，请确认 python 在 PATH 中"));
        invalidateOutput();
    }
}

void ApproxPolyDPNode::invalidateOutput()
{
    Q_EMIT dataInvalidated(0);
    Q_EMIT dataUpdated(0);
}
