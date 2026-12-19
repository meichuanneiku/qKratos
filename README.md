# qKratos

qKratos 是 **Go Kratos 微服务框架的 C++/Qt 实现**：基于 Qt 5.12 的 `QtHttpServer` 提供 HTTP 服务，
按 Kratos 的 `api / cmd / internal(biz, data, service, server, pkg)` 分层组织代码，内置配置加载、
JWT 鉴权、Casbin 权限、Redis 缓存、定时任务、日志、统一响应、Protobuf 编解码与在线 API 文档（Swagger）。

---

## 一、环境要求

| 项 | 要求 |
|---|---|
| 操作系统 | Windows（开发）/ 银河麒麟 x86、ARM（目标，需对应工具链） |
| Qt | Qt 5.12.8，**MinGW 7.3 64-bit** 套件；需含 `QtHttpServer`、`QtWebSockets`、`QtSslServer` 模块 |
| C++ 标准 | C++17 |
| 编译器 | Qt 自带 `Tools/mingw730_64`（**勿混用 Strawberry/MSYS2 的 g++**，否则链接报未定义符号） |
| 数据库 | PostgreSQL / MySQL / 达梦 DM8（`QDM` 驱动）之一，按 `configs/config.json` 选择 |
| Redis | 可选；连不上会自动降级为无缓存，不影响启动 |
| 网络 | 访问 Swagger UI 需外网（前端资源走 CDN） |

> 构建前请把 **Qt 的 `bin` 与 `Tools/mingw730_64/bin` 置于 PATH 最前**。

---

## 二、快速开始

### 1. 构建

工程是 qmake 的 `subdirs` 结构：先编译内置 protobuf 依赖（`third_party/qprotobuf`），再编译 HTTP 服务（`server.pro`）。

```bash
# 命令行（建议 release-only，避免 protobuf debug+release 各编一遍）
qmake qKratos.pro -spec win32-g++ "CONFIG+=release" "CONFIG-=debug_and_release"
mingw32-make -j4
```

或用 **Qt Creator 直接打开 `qKratos.pro`** 构建（会自动按序构建子工程）。

- 首次构建会从源码编译 protobuf 3.11.4（约 160 个源文件，5~15 分钟），之后为增量构建。
- 仅想先编 protobuf 依赖库：`cd third_party/qprotobuf && bash build_lib.sh`。

### 2. 运行

```bash
# 在项目根目录运行（configs/config.json 是相对路径；Windows 可执行文件为 qratos-server.exe）
# 命令行 in-source 构建产物在项目根；Qt Creator 构建则在 build 输出目录
./qratos-server -c configs/config.json
```

命令行参数：`-c/--config <file>` 指定配置文件，默认 `configs/config.json`。

启动流程（`cmd/server/main.cpp`）：加载配置 → 初始化日志 → 创建定时任务调度器 → 连接数据库 → 初始化 Redis →
创建 HTTP 服务 → 注册业务路由与文档路由 → 监听端口 → 启动定时任务 → 进入事件循环。**数据库连不上会直接退出。**

---

## 三、目录结构（每个文件/目录是干什么的）

