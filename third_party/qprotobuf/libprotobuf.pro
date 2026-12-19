# ============================================================================
# libprotobuf.pro —— 用 Qt 的 MinGW / 系统 GCC 直接编译 protobuf 3.11.4 runtime
#
# 源文件清单来自官方 cmake/libprotobuf-lite.cmake + cmake/libprotobuf.cmake
# （完整 runtime = lite 文件集 + heavy 文件集，与 CMake 构建完全一致）。
# 编译定义与官方 cmake/CMakeLists.txt 对应：GOOGLE_PROTOBUF_CMAKE_BUILD，
# Linux 下额外 HAVE_PTHREAD。本库不依赖 Qt。
# ============================================================================

QT =
TEMPLATE = lib
CONFIG += staticlib c++11
CONFIG -= qt

# 与官方 CMake 一致的编译定义（不用 autotools 的 config.h）
DEFINES += GOOGLE_PROTOBUF_CMAKE_BUILD
unix: DEFINES += HAVE_PTHREAD

# 关闭 protobuf 源码在 GCC 下的警告噪音
QMAKE_CXXFLAGS += -w

# Linux（含银河麒麟 x86_64 / ARM64）：静态库需 -fPIC，供 PIE 可执行文件链接
unix: QMAKE_CXXFLAGS += -fPIC

# 产物输出到源码树固定位置，供 qprotobuf.pri 与 libprotoc.pro 链接
# （debug / release 分目录，避免互相覆盖）
CONFIG(debug, debug|release): DESTDIR = $$PWD/protobuf/debug/lib
else: DESTDIR = $$PWD/protobuf/release/lib

# qmake 解析期创建产物目录（DESTDIR 不会自动创建）
mkpath($$PWD/protobuf/debug/lib)
mkpath($$PWD/protobuf/release/lib)

TARGET = protobuf            # 产物：libprotobuf.a

PROTO_SRC = $$PWD/protobuf-src
INCLUDEPATH += $$PROTO_SRC/src

SOURCES += \
    $$PROTO_SRC/src/google/protobuf/any_lite.cc \
    $$PROTO_SRC/src/google/protobuf/arena.cc \
    $$PROTO_SRC/src/google/protobuf/extension_set.cc \
    $$PROTO_SRC/src/google/protobuf/generated_enum_util.cc \
    $$PROTO_SRC/src/google/protobuf/generated_message_table_driven_lite.cc \
    $$PROTO_SRC/src/google/protobuf/generated_message_util.cc \
    $$PROTO_SRC/src/google/protobuf/implicit_weak_message.cc \
    $$PROTO_SRC/src/google/protobuf/io/coded_stream.cc \
    $$PROTO_SRC/src/google/protobuf/io/io_win32.cc \
    $$PROTO_SRC/src/google/protobuf/io/strtod.cc \
    $$PROTO_SRC/src/google/protobuf/io/zero_copy_stream.cc \
    $$PROTO_SRC/src/google/protobuf/io/zero_copy_stream_impl.cc \
    $$PROTO_SRC/src/google/protobuf/io/zero_copy_stream_impl_lite.cc \
    $$PROTO_SRC/src/google/protobuf/message_lite.cc \
    $$PROTO_SRC/src/google/protobuf/parse_context.cc \
    $$PROTO_SRC/src/google/protobuf/repeated_field.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/bytestream.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/common.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/int128.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/status.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/statusor.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/stringpiece.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/stringprintf.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/structurally_valid.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/strutil.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/time.cc \
    $$PROTO_SRC/src/google/protobuf/wire_format_lite.cc \
    $$PROTO_SRC/src/google/protobuf/any.cc \
    $$PROTO_SRC/src/google/protobuf/any.pb.cc \
    $$PROTO_SRC/src/google/protobuf/api.pb.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/importer.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/parser.cc \
    $$PROTO_SRC/src/google/protobuf/descriptor.cc \
    $$PROTO_SRC/src/google/protobuf/descriptor.pb.cc \
    $$PROTO_SRC/src/google/protobuf/descriptor_database.cc \
    $$PROTO_SRC/src/google/protobuf/duration.pb.cc \
    $$PROTO_SRC/src/google/protobuf/dynamic_message.cc \
    $$PROTO_SRC/src/google/protobuf/empty.pb.cc \
    $$PROTO_SRC/src/google/protobuf/extension_set_heavy.cc \
    $$PROTO_SRC/src/google/protobuf/field_mask.pb.cc \
    $$PROTO_SRC/src/google/protobuf/generated_message_reflection.cc \
    $$PROTO_SRC/src/google/protobuf/generated_message_table_driven.cc \
    $$PROTO_SRC/src/google/protobuf/io/gzip_stream.cc \
    $$PROTO_SRC/src/google/protobuf/io/printer.cc \
    $$PROTO_SRC/src/google/protobuf/io/tokenizer.cc \
    $$PROTO_SRC/src/google/protobuf/map_field.cc \
    $$PROTO_SRC/src/google/protobuf/message.cc \
    $$PROTO_SRC/src/google/protobuf/reflection_ops.cc \
    $$PROTO_SRC/src/google/protobuf/service.cc \
    $$PROTO_SRC/src/google/protobuf/source_context.pb.cc \
    $$PROTO_SRC/src/google/protobuf/struct.pb.cc \
    $$PROTO_SRC/src/google/protobuf/stubs/substitute.cc \
    $$PROTO_SRC/src/google/protobuf/text_format.cc \
    $$PROTO_SRC/src/google/protobuf/timestamp.pb.cc \
    $$PROTO_SRC/src/google/protobuf/type.pb.cc \
    $$PROTO_SRC/src/google/protobuf/unknown_field_set.cc \
    $$PROTO_SRC/src/google/protobuf/util/delimited_message_util.cc \
    $$PROTO_SRC/src/google/protobuf/util/field_comparator.cc \
    $$PROTO_SRC/src/google/protobuf/util/field_mask_util.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/datapiece.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/default_value_objectwriter.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/error_listener.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/field_mask_utility.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/json_escaping.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/json_objectwriter.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/json_stream_parser.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/object_writer.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/proto_writer.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/protostream_objectsource.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/protostream_objectwriter.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/type_info.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/type_info_test_helper.cc \
    $$PROTO_SRC/src/google/protobuf/util/internal/utility.cc \
    $$PROTO_SRC/src/google/protobuf/util/json_util.cc \
    $$PROTO_SRC/src/google/protobuf/util/message_differencer.cc \
    $$PROTO_SRC/src/google/protobuf/util/time_util.cc \
    $$PROTO_SRC/src/google/protobuf/util/type_resolver_util.cc \
    $$PROTO_SRC/src/google/protobuf/wire_format.cc \
    $$PROTO_SRC/src/google/protobuf/wrappers.pb.cc
