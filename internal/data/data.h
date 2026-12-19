#ifndef DATA_H
#define DATA_H

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QThreadStorage>
#include <QAtomicInt>

struct Data {
    QSqlDatabase db;
    QSqlDatabase pgdb;
    QSqlDatabase mysqldb;
};

class DataBaseManager
{
public:

    ~DataBaseManager();

    static DataBaseManager *instance();

    bool connect();

    const Data& data() const { return m_data; }
    QSqlDatabase db(int systemId = 1);

    // 清理“当前线程”创建的线程本地 DB 连接（须在连接所属线程内调用）：
    // 释放本地句柄并 removeDatabase，确保连接的 socket 在本线程内销毁，
    // 避免退出时被主线程的全局连接注册表跨线程销毁导致崩溃。
    void cleanupThreadConnections();

    // 连接数监控
    int activeConnections() const { return m_activeConnections.load(); }
    int maxConnections() const;

    const QString dbError() const { return m_data.db.lastError().text(); }
private:
    DataBaseManager();

    static DataBaseManager* m_instance;

    Data m_data;

    // 线程本地连接缓存，每个线程独立连接
    mutable QThreadStorage<QSqlDatabase> m_threadLocalDb;
    QSqlDatabase createConnection(int systemId) const;

    // 连接计数器
    QAtomicInt m_activeConnections;

    // 是否已配置并启用对应数据库（按 config 决定，未配置的库不再初始化/连接）
    bool m_dmEnabled = false;
    bool m_pgEnabled = false;
    bool m_mysqlEnabled = false;
};

#endif // DATA_H
