#include "PoseToolsNode.h"

#include "calibration/CameraCalibrationNode.h"
#include "features/GeometryLocatorNode.h"
#include "scripting/LogicNode.h"
#include "media/MediaNodes.h"
#include "PythonProcessEnvironment.h"

#include <QBuffer>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <utility>

namespace {
QJsonArray numbers(const QVector<double> &values)
{
    QJsonArray array;
    for (double value : values) {
        array.append(value);
    }
    return array;
}
}

PoseToolsNode::PoseToolsNode() : PoseToolsNode(Operation::Solve) {}
SolvePnPRansacNode::SolvePnPRansacNode() : PoseToolsNode(Operation::Ransac) {}
RodriguesNode::RodriguesNode() : PoseToolsNode(Operation::Rodrigues) {}
ProjectPointsNode::ProjectPointsNode() : PoseToolsNode(Operation::Project) {}
DrawFrameAxesNode::DrawFrameAxesNode() : PoseToolsNode(Operation::DrawAxes) {}

PoseToolsNode::PoseToolsNode(Operation operation) : operation_(operation)
{
    const Port camera{"camera_matrix", "cameraMatrix", Data::CameraMatrix};
    const Port distortion{"dist_coeffs", "distCoeffs", Data::Distortion};
    const Port objectPoints{"object_points", "objectPoints", Data::List};
    const Port imagePoints{"image_points", "imagePoints", Data::Points};
    const Port rvec{"rvec", "rvec", Data::List};
    const Port tvec{"tvec", "tvec", Data::List};
    const Port jacobian{"jacobian", "jacobian", Data::List};
    const Port image{"image", "image", Data::Image};
    switch (operation_) {
    case Operation::Solve:
    case Operation::Ransac:
        inputs_ = {objectPoints, imagePoints, camera, distortion};
        outputs_ = {{"retval", "retval", Data::Boolean}, rvec, tvec};
        if (operation_ == Operation::Ransac) {
            outputs_.append(Port{"inliers", "inliers", Data::List});
        }
        break;
    case Operation::Rodrigues:
        inputs_ = {{"src", "src", Data::List}};
        outputs_ = {{"dst", "dst", Data::List}, jacobian};
        break;
    case Operation::Project:
        inputs_ = {objectPoints, rvec, tvec, camera, distortion};
        outputs_ = {imagePoints, jacobian};
        break;
    case Operation::DrawAxes:
        inputs_ = {image, rvec, tvec, camera, distortion};
        outputs_ = {image};
        break;
    }

    widget_ = new QWidget();
    status_ = new QLabel(widget_);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(widget_);
    layout->addWidget(status_);
    if (operation_ == Operation::DrawAxes) {
        preview_ = new QLabel(widget_);
        preview_->setFixedSize(136, 92);
        preview_->setAlignment(Qt::AlignCenter);
        layout->addWidget(preview_);
    }

    propertyWidget_ = new QWidget(widget_);
    auto *form = new QFormLayout(propertyWidget_);
    const auto addJson = [this, form](const QString &label, const QString &placeholder) {
        auto *field = new QLineEdit(propertyWidget_);
        field->setPlaceholderText(placeholder);
        form->addRow(label, field);
        QObject::connect(field, &QLineEdit::editingFinished, this, &PoseToolsNode::requestProcessing);
        return field;
    };
    const auto addInteger = [this, form](const QString &label, int max, int value) {
        auto *spin = new QSpinBox(propertyWidget_);
        spin->setRange(1, max);
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        form->addRow(label, spin);
        QObject::connect(spin, &QSpinBox::valueChanged, this, &PoseToolsNode::requestProcessing);
        return spin;
    };
    const auto addDecimal = [this, form](const QString &label, double min, double max, double value) {
        auto *spin = new QDoubleSpinBox(propertyWidget_);
        spin->setDecimals(4);
        spin->setRange(min, max);
        spin->setValue(value);
        spin->setKeyboardTracking(false);
        form->addRow(label, spin);
        QObject::connect(spin, &QDoubleSpinBox::valueChanged, this, &PoseToolsNode::requestProcessing);
        return spin;
    };
    if (operation_ == Operation::Solve || operation_ == Operation::Ransac) {
        method_ = new QComboBox(propertyWidget_);
        method_->addItem(QStringLiteral("迭代法"), QStringLiteral("iterative"));
        method_->addItem(QStringLiteral("EPnP"), QStringLiteral("epnp"));
        form->addRow(QStringLiteral("求解方法"), method_);
        QObject::connect(method_, &QComboBox::currentIndexChanged, this, &PoseToolsNode::requestProcessing);
        imagePoints_ = addJson(QStringLiteral("二维点（未连线时）"), QStringLiteral("[[u,v],...]"));
    }
    if (operation_ != Operation::Rodrigues) {
        cameraMatrix_ = addJson(QStringLiteral("相机内参（未连线时）"), QStringLiteral("[[fx,0,cx],[0,fy,cy],[0,0,1]]"));
        distortion_ = addJson(QStringLiteral("畸变（未连线时）"), QStringLiteral("[k1,k2,p1,p2,k3]"));
    }
    if (operation_ == Operation::Ransac) {
        iterations_ = addInteger(QStringLiteral("RANSAC 最大迭代次数"), 100000, 100);
        reprojectionError_ = addDecimal(QStringLiteral("重投影误差上限（像素）"), 0.0001, 10000.0, 8.0);
        confidence_ = addDecimal(QStringLiteral("RANSAC 置信度"), 0.0001, 0.9999, 0.99);
        confidence_->setSingleStep(0.01);
    }
    if (operation_ == Operation::DrawAxes) {
        length_ = addDecimal(QStringLiteral("轴长度（物体坐标单位）"), 0.0001, 1000000.0, 1.0);
        thickness_ = addInteger(QStringLiteral("线宽（像素）"), 100, 3);
    }
    propertyWidget_->hide();

    QObject::connect(&process_, &PythonWorkerProcess::started, this, [this] {
        process_.write(runningRequest_);
        process_.closeWriteChannel();
    });
    QObject::connect(&process_, &PythonWorkerProcess::finished, this, &PoseToolsNode::processFinished);
    QObject::connect(&process_, &PythonWorkerProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status_->setText(QStringLiteral("无法启动配置的 Python 解释器"));
        }
    });
    requestProcessing();
}

