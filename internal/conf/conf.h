#ifndef CONF_H
#define CONF_H


#include <QString>
#include <QByteArray>
#include <QList>
#include <QStringList>

struct ServerConfig {
    struct Server {
        QString addr;
        int     port;
        int     timeout = 0;
        bool    requireSubscribe = true;   // 仅 ws：是否需要前端先发 deviceParam/start 订阅才纳入客户端
    };

    Server http;
    Server ws;

    int maxThreadCount = 0;   // 线程池最大线程数（<=0 表示用默认，即 CPU 核数）

    // CORS 允许来源；含 "*" 表示任意来源（开发默认），生产建议配置具体域名
    QStringList allowOrigins{QStringLiteral("*")};
};

// Data配置结构
struct DataConfig {
    struct DateBase {
        QString host;
        int port;
        QString user;
        QString password;
        QString dbname;
        int maxConnections = 10;
    };

    struct DmSQL {
        QString host;
        int port;
        QString user;
        QString password;
        QString dbname;
        QString driverType;
        int maxConnections = 10;
    };

    struct Redis {
        QString addr;
        QString password;
        int db;
    };

    DateBase mysql;
    DateBase pgsql;
    DmSQL dmsql;
    Redis redis;
};

struct AuthConfig{
    QString jwtKey;
    qint64 expires;
};

struct Cron{
    QString jobName;
    QString cronExpr;
};

struct Log{
    QString logDir;
    QString prefix;
    qint64 maxSize;
    QString logLevel;
    bool consoleOutput;
    bool async;
};

struct TableConfig {
    QString user;
    QString user2;
    QString role;
    QString role2;
    QString fun;
    QString fun2;
    QString fxtb;
    QString deviceParam;   // 设备参数推送表（原硬编码 XXGY.SJGL_LLCX）
};

class Config
{
public:
    static Config* instance();

    // 按扩展名分流：.json 走 QJsonDocument，.yaml/.yml 走 ryml（分离式，不经 QJsonObject 中间层）
    bool load(const QString& inputPath = "configs/config.json");
    const ServerConfig& server() const { return m_server; }
    const DataConfig& data() const { return m_data; }
    const QString& casbinPath() const { return m_casbinPath; }
    const AuthConfig& auth() const { return m_auth; }
    const TableConfig& tables() const { return m_tables; }


    const Log& log() const { return m_log; }

    const QList<Cron>& cronList() const { return m_cronList; }
private:
    static Config* m_instance;
    Config() = default;

    bool loadFromJson(const QByteArray& text);
    bool loadFromYaml(const QByteArray& text);

    ServerConfig m_server;
    DataConfig m_data;
    QString m_casbinPath;
    AuthConfig m_auth;
    Log m_log;
    QList<Cron> m_cronList;
    TableConfig m_tables;
};
#endif // CONF_H
