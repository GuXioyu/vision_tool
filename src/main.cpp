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
#include "ui/DropdownMotion.h"
#include "ui/ParameterSliders.h"
#include "ui/PreviewReadout.h"
#include "ui/ProGraphitePainters.h"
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
#include <QtNodes/internal/ConnectionIdUtils.hpp>
#include <QtNodes/internal/GroupGraphicsObject.hpp>
#include <QtNodes/internal/NodeGraphicsObject.hpp>
#include <QtNodes/internal/NodeGroup.hpp>
#include <QtNodes/internal/locateNode.hpp>

#include <QApplication>
#include <QAbstractItemModel>
#include <QBrush>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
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

    QVariant nodeData(QtNodes::NodeId nodeId, QtNodes::NodeRole role) const override
    {
        if (role == QtNodes::NodeRole::Caption && nodeExists(nodeId)) {
            const QString id = DataFlowGraphModel::nodeData(nodeId, QtNodes::NodeRole::Type).toString();
            return catalog_.title(id);
        }
        return DataFlowGraphModel::nodeData(nodeId, role);
    }

    bool setPortData(QtNodes::NodeId nodeId, QtNodes::PortType portType,
                     QtNodes::PortIndex port, const QVariant &data, QtNodes::PortRole role) override
    {
        return validationOnly_ || DataFlowGraphModel::setPortData(nodeId, portType, port, data, role);
    }

    bool setNodeData(QtNodes::NodeId nodeId, QtNodes::NodeRole role, QVariant value) override
    {
        const bool resized = role == QtNodes::NodeRole::Size
                             && nodeData(nodeId, role).toSize() != value.toSize();
        const bool success = DataFlowGraphModel::setNodeData(nodeId, role, value);
        if (success && resized) Q_EMIT nodeSizeChanged(nodeId, value.toSize());
        return success;
    }

Q_SIGNALS:
    void nodeSizeChanged(QtNodes::NodeId nodeId, const QSize &size);

