# ============================================================================
# qprotobuf.pri —— Protobuf 3.11.4 集成（Qt 5.12 / qmake），移植自 qProtobuf 工程
#
# 已针对 qKratos 适配：
#   1. 本文件位于 third_party/qprotobuf/，内置源码与构建产物路径随之下移；
#   2. .proto 来源对齐 Go Kratos 约定：api/<模块>/v1/*.proto（自动扫描）；
#      每个 .proto 生成到其自身所在目录（.pb.h / .pb.cc / .pb(描述符集) 与 .proto 同级）；
#   3. 每个 proto 用「输入文件所在目录」做 -I 与输出目录，天然支持多模块。
#
# 用法（在 app 工程 .pro 中）：
#   include($$PWD/third_party/qprotobuf/qprotobuf.pri)
#
# 依赖定位优先级：
#   1. qmake 参数 / 环境变量：PROTOBUF_ROOT（外部预编译库，含 include/ lib/ bin/）
#   2. 工程内置源码：third_party/qprotobuf/protobuf-src + 子工程自动编译产物
#      （顶层 qKratos.pro 已是 TEMPLATE=subdirs，先编 libprotobuf / protoc，再编 app；
#        产物在 third_party/qprotobuf/protobuf/<debug|release>/ 下）
# ============================================================================

isEmpty(PROTOBUF_ROOT): PROTOBUF_ROOT = $$(PROTOBUF_ROOT)

win32: PROTOC_EXT = .exe

# 构建类型：debug / release 产物分目录，避免互相覆盖
CONFIG(debug, debug|release): QPB_BUILD = debug
else: QPB_BUILD = release

# 内置源码与产物位置（本文件在 third_party/qprotobuf/ 下）
QPB_SRC_DIR = $$PWD/protobuf-src
QPB_OUT_DIR = $$PWD/protobuf/$$QPB_BUILD

PROTOBUF_INCLUDE_DIR =
PROTOBUF_LIB_DIR =

# ---- 优先级 1：外部预编译库（显式指定 PROTOBUF_ROOT）-----------------------
!isEmpty(PROTOBUF_ROOT) {
    PROTOBUF_INCLUDE_DIR = $$PROTOBUF_ROOT/include
    PROTOBUF_LIB_DIR     = $$PROTOBUF_ROOT/lib
    isEmpty(PROTOC): PROTOC = $$PROTOBUF_ROOT/bin/protoc$$PROTOC_EXT
} else {
    # ---- 优先级 2：工程内置源码构建产物 -------------------------------------
    exists($$QPB_SRC_DIR/src/google/protobuf/stubs/common.h) {
        PROTOBUF_INCLUDE_DIR = $$QPB_SRC_DIR/src
        PROTOBUF_LIB_DIR     = $$QPB_OUT_DIR/lib
        isEmpty(PROTOC): PROTOC = $$QPB_OUT_DIR/bin/protoc$$PROTOC_EXT
    }
}

!isEmpty(PROTOBUF_INCLUDE_DIR) {
    INCLUDEPATH += $$PROTOBUF_INCLUDE_DIR
    DEPENDPATH  += $$PROTOBUF_INCLUDE_DIR

    LIBS += -L$$PROTOBUF_LIB_DIR -lprotobuf
    win32: LIBS += -lws2_32
    unix: LIBS += -lpthread -latomic

    # 若 protobuf 编译时带 zlib，加上 CONFIG+=protobuf_zlib
    CONFIG(protobuf_zlib): LIBS += -lz
} else {
    warning("qprotobuf.pri: 未找到 protobuf 依赖。请将源码放在 third_party/qprotobuf/protobuf-src（由顶层 subdirs 自动构建），或设置 PROTOBUF_ROOT 指向 3.11.4 安装目录。")
}

# ---------------------------------------------------------------------------
# 封装类（QProtoCodec / QProtoSchema / QProtoMessage）
# ---------------------------------------------------------------------------
QPROTOBUF_SRC_DIR = $$PWD/src

INCLUDEPATH += $$QPROTOBUF_SRC_DIR
DEPENDPATH  += $$QPROTOBUF_SRC_DIR

SOURCES += \
    $$QPROTOBUF_SRC_DIR/qprotobufcodec.cpp \
    $$QPROTOBUF_SRC_DIR/qprotoschema.cpp \
    $$QPROTOBUF_SRC_DIR/qprotomessage.cpp

HEADERS += \
    $$QPROTOBUF_SRC_DIR/qprotobufcodec.h \
    $$QPROTOBUF_SRC_DIR/qprotoschema.h \
    $$QPROTOBUF_SRC_DIR/qprotomessage.h \
    $$QPROTOBUF_SRC_DIR/qprotoschema_p.h

# ---------------------------------------------------------------------------
# .proto 代码生成：默认自动扫描 api/<模块>/v1/*.proto（Kratos 约定）；
#   也可用 PROTO_DIRS（空格分隔多个目录）显式覆盖；无 api/*/v1 时回退到 protos/。
#   注：qmake 的 $$files() 仅支持末级通配符，故先列 api/* 的模块目录，再进各 <模块>/v1。
# ---------------------------------------------------------------------------
PROTO_FILES =
isEmpty(PROTO_DIRS) {
    _apimods = $$files($$_PRO_FILE_PWD_/api/*)
    for(m, _apimods) {
        _v1dir = $$m/v1
        exists($$_v1dir) {
            _pf = $$files($$_v1dir/*.proto)
            !isEmpty(_pf): PROTO_FILES += $$_pf
        }
    }
    isEmpty(PROTO_FILES): PROTO_FILES = $$files($$_PRO_FILE_PWD_/protos/*.proto)
} else {
    for(d, PROTO_DIRS): PROTO_FILES += $$files($$d/*.proto)
}
for(proto_file, PROTO_FILES): INCLUDEPATH += $$dirname(proto_file)

!isEmpty(PROTO_FILES) {
    # 生成的头文件加入 HEADERS，方便 IDE 索引（首次构建前不存在，存在后才加入）
    for(proto_file, PROTO_FILES) {
        pb_header = $$replace(proto_file, \.proto$, .pb.h)
        exists($$pb_header): HEADERS += $$pb_header
    }

    protobuf_cpp.input  = PROTO_FILES
    # 输出到「输入文件所在目录」，天然支持多模块多目录
    protobuf_cpp.output = ${QMAKE_FILE_IN_PATH}/${QMAKE_FILE_BASE}.pb.cc
    # 用输入文件所在目录同时作为 --cpp_out / --descriptor_set_out / -I 的位置。
    # 注：${QMAKE_FILE_IN_PATH} 由 make 在运行期替换，不能包在 $$shell_path() 里（会提前求值）。
    protobuf_cpp.commands = $$shell_path($$PROTOC) \
        --cpp_out=${QMAKE_FILE_IN_PATH} \
        --descriptor_set_out=${QMAKE_FILE_IN_PATH}/${QMAKE_FILE_BASE}.pb \
        --include_imports \
        -I${QMAKE_FILE_IN_PATH} \
        ${QMAKE_FILE_IN}
    protobuf_cpp.variable_out = PROTO_GENERATED_SRCS
    protobuf_cpp.name = protobuf
    QMAKE_EXTRA_COMPILERS += protobuf_cpp

    # 把生成的 .pb.cc 放到 SOURCES 最前，串行构建时先运行 protoc 生成 *.pb.h，
    # 后续编译单元（如调用方源码）才能 #include 到生成头。
    for(proto_file, PROTO_FILES) {
        pb_cc = $$replace(proto_file, \.proto$, .pb.cc)
        SOURCES = $$pb_cc $$SOURCES
    }
}
