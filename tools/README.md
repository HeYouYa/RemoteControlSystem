# 协议测试工具集

本目录包含用于 V1/V2 协议测试、调试和验证的工具集。

---

## 🛠️ 工具列表

### 1. protocol_debug_tool - 协议联调测试工具

**功能**:
- 实时监听串口数据
- 解析和显示协议帧
- 发送测试帧到设备
- 记录通信日志

**编译**:
```bash
cd tools
qmake protocol_debug_tool.pro
make
```

**使用示例**:
```bash
# 列出可用串口
./protocol_debug_tool
list

# 打开串口
open ttyUSB0

# 发送测试帧
send

# 发送原始帧（十六进制，无空格）
raw 55AA030001020352AE

# 分析帧数据
analyze 55AA030001020352AE

# 退出
quit
```

**命令行模式**:
```bash
# 直接打开串口
./protocol_debug_tool ttyUSB0 115200
```

**日志文件**:
工具会自动创建日志文件 `protocol_log_YYYYMMDD_HHMMSS.txt`，记录所有通信数据。

---

### 2. endianness_checker - 字节序检查工具

**功能**:
- 检测系统字节序
- 验证协议帧的字节序正确性
- 字节序转换和可视化

**编译**:
```bash
cd tools
qmake endianness_checker.pro
make
```

**使用示例**:
```bash
# 检查系统字节序
./endianness_checker system

# 验证帧的字节序
./endianness_checker verify 55AA030001020352AE

# 可视化字节序
./endianness_checker visualize

# 转换数值的字节序表示
./endianness_checker convert 259
./endianness_checker convert 0x0103
```

**输出示例**:
```
========== 帧字节序验证 ==========
帧数据: 55 AA 03 00 01 02 03 52 AE

1. 帧头检查:
   字节 [0,1]: 55 AA
   ✓ 正确: V1 格式 (55 AA)

2. 长度字段检查:
   字节 [2,3]: 03 00
   小端序解析: 3
   ✓ 正确: 使用小端序 (Little Endian)

3. CRC16字段检查:
   字节 [7,8]: 52 AE
   小端序解析: 0xAE52
   计算值: 0xAE52
   ✓ 正确: CRC16 匹配 (小端序)

总结: ✓ 所有字段字节序正确
```

---

### 3. protocol_regression_test - 协议回归测试套件

**功能**:
- 自动化协议编解码测试
- V1兼容性测试
- 字节序验证
- 边界条件测试
- 错误处理测试

**编译**:
```bash
cd tools
qmake protocol_regression_test.pro
make
```

**运行测试**:
```bash
./protocol_regression_test
```

**输出示例**:
```
********* Start testing of ProtocolRegressionTest *********
PASS   : test_EmptyFrame()
PASS   : test_ThreeByteFrame()
PASS   : test_LittleEndianLength()
PASS   : test_LittleEndianCRC()
PASS   : test_V1CompatibilityBasic()
PASS   : test_V1CompatibilityMotorCommand()
PASS   : test_DataUnitPackParse()
PASS   : test_InvalidFrameHeader()
PASS   : test_InvalidCRC()
PASS   : test_IncompletFrame()
PASS   : test_CRC16Algorithm()
PASS   : test_MaxPayloadSize()
Totals: 12 passed, 0 failed
********* Finished testing *********
```

---

## 📝 测试用例文件

### protocol_test_cases.json

包含标准测试用例和实际通信数据记录模板。

**结构**:
```json
{
  "test_cases": [
    {
      "id": "basic_001",
      "name": "基础帧 - 空载荷",
      "frame_hex": "55AA00007BCF",
      "expected": {
        "header": "55AA",
        "length": 0,
        "valid": true
      }
    }
  ],
  "device_feedback_cases": [...],
  "test_procedures": [...]
}
```

**使用方法**:
1. 使用 `protocol_debug_tool` 与实际设备联调
2. 记录实际通信的帧数据
3. 更新 `protocol_test_cases.json`
4. 补充"待记录"的测试用例

---

## 🔧 一键编译所有工具

创建一个编译脚本 `build_all.sh`:

