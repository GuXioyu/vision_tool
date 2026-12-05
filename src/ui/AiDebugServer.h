#pragma once

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGraphicsOpacityEffect>
#include <QGraphicsView>
#include <QHostAddress>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>
#include <QWidget>

#include <functional>

namespace AiDebug
{

struct Response {
    int status = 200;
    QByteArray contentType = QByteArrayLiteral("application/json; charset=utf-8");
    QByteArray body;

    static Response json(const QJsonObject &obj, int code = 200)
    {
        return {code, QByteArrayLiteral("application/json; charset=utf-8"),
                QJsonDocument(obj).toJson(QJsonDocument::Compact)};
    }

    static Response error(int code, const QString &message)
    {
        return json(QJsonObject{{QStringLiteral("error"), message}}, code);
    }

    static Response png(const QImage &image)
    {
        if (image.isNull()) return error(404, QStringLiteral("图像为空"));
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        if (!image.save(&buffer, "PNG")) {
            return error(500, QStringLiteral("PNG 编码失败"));
        }
        return {200, QByteArrayLiteral("image/png"), bytes};
    }
};

struct Request {
    QString method;
    QString path;
    QUrlQuery query;
    QByteArray body;

    QJsonObject jsonBody() const
    {
        if (body.isEmpty()) return {};
        const auto doc = QJsonDocument::fromJson(body);
        return doc.isObject() ? doc.object() : QJsonObject{};
    }
};

/// 抓取主窗口实时合成画面（兼容 QGraphicsView + QOpenGLWidget 视口与顶层悬浮岛 Z 序）
inline QImage captureWindowImage(QWidget *window)
{
    if (!window || !window->isVisible()) return {};
    const qreal dpr = window->devicePixelRatioF();
    const QSize physSize = (QSizeF(window->size()) * dpr).toSize();
    if (physSize.isEmpty()) return {};

    const auto glWidgets = window->findChildren<QOpenGLWidget *>();
    bool hasVisibleGl = false;
    for (auto *gl : glWidgets) {
        if (gl && gl->isVisible() && !gl->size().isEmpty()) {
            hasVisibleGl = true;
            break;
        }
    }
    if (!hasVisibleGl) {
        return window->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    }

    QImage composed(physSize, QImage::Format_ARGB32);
    composed.setDevicePixelRatio(dpr);
    composed.fill(QColor("#F3F5F9"));
    QPainter painter(&composed);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    // 底层：先渲染所有可见 OpenGL 视口（QGraphicsView 需通过 view->render 完整绘制场景与背景）
    for (auto *gl : glWidgets) {
        if (!gl || !gl->isVisible() || gl->size().isEmpty()) continue;
        const QPoint topLeft = gl->mapTo(window, QPoint(0, 0));
        if (auto *view = qobject_cast<QGraphicsView *>(gl->parentWidget())) {
            painter.save();
            painter.setClipRect(QRect(topLeft, gl->size()));
            view->render(&painter, QRectF(topLeft, gl->size()), view->viewport()->rect());
            painter.restore();
        } else {
            const QImage frame = gl->grabFramebuffer();
            if (!frame.isNull()) {
                painter.drawImage(QRect(topLeft, gl->size()), frame);
            }
        }
    }

    // 顶层：按父子真实 Z 序叠加所有半透明悬浮岛、空画布引导卡与 Toast
    std::function<void(QWidget *)> paintOverlays = [&](QWidget *node) {
        for (QObject *obj : node->children()) {
            auto *w = qobject_cast<QWidget *>(obj);
            if (!w || !w->isVisible() || w->size().isEmpty()) continue;
            if (qobject_cast<QOpenGLWidget *>(w)) continue;
            if (auto *view = qobject_cast<QGraphicsView *>(w)) {
                if (qobject_cast<QOpenGLWidget *>(view->viewport())) continue;
            }
            if (w->testAttribute(Qt::WA_TranslucentBackground)) {
                qreal opacity = 1.0;
                if (auto *eff = qobject_cast<QGraphicsOpacityEffect *>(w->graphicsEffect())) {
                    opacity = eff->opacity();
                }
                if (opacity <= 0.01) continue;
                const QPoint topLeft = w->mapTo(window, QPoint(0, 0));
                painter.save();
                painter.setOpacity(opacity);
                painter.drawPixmap(topLeft, w->grab());
                painter.restore();
                continue;
            }
            paintOverlays(w);
        }
    };
    paintOverlays(window);
    painter.end();
    return composed;
}

/// 本地回环轻量 AI 调试 HTTP 服务（仅监听 127.0.0.1，零外部依赖）
class Server final : public QObject
{
public:
    using Handler = std::function<Response(const Request &)>;

