#pragma once

#include <QtNodes/AbstractConnectionPainter>
#include <QtNodes/AbstractGraphModel>
#include <QtNodes/AbstractNodePainter>
#include <QtNodes/BasicGraphicsScene>
#include <QtNodes/DataFlowGraphModel>
#include <QtNodes/NodeDelegateModel>
#include <QtNodes/NodeStyle>
#include <QtNodes/StyleCollection>
#include <QtNodes/internal/AbstractNodeGeometry.hpp>
#include <QtNodes/internal/ConnectionGraphicsObject.hpp>
#include <QtNodes/internal/ConnectionIdUtils.hpp>
#include <QtNodes/internal/ConnectionState.hpp>
#include <QtNodes/internal/NodeGraphicsObject.hpp>
#include <QtNodes/internal/NodeState.hpp>

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QIcon>
#include <QJsonDocument>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QPair>
#include <QPen>

#include <cmath>

namespace StudioPainters
{

/// 根据节点分类路径返回 Apple Daylight 浅色系双色渐变（用于节点顶条与节点库小圆点）
inline QPair<QColor, QColor> categoryAccent(const QString &categoryPath)
{
    if (categoryPath.contains(QStringLiteral("输入"))) {
        return {QColor("#007AFF"), QColor("#5AC8FA")};
    }
    if (categoryPath.contains(QStringLiteral("颜色"))) {
        return {QColor("#FF9500"), QColor("#FFCC00")};
    }
    if (categoryPath.contains(QStringLiteral("滤波"))) {
        return {QColor("#34C759"), QColor("#30B0C7")};
    }
    if (categoryPath.contains(QStringLiteral("形态学"))) {
        return {QColor("#32ADE6"), QColor("#5856D6")};
    }
    if (categoryPath.contains(QStringLiteral("变换"))) {
        return {QColor("#5856D6"), QColor("#007AFF")};
    }
    if (categoryPath.contains(QStringLiteral("分割"))) {
        return {QColor("#FF2D55"), QColor("#FF9500")};
    }
    if (categoryPath.contains(QStringLiteral("轮廓")) || categoryPath.contains(QStringLiteral("绘图"))) {
        return {QColor("#AF52DE"), QColor("#5856D6")};
    }
    if (categoryPath.contains(QStringLiteral("特征")) || categoryPath.contains(QStringLiteral("测量"))) {
        return {QColor("#30B0C7"), QColor("#34C759")};
    }
    if (categoryPath.contains(QStringLiteral("运动")) || categoryPath.contains(QStringLiteral("识别"))) {
        return {QColor("#FF375F"), QColor("#AF52DE")};
    }
    if (categoryPath.contains(QStringLiteral("标定"))) {
        return {QColor("#A2845E"), QColor("#FF9500")};
    }
    if (categoryPath.contains(QStringLiteral("自定义"))) {
        return {QColor("#34C759"), QColor("#30D158")};
    }
    return {QColor("#007AFF"), QColor("#5856D6")};
}

/// Pro Graphite Apple 风格节点画笔：14px 柔和圆角、类别柔彩顶条、高效 4 层投影与选区光环
class ProNodePainter final : public QtNodes::AbstractNodePainter
{
public:
    explicit ProNodePainter(QHash<QString, QPair<QColor, QColor>> accentByType)
        : accentByType_(std::move(accentByType))
    {
    }

    void paint(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setRenderHint(QPainter::TextAntialiasing, true);

        drawNodeRect(painter, ngo);
        drawConnectionPoints(painter, ngo);
        drawFilledConnectionPoints(painter, ngo);
        drawNodeCaption(painter, ngo);
        drawEntryLabels(painter, ngo);
        drawProcessingIndicator(painter, ngo);
        drawResizeRect(painter, ngo);
        drawNodeLabel(painter, ngo);
        drawValidationBadge(painter, ngo);
        drawProgressValue(painter, ngo);

        painter->restore();
    }

private:
    static bool hasCustomError(const QtNodes::AbstractGraphModel &model, QtNodes::NodeId nodeId)
    {
        if (const auto *dfModel = dynamic_cast<const QtNodes::DataFlowGraphModel *>(&model)) {
            if (const auto *delegate = const_cast<QtNodes::DataFlowGraphModel *>(dfModel)
                                           ->delegateModel<QtNodes::NodeDelegateModel>(nodeId)) {
                return delegate->property("vm_hasError").toBool();
            }
        }
        return false;
    }

