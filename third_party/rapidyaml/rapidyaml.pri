# rapidYAML（ryml）渐进式集成
# 将官方 single-header 放入 third_party/rapidyaml/rapidyaml/rapidyaml.hpp 即自动启用 YAML 配置解析。
# 下载： https://github.com/biojppm/rapidyaml （releases 提供 rapidyaml.hpp 单头，或
#        源码 src_singleheader/ryml_all.hpp 重命名为 rapidyaml.hpp）
# 缺该文件时项目仍可正常编译，Config::load 读取 .yaml/.yml 会给出"未启用"提示并被禁用。

INCLUDEPATH += $$PWD/rapidyaml

# header-only 模式：实现由 internal/conf/conf.cpp 在定义 RYML_SINGLE_HDR_DEFINE_NOW 的
# 唯一编译单元内展开（无需额外 SOURCES）。若改用 split 版（.hpp + .cpp），再启用下一行：
# SOURCES += $$PWD/rapidyaml/rapidyaml.cpp