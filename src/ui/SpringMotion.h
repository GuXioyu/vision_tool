#pragma once

#include <QAbstractAnimation>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QGraphicsView>
#include <QOpenGLWidget>
#include <QScreen>
#include <QSurfaceFormat>
#include <QWidget>

#include <cmath>
#include <functional>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace StudioMotion
{

/// Apple 风格临界微阻尼弹簧缓动函数（无捕获函数指针，供 QEasingCurve::setCustomType 使用）
inline qreal appleSpringEase(qreal t)
{
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    // 对应 stiffness ≈ 272, damping ≈ 30 的柔和 Apple 弹簧响应
    constexpr qreal omega = 16.5;
    constexpr qreal zeta = 0.91;
    const qreal time = t * 0.60;
    const qreal wd = omega * std::sqrt(1.0 - zeta * zeta);
    const qreal decay = std::exp(-zeta * omega * time);
    qreal value = 1.0 - decay * (std::cos(wd * time) + (zeta * omega / wd) * std::sin(wd * time));
    if (t > 0.85) {
        const qreal blend = (t - 0.85) / 0.15;
        value = value * (1.0 - blend) + blend;
    }
    return value;
}

/// 生成 Apple 风格的阻尼弹簧缓动曲线
inline QEasingCurve appleSpringCurve()
{
    QEasingCurve curve;
    curve.setCustomType(&appleSpringEase);
    return curve;
}

/// 连续物理弹簧数值驱动器：支持在动画运行中随时变更目标值，保持速度连续不打断
/// 依赖全局 QAnimationDriver（240Hz 显示器同步驱动）逐帧步进
class SpringValue final : public QAbstractAnimation
{
public:
    explicit SpringValue(QObject *parent = nullptr,
                         qreal stiffness = 320.0,
                         qreal damping = 32.0,
                         qreal epsilon = 0.0005)
        : QAbstractAnimation(parent)
        , stiffness_(stiffness)
        , damping_(damping)
        , epsilon_(epsilon)
    {
    }

    int duration() const override { return -1; }

    qreal value() const { return value_; }
    qreal target() const { return target_; }
    qreal velocity() const { return velocity_; }

    /// 立即设定当前值与目标值并停止运动
    void snapTo(qreal value)
    {
        stop();
        value_ = value;
        target_ = value;
        velocity_ = 0.0;
        lastNs_ = -1;
    }

    /// 平滑追赶新目标值（若正在运行则保留当前速度无缝衔接）
    void animateTo(qreal target)
    {
        target_ = target;
        if (std::abs(target_ - value_) < epsilon_ && std::abs(velocity_) < epsilon_) {
            snapTo(target_);
            if (onChanged) onChanged(value_);
            if (onSettled) onSettled();
            return;
        }
        if (state() != Running) {
            clock_.start();
            lastNs_ = 0;
            start();
        }
    }

    std::function<void(qreal)> onChanged;
    std::function<void()> onSettled;

protected:
    void updateCurrentTime(int) override
    {
        if (!clock_.isValid() || lastNs_ < 0) {
            clock_.start();
            lastNs_ = 0;
            return;
        }
        const qint64 nowNs = clock_.nsecsElapsed();
        const qreal dt = qBound(0.00025, (nowNs - lastNs_) * 1e-9, 0.032);
        lastNs_ = nowNs;

        // 使用半隐式欧拉多子步积分，保证高刚度弹簧在 240Hz 下稳定平滑无量化抖动
        constexpr int substeps = 2;
        const qreal h = dt / substeps;
        for (int i = 0; i < substeps; ++i) {
            const qreal force = (target_ - value_) * stiffness_;
            const qreal accel = force - velocity_ * damping_;
            velocity_ += accel * h;
            value_ += velocity_ * h;
        }

        const bool settled = std::abs(target_ - value_) < epsilon_
                             && std::abs(velocity_) < epsilon_ * 8.0;
        if (settled) {
            value_ = target_;
            velocity_ = 0.0;
            if (onChanged) onChanged(value_);
            stop();
            if (onSettled) onSettled();
            return;
        }
        if (onChanged) onChanged(value_);
    }

    void updateState(State newState, State oldState) override
    {
        if (newState == Stopped && oldState == Running) {
            lastNs_ = -1;
        }
    }

private:
    qreal stiffness_;
    qreal damping_;
    qreal epsilon_;
    qreal value_ = 1.0;
    qreal target_ = 1.0;
    qreal velocity_ = 0.0;
    QElapsedTimer clock_;
    qint64 lastNs_ = -1;
};

/// 配置全局 OpenGL 4x MSAA 与 8-bit 模板缓冲默认格式（需在 QApplication 构造前调用）
inline void configureDefaultGpuFormat()
{
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setSamples(4);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSwapBehavior(QSurfaceFormat::DoubleBuffer);
    format.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(format);
}

/// 为 QGraphicsView 安装 OpenGL 4x MSAA 硬件加速视口，让 240Hz 缩放与平移满帧运行
inline void installGpuViewport(QGraphicsView *view)
{
    if (!view) return;
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setSamples(4);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSwapBehavior(QSurfaceFormat::DoubleBuffer);
    format.setSwapInterval(1);

    auto *glViewport = new QOpenGLWidget(view);
    glViewport->setFormat(format);
    glViewport->setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
    view->setViewport(glViewport);
    // OpenGL 视口配合 FullViewportUpdate 避免双缓冲局部残影，同时由 GPU 毫秒级合成
    view->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    view->setCacheMode(QGraphicsView::CacheNone);
}

/// 在 Windows 10/11 上将原生标题栏融入当前主题（支持浅色/深色自定义标题栏色）
inline void applyWindowsTitleBar(QWidget &window,
                                 bool darkMode = false,
                                 QColor captionColor = QColor("#F5F6F9"),
                                 QColor borderColor = QColor("#D8DEE6"))
{
#ifdef Q_OS_WIN
    using DwmSetWindowAttributeFn = HRESULT(WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
    static const auto dwmSetAttr = []() -> DwmSetWindowAttributeFn {
        if (HMODULE module = LoadLibraryW(L"dwmapi.dll")) {
            return reinterpret_cast<DwmSetWindowAttributeFn>(
                GetProcAddress(module, "DwmSetWindowAttribute"));
        }
        return nullptr;
    }();
    if (!dwmSetAttr) return;

    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    if (!hwnd) return;

    const BOOL darkFlag = darkMode ? TRUE : FALSE;
    // 20 = Win10 2004+/Win11 DWMWA_USE_IMMERSIVE_DARK_MODE；19 = 旧版 Win10 兼容
    dwmSetAttr(hwnd, 20, &darkFlag, sizeof(darkFlag));
    dwmSetAttr(hwnd, 19, &darkFlag, sizeof(darkFlag));

    // 35 = Win11 DWMWA_CAPTION_COLOR（COLORREF 为 0x00BBGGRR）
    const COLORREF colorRef = RGB(captionColor.red(), captionColor.green(), captionColor.blue());
    dwmSetAttr(hwnd, 35, &colorRef, sizeof(colorRef));
    // 34 = Win11 DWMWA_BORDER_COLOR
    const COLORREF borderRef = RGB(borderColor.red(), borderColor.green(), borderColor.blue());
    dwmSetAttr(hwnd, 34, &borderRef, sizeof(borderRef));
#else
    Q_UNUSED(window);
    Q_UNUSED(darkMode);
    Q_UNUSED(captionColor);
    Q_UNUSED(borderColor);
#endif
}

} // namespace StudioMotion
