#!/bin/bash
# 编译 qprotobuf 依赖库（release-only）：libprotobuf -> libprotoc
# 前置：PATH 中已包含 Qt 的 qmake 与 mingw32-make（Tools/mingw730_64/bin、
#       Qt 的 bin 目录需在 PATH 最前，避免混入 Strawberry/MSYS2 工具链）。
set -e
cd "$(dirname "$0")"
qmake libprotobuf.pro -spec win32-g++ "CONFIG+=release" "CONFIG-=debug_and_release" -o Makefile.libprotobuf
mingw32-make -f Makefile.libprotobuf -j4
qmake libprotoc.pro -spec win32-g++ "CONFIG+=release" "CONFIG-=debug_and_release" -o Makefile.libprotoc
mingw32-make -f Makefile.libprotoc -j4
echo "done: protobuf/release/lib/libprotobuf.a  protobuf/release/bin/protoc(.exe)"