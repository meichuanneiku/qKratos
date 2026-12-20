#include "data.h"
#include "../conf/conf.h"
#include <QThread>
#include <QCoreApplication>
#include <QAtomicInt>
#include <QDebug>

DataBaseManager* DataBaseManager::m_instance = nullptr;

DataBaseManager *DataBaseManager::instance()
{
    if(!m_instance)
    {
        m_instance = new DataBaseManager;
    }
    return m_instance;
}

DataBaseManager::~DataBaseManager()
{
    if (m_data.db.isOpen()) m_data.db.close();
    if (m_data.pgdb.isOpen()) m_data.pgdb.close();
    if (m_data.mysqldb.isOpen()) m_data.mysqldb.close();
}

DataBaseManager::DataBaseManager() : m_activeConnections(0)
{
    Config* pConf = Config::instance();
    if (!pConf) return;

    const DataConfig& conf = pConf->data();

    // 达梦（systemId == 1）：仅在配置了 host/dbname 时才初始化
    m_dmEnabled = !conf.dmsql.host.isEmpty() || !conf.dmsql.dbname.isEmpty();
    if (m_dmEnabled) {
        m_data.db = QSqlDatabase::addDatabase(conf.dmsql.driverType, "dm_connection");
        m_data.db.setDatabaseName(conf.dmsql.dbname);
        m_data.db.setPort(conf.dmsql.port);
        m_data.db.setHostName(conf.dmsql.host);
        m_data.db.setUserName(conf.dmsql.user);
        m_data.db.setPassword(conf.dmsql.password);
    }

    // PostgreSQL（systemId == 2）：仅在配置了 host/dbname 时才初始化
    m_pgEnabled = !conf.pgsql.host.isEmpty() || !conf.pgsql.dbname.isEmpty();
    if (m_pgEnabled) {
        m_data.pgdb = QSqlDatabase::addDatabase("QPSQL", "pgsql_connection");
        m_data.pgdb.setDatabaseName(conf.pgsql.dbname);
        m_data.pgdb.setPort(conf.pgsql.port);
        m_data.pgdb.setHostName(conf.pgsql.host);
        m_data.pgdb.setUserName(conf.pgsql.user);
        m_data.pgdb.setPassword(conf.pgsql.password);
    }

    // MySQL：仅在配置了 host/dbname 时才初始化
    m_mysqlEnabled = !conf.mysql.host.isEmpty() || !conf.mysql.dbname.isEmpty();
    if (m_mysqlEnabled) {
        m_data.mysqldb = QSqlDatabase::addDatabase("QMYSQL", "mysql_connection");
        m_data.mysqldb.setDatabaseName(conf.mysql.dbname);
        m_data.mysqldb.setPort(conf.mysql.port);
        m_data.mysqldb.setHostName(conf.mysql.host);
        m_data.mysqldb.setUserName(conf.mysql.user);
        m_data.mysqldb.setPassword(conf.mysql.password);
    }
}

bool DataBaseManager::isEnabled(int systemId) const
{
    switch (systemId) {
    case 1:  return m_dmEnabled;
    case 2:  return m_pgEnabled;
    default: return m_mysqlEnabled;
    }
}

QSqlDatabase& DataBaseManager::globalDb(int systemId)
{
    switch (systemId) {
    case 1:  return m_data.db;
    case 2:  return m_data.pgdb;
    default: return m_data.mysqldb;
    }
}

bool DataBaseManager::connect()
{
    bool anyConnected = false;

    if (m_dmEnabled) {
        bool ok = m_data.db.open();
        if (ok) qInfo("DM8 connected successfully");
        else qWarning() << "DM8 connection failed:" << m_data.db.lastError().text();
        anyConnected = anyConnected || ok;
    }

    if (m_pgEnabled) {
        bool ok = m_data.pgdb.open();
        if (ok) qInfo("PostgreSQL connected successfully");
        else qWarning() << "PostgreSQL connection failed:" << m_data.pgdb.lastError().text();
        anyConnected = anyConnected || ok;
    }

    if (m_mysqlEnabled) {
        bool ok = m_data.mysqldb.open();
        if (ok) qInfo("MySQL connected successfully");
        else qWarning() << "MySQL connection failed:" << m_data.mysqldb.lastError().text();
        anyConnected = anyConnected || ok;
    }

    if (!m_dmEnabled && !m_pgEnabled && !m_mysqlEnabled) {
        qWarning() << "DataBaseManager: 没有配置任何数据库(mysql/pgsql/dmsql)";
    }

    return anyConnected;
}