```
qKratos/
├── qKratos.pro                     # 顶层工程：TEMPLATE=subdirs，依次构建 qprotobuf → server
├── server.pro                      # 主程序(app)子工程：C++ 源文件清单 + 第三方依赖 + include qprotobuf.pri
├── README.md                       # 本文档
├── configs/
│   └── config.json                 # 全局配置（服务端口/数据库/Redis/JWT/Casbin/日志/定时任务/表名）
├── api/                            # 接口层（对应 Kratos 的 api/，路由与 protobuf 契约）
│   ├── user/v1/
│   │   ├── user.proto              #   用户模块 protobuf 契约（GetUserRequest/Reply、Echo）
│   │   ├── user_route.h            #   用户路由注册声明
│   │   └── user_route.cpp          #   把 URL 映射到 UserServiceImpl（含 proto 版接口、公开 ping/echo）
│   └── docs/v1/
│       └── docs_route.h            #   在线 API 文档：/api/v1/docs.json(OpenAPI) 与 /api/v1/docs(Swagger UI)
├── cmd/server/
│   ├── main.cpp                    # 程序入口：命令行/配置/DB/Redis/日志/定时任务/路由注册/监听
│   └── appcontext.h                # 全局上下文单例（持有 CronScheduler、WebSocket 连接表）
├── internal/                       # 内部实现（对应 Kratos 的 internal/）
│   ├── conf/
│   │   ├── conf.h                  #   配置数据结构（ServerConfig/DataConfig/AuthConfig/Log/TableConfig...）
│   │   └── conf.cpp                #   解析 config.json，Config 单例
│   ├── data/
│   │   ├── data.h                  #   数据库连接管理 DataBaseManager（线程本地连接、连接数监控）
│   │   ├── data.cpp                #   建立/管理数据库连接
│   │   └── user/user_repo.h/.cpp   #   用户表数据访问（FindByName、增删改查等）
│   ├── biz/
│   │   └── user/user_biz.h/.cpp    #   用户业务逻辑（登录校验+签发 JWT、用户 CRUD）
│   ├── service/
│   │   ├── user/user_service.h/.cpp          # 用户服务实现：解析请求→调用 biz→组织响应（含 proto 方法与 Ping）
│   │   └── run_analyze/runanalyzeserviceimpl.h/.cpp  # 运行分析服务实现
│   ├── server/
│   │   └── http_server.h/.cpp      # HTTP 服务封装：注册服务、中间件链（鉴权/统一响应/日志）、监听、WebSocket
│   └── pkg/                        # 通用组件（对应 Kratos 的 pkg/）
│       ├── cache/
│       │   ├── cache.h             #   缓存抽象接口（set/get/del/exists）
│       │   ├── cache_manager.h     #   缓存管理器单例（初始化 Redis，失败降级）
│       │   └── redis.h/.cpp        #   Redis 缓存实现
│       ├── casbin/
│       │   └── casbin_dm_adapter.h/.cpp  # Casbin 达梦数据库适配器（策略加载/保存）
│       ├── codec/
│       │   └── codec.h/.cpp        #   Protobuf 编解码（按 Content-Type 分发、DecodeProto/ProtoResponse）
│       ├── cron/
│       │   ├── cron_scheduler.h/.cpp  # 定时任务调度器（基于 cron-cpp）
│       │   └── jobpanel.h/.cpp        # 具体任务面板（如 deviceParam 每 10 秒）
│       ├── error/
│       │   ├── error_code.h        #   错误码枚举（Success=0、HTTP 码、自定义码 >=1000）
│       │   └── error_info.cpp      #   错误码与描述信息
│       ├── global/
│       │   └── global.h            #   通用返回结构（QueryResult、JsonObjectResult）
│       ├── jwt/
│       │   └── jwt.h/.cpp          #   JWT 签发/校验（Claims、sign/verify）
│       ├── log/
│       │   └── logger.h/.cpp       #   日志系统（QDebugLogger 单例，异步/滚动/分级/可选控制台）
│       ├── middleware/
│       │   └── auth.h/.cpp         #   鉴权中间件（白名单放行、JWT 校验、Casbin 授权）
│       ├── permission/
│       │   └── data_scope.h        #   数据权限（DataScope 范围）
│       └── response/
│           └── response.h          #   统一响应构造（JsonResponse / Status / TextResponse）
├── docs/
│   └── porting-qprotobuf.md        # Protobuf 移植与集成详细说明
├── tests/                          # 测试工程（本地验证用，已在 .gitignore 中，不纳入远端版本）
│   ├── tests.pro / tst_qKratos.cpp #   原有单元测试（JWT/JsonResponse/Status/错误码）
│   └── proto/                      #   Protobuf 移植自检工程（proto_selftest）
└── third_party/
    ├── casbin-cpp/                 # Casbin C++ 库
    ├── cron-cpp/                   # cron 表达式解析库
    ├── jwt-cpp/                    # JWT 库
    ├── qprotobuf/                  # 移植的 Protobuf 3.11.4 运行库 + 封装类（QProtoCodec/Schema/Message）
    └── bin/                        # 运行期依赖的动态库
```

> 提示：一个模块通常包含 `api/<模块>/v1/`（路由 + proto）与 `internal/{service,biz,data}/<模块>/`（服务/业务/数据）三部分。

---

## 四、架构分层与一次请求的处理流程

| 层 | 目录 | 职责 |
|---|---|---|
| 接口层 | `api/` | 定义 URL 路由、protobuf 契约，把请求转交 service |
| 服务层 | `internal/service/` | 解析请求、编排业务、组织响应 |
| 业务层 | `internal/biz/` | 纯业务逻辑（如登录、权限判断） |
| 数据层 | `internal/data/` | 数据库访问（Repository）、连接管理 |
| 配置/服务器/通用 | `internal/conf`、`internal/server`、`internal/pkg` | 配置、HTTP 服务与中间件、JWT/Casbin/缓存/日志/错误码等 |

