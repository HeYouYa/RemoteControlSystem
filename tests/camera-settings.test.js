const { expect } = require('chai');
const fc = require('fast-check');

/**
 * Camera Settings UI Property Tests
 * 
 * Tests for validation functions used in CameraPanel.qml
 * These tests validate the correctness properties defined in the design document.
 */

// ==================== Validation Functions (mirroring QML implementation) ====================

/**
 * IPv4 address format validation
 * Mirrors the isValidIPv4 function in CameraPanel.qml
 */
function isValidIPv4(ip) {
    if (!ip || ip === "") return false;
    var parts = ip.split(".");
    if (parts.length !== 4) return false;
    for (var i = 0; i < 4; i++) {
        var num = parseInt(parts[i], 10);
        if (isNaN(num) || num < 0 || num > 255) return false;
        if (parts[i] !== num.toString()) return false;  // Check for leading zeros
    }
    return true;
}

/**
 * Port number range validation (1-65535)
 * Mirrors the isValidPort function in CameraPanel.qml
 */
function isValidPort(port) {
    var num = parseInt(port, 10);
    return !isNaN(num) && num >= 1 && num <= 65535;
}

/**
 * Frame rate range validation (1-25)
 * Mirrors the isValidFrameRate function in CameraPanel.qml
 */
function isValidFrameRate(rate) {
    var num = parseInt(rate, 10);
    return !isNaN(num) && num >= 1 && num <= 25;
}

/**
 * Speed range validation (0-100)
 * Mirrors the isValidSpeed function in CameraPanel.qml
 */
function isValidSpeed(speed) {
    var num = parseInt(speed, 10);
    return !isNaN(num) && num >= 0 && num <= 100;
}

// ==================== Property Tests ====================

