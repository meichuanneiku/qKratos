#ifndef HTTPSERVER_H
#define HTTPSERVER_H

#include <QObject>
#include <QHttpServer>
#include <QJsonParseError>
#include <QJsonObject>
#include <QDebug>

// HTTP 服务封装（不包含 WebSocket，WebSocket 由独立线程的 WebSocketServer 负责）
class HttpServer : public QObject
{
    Q_OBJECT
public:

#if HTTPSERVER_INSTANCE
      static HttpServer& instance() {
        static HttpServer server;
        return server;
    }

    void init(const int &timeout = 2000);
#else
    HttpServer(const int &timeout = 2000, QObject *parent= nullptr);
#endif

    ~HttpServer();

    template<typename Impl, typename RegisterFunc>
    void registerService(Impl* impl, RegisterFunc registerFunc)
    {
        registerFunc(m_server, impl);
    }

    bool listen(const QString &address = "0.0.0.0", const quint16 &port = 8080);

    QHttpServer& server() { return m_server; }

private:
#if HTTPSERVER_INSTANCE
    HttpServer() = default;
#endif
    static QHttpServerResponse responseMiddleware(QHttpServerResponse &&r, const QHttpServerRequest &req);
    static QHttpServerResponse loggingMiddleware(QHttpServerResponse &&r, const QHttpServerRequest &req);
    static QString getMessage(int status);

    QHttpServer m_server;
};

#endif // HTTPSERVER_H
