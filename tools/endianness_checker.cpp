/**
 * @file endianness_checker.cpp
 * @brief 字节序检查和转换工具
 * 
 * 功能：
 * 1. 检测当前系统的字节序
 * 2. 验证协议帧的字节序正确性
 * 3. 提供字节序转换和可视化
 */

#include <QCoreApplication>
#include <QDebug>
#include <QByteArray>
#include <QString>
#include "../src/infrastructure/serialport/MessageProtocol.h"

using namespace RCS;

class EndiannessChecker
{
public:
    // 检测系统字节序
    static void checkSystemEndianness()
    {
        qDebug() << "\n========== 系统字节序检测 ==========";
        
        union {
            uint32_t i;
            char c[4];
        } test = {0x01020304};
        
        if (test.c[0] == 0x01) {
            qDebug() << "系统字节序: 大端序 (Big Endian)";
            qDebug() << "  内存布局: [01 02 03 04]";
        } else if (test.c[0] == 0x04) {
            qDebug() << "系统字节序: 小端序 (Little Endian)";
            qDebug() << "  内存布局: [04 03 02 01]";
        } else {
            qDebug() << "系统字节序: 未知";
        }
        
        qDebug() << "\nQt字节序支持:";
        qDebug() << "  Q_BYTE_ORDER =" 
                 << (Q_BYTE_ORDER == Q_LITTLE_ENDIAN ? "Q_LITTLE_ENDIAN" : "Q_BIG_ENDIAN");
        qDebug() << "====================================\n";
    }
    
    // 验证帧的字节序
    static bool verifyFrameEndianness(const QByteArray& frame)
    {
        qDebug() << "\n========== 帧字节序验证 ==========";
        qDebug() << "帧数据:" << frame.toHex(' ').toUpper();
        
        if (frame.size() < 6) {
            qDebug() << "[错误] 帧太短，至少需要 6 字节";
            return false;
        }
        
        bool allPass = true;
        
        // 1. 检查帧头
        quint8 byte0 = static_cast<quint8>(frame[0]);
        quint8 byte1 = static_cast<quint8>(frame[1]);
        
        qDebug() << "\n1. 帧头检查:";
        qDebug() << "   字节 [0,1]:" << QString("%1 %2").arg(byte0, 2, 16, QChar('0'))
                                                          .arg(byte1, 2, 16, QChar('0')).toUpper();
        
        if (byte0 == 0x55 && byte1 == 0xAA) {
            qDebug() << "   ✓ 正确: V1 格式 (55 AA)";
        } else if (byte0 == 0xAA && byte1 == 0x55) {
            qDebug() << "   ✗ 错误: 字节序颠倒 (AA 55)，应该是 (55 AA)";
            allPass = false;
        } else {
            qDebug() << "   ✗ 错误: 未知帧头";
            allPass = false;
        }
        
        // 2. 检查长度字段（小端序）
        quint8 lenLow = static_cast<quint8>(frame[2]);
        quint8 lenHigh = static_cast<quint8>(frame[3]);
        quint16 lenLE = lenLow | (lenHigh << 8);  // 小端序
        quint16 lenBE = (lenLow << 8) | lenHigh;  // 大端序
        
        qDebug() << "\n2. 长度字段检查:";
        qDebug() << "   字节 [2,3]:" << QString("%1 %2").arg(lenLow, 2, 16, QChar('0'))
                                                          .arg(lenHigh, 2, 16, QChar('0')).toUpper();
        qDebug() << "   小端序解析:" << lenLE << "(0x" << QString::number(lenLE, 16).toUpper() << ")";
        qDebug() << "   大端序解析:" << lenBE << "(0x" << QString::number(lenBE, 16).toUpper() << ")";
        
        int expectedSize = 6 + lenLE;
        int expectedSizeBE = 6 + lenBE;
        
        qDebug() << "   小端序期望帧长:" << expectedSize << "字节";
        qDebug() << "   大端序期望帧长:" << expectedSizeBE << "字节";
        qDebug() << "   实际帧长:" << frame.size() << "字节";
        
        if (frame.size() == expectedSize) {
            qDebug() << "   ✓ 正确: 使用小端序 (Little Endian)";
        } else if (frame.size() == expectedSizeBE) {
            qDebug() << "   ✗ 错误: 使用了大端序，应该使用小端序";
            allPass = false;
        } else {
            qDebug() << "   ✗ 警告: 帧长度不匹配";
        }
        
        // 3. 检查CRC16字段（小端序）
        if (frame.size() >= 6 + lenLE) {
            int crcPos = 4 + lenLE;
            quint8 crcLow = static_cast<quint8>(frame[crcPos]);
            quint8 crcHigh = static_cast<quint8>(frame[crcPos + 1]);
            quint16 crcLE = crcLow | (crcHigh << 8);  // 小端序
            quint16 crcBE = (crcLow << 8) | crcHigh;  // 大端序
            
            qDebug() << "\n3. CRC16字段检查:";
            qDebug() << "   字节 [" << crcPos << "," << (crcPos+1) << "]:" 
                     << QString("%1 %2").arg(crcLow, 2, 16, QChar('0'))
                                         .arg(crcHigh, 2, 16, QChar('0')).toUpper();
            qDebug() << "   小端序解析: 0x" << QString::number(crcLE, 16).toUpper();
            qDebug() << "   大端序解析: 0x" << QString::number(crcBE, 16).toUpper();
            
            // 计算CRC16
            QByteArray crcData = frame.left(crcPos);
            quint16 crcCalc = MessageProtocol::calculateCrc16(crcData);
            qDebug() << "   计算值: 0x" << QString::number(crcCalc, 16).toUpper();
            
            if (crcLE == crcCalc) {
                qDebug() << "   ✓ 正确: CRC16 匹配 (小端序)";
            } else if (crcBE == crcCalc) {
                qDebug() << "   ✗ 错误: CRC16 使用了大端序，应该使用小端序";
                allPass = false;
            } else {
                qDebug() << "   ✗ 错误: CRC16 校验失败";
                allPass = false;
            }
        }
        
        qDebug() << "\n总结:" << (allPass ? "✓ 所有字段字节序正确" : "✗ 存在字节序错误");
        qDebug() << "================================\n";
        
        return allPass;
    }
    