private:
    const NodeCatalog &catalog_;
    bool validationOnly_;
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
        setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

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
        if (image_.cacheKey() == image.cacheKey() && highlightMask_ == highlightMask) return;
        image_ = image;
        highlightMask_ = highlightMask;
        const bool sizeChanged = imageItem_->pixmap().size() != image.size();
        QImage display = image;
        if (highlightMask && !display.isNull()) {
            display = image.convertToFormat(QImage::Format_Grayscale8);
            display.reinterpretAsFormat(QImage::Format_Indexed8);
            QList<QRgb> colors(256, qRgb(255, 255, 255));
            colors[0] = qRgb(0, 0, 0);
            display.setColorTable(colors);
        }
        QPixmap pixmap = QPixmap::fromImage(display);
        pixmap.setDevicePixelRatio(1);
        imageItem_->setPixmap(pixmap);
        if (sizeChanged) {
            endInteraction();
            setSceneRect(imageItem_->boundingRect());
            zoom_ = 1.0;
            zoomSpring_.snapTo(1.0);
            applyZoom();
            centerOn(imageItem_);
            notifyZoom();
        }
        setDragMode(image.isNull() ? QGraphicsView::NoDrag : QGraphicsView::ScrollHandDrag);
        updatePixelReadout();
    }

    void setPixelReadout(QLabel *label)
    {
        pixelReadout_ = label;
        viewport()->setMouseTracking(true);
        viewport()->setToolTip(QStringLiteral("单击复制像素坐标和值"));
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

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            endInteraction();
            clickPosition_ = event->position().toPoint();
        }
        QGraphicsView::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        const bool leftPressed = event->buttons().testFlag(Qt::LeftButton);
        hoverPosition_ = event->position().toPoint();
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
        const QPoint position = event->position().toPoint();
        const bool copyPixel = pixelReadout_ && clickPosition_.x() >= 0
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
            text = previewPixelText(image_, {qFloor(point.x()), qFloor(point.y())}, highlightMask_);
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
        , zoomSpring_(this, 320.0, 33.0, 0.0006)
    {
        StudioMotion::installGpuViewport(this);
        setAcceptDrops(true);
        setMouseTracking(true);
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

        QObject::connect(&graphModel_, &QtNodes::DataFlowGraphModel::nodeCreated,
                         this, &NodeCanvas::wireNodeActions);
        QObject::connect(&graphModel_, &QtNodes::DataFlowGraphModel::nodeDeleted,
                         this, [this](QtNodes::NodeId nodeId) {
                             deleteControllers_.remove(nodeId);
                             if (hoveredNodeId_ == nodeId) hoveredNodeId_ = QtNodes::InvalidNodeId;
                             notifyNodeCount();
                         });
        QObject::connect(&graphModel_,
                         &QtNodes::DataFlowGraphModel::inPortDataWasSet,
                         this,
                         [this](QtNodes::NodeId nodeId, QtNodes::PortType, QtNodes::PortIndex) {
                             if (nodeId == selectedNodeId_) {
                                 updateImagePreview();
                             }
                         });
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

    std::function<void(qreal)> onZoomChanged;
    std::function<void(size_t)> onNodeCountChanged;
    std::function<void(bool)> onPreviewVisibilityChanged;
    std::function<void(bool)> onInspectorAvailabilityChanged;
    std::function<void()> onPreviewInfoUpdated;

protected:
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
        if (auto *cameraNode = dynamic_cast<CameraNode *>(nodeModel)) {
            embeddedWidget = cameraNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *grayscaleNode = dynamic_cast<GrayscaleNode *>(nodeModel)) {
            embeddedWidget = grayscaleNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *thresholdNode = dynamic_cast<ThresholdNode *>(nodeModel)) {
            embeddedWidget = thresholdNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *gaussianBlurNode = dynamic_cast<GaussianBlurNode *>(nodeModel)) {
            embeddedWidget = gaussianBlurNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *medianBlurNode = dynamic_cast<MedianBlurNode *>(nodeModel)) {
            embeddedWidget = medianBlurNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *bilateralFilterNode =
                       dynamic_cast<BilateralFilterNode *>(nodeModel)) {
            embeddedWidget = bilateralFilterNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *meanBlurNode = dynamic_cast<MeanBlurNode *>(nodeModel)) {
            embeddedWidget = meanBlurNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *erodeNode = dynamic_cast<ErodeNode *>(nodeModel)) {
            embeddedWidget = erodeNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *dilateNode = dynamic_cast<DilateNode *>(nodeModel)) {
            embeddedWidget = dilateNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *morphologyExNode =
                       dynamic_cast<MorphologyExNode *>(nodeModel)) {
            embeddedWidget = morphologyExNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *imageFlipNode = dynamic_cast<ImageFlipNode *>(nodeModel)) {
            embeddedWidget = imageFlipNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *imageRotateNode = dynamic_cast<ImageRotateNode *>(nodeModel)) {
            embeddedWidget = imageRotateNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *imageResizeNode = dynamic_cast<ImageResizeNode *>(nodeModel)) {
            embeddedWidget = imageResizeNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *copyMakeBorderNode =
                       dynamic_cast<CopyMakeBorderNode *>(nodeModel)) {
            embeddedWidget = copyMakeBorderNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *roiCropNode = dynamic_cast<RoiCropNode *>(nodeModel)) {
            embeddedWidget = roiCropNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *bitwiseAndNode = dynamic_cast<BitwiseAndNode *>(nodeModel)) {
            embeddedWidget = bitwiseAndNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *bitwiseOrNode = dynamic_cast<BitwiseOrNode *>(nodeModel)) {
            embeddedWidget = bitwiseOrNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *cvtColorNode = dynamic_cast<CvtColorNode *>(nodeModel)) {
            embeddedWidget = cvtColorNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *inRangeNode = dynamic_cast<InRangeNode *>(nodeModel)) {
            embeddedWidget = inRangeNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *mergeNode = dynamic_cast<MergeNode *>(nodeModel)) {
            embeddedWidget = mergeNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *equalizeHistNode =
                       dynamic_cast<EqualizeHistNode *>(nodeModel)) {
            embeddedWidget = equalizeHistNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *rectangleNode = dynamic_cast<RectangleNode *>(nodeModel)) {
            embeddedWidget = rectangleNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *claheNode = dynamic_cast<CLAHENode *>(nodeModel)) {
            embeddedWidget = claheNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *drawContoursNode = dynamic_cast<DrawContoursNode *>(nodeModel)) {
            embeddedWidget = drawContoursNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *undistortNode = dynamic_cast<UndistortNode *>(nodeModel)) {
            embeddedWidget = undistortNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *newCameraMatrixNode =
                       dynamic_cast<GetOptimalNewCameraMatrixNode *>(nodeModel)) {
            embeddedWidget = newCameraMatrixNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *undistortPointsNode =
                       dynamic_cast<UndistortPointsNode *>(nodeModel)) {
            embeddedWidget = undistortPointsNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *normalizeNode = dynamic_cast<NormalizeNode *>(nodeModel)) {
            embeddedWidget = normalizeNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *contourAreaNode = dynamic_cast<ContourAreaNode *>(nodeModel)) {
            embeddedWidget = contourAreaNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *arcLengthNode = dynamic_cast<ArcLengthNode *>(nodeModel)) {
            embeddedWidget = arcLengthNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *pointPolygonTestNode =
                       dynamic_cast<PointPolygonTestNode *>(nodeModel)) {
            embeddedWidget = pointPolygonTestNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *minAreaRectNode = dynamic_cast<MinAreaRectNode *>(nodeModel)) {
            embeddedWidget = minAreaRectNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *goodFeaturesNode =
                       dynamic_cast<GoodFeaturesToTrackNode *>(nodeModel)) {
            embeddedWidget = goodFeaturesNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *boundingRectNode = dynamic_cast<BoundingRectNode *>(nodeModel)) {
            embeddedWidget = boundingRectNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *splitNode = dynamic_cast<SplitNode *>(nodeModel)) {
            embeddedWidget = splitNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *floatResponseNode = dynamic_cast<FloatResponseNode *>(nodeModel)) {
            embeddedWidget = floatResponseNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *dnnNode = dynamic_cast<DnnToolsNode *>(nodeModel)) {
            embeddedWidget = dnnNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *yoloNode = dynamic_cast<YoloNode *>(nodeModel)) {
            embeddedWidget = yoloNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *histogramNode = dynamic_cast<HistogramTrackingNode *>(nodeModel)) {
            embeddedWidget = histogramNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *motionNode = dynamic_cast<MotionToolsNode *>(nodeModel)) {
            embeddedWidget = motionNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *poseNode = dynamic_cast<PoseToolsNode *>(nodeModel)) {
            embeddedWidget = poseNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *segmentationNode = dynamic_cast<SegmentationToolsNode *>(nodeModel)) {
            embeddedWidget = segmentationNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *houghLinesNode = dynamic_cast<HoughLinesPNode *>(nodeModel)) {
            embeddedWidget = houghLinesNode->propertyWidget();
            isEmbeddedWidget = false;
        } else if (auto *floodFillNode = dynamic_cast<FloodFillNode *>(nodeModel)) {
            embeddedWidget = floodFillNode->propertyWidget();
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
            } else if (auto *cameraNode =
                           graphModel_.delegateModel<CameraNode>(selectedNodeId_)) {
                cameraNode->restorePropertyWidget();
            } else if (auto *grayscaleNode =
                           graphModel_.delegateModel<GrayscaleNode>(selectedNodeId_)) {
                grayscaleNode->restorePropertyWidget();
            } else if (auto *thresholdNode =
                           graphModel_.delegateModel<ThresholdNode>(selectedNodeId_)) {
                thresholdNode->restorePropertyWidget();
            } else if (auto *gaussianBlurNode =
                           graphModel_.delegateModel<GaussianBlurNode>(selectedNodeId_)) {
                gaussianBlurNode->restorePropertyWidget();
            } else if (auto *medianBlurNode =
                           graphModel_.delegateModel<MedianBlurNode>(selectedNodeId_)) {
                medianBlurNode->restorePropertyWidget();
            } else if (auto *bilateralFilterNode =
                           graphModel_.delegateModel<BilateralFilterNode>(selectedNodeId_)) {
                bilateralFilterNode->restorePropertyWidget();
            } else if (auto *meanBlurNode =
                           graphModel_.delegateModel<MeanBlurNode>(selectedNodeId_)) {
                meanBlurNode->restorePropertyWidget();
            } else if (auto *erodeNode =
                           graphModel_.delegateModel<ErodeNode>(selectedNodeId_)) {
                erodeNode->restorePropertyWidget();
            } else if (auto *dilateNode =
                           graphModel_.delegateModel<DilateNode>(selectedNodeId_)) {
                dilateNode->restorePropertyWidget();
            } else if (auto *morphologyExNode =
                           graphModel_.delegateModel<MorphologyExNode>(selectedNodeId_)) {
                morphologyExNode->restorePropertyWidget();
            } else if (auto *imageFlipNode =
                           graphModel_.delegateModel<ImageFlipNode>(selectedNodeId_)) {
                imageFlipNode->restorePropertyWidget();
            } else if (auto *imageRotateNode =
                           graphModel_.delegateModel<ImageRotateNode>(selectedNodeId_)) {
                imageRotateNode->restorePropertyWidget();
            } else if (auto *imageResizeNode =
                           graphModel_.delegateModel<ImageResizeNode>(selectedNodeId_)) {
                imageResizeNode->restorePropertyWidget();
            } else if (auto *copyMakeBorderNode =
                           graphModel_.delegateModel<CopyMakeBorderNode>(selectedNodeId_)) {
                copyMakeBorderNode->restorePropertyWidget();
            } else if (auto *roiCropNode =
                           graphModel_.delegateModel<RoiCropNode>(selectedNodeId_)) {
                roiCropNode->restorePropertyWidget();
            } else if (auto *bitwiseAndNode =
                           graphModel_.delegateModel<BitwiseAndNode>(selectedNodeId_)) {
                bitwiseAndNode->restorePropertyWidget();
            } else if (auto *bitwiseOrNode =
                           graphModel_.delegateModel<BitwiseOrNode>(selectedNodeId_)) {
                bitwiseOrNode->restorePropertyWidget();
            } else if (auto *cvtColorNode =
                           graphModel_.delegateModel<CvtColorNode>(selectedNodeId_)) {
                cvtColorNode->restorePropertyWidget();
            } else if (auto *inRangeNode =
                           graphModel_.delegateModel<InRangeNode>(selectedNodeId_)) {
                inRangeNode->restorePropertyWidget();
            } else if (auto *mergeNode =
                           graphModel_.delegateModel<MergeNode>(selectedNodeId_)) {
                mergeNode->restorePropertyWidget();
            } else if (auto *equalizeHistNode =
                           graphModel_.delegateModel<EqualizeHistNode>(selectedNodeId_)) {
                equalizeHistNode->restorePropertyWidget();
            } else if (auto *rectangleNode =
                           graphModel_.delegateModel<RectangleNode>(selectedNodeId_)) {
                rectangleNode->restorePropertyWidget();
            } else if (auto *claheNode =
                           graphModel_.delegateModel<CLAHENode>(selectedNodeId_)) {
                claheNode->restorePropertyWidget();
            } else if (auto *drawContoursNode =
                           graphModel_.delegateModel<DrawContoursNode>(selectedNodeId_)) {
                drawContoursNode->restorePropertyWidget();
            } else if (auto *undistortNode =
                           graphModel_.delegateModel<UndistortNode>(selectedNodeId_)) {
                undistortNode->restorePropertyWidget();
            } else if (auto *newCameraMatrixNode =
                           graphModel_.delegateModel<GetOptimalNewCameraMatrixNode>(
                               selectedNodeId_)) {
                newCameraMatrixNode->restorePropertyWidget();
            } else if (auto *undistortPointsNode =
                           graphModel_.delegateModel<UndistortPointsNode>(selectedNodeId_)) {
                undistortPointsNode->restorePropertyWidget();
            } else if (auto *normalizeNode =
                           graphModel_.delegateModel<NormalizeNode>(selectedNodeId_)) {
                normalizeNode->restorePropertyWidget();
            } else if (auto *contourAreaNode =
                           graphModel_.delegateModel<ContourAreaNode>(selectedNodeId_)) {
                contourAreaNode->restorePropertyWidget();
            } else if (auto *arcLengthNode =
                           graphModel_.delegateModel<ArcLengthNode>(selectedNodeId_)) {
                arcLengthNode->restorePropertyWidget();
            } else if (auto *pointPolygonTestNode =
                           graphModel_.delegateModel<PointPolygonTestNode>(selectedNodeId_)) {
                pointPolygonTestNode->restorePropertyWidget();
            } else if (auto *minAreaRectNode =
                           graphModel_.delegateModel<MinAreaRectNode>(selectedNodeId_)) {
                minAreaRectNode->restorePropertyWidget();
            } else if (auto *goodFeaturesNode =
                           graphModel_.delegateModel<GoodFeaturesToTrackNode>(selectedNodeId_)) {
                goodFeaturesNode->restorePropertyWidget();
            } else if (auto *boundingRectNode =
                           graphModel_.delegateModel<BoundingRectNode>(selectedNodeId_)) {
                boundingRectNode->restorePropertyWidget();
            } else if (auto *splitNode =
                           graphModel_.delegateModel<SplitNode>(selectedNodeId_)) {
                splitNode->restorePropertyWidget();
            } else if (auto *floodFillNode =
                           graphModel_.delegateModel<FloodFillNode>(selectedNodeId_)) {
                floodFillNode->restorePropertyWidget();
            } else if (auto *houghLinesNode =
                           graphModel_.delegateModel<HoughLinesPNode>(selectedNodeId_)) {
                houghLinesNode->restorePropertyWidget();
            } else if (auto *floatResponseNode =
                           graphModel_.delegateModel<FloatResponseNode>(selectedNodeId_)) {
                floatResponseNode->restorePropertyWidget();
            } else if (auto *dnnNode = graphModel_.delegateModel<DnnToolsNode>(selectedNodeId_)) {
                dnnNode->restorePropertyWidget();
            } else if (auto *yoloNode = graphModel_.delegateModel<YoloNode>(selectedNodeId_)) {
                yoloNode->restorePropertyWidget();
            } else if (auto *histogramNode = graphModel_.delegateModel<HistogramTrackingNode>(selectedNodeId_)) {
                histogramNode->restorePropertyWidget();
            } else if (auto *motionNode = graphModel_.delegateModel<MotionToolsNode>(selectedNodeId_)) {
                motionNode->restorePropertyWidget();
            } else if (auto *poseNode = graphModel_.delegateModel<PoseToolsNode>(selectedNodeId_)) {
                poseNode->restorePropertyWidget();
            } else if (auto *segmentationNode = graphModel_.delegateModel<SegmentationToolsNode>(selectedNodeId_)) {
                segmentationNode->restorePropertyWidget();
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
        if (imagePreview_) imagePreview_->setImage({});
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
        if (outputChoice_->currentIndex() >= 0) {
            const auto port = outputChoice_->currentData().toUInt();
            image = imageFrom(node->outData(port));
            isFloodFillMask = dynamic_cast<FloodFillNode *>(node) && (port == 1 || port == 4);
        }
        if (const auto *contours = graphModel_.delegateModel<FindContoursNode>(selectedNodeId_)) {
            image = contours->resultPreview();
        } else if (const auto *polygon = graphModel_.delegateModel<ApproxPolyDPNode>(selectedNodeId_)) {
            image = polygon->resultPreview();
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

        imagePreview_->setImage(image, isFloodFillMask);
        saveResult_->setEnabled(!image.isNull());
        inputPreview_->setImage(inputImage);
        inputPreview_->parentWidget()->setVisible(!inputImage.isNull());
        const QString results = displayValues.join(QLatin1Char('\n'));
        if (resultData_->toPlainText() != results) resultData_->setPlainText(results);
        resultData_->parentWidget()->setVisible(!results.isEmpty());
        const bool hasInspectorContent = selectedWidget_ || !inputImage.isNull() || !results.isEmpty();
        if (onInspectorAvailabilityChanged) {
            onInspectorAvailabilityChanged(hasInspectorContent);
        } else {
            propertyPanel_->setVisible(hasInspectorContent);
        }
        const QString caption = graphModel_.nodeData(selectedNodeId_, QtNodes::NodeRole::Caption)
                                    .toString();
        const QString nodeStatus = node->validationState().message();
        QString info = caption;
        if (!image.isNull()) {
            info += QStringLiteral("  |  %1 × %2").arg(image.width()).arg(image.height());
        } else if (nodeStatus.isEmpty() && results.isEmpty()) {
            info += QStringLiteral("  |  暂无结果图");
        } else if (node->processingStatus() == QtNodes::NodeProcessingStatus::Updated
                   && !choices.isEmpty()) {
            info += QStringLiteral("  |  当前输出无图像");
        }
        if (!nodeStatus.isEmpty()) info += QStringLiteral("\n") + nodeStatus;
        imageInfo_->setText(info);
        if (onPreviewInfoUpdated) onPreviewInfoUpdated();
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
    return aiImageFromData(model->outData(port));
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
        } else if (auto *slider = qobject_cast<QSlider *>(control); slider && val.isDouble()) {
            slider->setValue(val.toInt(slider->value()));
        }
    }
}