    static bool isNodeBypassed(const QtNodes::AbstractGraphModel &model, QtNodes::NodeId nodeId)
    {
        if (const auto *dfModel = dynamic_cast<const QtNodes::DataFlowGraphModel *>(&model)) {
            if (const auto *delegate = const_cast<QtNodes::DataFlowGraphModel *>(dfModel)
                                           ->delegateModel<QtNodes::NodeDelegateModel>(nodeId)) {
                if (delegate->property("vm_bypassed").toBool()) return true;
            }
        }
        return model.nodeData(nodeId, QtNodes::NodeRole::ProgressValue).toString()
               == QStringLiteral("旁路");
    }

    QPair<QColor, QColor> accentForNode(QtNodes::AbstractGraphModel &model, QtNodes::NodeId nodeId) const
    {
        const QString typeName = model.nodeData(nodeId, QtNodes::NodeRole::Type).toString();
        auto it = accentByType_.constFind(typeName);
        if (it != accentByType_.constEnd()) return it.value();
        return {QColor("#0A84FF"), QColor("#64D2FF")};
    }

    void drawSoftShadow(QPainter *painter, const QRectF &boundary, qreal radius, bool elevated) const
    {
        // Apple 浅色卡片轻柔弥散阴影（4 层高效绘制，比暗室更轻盈通透）
        struct ShadowLayer { qreal spread; qreal offsetY; int alpha; };
        const ShadowLayer normalLayers[4] = {
            {11.0, 5.0, 6},
            {7.0,  3.5, 9},
            {3.5,  2.0, 13},
            {1.0,  1.0, 17},
        };
        const ShadowLayer elevatedLayers[4] = {
            {13.0, 6.5, 9},
            {8.5,  4.0, 14},
            {4.5,  2.2, 19},
            {1.5,  1.0, 24},
        };
        const auto *layers = elevated ? elevatedLayers : normalLayers;

        painter->save();
        painter->setPen(Qt::NoPen);
        for (int i = 0; i < 4; ++i) {
            const auto &layer = layers[i];
            painter->setBrush(QColor(15, 23, 42, layer.alpha));
            const QRectF r = boundary.translated(0.0, layer.offsetY)
                                 .adjusted(-layer.spread, -layer.spread * 0.65,
                                           layer.spread, layer.spread);
            painter->drawRoundedRect(r, radius + layer.spread * 0.45, radius + layer.spread * 0.45);
        }
        painter->restore();
    }

    void drawNodeRect(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto &model = ngo.graphModel();
        const auto nodeId = ngo.nodeId();
        const QSize size = ngo.nodeScene()->nodeGeometry().size(nodeId);
        const QRectF boundary(0.0, 0.0, size.width(), size.height());
        constexpr qreal radius = 14.0;

        const bool selected = ngo.isSelected();
        const bool hovered = ngo.nodeState().hovered();

        QtNodes::NodeValidationState::State validation = QtNodes::NodeValidationState::State::Valid;
        const QVariant var = model.nodeData(nodeId, QtNodes::NodeRole::ValidationState);
        if (var.canConvert<QtNodes::NodeValidationState>()) {
            validation = var.value<QtNodes::NodeValidationState>()._state;
        }
        if (validation != QtNodes::NodeValidationState::State::Error
            && hasCustomError(model, nodeId)) {
            validation = QtNodes::NodeValidationState::State::Error;
        }

        // 1. 柔和弥散阴影
        drawSoftShadow(painter, boundary, radius, selected || hovered);

        // 2. 选中态 Apple 蓝柔和外光环
        if (selected) {
            painter->save();
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(QColor(0, 122, 255, 36), 6.0));
            painter->drawRoundedRect(boundary.adjusted(-1.0, -1.0, 1.0, 1.0), radius + 1.5, radius + 1.5);
            painter->setPen(QPen(QColor(0, 122, 255, 80), 2.5));
            painter->drawRoundedRect(boundary.adjusted(-0.2, -0.2, 0.2, 0.2), radius + 0.5, radius + 0.5);
            painter->restore();
        }

