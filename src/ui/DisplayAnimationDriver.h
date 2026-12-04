#pragma once

#include <QAbstractAnimation>
#include <QElapsedTimer>
#include <QScreen>
#include <QTimer>
#include <QWidget>

#ifdef Q_OS_WIN
#include <QWinEventNotifier>
#include <qt_windows.h>
#endif

#include <cmath>

// Match the current display only while Qt Widgets animations are running.
class DisplayAnimationDriver final : public QAnimationDriver
{
public:
    explicit DisplayAnimationDriver(const QWidget &window) : window_(window)
    {
        fallback_.setTimerType(Qt::PreciseTimer);
        connect(&fallback_, &QTimer::timeout, this, [this] { advance(); });
#ifdef Q_OS_WIN
        nativeTimer_ = CreateWaitableTimerExW(nullptr, nullptr,
            CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);
        if (nativeTimer_) {
            notifier_.setHandle(nativeTimer_);
            connect(&notifier_, &QWinEventNotifier::activated, this, [this] {
                if (!isRunning()) return;
                advance();
                if (isRunning() && !fallback_.isActive()) armNativeTimer();
            });
        }
#endif
    }

    ~DisplayAnimationDriver() override
    {
        uninstall();
#ifdef Q_OS_WIN
        notifier_.setEnabled(false);
        if (nativeTimer_) CloseHandle(nativeTimer_);
#endif
    }

    qint64 elapsed() const override { return clock_.isValid() ? clock_.elapsed() : 0; }

protected:
    void start() override
    {
        const auto *screen = window_.screen();
        const qreal reported = screen ? screen->refreshRate() : 0;
        const qreal hz = std::isfinite(reported) && reported >= 24 && reported <= 1000
            ? reported : 60;
        fallback_.setInterval(qMax(1, qRound(1000.0 / hz)));
        clock_.start();
        QAnimationDriver::start();
#ifdef Q_OS_WIN
        if (nativeTimer_) {
            periodNs_ = std::llround(1'000'000'000.0 / hz);
            notifier_.setEnabled(true);
            armNativeTimer();
            return;
        }
#endif
        fallback_.start();
    }

    void stop() override
    {
        fallback_.stop();
#ifdef Q_OS_WIN
        notifier_.setEnabled(false);
        if (nativeTimer_) CancelWaitableTimer(nativeTimer_);
#endif
        QAnimationDriver::stop();
    }

private:
#ifdef Q_OS_WIN
    void armNativeTimer()
    {
        const qint64 now = clock_.nsecsElapsed();
        // Arm to the next cadence boundary, skipping missed ticks rather than
        // queueing catch-up work. Win32 takes relative time in 100 ns units.
        const qint64 remaining = periodNs_ - now % periodNs_;
        LARGE_INTEGER delay;
        delay.QuadPart = -qMax<qint64>(1, (remaining + 99) / 100);
        if (!SetWaitableTimer(nativeTimer_, &delay, 0, nullptr, nullptr, FALSE)) {
            notifier_.setEnabled(false);
            fallback_.start();
        }
    }

    HANDLE nativeTimer_ = nullptr;
    QWinEventNotifier notifier_;
    qint64 periodNs_ = 0;
#endif
    const QWidget &window_;
    QTimer fallback_;
    QElapsedTimer clock_;
};
