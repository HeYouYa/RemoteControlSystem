const { expect } = require('chai');
const fc = require('fast-check');

/**
 * SoftwareAITracker Property Tests
 * 
 * Tests for bounding box validation, clipping, and FOV interpolation functions in SoftwareAITracker.
 * These tests validate the correctness properties defined in the design document.
 * 
 * **Feature: software-region-tracking**
 */

// ==================== Constants (mirroring C++ implementation) ====================

const MIN_BBOX_WIDTH = 20;
const MIN_BBOX_HEIGHT = 20;

// A8mini FOV calibration table (Requirements: 6.5)
// Maximum zoom is 5x for A8mini
const DEFAULT_FOV_TABLE = [
    { zoom: 1.0, hfov: 81.0, vfov: 52.0 },
    { zoom: 5.0, hfov: 16.2, vfov: 10.4 }
];

// ==================== FOV Interpolation Functions (mirroring C++ implementation) ====================

/**
 * Interpolate FOV value for a given zoom level
 * Mirrors SoftwareAITracker::interpolateFov
 * 
 * Requirements: 6.5 - FOV标定表插值
 * 
 * @param {number} zoom - Zoom level
 * @param {boolean} horizontal - True for horizontal FOV, false for vertical
 * @param {Array} fovTable - FOV calibration table (optional, defaults to A8mini table)
 * @returns {number} Interpolated FOV in degrees
 */
function interpolateFov(zoom, horizontal, fovTable = DEFAULT_FOV_TABLE) {
    if (!fovTable || fovTable.length === 0) {
        return horizontal ? 81.0 : 52.0;  // Default A8mini values
    }
    
    // Find surrounding calibration points
    let lower = null;
    let upper = null;
    
    for (const point of fovTable) {
        if (point.zoom <= zoom) {
            if (!lower || point.zoom > lower.zoom) {
                lower = point;
            }
        }
        if (point.zoom >= zoom) {
            if (!upper || point.zoom < upper.zoom) {
                upper = point;
            }
        }
    }
    
    // Handle edge cases
    if (!lower && !upper) {
        return horizontal ? 81.0 : 52.0;
    }
    if (!lower) {
        return horizontal ? upper.hfov : upper.vfov;
    }
    if (!upper) {
        return horizontal ? lower.hfov : lower.vfov;
    }
    if (Math.abs(lower.zoom - upper.zoom) < 0.0001) {
        return horizontal ? lower.hfov : lower.vfov;
    }
    
    // Linear interpolation
    const t = (zoom - lower.zoom) / (upper.zoom - lower.zoom);
    const lowerFov = horizontal ? lower.hfov : lower.vfov;
    const upperFov = horizontal ? upper.hfov : upper.vfov;
    
    return lowerFov + t * (upperFov - lowerFov);
}

/**
 * Calculate angle error from pixel offset
 * Mirrors SoftwareAITracker::calculateAngleError
 * 
 * Requirements: 3.1 - 像素偏移到角度误差计算
 * 
 * @param {number} pixelOffsetX - Horizontal pixel offset from frame center
 * @param {number} pixelOffsetY - Vertical pixel offset from frame center
 * @param {number} frameWidth - Frame width in pixels
 * @param {number} frameHeight - Frame height in pixels
 * @param {number} zoom - Current zoom level
 * @param {Array} fovTable - FOV calibration table (optional)
 * @returns {Object} { yawError, pitchError } in degrees
 */
function calculateAngleError(pixelOffsetX, pixelOffsetY, frameWidth, frameHeight, zoom, fovTable = DEFAULT_FOV_TABLE) {
    // Validate inputs
    if (frameWidth <= 0 || frameHeight <= 0) {
        return { yawError: 0, pitchError: 0 };
    }
    
    // Calculate half frame dimensions
    const halfWidth = frameWidth / 2.0;
    const halfHeight = frameHeight / 2.0;
    
    // Normalize pixel offset to [-1, 1] range
    let ex = pixelOffsetX / halfWidth;
    let ey = pixelOffsetY / halfHeight;
    
    // Clamp to valid range
    ex = Math.max(-1.0, Math.min(1.0, ex));
    ey = Math.max(-1.0, Math.min(1.0, ey));
    
    // Get FOV for current zoom level
    const hfov = interpolateFov(zoom, true, fovTable);
    const vfov = interpolateFov(zoom, false, fovTable);
    
    // Calculate angle error
    const yawError = ex * hfov / 2.0;
    const pitchError = ey * vfov / 2.0;
    
    return { yawError, pitchError };
}

// ==================== Bbox Functions (mirroring C++ implementation) ====================

/**
 * Validate bounding box size
 * Mirrors SoftwareAITracker::validateBbox
 * 
 * Requirements: 1.3 - 边界框宽度和高度必须 >= 20像素
 * 
 * @param {Object} bbox - Bounding box {x, y, width, height}
 * @returns {boolean} True if valid
 */
function validateBbox(bbox) {
    return bbox.width >= MIN_BBOX_WIDTH && bbox.height >= MIN_BBOX_HEIGHT;
}

/**
 * Clip bounding box to frame boundaries
 * Mirrors SoftwareAITracker::clipBboxToFrame
 * 
 * Requirements: 1.4 - 裁剪边界框到视频帧范围内
 * 
 * @param {Object} bbox - Bounding box {x, y, width, height}
 * @param {Object} frameSize - Frame size {width, height}
 * @returns {Object} Clipped bounding box
 */
function clipBboxToFrame(bbox, frameSize) {
    if (frameSize.width <= 0 || frameSize.height <= 0) {
        return { x: 0, y: 0, width: 0, height: 0 };
    }
    
    // Calculate intersection with frame rectangle
    const frameRect = { x: 0, y: 0, width: frameSize.width, height: frameSize.height };
    
    // Calculate intersection
    const left = Math.max(bbox.x, frameRect.x);
    const top = Math.max(bbox.y, frameRect.y);
    const right = Math.min(bbox.x + bbox.width, frameRect.x + frameRect.width);
    const bottom = Math.min(bbox.y + bbox.height, frameRect.y + frameRect.height);
    
    // Check if there's a valid intersection
    if (left >= right || top >= bottom) {
        return { x: 0, y: 0, width: 0, height: 0 };
    }
    
    return {
        x: left,
        y: top,
        width: right - left,
        height: bottom - top
    };
}

/**
 * Check if bbox is empty (has no area)
 * @param {Object} bbox - Bounding box
 * @returns {boolean} True if empty
 */
function isBboxEmpty(bbox) {
    return bbox.width <= 0 || bbox.height <= 0;
}

/**
 * Check if bbox is within frame
 * @param {Object} bbox - Bounding box
 * @param {Object} frameSize - Frame size
 * @returns {boolean} True if entirely within frame
 */
function isBboxWithinFrame(bbox, frameSize) {
    return bbox.x >= 0 && 
           bbox.y >= 0 && 
           bbox.x + bbox.width <= frameSize.width &&
           bbox.y + bbox.height <= frameSize.height;
}

// ==================== Property Tests ====================