        // 3. 通透纯白卡片主体
        QPainterPath cardPath;
        cardPath.addRoundedRect(boundary, radius, radius);

        QLinearGradient fill(QPointF(0.0, 0.0), QPointF(0.0, size.height()));
        if (hovered) {
            fill.setColorAt(0.0, QColor(255, 255, 255, 252));
            fill.setColorAt(1.0, QColor(248, 250, 253, 252));
        } else {
            fill.setColorAt(0.0, QColor(255, 255, 255, 248));
            fill.setColorAt(1.0, QColor(249, 250, 252, 248));
        }
        painter->fillPath(cardPath, fill);

        // 4. 顶部 3.5px 柔和类别渐变色条（裁切在卡片圆角内）
        const auto accent = accentForNode(model, nodeId);
        painter->save();
        painter->setClipPath(cardPath);
        QLinearGradient accentGrad(QPointF(0.0, 0.0), QPointF(size.width(), 0.0));
        accentGrad.setColorAt(0.0, accent.first);
        accentGrad.setColorAt(1.0, accent.second);
        painter->fillRect(QRectF(0.0, 0.0, size.width(), 3.5), accentGrad);

        // 轻度错误/警告氛围底晕（不盖住文字）
        if (validation == QtNodes::NodeValidationState::State::Error) {
            painter->fillRect(boundary, QColor(255, 59, 48, 18));
        } else if (validation == QtNodes::NodeValidationState::State::Warning) {
            painter->fillRect(boundary, QColor(255, 149, 0, 18));
        }
        painter->restore();

        // 5. 精致发丝线描边（旁路态使用柔和虚线，错误态高亮警示红框）
        const bool bypassed = isNodeBypassed(model, nodeId);
        QColor borderColor = QColor(15, 23, 42, hovered ? 42 : 24);
        qreal borderWidth = hovered ? 1.2 : 1.0;
        Qt::PenStyle borderStyle = Qt::SolidLine;
        if (validation == QtNodes::NodeValidationState::State::Error) {
            borderColor = QColor("#FF3B30");
            borderWidth = 1.7;
        } else if (bypassed) {
            borderColor = QColor("#FF9500");
            borderWidth = 1.4;
            borderStyle = Qt::DashLine;
        } else if (validation == QtNodes::NodeValidationState::State::Warning) {
            borderColor = QColor("#FF9500");
            borderWidth = 1.5;
        } else if (selected) {
            borderColor = QColor("#007AFF");
            borderWidth = 1.6;
        }
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(borderColor, borderWidth, borderStyle));
        painter->drawRoundedRect(boundary.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    }

