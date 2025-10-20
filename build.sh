#!/bin/bash

# 四分裂间隔棒安装机器人远程遥控系统 V2 构建脚本

set -e  # 遇到错误时退出

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# 打印带颜色的消息
print_info() {
    echo -e "${BLUE}[INFO]${NC} $1"
}

print_success() {
    echo -e "${GREEN}[SUCCESS]${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# 检查依赖
check_dependencies() {
    print_info "检查构建依赖..."
    
    # 检查CMake
    if ! command -v cmake &> /dev/null; then
        print_error "CMake 未安装，请先安装 CMake 3.16 或更高版本"
        exit 1
    fi
    
    CMAKE_VERSION=$(cmake --version | head -n1 | cut -d' ' -f3)
    print_info "CMake 版本: $CMAKE_VERSION"
    
    # 检查Qt5
    if ! command -v qmake &> /dev/null; then
        print_error "Qt5 未安装或未在PATH中，请确保Qt 5.12.12已正确安装"
        exit 1
    fi
    
    QT_VERSION=$(qmake -version | grep "Qt version" | cut -d' ' -f4)
    print_info "Qt 版本: $QT_VERSION"
    
    # 检查编译器
    if ! command -v g++ &> /dev/null; then
        print_error "g++ 编译器未安装"
        exit 1
    fi
    
    GCC_VERSION=$(g++ --version | head -n1)
    print_info "编译器: $GCC_VERSION"
    
    print_success "依赖检查完成"
}

# 清理构建目录
clean_build() {
    print_info "清理构建目录..."
    if [ -d "build" ]; then
        rm -rf build
        print_info "已删除旧的构建目录"
    fi
}

# 创建构建目录
create_build_dir() {
    print_info "创建构建目录..."
    mkdir -p build
    cd build
}

# 配置项目
configure_project() {
    print_info "配置项目..."
    
    # 设置构建类型
    BUILD_TYPE=${1:-Release}
    print_info "构建类型: $BUILD_TYPE"
    
    # 运行CMake配置
    cmake .. \
        -DCMAKE_BUILD_TYPE=$BUILD_TYPE \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    
    if [ $? -eq 0 ]; then
        print_success "项目配置完成"
    else
        print_error "项目配置失败"
        exit 1
    fi
}

# 编译项目
build_project() {
    print_info "开始编译项目..."
    
    # 获取CPU核心数用于并行编译
    CORES=$(nproc)
    print_info "使用 $CORES 个核心进行并行编译"
    
    # 编译
    cmake --build . --parallel $CORES
    
    if [ $? -eq 0 ]; then
        print_success "项目编译完成"
    else
        print_error "项目编译失败"
        exit 1
    fi
}

# 运行测试
run_tests() {
    if [ "$1" = "--with-tests" ]; then
        print_info "运行测试..."
        ctest --output-on-failure
        
        if [ $? -eq 0 ]; then
            print_success "所有测试通过"
        else
            print_warning "部分测试失败"
        fi
    fi
}

# 显示构建信息
show_build_info() {
    print_info "构建信息:"
    echo "  项目名称: RemoteControlSystem_V2"
    echo "  版本: 2.0.0"
    echo "  构建目录: $(pwd)"
    echo "  可执行文件: bin/RemoteControlSystem_V2"
    echo ""
    print_info "运行程序:"
    echo "  ./bin/RemoteControlSystem_V2"
}

# 主函数
main() {
    print_info "开始构建 RemoteControlSystem_V2..."
    echo "========================================"
    
    # 检查是否在项目根目录
    if [ ! -f "CMakeLists.txt" ]; then
        print_error "请在项目根目录运行此脚本"
        exit 1
    fi
    
    # 解析命令行参数
    BUILD_TYPE="Release"
    RUN_TESTS=false
    
    while [[ $# -gt 0 ]]; do
        case $1 in
            --debug)
                BUILD_TYPE="Debug"
                shift
                ;;
            --release)
                BUILD_TYPE="Release"
                shift
                ;;
            --with-tests)
                RUN_TESTS=true
                shift
                ;;
            --clean)
                clean_build
                exit 0
                ;;
            --help|-h)
                echo "用法: $0 [选项]"
                echo "选项:"
                echo "  --debug       Debug构建"
                echo "  --release     Release构建 (默认)"
                echo "  --with-tests  运行测试"
                echo "  --clean       清理构建目录"
                echo "  --help, -h    显示帮助信息"
                exit 0
                ;;
            *)
                print_error "未知选项: $1"
                echo "使用 --help 查看可用选项"
                exit 1
                ;;
        esac
    done
    
    # 执行构建步骤
    check_dependencies
    clean_build
    create_build_dir
    configure_project $BUILD_TYPE
    build_project
    
    if [ "$RUN_TESTS" = true ]; then
        run_tests --with-tests
    fi
    
    show_build_info
    
    print_success "构建完成！"
}

# 运行主函数
main "$@"
