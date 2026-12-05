#include "PythonProcessEnvironment.h"

#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QTimer>

namespace {

quint64 allocateJobId()
{
    static quint64 counter = 1;
    return counter++;
}

QString daemonScriptPath()
{
    const QString runtimeCopy = QCoreApplication::applicationDirPath()
                                + QStringLiteral("/shared/python_worker_daemon.py");
    if (QFileInfo::exists(runtimeCopy)) {
        return runtimeCopy;
    }
    return {};
}

} // namespace

// ======================== PythonWorkerProcess ========================

PythonWorkerProcess::PythonWorkerProcess(QObject *parent)
    : QObject(parent)
{
}

PythonWorkerProcess::~PythonWorkerProcess()
{
    kill();
}

void PythonWorkerProcess::setProcessEnvironment(const QProcessEnvironment &environment)
{
    env_ = environment;
}

void PythonWorkerProcess::start(const QString &program, const QStringList &arguments)
{
    if (state_ != QProcess::NotRunning) {
        kill();
    }

    program_ = program;
    scriptPath_ = arguments.isEmpty() ? QString() : arguments.last();
    stdinBuffer_.clear();
    stdoutBuffer_.clear();
    stderrBuffer_.clear();
    dispatched_ = false;
    jobId_ = allocateJobId();

    if (program_.trimmed().isEmpty() || daemonScriptPath().isEmpty()) {
        const quint64 currentId = jobId_;
        state_ = QProcess::Starting;
        QTimer::singleShot(0, this, [this, currentId] { failToStartFromPool(currentId); });
        return;
    }

    state_ = QProcess::Running;
    const quint64 currentId = jobId_;
    QTimer::singleShot(0, this, [this, currentId] {
        if (state_ == QProcess::Running && jobId_ == currentId) {
            Q_EMIT started();
        }
    });
}

qint64 PythonWorkerProcess::write(const QByteArray &data)
{
    if (state_ != QProcess::Running) {
        return -1;
    }
    stdinBuffer_.append(data);
    return data.size();
}

void PythonWorkerProcess::closeWriteChannel()
{
    if (state_ != QProcess::Running || dispatched_) {
        return;
    }
    dispatched_ = true;
    PythonWorkerPool::instance().submit(this, jobId_, scriptPath_, stdinBuffer_);
    stdinBuffer_.clear();
}

QByteArray PythonWorkerProcess::readAllStandardOutput()
{
    QByteArray out;
    out.swap(stdoutBuffer_);
    return out;
}

QByteArray PythonWorkerProcess::readAllStandardError()
{
    QByteArray err;
    err.swap(stderrBuffer_);
    return err;
}

void PythonWorkerProcess::kill()
{
    if (state_ == QProcess::NotRunning) {
        return;
    }
    const quint64 cancelledId = jobId_;
    jobId_ = allocateJobId();
    state_ = QProcess::NotRunning;
    dispatched_ = false;
    stdinBuffer_.clear();
    PythonWorkerPool::instance().cancel(cancelledId);
}

bool PythonWorkerProcess::waitForFinished(int msecs)
{
    if (state_ == QProcess::NotRunning) {
        return true;
    }
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool done = false;
    const auto c1 = QObject::connect(this, &PythonWorkerProcess::finished, &loop, [&] {
        done = true;
        loop.quit();
    });
    const auto c2 = QObject::connect(this, &PythonWorkerProcess::errorOccurred, &loop, [&] {
        loop.quit();
    });
    if (msecs >= 0) {
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(msecs);
    }
    loop.exec();
    QObject::disconnect(c1);
    QObject::disconnect(c2);
    return done || state_ == QProcess::NotRunning;
}

void PythonWorkerProcess::completeFromPool(quint64 jobId,
                                           int exitCode,
                                           QProcess::ExitStatus exitStatus,
                                           const QByteArray &stdoutBytes,
                                           const QByteArray &stderrBytes,
                                           double elapsedMs)
{
    if (state_ != QProcess::Running || jobId_ != jobId) {
        return;
    }
    stdoutBuffer_ = stdoutBytes;
    stderrBuffer_ = stderrBytes;
    lastElapsedMs_ = elapsedMs;
    state_ = QProcess::NotRunning;
    dispatched_ = false;
    Q_EMIT finished(exitCode, exitStatus);
    Q_EMIT PythonWorkerPool::instance().jobSettled();
}

void PythonWorkerProcess::failToStartFromPool(quint64 jobId)
{
    if (jobId_ != jobId || state_ == QProcess::NotRunning) {
        return;
    }
    state_ = QProcess::NotRunning;
    dispatched_ = false;
    Q_EMIT errorOccurred(QProcess::FailedToStart);
    Q_EMIT PythonWorkerPool::instance().jobSettled();
}

// ======================== PythonWorkerPool ========================