一次请求的流转：

```
HTTP 请求
  → loggingMiddleware（打印 Request/Response）
  → authMiddleware（白名单放行 / 校验 Bearer JWT / Casbin 授权，失败返回 401/403）
  → api 层路由（user_route.cpp）→ service → biz → data
  → responseMiddleware（统一封装为 {code, message, data}，HTTP 状态码）
  → 返回
```

中间件在启动时通过 `server.afterRequest(...)` 装配（见 `internal/server/http_server.cpp`）。注册一个业务模块只需在 `main.cpp` 加一行：`server.registerService(&impl, RegisterXxxRoutes);`。

---

## 五、配置说明（`configs/config.json`）

| 节点 | 字段 | 说明 |
|---|---|---|
| `server.http` | `addr` / `port` / `timeout` | HTTP 监听地址、端口、请求超时(ms) |
| `server.ws` | `addr` / `port` | WebSocket 监听地址、端口 |
| `data.mysql` | `host/port/user/password/dbname/maxConnections` | MySQL 连接 |
| `data.postgresql` | `host/port/user/password/dbname/maxConnections` | PostgreSQL 连接 |
| `data.dmsql` | 同上 + `driverType` | 达梦 DM8（`driverType: QDM`）连接 |
| `data.redis` | `addr` / `password` / `db` | Redis 连接 |
| `auth` | `jwtKey` / `expires` | JWT 密钥、过期秒数 |
| `casbin` | `path` | Casbin 模型文件路径（如 `configs/authz/casbin_model.conf`） |
| `log` | `logDir/prefix/maxSize/logLevel/consoleOutput/async` | 日志目录、前缀、单文件上限、级别、是否控制台、是否异步 |
| `cron` | 数组：`jobName` / `cronExpr` | 定时任务（cron 表达式） |
| `table` | 各表名 | 业务用到的数据表（如 `XXGY.YHGL_USER`） |

> ⚠️ `config.json` 含数据库口令、`jwtKey` 等敏感信息，请按部署环境修改并妥善保管，切勿外泄。
> 示例（字段示意，非真实值）：
> ```json
> { "server": { "http": { "addr": "0.0.0.0", "port": 8080, "timeout": 2000 } },
>   "data": { "postgresql": { "host": "127.0.0.1", "port": 5432, "user": "your-user", "password": "your-password", "dbname": "postgres", "maxConnections": 20 } } }
> ```

---

## 六、统一响应与错误码

所有 JSON 响应由 `responseMiddleware` 统一封装为：

```json
{ "code": 200, "message": "成功", "data": { ... } }
```

- **`code` 与 HTTP 状态码一致**：成功为 `200`；HTTP 状态码同为 `200`（用 `curl -i` 可见）。
- 业务错误使用**自定义错误码（>= 1000）**：此时 HTTP 仍返回 200，`code` 为具体错误码、`message` 为对应描述（见 `http_server.cpp` 的 `responseMiddleware` / `getMessage`）。
- 参数/鉴权等标准错误（400/401/403 等）沿用对应 HTTP 状态码。
- 统一出口用 `response.h` 的 `Ok(data)` / `Fail(ErrorCode, data)`：`code` 全部来自 `ErrorCode` 枚举、`message` 全部来自 `errorMessage()`（两者都集中在 `error_code.h`），业务只引用枚举、不散落文案。示例：`return Ok(data);` / `return Fail(UserNotFound);`。普通 `JsonResponse(obj)` 仍按默认封装（成功 code=200、message=成功）。
- 构造工具见 `internal/pkg/response/response.h`：`JsonResponse(obj)`、`Status(errorCode)`、`TextResponse(str)`。

---

## 七、鉴权与权限

- **JWT**：登录接口 `POST /api/v1/login` 校验通过后由 `internal/pkg/jwt` 签发 token（claims 含 sub/name/roles/roleId/departmentId/dataScope/exp/iat）。
- **中间件**（`internal/pkg/middleware/auth.h`）：除白名单外，所有接口要求请求头 `Authorization: Bearer <token>`，否则返回 `401`。
  - 白名单：`/api/v1/login`、`/api/v1/public/*`、`/api/v1/timeout`。
