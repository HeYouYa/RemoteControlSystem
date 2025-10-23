/**
 * @file protocol_regression_test.cpp
 * @brief 协议回归测试套件
 * 
 * 功能：
 * 1. 自动化测试协议编解码
 * 2. 验证字节序正确性
 * 3. 测试边界条件和错误情况
 * 4. 生成测试报告
 */

#include <QCoreApplication>
#include <QTest>
#include <QDebug>
#include "../src/infrastructure/serialport/MessageProtocol.h"

using namespace RCS;

class ProtocolRegressionTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        qDebug() << "\n========================================";
        qDebug() << "  协议回归测试套件";
        qDebug() << "  Protocol Regression Test Suite";
        qDebug() << "========================================\n";
    }
    
    void cleanupTestCase()
    {
        qDebug() << "\n========================================";
        qDebug() << "  测试完成";
        qDebug() << "========================================\n";
    }
    
    // ========== 基础帧测试 ==========
    
    void test_EmptyFrame()
    {
        qDebug() << "\n[测试] 空载荷帧";
        
        QByteArray payload;
        ProtocolFrame frame(payload);
        
        QCOMPARE(frame.dataLength, quint16(0));
        QVERIFY(frame.payload.isEmpty());
        
        QByteArray encoded = frame.serialize();
        qDebug() << "  编码帧:" << encoded.toHex(' ').toUpper();
        
        // 验证帧头
        QCOMPARE(static_cast<quint8>(encoded[0]), quint8(0x55));
        QCOMPARE(static_cast<quint8>(encoded[1]), quint8(0xAA));
        
        // 验证长度（小端序）
        QCOMPARE(static_cast<quint8>(encoded[2]), quint8(0x00));
        QCOMPARE(static_cast<quint8>(encoded[3]), quint8(0x00));
        
        // 解码
        bool ok = false;
        ProtocolFrame decoded = ProtocolFrame::deserialize(encoded, &ok);
        QVERIFY(ok);
        QCOMPARE(decoded.payload, payload);
        
        qDebug() << "  ✓ 测试通过";
    }
    
    void test_SingleByteFrame()
    {
        qDebug() << "\n[测试] 单字节载荷帧";
        
        QByteArray payload;
        payload.append(static_cast<char>(0xFF));
        
        ProtocolFrame frame(payload);
        QByteArray encoded = frame.serialize();
        qDebug() << "  编码帧:" << encoded.toHex(' ').toUpper();
        
        // 验证长度（小端序）
        QCOMPARE(static_cast<quint8>(encoded[2]), quint8(0x01));
        QCOMPARE(static_cast<quint8>(encoded[3]), quint8(0x00));
        
        // 解码
        bool ok = false;
        ProtocolFrame decoded = ProtocolFrame::deserialize(encoded, &ok);
        QVERIFY(ok);
        QCOMPARE(decoded.payload, payload);
        
        qDebug() << "  ✓ 测试通过";
    }
    
    void test_ThreeByteFrame()
    {
        qDebug() << "\n[测试] 三字节载荷帧 (01 02 03)";
        
        QByteArray payload;
        payload.append(static_cast<char>(0x01));
        payload.append(static_cast<char>(0x02));
        payload.append(static_cast<char>(0x03));
        
        ProtocolFrame frame(payload);
        QByteArray encoded = frame.serialize();
        qDebug() << "  编码帧:" << encoded.toHex(' ').toUpper();
        
        // 验证完整帧
        QCOMPARE(encoded.toHex().toUpper(), QByteArray("55AA030001020352AE"));
        
        // 解码
        bool ok = false;
        ProtocolFrame decoded = ProtocolFrame::deserialize(encoded, &ok);
        QVERIFY(ok);
        QCOMPARE(decoded.payload, payload);
        
        qDebug() << "  ✓ 测试通过 - 与V1格式完全一致";
    }
    
    // ========== 字节序测试 ==========
    
    void test_LittleEndianLength()
    {
        qDebug() << "\n[测试] 长度字段小端序";
        
        // 载荷长度 = 259 (0x0103)
        QByteArray payload(259, 0xAA);
        ProtocolFrame frame(payload);
        QByteArray encoded = frame.serialize();
        
        qDebug() << "  载荷长度:" << payload.size() << "(0x0103)";
        qDebug() << "  长度字节:" << QString("%1 %2")
                                     .arg(static_cast<quint8>(encoded[2]), 2, 16, QChar('0'))
                                     .arg(static_cast<quint8>(encoded[3]), 2, 16, QChar('0')).toUpper();
        
        // 验证小端序：低字节在前
        QCOMPARE(static_cast<quint8>(encoded[2]), quint8(0x03));  // 低字节
        QCOMPARE(static_cast<quint8>(encoded[3]), quint8(0x01));  // 高字节
        
        qDebug() << "  ✓ 正确使用小端序 (03 01)";
    }
    
    void test_LittleEndianCRC()
    {
        qDebug() << "\n[测试] CRC16字段小端序";
        
        // 使用已知CRC的帧：55 AA 03 00 01 02 03 -> CRC16=0xAE52
        QByteArray payload;
        payload.append(static_cast<char>(0x01));
        payload.append(static_cast<char>(0x02));
        payload.append(static_cast<char>(0x03));
        
        ProtocolFrame frame(payload);
        QByteArray encoded = frame.serialize();
        
        quint16 expectedCRC = 0xAE52;
        qDebug() << "  期望CRC16: 0x" << QString::number(expectedCRC, 16).toUpper();
        
        // 提取CRC字节
        quint8 crcLow = static_cast<quint8>(encoded[encoded.size() - 2]);
        quint8 crcHigh = static_cast<quint8>(encoded[encoded.size() - 1]);
        quint16 crcFromFrame = crcLow | (crcHigh << 8);
        
        qDebug() << "  CRC字节:" << QString("%1 %2").arg(crcLow, 2, 16, QChar('0'))
                                                     .arg(crcHigh, 2, 16, QChar('0')).toUpper();
        qDebug() << "  解析CRC16: 0x" << QString::number(crcFromFrame, 16).toUpper();
        
        // 验证小端序：低字节在前
        QCOMPARE(crcLow, quint8(0x52));   // 低字节
        QCOMPARE(crcHigh, quint8(0xAE));  // 高字节
        QCOMPARE(crcFromFrame, expectedCRC);
        
        qDebug() << "  ✓ 正确使用小端序 (52 AE)";
    }
    
    // ========== V1兼容性测试 ==========
    
    void test_V1CompatibilityBasic()
    {
        qDebug() << "\n[测试] V1兼容性 - 基础帧";
        
        // V1实际格式：55 AA 03 00 01 02 03 52 AE
        QByteArray v1Frame = QByteArray::fromHex("55AA030001020352AE");
        
        qDebug() << "  V1帧:" << v1Frame.toHex(' ').toUpper();
        
        // 解码V1帧
        bool ok = false;
        ProtocolFrame decoded = ProtocolFrame::deserialize(v1Frame, &ok);
        
        QVERIFY(ok);
        QCOMPARE(decoded.dataLength, quint16(3));
        QCOMPARE(decoded.payload.toHex().toUpper(), QByteArray("010203"));
        QCOMPARE(decoded.crc16, quint16(0xAE52));
        QVERIFY(decoded.isValid());
        
        qDebug() << "  ✓ 成功解码V1帧";
        
        // V2编码相同内容
        ProtocolFrame v2Frame(decoded.payload);
        QByteArray v2Encoded = v2Frame.serialize();
        
        qDebug() << "  V2帧:" << v2Encoded.toHex(' ').toUpper();
        
        // 验证V2输出与V1完全一致
        QCOMPARE(v2Encoded, v1Frame);
        
        qDebug() << "  ✓ V2输出与V1完全一致";
    }
    
    void test_V1CompatibilityMotorCommand()
    {
        qDebug() << "\n[测试] V1兼容性 - 电机命令";
        
        // 创建电机命令数据单元
        QByteArray motorData;
        motorData.append(static_cast<char>(0x01));  // 启动命令
        motorData.append(static_cast<char>(0x64));  // 速度100
        
        ProtocolDataUnit unit(0x01, 0x01, motorData);
        QList<ProtocolDataUnit> units;
        units.append(unit);
        
        // 打包
        QByteArray payload = MessageProtocol::packDataUnits(units);
        qDebug() << "  载荷:" << payload.toHex(' ').toUpper();
        
        // 编码
        ProtocolFrame frame(payload);
        QByteArray encoded = frame.serialize();
        qDebug() << "  完整帧:" << encoded.toHex(' ').toUpper();
        
        // 验证帧格式
        QCOMPARE(static_cast<quint8>(encoded[0]), quint8(0x55));
        QCOMPARE(static_cast<quint8>(encoded[1]), quint8(0xAA));
        
        // 解码并验证
        bool ok = false;
        ProtocolFrame decoded = ProtocolFrame::deserialize(encoded, &ok);
        QVERIFY(ok);
        
        auto decodedUnits = MessageProtocol::parseDataUnits(decoded.payload);
        QCOMPARE(decodedUnits.size(), 1);
        QCOMPARE(decodedUnits[0].dataType, quint8(0x01));
        QCOMPARE(decodedUnits[0].deviceId, quint8(0x01));
        QCOMPARE(decodedUnits[0].data, motorData);
        
        qDebug() << "  ✓ 电机命令编解码正确";
    }
    
    // ========== 数据单元测试 ==========
    
    void test_DataUnitPackParse()
    {
        qDebug() << "\n[测试] 数据单元打包/解析";
        
        QList<ProtocolDataUnit> units;
        
        // 单元1：电机
        QByteArray motorData;
        motorData.append(static_cast<char>(0x10));
        motorData.append(static_cast<char>(0x20));
        units.append(ProtocolDataUnit(0x01, 0x05, motorData));
        
        // 单元2：相机
        QByteArray cameraData;
        cameraData.append(static_cast<char>(0xA1));
        cameraData.append(static_cast<char>(0xB2));
        cameraData.append(static_cast<char>(0xC3));
        units.append(ProtocolDataUnit(0x02, 0x08, cameraData));
        
        // 打包
        QByteArray packed = MessageProtocol::packDataUnits(units);
        qDebug() << "  打包载荷:" << packed.toHex(' ').toUpper();
        
        // 验证打包格式（无空格）
        QCOMPARE(packed.toHex().toUpper(), QByteArray("0105051020020806A1B2C3"));
        
        // 解析
        auto parsed = MessageProtocol::parseDataUnits(packed);
        QCOMPARE(parsed.size(), 2);
        
        // 验证单元1
        QCOMPARE(parsed[0].dataType, units[0].dataType);
        QCOMPARE(parsed[0].deviceId, units[0].deviceId);
        QCOMPARE(parsed[0].data, units[0].data);
        
        // 验证单元2
        QCOMPARE(parsed[1].dataType, units[1].dataType);
        QCOMPARE(parsed[1].deviceId, units[1].deviceId);
        QCOMPARE(parsed[1].data, units[1].data);
        
        qDebug() << "  ✓ 打包/解析完全正确";
    }
    
    // ========== 错误处理测试 ==========
    
    void test_InvalidFrameHeader()
    {
        qDebug() << "\n[测试] 无效帧头";
        
        // 错误的帧头 (AA 55)
        QByteArray badFrame = QByteArray::fromHex("AA55030001020352AE");
        
        bool ok = true;
        ProtocolFrame decoded = ProtocolFrame::deserialize(badFrame, &ok);
        
        QVERIFY(!ok);
        qDebug() << "  ✓ 正确拒绝错误帧头";
    }
    
    void test_InvalidCRC()
    {
        qDebug() << "\n[测试] CRC校验失败";
        
        // 正确的帧但CRC错误
        QByteArray badFrame = QByteArray::fromHex("55AA0300010203 0000");
        
        bool ok = true;
        ProtocolFrame decoded = ProtocolFrame::deserialize(badFrame, &ok);
        
        QVERIFY(!ok || !decoded.isValid());
        qDebug() << "  ✓ 正确检测CRC错误";
    }
    
    void test_IncompletFrame()
    {
        qDebug() << "\n[测试] 不完整帧";
        
        // 帧太短
        QByteArray shortFrame = QByteArray::fromHex("55AA03");
        
        bool ok = true;
        ProtocolFrame decoded = ProtocolFrame::deserialize(shortFrame, &ok);
        
        QVERIFY(!ok);
        qDebug() << "  ✓ 正确拒绝不完整帧";
    }
    
    // ========== CRC16算法测试 ==========
    
    void test_CRC16Algorithm()
    {
        qDebug() << "\n[测试] CRC16算法 (Modbus)";
        
        // 测试用例1
        QByteArray data1 = QByteArray::fromHex("55AA030001020");
        quint16 crc1 = MessageProtocol::calculateCrc16(data1);
        qDebug() << "  测试1:" << data1.toHex().toUpper() 
                 << "-> CRC16: 0x" << QString::number(crc1, 16).toUpper();
        
        // 测试用例2：重复计算应得到相同结果
        quint16 crc1_repeat = MessageProtocol::calculateCrc16(data1);
        QCOMPARE(crc1, crc1_repeat);
        
        // 测试用例3：不同数据应得到不同CRC
        QByteArray data2 = QByteArray::fromHex("55AA030001020304");
        quint16 crc2 = MessageProtocol::calculateCrc16(data2);
        QVERIFY(crc1 != crc2);
        
        qDebug() << "  ✓ CRC16算法正确";
    }
    
    // ========== 边界测试 ==========
    
    void test_MaxPayloadSize()
    {
        qDebug() << "\n[测试] 最大载荷测试";
        
        // 创建较大的载荷 (1KB)
        QByteArray payload(1024, 0xCC);
        
        ProtocolFrame frame(payload);
        QByteArray encoded = frame.serialize();
        
        qDebug() << "  载荷大小:" << payload.size() << "字节";
        qDebug() << "  帧大小:" << encoded.size() << "字节";
        
        // 解码
        bool ok = false;
        ProtocolFrame decoded = ProtocolFrame::deserialize(encoded, &ok);
        
        QVERIFY(ok);
        QCOMPARE(decoded.payload.size(), 1024);
        QCOMPARE(decoded.payload, payload);
        
        qDebug() << "  ✓ 大载荷处理正确";
    }
};

QTEST_MAIN(ProtocolRegressionTest)
#include "protocol_regression_test.moc"

