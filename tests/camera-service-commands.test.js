const { expect } = require('chai');
const fc = require('fast-check');

/**
 * CameraService Command Property Tests
 * 
 * Tests for command building and validation logic in CameraService
 * These tests validate the correctness properties defined in the design document.
 */

// ==================== Constants (mirroring C++ implementation) ====================

const CMD_SET_SYSTEM_PARAMS = 0x0C;
const CMD_SET_ENCODING_PARAMS = 0x21;
const CMD_SET_MANUAL_ZOOM = 0x05;
const CMD_SET_REBOOT = 0x80;

// ==================== Payload Builder Functions (mirroring CameraCodec) ====================

/**
 * Build system params payload (motion mode)
 * Mirrors CameraCodec::buildSystemParamsPayload
 */
function buildSystemParamsPayload(motionMode) {
    const mode = Math.max(0, Math.min(2, Math.floor(motionMode)));
    return [mode];
}

/**
 * Build encoding params payload
 * Mirrors CameraCodec::buildEncodingParamsPayload
 */
function buildEncodingParamsPayload(codec, resolution, frameRate) {
    let codecByte = 0;
    if (codec.toLowerCase() === 'h265' || codec.toLowerCase() === 'hevc') {
        codecByte = 1;
    }
    
    let resByte = 0;
    if (resolution === '1280x720' || resolution === '720p') {
        resByte = 1;
    }
    
    const fpsByte = Math.max(1, Math.min(30, Math.floor(frameRate)));
    
    return [codecByte, resByte, fpsByte];
}

/**
 * Build zoom payload
 * Mirrors CameraCodec::buildZoomPayload
 */
function buildZoomPayload(zoomSpeed) {
    const zoom8 = Math.max(-127, Math.min(127, Math.floor(zoomSpeed)));
    // Convert to unsigned byte representation
    return [zoom8 < 0 ? 256 + zoom8 : zoom8];
}

// ==================== CRC16 Calculation (mirroring CameraCodec) ====================

const CRC16_TABLE = [
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF,
    0x1231, 0x0210, 0x3273, 0x2252, 0x52B5, 0x4294, 0x72F7, 0x62D6,
    0x9339, 0x8318, 0xB37B, 0xA35A, 0xD3BD, 0xC39C, 0xF3FF, 0xE3DE,
    0x2462, 0x3443, 0x0420, 0x1401, 0x64E6, 0x74C7, 0x44A4, 0x5485,
    0xA56A, 0xB54B, 0x8528, 0x9509, 0xE5EE, 0xF5CF, 0xC5AC, 0xD58D,
    0x3653, 0x2672, 0x1611, 0x0630, 0x76D7, 0x66F6, 0x5695, 0x46B4,
    0xB75B, 0xA77A, 0x9719, 0x8738, 0xF7DF, 0xE7FE, 0xD79D, 0xC7BC,
    0x48C4, 0x58E5, 0x6886, 0x78A7, 0x0840, 0x1861, 0x2802, 0x3823,
    0xC9CC, 0xD9ED, 0xE98E, 0xF9AF, 0x8948, 0x9969, 0xA90A, 0xB92B,
    0x5AF5, 0x4AD4, 0x7AB7, 0x6A96, 0x1A71, 0x0A50, 0x3A33, 0x2A12,
    0xDBFD, 0xCBDC, 0xFBBF, 0xEB9E, 0x9B79, 0x8B58, 0xBB3B, 0xAB1A,
    0x6CA6, 0x7C87, 0x4CE4, 0x5CC5, 0x2C22, 0x3C03, 0x0C60, 0x1C41,
    0xEDAE, 0xFD8F, 0xCDEC, 0xDDCD, 0xAD2A, 0xBD0B, 0x8D68, 0x9D49,
    0x7E97, 0x6EB6, 0x5ED5, 0x4EF4, 0x3E13, 0x2E32, 0x1E51, 0x0E70,
    0xFF9F, 0xEFBE, 0xDFDD, 0xCFFC, 0xBF1B, 0xAF3A, 0x9F59, 0x8F78,
    0x9188, 0x81A9, 0xB1CA, 0xA1EB, 0xD10C, 0xC12D, 0xF14E, 0xE16F,
    0x1080, 0x00A1, 0x30C2, 0x20E3, 0x5004, 0x4025, 0x7046, 0x6067,
    0x83B9, 0x9398, 0xA3FB, 0xB3DA, 0xC33D, 0xD31C, 0xE37F, 0xF35E,
    0x02B1, 0x1290, 0x22F3, 0x32D2, 0x4235, 0x5214, 0x6277, 0x7256,
    0xB5EA, 0xA5CB, 0x95A8, 0x8589, 0xF56E, 0xE54F, 0xD52C, 0xC50D,
    0x34E2, 0x24C3, 0x14A0, 0x0481, 0x7466, 0x6447, 0x5424, 0x4405,
    0xA7DB, 0xB7FA, 0x8799, 0x97B8, 0xE75F, 0xF77E, 0xC71D, 0xD73C,
    0x26D3, 0x36F2, 0x0691, 0x16B0, 0x6657, 0x7676, 0x4615, 0x5634,
    0xD94C, 0xC96D, 0xF90E, 0xE92F, 0x99C8, 0x89E9, 0xB98A, 0xA9AB,
    0x5844, 0x4865, 0x7806, 0x6827, 0x18C0, 0x08E1, 0x3882, 0x28A3,
    0xCB7D, 0xDB5C, 0xEB3F, 0xFB1E, 0x8BF9, 0x9BD8, 0xABBB, 0xBB9A,
    0x4A75, 0x5A54, 0x6A37, 0x7A16, 0x0AF1, 0x1AD0, 0x2AB3, 0x3A92,
    0xFD2E, 0xED0F, 0xDD6C, 0xCD4D, 0xBDAA, 0xAD8B, 0x9DE8, 0x8DC9,
    0x7C26, 0x6C07, 0x5C64, 0x4C45, 0x3CA2, 0x2C83, 0x1CE0, 0x0CC1,
    0xEF1F, 0xFF3E, 0xCF5D, 0xDF7C, 0xAF9B, 0xBFBA, 0x8FD9, 0x9FF8,
    0x6E17, 0x7E36, 0x4E55, 0x5E74, 0x2E93, 0x3EB2, 0x0ED1, 0x1EF0
];

