# ============================================================================
# server.pro —— qKratos HTTP 服务应用（app 子工程）
# 由顶层 qKratos.pro（TEMPLATE=subdirs）调度，在 third_party/qprotobuf 之后构建。
# ============================================================================

QT -= gui

QT += core network httpserver sql concurrent websockets
QT += concurrent

TARGET = qratos-server

CONFIG += c++17 console
CONFIG -= app_bundle

DEFINES += QT_DEPRECATED_WARNINGS
DEFINES -= HTTPSERVER_INSTANCE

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
# 1. 强制向系统询问 g++ 的绝对路径
FULL_CXX_RAW = $$system("where g++")

# 2. 处理路径格式 (非常重要！)
FULL_CXX_PATH = $$member(FULL_CXX_RAW, 0)
FULL_CXX_PATH = $$replace(FULL_CXX_PATH, \\\\, /)

# 4. 开始推导目录
COMPILER_BIN = $$dirname(FULL_CXX_PATH)
TOOLCHAIN_ROOT = $$dirname(COMPILER_BIN)

# 5. 拼接 OpenSSL 路径
OPENSSL_LIB_PATH = $$TOOLCHAIN_ROOT/opt/lib
OPENSSL_INC_PATH = $$TOOLCHAIN_ROOT/opt/include
OPENSSL_BIN_PATH = $$TOOLCHAIN_ROOT/opt/bin

# 4. 应用配置
INCLUDEPATH += $$OPENSSL_INC_PATH
LIBS += -L$$OPENSSL_LIB_PATH -lssl -lcrypto -lws2_32 -lcrypt32
LIBS += -L$$OPENSSL_BIN_PATH -leay32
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