PoseToolsNode::~PoseToolsNode()
{
    process_.disconnect(this);
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished(1000);
    }
    delete propertyWidget_.data();
    delete widget_;
}

QString PoseToolsNode::Name() { return QStringLiteral("SolvePnP"); }
QString PoseToolsNode::name() const { return Name(); }
QString SolvePnPRansacNode::Name() { return QStringLiteral("SolvePnPRansac"); }
QString SolvePnPRansacNode::name() const { return Name(); }
QString RodriguesNode::Name() { return QStringLiteral("Rodrigues"); }
QString RodriguesNode::name() const { return Name(); }
QString ProjectPointsNode::Name() { return QStringLiteral("ProjectPoints"); }
QString ProjectPointsNode::name() const { return Name(); }
QString DrawFrameAxesNode::Name() { return QStringLiteral("DrawFrameAxes"); }
QString DrawFrameAxesNode::name() const { return Name(); }

QString PoseToolsNode::caption() const
{
    switch (operation_) {
    case Operation::Solve: return QStringLiteral("PnP 位姿估计");
    case Operation::Ransac: return QStringLiteral("RANSAC 位姿估计");
    case Operation::Rodrigues: return QStringLiteral("Rodrigues 旋转转换");
    case Operation::Project: return QStringLiteral("三维点投影");
    case Operation::DrawAxes: return QStringLiteral("绘制三维坐标轴");
    }
    return {};
}

const QVector<PoseToolsNode::Port> &PoseToolsNode::ports(QtNodes::PortType type) const
{
    return type == QtNodes::PortType::In ? inputs_ : outputs_;
}

QString PoseToolsNode::portCaption(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    const auto &entries = ports(type);
    return port < entries.size() ? QString::fromLatin1(entries.at(port).caption) : QString();
}

bool PoseToolsNode::portCaptionVisible(QtNodes::PortType, QtNodes::PortIndex) const { return true; }

unsigned int PoseToolsNode::nPorts(QtNodes::PortType type) const
{
    if (type == QtNodes::PortType::None) {
        return 0;
    }
    return static_cast<unsigned int>(ports(type).size());
}

