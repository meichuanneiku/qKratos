#ifndef WEBSOCKETSERVER_H
#define WEBSOCKETSERVER_H

#include <QObject>
#include <QList>
#include <QPair>
#include <QMap>
#include <QMutex>
#include <QJsonObject>
#include <QByteArray>
#include <QtWebSockets/QWebSocket>
#include <QtWebSockets/QWebSocketServer>

// 独立线程运行的 WebSocket 服务：QWebSocketServer 与所有 QWebSocket 均归属其所在线程。
// 外部通过线程安全接口（snapshot / updateClientData / sendText）访问，避免跨线程操作 QWebSocket。
class WebSocketServer : public QObject
{
    Q_OBJECT
public:
    static WebSocketServer *instance();
    static void setInstance(WebSocketServer *server);

    explicit WebSocketServer(QObject *parent = nullptr);
    ~WebSocketServer() override;

public slots:
    // 须在 WS 线程执行（通过 queued invoke 调用）
    // requireSubscribe: true=需前端先发 deviceParam/start 订阅才纳入客户端；false=连接即纳入
    void start(const QString &address, quint16 port, bool requireSubscribe = true);
    void stop();

    // 线程安全对外接口（任意线程可调用）
    QList<QPair<QWebSocket *, QJsonObject>> snapshot();
    void updateClientData(QWebSocket *client, const QJsonObject &data);
    void sendText(QWebSocket *client, const QByteArray &payload);

private slots:
    void onNewConnection();

private:
    QWebSocketServer *m_server = nullptr;
    QMap<QWebSocket *, QJsonObject> m_clients;
    mutable QMutex m_mutex;
    bool m_requireSubscribe = true;
};

#endif // WEBSOCKETSERVER_H