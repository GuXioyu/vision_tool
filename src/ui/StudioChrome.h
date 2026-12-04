#pragma once

#include "ui/SpringMotion.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGraphicsProxyWidget>
#include <QIcon>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>

namespace StudioChrome
{

/// Apple Pro Graphite 悬浮圆角玻璃岛：自绘抗锯齿圆角、半透明深炭灰底与顶部微光描边
class FloatingIsland : public QWidget
{
public:
    explicit FloatingIsland(QWidget *parent = nullptr, int radius = 14)
        : QWidget(parent), radius_(radius)
    {
        setAttribute(Qt::WA_TranslucentBackground);
    }

    void setRadius(int radius)
    {
        radius_ = radius;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QRectF bounds(rect());
        const QRectF panel = bounds.adjusted(1.5, 1.5, -1.5, -2.5);
        const qreal r = qMin<qreal>(radius_, qMin(panel.width(), panel.height()) / 2.0);

        // 底部轻柔投影边，增强浅色悬浮岛的浮空层次
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(15, 23, 42, 16));
        painter.drawRoundedRect(panel.translated(0.0, 1.5).adjusted(-0.5, 0.0, 0.5, 1.0), r + 0.5, r + 0.5);

        QPainterPath path;
        path.addRoundedRect(panel, r, r);

        // Apple Daylight 94% 半透白玻璃底渐变
        QLinearGradient fill(panel.topLeft(), panel.bottomLeft());
        fill.setColorAt(0.0, QColor(255, 255, 255, 244));
        fill.setColorAt(1.0, QColor(248, 250, 253, 240));
        painter.fillPath(path, fill);

        // 外轮廓发丝线描边
        painter.setPen(QPen(QColor(15, 23, 42, 24), 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(panel.adjusted(0.5, 0.5, -0.5, -0.5), r, r);

        // 顶部柔和纯白内高光
        painter.setPen(QPen(QColor(255, 255, 255, 230), 1.0));
        painter.drawLine(QPointF(panel.left() + r, panel.top() + 1.2),
                         QPointF(panel.right() - r, panel.top() + 1.2));
    }

private:
    int radius_;
};

/// 顶部居中灵动胶囊提示（Toast）：保存/复制/导出后带弹簧平滑浮现与淡出
class FloatingToast final : public FloatingIsland
{
public:
    explicit FloatingToast(QWidget *parent)
        : FloatingIsland(parent, 18)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(14, 7, 16, 7);
        layout->setSpacing(8);

        dot_ = new QLabel(this);
        dot_->setFixedSize(8, 8);
        dot_->setStyleSheet(QStringLiteral("background: #34C759; border-radius: 4px;"));

        label_ = new QLabel(this);
        label_->setStyleSheet(QStringLiteral("color: #1D1D1F; font-size: 9.5pt; font-weight: 500;"));

        layout->addWidget(dot_);
        layout->addWidget(label_);

        effect_ = new QGraphicsOpacityEffect(this);
        effect_->setOpacity(0.0);
        setGraphicsEffect(effect_);

        opacityAnim_ = new QPropertyAnimation(effect_, "opacity", this);
        opacityAnim_->setEasingCurve(StudioMotion::appleSpringCurve());

        posAnim_ = new QPropertyAnimation(this, "pos", this);
        posAnim_->setEasingCurve(StudioMotion::appleSpringCurve());

        hideTimer_ = new QTimer(this);
        hideTimer_->setSingleShot(true);
        connect(hideTimer_, &QTimer::timeout, this, &FloatingToast::dismiss);
        connect(opacityAnim_, &QPropertyAnimation::finished, this, [this] {
            if (dismissing_) hide();
        });
        hide();
    }

    void stopAnimations()
    {
        hideTimer_->stop();
        opacityAnim_->stop();
        posAnim_->stop();
        hide();
    }