    void drawConnectionPoints(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto &model = ngo.graphModel();
        const auto nodeId = ngo.nodeId();
        auto &geometry = ngo.nodeScene()->nodeGeometry();
        const auto accent = accentForNode(model, nodeId);

        for (QtNodes::PortType portType : {QtNodes::PortType::Out, QtNodes::PortType::In}) {
            const auto countRole = (portType == QtNodes::PortType::Out)
                                       ? QtNodes::NodeRole::OutPortCount
                                       : QtNodes::NodeRole::InPortCount;
            const size_t n = model.nodeData(nodeId, countRole).toUInt();
            for (QtNodes::PortIndex portIndex = 0; portIndex < n; ++portIndex) {
                const QPointF p = geometry.portPosition(nodeId, portType, portIndex);
                double scale = 1.0;
                bool reactiveMatch = false;

                const auto &state = ngo.nodeState();
                if (const auto *cgo = state.connectionForReaction()) {
                    const auto requiredPort = cgo->connectionState().requiredPort();
                    if (requiredPort == portType) {
                        const auto candidate = QtNodes::makeCompleteConnectionId(
                            cgo->connectionId(), nodeId, portIndex);
                        const bool possible = model.connectionPossible(candidate);
                        auto cp = cgo->sceneTransform().map(cgo->endPoint(requiredPort));
                        cp = ngo.sceneTransform().inverted().map(cp);
                        const auto diff = cp - p;
                        const double dist = std::sqrt(QPointF::dotProduct(diff, diff));
                        if (possible) {
                            constexpr double thres = 48.0;
                            if (dist < thres) {
                                scale = 1.0 + 0.75 * (1.0 - dist / thres);
                                reactiveMatch = true;
                            }
                        } else {
                            constexpr double thres = 72.0;
                            if (dist < thres) {
                                scale = 0.5 + 0.5 * (dist / thres);
                            }
                        }
                    }
                }

                const qreal r = 4.6 * scale;
                if (reactiveMatch) {
                    painter->setPen(Qt::NoPen);
                    painter->setBrush(QColor(0, 122, 255, 58));
                    painter->drawEllipse(p, r + 4.5, r + 4.5);
                }

                painter->setPen(QPen(QColor("#FFFFFF"), 2.0));
                painter->setBrush(reactiveMatch ? QColor("#007AFF") : QColor("#B4BDCB"));
                painter->drawEllipse(p, r, r);

                // 未连接端口中央细亮点
                if (!reactiveMatch) {
                    painter->setPen(Qt::NoPen);
                    painter->setBrush(accent.first);
                    painter->drawEllipse(p, r * 0.36, r * 0.36);
                }
            }
        }
        if (ngo.nodeState().connectionForReaction()) {
            ngo.nodeState().resetConnectionForReaction();
        }
    }

    void drawFilledConnectionPoints(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto &model = ngo.graphModel();
        const auto nodeId = ngo.nodeId();
        auto &geometry = ngo.nodeScene()->nodeGeometry();
        const auto accent = accentForNode(model, nodeId);

        for (QtNodes::PortType portType : {QtNodes::PortType::Out, QtNodes::PortType::In}) {
            const auto countRole = (portType == QtNodes::PortType::Out)
                                       ? QtNodes::NodeRole::OutPortCount
                                       : QtNodes::NodeRole::InPortCount;
            const size_t n = model.nodeData(nodeId, countRole).toUInt();
            for (QtNodes::PortIndex portIndex = 0; portIndex < n; ++portIndex) {
                if (model.connections(nodeId, portType, portIndex).empty()) continue;
                const QPointF p = geometry.portPosition(nodeId, portType, portIndex);
                const QColor dotColor = (portType == QtNodes::PortType::Out)
                                            ? accent.first
                                            : QColor("#007AFF");
                painter->setPen(QPen(QColor("#FFFFFF"), 2.0));
                painter->setBrush(dotColor);
                painter->drawEllipse(p, 5.0, 5.0);
            }
        }
    }

