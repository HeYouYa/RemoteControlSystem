#!/bin/bash

# 颜色定义
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# 打印带颜色的消息
print_info() {
    echo -e "${GREEN}[INFO]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

# 检查构建类型参数
BUILD_TYPE="release"
if [ "$1" == "debug" ]; then
    BUILD_TYPE="debug"
    print_info "构建类型: Debug"
else
    print_info "构建类型: Release"
fi

# 项目根目录
PROJECT_ROOT=$(pwd)
print_info "项目目录: $PROJECT_ROOT"

# 构建目录
BUILD_DIR="$PROJECT_ROOT/build/$BUILD_TYPE"
print_info "构建目录: $BUILD_DIR"

# 创建构建目录
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR" || exit 1

# 运行qmake
print_info "运行qmake..."
qmake "$PROJECT_ROOT/RemoteControlSystem_V2.pro" -spec linux-g++ CONFIG+=$BUILD_TYPE

if [ $? -ne 0 ]; then
    print_error "qmake失败"
    exit 1
fi

# 编译
print_info "开始编译..."
make -j$(nproc)

if [ $? -ne 0 ]; then
    print_error "编译失败"
    exit 1
fi

print_info "编译成功！"

# 显示可执行文件信息
if [ -f "bin/RemoteControlSystem_V2" ]; then
    print_info "可执行文件位置: $BUILD_DIR/bin/RemoteControlSystem_V2"
    ls -lh bin/RemoteControlSystem_V2
else
    print_warning "未找到可执行文件"
fi