    void showMessage(const QString &text, const QColor &accent = QColor("#30D158"))
    {
        dismissing_ = false;
        hideTimer_->stop();
        opacityAnim_->stop();
        posAnim_->stop();

        dot_->setStyleSheet(QStringLiteral("background: %1; border-radius: 4px;").arg(accent.name()));
        label_->setText(text);
        adjustSize();

        const QPoint target = restingPosition();
        if (!isVisible()) {
            move(target.x(), target.y() - 10);
            effect_->setOpacity(0.0);
            show();
        }
        raise();

        posAnim_->setDuration(240);
        posAnim_->setStartValue(pos());
        posAnim_->setEndValue(target);
        posAnim_->start();

        opacityAnim_->setDuration(200);
        opacityAnim_->setStartValue(effect_->opacity());
        opacityAnim_->setEndValue(1.0);
        opacityAnim_->start();

        hideTimer_->start(2400);
    }

    void reposition()
    {
        if (!isVisible()) return;
        const QPoint target = restingPosition();
        if (posAnim_->state() == QAbstractAnimation::Running) {
            posAnim_->setEndValue(target);
        } else {
            move(target);
        }
    }

private:
    QPoint restingPosition() const
    {
        const int parentWidth = parentWidget() ? parentWidget()->width() : width();
        return QPoint((parentWidth - width()) / 2, 16);
    }

    void dismiss()
    {
        dismissing_ = true;
        posAnim_->stop();
        posAnim_->setDuration(210);
        posAnim_->setStartValue(pos());
        posAnim_->setEndValue(QPoint(pos().x(), restingPosition().y() - 8));
        posAnim_->start();

        opacityAnim_->stop();
        opacityAnim_->setDuration(210);
        opacityAnim_->setStartValue(effect_->opacity());
        opacityAnim_->setEndValue(0.0);
        opacityAnim_->start();
    }

    QLabel *dot_;
    QLabel *label_;
    QGraphicsOpacityEffect *effect_;
    QPropertyAnimation *opacityAnim_;
    QPropertyAnimation *posAnim_;
    QTimer *hideTimer_;
    bool dismissing_ = false;
};

/// 空画布极简暗室引导卡片：无节点时居中浮现，提供一键打开图片/流程入口，添加节点后自动淡出
class EmptyCanvasOverlay final : public FloatingIsland
{
public:
    explicit EmptyCanvasOverlay(QWidget *parent)
        : FloatingIsland(parent, 20)
    {
        setFixedWidth(360);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(26, 24, 26, 24);
        layout->setSpacing(10);

        auto *badge = new QLabel(this);
        badge->setAlignment(Qt::AlignCenter);
        badge->setFixedSize(56, 56);
        badge->setPixmap(QIcon(QStringLiteral(":/branding/VisionMaster-Personal.png")).pixmap(56, 56));

        auto *title = new QLabel(QStringLiteral("开始构建你的视觉流程"), this);
        title->setAlignment(Qt::AlignCenter);
        title->setStyleSheet(QStringLiteral("color: #1D1D1F; font-size: 12.5pt; font-weight: 600;"));

        auto *subtitle = new QLabel(
            QStringLiteral("从左侧节点库拖入算法节点，或直接把图片/视频文件拖到画布中"), this);
        subtitle->setAlignment(Qt::AlignCenter);
        subtitle->setWordWrap(true);
        subtitle->setStyleSheet(QStringLiteral("color: #6E7482; font-size: 9.5pt;"));

        auto *actions = new QHBoxLayout;
        actions->setSpacing(10);
        openImageButton = new QPushButton(QStringLiteral("载入图片节点"), this);
        openImageButton->setProperty("accentPrimary", true);
        openFlowButton = new QPushButton(QStringLiteral("打开流程…"), this);
        actions->addWidget(openImageButton, 1);
        actions->addWidget(openFlowButton, 1);

        layout->addWidget(badge, 0, Qt::AlignHCenter);
        layout->addWidget(title);
        layout->addWidget(subtitle);
        layout->addSpacing(6);
        layout->addLayout(actions);

        setAcceptDrops(true);
        effect_ = new QGraphicsOpacityEffect(this);
        effect_->setOpacity(1.0);
        setGraphicsEffect(effect_);
        fadeAnim_ = new QPropertyAnimation(effect_, "opacity", this);
        fadeAnim_->setDuration(220);
        fadeAnim_->setEasingCurve(StudioMotion::appleSpringCurve());
        connect(fadeAnim_, &QPropertyAnimation::finished, this, [this] {
            if (!targetVisible_) hide();
        });
    }

