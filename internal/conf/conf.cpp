#include "conf.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QDebug>
#include <QFileInfo>
#include <QCoreApplication>
#include <QtGlobal>

Config *Config::m_instance = 0;

Config *Config::instance()
{
    if(m_instance == 0)
        m_instance = new Config();
    return m_instance;
}

// 敏感字段允许用环境变量覆盖，避免把口令/密钥写死在配置文件中（也便于容器化部署）
static QString envOverride(const char* key, const QString& value)
{
    const QByteArray v = qgetenv(key);
    return v.isEmpty() ? value : QString::fromUtf8(v);
}

// 解析日志文件大小：支持数字，或 "5 * 1024 * 1024" 这类乘积表达式
static qint64 parseSize(const QJsonValue& v)
{
    const qint64 kDefault = 10 * 1024 * 1024;
    if (v.isDouble())
        return static_cast<qint64>(v.toDouble());

    const QString s = v.toString().trimmed();
    if (s.isEmpty())
        return kDefault;

    if (s.contains('*')) {
        qint64 result = 1;
        for (const QString& part : s.split('*')) {
            bool ok = false;
            const qint64 n = part.trimmed().toLongLong(&ok);
            if (!ok)
                return kDefault;
            result *= n;
        }
        return result > 0 ? result : kDefault;
    }

    bool ok = false;
    const qint64 n = s.toLongLong(&ok);
    return ok && n > 0 ? n : kDefault;
}

bool Config::load(const QString& inputPath)
{
    QString path = inputPath;

    QFileInfo info(path);
    if (!info.exists()) {
        // 尝试相对程序目录的常见位置（Kratos 风格）
        QStringList tryPaths = {
            QCoreApplication::applicationDirPath() + "/../" + path,
            QCoreApplication::applicationDirPath() + "/../../" + path,
            QCoreApplication::applicationDirPath() + "/" + path,
            path
        };
        for (const auto& p : tryPaths) {
            if (QFile::exists(p)) {
                path = p;
                break;
            }
        }
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot open config file:" << path;
        return false;
    }

    QJsonParseError jsonErr;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &jsonErr);
    if (jsonErr.error != QJsonParseError::NoError) {
        qCritical() << "Config parse error:" << jsonErr.errorString() << "at offset" << jsonErr.offset;
        return false;
    }

    auto root = doc.object();
    auto server = root["server"].toObject();
    m_server.maxThreadCount = server["maxThreadCount"].toInt(0);
    auto http = server["http"].toObject();
    m_server.http.addr = http["addr"].toString("0.0.0.0");
    m_server.http.port = http["port"].toInt(8888);
    m_server.http.timeout = http["timeout"].toInt(1000);

    auto ws = server["ws"].toObject();
    m_server.ws.addr = ws["addr"].toString("0.0.0.0");
    m_server.ws.port = ws["port"].toInt(7777);
    m_server.ws.requireSubscribe = ws["requireSubscribe"].toBool(true);

    // CORS 允许来源（缺省 ["*"]）
    m_server.allowOrigins.clear();
    for (const auto& v : root["cors"].toObject()["allowOrigins"].toArray())
        m_server.allowOrigins << v.toString();
    if (m_server.allowOrigins.isEmpty())
        m_server.allowOrigins << QStringLiteral("*");


    qInfo() << "HTTP Server:" << m_server.http.addr << ":" << m_server.http.port;

    auto dataObj = root["data"].toObject();
    auto mysql = dataObj["mysql"].toObject();
    m_data.mysql.host = mysql["host"].toString();
    m_data.mysql.port = mysql["port"].toInt();
    m_data.mysql.user = mysql["user"].toString();
    m_data.mysql.password = envOverride("QKRATOS_MYSQL_PASSWORD", mysql["password"].toString());
    m_data.mysql.dbname = mysql["dbname"].toString();
    m_data.mysql.maxConnections = mysql["maxConnections"].toInt(10);


    auto pgsql = dataObj["postgresql"].toObject();
    m_data.pgsql.host = pgsql["host"].toString();
    m_data.pgsql.port = pgsql["port"].toInt();
    m_data.pgsql.user = pgsql["user"].toString();
    m_data.pgsql.password = envOverride("QKRATOS_PG_PASSWORD", pgsql["password"].toString());
    m_data.pgsql.dbname = pgsql["dbname"].toString();
    m_data.pgsql.maxConnections = pgsql["maxConnections"].toInt(10);

    auto dmsql = dataObj["dmsql"].toObject();
    m_data.dmsql.host = dmsql["host"].toString();
    m_data.dmsql.port = dmsql["port"].toInt();
    m_data.dmsql.user = dmsql["user"].toString();
    m_data.dmsql.password = envOverride("QKRATOS_DM_PASSWORD", dmsql["password"].toString());
    m_data.dmsql.dbname = dmsql["dbname"].toString();
    m_data.dmsql.driverType = dmsql["driverType"].toString();
    m_data.dmsql.maxConnections = dmsql["maxConnections"].toInt(10);

    auto redis = dataObj["redis"].toObject();
    m_data.redis.addr = redis["addr"].toString();
    m_data.redis.password = envOverride("QKRATOS_REDIS_PASSWORD", redis["password"].toString());
    m_data.redis.db = redis["db"].toInt();


    auto casbinObj = root["casbin"].toObject();
    m_casbinPath = casbinObj["path"].toString();


    auto authObj = root["auth"].toObject();
    if(authObj.isEmpty()){
       qWarning()<<"读取auth配置信息失败，请检查配置文件！";
       return false;
    }
    m_auth.jwtKey = envOverride("QKRATOS_JWT_KEY", authObj["jwtKey"].toString());
    m_auth.expires = authObj["expires"].toVariant().toLongLong();

    // 日志配置
    auto logObj = root["log"].toObject();
    m_log.logDir = logObj["logDir"].toString("logs");
    m_log.prefix = logObj["prefix"].toString("app");
    m_log.maxSize = parseSize(logObj["maxSize"]);
    m_log.logLevel = logObj["logLevel"].toString("QtDebugMsg");
    m_log.consoleOutput = logObj["consoleOutput"].toBool(true);
    m_log.async = logObj["async"].toBool(false);

    // 定时任务配置（cron 数组）
    m_cronList.clear();
    for (const auto& v : root["cron"].toArray()) {
        auto o = v.toObject();
        Cron c;
        c.jobName = o["jobName"].toString();
        c.cronExpr = o["cronExpr"].toString();
        if (!c.jobName.isEmpty() && !c.cronExpr.isEmpty())
            m_cronList << c;
    }

    auto tableObj = root["table"].toObject();
    m_tables.user = tableObj["user"].toString("XXGY.YHGL_USER");
    m_tables.user2 = tableObj["user2"].toString("XXGY.YHGL_USER_2");
    m_tables.role = tableObj["role"].toString("XXGY.YHGL_JSB");
    m_tables.role2 = tableObj["role2"].toString("XXGY.YHGL_JSB_2");
    m_tables.fun = tableObj["fun"].toString("XXGY.YHGL_FWKZ");
    m_tables.fun2 = tableObj["fun2"].toString("XXGY.YHGL_FWKZ_2");
    m_tables.fxtb = tableObj["fxtb"].toString("XXGY.FXTB");
    m_tables.deviceParam = tableObj["deviceParam"].toString("XXGY.SJGL_LLCX");

    qInfo() << "Config loaded successfully";
    return true;
}