    // 可视化字节序
    static void visualizeEndianness()
    {
        qDebug() << "\n========== 字节序可视化 ==========";
        
        quint16 value = 0x0103;  // 示例值：259
        
        qDebug() << "\n数值: 0x0103 (十进制: 259)";
        qDebug() << "\n小端序 (Little Endian) - V1 协议使用:";
        qDebug() << "  内存布局: [03] [01]";
        qDebug() << "           低位  高位";
        qDebug() << "  解析过程: 0x03 | (0x01 << 8) = 0x0103";
        
        QByteArray leBytes;
        leBytes.append(static_cast<char>(value & 0xFF));         // 低字节
        leBytes.append(static_cast<char>((value >> 8) & 0xFF));  // 高字节
        qDebug() << "  实际字节:" << leBytes.toHex(' ').toUpper();
        
        qDebug() << "\n大端序 (Big Endian) - 错误方式:";
        qDebug() << "  内存布局: [01] [03]";
        qDebug() << "           高位  低位";
        qDebug() << "  解析过程: (0x01 << 8) | 0x03 = 0x0103";
        
        QByteArray beBytes;
        beBytes.append(static_cast<char>((value >> 8) & 0xFF));  // 高字节
        beBytes.append(static_cast<char>(value & 0xFF));         // 低字节
        qDebug() << "  实际字节:" << beBytes.toHex(' ').toUpper();
        
        qDebug() << "\n完整帧示例 (载荷长度=3):";
        qDebug() << "  V1 正确格式: 55 AA 03 00 [载荷] [CRC_L] [CRC_H]";
        qDebug() << "              ^^^^^ ^^^^^ ^^^^^^^ ^^^^^^^^^^^^^^";
        qDebug() << "              帧头  长度  载荷    CRC16";
        qDebug() << "                    (LE)        (LE)";
        
        qDebug() << "\n  错误格式:    AA 55 00 03 [载荷] [CRC_H] [CRC_L]";
        qDebug() << "              ^^^^^ ^^^^^ ^^^^^^^ ^^^^^^^^^^^^^^";
        qDebug() << "              反了  反了  载荷    反了";
        qDebug() << "====================================\n";
    }
    