function calculateCRC16(data) {
    let crc = 0;
    for (let i = 0; i < data.length; i++) {
        crc = ((crc << 8) ^ CRC16_TABLE[((crc >> 8) ^ data[i]) & 0xFF]) & 0xFFFF;
    }
    return crc;
}

/**
 * Build complete command frame
 * Mirrors CameraCodec::buildCommand
 */
function buildCommand(cmdId, payload, seq, ctrl = 0x01) {
    const packet = [];
    
    // STX (0x6655, little-endian: 0x55, 0x66)
    packet.push(0x55);
    packet.push(0x66);
    
    // CTRL
    packet.push(ctrl);
    
    // LEN (payload length, little-endian)
    const len = payload.length;
    packet.push(len & 0xFF);
    packet.push((len >> 8) & 0xFF);
    
    // SEQ (sequence number, little-endian)
    packet.push(seq & 0xFF);
    packet.push((seq >> 8) & 0xFF);
    
    // CMD
    packet.push(cmdId);
    
    // DATA
    for (let i = 0; i < payload.length; i++) {
        packet.push(payload[i]);
    }
    
    // CRC16 (little-endian)
    const crc = calculateCRC16(packet);
    packet.push(crc & 0xFF);
    packet.push((crc >> 8) & 0xFF);
    
    return packet;
}

// ==================== CameraService Command Simulation ====================

/**
 * Simulates CameraService::setGimbalMotionMode behavior
 * Returns the command that would be sent, or null if validation fails
 */
function simulateSetGimbalMotionMode(mode, seq) {
    // Validation: mode must be 0-2
    if (mode < 0 || mode > 2) {
        return null; // Validation failed
    }
    
    const payload = buildSystemParamsPayload(mode);
    return {
        cmdId: CMD_SET_SYSTEM_PARAMS,
        payload: payload,
        command: buildCommand(CMD_SET_SYSTEM_PARAMS, payload, seq)
    };
}

/**
 * Simulates CameraService::setEncodingParams behavior
 * Returns the command that would be sent, or null if validation fails
 */
