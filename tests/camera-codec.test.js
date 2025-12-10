const { expect } = require('chai');
const fc = require('fast-check');

/**
 * CameraCodec Payload Builder Property Tests
 * 
 * Tests for payload building functions in CameraCodec
 * These tests validate the correctness properties defined in the design document.
 * 
 * **Feature: camera-settings-api, Property 7: 协议载荷格式正确性**
 * **Validates: Requirements 7.1, 7.2, 7.3, 7.4**
 */

// ==================== Payload Builder Functions (mirroring C++ implementation) ====================

/**
 * Build system params payload (motion mode)
 * Mirrors CameraCodec::buildSystemParamsPayload
 * @param {number} motionMode - Motion mode (0=lock, 1=follow, 2=FPV)
 * @returns {number[]} Payload bytes
 */
function buildSystemParamsPayload(motionMode) {
    // Clamp to valid range 0-2
    const mode = Math.max(0, Math.min(2, Math.floor(motionMode)));
    return [mode];
}

/**
 * Build encoding params payload
 * Mirrors CameraCodec::buildEncodingParamsPayload
 * @param {string} codec - Codec type ("h264" or "h265")
 * @param {string} resolution - Resolution ("1920x1080" or "1280x720")
 * @param {number} frameRate - Frame rate (1-30)
 * @returns {number[]} Payload bytes
 */
function buildEncodingParamsPayload(codec, resolution, frameRate) {
    // codec: h264=0, h265=1
    let codecByte = 0;
    if (codec.toLowerCase() === 'h265' || codec.toLowerCase() === 'hevc') {
        codecByte = 1;
    }
    
    // resolution: 1920x1080=0, 1280x720=1
    let resByte = 0;
    if (resolution === '1280x720' || resolution === '720p') {
        resByte = 1;
    }
    
    // frameRate: clamp to 1-30
    const fpsByte = Math.max(1, Math.min(30, Math.floor(frameRate)));
    
    return [codecByte, resByte, fpsByte];
}

/**
 * Build reboot payload
 * Mirrors CameraCodec::buildRebootPayload
 * @param {boolean} rebootCamera - Whether to reboot camera
 * @param {boolean} rebootGimbal - Whether to reboot gimbal
 * @returns {number[]} Payload bytes
 */
function buildRebootPayload(rebootCamera, rebootGimbal) {
    // rebootType: 0x01=camera, 0x02=gimbal, 0x03=both
    let rebootType = 0;
    if (rebootCamera && rebootGimbal) {
        rebootType = 0x03;
    } else if (rebootCamera) {
        rebootType = 0x01;
    } else if (rebootGimbal) {
        rebootType = 0x02;
    }
    return [rebootType];
}

// ==================== Property Tests ====================

