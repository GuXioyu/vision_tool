#include "calibration/CameraCalibrationNode.h"
#include "filtering/BilateralFilterNode.h"
#include "features/CannyNode.h"
#include "transforms/CopyMakeBorderNode.h"
#include "transforms/RoiCropNode.h"
#include "segmentation/BitwiseAndNode.h"
#include "segmentation/bitwise_or/BitwiseOrNode.h"
#include "color/cvt_color/CvtColorNode.h"
#include "segmentation/in_range/InRangeNode.h"
#include "color/merge/MergeNode.h"
#include "color/equalize_hist/EqualizeHistNode.h"
#include "drawing/rectangle/RectangleNode.h"
#include "color/clahe/CLAHENode.h"
#include "drawing/draw_contours/DrawContoursNode.h"
#include "drawing/polylines/PolylinesNode.h"
#include "calibration/undistort/UndistortNode.h"
#include "calibration/get_optimal_new_camera_matrix/GetOptimalNewCameraMatrixNode.h"
#include "calibration/undistort_points/UndistortPointsNode.h"
#include "color/normalize/NormalizeNode.h"
#include "contours/contour_area/ContourAreaNode.h"
#include "contours/arc_length/ArcLengthNode.h"
#include "measurement/min_max_loc/MinMaxLocNode.h"
#include "contours/point_polygon_test/PointPolygonTestNode.h"
#include "contours/min_area_rect/MinAreaRectNode.h"
#include "features/good_features_to_track/GoodFeaturesToTrackNode.h"
#include "contours/box_points/BoxPointsNode.h"
#include "contours/bounding_rect/BoundingRectNode.h"
#include "color/split/SplitNode.h"
#include "segmentation/flood_fill/FloodFillNode.h"
#include "features/hough_lines_p/HoughLinesPNode.h"
#include "features/float_response/FloatResponseNode.h"
#include "recognition/dnn_tools/DnnToolsNode.h"
#include "color/histogram_tracking/HistogramTrackingNode.h"
#include "motion/motion_tools/MotionToolsNode.h"
#include "recognition/yolo_tools/YoloNode.h"
#include "calibration/pose_tools/PoseToolsNode.h"
#include "segmentation/segmentation_tools/SegmentationToolsNode.h"
#include "contours/CvContoursNode.h"
#include "morphology/ErodeNode.h"
#include "morphology/DilateNode.h"
#include "morphology/MorphologyExNode.h"
#include "transforms/ImageFlipNode.h"
#include "transforms/ImageResizeNode.h"
#include "transforms/ImageRotateNode.h"
#include "features/GeometryLocatorNode.h"
#include "filtering/GaussianBlurNode.h"
#include "color/GrayscaleNode.h"
#include "media/MediaNodes.h"
#include "measurement/MeasurementNode.h"
#include "filtering/MeanBlurNode.h"
#include "recognition/OcrNode.h"
#include "recognition/qr_decode/QrDecodeNode.h"
#include "scripting/LogicNode.h"
#include "filtering/MedianBlurNode.h"
#include "segmentation/ThresholdNode.h"
#include "ui/AiDebugServer.h"
#include "ui/CanvasQuickAdd.h"
#include "ui/DropdownMotion.h"
#include "ui/ParameterSliders.h"
#include "ui/PreviewAnalytics.h"
#include "ui/PreviewReadout.h"
#include "ui/ProGraphitePainters.h"
#include "ui/RuntimeTelemetry.h"
#include "ui/SpringMotion.h"
#include "ui/StudioChrome.h"

#include <QtNodes/ConnectionStyle>
#include <QtNodes/DataFlowGraphModel>
#include <QtNodes/DataFlowGraphicsScene>
#include <QtNodes/GraphicsViewStyle>
#include <QtNodes/GraphicsView>
#include <QtNodes/NodeDelegateModelRegistry>
#include <QtNodes/NodeStyle>
#include <QtNodes/internal/AbstractNodeGeometry.hpp>
#include <QtNodes/internal/ConnectionGraphicsObject.hpp>
#include <QtNodes/internal/ConnectionIdUtils.hpp>
#include <QtNodes/internal/GroupGraphicsObject.hpp>
#include <QtNodes/internal/NodeGraphicsObject.hpp>
#include <QtNodes/internal/NodeGroup.hpp>
#include <QtNodes/internal/locateNode.hpp>

#include <QAction>
#include <QApplication>
#include <QAbstractItemModel>
#include <QAbstractSpinBox>
#include <QBrush>
#include <QButtonGroup>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsPixmapItem>
#include <QGraphicsOpacityEffect>
#include <QGraphicsProxyWidget>
#include <QHash>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPersistentModelIndex>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QSaveFile>
#include <QSet>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUndoStack>
#include <QUrl>
#include <QVariantAnimation>
#include <QtMath>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <cmath>

#include "ui/DisplayAnimationDriver.h"
#include "workflow/WorkflowFiles.h"

class NodeCatalog
{
public:
    NodeCatalog()
    {
        category("输入", false);
        add<PictureNode>("Picture (图片)");
        add<VideoNode>("Video (视频)");
        add<CameraNode>("Camera (实时摄像头)");

        category("颜色与通道");
        add<GrayscaleNode>("to_grayscale (转灰度)");
        add<CvtColorNode>("cvtColor (颜色空间转换)");
        add<SplitNode>("split (通道拆分)");
        add<MergeNode>("merge (通道合并)");
        add<EqualizeHistNode>("equalizeHist (直方图均衡)");
        add<CLAHENode>("createCLAHE (局部直方图均衡)");
        add<NormalizeNode>("normalize (归一化)");
        add<HistogramTrackingNode>("calcHist (直方图统计)");
        add<BackProjectNode>("calcBackProject (直方图反向投影)");

        category("滤波");
        add<GaussianBlurNode>("GaussianBlur (高斯滤波)");
        add<MedianBlurNode>("medianBlur (中值滤波)");
        add<BilateralFilterNode>("bilateralFilter (双边滤波)");
        add<MeanBlurNode>("blur (均值滤波)");

        category("形态学");
        add<ErodeNode>("erode (腐蚀)");
        add<DilateNode>("dilate (膨胀)");
        add<MorphologyExNode>("morphologyEx (形态学操作)");

        category("图像变换");
        add<ImageFlipNode>("flip (镜像翻转)");
        add<ImageRotateNode>("rotate (图像旋转)");
        add<ImageResizeNode>("resize (图像缩放)");
        add<CopyMakeBorderNode>("copyMakeBorder (扩展边界)");
        add<RoiCropNode>("crop_roi (裁剪区域)");

        category("分割与掩膜");
        add<ThresholdNode>("threshold (阈值处理)", "adaptiveThreshold Otsu 自适应阈值 大津");
        add<InRangeNode>("inRange (范围掩膜)");
        add<BitwiseAndNode>("bitwise_and (逐位与)");
        add<BitwiseOrNode>("bitwise_or (逐位或)");
        add<FloodFillNode>("floodFill (泛洪填充)");
        add<ConnectedComponentsNode>("connectedComponentsWithStats (连通域统计)");
        add<GrabCutNode>("grabCut (前景分割)");
        add<WatershedNode>("watershed (分水岭分割)");

        category("轮廓");
        add<FindContoursNode>("findContours (查找轮廓)");
        add<ApproxPolyDPNode>("approxPolyDP (多边形近似)");
        add<ContourAreaNode>("contourArea (轮廓面积)");
        add<ArcLengthNode>("arcLength (轮廓周长)");
        add<PointPolygonTestNode>("pointPolygonTest (点与轮廓关系)");
        add<MinAreaRectNode>("minAreaRect (最小外接旋转矩形)");
        add<BoxPointsNode>("boxPoints (旋转矩形顶点)");
        add<BoundingRectNode>("boundingRect (正立外接矩形)");

        category("绘图");
        add<RectangleNode>("rectangle (绘制矩形)");
        add<DrawContoursNode>("drawContours (绘制轮廓)");
        add<PolylinesNode>("polylines (绘制折线)");

        category("特征与定位");
        add<CannyNode>("Canny (边缘检测)");
        add<FloatResponseNode>("response (计算浮点响应)",
                               "Sobel filter2D cornerHarris distanceTransform 梯度 卷积 哈里斯 距离变换");
        add<GoodFeaturesToTrackNode>("goodFeaturesToTrack (角点检测)");
        add<HoughLinesPNode>("HoughLinesP (线段检测)");
        add<HoughCirclesNode>("HoughCircles (圆检测)");
        add<GeometryLocatorNode>("Geometry Locator (几何定位)", "matchTemplate ORB SIFT 模板匹配");

        category("测量");
        add<MeasurementNode>("calculate_measurements (尺寸测量)");
        add<MinMaxLocNode>("minMaxLoc (极值及位置)");

        category("运动与跟踪");
        add<CamShiftNode>("CamShift (目标跟踪)");
        add<MotionToolsNode>("calcOpticalFlowFarneback (稠密光流)");
        add<PyramidLkNode>("calcOpticalFlowPyrLK (稀疏光流)");
        add<Mog2Node>("createBackgroundSubtractorMOG2 (背景分离)");

        category("识别");
        add<YoloNode>("YOLO (推理)");
        add<OcrNode>("OCR (文字识别)");
        add<QrDecodeNode>("detectAndDecode (单码识别)");
        add<QrDecodeMultiNode>("detectAndDecodeMulti (多码识别)");
        add<DnnToolsNode>("readNetFromONNX (加载模型并推理)");
        add<DnnNmsNode>("NMSBoxes (检测框抑制)");

        category("标定与位姿");
        add<CameraCalibrationNode>("calibrateCamera (相机标定)");
        add<UndistortNode>("undistort (图像去畸变)");
        add<GetOptimalNewCameraMatrixNode>("getOptimalNewCameraMatrix (计算新相机矩阵)");
        add<UndistortPointsNode>("undistortPoints (点去畸变)");
        add<PoseToolsNode>("solvePnP (位姿估计)");
        add<SolvePnPRansacNode>("solvePnPRansac (鲁棒位姿估计)");
        add<RodriguesNode>("Rodrigues (旋转转换)");
        add<ProjectPointsNode>("projectPoints (三维点投影)");
        add<DrawFrameAxesNode>("drawFrameAxes (绘制三维坐标轴)");

        category("自定义函数", false);
        add<LogicNode>("Python Function (自定义函数)");
    }

    QString title(const QString &id) const { return titles_.value(id, id); }
    QString aliases(const QString &id) const { return aliases_.value(id); }
    QPair<QColor, QColor> accent(const QString &id) const
    {
        return accents_.value(id, {QColor("#0A84FF"), QColor("#64D2FF")});
    }
    const QHash<QString, QPair<QColor, QColor>> &accentsByType() const { return accents_; }

    QList<StudioChrome::QuickNodeEntry> quickEntries() const
    {
        QList<StudioChrome::QuickNodeEntry> list;
        for (const auto &[category, ids] : groups) {
            for (const auto &id : ids) {
                const auto acc = accents_.value(id);
                list.append(StudioChrome::QuickNodeEntry{
                    id, titles_.value(id, id), category, aliases_.value(id), acc.first, 0
                });
            }
        }
        return list;
    }

    std::shared_ptr<QtNodes::NodeDelegateModelRegistry> registry =
        std::make_shared<QtNodes::NodeDelegateModelRegistry>();
    QList<QPair<QString, QStringList>> groups;

private:
    void category(const char *title, bool underCv = true)
    {
        QString path = QString::fromUtf8(title);
        if (underCv) {
            path.prepend(QStringLiteral("CV 函数/"));
        }
        groups.append({path, {}});
    }

    template<class Node>
    void add(const char *title, const char *aliases = nullptr)
    {
        const QString id = Node::Name();
        registry->registerModel<Node>(groups.last().first);
        groups.last().second.append(id);
        titles_.insert(id, QString::fromUtf8(title));
        accents_.insert(id, StudioPainters::categoryAccent(groups.last().first));
        if (aliases) aliases_.insert(id, QString::fromUtf8(aliases));
    }

    QHash<QString, QString> titles_;
    QHash<QString, QString> aliases_;
    QHash<QString, QPair<QColor, QColor>> accents_;
};

class CatalogGraphModel final : public QtNodes::DataFlowGraphModel
{
    Q_OBJECT

public:
    explicit CatalogGraphModel(const NodeCatalog &catalog, bool validationOnly = false)
        : DataFlowGraphModel(catalog.registry), catalog_(catalog), validationOnly_(validationOnly)
    {
    }

    const NodeCatalog &catalog() const { return catalog_; }

    bool isNodeBypassed(QtNodes::NodeId nodeId) const
    {
        return bypassedNodes_.contains(nodeId);
    }

    const QSet<QtNodes::NodeId> &bypassedNodeIds() const { return bypassedNodes_; }

    double nodeElapsedMs(QtNodes::NodeId nodeId) const
    {
        return elapsedMsByNode_.value(nodeId, -1.0);
    }

    void recordNodeElapsedMs(QtNodes::NodeId nodeId, double ms)
    {
        if (ms < 0.0) return;
        elapsedMsByNode_.insert(nodeId, ms);
        if (auto *model = delegateModel<QtNodes::NodeDelegateModel>(nodeId)) {
            if (!bypassedNodes_.contains(nodeId)) {
                const QString text = ms < 1.0
                    ? QStringLiteral("%1 ms").arg(ms, 0, 'f', 2)
                    : QStringLiteral("%1 ms").arg(qRound(ms));
                model->setProgressValue(text);
                Q_EMIT nodeUpdated(nodeId);
            }
        }
    }

    void setNodeBypassed(QtNodes::NodeId nodeId, bool bypassed)
    {
        if (!nodeExists(nodeId) || bypassedNodes_.contains(nodeId) == bypassed) return;
        if (bypassed) {
            bypassedNodes_.insert(nodeId);
        } else {
            bypassedNodes_.remove(nodeId);
        }
        if (auto *model = delegateModel<QtNodes::NodeDelegateModel>(nodeId)) {
            model->setProperty("vm_bypassed", bypassed);
            if (bypassed) {
                model->setProgressValue(QStringLiteral("旁路"));
            } else if (elapsedMsByNode_.contains(nodeId)) {
                const double ms = elapsedMsByNode_.value(nodeId);
                model->setProgressValue(ms < 1.0 ? QStringLiteral("%1 ms").arg(ms, 0, 'f', 2)
                                                 : QStringLiteral("%1 ms").arg(qRound(ms)));
            } else {
                model->setProgressValue({});
            }
        }
        Q_EMIT nodeUpdated(nodeId);
        Q_EMIT bypassChanged(nodeId, bypassed);

        if (validationOnly_) return;
        if (bypassed) {
            const auto outCount = nodeData(nodeId, QtNodes::NodeRole::OutPortCount).toUInt();
            for (QtNodes::PortIndex outPort = 0; outPort < outCount; ++outPort) {
                onOutPortDataUpdated(nodeId, outPort);
            }
        } else {
            const auto inCount = nodeData(nodeId, QtNodes::NodeRole::InPortCount).toUInt();
            for (QtNodes::PortIndex inPort = 0; inPort < inCount; ++inPort) {
                const auto conns = connections(nodeId, QtNodes::PortType::In, inPort);
                if (conns.empty()) {
                    // 清理旁路期间可能断开连线后残留的旧输入缓存
                    DataFlowGraphModel::setPortData(
                        nodeId, QtNodes::PortType::In, inPort,
                        QVariant::fromValue(std::shared_ptr<QtNodes::NodeData>{}),
                        QtNodes::PortRole::Data);
                } else {
                    for (const auto &conn : conns) {
                        const auto upData = portData(conn.outNodeId, QtNodes::PortType::Out,
                                                     conn.outPortIndex, QtNodes::PortRole::Data);
                        setPortData(nodeId, QtNodes::PortType::In, inPort, upData, QtNodes::PortRole::Data);
                    }
                }
            }
            if (inCount == 0) {
                const auto outCount = nodeData(nodeId, QtNodes::NodeRole::OutPortCount).toUInt();
                for (QtNodes::PortIndex outPort = 0; outPort < outCount; ++outPort) {
                    onOutPortDataUpdated(nodeId, outPort);
                }
            }
        }
    }

    QVariant nodeData(QtNodes::NodeId nodeId, QtNodes::NodeRole role) const override
    {
        if (role == QtNodes::NodeRole::Caption && nodeExists(nodeId)) {
            const QString id = DataFlowGraphModel::nodeData(nodeId, QtNodes::NodeRole::Type).toString();
            return catalog_.title(id);
        }
        return DataFlowGraphModel::nodeData(nodeId, role);
    }

    QVariant portData(QtNodes::NodeId nodeId, QtNodes::PortType portType,
                      QtNodes::PortIndex portIndex, QtNodes::PortRole role) const override
    {
        if (role == QtNodes::PortRole::Data && portType == QtNodes::PortType::Out
            && bypassedNodes_.contains(nodeId)) {
            QSet<QtNodes::NodeId> guard;
            return bypassedOutPortData(nodeId, portIndex, guard);
        }
        return DataFlowGraphModel::portData(nodeId, portType, portIndex, role);
    }

    bool setPortData(QtNodes::NodeId nodeId, QtNodes::PortType portType,
                     QtNodes::PortIndex port, const QVariant &data, QtNodes::PortRole role) override
    {
        if (validationOnly_) return true;
        if (portType == QtNodes::PortType::In && role == QtNodes::PortRole::Data
            && bypassedNodes_.contains(nodeId)) {
            const auto outCount = nodeData(nodeId, QtNodes::NodeRole::OutPortCount).toUInt();
            for (QtNodes::PortIndex outPort = 0; outPort < outCount; ++outPort) {
                onOutPortDataUpdated(nodeId, outPort);
            }
            return true;
        }
        QElapsedTimer timer;
        if (portType == QtNodes::PortType::In && role == QtNodes::PortRole::Data) {
            timer.start();
        }
        const bool ok = DataFlowGraphModel::setPortData(nodeId, portType, port, data, role);
        if (timer.isValid() && nodeExists(nodeId)) {
            auto *model = delegateModel<QtNodes::NodeDelegateModel>(nodeId);
            const QVariant nodeTiming = model ? model->property("vm_lastElapsedMs") : QVariant();
            const double measuredMs = nodeTiming.isValid()
                ? nodeTiming.toDouble()
                : static_cast<double>(timer.nsecsElapsed()) / 1'000'000.0;
            if (measuredMs > 0.05) {
                recordNodeElapsedMs(nodeId, measuredMs);
            }
        }
        return ok;
    }

    bool setNodeData(QtNodes::NodeId nodeId, QtNodes::NodeRole role, QVariant value) override
    {
        const bool resized = role == QtNodes::NodeRole::Size
                             && nodeData(nodeId, role).toSize() != value.toSize();
        const bool success = DataFlowGraphModel::setNodeData(nodeId, role, value);
        if (success && resized) Q_EMIT nodeSizeChanged(nodeId, value.toSize());
        return success;
    }

    bool deleteNode(QtNodes::NodeId const nodeId) override
    {
        bypassedNodes_.remove(nodeId);
        elapsedMsByNode_.remove(nodeId);
        return DataFlowGraphModel::deleteNode(nodeId);
    }

Q_SIGNALS:
    void nodeSizeChanged(QtNodes::NodeId nodeId, const QSize &size);
    void bypassChanged(QtNodes::NodeId nodeId, bool bypassed);

private:
    static bool portTypesCompatible(const QString &a, const QString &b)
    {
        return !a.isEmpty() && !b.isEmpty()
            && (a == b || a == QStringLiteral("any") || b == QStringLiteral("any"));
    }

    QVariant bypassedOutPortData(QtNodes::NodeId nodeId, QtNodes::PortIndex outPort,
                                 QSet<QtNodes::NodeId> &guard) const
    {
        if (guard.contains(nodeId)) return {};
        guard.insert(nodeId);
        auto *model = const_cast<CatalogGraphModel *>(this)->delegateModel<QtNodes::NodeDelegateModel>(nodeId);
        if (!model) return {};
        const QString outType = model->dataType(QtNodes::PortType::Out, outPort).id;
        const auto inCount = nodeData(nodeId, QtNodes::NodeRole::InPortCount).toUInt();
        // 优先匹配同索引输入口，其次匹配任意同类型输入口
        QList<QtNodes::PortIndex> candidates;
        if (outPort < inCount) candidates.append(outPort);
        for (QtNodes::PortIndex p = 0; p < inCount; ++p) {
            if (p != outPort) candidates.append(p);
        }
        for (QtNodes::PortIndex inPort : candidates) {
            const QString inType = model->dataType(QtNodes::PortType::In, inPort).id;
            if (!portTypesCompatible(inType, outType)) continue;
            const auto conns = connections(nodeId, QtNodes::PortType::In, inPort);
            for (const auto &conn : conns) {
                if (bypassedNodes_.contains(conn.outNodeId)) {
                    return bypassedOutPortData(conn.outNodeId, conn.outPortIndex, guard);
                }
                return DataFlowGraphModel::portData(conn.outNodeId, QtNodes::PortType::Out,
                                                    conn.outPortIndex, QtNodes::PortRole::Data);
            }
        }
        return {};
    }

    const NodeCatalog &catalog_;
    bool validationOnly_;
    QSet<QtNodes::NodeId> bypassedNodes_;
    QHash<QtNodes::NodeId, double> elapsedMsByNode_;
};

static bool restoreWorkflowGraph(CatalogGraphModel &graph, const QJsonObject &contents,
                                 const NodeCatalog &catalog, bool *hasYoloModel)
{
    const auto nodes = contents["nodes"].toArray();
    const auto connections = contents["connections"].toArray();
    if (!contents["nodes"].isArray() || !contents["connections"].isArray()) {
        return false;
    }

    for (const auto &entry : nodes) {
        const auto node = entry.toObject();
        const auto internal = node["internal-data"].toObject();
        const auto name = internal["model-name"].toString();
        const auto id = WorkflowFiles::readId(node["id"]);
        if (id > 0x7fffffff || graph.nodeExists(id)
            || !WorkflowFiles::validPoint(node["position"].toObject())
            || !node["controls"].isObject() || !node["media"].isObject()
            || !catalog.registry->registeredModelCreators().count(name)) {
            return false;
        }
        graph.loadNode(node);
        auto *model = graph.delegateModel<QtNodes::NodeDelegateModel>(id);
        WorkflowFiles::restoreControls(model, node["controls"].toObject());
        if (node["bypassed"].toBool(false)) {
            graph.setNodeBypassed(id, true);
        }
        if (hasYoloModel && dynamic_cast<YoloNode *>(model)) {
            for (const auto &path : node["controls"].toObject()["text"].toArray()) {
                *hasYoloModel |= !path.toString().trimmed().isEmpty();
            }
        }
    }

    for (const auto &entry : connections) {
        const auto edge = entry.toObject();
        const QtNodes::ConnectionId connection{
            WorkflowFiles::readId(edge["outNodeId"]), WorkflowFiles::readId(edge["outPortIndex"]),
            WorkflowFiles::readId(edge["inNodeId"]), WorkflowFiles::readId(edge["inPortIndex"])};
        if (!graph.nodeExists(connection.outNodeId) || !graph.nodeExists(connection.inNodeId)
            || connection.outPortIndex >= graph.nodeData(connection.outNodeId, QtNodes::NodeRole::OutPortCount).toUInt()
            || connection.inPortIndex >= graph.nodeData(connection.inNodeId, QtNodes::NodeRole::InPortCount).toUInt()
            || graph.connectionExists(connection) || !graph.connectionPossible(connection)) {
            return false;
        }
        graph.addConnection(connection);
    }
    return true;
}

static bool validateWorkflowGroups(const QJsonArray &groups, const CatalogGraphModel &graph)
{
    QSet<QtNodes::NodeId> grouped;
    for (const auto &entry : groups) {
        const auto group = entry.toObject();
        const auto members = group["nodes"].toArray();
        if (members.isEmpty() || !group["name"].isString() || !group["locked"].isBool()) {
            return false;
        }
        for (const auto &member : members) {
            const auto id = WorkflowFiles::readId(member);
            if (!graph.nodeExists(id) || grouped.contains(id)) return false;
            grouped.insert(id);
        }
    }
    return true;
}

static void restoreWorkflowGroups(QtNodes::BasicGraphicsScene &scene, const QJsonArray &groups)
{
    for (const auto &entry : groups) {
        const auto group = entry.toObject();
        std::vector<QtNodes::NodeGraphicsObject *> members;
        for (const auto &member : group["nodes"].toArray()) {
            members.push_back(scene.nodeGraphicsObject(WorkflowFiles::readId(member)));
        }
        if (auto restored = scene.createGroup(members, group["name"].toString()).lock()) {
            restored->groupGraphicsObject().lock(group["locked"].toBool());
        }
    }
}

class OverlayHost final : public QWidget
{
public:
    explicit OverlayHost(QWidget *parent = nullptr) : QWidget(parent) {}

    std::function<void()> onLayout;

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (onLayout) onLayout();
    }
};

#include "workflow/WorkflowTemplates.h"
#include "workflow/WorkflowBatch.h"

class CatalogScene final : public QtNodes::DataFlowGraphicsScene
{
public:
    CatalogScene(QtNodes::DataFlowGraphModel &graph, const NodeCatalog &catalog, QObject *parent)
        : DataFlowGraphicsScene(graph, parent), catalog_(catalog)
    {}

protected:
    QString nodeMenuCaption(const QString &id) const override { return catalog_.title(id); }
    QStringList nodeMenuCategoryPath(const QString &category) const override
    {
        return category.split(QLatin1Char('/'));
    }

private:
    const NodeCatalog &catalog_;
};

class NodeLibraryDelegate final : public QStyledItemDelegate
{
public:
    explicit NodeLibraryDelegate(QTreeWidget *tree)
        : QStyledItemDelegate(tree)
    {
        animation_.setStartValue(0.0);
        animation_.setEndValue(1.0);
        animation_.setDuration(200);
        animation_.setEasingCurve(StudioMotion::appleSpringCurve());
        connect(&animation_, &QVariantAnimation::valueChanged, tree->viewport(),
                [tree] { tree->viewport()->update(); });
        connect(tree, &QTreeWidget::itemSelectionChanged, this, [this, tree] {
            animation_.stop();
            if (tree->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, tree) > 0) {
                animation_.start();
            }
        });
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        QStyleOptionViewItem item(option);
        initStyleOption(&item, index);
        const bool leaf = !index.data(Qt::UserRole).toString().isEmpty();
        const bool selected = item.state.testFlag(QStyle::State_Selected);
        const bool hovered = item.state.testFlag(QStyle::State_MouseOver);
        const QRectF row = QRectF(item.rect).adjusted(2.0, 1.5, -4.0, -1.5);
        const QRect label = row.toRect().adjusted(leaf ? 22 : 8, 0, -8, 0);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(Qt::NoPen);

        if (selected) {
            painter->setBrush(QColor(0, 122, 255, 28));
            painter->drawRoundedRect(row, 8.0, 8.0);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(QColor(0, 122, 255, 76), 1.0));
            painter->drawRoundedRect(row.adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);
        } else if (hovered) {
            painter->setBrush(QColor(15, 23, 42, 12));
            painter->drawRoundedRect(row, 8.0, 8.0);
        }

        if (leaf) {
            QColor dot = index.data(Qt::UserRole + 2).value<QColor>();
            if (!dot.isValid()) dot = QColor("#007AFF");
            qreal radius = selected ? 3.8 : (hovered ? 3.2 : 2.6);
            if (selected && animation_.state() == QAbstractAnimation::Running) {
                const qreal p = animation_.currentValue().toReal();
                radius = 2.6 + 1.2 * p;
            }
            if (!selected && !hovered) dot.setAlpha(175);
            painter->setPen(Qt::NoPen);
            painter->setBrush(dot);
            painter->drawEllipse(QPointF(row.left() + 11.0, row.center().y()), radius, radius);
        }

        if (item.state.testFlag(QStyle::State_HasFocus)
            && item.state.testFlag(QStyle::State_KeyboardFocusChange)) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QColor("#007AFF"));
            painter->drawRoundedRect(row.adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);
        }

        QFont textFont = item.font;
        if (selected) textFont.setWeight(QFont::DemiBold);
        painter->setFont(textFont);
        if (selected) {
            painter->setPen(QColor("#0066D6"));
        } else if (!leaf) {
            painter->setPen(QColor("#6E7482"));
        } else {
            painter->setPen(hovered ? QColor("#0F172A") : QColor("#1D1D1F"));
        }
        painter->drawText(label, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                          QFontMetrics(textFont).elidedText(item.text, item.textElideMode, label.width()));
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(qMax(32, size.height() + 9));
        return size;
    }

private:
    QVariantAnimation animation_;
};

class NodeLibrary final : public QTreeWidget
{
public:
    explicit NodeLibrary(const NodeCatalog &catalog, QWidget *parent = nullptr)
        : QTreeWidget(parent)
    {
        setHeaderHidden(true);
        setItemDelegate(new NodeLibraryDelegate(this));
        setAnimated(true);
        setExpandsOnDoubleClick(false);
        setDragEnabled(true);
        setDragDropMode(QAbstractItemView::DragOnly);
        setIndentation(14);
        setMouseTracking(true);
        setTextElideMode(Qt::ElideRight);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

        QTreeWidgetItem *cvGroup = nullptr;
        for (const auto &[category, ids] : catalog.groups) {
            const QStringList path = category.split(QLatin1Char('/'));
            QTreeWidgetItem *group;
            if (path.size() == 2) {
                if (!cvGroup) {
                    cvGroup = new QTreeWidgetItem(this, {path.first()});
                    cvGroup->setFlags(cvGroup->flags() & ~Qt::ItemIsDragEnabled);
                    cvGroup->setExpanded(true);
                    styleSection(cvGroup);
                }
                group = new QTreeWidgetItem(cvGroup, {path.last()});
            } else {
                group = new QTreeWidgetItem(this, {path.first()});
            }
            group->setFlags(group->flags() & ~Qt::ItemIsDragEnabled);
            styleSection(group);
            for (const auto &id : ids) {
                const QString title = catalog.title(id);
                auto *item = new QTreeWidgetItem(group, {title});
                item->setData(0, Qt::UserRole, id);
                item->setData(0, Qt::UserRole + 1, catalog.aliases(id));
                item->setData(0, Qt::UserRole + 2, catalog.accent(id).first);
                item->setToolTip(0, title);
            }
        }
    }

    void filter(const QString &text)
    {
        QString query = text.trimmed();
        if (query.startsWith(QStringLiteral("cv2."), Qt::CaseInsensitive)) query.remove(0, 4);
        if (!query.isEmpty() && expandedBeforeSearch_.isEmpty()) {
            for (QTreeWidgetItemIterator it(this); *it; ++it) {
                if ((*it)->childCount()) expandedBeforeSearch_.insert(*it, (*it)->isExpanded());
            }
        }
        for (int i = 0; i < topLevelItemCount(); ++i) filterItem(topLevelItem(i), query);
        if (query.isEmpty()) {
            for (auto it = expandedBeforeSearch_.cbegin(); it != expandedBeforeSearch_.cend(); ++it) {
                it.key()->setExpanded(it.value());
            }
            expandedBeforeSearch_.clear();
        }
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        pressedGroup_ = QPersistentModelIndex();
        const auto position = event->position().toPoint();
        const auto index = indexAt(position);
        if (event->button() == Qt::LeftButton && index.isValid()
            && !index.data(Qt::UserRole).isValid() && visualRect(index).contains(position)
            && model()->hasChildren(index) && state() != QAbstractItemView::AnimatingState) {
            pressedGroup_ = index;
        }
        QTreeWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        const auto group = pressedGroup_;
        pressedGroup_ = QPersistentModelIndex();
        const auto position = event->position().toPoint();
        QTreeWidget::mouseReleaseEvent(event);
        if (event->button() == Qt::LeftButton && group.isValid() && group == indexAt(position)
            && visualRect(group).contains(position)) {
            setExpanded(group, !isExpanded(group));
        }
    }

    QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
    {
        auto *data = new QMimeData();
        if (!items.isEmpty()) {
            data->setText(items.first()->data(0, Qt::UserRole).toString());
        }
        return data;
    }

private:
    QPersistentModelIndex pressedGroup_;
    QHash<QTreeWidgetItem *, bool> expandedBeforeSearch_;

    static bool filterItem(QTreeWidgetItem *item, const QString &query)
    {
        const bool matches = query.isEmpty() || item->text(0).contains(query, Qt::CaseInsensitive)
            || item->data(0, Qt::UserRole).toString().contains(query, Qt::CaseInsensitive)
            || item->data(0, Qt::UserRole + 1).toString().contains(query, Qt::CaseInsensitive);
        bool visible = matches;
        for (int i = 0; i < item->childCount(); ++i) {
            if (filterItem(item->child(i), matches ? QString() : query)) visible = true;
        }
        item->setHidden(!visible);
        if (visible && !query.isEmpty() && item->childCount()) item->setExpanded(true);
        return visible;
    }

    void styleSection(QTreeWidgetItem *item)
    {
        QFont sectionFont = font();
        sectionFont.setWeight(QFont::DemiBold);
        item->setFont(0, sectionFont);
        item->setForeground(0, QBrush(QColor("#6E7482")));
        item->setSizeHint(0, QSize(0, 34));
    }
};

class ImagePreview final : public QGraphicsView
{
public:
    explicit ImagePreview(QWidget *parent, bool useGpu = true)
        : QGraphicsView(parent)
        , zoomSpring_(this, 340.0, 34.0, 0.0008)
        , compactMode_(!useGpu)
    {
        if (useGpu) {
            StudioMotion::installGpuViewport(this);
        }
        auto *imageScene = new QGraphicsScene(this);
        imageItem_ = imageScene->addPixmap({});
        imageItem_->setShapeMode(QGraphicsPixmapItem::BoundingRectShape);
        imageItem_->setTransformationMode(Qt::SmoothTransformation);
        setScene(imageScene);
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setTransformationAnchor(QGraphicsView::NoAnchor);
        setResizeAnchor(QGraphicsView::AnchorViewCenter);
        setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
        setFocusPolicy(useGpu ? Qt::StrongFocus : Qt::NoFocus);

        zoomSpring_.snapTo(1.0);
        zoomSpring_.onChanged = [this](qreal value) {
            zoom_ = value;
            applyZoom();
            if (hasZoomAnchor_) {
                const QPointF offset = viewportTransform().map(zoomScenePoint_) - zoomPosition_;
                horizontalScrollBar()->setValue(horizontalScrollBar()->value() + qRound(offset.x()));
                verticalScrollBar()->setValue(verticalScrollBar()->value() + qRound(offset.y()));
            }
            updatePixelReadout();
            notifyZoom();
        };
        zoomSpring_.onSettled = [this] {
            if (!panning_) imageItem_->setTransformationMode(Qt::SmoothTransformation);
            hasZoomAnchor_ = false;
        };
    }

    void setImage(const QImage &image, bool highlightMask = false)
    {
        const bool sameImg = (image_.cacheKey() == image.cacheKey() && highlightMask_ == highlightMask);
        if (sameImg) return;
        image_ = image;
        highlightMask_ = highlightMask;
        const bool sizeChanged = imageItem_->pixmap().size() != image.size();
        if (sizeChanged) {
            roiRect_ = QRect();
            hasRuler_ = false;
        }
        rebuildDisplayPixmap();
        if (sizeChanged) {
            endInteraction();
            setSceneRect(imageItem_->boundingRect());
            zoom_ = 1.0;
            zoomSpring_.snapTo(1.0);
            applyZoom();
            centerOn(imageItem_);
            notifyZoom();
        }
        updateDragCursor();
        updatePixelReadout();
        viewport()->update();
    }

    void setCompareInputImage(const QImage &input)
    {
        if (compareInput_.cacheKey() == input.cacheKey()) return;
        compareInput_ = input;
        rebuildDisplayPixmap();
        viewport()->update();
    }

    void setChannelMode(PreviewAnalytics::ChannelMode mode)
    {
        if (channelMode_ == mode) return;
        channelMode_ = mode;
        rebuildDisplayPixmap();
        viewport()->update();
    }

    PreviewAnalytics::ChannelMode channelMode() const { return channelMode_; }

    void setToolMode(PreviewAnalytics::ToolMode mode)
    {
        if (toolMode_ == mode) return;
        toolMode_ = mode;
        draggingRoi_ = false;
        draggingRuler_ = false;
        draggingSplit_ = false;
        updateDragCursor();
        viewport()->update();
    }

    PreviewAnalytics::ToolMode toolMode() const { return toolMode_; }

    void setSpaceHoldCompare(bool hold)
    {
        if (spaceHoldCompare_ == hold) return;
        spaceHoldCompare_ = hold;
        rebuildDisplayPixmap();
        viewport()->update();
    }

    bool isSpaceHoldCompare() const { return spaceHoldCompare_; }
    QRect selectedRoi() const { return roiRect_; }

    void clearAnalyticsOverlay()
    {
        roiRect_ = QRect();
        hasRuler_ = false;
        draggingRoi_ = false;
        draggingRuler_ = false;
        draggingSplit_ = false;
        if (onRoiSelected) onRoiSelected(QRect());
        if (onMeasurementChanged) onMeasurementChanged({});
        viewport()->update();
    }

    void setPixelReadout(QLabel *label)
    {
        pixelReadout_ = label;
        viewport()->setMouseTracking(true);
        viewport()->setToolTip(QStringLiteral("浏览模式下单击复制像素坐标和值；按住 Space 键切换原图对比"));
    }

    void stopAnimations()
    {
        zoomSpring_.stop();
    }

    void resetZoom()
    {
        if (imageItem_->pixmap().isNull()) return;
        zoomPosition_ = QRectF(viewport()->rect()).center();
        zoomScenePoint_ = imageItem_->boundingRect().center();
        hasZoomAnchor_ = true;
        centerOn(zoomScenePoint_);
        zoomSpring_.animateTo(1.0);
    }

    void setZoomOneToOne()
    {
        const QSize imageSize = imageItem_->pixmap().size();
        if (imageSize.isEmpty()) return;
        const qreal fitScale = computeFitScale(imageSize);
        if (fitScale <= 0.0) return;
        zoomPosition_ = QRectF(viewport()->rect()).center();
        zoomScenePoint_ = imageItem_->boundingRect().center();
        hasZoomAnchor_ = true;
        centerOn(zoomScenePoint_);
        const qreal target = qBound(0.5, 1.0 / fitScale, 12.0);
        zoomSpring_.animateTo(target);
    }

    void stepZoom(qreal factor)
    {
        if (imageItem_->pixmap().isNull()) return;
        const qreal base = zoomSpring_.state() == QAbstractAnimation::Running
                               ? zoomSpring_.target() : zoom_;
        const qreal target = qBound(0.5, base * factor, 12.0);
        zoomPosition_ = QRectF(viewport()->rect()).center();
        zoomScenePoint_ = mapToScene(zoomPosition_.toPoint());
        hasZoomAnchor_ = true;
        imageItem_->setTransformationMode(Qt::FastTransformation);
        zoomSpring_.animateTo(target);
    }

    const QImage &image() const { return image_; }
    qreal currentDisplayScale() const
    {
        const QSize imageSize = imageItem_->pixmap().size();
        if (imageSize.isEmpty()) return 1.0;
        return computeFitScale(imageSize) * zoom_;
    }

    std::function<void(qreal)> onZoomChanged;
    std::function<void(const QString &)> onPixelCopied;
    std::function<void(const QRect &)> onRoiSelected;
    std::function<void(const QString &)> onMeasurementChanged;

protected:
    void drawBackground(QPainter *painter, const QRectF &rect) override
    {
        // Apple Daylight 柔和浅灰预览画布
        painter->fillRect(rect, QColor("#EEF1F6"));

        const QRectF imgRect = imageItem_->boundingRect();
        if (imgRect.isEmpty()) return;

        // 仅在图像画幅区域下方绘制细腻浅灰棋盘格与轻柔细边框
        const QRectF visibleImg = rect.intersected(imgRect);
        if (!visibleImg.isEmpty()) {
            if (lightChecker_.style() == Qt::NoBrush) {
                QImage tile(24, 24, QImage::Format_ARGB32_Premultiplied);
                tile.fill(QColor("#E2E6EE"));
                QPainter tilePainter(&tile);
                tilePainter.fillRect(0, 0, 12, 12, QColor("#F3F5F9"));
                tilePainter.fillRect(12, 12, 12, 12, QColor("#F3F5F9"));
                tilePainter.end();
                lightChecker_ = QBrush(tile);
            }
            QBrush bg = lightChecker_;
            bg.setTransform(painter->worldTransform().inverted());
            painter->fillRect(visibleImg, bg);
        }

        painter->save();
        QPen framePen(QColor(15, 23, 42, 34), 1.0);
        framePen.setCosmetic(true);
        painter->setPen(framePen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(imgRect);
        painter->restore();
    }

    void drawForeground(QPainter *painter, const QRectF &) override
    {
        if (compactMode_ || image_.isNull()) return;
        const QRectF imgRect = imageItem_->boundingRect();
        if (imgRect.isEmpty()) return;

        // 1. A/B 分割线对比（非空格强制原图模式下有效）
        if (toolMode_ == PreviewAnalytics::ToolMode::SplitCompare && !spaceHoldCompare_
            && !compareInputFiltered_.isNull()) {
            const qreal splitImgX = imgRect.left() + imgRect.width() * splitRatio_;
            const QRectF leftClip(imgRect.left(), imgRect.top(),
                                  qMax<qreal>(0.0, splitImgX - imgRect.left()), imgRect.height());
            if (!leftClip.isEmpty()) {
                painter->save();
                painter->setClipRect(leftClip);
                if (compareInputFiltered_.size() == image_.size()) {
                    painter->drawImage(imgRect, compareInputFiltered_);
                } else {
                    QSizeF scaled = compareInputFiltered_.size();
                    scaled.scale(imgRect.size(), Qt::KeepAspectRatio);
                    QRectF dst(QPointF(imgRect.center().x() - scaled.width() * 0.5,
                                       imgRect.center().y() - scaled.height() * 0.5),
                               scaled);
                    painter->drawImage(dst, compareInputFiltered_);
                }
                painter->restore();
            }

            // 视口坐标系绘制 crisp 1.5px 分割线与手柄
            painter->save();
            painter->resetTransform();
            const QPointF topPt = mapFromScene(QPointF(splitImgX, imgRect.top()));
            const QPointF botPt = mapFromScene(QPointF(splitImgX, imgRect.bottom()));
            painter->setPen(QPen(QColor(255, 255, 255, 230), 2.5));
            painter->drawLine(topPt, botPt);
            painter->setPen(QPen(QColor("#007AFF"), 1.2));
            painter->drawLine(topPt, botPt);

            const qreal midY = qBound<qreal>(88.0, (topPt.y() + botPt.y()) * 0.5, viewport()->height() - 88.0);
            const QPointF handleCenter(topPt.x(), midY);
            painter->setPen(QPen(QColor("#007AFF"), 1.8));
            painter->setBrush(QColor("#FFFFFF"));
            painter->drawEllipse(handleCenter, 13.0, 13.0);
            painter->setPen(QPen(QColor("#007AFF"), 1.6, Qt::SolidLine, Qt::RoundCap));
            painter->drawLine(QPointF(handleCenter.x() - 4.5, handleCenter.y()),
                              QPointF(handleCenter.x() - 1.5, handleCenter.y() - 3.5));
            painter->drawLine(QPointF(handleCenter.x() - 4.5, handleCenter.y()),
                              QPointF(handleCenter.x() - 1.5, handleCenter.y() + 3.5));
            painter->drawLine(QPointF(handleCenter.x() + 4.5, handleCenter.y()),
                              QPointF(handleCenter.x() + 1.5, handleCenter.y() - 3.5));
            painter->drawLine(QPointF(handleCenter.x() + 4.5, handleCenter.y()),
                              QPointF(handleCenter.x() + 1.5, handleCenter.y() + 3.5));

            auto drawSideBadge = [&](const QPointF &anchor, const QString &label) {
                QFont f = font();
                f.setPointSize(8);
                f.setWeight(QFont::DemiBold);
                painter->setFont(f);
                const QRect tr = QFontMetrics(f).boundingRect(label).adjusted(-7, -3, 7, 3);
                QRectF pill(anchor.x(), anchor.y(), tr.width(), tr.height());
                painter->setPen(QPen(QColor(15, 23, 42, 36), 1.0));
                painter->setBrush(QColor(255, 255, 255, 224));
                painter->drawRoundedRect(pill, 6.0, 6.0);
                painter->setPen(QColor("#1D1D1F"));
                painter->drawText(pill, Qt::AlignCenter, label);
            };
            drawSideBadge(QPointF(topPt.x() - 52, midY - 36), QStringLiteral("输入"));
            drawSideBadge(QPointF(topPt.x() + 14, midY - 36), QStringLiteral("输出"));
            painter->restore();
        }

        // 2. ROI 框选蒙版与标尺
        if (!roiRect_.isNull() && roiRect_.width() > 0 && roiRect_.height() > 0) {
            painter->save();
            QPainterPath veil;
            veil.addRect(imgRect);
            QPainterPath hole;
            hole.addRect(QRectF(roiRect_));
            veil = veil.subtracted(hole);
            painter->fillPath(veil, QColor(15, 23, 42, 72));

            QPen roiPen(QColor("#007AFF"), 2.0);
            roiPen.setCosmetic(true);
            painter->setPen(roiPen);
            painter->setBrush(QColor(0, 122, 255, 18));
            painter->drawRect(QRectF(roiRect_));
            painter->restore();

            painter->save();
            painter->resetTransform();
            const QPointF tl = mapFromScene(QPointF(roiRect_.topLeft()));
            const QString tag = QStringLiteral("ROI (%1, %2)  %3 × %4")
                                    .arg(roiRect_.x()).arg(roiRect_.y())
                                    .arg(roiRect_.width()).arg(roiRect_.height());
            QFont f = font();
            f.setPointSize(8);
            f.setWeight(QFont::DemiBold);
            painter->setFont(f);
            const QRect tr = QFontMetrics(f).boundingRect(tag).adjusted(-8, -3, 8, 3);
            const QRectF pill(tl.x(), qMax<qreal>(8.0, tl.y() - tr.height() - 6), tr.width(), tr.height());
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor("#007AFF"));
            painter->drawRoundedRect(pill, 6.0, 6.0);
            painter->setPen(Qt::white);
            painter->drawText(pill, Qt::AlignCenter, tag);
            painter->restore();
        }

        // 3. 两点测距标尺
        if (hasRuler_) {
            painter->save();
            QPen shadowPen(QColor(255, 255, 255, 220), 3.2, Qt::SolidLine, Qt::RoundCap);
            shadowPen.setCosmetic(true);
            painter->setPen(shadowPen);
            painter->drawLine(rulerStart_, rulerEnd_);

            QPen rulerPen(QColor("#FF9500"), 2.0, Qt::SolidLine, Qt::RoundCap);
            rulerPen.setCosmetic(true);
            painter->setPen(rulerPen);
            painter->drawLine(rulerStart_, rulerEnd_);
            painter->restore();

            painter->save();
            painter->resetTransform();
            const QPointF p1 = mapFromScene(rulerStart_);
            const QPointF p2 = mapFromScene(rulerEnd_);
            painter->setPen(QPen(QColor("#FF9500"), 1.6));
            painter->setBrush(Qt::white);
            painter->drawEllipse(p1, 4.5, 4.5);
            painter->drawEllipse(p2, 4.5, 4.5);

            const qreal dx = rulerEnd_.x() - rulerStart_.x();
            const qreal dy = rulerEnd_.y() - rulerStart_.y();
            const qreal dist = qSqrt(dx * dx + dy * dy);
            const qreal deg = qRadiansToDegrees(qAtan2(dy, dx));
            const QString tag = QStringLiteral("%1 px  (Δ%2, Δ%3)  %4°")
                                    .arg(dist, 0, 'f', 1)
                                    .arg(qRound(dx))
                                    .arg(qRound(dy))
                                    .arg(deg, 0, 'f', 1);
            QFont f = font();
            f.setPointSize(8);
            f.setWeight(QFont::DemiBold);
            painter->setFont(f);
            const QRect tr = QFontMetrics(f).boundingRect(tag).adjusted(-8, -3, 8, 3);
            const QPointF mid = (p1 + p2) * 0.5;
            const QRectF pill(mid.x() - tr.width() * 0.5, mid.y() - tr.height() - 8, tr.width(), tr.height());
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(29, 29, 31, 220));
            painter->drawRoundedRect(pill, 6.0, 6.0);
            painter->setPen(Qt::white);
            painter->drawText(pill, Qt::AlignCenter, tag);
            painter->restore();
        }

        // 4. 按住空格瞬时对比原图徽章
        if (spaceHoldCompare_ && !compareInput_.isNull()) {
            painter->save();
            painter->resetTransform();
            const QString tag = QStringLiteral("对比：输入原图（松开空格恢复）");
            QFont f = font();
            f.setPointSize(9);
            f.setWeight(QFont::DemiBold);
            painter->setFont(f);
            const QRect tr = QFontMetrics(f).boundingRect(tag).adjusted(-12, -5, 12, 5);
            const QRectF pill((viewport()->width() - tr.width()) * 0.5, 72.0, tr.width(), tr.height());
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(255, 149, 0, 232));
            painter->drawRoundedRect(pill, 12.0, 12.0);
            painter->setPen(Qt::white);
            painter->drawText(pill, Qt::AlignCenter, tag);
            painter->restore();
        }
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QGraphicsView::resizeEvent(event);
        applyZoom();
        updatePixelReadout();
        notifyZoom();
    }

    void wheelEvent(QWheelEvent *event) override
    {
        event->accept();
        if (imageItem_->pixmap().isNull() || event->angleDelta().y() == 0) return;
        const auto current = zoomSpring_.state() == QAbstractAnimation::Running
                                 ? zoomSpring_.target() : zoom_;
        const auto target = qBound(0.5, current * qPow(1.22, event->angleDelta().y() / 120.0), 12.0);
        if (qFuzzyCompare(current, target)) return;

        zoomPosition_ = event->position();
        zoomScenePoint_ = mapToScene(zoomPosition_.toPoint());
        hasZoomAnchor_ = true;
        imageItem_->setTransformationMode(Qt::FastTransformation);
        zoomSpring_.animateTo(target);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (!compactMode_ && event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
            setSpaceHoldCompare(true);
            event->accept();
            return;
        }
        QGraphicsView::keyPressEvent(event);
    }

    void keyReleaseEvent(QKeyEvent *event) override
    {
        if (!compactMode_ && event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
            setSpaceHoldCompare(false);
            event->accept();
            return;
        }
        QGraphicsView::keyReleaseEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (!compactMode_ && event->button() == Qt::LeftButton && !image_.isNull()
            && !event->modifiers().testFlag(Qt::AltModifier)) {
            const QPointF imgPt = clampToImage(imageItem_->mapFromScene(mapToScene(event->position().toPoint())));
            if (toolMode_ == PreviewAnalytics::ToolMode::SplitCompare && !compareInput_.isNull()) {
                draggingSplit_ = true;
                updateSplitFromViewX(event->position().x());
                event->accept();
                return;
            }
            if (toolMode_ == PreviewAnalytics::ToolMode::RoiSelect) {
                draggingRoi_ = true;
                roiAnchor_ = QPoint(qBound(0, qFloor(imgPt.x()), qMax(0, image_.width() - 1)),
                                    qBound(0, qFloor(imgPt.y()), qMax(0, image_.height() - 1)));
                roiRect_ = QRect(roiAnchor_, QSize(1, 1)).intersected(image_.rect());
                if (onRoiSelected) onRoiSelected(roiRect_);
                viewport()->update();
                event->accept();
                return;
            }
            if (toolMode_ == PreviewAnalytics::ToolMode::RulerMeasure) {
                draggingRuler_ = true;
                hasRuler_ = true;
                rulerStart_ = imgPt;
                rulerEnd_ = imgPt;
                notifyRulerText();
                viewport()->update();
                event->accept();
                return;
            }
        }
        if (event->button() == Qt::LeftButton) {
            endInteraction();
            clickPosition_ = event->position().toPoint();
        }
        QGraphicsView::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        hoverPosition_ = event->position().toPoint();
        if (draggingSplit_) {
            updateSplitFromViewX(event->position().x());
            updatePixelReadout();
            event->accept();
            return;
        }
        if (draggingRoi_) {
            const QPointF imgPt = clampToImage(imageItem_->mapFromScene(mapToScene(hoverPosition_)));
            const QPoint cur(qBound(0, qFloor(imgPt.x()), qMax(0, image_.width() - 1)),
                             qBound(0, qFloor(imgPt.y()), qMax(0, image_.height() - 1)));
            roiRect_ = QRect(QPoint(qMin(roiAnchor_.x(), cur.x()), qMin(roiAnchor_.y(), cur.y())),
                             QPoint(qMax(roiAnchor_.x(), cur.x()), qMax(roiAnchor_.y(), cur.y())))
                           .intersected(image_.rect());
            if (onRoiSelected) onRoiSelected(roiRect_);
            viewport()->update();
            updatePixelReadout();
            event->accept();
            return;
        }
        if (draggingRuler_) {
            rulerEnd_ = clampToImage(imageItem_->mapFromScene(mapToScene(hoverPosition_)));
            notifyRulerText();
            viewport()->update();
            updatePixelReadout();
            event->accept();
            return;
        }
        const bool leftPressed = event->buttons().testFlag(Qt::LeftButton);
        if (leftPressed && (hoverPosition_ - clickPosition_).manhattanLength()
                               >= QApplication::startDragDistance()) {
            clickPosition_ = {-1, -1};
        }
        if (panning_ && !leftPressed) {
            endInteraction();
        } else if (!panning_ && zoom_ > 1.0 && leftPressed && clickPosition_.x() < 0) {
            panning_ = true;
            imageItem_->setTransformationMode(Qt::FastTransformation);
        }
        QGraphicsView::mouseMoveEvent(event);
        updatePixelReadout();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && (draggingSplit_ || draggingRoi_ || draggingRuler_)) {
            draggingSplit_ = false;
            draggingRoi_ = false;
            draggingRuler_ = false;
            if (toolMode_ == PreviewAnalytics::ToolMode::RoiSelect && onRoiSelected) {
                onRoiSelected(roiRect_);
            }
            if (toolMode_ == PreviewAnalytics::ToolMode::RulerMeasure) {
                notifyRulerText();
            }
            viewport()->update();
            event->accept();
            return;
        }
        const QPoint position = event->position().toPoint();
        const bool copyPixel = pixelReadout_ && clickPosition_.x() >= 0
            && toolMode_ == PreviewAnalytics::ToolMode::Browse
            && (position - clickPosition_).manhattanLength() < QApplication::startDragDistance();
        QGraphicsView::mouseReleaseEvent(event);
        if (event->button() != Qt::LeftButton) return;
        if (panning_) endInteraction();
        clickPosition_ = {-1, -1};
        hoverPosition_ = position;
        updatePixelReadout();
        if (copyPixel && !lastPixelText_.isEmpty()) {
            QApplication::clipboard()->setText(lastPixelText_);
            if (onPixelCopied) onPixelCopied(lastPixelText_);
        }
    }

    void hideEvent(QHideEvent *event) override
    {
        endInteraction();
        setSpaceHoldCompare(false);
        draggingSplit_ = false;
        draggingRoi_ = false;
        draggingRuler_ = false;
        hoverPosition_ = {-1, -1};
        clickPosition_ = {-1, -1};
        updatePixelReadout();
        QGraphicsView::hideEvent(event);
    }

    bool viewportEvent(QEvent *event) override
    {
        if (panning_ && event->type() == QEvent::UngrabMouse) endInteraction();
        if (event->type() == QEvent::Leave) {
            hoverPosition_ = {-1, -1};
            updatePixelReadout();
        }
        return QGraphicsView::viewportEvent(event);
    }

private:
    void rebuildDisplayPixmap()
    {
        compareInputFiltered_ = (!compactMode_ && !compareInput_.isNull())
                                    ? PreviewAnalytics::applyChannelFilter(compareInput_, channelMode_)
                                    : compareInput_;
        const QImage &base = (spaceHoldCompare_ && !compareInput_.isNull()) ? compareInput_ : image_;
        QImage display = base;
        if (!display.isNull()) {
            if (highlightMask_ && !spaceHoldCompare_) {
                display = base.convertToFormat(QImage::Format_Grayscale8);
                display.reinterpretAsFormat(QImage::Format_Indexed8);
                QList<QRgb> colors(256, qRgb(255, 255, 255));
                colors[0] = qRgb(0, 0, 0);
                display.setColorTable(colors);
            } else if (!compactMode_ && channelMode_ != PreviewAnalytics::ChannelMode::Composite) {
                display = PreviewAnalytics::applyChannelFilter(base, channelMode_);
            }
        }
        QPixmap pixmap = QPixmap::fromImage(display);
        pixmap.setDevicePixelRatio(1);
        imageItem_->setPixmap(pixmap);
    }

    void updateDragCursor()
    {
        if (image_.isNull()) {
            setDragMode(QGraphicsView::NoDrag);
            viewport()->setCursor(Qt::ArrowCursor);
            return;
        }
        if (compactMode_ || toolMode_ == PreviewAnalytics::ToolMode::Browse) {
            setDragMode(QGraphicsView::ScrollHandDrag);
            viewport()->unsetCursor();
        } else if (toolMode_ == PreviewAnalytics::ToolMode::SplitCompare) {
            setDragMode(QGraphicsView::NoDrag);
            viewport()->setCursor(Qt::SplitHCursor);
        } else {
            setDragMode(QGraphicsView::NoDrag);
            viewport()->setCursor(Qt::CrossCursor);
        }
    }

    QPointF clampToImage(const QPointF &pt) const
    {
        if (image_.isNull()) return pt;
        return QPointF(qBound<qreal>(0.0, pt.x(), image_.width()),
                       qBound<qreal>(0.0, pt.y(), image_.height()));
    }

    void updateSplitFromViewX(qreal viewX)
    {
        const QRectF imgRect = imageItem_->boundingRect();
        if (imgRect.width() <= 0.0) return;
        const QPointF scenePt = mapToScene(QPoint(qRound(viewX), 0));
        splitRatio_ = qBound(0.03, (scenePt.x() - imgRect.left()) / imgRect.width(), 0.97);
        viewport()->update();
    }

    void notifyRulerText()
    {
        if (!onMeasurementChanged || !hasRuler_) return;
        const qreal dx = rulerEnd_.x() - rulerStart_.x();
        const qreal dy = rulerEnd_.y() - rulerStart_.y();
        const qreal dist = qSqrt(dx * dx + dy * dy);
        const qreal deg = qRadiansToDegrees(qAtan2(dy, dx));
        onMeasurementChanged(QStringLiteral("测距：%1 px  (ΔX=%2, ΔY=%3, 角度=%4°)")
                                 .arg(dist, 0, 'f', 1)
                                 .arg(qRound(dx))
                                 .arg(qRound(dy))
                                 .arg(deg, 0, 'f', 1));
    }

    qreal computeFitScale(const QSize &imageSize) const
    {
        const qreal padH = compactMode_ ? 12.0 : 48.0;
        const qreal padV = compactMode_ ? 12.0 : 120.0;
        const qreal marginW = qMax<qreal>(32.0, viewport()->width() - padH);
        const qreal marginH = qMax<qreal>(32.0, viewport()->height() - padV);
        return qMin(marginW / imageSize.width(), marginH / imageSize.height());
    }

    void notifyZoom()
    {
        if (onZoomChanged) onZoomChanged(currentDisplayScale());
    }

    void updatePixelReadout()
    {
        if (!pixelReadout_) return;
        QString text;
        if (viewport()->rect().contains(hoverPosition_)) {
            const QPointF point = imageItem_->mapFromScene(mapToScene(hoverPosition_));
            const QImage &probe = (spaceHoldCompare_ && !compareInput_.isNull()) ? compareInput_ : image_;
            text = previewPixelText(probe, {qFloor(point.x()), qFloor(point.y())}, highlightMask_ && !spaceHoldCompare_);
        }
        lastPixelText_ = text;
        const QString display = text.isEmpty()
                                    ? QStringLiteral("移动鼠标查看像素 · 单击复制")
                                    : text;
        if (pixelReadout_->text() != display) pixelReadout_->setText(display);
    }

    void endInteraction()
    {
        zoomSpring_.snapTo(zoom_);
        hasZoomAnchor_ = false;
        panning_ = false;
        imageItem_->setTransformationMode(Qt::SmoothTransformation);
    }

    void applyZoom()
    {
        const QSize imageSize = imageItem_->pixmap().size();
        if (imageSize.isEmpty()) {
            return;
        }
        const qreal fitScale = computeFitScale(imageSize);
        setTransform(QTransform::fromScale(fitScale * zoom_, fitScale * zoom_));
    }

    QGraphicsPixmapItem *imageItem_;
    StudioMotion::SpringValue zoomSpring_;
    QPointF zoomPosition_;
    QPointF zoomScenePoint_;
    bool hasZoomAnchor_ = false;
    QPoint hoverPosition_{-1, -1};
    QPoint clickPosition_{-1, -1};
    QLabel *pixelReadout_ = nullptr;
    QString lastPixelText_;
    QImage image_;
    QImage compareInput_;
    QImage compareInputFiltered_;
    PreviewAnalytics::ChannelMode channelMode_ = PreviewAnalytics::ChannelMode::Composite;
    PreviewAnalytics::ToolMode toolMode_ = PreviewAnalytics::ToolMode::Browse;
    bool spaceHoldCompare_ = false;
    qreal splitRatio_ = 0.5;
    bool draggingSplit_ = false;
    QPoint roiAnchor_;
    QRect roiRect_;
    bool draggingRoi_ = false;
    QPointF rulerStart_;
    QPointF rulerEnd_;
    bool hasRuler_ = false;
    bool draggingRuler_ = false;
    bool highlightMask_ = false;
    qreal zoom_ = 1.0;
    bool panning_ = false;
    bool compactMode_ = false;
    QBrush lightChecker_;
};

class NodeCanvas final : public QtNodes::GraphicsView
{
public:
    NodeCanvas(QtNodes::DataFlowGraphicsScene *scene,
               CatalogGraphModel &graphModel,
               ImagePreview *imagePreview,
               ImagePreview *inputPreview,
               QLabel *imageInfo,
               QComboBox *outputChoice,
               QToolButton *saveResult,
               QPlainTextEdit *resultData,
               QVBoxLayout *parameterLayout,
               QWidget *propertyPanel,
               QStackedWidget *workspace,
               QWidget *previewPage,
               StudioTelemetry::RuntimeLogStore *logStore,
               StudioTelemetry::AppStateStore *stateStore,
               QWidget *parent = nullptr)
        : GraphicsView(scene, parent)
        , graphModel_(graphModel)
        , scene_(scene)
        , imagePreview_(imagePreview)
        , inputPreview_(inputPreview)
        , imageInfo_(imageInfo)
        , outputChoice_(outputChoice)
        , saveResult_(saveResult)
        , resultData_(resultData)
        , parameterLayout_(parameterLayout)
        , propertyPanel_(propertyPanel)
        , workspace_(workspace)
        , previewPage_(previewPage)
        , logStore_(logStore)
        , stateStore_(stateStore)
        , quickAddPopup_(new StudioChrome::QuickAddPopup(this))
        , zoomSpring_(this, 320.0, 33.0, 0.0006)
    {
        StudioMotion::installGpuViewport(this);
        setAcceptDrops(true);
        setMouseTracking(true);
        localizeBuiltInActions();
        connect(outputChoice_, &QComboBox::currentIndexChanged, this, &NodeCanvas::updateImagePreview);
        setFrameShape(QFrame::NoFrame);
        setScaleRange(minimumZoom, maximumZoom);
        setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);

