# ============================================================================
# libprotoc.pro —— 源码编译 protoc 编译器（.proto -> *.pb.h / *.pb.cc / *.pb）
#
# 源文件清单来自官方 cmake/libprotoc.cmake + cmake/protoc.cmake（main.cc）。
# 包含全部语言生成器（cpp/java/csharp/js/objectivec/php/python/ruby），
# 与官方 protoc 行为一致；链接同目录构建的 libprotobuf。
# ============================================================================

QT =
TEMPLATE = app
CONFIG += console c++11
CONFIG -= qt

DEFINES += GOOGLE_PROTOBUF_CMAKE_BUILD
unix: DEFINES += HAVE_PTHREAD

QMAKE_CXXFLAGS += -w

# Linux（含银河麒麟 x86_64 / ARM64）：PIE 与原子操作
unix: QMAKE_CXXFLAGS += -fPIC

CONFIG(debug, debug|release): {
    DESTDIR = $$PWD/protobuf/debug/bin
    LIBS += -L$$PWD/protobuf/debug/lib
} else: {
    DESTDIR = $$PWD/protobuf/release/bin
    LIBS += -L$$PWD/protobuf/release/lib
}

# qmake 解析期创建产物目录（DESTDIR 不会自动创建）
mkpath($$PWD/protobuf/debug/bin)
mkpath($$PWD/protobuf/release/bin)
LIBS += -lprotobuf
win32: LIBS += -lws2_32
unix: LIBS += -lpthread -latomic

TARGET = protoc              # 产物：protoc(.exe)

PROTO_SRC = $$PWD/protobuf-src
INCLUDEPATH += $$PROTO_SRC/src

SOURCES += \
    $$PROTO_SRC/src/google/protobuf/compiler/main.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/code_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/command_line_interface.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_enum.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_enum_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_extension.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_file.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_helpers.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_map_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_message.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_message_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_padding_optimizer.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_primitive_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_service.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/cpp/cpp_string_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_doc_comment.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_enum.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_enum_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_field_base.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_helpers.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_map_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_message.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_message_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_primitive_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_reflection_class.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_repeated_enum_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_repeated_message_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_repeated_primitive_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_source_generator_base.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/csharp/csharp_wrapper_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_context.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_doc_comment.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_enum.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_enum_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_enum_field_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_enum_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_extension.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_extension_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_file.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_generator_factory.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_helpers.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_map_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_map_field_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_message.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_message_builder.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_message_builder_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_message_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_message_field_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_message_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_name_resolver.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_primitive_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_primitive_field_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_service.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_shared_code_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_string_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/java/java_string_field_lite.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/js/js_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/js/well_known_types_embed.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_enum.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_enum_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_extension.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_file.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_helpers.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_map_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_message.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_message_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_oneof.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/objectivec/objectivec_primitive_field.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/php/php_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/plugin.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/plugin.pb.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/python/python_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/ruby/ruby_generator.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/subprocess.cc \
    $$PROTO_SRC/src/google/protobuf/compiler/zip_writer.cc