QSqlDatabase DataBaseManager::createConnection(int systemId) const
{
    Config* pConf = Config::instance();
    if (!pConf) return QSqlDatabase();

    QString connName = QString("thread_%1_%2").arg(reinterpret_cast<quintptr>(QThread::currentThread())).arg(systemId);

    switch (systemId) {
    case 1: {
        QSqlDatabase conn = QSqlDatabase::addDatabase(pConf->data().dmsql.driverType, connName);
        conn.setDatabaseName(pConf->data().dmsql.dbname);
        conn.setPort(pConf->data().dmsql.port);
        conn.setHostName(pConf->data().dmsql.host);
        conn.setUserName(pConf->data().dmsql.user);
        conn.setPassword(pConf->data().dmsql.password);
        if (conn.open()) {
            qInfo() << "Thread-local DM8 connection created for thread" << QThread::currentThread();
        } else {
            qWarning() << "Thread-local DM8 connection failed:" << conn.lastError().text();
        }
        return conn;
    }
    case 2: {
        QSqlDatabase conn = QSqlDatabase::addDatabase("QPSQL", connName);
        conn.setDatabaseName(pConf->data().pgsql.dbname);
        conn.setPort(pConf->data().pgsql.port);
        conn.setHostName(pConf->data().pgsql.host);
        conn.setUserName(pConf->data().pgsql.user);
        conn.setPassword(pConf->data().pgsql.password);
        if (conn.open()) {
            qInfo() << "Thread-local PostgreSQL connection created for thread" << QThread::currentThread();
        } else {
            qWarning() << "Thread-local PostgreSQL connection failed:" << conn.lastError().text();
        }
        return conn;
    }
    default: {
        QSqlDatabase conn = QSqlDatabase::addDatabase("QMYSQL", connName);
        conn.setDatabaseName(pConf->data().mysql.dbname);
        conn.setPort(pConf->data().mysql.port);
        conn.setHostName(pConf->data().mysql.host);
        conn.setUserName(pConf->data().mysql.user);
        conn.setPassword(pConf->data().mysql.password);
        if (conn.open()) {
            qInfo() << "Thread-local MySQL connection created for thread" << QThread::currentThread();
        } else {
            qWarning() << "Thread-local MySQL connection failed:" << conn.lastError().text();
        }
        return conn;
    }
    }
}

QSqlDatabase DataBaseManager::db(int systemId)
{
    // 该库未在 config 中配置启用时，直接返回无效连接（不创建线程本地连接）
    if (!isEnabled(systemId))
        return QSqlDatabase();

    // 主线程：复用启动时建立的全局连接。
    // 关键：QSqlDatabase 不可跨线程使用，故只有主线程才允许返回 m_data.* 全局连接，
    // 工作线程（HTTP/WS/线程池/Casbin）一律走各自的线程本地连接。
    QCoreApplication* app = QCoreApplication::instance();
    if (app && QThread::currentThread() == app->thread()) {
        QSqlDatabase& g = globalDb(systemId);
        return g.isOpen() ? g : QSqlDatabase();
    }

    // 非主线程：线程本地连接（按 systemId 分槽，同线程多库互不覆盖）
    if (m_threadLocalDb.hasLocalData()) {
        auto& map = m_threadLocalDb.localData();
        auto it = map.find(systemId);
        if (it != map.end() && it->isOpen())
            return it.value();
    }

    // 检查连接数限制
    int current = m_activeConnections.load();
    int max = maxConnections();
    if (current >= max) {
        qWarning() << "DataBaseManager: connection limit reached"
                   << current << "/" << max
                   << "- thread" << QThread::currentThread();
        // 返回空连接，调用方需要检查 isValid()
        return QSqlDatabase();
    }

    // 首次调用，创建线程本地连接
    m_activeConnections.ref();
    QSqlDatabase conn = createConnection(systemId);
    if (conn.isOpen()) {
        m_threadLocalDb.localData().insert(systemId, conn);
    } else {
        m_activeConnections.deref();
    }
    return conn;
}

int DataBaseManager::maxConnections() const
{
    Config* pConf = Config::instance();
    if (!pConf) return 10;

    // 仅在已启用的库之间取最大连接数上限
    int max = 0;
    if (m_dmEnabled)    max = qMax(max, pConf->data().dmsql.maxConnections);
    if (m_pgEnabled)    max = qMax(max, pConf->data().pgsql.maxConnections);
    if (m_mysqlEnabled) max = qMax(max, pConf->data().mysql.maxConnections);
    return max > 0 ? max : 10;
}

void DataBaseManager::cleanupThreadConnections()
{
    // 必须在“连接所属线程”内调用：先释放本地句柄，再按命名规则移除连接，
    // 使连接的 QTcpSocket/QNativeSocketEngine 在本线程内销毁。
    if (m_threadLocalDb.hasLocalData()) {
        auto& map = m_threadLocalDb.localData();
        for (auto it = map.begin(); it != map.end(); ++it) {
            if (it.value().isOpen())
                it.value().close();
            m_activeConnections.deref();
        }
        map.clear();
        m_threadLocalDb.setLocalData(QHash<int, QSqlDatabase>());
    }

    const QString prefix = QString("thread_%1_").arg(
        reinterpret_cast<quintptr>(QThread::currentThread()));
    const QStringList names = QSqlDatabase::connectionNames();
    for (const QString &name : names) {
        if (name.startsWith(prefix))
            QSqlDatabase::removeDatabase(name);
    }
}