describe('CameraPanel Validation Functions', function() {
    
    /**
     * **Feature: camera-settings-ui, Property 1: IPv4 地址格式验证**
     * **Validates: Requirements 4.2**
     * 
     * For any input string, the IPv4 validation function should correctly identify
     * valid IPv4 address format (four numbers 0-255, separated by dots).
     */
    describe('Property 1: IPv4 Address Format Validation', function() {
        
        it('should accept valid IPv4 addresses with all octets in range 0-255', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate four valid octets (0-255)
                    fc.integer({ min: 0, max: 255 }),
                    fc.integer({ min: 0, max: 255 }),
                    fc.integer({ min: 0, max: 255 }),
                    fc.integer({ min: 0, max: 255 }),
                    function(o1, o2, o3, o4) {
                        var ip = o1 + "." + o2 + "." + o3 + "." + o4;
                        expect(isValidIPv4(ip)).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject addresses with octets outside 0-255 range', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate at least one invalid octet (>255 or <0)
                    fc.integer({ min: 256, max: 999 }),
                    fc.integer({ min: 0, max: 255 }),
                    fc.integer({ min: 0, max: 255 }),
                    fc.integer({ min: 0, max: 255 }),
                    function(invalidOctet, o2, o3, o4) {
                        var ip = invalidOctet + "." + o2 + "." + o3 + "." + o4;
                        expect(isValidIPv4(ip)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject addresses with wrong number of parts', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate 1-3 or 5+ octets
                    fc.array(
                        fc.integer({ min: 0, max: 255 }),
                        { minLength: 1, maxLength: 3 }
                    ),
                    function(octets) {
                        var ip = octets.join(".");
                        expect(isValidIPv4(ip)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject addresses with leading zeros', function() {
            this.timeout(30000);
            
            // Test specific cases with leading zeros
            expect(isValidIPv4("192.168.001.1")).to.be.false;
            expect(isValidIPv4("01.02.03.04")).to.be.false;
            expect(isValidIPv4("192.168.1.01")).to.be.false;
        });
        
        it('should reject empty or null input', function() {
            expect(isValidIPv4("")).to.be.false;
            expect(isValidIPv4(null)).to.be.false;
            expect(isValidIPv4(undefined)).to.be.false;
        });
        
        it('should reject non-numeric parts', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.string({ minLength: 1, maxLength: 5 }).filter(function(s) {
                        return isNaN(parseInt(s, 10)) || s !== parseInt(s, 10).toString();
                    }),
                    function(invalidPart) {
                        var ip = invalidPart + ".168.1.1";
                        expect(isValidIPv4(ip)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    /**
     * **Feature: camera-settings-ui, Property 2: 端口号范围验证**
     * **Validates: Requirements 4.3**
     * 
     * For any input number, the port validation function should correctly identify
     * whether it is in the valid range 1-65535.
     */
    describe('Property 2: Port Number Range Validation', function() {
        
        it('should accept ports in valid range 1-65535', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 65535 }),
                    function(port) {
                        expect(isValidPort(port)).to.be.true;
                        expect(isValidPort(port.toString())).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject port 0', function() {
            expect(isValidPort(0)).to.be.false;
            expect(isValidPort("0")).to.be.false;
        });
        
        it('should reject ports above 65535', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 65536, max: 100000 }),
                    function(port) {
                        expect(isValidPort(port)).to.be.false;
                        expect(isValidPort(port.toString())).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject negative ports', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -10000, max: -1 }),
                    function(port) {
                        expect(isValidPort(port)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject non-numeric input', function() {
            expect(isValidPort("abc")).to.be.false;
            expect(isValidPort("")).to.be.false;
            expect(isValidPort(NaN)).to.be.false;
        });
    });
    
    /**
     * **Feature: camera-settings-ui, Property 3: 帧率范围验证**
     * **Validates: Requirements 5.4**
     * 
     * For any input number, the frame rate validation function should correctly
     * identify whether it is in the valid range 1-25.
     */
    describe('Property 3: Frame Rate Range Validation', function() {
        
        it('should accept frame rates in valid range 1-25', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 25 }),
                    function(rate) {
                        expect(isValidFrameRate(rate)).to.be.true;
                        expect(isValidFrameRate(rate.toString())).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject frame rate 0', function() {
            expect(isValidFrameRate(0)).to.be.false;
            expect(isValidFrameRate("0")).to.be.false;
        });
        
        it('should reject frame rates above 25', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 26, max: 1000 }),
                    function(rate) {
                        expect(isValidFrameRate(rate)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject negative frame rates', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -100, max: -1 }),
                    function(rate) {
                        expect(isValidFrameRate(rate)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    /**
     * **Feature: camera-settings-ui, Property 4: 速度范围验证**
     * **Validates: Requirements 6.2**
     * 
     * For any input number, the speed validation function should correctly
     * identify whether it is in the valid range 0-100.
     */
    describe('Property 4: Speed Range Validation', function() {
        
        it('should accept speeds in valid range 0-100', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: 100 }),
                    function(speed) {
                        expect(isValidSpeed(speed)).to.be.true;
                        expect(isValidSpeed(speed.toString())).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject speeds above 100', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 101, max: 1000 }),
                    function(speed) {
                        expect(isValidSpeed(speed)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject negative speeds', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: -100, max: -1 }),
                    function(speed) {
                        expect(isValidSpeed(speed)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});


// ==================== AI Tracking Control State Tests ====================

/**
 * Simulates the AI tracking control state logic from CameraPanel.qml
 * This mirrors the enable/disable logic for testing purposes
 */
class AITrackingControlState {
    constructor(aiEnabled = false, trackingType = 'hardware') {
        this.aiEnabled = aiEnabled;
        this.trackingType = trackingType; // 'hardware' or 'software'
    }
    
    setAIEnabled(enabled) {
        this.aiEnabled = enabled;
    }
    
    setTrackingType(type) {
        this.trackingType = type;
    }
    
    /**
     * Returns whether the tracking type control should be enabled
     * Requirements 7.5: Disabled when AI tracking is disabled
     */
    isTrackingTypeEnabled() {
        return this.aiEnabled;
    }
    
    /**
     * Returns whether the IP input control should be enabled
     * Requirements 7.5: Disabled when AI tracking is disabled
     * Requirements 7.6: Disabled when tracking type is 'software'
     */
    isIPEnabled() {
        return this.aiEnabled && this.trackingType === 'hardware';
    }
    
    /**
     * Returns whether the port input control should be enabled
     * Requirements 7.5: Disabled when AI tracking is disabled
     * Requirements 7.6: Disabled when tracking type is 'software'
     */
    isPortEnabled() {
        return this.aiEnabled && this.trackingType === 'hardware';
    }
}

describe('AI Tracking Control State', function() {
    
    /**
     * **Feature: camera-settings-ui, Property 6: AI跟踪禁用时控件状态**
     * **Validates: Requirements 7.5**
     * 
     * For any AI tracking enabled state, when enabled is false, the tracking type,
     * IP and port controls should be disabled.
     */
    describe('Property 6: AI Tracking Disabled Control State', function() {
        
        it('should disable all sub-controls when AI tracking is disabled', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Tracking type doesn't matter when AI is disabled
                    fc.constantFrom('hardware', 'software'),
                    function(trackingType) {
                        var state = new AITrackingControlState(false, trackingType);
                        
                        // All controls should be disabled when AI tracking is disabled
                        expect(state.isTrackingTypeEnabled()).to.be.false;
                        expect(state.isIPEnabled()).to.be.false;
                        expect(state.isPortEnabled()).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should enable tracking type control when AI tracking is enabled', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('hardware', 'software'),
                    function(trackingType) {
                        var state = new AITrackingControlState(true, trackingType);
                        
                        // Tracking type should be enabled when AI tracking is enabled
                        expect(state.isTrackingTypeEnabled()).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should toggle control states correctly when AI enabled changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.boolean(),
                    fc.constantFrom('hardware', 'software'),
                    function(initialEnabled, trackingType) {
                        var state = new AITrackingControlState(initialEnabled, trackingType);
                        
                        // Toggle AI enabled
                        state.setAIEnabled(!initialEnabled);
                        
                        // Verify state after toggle
                        if (!initialEnabled) {
                            // Was disabled, now enabled
                            expect(state.isTrackingTypeEnabled()).to.be.true;
                        } else {
                            // Was enabled, now disabled
                            expect(state.isTrackingTypeEnabled()).to.be.false;
                            expect(state.isIPEnabled()).to.be.false;
                            expect(state.isPortEnabled()).to.be.false;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    /**
     * **Feature: camera-settings-ui, Property 7: 软件跟踪时控件状态**
     * **Validates: Requirements 7.6**
     * 
     * For any tracking type selection, when type is 'software', the IP and port
     * controls should be disabled.
     */
    describe('Property 7: Software Tracking Control State', function() {
        
        it('should disable IP and port when tracking type is software', function() {
            this.timeout(30000);
            
            // AI must be enabled for this test to be meaningful
            var state = new AITrackingControlState(true, 'software');
            
            expect(state.isTrackingTypeEnabled()).to.be.true;
            expect(state.isIPEnabled()).to.be.false;
            expect(state.isPortEnabled()).to.be.false;
        });
        
        it('should enable IP and port when tracking type is hardware', function() {
            this.timeout(30000);
            
            // AI must be enabled for this test to be meaningful
            var state = new AITrackingControlState(true, 'hardware');
            
            expect(state.isTrackingTypeEnabled()).to.be.true;
            expect(state.isIPEnabled()).to.be.true;
            expect(state.isPortEnabled()).to.be.true;
        });
        
        it('should correctly update IP/port state when tracking type changes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('hardware', 'software'),
                    function(initialType) {
                        var state = new AITrackingControlState(true, initialType);
                        var newType = initialType === 'hardware' ? 'software' : 'hardware';
                        
                        // Change tracking type
                        state.setTrackingType(newType);
                        
                        // Verify IP/port state based on new type
                        if (newType === 'software') {
                            expect(state.isIPEnabled()).to.be.false;
                            expect(state.isPortEnabled()).to.be.false;
                        } else {
                            expect(state.isIPEnabled()).to.be.true;
                            expect(state.isPortEnabled()).to.be.true;
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should keep IP/port disabled regardless of type when AI is disabled', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('hardware', 'software'),
                    function(trackingType) {
                        var state = new AITrackingControlState(false, trackingType);
                        
                        // Even with hardware type, IP/port should be disabled when AI is off
                        expect(state.isIPEnabled()).to.be.false;
                        expect(state.isPortEnabled()).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});


// ==================== Configuration State Tests ====================

/**
 * Simulates the CameraSettings configuration state management
 * This mirrors the hasUnsavedChanges logic for testing purposes
 */
class CameraSettingsState {
    constructor() {
        this.hasUnsavedChanges = false;
        this.camera1Config = this.getDefaultConfig(1);
        this.camera2Config = this.getDefaultConfig(2);
        this.savedCamera1Config = JSON.parse(JSON.stringify(this.camera1Config));
        this.savedCamera2Config = JSON.parse(JSON.stringify(this.camera2Config));
    }
    
    getDefaultConfig(cameraId) {
        return {
            id: "cam0" + cameraId,
            name: "相机" + cameraId,
            camera_id: cameraId,
            ip: "192.168.144.26",
            port: 37260,
            retry_interval_ms: 300,
            rtsp_url: "rtsp://192.168.144.26:8554/main.264",
            codec: "h264",
            resolution: "1920x1080",
            frameRate: 25,
            recording_path: "./video/cam0" + cameraId,
            panSpeed: 50,
            tiltSpeed: 50,
            flip_vertical: false,
            motion_mode: 0,
            ai_tracking: {
                enabled: false,
                type: "hardware",
                ip: "192.168.144.60",
                port: 37260
            }
        };
    }
    
    /**
     * Modify a configuration parameter
     * Requirements 4.5: Should set hasUnsavedChanges to true
     */
    modifyConfig(cameraId, field, value) {
        var config = cameraId === 1 ? this.camera1Config : this.camera2Config;
        
        // Handle nested ai_tracking fields
        if (field.startsWith('ai_tracking.')) {
            var subField = field.substring('ai_tracking.'.length);
            config.ai_tracking[subField] = value;
        } else {
            config[field] = value;
        }
        
        this.hasUnsavedChanges = true;
    }
    
    /**
     * Save configuration
     * Requirements 8.1: Persist configuration and clear hasUnsavedChanges
     */
    saveConfig() {
        this.savedCamera1Config = JSON.parse(JSON.stringify(this.camera1Config));
        this.savedCamera2Config = JSON.parse(JSON.stringify(this.camera2Config));
        this.hasUnsavedChanges = false;
        return true;
    }
    
    /**
     * Reset configuration to last saved state
     * Requirements 8.3: Restore to last saved configuration
     */
    resetToDefault() {
        this.camera1Config = JSON.parse(JSON.stringify(this.savedCamera1Config));
        this.camera2Config = JSON.parse(JSON.stringify(this.savedCamera2Config));
        this.hasUnsavedChanges = false;
    }
    
    /**
     * Check if current config matches saved config
     */
    configsMatch() {
        return JSON.stringify(this.camera1Config) === JSON.stringify(this.savedCamera1Config) &&
               JSON.stringify(this.camera2Config) === JSON.stringify(this.savedCamera2Config);
    }
}

describe('CameraSettings Configuration State', function() {
    
    /**
     * **Feature: camera-settings-ui, Property 5: 未保存更改标记**
     * **Validates: Requirements 4.5**
     * 
     * For any configuration parameter modification operation, after execution
     * the hasUnsavedChanges flag should be set to true.
     */
    describe('Property 5: Unsaved Changes Flag', function() {
        
        it('should set hasUnsavedChanges to true when any config field is modified', function() {
            this.timeout(30000);
            
            // Test various field modifications
            var fields = [
                { field: 'name', values: ['Camera A', 'Camera B', 'Test Camera'] },
                { field: 'ip', values: ['192.168.1.1', '10.0.0.1', '172.16.0.1'] },
                { field: 'port', values: [8080, 37260, 554] },
                { field: 'frameRate', values: [15, 20, 25] },
                { field: 'panSpeed', values: [0, 50, 100] },
                { field: 'tiltSpeed', values: [0, 50, 100] },
                { field: 'flip_vertical', values: [true, false] },
                { field: 'motion_mode', values: [0, 1, 2] },
                { field: 'ai_tracking.enabled', values: [true, false] },
                { field: 'ai_tracking.type', values: ['hardware', 'software'] }
            ];
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 0, max: fields.length - 1 }),
                    fc.integer({ min: 1, max: 2 }),
                    function(fieldIndex, cameraId) {
                        var state = new CameraSettingsState();
                        var fieldDef = fields[fieldIndex];
                        var value = fieldDef.values[0];
                        
                        // Initially no unsaved changes
                        expect(state.hasUnsavedChanges).to.be.false;
                        
                        // Modify a field
                        state.modifyConfig(cameraId, fieldDef.field, value);
                        
                        // Should now have unsaved changes
                        expect(state.hasUnsavedChanges).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clear hasUnsavedChanges after saving', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.string({ minLength: 1, maxLength: 20 }),
                    fc.integer({ min: 1, max: 2 }),
                    function(newName, cameraId) {
                        var state = new CameraSettingsState();
                        
                        // Modify config
                        state.modifyConfig(cameraId, 'name', newName);
                        expect(state.hasUnsavedChanges).to.be.true;
                        
                        // Save config
                        state.saveConfig();
                        
                        // Should clear unsaved changes flag
                        expect(state.hasUnsavedChanges).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should track multiple modifications correctly', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            cameraId: fc.integer({ min: 1, max: 2 }),
                            field: fc.constantFrom('name', 'ip', 'port', 'frameRate'),
                            value: fc.oneof(
                                fc.string({ minLength: 1, maxLength: 10 }),
                                fc.integer({ min: 1, max: 65535 })
                            )
                        }),
                        { minLength: 1, maxLength: 5 }
                    ),
                    function(modifications) {
                        var state = new CameraSettingsState();
                        
                        // Apply all modifications
                        modifications.forEach(function(mod) {
                            state.modifyConfig(mod.cameraId, mod.field, mod.value);
                        });
                        
                        // Should have unsaved changes after any modification
                        expect(state.hasUnsavedChanges).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    /**
     * **Feature: camera-settings-ui, Property 9: 配置重置恢复**
     * **Validates: Requirements 8.3**
     * 
     * For any configuration modification, after executing reset the configuration
     * should be restored to the last saved state.
     */
    describe('Property 9: Configuration Reset Recovery', function() {
        
        it('should restore config to last saved state after reset', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.string({ minLength: 1, maxLength: 20 }),
                    fc.integer({ min: 1, max: 2 }),
                    function(newName, cameraId) {
                        var state = new CameraSettingsState();
                        
                        // Get original config
                        var originalConfig = cameraId === 1 ? 
                            JSON.parse(JSON.stringify(state.camera1Config)) :
                            JSON.parse(JSON.stringify(state.camera2Config));
                        
                        // Modify config
                        state.modifyConfig(cameraId, 'name', newName);
                        
                        // Reset
                        state.resetToDefault();
                        
                        // Config should match original
                        var currentConfig = cameraId === 1 ? state.camera1Config : state.camera2Config;
                        expect(JSON.stringify(currentConfig)).to.equal(JSON.stringify(originalConfig));
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clear hasUnsavedChanges after reset', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.string({ minLength: 1, maxLength: 20 }),
                    function(newName) {
                        var state = new CameraSettingsState();
                        
                        // Modify config
                        state.modifyConfig(1, 'name', newName);
                        expect(state.hasUnsavedChanges).to.be.true;
                        
                        // Reset
                        state.resetToDefault();
                        
                        // Should clear unsaved changes flag
                        expect(state.hasUnsavedChanges).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should restore to saved state, not initial state, after save then modify then reset', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.string({ minLength: 1, maxLength: 10 }),
                    fc.string({ minLength: 1, maxLength: 10 }),
                    function(savedName, unsavedName) {
                        // Skip if names are the same
                        if (savedName === unsavedName) return true;
                        
                        var state = new CameraSettingsState();
                        
                        // First modification and save
                        state.modifyConfig(1, 'name', savedName);
                        state.saveConfig();
                        
                        // Second modification (not saved)
                        state.modifyConfig(1, 'name', unsavedName);
                        expect(state.camera1Config.name).to.equal(unsavedName);
                        
                        // Reset should restore to saved state (savedName), not initial state
                        state.resetToDefault();
                        expect(state.camera1Config.name).to.equal(savedName);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle multiple field modifications and reset correctly', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.record({
                        name: fc.string({ minLength: 1, maxLength: 10 }),
                        ip: fc.constant('10.0.0.1'),
                        port: fc.integer({ min: 1, max: 65535 }),
                        frameRate: fc.integer({ min: 1, max: 25 })
                    }),
                    function(modifications) {
                        var state = new CameraSettingsState();
                        
                        // Save original state
                        var originalConfig = JSON.parse(JSON.stringify(state.camera1Config));
                        
                        // Apply multiple modifications
                        state.modifyConfig(1, 'name', modifications.name);
                        state.modifyConfig(1, 'ip', modifications.ip);
                        state.modifyConfig(1, 'port', modifications.port);
                        state.modifyConfig(1, 'frameRate', modifications.frameRate);
                        
                        // Reset
                        state.resetToDefault();
                        
                        // All fields should be restored
                        expect(state.camera1Config.name).to.equal(originalConfig.name);
                        expect(state.camera1Config.ip).to.equal(originalConfig.ip);
                        expect(state.camera1Config.port).to.equal(originalConfig.port);
                        expect(state.camera1Config.frameRate).to.equal(originalConfig.frameRate);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});