    void drawNodeCaption(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto &model = ngo.graphModel();
        const auto nodeId = ngo.nodeId();
        if (!model.nodeData(nodeId, QtNodes::NodeRole::CaptionVisible).toBool()) return;

        auto &geometry = ngo.nodeScene()->nodeGeometry();
        const QString nickname = model.nodeData(nodeId, QtNodes::NodeRole::Label).toString();
        const QString name = model.nodeData(nodeId, QtNodes::NodeRole::Caption).toString();

        QFont f = painter->font();
        f.setWeight(nickname.isEmpty() ? QFont::DemiBold : QFont::Normal);
        f.setItalic(!nickname.isEmpty());
        const QFontMetricsF metrics(f);
        const QRectF bounding = metrics.boundingRect(name);
        const QRectF capRect = geometry.captionRect(nodeId);
        const QPointF capPos = geometry.captionPosition(nodeId);
        const double centerX = capPos.x() + capRect.width() / 2.0;

        painter->save();
        painter->setFont(f);
        painter->setPen(QColor("#1D1D1F"));
        painter->drawText(QPointF(centerX - bounding.width() / 2.0, capPos.y() + 1.0), name);
        painter->restore();
    }

    void drawNodeLabel(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto &model = ngo.graphModel();
        const auto nodeId = ngo.nodeId();
        if (!model.nodeData(nodeId, QtNodes::NodeRole::LabelVisible).toBool()) return;

        auto &geometry = ngo.nodeScene()->nodeGeometry();
        const QString nickname = model.nodeData(nodeId, QtNodes::NodeRole::Label).toString();
        QFont f = painter->font();
        f.setWeight(QFont::DemiBold);
        f.setItalic(false);
        const QFontMetricsF metrics(f);
        const QRectF bounding = metrics.boundingRect(nickname);
        const QRectF capRect = geometry.captionRect(nodeId);
        const QPointF capPos = geometry.captionPosition(nodeId);
        const double centerX = capPos.x() + capRect.width() / 2.0;
        const double y = capPos.y() - metrics.height() - 2.0;

        painter->save();
        painter->setFont(f);
        painter->setPen(QColor("#1D1D1F"));
        painter->drawText(QPointF(centerX - bounding.width() / 2.0, y), nickname);
        painter->restore();
    }

    void drawEntryLabels(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto &model = ngo.graphModel();
        const auto nodeId = ngo.nodeId();
        auto &geometry = ngo.nodeScene()->nodeGeometry();
        QFont f = painter->font();
        f.setWeight(QFont::Normal);
        f.setItalic(false);
        painter->setFont(f);

        for (QtNodes::PortType portType : {QtNodes::PortType::Out, QtNodes::PortType::In}) {
            const unsigned int n = model.nodeData<unsigned int>(
                nodeId,
                (portType == QtNodes::PortType::Out) ? QtNodes::NodeRole::OutPortCount
                                                     : QtNodes::NodeRole::InPortCount);
            for (QtNodes::PortIndex portIndex = 0; portIndex < n; ++portIndex) {
                const bool connected = !model.connections(nodeId, portType, portIndex).empty();
                const QPointF p = geometry.portTextPosition(nodeId, portType, portIndex);
                painter->setPen(connected ? QColor("#1D1D1F") : QColor("#6E7482"));

                QString text;
                if (model.portData<bool>(nodeId, portType, portIndex, QtNodes::PortRole::CaptionVisible)) {
                    text = model.portData<QString>(nodeId, portType, portIndex, QtNodes::PortRole::Caption);
                } else {
                    text = model.portData(nodeId, portType, portIndex, QtNodes::PortRole::DataType)
                               .value<QtNodes::NodeDataType>()
                               .name;
                }
                painter->drawText(p, text);
            }
        }
    }