static bool aiValidCoord(qreal v)
{
    return qIsFinite(v) && qAbs(v) <= 1e8;
}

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

    // 动画与抽屉状态先于 window 声明，确保析构顺序中 window 先释放后再释放状态
    struct StudioUiState {
        qreal sidebarProgress = 1.0;
        bool sidebarOpen = true;
        qreal flowEnterProgress = 1.0;
        bool inspectorAvailable = false;
        bool inspectorUserOpen = true;
        qreal inspectorProgress = 0.0;
        qreal previewEnterProgress = 1.0;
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
    auto *parametersTitle = new QLabel(QStringLiteral("算法参数"), paramCard);
    parametersTitle->setProperty("sectionTitle", true);
    auto *parameterScroll = new QScrollArea(paramCard);
    parameterScroll->setWidgetResizable(true);
    parameterScroll->setFrameShape(QFrame::NoFrame);
    parameterScroll->viewport()->setAutoFillBackground(false);
    auto *parameterContents = new QWidget(parameterScroll);
    parameterContents->setObjectName(QStringLiteral("parameterContents"));
    auto *parameterLayout = new QVBoxLayout(parameterContents);
    parameterLayout->setContentsMargins(0, 0, 6, 0);
    parameterLayout->setSpacing(8);
    parameterScroll->setWidget(parameterContents);
    paramCardLayout->addWidget(parametersTitle);
    paramCardLayout->addWidget(parameterScroll, 1);
    propertyLayout->addWidget(paramCard, 1);
    propertyPanel->hide();

    // ======================== 流程画布主体与悬浮岛 ========================
    auto *canvas =
        new NodeCanvas(scene, graphModel, imagePreview, inputPreview, imageInfo, outputChoice,
                       saveResult, resultData, parameterLayout, propertyPanel, workspace, previewPage,
                       flowPage);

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
    auto *saveTemplate = workflowMenu->addAction(QStringLiteral("保存所选为模板…"));
    auto *insertTemplate = workflowMenu->addAction(QStringLiteral("插入模板…"));
    auto *batchProcess = workflowMenu->addAction(QStringLiteral("批量处理…"));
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
    canvasHudLayout->addWidget(hudSidebarBtn);
    canvasHudLayout->addWidget(StudioChrome::makeIslandDivider(canvasHud));
    canvasHudLayout->addWidget(hudZoomOut);
    canvasHudLayout->addWidget(hudZoomPercent);
    canvasHudLayout->addWidget(hudZoomIn);
    canvasHudLayout->addWidget(StudioChrome::makeIslandDivider(canvasHud));
    canvasHudLayout->addWidget(hudFitBtn);
    canvasHudLayout->addWidget(hudGridBtn);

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
    emptyOverlay->raise();

    previewTopLeft->raise();
    previewTopRight->raise();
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

        const int topOffset = margin + previewTopRight->height() + 12;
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
    // ======================== 本地 AI 调试、查看与编辑接口 ========================
    auto *aiServer = new AiDebug::Server(&window);
    aiServer->start([&uiState, &window, &catalog, &graphModel, aiServer, scene, canvas,
                     workspace, previewPage, emptyOverlay](const AiDebug::Request &req) -> AiDebug::Response {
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
                if (valState._state == QtNodes::NodeValidationState::State::Error) valStr = QStringLiteral("error");
                else if (valState._state == QtNodes::NodeValidationState::State::Warning) valStr = QStringLiteral("warning");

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
                    const auto outData = model->outData(p);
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
                nodesArr.append(QJsonObject{
                    {QStringLiteral("id"), static_cast<qint64>(nodeId)},
                    {QStringLiteral("type"), graphModel.nodeData(nodeId, QtNodes::NodeRole::Type).toString()},
                    {QStringLiteral("caption"), graphModel.nodeData(nodeId, QtNodes::NodeRole::Caption).toString()},
                    {QStringLiteral("x"), pos.x()},
                    {QStringLiteral("y"), pos.y()},
                    {QStringLiteral("selected"), ngo && ngo->isSelected()},
                    {QStringLiteral("validationState"), valStr},
                    {QStringLiteral("validationMessage"), valState.message()},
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

        // 5. 获取任意节点的输出/输入图像
        if (req.method == QStringLiteral("GET")
            && req.path.startsWith(QStringLiteral("/api/nodes/"))
            && req.path.endsWith(QStringLiteral("/image"))) {
            const QString idPart = req.path.mid(11, req.path.size() - 11 - 6);
            bool ok = false;
            const auto nodeId = static_cast<QtNodes::NodeId>(idPart.toUInt(&ok));
            if (!ok || !graphModel.nodeExists(nodeId)) {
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

        // 6. 清空画布
        if (req.method == QStringLiteral("POST") && req.path == QStringLiteral("/api/flow/clear")) {
            canvas->closePreview();
            scene->clearScene();
            scene->undoStack().clear();
            emptyOverlay->setShown(true);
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

        // 8. 修改或删除单个节点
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

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &window, [=, &uiState, &window] {
        uiState.shuttingDown = true;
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
        canvas->onNodeCountChanged = nullptr;
        canvas->onZoomChanged = nullptr;
        canvas->onPreviewVisibilityChanged = nullptr;
        canvas->onInspectorAvailabilityChanged = nullptr;
        canvas->onPreviewInfoUpdated = nullptr;
        flowPage->onLayout = nullptr;
        previewPage->onLayout = nullptr;
        window.onLayout = nullptr;
        canvas->prepareForShutdown();
        scene->clearScene();
    });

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

        QJsonObject document;
        QString error = WorkflowFiles::read(path, document);
        bool hasYoloModel = false;
        const auto contents = document["graph"].toObject();
        const auto groups = document["groups"].toArray();
        if (error.isEmpty()) {
            CatalogGraphModel staged(catalog, true);
            if (!restoreWorkflowGraph(staged, contents, catalog, &hasYoloModel)
                || !document["groups"].isArray() || !validateWorkflowGroups(groups, staged)) {
                error = QStringLiteral("工程中有无法恢复的节点、位置、分组或连接。");
            }
        }
        if (!error.isEmpty()) {
            QMessageBox::warning(&window, QStringLiteral("打开失败"), error);
            return;
        }
        if (hasYoloModel
            && QMessageBox::warning(
                   &window, QStringLiteral("工程包含 YOLO 权重"),
                   QStringLiteral("打开后可能加载并运行引用的模型。只打开你信任的工程和权重。"),
                   QMessageBox::Open | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Open) {
            return;
        }
        if (!graphModel.allNodeIds().empty()
            && QMessageBox::question(&window, QStringLiteral("打开流程"),
                                     QStringLiteral("打开会替换当前画布。确定继续？"),
                                     QMessageBox::Open | QMessageBox::Cancel,
                                     QMessageBox::Cancel) != QMessageBox::Open) {
            return;
        }

        canvas->returnToCanvas();
        scene->clearScene();
        scene->undoStack().clear();
        if (!restoreWorkflowGraph(graphModel, contents, catalog, nullptr)) {
            QMessageBox::warning(&window, QStringLiteral("打开失败"),
                                 QStringLiteral("工程连接未能完整恢复。"));
            return;
        }
        restoreWorkflowGroups(*scene, groups);
        for (const auto &entry : contents["nodes"].toArray()) {
            const auto node = entry.toObject();
            auto *model = graphModel.delegateModel<QtNodes::NodeDelegateModel>(
                WorkflowFiles::readId(node["id"]));
            WorkflowFiles::restoreMedia(model, node["media"].toObject());
        }
        const auto view = document["view"].toObject();
        const double zoom = view["zoom"].toDouble();
        const QPointF center(view["x"].toDouble(), view["y"].toDouble());
        canvas->setTransform(QTransform::fromScale(zoom, zoom));
        QRectF canvasArea = canvas->sceneRect();
        canvasArea.moveCenter(center);
        canvas->setSceneRect(canvasArea);
        canvas->centerOn(center);
        if (canvas->onZoomChanged) canvas->onZoomChanged(zoom);
        emptyOverlay->setShown(graphModel.allNodeIds().empty());
        workflowPath = path;
        window.setWindowTitle(QStringLiteral("%1 | VisionMaster Personal").arg(QFileInfo(path).fileName()));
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
        canvas->returnToCanvas();
        const auto error = WorkflowFiles::save(path, WorkflowFiles::capture(graphModel, *canvas, *scene));
        if (!error.isEmpty()) {
            QMessageBox::warning(&window, QStringLiteral("保存失败"), error);
            return;
        }
        workflowPath = path;
        window.setWindowTitle(QStringLiteral("%1 | VisionMaster Personal").arg(QFileInfo(path).fileName()));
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
    return app.exec();
}

#include "main.moc"