QtNodes::NodeDataType PoseToolsNode::dataType(QtNodes::PortType type, QtNodes::PortIndex port) const
{
    const auto &entries = ports(type);
    if (port < entries.size()) {
        switch (entries.at(port).data) {
        case Data::List: return LogicValueData(QStringLiteral("list"), {}).type();
        case Data::Points: return LocatorCornersData().type();
        case Data::CameraMatrix: return CameraMatrixData().type();
        case Data::Distortion: return DistortionCoefficientsData().type();
        case Data::Boolean: return LogicValueData(QStringLiteral("bool"), {}).type();
        case Data::Image: return ImageData().type();
        }
    }
    return {};
}

std::shared_ptr<QtNodes::NodeData> PoseToolsNode::outData(QtNodes::PortIndex port)
{
    if (port >= outputs_.size()) {
        return {};
    }
    const Port &entry = outputs_.at(port);
    const auto value = result_.value(QString::fromLatin1(entry.key));
    if (entry.data == Data::Image && !outputImage_.isNull()) {
        return std::make_shared<ImageData>(outputImage_);
    }
    if (entry.data == Data::Boolean && value.isBool()) {
        return std::make_shared<LogicValueData>(QStringLiteral("bool"), value);
    }
    if (!value.isArray()) {
        return {};
    }
    if (entry.data == Data::List) {
        return std::make_shared<LogicValueData>(QStringLiteral("list"), value);
    }
    if (entry.data == Data::Points) {
        QVector<QPointF> points;
        for (const QJsonValue &row : value.toArray()) {
            const auto point = row.toArray();
            points.append(QPointF(point.at(0).toDouble(), point.at(1).toDouble()));
        }
        return std::make_shared<LocatorCornersData>(points);
    }
    return {};
}

void PoseToolsNode::setInData(std::shared_ptr<QtNodes::NodeData> data, QtNodes::PortIndex port)
{
    if (port >= inputs_.size()) {
        return;
    }
    const Port &entry = inputs_.at(port);
    const QString key = QString::fromLatin1(entry.key);
    if (entry.data == Data::Image) {
        const auto image = std::dynamic_pointer_cast<ImageData>(data);
        const auto frame = std::dynamic_pointer_cast<VideoFrameData>(data);
        inputImage_ = image ? image->image() : frame ? frame->image() : QImage();
        queueProcessing(frame && !inputImage_.isNull());
        return;
    } else {
        values_.remove(key);
        if (const auto list = std::dynamic_pointer_cast<LogicValueData>(data)) {
            values_.insert(key, list->value());
        } else if (const auto points = std::dynamic_pointer_cast<LocatorCornersData>(data)) {
            QJsonArray rows;
            for (const QPointF &point : points->corners()) {
                rows.append(QJsonArray{point.x(), point.y()});
            }
            values_.insert(key, rows);
        } else if (const auto camera = std::dynamic_pointer_cast<CameraMatrixData>(data)) {
            values_.insert(key, numbers(camera->values()));
        } else if (const auto distortion = std::dynamic_pointer_cast<DistortionCoefficientsData>(data)) {
            values_.insert(key, numbers(distortion->values()));
        }
    }
    requestProcessing();
}

QWidget *PoseToolsNode::embeddedWidget() { return widget_; }
QWidget *PoseToolsNode::propertyWidget() { return propertyWidget_; }

void PoseToolsNode::restorePropertyWidget()
{
    if (propertyWidget_) {
        propertyWidget_->setParent(widget_);
        propertyWidget_->hide();
    }
}

void PoseToolsNode::requestProcessing()
{
    queueProcessing(false);
}

