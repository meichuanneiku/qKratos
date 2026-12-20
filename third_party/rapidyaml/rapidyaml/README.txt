rapidYAML 放置说明
==================

本目录用于存放 rapidYAML(ryml) 的 single-header：

    rapidyaml.hpp

获取方式（任选其一）：
  1. 从 https://github.com/biojppm/rapidyaml 的 Releases 下载单头 rapidyaml.hpp
  2. 或将源码仓库中的 src_singleheader/ryml_all.hpp 复制并重命名为 rapidyaml.hpp

放入本目录后，重新执行：

    qmake -o Makefile.server server.pro -spec win32-g++ CONFIG+=release CONFIG-=debug_and_release
    mingw32-make -f Makefile.server -j4

internal/conf/conf.cpp 通过 __has_include(<rapidyaml.hpp>) 自动检测并启用 YAML 解析；
缺失该文件时项目仍可正常编译，读取 .yaml/.yml 配置会提示未启用。