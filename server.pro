# ============================================================================
# server.pro —— qKratos HTTP 服务应用（app 子工程）
# 由顶层 qKratos.pro（TEMPLATE=subdirs）调度，在 third_party/qprotobuf 之后构建。
# ============================================================================

QT -= gui

QT += core network httpserver sql concurrent websockets

TARGET = qratos-server

CONFIG += c++17 console
CONFIG -= app_bundle

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
        api/user/v1/user_route.cpp \
        cmd/server/main.cpp \
        internal/biz/user/user_biz.cpp \
        internal/conf/conf.cpp \
        internal/data/data.cpp \
        internal/data/user/user_repo.cpp \
        internal/pkg/cache/redis.cpp \
        internal/pkg/casbin/casbin_dm_adapter.cpp \
        internal/pkg/codec/codec.cpp \
        internal/pkg/http/request_data.cpp \
        internal/pkg/cron/cron_scheduler.cpp \
        internal/pkg/cron/jobpanel.cpp \
        internal/pkg/jwt/jwt.cpp \
        internal/pkg/log/logger.cpp \
        internal/server/http_server.cpp \
        internal/server/websocket_server.cpp \
        internal/service/run_analyze/runanalyzeserviceimpl.cpp \
        internal/service/user/user_service.cpp

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

HEADERS += \
    api/user/v1/user_route.h \
    cmd/server/appcontext.h \
    internal/biz/user/user_biz.h \
    internal/conf/conf.h \
    internal/data/data.h \
    internal/data/user/user_repo.h \
    internal/pkg/casbin/casbin_dm_adapter.h \
    internal/pkg/codec/codec.h \
    internal/pkg/http/request_data.h \
    internal/pkg/cron/cron_scheduler.h \
    internal/pkg/cron/jobpanel.h \
    internal/pkg/error/error_code.h \
    internal/pkg/global/global.h \
    internal/pkg/jwt/jwt.h \
    internal/pkg/log/logger.h \
    internal/pkg/middleware/auth.h \
    internal/pkg/permission/data_scope.h \
    internal/pkg/response/response.h \
    internal/server/http_server.h \
    internal/server/websocket_server.h \
    internal/service/run_analyze/runanalyzeserviceimpl.h \
    internal/service/user/user_service.h

DISTFILES += \
    configs/config.json

 #jwt-cpp
INCLUDEPATH += $$PWD/third_party/jwt-cpp/include

win32 {
# 直接指定 OpenSSL 根目录，不再通过 `where g++` 反推（避免 qmake 执行外部命令取错编译器/卡顿）。
# 按目标架构区分：64 位用 mingw730_64，32 位用 mingw730。
# 如与你的实际安装结构不同，改这里的 OPENSSL_ROOT 即可。
QT_PREFIX_PATH = $$[QT_INSTALL_PREFIX]
QT_ROOT_DIR1 = $$dirname(QT_PREFIX_PATH)
QT_ROOT_DIR2 = $$dirname(QT_ROOT_DIR1)
QT_TOOLS_ROOT = $$QT_ROOT_DIR2/Tools
contains(QT_ARCH, x86_64) {
    OPENSSL_ROOT = $${QT_TOOLS_ROOT}/mingw730_64/opt
} else {
    OPENSSL_ROOT = $${QT_TOOLS_ROOT}/mingw730/opt
}

INCLUDEPATH += $${OPENSSL_ROOT}/include
LIBS += -L$${OPENSSL_ROOT}/lib -lssl -lcrypto -lws2_32 -lcrypt32
LIBS += -L$${OPENSSL_ROOT}/bin -leay32
}

INCLUDEPATH += $$PWD/third_party/casbin-cpp/include
LIBS += -L$$PWD/third_party/casbin-cpp/bin -lcasbin

#cron-cpp定时任务
INCLUDEPATH += $$PWD/third_party/cron-cpp/include

# ============================================================================
# Protobuf 集成（Kratos 风格：api/<模块>/v1/*.proto）
# 自动编译 QProto* 封装类、生成并编译 api 下所有 .proto，链接内置 libprotobuf。
# ============================================================================
include($$PWD/third_party/qprotobuf/qprotobuf.pri)
# ============================================================================
# rapidYAML 集成（YAML 配置解析，header-only 单头模式）
# 头文件缺失时该 pri 为空操作，项目仍可编译；放置说明见
# third_party/rapidyaml/rapidyaml/README.txt
# ============================================================================
include($$PWD/third_party/rapidyaml/rapidyaml.pri)