PythonWorkerPool &PythonWorkerPool::instance()
{
    static PythonWorkerPool pool;
    return pool;
}

PythonWorkerPool::PythonWorkerPool(QObject *parent)
    : QObject(parent)
{
}

PythonWorkerPool::~PythonWorkerPool()
{
    shutdown();
}

void PythonWorkerPool::warmUp(int workerCount)
{
    if (shuttingDown_) {
        return;
    }
    ensureSlots(qBound(1, workerCount, 4));
    for (auto &slot : slots_) {
        startDaemon(slot);
    }
}

void PythonWorkerPool::shutdown()
{
    shuttingDown_ = true;
    queue_.clear();
    for (auto &slot : slots_) {
        slot.activeJobId = 0;
        slot.activeOwner = nullptr;
        if (!slot.process) {
            continue;
        }
        slot.process->disconnect(this);
        if (slot.process->state() != QProcess::NotRunning) {
            slot.process->closeWriteChannel();
            if (!slot.process->waitForFinished(250)) {
                slot.process->kill();
                slot.process->waitForFinished(200);
            }
        }
        delete slot.process;
        slot.process = nullptr;
    }
    slots_.clear();
}

void PythonWorkerPool::ensureSlots(int count)
{
    while (slots_.size() < count) {
        const int idx = static_cast<int>(slots_.size());
        WorkerSlot slot;
        slot.process = new QProcess(this);
        QObject::connect(slot.process, &QProcess::readyReadStandardOutput, this, [this, idx] {
            handleReadyRead(idx);
        });
        QObject::connect(
            slot.process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this,
            [this, idx](int code, QProcess::ExitStatus status) {
                handleProcessFinished(idx, code, status);
            });
        QObject::connect(
            slot.process, &QProcess::errorOccurred, this, [this, idx](QProcess::ProcessError err) {
                handleProcessError(idx, err);
            });
        slots_.append(slot);
    }
}

bool PythonWorkerPool::startDaemon(WorkerSlot &slot)
{
    if (!slot.process) {
        return false;
    }
    if (slot.process->state() != QProcess::NotRunning) {
        return true;
    }
    const QString daemon = daemonScriptPath();
    if (daemon.isEmpty()) {
        return false;
    }
    slot.readBuffer.clear();
    slot.startingFailed = false;
    slot.process->setProcessEnvironment(pythonProcessEnvironment());
    slot.process->start(
        pythonWorkerExecutable(),
        {QStringLiteral("-X"), QStringLiteral("utf8"), QStringLiteral("-B"), daemon});
    return !slot.startingFailed && slot.process->state() != QProcess::NotRunning;
}

void PythonWorkerPool::submit(PythonWorkerProcess *owner,
                              quint64 jobId,
                              const QString &scriptPath,
                              const QByteArray &stdinBytes)
{
    if (shuttingDown_ || !owner) {
        return;
    }
    ensureSlots(2);
    queue_.append(PendingJob{jobId, owner, scriptPath, stdinBytes});
    pump();
}

void PythonWorkerPool::cancel(quint64 jobId)
{
    for (qsizetype i = queue_.size() - 1; i >= 0; --i) {
        if (queue_.at(i).jobId == jobId) {
            queue_.removeAt(i);
        }
    }
    for (int idx = 0; idx < slots_.size(); ++idx) {
        auto &slot = slots_[idx];
        if (slot.activeJobId == jobId) {
            slot.activeCancelled = true;
            slot.activeOwner = nullptr;
            // 若被取消的慢任务 600ms 后仍霸占常驻槽位，直接终止该进程交由自愈逻辑恢复热槽
            QTimer::singleShot(600, this, [this, idx, jobId] {
                if (shuttingDown_ || idx < 0 || idx >= slots_.size()) {
                    return;
                }
                auto &s = slots_[idx];
                if (s.activeJobId == jobId && s.activeCancelled && s.process
                    && s.process->state() != QProcess::NotRunning) {
                    s.process->kill();
                }
            });
        }
    }
}

void PythonWorkerPool::pump()
{
    if (shuttingDown_ || queue_.isEmpty()) {
        return;
    }

    for (auto &slot : slots_) {
        if (queue_.isEmpty()) {
            break;
        }
        if (slot.activeJobId != 0) {
            continue;
        }

        while (!queue_.isEmpty()) {
            PendingJob job = queue_.takeFirst();
            if (!job.owner || job.owner->activeJobId() != job.jobId
                || job.owner->state() != QProcess::Running) {
                continue;
            }

            // 先绑定槽位任务身份，确保 startDaemon 内同步触发 FailedToStart 时能正确通知 owner
            slot.activeJobId = job.jobId;
            slot.activeOwner = job.owner;
            slot.activeCancelled = false;

            if (!startDaemon(slot)) {
                const bool stillBound = (slot.activeJobId == job.jobId);
                slot.activeJobId = 0;
                slot.activeOwner = nullptr;
                slot.activeCancelled = false;
                if (stillBound) {
                    QPointer<PythonWorkerProcess> target = job.owner;
                    const quint64 id = job.jobId;
                    QTimer::singleShot(0, this, [target, id] {
                        if (target) {
                            target->failToStartFromPool(id);
                        }
                    });
                }
                continue;
            }

            const QJsonObject payload{
                {QStringLiteral("id"), static_cast<qint64>(job.jobId)},
                {QStringLiteral("script"), job.scriptPath},
                {QStringLiteral("stdin_b64"), QString::fromLatin1(job.stdinBytes.toBase64())},
            };
            QByteArray line = QJsonDocument(payload).toJson(QJsonDocument::Compact);
            line.append('\n');
            slot.process->write(line);
            break;
        }
    }
}