    void drawResizeRect(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto &model = ngo.graphModel();
        const auto nodeId = ngo.nodeId();
        if (!(model.nodeFlags(nodeId) & QtNodes::NodeFlag::Resizable)) return;

        const QRect r = ngo.nodeScene()->nodeGeometry().resizeHandleRect(nodeId);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(15, 23, 42, 75));
        painter->drawEllipse(QPointF(r.center()), 3.0, 3.0);
    }

    void drawProcessingIndicator(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        auto *dfModel = dynamic_cast<QtNodes::DataFlowGraphModel *>(&ngo.graphModel());
        if (!dfModel) return;
        const auto nodeId = ngo.nodeId();
        auto *delegate = dfModel->delegateModel<QtNodes::NodeDelegateModel>(nodeId);
        if (!delegate || delegate->processingStatus() == QtNodes::NodeProcessingStatus::NoStatus) return;

        const QPixmap pixmap = delegate->processingStatusIcon();
        if (pixmap.isNull()) return;

        const QSize size = ngo.nodeScene()->nodeGeometry().size(nodeId);
        const auto &iconStyle = delegate->nodeStyle().processingIconStyle;
        const qreal iconSize = iconStyle._size;
        const qreal margin = iconStyle._margin;

        auto pos = iconStyle._pos;
        const bool isResizable = ngo.graphModel().nodeFlags(nodeId) & QtNodes::NodeFlag::Resizable;
        if (isResizable && pos == QtNodes::ProcessingIconPos::BottomRight) {
            pos = QtNodes::ProcessingIconPos::BottomLeft;
        }
        const qreal x = (pos == QtNodes::ProcessingIconPos::BottomRight)
                            ? (size.width() - iconSize - margin)
                            : margin;
        painter->drawPixmap(QRect(qRound(x), qRound(size.height() - iconSize - margin),
                                  qRound(iconSize), qRound(iconSize)),
                            pixmap);
    }

    void drawValidationBadge(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        // 所有异常/警告/旁路/耗时胶囊统一由 drawProgressValue 合并绘制，防止重叠
        Q_UNUSED(painter);
        Q_UNUSED(ngo);
    }

    void drawProgressValue(QPainter *painter, QtNodes::NodeGraphicsObject &ngo) const
    {
        const auto nodeId = ngo.nodeId();
        const auto &model = ngo.graphModel();
        QString progress = model.nodeData(nodeId, QtNodes::NodeRole::ProgressValue).toString();
        const QVariant valVar = model.nodeData(nodeId, QtNodes::NodeRole::ValidationState);
        auto valState = valVar.canConvert<QtNodes::NodeValidationState>()
                            ? valVar.value<QtNodes::NodeValidationState>()._state
                            : QtNodes::NodeValidationState::State::Valid;
        if (valState != QtNodes::NodeValidationState::State::Error && hasCustomError(model, nodeId)) {
            valState = QtNodes::NodeValidationState::State::Error;
        }
        const bool bypassed = isNodeBypassed(model, nodeId);
        const bool isError = valState == QtNodes::NodeValidationState::State::Error;
        const bool isWarning = valState == QtNodes::NodeValidationState::State::Warning;

        QString text;
        QColor bg(QStringLiteral("#ECFDF3"));
        QColor bd(QStringLiteral("#86EFAC"));
        QColor fg(QStringLiteral("#15803D"));

        if (isError) {
            text = QStringLiteral("异常");
            bg = QColor(QStringLiteral("#FFECEA"));
            bd = QColor(QStringLiteral("#FF3B30"));
            fg = QColor(QStringLiteral("#C62828"));
        } else if (bypassed) {
            text = QStringLiteral("旁路");
            bg = QColor(QStringLiteral("#FFF4E5"));
            bd = QColor(QStringLiteral("#FCD34D"));
            fg = QColor(QStringLiteral("#B45309"));
        } else if (isWarning) {
            text = (!progress.isEmpty() && progress != QStringLiteral("警告"))
                       ? QStringLiteral("警告 · ") + progress
                       : QStringLiteral("警告");
            bg = QColor(QStringLiteral("#FFF4E5"));
            bd = QColor(QStringLiteral("#FF9500"));
            fg = QColor(QStringLiteral("#B25E00"));
        } else {
            text = progress;
        }
        if (text.isEmpty()) return;

        QFont font = painter->font();
        font.setWeight(QFont::DemiBold);
        font.setPointSizeF(7.5);
        font.setItalic(false);
        const QFontMetricsF fm(font);
        const qreal w = fm.horizontalAdvance(text) + 14.0;
        const QRectF pill(10.0, -9.0, w, 17.0);

        painter->save();
        painter->setFont(font);
        painter->setPen(QPen(bd, 1.0));
        painter->setBrush(bg);
        painter->drawRoundedRect(pill, 8.5, 8.5);
        painter->setPen(fg);
        painter->drawText(pill, Qt::AlignCenter, text);
        painter->restore();
    }

    QHash<QString, QPair<QColor, QColor>> accentByType_;
};

