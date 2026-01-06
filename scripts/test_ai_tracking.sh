#!/bin/bash
# AI跟踪模块UDP通信测试脚本
# 日期: 2026年1月5日

AI_IP="192.168.144.60"
AI_PORT="37260"

echo "=========================================="
echo "AI跟踪模块UDP通信测试"
echo "目标: ${AI_IP}:${AI_PORT}"
echo "=========================================="
echo ""

# 颜色定义
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# 步骤1: 测试网络连接
echo -e "${YELLOW}[步骤1] 测试网络连接${NC}"
echo "执行: ping -c 3 ${AI_IP}"
if ping -c 3 ${AI_IP} > /dev/null 2>&1; then
    echo -e "${GREEN}✓ 网络连接正常${NC}"
else
    echo -e "${RED}✗ 网络连接失败，请检查AI模块IP配置${NC}"
    exit 1
fi
echo ""

# 步骤2: 测试UDP端口连接
echo -e "${YELLOW}[步骤2] 测试UDP端口连接${NC}"
echo "说明: 使用nc测试UDP连接（需要手动Ctrl+C退出）"
echo "命令: nc -u ${AI_IP} ${AI_PORT}"
echo ""
echo "⚠️  如需测试UDP端口是否开放，请在另一个终端运行："
echo "    nc -u ${AI_IP} ${AI_PORT}"
echo "    然后输入任意内容按回车，查看是否有响应"
echo ""

# 步骤3: 说明协议测试
echo -e "${YELLOW}[步骤3] 协议命令测试序列${NC}"
echo "需要按以下顺序测试命令："
echo ""
echo "3.1 查询AI模式状态 (0x03)"
echo "    发送: 55 66 01 00 00 00 00 03 [CRC16]"
echo "    期望: 收到ACK，DATA[0]=0x00(关闭)或0x01(开启)"
echo ""
echo "3.2 打开AI模式 (0x04)"
echo "    发送: 55 66 01 01 00 00 00 04 01 [CRC16]"
echo "    期望: 收到ACK，DATA[0]=0x01(已开启)"
echo ""
echo "3.3 启用坐标流 (0x09)"
echo "    发送: 55 66 01 01 00 00 00 09 01 [CRC16]"
echo "    期望: 收到ACK，DATA[0]=0x01(已启用)"
echo ""
echo "3.4 设置跟踪目标 (0x06)"
echo "    发送: 55 66 01 09 00 00 00 06 [center_x_L center_x_H center_y_L center_y_H width_L width_H height_L height_H enable] [CRC16]"
echo "    示例: 目标(640,360,100,80,enable=1)"
echo "    期望: 收到ACK，开始接收0x0A坐标流"
echo ""
echo "3.5 接收坐标流 (0x0A)"
echo "    自动接收，无需发送"
echo "    格式: 55 66 01 09 00 [SEQ] 0A [pos_x pos_y width height target_id track_status] [CRC16]"
echo "    期望: 持续收到目标坐标数据"
echo ""

# 步骤4: 使用C++测试程序的建议
echo -e "${YELLOW}[步骤4] 使用C++测试程序${NC}"
echo "建议编写简单的C++测试程序来验证协议："
echo ""
echo "1. 创建 tests/ai_tracking_protocol_test.cpp"
echo "2. 使用 AITrackingCodec 构建命令"
echo "3. 通过QUdpSocket发送到 ${AI_IP}:${AI_PORT}"
echo "4. 接收并解析响应"
echo ""

# 步骤5: 抓包验证
echo -e "${YELLOW}[步骤5] 抓包验证（可选）${NC}"
echo "使用tcpdump抓包验证协议帧格式："
echo "    sudo tcpdump -i any udp port ${AI_PORT} -XX -vv"
echo ""
echo "或使用Wireshark，过滤条件："
echo "    udp.port == ${AI_PORT}"
echo ""

# 步骤6: 检查防火墙
echo -e "${YELLOW}[步骤6] 检查防火墙设置${NC}"
echo "确保UDP端口${AI_PORT}未被防火墙阻止："
echo "    sudo ufw status"
echo "    sudo ufw allow ${AI_PORT}/udp  # 如果需要"
echo ""

echo "=========================================="
echo -e "${GREEN}测试准备完成${NC}"
echo "=========================================="
echo ""
echo "下一步建议："
echo "1. 先手动测试网络连接"
echo "2. 编写C++测试程序验证协议"
echo "3. 集成到RemoteControlSystem进行端到端测试"
echo ""