describe('SoftwareAITracker Bbox Validation', function() {
    
    /**
     * **Feature: software-region-tracking, Property 1: 边界框验证拒绝无效输入**
     * **Validates: Requirements 1.3**
     * 
     * For any bounding box with width < 20 or height < 20 pixels,
     * the system should reject the tracking request and return false.
     */
    describe('Property 1: Bbox validation rejects invalid inputs', function() {
        
        it('should reject bboxes with width < 20', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: 19.99, noNaN: true }),  // width < 20
                    fc.float({ min: 20, max: 1000, noNaN: true }),  // valid height
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // x
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // y
                    function(width, height, x, y) {
                        const bbox = { x, y, width, height };
                        
                        // Should be rejected
                        expect(validateBbox(bbox)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject bboxes with height < 20', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 20, max: 1000, noNaN: true }),  // valid width
                    fc.float({ min: 0, max: 19.99, noNaN: true }),  // height < 20
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // x
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // y
                    function(width, height, x, y) {
                        const bbox = { x, y, width, height };
                        
                        // Should be rejected
                        expect(validateBbox(bbox)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reject bboxes with both width and height < 20', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: 19.99, noNaN: true }),  // width < 20
                    fc.float({ min: 0, max: 19.99, noNaN: true }),  // height < 20
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // x
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // y
                    function(width, height, x, y) {
                        const bbox = { x, y, width, height };
                        
                        // Should be rejected
                        expect(validateBbox(bbox)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should accept bboxes with width >= 20 AND height >= 20', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 20, max: 1000, noNaN: true }),  // valid width
                    fc.float({ min: 20, max: 1000, noNaN: true }),  // valid height
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // x
                    fc.float({ min: 0, max: 1000, noNaN: true }),   // y
                    function(width, height, x, y) {
                        const bbox = { x, y, width, height };
                        
                        // Should be accepted
                        expect(validateBbox(bbox)).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle edge case: exactly 20x20 bbox', function() {
            const bbox = { x: 100, y: 100, width: 20, height: 20 };
            expect(validateBbox(bbox)).to.be.true;
        });
        
        it('should handle edge case: 19x20 bbox (invalid)', function() {
            const bbox = { x: 100, y: 100, width: 19, height: 20 };
            expect(validateBbox(bbox)).to.be.false;
        });
        
        it('should handle edge case: 20x19 bbox (invalid)', function() {
            const bbox = { x: 100, y: 100, width: 20, height: 19 };
            expect(validateBbox(bbox)).to.be.false;
        });
    });

// ==================== Tracking State Machine ====================

/**
 * Tracking state enum (mirroring C++ AITrackingState)
 */
const AITrackingState = {
    Idle: 0,
    Recognizing: 1,
    Tracking: 2,
    TrackingLost: 3,
    TrackingFailed: 4
};

const MAX_LOST_FRAMES = 10;

/**
 * Simulates the SoftwareAITracker state machine for tracking lost detection.
 * This mirrors the C++ implementation's processFrame logic.
 */
class TrackingStateMachine {
    constructor() {
        this.state = AITrackingState.Idle;
        this.lostFrameCount = 0;
        this.trackingLostEmitted = false;
    }
    
    /**
     * Start tracking (mirrors startTracking)
     */
    startTracking() {
        this.state = AITrackingState.Tracking;
        this.lostFrameCount = 0;
        this.trackingLostEmitted = false;
    }
    
    /**
     * Process a frame result (mirrors processFrame logic)
     * @param {boolean} trackingSuccess - Whether tracker->update() succeeded
     */
    processFrameResult(trackingSuccess) {
        if (this.state !== AITrackingState.Tracking) {
            return;
        }
        
        if (trackingSuccess) {
            // Reset lost frame count on success
            this.lostFrameCount = 0;
        } else {
            // Increment lost frame count
            this.lostFrameCount++;
            
            // Requirements: 2.3 - 10 consecutive lost frames triggers TrackingLost
            if (this.lostFrameCount >= MAX_LOST_FRAMES) {
                this.state = AITrackingState.TrackingLost;
                this.trackingLostEmitted = true;
            }
        }
    }
    
    /**
     * Get current state
     */
    getState() {
        return this.state;
    }
    
    /**
     * Check if trackingLost signal was emitted
     */
    wasTrackingLostEmitted() {
        return this.trackingLostEmitted;
    }
    
    /**
     * Get lost frame count
     */
    getLostFrameCount() {
        return this.lostFrameCount;
    }
}

describe('SoftwareAITracker Tracking State Machine', function() {
    
    /**
     * **Feature: software-region-tracking, Property 5: 连续失败后跟踪丢失**
     * **Validates: Requirements 2.3**
     * 
     * For any sequence of 10 or more consecutive frames where the tracker
     * fails to locate the target, the system should transition to TrackingLost state.
     */
    describe('Property 5: Tracking lost after consecutive failures', function() {
        
        it('should transition to TrackingLost after exactly 10 consecutive failures', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate number of consecutive failures (10 to 50)
                    fc.integer({ min: 10, max: 50 }),
                    function(numFailures) {
                        const tracker = new TrackingStateMachine();
                        tracker.startTracking();
                        
                        // Simulate consecutive tracking failures
                        for (let i = 0; i < numFailures; i++) {
                            tracker.processFrameResult(false);
                        }
                        
                        // Should be in TrackingLost state
                        expect(tracker.getState()).to.equal(AITrackingState.TrackingLost);
                        expect(tracker.wasTrackingLostEmitted()).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should NOT transition to TrackingLost with fewer than 10 consecutive failures', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate number of consecutive failures (1 to 9)
                    fc.integer({ min: 1, max: 9 }),
                    function(numFailures) {
                        const tracker = new TrackingStateMachine();
                        tracker.startTracking();
                        
                        // Simulate consecutive tracking failures
                        for (let i = 0; i < numFailures; i++) {
                            tracker.processFrameResult(false);
                        }
                        
                        // Should still be in Tracking state
                        expect(tracker.getState()).to.equal(AITrackingState.Tracking);
                        expect(tracker.wasTrackingLostEmitted()).to.be.false;
                        expect(tracker.getLostFrameCount()).to.equal(numFailures);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reset lost frame count on successful tracking', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate number of failures before success (1 to 9)
                    fc.integer({ min: 1, max: 9 }),
                    // Generate number of successes
                    fc.integer({ min: 1, max: 5 }),
                    // Generate number of failures after success (1 to 9)
                    fc.integer({ min: 1, max: 9 }),
                    function(failuresBefore, successes, failuresAfter) {
                        const tracker = new TrackingStateMachine();
                        tracker.startTracking();
                        
                        // Simulate failures before success
                        for (let i = 0; i < failuresBefore; i++) {
                            tracker.processFrameResult(false);
                        }
                        
                        // Verify we're still tracking
                        expect(tracker.getState()).to.equal(AITrackingState.Tracking);
                        expect(tracker.getLostFrameCount()).to.equal(failuresBefore);
                        
                        // Simulate successes (should reset counter)
                        for (let i = 0; i < successes; i++) {
                            tracker.processFrameResult(true);
                        }
                        
                        // Lost frame count should be reset
                        expect(tracker.getLostFrameCount()).to.equal(0);
                        
                        // Simulate failures after success
                        for (let i = 0; i < failuresAfter; i++) {
                            tracker.processFrameResult(false);
                        }
                        
                        // Should still be tracking (not enough consecutive failures)
                        expect(tracker.getState()).to.equal(AITrackingState.Tracking);
                        expect(tracker.getLostFrameCount()).to.equal(failuresAfter);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle interleaved success/failure patterns without false TrackingLost', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate a pattern of success/failure that never has 10 consecutive failures
                    fc.array(
                        fc.record({
                            failures: fc.integer({ min: 0, max: 9 }),  // Max 9 consecutive failures
                            successes: fc.integer({ min: 1, max: 5 }) // At least 1 success to break the chain
                        }),
                        { minLength: 1, maxLength: 20 }
                    ),
                    function(pattern) {
                        const tracker = new TrackingStateMachine();
                        tracker.startTracking();
                        
                        // Apply the pattern
                        for (const segment of pattern) {
                            // Apply failures
                            for (let i = 0; i < segment.failures; i++) {
                                tracker.processFrameResult(false);
                            }
                            
                            // Apply successes (breaks the failure chain)
                            for (let i = 0; i < segment.successes; i++) {
                                tracker.processFrameResult(true);
                            }
                        }
                        
                        // Should never reach TrackingLost since we never have 10 consecutive failures
                        expect(tracker.getState()).to.equal(AITrackingState.Tracking);
                        expect(tracker.wasTrackingLostEmitted()).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should transition at exactly the 10th consecutive failure', function() {
            const tracker = new TrackingStateMachine();
            tracker.startTracking();
            
            // Process 9 failures - should still be tracking
            for (let i = 0; i < 9; i++) {
                tracker.processFrameResult(false);
                expect(tracker.getState()).to.equal(AITrackingState.Tracking);
                expect(tracker.getLostFrameCount()).to.equal(i + 1);
            }
            
            // 10th failure should trigger TrackingLost
            tracker.processFrameResult(false);
            expect(tracker.getState()).to.equal(AITrackingState.TrackingLost);
            expect(tracker.wasTrackingLostEmitted()).to.be.true;
        });
        
        it('should not process frames when in Idle state', function() {
            const tracker = new TrackingStateMachine();
            // Don't start tracking - stay in Idle
            
            // Process failures - should have no effect
            for (let i = 0; i < 20; i++) {
                tracker.processFrameResult(false);
            }
            
            expect(tracker.getState()).to.equal(AITrackingState.Idle);
            expect(tracker.getLostFrameCount()).to.equal(0);
        });
    });
});

    
    /**
     * **Feature: software-region-tracking, Property 2: 边界框裁剪保持有效区域**
     * **Validates: Requirements 1.4**
     * 
     * For any bounding box that extends beyond video frame boundaries,
     * the clipped result should be entirely within the frame and have positive area
     * (if there's any overlap with the frame).
     */
    describe('Property 2: Bbox clipping preserves valid region', function() {
        
        const FRAME_WIDTH = 1920;
        const FRAME_HEIGHT = 1080;
        const frameSize = { width: FRAME_WIDTH, height: FRAME_HEIGHT };
        
        it('should clip bbox extending beyond right edge', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: FRAME_WIDTH - 100, max: FRAME_WIDTH + 100, noNaN: true }),  // x near right edge
                    fc.float({ min: 0, max: FRAME_HEIGHT - 50, noNaN: true }),  // y within frame
                    fc.float({ min: 50, max: 200, noNaN: true }),  // width
                    fc.float({ min: 50, max: 200, noNaN: true }),  // height
                    function(x, y, width, height) {
                        const bbox = { x, y, width, height };
                        const clipped = clipBboxToFrame(bbox, frameSize);
                        
                        // If there's overlap, result should be within frame
                        if (!isBboxEmpty(clipped)) {
                            expect(isBboxWithinFrame(clipped, frameSize)).to.be.true;
                            expect(clipped.width).to.be.greaterThan(0);
                            expect(clipped.height).to.be.greaterThan(0);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clip bbox extending beyond bottom edge', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: FRAME_WIDTH - 50, noNaN: true }),  // x within frame
                    fc.float({ min: FRAME_HEIGHT - 100, max: FRAME_HEIGHT + 100, noNaN: true }),  // y near bottom
                    fc.float({ min: 50, max: 200, noNaN: true }),  // width
                    fc.float({ min: 50, max: 200, noNaN: true }),  // height
                    function(x, y, width, height) {
                        const bbox = { x, y, width, height };
                        const clipped = clipBboxToFrame(bbox, frameSize);
                        
                        // If there's overlap, result should be within frame
                        if (!isBboxEmpty(clipped)) {
                            expect(isBboxWithinFrame(clipped, frameSize)).to.be.true;
                            expect(clipped.width).to.be.greaterThan(0);
                            expect(clipped.height).to.be.greaterThan(0);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clip bbox extending beyond left edge (negative x)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -100, max: 50, noNaN: true }),  // x possibly negative
                    fc.float({ min: 0, max: FRAME_HEIGHT - 50, noNaN: true }),  // y within frame
                    fc.float({ min: 50, max: 200, noNaN: true }),  // width
                    fc.float({ min: 50, max: 200, noNaN: true }),  // height
                    function(x, y, width, height) {
                        const bbox = { x, y, width, height };
                        const clipped = clipBboxToFrame(bbox, frameSize);
                        
                        // If there's overlap, result should be within frame
                        if (!isBboxEmpty(clipped)) {
                            expect(isBboxWithinFrame(clipped, frameSize)).to.be.true;
                            expect(clipped.x).to.be.at.least(0);
                            expect(clipped.width).to.be.greaterThan(0);
                            expect(clipped.height).to.be.greaterThan(0);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clip bbox extending beyond top edge (negative y)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: FRAME_WIDTH - 50, noNaN: true }),  // x within frame
                    fc.float({ min: -100, max: 50, noNaN: true }),  // y possibly negative
                    fc.float({ min: 50, max: 200, noNaN: true }),  // width
                    fc.float({ min: 50, max: 200, noNaN: true }),  // height
                    function(x, y, width, height) {
                        const bbox = { x, y, width, height };
                        const clipped = clipBboxToFrame(bbox, frameSize);
                        
                        // If there's overlap, result should be within frame
                        if (!isBboxEmpty(clipped)) {
                            expect(isBboxWithinFrame(clipped, frameSize)).to.be.true;
                            expect(clipped.y).to.be.at.least(0);
                            expect(clipped.width).to.be.greaterThan(0);
                            expect(clipped.height).to.be.greaterThan(0);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should return empty bbox when completely outside frame', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: FRAME_WIDTH + 10, max: FRAME_WIDTH + 500, noNaN: true }),  // x beyond frame
                    fc.float({ min: 0, max: FRAME_HEIGHT, noNaN: true }),  // y
                    fc.float({ min: 50, max: 200, noNaN: true }),  // width
                    fc.float({ min: 50, max: 200, noNaN: true }),  // height
                    function(x, y, width, height) {
                        const bbox = { x, y, width, height };
                        const clipped = clipBboxToFrame(bbox, frameSize);
                        
                        // Should be empty (no overlap)
                        expect(isBboxEmpty(clipped)).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should preserve bbox entirely within frame', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: FRAME_WIDTH - 200, noNaN: true }),  // x with room for width
                    fc.float({ min: 0, max: FRAME_HEIGHT - 200, noNaN: true }),  // y with room for height
                    fc.float({ min: 50, max: 150, noNaN: true }),  // width that fits
                    fc.float({ min: 50, max: 150, noNaN: true }),  // height that fits
                    function(x, y, width, height) {
                        const bbox = { x, y, width, height };
                        const clipped = clipBboxToFrame(bbox, frameSize);
                        
                        // Should be unchanged (within tolerance for floating point)
                        expect(Math.abs(clipped.x - x)).to.be.lessThan(0.001);
                        expect(Math.abs(clipped.y - y)).to.be.lessThan(0.001);
                        expect(Math.abs(clipped.width - width)).to.be.lessThan(0.001);
                        expect(Math.abs(clipped.height - height)).to.be.lessThan(0.001);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should always produce non-negative coordinates', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -500, max: FRAME_WIDTH + 500, noNaN: true }),
                    fc.float({ min: -500, max: FRAME_HEIGHT + 500, noNaN: true }),
                    fc.float({ min: 1, max: 500, noNaN: true }),
                    fc.float({ min: 1, max: 500, noNaN: true }),
                    function(x, y, width, height) {
                        const bbox = { x, y, width, height };
                        const clipped = clipBboxToFrame(bbox, frameSize);
                        
                        // Coordinates should never be negative
                        expect(clipped.x).to.be.at.least(0);
                        expect(clipped.y).to.be.at.least(0);
                        expect(clipped.width).to.be.at.least(0);
                        expect(clipped.height).to.be.at.least(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle edge case: bbox at frame origin', function() {
            const bbox = { x: 0, y: 0, width: 100, height: 100 };
            const clipped = clipBboxToFrame(bbox, frameSize);
            
            expect(clipped.x).to.equal(0);
            expect(clipped.y).to.equal(0);
            expect(clipped.width).to.equal(100);
            expect(clipped.height).to.equal(100);
        });
        
        it('should handle edge case: bbox at frame corner', function() {
            const bbox = { x: FRAME_WIDTH - 50, y: FRAME_HEIGHT - 50, width: 100, height: 100 };
            const clipped = clipBboxToFrame(bbox, frameSize);
            
            expect(clipped.x).to.equal(FRAME_WIDTH - 50);
            expect(clipped.y).to.equal(FRAME_HEIGHT - 50);
            expect(clipped.width).to.equal(50);  // Clipped to frame edge
            expect(clipped.height).to.equal(50); // Clipped to frame edge
        });
        
        it('should handle invalid frame size', function() {
            const bbox = { x: 100, y: 100, width: 50, height: 50 };
            
            // Zero frame size
            let clipped = clipBboxToFrame(bbox, { width: 0, height: 0 });
            expect(isBboxEmpty(clipped)).to.be.true;
            
            // Negative frame size
            clipped = clipBboxToFrame(bbox, { width: -100, height: -100 });
            expect(isBboxEmpty(clipped)).to.be.true;
        });
    });
});

// ==================== FOV Interpolation Unit Tests ====================

/**
 * FOV Interpolation Unit Tests
 * 
 * Tests for FOV interpolation at known zoom levels and between calibration points.
 * A8mini specifications: max zoom 5x, 1x HFOV=81°, VFOV=52°
 * 
 * Requirements: 6.5
 */
describe('SoftwareAITracker FOV Interpolation', function() {
    
    describe('Known zoom levels (calibration points)', function() {
        
        it('should return exact HFOV at 1x zoom', function() {
            const hfov = interpolateFov(1.0, true);
            expect(hfov).to.equal(81.0);
        });
        
        it('should return exact VFOV at 1x zoom', function() {
            const vfov = interpolateFov(1.0, false);
            expect(vfov).to.equal(52.0);
        });
        
        it('should return exact HFOV at 5x zoom (A8mini max)', function() {
            const hfov = interpolateFov(5.0, true);
            expect(hfov).to.equal(16.2);
        });
        
        it('should return exact VFOV at 5x zoom (A8mini max)', function() {
            const vfov = interpolateFov(5.0, false);
            expect(vfov).to.equal(10.4);
        });
    });
    
    describe('Interpolation between calibration points', function() {
        
        it('should interpolate HFOV at 2.5x zoom (midpoint)', function() {
            // Linear interpolation: 81 + (2.5-1)/(5-1) * (16.2-81) = 81 + 0.375 * (-64.8) = 56.7
            const hfov = interpolateFov(2.5, true);
            const expected = 81.0 + (2.5 - 1.0) / (5.0 - 1.0) * (16.2 - 81.0);
            expect(hfov).to.be.closeTo(expected, 0.001);
            expect(hfov).to.be.closeTo(56.7, 0.1);
        });
        
        it('should interpolate VFOV at 2.5x zoom (midpoint)', function() {
            // Linear interpolation: 52 + (2.5-1)/(5-1) * (10.4-52) = 52 + 0.375 * (-41.6) = 36.4
            const vfov = interpolateFov(2.5, false);
            const expected = 52.0 + (2.5 - 1.0) / (5.0 - 1.0) * (10.4 - 52.0);
            expect(vfov).to.be.closeTo(expected, 0.001);
            expect(vfov).to.be.closeTo(36.4, 0.1);
        });
        
        it('should interpolate HFOV at 3x zoom', function() {
            // Linear interpolation: 81 + (3-1)/(5-1) * (16.2-81) = 81 + 0.5 * (-64.8) = 48.6
            const hfov = interpolateFov(3.0, true);
            const expected = 81.0 + (3.0 - 1.0) / (5.0 - 1.0) * (16.2 - 81.0);
            expect(hfov).to.be.closeTo(expected, 0.001);
            expect(hfov).to.be.closeTo(48.6, 0.1);
        });
        
        it('should interpolate VFOV at 3x zoom', function() {
            // Linear interpolation: 52 + (3-1)/(5-1) * (10.4-52) = 52 + 0.5 * (-41.6) = 31.2
            const vfov = interpolateFov(3.0, false);
            const expected = 52.0 + (3.0 - 1.0) / (5.0 - 1.0) * (10.4 - 52.0);
            expect(vfov).to.be.closeTo(expected, 0.001);
            expect(vfov).to.be.closeTo(31.2, 0.1);
        });
        
        it('should interpolate HFOV at 4x zoom', function() {
            // Linear interpolation: 81 + (4-1)/(5-1) * (16.2-81) = 81 + 0.75 * (-64.8) = 32.4
            const hfov = interpolateFov(4.0, true);
            const expected = 81.0 + (4.0 - 1.0) / (5.0 - 1.0) * (16.2 - 81.0);
            expect(hfov).to.be.closeTo(expected, 0.001);
            expect(hfov).to.be.closeTo(32.4, 0.1);
        });
    });
    
    describe('Edge cases', function() {
        
        it('should clamp to 1x FOV for zoom < 1', function() {
            // Zoom below minimum should return the lowest calibration point
            const hfov = interpolateFov(0.5, true);
            expect(hfov).to.equal(81.0);
            
            const vfov = interpolateFov(0.5, false);
            expect(vfov).to.equal(52.0);
        });
        
        it('should clamp to 5x FOV for zoom > 5 (A8mini max)', function() {
            // Zoom above maximum should return the highest calibration point
            const hfov = interpolateFov(10.0, true);
            expect(hfov).to.equal(16.2);
            
            const vfov = interpolateFov(10.0, false);
            expect(vfov).to.equal(10.4);
        });
        
        it('should handle empty FOV table with defaults', function() {
            const hfov = interpolateFov(2.0, true, []);
            expect(hfov).to.equal(81.0);
            
            const vfov = interpolateFov(2.0, false, []);
            expect(vfov).to.equal(52.0);
        });
        
        it('should handle single-point FOV table', function() {
            const singlePointTable = [{ zoom: 1.0, hfov: 90.0, vfov: 60.0 }];
            
            // Any zoom should return the single point's values
            expect(interpolateFov(1.0, true, singlePointTable)).to.equal(90.0);
            expect(interpolateFov(2.0, true, singlePointTable)).to.equal(90.0);
            expect(interpolateFov(5.0, true, singlePointTable)).to.equal(90.0);
        });
    });
    
    describe('FOV decreases with zoom (property)', function() {
        
        it('should have FOV decrease as zoom increases', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 1.0, max: 4.9, noNaN: true }),  // zoom1
                    fc.float({ min: 0.1, max: 1.0, noNaN: true }),  // delta (zoom2 = zoom1 + delta)
                    function(zoom1, delta) {
                        const zoom2 = zoom1 + delta;
                        
                        // Higher zoom should have smaller FOV
                        const hfov1 = interpolateFov(zoom1, true);
                        const hfov2 = interpolateFov(zoom2, true);
                        
                        expect(hfov2).to.be.at.most(hfov1);
                        
                        const vfov1 = interpolateFov(zoom1, false);
                        const vfov2 = interpolateFov(zoom2, false);
                        
                        expect(vfov2).to.be.at.most(vfov1);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});

// ==================== Pixel to Angle Mapping Unit Tests ====================

/**
 * Pixel to Angle Mapping Unit Tests
 * 
 * Tests for converting pixel offsets to angle errors.
 * 
 * Requirements: 3.1
 */
describe('SoftwareAITracker Pixel to Angle Mapping', function() {
    
    const FRAME_WIDTH = 1920;
    const FRAME_HEIGHT = 1080;
    
    describe('Center position (zero offset)', function() {
        
        it('should return zero angle error for center position', function() {
            const result = calculateAngleError(0, 0, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            expect(result.yawError).to.equal(0);
            expect(result.pitchError).to.equal(0);
        });
        
        it('should return zero angle error for center at any zoom', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 1.0, max: 5.0, noNaN: true }),
                    function(zoom) {
                        const result = calculateAngleError(0, 0, FRAME_WIDTH, FRAME_HEIGHT, zoom);
                        expect(result.yawError).to.equal(0);
                        expect(result.pitchError).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
    
    describe('Edge positions (maximum offset)', function() {
        
        it('should return half HFOV for right edge at 1x zoom', function() {
            // Right edge: pixelOffsetX = FRAME_WIDTH/2 = 960
            const result = calculateAngleError(960, 0, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            // ex = 960 / 960 = 1.0, yawError = 1.0 * 81 / 2 = 40.5
            expect(result.yawError).to.be.closeTo(40.5, 0.1);
            expect(result.pitchError).to.equal(0);
        });
        
        it('should return half VFOV for bottom edge at 1x zoom', function() {
            // Bottom edge: pixelOffsetY = FRAME_HEIGHT/2 = 540
            const result = calculateAngleError(0, 540, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            // ey = 540 / 540 = 1.0, pitchError = 1.0 * 52 / 2 = 26
            expect(result.yawError).to.equal(0);
            expect(result.pitchError).to.be.closeTo(26.0, 0.1);
        });
        
        it('should return negative half HFOV for left edge at 1x zoom', function() {
            // Left edge: pixelOffsetX = -FRAME_WIDTH/2 = -960
            const result = calculateAngleError(-960, 0, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            // ex = -960 / 960 = -1.0, yawError = -1.0 * 81 / 2 = -40.5
            expect(result.yawError).to.be.closeTo(-40.5, 0.1);
            expect(result.pitchError).to.equal(0);
        });
        
        it('should return negative half VFOV for top edge at 1x zoom', function() {
            // Top edge: pixelOffsetY = -FRAME_HEIGHT/2 = -540
            const result = calculateAngleError(0, -540, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            // ey = -540 / 540 = -1.0, pitchError = -1.0 * 52 / 2 = -26
            expect(result.yawError).to.equal(0);
            expect(result.pitchError).to.be.closeTo(-26.0, 0.1);
        });
    });
    
    describe('Zoom affects angle error', function() {
        
        it('should have smaller angle error at higher zoom for same pixel offset', function() {
            const pixelOffset = 480;  // Quarter of frame width
            
            const result1x = calculateAngleError(pixelOffset, 0, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            const result5x = calculateAngleError(pixelOffset, 0, FRAME_WIDTH, FRAME_HEIGHT, 5.0);
            
            // At 5x zoom, FOV is smaller, so same pixel offset = smaller angle
            expect(Math.abs(result5x.yawError)).to.be.lessThan(Math.abs(result1x.yawError));
        });
        
        it('should scale angle error proportionally with FOV', function() {
            const pixelOffset = 480;  // Quarter of frame width
            
            const result1x = calculateAngleError(pixelOffset, 0, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            const result5x = calculateAngleError(pixelOffset, 0, FRAME_WIDTH, FRAME_HEIGHT, 5.0);
            
            // Ratio of angle errors should equal ratio of FOVs
            const fov1x = interpolateFov(1.0, true);
            const fov5x = interpolateFov(5.0, true);
            
            const expectedRatio = fov5x / fov1x;
            const actualRatio = result5x.yawError / result1x.yawError;
            
            expect(actualRatio).to.be.closeTo(expectedRatio, 0.01);
        });
    });
    
    describe('Invalid inputs', function() {
        
        it('should return zero for zero frame dimensions', function() {
            const result = calculateAngleError(100, 100, 0, 0, 1.0);
            expect(result.yawError).to.equal(0);
            expect(result.pitchError).to.equal(0);
        });
        
        it('should return zero for negative frame dimensions', function() {
            const result = calculateAngleError(100, 100, -1920, -1080, 1.0);
            expect(result.yawError).to.equal(0);
            expect(result.pitchError).to.equal(0);
        });
        
        it('should clamp extreme pixel offsets to frame bounds', function() {
            // Offset way beyond frame edge
            const result = calculateAngleError(5000, 5000, FRAME_WIDTH, FRAME_HEIGHT, 1.0);
            
            // Should be clamped to max (half FOV)
            expect(result.yawError).to.be.closeTo(40.5, 0.1);  // 81/2
            expect(result.pitchError).to.be.closeTo(26.0, 0.1);  // 52/2
        });
    });
    
    describe('Angle error bounded property', function() {
        
        it('should always produce angle errors within half FOV bounds', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -2000, max: 2000, noNaN: true }),  // pixelOffsetX
                    fc.float({ min: -2000, max: 2000, noNaN: true }),  // pixelOffsetY
                    fc.float({ min: 1.0, max: 5.0, noNaN: true }),     // zoom
                    function(pixelOffsetX, pixelOffsetY, zoom) {
                        const result = calculateAngleError(pixelOffsetX, pixelOffsetY, FRAME_WIDTH, FRAME_HEIGHT, zoom);
                        
                        const hfov = interpolateFov(zoom, true);
                        const vfov = interpolateFov(zoom, false);
                        
                        // Angle errors should be bounded by half FOV
                        expect(Math.abs(result.yawError)).to.be.at.most(hfov / 2 + 0.001);
                        expect(Math.abs(result.pitchError)).to.be.at.most(vfov / 2 + 0.001);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});


// ==================== Gimbal Control Logic Tests ====================

/**
 * Gimbal Control Constants (mirroring C++ implementation)
 */
const DEFAULT_DEAD_ZONE_PX = 50;
const DEFAULT_SLEW_RATE = 3.0;  // degrees per frame
const DEFAULT_SMOOTH_ALPHA = 0.7;
const DEFAULT_KP_YAW = 0.8;
const DEFAULT_KP_PITCH = 0.8;

// Gimbal limits (A8mini: Yaw ±135°, Pitch -90°~+25°)
const MIN_YAW = -135.0;
const MAX_YAW = 135.0;
const MIN_PITCH = -90.0;
const MAX_PITCH = 25.0;
const SOFT_MARGIN = 5.0;

/**
 * Check if target center is in dead zone
 * Mirrors SoftwareAITracker::isInDeadZone
 * 
 * Requirements: 3.3 - 死区检测
 * 
 * @param {Object} targetCenter - Target center {x, y}
 * @param {Object} frameSize - Frame size {width, height}
 * @param {number} deadZonePx - Dead zone in pixels
 * @returns {boolean} True if in dead zone
 */
function isInDeadZone(targetCenter, frameSize, deadZonePx = DEFAULT_DEAD_ZONE_PX) {
    const frameCenterX = frameSize.width / 2.0;
    const frameCenterY = frameSize.height / 2.0;
    
    const dx = Math.abs(targetCenter.x - frameCenterX);
    const dy = Math.abs(targetCenter.y - frameCenterY);
    
    return dx <= deadZonePx && dy <= deadZonePx;
}

/**
 * Apply angle limits with soft margin
 * Mirrors SoftwareAITracker::applyAngleLimits
 * 
 * Requirements: 3.4 - 角度限位和软边界
 * 
 * @param {number} yaw - Input yaw angle
 * @param {number} pitch - Input pitch angle
 * @param {Object} limits - Angle limits {minYaw, maxYaw, minPitch, maxPitch, softMargin}
 * @returns {Object} { yaw, pitch, limitStatus }
 */
function applyAngleLimits(yaw, pitch, limits = {
    minYaw: MIN_YAW,
    maxYaw: MAX_YAW,
    minPitch: MIN_PITCH,
    maxPitch: MAX_PITCH,
    softMargin: SOFT_MARGIN
}) {
    const effectiveMinYaw = limits.minYaw + limits.softMargin;
    const effectiveMaxYaw = limits.maxYaw - limits.softMargin;
    const effectiveMinPitch = limits.minPitch + limits.softMargin;
    const effectiveMaxPitch = limits.maxPitch - limits.softMargin;
    
    const limitStatus = {
        yawAtMin: false,
        yawAtMax: false,
        pitchAtMin: false,
        pitchAtMax: false
    };
    
    let clampedYaw = yaw;
    let clampedPitch = pitch;
    
    // Check and clamp yaw
    if (yaw < effectiveMinYaw) {
        clampedYaw = effectiveMinYaw;
        limitStatus.yawAtMin = true;
    } else if (yaw > effectiveMaxYaw) {
        clampedYaw = effectiveMaxYaw;
        limitStatus.yawAtMax = true;
    }
    
    // Check and clamp pitch
    if (pitch < effectiveMinPitch) {
        clampedPitch = effectiveMinPitch;
        limitStatus.pitchAtMin = true;
    } else if (pitch > effectiveMaxPitch) {
        clampedPitch = effectiveMaxPitch;
        limitStatus.pitchAtMax = true;
    }
    
    limitStatus.isLimited = () => 
        limitStatus.yawAtMin || limitStatus.yawAtMax || 
        limitStatus.pitchAtMin || limitStatus.pitchAtMax;
    
    return { yaw: clampedYaw, pitch: clampedPitch, limitStatus };
}

/**
 * Apply slew rate limiting
 * Mirrors the slew rate limiting in SoftwareAITracker::calculateAndSendGimbalCommand
 * 
 * Requirements: 3.5 - 限速
 * 
 * @param {number} targetAngle - Desired target angle
 * @param {number} prevAngle - Previous frame's angle
 * @param {number} slewRate - Maximum change per frame in degrees
 * @returns {number} Rate-limited angle
 */
function applySlewRateLimit(targetAngle, prevAngle, slewRate = DEFAULT_SLEW_RATE) {
    const minAngle = prevAngle - slewRate;
    const maxAngle = prevAngle + slewRate;
    return Math.max(minAngle, Math.min(maxAngle, targetAngle));
}

/**
 * Simulates the gimbal control calculation
 * Mirrors SoftwareAITracker::calculateAndSendGimbalCommand
 * 
 * @param {Object} targetBox - Target bounding box {x, y, width, height}
 * @param {Object} frameSize - Frame size {width, height}
 * @param {Object} currentState - Current gimbal state {yawCur, pitchCur, yawPrev, pitchPrev, zoom}
 * @param {Object} config - Control configuration
 * @returns {Object} { yawSet, pitchSet, inDeadZone, limitStatus }
 */
function calculateGimbalCommand(targetBox, frameSize, currentState, config = {}) {
    const deadZonePx = config.deadZonePx || DEFAULT_DEAD_ZONE_PX;
    const slewRate = config.slewRate || DEFAULT_SLEW_RATE;
    const smoothAlpha = config.smoothAlpha || DEFAULT_SMOOTH_ALPHA;
    const kpYaw = config.kpYaw || DEFAULT_KP_YAW;
    const kpPitch = config.kpPitch || DEFAULT_KP_PITCH;
    
    // Calculate target center
    const targetCenter = {
        x: targetBox.x + targetBox.width / 2,
        y: targetBox.y + targetBox.height / 2
    };
    
    // Check dead zone
    if (isInDeadZone(targetCenter, frameSize, deadZonePx)) {
        return {
            yawSet: currentState.yawPrev,
            pitchSet: currentState.pitchPrev,
            inDeadZone: true,
            limitStatus: { isLimited: () => false }
        };
    }
    
    // Calculate pixel offset
    const frameCenterX = frameSize.width / 2.0;
    const frameCenterY = frameSize.height / 2.0;
    const offsetX = targetCenter.x - frameCenterX;
    const offsetY = targetCenter.y - frameCenterY;
    
    // Normalize to [-1, 1]
    const ex = offsetX / frameCenterX;
    const ey = offsetY / frameCenterY;
    
    // Get FOV for current zoom
    const hfov = interpolateFov(currentState.zoom || 1.0, true);
    const vfov = interpolateFov(currentState.zoom || 1.0, false);
    
    // Calculate angle error
    const errYaw = ex * hfov / 2.0;
    const errPitch = ey * vfov / 2.0;
    
    // Proportional control - calculate target angle
    let yawSet = currentState.yawCur + kpYaw * errYaw;
    let pitchSet = currentState.pitchCur + kpPitch * errPitch;
    
    // Apply slew rate limiting
    yawSet = applySlewRateLimit(yawSet, currentState.yawPrev, slewRate);
    pitchSet = applySlewRateLimit(pitchSet, currentState.pitchPrev, slewRate);
    
    // Apply exponential smoothing
    yawSet = smoothAlpha * yawSet + (1.0 - smoothAlpha) * currentState.yawPrev;
    pitchSet = smoothAlpha * pitchSet + (1.0 - smoothAlpha) * currentState.pitchPrev;
    
    // Apply angle limits with soft margin
    const limited = applyAngleLimits(yawSet, pitchSet);
    
    return {
        yawSet: limited.yaw,
        pitchSet: limited.pitch,
        inDeadZone: false,
        limitStatus: limited.limitStatus
    };
}

// ==================== Property 4: Dead Zone Tests ====================

describe('SoftwareAITracker Dead Zone Detection', function() {
    
    /**
     * **Feature: software-region-tracking, Property 4: 死区停止云台移动**
     * **Validates: Requirements 3.3**
     * 
     * For any target position within the dead zone (50 pixels from center),
     * the gimbal control output should maintain the previous target angle.
     */
    describe('Property 4: Dead zone stops gimbal movement', function() {
        
        const FRAME_WIDTH = 1920;
        const FRAME_HEIGHT = 1080;
        const frameSize = { width: FRAME_WIDTH, height: FRAME_HEIGHT };
        const frameCenterX = FRAME_WIDTH / 2;
        const frameCenterY = FRAME_HEIGHT / 2;
        
        it('should detect target in dead zone when within 50px of center', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate offsets within dead zone (-50 to 50)
                    fc.float({ min: -50, max: 50, noNaN: true }),
                    fc.float({ min: -50, max: 50, noNaN: true }),
                    function(offsetX, offsetY) {
                        const targetCenter = {
                            x: frameCenterX + offsetX,
                            y: frameCenterY + offsetY
                        };
                        
                        expect(isInDeadZone(targetCenter, frameSize, 50)).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should NOT detect target in dead zone when outside 50px of center', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate offsets outside dead zone (51 to 500)
                    fc.float({ min: 51, max: 500, noNaN: true }),
                    fc.float({ min: -500, max: 500, noNaN: true }),
                    function(offsetX, offsetY) {
                        const targetCenter = {
                            x: frameCenterX + offsetX,
                            y: frameCenterY + offsetY
                        };
                        
                        // At least one axis is outside dead zone
                        expect(isInDeadZone(targetCenter, frameSize, 50)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should maintain previous angle when target is in dead zone', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate offsets within dead zone
                    fc.float({ min: -49, max: 49, noNaN: true }),
                    fc.float({ min: -49, max: 49, noNaN: true }),
                    // Generate previous angles
                    fc.float({ min: -130, max: 130, noNaN: true }),
                    fc.float({ min: -85, max: 20, noNaN: true }),
                    function(offsetX, offsetY, prevYaw, prevPitch) {
                        // Create target box centered within dead zone
                        const targetBox = {
                            x: frameCenterX + offsetX - 25,
                            y: frameCenterY + offsetY - 25,
                            width: 50,
                            height: 50
                        };
                        
                        const currentState = {
                            yawCur: prevYaw,
                            pitchCur: prevPitch,
                            yawPrev: prevYaw,
                            pitchPrev: prevPitch,
                            zoom: 1.0
                        };
                        
                        const result = calculateGimbalCommand(targetBox, frameSize, currentState);
                        
                        // Should be in dead zone
                        expect(result.inDeadZone).to.be.true;
                        
                        // Angles should be unchanged from previous
                        expect(result.yawSet).to.equal(prevYaw);
                        expect(result.pitchSet).to.equal(prevPitch);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should generate gimbal commands when target is outside dead zone', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate offsets outside dead zone
                    fc.float({ min: 100, max: 400, noNaN: true }),
                    fc.float({ min: 100, max: 300, noNaN: true }),
                    function(offsetX, offsetY) {
                        // Create target box outside dead zone
                        const targetBox = {
                            x: frameCenterX + offsetX - 25,
                            y: frameCenterY + offsetY - 25,
                            width: 50,
                            height: 50
                        };
                        
                        const currentState = {
                            yawCur: 0,
                            pitchCur: 0,
                            yawPrev: 0,
                            pitchPrev: 0,
                            zoom: 1.0
                        };
                        
                        const result = calculateGimbalCommand(targetBox, frameSize, currentState);
                        
                        // Should NOT be in dead zone
                        expect(result.inDeadZone).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle edge case: exactly at dead zone boundary', function() {
            // Target exactly at 50px from center (on boundary)
            const targetCenter = {
                x: frameCenterX + 50,
                y: frameCenterY
            };
            
            // Should be considered IN dead zone (boundary inclusive)
            expect(isInDeadZone(targetCenter, frameSize, 50)).to.be.true;
        });
        
        it('should handle edge case: just outside dead zone boundary', function() {
            // Target at 50.1px from center (just outside)
            const targetCenter = {
                x: frameCenterX + 50.1,
                y: frameCenterY
            };
            
            // Should be considered OUTSIDE dead zone
            expect(isInDeadZone(targetCenter, frameSize, 50)).to.be.false;
        });
    });
});

// ==================== Property 3: Target Angle Bounded Tests ====================

describe('SoftwareAITracker Target Angle Bounds', function() {
    
    /**
     * **Feature: software-region-tracking, Property 3: 目标角度有界**
     * **Validates: Requirements 3.2, 3.4**
     * 
     * For any pixel offset and zoom level, the calculated target angle should be
     * within the gimbal limits (Yaw: ±135°, Pitch: -90°~+25°) minus soft margin.
     */
    describe('Property 3: Target angle is bounded', function() {
        
        const FRAME_WIDTH = 1920;
        const FRAME_HEIGHT = 1080;
        const frameSize = { width: FRAME_WIDTH, height: FRAME_HEIGHT };
        
        // Effective limits after soft margin
        const EFFECTIVE_MIN_YAW = MIN_YAW + SOFT_MARGIN;  // -130
        const EFFECTIVE_MAX_YAW = MAX_YAW - SOFT_MARGIN;  // 130
        const EFFECTIVE_MIN_PITCH = MIN_PITCH + SOFT_MARGIN;  // -85
        const EFFECTIVE_MAX_PITCH = MAX_PITCH - SOFT_MARGIN;  // 20
        
        it('should clamp yaw to effective limits', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate any yaw angle
                    fc.float({ min: -200, max: 200, noNaN: true }),
                    fc.float({ min: -150, max: 100, noNaN: true }),
                    function(yaw, pitch) {
                        const result = applyAngleLimits(yaw, pitch);
                        
                        // Yaw should be within effective limits
                        expect(result.yaw).to.be.at.least(EFFECTIVE_MIN_YAW);
                        expect(result.yaw).to.be.at.most(EFFECTIVE_MAX_YAW);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clamp pitch to effective limits', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -200, max: 200, noNaN: true }),
                    fc.float({ min: -150, max: 100, noNaN: true }),
                    function(yaw, pitch) {
                        const result = applyAngleLimits(yaw, pitch);
                        
                        // Pitch should be within effective limits
                        expect(result.pitch).to.be.at.least(EFFECTIVE_MIN_PITCH);
                        expect(result.pitch).to.be.at.most(EFFECTIVE_MAX_PITCH);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should set limit flags when clamping occurs', function() {
            // Test yaw at min
            let result = applyAngleLimits(-150, 0);
            expect(result.limitStatus.yawAtMin).to.be.true;
            expect(result.yaw).to.equal(EFFECTIVE_MIN_YAW);
            
            // Test yaw at max
            result = applyAngleLimits(150, 0);
            expect(result.limitStatus.yawAtMax).to.be.true;
            expect(result.yaw).to.equal(EFFECTIVE_MAX_YAW);
            
            // Test pitch at min
            result = applyAngleLimits(0, -100);
            expect(result.limitStatus.pitchAtMin).to.be.true;
            expect(result.pitch).to.equal(EFFECTIVE_MIN_PITCH);
            
            // Test pitch at max
            result = applyAngleLimits(0, 50);
            expect(result.limitStatus.pitchAtMax).to.be.true;
            expect(result.pitch).to.equal(EFFECTIVE_MAX_PITCH);
        });
        
        it('should preserve angles within effective limits', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate angles within effective limits
                    fc.float({ min: EFFECTIVE_MIN_YAW, max: EFFECTIVE_MAX_YAW, noNaN: true }),
                    fc.float({ min: EFFECTIVE_MIN_PITCH, max: EFFECTIVE_MAX_PITCH, noNaN: true }),
                    function(yaw, pitch) {
                        const result = applyAngleLimits(yaw, pitch);
                        
                        // Angles should be unchanged
                        expect(result.yaw).to.be.closeTo(yaw, 0.001);
                        expect(result.pitch).to.be.closeTo(pitch, 0.001);
                        
                        // No limits should be hit
                        expect(result.limitStatus.isLimited()).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should bound calculated angles for any pixel offset and zoom', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate random target position
                    fc.float({ min: 0, max: FRAME_WIDTH, noNaN: true }),
                    fc.float({ min: 0, max: FRAME_HEIGHT, noNaN: true }),
                    // Generate random current angles
                    fc.float({ min: -130, max: 130, noNaN: true }),
                    fc.float({ min: -85, max: 20, noNaN: true }),
                    // Generate random zoom (A8mini: 1x to 5x)
                    fc.float({ min: 1.0, max: 5.0, noNaN: true }),
                    function(targetX, targetY, currentYaw, currentPitch, zoom) {
                        const targetBox = {
                            x: targetX - 25,
                            y: targetY - 25,
                            width: 50,
                            height: 50
                        };
                        
                        const currentState = {
                            yawCur: currentYaw,
                            pitchCur: currentPitch,
                            yawPrev: currentYaw,
                            pitchPrev: currentPitch,
                            zoom: zoom
                        };
                        
                        const result = calculateGimbalCommand(targetBox, frameSize, currentState);
                        
                        // Output angles should always be within effective limits
                        expect(result.yawSet).to.be.at.least(EFFECTIVE_MIN_YAW - 0.001);
                        expect(result.yawSet).to.be.at.most(EFFECTIVE_MAX_YAW + 0.001);
                        expect(result.pitchSet).to.be.at.least(EFFECTIVE_MIN_PITCH - 0.001);
                        expect(result.pitchSet).to.be.at.most(EFFECTIVE_MAX_PITCH + 0.001);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});

// ==================== Property 7: Slew Rate Limiting Tests ====================

describe('SoftwareAITracker Slew Rate Limiting', function() {
    
    /**
     * **Feature: software-region-tracking, Property 7: 限速限制角度变化**
     * **Validates: Requirements 3.5**
     * 
     * For any two consecutive frames, the change in target angle should not
     * exceed slewRateDegPerFrame (default 3°).
     */
    describe('Property 7: Slew rate limits angle change', function() {
        
        const FRAME_WIDTH = 1920;
        const FRAME_HEIGHT = 1080;
        const frameSize = { width: FRAME_WIDTH, height: FRAME_HEIGHT };
        
        it('should limit angle change to slew rate', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate target angle
                    fc.float({ min: -180, max: 180, noNaN: true }),
                    // Generate previous angle
                    fc.float({ min: -130, max: 130, noNaN: true }),
                    function(targetAngle, prevAngle) {
                        const result = applySlewRateLimit(targetAngle, prevAngle, DEFAULT_SLEW_RATE);
                        
                        // Change should not exceed slew rate
                        const change = Math.abs(result - prevAngle);
                        expect(change).to.be.at.most(DEFAULT_SLEW_RATE + 0.001);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should preserve angle when change is within slew rate', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate previous angle
                    fc.float({ min: -130, max: 130, noNaN: true }),
                    // Generate small change within slew rate
                    fc.float({ min: -3, max: 3, noNaN: true }),
                    function(prevAngle, change) {
                        const targetAngle = prevAngle + change;
                        const result = applySlewRateLimit(targetAngle, prevAngle, DEFAULT_SLEW_RATE);
                        
                        // Should be unchanged (within tolerance)
                        expect(result).to.be.closeTo(targetAngle, 0.001);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clamp large positive changes to +slew rate', function() {
            const prevAngle = 0;
            const targetAngle = 50;  // Large positive change
            
            const result = applySlewRateLimit(targetAngle, prevAngle, DEFAULT_SLEW_RATE);
            
            expect(result).to.equal(prevAngle + DEFAULT_SLEW_RATE);
        });
        
        it('should clamp large negative changes to -slew rate', function() {
            const prevAngle = 0;
            const targetAngle = -50;  // Large negative change
            
            const result = applySlewRateLimit(targetAngle, prevAngle, DEFAULT_SLEW_RATE);
            
            expect(result).to.equal(prevAngle - DEFAULT_SLEW_RATE);
        });
        
        it('should limit angle change in full gimbal command calculation', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate target position far from center (to create large angle change)
                    fc.float({ min: 100, max: FRAME_WIDTH - 100, noNaN: true }),
                    fc.float({ min: 100, max: FRAME_HEIGHT - 100, noNaN: true }),
                    // Generate previous angles
                    fc.float({ min: -100, max: 100, noNaN: true }),
                    fc.float({ min: -70, max: 15, noNaN: true }),
                    function(targetX, targetY, prevYaw, prevPitch) {
                        const targetBox = {
                            x: targetX - 25,
                            y: targetY - 25,
                            width: 50,
                            height: 50
                        };
                        
                        const currentState = {
                            yawCur: prevYaw,
                            pitchCur: prevPitch,
                            yawPrev: prevYaw,
                            pitchPrev: prevPitch,
                            zoom: 1.0
                        };
                        
                        const result = calculateGimbalCommand(targetBox, frameSize, currentState);
                        
                        if (!result.inDeadZone) {
                            // Calculate raw change before smoothing
                            // After slew rate limiting and smoothing, the change should still be bounded
                            // The smoothing factor (0.7) means max change is 0.7 * slewRate + 0.3 * 0 = 0.7 * 3 = 2.1
                            // But we also need to account for the smoothing with previous value
                            // Actual max change = smoothAlpha * slewRate = 0.7 * 3 = 2.1
                            const yawChange = Math.abs(result.yawSet - prevYaw);
                            const pitchChange = Math.abs(result.pitchSet - prevPitch);
                            
                            // With smoothing, max change is smoothAlpha * slewRate
                            const maxChange = DEFAULT_SMOOTH_ALPHA * DEFAULT_SLEW_RATE;
                            
                            expect(yawChange).to.be.at.most(maxChange + 0.001);
                            expect(pitchChange).to.be.at.most(maxChange + 0.001);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle consecutive frames with slew rate limiting', function() {
            // Simulate multiple consecutive frames with a target far from center
            const targetBox = {
                x: 1800 - 25,  // Far right
                y: 540 - 25,   // Center vertically
                width: 50,
                height: 50
            };
            
            let currentState = {
                yawCur: 0,
                pitchCur: 0,
                yawPrev: 0,
                pitchPrev: 0,
                zoom: 1.0
            };
            
            // Process 10 frames
            for (let i = 0; i < 10; i++) {
                const result = calculateGimbalCommand(targetBox, frameSize, currentState);
                
                // Check slew rate is respected
                const yawChange = Math.abs(result.yawSet - currentState.yawPrev);
                const pitchChange = Math.abs(result.pitchSet - currentState.pitchPrev);
                
                // With smoothing, max change is smoothAlpha * slewRate
                const maxChange = DEFAULT_SMOOTH_ALPHA * DEFAULT_SLEW_RATE;
                
                expect(yawChange).to.be.at.most(maxChange + 0.001);
                expect(pitchChange).to.be.at.most(maxChange + 0.001);
                
                // Update state for next frame
                currentState = {
                    yawCur: result.yawSet,
                    pitchCur: result.pitchSet,
                    yawPrev: result.yawSet,
                    pitchPrev: result.pitchSet,
                    zoom: 1.0
                };
            }
        });
    });
});


// ==================== ACK Timeout Fallback State Machine ====================

/**
 * Tracking state enum (mirroring C++ AITrackingState)
 * Note: Redefined here as it's needed for the ACK timeout state machine
 */
const AITrackingStateForAck = {
    Idle: 0,
    Recognizing: 1,
    Tracking: 2,
    TrackingLost: 3,
    TrackingFailed: 4
};

/**
 * Gimbal Control Mode enum (mirroring C++ GimbalControlMode)
 */
const GimbalControlMode = {
    AnglePreferred: 0,      // 角度控制优先（0x0E）
    VelocityFallback: 1,    // 已回退到速度控制（0x07）
    VelocityOnly: 2         // 仅速度控制
};

const DEFAULT_ACK_FAIL_FALLBACK_COUNT = 5;

/**
 * Simulates the ACK timeout fallback state machine.
 * This mirrors the C++ implementation's onAckTimeout and onAttitudeFeedback logic.
 * 
 * Requirements: 3.6 - ACK超时回退
 */
class AckTimeoutStateMachine {
    constructor(ackFailFallbackCount = DEFAULT_ACK_FAIL_FALLBACK_COUNT) {
        this.controlMode = GimbalControlMode.AnglePreferred;
        this.lostAckCount = 0;
        this.ackFailFallbackCount = ackFailFallbackCount;
        this.trackingState = AITrackingStateForAck.Idle;
        this.controlModeChangedEmitted = false;
        this.lastEmittedMode = null;
    }
    
    /**
     * Start tracking (mirrors startTracking)
     */
    startTracking() {
        this.trackingState = AITrackingStateForAck.Tracking;
        this.lostAckCount = 0;
        this.controlMode = GimbalControlMode.AnglePreferred;
        this.controlModeChangedEmitted = false;
        this.lastEmittedMode = null;
    }
    
    /**
     * Handle ACK timeout (mirrors onAckTimeout)
     * Requirements: 3.6 - 5次失败后切换到速度控制 (0x07)
     */
    onAckTimeout() {
        // Only count timeouts when actively tracking
        if (this.trackingState !== AITrackingStateForAck.Tracking) {
            return;
        }
        
        this.lostAckCount++;
        
        // Switch to velocity mode after threshold consecutive timeouts
        if (this.lostAckCount >= this.ackFailFallbackCount && 
            this.controlMode === GimbalControlMode.AnglePreferred) {
            this.switchToVelocityMode();
        }
    }
    
    /**
     * Handle attitude feedback (mirrors onAttitudeFeedback)
     * Requirements: 3.6 - ACK恢复时切换回角度控制
     */
    onAttitudeFeedback(pitch, yaw, roll) {
        // Reset ACK timeout counter on successful feedback
        this.lostAckCount = 0;
        
        // If we were in velocity fallback mode, switch back to angle mode
        if (this.controlMode === GimbalControlMode.VelocityFallback) {
            this.switchToAngleMode();
        }
    }
    
    /**
     * Switch to velocity fallback mode (mirrors switchToVelocityMode)
     */
    switchToVelocityMode() {
        this.controlMode = GimbalControlMode.VelocityFallback;
        this.controlModeChangedEmitted = true;
        this.lastEmittedMode = GimbalControlMode.VelocityFallback;
    }
    
    /**
     * Switch back to angle mode (mirrors switchToAngleMode)
     */
    switchToAngleMode() {
        this.controlMode = GimbalControlMode.AnglePreferred;
        this.lostAckCount = 0;
        this.controlModeChangedEmitted = true;
        this.lastEmittedMode = GimbalControlMode.AnglePreferred;
    }
    
    /**
     * Get current control mode
     */
    getControlMode() {
        return this.controlMode;
    }
    
    /**
     * Get lost ACK count
     */
    getLostAckCount() {
        return this.lostAckCount;
    }
    
    /**
     * Check if control mode changed signal was emitted
     */
    wasControlModeChangedEmitted() {
        return this.controlModeChangedEmitted;
    }
    
    /**
     * Get last emitted control mode
     */
    getLastEmittedMode() {
        return this.lastEmittedMode;
    }
}

// ==================== Property 8: ACK Timeout Fallback Tests ====================

describe('SoftwareAITracker ACK Timeout Fallback', function() {
    
    /**
     * **Feature: software-region-tracking, Property 8: ACK超时触发回退**
     * **Validates: Requirements 3.6**
     * 
     * For any sequence of ackFailFallbackCount (default 5) consecutive ACK timeouts,
     * the system should switch to velocity control mode.
     */
    describe('Property 8: ACK timeout triggers fallback', function() {
        
        it('should switch to VelocityFallback after exactly 5 consecutive ACK timeouts', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate number of consecutive timeouts (5 to 20)
                    fc.integer({ min: 5, max: 20 }),
                    function(numTimeouts) {
                        const stateMachine = new AckTimeoutStateMachine();
                        stateMachine.startTracking();
                        
                        // Verify initial state
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                        
                        // Simulate consecutive ACK timeouts
                        for (let i = 0; i < numTimeouts; i++) {
                            stateMachine.onAckTimeout();
                        }
                        
                        // Should be in VelocityFallback mode
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.VelocityFallback);
                        expect(stateMachine.wasControlModeChangedEmitted()).to.be.true;
                        expect(stateMachine.getLastEmittedMode()).to.equal(GimbalControlMode.VelocityFallback);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should NOT switch to VelocityFallback with fewer than 5 consecutive ACK timeouts', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate number of consecutive timeouts (1 to 4)
                    fc.integer({ min: 1, max: 4 }),
                    function(numTimeouts) {
                        const stateMachine = new AckTimeoutStateMachine();
                        stateMachine.startTracking();
                        
                        // Simulate consecutive ACK timeouts
                        for (let i = 0; i < numTimeouts; i++) {
                            stateMachine.onAckTimeout();
                        }
                        
                        // Should still be in AnglePreferred mode
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                        expect(stateMachine.getLostAckCount()).to.equal(numTimeouts);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should switch back to AnglePreferred when ACK is received after fallback', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate number of timeouts to trigger fallback (5 to 10)
                    fc.integer({ min: 5, max: 10 }),
                    // Generate random attitude values for feedback
                    fc.float({ min: -90, max: 25, noNaN: true }),  // pitch
                    fc.float({ min: -135, max: 135, noNaN: true }), // yaw
                    fc.float({ min: -10, max: 10, noNaN: true }),   // roll
                    function(numTimeouts, pitch, yaw, roll) {
                        const stateMachine = new AckTimeoutStateMachine();
                        stateMachine.startTracking();
                        
                        // Trigger fallback with timeouts
                        for (let i = 0; i < numTimeouts; i++) {
                            stateMachine.onAckTimeout();
                        }
                        
                        // Verify we're in fallback mode
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.VelocityFallback);
                        
                        // Receive ACK feedback
                        stateMachine.onAttitudeFeedback(pitch, yaw, roll);
                        
                        // Should switch back to AnglePreferred
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                        expect(stateMachine.getLostAckCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should reset timeout counter when ACK is received before fallback', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate number of timeouts before ACK (1 to 4)
                    fc.integer({ min: 1, max: 4 }),
                    // Generate number of timeouts after ACK (1 to 4)
                    fc.integer({ min: 1, max: 4 }),
                    function(timeoutsBefore, timeoutsAfter) {
                        const stateMachine = new AckTimeoutStateMachine();
                        stateMachine.startTracking();
                        
                        // Simulate timeouts before ACK
                        for (let i = 0; i < timeoutsBefore; i++) {
                            stateMachine.onAckTimeout();
                        }
                        
                        // Verify we're still in angle mode
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                        expect(stateMachine.getLostAckCount()).to.equal(timeoutsBefore);
                        
                        // Receive ACK (should reset counter)
                        stateMachine.onAttitudeFeedback(0, 0, 0);
                        
                        // Counter should be reset
                        expect(stateMachine.getLostAckCount()).to.equal(0);
                        
                        // Simulate timeouts after ACK
                        for (let i = 0; i < timeoutsAfter; i++) {
                            stateMachine.onAckTimeout();
                        }
                        
                        // Should still be in angle mode (not enough consecutive timeouts)
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                        expect(stateMachine.getLostAckCount()).to.equal(timeoutsAfter);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle interleaved timeout/ACK patterns without false fallback', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate a pattern of timeouts/ACKs that never has 5 consecutive timeouts
                    fc.array(
                        fc.record({
                            timeouts: fc.integer({ min: 0, max: 4 }),  // Max 4 consecutive timeouts
                            acks: fc.integer({ min: 1, max: 3 })      // At least 1 ACK to break the chain
                        }),
                        { minLength: 1, maxLength: 20 }
                    ),
                    function(pattern) {
                        const stateMachine = new AckTimeoutStateMachine();
                        stateMachine.startTracking();
                        
                        // Apply the pattern
                        for (const segment of pattern) {
                            // Apply timeouts
                            for (let i = 0; i < segment.timeouts; i++) {
                                stateMachine.onAckTimeout();
                            }
                            
                            // Apply ACKs (breaks the timeout chain)
                            for (let i = 0; i < segment.acks; i++) {
                                stateMachine.onAttitudeFeedback(0, 0, 0);
                            }
                        }
                        
                        // Should never reach VelocityFallback since we never have 5 consecutive timeouts
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should transition at exactly the 5th consecutive timeout', function() {
            const stateMachine = new AckTimeoutStateMachine();
            stateMachine.startTracking();
            
            // Process 4 timeouts - should still be in angle mode
            for (let i = 0; i < 4; i++) {
                stateMachine.onAckTimeout();
                expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                expect(stateMachine.getLostAckCount()).to.equal(i + 1);
            }
            
            // 5th timeout should trigger fallback
            stateMachine.onAckTimeout();
            expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.VelocityFallback);
            expect(stateMachine.wasControlModeChangedEmitted()).to.be.true;
        });
        
        it('should not process timeouts when not tracking', function() {
            const stateMachine = new AckTimeoutStateMachine();
            // Don't start tracking - stay in Idle
            
            // Process timeouts - should have no effect
            for (let i = 0; i < 10; i++) {
                stateMachine.onAckTimeout();
            }
            
            expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
            expect(stateMachine.getLostAckCount()).to.equal(0);
        });
        
        it('should support configurable fallback threshold', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate custom threshold (2 to 10)
                    fc.integer({ min: 2, max: 10 }),
                    function(threshold) {
                        const stateMachine = new AckTimeoutStateMachine(threshold);
                        stateMachine.startTracking();
                        
                        // Process threshold - 1 timeouts - should still be in angle mode
                        for (let i = 0; i < threshold - 1; i++) {
                            stateMachine.onAckTimeout();
                        }
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
                        
                        // One more timeout should trigger fallback
                        stateMachine.onAckTimeout();
                        expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.VelocityFallback);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should stay in VelocityFallback until ACK is received', function() {
            const stateMachine = new AckTimeoutStateMachine();
            stateMachine.startTracking();
            
            // Trigger fallback
            for (let i = 0; i < 5; i++) {
                stateMachine.onAckTimeout();
            }
            expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.VelocityFallback);
            
            // More timeouts should not change mode (already in fallback)
            for (let i = 0; i < 10; i++) {
                stateMachine.onAckTimeout();
            }
            expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.VelocityFallback);
            
            // Only ACK should restore angle mode
            stateMachine.onAttitudeFeedback(0, 0, 0);
            expect(stateMachine.getControlMode()).to.equal(GimbalControlMode.AnglePreferred);
        });
    });
});


// ==================== Stop Tracking State Machine ====================

/**
 * Tracking state enum for stop tracking tests (mirroring C++ AITrackingState)
 */
const AITrackingStateForStop = {
    Idle: 0,
    Recognizing: 1,
    Tracking: 2,
    TrackingLost: 3,
    TrackingFailed: 4
};

/**
 * Camera Control Mode enum (for testing mode restoration)
 */
const CameraControlMode = {
    Manual: 0,      // 手动控制模式
    Tracking: 1     // 跟踪控制模式
};

/**
 * Simulates the stop tracking and mode restoration state machine.
 * This mirrors the C++ implementation's stopTracking logic.
 * 
 * Requirements: 4.1, 4.2, 4.3
 */
class StopTrackingStateMachine {
    constructor() {
        this.trackingState = AITrackingStateForStop.Idle;
        this.cameraControlMode = CameraControlMode.Manual;
        this.trackingBox = null;
        this.gimbalStopped = false;
        this.trackerReleased = false;
        this.lostFrameCount = 0;
        this.lostAckCount = 0;
        this.controlMode = GimbalControlMode.AnglePreferred;
    }
    
    /**
     * Start tracking (mirrors startTracking)
     * @param {Object} bbox - Bounding box {x, y, width, height}
     */
    startTracking(bbox) {
        // Requirements: 4.4 - If already tracking, stop current tracking first
        if (this.trackingState === AITrackingStateForStop.Tracking || 
            this.trackingState === AITrackingStateForStop.Recognizing) {
            this.stopTrackingInternal();
        }
        
        // Validate bbox
        if (!bbox || bbox.width < 20 || bbox.height < 20) {
            return false;
        }
        
        this.trackingState = AITrackingStateForStop.Tracking;
        this.cameraControlMode = CameraControlMode.Tracking;
        this.trackingBox = { ...bbox };
        this.gimbalStopped = false;
        this.trackerReleased = false;
        this.lostFrameCount = 0;
        this.lostAckCount = 0;
        this.controlMode = GimbalControlMode.AnglePreferred;
        
        return true;
    }
    
    /**
     * Internal stop tracking (without mode restoration signal)
     */
    stopTrackingInternal() {
        // Release tracker resources
        this.trackerReleased = true;
        
        // Stop gimbal movement
        this.gimbalStopped = true;
        
        // Reset counters
        this.lostFrameCount = 0;
        this.lostAckCount = 0;
        
        // Reset control mode
        this.controlMode = GimbalControlMode.AnglePreferred;
    }
    
    /**
     * Stop tracking (mirrors stopTracking)
     * Requirements: 4.1, 4.2, 4.3
     */
    stopTracking() {
        // Requirements: 4.1 - 释放OpenCV跟踪器资源
        this.trackerReleased = true;
        
        // Requirements: 4.1 - 重置状态为Idle
        this.trackingState = AITrackingStateForStop.Idle;
        
        // Requirements: 4.3 - 清除跟踪覆盖层
        this.trackingBox = null;
        
        // Reset counters
        this.lostFrameCount = 0;
        this.lostAckCount = 0;
        
        // Reset control mode
        this.controlMode = GimbalControlMode.AnglePreferred;
        
        // Requirements: 4.1 - 停止云台移动
        this.gimbalStopped = true;
        
        // Requirements: 4.2 - 将相机控制模式切换回Manual
        this.cameraControlMode = CameraControlMode.Manual;
        
        return true;
    }
    
    /**
     * Get tracking state
     */
    getTrackingState() {
        return this.trackingState;
    }
    
    /**
     * Get camera control mode
     */
    getCameraControlMode() {
        return this.cameraControlMode;
    }
    
    /**
     * Check if tracker was released
     */
    wasTrackerReleased() {
        return this.trackerReleased;
    }
    
    /**
     * Check if gimbal was stopped
     */
    wasGimbalStopped() {
        return this.gimbalStopped;
    }
    
    /**
     * Get tracking box
     */
    getTrackingBox() {
        return this.trackingBox;
    }
    
    /**
     * Check if tracking
     */
    isTracking() {
        return this.trackingState === AITrackingStateForStop.Tracking || 
               this.trackingState === AITrackingStateForStop.Recognizing;
    }
}

// ==================== Property 6: Stop Tracking Restores Manual Mode Tests ====================

describe('SoftwareAITracker Stop Tracking', function() {
    
    /**
     * **Feature: software-region-tracking, Property 6: 停止跟踪恢复手动模式**
     * **Validates: Requirements 4.2**
     * 
     * For any active tracking session, calling stopTracking should result in
     * the camera control mode being set to Manual.
     */
    describe('Property 6: Stop tracking restores manual mode', function() {
        
        it('should restore Manual mode after stopping tracking', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate random valid bounding boxes
                    fc.float({ min: 0, max: 1800, noNaN: true }),   // x
                    fc.float({ min: 0, max: 960, noNaN: true }),    // y
                    fc.float({ min: 20, max: 200, noNaN: true }),   // width
                    fc.float({ min: 20, max: 200, noNaN: true }),   // height
                    function(x, y, width, height) {
                        const stateMachine = new StopTrackingStateMachine();
                        
                        // Start tracking
                        const bbox = { x, y, width, height };
                        const started = stateMachine.startTracking(bbox);
                        expect(started).to.be.true;
                        
                        // Verify tracking is active
                        expect(stateMachine.getTrackingState()).to.equal(AITrackingStateForStop.Tracking);
                        expect(stateMachine.getCameraControlMode()).to.equal(CameraControlMode.Tracking);
                        
                        // Stop tracking
                        const stopped = stateMachine.stopTracking();
                        expect(stopped).to.be.true;
                        
                        // Requirements: 4.2 - Camera control mode should be Manual
                        expect(stateMachine.getCameraControlMode()).to.equal(CameraControlMode.Manual);
                        
                        // Requirements: 4.1 - State should be Idle
                        expect(stateMachine.getTrackingState()).to.equal(AITrackingStateForStop.Idle);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should release tracker resources when stopping', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: 1800, noNaN: true }),
                    fc.float({ min: 0, max: 960, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    function(x, y, width, height) {
                        const stateMachine = new StopTrackingStateMachine();
                        
                        // Start tracking
                        const bbox = { x, y, width, height };
                        stateMachine.startTracking(bbox);
                        
                        // Stop tracking
                        stateMachine.stopTracking();
                        
                        // Requirements: 4.1 - Tracker resources should be released
                        expect(stateMachine.wasTrackerReleased()).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should stop gimbal movement when stopping tracking', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: 1800, noNaN: true }),
                    fc.float({ min: 0, max: 960, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    function(x, y, width, height) {
                        const stateMachine = new StopTrackingStateMachine();
                        
                        // Start tracking
                        const bbox = { x, y, width, height };
                        stateMachine.startTracking(bbox);
                        
                        // Stop tracking
                        stateMachine.stopTracking();
                        
                        // Requirements: 4.1 - Gimbal should be stopped
                        expect(stateMachine.wasGimbalStopped()).to.be.true;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should clear tracking overlay when stopping', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: 1800, noNaN: true }),
                    fc.float({ min: 0, max: 960, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    function(x, y, width, height) {
                        const stateMachine = new StopTrackingStateMachine();
                        
                        // Start tracking
                        const bbox = { x, y, width, height };
                        stateMachine.startTracking(bbox);
                        
                        // Verify tracking box exists
                        expect(stateMachine.getTrackingBox()).to.not.be.null;
                        
                        // Stop tracking
                        stateMachine.stopTracking();
                        
                        // Requirements: 4.3 - Tracking overlay should be cleared
                        expect(stateMachine.getTrackingBox()).to.be.null;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle re-tracking (stop current and start new)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // First bbox
                    fc.float({ min: 0, max: 900, noNaN: true }),
                    fc.float({ min: 0, max: 480, noNaN: true }),
                    fc.float({ min: 20, max: 100, noNaN: true }),
                    fc.float({ min: 20, max: 100, noNaN: true }),
                    // Second bbox
                    fc.float({ min: 900, max: 1800, noNaN: true }),
                    fc.float({ min: 480, max: 960, noNaN: true }),
                    fc.float({ min: 20, max: 100, noNaN: true }),
                    fc.float({ min: 20, max: 100, noNaN: true }),
                    function(x1, y1, w1, h1, x2, y2, w2, h2) {
                        const stateMachine = new StopTrackingStateMachine();
                        
                        // Start first tracking
                        const bbox1 = { x: x1, y: y1, width: w1, height: h1 };
                        stateMachine.startTracking(bbox1);
                        
                        // Verify first tracking is active
                        expect(stateMachine.isTracking()).to.be.true;
                        const firstBox = stateMachine.getTrackingBox();
                        expect(firstBox.x).to.be.closeTo(x1, 0.001);
                        
                        // Requirements: 4.4 - Start new tracking (should stop current first)
                        const bbox2 = { x: x2, y: y2, width: w2, height: h2 };
                        stateMachine.startTracking(bbox2);
                        
                        // Verify new tracking is active with new bbox
                        expect(stateMachine.isTracking()).to.be.true;
                        const secondBox = stateMachine.getTrackingBox();
                        expect(secondBox.x).to.be.closeTo(x2, 0.001);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle stopping when not tracking (no-op)', function() {
            const stateMachine = new StopTrackingStateMachine();
            
            // Verify initial state
            expect(stateMachine.getTrackingState()).to.equal(AITrackingStateForStop.Idle);
            expect(stateMachine.getCameraControlMode()).to.equal(CameraControlMode.Manual);
            
            // Stop tracking when not tracking
            const stopped = stateMachine.stopTracking();
            expect(stopped).to.be.true;
            
            // State should remain unchanged
            expect(stateMachine.getTrackingState()).to.equal(AITrackingStateForStop.Idle);
            expect(stateMachine.getCameraControlMode()).to.equal(CameraControlMode.Manual);
        });
        
        it('should handle multiple stop calls gracefully', function() {
            const stateMachine = new StopTrackingStateMachine();
            
            // Start tracking
            const bbox = { x: 100, y: 100, width: 50, height: 50 };
            stateMachine.startTracking(bbox);
            
            // Stop multiple times
            for (let i = 0; i < 5; i++) {
                const stopped = stateMachine.stopTracking();
                expect(stopped).to.be.true;
                expect(stateMachine.getCameraControlMode()).to.equal(CameraControlMode.Manual);
                expect(stateMachine.getTrackingState()).to.equal(AITrackingStateForStop.Idle);
            }
        });
        
        it('should restore manual mode regardless of previous tracking duration', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    // Generate random number of "frames" processed during tracking
                    fc.integer({ min: 1, max: 1000 }),
                    fc.float({ min: 0, max: 1800, noNaN: true }),
                    fc.float({ min: 0, max: 960, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    fc.float({ min: 20, max: 200, noNaN: true }),
                    function(framesProcessed, x, y, width, height) {
                        const stateMachine = new StopTrackingStateMachine();
                        
                        // Start tracking
                        const bbox = { x, y, width, height };
                        stateMachine.startTracking(bbox);
                        
                        // Simulate processing frames (tracking duration doesn't matter)
                        // In real implementation, this would be processFrame calls
                        
                        // Stop tracking
                        stateMachine.stopTracking();
                        
                        // Requirements: 4.2 - Should always restore Manual mode
                        expect(stateMachine.getCameraControlMode()).to.equal(CameraControlMode.Manual);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});


// ==================== Tracking Status State Machine ====================

/**
 * Tracking status enum for UI display (mirroring CamerasViewModel tracking states)
 * Requirements: 7.1, 7.2, 7.3
 */
const TrackingStatusState = {
    Idle: 'idle',
    Selecting: 'selecting',
    Tracking: 'tracking',
    Lost: 'lost'
};

/**
 * AITrackingState enum values for tracking status mapping
 * Mirrors C++ AITrackingState enum
 */
const AITrackingStateForStatus = {
    Idle: 0,
    Recognizing: 1,
    Tracking: 2,
    TrackingLost: 3,
    TrackingFailed: 4
};

/**
 * Maps internal AITrackingState to UI display status string
 * Mirrors the logic in CamerasViewModel::trackingStatus()
 * 
 * Requirements: 7.1, 7.2, 7.3
 * 
 * @param {number} state - AITrackingState enum value
 * @returns {string} Status string for UI display
 */
function trackingStateToStatus(state) {
    switch (state) {
        case AITrackingStateForStatus.Idle:
            return TrackingStatusState.Idle;
        case AITrackingStateForStatus.Recognizing:
            return TrackingStatusState.Selecting;
        case AITrackingStateForStatus.Tracking:
            return TrackingStatusState.Tracking;
        case AITrackingStateForStatus.TrackingLost:
        case AITrackingStateForStatus.TrackingFailed:
            return TrackingStatusState.Lost;
        default:
            return TrackingStatusState.Idle;
    }
}

/**
 * Simulates the CamerasViewModel tracking status management.
 * This mirrors the C++ implementation's tracking state to status mapping.
 */
class TrackingStatusViewModel {
    constructor() {
        this.trackingStates = new Map();  // cameraId -> state string
        this.trackingBoxes = new Map();   // cameraId -> box object
        this.activeCameraId = 1;
    }
    
    /**
     * Set active camera ID
     */
    setActiveCameraId(cameraId) {
        this.activeCameraId = cameraId;
    }
    
    /**
     * Get tracking status for active camera
     * Mirrors CamerasViewModel::trackingStatus()
     */
    trackingStatus() {
        return this.trackingStates.get(this.activeCameraId) || TrackingStatusState.Idle;
    }
    
    /**
     * Check if active camera is tracking
     * Mirrors CamerasViewModel::isTracking()
     */
    isTracking() {
        return this.trackingStatus() === TrackingStatusState.Tracking;
    }
    
    /**
     * Get tracking confidence for active camera
     * Mirrors CamerasViewModel::trackingConfidence()
     */
    trackingConfidence() {
        const box = this.trackingBoxes.get(this.activeCameraId);
        return box ? (box.confidence || 0) : 0;
    }
    
    /**
     * Update tracking state for a camera
     * Mirrors onTrackingUpdated and onTrackingLost handlers
     */
    updateTrackingState(cameraId, state) {
        this.trackingStates.set(cameraId, state);
    }
    
    /**
     * Update tracking box for a camera
     */
    updateTrackingBox(cameraId, box) {
        this.trackingBoxes.set(cameraId, box);
    }
    
    /**
     * Clear tracking for a camera
     */
    clearTracking(cameraId) {
        this.trackingStates.set(cameraId, TrackingStatusState.Idle);
        this.trackingBoxes.delete(cameraId);
    }
    
    /**
     * Simulate tracking lost event
     */
    onTrackingLost(cameraId) {
        this.trackingStates.set(cameraId, TrackingStatusState.Lost);
        this.trackingBoxes.delete(cameraId);
    }
    
    /**
     * Simulate tracking updated event
     */
    onTrackingUpdated(cameraId, box) {
        this.trackingStates.set(cameraId, TrackingStatusState.Tracking);
        this.trackingBoxes.set(cameraId, box);
    }
}

describe('CamerasViewModel Tracking Status', function() {
    
    /**
     * **Feature: software-region-tracking, Property 9: 跟踪状态反映状态机**
     * **Validates: Requirements 7.1, 7.2, 7.3**
     * 
     * For any tracking state (Tracking, TrackingLost, Idle), the trackingStatus
     * property should return the corresponding string ("tracking", "lost", "idle").
     */
    describe('Property 9: Tracking status reflects state machine', function() {
        
        it('should return "idle" for Idle state', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 2 }),  // cameraId
                    function(cameraId) {
                        const viewModel = new TrackingStatusViewModel();
                        viewModel.setActiveCameraId(cameraId);
                        
                        // Initial state should be idle
                        expect(viewModel.trackingStatus()).to.equal(TrackingStatusState.Idle);
                        expect(viewModel.isTracking()).to.be.false;
                        
                        // Explicitly set to idle
                        viewModel.updateTrackingState(cameraId, TrackingStatusState.Idle);
                        expect(viewModel.trackingStatus()).to.equal(TrackingStatusState.Idle);
                        expect(viewModel.isTracking()).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should return "tracking" for Tracking state', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 2 }),  // cameraId
                    fc.float({ min: 0, max: 1920, noNaN: true }),  // x
                    fc.float({ min: 0, max: 1080, noNaN: true }),  // y
                    fc.float({ min: 20, max: 200, noNaN: true }),  // width
                    fc.float({ min: 20, max: 200, noNaN: true }),  // height
                    fc.float({ min: 0, max: 1, noNaN: true }),     // confidence
                    function(cameraId, x, y, width, height, confidence) {
                        const viewModel = new TrackingStatusViewModel();
                        viewModel.setActiveCameraId(cameraId);
                        
                        // Simulate tracking update
                        const box = { x, y, width, height, confidence };
                        viewModel.onTrackingUpdated(cameraId, box);
                        
                        // Requirements: 7.1 - Should return "tracking" when tracking is active
                        expect(viewModel.trackingStatus()).to.equal(TrackingStatusState.Tracking);
                        expect(viewModel.isTracking()).to.be.true;
                        expect(viewModel.trackingConfidence()).to.be.closeTo(confidence, 0.001);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should return "lost" for TrackingLost state', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 2 }),  // cameraId
                    function(cameraId) {
                        const viewModel = new TrackingStatusViewModel();
                        viewModel.setActiveCameraId(cameraId);
                        
                        // First start tracking
                        const box = { x: 100, y: 100, width: 50, height: 50, confidence: 0.9 };
                        viewModel.onTrackingUpdated(cameraId, box);
                        expect(viewModel.trackingStatus()).to.equal(TrackingStatusState.Tracking);
                        
                        // Simulate tracking lost
                        viewModel.onTrackingLost(cameraId);
                        
                        // Requirements: 7.3 - Should return "lost" when tracking is lost
                        expect(viewModel.trackingStatus()).to.equal(TrackingStatusState.Lost);
                        expect(viewModel.isTracking()).to.be.false;
                        expect(viewModel.trackingConfidence()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should correctly map all AITrackingState values to status strings', function() {
            // Test the mapping function directly using numeric values
            // AITrackingState: Idle=0, Recognizing=1, Tracking=2, TrackingLost=3, TrackingFailed=4
            expect(trackingStateToStatus(0)).to.equal(TrackingStatusState.Idle);       // Idle
            expect(trackingStateToStatus(1)).to.equal(TrackingStatusState.Selecting);  // Recognizing
            expect(trackingStateToStatus(2)).to.equal(TrackingStatusState.Tracking);   // Tracking
            expect(trackingStateToStatus(3)).to.equal(TrackingStatusState.Lost);       // TrackingLost
            expect(trackingStateToStatus(4)).to.equal(TrackingStatusState.Lost);       // TrackingFailed
        });
        
        it('should handle state transitions correctly', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 2 }),  // cameraId
                    fc.array(
                        fc.constantFrom('idle', 'tracking', 'lost'),
                        { minLength: 1, maxLength: 20 }
                    ),
                    function(cameraId, stateSequence) {
                        const viewModel = new TrackingStatusViewModel();
                        viewModel.setActiveCameraId(cameraId);
                        
                        // Apply state transitions
                        for (const state of stateSequence) {
                            if (state === 'tracking') {
                                const box = { x: 100, y: 100, width: 50, height: 50, confidence: 0.8 };
                                viewModel.onTrackingUpdated(cameraId, box);
                            } else if (state === 'lost') {
                                viewModel.onTrackingLost(cameraId);
                            } else {
                                viewModel.clearTracking(cameraId);
                            }
                            
                            // Verify status matches expected state
                            expect(viewModel.trackingStatus()).to.equal(state);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle multiple cameras independently', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constantFrom('idle', 'tracking', 'lost'),  // camera1 state
                    fc.constantFrom('idle', 'tracking', 'lost'),  // camera2 state
                    function(state1, state2) {
                        const viewModel = new TrackingStatusViewModel();
                        
                        // Set camera 1 state
                        if (state1 === 'tracking') {
                            viewModel.onTrackingUpdated(1, { x: 100, y: 100, width: 50, height: 50, confidence: 0.8 });
                        } else if (state1 === 'lost') {
                            viewModel.onTrackingLost(1);
                        } else {
                            viewModel.clearTracking(1);
                        }
                        
                        // Set camera 2 state
                        if (state2 === 'tracking') {
                            viewModel.onTrackingUpdated(2, { x: 200, y: 200, width: 60, height: 60, confidence: 0.9 });
                        } else if (state2 === 'lost') {
                            viewModel.onTrackingLost(2);
                        } else {
                            viewModel.clearTracking(2);
                        }
                        
                        // Verify camera 1 status
                        viewModel.setActiveCameraId(1);
                        expect(viewModel.trackingStatus()).to.equal(state1);
                        
                        // Verify camera 2 status
                        viewModel.setActiveCameraId(2);
                        expect(viewModel.trackingStatus()).to.equal(state2);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should return correct isTracking value for all states', function() {
            const viewModel = new TrackingStatusViewModel();
            viewModel.setActiveCameraId(1);
            
            // Idle state
            viewModel.clearTracking(1);
            expect(viewModel.isTracking()).to.be.false;
            
            // Tracking state
            viewModel.onTrackingUpdated(1, { x: 100, y: 100, width: 50, height: 50, confidence: 0.8 });
            expect(viewModel.isTracking()).to.be.true;
            
            // Lost state
            viewModel.onTrackingLost(1);
            expect(viewModel.isTracking()).to.be.false;
        });
        
        it('should handle confidence values correctly', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: 1, noNaN: true }),  // confidence
                    function(confidence) {
                        const viewModel = new TrackingStatusViewModel();
                        viewModel.setActiveCameraId(1);
                        
                        // Update with specific confidence
                        viewModel.onTrackingUpdated(1, { 
                            x: 100, y: 100, width: 50, height: 50, 
                            confidence: confidence 
                        });
                        
                        // Requirements: 7.4 - Confidence should be accessible
                        expect(viewModel.trackingConfidence()).to.be.closeTo(confidence, 0.001);
                        
                        // After tracking lost, confidence should be 0
                        viewModel.onTrackingLost(1);
                        expect(viewModel.trackingConfidence()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});