- **Casbin 授权**：token 有效后按 `用户名 / 路径 / 方法` 做权限判定，无权限返回“禁止访问”。
- **数据权限**：`internal/pkg/permission/data_scope.h` 定义数据可见范围。

登录 + 携带 token 调用示例：

```bash
# 1) 登录拿 token
curl -X POST http://127.0.0.1:8080/api/v1/login \
  -H "Content-Type: application/json" -H "systemId: 1" \
  -d "{\"username\":\"your-user\",\"password\":\"your-password\"}"

# 2) 带 token 访问需鉴权接口
curl "http://127.0.0.1:8080/api/v1/user?id=1001" \
  -H "Authorization: Bearer <token>" -H "systemid: 1"
```

---

## 八、在线 API 文档（Swagger）

由 `api/docs/v1/docs_route.h` 提供，在 `main.cpp` 里通过 `RegisterDocsRoutes(server.server())` 注册两个路由：

| 路由 | 作用 |
|---|---|
| `GET /api/v1/docs.json` | 返回 **OpenAPI 3.0.3** 规范 JSON（由 `generateOpenApiSpec()` 动态生成，当前内置了登录、用户增删改查等接口描述） |
| `GET /api/v1/docs` | 返回一个 HTML 页面，用 **Swagger UI**（从 `cdn.jsdelivr.net/npm/swagger-ui-dist@5` 加载 JS/CSS）渲染，页面内请求 `/api/v1/docs.json` 展示交互式文档 |

### 如何查看
浏览器打开：`http://127.0.0.1:8080/api/v1/docs`（需本机可访问外网，以加载 CDN 上的 Swagger UI 资源）。

> ✅ **鉴权说明**：`/api/v1/docs`、`/api/v1/docs.json` 已加入鉴权白名单（`authWhitelist`），可直接访问、无需 token。
> 内网/离线环境如需摆脱 CDN 依赖，可把 Swagger UI 静态资源本地化（放到 `third_party/bin` 或 Qt 资源）后自行托管。

### 如何给新接口补文档
编辑 `generateOpenApiSpec()`，往 `paths` 里追加条目即可。例如新增 `GET /api/v1/public/ping`：

```cpp
QJsonObject ping;
ping["tags"] = QJsonArray{"系统"};
ping["summary"] = "健康检查（protobuf 自检）";
QJsonObject resp; resp["200"] = QJsonObject{{"description", "ok"}};
ping["responses"] = resp;
paths["/api/v1/public/ping"] = QJsonObject{{"get", ping}};
```

---

## 九、Protobuf 集成与使用

移植自 qProtobuf，内置 protobuf 3.11.4（无需预装）。详见 [docs/porting-qprotobuf.md](docs/porting-qprotobuf.md)。

- **契约位置**：`api/<模块>/v1/*.proto`（Kratos 约定）。
- **自动生成**：`third_party/qprotobuf/qprotobuf.pri` 在 qmake 时自动扫描 `api/<模块>/v1/*.proto`，用内置 `protoc`
  生成 `.pb.cc/.pb.h/.pb`(描述符集) 到 proto 同目录，并把 `.pb.cc` 加进编译。
  - **新增/删除/修改模块的 `.proto` 不需要改 `.pri` 或 `server.pro`**，只需**重新执行一次 qmake**（Qt Creator 会自动 re-qmake；命令行 `qmake` 后再 `make`）。仅改 proto 内容则直接 `make` 即可（按时间戳自动重跑 protoc）。
- **codec 层**：`internal/pkg/codec` 按 `Content-Type: application/x-protobuf` 分发，提供 `DecodeProto<T>()` / `ProtoResponse<T>()`。
- **示例接口**：
  - `POST /api/v1/user/get.proto`：protobuf 请求 → 查询用户 → protobuf 响应（走鉴权）。
  - `POST /api/v1/public/proto/echo`：原样回显 EchoRequest（公开）。
  - `GET  /api/v1/public/ping`：服务端跑一次 protobuf 编解码往返并返回 JSON 报告（公开）：

    ```bash
    curl http://127.0.0.1:8080/api/v1/public/ping
    # {"code":200,"message":"成功","data":{"status":"ok","protobuf":"ok","proto_bytes":6,"codec":"QProtoCodec / protobuf 3.11.4","server_time":"..."}}
    ```
    `data.protobuf == "ok"` 即表示 protobuf 集成正常。
