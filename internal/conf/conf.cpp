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

// ===== YAML（rapidYAML）渐进式集成 =====
// 检测到 third_party/rapidyaml/rapidyaml/rapidyaml.hpp 存在时自动启用 YAML 解析；
// 缺失时项目仍可编译，loadFromYaml() 会给出明确提示。
#if defined(__has_include)
#  if __has_include(<rapidyaml.hpp>)
#    define QKRATOS_HAS_RYML 1
// rapidyaml single-header 模式：整个工程仅 conf.cpp 这一个编译单元 include，
// 必须在此定义一次实现（否则链接报 undefined reference to c4::yml 符号）。
#    define RYML_SINGLE_HDR_DEFINE_NOW
#    include <rapidyaml.hpp>
#  endif
#endif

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

// 解析日志大小（字符串来源，YAML 路径用）
static qint64 parseSizeStr(const QString& s0)
{
    const QString s = s0.trimmed();
    const qint64 kDefault = 10 * 1024 * 1024;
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

// 解析配置文件路径（含相对程序目录的常见回退位置）
static QString resolveConfigPath(const QString& inputPath)
{
    QString path = inputPath;
    QFileInfo info(path);
    if (!info.exists()) {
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
    return path;
}

bool Config::load(const QString& inputPath)
{
    const QString path = resolveConfigPath(inputPath);

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot open config file:" << path;
        return false;
    }
    const QByteArray text = file.readAll();

    // 按扩展名分流：.yaml/.yml 走 YAML（ryml），其余走 JSON
    const QString lower = path.toLower();
    if (lower.endsWith(".yaml") || lower.endsWith(".yml"))
        return loadFromYaml(text);
    return loadFromJson(text);
}

bool Config::loadFromJson(const QByteArray& text)
{
    QJsonParseError jsonErr;
    QJsonDocument doc = QJsonDocument::fromJson(text, &jsonErr);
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

// ===================== YAML 路径 =====================
#if QKRATOS_HAS_RYML

// 节点取值辅助：键不存在/无值时返回默认值（与 JSON 路径语义对齐）
static QString ys(c4::yml::ConstNodeRef n, const QString& def = QString())
{
    if (!n.valid() || !n.has_val()) return def;
    c4::csubstr v = n.val();
    return QString::fromUtf8(v.data(), int(v.size()));
}
static int yi(c4::yml::ConstNodeRef n, int def)
{
    if (!n.valid() || !n.has_val()) return def;
    bool ok = false;
    const int v = ys(n).toInt(&ok);
    return ok ? v : def;
}
static bool yb(c4::yml::ConstNodeRef n, bool def)
{
    if (!n.valid() || !n.has_val()) return def;
    const QString v = ys(n).toLower();
    if (v == "true"  || v == "1" || v == "yes" || v == "on")  return true;
    if (v == "false" || v == "0" || v == "no"  || v == "off") return false;
    return def;
}
static qint64 yll(c4::yml::ConstNodeRef n, qint64 def)
{
    if (!n.valid() || !n.has_val()) return def;
    bool ok = false;
    const qint64 v = ys(n).toLongLong(&ok);
    return ok ? v : def;
}

bool Config::loadFromYaml(const QByteArray& text)
{
    c4::yml::Tree tree;
    try {
        tree = c4::yml::parse_in_arena(c4::to_csubstr(text.constData()));
    } catch (const std::exception& e) {
        qCritical() << "YAML parse error:" << e.what();
        return false;
    }
    const c4::yml::ConstNodeRef root = tree.crootref();

    const auto server = root["server"];
    m_server.maxThreadCount = yi(server["maxThreadCount"], 0);
    const auto http = server["http"];
    m_server.http.addr = ys(http["addr"], "0.0.0.0");
    m_server.http.port = yi(http["port"], 8888);
    m_server.http.timeout = yi(http["timeout"], 1000);
    const auto ws = server["ws"];
    m_server.ws.addr = ys(ws["addr"], "0.0.0.0");
    m_server.ws.port = yi(ws["port"], 7777);
    m_server.ws.requireSubscribe = yb(ws["requireSubscribe"], true);

    // CORS
    m_server.allowOrigins.clear();
    const auto co = root["cors"]["allowOrigins"];
    if (co.valid() && co.is_seq())
        for (const auto& x : co.children())
            m_server.allowOrigins << ys(x);
    if (m_server.allowOrigins.isEmpty())
        m_server.allowOrigins << QStringLiteral("*");

    qInfo() << "HTTP Server:" << m_server.http.addr << ":" << m_server.http.port;

    const auto data = root["data"];
    const auto mysql = data["mysql"];
    m_data.mysql.host = ys(mysql["host"]);
    m_data.mysql.port = yi(mysql["port"], 0);
    m_data.mysql.user = ys(mysql["user"]);
    m_data.mysql.password = envOverride("QKRATOS_MYSQL_PASSWORD", ys(mysql["password"]));
    m_data.mysql.dbname = ys(mysql["dbname"]);
    m_data.mysql.maxConnections = yi(mysql["maxConnections"], 10);

    const auto pgsql = data["postgresql"];
    m_data.pgsql.host = ys(pgsql["host"]);
    m_data.pgsql.port = yi(pgsql["port"], 0);
    m_data.pgsql.user = ys(pgsql["user"]);
    m_data.pgsql.password = envOverride("QKRATOS_PG_PASSWORD", ys(pgsql["password"]));
    m_data.pgsql.dbname = ys(pgsql["dbname"]);
    m_data.pgsql.maxConnections = yi(pgsql["maxConnections"], 10);

    const auto dmsql = data["dmsql"];
    m_data.dmsql.host = ys(dmsql["host"]);
    m_data.dmsql.port = yi(dmsql["port"], 0);
    m_data.dmsql.user = ys(dmsql["user"]);
    m_data.dmsql.password = envOverride("QKRATOS_DM_PASSWORD", ys(dmsql["password"]));
    m_data.dmsql.dbname = ys(dmsql["dbname"]);
    m_data.dmsql.driverType = ys(dmsql["driverType"]);
    m_data.dmsql.maxConnections = yi(dmsql["maxConnections"], 10);

    const auto redis = data["redis"];
    m_data.redis.addr = ys(redis["addr"]);
    m_data.redis.password = envOverride("QKRATOS_REDIS_PASSWORD", ys(redis["password"]));
    m_data.redis.db = yi(redis["db"], 0);

    m_casbinPath = ys(root["casbin"]["path"]);

    const auto auth = root["auth"];
    if (!auth.valid() || !auth.is_map()) {
        qWarning() << "读取auth配置信息失败，请检查配置文件！";
        return false;
    }
    m_auth.jwtKey = envOverride("QKRATOS_JWT_KEY", ys(auth["jwtKey"]));
    m_auth.expires = yll(auth["expires"], 0);

    const auto log = root["log"];
    m_log.logDir = ys(log["logDir"], "logs");
    m_log.prefix = ys(log["prefix"], "app");
    m_log.maxSize = parseSizeStr(ys(log["maxSize"]));
    m_log.logLevel = ys(log["logLevel"], "QtDebugMsg");
    m_log.consoleOutput = yb(log["consoleOutput"], true);
    m_log.async = yb(log["async"], false);

    // cron 数组
    m_cronList.clear();
    const auto cronNode = root["cron"];
    if (cronNode.valid() && cronNode.is_seq()) {
        for (const auto& item : cronNode.children()) {
            Cron c;
            c.jobName = ys(item["jobName"]);
            c.cronExpr = ys(item["cronExpr"]);
            if (!c.jobName.isEmpty() && !c.cronExpr.isEmpty())
                m_cronList << c;
        }
    }

    const auto table = root["table"];
    m_tables.user = ys(table["user"], "XXGY.YHGL_USER");
    m_tables.user2 = ys(table["user2"], "XXGY.YHGL_USER_2");
    m_tables.role = ys(table["role"], "XXGY.YHGL_JSB");
    m_tables.role2 = ys(table["role2"], "XXGY.YHGL_JSB_2");
    m_tables.fun = ys(table["fun"], "XXGY.YHGL_FWKZ");
    m_tables.fun2 = ys(table["fun2"], "XXGY.YHGL_FWKZ_2");
    m_tables.fxtb = ys(table["fxtb"], "XXGY.FXTB");
    m_tables.deviceParam = ys(table["deviceParam"], "XXGY.SJGL_LLCX");

    qInfo() << "Config loaded successfully (yaml)";
    return true;
}

#else  // !QKRATOS_HAS_RYML

bool Config::loadFromYaml(const QByteArray& text)
{
    Q_UNUSED(text);
    qCritical() << "YAML 配置支持未启用：请将 rapidyaml.hpp 放入"
                << "third_party/rapidyaml/rapidyaml/ 后重新 qmake && mingw32-make";
    return false;
}

#endif // QKRATOS_HAS_RYML