    // 转换工具
    static void convertEndianness(quint16 value)
    {
        qDebug() << "\n========== 字节序转换 ==========";
        qDebug() << "原始值: 0x" << QString::number(value, 16).toUpper()
                 << "(十进制:" << value << ")";
        
        // 小端序字节
        quint8 le_low = value & 0xFF;
        quint8 le_high = (value >> 8) & 0xFF;
        qDebug() << "\n小端序 (LE):";
        qDebug() << "  字节: [" << QString::number(le_low, 16).toUpper()
                 << "] [" << QString::number(le_high, 16).toUpper() << "]";
        qDebug() << "  完整:" << QString("%1 %2")
                                 .arg(le_low, 2, 16, QChar('0'))
                                 .arg(le_high, 2, 16, QChar('0')).toUpper();
        
        // 大端序字节
        quint8 be_high = (value >> 8) & 0xFF;
        quint8 be_low = value & 0xFF;
        qDebug() << "\n大端序 (BE):";
        qDebug() << "  字节: [" << QString::number(be_high, 16).toUpper()
                 << "] [" << QString::number(be_low, 16).toUpper() << "]";
        qDebug() << "  完整:" << QString("%1 %2")
                                 .arg(be_high, 2, 16, QChar('0'))
                                 .arg(be_low, 2, 16, QChar('0')).toUpper();
        
        // 交换
        quint16 swapped = ((value & 0xFF) << 8) | ((value >> 8) & 0xFF);
        qDebug() << "\n字节交换后: 0x" << QString::number(swapped, 16).toUpper()
                 << "(十进制:" << swapped << ")";
        
        qDebug() << "================================\n";
    }
};

void printUsage()
{
    qDebug() << "\n========== 使用说明 ==========";
    qDebug() << "检查系统:   endianness_checker system";
    qDebug() << "验证帧:     endianness_checker verify <HEX>";
    qDebug() << "可视化:     endianness_checker visualize";
    qDebug() << "转换:       endianness_checker convert <VALUE>";
    qDebug() << "\n示例:";
    qDebug() << "  endianness_checker verify 55AA030001020352AE";
    qDebug() << "  endianness_checker convert 259";
    qDebug() << "  endianness_checker convert 0x0103";
    qDebug() << "==============================\n";
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    
    qDebug() << "\n╔════════════════════════════════════════╗";
    qDebug() << "║  字节序检查工具                        ║";
    qDebug() << "║  Endianness Checker Tool               ║";
    qDebug() << "╚════════════════════════════════════════╝";
    
    if (argc < 2) {
        printUsage();
        return 0;
    }
    
    QString command = QString(argv[1]).toLower();
    
    if (command == "system") {
        EndiannessChecker::checkSystemEndianness();
    }
    else if (command == "visualize") {
        EndiannessChecker::visualizeEndianness();
    }
    else if (command == "verify" && argc >= 3) {
        QByteArray hexString = QString(argv[2]).toLatin1();
        QByteArray frame = QByteArray::fromHex(hexString);
        
        if (frame.isEmpty()) {
            qDebug() << "[错误] 无效的十六进制字符串";
            return 1;
        }
        
        bool result = EndiannessChecker::verifyFrameEndianness(frame);
        return result ? 0 : 1;
    }
    else if (command == "convert" && argc >= 3) {
        QString valueStr = argv[2];
        bool ok;
        quint16 value;
        
        if (valueStr.startsWith("0x", Qt::CaseInsensitive)) {
            value = valueStr.mid(2).toUShort(&ok, 16);
        } else {
            value = valueStr.toUShort(&ok, 10);
        }
        
        if (!ok) {
            qDebug() << "[错误] 无效的数值:" << valueStr;
            return 1;
        }
        
        EndiannessChecker::convertEndianness(value);
    }
    else {
        qDebug() << "[错误] 未知命令:" << command;
        printUsage();
        return 1;
    }
    
    return 0;
}