void PoseToolsNode::queueProcessing(bool newVideoFrame)
{
    pendingRequest_.clear();
    const bool busy = process_.state() != QProcess::NotRunning;
    // A newer frame can wait while the current one finishes; edits and disconnects invalidate it.
    superseded_ = busy && (!newVideoFrame || superseded_);
    if (!newVideoFrame && (!result_.isEmpty() || !outputImage_.isNull())) {
        result_ = {};
        outputImage_ = {};
        if (preview_) {
            preview_->clear();
        }
        for (QtNodes::PortIndex port = 0; port < outputs_.size(); ++port) {
            Q_EMIT dataUpdated(port);
        }
    }

    QJsonObject request = values_;
    if (method_) {
        request.insert(QStringLiteral("method"), method_->currentData().toString());
    }
    if (iterations_) {
        request.insert(QStringLiteral("iterations"), iterations_->value());
        request.insert(QStringLiteral("reprojection_error"), reprojectionError_->value());
        request.insert(QStringLiteral("confidence"), confidence_->value());
    }
    if (length_) {
        request.insert(QStringLiteral("length"), length_->value());
        request.insert(QStringLiteral("thickness"), thickness_->value());
    }

    for (const Port &port : inputs_) {
        const QString key = QString::fromLatin1(port.key);
        if (port.data == Data::Image) {
            if (inputImage_.isNull()) {
                status_->setText(QStringLiteral("等待图像"));
                return;
            }
            QByteArray png;
            QBuffer buffer(&png);
            if (!buffer.open(QIODevice::WriteOnly) || !inputImage_.save(&buffer, "PNG")) {
                status_->setText(QStringLiteral("无法编码输入图像"));
                return;
            }
            request.insert(key, QString::fromLatin1(png.toBase64()));
        }
        if (request.contains(key)) {
            continue;
        }

        // Hand-entered calibration and 2D correspondences are used only without a data input.
        const QLineEdit *field = nullptr;
        if (port.data == Data::CameraMatrix) {
            field = cameraMatrix_;
        } else if (port.data == Data::Distortion) {
            field = distortion_;
        } else if (port.data == Data::Points) {
            field = imagePoints_;
        }
        if (field && !field->text().trimmed().isEmpty()) {
            const auto parsed = QJsonDocument::fromJson(field->text().toUtf8());
            if (!parsed.isArray()) {
                status_->setText(QStringLiteral("%1 需要 JSON 数组").arg(QString::fromLatin1(port.caption)));
                return;
            }
            request.insert(key, parsed.array());
        } else if (port.data != Data::Distortion) {
            status_->setText(QStringLiteral("等待 %1").arg(QString::fromLatin1(port.caption)));
            return;
        }
    }

    QString operation;
    switch (operation_) {
    case Operation::Solve: operation = QStringLiteral("solve_pnp"); break;
    case Operation::Ransac: operation = QStringLiteral("solve_pnp_ransac"); break;
    case Operation::Rodrigues: operation = QStringLiteral("rodrigues"); break;
    case Operation::Project: operation = QStringLiteral("project_points"); break;
    case Operation::DrawAxes: operation = QStringLiteral("draw_frame_axes"); break;
    }
    request.insert(QStringLiteral("operation"), operation);
    pendingRequest_ = QJsonDocument(request).toJson(QJsonDocument::Compact);
    status_->setText(QStringLiteral("正在处理"));
    if (!busy) {
        startProcess();
    }
}

void PoseToolsNode::startProcess()
{
    superseded_ = false;
    runningRequest_ = std::exchange(pendingRequest_, QByteArray());
    const QString script = QCoreApplication::applicationDirPath() + QStringLiteral("/calibration/pose_tools/pose_tools.py");
    process_.setProcessEnvironment(pythonProcessEnvironment());
    process_.start(pythonWorkerExecutable(),
                   {QStringLiteral("-B"), QStringLiteral("-X"), QStringLiteral("utf8"), script});
}

void PoseToolsNode::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    const QByteArray output = process_.readAllStandardOutput();
    const QByteArray error = process_.readAllStandardError().trimmed();
    if (!superseded_) {
        publishResult(output, error, exitCode, exitStatus);
    }
    if (!pendingRequest_.isEmpty() && process_.state() == QProcess::NotRunning) {
        startProcess();
    }
}

void PoseToolsNode::publishResult(const QByteArray &output, const QByteArray &error,
                                  int exitCode, QProcess::ExitStatus exitStatus)
{
    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        status_->setText(QStringLiteral("处理失败：%1").arg(QString::fromUtf8(error).left(360)));
        return;
    }

    result_ = QJsonDocument::fromJson(output).object();
    if (result_.isEmpty()) {
        status_->setText(QStringLiteral("Python 返回了无效结果"));
        return;
    }
    if (preview_) {
        const auto png = QByteArray::fromBase64(result_.value(QStringLiteral("image")).toString().toLatin1());
        if (!outputImage_.loadFromData(png, "PNG")) {
            status_->setText(QStringLiteral("无法解码坐标轴图像"));
            return;
        }
        preview_->setPixmap(QPixmap::fromImage(outputImage_).scaled(
            preview_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    const bool failed = result_.contains(QStringLiteral("retval"))
                        && !result_.value(QStringLiteral("retval")).toBool();
    status_->setText(failed ? QStringLiteral("未求得位姿") : QStringLiteral("处理完成"));
    for (QtNodes::PortIndex port = 0; port < outputs_.size(); ++port) {
        Q_EMIT dataUpdated(port);
    }
}
