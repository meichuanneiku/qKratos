#ifndef DATA_H
#define DATA_H

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QThreadStorage>
#include <QAtomicInt>
#include <QHash>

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

    // 按 systemId 判断该库是否已配置启用
    bool isEnabled(int systemId) const;
    // 主线程使用的全局连接（引用，未启用/未打开时调用方需自行判断 isOpen）
    QSqlDatabase& globalDb(int systemId);

    Data m_data;

    // 线程本地连接缓存：每个线程、每个 systemId 各自独立一条连接
    // （此前为单槽 QThreadStorage<QSqlDatabase>，同线程切换多库会互相覆盖并导致连接计数泄漏）
    QThreadStorage<QHash<int, QSqlDatabase>> m_threadLocalDb;
    QSqlDatabase createConnection(int systemId) const;

    // 连接计数器
    QAtomicInt m_activeConnections;

    // 是否已配置并启用对应数据库（按 config 决定，未配置的库不再初始化/连接）
    bool m_dmEnabled = false;
    bool m_pgEnabled = false;
    bool m_mysqlEnabled = false;
};

#endif // DATA_H
