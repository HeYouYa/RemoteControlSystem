# 四分裂间隔棒安装机器人远程遥控系统 V2

## 项目概述

这是四分裂间隔棒安装机器人远程遥控系统的第二版本，采用全新的软件架构设计，基于分层六边形架构模式，提供更好的可维护性、可扩展性和性能。

## 技术栈

- **Qt版本**: 5.12.12
- **C++标准**: C++17
- **构建系统**: CMake 3.16+
- **架构模式**: 分层六边形架构 + MVVM

## 核心特性

- 🎯 **统一状态管理**: Redux-like状态管理系统
- 🚀 **命令查询分离**: CQRS架构模式
- 🔄 **事件驱动**: 异步事件处理机制
- 💉 **依赖注入**: 轻量级DI容器
- 🎮 **多输入支持**: 手柄、触控
- 📹 **实时视频**: 相机视频流处理
- 🤖 **设备控制**: 电机、油缸统一控制
- 🎨 **3D可视化**: 实时3D状态显示

## 项目结构

```
RemoteControlSystem_V2/
├── src/                    # 源代码
│   ├── core/              # 核心架构组件
│   ├── services/          # 领域服务层
│   ├── application/       # 应用层
│   ├── viewmodels/        # 视图模型层
│   ├── infrastructure/    # 基础设施层
│   └── common/            # 公共组件
├── resources/             # 资源文件
├── tests/                 # 测试代码
├── docs/                  # 项目文档
└── tools/                 # 工具脚本
```

## 快速开始

### 环境要求

- Qt 5.12.12 或更高版本
- CMake 3.16 或更高版本
- C++17 兼容的编译器
- Git

### 构建步骤

```bash
# 克隆项目
git clone <repository-url>
cd RemoteControlSystem_V2

# 创建构建目录
mkdir build && cd build

# 配置项目
cmake ..

# 编译项目
cmake --build .

# 运行程序
./bin/RemoteControlSystem_V2
```

### 开发环境

推荐使用以下IDE之一：
- Qt Creator
- Visual Studio Code (with CMake Tools)
- CLion

## 架构设计

本项目采用分层六边形架构，包含以下层次：

1. **表现层**: QML用户界面
2. **视图模型层**: UI逻辑和数据绑定
3. **应用层**: 业务流程协调
4. **领域层**: 业务逻辑实现
5. **基础设施层**: 技术实现

详细架构设计请参考 [架构文档](docs/architecture/)

## 开发规范

- 代码风格遵循 [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html)
- 提交信息遵循 [Conventional Commits](https://www.conventionalcommits.org/)
- 所有功能必须有对应的单元测试
- API变更需要更新对应文档

## 测试

```bash
# 运行所有测试
cd build
ctest

# 运行特定测试
ctest -R "StateStore"
```

## 贡献指南

1. Fork 项目
2. 创建功能分支 (`git checkout -b feature/amazing-feature`)
3. 提交更改 (`git commit -m 'Add some amazing feature'`)
4. 推送到分支 (`git push origin feature/amazing-feature`)
5. 创建 Pull Request

## 许可证

本项目采用 MIT 许可证 - 详见 [LICENSE](LICENSE) 文件

## 联系方式

- 项目维护者: 开发团队
- 邮箱: dev-team@example.com
- 项目主页: [GitHub Repository](https://github.com/example/RemoteControlSystem_V2)

## 更新日志

详见 [CHANGELOG.md](CHANGELOG.md)
