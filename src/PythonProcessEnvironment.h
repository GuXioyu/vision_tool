#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

inline QString pythonWorkerExecutable()
{
    const QString bundled = QCoreApplication::applicationDirPath()
                            + QStringLiteral("/python_worker/python.exe");
    return QFileInfo(bundled).isFile() ? bundled : QStringLiteral(OCR_PYTHON_EXECUTABLE);
}

inline QProcessEnvironment pythonProcessEnvironment()
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString packageDirectory =
        QCoreApplication::applicationDirPath() + QStringLiteral("/python_packages");
    const QString existingPythonPath = environment.value(QStringLiteral("PYTHONPATH"));
    const QString pythonPath = existingPythonPath.isEmpty()
                                   ? packageDirectory
                                   : packageDirectory + QDir::listSeparator() + existingPythonPath;
    environment.insert(QStringLiteral("PYTHONPATH"), pythonPath);
    return environment;
}

/// 兼容 QProcess 单次调用语义的常驻 Python 工作进程任务封装，消除每次 300ms 进程冷启动开销
class PythonWorkerProcess final : public QObject
{
    Q_OBJECT

public:
    explicit PythonWorkerProcess(QObject *parent = nullptr);
    ~PythonWorkerProcess() override;

    void setProcessEnvironment(const QProcessEnvironment &environment);
    QProcess::ProcessState state() const { return state_; }

    void start(const QString &program, const QStringList &arguments);
    qint64 write(const QByteArray &data);
    void closeWriteChannel();

    QByteArray readAllStandardOutput();
    QByteArray readAllStandardError();

    void kill();
    bool waitForFinished(int msecs = 30000);

    quint64 activeJobId() const { return jobId_; }
    double lastElapsedMs() const { return lastElapsedMs_; }

Q_SIGNALS:
    void started();
    void finished(int exitCode, QProcess::ExitStatus exitStatus);
    void errorOccurred(QProcess::ProcessError error);

private:
    friend class PythonWorkerPool;
    void completeFromPool(quint64 jobId,
                          int exitCode,
                          QProcess::ExitStatus exitStatus,
                          const QByteArray &stdoutBytes,
                          const QByteArray &stderrBytes,
                          double elapsedMs);
    void failToStartFromPool(quint64 jobId);

    QProcessEnvironment env_;
    QProcess::ProcessState state_ = QProcess::NotRunning;
    quint64 jobId_ = 0;
    bool dispatched_ = false;
    QString program_;
    QString scriptPath_;
    QByteArray stdinBuffer_;
    QByteArray stdoutBuffer_;
    QByteArray stderrBuffer_;
    double lastElapsedMs_ = 0.0;
};

/// 管理后台常驻 Python 守护进程池（预加载 cv2 / numpy，支持多路并发与崩溃自愈）
class PythonWorkerPool final : public QObject
{
    Q_OBJECT

public:
    static PythonWorkerPool &instance();

    void warmUp(int workerCount = 2);
    void shutdown();

    void submit(PythonWorkerProcess *owner,
                quint64 jobId,
                const QString &scriptPath,
                const QByteArray &stdinBytes);
    void cancel(quint64 jobId);

Q_SIGNALS:
    void jobSettled();

private:
    explicit PythonWorkerPool(QObject *parent = nullptr);
    ~PythonWorkerPool() override;

    struct PendingJob {
        quint64 jobId = 0;
        QPointer<PythonWorkerProcess> owner;
        QString scriptPath;
        QByteArray stdinBytes;
    };

    struct WorkerSlot {
        QProcess *process = nullptr;
        QByteArray readBuffer;
        quint64 activeJobId = 0;
        PythonWorkerProcess *activeOwner = nullptr;
        bool activeCancelled = false;
        bool startingFailed = false;
    };

    void ensureSlots(int count);
    bool startDaemon(WorkerSlot &slot);
    void pump();
    void handleReadyRead(int slotIndex);
    void handleProcessFinished(int slotIndex, int exitCode, QProcess::ExitStatus exitStatus);
    void handleProcessError(int slotIndex, QProcess::ProcessError error);

    QList<WorkerSlot> slots_;
    QList<PendingJob> queue_;
    quint64 nextSeq_ = 1;
    bool shuttingDown_ = false;
};