    explicit Server(QObject *parent = nullptr) : QObject(parent)
    {
        connect(&tcp_, &QTcpServer::newConnection, this, &Server::acceptConnections);
    }

    ~Server() override { stop(); }

    bool start(Handler handler, quint16 preferredPort = 18765)
    {
        handler_ = std::move(handler);
        if (!tcp_.listen(QHostAddress::LocalHost, preferredPort)) {
            if (!tcp_.listen(QHostAddress::LocalHost, 0)) {
                return false;
            }
        }
        writeDiscoveryFile();
        return true;
    }

    void stop()
    {
        handler_ = nullptr;
        if (tcp_.isListening()) {
            tcp_.close();
        }
        for (auto *socket : findChildren<QTcpSocket *>()) {
            if (!socket) continue;
            socket->disconnect(this);
            socket->abort();
            socket->deleteLater();
        }
        cleanupDiscoveryFile();
    }

    quint16 port() const { return tcp_.serverPort(); }
    QString discoveryPath() const { return discoveryPath_; }

private:
    static constexpr qsizetype maxBodyBytes = 2 * 1024 * 1024;

    void writeDiscoveryFile()
    {
        const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (dirPath.isEmpty()) return;
        QDir().mkpath(dirPath);
        discoveryPath_ = QDir(dirPath).filePath(QStringLiteral("ai_debug_server.json"));
        const QJsonObject info{
            {QStringLiteral("pid"), static_cast<qint64>(QCoreApplication::applicationPid())},
            {QStringLiteral("host"), QStringLiteral("127.0.0.1")},
            {QStringLiteral("port"), static_cast<int>(tcp_.serverPort())},
            {QStringLiteral("baseUrl"), QStringLiteral("http://127.0.0.1:%1").arg(tcp_.serverPort())},
            {QStringLiteral("endpoints"), QJsonArray{
                QStringLiteral("GET /api/health"),
                QStringLiteral("GET /api/catalog"),
                QStringLiteral("GET /api/state"),
                QStringLiteral("GET /api/logs?level=all|error|warning|ok&limit=100"),
                QStringLiteral("POST /api/logs/clear"),
                QStringLiteral("GET /api/nodes/<id>/image?kind=out|in&port=0"),
                QStringLiteral("GET /api/ui/screenshot"),
                QStringLiteral("POST /api/flow/clear"),
                QStringLiteral("POST /api/flow/save"),
                QStringLiteral("POST /api/flow/load"),
                QStringLiteral("POST /api/nodes"),
                QStringLiteral("PATCH /api/nodes/<id>"),
                QStringLiteral("DELETE /api/nodes/<id>"),
                QStringLiteral("POST /api/nodes/<id>/bypass"),
                QStringLiteral("POST /api/nodes/<id>/reset"),
                QStringLiteral("POST /api/connections"),
                QStringLiteral("DELETE /api/connections"),
                QStringLiteral("POST /api/preview/<id>"),
                QStringLiteral("POST /api/preview/close"),
                QStringLiteral("POST /api/view/fit")
            }}
        };
        QSaveFile file(discoveryPath_);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(QJsonDocument(info).toJson(QJsonDocument::Indented));
            file.commit();
        }
    }

    void cleanupDiscoveryFile()
    {
        if (discoveryPath_.isEmpty()) return;
        QFile file(discoveryPath_);
        if (file.open(QIODevice::ReadOnly)) {
            const auto doc = QJsonDocument::fromJson(file.readAll()).object();
            file.close();
            if (doc[QStringLiteral("pid")].toInteger() == QCoreApplication::applicationPid()) {
                QFile::remove(discoveryPath_);
            }
        }
        discoveryPath_.clear();
    }

    static bool isLoopbackHost(const QString &host)
    {
        const QString h = host.trimmed().toLower();
        return h == QStringLiteral("127.0.0.1")
            || h == QStringLiteral("localhost")
            || h == QStringLiteral("::1")
            || h == QStringLiteral("[::1]");
    }

    static QString stripPort(const QString &hostHeader)
    {
        const QString trimmed = hostHeader.trimmed();
        if (trimmed.startsWith(QLatin1Char('['))) {
            const qsizetype close = trimmed.indexOf(QLatin1Char(']'));
            return close > 0 ? trimmed.left(close + 1) : trimmed;
        }
        const qsizetype colon = trimmed.lastIndexOf(QLatin1Char(':'));
        return colon > 0 ? trimmed.left(colon) : trimmed;
    }