describe('CameraCodec Payload Builders', function() {
    
    /**
     * **Feature: camera-settings-api, Property 7: 协议载荷格式正确性**
     * **Validates: Requirements 7.1**
     * 
     * For any valid motion mode input, buildSystemParamsPayload should produce
     * a 1-byte payload with the correct mode value.
     */
    describe('buildSystemParamsPayload', function() {
        
        it('should produce 1-byte payload for valid motion modes (0-2)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 2 }),
                    function(mode) {
                        const payload = buildSystemParamsPayload(mode);
                        
                        // Should be exactly 1 byte
                        expect(payload).to.have.lengthOf(1);
                        
                        // Value should match input
                        expect(payload[0]).to.equal(mode);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clamp out-of-range values to valid range', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -100, max: 100 }),
                    function(mode) {
                        const payload = buildSystemParamsPayload(mode);
                        
                        // Should be exactly 1 byte
                        expect(payload).to.have.lengthOf(1);
                        
                        // Value should be clamped to 0-2
                        expect(payload[0]).to.be.at.least(0);
                        expect(payload[0]).to.be.at.most(2);
                        
                        // Verify clamping logic
                        if (mode < 0) {
                            expect(payload[0]).to.equal(0);
                        } else if (mode > 2) {
                            expect(payload[0]).to.equal(2);
                        } else {
                            expect(payload[0]).to.equal(Math.floor(mode));
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle specific motion mode values correctly', function() {
            // Lock mode
            expect(buildSystemParamsPayload(0)).to.deep.equal([0]);
            // Follow mode
            expect(buildSystemParamsPayload(1)).to.deep.equal([1]);
            // FPV mode
            expect(buildSystemParamsPayload(2)).to.deep.equal([2]);
        });
    });
    
    /**
     * **Feature: camera-settings-api, Property 7: 协议载荷格式正确性**
     * **Validates: Requirements 7.2**
     * 
     * For any valid encoding parameters, buildEncodingParamsPayload should produce
     * a 3-byte payload with correct codec, resolution, and frame rate values.
     */
    describe('buildEncodingParamsPayload', function() {
        
        it('should produce 3-byte payload for valid encoding params', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('h264', 'h265'),
                    fc.constantFrom('1920x1080', '1280x720'),
                    fc.integer({ min: 1, max: 30 }),
                    function(codec, resolution, frameRate) {
                        const payload = buildEncodingParamsPayload(codec, resolution, frameRate);
                        
                        // Should be exactly 3 bytes
                        expect(payload).to.have.lengthOf(3);
                        
                        // Verify codec byte
                        const expectedCodec = codec === 'h265' ? 1 : 0;
                        expect(payload[0]).to.equal(expectedCodec);
                        
                        // Verify resolution byte
                        const expectedRes = resolution === '1280x720' ? 1 : 0;
                        expect(payload[1]).to.equal(expectedRes);
                        
                        // Verify frame rate byte
                        expect(payload[2]).to.equal(frameRate);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clamp frame rate to 1-30 range', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -100, max: 200 }),
                    function(frameRate) {
                        const payload = buildEncodingParamsPayload('h264', '1920x1080', frameRate);
                        
                        // Frame rate should be clamped to 1-30
                        expect(payload[2]).to.be.at.least(1);
                        expect(payload[2]).to.be.at.most(30);
                        
                        // Verify clamping logic
                        if (frameRate < 1) {
                            expect(payload[2]).to.equal(1);
                        } else if (frameRate > 30) {
                            expect(payload[2]).to.equal(30);
                        } else {
                            expect(payload[2]).to.equal(Math.floor(frameRate));
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle codec case-insensitively', function() {
            // h264 variants
            expect(buildEncodingParamsPayload('h264', '1920x1080', 25)[0]).to.equal(0);
            expect(buildEncodingParamsPayload('H264', '1920x1080', 25)[0]).to.equal(0);
            
            // h265 variants
            expect(buildEncodingParamsPayload('h265', '1920x1080', 25)[0]).to.equal(1);
            expect(buildEncodingParamsPayload('H265', '1920x1080', 25)[0]).to.equal(1);
            expect(buildEncodingParamsPayload('hevc', '1920x1080', 25)[0]).to.equal(1);
            expect(buildEncodingParamsPayload('HEVC', '1920x1080', 25)[0]).to.equal(1);
        });
        
        it('should handle resolution aliases', function() {
            // 1080p
            expect(buildEncodingParamsPayload('h264', '1920x1080', 25)[1]).to.equal(0);
            
            // 720p variants
            expect(buildEncodingParamsPayload('h264', '1280x720', 25)[1]).to.equal(1);
            expect(buildEncodingParamsPayload('h264', '720p', 25)[1]).to.equal(1);
        });
    });
    
    /**
     * **Feature: camera-settings-api, Property 7: 协议载荷格式正确性**
     * **Validates: Requirements 7.3**
     * 
     * For any reboot flag combination, buildRebootPayload should produce
     * a 1-byte payload with the correct reboot type value.
     */
    describe('buildRebootPayload', function() {
        
        it('should produce correct reboot type for all flag combinations', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.boolean(),
                    fc.boolean(),
                    function(rebootCamera, rebootGimbal) {
                        const payload = buildRebootPayload(rebootCamera, rebootGimbal);
                        
                        // Should be exactly 1 byte
                        expect(payload).to.have.lengthOf(1);
                        
                        // Verify reboot type
                        if (rebootCamera && rebootGimbal) {
                            expect(payload[0]).to.equal(0x03); // Both
                        } else if (rebootCamera) {
                            expect(payload[0]).to.equal(0x01); // Camera only
                        } else if (rebootGimbal) {
                            expect(payload[0]).to.equal(0x02); // Gimbal only
                        } else {
                            expect(payload[0]).to.equal(0x00); // Neither
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle specific reboot combinations correctly', function() {
            // Neither
            expect(buildRebootPayload(false, false)).to.deep.equal([0x00]);
            // Camera only
            expect(buildRebootPayload(true, false)).to.deep.equal([0x01]);
            // Gimbal only
            expect(buildRebootPayload(false, true)).to.deep.equal([0x02]);
            // Both
            expect(buildRebootPayload(true, true)).to.deep.equal([0x03]);
        });
    });
    
    /**
     * Round-trip consistency test
     * Verifies that payload structure is consistent and predictable
     */
    describe('Payload Structure Consistency', function() {
        
        it('should always produce fixed-size payloads', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -1000, max: 1000 }),
                    fc.string(),
                    fc.string(),
                    fc.integer({ min: -1000, max: 1000 }),
                    fc.boolean(),
                    fc.boolean(),
                    function(mode, codec, resolution, frameRate, rebootCam, rebootGimbal) {
                        // System params always 1 byte
                        expect(buildSystemParamsPayload(mode)).to.have.lengthOf(1);
                        
                        // Encoding params always 3 bytes
                        expect(buildEncodingParamsPayload(codec, resolution, frameRate)).to.have.lengthOf(3);
                        
                        // Reboot always 1 byte
                        expect(buildRebootPayload(rebootCam, rebootGimbal)).to.have.lengthOf(1);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should produce byte values in valid range (0-255)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -1000, max: 1000 }),
                    fc.constantFrom('h264', 'h265', 'unknown'),
                    fc.constantFrom('1920x1080', '1280x720', 'unknown'),
                    fc.integer({ min: -1000, max: 1000 }),
                    fc.boolean(),
                    fc.boolean(),
                    function(mode, codec, resolution, frameRate, rebootCam, rebootGimbal) {
                        const allPayloads = [
                            ...buildSystemParamsPayload(mode),
                            ...buildEncodingParamsPayload(codec, resolution, frameRate),
                            ...buildRebootPayload(rebootCam, rebootGimbal)
                        ];
                        
                        allPayloads.forEach(function(byte) {
                            expect(byte).to.be.at.least(0);
                            expect(byte).to.be.at.most(255);
                        });
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});
