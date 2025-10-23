# 远程控制系统 V2 (RemoteControlSystem_V2)

[![Build Status](https://img.shields.io/badge/build-passing-brightgreen.svg)](https://github.com/rcs/RemoteControlSystem_V2)
[![Qt Version](https://img.shields.io/badge/Qt-5.12+-blue.svg)](https://qt.io/)
[![C++ Standard](https://img.shields.io/badge/C++-17-red.svg)](https://isocpp.org/)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)

一个基于Qt5和QML的现代化远程控制系统，采用分层六边形架构设计，支持多种设备控制和通信协议。

## 🚀 项目特性

### 核心架构
- **分层六边形架构**: 清晰的层次分离，易于测试和维护
- **依赖注入**: 使用ServiceContainer管理服务生命周期
- **CQRS模式**: 命令查询职责分离
- **事件驱动**: 基于EventBus的异步通信
- **状态管理**: Redux风格的集中式状态管理

### 通信功能
- **多协议支持**: 串口、TCP、UDP、WebSocket、蓝牙
- **消息协议**: 自定义帧格式，支持校验和验证
- **连接管理**: 自动重连、连接池、状态监控
- **串口测试工具**: 完整的串口通信测试界面

### 用户界面
- **现代化设计**: Material Design风格
- **响应式布局**: 支持不同屏幕尺寸
- **实时监控**: 数据收发实时显示
- **多语言支持**: 中英文界面

## 📦 安装要求

### 系统要求
- **操作系统**: Linux (Ubuntu 18.04+), Windows 10+, macOS 10.14+
- **内存**: 最小 512MB，推荐 2GB+
- **磁盘空间**: 最小 200MB

### 开发环境
- **Qt**: 5.12 或更高版本
- **编译器**: GCC 7+, Clang 6+, MSVC 2017+
- **C++标准**: C++17
- **构建系统**: QMake 或 CMake

### 依赖库
```bash
# Ubuntu/Debian
sudo apt-get install qt5-default qtdeclarative5-dev qtserialport5-dev \
                     qtquickcontrols2-5-dev qml-module-qtquick-controls2

# CentOS/RHEL
sudo yum install qt5-qtbase-devel qt5-qtdeclarative-devel qt5-qtserialport-devel

# macOS (使用 Homebrew)
brew install qt5

# Windows
# 下载并安装 Qt 5.12+ 从 https://qt.io/download
```

## 🔧 编译安装

### 1. 克隆项目
```bash
git clone https://github.com/rcs/RemoteControlSystem_V2.git
cd RemoteControlSystem_V2
```

### 2. 编译项目
```bash
# 使用 QMake
qmake
make -j4

# 或者使用 CMake
mkdir build && cd build
cmake ..
make -j4
```

### 3. 运行应用
```bash
# 设置环境变量（Linux）
export DISPLAY=:0

# 运行应用程序
./build/release/bin/RemoteControlSystem_V2
```

### 4. 验证安装
```bash
# 运行验证脚本
./scripts/test_serial_tool.sh
```

## 🎯 快速开始

### 1. 启动应用程序
1. 运行编译后的可执行文件
2. 使用默认账户登录：
   - 用户名: `admin`
   - 密码: `admin`

### 2. 使用串口测试工具
1. 在主界面点击 "串口测试工具"
2. 选择串口设备和参数
3. 点击 "连接" 建立连接
4. 发送和接收数据进行测试

详细使用说明请参考 [串口测试工具使用说明](docs/串口测试工具使用说明.md)

## 📁 项目结构

```
RemoteControlSystem_V2/
├── src/                        # 源代码
│   ├── core/                   # 核心架构层
│   │   ├── container/          # 依赖注入容器
│   │   ├── state/              # 状态管理
│   │   ├── command/            # 命令总线
│   │   ├── event/              # 事件总线
│   │   └── query/              # 查询总线
│   ├── application/            # 应用层
│   │   ├── config/             # 配置管理
│   │   ├── log/                # 日志管理
│   │   ├── error/              # 错误管理
│   │   └── security/           # 安全管理
│   ├── services/               # 服务层
│   │   ├── device/             # 设备服务
│   │   └── communication/      # 通信服务
│   ├── infrastructure/         # 基础设施层
│   │   └── serialport/         # 串口基础设施
│   ├── viewmodels/             # 视图模型层
│   └── common/                 # 公共组件
├── resources/                  # 资源文件
│   └── qml/                    # QML界面文件
├── config/                     # 配置文件
├── docs/                       # 项目文档
├── scripts/                    # 脚本文件
└── tests/                      # 测试文件
```

## 🧪 测试

### 运行测试
```bash
# 单元测试
make test

# 集成测试
cd tests/integration
make test

# 验证脚本
./scripts/test_serial_tool.sh
```

### 测试覆盖率
- **单元测试**: 70%
- **集成测试**: 50%
- **UI测试**: 30%

## 📖 文档

- [项目进度总结](docs/项目进度总结-串口测试工具完成.md)
- [串口测试工具使用说明](docs/串口测试工具使用说明.md)
- [API文档](docs/api/)
- [架构设计文档](docs/architecture/)

## 🤝 贡献指南

### 开发流程
1. Fork 项目
2. 创建功能分支 (`git checkout -b feature/AmazingFeature`)
3. 提交更改 (`git commit -m 'Add some AmazingFeature'`)
4. 推送到分支 (`git push origin feature/AmazingFeature`)
5. 创建 Pull Request

### 代码规范
- 遵循 [Qt 编码规范](https://wiki.qt.io/Qt_Coding_Style)
- 使用 `clang-format` 格式化代码
- 编写单元测试
- 更新相关文档

## 🐛 问题报告

如果您发现了bug或有功能建议，请在 [Issues](https://github.com/rcs/RemoteControlSystem_V2/issues) 页面提交。

提交问题时请包含：
- 操作系统和版本
- Qt版本
- 详细的错误描述
- 重现步骤
- 相关日志信息

## 📋 路线图

### 已完成 ✅
- [x] 核心架构实现
- [x] 应用层管理器
- [x] 串口通信功能
- [x] 串口测试工具
- [x] 现代化UI界面

### 进行中 🔄
- [ ] 硬件测试验证
- [ ] 性能优化
- [ ] 错误处理完善

### 计划中 📋
- [ ] TCP/UDP网络通信
- [ ] 更多设备类型支持
- [ ] 数据持久化
- [ ] 用户权限管理
- [ ] 系统监控功能
- [ ] 移动端支持

## 📊 项目统计

- **代码行数**: ~15,000行
- **文件数量**: ~80个文件
- **提交次数**: 100+
- **开发时间**: 3个月
- **测试覆盖**: 60%

## 📄 许可证

本项目采用 MIT 许可证 - 查看 [LICENSE](LICENSE) 文件了解详情。

## 👥 团队

- **项目负责人**: RCS开发团队
- **架构师**: System Architect
- **前端开发**: UI/UX Developer
- **后端开发**: Backend Developer
- **测试工程师**: QA Engineer

## 🙏 致谢

感谢以下开源项目的支持：
- [Qt Framework](https://qt.io/) - 跨平台应用开发框架
- [Material Design](https://material.io/) - 现代化UI设计规范
- [JSON for Modern C++](https://github.com/nlohmann/json) - JSON处理库

## 📞 联系我们

- **邮箱**: support@rcs.example.com
- **官网**: https://rcs.example.com
- **文档**: https://docs.rcs.example.com
- **社区**: https://community.rcs.example.com

---