    void stopAnimations()
    {
        fadeAnim_->stop();
    }

    void setShown(bool visible)
    {
        if (targetVisible_ == visible && isVisible() == visible) return;
        targetVisible_ = visible;
        fadeAnim_->stop();
        if (visible) {
            show();
            raise();
            fadeAnim_->setStartValue(effect_->opacity());
            fadeAnim_->setEndValue(1.0);
            fadeAnim_->start();
        } else {
            fadeAnim_->setStartValue(effect_->opacity());
            fadeAnim_->setEndValue(0.0);
            fadeAnim_->start();
        }
    }

    QPushButton *openImageButton = nullptr;
    QPushButton *openFlowButton = nullptr;
    std::function<bool(const QMimeData *)> canAcceptDrop;
    std::function<void(const QMimeData *, const QPoint &)> onForwardDrop;

protected:
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (canAcceptDrop && canAcceptDrop(event->mimeData())) {
            event->acceptProposedAction();
            return;
        }
        FloatingIsland::dragEnterEvent(event);
    }

    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (canAcceptDrop && canAcceptDrop(event->mimeData())) {
            event->acceptProposedAction();
            return;
        }
        FloatingIsland::dragMoveEvent(event);
    }

    void dropEvent(QDropEvent *event) override
    {
        if (canAcceptDrop && onForwardDrop && canAcceptDrop(event->mimeData())) {
            const QPoint parentPos = mapToParent(event->position().toPoint());
            onForwardDrop(event->mimeData(), parentPos);
            event->acceptProposedAction();
            return;
        }
        FloatingIsland::dropEvent(event);
    }

private:
    QGraphicsOpacityEffect *effect_;
    QPropertyAnimation *fadeAnim_;
    bool targetVisible_ = true;
};

/// 精致的 1px 悬浮岛内竖向分隔线
inline QFrame *makeIslandDivider(QWidget *parent)
{
    auto *line = new QFrame(parent);
    line->setFixedSize(1, 16);
    line->setStyleSheet(QStringLiteral("background: rgba(15, 23, 42, 24); border: 0;"));
    return line;
}

/// 节点右上角删除按钮平滑淡入控制器：悬停节点或选中时渐显，移开后柔和淡出并关闭命中
class NodeDeleteFadeController final : public QObject
{
public:
    NodeDeleteFadeController(QWidget *button,
                             QGraphicsProxyWidget *proxy,
                             std::function<void()> onHoverChanged,
                             QObject *parent)
        : QObject(parent)
        , button_(button)
        , proxy_(proxy)
        , onHoverChanged_(std::move(onHoverChanged))
    {
        proxy_->setOpacity(0.0);
        proxy_->setVisible(false);
        anim_ = new QPropertyAnimation(proxy_, "opacity", this);
        anim_->setEasingCurve(StudioMotion::appleSpringCurve());
        connect(anim_, &QPropertyAnimation::finished, this, [this] {
            if (!visible_) {
                proxy_->setVisible(false);
            }
        });
        button_->installEventFilter(this);
    }

    void setTargetVisible(bool visible)
    {
        if (visible_ == visible) return;
        visible_ = visible;
        anim_->stop();
        if (visible) {
            proxy_->setVisible(true);
        }
        anim_->setDuration(visible ? 160 : 210);
        anim_->setStartValue(proxy_->opacity());
        anim_->setEndValue(visible ? 1.0 : 0.0);
        anim_->start();
    }

    bool isButtonHovered() const { return buttonHovered_; }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (obj == button_) {
            if (event->type() == QEvent::Enter) {
                buttonHovered_ = true;
                if (onHoverChanged_) onHoverChanged_();
            } else if (event->type() == QEvent::Leave) {
                buttonHovered_ = false;
                if (onHoverChanged_) onHoverChanged_();
            }
        }
        return QObject::eventFilter(obj, event);
    }

private:
    QWidget *button_;
    QGraphicsProxyWidget *proxy_;
    std::function<void()> onHoverChanged_;
    QPropertyAnimation *anim_;
    bool visible_ = false;
    bool buttonHovered_ = false;
};

} // namespace StudioChrome
