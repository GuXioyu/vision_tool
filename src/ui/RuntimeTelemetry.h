#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>

namespace StudioTelemetry
{

struct RuntimeLogEntry {
    qint64 seq = 0;
    QString timestamp;
    qint64 nodeId = -1;
    QString nodeType;
    QString caption;
    QString level; // "ok" | "warning" | "error" | "bypass"
    double elapsedMs = -1.0;
    QString message;

    QJsonObject toJson() const
    {
        QJsonObject obj{
            {QStringLiteral("seq"), seq},
            {QStringLiteral("timestamp"), timestamp},
            {QStringLiteral("nodeId"), nodeId},
            {QStringLiteral("nodeType"), nodeType},
            {QStringLiteral("caption"), caption},
            {QStringLiteral("level"), level},
            {QStringLiteral("message"), message},
        };
        if (elapsedMs >= 0.0) {
            obj.insert(QStringLiteral("elapsedMs"), elapsedMs);
        }
        return obj;
    }
};

/// 环形运行日志存储：同时服务画布日志抽屉与本地 AI 接口 GET /api/logs
class RuntimeLogStore final
{
public:
    static constexpr qsizetype maxEntries = 400;

    void append(qint64 nodeId,
                const QString &nodeType,
                const QString &caption,
                const QString &level,
                double elapsedMs,
                const QString &message)
    {
        RuntimeLogEntry entry;
        entry.seq = nextSeq_++;
        entry.timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
        entry.nodeId = nodeId;
        entry.nodeType = nodeType;
        entry.caption = caption;
        entry.level = level;
        entry.elapsedMs = elapsedMs;
        entry.message = message;
        entries_.append(entry);
        if (entries_.size() > maxEntries) {
            entries_.remove(0, entries_.size() - maxEntries);
        }
        if (onChanged) onChanged();
    }

    QList<RuntimeLogEntry> query(const QString &levelFilter = QStringLiteral("all"),
                                 int limit = 100) const
    {
        QList<RuntimeLogEntry> result;
        const bool all = levelFilter.isEmpty() || levelFilter == QStringLiteral("all");
        const QString normalized = (levelFilter == QStringLiteral("info")) ? QStringLiteral("ok") : levelFilter;
        for (qsizetype i = entries_.size() - 1; i >= 0 && result.size() < limit; --i) {
            const auto &e = entries_.at(i);
            if (!all && e.level != normalized) continue;
            result.prepend(e);
        }
        return result;
    }

    QJsonArray queryJson(const QString &levelFilter = QStringLiteral("all"), int limit = 100) const
    {
        QJsonArray arr;
        for (const auto &entry : query(levelFilter, limit)) {
            arr.append(entry.toJson());
        }
        return arr;
    }

    void clear()
    {
        entries_.clear();
        if (onChanged) onChanged();
    }

    int errorCount() const
    {
        int n = 0;
        for (const auto &e : entries_) {
            if (e.level == QStringLiteral("error")) ++n;
        }
        return n;
    }

    std::function<void()> onChanged;

private:
    qint64 nextSeq_ = 1;
    QList<RuntimeLogEntry> entries_;
};

/// 持久化管理：最近打开文件、窗口布局、参数默认快照与用户预设、自动保存及崩溃恢复
class AppStateStore final
{
public:
    AppStateStore()
        : settings_(QStringLiteral("VisionMaster"), QStringLiteral("VisionMasterPersonal"))
    {
    }

    QStringList recentFiles() const
    {
        const QStringList stored = settings_.value(QStringLiteral("recentFiles")).toStringList();
        QStringList valid;
        for (const QString &path : stored) {
            if (QFileInfo::exists(path)) valid.append(path);
        }
        return valid;
    }

    void addRecentFile(const QString &path)
    {
        if (path.isEmpty()) return;
        const QString abs = QFileInfo(path).absoluteFilePath();
        QStringList list = recentFiles();
        list.removeAll(abs);
        list.prepend(abs);
        while (list.size() > 8) list.removeLast();
        settings_.setValue(QStringLiteral("recentFiles"), list);
    }

    void clearRecentFiles()
    {
        settings_.remove(QStringLiteral("recentFiles"));
    }

    void saveWindowGeometry(const QWidget *window)
    {
        if (!window) return;
        settings_.setValue(QStringLiteral("window/geometry"), window->saveGeometry());
    }

    bool restoreWindowGeometry(QWidget *window) const
    {
        if (!window) return false;
        const QByteArray bytes = settings_.value(QStringLiteral("window/geometry")).toByteArray();
        return !bytes.isEmpty() && window->restoreGeometry(bytes);
    }