        // 预生成三档相位对齐的 GPU 纹理点阵（统一锚定在 (12, 12)，缩放跨阈值平滑抽稀无跳变）
        const auto makeDotBrush = [](int cellSize, qreal radius, int alpha) {
            constexpr int oversample = 2;
            QImage tile(cellSize * oversample, cellSize * oversample, QImage::Format_ARGB32_Premultiplied);
            tile.fill(Qt::transparent);
            tile.setDevicePixelRatio(oversample);
            QPainter tp(&tile);
            tp.setRenderHint(QPainter::Antialiasing, true);
            tp.setPen(Qt::NoPen);
            tp.setBrush(QColor(60, 74, 94, alpha));
            tp.drawEllipse(QPointF(12.0, 12.0), radius, radius);
            tp.end();
            return QBrush(tile);
        };
        dotBrush24_ = makeDotBrush(24, 1.05, 56);
        dotBrush48_ = makeDotBrush(48, 1.45, 62);
        dotBrush96_ = makeDotBrush(96, 2.1, 68);

        zoomSpring_.snapTo(1.0);
        zoomSpring_.onChanged = [this](qreal value) {
            applyCanvasZoom(value);
            if (onZoomChanged) onZoomChanged(getScale());
        };
        zoomSpring_.onSettled = [this] {
            hasZoomAnchor_ = false;
            if (onZoomChanged) onZoomChanged(getScale());
        };

        QObject::connect(&graphModel_, &CatalogGraphModel::bypassChanged,
                         this, [this](QtNodes::NodeId nodeId, bool bypassed) {
                             if (!logStore_ || shuttingDown_ || !graphModel_.nodeExists(nodeId)) return;
                             const QString type = graphModel_.nodeData(nodeId, QtNodes::NodeRole::Type).toString();
                             const QString caption = graphModel_.nodeData(nodeId, QtNodes::NodeRole::Caption).toString();
                             logStore_->append(static_cast<qint64>(nodeId), type, caption,
                                               bypassed ? QStringLiteral("bypass") : QStringLiteral("ok"),
                                               -1.0,
                                               bypassed ? QStringLiteral("已旁路（透传输入）") : QStringLiteral("已恢复运行"));
                         });
        QObject::connect(&graphModel_, &QtNodes::DataFlowGraphModel::nodeCreated,
                         this, &NodeCanvas::wireNodeActions);
        QObject::connect(&graphModel_, &QtNodes::DataFlowGraphModel::nodeDeleted,
                         this, [this](QtNodes::NodeId nodeId) {
                             deleteControllers_.remove(nodeId);
                             lastLoggedMsg_.remove(nodeId);
                             if (hoveredNodeId_ == nodeId) hoveredNodeId_ = QtNodes::InvalidNodeId;
                             notifyNodeCount();
                             if (onGraphMutated) onGraphMutated();
                         });
        QObject::connect(&graphModel_, &QtNodes::DataFlowGraphModel::connectionCreated,
                         this, [this](const QtNodes::ConnectionId &) {
                             if (onGraphMutated) onGraphMutated();
                         });
        QObject::connect(&graphModel_, &QtNodes::DataFlowGraphModel::connectionDeleted,
                         this, [this](const QtNodes::ConnectionId &) {
                             if (onGraphMutated) onGraphMutated();
                         });
        QObject::connect(&graphModel_,
                         &QtNodes::DataFlowGraphModel::inPortDataWasSet,
                         this,
                         [this](QtNodes::NodeId nodeId, QtNodes::PortType, QtNodes::PortIndex) {
                             if (nodeId == selectedNodeId_) {
                                 updateImagePreview();
                             }
                         });
        QObject::connect(scene_, &QtNodes::BasicGraphicsScene::draftConnectionDropped,
                         this, [this](QtNodes::ConnectionId conn, const QPointF &scenePos, const QPoint &screenPos) {
                             openQuickAddForDraftConnection(conn, scenePos, screenPos);
                         });
        QObject::connect(&PythonWorkerPool::instance(), &PythonWorkerPool::jobSettled,
                         this, [this] { syncAllNodesTelemetry(); }, Qt::QueuedConnection);
        QObject::connect(scene_, &QGraphicsScene::selectionChanged, this, [this] {
            refreshDeleteButtons();
        });
    }

    ~NodeCanvas() override
    {
        if (!shuttingDown_) {
            clearNodeProperties();
        }
    }

    void prepareForShutdown()
    {
        shuttingDown_ = true;
        zoomSpring_.stop();
        clearNodeProperties();
    }

    void returnToCanvas()
    {
        zoomSpring_.stop();
        clearNodeProperties();
        workspace_->setCurrentWidget(parentWidget());
        setFocus();
    }

    void openPreview(QtNodes::NodeId nodeId)
    {
        showNodeProperties(nodeId);
    }

    QtNodes::NodeId previewNodeId() const { return selectedNodeId_; }
    QWidget *activePropertyWidget() const { return selectedWidget_.data(); }

    static QString nodeStatusText(QtNodes::NodeDelegateModel *node)
    {
        if (!node) return {};
        const QString valMsg = node->validationState().message().trimmed();
        if (!valMsg.isEmpty()) return valMsg;
        QWidget *root = node->embeddedWidget();
        if (!root) return {};
        QString fallback;
        for (auto *label : root->findChildren<QLabel *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (!label || label->objectName() == QStringLiteral("canvasThumbnail")) continue;
            if (!label->pixmap(Qt::ReturnByValue).isNull()) continue;
            const QString txt = label->text().trimmed();
            if (!txt.isEmpty()) fallback = txt;
        }
        return fallback;
    }

    static QString nodeOutputText(const std::shared_ptr<QtNodes::NodeData> &data)
    {
        return outputAsText(data);
    }

    void closePreview()
    {
        const bool wasPreview = workspace_->currentWidget() == previewPage_;
        returnToCanvas();
        if (wasPreview && onPreviewVisibilityChanged) {
            onPreviewVisibilityChanged(false);
        }
    }

    void stepZoom(qreal factor)
    {
        const bool animating = zoomSpring_.state() == QAbstractAnimation::Running;
        const qreal base = animating ? zoomSpring_.target() : getScale();
        const qreal target = qBound(minimumZoom, base * factor, maximumZoom);
        if (qFuzzyCompare(base, target)) return;
        if (!animating) zoomSpring_.snapTo(getScale());
        zoomPosition_ = viewport()->rect().center();
        zoomScenePoint_ = mapToScene(zoomPosition_);
        hasZoomAnchor_ = true;
        zoomSpring_.animateTo(target);
    }

    void resetZoom()
    {
        zoomSpring_.snapTo(getScale());
        zoomPosition_ = viewport()->rect().center();
        zoomScenePoint_ = mapToScene(zoomPosition_);
        hasZoomAnchor_ = true;
        zoomSpring_.animateTo(1.0);
    }

    void fitAllNodes()
    {
        const QRectF bounds = scene_->itemsBoundingRect();
        if (bounds.isEmpty()) {
            resetZoom();
            return;
        }
        const QRectF padded = bounds.adjusted(-96.0, -96.0, 96.0, 96.0);
        const qreal fitX = viewport()->width() / qMax<qreal>(1.0, padded.width());
        const qreal fitY = viewport()->height() / qMax<qreal>(1.0, padded.height());
        const qreal target = qBound(minimumZoom, qMin(fitX, fitY), 1.25);
        zoomSpring_.snapTo(getScale());
        zoomPosition_ = viewport()->rect().center();
        zoomScenePoint_ = padded.center();
        hasZoomAnchor_ = true;
        centerOn(zoomScenePoint_);
        zoomSpring_.animateTo(target);
    }

    bool canAcceptExternalDrop(const QMimeData *mimeData) const
    {
        return mimeData && !nodeTypeForDrop(mimeData).isEmpty();
    }

    bool handleExternalDrop(const QMimeData *mimeData, const QPoint &viewPos)
    {
        if (!mimeData) return false;
        const QString nodeType = nodeTypeForDrop(mimeData);
        if (!isSupportedNode(nodeType)) return false;

        const bool isFileDrop = !isSupportedNode(mimeData->text());
        const QString filePath = isFileDrop ? mimeData->urls().first().toLocalFile() : QString();
        const QPointF position = mapToScene(viewPos);
        if (isFileDrop && nodeType == PictureNode::Name()) {
            if (auto *target = QtNodes::locateNodeAt(position, *scene_, viewportTransform())) {
                if (auto *picture = graphModel_.delegateModel<PictureNode>(target->nodeId())) {
                    picture->loadImageFile(filePath);
                    return true;
                }
            }
        }
        const QtNodes::NodeId nodeId = graphModel_.addNode(nodeType);
        graphModel_.setNodeData(nodeId, QtNodes::NodeRole::Position, position);
        if (isFileDrop) {
            if (auto *picture = graphModel_.delegateModel<PictureNode>(nodeId)) {
                picture->loadImageFile(filePath);
            } else if (auto *video = graphModel_.delegateModel<VideoNode>(nodeId)) {
                video->loadVideoFile(filePath);
            }
        }
        return true;
    }

    void setGridVisible(bool visible)
    {
        if (gridVisible_ == visible) return;
        gridVisible_ = visible;
        viewport()->update();
    }

    bool gridVisible() const { return gridVisible_; }

    void createPictureNodeAndOpen()
    {
        const QPointF center = mapToScene(viewport()->rect().center());
        const QtNodes::NodeId nodeId = graphModel_.addNode(PictureNode::Name());
        graphModel_.setNodeData(nodeId, QtNodes::NodeRole::Position, center - QPointF(130.0, 110.0));
        if (auto *picture = graphModel_.delegateModel<PictureNode>(nodeId)) {
            const QString filePath = QFileDialog::getOpenFileName(
                window(), QStringLiteral("打开图片"), {},
                QStringLiteral("图片文件 (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.webp)"));
            if (!filePath.isEmpty()) {
                picture->loadImageFile(filePath);
            }
        }
    }

    bool resetNodeToDefaults(QtNodes::NodeId nodeId)
    {
        if (!stateStore_ || !graphModel_.nodeExists(nodeId)) return false;
        const QString type = graphModel_.nodeData(nodeId, QtNodes::NodeRole::Type).toString();
        const QJsonObject defaults = stateStore_->defaultControls(type);
        if (defaults.isEmpty()) return false;
        auto *model = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
        if (!model) return false;
        if (nodeId == selectedNodeId_ && selectedWidget_) {
            WorkflowFiles::restoreControls(selectedWidget_.data(), defaults, model);
        } else {
            WorkflowFiles::restoreControls(model, defaults);
        }
        if (onGraphMutated) onGraphMutated();
        if (nodeId == selectedNodeId_) updateImagePreview();
        return true;
    }

    QString applyRoiRectToFlow(QtNodes::NodeId anchorNodeId, const QRect &roi)
    {
        if (!roi.isValid() || roi.width() <= 0 || roi.height() <= 0) return {};
        const auto writeRoiWidgets = [&roi](QWidget *root) -> bool {
            if (!root) return false;
            const auto edits = root->findChildren<QLineEdit *>();
            if (edits.size() < 4) return false;
            edits[0]->setText(QString::number(roi.left()));
            edits[1]->setText(QString::number(roi.right() + 1));
            edits[2]->setText(QString::number(roi.top()));
            edits[3]->setText(QString::number(roi.bottom() + 1));
            for (int i = 0; i < 4; ++i) {
                Q_EMIT edits[i]->editingFinished();
            }
            return true;
        };

        // 1. 当前节点本身就是 RoiCropNode
        if (auto *selfRoi = graphModel_.delegateModel<RoiCropNode>(anchorNodeId)) {
            QWidget *root = (anchorNodeId == selectedNodeId_ && selectedWidget_)
                                ? selectedWidget_.data()
                                : selfRoi->propertyWidget();
            const bool ok = writeRoiWidgets(root);
            if (root && anchorNodeId != selectedNodeId_) selfRoi->restorePropertyWidget();
            if (ok) {
                if (onGraphMutated) onGraphMutated();
                return QStringLiteral("已更新当前 ROI 裁剪参数 (%1, %2, %3×%4)")
                    .arg(roi.x()).arg(roi.y()).arg(roi.width()).arg(roi.height());
            }
        }

        // 2. 下游已有相连的 RoiCropNode：直接写回第一只下游 ROI 节点
        const auto outCount = graphModel_.nodeData(anchorNodeId, QtNodes::NodeRole::OutPortCount).toUInt();
        QtNodes::PortIndex imageOutPort = 0;
        for (QtNodes::PortIndex p = 0; p < outCount; ++p) {
            if (auto *m = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(anchorNodeId)) {
                if (m->dataType(QtNodes::PortType::Out, p).id == QStringLiteral("image")) {
                    imageOutPort = p;
                    break;
                }
            }
        }
        for (const auto &conn : graphModel_.connections(anchorNodeId, QtNodes::PortType::Out, imageOutPort)) {
            if (auto *downstreamRoi = graphModel_.delegateModel<RoiCropNode>(conn.inNodeId)) {
                QWidget *root = downstreamRoi->propertyWidget();
                const bool ok = writeRoiWidgets(root);
                downstreamRoi->restorePropertyWidget();
                if (ok) {
                    if (onGraphMutated) onGraphMutated();
                    return QStringLiteral("已写入下游 ROI 节点 #%1").arg(conn.inNodeId);
                }
            }
        }

        // 3. 自动在当前节点右侧新建 RoiCropNode 并接上输出图像端口
        const QtNodes::NodeId newRoiId = graphModel_.addNode(RoiCropNode::Name());
        QPointF pos = graphModel_.nodeData(anchorNodeId, QtNodes::NodeRole::Position).toPointF();
        if (const auto *ngo = scene_->nodeGraphicsObject(anchorNodeId)) {
            pos.setX(ngo->sceneBoundingRect().right() + 72.0);
        } else {
            pos.rx() += 280.0;
        }
        graphModel_.setNodeData(newRoiId, QtNodes::NodeRole::Position, pos);
        const QtNodes::ConnectionId edge{anchorNodeId, imageOutPort, newRoiId, 0};
        if (graphModel_.connectionPossible(edge)) {
            graphModel_.addConnection(edge);
        }
        if (auto *newRoi = graphModel_.delegateModel<RoiCropNode>(newRoiId)) {
            QWidget *root = newRoi->propertyWidget();
            writeRoiWidgets(root);
            newRoi->restorePropertyWidget();
        }
        if (onGraphMutated) onGraphMutated();
        return QStringLiteral("已创建并连接「ROI 裁剪」节点 #%1").arg(newRoiId);
    }

    void refreshPreview() { updateImagePreview(); }

    std::function<void(qreal)> onZoomChanged;
    std::function<void(size_t)> onNodeCountChanged;
    std::function<void(bool)> onPreviewVisibilityChanged;
    std::function<void(bool)> onInspectorAvailabilityChanged;
    std::function<void()> onPreviewInfoUpdated;
    std::function<void(const QImage &, const QImage &)> onPreviewImagesUpdated;
    std::function<void()> onShortcutHelpRequested;
    std::function<void()> onGraphMutated;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        auto hasFocusedEditableWidget = [this]() -> bool {
            QWidget *fw = QApplication::focusWidget();
            if (fw && (qobject_cast<QLineEdit *>(fw) || qobject_cast<QPlainTextEdit *>(fw)
                       || qobject_cast<QAbstractSpinBox *>(fw))) {
                return true;
            }
            if (auto *proxy = dynamic_cast<QGraphicsProxyWidget *>(scene_->focusItem())) {
                if (QWidget *root = proxy->widget()) {
                    if (QWidget *childFocus = root->focusWidget()) {
                        return qobject_cast<QLineEdit *>(childFocus)
                            || qobject_cast<QPlainTextEdit *>(childFocus)
                            || qobject_cast<QAbstractSpinBox *>(childFocus);
                    }
                }
            }
            return false;
        };

        if (!hasFocusedEditableWidget()) {
            if (event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier) {
                const QPoint viewCenter = viewport()->rect().center();
                const QPoint cursorView = viewport()->mapFromGlobal(QCursor::pos());
                const QPoint targetView = viewport()->rect().contains(cursorView) ? cursorView : viewCenter;
                openQuickAddAt(mapToScene(targetView), viewport()->mapToGlobal(targetView));
                event->accept();
                return;
            }
            if (event->key() == Qt::Key_Question
                || (event->key() == Qt::Key_Slash && event->modifiers().testFlag(Qt::ShiftModifier))
                || event->key() == Qt::Key_F1) {
                if (onShortcutHelpRequested) onShortcutHelpRequested();
                event->accept();
                return;
            }
        }
        GraphicsView::keyPressEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && event->modifiers() == Qt::NoModifier) {
            const QPoint viewPos = event->pos();
            bool hitInteractive = false;
            for (QGraphicsItem *item : items(viewPos)) {
                if (qgraphicsitem_cast<QtNodes::NodeGraphicsObject *>(item)
                    || qgraphicsitem_cast<QtNodes::GroupGraphicsObject *>(item)
                    || qgraphicsitem_cast<QtNodes::ConnectionGraphicsObject *>(item)
                    || qgraphicsitem_cast<QGraphicsProxyWidget *>(item)) {
                    hitInteractive = true;
                    break;
                }
            }
            if (!hitInteractive) {
                openQuickAddAt(mapToScene(viewPos), event->globalPosition().toPoint());
                event->accept();
                return;
            }
        }
        GraphicsView::mouseDoubleClickEvent(event);
    }

    void wheelEvent(QWheelEvent *event) override
    {
        const int delta = event->angleDelta().y();
        if (delta == 0) {
            event->ignore();
            return;
        }

        const bool animating = zoomSpring_.state() == QAbstractAnimation::Running;
        const qreal base = animating ? zoomSpring_.target() : getScale();
        const qreal target = qBound(minimumZoom, base * qPow(1.22, delta / 120.0), maximumZoom);
        event->accept();
        if (qFuzzyCompare(base, target)) return;
        if (!animating) zoomSpring_.snapTo(getScale());
        zoomPosition_ = event->position().toPoint();
        zoomScenePoint_ = mapToScene(zoomPosition_);
        hasZoomAnchor_ = true;
        zoomSpring_.animateTo(target);
    }

    void drawBackground(QPainter *painter, const QRectF &rect) override
    {
        // Apple Daylight Studio 晴朗通透浅灰白画布（GPU 原生径向渐变）
        painter->save();
        painter->resetTransform();
        const QRectF vp(viewport()->rect());
        QRadialGradient glow(QPointF(vp.width() * 0.56, vp.height() * 0.42),
                             qMax(vp.width(), vp.height()) * 0.78);
        glow.setColorAt(0.0, QColor("#FCFDFF"));
        glow.setColorAt(0.55, QColor("#F3F6FA"));
        glow.setColorAt(1.0, QColor("#EAEFF5"));
        painter->fillRect(vp, glow);
        painter->restore();

        if (!gridVisible_) return;

        // GPU 单次纹理平铺点阵（替代每帧数千点循环三角化，240Hz 拖动零掉帧）
        const qreal scale = transform().m11();
        const QBrush &brush = (scale >= 0.65) ? dotBrush24_ : (scale >= 0.35 ? dotBrush48_ : dotBrush96_);
        painter->fillRect(rect, brush);
    }

    void showEvent(QShowEvent *event) override
    {
        if (!hasShownCanvas_) {
            hasShownCanvas_ = true;
            GraphicsView::showEvent(event);
            if (onZoomChanged) onZoomChanged(getScale());
        } else {
            // QtNodes recenters the scene in its showEvent.
            const auto anchor = transformationAnchor();
            setTransformationAnchor(QGraphicsView::NoAnchor);
            QGraphicsView::showEvent(event);
            setTransformationAnchor(anchor);
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        zoomSpring_.snapTo(getScale());
        hasZoomAnchor_ = false;
        if (event->button() == Qt::LeftButton) {
            pressPosition_ = event->position().toPoint();
            canOpenPreview_ = event->modifiers() == Qt::NoModifier;
        }
        GraphicsView::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (event->position().toPoint() != pressPosition_) {
            canOpenPreview_ = false;
        }
        GraphicsView::mouseMoveEvent(event);
        updateHoveredNode(event->position().toPoint());
    }

    void leaveEvent(QEvent *event) override
    {
        if (hoveredNodeId_ != QtNodes::InvalidNodeId) {
            hoveredNodeId_ = QtNodes::InvalidNodeId;
            refreshDeleteButtons();
        }
        GraphicsView::leaveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        QtNodes::NodeId nodeId = QtNodes::InvalidNodeId;
        if (event->button() == Qt::LeftButton && canOpenPreview_
            && event->modifiers() == Qt::NoModifier
            && event->position().toPoint() == pressPosition_) {
            auto *node = dynamic_cast<QtNodes::NodeGraphicsObject *>(scene_->mouseGrabberItem());
            if (node && node->isSelected()) {
                const auto &geometry = scene_->nodeGeometry();
                const QPointF nodePoint = node->mapFromScene(mapToScene(pressPosition_));
                const QRectF body(QPointF(), geometry.size(node->nodeId()));
                const bool onResizeHandle =
                    graphModel_.nodeFlags(node->nodeId()).testFlag(QtNodes::NodeFlag::Resizable)
                    && geometry.resizeHandleRect(node->nodeId()).contains(nodePoint.toPoint());
                if (body.contains(nodePoint) && !onResizeHandle) {
                    nodeId = node->nodeId();
                }
            }
        }
        GraphicsView::mouseReleaseEvent(event);
        if (nodeId != QtNodes::InvalidNodeId) {
            showNodeProperties(nodeId);
        }
    }

    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (!nodeTypeForDrop(event->mimeData()).isEmpty()) {
            event->acceptProposedAction();
            return;
        }
        GraphicsView::dragEnterEvent(event);
    }

    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (!nodeTypeForDrop(event->mimeData()).isEmpty()) {
            event->acceptProposedAction();
            return;
        }
        GraphicsView::dragMoveEvent(event);
    }

    void dropEvent(QDropEvent *event) override
    {
        if (handleExternalDrop(event->mimeData(), event->position().toPoint())) {
            event->acceptProposedAction();
            return;
        }
        GraphicsView::dropEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent *event) override
    {
        const QPoint viewPos = event->pos();
        const QPointF scenePos = mapToScene(viewPos);
        const auto clickedItems = items(viewPos);

        // 仅当右键落在节点内嵌可编辑输入控件（输入框/数值框）上时，才委托给控件原生编辑菜单
        for (QGraphicsItem *item : clickedItems) {
            if (auto *proxy = qgraphicsitem_cast<QGraphicsProxyWidget *>(item)) {
                if (QWidget *root = proxy->widget()) {
                    const QPoint localPt = proxy->mapFromScene(scenePos).toPoint();
                    QWidget *leaf = root->childAt(localPt);
                    if (!leaf) leaf = root;
                    for (QWidget *w = leaf; w; w = w->parentWidget()) {
                        if (qobject_cast<QLineEdit *>(w) || qobject_cast<QPlainTextEdit *>(w)
                            || qobject_cast<QAbstractSpinBox *>(w)) {
                            QGraphicsView::contextMenuEvent(event);
                            return;
                        }
                        if (w == root) break;
                    }
                }
                break;
            }
        }

        QtNodes::NodeGraphicsObject *hitNode = nullptr;
        QtNodes::GroupGraphicsObject *hitGroup = nullptr;
        QtNodes::ConnectionGraphicsObject *hitConn = nullptr;
        for (QGraphicsItem *item : clickedItems) {
            if (!hitNode) hitNode = qgraphicsitem_cast<QtNodes::NodeGraphicsObject *>(item);
            if (!hitGroup) hitGroup = qgraphicsitem_cast<QtNodes::GroupGraphicsObject *>(item);
            if (!hitConn) hitConn = qgraphicsitem_cast<QtNodes::ConnectionGraphicsObject *>(item);
            if (hitNode || hitGroup || hitConn) break;
        }

        // 1. 右键点击节点：自动确保选中并弹出中文节点操作菜单
        if (hitNode) {
            if (!hitNode->isSelected()) {
                scene_->clearSelection();
                hitNode->setSelected(true);
            }
            QMenu menu(this);
            const auto selected = scene_->selectedNodes();
            if (selected.size() == 1) {
                const QtNodes::NodeId targetId = hitNode->nodeId();
                auto *inspectAct = menu.addAction(QStringLiteral("查看图像与参数"));
                connect(inspectAct, &QAction::triggered, this, [this, targetId] {
                    openPreview(targetId);
                });
                auto *bypassAct = menu.addAction(
                    graphModel_.isNodeBypassed(targetId) ? QStringLiteral("恢复运行（取消旁路）")
                                                         : QStringLiteral("旁路此节点（透传输入）"));
                bypassAct->setCheckable(true);
                bypassAct->setChecked(graphModel_.isNodeBypassed(targetId));
                connect(bypassAct, &QAction::triggered, this, [this, targetId](bool checked) {
                    graphModel_.setNodeBypassed(targetId, checked);
                    if (onGraphMutated) onGraphMutated();
                });
                if (stateStore_) {
                    const QString type = graphModel_.nodeData(targetId, QtNodes::NodeRole::Type).toString();
                    if (!stateStore_->defaultControls(type).isEmpty()) {
                        auto *resetAct = menu.addAction(QStringLiteral("恢复默认参数"));
                        connect(resetAct, &QAction::triggered, this, [this, targetId] {
                            resetNodeToDefaults(targetId);
                        });
                    }
                }
                menu.addSeparator();
            }

            auto *copyAct = menu.addAction(QStringLiteral("复制"));
            copyAct->setShortcut(QKeySequence::Copy);
            connect(copyAct, &QAction::triggered, this, &NodeCanvas::onCopySelectedObjects);

            auto *cutAct = menu.addAction(QStringLiteral("剪切"));
            cutAct->setShortcut(QKeySequence::Cut);
            connect(cutAct, &QAction::triggered, this, [this] {
                onCopySelectedObjects();
                onDeleteSelectedObjects();
            });

            auto *dupAct = menu.addAction(QStringLiteral("创建副本"));
            dupAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
            connect(dupAct, &QAction::triggered, this, &NodeCanvas::onDuplicateSelectedObjects);

            menu.addSeparator();
            auto *createGroupAct = menu.addAction(QStringLiteral("从所选创建分组"));
            connect(createGroupAct, &QAction::triggered, scene_, [this] {
                scene_->createGroupFromSelection();
            });

            if (!scene_->groups().empty()) {
                auto *addToGroupMenu = menu.addMenu(QStringLiteral("加入分组…"));
                for (const auto &entry : scene_->groups()) {
                    const auto groupId = entry.first;
                    const auto &groupPtr = entry.second;
                    if (!groupPtr) continue;
                    auto *gAct = addToGroupMenu->addAction(groupPtr->name());
                    connect(gAct, &QAction::triggered, scene_, [this, groupId] {
                        for (auto *n : scene_->BasicGraphicsScene::selectedNodes()) {
                            if (n) scene_->addNodeToGroup(n->nodeId(), groupId);
                        }
                    });
                }
            }
            if (!hitNode->nodeGroup().expired()) {
                const QtNodes::NodeId targetId = hitNode->nodeId();
                auto *leaveGroupAct = menu.addAction(QStringLiteral("移出当前分组"));
                connect(leaveGroupAct, &QAction::triggered, scene_, [this, targetId] {
                    scene_->removeNodeFromGroup(targetId);
                });
            }

            menu.addSeparator();
            auto *delAct = menu.addAction(QStringLiteral("删除"));
            delAct->setShortcut(QKeySequence::Delete);
            connect(delAct, &QAction::triggered, this, &NodeCanvas::onDeleteSelectedObjects);

            menu.exec(event->globalPos());
            event->accept();
            return;
        }

        // 2. 右键点击分组框：弹出中文分组菜单
        if (hitGroup) {
            if (!hitGroup->isSelected()) {
                scene_->clearSelection();
                hitGroup->setSelected(true);
            }
            QMenu menu(this);
            const auto groupId = hitGroup->group().id();
            auto *saveGroupAct = menu.addAction(QStringLiteral("保存分组…"));
            connect(saveGroupAct, &QAction::triggered, scene_, [this, groupId] {
                scene_->saveGroupFile(groupId);
            });
            menu.addSeparator();
            auto *copyAct = menu.addAction(QStringLiteral("复制"));
            copyAct->setShortcut(QKeySequence::Copy);
            connect(copyAct, &QAction::triggered, this, &NodeCanvas::onCopySelectedObjects);
            auto *cutAct = menu.addAction(QStringLiteral("剪切"));
            cutAct->setShortcut(QKeySequence::Cut);
            connect(cutAct, &QAction::triggered, this, [this] {
                onCopySelectedObjects();
                onDeleteSelectedObjects();
            });
            menu.addSeparator();
            auto *delAct = menu.addAction(QStringLiteral("删除分组"));
            delAct->setShortcut(QKeySequence::Delete);
            connect(delAct, &QAction::triggered, this, &NodeCanvas::onDeleteSelectedObjects);

            menu.exec(event->globalPos());
            event->accept();
            return;
        }

        // 3. 右键点击连线：避免误删此前选中的节点或分组，单独选中并弹出连线菜单
        if (hitConn) {
            if (!hitConn->isSelected()) {
                scene_->clearSelection();
                hitConn->setSelected(true);
            }
            QMenu menu(this);
            auto *delAct = menu.addAction(QStringLiteral("删除所选连线"));
            delAct->setShortcut(QKeySequence::Delete);
            connect(delAct, &QAction::triggered, this, &NodeCanvas::onDeleteSelectedObjects);
            menu.exec(event->globalPos());
            event->accept();
            return;
        }

        if (QMenu *sceneMenu = scene_->createSceneMenu(scenePos)) {
            sceneMenu->setAttribute(Qt::WA_DeleteOnClose);
            const auto existingActions = sceneMenu->actions();
            QAction *firstExisting = existingActions.isEmpty() ? nullptr : existingActions.first();

            auto *pasteAct = new QAction(QStringLiteral("粘贴"), sceneMenu);
            pasteAct->setShortcut(QKeySequence::Paste);
            pasteAct->setEnabled(!QApplication::clipboard()->text().trimmed().isEmpty());
            connect(pasteAct, &QAction::triggered, this, &NodeCanvas::onPasteObjects);
            sceneMenu->insertAction(firstExisting, pasteAct);

            auto *undoAct = new QAction(QStringLiteral("撤销"), sceneMenu);
            undoAct->setShortcut(QKeySequence::Undo);
            undoAct->setEnabled(scene_->undoStack().canUndo());
            connect(undoAct, &QAction::triggered, &scene_->undoStack(), &QUndoStack::undo);
            sceneMenu->insertAction(firstExisting, undoAct);

            auto *redoAct = new QAction(QStringLiteral("重做"), sceneMenu);
            redoAct->setShortcut(QKeySequence::Redo);
            redoAct->setEnabled(scene_->undoStack().canRedo());
            connect(redoAct, &QAction::triggered, &scene_->undoStack(), &QUndoStack::redo);
            sceneMenu->insertAction(firstExisting, redoAct);

            auto *fitAct = new QAction(QStringLiteral("适应画布"), sceneMenu);
            connect(fitAct, &QAction::triggered, this, &NodeCanvas::fitAllNodes);
            sceneMenu->insertAction(firstExisting, fitAct);
            sceneMenu->insertSeparator(firstExisting);

            if (auto *filterEdit = sceneMenu->findChild<QLineEdit *>()) {
                filterEdit->setPlaceholderText(QStringLiteral("搜索并添加节点…"));
                QTimer::singleShot(0, filterEdit, [filterEdit] { filterEdit->setFocus(); });
            }
            if (auto *tree = sceneMenu->findChild<QTreeWidget *>()) {
                tree->setMinimumSize(250, 280);
            }
            sceneMenu->exec(event->globalPos());
            event->accept();
        }
    }