```bash
#!/bin/bash
# 编译所有协议测试工具

echo "========== 编译协议测试工具 =========="

# 编译 protocol_debug_tool
echo "\n1. 编译 protocol_debug_tool..."
cd tools
qmake protocol_debug_tool.pro && make
if [ $? -eq 0 ]; then
    echo "✓ protocol_debug_tool 编译成功"
else
    echo "✗ protocol_debug_tool 编译失败"
    exit 1
fi
make clean
rm -f Makefile .qmake.stash moc_predefs.h *.o moc_*.cpp

# 编译 endianness_checker
echo "\n2. 编译 endianness_checker..."
qmake endianness_checker.pro && make
if [ $? -eq 0 ]; then
    echo "✓ endianness_checker 编译成功"
else
    echo "✗ endianness_checker 编译失败"
    exit 1
fi
make clean
rm -f Makefile .qmake.stash moc_predefs.h *.o moc_*.cpp

# 编译 protocol_regression_test
echo "\n3. 编译 protocol_regression_test..."
qmake protocol_regression_test.pro && make
if [ $? -eq 0 ]; then
    echo "✓ protocol_regression_test 编译成功"
else
    echo "✗ protocol_regression_test 编译失败"
    exit 1
fi
make clean
rm -f Makefile .qmake.stash moc_predefs.h *.o moc_*.cpp

echo "\n========================================"
echo "✓ 所有工具编译完成！"
echo "========================================\n"

# 显示可执行文件
ls -lh protocol_debug_tool endianness_checker protocol_regression_test
```

运行：
```bash
chmod +x build_all.sh
./build_all.sh
```

---

## 📖 使用场景

### 场景1: 与 V1 设备首次联调

```bash
# 1. 列出可用串口
./protocol_debug_tool
list

# 2. 打开串口
open ttyUSB0

# 3. 发送测试帧
send

# 4. 观察设备响应，记录返回的帧
# （工具会自动解析并记录到日志文件）

# 5. 分析接收到的帧
analyze <收到的帧的十六进制>

# 6. 将记录的帧添加到 protocol_test_cases.json
```

### 场景2: 验证字节序问题

```bash
# 1. 检查系统字节序
./endianness_checker system

# 2. 验证V1实际发送的帧
./endianness_checker verify 55AA030001020352AE

# 3. 如果怀疑有问题，可视化查看
./endianness_checker visualize
```

### 场景3: 回归测试

```bash
# 每次修改协议代码后运行
./protocol_regression_test

# 确保所有测试通过
```

### 场景4: 调试新设备命令

```bash
# 1. 先用 analyze 命令理解帧格式
./protocol_debug_tool
analyze 55AA0500010501644C35

# 2. 修改并发送自定义帧
raw 55AA0500010501324567

# 3. 观察设备响应
# 4. 记录到 protocol_test_cases.json
```

---

## 🐛 常见问题

### Q1: 串口打开失败
**A**: 
- 检查串口名称是否正确
- 检查串口权限：`sudo usermod -a -G dialout $USER`
- 重新登录生效

### Q2: 解码失败
**A**:
- 使用 `endianness_checker verify` 检查帧格式
- 确认字节序是否正确（应该是小端序）
- 检查帧头是否为 `55 AA`

### Q3: CRC 校验失败
**A**:
- 确认使用的是 Modbus CRC16 (多项式 0xA001)
- 确认 CRC 计算范围：帧头 + 长度 + 载荷
- 确认 CRC 字段使用小端序

---

## 📚 参考资料

- V1 协议文档: `../docs/user/Phase4-架构重构-14-V1协议层移植文档.md`
- 字节序修复说明: `../docs/user/Phase4-架构重构-15-V1协议字节序修复说明.md`
- V1/V2 代码对比: `../docs/user/Phase4-架构重构-13-V1与V2代码深度对比评估-更新版.md`

---

## 🔄 更新日志

### 2025-10-22
- 创建协议测试工具集
- 实现联调测试工具
- 实现字节序检查工具
- 实现回归测试套件
- 创建测试用例模板

---

**维护者**: Architecture Team  
**版本**: 1.0