    // ---------- 节点出厂默认值 & 参数预设 ----------
    void rememberDefaultControls(const QString &nodeType, const QJsonObject &controls)
    {
        if (!nodeType.isEmpty() && !controls.isEmpty() && !defaultsByType_.contains(nodeType)) {
            defaultsByType_.insert(nodeType, controls);
        }
    }

    QJsonObject defaultControls(const QString &nodeType) const
    {
        return defaultsByType_.value(nodeType);
    }

    QStringList presetNames(const QString &nodeType)
    {
        settings_.beginGroup(QStringLiteral("presets/%1").arg(sanitizedKey(nodeType)));
        const QStringList keys = settings_.childKeys();
        settings_.endGroup();
        return keys;
    }

    QJsonObject loadPreset(const QString &nodeType, const QString &presetName)
    {
        const QString key = QStringLiteral("presets/%1/%2")
                                .arg(sanitizedKey(nodeType), sanitizedKey(presetName));
        const QByteArray bytes = settings_.value(key).toByteArray();
        return bytes.isEmpty() ? QJsonObject{} : QJsonDocument::fromJson(bytes).object();
    }

    void savePreset(const QString &nodeType, const QString &presetName, const QJsonObject &controls)
    {
        if (nodeType.isEmpty() || presetName.trimmed().isEmpty()) return;
        const QString key = QStringLiteral("presets/%1/%2")
                                .arg(sanitizedKey(nodeType), sanitizedKey(presetName.trimmed()));
        settings_.setValue(key, QJsonDocument(controls).toJson(QJsonDocument::Compact));
    }

    void deletePreset(const QString &nodeType, const QString &presetName)
    {
        const QString key = QStringLiteral("presets/%1/%2")
                                .arg(sanitizedKey(nodeType), sanitizedKey(presetName));
        settings_.remove(key);
    }

    // ---------- 自动保存与崩溃恢复 ----------
    static QString appDataDir()
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!dir.isEmpty()) QDir().mkpath(dir);
        return dir;
    }

    static QString recoveryFilePath()
    {
        return QDir(appDataDir()).filePath(QStringLiteral("autosave_recovery.vmflow"));
    }

    static QString sessionLockPath()
    {
        return QDir(appDataDir()).filePath(QStringLiteral("session_active.json"));
    }

    bool hasPendingRecovery(QString &savedTimeOut) const
    {
        const QString lockFile = sessionLockPath();
        const QString recFile = recoveryFilePath();
        if (!QFileInfo::exists(lockFile) || !QFileInfo::exists(recFile)) {
            return false;
        }
        QFile f(lockFile);
        if (f.open(QIODevice::ReadOnly)) {
            const auto obj = QJsonDocument::fromJson(f.readAll()).object();
            savedTimeOut = obj.value(QStringLiteral("updatedAt")).toString();
        }
        return QFileInfo(recFile).size() > 32;
    }

    void markSessionActive() const
    {
        QSaveFile f(sessionLockPath());
        if (f.open(QIODevice::WriteOnly)) {
            const QJsonObject obj{
                {QStringLiteral("pid"), static_cast<qint64>(QCoreApplication::applicationPid())},
                {QStringLiteral("startedAt"), QDateTime::currentDateTime().toString(Qt::ISODate)},
                {QStringLiteral("updatedAt"), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))},
            };
            f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
            f.commit();
        }
    }

    bool writeRecoverySnapshot(const QJsonObject &doc) const
    {
        QSaveFile rec(recoveryFilePath());
        if (!rec.open(QIODevice::WriteOnly)) return false;
        rec.write(QJsonDocument(doc).toJson(QJsonDocument::Compact));
        if (!rec.commit()) return false;

        QSaveFile lock(sessionLockPath());
        if (lock.open(QIODevice::WriteOnly)) {
            const QJsonObject obj{
                {QStringLiteral("pid"), static_cast<qint64>(QCoreApplication::applicationPid())},
                {QStringLiteral("updatedAt"), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))},
            };
            lock.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
            lock.commit();
        }
        return true;
    }

    QJsonObject readRecoverySnapshot() const
    {
        QFile f(recoveryFilePath());
        if (!f.open(QIODevice::ReadOnly)) return {};
        return QJsonDocument::fromJson(f.readAll()).object();
    }

    void clearRecoveryState() const
    {
        QFile::remove(sessionLockPath());
        QFile::remove(recoveryFilePath());
    }

private:
    static QString sanitizedKey(const QString &raw)
    {
        QString out = raw;
        out.replace(QLatin1Char('/'), QLatin1Char('_'));
        out.replace(QLatin1Char('\\'), QLatin1Char('_'));
        return out;
    }

    QSettings settings_;
    QHash<QString, QJsonObject> defaultsByType_;
};

} // namespace StudioTelemetry
