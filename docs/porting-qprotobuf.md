# qProtobuf 移植到 qKratos 说明

将 `4-qProtobuf/qProtobuf` 的 Protobuf（3.11.4）运行库与封装类移植进 qKratos，
并按 Go Kratos 的目录约定与分层完成「库 + HTTP Proto Codec」集成。

## 1. 目录与产物

```
third_party/qprotobuf/                 # 迁入的库（可整体复用）
├── src/                               # QProtoCodec / QProtoSchema / QProtoMessage 封装类
├── protobuf-src/                      # protobuf 3.11.4 源码（随工程自动编译）
├── libprotobuf.pro                    # 编译 libprotobuf 静态库
├── libprotoc.pro                      # 编译 protoc 编译器
├── third_party.pro                    # subdirs：先 libprotobuf 再 libprotoc
├── qprotobuf.pri                      # 集成入口（被 server.pro include）
└── protobuf/<debug|release>/          # 构建产物：lib/libprotobuf.a、bin/protoc(.exe)

api/<模块>/v1/<模块>.proto             # Kratos 风格 proto 定义（如 api/user/v1/user.proto）
internal/pkg/codec/                    # 对齐 kratos encoding 层：按 Content-Type 分发
internal/service/user/                 # proto 接口在业务层的实现（GetUserProto / EchoProto）
server.pro                             # app 子工程（原 qKratos.pro 内容 + include qprotobuf.pri）
qKratos.pro                            # 顶层 TEMPLATE=subdirs：qprotobuf -> qkratos
tests/proto/                           # 独立自检工程（不依赖数据库/HTTP）
```

## 2. 关键改动

| 项 | 说明 |
|----|------|
| 依赖获取 | 内置源码自动编译（忠实 qProtobuf 原设计），首次构建约 5~15 分钟 |
| 顶层工程 | `qKratos.pro` 改为 `TEMPLATE=subdirs`（`CONFIG += ordered`），先编 protobuf 再编 app |
| app 工程 | 原 app 内容抽到 `server.pro`，末尾 `include(third_party/qprotobuf/qprotobuf.pri)` |
| proto 扫描 | `.pri` 适配 Kratos：默认扫描 `api/<模块>/v1/*.proto`，每个 proto 生成到自身目录 |
| codec 层 | `internal/pkg/codec`：`isProtobufContentType` / `DecodeProto<T>` / `ProtoResponse<T>` |
| HTTP 中间件 | `responseMiddleware` 对 `application/x-protobuf` 请求的响应原样透传，不做 JSON 统一封装 |
| 示例接口 | `POST /api/v1/user/get.proto`（走鉴权）、`POST /api/v1/public/proto/echo`（公开自检） |

## 3. 构建

```bash
# 顶层（推荐，自动按序编 protobuf 依赖 + app）
qmake qKratos.pro -spec win32-g++ "CONFIG+=release" "CONFIG-=debug_and_release"
mingw32-make -j4

# 仅单独构建 protobuf 依赖（库产物供其它工程复用）
cd third_party/qprotobuf && bash build_lib.sh

# 独立自检（不依赖数据库/HTTP）
cd tests/proto && qmake proto_selftest.pro -spec win32-g++ && mingw32-make
release/proto_selftest        # 期望最后一行：结果：全部通过
```

> 首次构建建议 release-only（`CONFIG-=debug_and_release`），否则 protobuf 会 debug+release 各编一遍，耗时翻倍。

## 4. 使用

### 4.1 HTTP 层按 Content-Type 收发

请求头 `Content-Type: application/x-protobuf`，body 为 protobuf 二进制；响应同样返回 protobuf。

```cpp
#include "codec.h"        // internal/pkg/codec/codec.h
#include "user.pb.h"      // api/user/v1，构建期生成

QHttpServerResponse UserServiceImpl::GetUserProto(const QHttpServerRequest& req)
{
    using namespace qKratos::Codec;
    user::v1::GetUserRequest request;
    QString err;
    if (!DecodeProto(req, &request, &err)) {          // 解码请求体到生成类
        user::v1::GetUserReply reply;
        reply.set_code(InvalidParams);
        reply.set_message(err.toStdString());
        return ProtoResponse(reply);                  // 编码为 application/x-protobuf 响应
    }
    // ... 业务处理 ...
    user::v1::GetUserReply reply;
    reply.set_code(0);
    return ProtoResponse(reply);
}
```

### 4.2 运行期 schema（描述符热加载，动态解析）

```cpp
QProtoSchema schema;
schema.loadDescriptorSetFile("api/user/v1/user.pb");           // protoc --descriptor_set_out 产物
auto msg = schema.createMessage("user.v1.GetUserReply");
if (msg && msg->parse(bytes)) { const QVariantMap row = msg->toVariantMap(); }
```

### 4.3 新增一个模块的 proto 接口

1. 放 `api/<模块>/v1/<模块>.proto`；
2. 重新 `qmake`（`.pri` 自动纳入生成与编译）；
3. 在对应 service/route 中 include 生成头并使用 codec。

## 5. 与 Go Kratos 的对应关系

| Go Kratos | qKratos（C++/Qt） |
|-----------|-------------------|
| `api/<svc>/v1/*.proto` | `api/<模块>/v1/*.proto` |
| `encoding/json`、`encoding/proto` | `internal/pkg/codec`（按 Content-Type 分发 JSON/Protobuf） |
| transport codec 依据 Content-Type | `responseMiddleware` 依据请求 Content-Type 透传 protobuf |
| protoc-gen-go 生成 pb.go | `qprotobuf.pri` 调 protoc 生成 `*.pb.h/*.pb.cc/*.pb` |

## 6. 常见问题排错

- **protoc 与 libprotobuf 版本不一致**：两者必须同为 3.11.4（内置源码天然成对）。
- **undefined reference to google::protobuf::...**：静态库链接顺序问题，`-lprotobuf` 必须在对象文件之后（`.pri` 已处理）。
- **qmake 报 `Failure to find: xxx.pb.cc`**：首次构建时生成文件尚不存在，属正常，protoc 规则会在 make 阶段先生成；串行/首次构建时 `.pri` 已把 `.pb.cc` 放在 SOURCES 最前保证顺序。
- **多模块 proto 扫描不到**：qmake 的 `$$files()` 仅支持末级通配符，`.pri` 采用「先列 `api/*` 再进 `<模块>/v1`」两层扫描；也可用 `PROTO_DIRS` 显式指定目录。
- **工具链混用导致 `__imp__snprintf` 之类未定义**：确认 `g++`/`mingw32-make` 来自 Qt 自带 `Tools/mingw730_64`，而非 Strawberry/MSYS2；构建时把该目录置于 PATH 最前。
- **完整服务启动失败**：`cmd/server/main.cpp` 会先连数据库，连不上直接退出；仅验证 protobuf 集成请用 `tests/proto` 自检工程。

## 7. 验证

`tests/proto` 自检覆盖：类型化编解码往返、非法字节拒绝、描述符热加载、动态解析、动态按字段构造。
`tests/proto/proto_selftest` 正常退出码 0 且末行「结果：全部通过」即移植成功。