- **运行期动态解析**：`QProtoSchema` 可加载 `.pb` 描述符集，`QProtoMessage` 按字段名读写（适合字段不定的报文，如遥测）。

---

## 十、已实现接口一览

| 方法 | 路径 | 说明 | 鉴权 |
|---|---|---|---|
| POST | `/api/v1/login` | 用户登录，返回 token | 否 |
| POST | `/api/v1/users` | 创建用户 | 是 |
| GET | `/api/v1/users` | 用户列表 | 是 |
| GET | `/api/v1/users/<id>` | 按 ID 查询用户 | 是 |
| PUT | `/api/v1/users/<id>` | 更新用户 | 是 |
| GET | `/api/v1/user` | 按 query `id` 查询用户（兼容旧路径） | 是 |
| POST | `/api/v1/user/list` | 用户列表（条件查询） | 是 |
| POST | `/api/v1/user/get.proto` | Protobuf 版查询用户 | 是 |
| POST | `/api/v1/public/proto/echo` | Protobuf 回显自检 | 否（公开） |
| GET | `/api/v1/public/ping` | 健康检查 + protobuf 自检报告 | 否（公开） |
| GET | `/api/v1/docs.json` | OpenAPI 规范 | 见第八节 |
| GET | `/api/v1/docs` | Swagger UI 页面 | 见第八节 |

---

## 十一、通用组件速查

| 组件 | 位置 | 用途 |
|---|---|---|
| 缓存 | `internal/pkg/cache` | `CacheManager::instance().cache()` 取 Redis 实例；未连通时 `isEnabled()==false`，业务需自行降级 |
| 日志 | `internal/pkg/log` | `qDebug()/qInfo()` 等经 `QDebugLogger` 落盘 + 可选控制台；级别/目录/滚动由配置控制 |
| 定时任务 | `internal/pkg/cron` | `CronScheduler` 解析 cron 表达式；`JobPanel` 注册具体任务 |
| JWT | `internal/pkg/jwt` | `JwtHelper::sign(claims)` / `verify(token)` |
| 错误码 | `internal/pkg/error` | `ErrorCode` 枚举与描述 |
| 通用返回 | `internal/pkg/global` | `QueryResult` / `JsonObjectResult`（数据层/业务层统一返回） |

---

## 十二、常见问题排错

| 现象 | 原因与处理 |
|---|---|
| 请求接口返回 `401` | 未带 `Authorization: Bearer <token>` 或路径不在白名单；先登录拿 token。浏览器打开 Swagger 也会因白名单缺失返回 401（见第八节） |
| 带 token 仍被拒 | Casbin 未给该用户/角色对应 `路径+方法` 的权限策略 |
| 启动即退出 | `main.cpp` 先连数据库，连不上会 `return -1`；检查 `config.json` 数据库配置与网络 |
| 运行时缺 `Qt5Core.dll` 等 | 运行环境 PATH 未包含 Qt `bin`；或部署时拷齐 Qt DLL 与插件 |
| 链接报 `__imp__snprintf` 之类未定义 | 混用了 Strawberry/MSYS2 的 g++；改用 Qt 自带 `mingw730_64` 并把其 bin 置于 PATH 最前 |
| 首次构建报 `Failure to find: xxx.pb.cc` | 生成文件尚不存在，protoc 会在 make 阶段先生成，属正常；串行/首次构建已把 `.pb.cc` 排到 SOURCES 最前保证顺序 |
| 日志 `Failed to open log file:\...log` | 日志路径拼接问题（Windows 下盘符/路径），检查 `configs/config.json` 的 `log.logDir` |
| Swagger 页面空白 | 无法访问 CDN；改为本地托管 Swagger UI 静态资源 |

---

## 十三、测试

- `tests/`（已 `.gitignore`，本地验证用，不提交远端）：
  - `tests/tests.pro` + `tst_qKratos.cpp`：原有 QtTest 单测。
  - `tests/proto/proto_selftest`：Protobuf 移植自检（类型化编解码往返、非法字节拒绝、描述符热加载、动态解析）。

```bash
# protobuf 自检
cd tests/proto && qmake proto_selftest.pro -spec win32-g++ && mingw32-make
./proto_selftest.exe          # 末行“结果：全部通过”即成功（exe 位于构建输出目录）
```

---

## 十四、许可证

MIT License