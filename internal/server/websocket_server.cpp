#include "websocket_server.h"

#include <QJsonDocument>
#include <QMetaObject>
#include <QHostAddress>
#include <QPointer>
#include <QDebug>

static WebSocketServer *g_wsInstance = nullptr;

WebSocketServer *WebSocketServer::instance() { return g_wsInstance; }
void WebSocketServer::setInstance(WebSocketServer *server) { g_wsInstance = server; }

WebSocketServer::WebSocketServer(QObject *parent) : QObject(parent) {}

WebSocketServer::~WebSocketServer()
{
    if (m_server)
        m_server->close();
}

void WebSocketServer::start(const QString &address, quint16 port, bool requireSubscribe)
{
    m_requireSubscribe = requireSubscribe;
    if (!m_server) {
        m_server = new QWebSocketServer(QStringLiteral("qKratos"),
                                        QWebSocketServer::NonSecureMode, this);
    }
    if (!m_server->listen(QHostAddress(address), port)) {
        qWarning() << QStringLiteral("WebSocket listen failed on %1:%2").arg(address).arg(port);
        return;
    }
    connect(m_server, &QWebSocketServer::newConnection,
            this, &WebSocketServer::onNewConnection, Qt::UniqueConnection);
    qDebug() << QStringLiteral(" Running on ws://%1:%2 (requireSubscribe=%3)")
                    .arg(address).arg(port).arg(m_requireSubscribe);
}

void WebSocketServer::stop()
{
    // 在 WS 线程内关闭 server 与所有客户端 socket（避免主线程跨线程销毁底层 socket 对象）
    if (m_server)
        m_server->close();

    QMutexLocker locker(&m_mutex);
    const auto sockets = m_clients.keys();
    for (QWebSocket *ws : sockets) {
        if (ws) {
            ws->close();
            ws->deleteLater();
        }
    }
    m_clients.clear();
}

void WebSocketServer::onNewConnection()
{
    while (m_server && m_server->hasPendingConnections()) {
        QWebSocket *pSocket = m_server->nextPendingConnection();
        if (!pSocket)
            continue;
        qDebug() << "New WebSocket connection:" << pSocket->peerAddress().toString();

        // 不要求订阅：连接即纳入客户端列表（参数为空，可由后续 start 消息补充）
        if (!m_requireSubscribe) {
            QMutexLocker locker(&m_mutex);
            m_clients.insert(pSocket, QJsonObject{});
        }

        connect(pSocket, &QWebSocket::textMessageReceived, this,
                [this, pSocket](const QString &message) {
            qDebug() << "Received message:" << message;
            QJsonObject msg = QJsonDocument::fromJson(message.toUtf8()).object();
            if (msg["type"].toString() != "deviceParam")
                return;
            if (!msg.contains("params"))
                return;
            QJsonObject params = msg["params"].toObject();
            if (msg["content"].toString() == "start") {
                if (!params.contains("index"))
                    params["index"] = 0;
                QMutexLocker locker(&m_mutex);
                m_clients.insert(pSocket, params);
            } else if (msg["content"].toString() == "close") {
                {
                    QMutexLocker locker(&m_mutex);
                    m_clients.remove(pSocket);
                }
                pSocket->close();
                pSocket->deleteLater();
            }
        });

        connect(pSocket, &QWebSocket::disconnected, this, [this, pSocket]() {
            {
                QMutexLocker locker(&m_mutex);
                m_clients.remove(pSocket);
            }
            pSocket->deleteLater();
        });
    }
}

QList<QPair<QWebSocket *, QJsonObject>> WebSocketServer::snapshot()
{
    QMutexLocker locker(&m_mutex);
    QList<QPair<QWebSocket *, QJsonObject>> list;
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it)
        list.append(qMakePair(it.key(), it.value()));
    return list;
}

void WebSocketServer::updateClientData(QWebSocket *client, const QJsonObject &data)
{
    QMutexLocker locker(&m_mutex);
    if (m_clients.contains(client))
        m_clients[client] = data;
}

void WebSocketServer::sendText(QWebSocket *client, const QByteArray &payload)
{
    // 切回 WS 线程执行发送，避免从线程池线程直接操作 QWebSocket
    QPointer<QWebSocket> guard(client);
    QMetaObject::invokeMethod(this, [this, guard, payload]() {
        QWebSocket *ws = guard.data();
        if (!ws)
            return;
        QMutexLocker locker(&m_mutex);
        if (!m_clients.contains(ws))
            return;   // 已断开 / 不在客户端列表
        ws->sendTextMessage(QString::fromUtf8(payload));
    }, Qt::QueuedConnection);
}