void PythonWorkerPool::handleReadyRead(int slotIndex)
{
    if (shuttingDown_ || slotIndex < 0 || slotIndex >= slots_.size()) {
        return;
    }

    auto &slot = slots_[slotIndex];
    if (!slot.process) {
        return;
    }
    slot.readBuffer.append(slot.process->readAllStandardOutput());

    while (true) {
        const qsizetype nl = slot.readBuffer.indexOf('\n');
        if (nl < 0) {
            break;
        }
        const QByteArray rawLine = slot.readBuffer.left(nl).trimmed();
        slot.readBuffer.remove(0, nl + 1);
        if (rawLine.isEmpty()) {
            continue;
        }

        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(rawLine, &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            continue;
        }
        const QJsonObject resp = doc.object();
        const quint64 respId = static_cast<quint64>(resp.value(QStringLiteral("id")).toInteger(0));
        if (!resp.contains(QStringLiteral("exitCode")) || respId == 0
            || respId != slot.activeJobId) {
            continue;
        }

        const int exitCode = resp.value(QStringLiteral("exitCode")).toInt(1);
        const QByteArray outBytes =
            QByteArray::fromBase64(resp.value(QStringLiteral("stdout_b64")).toString().toLatin1());
        const QByteArray errBytes =
            QByteArray::fromBase64(resp.value(QStringLiteral("stderr_b64")).toString().toLatin1());
        const double elapsedMs = resp.value(QStringLiteral("elapsedMs")).toDouble(0.0);

        QPointer<PythonWorkerProcess> owner = slot.activeOwner;
        const quint64 activeId = slot.activeJobId;
        const bool cancelled = slot.activeCancelled;

        // 先释放槽位，使紧随其后的连续调参请求可立即复用同一热进程
        slot.activeJobId = 0;
        slot.activeOwner = nullptr;
        slot.activeCancelled = false;

        if (!cancelled && owner) {
            owner->completeFromPool(
                activeId, exitCode, QProcess::NormalExit, outBytes, errBytes, elapsedMs);
        }

        pump();
    }
}

void PythonWorkerPool::handleProcessFinished(int slotIndex,
                                             int,
                                             QProcess::ExitStatus)
{
    if (shuttingDown_ || slotIndex < 0 || slotIndex >= slots_.size()) {
        return;
    }

    auto &slot = slots_[slotIndex];
    const QByteArray errBytes = slot.process ? slot.process->readAllStandardError() : QByteArray{};
    QPointer<PythonWorkerProcess> owner = slot.activeOwner;
    const quint64 activeId = slot.activeJobId;
    const bool cancelled = slot.activeCancelled;
    const bool startFailed = slot.startingFailed;

    slot.activeJobId = 0;
    slot.activeOwner = nullptr;
    slot.activeCancelled = false;
    slot.readBuffer.clear();

    if (!startFailed && activeId != 0 && !cancelled && owner) {
        owner->completeFromPool(activeId, -1, QProcess::CrashExit, {}, errBytes, 0.0);
    }

    pump();
}

void PythonWorkerPool::handleProcessError(int slotIndex, QProcess::ProcessError error)
{
    if (shuttingDown_ || slotIndex < 0 || slotIndex >= slots_.size()) {
        return;
    }
    if (error != QProcess::FailedToStart) {
        return;
    }

    auto &slot = slots_[slotIndex];
    slot.startingFailed = true;
    QPointer<PythonWorkerProcess> owner = slot.activeOwner;
    const quint64 activeId = slot.activeJobId;
    const bool cancelled = slot.activeCancelled;

    slot.activeJobId = 0;
    slot.activeOwner = nullptr;
    slot.activeCancelled = false;

    if (activeId != 0 && !cancelled && owner) {
        owner->failToStartFromPool(activeId);
    }

    // 清退等待队列中同样无法启动的任务，避免悬挂
    const auto failedQueue = queue_;
    queue_.clear();
    for (const auto &job : failedQueue) {
        if (job.owner) {
            job.owner->failToStartFromPool(job.jobId);
        }
    }
}
