# 协议测试工具快速入门

## 🚀 快速开始（5分钟）

### 步骤1: 编译工具（2分钟）

```bash
cd /home/vip/Qt_project/RemoteControlSystem_V2/tools

# 编译字节序检查工具
qmake endianness_checker.pro && make

# 编译回归测试套件
qmake protocol_regression_test.pro && make

# 编译联调工具（可选，需要串口设备）
qmake protocol_debug_tool.pro && make
```

### 步骤2: 运行回归测试（1分钟）

```bash
./protocol_regression_test
```

**期望输出**:
```
Totals: 15 passed, 0 failed
```

### 步骤3: 验证字节序（1分钟）

```bash
# 验证标准测试帧
./endianness_checker verify 55AA030001020352AE

# 验证系统字节序
./endianness_checker system
```

**期望输出**:
```
总结: ✓ 所有字段字节序正确
```

### 步骤4: 联调测试（可选，需要设备）

```bash
./protocol_debug_tool

# 在工具中执行:
list          # 列出串口
open ttyUSB0  # 打开串口
send          # 发送测试帧
quit          # 退出
```

---

## 📊 测试场景速查表

| 场景 | 命令 | 预期结果 |
|------|------|---------|
| **验证协议正确性** | `./protocol_regression_test` | 15 passed, 0 failed |
| **检查帧格式** | `./endianness_checker verify <HEX>` | ✓ 所有字段字节序正确 |
| **与V1设备联调** | `./protocol_debug_tool` → `open ttyUSB0` → `send` | 收到设备响应 |
| **分析未知帧** | `./protocol_debug_tool` → `analyze <HEX>` | 显示帧结构 |
| **转换字节序** | `./endianness_checker convert 259` | 显示LE/BE表示 |

---

## 🔧 常用命令速查

### endianness_checker

```bash
# 基础命令
./endianness_checker system                    # 检查系统字节序
./endianness_checker visualize                 # 可视化字节序
./endianness_checker verify 55AA030001020352AE  # 验证帧
./endianness_checker convert 259               # 转换数值

# 实用示例
./endianness_checker verify $(cat frame.hex)  # 验证文件中的帧
```

### protocol_debug_tool

```bash
# 启动命令
./protocol_debug_tool                    # 交互模式
./protocol_debug_tool ttyUSB0 115200     # 直接打开串口

# 交互命令
list                     # 列出串口
open ttyUSB0            # 打开串口
send                    # 发送测试帧
raw 55AA030001020352AE  # 发送原始帧
analyze 55AA...         # 分析帧
quit                    # 退出
```

### protocol_regression_test

```bash
# 基础测试
./protocol_regression_test              # 运行所有测试

# 高级选项（Qt Test框架）
./protocol_regression_test -v2          # 详细输出
./protocol_regression_test -functions   # 列出所有测试
./protocol_regression_test test_V1...   # 运行特定测试
```

---

## 📝 测试检查清单

### ✅ 协议修改后必做检查

- [ ] 运行回归测试：`./protocol_regression_test`
- [ ] 验证标准帧：`./endianness_checker verify 55AA030001020352AE`
- [ ] 检查字节序：`./endianness_checker system`
- [ ] 与V1设备联调（如果有设备）

### ✅ 发布前检查

- [ ] 所有回归测试通过
- [ ] 字节序验证通过
- [ ] 实际设备通信正常
- [ ] 更新 `protocol_test_cases.json`
- [ ] 记录新的测试用例

---

## 🐛 故障排查

### 问题1: 编译失败

**症状**: `undefined reference to vtable`

**解决**:
```bash
make clean
rm -f Makefile .qmake.stash moc_*.cpp
qmake <tool>.pro
make
```

### 问题2: 串口打开失败

**症状**: `Cannot open port`

**解决**:
```bash
# 添加用户到 dialout 组
sudo usermod -a -G dialout $USER

# 重新登录
# 或临时使用 sudo
sudo ./protocol_debug_tool
```

### 问题3: 测试失败

**症状**: `FAIL: test_xxx`

**步骤**:
1. 运行 `./protocol_regression_test -v2` 查看详细输出
2. 检查是否修改了协议代码
3. 使用 `endianness_checker` 验证帧格式
4. 查看 `docs/user/Phase4-架构重构-15-V1协议字节序修复说明.md`

### 问题4: 设备无响应

**步骤**:
1. 检查串口连接：`ls -l /dev/ttyUSB*`
2. 检查波特率是否正确（默认115200）
3. 使用 `analyze` 命令检查发送的帧格式
4. 查看日志文件 `protocol_log_*.txt`

---

## 📚 进阶使用

### 场景：调试新设备命令

```bash
# 1. 启动工具
./protocol_debug_tool

# 2. 打开串口
open ttyUSB0

# 3. 分析V1发送的命令格式
analyze 55AA0500010501644C35

# 4. 修改并发送自定义命令
raw 55AA0500010501FF1234

# 5. 观察设备响应（自动解析）

# 6. 记录到测试用例文件
# 编辑 protocol_test_cases.json
```

### 场景：批量验证测试用例

```bash
# 创建测试脚本 verify_all.sh
#!/bin/bash
for case in $(jq -r '.test_cases[].frame_hex' protocol_test_cases.json); do
    echo "验证: $case"
    ./endianness_checker verify "$case"
done
```

### 场景：持续监听并记录

```bash
# protocol_debug_tool 会自动记录到日志文件
./protocol_debug_tool ttyUSB0

# 让它运行一段时间
# 所有通信数据会记录到 protocol_log_YYYYMMDD_HHMMSS.txt

# 事后分析日志
grep "RX:" protocol_log_*.txt | cut -d: -f3 > received_frames.txt
```

---

## 🎯 成功标准

### ✅ 工具正常工作的标志

1. **回归测试**: 15/15 通过
2. **字节序检查**: 所有字段字节序正确
3. **V1兼容性**: 能解码 V1 标准帧
4. **设备联调**: 能与实际设备通信

### ✅ 协议实现正确的标志

1. **帧头**: `55 AA`（不是 `AA 55`）
2. **长度**: 小端序（例如：`03 00` 表示 3）
3. **CRC16**: 小端序（例如：`52 AE` 表示 0xAE52）
4. **解码成功**: 能正确解析 V1 设备发送的数据

---

## 📖 相关文档

- **详细文档**: `README.md`
- **协议修复说明**: `../docs/user/Phase4-架构重构-15-V1协议字节序修复说明.md`
- **测试用例**: `protocol_test_cases.json`

---

**最后更新**: 2025-10-22  
**版本**: 1.0