/// Pro Graphite Apple 风格连线画笔：柔和光晕、顺滑圆帽贝塞尔曲线与精致端珠
class ProConnectionPainter final : public QtNodes::AbstractConnectionPainter
{
public:
    void paint(QPainter *painter, QtNodes::ConnectionGraphicsObject const &cgo) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const auto cubic = cubicPath(cgo);
        const auto &state = cgo.connectionState();
        const bool sketching = state.requiresPort() || state.frozen();
        const bool hovered = state.hovered();
        const bool selected = cgo.isSelected();

        if (sketching) {
            // 拖拽连线中：柔和蓝外晕 + 清晰虚线
            QPen halo(QColor(0, 122, 255, 42), 6.5, Qt::SolidLine, Qt::RoundCap);
            painter->setPen(halo);
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(cubic);

            QPen dash(QColor("#007AFF"), 2.2, Qt::DashLine, Qt::RoundCap);
            dash.setDashPattern({5.0, 5.0});
            painter->setPen(dash);
            painter->drawPath(cubic);
        } else {
            // 极淡柔和投影，让连线在浅灰白画布上清透立体
            QPen shadow(QColor(15, 23, 42, 20), 4.0, Qt::SolidLine, Qt::RoundCap);
            painter->setPen(shadow);
            painter->setBrush(Qt::NoBrush);
            painter->drawPath(cubic.translated(0.0, 1.4));

            if (selected || hovered) {
                QPen outerGlow(QColor(0, 122, 255, selected ? 52 : 34), 8.0, Qt::SolidLine, Qt::RoundCap);
                painter->setPen(outerGlow);
                painter->drawPath(cubic);
            }

            const QColor lineColor = (selected || hovered) ? QColor("#007AFF") : QColor("#94A0B4");
            const qreal width = (selected || hovered) ? 2.6 : 2.1;
            QPen mainPen(lineColor, width, Qt::SolidLine, Qt::RoundCap);
            painter->setPen(mainPen);
            painter->drawPath(cubic);
        }

        // 精致小端珠
        const QColor capColor = (sketching || selected || hovered) ? QColor("#007AFF") : QColor("#8A96AA");
        painter->setPen(QPen(QColor("#FFFFFF"), 1.3));
        painter->setBrush(capColor);
        painter->drawEllipse(cgo.out(), 3.2, 3.2);
        painter->drawEllipse(cgo.in(), 3.2, 3.2);

        painter->restore();
    }

    QPainterPath getPainterStroke(QtNodes::ConnectionGraphicsObject const &connection) const override
    {
        const auto cubic = cubicPath(connection);
        const QPointF &out = connection.endPoint(QtNodes::PortType::Out);
        QPainterPath result(out);
        constexpr unsigned int segments = 20;
        for (unsigned int i = 0; i < segments; ++i) {
            result.lineTo(cubic.pointAtPercent(double(i + 1) / segments));
        }
        QPainterPathStroker stroker;
        stroker.setWidth(12.0);
        return stroker.createStroke(result);
    }

private:
    static QPainterPath cubicPath(QtNodes::ConnectionGraphicsObject const &connection)
    {
        const QPointF &in = connection.endPoint(QtNodes::PortType::In);
        const QPointF &out = connection.endPoint(QtNodes::PortType::Out);
        const auto c1c2 = connection.pointsC1C2();
        QPainterPath cubic(out);
        cubic.cubicTo(c1c2.first, c1c2.second, in);
        return cubic;
    }
};

} // namespace StudioPainters