function simulateSetEncodingParams(codec, resolution, frameRate, seq) {
    // Validation: codec must be h264 or h265
    const codecLower = codec.toLowerCase();
    if (codecLower !== 'h264' && codecLower !== 'h265' && codecLower !== 'hevc') {
        return null; // Validation failed
    }
    
    // Validation: resolution must be supported
    if (resolution !== '1920x1080' && resolution !== '1280x720' && 
        resolution !== '1080p' && resolution !== '720p') {
        return null; // Validation failed
    }
    
    // Frame rate is clamped, not rejected
    const clampedFrameRate = Math.max(1, Math.min(30, Math.floor(frameRate)));
    
    const payload = buildEncodingParamsPayload(codec, resolution, clampedFrameRate);
    return {
        cmdId: CMD_SET_ENCODING_PARAMS,
        payload: payload,
        command: buildCommand(CMD_SET_ENCODING_PARAMS, payload, seq),
        clampedFrameRate: clampedFrameRate
    };
}

// ==================== Property Tests ====================

describe('CameraService Command Building', function() {
    
    /**
     * **Feature: camera-settings-api, Property 2: 运动模式命令正确性**
     * **Validates: Requirements 2.2, 2.3, 2.4, 2.6**
     * 
     * For any valid motion mode value (0, 1, 2), setGimbalMotionMode() should use
     * CMD_SET_SYSTEM_PARAMS (0x0C) to build and send the command.
     */
    describe('Property 2: Motion Mode Command Correctness', function() {
        
        it('should use CMD_SET_SYSTEM_PARAMS (0x0C) for valid motion modes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 2 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(mode, seq) {
                        const result = simulateSetGimbalMotionMode(mode, seq);
                        
                        // Should succeed for valid modes
                        expect(result).to.not.be.null;
                        
                        // Should use correct command ID
                        expect(result.cmdId).to.equal(CMD_SET_SYSTEM_PARAMS);
                        expect(result.cmdId).to.equal(0x0C);
                        
                        // Command should contain the correct CMD byte at position 7
                        expect(result.command[7]).to.equal(0x0C);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should set lock mode (0) correctly', function() {
            const result = simulateSetGimbalMotionMode(0, 1);
            expect(result).to.not.be.null;
            expect(result.payload[0]).to.equal(0);
        });
        
        it('should set follow mode (1) correctly', function() {
            const result = simulateSetGimbalMotionMode(1, 1);
            expect(result).to.not.be.null;
            expect(result.payload[0]).to.equal(1);
        });
        
        it('should set FPV mode (2) correctly', function() {
            const result = simulateSetGimbalMotionMode(2, 1);
            expect(result).to.not.be.null;
            expect(result.payload[0]).to.equal(2);
        });
        
        it('should reject invalid motion modes (outside 0-2)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 3, max: 100 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(mode, seq) {
                        const result = simulateSetGimbalMotionMode(mode, seq);
                        
                        // Should fail for invalid modes
                        expect(result).to.be.null;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject negative motion modes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -100, max: -1 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(mode, seq) {
                        const result = simulateSetGimbalMotionMode(mode, seq);
                        
                        // Should fail for negative modes
                        expect(result).to.be.null;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should produce valid A8Mini protocol frame structure', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 2 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(mode, seq) {
                        const result = simulateSetGimbalMotionMode(mode, seq);
                        expect(result).to.not.be.null;
                        
                        const cmd = result.command;
                        
                        // Verify STX (0x6655 little-endian)
                        expect(cmd[0]).to.equal(0x55);
                        expect(cmd[1]).to.equal(0x66);
                        
                        // Verify CTRL
                        expect(cmd[2]).to.equal(0x01);
                        
                        // Verify LEN (1 byte payload)
                        expect(cmd[3]).to.equal(1);
                        expect(cmd[4]).to.equal(0);
                        
                        // Verify SEQ (little-endian)
                        expect(cmd[5]).to.equal(seq & 0xFF);
                        expect(cmd[6]).to.equal((seq >> 8) & 0xFF);
                        
                        // Verify CMD
                        expect(cmd[7]).to.equal(0x0C);
                        
                        // Verify payload
                        expect(cmd[8]).to.equal(mode);
                        
                        // Total length: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) + DATA(1) + CRC(2) = 11
                        expect(cmd.length).to.equal(11);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    /**
     * **Feature: camera-settings-api, Property 3: 编码参数范围限制**
     * **Validates: Requirements 3.4**
     * 
     * For any frame rate value, setEncodingParams() should clamp it to the 1-30 range.
     */
    describe('Property 3: Encoding Parameter Range Clamping', function() {
        
        it('should clamp frame rate to 1-30 range for any input', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -1000, max: 1000 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(frameRate, seq) {
                        const result = simulateSetEncodingParams('h264', '1920x1080', frameRate, seq);
                        
                        // Should succeed (frame rate is clamped, not rejected)
                        expect(result).to.not.be.null;
                        
                        // Clamped frame rate should be in valid range
                        expect(result.clampedFrameRate).to.be.at.least(1);
                        expect(result.clampedFrameRate).to.be.at.most(30);
                        
                        // Verify clamping logic
                        if (frameRate < 1) {
                            expect(result.clampedFrameRate).to.equal(1);
                        } else if (frameRate > 30) {
                            expect(result.clampedFrameRate).to.equal(30);
                        } else {
                            expect(result.clampedFrameRate).to.equal(Math.floor(frameRate));
                        }
                        
                        // Payload should contain clamped value
                        expect(result.payload[2]).to.equal(result.clampedFrameRate);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should accept frame rates in valid range 1-30 without modification', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 30 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(frameRate, seq) {
                        const result = simulateSetEncodingParams('h264', '1920x1080', frameRate, seq);
                        
                        expect(result).to.not.be.null;
                        expect(result.clampedFrameRate).to.equal(frameRate);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should use CMD_SET_ENCODING_PARAMS (0x21) for encoding commands', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('h264', 'h265'),
                    fc.constantFrom('1920x1080', '1280x720'),
                    fc.integer({ min: 1, max: 30 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(codec, resolution, frameRate, seq) {
                        const result = simulateSetEncodingParams(codec, resolution, frameRate, seq);
                        
                        expect(result).to.not.be.null;
                        expect(result.cmdId).to.equal(CMD_SET_ENCODING_PARAMS);
                        expect(result.cmdId).to.equal(0x21);
                        expect(result.command[7]).to.equal(0x21);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject invalid codec types', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.string({ minLength: 1, maxLength: 10 }).filter(function(s) {
                        const lower = s.toLowerCase();
                        return lower !== 'h264' && lower !== 'h265' && lower !== 'hevc';
                    }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(codec, seq) {
                        const result = simulateSetEncodingParams(codec, '1920x1080', 25, seq);
                        
                        // Should fail for invalid codec
                        expect(result).to.be.null;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject invalid resolution values', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.string({ minLength: 1, maxLength: 15 }).filter(function(s) {
                        return s !== '1920x1080' && s !== '1280x720' && 
                               s !== '1080p' && s !== '720p';
                    }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(resolution, seq) {
                        const result = simulateSetEncodingParams('h264', resolution, 25, seq);
                        
                        // Should fail for invalid resolution
                        expect(result).to.be.null;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should produce valid A8Mini protocol frame for encoding params', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('h264', 'h265'),
                    fc.constantFrom('1920x1080', '1280x720'),
                    fc.integer({ min: 1, max: 30 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(codec, resolution, frameRate, seq) {
                        const result = simulateSetEncodingParams(codec, resolution, frameRate, seq);
                        expect(result).to.not.be.null;
                        
                        const cmd = result.command;
                        
                        // Verify STX
                        expect(cmd[0]).to.equal(0x55);
                        expect(cmd[1]).to.equal(0x66);
                        
                        // Verify LEN (3 bytes payload)
                        expect(cmd[3]).to.equal(3);
                        expect(cmd[4]).to.equal(0);
                        
                        // Verify CMD
                        expect(cmd[7]).to.equal(0x21);
                        
                        // Total length: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) + DATA(3) + CRC(2) = 13
                        expect(cmd.length).to.equal(13);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    /**
     * **Feature: camera-settings-api, Property 5: 变焦命令正确性**
     * **Validates: Requirements 4.2, 4.3, 4.4, 4.5**
     * 
     * For any zoom direction value (-1, 0, 1), setManualZoom() should use
     * CMD_SET_MANUAL_ZOOM (0x05) to build the correct command and send it.
     */
    describe('Property 5: Zoom Command Correctness', function() {
        
        /**
         * Simulates CameraService::setManualZoom behavior
         * Returns the command that would be sent
         */
        function simulateSetManualZoom(direction, seq) {
            // direction: 1=zoom in, -1=zoom out, 0=stop
            // Convert to zoom speed: positive for zoom in, negative for zoom out, 0 for stop
            let zoomSpeed = 0;
            if (direction > 0) {
                zoomSpeed = 50;  // Zoom in speed
            } else if (direction < 0) {
                zoomSpeed = -50; // Zoom out speed
            }
            // direction == 0 means zoomSpeed stays 0 (stop)
            
            const payload = buildZoomPayload(zoomSpeed);
            return {
                cmdId: CMD_SET_MANUAL_ZOOM,
                payload: payload,
                zoomSpeed: zoomSpeed,
                command: buildCommand(CMD_SET_MANUAL_ZOOM, payload, seq)
            };
        }
        
        it('should use CMD_SET_MANUAL_ZOOM (0x05) for zoom commands', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -1, max: 1 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(direction, seq) {
                        const result = simulateSetManualZoom(direction, seq);
                        
                        // Should use correct command ID
                        expect(result.cmdId).to.equal(CMD_SET_MANUAL_ZOOM);
                        expect(result.cmdId).to.equal(0x05);
                        
                        // Command should contain the correct CMD byte at position 7
                        expect(result.command[7]).to.equal(0x05);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should send zoom in command (positive speed) when direction is 1', function() {
            const result = simulateSetManualZoom(1, 1);
            
            expect(result.zoomSpeed).to.be.greaterThan(0);
            expect(result.payload[0]).to.equal(50); // Positive speed
        });
        
        it('should send zoom out command (negative speed) when direction is -1', function() {
            const result = simulateSetManualZoom(-1, 1);
            
            expect(result.zoomSpeed).to.be.lessThan(0);
            // -50 in unsigned byte representation is 256 - 50 = 206
            expect(result.payload[0]).to.equal(206);
        });
        
        it('should send stop command (zero speed) when direction is 0', function() {
            const result = simulateSetManualZoom(0, 1);
            
            expect(result.zoomSpeed).to.equal(0);
            expect(result.payload[0]).to.equal(0);
        });
        
        it('should produce valid A8Mini protocol frame for zoom commands', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -1, max: 1 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(direction, seq) {
                        const result = simulateSetManualZoom(direction, seq);
                        
                        const cmd = result.command;
                        
                        // Verify STX (0x6655 little-endian)
                        expect(cmd[0]).to.equal(0x55);
                        expect(cmd[1]).to.equal(0x66);
                        
                        // Verify CTRL
                        expect(cmd[2]).to.equal(0x01);
                        
                        // Verify LEN (1 byte payload)
                        expect(cmd[3]).to.equal(1);
                        expect(cmd[4]).to.equal(0);
                        
                        // Verify SEQ (little-endian)
                        expect(cmd[5]).to.equal(seq & 0xFF);
                        expect(cmd[6]).to.equal((seq >> 8) & 0xFF);
                        
                        // Verify CMD
                        expect(cmd[7]).to.equal(0x05);
                        
                        // Total length: STX(2) + CTRL(1) + LEN(2) + SEQ(2) + CMD(1) + DATA(1) + CRC(2) = 11
                        expect(cmd.length).to.equal(11);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle any direction value by mapping to correct zoom behavior', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -100, max: 100 }),
                    fc.integer({ min: 0, max: 65535 }),
                    function(direction, seq) {
                        const result = simulateSetManualZoom(direction, seq);
                        
                        // Verify direction mapping
                        if (direction > 0) {
                            expect(result.zoomSpeed).to.be.greaterThan(0);
                        } else if (direction < 0) {
                            expect(result.zoomSpeed).to.be.lessThan(0);
                        } else {
                            expect(result.zoomSpeed).to.equal(0);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    /**
     * **Feature: camera-settings-api, Property 1: 配置变更检测正确性**
     * **Validates: Requirements 1.2, 1.3, 1.4, 1.5**
     * 
     * For any configuration parameter change, if the old and new parameter values
     * are different, reloadCameraConfigs() should detect the change and call the
     * corresponding setting method.
     */
    describe('Property 1: Configuration Change Detection', function() {
        
        /**
         * Simulates the configuration change detection logic in reloadCameraConfigs
         */
        function detectConfigChanges(oldConfig, newConfig) {
            const changes = {
                motionModeChanged: false,
                encodingParamsChanged: false,
                flipVerticalChanged: false,
                speedParamsChanged: false,
                diffs: []
            };
            
            // Detect motionMode change (Requirements: 1.2)
            if (oldConfig.motionMode !== newConfig.motionMode) {
                changes.motionModeChanged = true;
                changes.diffs.push(`motionMode: ${oldConfig.motionMode} -> ${newConfig.motionMode}`);
            }
            
            // Detect encoding params change (Requirements: 1.3)
            if (oldConfig.codec !== newConfig.codec || 
                oldConfig.resolution !== newConfig.resolution || 
                oldConfig.frameRate !== newConfig.frameRate) {
                changes.encodingParamsChanged = true;
                changes.diffs.push(`encoding: ${oldConfig.codec}/${oldConfig.resolution}/${oldConfig.frameRate} -> ${newConfig.codec}/${newConfig.resolution}/${newConfig.frameRate}`);
            }
            
            // Detect flipVertical change (Requirements: 1.4)
            if (oldConfig.flipVertical !== newConfig.flipVertical) {
                changes.flipVerticalChanged = true;
                changes.diffs.push(`flipVertical: ${oldConfig.flipVertical} -> ${newConfig.flipVertical}`);
            }
            
            // Detect speed params change (Requirements: 1.5)
            if (oldConfig.panSpeed !== newConfig.panSpeed || 
                oldConfig.tiltSpeed !== newConfig.tiltSpeed) {
                changes.speedParamsChanged = true;
                changes.diffs.push(`speed: ${oldConfig.panSpeed}/${oldConfig.tiltSpeed} -> ${newConfig.panSpeed}/${newConfig.tiltSpeed}`);
            }
            
            return changes;
        }
        
        /**
         * Generate a valid camera config for testing
         */
        function generateCameraConfig(overrides = {}) {
            return {
                motionMode: overrides.motionMode !== undefined ? overrides.motionMode : 0,
                codec: overrides.codec || 'h264',
                resolution: overrides.resolution || '1920x1080',
                frameRate: overrides.frameRate !== undefined ? overrides.frameRate : 25,
                flipVertical: overrides.flipVertical !== undefined ? overrides.flipVertical : false,
                panSpeed: overrides.panSpeed !== undefined ? overrides.panSpeed : 50,
                tiltSpeed: overrides.tiltSpeed !== undefined ? overrides.tiltSpeed : 50
            };
        }
        
        it('should detect motionMode changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 2 }),
                    fc.integer({ min: 0, max: 2 }),
                    function(oldMode, newMode) {
                        const oldConfig = generateCameraConfig({ motionMode: oldMode });
                        const newConfig = generateCameraConfig({ motionMode: newMode });
                        
                        const changes = detectConfigChanges(oldConfig, newConfig);
                        
                        if (oldMode !== newMode) {
                            expect(changes.motionModeChanged).to.be.true;
                            expect(changes.diffs.length).to.be.greaterThan(0);
                        } else {
                            expect(changes.motionModeChanged).to.be.false;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should detect codec changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('h264', 'h265'),
                    fc.constantFrom('h264', 'h265'),
                    function(oldCodec, newCodec) {
                        const oldConfig = generateCameraConfig({ codec: oldCodec });
                        const newConfig = generateCameraConfig({ codec: newCodec });
                        
                        const changes = detectConfigChanges(oldConfig, newConfig);
                        
                        if (oldCodec !== newCodec) {
                            expect(changes.encodingParamsChanged).to.be.true;
                        } else {
                            expect(changes.encodingParamsChanged).to.be.false;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should detect resolution changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('1920x1080', '1280x720'),
                    fc.constantFrom('1920x1080', '1280x720'),
                    function(oldRes, newRes) {
                        const oldConfig = generateCameraConfig({ resolution: oldRes });
                        const newConfig = generateCameraConfig({ resolution: newRes });
                        
                        const changes = detectConfigChanges(oldConfig, newConfig);
                        
                        if (oldRes !== newRes) {
                            expect(changes.encodingParamsChanged).to.be.true;
                        } else {
                            expect(changes.encodingParamsChanged).to.be.false;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should detect frameRate changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 30 }),
                    fc.integer({ min: 1, max: 30 }),
                    function(oldFps, newFps) {
                        const oldConfig = generateCameraConfig({ frameRate: oldFps });
                        const newConfig = generateCameraConfig({ frameRate: newFps });
                        
                        const changes = detectConfigChanges(oldConfig, newConfig);
                        
                        if (oldFps !== newFps) {
                            expect(changes.encodingParamsChanged).to.be.true;
                        } else {
                            expect(changes.encodingParamsChanged).to.be.false;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should detect flipVertical changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.boolean(),
                    fc.boolean(),
                    function(oldFlip, newFlip) {
                        const oldConfig = generateCameraConfig({ flipVertical: oldFlip });
                        const newConfig = generateCameraConfig({ flipVertical: newFlip });
                        
                        const changes = detectConfigChanges(oldConfig, newConfig);
                        
                        if (oldFlip !== newFlip) {
                            expect(changes.flipVerticalChanged).to.be.true;
                        } else {
                            expect(changes.flipVerticalChanged).to.be.false;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should detect speed parameter changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 100 }),
                    fc.integer({ min: 0, max: 100 }),
                    fc.integer({ min: 0, max: 100 }),
                    fc.integer({ min: 0, max: 100 }),
                    function(oldPan, oldTilt, newPan, newTilt) {
                        const oldConfig = generateCameraConfig({ panSpeed: oldPan, tiltSpeed: oldTilt });
                        const newConfig = generateCameraConfig({ panSpeed: newPan, tiltSpeed: newTilt });
                        
                        const changes = detectConfigChanges(oldConfig, newConfig);
                        
                        if (oldPan !== newPan || oldTilt !== newTilt) {
                            expect(changes.speedParamsChanged).to.be.true;
                        } else {
                            expect(changes.speedParamsChanged).to.be.false;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should detect multiple simultaneous changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 2 }),
                    fc.constantFrom('h264', 'h265'),
                    fc.boolean(),
                    fc.integer({ min: 0, max: 100 }),
                    function(newMode, newCodec, newFlip, newPanSpeed) {
                        const oldConfig = generateCameraConfig({
                            motionMode: 0,
                            codec: 'h264',
                            flipVertical: false,
                            panSpeed: 50
                        });
                        const newConfig = generateCameraConfig({
                            motionMode: newMode,
                            codec: newCodec,
                            flipVertical: newFlip,
                            panSpeed: newPanSpeed
                        });
                        
                        const changes = detectConfigChanges(oldConfig, newConfig);
                        
                        // Count expected changes
                        let expectedChanges = 0;
                        if (newMode !== 0) expectedChanges++;
                        if (newCodec !== 'h264') expectedChanges++;
                        if (newFlip !== false) expectedChanges++;
                        if (newPanSpeed !== 50) expectedChanges++;
                        
                        // Verify changes are detected correctly
                        expect(changes.motionModeChanged).to.equal(newMode !== 0);
                        expect(changes.encodingParamsChanged).to.equal(newCodec !== 'h264');
                        expect(changes.flipVerticalChanged).to.equal(newFlip !== false);
                        expect(changes.speedParamsChanged).to.equal(newPanSpeed !== 50);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should not detect changes when configs are identical', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 2 }),
                    fc.constantFrom('h264', 'h265'),
                    fc.constantFrom('1920x1080', '1280x720'),
                    fc.integer({ min: 1, max: 30 }),
                    fc.boolean(),
                    fc.integer({ min: 0, max: 100 }),
                    fc.integer({ min: 0, max: 100 }),
                    function(mode, codec, res, fps, flip, pan, tilt) {
                        const config = generateCameraConfig({
                            motionMode: mode,
                            codec: codec,
                            resolution: res,
                            frameRate: fps,
                            flipVertical: flip,
                            panSpeed: pan,
                            tiltSpeed: tilt
                        });
                        
                        // Compare identical configs
                        const changes = detectConfigChanges(config, config);
                        
                        expect(changes.motionModeChanged).to.be.false;
                        expect(changes.encodingParamsChanged).to.be.false;
                        expect(changes.flipVerticalChanged).to.be.false;
                        expect(changes.speedParamsChanged).to.be.false;
                        expect(changes.diffs.length).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});

