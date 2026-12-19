# ============================================================================
# 依赖子工程：源码编译 protobuf 3.11.4（libprotobuf 静态库 + protoc 编译器）
#
# 顺序：先编 libprotobuf，再编 protoc（protoc 链接 libprotobuf）。
# 产物输出到源码树固定位置：
#   protobuf/<debug|release>/lib/libprotobuf.a
#   protobuf/<debug|release>/bin/protoc(.exe)
# 由 qprotobuf.pri 自动按构建类型引用，无需手工干预。
# ============================================================================
TEMPLATE = subdirs
CONFIG += ordered

SUBDIRS += libprotobuf libprotoc
# .pro 与本文件同在 third_party/ 根下，需显式指定路径
libprotobuf.file = $$PWD/libprotobuf.pro
libprotoc.file   = $$PWD/libprotoc.pro