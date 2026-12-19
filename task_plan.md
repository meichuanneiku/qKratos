# qKratos 异步改造实施计划

## 目标
1. 修复4个编译级 Bug
2. 引入 QtConcurrent 异步改造，路由返回 `QFuture<QHttpServerResponse>`
3. DataBaseManager 支持多线程连接（线程本地连接）
4. 异步 HTTP 请求的数据库查询使用线程独立连接

---

## 阶段一：修复编译 Bug（4个）

### Bug 1: http_server.cpp 未解决的 merge conflict
- **文件**: `internal/server/http_server.cpp`
- **行**: 12-23, 180-183
- **修复**: 删除 conflict markers，保留正确的 CORS 头代码

### Bug 2: user_biz.cpp FindById 返回类型不匹配
- **文件**: `internal/biz/user/user_biz.cpp`
- **行**: 29, 43
- **问题**: `FindById()` 返回 `QueryResult`，赋值给 `QSqlQuery`
- **修复**: 改为 `QueryResult userInfo = ...`，通过 `userInfo.query` 访问 QSqlQuery

### Bug 3: user_biz.cpp ListUsers 参数数量不匹配
- **文件**: `internal/biz/user/user_biz.cpp`
- **行**: 68
- **问题**: `ListUsers(systemId, page)` 只传2个参数，repo 需要9个
- **修复**: 调用9参数版本，空过滤条件传空字符串

### Bug 4: user_biz.h ListUsers 签名不一致
- **文件**: `internal/biz/user/user_biz.h`
- **行**: 26
- **修复**: 移除旧的2参数声明（已由9参数版本替代）

---

## 阶段二：DataBaseManager 多线程支持

### 2.1 设计方案
Qt `QSqlDatabase` 是线程本地的，不能跨线程共享。方案：

**Thread-Local Connection（推荐）**:
- `DataBaseManager::db(systemId)` 改为线程本地连接
- 每个线程首次调用时创建连接，后续复用
- 主线程连接保持不变（给同步代码用）

### 2.2 修改文件
- `internal/data/data.h`: 添加 `QThreadStorage` 线程本地连接存储
- `internal/data/data.cpp`: 实现线程本地连接创建逻辑

### 2.3 伪代码
```cpp
// data.h
class DataBaseManager {
    QThreadStorage<QSqlDatabase> m_threadLocalDb; // 线程本地连接缓存
    // ...
    QSqlDatabase db(int systemId = 1) const; // 改为非 const，按需创建
};

// data.cpp
QSqlDatabase DataBaseManager::db(int systemId) const {
    // 优先使用线程本地连接
    if (m_threadLocalDb.hasLocalData()) {
        QSqlDatabase& cached = m_threadLocalDb.localData();
        if (cached.isOpen()) return cached;
    }
    // 创建新连接
    QSqlDatabase conn = createConnection(systemId);
    m_threadLocalDb.setLocalData(conn);
    return conn;
}
```

---

## 阶段三：路由异步改造

### 3.1 核心模式
Qt 官方支持路由返回 `QFuture<QHttpServerResponse>`：
```cpp
server.route("/api/v1/users", QHttpServerRequest::Method::Get,
    [](const QHttpServerRequest& req) {
        return QtConcurrent::run([req]() {
            // 在线程池中执行 DB 查询
            auto result = UserRepo::instance().ListUsers(...);
            return JsonResponse(result.data);
        });
    });
```

### 3.2 改造范围
| 路由 | 方法 | 改造方式 |
|------|------|----------|
| `GET /api/v1/users` | ListUsers | QtConcurrent::run (DB 查询) |
| `GET /api/v1/users/<id>` | GetUserById | QtConcurrent::run (DB 查询) |
| `POST /api/v1/users` | CreateUser | QtConcurrent::run (DB 写入) |
| `PUT /api/v1/users/<id>` | UpdateUser | QtConcurrent::run (DB 写入) |
| `DELETE /api/v1/users/<id>` | DeleteUser | QtConcurrent::run (DB 删除) |
| `POST /api/v1/login` | Login | QtConcurrent::run (DB 查询 + JWT) |
| `POST /api/v1/user/list` | UserList | QtConcurrent::run (DB 查询) |
| `GET /api/v1/docs.json` | OpenAPI | 保持同步（纯内存操作） |
| `GET /api/v1/docs` | Swagger UI | 保持同步（静态 HTML） |

### 3.3 改造步骤
1. 路由 lambda 返回类型改为 `QFuture<QHttpServerResponse>`
2. 内部用 `QtConcurrent::run` 包装 DB 操作
3. Service 层和 Biz 层保持不变（线程安全，无状态）

### 3.4 afterRequest 中间件兼容性
`afterRequest` 目前处理 `QHttpServerResponse`。文档说明：
> addAfterRequestHandler 仅对返回 `QHttpServerResponse` 或 `QFuture<QHttpServerResponse>` 的路由生效

所以中间件需要适配 `QFuture<QHttpServerResponse>` 的处理。Qt 内部会展开 future 并依次调用 afterRequest handler。

---

## 阶段四：Cron 定时任务异步优化

### 4.1 当前状态
`jobpanel.cpp` 使用 `QTimer::singleShot(0, this, ...)` 回到主线程执行 DB 查询。

### 4.2 改造为 QtConcurrent::run
```cpp
m_sDeviceParamId = scheduler->addJob(cronExpr.toStdString(), [=]() {
    QtConcurrent::run([=]() {
        // 在线程池中执行 DB 查询
        UserBiz bizUser;
        JsonObjectResult jResult = bizUser.deviceParamPush(wsJson);
        // ...
    });
});
```

---

## 阶段五：编译验证

### 5.1 需要的模块
`qKratos.pro` 已包含 `QT += core network httpserver sql`
需确认 `QT += concurrent` 已添加（QtConcurrent 模块）

### 5.2 验证命令
```bash
qmake && make
```

---

## 修改文件清单

| 文件 | 改动类型 | 阶段 |
|------|----------|------|
| `internal/server/http_server.cpp` | Bug fix (conflict markers) | 一 |
| `internal/biz/user/user_biz.h` | Bug fix (signature) | 一 |
| `internal/biz/user/user_biz.cpp` | Bug fix (types + args) | 一 |
| `internal/data/data.h` | 多线程连接支持 | 二 |
| `internal/data/data.cpp` | 线程本地连接实现 | 二 |
| `api/user/v1/user_route.cpp` | 异步路由改造 | 三 |
| `internal/server/http_server.h` | QFuture 兼容 | 三 |
| `internal/server/http_server.cpp` | afterRequest 适配 | 三 |
| `internal/pkg/cron/jobpanel.cpp` | QtConcurrent 异步 | 四 |
| `qKratos.pro` | 添加 concurrent 模块 | 五 |

---

## 风险与注意事项

1. **HTTP/1.1 响应顺序**: `QFuture` 路由在 HTTP/1.1 下响应必须按请求顺序。如果请求 A 比 B 慢，A 的响应会在 B 之后发送（但 HTTP/1.1 本身就保证顺序）。
2. **线程安全**: `UserRepo` 是无状态单例，线程安全。`UserBiz` 也是无状态的。`Casbin SyncedEnforcer` 内部有锁。
3. **QSqlDatabase 线程本地**: 每个线程首次使用时创建连接，会增加少量延迟。可考虑预热连接池。
4. **错误处理**: 异步线程中的异常需要通过 `QFuture` 传播，不能直接返回 `Status()`。