private:
    void applyCanvasZoom(qreal scale)
    {
        const auto anchor = transformationAnchor();
        setTransformationAnchor(QGraphicsView::NoAnchor);
        setupScale(scale);
        setTransformationAnchor(anchor);

        if (!hasZoomAnchor_) return;
        const QPointF offset = viewportTransform().map(zoomScenePoint_) - zoomPosition_;
        auto *horizontal = horizontalScrollBar();
        auto *vertical = verticalScrollBar();
        horizontal->setValue(horizontal->value() + qRound(offset.x()));
        vertical->setValue(vertical->value() + qRound(offset.y()));
    }

    void localizeBuiltInActions()
    {
        for (QAction *action : actions()) {
            if (!action) continue;
            const QString raw = action->text().trimmed();
            if (raw == QStringLiteral("Clear Selection")) {
                action->setText(QStringLiteral("取消选择"));
            } else if (raw == QStringLiteral("Delete Selection")) {
                action->setText(QStringLiteral("删除所选"));
            } else if (raw == QStringLiteral("Cut Selection")) {
                action->setText(QStringLiteral("剪切"));
            } else if (raw == QStringLiteral("Duplicate Selection")) {
                action->setText(QStringLiteral("创建副本"));
            } else if (raw == QStringLiteral("Copy Selection")) {
                action->setText(QStringLiteral("复制"));
            } else if (raw == QStringLiteral("Paste Selection")) {
                action->setText(QStringLiteral("粘贴"));
            } else if (raw.startsWith(QStringLiteral("&Undo")) || raw.startsWith(QStringLiteral("Undo"))) {
                action->setText(QStringLiteral("撤销"));
            } else if (raw.startsWith(QStringLiteral("&Redo")) || raw.startsWith(QStringLiteral("Redo"))) {
                action->setText(QStringLiteral("重做"));
            }
        }
    }

    void notifyNodeCount()
    {
        if (onNodeCountChanged) {
            onNodeCountChanged(graphModel_.allNodeIds().size());
        }
    }

    void updateHoveredNode(const QPoint &viewPos)
    {
        const QPointF scenePos = mapToScene(viewPos);
        QtNodes::NodeId hitId = QtNodes::InvalidNodeId;
        if (auto *node = QtNodes::locateNodeAt(scenePos, *scene_, viewportTransform())) {
            hitId = node->nodeId();
        }
        if (hoveredNodeId_ != hitId) {
            hoveredNodeId_ = hitId;
            refreshDeleteButtons();
        }
    }

    void refreshDeleteButtons()
    {
        for (auto it = deleteControllers_.cbegin(); it != deleteControllers_.cend(); ++it) {
            if (!it.value()) continue;
            const auto *node = scene_->nodeGraphicsObject(it.key());
            const bool visible = (it.key() == hoveredNodeId_)
                                 || it.value()->isButtonHovered()
                                 || (node && node->isSelected());
            it.value()->setTargetVisible(visible);
        }
    }

    void attachDeleteButton(QtNodes::NodeId nodeId)
    {
        auto *node = scene_->nodeGraphicsObject(nodeId);
        if (!node) return;

        auto *button = new QToolButton;
        button->setObjectName(QStringLiteral("nodeDeleteButton"));
        button->setAccessibleName(QStringLiteral("删除节点"));
        button->setToolTip(QStringLiteral("删除此节点"));
        button->setIcon(QIcon(QStringLiteral(":/navigation/x.svg")));
        button->setIconSize(QSize(12, 12));
        button->setFixedSize(22, 22);
        button->setCursor(Qt::PointingHandCursor);
        button->setStyleSheet(QStringLiteral(
            "QToolButton { background: #FFFFFF; border: 1px solid rgba(15,23,42,32); border-radius: 11px; }"
            "QToolButton:hover { background: #FFE5E5; border-color: #FF3B30; }"
            "QToolButton:pressed { background: #FFD1D1; border-color: #D70015; }"
            "QToolButton:focus { border-color: #007AFF; }"));

        auto *proxy = new QGraphicsProxyWidget(node);
        proxy->setWidget(button);
        proxy->setZValue(2);
        auto *controller = new StudioChrome::NodeDeleteFadeController(
            button, proxy, [this] { refreshDeleteButtons(); }, button);
        deleteControllers_.insert(nodeId, controller);

        const auto placeButton = [proxy, button](const QSize &size) {
            proxy->setPos(size.width() - button->width() / 2.0 - 2.0, -button->height() / 2.0 + 2.0);
        };
        placeButton(scene_->nodeGeometry().size(nodeId));
        connect(&graphModel_, &CatalogGraphModel::nodeSizeChanged, button,
                [nodeId, placeButton](QtNodes::NodeId resizedNode, const QSize &size) {
                    if (resizedNode == nodeId) placeButton(size);
                });
        connect(button, &QToolButton::clicked, this, [this, nodeId] {
            QTimer::singleShot(0, this, [this, nodeId] { graphModel_.deleteNode(nodeId); });
        });
    }

    void wireNodeActions(QtNodes::NodeId nodeId)
    {
        attachDeleteButton(nodeId);
        notifyNodeCount();
        if (auto *model = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(nodeId)) {
            if (QWidget *embedded = model->embeddedWidget()) {
                if (embedded->minimumWidth() < 185) {
                    embedded->setMinimumWidth(196);
                }
                const auto syncEmbeddedGeometry = [this, nodeId, model, embedded] {
                    if (shuttingDown_ || !embedded) return;
                    if (nodeId == selectedNodeId_ && selectedWidgetIsEmbedded_) return;
                    const QSize before = embedded->size();
                    embedded->adjustSize();
                    if (embedded->size() != before) {
                        Q_EMIT model->embeddedWidgetSizeUpdated();
                    }
                };
                connect(model, &QtNodes::NodeDelegateModel::dataUpdated, this,
                        [syncEmbeddedGeometry](QtNodes::PortIndex) { syncEmbeddedGeometry(); });
                connect(model, &QtNodes::NodeDelegateModel::dataInvalidated, this,
                        [syncEmbeddedGeometry](QtNodes::PortIndex) { syncEmbeddedGeometry(); });
                connect(model, &QtNodes::NodeDelegateModel::requestNodeUpdate, this,
                        syncEmbeddedGeometry);
            }
        }
        if (auto *camera = graphModel_.delegateModel<CameraNode>(nodeId)) {
            connect(camera, &CameraNode::frameGrabRequested, this, [this, nodeId](QImage frame) {
                if (frame.isNull()) return;
                QPointF position = graphModel_.nodeData(nodeId, QtNodes::NodeRole::Position).toPointF();
                if (const auto *item = scene_->nodeGraphicsObject(nodeId)) {
                    position.setX(item->sceneBoundingRect().right() + 48);
                }
                QFileDialog dialog(window(), QStringLiteral("保存抓帧"), {},
                                   QStringLiteral("PNG 图片 (*.png)"));
                dialog.setAcceptMode(QFileDialog::AcceptSave);
                dialog.setDefaultSuffix(QStringLiteral("png"));
                dialog.selectFile(QStringLiteral("camera-frame-%1.png")
                                      .arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz")));
                if (dialog.exec() != QDialog::Accepted) return;
                const QString path = dialog.selectedFiles().value(0);
                QSaveFile file(path);
                if (!file.open(QIODevice::WriteOnly) || !frame.save(&file, "PNG") || !file.commit()) {
                    QMessageBox::warning(window(), QStringLiteral("抓帧失败"),
                                         QStringLiteral("无法保存抓取的帧。"));
                    return;
                }
                const auto pictureId = graphModel_.addNode(PictureNode::Name());
                if (auto *picture = graphModel_.delegateModel<PictureNode>(pictureId)) {
                    picture->loadImageFile(path);
                }
                auto *newItem = scene_->nodeGraphicsObject(pictureId);
                const QSizeF size = newItem ? newItem->sceneBoundingRect().size() : QSizeF(240, 140);
                for (;;) {
                    qreal nextY = position.y();
                    const QRectF footprint(position, size + QSizeF(16, 16));
                    for (const auto *item : scene_->items(footprint)) {
                        if (item != newItem && dynamic_cast<const QtNodes::NodeGraphicsObject *>(item)) {
                            nextY = qMax(nextY, item->sceneBoundingRect().bottom() + 24);
                        }
                    }
                    if (nextY == position.y()) break;
                    position.setY(nextY);
                }
                graphModel_.setNodeData(pictureId, QtNodes::NodeRole::Position, position);
                QTimer::singleShot(0, this, [this, pictureId, position] {
                    if (auto *item = scene_->nodeGraphicsObject(pictureId)) {
                        returnToCanvas();
                        scene_->clearSelection();
                        item->setSelected(true);
                        centerOn(position);
                    }
                });
            });
        }
        if (auto *logicNode = graphModel_.delegateModel<LogicNode>(nodeId)) {
            QObject::connect(
                logicNode,
                &LogicNode::outputNameChanged,
                this,
                [this, nodeId](QtNodes::PortIndex port, const QString &name) {
                    const auto connections =
                        graphModel_.connections(nodeId, QtNodes::PortType::Out, port);
                    for (const QtNodes::ConnectionId &connection : connections) {
                        if (auto *target =
                                graphModel_.delegateModel<LogicNode>(connection.inNodeId)) {
                            target->setInputName(connection.inPortIndex, name);
                        }
                    }
                });
        }
        if (auto *model = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(nodeId)) {
            if (stateStore_) {
                const QString nodeType = graphModel_.nodeData(nodeId, QtNodes::NodeRole::Type).toString();
                stateStore_->rememberDefaultControls(nodeType, WorkflowFiles::controlState(model));
            }
            connect(model, &QtNodes::NodeDelegateModel::dataUpdated, this,
                    [this, nodeId](QtNodes::PortIndex) {
                        syncNodeTelemetry(nodeId);
                        if (onGraphMutated) onGraphMutated();
                    });
            connect(model, &QtNodes::NodeDelegateModel::dataInvalidated, this,
                    [this, nodeId](QtNodes::PortIndex) { syncNodeTelemetry(nodeId); },
                    Qt::QueuedConnection);
            connect(model, &QtNodes::NodeDelegateModel::requestNodeUpdate, this,
                    [this, nodeId] { syncNodeTelemetry(nodeId); });
        }
    }

    void showNodeProperties(QtNodes::NodeId nodeId)
    {
        if (selectedNodeId_ == nodeId) {
            updateImagePreview();
            return;
        }

        clearNodeProperties();

        auto *node = scene_->nodeGraphicsObject(nodeId);
        auto *nodeModel = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
        if (!node || !nodeModel) {
            return;
        }

        QWidget *embeddedWidget = nullptr;
        bool isEmbeddedWidget = true;
        if (QWidget *prop = nodeModel->propertyWidget()) {
            embeddedWidget = prop;
            isEmbeddedWidget = false;
        } else {
            embeddedWidget = node->takeEmbeddedWidget();
        }
        selectedNodeId_ = nodeId;
        selectedNode_ = node;
        selectedWidget_ = embeddedWidget;
        selectedWidgetIsEmbedded_ = isEmbeddedWidget;
        if (embeddedWidget) {
            if (isEmbeddedWidget) {
                embeddedWidgetSize_ = embeddedWidget->size();
                canvasThumbnail_ = embeddedWidget->findChild<QWidget *>(QStringLiteral("canvasThumbnail"));
                if (canvasThumbnail_) {
                    canvasThumbnail_->hide();
                }
                if (auto *adjustments = embeddedWidget->findChild<QWidget *>(
                        QStringLiteral("mediaImageAdjustments"))) {
                    adjustments->show();
                }
                parameterLayout_->addWidget(embeddedWidget, 0, Qt::AlignTop);
            } else {
                parameterLayout_->addWidget(embeddedWidget);
            }
            ParameterSliders::enhance(embeddedWidget);
            embeddedWidget->show();
            previewConnections_.append(QObject::connect(
                embeddedWidget, &QObject::destroyed, this, [this] {
                    selectedWidget_ = nullptr;
                    propertyPanel_->hide();
                }));
        }
        if (onInspectorAvailabilityChanged) {
            onInspectorAvailabilityChanged(embeddedWidget != nullptr);
        } else {
            propertyPanel_->setVisible(embeddedWidget != nullptr);
        }
        zoomSpring_.stop();
        workspace_->setCurrentWidget(previewPage_);
        imagePreview_->setFocus();
        updateImagePreview();
        if (onPreviewVisibilityChanged) {
            onPreviewVisibilityChanged(true);
        }

        previewConnections_.append(QObject::connect(nodeModel, &QObject::destroyed, this, [this] {
            if (!selectedWidgetIsEmbedded_ && selectedWidget_) {
                if (parameterLayout_) parameterLayout_->removeWidget(selectedWidget_);
                selectedWidget_->deleteLater();
            }
            selectedNodeId_ = QtNodes::InvalidNodeId;
            selectedNode_ = nullptr;
            selectedWidget_ = nullptr;
            selectedWidgetIsEmbedded_ = false;
            canvasThumbnail_ = nullptr;
            imagePreview_->setImage({});
            inputPreview_->setImage({});
            inputPreview_->parentWidget()->hide();
            returnToCanvas();
        }));

        previewConnections_.append(QObject::connect(
            nodeModel, &QtNodes::NodeDelegateModel::dataUpdated, this,
            [this, nodeId](QtNodes::PortIndex) {
                if (nodeId == selectedNodeId_) updateImagePreview();
            }, Qt::QueuedConnection));
        previewConnections_.append(QObject::connect(
            nodeModel, &QtNodes::NodeDelegateModel::dataInvalidated, this,
            [this, nodeId](QtNodes::PortIndex) {
                if (nodeId == selectedNodeId_) updateImagePreview();
            }, Qt::QueuedConnection));
        previewConnections_.append(QObject::connect(
            nodeModel, &QtNodes::NodeDelegateModel::portsInserted, this,
            &NodeCanvas::updateImagePreview, Qt::QueuedConnection));
        previewConnections_.append(QObject::connect(
            nodeModel, &QtNodes::NodeDelegateModel::portsDeleted, this,
            &NodeCanvas::updateImagePreview, Qt::QueuedConnection));
        previewConnections_.append(QObject::connect(
            nodeModel, &QtNodes::NodeDelegateModel::requestNodeUpdate, this,
            [this, nodeId] {
                if (nodeId == selectedNodeId_) updateImagePreview();
            }, Qt::QueuedConnection));
        if (auto *contours = dynamic_cast<FindContoursNode *>(nodeModel)) {
            previewConnections_.append(QObject::connect(
                contours, &FindContoursNode::previewChanged, this, &NodeCanvas::updateImagePreview));
        }
    }

    void clearNodeProperties()
    {
        for (const auto &connection : previewConnections_) {
            QObject::disconnect(connection);
        }
        previewConnections_.clear();
        if (outputChoice_) {
            const QSignalBlocker blocker(outputChoice_);
            outputChoice_->clear();
            outputChoice_->hide();
        }
        if (saveResult_) saveResult_->setEnabled(false);
        if (resultData_) {
            resultData_->clear();
            if (auto *p = resultData_->parentWidget()) p->hide();
        }
        if (selectedNodeId_ == QtNodes::InvalidNodeId) {
            return;
        }

        if (selectedWidget_) {
            if (parameterLayout_) parameterLayout_->removeWidget(selectedWidget_);
            if (selectedWidgetIsEmbedded_) {
                selectedWidget_->setParent(nullptr);
                if (auto *adjustments = selectedWidget_->findChild<QWidget *>(
                        QStringLiteral("mediaImageAdjustments"))) {
                    adjustments->hide();
                }
                if (canvasThumbnail_) {
                    canvasThumbnail_->show();
                }
                if (graphModel_.delegateModel<FindContoursNode>(selectedNodeId_) ||
                    graphModel_.delegateModel<ApproxPolyDPNode>(selectedNodeId_)) {
                    selectedWidget_->adjustSize();
                } else {
                    selectedWidget_->resize(embeddedWidgetSize_);
                }
            } else if (auto *selectedModel =
                           graphModel_.delegateModel<QtNodes::NodeDelegateModel>(selectedNodeId_)) {
                selectedModel->restorePropertyWidget();
            }
        }

        if (selectedNode_ && selectedWidgetIsEmbedded_) {
            selectedNode_->restoreEmbeddedWidget();
        }

        selectedNodeId_ = QtNodes::InvalidNodeId;
        selectedNode_ = nullptr;
        selectedWidget_ = nullptr;
        selectedWidgetIsEmbedded_ = false;
        canvasThumbnail_ = nullptr;
        if (imagePreview_) {
            imagePreview_->clearAnalyticsOverlay();
            imagePreview_->setCompareInputImage({});
            imagePreview_->setImage({});
        }
        if (onPreviewImagesUpdated) onPreviewImagesUpdated({}, {});
        if (inputPreview_) {
            inputPreview_->setImage({});
            if (auto *p = inputPreview_->parentWidget()) p->hide();
        }
        if (imageInfo_) imageInfo_->clear();
        if (propertyPanel_) propertyPanel_->hide();
    }

    static QString outputAsText(const std::shared_ptr<QtNodes::NodeData> &data)
    {
        if (const auto *value = dynamic_cast<const MeasurementValueData *>(data.get())) {
            return QString::number(value->value(), 'g', 12);
        }
        if (const auto *point = dynamic_cast<const PointData *>(data.get())) {
            return QStringLiteral("(%1, %2)").arg(point->point().x()).arg(point->point().y());
        }
        if (const auto *texts = dynamic_cast<const OcrTextsData *>(data.get())) {
            return texts->texts().join(QLatin1Char('\n'));
        }
        if (const auto *score = dynamic_cast<const LocatorScoreData *>(data.get())) {
            return QString::number(score->score(), 'g', 12);
        }
        if (const auto *error = dynamic_cast<const ReprojectionErrorData *>(data.get())) {
            return QString::number(error->error(), 'g', 12);
        }
        if (const auto *scores = dynamic_cast<const OcrScoresData *>(data.get())) {
            QStringList values;
            for (double score : scores->scores()) values.append(QString::number(score, 'g', 12));
            return values.join(QStringLiteral(", "));
        }
        if (const auto *logic = dynamic_cast<const LogicValueData *>(data.get())) {
            const auto value = logic->value();
            if (value.isString()) return value.toString();
            if (value.isDouble()) return QString::number(value.toDouble(), 'g', 12);
            if (value.isBool()) return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
            if (value.isArray()) return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
            if (value.isObject()) return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
        }
        if (const auto *box = dynamic_cast<const FloodFillRectData *>(data.get())) {
            const QRect rect = box->rect();
            return QStringLiteral("X: %1  Y: %2  W: %3  H: %4")
                .arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
        }
        if (const auto *contours = dynamic_cast<const ContoursData *>(data.get())) {
            const auto &list = contours->contours();
            QStringList previewItems;
            const qsizetype limit = qMin<qsizetype>(list.size(), 5);
            for (qsizetype i = 0; i < limit; ++i) {
                const auto &pts = list.at(i);
                if (pts.size() == 2) {
                    previewItems.append(QStringLiteral("[(%1,%2)->(%3,%4)]")
                                            .arg(pts[0].x()).arg(pts[0].y())
                                            .arg(pts[1].x()).arg(pts[1].y()));
                } else {
                    previewItems.append(QStringLiteral("#%1(%2点)").arg(i).arg(pts.size()));
                }
            }
            if (list.size() > limit) previewItems.append(QStringLiteral("…"));
            return QStringLiteral("共 %1 组 %2").arg(list.size()).arg(previewItems.join(QStringLiteral(", ")));
        }
        if (const auto *hierarchy = dynamic_cast<const ContourHierarchyData *>(data.get())) {
            return QStringLiteral("共 %1 项层级关系").arg(hierarchy->hierarchy().size());
        }
        if (const auto *corners = dynamic_cast<const LocatorCornersData *>(data.get())) {
            const auto &pts = corners->corners();
            QStringList coords;
            const qsizetype limit = qMin<qsizetype>(pts.size(), 8);
            for (qsizetype i = 0; i < limit; ++i) {
                coords.append(QStringLiteral("(%1, %2)")
                                  .arg(pts[i].x(), 0, 'f', 1)
                                  .arg(pts[i].y(), 0, 'f', 1));
            }
            if (pts.size() > limit) coords.append(QStringLiteral("…"));
            return QStringLiteral("共 %1 点：%2").arg(pts.size()).arg(coords.join(QStringLiteral(", ")));
        }
        if (const auto *cam = dynamic_cast<const CameraMatrixData *>(data.get())) {
            QStringList nums;
            for (double v : cam->values()) nums.append(QString::number(v, 'g', 6));
            return QStringLiteral("[%1]").arg(nums.join(QStringLiteral(", ")));
        }
        if (const auto *dist = dynamic_cast<const DistortionCoefficientsData *>(data.get())) {
            QStringList nums;
            for (double v : dist->values()) nums.append(QString::number(v, 'g', 6));
            return QStringLiteral("[%1]").arg(nums.join(QStringLiteral(", ")));
        }
        if (const auto *roi = dynamic_cast<const ValidPixelRoiData *>(data.get())) {
            QStringList nums;
            for (int v : roi->values()) nums.append(QString::number(v));
            return QStringLiteral("[%1]").arg(nums.join(QStringLiteral(", ")));
        }
        if (const auto *moments = dynamic_cast<const ContourMomentsData *>(data.get())) {
            return QString::fromUtf8(QJsonDocument(moments->moments()).toJson(QJsonDocument::Compact));
        }
        if (const auto *resp = dynamic_cast<const FloatResponseData *>(data.get())) {
            const QJsonArray shape = resp->payload().value(QStringLiteral("shape")).toArray();
            if (shape.size() == 2) {
                return QStringLiteral("float32 矩阵 (%1 × %2)").arg(shape[0].toInt()).arg(shape[1].toInt());
            }
            return QStringLiteral("float32 响应已就绪");
        }
        if (const auto *seg = dynamic_cast<const SegmentationLabelsData *>(data.get())) {
            const QJsonArray shape = seg->labels().value(QStringLiteral("shape")).toArray();
            if (shape.size() == 2) {
                return QStringLiteral("int32 标签图 (%1 × %2)").arg(shape[0].toInt()).arg(shape[1].toInt());
            }
            return QStringLiteral("分割标签已就绪");
        }
        return {};
    }

    void updateImagePreview()
    {
        if (selectedNodeId_ == QtNodes::InvalidNodeId) {
            return;
        }

        const auto imageFrom = [](const std::shared_ptr<QtNodes::NodeData> &data) -> QImage {
            if (const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data)) {
                return videoFrame->image();
            }
            if (const auto image = std::dynamic_pointer_cast<ImageData>(data)) {
                return image->image();
            }
            return {};
        };

        auto *node = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(selectedNodeId_);
        if (!node) return;
        const auto output = QtNodes::PortType::Out;
        QList<QPair<QtNodes::PortIndex, QString>> choices;
        QStringList displayValues;
        const auto imageType = ImageData().type();
        const QtNodes::PortCount outputCount =
            graphModel_.nodeData(selectedNodeId_, QtNodes::NodeRole::OutPortCount).toUInt();
        for (QtNodes::PortIndex port = 0; port < outputCount; ++port) {
            QString title = node->portCaption(output, port);
            if (title.isEmpty()) title = QStringLiteral("输出 %1").arg(port + 1);
            if (node->dataType(output, port).id == imageType.id) {
                choices.append({port, title});
            } else {
                const QString value = outputAsText(node->outData(port));
                if (!value.isEmpty()) displayValues.append(title + QStringLiteral("：") + value);
            }
        }
        bool choicesChanged = outputChoice_->count() != choices.size();
        for (int i = 0; !choicesChanged && i < choices.size(); ++i) {
            choicesChanged = outputChoice_->itemData(i).toUInt() != choices[i].first
                          || outputChoice_->itemText(i) != choices[i].second;
        }
        if (choicesChanged) {
            const QSignalBlocker blocker(outputChoice_);
            const QVariant selected = outputChoice_->currentData();
            outputChoice_->clear();
            for (const auto &[port, title] : choices) outputChoice_->addItem(title, port);
            const int index = selected.isValid() ? outputChoice_->findData(selected) : -1;
            if (index >= 0) outputChoice_->setCurrentIndex(index);
        }
        outputChoice_->setVisible(choices.size() > 1);

        QImage image;
        bool isFloodFillMask = false;
        const bool bypassed = graphModel_.isNodeBypassed(selectedNodeId_);
        if (outputChoice_->currentIndex() >= 0) {
            const auto port = outputChoice_->currentData().toUInt();
            if (bypassed) {
                const auto bypassedData = graphModel_.portData(
                    selectedNodeId_, QtNodes::PortType::Out, port, QtNodes::PortRole::Data)
                    .value<std::shared_ptr<QtNodes::NodeData>>();
                image = imageFrom(bypassedData);
            } else {
                image = imageFrom(node->outData(port));
                isFloodFillMask = dynamic_cast<FloodFillNode *>(node) && (port == 1 || port == 4);
            }
        }
        if (!bypassed) {
            if (const auto *contours = graphModel_.delegateModel<FindContoursNode>(selectedNodeId_)) {
                image = contours->resultPreview();
            } else if (const auto *polygon = graphModel_.delegateModel<ApproxPolyDPNode>(selectedNodeId_)) {
                image = polygon->resultPreview();
            }
        }

        QImage inputImage;
        QImage contourSource;
        const QtNodes::PortCount inputCount =
            graphModel_.nodeData(selectedNodeId_, QtNodes::NodeRole::InPortCount).toUInt();
        for (QtNodes::PortIndex port = 0; port < inputCount && inputImage.isNull(); ++port) {
            const auto connections =
                graphModel_.connections(selectedNodeId_, QtNodes::PortType::In, port);
            for (const QtNodes::ConnectionId &connection : connections) {
                const auto data = graphModel_.portData(connection.outNodeId,
                                                       QtNodes::PortType::Out,
                                                       connection.outPortIndex,
                                                       QtNodes::PortRole::Data)
                                      .value<std::shared_ptr<QtNodes::NodeData>>();
                inputImage = imageFrom(data);
                if (!inputImage.isNull()) break;
                if (contourSource.isNull()) {
                    if (const auto contours = std::dynamic_pointer_cast<ContoursData>(data)) {
                        contourSource = contours->sourceImage();
                    }
                }
            }
        }
        if (inputImage.isNull()) inputImage = contourSource;

        // 仅对本不产出图像（choices 为空）且实际产出了角点/线段/轮廓/极值点的节点，在原图上叠加可视化标注
        if (!bypassed && image.isNull() && choices.isEmpty() && !inputImage.isNull()) {
            QImage annotated = inputImage.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            QPainter overlay(&annotated);
            overlay.setRenderHint(QPainter::Antialiasing, true);
            const qreal stroke = qMax<qreal>(2.0, annotated.width() / 320.0);
            const qreal radius = qMax<qreal>(4.5, stroke * 2.2);
            bool hasOverlay = false;

            for (QtNodes::PortIndex port = 0; port < outputCount; ++port) {
                const auto outData = node->outData(port);
                if (!outData) continue;
                if (const auto *contours = dynamic_cast<const ContoursData *>(outData.get())) {
                    overlay.setPen(QPen(QColor("#30D158"), stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                    overlay.setBrush(Qt::NoBrush);
                    for (const auto &pts : contours->contours()) {
                        if (pts.size() == 2) {
                            overlay.drawLine(pts[0], pts[1]);
                            hasOverlay = true;
                        } else if (pts.size() > 2) {
                            overlay.drawPolygon(QPolygon(pts));
                            hasOverlay = true;
                        }
                    }
                } else if (const auto *corners = dynamic_cast<const LocatorCornersData *>(outData.get())) {
                    for (const QPointF &pt : corners->corners()) {
                        overlay.setPen(QPen(QColor("#007AFF"), stroke * 0.9));
                        overlay.setBrush(QColor(48, 209, 88, 210));
                        overlay.drawEllipse(pt, radius, radius);
                        hasOverlay = true;
                    }
                } else if (const auto *boxes = dynamic_cast<const OcrBoxesData *>(outData.get())) {
                    overlay.setPen(QPen(QColor("#007AFF"), stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                    overlay.setBrush(QColor(0, 122, 255, 28));
                    for (const auto &quad : boxes->boxes()) {
                        if (quad.size() >= 3) {
                            overlay.drawPolygon(QPolygonF(quad));
                            hasOverlay = true;
                        }
                    }
                } else if (const auto *ptData = dynamic_cast<const PointData *>(outData.get())) {
                    const QPointF pt = ptData->point();
                    overlay.setPen(QPen(QColor("#FF3B30"), stroke));
                    overlay.setBrush(Qt::NoBrush);
                    overlay.drawEllipse(pt, radius * 1.4, radius * 1.4);
                    overlay.drawLine(QPointF(pt.x() - radius * 2.0, pt.y()),
                                     QPointF(pt.x() + radius * 2.0, pt.y()));
                    overlay.drawLine(QPointF(pt.x(), pt.y() - radius * 2.0),
                                     QPointF(pt.x(), pt.y() + radius * 2.0));
                    hasOverlay = true;
                }
            }
            overlay.end();
            if (hasOverlay) {
                image = annotated;
            }
        }

        imagePreview_->setCompareInputImage(inputImage);
        imagePreview_->setImage(image, isFloodFillMask);
        if (onPreviewImagesUpdated) onPreviewImagesUpdated(image, inputImage);
        saveResult_->setEnabled(!image.isNull());
        inputPreview_->setImage(inputImage);
        inputPreview_->parentWidget()->setVisible(!inputImage.isNull());
        const QString results = displayValues.join(QLatin1Char('\n'));
        if (resultData_->toPlainText() != results) resultData_->setPlainText(results);
        resultData_->parentWidget()->setVisible(!results.isEmpty());
        const bool hasInspectorContent = selectedWidget_ || !inputImage.isNull()
                                         || !image.isNull() || !results.isEmpty();
        if (onInspectorAvailabilityChanged) {
            onInspectorAvailabilityChanged(hasInspectorContent);
        } else {
            propertyPanel_->setVisible(hasInspectorContent);
        }
        const QString caption = graphModel_.nodeData(selectedNodeId_, QtNodes::NodeRole::Caption)
                                    .toString();
        const QString nodeStatus = nodeStatusText(node);
        QString info = caption;
        if (bypassed) info += QStringLiteral(" [已旁路·直通输入]");
        if (!image.isNull()) {
            info += QStringLiteral("  |  %1 × %2").arg(image.width()).arg(image.height());
        } else if (nodeStatus.isEmpty() && results.isEmpty()) {
            info += QStringLiteral("  |  暂无结果图");
        } else if (node->processingStatus() == QtNodes::NodeProcessingStatus::Updated
                   && !choices.isEmpty()) {
            info += QStringLiteral("  |  当前输出无图像");
        }
        const double elapsedMs = graphModel_.nodeElapsedMs(selectedNodeId_);
        if (!bypassed && elapsedMs >= 0.0) {
            info += elapsedMs < 1.0
                ? QStringLiteral("  |  %1 ms").arg(elapsedMs, 0, 'f', 2)
                : QStringLiteral("  |  %1 ms").arg(qRound(elapsedMs));
        }
        if (!nodeStatus.isEmpty()) info += QStringLiteral("\n") + nodeStatus;
        imageInfo_->setText(info);
        if (onPreviewInfoUpdated) onPreviewInfoUpdated();
    }

    struct PortSignature {
        QStringList inTypes;
        QStringList outTypes;
    };

    const PortSignature &portSignatureFor(const QString &type)
    {
        auto it = portCache_.find(type);
        if (it != portCache_.end()) return it.value();
        PortSignature sig;
        if (auto temp = graphModel_.dataModelRegistry()->create(type)) {
            const auto nIn = temp->nPorts(QtNodes::PortType::In);
            for (QtNodes::PortIndex p = 0; p < nIn; ++p) {
                sig.inTypes.append(temp->dataType(QtNodes::PortType::In, p).id);
            }
            const auto nOut = temp->nPorts(QtNodes::PortType::Out);
            for (QtNodes::PortIndex p = 0; p < nOut; ++p) {
                sig.outTypes.append(temp->dataType(QtNodes::PortType::Out, p).id);
            }
        }
        return portCache_.insert(type, sig).value();
    }

    static bool canConnectPortTypes(const QString &outType, const QString &inType)
    {
        return !outType.isEmpty() && !inType.isEmpty()
            && (outType == inType || inType == QStringLiteral("any"));
    }

    void openQuickAddAt(const QPointF &scenePos, const QPoint &globalPos)
    {
        auto entries = graphModel_.catalog().quickEntries();
        quickAddPopup_->openAt(
            globalPos,
            QStringLiteral("快速添加节点（在画布点击处生成）"),
            entries,
            [this, scenePos](const StudioChrome::QuickNodeEntry &chosen) {
                const QtNodes::NodeId id = graphModel_.addNode(chosen.type);
                graphModel_.setNodeData(id, QtNodes::NodeRole::Position, scenePos - QPointF(100.0, 28.0));
                if (auto *ngo = scene_->nodeGraphicsObject(id)) {
                    scene_->clearSelection();
                    ngo->setSelected(true);
                }
                if (onGraphMutated) onGraphMutated();
            });
    }

    void openQuickAddForDraftConnection(const QtNodes::ConnectionId &conn,
                                        const QPointF &scenePos,
                                        const QPoint &globalPos)
    {
        const bool fromOut = conn.outNodeId != QtNodes::InvalidNodeId
                             && conn.inNodeId == QtNodes::InvalidNodeId;
        const bool fromIn = conn.inNodeId != QtNodes::InvalidNodeId
                            && conn.outNodeId == QtNodes::InvalidNodeId;
        if (!fromOut && !fromIn) return;

        const QtNodes::NodeId anchorId = fromOut ? conn.outNodeId : conn.inNodeId;
        const QtNodes::PortIndex anchorPort = fromOut ? conn.outPortIndex : conn.inPortIndex;
        auto *anchorModel = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(anchorId);
        if (!anchorModel) return;

        const auto anchorDataType = anchorModel->dataType(
            fromOut ? QtNodes::PortType::Out : QtNodes::PortType::In, anchorPort);
        const QString anchorTypeId = anchorDataType.id;

        QList<StudioChrome::QuickNodeEntry> filtered;
        for (auto entry : graphModel_.catalog().quickEntries()) {
            const auto &sig = portSignatureFor(entry.type);
            const QStringList &ports = fromOut ? sig.inTypes : sig.outTypes;
            for (int p = 0; p < ports.size(); ++p) {
                const bool ok = fromOut ? canConnectPortTypes(anchorTypeId, ports[p])
                                        : canConnectPortTypes(ports[p], anchorTypeId);
                if (ok) {
                    entry.matchedPort = p;
                    filtered.append(entry);
                    break;
                }
            }
        }
        if (filtered.isEmpty()) return;

        const QString portLabel = anchorDataType.name.isEmpty() ? anchorTypeId : anchorDataType.name;
        const QString header = fromOut
            ? QStringLiteral("连接「%1」输出到兼容节点").arg(portLabel)
            : QStringLiteral("从兼容节点接入到「%1」输入").arg(portLabel);

        quickAddPopup_->openAt(
            globalPos,
            header,
            filtered,
            [this, fromOut, anchorId, anchorPort, scenePos](const StudioChrome::QuickNodeEntry &chosen) {
                const QtNodes::NodeId newId = graphModel_.addNode(chosen.type);
                const QPointF offset = fromOut ? QPointF(16.0, -32.0) : QPointF(-210.0, -32.0);
                graphModel_.setNodeData(newId, QtNodes::NodeRole::Position, scenePos + offset);
                const QtNodes::ConnectionId edge = fromOut
                    ? QtNodes::ConnectionId{anchorId, anchorPort, newId, static_cast<QtNodes::PortIndex>(chosen.matchedPort)}
                    : QtNodes::ConnectionId{newId, static_cast<QtNodes::PortIndex>(chosen.matchedPort), anchorId, anchorPort};
                if (graphModel_.connectionPossible(edge)) {
                    graphModel_.addConnection(edge);
                }
                if (auto *ngo = scene_->nodeGraphicsObject(newId)) {
                    scene_->clearSelection();
                    ngo->setSelected(true);
                }
                if (onGraphMutated) onGraphMutated();
            });
    }

    void syncAllNodesTelemetry()
    {
        if (shuttingDown_) return;
        for (const auto nid : graphModel_.allNodeIds()) {
            syncNodeTelemetry(nid, false);
        }
    }

    void syncNodeTelemetry(QtNodes::NodeId nodeId, bool allowInfoLog = true)
    {
        if (shuttingDown_ || !graphModel_.nodeExists(nodeId)) return;
        auto *model = graphModel_.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
        if (!model) return;

        const QVariant msVar = model->property("vm_lastElapsedMs");
        if (msVar.isValid()) {
            graphModel_.recordNodeElapsedMs(nodeId, msVar.toDouble());
        }

        auto val = model->validationState();
        const QString statusTxt = nodeStatusText(model);
        bool isError = val._state == QtNodes::NodeValidationState::State::Error;
        QString msg = val.message().trimmed();
        if (!isError && !statusTxt.isEmpty()) {
            static const QStringList errorHints = {
                QStringLiteral("失败"), QStringLiteral("出错"), QStringLiteral("错误"),
                QStringLiteral("异常"), QStringLiteral("无效"), QStringLiteral("越界"),
                QStringLiteral("缺少"), QStringLiteral("无法"), QStringLiteral("未找到"),
                QStringLiteral("Error"), QStringLiteral("failed")
            };
            for (const QString &kw : errorHints) {
                if (statusTxt.contains(kw, Qt::CaseInsensitive)) {
                    isError = true;
                    msg = statusTxt;
                    break;
                }
            }
        }
        if (msg.isEmpty()) msg = statusTxt;

        const bool prevErr = model->property("vm_hasError").toBool();
        if (prevErr != isError) {
            model->setProperty("vm_hasError", isError);
            Q_EMIT graphModel_.nodeUpdated(nodeId);
        }

        if (logStore_) {
            const QString type = graphModel_.nodeData(nodeId, QtNodes::NodeRole::Type).toString();
            const QString caption = graphModel_.nodeData(nodeId, QtNodes::NodeRole::Caption).toString();
            const double elapsed = graphModel_.nodeElapsedMs(nodeId);
            if (isError) {
                if (lastLoggedMsg_.value(nodeId) != msg) {
                    lastLoggedMsg_.insert(nodeId, msg);
                    logStore_->append(static_cast<qint64>(nodeId), type, caption,
                                      QStringLiteral("error"), elapsed, msg);
                }
            } else if (val._state == QtNodes::NodeValidationState::State::Warning && !msg.isEmpty()) {
                if (lastLoggedMsg_.value(nodeId) != msg) {
                    lastLoggedMsg_.insert(nodeId, msg);
                    logStore_->append(static_cast<qint64>(nodeId), type, caption,
                                      QStringLiteral("warning"), elapsed, msg);
                }
            } else {
                const bool recovered = lastLoggedMsg_.contains(nodeId);
                if (recovered) {
                    lastLoggedMsg_.remove(nodeId);
                    logStore_->append(static_cast<qint64>(nodeId), type, caption,
                                      QStringLiteral("ok"), elapsed, QStringLiteral("已恢复正常"));
                } else if (allowInfoLog && elapsed >= 0.5) {
                    logStore_->append(static_cast<qint64>(nodeId), type, caption,
                                      QStringLiteral("ok"), elapsed,
                                      msg.isEmpty() ? QStringLiteral("运行完成") : msg);
                }
            }
        }
    }

    bool isSupportedNode(const QString &nodeType) const
    {
        return graphModel_.dataModelRegistry()->registeredModelCreators().count(nodeType) != 0;
    }

    QString nodeTypeForDrop(const QMimeData *mimeData) const
    {
        const QString nodeType = mimeData->text();
        if (isSupportedNode(nodeType)) {
            return nodeType;
        }

        const QList<QUrl> urls = mimeData->urls();
        if (urls.size() != 1 || !urls.first().isLocalFile()) {
            return {};
        }

        const QString filePath = urls.first().toLocalFile();
        const QFileInfo fileInfo(filePath);
        if (!fileInfo.isFile()) {
            return {};
        }
        if (PictureNode::supportsFile(filePath)) {
            return PictureNode::Name();
        }
        if (VideoNode::supportsFile(filePath)) {
            return VideoNode::Name();
        }
        return {};
    }

    CatalogGraphModel &graphModel_;
    QtNodes::DataFlowGraphicsScene *scene_;
    QPointer<ImagePreview> imagePreview_;
    QPointer<ImagePreview> inputPreview_;
    QPointer<QLabel> imageInfo_;
    QPointer<QComboBox> outputChoice_;
    QPointer<QToolButton> saveResult_;
    QPointer<QPlainTextEdit> resultData_;
    QPointer<QVBoxLayout> parameterLayout_;
    QPointer<QWidget> propertyPanel_;
    QPointer<QStackedWidget> workspace_;
    QPointer<QWidget> previewPage_;
    StudioTelemetry::RuntimeLogStore *logStore_ = nullptr;
    StudioTelemetry::AppStateStore *stateStore_ = nullptr;
    StudioChrome::QuickAddPopup *quickAddPopup_ = nullptr;
    QHash<QString, PortSignature> portCache_;
    QHash<QtNodes::NodeId, QString> lastLoggedMsg_;
    static constexpr qreal minimumZoom = 0.25;
    static constexpr qreal maximumZoom = 2.5;
    StudioMotion::SpringValue zoomSpring_;
    QPoint zoomPosition_;
    QPointF zoomScenePoint_;
    bool hasZoomAnchor_ = false;
    bool gridVisible_ = true;
    bool shuttingDown_ = false;
    QPoint pressPosition_;
    bool canOpenPreview_ = false;
    bool hasShownCanvas_ = false;
    QtNodes::NodeId hoveredNodeId_ = QtNodes::InvalidNodeId;
    QHash<QtNodes::NodeId, QPointer<StudioChrome::NodeDeleteFadeController>> deleteControllers_;
    QList<QMetaObject::Connection> previewConnections_;
    QtNodes::NodeId selectedNodeId_ = QtNodes::InvalidNodeId;
    QtNodes::NodeGraphicsObject *selectedNode_ = nullptr;
    QPointer<QWidget> selectedWidget_;
    QPointer<QWidget> canvasThumbnail_;
    QSize embeddedWidgetSize_;
    bool selectedWidgetIsEmbedded_ = false;
    QBrush dotBrush24_;
    QBrush dotBrush48_;
    QBrush dotBrush96_;
};

static QImage aiImageFromData(const std::shared_ptr<QtNodes::NodeData> &data)
{
    if (const auto videoFrame = std::dynamic_pointer_cast<VideoFrameData>(data)) {
        return videoFrame->image();
    }
    if (const auto image = std::dynamic_pointer_cast<ImageData>(data)) {
        return image->image();
    }
    return {};
}

static QImage aiExtractNodeImage(CatalogGraphModel &graphModel, QtNodes::NodeId nodeId,
                                 const QString &kind, QtNodes::PortIndex port)
{
    auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
    if (!model) return {};
    if (kind == QStringLiteral("in")) {
        const auto inCount = graphModel.nodeData(nodeId, QtNodes::NodeRole::InPortCount).toUInt();
        if (port >= inCount) return {};
        const auto conns = graphModel.connections(nodeId, QtNodes::PortType::In, port);
        for (const auto &conn : conns) {
            const auto data = graphModel.portData(conn.outNodeId, QtNodes::PortType::Out,
                                                  conn.outPortIndex, QtNodes::PortRole::Data)
                                  .value<std::shared_ptr<QtNodes::NodeData>>();
            QImage img = aiImageFromData(data);
            if (!img.isNull()) return img;
        }
        return {};
    }
    if (port == 0) {
        if (const auto *contours = dynamic_cast<FindContoursNode *>(model)) {
            QImage preview = contours->resultPreview();
            if (!preview.isNull()) return preview;
        } else if (const auto *polygon = dynamic_cast<ApproxPolyDPNode *>(model)) {
            QImage preview = polygon->resultPreview();
            if (!preview.isNull()) return preview;
        }
    }
    const auto outCount = graphModel.nodeData(nodeId, QtNodes::NodeRole::OutPortCount).toUInt();
    if (port >= outCount) return {};
    const auto data = graphModel.portData(nodeId, QtNodes::PortType::Out, port, QtNodes::PortRole::Data)
                          .value<std::shared_ptr<QtNodes::NodeData>>();
    return aiImageFromData(data);
}

static QList<QWidget *> aiNodeControlWidgets(NodeCanvas *canvas, QtNodes::NodeId nodeId,
                                             QtNodes::NodeDelegateModel *model)
{
    if (!model || dynamic_cast<PictureNode *>(model) || dynamic_cast<VideoNode *>(model)
        || dynamic_cast<CameraNode *>(model) || dynamic_cast<LogicNode *>(model)) {
        return {};
    }
    if (canvas && nodeId == canvas->previewNodeId() && canvas->activePropertyWidget()) {
        return canvas->activePropertyWidget()->findChildren<QWidget *>();
    }
    return WorkflowFiles::controls(model);
}

static QString aiFindFormLabel(QWidget *control)
{
    for (QWidget *p = control ? control->parentWidget() : nullptr; p; p = p->parentWidget()) {
        if (auto *form = qobject_cast<QFormLayout *>(p->layout())) {
            if (auto *lbl = qobject_cast<QLabel *>(form->labelForField(control))) {
                return lbl->text();
            }
        }
        for (auto *form : p->findChildren<QFormLayout *>(Qt::FindDirectChildrenOnly)) {
            if (auto *lbl = qobject_cast<QLabel *>(form->labelForField(control))) {
                return lbl->text();
            }
        }
    }
    return {};
}

static QJsonArray aiDescribeControls(NodeCanvas *canvas, QtNodes::NodeId nodeId,
                                     QtNodes::NodeDelegateModel *model)
{
    QJsonArray list;
    QMap<QString, int> kindIndex;
    for (auto *control : aiNodeControlWidgets(canvas, nodeId, model)) {
        const QString kind = WorkflowFiles::controlKind(control, model);
        if (kind.isEmpty()) continue;
        QJsonObject item;
        item[QStringLiteral("kind")] = kind;
        item[QStringLiteral("index")] = kindIndex[kind]++;
        if (!control->accessibleName().isEmpty()) {
            item[QStringLiteral("label")] = control->accessibleName();
        } else if (const QString label = aiFindFormLabel(control); !label.isEmpty()) {
            item[QStringLiteral("label")] = label;
        }
        if (auto *spin = qobject_cast<QSpinBox *>(control)) {
            item[QStringLiteral("value")] = spin->value();
            item[QStringLiteral("min")] = spin->minimum();
            item[QStringLiteral("max")] = spin->maximum();
        } else if (auto *spin = qobject_cast<QDoubleSpinBox *>(control)) {
            item[QStringLiteral("value")] = spin->value();
            item[QStringLiteral("min")] = spin->minimum();
            item[QStringLiteral("max")] = spin->maximum();
        } else if (auto *combo = qobject_cast<QComboBox *>(control)) {
            item[QStringLiteral("value")] = combo->currentIndex();
            item[QStringLiteral("text")] = combo->currentText();
            QJsonArray opts;
            for (int i = 0; i < combo->count(); ++i) opts.append(combo->itemText(i));
            item[QStringLiteral("options")] = opts;
        } else if (auto *check = qobject_cast<QCheckBox *>(control)) {
            item[QStringLiteral("value")] = check->isChecked();
            if (!check->text().isEmpty()) item[QStringLiteral("label")] = check->text();
        } else if (auto *edit = qobject_cast<QLineEdit *>(control)) {
            item[QStringLiteral("value")] = edit->text();
            item[QStringLiteral("readOnly")] = edit->isReadOnly();
        } else if (auto *slider = qobject_cast<QSlider *>(control)) {
            item[QStringLiteral("value")] = slider->value();
            item[QStringLiteral("min")] = slider->minimum();
            item[QStringLiteral("max")] = slider->maximum();
        }
        list.append(item);
    }
    return list;
}

static void aiApplyControlsToNode(NodeCanvas *canvas, QtNodes::NodeId nodeId,
                                  QtNodes::NodeDelegateModel *model,
                                  const QJsonObject &controlsObj)
{
    if (controlsObj.isEmpty()) return;
    QMap<QString, int> indices;
    for (auto *control : aiNodeControlWidgets(canvas, nodeId, model)) {
        const QString kind = WorkflowFiles::controlKind(control, model);
        if (kind.isEmpty()) continue;
        const auto values = controlsObj[kind].toArray();
        const int idx = indices[kind]++;
        if (idx >= values.size()) continue;
        const auto val = values[idx];
        if (auto *spin = qobject_cast<QSpinBox *>(control); spin && val.isDouble()) {
            spin->setValue(val.toInt(spin->value()));
        } else if (auto *spin = qobject_cast<QDoubleSpinBox *>(control); spin && val.isDouble()) {
            spin->setValue(val.toDouble());
        } else if (auto *combo = qobject_cast<QComboBox *>(control); combo && val.isDouble()) {
            const int targetIdx = val.toInt(-1);
            if (targetIdx >= 0 && targetIdx < combo->count()) combo->setCurrentIndex(targetIdx);
        } else if (auto *check = qobject_cast<QCheckBox *>(control); check && val.isBool()) {
            check->setChecked(val.toBool());
        } else if (auto *edit = qobject_cast<QLineEdit *>(control);
                   edit && !edit->isReadOnly() && val.isString()) {
            edit->setText(val.toString());
            Q_EMIT edit->editingFinished();
        } else if (auto *slider = qobject_cast<QSlider *>(control); slider && val.isDouble()) {
            slider->setValue(val.toInt(slider->value()));
        }
    }
}

static bool aiValidCoord(qreal v)
{
    return qIsFinite(v) && qAbs(v) <= 1e8;
}

class SpaceCompareFilter final : public QObject
{
public:
    QWidget *previewPage = nullptr;
    QStackedWidget *workspace = nullptr;
    ImagePreview *preview = nullptr;

    explicit SpaceCompareFilter(QObject *parent = nullptr) : QObject(parent) {}

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (!previewPage || !workspace || !preview) return false;
        if (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::ApplicationDeactivate) {
            if (preview->isSpaceHoldCompare()) preview->setSpaceHoldCompare(false);
            return false;
        }
        if (workspace->currentWidget() != previewPage) return false;
        if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease) {
            return false;
        }
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() != Qt::Key_Space || ke->isAutoRepeat()) return false;
        if (event->type() == QEvent::KeyRelease && preview->isSpaceHoldCompare()) {
            preview->setSpaceHoldCompare(false);
            return true;
        }
        QWidget *fw = QApplication::focusWidget();
        if (fw && (qobject_cast<QLineEdit *>(fw) || qobject_cast<QPlainTextEdit *>(fw)
                   || qobject_cast<QAbstractSpinBox *>(fw) || qobject_cast<QComboBox *>(fw))) {
            return false;
        }
        preview->setSpaceHoldCompare(event->type() == QEvent::KeyPress);
        return true;
    }
};

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    StudioMotion::configureDefaultGpuFormat();
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("VisionMasterPersonal"));
    app.setWindowIcon(QIcon(QStringLiteral(":/branding/VisionMaster-Personal.ico")));
    QApplication::setStyle(QStringLiteral("Fusion"));
    DropdownMotion::install(app);

    // 全局现代清晰无衬线字体，提升中英文与等宽数字的 Apple 级排版质感
    QFont appFont = app.font();
    appFont.setFamilies({QStringLiteral("Segoe UI Variable Text"),
                         QStringLiteral("Segoe UI"),
                         QStringLiteral("Microsoft YaHei UI")});
    appFont.setPointSizeF(9.5);
    app.setFont(appFont);

    // Apple Daylight Studio 晴朗通透浅色调色板
    QPalette palette;
    palette.setColor(QPalette::Window, QColor("#F3F5F9"));
    palette.setColor(QPalette::WindowText, QColor("#1D1D1F"));
    palette.setColor(QPalette::Base, QColor("#FFFFFF"));
    palette.setColor(QPalette::AlternateBase, QColor("#F5F7FA"));
    palette.setColor(QPalette::ToolTipBase, QColor("#1D1D1F"));
    palette.setColor(QPalette::ToolTipText, QColor("#FFFFFF"));
    palette.setColor(QPalette::Text, QColor("#1D1D1F"));
    palette.setColor(QPalette::Button, QColor("#EEF1F6"));
    palette.setColor(QPalette::ButtonText, QColor("#1D1D1F"));
    palette.setColor(QPalette::BrightText, Qt::white);
    palette.setColor(QPalette::PlaceholderText, QColor("#868B98"));
    palette.setColor(QPalette::Highlight, QColor("#007AFF"));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#9AA0AE"));
    palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#9AA0AE"));
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#9AA0AE"));
    app.setPalette(palette);

    QtNodes::NodeStyle::setNodeStyle(R"(
      {
        "NodeStyle": {
          "NormalBoundaryColor": "#D4DBE6",
          "SelectedBoundaryColor": "#007AFF",
          "GradientColor0": "#FFFFFF",
          "GradientColor1": "#FFFFFF",
          "GradientColor2": "#FAFBFC",
          "GradientColor3": "#F7F9FC",
          "ShadowColor": "#0F172A",
          "ShadowEnabled": true,
          "PaintedShadowEnabled": true,
          "FontColor": "#1D1D1F",
          "FontColorFaded": "#6E7482",
          "ConnectionPointColor": "#94A0B4",
          "FilledConnectionPointColor": "#007AFF",
          "WarningColor": [255, 149, 0],
          "ErrorColor": [255, 59, 48],
          "ToolTipIconColor": "#1D1D1F",
          "PenWidth": 1.0,
          "HoveredPenWidth": 1.4,
          "ConnectionPointDiameter": 9.0,
          "Opacity": 1.0
        }
      }
    )");
    QtNodes::GraphicsViewStyle::setStyle(R"(
      {
        "GraphicsViewStyle": {
          "BackgroundColor": "#F3F5F9"
        }
      }
    )");
    QtNodes::ConnectionStyle::setConnectionStyle(R"(
      {
        "ConnectionStyle": {
          "ConstructionColor": "#007AFF",
          "NormalColor": "#94A0B4",
          "SelectedColor": "#007AFF",
          "SelectedHaloColor": "#CFE5FF",
          "HoveredColor": "#007AFF",
          "LineWidth": 2.1,
          "ConstructionLineWidth": 2.2,
          "PointDiameter": 8.0,
          "UseDataDefinedColors": false
        }
      }
    )");

    const NodeCatalog catalog;
    CatalogGraphModel graphModel(catalog);
    QObject::connect(&graphModel,
                     &QtNodes::DataFlowGraphModel::connectionCreated,
                     &graphModel,
                     [&graphModel](const QtNodes::ConnectionId &connection) {
                         auto *node = graphModel.delegateModel<LogicNode>(connection.inNodeId);
                         if (!node) {
                             return;
                         }
                         const QString outputName =
                             graphModel
                                 .portData(connection.outNodeId,
                                           QtNodes::PortType::Out,
                                           connection.outPortIndex,
                                           QtNodes::PortRole::Caption)
                                 .toString();
                         if (!outputName.isEmpty()) {
                             node->setInputName(connection.inPortIndex, outputName);
                             return;
                         }

                         const QString outputType =
                             graphModel
                                 .portData(connection.outNodeId,
                                           QtNodes::PortType::Out,
                                           connection.outPortIndex,
                                           QtNodes::PortRole::DataType)
                                 .value<QtNodes::NodeDataType>()
                                 .id;
                         const QString inputName =
                             outputType == QStringLiteral("image")
                                 ? QStringLiteral("img")
                                 : QStringLiteral("input_%1").arg(connection.inPortIndex);
                         node->setInputName(connection.inPortIndex, inputName);
                     });
    QObject::connect(&graphModel,
                     &QtNodes::DataFlowGraphModel::connectionDeleted,
                     &graphModel,
                     [&graphModel](const QtNodes::ConnectionId &connection) {
                         if (auto *node =
                                 graphModel.delegateModel<LogicNode>(connection.inNodeId)) {
                             node->setInputName(connection.inPortIndex, {});
                         }
                     });

    // 动画与遥测状态先于 window 声明，确保析构顺序中 window 先释放后再释放状态
    StudioTelemetry::RuntimeLogStore logStore;
    StudioTelemetry::AppStateStore stateStore;
    struct StudioUiState {
        qreal sidebarProgress = 1.0;
        bool sidebarOpen = true;
        qreal flowEnterProgress = 1.0;
        bool inspectorAvailable = false;
        bool inspectorUserOpen = true;
        qreal inspectorProgress = 0.0;
        qreal previewEnterProgress = 1.0;
        bool logDrawerOpen = false;
        bool hasPendingRecovery = false;
        bool shuttingDown = false;
        std::function<void()> layoutFlow;
        std::function<void()> layoutPreview;
        std::function<void(bool)> setSidebarOpen;
        std::function<void(bool)> syncInspector;
    };
    StudioUiState uiState;

    OverlayHost window;
    window.setWindowTitle(QStringLiteral("VisionMaster Personal"));
    window.setMinimumSize(960, 620);
    window.resize(1360, 840);
    stateStore.restoreWindowGeometry(&window);
    DisplayAnimationDriver animationDriver(window);
    animationDriver.install();

    auto *workspace = new QStackedWidget(&window);
    auto *toast = new StudioChrome::FloatingToast(&window);

    // ======================== 流程画布页（全屏画布 + 悬浮圆角岛） ========================
    auto *flowPage = new OverlayHost(workspace);
    workspace->addWidget(flowPage);

    auto *scene = new CatalogScene(graphModel, catalog, &window);
    scene->setNodePainter(std::make_unique<StudioPainters::ProNodePainter>(catalog.accentsByType()));
    scene->setConnectionPainter(std::make_unique<StudioPainters::ProConnectionPainter>());

    // ======================== 节点预览页（样式 A：沉浸暗室 + 悬浮检查器抽屉） ========================
    auto *previewPage = new OverlayHost(workspace);
    workspace->addWidget(previewPage);

    auto *imagePreview = new ImagePreview(previewPage, true);
    imagePreview->setObjectName(QStringLiteral("resultPreview"));

    // 预览页左上悬浮胶囊：返回 + 节点信息
    auto *previewTopLeft = new StudioChrome::FloatingIsland(previewPage, 14);
    auto *previewTopLeftLayout = new QHBoxLayout(previewTopLeft);
    previewTopLeftLayout->setContentsMargins(6, 5, 14, 5);
    previewTopLeftLayout->setSpacing(10);
    auto *returnButton = new QPushButton(
        QIcon(QStringLiteral(":/navigation/arrow-left.svg")), QStringLiteral("返回流程"), previewTopLeft);
    returnButton->setIconSize(QSize(16, 16));
    returnButton->setObjectName(QStringLiteral("returnToFlow"));
    returnButton->setProperty("islandGhost", true);
    returnButton->setCursor(Qt::PointingHandCursor);
    auto *imageInfo = new QLabel(previewTopLeft);
    imageInfo->setObjectName(QStringLiteral("imageInfo"));
    imageInfo->setTextFormat(Qt::PlainText);
    imageInfo->setMaximumWidth(520);
    previewTopLeftLayout->addWidget(returnButton);
    previewTopLeftLayout->addWidget(StudioChrome::makeIslandDivider(previewTopLeft));
    previewTopLeftLayout->addWidget(imageInfo);

    // 预览页右上悬浮胶囊：输出选择 + 保存结果 + 检查器抽屉开关
    auto *previewTopRight = new StudioChrome::FloatingIsland(previewPage, 14);
    auto *previewTopRightLayout = new QHBoxLayout(previewTopRight);
    previewTopRightLayout->setContentsMargins(6, 5, 6, 5);
    previewTopRightLayout->setSpacing(6);
    auto *outputChoice = new QComboBox(previewTopRight);
    outputChoice->setAccessibleName(QStringLiteral("输出图像"));
    outputChoice->setToolTip(QStringLiteral("选择要预览的输出"));
    outputChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    outputChoice->setMinimumContentsLength(10);
    outputChoice->hide();
    auto *saveResult = new QToolButton(previewTopRight);
    saveResult->setText(QStringLiteral("保存结果"));
    saveResult->setToolButtonStyle(Qt::ToolButtonTextOnly);
    saveResult->setProperty("islandGhost", true);
    saveResult->setAccessibleName(QStringLiteral("保存结果图"));
    saveResult->setToolTip(QStringLiteral("将当前结果图保存为 PNG"));
    saveResult->setCursor(Qt::PointingHandCursor);
    saveResult->setEnabled(false);
    auto *toggleInspector = new QPushButton(QStringLiteral("检查器"), previewTopRight);
    toggleInspector->setCheckable(true);
    toggleInspector->setChecked(true);
    toggleInspector->setProperty("islandToggle", true);
    toggleInspector->setCursor(Qt::PointingHandCursor);
    previewTopRightLayout->addWidget(outputChoice);
    previewTopRightLayout->addWidget(saveResult);
    previewTopRightLayout->addWidget(toggleInspector);

    // 预览页顶部中央模式工具胶囊：浏览 | 框选 ROI | 测距 | A/B 对比
    auto *previewToolsIsland = new StudioChrome::FloatingIsland(previewPage, 14);
    auto *previewToolsLayout = new QHBoxLayout(previewToolsIsland);
    previewToolsLayout->setContentsMargins(6, 5, 6, 5);
    previewToolsLayout->setSpacing(4);
    auto *modeBrowseBtn = new QPushButton(QStringLiteral("浏览"), previewToolsIsland);
    auto *modeRoiBtn = new QPushButton(QStringLiteral("框选 ROI"), previewToolsIsland);
    auto *modeRulerBtn = new QPushButton(QStringLiteral("测距"), previewToolsIsland);
    auto *modeSplitBtn = new QPushButton(QStringLiteral("A/B 对比"), previewToolsIsland);
    modeSplitBtn->setToolTip(QStringLiteral("拖动分割线对比输入/输出；任意模式下均可按住 Space 瞬时切换原图"));
    auto *clearMeasureBtn = new QPushButton(QStringLiteral("清除标尺"), previewToolsIsland);
    clearMeasureBtn->setProperty("islandGhost", true);
    clearMeasureBtn->setCursor(Qt::PointingHandCursor);
    clearMeasureBtn->hide();
    for (auto *btn : {modeBrowseBtn, modeRoiBtn, modeRulerBtn, modeSplitBtn}) {
        btn->setCheckable(true);
        btn->setProperty("islandToggle", true);
        btn->setCursor(Qt::PointingHandCursor);
        previewToolsLayout->addWidget(btn);
    }
    previewToolsLayout->addWidget(clearMeasureBtn);
    modeBrowseBtn->setChecked(true);
    auto *toolModeGroup = new QButtonGroup(previewToolsIsland);
    toolModeGroup->setExclusive(true);
    toolModeGroup->addButton(modeBrowseBtn, static_cast<int>(PreviewAnalytics::ToolMode::Browse));
    toolModeGroup->addButton(modeRoiBtn, static_cast<int>(PreviewAnalytics::ToolMode::RoiSelect));
    toolModeGroup->addButton(modeRulerBtn, static_cast<int>(PreviewAnalytics::ToolMode::RulerMeasure));
    toolModeGroup->addButton(modeSplitBtn, static_cast<int>(PreviewAnalytics::ToolMode::SplitCompare));
    QObject::connect(toolModeGroup, &QButtonGroup::idClicked, imagePreview, [imagePreview](int id) {
        imagePreview->setToolMode(static_cast<PreviewAnalytics::ToolMode>(id));
    });
    QObject::connect(clearMeasureBtn, &QPushButton::clicked, imagePreview, [imagePreview, clearMeasureBtn] {
        imagePreview->clearAnalyticsOverlay();
        clearMeasureBtn->hide();
    });

    // 预览页底部浮动 ROI 快捷条（仅在框选出 ROI 时显示）
    auto *roiActionBar = new StudioChrome::FloatingIsland(previewPage, 14);
    auto *roiActionLayout = new QHBoxLayout(roiActionBar);
    roiActionLayout->setContentsMargins(12, 5, 8, 5);
    roiActionLayout->setSpacing(6);
    auto *roiSummaryLabel = new QLabel(roiActionBar);
    roiSummaryLabel->setObjectName(QStringLiteral("pixelReadout"));
    auto *roiCopyBtn = new QPushButton(QStringLiteral("复制坐标"), roiActionBar);
    roiCopyBtn->setProperty("islandGhost", true);
    roiCopyBtn->setCursor(Qt::PointingHandCursor);
    auto *roiWriteNodeBtn = new QPushButton(QStringLiteral("写入/创建 ROI 节点"), roiActionBar);
    roiWriteNodeBtn->setProperty("accentPrimary", true);
    roiWriteNodeBtn->setCursor(Qt::PointingHandCursor);
    auto *roiClearBtn = new QPushButton(QStringLiteral("×"), roiActionBar);
    roiClearBtn->setProperty("islandGhost", true);
    roiClearBtn->setFixedWidth(26);
    roiClearBtn->setCursor(Qt::PointingHandCursor);
    roiActionLayout->addWidget(roiSummaryLabel);
    roiActionLayout->addWidget(StudioChrome::makeIslandDivider(roiActionBar));
    roiActionLayout->addWidget(roiCopyBtn);
    roiActionLayout->addWidget(roiWriteNodeBtn);
    roiActionLayout->addWidget(roiClearBtn);
    roiActionBar->hide();

    // 预览页底部居中悬浮 HUD 胶囊：像素读数 + 缩放控制
    auto *previewHud = new StudioChrome::FloatingIsland(previewPage, 18);
    auto *previewHudLayout = new QHBoxLayout(previewHud);
    previewHudLayout->setContentsMargins(14, 5, 8, 5);
    previewHudLayout->setSpacing(8);
    auto *pixelReadout = new QLabel(QStringLiteral("移动鼠标查看像素 · 单击复制"), previewHud);
    pixelReadout->setObjectName(QStringLiteral("pixelReadout"));
    pixelReadout->setAccessibleName(QStringLiteral("像素坐标和值"));
    pixelReadout->setFixedWidth(296);
    auto *previewZoomLabel = new QPushButton(QStringLiteral("100%"), previewHud);
    previewZoomLabel->setProperty("hudButton", true);
    previewZoomLabel->setToolTip(QStringLiteral("点击重置为适应窗口"));
    previewZoomLabel->setCursor(Qt::PointingHandCursor);
    auto *previewOneToOne = new QPushButton(QStringLiteral("1:1"), previewHud);
    previewOneToOne->setProperty("hudButton", true);
    previewOneToOne->setToolTip(QStringLiteral("按原始像素 1:1 查看"));
    previewOneToOne->setCursor(Qt::PointingHandCursor);
    auto *previewFit = new QPushButton(QStringLiteral("适应"), previewHud);
    previewFit->setProperty("hudButton", true);
    previewFit->setToolTip(QStringLiteral("缩放适应预览画布"));
    previewFit->setCursor(Qt::PointingHandCursor);
    previewHudLayout->addWidget(pixelReadout);
    previewHudLayout->addWidget(StudioChrome::makeIslandDivider(previewHud));
    previewHudLayout->addWidget(previewZoomLabel);
    previewHudLayout->addWidget(previewOneToOne);
    previewHudLayout->addWidget(previewFit);
    imagePreview->setPixelReadout(pixelReadout);
    imagePreview->onZoomChanged = [&uiState, previewZoomLabel](qreal scale) {
        previewZoomLabel->setText(QStringLiteral("%1%").arg(qMax(1, qRound(scale * 100.0))));
        if (!uiState.shuttingDown && uiState.layoutPreview) uiState.layoutPreview();
    };
    imagePreview->onPixelCopied = [toast](const QString &) {
        toast->showMessage(QStringLiteral("已复制像素坐标与数值"), QColor("#0A84FF"));
    };
    QObject::connect(previewZoomLabel, &QPushButton::clicked, imagePreview, &ImagePreview::resetZoom);
    QObject::connect(previewFit, &QPushButton::clicked, imagePreview, &ImagePreview::resetZoom);
    QObject::connect(previewOneToOne, &QPushButton::clicked, imagePreview, &ImagePreview::setZoomOneToOne);

    // 预览页右侧悬浮圆角检查器抽屉（样式 A 核心）
    auto *propertyPanel = new StudioChrome::FloatingIsland(previewPage, 16);
    propertyPanel->setObjectName(QStringLiteral("inspector"));
    constexpr int inspectorWidth = 368;
    propertyPanel->setFixedWidth(inspectorWidth);
    auto *propertyLayout = new QVBoxLayout(propertyPanel);
    propertyLayout->setContentsMargins(14, 14, 14, 14);
    propertyLayout->setSpacing(10);

    auto *inputPanel = new QFrame(propertyPanel);
    inputPanel->setProperty("inspectorCard", true);
    auto *inputLayout = new QVBoxLayout(inputPanel);
    inputLayout->setContentsMargins(10, 10, 10, 10);
    inputLayout->setSpacing(8);
    auto *inputTitle = new QLabel(QStringLiteral("输入原图"), inputPanel);
    inputTitle->setProperty("sectionTitle", true);
    auto *inputPreview = new ImagePreview(inputPanel, false);
    inputPreview->setObjectName(QStringLiteral("inputPreview"));
    inputPreview->setFixedHeight(152);
    inputLayout->addWidget(inputTitle);
    inputLayout->addWidget(inputPreview);
    propertyLayout->addWidget(inputPanel);
    inputPanel->hide();

    // 直方图与通道检视卡片
    auto *histPanel = new QFrame(propertyPanel);
    histPanel->setProperty("inspectorCard", true);
    auto *histLayout = new QVBoxLayout(histPanel);
    histLayout->setContentsMargins(10, 10, 10, 10);
    histLayout->setSpacing(6);
    auto *histHeader = new QHBoxLayout;
    histHeader->setSpacing(4);
    auto *histTitle = new QLabel(QStringLiteral("直方图与通道"), histPanel);
    histTitle->setProperty("sectionTitle", true);
    histHeader->addWidget(histTitle);
    histHeader->addStretch();
    auto *chGroup = new QButtonGroup(histPanel);
    chGroup->setExclusive(true);
    const QList<QPair<QString, PreviewAnalytics::ChannelMode>> chItems = {
        {QStringLiteral("复合"), PreviewAnalytics::ChannelMode::Composite},
        {QStringLiteral("R"), PreviewAnalytics::ChannelMode::Red},
        {QStringLiteral("G"), PreviewAnalytics::ChannelMode::Green},
        {QStringLiteral("B"), PreviewAnalytics::ChannelMode::Blue},
        {QStringLiteral("灰"), PreviewAnalytics::ChannelMode::Gray},
    };
    for (int i = 0; i < chItems.size(); ++i) {
        auto *btn = new QPushButton(chItems[i].first, histPanel);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setProperty("hudToggle", true);
        btn->setMinimumWidth(26);
        btn->setCursor(Qt::PointingHandCursor);
        chGroup->addButton(btn, static_cast<int>(chItems[i].second));
        histHeader->addWidget(btn);
    }
    auto *histWidget = new PreviewAnalytics::HistogramWidget(histPanel);
    auto *histStats = new QLabel(histPanel);
    histStats->setStyleSheet(QStringLiteral("color: #6E7482; font-size: 8.5pt;"));
    histStats->setWordWrap(true);
    histLayout->addLayout(histHeader);
    histLayout->addWidget(histWidget);
    histLayout->addWidget(histStats);
    propertyLayout->addWidget(histPanel);
    histPanel->hide();

    auto *resultPanel = new QFrame(propertyPanel);
    resultPanel->setProperty("inspectorCard", true);
    auto *resultLayout = new QVBoxLayout(resultPanel);
    resultLayout->setContentsMargins(10, 10, 10, 10);
    resultLayout->setSpacing(8);
    auto *resultHeader = new QHBoxLayout;
    auto *resultTitle = new QLabel(QStringLiteral("结果数据"), resultPanel);
    resultTitle->setProperty("sectionTitle", true);
    auto *copyResults = new QPushButton(QStringLiteral("复制"), resultPanel);
    copyResults->setProperty("islandGhost", true);
    copyResults->setCursor(Qt::PointingHandCursor);
    auto *resultData = new QPlainTextEdit(resultPanel);
    resultData->setReadOnly(true);
    resultData->setFixedHeight(96);
    resultData->setAccessibleName(QStringLiteral("结果数据"));
    resultHeader->addWidget(resultTitle);
    resultHeader->addStretch();
    resultHeader->addWidget(copyResults);
    resultLayout->addLayout(resultHeader);
    resultLayout->addWidget(resultData);
    QObject::connect(copyResults, &QPushButton::clicked, resultData, [resultData, toast] {
        QApplication::clipboard()->setText(resultData->toPlainText());
        toast->showMessage(QStringLiteral("已复制结果数据"), QColor("#0A84FF"));
    });
    propertyLayout->addWidget(resultPanel);
    resultPanel->hide();

    auto *paramCard = new QFrame(propertyPanel);
    paramCard->setProperty("inspectorCard", true);
    auto *paramCardLayout = new QVBoxLayout(paramCard);
    paramCardLayout->setContentsMargins(10, 10, 6, 10);
    paramCardLayout->setSpacing(8);
    auto *paramHeader = new QHBoxLayout;
    paramHeader->setSpacing(4);
    auto *parametersTitle = new QLabel(QStringLiteral("算法参数"), paramCard);
    parametersTitle->setProperty("sectionTitle", true);
    auto *bypassBtn = new QPushButton(QStringLiteral("旁路"), paramCard);
    bypassBtn->setCheckable(true);
    bypassBtn->setProperty("hudToggle", true);
    bypassBtn->setToolTip(QStringLiteral("临时旁路此节点，直接透传上游输入图以对比效果"));
    bypassBtn->setCursor(Qt::PointingHandCursor);
    auto *resetParamBtn = new QPushButton(QStringLiteral("默认"), paramCard);
    resetParamBtn->setProperty("islandGhost", true);
    resetParamBtn->setToolTip(QStringLiteral("恢复此节点的出厂默认参数"));
    resetParamBtn->setCursor(Qt::PointingHandCursor);
    auto *presetBtn = new QPushButton(QStringLiteral("预设"), paramCard);
    presetBtn->setProperty("islandGhost", true);
    presetBtn->setToolTip(QStringLiteral("保存或加载常用参数预设"));
    presetBtn->setCursor(Qt::PointingHandCursor);
    auto *presetMenu = new QMenu(presetBtn);
    presetBtn->setMenu(presetMenu);
    paramHeader->addWidget(parametersTitle);
    paramHeader->addStretch();
    paramHeader->addWidget(bypassBtn);
    paramHeader->addWidget(resetParamBtn);
    paramHeader->addWidget(presetBtn);
    auto *parameterScroll = new QScrollArea(paramCard);
    parameterScroll->setWidgetResizable(true);
    parameterScroll->setFrameShape(QFrame::NoFrame);
    parameterScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    parameterScroll->viewport()->setAutoFillBackground(false);
    auto *parameterContents = new QWidget(parameterScroll);
    parameterContents->setObjectName(QStringLiteral("parameterContents"));
    auto *parameterLayout = new QVBoxLayout(parameterContents);
    parameterLayout->setContentsMargins(0, 0, 6, 0);
    parameterLayout->setSpacing(8);
    parameterScroll->setWidget(parameterContents);
    paramCardLayout->addLayout(paramHeader);
    paramCardLayout->addWidget(parameterScroll, 1);
    propertyLayout->addWidget(paramCard, 1);
    propertyPanel->hide();

    // ======================== 流程画布主体与悬浮岛 ========================
    auto *canvas =
        new NodeCanvas(scene, graphModel, imagePreview, inputPreview, imageInfo, outputChoice,
                       saveResult, resultData, parameterLayout, propertyPanel, workspace, previewPage,
                       &logStore, &stateStore, flowPage);

    // 画布页左上悬浮品牌胶囊
    auto *brandIsland = new StudioChrome::FloatingIsland(flowPage, 14);
    auto *brandLayout = new QHBoxLayout(brandIsland);
    brandLayout->setContentsMargins(10, 7, 14, 7);
    brandLayout->setSpacing(9);
    auto *brandBadge = new QLabel(brandIsland);
    brandBadge->setFixedSize(24, 24);
    brandBadge->setAlignment(Qt::AlignCenter);
    brandBadge->setPixmap(QIcon(QStringLiteral(":/branding/VisionMaster-Personal.png")).pixmap(24, 24));
    auto *brand = new QLabel(QStringLiteral("VisionMaster"), brandIsland);
    brand->setObjectName(QStringLiteral("brand"));
    auto *brandSlash = new QLabel(QStringLiteral("/"), brandIsland);
    brandSlash->setStyleSheet(QStringLiteral("color: rgba(15,23,42,65);"));
    auto *workspaceTitle = new QLabel(QStringLiteral("流程画布"), brandIsland);
    workspaceTitle->setObjectName(QStringLiteral("workspaceTitle"));
    brandLayout->addWidget(brandBadge);
    brandLayout->addWidget(brand);
    brandLayout->addWidget(brandSlash);
    brandLayout->addWidget(workspaceTitle);

    // 画布页右上悬浮操作岛
    auto *actionsIsland = new StudioChrome::FloatingIsland(flowPage, 14);
    auto *actionsLayout = new QHBoxLayout(actionsIsland);
    actionsLayout->setContentsMargins(6, 5, 6, 5);
    actionsLayout->setSpacing(4);
    auto *openFlow = new QPushButton(QStringLiteral("打开"), actionsIsland);
    auto *saveFlow = new QPushButton(QStringLiteral("保存"), actionsIsland);
    auto *exportFlow = new QPushButton(QStringLiteral("导出 PNG"), actionsIsland);
    auto *workflowTools = new QPushButton(QStringLiteral("流程工具"), actionsIsland);
    auto *workflowMenu = new QMenu(workflowTools);
    auto *recentMenu = workflowMenu->addMenu(QStringLiteral("最近打开"));
    workflowMenu->addSeparator();
    auto *saveTemplate = workflowMenu->addAction(QStringLiteral("保存所选为模板…"));
    auto *insertTemplate = workflowMenu->addAction(QStringLiteral("插入模板…"));
    auto *batchProcess = workflowMenu->addAction(QStringLiteral("批量处理…"));
    workflowMenu->addSeparator();
    auto *showShortcutsAct = workflowMenu->addAction(QStringLiteral("快捷键速查 (?)"));
    workflowTools->setMenu(workflowMenu);
    for (auto *button : {openFlow, saveFlow, exportFlow}) {
        button->setProperty("islandGhost", true);
        button->setCursor(Qt::PointingHandCursor);
    }
    workflowTools->setProperty("accentPrimary", true);
    workflowTools->setCursor(Qt::PointingHandCursor);
    actionsLayout->addWidget(openFlow);
    actionsLayout->addWidget(saveFlow);
    actionsLayout->addWidget(exportFlow);
    actionsLayout->addWidget(StudioChrome::makeIslandDivider(actionsIsland));
    actionsLayout->addWidget(workflowTools);

    // 画布页左侧悬浮圆角节点库岛（可平滑滑出收起）
    auto *libraryPanel = new StudioChrome::FloatingIsland(flowPage, 16);
    libraryPanel->setObjectName(QStringLiteral("libraryPanel"));
    constexpr int sidebarWidth = 286;
    libraryPanel->setFixedWidth(sidebarWidth);
    auto *libraryLayout = new QVBoxLayout(libraryPanel);
    libraryLayout->setContentsMargins(12, 12, 12, 10);
    libraryLayout->setSpacing(9);
    auto *libraryHeader = new QHBoxLayout;
    libraryHeader->setContentsMargins(4, 0, 2, 0);
    auto *libraryTitle = new QLabel(QStringLiteral("节点库"), libraryPanel);
    libraryTitle->setProperty("sectionTitle", true);
    auto *collapseLibrary = new QPushButton(QStringLiteral("收起"), libraryPanel);
    collapseLibrary->setProperty("islandGhost", true);
    collapseLibrary->setCursor(Qt::PointingHandCursor);
    libraryHeader->addWidget(libraryTitle);
    libraryHeader->addStretch();
    libraryHeader->addWidget(collapseLibrary);
    auto *librarySearch = new QLineEdit(libraryPanel);
    librarySearch->setObjectName(QStringLiteral("librarySearch"));
    librarySearch->setPlaceholderText(QStringLiteral("搜索节点或 cv2 函数…"));
    librarySearch->setAccessibleName(QStringLiteral("搜索节点"));
    librarySearch->setClearButtonEnabled(true);
    auto *library = new NodeLibrary(catalog, libraryPanel);
    QObject::connect(librarySearch, &QLineEdit::textChanged, library, &NodeLibrary::filter);
    libraryLayout->addLayout(libraryHeader);
    libraryLayout->addWidget(librarySearch);
    libraryLayout->addWidget(library, 1);

    // 画布页底部居中悬浮 HUD 胶囊
    auto *canvasHud = new StudioChrome::FloatingIsland(flowPage, 18);
    auto *canvasHudLayout = new QHBoxLayout(canvasHud);
    canvasHudLayout->setContentsMargins(8, 5, 8, 5);
    canvasHudLayout->setSpacing(4);
    auto *hudSidebarBtn = new QPushButton(QStringLiteral("节点库"), canvasHud);
    hudSidebarBtn->setCheckable(true);
    hudSidebarBtn->setChecked(true);
    hudSidebarBtn->setProperty("hudToggle", true);
    hudSidebarBtn->setCursor(Qt::PointingHandCursor);
    auto *hudZoomOut = new QPushButton(QStringLiteral("−"), canvasHud);
    hudZoomOut->setProperty("hudButton", true);
    hudZoomOut->setFixedWidth(28);
    hudZoomOut->setCursor(Qt::PointingHandCursor);
    auto *hudZoomPercent = new QPushButton(QStringLiteral("100%"), canvasHud);
    hudZoomPercent->setProperty("hudButton", true);
    hudZoomPercent->setMinimumWidth(52);
    hudZoomPercent->setToolTip(QStringLiteral("点击重置为 100%"));
    hudZoomPercent->setCursor(Qt::PointingHandCursor);
    auto *hudZoomIn = new QPushButton(QStringLiteral("+"), canvasHud);
    hudZoomIn->setProperty("hudButton", true);
    hudZoomIn->setFixedWidth(28);
    hudZoomIn->setCursor(Qt::PointingHandCursor);
    auto *hudFitBtn = new QPushButton(QStringLiteral("适应画布"), canvasHud);
    hudFitBtn->setProperty("hudButton", true);
    hudFitBtn->setCursor(Qt::PointingHandCursor);
    auto *hudGridBtn = new QPushButton(QStringLiteral("网格"), canvasHud);
    hudGridBtn->setCheckable(true);
    hudGridBtn->setChecked(true);
    hudGridBtn->setProperty("hudToggle", true);
    hudGridBtn->setCursor(Qt::PointingHandCursor);
    auto *hudLogBtn = new QPushButton(QStringLiteral("日志"), canvasHud);
    hudLogBtn->setCheckable(true);
    hudLogBtn->setChecked(false);
    hudLogBtn->setProperty("hudToggle", true);
    hudLogBtn->setToolTip(QStringLiteral("展开/收起节点运行日志抽屉"));
    hudLogBtn->setCursor(Qt::PointingHandCursor);
    auto *hudHelpBtn = new QPushButton(QStringLiteral("?"), canvasHud);
    hudHelpBtn->setProperty("hudButton", true);
    hudHelpBtn->setFixedWidth(28);
    hudHelpBtn->setToolTip(QStringLiteral("快捷键速查 (? / F1)"));
    hudHelpBtn->setCursor(Qt::PointingHandCursor);
    canvasHudLayout->addWidget(hudSidebarBtn);
    canvasHudLayout->addWidget(StudioChrome::makeIslandDivider(canvasHud));
    canvasHudLayout->addWidget(hudZoomOut);
    canvasHudLayout->addWidget(hudZoomPercent);
    canvasHudLayout->addWidget(hudZoomIn);
    canvasHudLayout->addWidget(StudioChrome::makeIslandDivider(canvasHud));
    canvasHudLayout->addWidget(hudFitBtn);
    canvasHudLayout->addWidget(hudGridBtn);
    canvasHudLayout->addWidget(StudioChrome::makeIslandDivider(canvasHud));
    canvasHudLayout->addWidget(hudLogBtn);
    canvasHudLayout->addWidget(hudHelpBtn);

    // 可展开运行日志抽屉与快捷键面板
    auto *logDrawer = new PreviewAnalytics::RuntimeLogDrawer(logStore, flowPage);
    logDrawer->hide();
    auto *shortcutHelp = new PreviewAnalytics::ShortcutHelpDialog(&window);

    // 非模态崩溃恢复横幅（检测到上次异常退出未清理会话锁时出现）
    QString recoverySavedTime;
    uiState.hasPendingRecovery = stateStore.hasPendingRecovery(recoverySavedTime);
    auto *recoveryBanner = new StudioChrome::FloatingIsland(flowPage, 14);
    auto *recoveryLayout = new QHBoxLayout(recoveryBanner);
    recoveryLayout->setContentsMargins(12, 6, 8, 6);
    recoveryLayout->setSpacing(8);
    auto *recoveryText = new QLabel(
        QStringLiteral("检测到上次未正常退出的会话（保存于 %1）").arg(recoverySavedTime),
        recoveryBanner);
    recoveryText->setStyleSheet(QStringLiteral("color: #1D1D1F; font-size: 9pt; font-weight: 500;"));
    auto *recoveryRestoreBtn = new QPushButton(QStringLiteral("恢复现场"), recoveryBanner);
    recoveryRestoreBtn->setProperty("accentPrimary", true);
    recoveryRestoreBtn->setCursor(Qt::PointingHandCursor);
    auto *recoveryDismissBtn = new QPushButton(QStringLiteral("忽略"), recoveryBanner);
    recoveryDismissBtn->setProperty("islandGhost", true);
    recoveryDismissBtn->setCursor(Qt::PointingHandCursor);
    recoveryLayout->addWidget(recoveryText);
    recoveryLayout->addWidget(recoveryRestoreBtn);
    recoveryLayout->addWidget(recoveryDismissBtn);
    recoveryBanner->setVisible(uiState.hasPendingRecovery);

    // 空画布极简暗室引导卡片（支持直接拖放节点/图片并转发给画布）
    auto *emptyOverlay = new StudioChrome::EmptyCanvasOverlay(flowPage);
    emptyOverlay->canAcceptDrop = [canvas](const QMimeData *mime) {
        return canvas->canAcceptExternalDrop(mime);
    };
    emptyOverlay->onForwardDrop = [canvas](const QMimeData *mime, const QPoint &parentPos) {
        canvas->handleExternalDrop(mime, canvas->mapFromParent(parentPos));
    };

    // 悬浮岛层置顶
    brandIsland->raise();
    actionsIsland->raise();
    libraryPanel->raise();
    canvasHud->raise();
    logDrawer->raise();
    recoveryBanner->raise();
    emptyOverlay->raise();

    previewTopLeft->raise();
    previewTopRight->raise();
    previewToolsIsland->raise();
    roiActionBar->raise();
    previewHud->raise();
    propertyPanel->raise();

    // ======================== 240Hz 弹簧抽屉与空间悬浮布局 ========================
    auto *sidebarAnim = new QVariantAnimation(&window);
    sidebarAnim->setDuration(260);
    sidebarAnim->setEasingCurve(StudioMotion::appleSpringCurve());

    auto *flowEnterAnim = new QVariantAnimation(&window);
    flowEnterAnim->setDuration(230);
    flowEnterAnim->setEasingCurve(StudioMotion::appleSpringCurve());

    uiState.layoutFlow = [=, &uiState] {
        if (uiState.shuttingDown) return;
        const QRect r = flowPage->rect();
        canvas->setGeometry(r);

        constexpr int margin = 16;
        const int liftY = qRound((1.0 - uiState.flowEnterProgress) * 12.0);
        brandIsland->adjustSize();
        brandIsland->move(margin, margin - liftY);

        actionsIsland->adjustSize();
        const int actionsX = qMax(brandIsland->geometry().right() + 10,
                                  r.width() - actionsIsland->width() - margin);
        actionsIsland->move(actionsX, margin - liftY);

        const int topOffset = margin + brandIsland->height() + 12;
        const int panelHeight = qMax(180, r.height() - topOffset - margin);
        const int hiddenX = -sidebarWidth - 20;
        const int currentSidebarX = qRound(hiddenX + (margin - hiddenX) * uiState.sidebarProgress);
        libraryPanel->setGeometry(currentSidebarX, topOffset, sidebarWidth, panelHeight);
        libraryPanel->setVisible(uiState.sidebarProgress > 0.01);

        // 根据左侧节点库实际占位，动态把底部 HUD 和空画布引导卡居中到可用画布区域并防越界
        const qreal leftOccupied = qMax<qreal>(0.0, (sidebarWidth + margin) * uiState.sidebarProgress);
        const qreal availW = qMax<qreal>(1.0, r.width() - leftOccupied);
        const qreal centerX = leftOccupied + availW / 2.0;

        canvasHud->adjustSize();
        const int hudX = qBound(qRound(leftOccupied) + 12,
                                qRound(centerX - canvasHud->width() / 2.0),
                                qMax(margin, r.width() - canvasHud->width() - margin));
        canvasHud->move(hudX, r.height() - canvasHud->height() - margin + liftY);

        if (uiState.logDrawerOpen) {
            const int drawerW = qBound(340, qRound(availW) - margin * 2, 620);
            const int drawerH = 228;
            const int drawerX = qBound(qRound(leftOccupied) + 12,
                                       qRound(centerX - drawerW / 2.0),
                                       qMax(margin, r.width() - drawerW - margin));
            const int drawerY = qMax(topOffset, canvasHud->y() - drawerH - 10);
            logDrawer->setGeometry(drawerX, drawerY, drawerW, drawerH);
        }
        logDrawer->setVisible(uiState.logDrawerOpen);

        if (uiState.hasPendingRecovery) {
            recoveryBanner->adjustSize();
            const int recX = qBound(qRound(leftOccupied) + 12,
                                    qRound(centerX - recoveryBanner->width() / 2.0),
                                    qMax(margin, r.width() - recoveryBanner->width() - margin));
            recoveryBanner->move(recX, topOffset);
        }
        recoveryBanner->setVisible(uiState.hasPendingRecovery);

        emptyOverlay->adjustSize();
        const int emptyX = qBound(qRound(leftOccupied) + 12,
                                  qRound(centerX - emptyOverlay->width() / 2.0),
                                  qMax(margin, r.width() - emptyOverlay->width() - margin));
        emptyOverlay->move(emptyX, qRound((r.height() - emptyOverlay->height()) / 2.0));
    };

    flowPage->onLayout = [&uiState] {
        if (uiState.layoutFlow) uiState.layoutFlow();
    };
    QObject::connect(sidebarAnim, &QVariantAnimation::valueChanged, &window,
                     [&uiState](const QVariant &v) {
                         uiState.sidebarProgress = v.toReal();
                         if (uiState.layoutFlow) uiState.layoutFlow();
                     });
    QObject::connect(flowEnterAnim, &QVariantAnimation::valueChanged, &window,
                     [&uiState](const QVariant &v) {
                         uiState.flowEnterProgress = v.toReal();
                         if (uiState.layoutFlow) uiState.layoutFlow();
                     });

    uiState.setSidebarOpen = [&uiState, hudSidebarBtn, sidebarAnim](bool open) {
        if (uiState.sidebarOpen == open) return;
        uiState.sidebarOpen = open;
        const QSignalBlocker blocker(hudSidebarBtn);
        hudSidebarBtn->setChecked(open);
        sidebarAnim->stop();
        sidebarAnim->setStartValue(uiState.sidebarProgress);
        sidebarAnim->setEndValue(open ? 1.0 : 0.0);
        sidebarAnim->start();
    };
    QObject::connect(collapseLibrary, &QPushButton::clicked, &window,
                     [&uiState] { uiState.setSidebarOpen(false); });
    QObject::connect(hudSidebarBtn, &QPushButton::toggled, &window,
                     [&uiState](bool checked) { uiState.setSidebarOpen(checked); });
    QObject::connect(hudZoomOut, &QPushButton::clicked, canvas, [canvas] { canvas->stepZoom(1.0 / 1.25); });
    QObject::connect(hudZoomIn, &QPushButton::clicked, canvas, [canvas] { canvas->stepZoom(1.25); });
    QObject::connect(hudZoomPercent, &QPushButton::clicked, canvas, &NodeCanvas::resetZoom);
    QObject::connect(hudFitBtn, &QPushButton::clicked, canvas, &NodeCanvas::fitAllNodes);
    QObject::connect(hudGridBtn, &QPushButton::toggled, canvas, &NodeCanvas::setGridVisible);

    canvas->onZoomChanged = [hudZoomPercent](qreal scale) {
        hudZoomPercent->setText(QStringLiteral("%1%").arg(qMax(1, qRound(scale * 100.0))));
    };
    canvas->onNodeCountChanged = [&uiState, emptyOverlay](size_t count) {
        if (!uiState.shuttingDown) emptyOverlay->setShown(count == 0);
    };

    // 预览页悬浮检查器抽屉与空间入场动画
    auto *inspectorAnim = new QVariantAnimation(&window);
    inspectorAnim->setDuration(260);
    inspectorAnim->setEasingCurve(StudioMotion::appleSpringCurve());

    auto *previewEnterAnim = new QVariantAnimation(&window);
    previewEnterAnim->setDuration(240);
    previewEnterAnim->setEasingCurve(StudioMotion::appleSpringCurve());

    uiState.layoutPreview = [=, &uiState] {
        if (uiState.shuttingDown) return;
        const QRect r = previewPage->rect();
        imagePreview->setGeometry(r);

        constexpr int margin = 16;
        const int liftY = qRound((1.0 - uiState.previewEnterProgress) * 14.0);

        previewTopRight->adjustSize();
        const int topRightX = qMax(margin, r.width() - previewTopRight->width() - margin);
        previewTopRight->move(topRightX, margin - liftY);

        // 动态限制左上节点信息最大宽度，防止与右上胶囊碰撞
        const int maxInfoWidth = qMax(140, topRightX - margin - 148);
        imageInfo->setMaximumWidth(maxInfoWidth);
        previewTopLeft->adjustSize();
        previewTopLeft->move(margin, margin - liftY);

        // 顶部左中右三段动态防碰撞布局：空间足够时居中同行，较窄时工具条下移一行居中
        previewToolsIsland->adjustSize();
        const int toolsW = previewToolsIsland->width();
        const int leftRightGap = topRightX - (margin + previewTopLeft->width());
        if (leftRightGap >= toolsW + 24) {
            const int toolsX = qBound(margin + previewTopLeft->width() + 12,
                                      qRound((r.width() - toolsW) / 2.0),
                                      topRightX - toolsW - 12);
            previewToolsIsland->move(toolsX, margin - liftY);
        } else {
            const int row2Y = margin + qMax(previewTopLeft->height(), previewTopRight->height()) + 8 - liftY;
            previewToolsIsland->move(qMax(margin, qRound((r.width() - toolsW) / 2.0)), row2Y);
        }

        const int headerBottom = qMax(previewTopLeft->geometry().bottom(),
                                      qMax(previewTopRight->geometry().bottom(),
                                           previewToolsIsland->geometry().bottom()));
        const int topOffset = headerBottom + 12;
        const int panelHeight = qMax(200, r.height() - topOffset - margin);
        const int hiddenX = r.width() + 20;
        const int shownX = r.width() - inspectorWidth - margin;
        const int currentX = qRound(hiddenX + (shownX - hiddenX) * uiState.inspectorProgress);
        propertyPanel->setGeometry(currentX, topOffset, inspectorWidth, panelHeight);
        propertyPanel->setVisible(uiState.inspectorProgress > 0.01);

        // 根据右侧抽屉可用空间自适应像素读数宽度，保证 1:1 / 适应 按钮永不被遮挡
        const qreal rightOccupied = qMax<qreal>(0.0, (inspectorWidth + margin) * uiState.inspectorProgress);
        const int availHudSpace = qMax(300, r.width() - qRound(rightOccupied) - margin * 2);
        pixelReadout->setFixedWidth(qBound(180, availHudSpace - 210, 296));
        previewHud->adjustSize();
        const qreal centerX = (r.width() - rightOccupied) / 2.0;
        const int maxHudX = qMax(margin, r.width() - qRound(rightOccupied) - previewHud->width() - margin);
        const int hudX = qBound(margin, qRound(centerX - previewHud->width() / 2.0), maxHudX);
        previewHud->move(hudX, r.height() - previewHud->height() - margin + liftY);

        if (roiActionBar->isVisible()) {
            roiActionBar->adjustSize();
            const int roiX = qBound(margin, qRound(centerX - roiActionBar->width() / 2.0),
                                    qMax(margin, r.width() - qRound(rightOccupied) - roiActionBar->width() - margin));
            roiActionBar->move(roiX, previewHud->y() - roiActionBar->height() - 10);
        }
    };

    previewPage->onLayout = [&uiState] {
        if (uiState.layoutPreview) uiState.layoutPreview();
    };
    QObject::connect(inspectorAnim, &QVariantAnimation::valueChanged, &window,
                     [&uiState](const QVariant &v) {
                         uiState.inspectorProgress = v.toReal();
                         if (uiState.layoutPreview) uiState.layoutPreview();
                     });
    QObject::connect(previewEnterAnim, &QVariantAnimation::valueChanged, &window,
                     [&uiState](const QVariant &v) {
                         uiState.previewEnterProgress = v.toReal();
                         if (uiState.layoutPreview) uiState.layoutPreview();
                     });

    uiState.syncInspector = [&uiState, toggleInspector, inspectorAnim](bool animate) {
        const bool shouldShow = uiState.inspectorAvailable && uiState.inspectorUserOpen;
        toggleInspector->setVisible(uiState.inspectorAvailable);
        const QSignalBlocker blocker(toggleInspector);
        toggleInspector->setChecked(shouldShow);
        inspectorAnim->stop();
        if (animate && !uiState.shuttingDown) {
            inspectorAnim->setStartValue(uiState.inspectorProgress);
            inspectorAnim->setEndValue(shouldShow ? 1.0 : 0.0);
            inspectorAnim->start();
        } else {
            uiState.inspectorProgress = shouldShow ? 1.0 : 0.0;
            if (uiState.layoutPreview) uiState.layoutPreview();
        }
    };
    QObject::connect(toggleInspector, &QPushButton::toggled, &window,
                     [&uiState](bool checked) {
                         uiState.inspectorUserOpen = checked;
                         uiState.syncInspector(true);
                     });

    canvas->onInspectorAvailabilityChanged = [&uiState, workspace, previewPage](bool available) {
        const bool changed = uiState.inspectorAvailable != available;
        uiState.inspectorAvailable = available;
        if (changed) uiState.syncInspector(workspace->currentWidget() == previewPage);
    };
    canvas->onPreviewInfoUpdated = [&uiState] {
        if (uiState.layoutPreview) uiState.layoutPreview();
    };
    canvas->onPreviewVisibilityChanged =
        [&uiState, previewEnterAnim, flowEnterAnim](bool enteringPreview) {
            if (uiState.shuttingDown) return;
            if (enteringPreview) {
                uiState.inspectorUserOpen = true;
                uiState.inspectorProgress = 0.0;
                uiState.previewEnterProgress = 0.0;
                if (uiState.layoutPreview) uiState.layoutPreview();
                previewEnterAnim->stop();
                previewEnterAnim->setStartValue(0.0);
                previewEnterAnim->setEndValue(1.0);
                previewEnterAnim->start();
                uiState.syncInspector(true);
            } else {
                uiState.flowEnterProgress = 0.0;
                if (uiState.layoutFlow) uiState.layoutFlow();
                flowEnterAnim->stop();
                flowEnterAnim->setStartValue(0.0);
                flowEnterAnim->setEndValue(1.0);
                flowEnterAnim->start();
            }
        };

    window.onLayout = [&uiState, &window, workspace, toast] {
        if (uiState.shuttingDown) return;
        workspace->setGeometry(window.rect());
        toast->reposition();
    };

    QObject::connect(returnButton, &QPushButton::clicked, canvas, &NodeCanvas::closePreview);
    auto *escapePreview = new QShortcut(QKeySequence(Qt::Key_Escape), previewPage);
    escapePreview->setContext(Qt::WidgetWithChildrenShortcut);
    QObject::connect(escapePreview, &QShortcut::activated, canvas, &NodeCanvas::closePreview);

    // 预览交互辅助：按住 Space 瞬时原图对比、通道切换与直方图、ROI 写回、测距、旁路/默认/预设
    auto *spaceFilter = new SpaceCompareFilter(&window);
    spaceFilter->previewPage = previewPage;
    spaceFilter->workspace = workspace;
    spaceFilter->preview = imagePreview;
    app.installEventFilter(spaceFilter);

    QObject::connect(chGroup, &QButtonGroup::idClicked, &window,
                     [imagePreview, histWidget, histStats](int id) {
                         const auto mode = static_cast<PreviewAnalytics::ChannelMode>(id);
                         imagePreview->setChannelMode(mode);
                         histWidget->setImage(imagePreview->image(), mode);
                         histStats->setText(histWidget->summaryText());
                     });

    imagePreview->onRoiSelected = [=, &uiState](const QRect &roi) {
        if (roi.isValid() && roi.width() > 0 && roi.height() > 0) {
            roiSummaryLabel->setText(QStringLiteral("ROI: X=%1, Y=%2, W=%3, H=%4")
                                         .arg(roi.x()).arg(roi.y())
                                         .arg(roi.width()).arg(roi.height()));
            roiActionBar->show();
            clearMeasureBtn->show();
        } else {
            roiActionBar->hide();
        }
        if (!uiState.shuttingDown && uiState.layoutPreview) uiState.layoutPreview();
    };
    imagePreview->onMeasurementChanged = [pixelReadout, clearMeasureBtn](const QString &msg) {
        if (!msg.isEmpty()) {
            pixelReadout->setText(msg);
            clearMeasureBtn->show();
        }
    };
    QObject::connect(roiClearBtn, &QPushButton::clicked, imagePreview, [imagePreview, clearMeasureBtn] {
        imagePreview->clearAnalyticsOverlay();
        clearMeasureBtn->hide();
    });
    QObject::connect(roiCopyBtn, &QPushButton::clicked, imagePreview, [imagePreview, toast] {
        const QRect r = imagePreview->selectedRoi();
        if (!r.isValid() || r.width() <= 0 || r.height() <= 0) return;
        const QString text = QStringLiteral("x=%1, x2=%2, y=%3, y2=%4 (w=%5, h=%6)")
                                 .arg(r.left()).arg(r.right() + 1)
                                 .arg(r.top()).arg(r.bottom() + 1)
                                 .arg(r.width()).arg(r.height());
        QApplication::clipboard()->setText(text);
        toast->showMessage(QStringLiteral("已复制 ROI 坐标"), QColor("#0A84FF"));
    });
    QObject::connect(roiWriteNodeBtn, &QPushButton::clicked, canvas, [canvas, imagePreview, toast] {
        const QRect r = imagePreview->selectedRoi();
        const auto nid = canvas->previewNodeId();
        if (nid == QtNodes::InvalidNodeId || !r.isValid() || r.width() <= 0 || r.height() <= 0) return;
        const QString msg = canvas->applyRoiRectToFlow(nid, r);
        if (!msg.isEmpty()) toast->showMessage(msg, QColor("#30D158"));
    });

    canvas->onPreviewImagesUpdated = [=, &graphModel, &uiState](const QImage &outImg, const QImage &inImg) {
        const auto nid = canvas->previewNodeId();
        const bool bypassed = (nid != QtNodes::InvalidNodeId) && graphModel.isNodeBypassed(nid);
        {
            const QSignalBlocker blocker(bypassBtn);
            bypassBtn->setChecked(bypassed);
            bypassBtn->setText(bypassed ? QStringLiteral("已旁路") : QStringLiteral("旁路"));
        }
        const bool canCompare = !inImg.isNull();
        modeSplitBtn->setEnabled(canCompare);
        if (!canCompare && modeSplitBtn->isChecked()) {
            modeBrowseBtn->setChecked(true);
            imagePreview->setToolMode(PreviewAnalytics::ToolMode::Browse);
        }
        histPanel->setVisible(!outImg.isNull());
        if (!outImg.isNull()) {
            histWidget->setImage(outImg, imagePreview->channelMode());
            histStats->setText(histWidget->summaryText());
        }
        if (!uiState.shuttingDown && uiState.layoutPreview) uiState.layoutPreview();
    };
    QObject::connect(&graphModel, &CatalogGraphModel::bypassChanged, &window,
                     [canvas, &graphModel, bypassBtn](QtNodes::NodeId nid, bool bypassed) {
                         if (nid == canvas->previewNodeId()) {
                             const QSignalBlocker blocker(bypassBtn);
                             bypassBtn->setChecked(bypassed);
                             bypassBtn->setText(bypassed ? QStringLiteral("已旁路") : QStringLiteral("旁路"));
                             canvas->refreshPreview();
                         }
                     });
    QObject::connect(bypassBtn, &QPushButton::toggled, canvas, [canvas, &graphModel](bool checked) {
        const auto nid = canvas->previewNodeId();
        if (nid == QtNodes::InvalidNodeId) return;
        graphModel.setNodeBypassed(nid, checked);
        if (canvas->onGraphMutated) canvas->onGraphMutated();
    });
    QObject::connect(resetParamBtn, &QPushButton::clicked, canvas, [canvas, toast] {
        const auto nid = canvas->previewNodeId();
        if (nid != QtNodes::InvalidNodeId && canvas->resetNodeToDefaults(nid)) {
            toast->showMessage(QStringLiteral("已恢复默认参数"), QColor("#0A84FF"));
        }
    });
    QObject::connect(presetMenu, &QMenu::aboutToShow, presetMenu,
                     [presetMenu, canvas, &graphModel, &stateStore, &window, toast] {
        presetMenu->clear();
        const auto nid = canvas->previewNodeId();
        if (nid == QtNodes::InvalidNodeId) return;
        const QString type = graphModel.nodeData(nid, QtNodes::NodeRole::Type).toString();
        auto *savePresetAct = presetMenu->addAction(QStringLiteral("保存当前参数为预设…"));
        QObject::connect(savePresetAct, &QAction::triggered, &window,
                         [nid, type, canvas, &graphModel, &stateStore, &window, toast] {
            bool ok = false;
            const QString name = QInputDialog::getText(&window, QStringLiteral("保存参数预设"),
                                                       QStringLiteral("预设名称："), QLineEdit::Normal,
                                                       {}, &ok).trimmed();
            if (!ok || name.isEmpty()) return;
            QJsonObject controls;
            auto *targetModel = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nid);
            if (canvas->activePropertyWidget()) {
                controls = WorkflowFiles::controlState(canvas->activePropertyWidget(), targetModel);
            } else {
                controls = WorkflowFiles::controlState(targetModel);
            }
            stateStore.savePreset(type, name, controls);
            toast->showMessage(QStringLiteral("已保存预设「%1」").arg(name), QColor("#30D158"));
        });
        const QStringList names = stateStore.presetNames(type);
        if (!names.isEmpty()) {
            presetMenu->addSeparator();
            for (const QString &name : names) {
                auto *applyAct = presetMenu->addAction(QStringLiteral("应用：%1").arg(name));
                QObject::connect(applyAct, &QAction::triggered, &window,
                                 [nid, type, name, canvas, &graphModel, &stateStore, toast] {
                    const QJsonObject controls = stateStore.loadPreset(type, name);
                    if (controls.isEmpty()) return;
                    auto *targetModel = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nid);
                    if (nid == canvas->previewNodeId() && canvas->activePropertyWidget()) {
                        WorkflowFiles::restoreControls(canvas->activePropertyWidget(), controls, targetModel);
                    } else {
                        WorkflowFiles::restoreControls(targetModel, controls);
                    }
                    if (canvas->onGraphMutated) canvas->onGraphMutated();
                    canvas->refreshPreview();
                    toast->showMessage(QStringLiteral("已应用预设「%1」").arg(name), QColor("#0A84FF"));
                });
            }
            presetMenu->addSeparator();
            auto *delMenu = presetMenu->addMenu(QStringLiteral("删除预设"));
            for (const QString &name : names) {
                auto *delAct = delMenu->addAction(name);
                QObject::connect(delAct, &QAction::triggered, &window, [type, name, &stateStore, toast] {
                    stateStore.deletePreset(type, name);
                    toast->showMessage(QStringLiteral("已删除预设「%1」").arg(name), QColor("#6E7482"));
                });
            }
        }
    });

    // 画布日志抽屉与快捷键帮助连接
    const auto openShortcutHelp = [shortcutHelp] {
        shortcutHelp->show();
        shortcutHelp->raise();
        shortcutHelp->activateWindow();
    };
    canvas->onShortcutHelpRequested = openShortcutHelp;
    QObject::connect(hudHelpBtn, &QPushButton::clicked, &window, openShortcutHelp);
    QObject::connect(showShortcutsAct, &QAction::triggered, &window, openShortcutHelp);
    QObject::connect(hudLogBtn, &QPushButton::toggled, &window,
                     [&uiState, logDrawer](bool checked) {
                         uiState.logDrawerOpen = checked;
                         if (checked) logDrawer->refresh();
                         if (uiState.layoutFlow) uiState.layoutFlow();
                     });
    logDrawer->onCloseRequested = [&uiState, hudLogBtn] {
        uiState.logDrawerOpen = false;
        const QSignalBlocker blocker(hudLogBtn);
        hudLogBtn->setChecked(false);
        if (uiState.layoutFlow) uiState.layoutFlow();
    };
    logDrawer->onNodeLocateRequested = [canvas, scene](qint64 rawId) {
        const auto nid = static_cast<QtNodes::NodeId>(rawId);
        if (auto *ngo = scene->nodeGraphicsObject(nid)) {
            canvas->returnToCanvas();
            scene->clearSelection();
            ngo->setSelected(true);
            canvas->centerOn(ngo);
        }
    };
    logStore.onChanged = [&uiState, logDrawer, hudLogBtn, &logStore] {
        if (uiState.shuttingDown) return;
        const int errs = logStore.errorCount();
        hudLogBtn->setText(errs > 0 ? QStringLiteral("日志 (%1)").arg(errs) : QStringLiteral("日志"));
        hudLogBtn->setStyleSheet(errs > 0 ? QStringLiteral("color: #C62828; font-weight: 600;") : QString());
        if (uiState.logDrawerOpen) logDrawer->refresh();
    };

    // 共享的流程保存/加载函数与最近文件列表、自动保存崩溃恢复
    QString workflowPath;
    const auto notify = [toast](const QString &text) {
        toast->showMessage(text, QColor("#30D158"));
    };
    const auto chooseSaveFile = [&window](const QString &title, const QString &filter,
                                          const QString &suffix, const QString &suggestion) {
        QFileDialog dialog(&window, title, QString(), filter);
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix(suffix);
        dialog.selectFile(suggestion);
        return dialog.exec() == QDialog::Accepted ? dialog.selectedFiles().value(0) : QString();
    };
    const auto refreshRecentMenu = [&stateStore, recentMenu](const std::function<void(const QString &)> &loader) {
        recentMenu->clear();
        const QStringList recents = stateStore.recentFiles();
        if (recents.isEmpty()) {
            auto *emptyAct = recentMenu->addAction(QStringLiteral("(暂无最近文件)"));
            emptyAct->setEnabled(false);
            return;
        }
        for (const QString &p : recents) {
            const QFileInfo fi(p);
            auto *act = recentMenu->addAction(QStringLiteral("%1  (%2)").arg(fi.fileName(), fi.path()));
            QObject::connect(act, &QAction::triggered, recentMenu, [p, loader] { loader(p); });
        }
        recentMenu->addSeparator();
        auto *clearAct = recentMenu->addAction(QStringLiteral("清空最近记录"));
        QObject::connect(clearAct, &QAction::triggered, recentMenu, [&stateStore, recentMenu] {
            stateStore.clearRecentFiles();
            recentMenu->clear();
            auto *emptyAct = recentMenu->addAction(QStringLiteral("(暂无最近文件)"));
            emptyAct->setEnabled(false);
        });
    };
    const auto applyFlowDocument = [&](const QJsonObject &document, const QString &pathLabel,
                                       bool interactive, QString &errorOut) -> bool {
        bool hasYoloModel = false;
        const auto contents = document["graph"].toObject();
        const auto groups = document["groups"].toArray();
        CatalogGraphModel staged(catalog, true);
        if (!restoreWorkflowGraph(staged, contents, catalog, &hasYoloModel)
            || !document["groups"].isArray() || !validateWorkflowGroups(groups, staged)) {
            errorOut = QStringLiteral("工程中有无法恢复的节点、位置、分组或连接。");
            return false;
        }
        if (interactive) {
            if (hasYoloModel
                && QMessageBox::warning(
                       &window, QStringLiteral("工程包含 YOLO 权重"),
                       QStringLiteral("打开后可能加载并运行引用的模型。只打开你信任的工程和权重。"),
                       QMessageBox::Open | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Open) {
                return false;
            }
            if (!graphModel.allNodeIds().empty()
                && QMessageBox::question(&window, QStringLiteral("打开流程"),
                                         QStringLiteral("打开会替换当前画布。确定继续？"),
                                         QMessageBox::Open | QMessageBox::Cancel,
                                         QMessageBox::Cancel) != QMessageBox::Open) {
                return false;
            }
        }
        canvas->returnToCanvas();
        scene->clearScene();
        scene->undoStack().clear();
        if (!restoreWorkflowGraph(graphModel, contents, catalog, nullptr)) {
            errorOut = QStringLiteral("工程连接未能完整恢复。");
            return false;
        }
        restoreWorkflowGroups(*scene, groups);
        for (const auto &entry : contents["nodes"].toArray()) {
            const auto node = entry.toObject();
            auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(
                WorkflowFiles::readId(node["id"]));
            WorkflowFiles::restoreMedia(model, node["media"].toObject());
        }
        const auto view = document["view"].toObject();
        const double zoom = view["zoom"].toDouble(1.0);
        const QPointF center(view["x"].toDouble(), view["y"].toDouble());
        canvas->setTransform(QTransform::fromScale(zoom, zoom));
        QRectF canvasArea = canvas->sceneRect();
        canvasArea.moveCenter(center);
        canvas->setSceneRect(canvasArea);
        canvas->centerOn(center);
        if (canvas->onZoomChanged) canvas->onZoomChanged(zoom);
        emptyOverlay->setShown(graphModel.allNodeIds().empty());
        if (!pathLabel.isEmpty()) {
            workflowPath = pathLabel;
            window.setWindowTitle(QStringLiteral("%1 | VisionMaster Personal").arg(QFileInfo(pathLabel).fileName()));
        }
        return true;
    };
    const auto loadFlowFromPath = [&](const QString &path, bool interactive, QString &errorOut) -> bool {
        QJsonObject document;
        errorOut = WorkflowFiles::read(path, document);
        if (!errorOut.isEmpty()) return false;
        if (!applyFlowDocument(document, path, interactive, errorOut)) return false;
        stateStore.addRecentFile(path);
        return true;
    };
    const auto saveFlowToPath = [&](const QString &path, QString &errorOut, bool returnToFlow = true) -> bool {
        if (returnToFlow) {
            canvas->returnToCanvas();
        }
        errorOut = WorkflowFiles::save(
            path, WorkflowFiles::capture(graphModel, *canvas, *scene, graphModel.bypassedNodeIds()));
        if (!errorOut.isEmpty()) {
            return false;
        }
        if (returnToFlow) {
            workflowPath = path;
            window.setWindowTitle(QStringLiteral("%1 | VisionMaster Personal").arg(QFileInfo(path).fileName()));
            stateStore.addRecentFile(path);
        }
        return true;
    };
    const auto openRecentPath = [&](const QString &p) {
        QString err;
        if (!loadFlowFromPath(p, true, err)) {
            if (!err.isEmpty()) QMessageBox::warning(&window, QStringLiteral("打开失败"), err);
        } else {
            notify(QStringLiteral("已打开流程"));
        }
    };
    refreshRecentMenu(openRecentPath);
    QObject::connect(workflowMenu, &QMenu::aboutToShow, &window, [&] {
        refreshRecentMenu(openRecentPath);
    });

    auto *autoSaveDebounce = new QTimer(&window);
    autoSaveDebounce->setSingleShot(true);
    autoSaveDebounce->setInterval(2000);
    const auto writeSnapshot = [&] {
        if (uiState.shuttingDown) return;
        stateStore.writeRecoverySnapshot(
            WorkflowFiles::capture(graphModel, *canvas, *scene, graphModel.bypassedNodeIds()));
    };
    QObject::connect(autoSaveDebounce, &QTimer::timeout, &window, writeSnapshot);
    auto *autoSavePeriodic = new QTimer(&window);
    autoSavePeriodic->setInterval(25000);
    QObject::connect(autoSavePeriodic, &QTimer::timeout, &window, writeSnapshot);
    autoSavePeriodic->start();
    canvas->onGraphMutated = [autoSaveDebounce] { autoSaveDebounce->start(); };

    QObject::connect(recoveryRestoreBtn, &QPushButton::clicked, &window, [&] {
        const QJsonObject snap = stateStore.readRecoverySnapshot();
        QString err;
        if (!snap.isEmpty() && applyFlowDocument(snap, {}, false, err)) {
            notify(QStringLiteral("已恢复上次会话"));
        } else if (!err.isEmpty()) {
            QMessageBox::warning(&window, QStringLiteral("恢复失败"), err);
        }
        uiState.hasPendingRecovery = false;
        if (uiState.layoutFlow) uiState.layoutFlow();
    });
    QObject::connect(recoveryDismissBtn, &QPushButton::clicked, &window, [&] {
        uiState.hasPendingRecovery = false;
        stateStore.clearRecoveryState();
        stateStore.markSessionActive();
        if (uiState.layoutFlow) uiState.layoutFlow();
    });
    stateStore.markSessionActive();
    // ======================== 本地 AI 调试、查看与编辑接口 ========================
    auto *aiServer = new AiDebug::Server(&window);
    aiServer->start([&uiState, &window, &catalog, &graphModel, aiServer, scene, canvas,
                     workspace, previewPage, emptyOverlay, &logStore,
                     &loadFlowFromPath, &saveFlowToPath](const AiDebug::Request &req) -> AiDebug::Response {
        if (uiState.shuttingDown) {
            return AiDebug::Response::error(503, QStringLiteral("程序正在关闭"));
        }

        // 1. 健康检查与发现
        if (req.method == QStringLiteral("GET") && req.path == QStringLiteral("/api/health")) {
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("ok"), true},
                {QStringLiteral("pid"), static_cast<qint64>(QCoreApplication::applicationPid())},
                {QStringLiteral("port"), static_cast<int>(aiServer->port())},
                {QStringLiteral("discoveryFile"), aiServer->discoveryPath()}
            });
        }

        // 2. 节点目录
        if (req.method == QStringLiteral("GET") && req.path == QStringLiteral("/api/catalog")) {
            QJsonArray items;
            for (const auto &[category, ids] : catalog.groups) {
                for (const auto &id : ids) {
                    items.append(QJsonObject{
                        {QStringLiteral("type"), id},
                        {QStringLiteral("title"), catalog.title(id)},
                        {QStringLiteral("category"), category},
                        {QStringLiteral("aliases"), catalog.aliases(id)}
                    });
                }
            }
            return AiDebug::Response::json(QJsonObject{{QStringLiteral("nodes"), items}});
        }

        // 3. 完整工作台状态（流程、节点、参数、端口、报错与结果）
        if (req.method == QStringLiteral("GET") && req.path == QStringLiteral("/api/state")) {
            QJsonArray nodesArr;
            QJsonArray connsArr;
            QSet<QString> seenConns;
            for (const QtNodes::NodeId nodeId : graphModel.allNodeIds()) {
                auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
                if (!model) continue;
                const QPointF pos = graphModel.nodeData(nodeId, QtNodes::NodeRole::Position).toPointF();
                auto valState = model->validationState();
                QString valStr = QStringLiteral("valid");
                if (valState._state == QtNodes::NodeValidationState::State::Error
                    || model->property("vm_hasError").toBool()) {
                    valStr = QStringLiteral("error");
                } else if (valState._state == QtNodes::NodeValidationState::State::Warning) {
                    valStr = QStringLiteral("warning");
                }

                QJsonArray inPorts;
                const auto inCount = graphModel.nodeData(nodeId, QtNodes::NodeRole::InPortCount).toUInt();
                for (QtNodes::PortIndex p = 0; p < inCount; ++p) {
                    inPorts.append(QJsonObject{
                        {QStringLiteral("index"), static_cast<int>(p)},
                        {QStringLiteral("caption"), model->portCaption(QtNodes::PortType::In, p)},
                        {QStringLiteral("dataType"), model->dataType(QtNodes::PortType::In, p).id}
                    });
                }
                QJsonArray outPorts;
                const auto outCount = graphModel.nodeData(nodeId, QtNodes::NodeRole::OutPortCount).toUInt();
                for (QtNodes::PortIndex p = 0; p < outCount; ++p) {
                    QJsonObject po{
                        {QStringLiteral("index"), static_cast<int>(p)},
                        {QStringLiteral("caption"), model->portCaption(QtNodes::PortType::Out, p)},
                        {QStringLiteral("dataType"), model->dataType(QtNodes::PortType::Out, p).id}
                    };
                    const auto outData =
                        graphModel.portData(nodeId, QtNodes::PortType::Out, p, QtNodes::PortRole::Data)
                            .value<std::shared_ptr<QtNodes::NodeData>>();
                    const QImage img = aiImageFromData(outData);
                    if (!img.isNull()) {
                        po[QStringLiteral("hasImage")] = true;
                        po[QStringLiteral("width")] = img.width();
                        po[QStringLiteral("height")] = img.height();
                    } else {
                        const QString textVal = NodeCanvas::nodeOutputText(outData);
                        if (!textVal.isEmpty()) po[QStringLiteral("value")] = textVal;
                    }
                    outPorts.append(po);

                    for (const auto &c : graphModel.connections(nodeId, QtNodes::PortType::Out, p)) {
                        const QString key = QStringLiteral("%1:%2->%3:%4")
                                                .arg(c.outNodeId).arg(c.outPortIndex)
                                                .arg(c.inNodeId).arg(c.inPortIndex);
                        if (!seenConns.contains(key)) {
                            seenConns.insert(key);
                            connsArr.append(QJsonObject{
                                {QStringLiteral("outNodeId"), static_cast<qint64>(c.outNodeId)},
                                {QStringLiteral("outPortIndex"), static_cast<int>(c.outPortIndex)},
                                {QStringLiteral("inNodeId"), static_cast<qint64>(c.inNodeId)},
                                {QStringLiteral("inPortIndex"), static_cast<int>(c.inPortIndex)}
                            });
                        }
                    }
                }

                const auto *ngo = scene->nodeGraphicsObject(nodeId);
                const QString statusTxt = NodeCanvas::nodeStatusText(model);
                nodesArr.append(QJsonObject{
                    {QStringLiteral("id"), static_cast<qint64>(nodeId)},
                    {QStringLiteral("type"), graphModel.nodeData(nodeId, QtNodes::NodeRole::Type).toString()},
                    {QStringLiteral("caption"), graphModel.nodeData(nodeId, QtNodes::NodeRole::Caption).toString()},
                    {QStringLiteral("x"), pos.x()},
                    {QStringLiteral("y"), pos.y()},
                    {QStringLiteral("selected"), ngo && ngo->isSelected()},
                    {QStringLiteral("validationState"), valStr},
                    {QStringLiteral("validationMessage"), valState.message().isEmpty() ? statusTxt : valState.message()},
                    {QStringLiteral("statusText"), statusTxt},
                    {QStringLiteral("elapsedMs"), graphModel.nodeElapsedMs(nodeId)},
                    {QStringLiteral("bypassed"), graphModel.isNodeBypassed(nodeId)},
                    {QStringLiteral("inPorts"), inPorts},
                    {QStringLiteral("outPorts"), outPorts},
                    {QStringLiteral("controls"), aiDescribeControls(canvas, nodeId, model)},
                    {QStringLiteral("media"), WorkflowFiles::mediaState(model)}
                });
            }

            const QPointF center = canvas->mapToScene(canvas->viewport()->rect().center());
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("page"), workspace->currentWidget() == previewPage
                                             ? QStringLiteral("preview")
                                             : QStringLiteral("canvas")},
                {QStringLiteral("previewNodeId"),
                 canvas->previewNodeId() == QtNodes::InvalidNodeId
                     ? QJsonValue()
                     : QJsonValue(static_cast<qint64>(canvas->previewNodeId()))},
                {QStringLiteral("view"), QJsonObject{
                    {QStringLiteral("zoom"), canvas->transform().m11()},
                    {QStringLiteral("centerX"), center.x()},
                    {QStringLiteral("centerY"), center.y()}
                }},
                {QStringLiteral("nodes"), nodesArr},
                {QStringLiteral("connections"), connsArr}
            });
        }

        // 4. 窗口实时截图（含 OpenGL 画布 + 悬浮岛合成）
        if (req.method == QStringLiteral("GET") && req.path == QStringLiteral("/api/ui/screenshot")) {
            return AiDebug::Response::png(AiDebug::captureWindowImage(&window));
        }

        const auto extractNodeActionId = [&](const QString &suffix, QtNodes::NodeId &outId) -> bool {
            const QString prefix = QStringLiteral("/api/nodes/");
            if (!req.path.startsWith(prefix) || !req.path.endsWith(suffix)
                || req.path.size() <= prefix.size() + suffix.size()) {
                return false;
            }
            const QString idPart = req.path.mid(prefix.size(), req.path.size() - prefix.size() - suffix.size());
            bool ok = false;
            const auto parsed = static_cast<QtNodes::NodeId>(idPart.toUInt(&ok));
            if (!ok) return false;
            outId = parsed;
            return true;
        };

        // 5. 获取任意节点的输出/输入图像
        if (req.method == QStringLiteral("GET")
            && req.path.startsWith(QStringLiteral("/api/nodes/"))
            && req.path.endsWith(QStringLiteral("/image"))) {
            QtNodes::NodeId nodeId = QtNodes::InvalidNodeId;
            if (!extractNodeActionId(QStringLiteral("/image"), nodeId) || !graphModel.nodeExists(nodeId)) {
                return AiDebug::Response::error(404, QStringLiteral("节点不存在"));
            }
            const QString kindRaw = req.query.queryItemValue(QStringLiteral("kind"));
            const QString kind = kindRaw.isEmpty() ? QStringLiteral("out") : kindRaw;
            if (kind != QStringLiteral("out") && kind != QStringLiteral("in")) {
                return AiDebug::Response::error(400, QStringLiteral("kind 仅支持 out 或 in"));
            }
            QtNodes::PortIndex port = 0;
            if (const QString portStr = req.query.queryItemValue(QStringLiteral("port")); !portStr.isEmpty()) {
                bool portOk = false;
                const uint parsedPort = portStr.toUInt(&portOk);
                if (!portOk) {
                    return AiDebug::Response::error(400, QStringLiteral("无效端口索引 port"));
                }
                port = static_cast<QtNodes::PortIndex>(parsedPort);
            }
            const QImage img = aiExtractNodeImage(graphModel, nodeId, kind, port);
            if (img.isNull()) {
                auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
                const QString msg = model ? model->validationState().message() : QString();
                return AiDebug::Response::error(
                    404, msg.isEmpty() ? QStringLiteral("该节点端口当前无图像") : msg);
            }
            return AiDebug::Response::png(img);
        }

        // 6. 清空画布 / 保存与加载流程 / 日志查询
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/flow/clear")) {
            canvas->closePreview();
            scene->clearScene();
            scene->undoStack().clear();
            emptyOverlay->setShown(true);
            return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
        }
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/flow/save")) {
            const QString path = req.jsonBody()[QStringLiteral("path")].toString().trimmed();
            if (path.isEmpty()) {
                return AiDebug::Response::error(400, QStringLiteral("缺少参数 path"));
            }
            QString err;
            if (!saveFlowToPath(path, err, false)) {
                return AiDebug::Response::error(400, err);
            }
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("ok"), true},
                {QStringLiteral("path"), path}
            });
        }
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/flow/load")) {
            const QString path = req.jsonBody()[QStringLiteral("path")].toString().trimmed();
            if (path.isEmpty()) {
                return AiDebug::Response::error(400, QStringLiteral("缺少参数 path"));
            }
            QString err;
            if (!loadFlowFromPath(path, false, err)) {
                return AiDebug::Response::error(400, err);
            }
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("ok"), true},
                {QStringLiteral("path"), path},
                {QStringLiteral("nodeCount"), static_cast<qint64>(graphModel.allNodeIds().size())}
            });
        }
        if (req.method == QStringLiteral("GET") && req.path == QStringLiteral("/api/logs")) {
            const QString level = req.query.queryItemValue(QStringLiteral("level"));
            static const QSet<QString> allowedLevels = {
                QString(), QStringLiteral("all"), QStringLiteral("ok"),
                QStringLiteral("info"), QStringLiteral("warning"),
                QStringLiteral("error"), QStringLiteral("bypass")
            };
            if (!allowedLevels.contains(level)) {
                return AiDebug::Response::error(400, QStringLiteral("不支持的 level 过滤值: %1").arg(level));
            }
            int limit = 100;
            if (const QString limitStr = req.query.queryItemValue(QStringLiteral("limit")); !limitStr.isEmpty()) {
                bool okLimit = false;
                const int parsed = limitStr.toInt(&okLimit);
                if (!okLimit || parsed < 1 || parsed > 400) {
                    return AiDebug::Response::error(400, QStringLiteral("limit 必须为 1..400 之间的整数"));
                }
                limit = parsed;
            }
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("ok"), true},
                {QStringLiteral("errorCount"), logStore.errorCount()},
                {QStringLiteral("logs"), logStore.queryJson(level.isEmpty() ? QStringLiteral("all") : level, limit)}
            });
        }
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/logs/clear")) {
            logStore.clear();
            return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
        }

        // 7. 创建节点（可附带坐标与图片/视频路径）
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/nodes")) {
            const auto body = req.jsonBody();
            const QString type = body[QStringLiteral("type")].toString();
            if (catalog.registry->registeredModelCreators().count(type) == 0) {
                return AiDebug::Response::error(400, QStringLiteral("未知节点类型: %1").arg(type));
            }
            const bool hasPos = body[QStringLiteral("x")].isDouble() || body[QStringLiteral("y")].isDouble();
            const qreal px = body[QStringLiteral("x")].toDouble(0.0);
            const qreal py = body[QStringLiteral("y")].toDouble(0.0);
            if (hasPos && (!aiValidCoord(px) || !aiValidCoord(py))) {
                return AiDebug::Response::error(400, QStringLiteral("节点坐标超出有效范围"));
            }
            const QString imgPath = body[QStringLiteral("imagePath")].toString();
            if (!imgPath.isEmpty() && !QFileInfo::exists(imgPath)) {
                return AiDebug::Response::error(400, QStringLiteral("图片文件不存在: %1").arg(imgPath));
            }
            const QString vidPath = body[QStringLiteral("videoPath")].toString();
            if (!vidPath.isEmpty() && !QFileInfo::exists(vidPath)) {
                return AiDebug::Response::error(400, QStringLiteral("视频文件不存在: %1").arg(vidPath));
            }
            const QtNodes::NodeId nodeId = graphModel.addNode(type);
            if (hasPos) {
                graphModel.setNodeData(nodeId, QtNodes::NodeRole::Position, QPointF(px, py));
            }
            auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
            if (!imgPath.isEmpty()) {
                if (auto *picture = dynamic_cast<PictureNode *>(model)) {
                    picture->loadImageFile(imgPath);
                }
            }
            if (!vidPath.isEmpty()) {
                if (auto *video = dynamic_cast<VideoNode *>(model)) {
                    video->loadVideoFile(vidPath);
                }
            }
            if (body[QStringLiteral("controls")].isObject() && model) {
                aiApplyControlsToNode(canvas, nodeId, model, body[QStringLiteral("controls")].toObject());
            }
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("ok"), true},
                {QStringLiteral("id"), static_cast<qint64>(nodeId)},
                {QStringLiteral("type"), type}
            });
        }

        // 8. 旁路切换、恢复默认参数、修改或删除单个节点
        if (req.method == QStringLiteral("POST")
            && req.path.startsWith(QStringLiteral("/api/nodes/"))
            && req.path.endsWith(QStringLiteral("/bypass"))) {
            QtNodes::NodeId nodeId = QtNodes::InvalidNodeId;
            if (!extractNodeActionId(QStringLiteral("/bypass"), nodeId) || !graphModel.nodeExists(nodeId)) {
                return AiDebug::Response::error(404, QStringLiteral("节点不存在"));
            }
            const auto body = req.jsonBody();
            if (body.contains(QStringLiteral("bypassed")) && !body[QStringLiteral("bypassed")].isBool()) {
                return AiDebug::Response::error(400, QStringLiteral("bypassed 必须为布尔值"));
            }
            const bool nextState = body.contains(QStringLiteral("bypassed"))
                ? body[QStringLiteral("bypassed")].toBool()
                : !graphModel.isNodeBypassed(nodeId);
            graphModel.setNodeBypassed(nodeId, nextState);
            if (canvas->onGraphMutated) canvas->onGraphMutated();
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("ok"), true},
                {QStringLiteral("id"), static_cast<qint64>(nodeId)},
                {QStringLiteral("bypassed"), graphModel.isNodeBypassed(nodeId)}
            });
        }
        if (req.method == QStringLiteral("POST")
            && req.path.startsWith(QStringLiteral("/api/nodes/"))
            && req.path.endsWith(QStringLiteral("/reset"))) {
            QtNodes::NodeId nodeId = QtNodes::InvalidNodeId;
            if (!extractNodeActionId(QStringLiteral("/reset"), nodeId) || !graphModel.nodeExists(nodeId)) {
                return AiDebug::Response::error(404, QStringLiteral("节点不存在"));
            }
            const bool resetOk = canvas->resetNodeToDefaults(nodeId);
            auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
            return AiDebug::Response::json(QJsonObject{
                {QStringLiteral("ok"), resetOk},
                {QStringLiteral("id"), static_cast<qint64>(nodeId)},
                {QStringLiteral("controls"), model ? aiDescribeControls(canvas, nodeId, model) : QJsonArray{}}
            });
        }
        if (req.path.startsWith(QStringLiteral("/api/nodes/"))) {
            const QString idPart = req.path.mid(11);
            bool ok = false;
            const auto nodeId = static_cast<QtNodes::NodeId>(idPart.toUInt(&ok));
            if (!ok || !graphModel.nodeExists(nodeId)) {
                return AiDebug::Response::error(404, QStringLiteral("节点不存在"));
            }
            if (req.method == QStringLiteral("DELETE")) {
                graphModel.deleteNode(nodeId);
                return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
            }
            if (req.method == QStringLiteral("PATCH")) {
                const auto body = req.jsonBody();
                auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(nodeId);
                if (body[QStringLiteral("x")].isDouble() || body[QStringLiteral("y")].isDouble()) {
                    const QPointF cur = graphModel.nodeData(nodeId, QtNodes::NodeRole::Position).toPointF();
                    const qreal nx = body[QStringLiteral("x")].toDouble(cur.x());
                    const qreal ny = body[QStringLiteral("y")].toDouble(cur.y());
                    if (!aiValidCoord(nx) || !aiValidCoord(ny)) {
                        return AiDebug::Response::error(400, QStringLiteral("节点坐标超出有效范围"));
                    }
                    graphModel.setNodeData(nodeId, QtNodes::NodeRole::Position, QPointF(nx, ny));
                }
                if (const QString imgPath = body[QStringLiteral("imagePath")].toString(); !imgPath.isEmpty()) {
                    if (!QFileInfo::exists(imgPath)) {
                        return AiDebug::Response::error(400, QStringLiteral("图片文件不存在: %1").arg(imgPath));
                    }
                    if (auto *picture = dynamic_cast<PictureNode *>(model)) {
                        picture->loadImageFile(imgPath);
                    }
                }
                if (const QString vidPath = body[QStringLiteral("videoPath")].toString(); !vidPath.isEmpty()) {
                    if (!QFileInfo::exists(vidPath)) {
                        return AiDebug::Response::error(400, QStringLiteral("视频文件不存在: %1").arg(vidPath));
                    }
                    if (auto *video = dynamic_cast<VideoNode *>(model)) {
                        video->loadVideoFile(vidPath);
                    }
                }
                if (body[QStringLiteral("controls")].isObject() && model) {
                    aiApplyControlsToNode(canvas, nodeId, model, body[QStringLiteral("controls")].toObject());
                }
                return AiDebug::Response::json(QJsonObject{
                    {QStringLiteral("ok"), true},
                    {QStringLiteral("controls"), model ? aiDescribeControls(canvas, nodeId, model) : QJsonArray{}}
                });
            }
        }

        // 9. 建立或断开连接（严格校验节点与端口边界，防越界打入节点 dataType）
        if (req.path == QStringLiteral("/api/connections")) {
            const auto body = req.jsonBody();
            const qint64 outIdRaw = body[QStringLiteral("outNodeId")].toInteger(-1);
            const qint64 inIdRaw = body[QStringLiteral("inNodeId")].toInteger(-1);
            const qint64 outPortRaw = body[QStringLiteral("outPortIndex")].toInteger(0);
            const qint64 inPortRaw = body[QStringLiteral("inPortIndex")].toInteger(0);
            if (outIdRaw < 0 || inIdRaw < 0 || outPortRaw < 0 || inPortRaw < 0) {
                return AiDebug::Response::error(400, QStringLiteral("节点 ID 或端口索引不可为负数"));
            }
            const QtNodes::ConnectionId conn{
                static_cast<QtNodes::NodeId>(outIdRaw),
                static_cast<QtNodes::PortIndex>(outPortRaw),
                static_cast<QtNodes::NodeId>(inIdRaw),
                static_cast<QtNodes::PortIndex>(inPortRaw)
            };
            if (!graphModel.nodeExists(conn.outNodeId) || !graphModel.nodeExists(conn.inNodeId)) {
                return AiDebug::Response::error(400, QStringLiteral("源节点或目标节点不存在"));
            }
            const auto outCount = graphModel.nodeData(conn.outNodeId, QtNodes::NodeRole::OutPortCount).toUInt();
            const auto inCount = graphModel.nodeData(conn.inNodeId, QtNodes::NodeRole::InPortCount).toUInt();
            if (conn.outPortIndex >= outCount || conn.inPortIndex >= inCount) {
                return AiDebug::Response::error(400, QStringLiteral("端口索引越界"));
            }
            if (req.method == QStringLiteral("POST")) {
                if (graphModel.connectionExists(conn) || !graphModel.connectionPossible(conn)) {
                    return AiDebug::Response::error(400, QStringLiteral("端口类型不兼容或已占用，无法连接"));
                }
                graphModel.addConnection(conn);
                return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
            }
            if (req.method == QStringLiteral("DELETE")) {
                if (!graphModel.connectionExists(conn)) {
                    return AiDebug::Response::error(404, QStringLiteral("连接不存在"));
                }
                graphModel.deleteConnection(conn);
                return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
            }
        }

        // 10. 切换预览页 / 关闭预览 / 适应画布
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/preview/close")) {
            canvas->closePreview();
            return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
        }
        if (req.method == QStringLiteral("POST") && req.path.startsWith(QStringLiteral("/api/preview/"))) {
            bool ok = false;
            const auto nodeId = static_cast<QtNodes::NodeId>(req.path.mid(13).toUInt(&ok));
            if (!ok || !graphModel.nodeExists(nodeId)) {
                return AiDebug::Response::error(404, QStringLiteral("节点不存在"));
            }
            canvas->openPreview(nodeId);
            return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
        }
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/view/fit")) {
            canvas->fitAllNodes();
            return AiDebug::Response::json(QJsonObject{{QStringLiteral("ok"), true}});
        }

        return AiDebug::Response::error(404, QStringLiteral("未找到接口: %1 %2").arg(req.method, req.path));
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &window, [=, &uiState, &window, &stateStore, &logStore] {
        uiState.shuttingDown = true;
        autoSaveDebounce->stop();
        autoSavePeriodic->stop();
        stateStore.saveWindowGeometry(&window);
        stateStore.clearRecoveryState();
        logStore.onChanged = nullptr;
        aiServer->stop();
        sidebarAnim->stop();
        flowEnterAnim->stop();
        inspectorAnim->stop();
        previewEnterAnim->stop();
        toast->stopAnimations();
        emptyOverlay->stopAnimations();
        imagePreview->stopAnimations();
        inputPreview->stopAnimations();
        imagePreview->onZoomChanged = nullptr;
        imagePreview->onPixelCopied = nullptr;
        imagePreview->onRoiSelected = nullptr;
        imagePreview->onMeasurementChanged = nullptr;
        canvas->onNodeCountChanged = nullptr;
        canvas->onZoomChanged = nullptr;
        canvas->onPreviewVisibilityChanged = nullptr;
        canvas->onInspectorAvailabilityChanged = nullptr;
        canvas->onPreviewInfoUpdated = nullptr;
        canvas->onPreviewImagesUpdated = nullptr;
        canvas->onShortcutHelpRequested = nullptr;
        canvas->onGraphMutated = nullptr;
        flowPage->onLayout = nullptr;
        previewPage->onLayout = nullptr;
        window.onLayout = nullptr;
        canvas->prepareForShutdown();
        scene->clearScene();
        PythonWorkerPool::instance().shutdown();
    });

    QObject::connect(saveTemplate, &QAction::triggered, &window, [&] {
        const auto document = WorkflowTemplates::capture(graphModel, *canvas, *scene);
        if (document.isEmpty()) {
            QMessageBox::information(&window, QStringLiteral("保存模板"),
                                     QStringLiteral("请先选择要保存的节点。"));
            return;
        }
        const QString path = chooseSaveFile(QStringLiteral("保存模板"),
                                            QStringLiteral("VisionMaster 模板 (*.vmtemplate)"),
                                            QStringLiteral("vmtemplate"), QStringLiteral("节点模板"));
        if (path.isEmpty()) return;
        const QString error = WorkflowFiles::save(path, document);
        if (error.isEmpty()) notify(QStringLiteral("已保存模板"));
        else QMessageBox::warning(&window, QStringLiteral("保存模板失败"), error);
    });
    QObject::connect(insertTemplate, &QAction::triggered, &window, [&] {
        const QString path = QFileDialog::getOpenFileName(
            &window, QStringLiteral("插入模板"), {}, QStringLiteral("VisionMaster 模板 (*.vmtemplate)"));
        if (path.isEmpty()) return;
        QJsonObject document;
        QString error = WorkflowFiles::read(path, document);
        if (error.isEmpty()) {
            const QPointF center = canvas->mapToScene(canvas->viewport()->rect().center());
            error = WorkflowTemplates::insert(document, graphModel, *scene, catalog, center);
            if (error.isEmpty()) canvas->returnToCanvas();
        }
        if (error.isEmpty()) notify(QStringLiteral("已插入模板"));
        else QMessageBox::warning(&window, QStringLiteral("插入模板失败"), error);
    });
    QObject::connect(batchProcess, &QAction::triggered, &window, [&] {
        const QString eligibility = WorkflowBatch::eligibility(graphModel);
        if (!eligibility.isEmpty()) {
            QMessageBox::information(&window, QStringLiteral("批量处理"), eligibility);
            return;
        }
        const auto outputs = WorkflowBatch::outputs(graphModel);
        QStringList labels;
        for (const auto &output : outputs) labels.append(output.label);
        if (labels.isEmpty()) {
            QMessageBox::information(&window, QStringLiteral("批量处理"),
                                     QStringLiteral("当前流程没有可批量导出的图像输出。"));
            return;
        }
        bool accepted = false;
        const QString label = QInputDialog::getItem(&window, QStringLiteral("批量处理"),
                                                    QStringLiteral("导出图像输出"), labels, 0,
                                                    false, &accepted);
        if (!accepted) return;
        const QString source = QFileDialog::getExistingDirectory(&window, QStringLiteral("选择图片文件夹"));
        if (source.isEmpty()) return;
        const QString destination =
            QFileDialog::getExistingDirectory(&window, QStringLiteral("选择导出文件夹"));
        if (destination.isEmpty()) return;
        canvas->returnToCanvas();
        const auto graph = WorkflowFiles::capture(graphModel, *canvas, *scene)["graph"].toObject();
        const auto result = WorkflowBatch::run(&window, catalog, graph,
                                               outputs.at(labels.indexOf(label)), source, destination);
        if (!result.error.isEmpty()) {
            QMessageBox::warning(&window, QStringLiteral("批量处理失败"), result.error);
            return;
        }
        QMessageBox report(&window);
        report.setWindowTitle(QStringLiteral("批量处理"));
        report.setIcon(result.failures.isEmpty() ? QMessageBox::Information : QMessageBox::Warning);
        report.setText(QStringLiteral("%1。已导出 %2 张，失败 %3 张。")
                           .arg(result.cancelled ? QStringLiteral("已取消") : QStringLiteral("处理完成"))
                           .arg(result.exported).arg(result.failures.size()));
        if (!result.failures.isEmpty()) report.setDetailedText(result.failures.join(QLatin1Char('\n')));
        report.exec();
    });
    QObject::connect(saveResult, &QToolButton::clicked, &window, [&] {
        const QImage image = imagePreview->image();
        if (image.isNull()) return;
        const QString path = chooseSaveFile(QStringLiteral("保存结果图"), QStringLiteral("PNG 图片 (*.png)"),
                                            QStringLiteral("png"), QStringLiteral("结果.png"));
        if (path.isEmpty()) return;
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit()) {
            QMessageBox::warning(&window, QStringLiteral("保存失败"), QStringLiteral("无法写入结果图。"));
            return;
        }
        notify(QStringLiteral("已保存结果图"));
    });
    const auto openWorkflow = [&] {
        const QString path = QFileDialog::getOpenFileName(
            &window, QStringLiteral("打开流程"), workflowPath,
            QStringLiteral("VisionMaster 流程 (*.vmflow)"));
        if (path.isEmpty()) return;
        QString error;
        if (!loadFlowFromPath(path, true, error)) {
            if (!error.isEmpty()) QMessageBox::warning(&window, QStringLiteral("打开失败"), error);
            return;
        }
        notify(QStringLiteral("已打开流程"));
    };
    const auto saveWorkflow = [&](bool saveAs) {
        QString path = workflowPath;
        if (path.isEmpty() || saveAs) {
            path = chooseSaveFile(QStringLiteral("保存流程"),
                                  QStringLiteral("VisionMaster 流程 (*.vmflow)"),
                                  QStringLiteral("vmflow"),
                                  path.isEmpty() ? QStringLiteral("流程.vmflow") : path);
        }
        if (path.isEmpty()) return;
        QString error;
        if (!saveFlowToPath(path, error)) {
            QMessageBox::warning(&window, QStringLiteral("保存失败"), error);
            return;
        }
        notify(QStringLiteral("已保存流程"));
    };
    QObject::connect(openFlow, &QPushButton::clicked, &window, openWorkflow);
    QObject::connect(emptyOverlay->openFlowButton, &QPushButton::clicked, &window, openWorkflow);
    QObject::connect(emptyOverlay->openImageButton, &QPushButton::clicked, canvas,
                     &NodeCanvas::createPictureNodeAndOpen);
    QObject::connect(saveFlow, &QPushButton::clicked, &window, [&] { saveWorkflow(false); });
    QObject::connect(exportFlow, &QPushButton::clicked, &window, [&] {
        const QString path = chooseSaveFile(QStringLiteral("导出画布"),
                                            QStringLiteral("PNG 图片 (*.png)"),
                                            QStringLiteral("png"), QStringLiteral("流程.png"));
        if (path.isEmpty()) return;
        canvas->returnToCanvas();
        const auto error = WorkflowFiles::exportPng(path, *scene);
        if (!error.isEmpty()) {
            QMessageBox::warning(&window, QStringLiteral("导出失败"), error);
            return;
        }
        notify(QStringLiteral("已导出画布 PNG"));
    });
    auto *openShortcut = new QShortcut(QKeySequence::Open, &window);
    auto *saveShortcut = new QShortcut(QKeySequence::Save, &window);
    auto *saveAsShortcut = new QShortcut(QKeySequence::SaveAs, &window);
    QObject::connect(openShortcut, &QShortcut::activated, &window, openWorkflow);
    QObject::connect(saveShortcut, &QShortcut::activated, &window, [&] { saveWorkflow(false); });
    QObject::connect(saveAsShortcut, &QShortcut::activated, &window, [&] { saveWorkflow(true); });

    // Apple Daylight Studio 晴朗浅色全局样式表（设在 app 上以覆盖右键菜单与画布代理控件）
    app.setStyleSheet(R"(
        QWidget {
            color: #1D1D1F;
        }
        QLabel#brand {
            color: #1D1D1F;
            font-size: 10.5pt;
            font-weight: 700;
        }
        QLabel#workspaceTitle {
            color: #6E7482;
            font-size: 9.5pt;
            font-weight: 500;
        }
        QLabel[sectionTitle="true"] {
            color: #6E7482;
            font-size: 9pt;
            font-weight: 600;
        }
        QLabel#imageInfo {
            color: #3A3F4B;
            font-size: 9.5pt;
            font-weight: 500;
        }
        QLabel#pixelReadout {
            color: #3A3F4B;
            font-family: "Cascadia Mono", "Consolas", monospace;
            font-size: 9pt;
        }
        QFrame[inspectorCard="true"] {
            background: rgba(15, 23, 42, 8);
            border: 1px solid rgba(15, 23, 42, 16);
            border-radius: 12px;
        }
        QWidget#parameterContents {
            background: transparent;
        }
        QTreeWidget {
            background: transparent;
            border: 0;
            outline: 0;
            show-decoration-selected: 0;
        }
        QPushButton, QToolButton {
            background: #EFF2F7;
            color: #1D1D1F;
            border: 1px solid rgba(15, 23, 42, 18);
            border-radius: 8px;
            padding: 5px 11px;
            font-weight: 500;
        }
        QPushButton:hover, QToolButton:hover {
            background: #E5EAF2;
            border-color: rgba(15, 23, 42, 32);
        }
        QPushButton:pressed, QToolButton:pressed {
            background: #DAE1EC;
        }
        QPushButton:checked, QToolButton:checked {
            background: rgba(0, 122, 255, 28);
            border-color: rgba(0, 122, 255, 88);
            color: #0066D6;
        }
        QPushButton:disabled, QToolButton:disabled {
            color: #9AA0AE;
            background: #F4F6FA;
            border-color: transparent;
        }
        QPushButton:focus, QToolButton:focus {
            border-color: #007AFF;
        }
        QPushButton[islandGhost="true"], QToolButton[islandGhost="true"] {
            background: transparent;
            border-color: transparent;
            padding: 5px 10px;
            color: #1D1D1F;
        }
        QPushButton[islandGhost="true"]:hover, QToolButton[islandGhost="true"]:hover {
            background: rgba(15, 23, 42, 14);
        }
        QPushButton[islandGhost="true"]:pressed, QToolButton[islandGhost="true"]:pressed {
            background: rgba(15, 23, 42, 24);
        }
        QPushButton[islandToggle="true"] {
            background: rgba(15, 23, 42, 12);
            border-color: transparent;
            padding: 5px 11px;
            color: #3A3F4B;
        }
        QPushButton[islandToggle="true"]:checked {
            background: #007AFF;
            color: #FFFFFF;
            border-color: #007AFF;
        }
        QPushButton[accentPrimary="true"] {
            background: #007AFF;
            color: #FFFFFF;
            border: 1px solid #007AFF;
            padding: 5px 12px;
            font-weight: 600;
        }
        QPushButton[accentPrimary="true"]:hover {
            background: #006CE0;
        }
        QPushButton[accentPrimary="true"]:pressed {
            background: #005BBF;
        }
        QPushButton[hudButton="true"] {
            background: transparent;
            border-color: transparent;
            border-radius: 11px;
            padding: 4px 9px;
            color: #1D1D1F;
            font-size: 9pt;
        }
        QPushButton[hudButton="true"]:hover {
            background: rgba(15, 23, 42, 14);
            color: #0F172A;
        }
        QPushButton[hudButton="true"]:pressed {
            background: rgba(15, 23, 42, 24);
        }
        QPushButton[hudToggle="true"] {
            background: transparent;
            border-color: transparent;
            border-radius: 11px;
            padding: 4px 10px;
            color: #6E7482;
            font-size: 9pt;
        }
        QPushButton[hudToggle="true"]:hover {
            background: rgba(15, 23, 42, 12);
            color: #1D1D1F;
        }
        QPushButton[hudToggle="true"]:checked {
            background: rgba(0, 122, 255, 26);
            color: #0066D6;
        }
        QLineEdit, QComboBox, QAbstractSpinBox, QPlainTextEdit {
            background: #FFFFFF;
            color: #1D1D1F;
            border: 1px solid rgba(15, 23, 42, 24);
            border-radius: 8px;
            padding: 5px 8px;
            selection-background-color: #007AFF;
            selection-color: #FFFFFF;
        }
        QLineEdit:hover, QComboBox:hover, QAbstractSpinBox:hover {
            border-color: rgba(15, 23, 42, 46);
        }
        QLineEdit:focus, QComboBox:focus, QAbstractSpinBox:focus, QPlainTextEdit:focus {
            border-color: #007AFF;
            background: #FFFFFF;
        }
        QLineEdit#librarySearch {
            background: rgba(15, 23, 42, 11);
            border: 1px solid rgba(15, 23, 42, 14);
            border-radius: 9px;
            padding: 6px 10px;
        }
        QLineEdit#librarySearch:focus {
            background: #FFFFFF;
            border-color: #007AFF;
        }
        QComboBox::drop-down {
            border: 0;
            width: 22px;
        }
        QComboBox QAbstractItemView {
            background: #FFFFFF;
            color: #1D1D1F;
            border: 1px solid rgba(15, 23, 42, 26);
            border-radius: 10px;
            padding: 4px;
            selection-background-color: rgba(0, 122, 255, 26);
            selection-color: #0066D6;
            outline: 0;
        }
        QMenu {
            background: #FFFFFF;
            color: #1D1D1F;
            border: 1px solid rgba(15, 23, 42, 24);
            border-radius: 10px;
            padding: 5px;
        }
        QMenu::item {
            padding: 6px 18px 6px 12px;
            border-radius: 6px;
        }
        QMenu::item:selected {
            background: #007AFF;
            color: #FFFFFF;
        }
        QCheckBox {
            spacing: 7px;
            color: #1D1D1F;
        }
        QCheckBox::indicator {
            width: 16px;
            height: 16px;
            border-radius: 5px;
            border: 1px solid rgba(15, 23, 42, 48);
            background: #FFFFFF;
        }
        QCheckBox::indicator:hover {
            border-color: #007AFF;
        }
        QCheckBox::indicator:checked {
            background: #007AFF;
            border-color: #007AFF;
            image: url(:/navigation/check.svg);
        }
        QGroupBox {
            border: 0;
            padding-top: 8px;
            margin-top: 14px;
            font-weight: 600;
            color: #6E7482;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 4px;
        }
        QScrollArea {
            background: transparent;
            border: 0;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 7px;
            margin: 3px 1px;
        }
        QScrollBar::handle:vertical {
            background: rgba(15, 23, 42, 46);
            min-height: 28px;
            border-radius: 3px;
        }
        QScrollBar::handle:vertical:hover {
            background: rgba(15, 23, 42, 84);
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
            height: 0;
            background: transparent;
        }
        QSlider::groove:horizontal {
            height: 4px;
            background: rgba(15, 23, 42, 26);
            border-radius: 2px;
        }
        QSlider::sub-page:horizontal {
            background: #007AFF;
            border-radius: 2px;
        }
        QSlider::handle:horizontal {
            background: #FFFFFF;
            border: 1.5px solid #007AFF;
            width: 14px;
            height: 14px;
            margin: -6px 0;
            border-radius: 7px;
        }
        QSlider::handle:horizontal:hover {
            background: #FFFFFF;
            border: 2px solid #0066D6;
        }
        QSlider::handle:horizontal:disabled {
            background: #E2E6EE;
            border-color: #B4BDCB;
        }
        QSlider::sub-page:horizontal:disabled {
            background: #C4CCD8;
        }
        QToolTip {
            background: #1D1D1F;
            color: #FFFFFF;
            border: 0;
            border-radius: 7px;
            padding: 5px 8px;
        }
    )");

    StudioMotion::applyWindowsTitleBar(window, false, QColor("#F5F7FA"), QColor("#D8DFE8"));
    window.show();
    window.onLayout();
    uiState.layoutFlow();
    uiState.layoutPreview();
    QTimer::singleShot(80, &window, [] { PythonWorkerPool::instance().warmUp(2); });
    return app.exec();
}

#include "main.moc"