    void acceptConnections()
    {
        while (QTcpSocket *socket = tcp_.nextPendingConnection()) {
            socket->setParent(this);
            auto buffer = std::make_shared<QByteArray>();
            auto handled = std::make_shared<bool>(false);
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer, handled] {
                if (*handled) {
                    socket->readAll();
                    return;
                }
                const auto finishWith = [&](const Response &res) {
                    *handled = true;
                    buffer->clear();
                    sendResponse(socket, res);
                };

                buffer->append(socket->readAll());
                const qsizetype headerEnd = buffer->indexOf("\r\n\r\n");
                if (headerEnd < 0) {
                    if (buffer->size() > 64 * 1024) {
                        finishWith(Response::error(431, QStringLiteral("请求头过大")));
                    }
                    return;
                }
                const QByteArray headerBlock = buffer->left(headerEnd);
                const QList<QByteArray> lines = headerBlock.split('\n');
                if (lines.isEmpty()) {
                    finishWith(Response::error(400, QStringLiteral("无效 HTTP 请求")));
                    return;
                }

                qsizetype contentLength = 0;
                QString hostHeader;
                QString originHeader;
                for (qsizetype i = 1; i < lines.size(); ++i) {
                    const QByteArray line = lines[i].trimmed();
                    const qsizetype colon = line.indexOf(':');
                    if (colon <= 0) continue;
                    const QByteArray name = line.left(colon).trimmed();
                    const QByteArray value = line.mid(colon + 1).trimmed();
                    if (name.compare("Content-Length", Qt::CaseInsensitive) == 0) {
                        bool ok = false;
                        const qlonglong parsed = value.toLongLong(&ok);
                        if (!ok || parsed < 0) {
                            finishWith(Response::error(400, QStringLiteral("无效 Content-Length")));
                            return;
                        }
                        contentLength = static_cast<qsizetype>(parsed);
                    } else if (name.compare("Host", Qt::CaseInsensitive) == 0) {
                        hostHeader = QString::fromLatin1(value);
                    } else if (name.compare("Origin", Qt::CaseInsensitive) == 0) {
                        originHeader = QString::fromLatin1(value);
                    }
                }
                if (!hostHeader.isEmpty() && !isLoopbackHost(stripPort(hostHeader))) {
                    finishWith(Response::error(403, QStringLiteral("仅允许本机回环 Host 访问")));
                    return;
                }
                if (!originHeader.isEmpty()) {
                    const QUrl originUrl(originHeader);
                    if (!originUrl.isValid() || !isLoopbackHost(originUrl.host())) {
                        finishWith(Response::error(403, QStringLiteral("拒绝跨站 Origin 请求")));
                        return;
                    }
                }
                if (contentLength > maxBodyBytes) {
                    finishWith(Response::error(413, QStringLiteral("请求体过大")));
                    return;
                }
                const qsizetype bodyStart = headerEnd + 4;
                if (buffer->size() < bodyStart + contentLength) {
                    return;
                }

                const QList<QByteArray> reqLine = lines[0].trimmed().split(' ');
                if (reqLine.size() < 2) {
                    finishWith(Response::error(400, QStringLiteral("无效请求行")));
                    return;
                }

                Request req;
                req.method = QString::fromLatin1(reqLine[0]).toUpper();
                const QUrl url(QString::fromUtf8(reqLine[1]));
                req.path = url.path();
                req.query = QUrlQuery(url);
                req.body = buffer->mid(bodyStart, contentLength);

                Response res = handler_ ? handler_(req) : Response::error(503, QStringLiteral("服务未就绪"));
                finishWith(res);
            });
        }
    }

    static QByteArray statusReason(int code)
    {
        switch (code) {
        case 200: return QByteArrayLiteral("OK");
        case 400: return QByteArrayLiteral("Bad Request");
        case 403: return QByteArrayLiteral("Forbidden");
        case 404: return QByteArrayLiteral("Not Found");
        case 405: return QByteArrayLiteral("Method Not Allowed");
        case 413: return QByteArrayLiteral("Payload Too Large");
        case 431: return QByteArrayLiteral("Request Header Fields Too Large");
        case 503: return QByteArrayLiteral("Service Unavailable");
        default:  return QByteArrayLiteral("Internal Server Error");
        }
    }

    static void sendResponse(QTcpSocket *socket, const Response &res)
    {
        QByteArray out;
        out.append("HTTP/1.1 ");
        out.append(QByteArray::number(res.status));
        out.append(' ');
        out.append(statusReason(res.status));
        out.append("\r\nContent-Type: ");
        out.append(res.contentType);
        out.append("\r\nContent-Length: ");
        out.append(QByteArray::number(res.body.size()));
        out.append("\r\nConnection: close\r\n\r\n");
        out.append(res.body);
        socket->write(out);
        socket->flush();
        socket->disconnectFromHost();
    }

    QTcpServer tcp_;
    Handler handler_;
    QString discoveryPath_;
};

} // namespace AiDebug
