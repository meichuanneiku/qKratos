# ============================================================================
# qKratos 顶层工程（TEMPLATE=subdirs）
#
# 构建顺序（CONFIG += ordered）：
#   1. qprotobuf —— 源码编译 protobuf 3.11.4（libprotobuf 静态库 + protoc）
#   2. qkratos   —— HTTP 服务应用（server.pro），使用 qprotobuf 产物与代码生成
#
# 打开工程请用本文件；单独构建应用可进 server.pro。
# 首次构建约 5~15 分钟（protobuf 源码 160+ 文件），之后为增量构建。
# ============================================================================

TEMPLATE = subdirs
CONFIG += ordered

SUBDIRS += qprotobuf qkratos

qprotobuf.file  = $$PWD/third_party/qprotobuf/third_party.pro
qkratos.file    = $$PWD/server.pro
qkratos.depends = qprotobuf
