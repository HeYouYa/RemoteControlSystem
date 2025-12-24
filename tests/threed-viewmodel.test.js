const { expect } = require('chai');
const fc = require('fast-check');

/**
 * ThreeDViewModel Property Tests
 * 
 * Tests for ThreeDViewModel position queuing behavior
 * These tests validate the correctness properties defined in the design document.
 * 
 * **Feature: 3d-realtime-device-sync**
 */

// ==================== ThreeDViewModel Simulation ====================

/**
 * Simulates ThreeDViewModel's pending position queue behavior
 * This mirrors the C++ implementation for testing purposes
 */
class ThreeDViewModelSimulator {
    constructor() {
        this.autoUpdate = true;
        this.pendingMotorPositions = new Map();
        this.pendingCylinderPositions = new Map();
    }

    /**
     * Simulates onMotorStateChanged slot
     * Mirrors ThreeDViewModel::onMotorStateChanged
     * @param {number} motorId - Motor ID (1-6)
     * @param {object} motorInfo - MotorInfo structure with position field
     */
    onMotorStateChanged(motorId, motorInfo) {
        if (!this.autoUpdate) return;
        
        // Extract position from MotorInfo and store in pending queue
        this.pendingMotorPositions.set(motorId, motorInfo.position);
    }

    /**
     * Simulates onCylinderPositionChanged slot
     * Mirrors ThreeDViewModel::onCylinderPositionChanged
     * @param {number} cylinderId - Cylinder ID (1-6)
     * @param {number} position - Position value in mm
     */
    onCylinderPositionChanged(cylinderId, position) {
        if (!this.autoUpdate) return;
        
        // Store position directly in pending queue
        this.pendingCylinderPositions.set(cylinderId, position);
    }

    /**
     * Clears pending queues (simulates flushPending)
     */
    flushPending() {
        this.pendingMotorPositions.clear();
        this.pendingCylinderPositions.clear();
    }

    /**
     * Gets pending motor position for a motor ID
     */
    getPendingMotorPosition(motorId) {
        return this.pendingMotorPositions.get(motorId);
    }

    /**
     * Gets pending cylinder position for a cylinder ID
     */
    getPendingCylinderPosition(cylinderId) {
        return this.pendingCylinderPositions.get(cylinderId);
    }

    /**
     * Checks if motor position is pending
     */
    hasMotorPosition(motorId) {
        return this.pendingMotorPositions.has(motorId);
    }

    /**
     * Checks if cylinder position is pending
     */
    hasCylinderPosition(cylinderId) {
        return this.pendingCylinderPositions.has(cylinderId);
    }
}

/**
 * Generates a MotorInfo-like object
 * Mirrors the C++ MotorInfo struct (14 bytes)
 */
function generateMotorInfo(position) {
    return {
        speed_rpm: 0,
        position: position,      // Position in degrees
        temperature: 25,
        voltage: 24,
        torque: 0,
        status_bits: 0
    };
}

// ==================== Property Tests ====================

describe('ThreeDViewModel Position Queuing', function() {
    
    /**
     * **Feature: 3d-realtime-device-sync, Property 1: Motor position queuing**
     * **Validates: Requirements 2.2**
     * 
     * For any MotorService::motorStateChanged signal with motorId (1-6) and MotorInfo,
     * when autoUpdate is enabled, the pending motor positions queue shall contain
     * an entry with that motorId and the position value from MotorInfo.position.
     */
    describe('Property 1: Motor position queuing', function() {
        
        it('should queue motor position when autoUpdate is enabled', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),           // motorId (1-6)
                    fc.float({ min: -180, max: 180 }),        // position in degrees
                    function(motorId, position) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = true;
                        
                        const motorInfo = generateMotorInfo(position);
                        vm.onMotorStateChanged(motorId, motorInfo);
                        
                        // Verify the pending queue contains the motorId
                        expect(vm.hasMotorPosition(motorId)).to.be.true;
                        
                        // Verify the position value matches MotorInfo.position
                        expect(vm.getPendingMotorPosition(motorId)).to.equal(position);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should NOT queue motor position when autoUpdate is disabled', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),
                    fc.float({ min: -180, max: 180 }),
                    function(motorId, position) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = false;  // Disabled
                        
                        const motorInfo = generateMotorInfo(position);
                        vm.onMotorStateChanged(motorId, motorInfo);
                        
                        // Queue should remain empty
                        expect(vm.hasMotorPosition(motorId)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should overwrite previous position for same motorId (last-write-wins)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),
                    fc.float({ min: -180, max: 180 }),
                    fc.float({ min: -180, max: 180 }),
                    function(motorId, position1, position2) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = true;
                        
                        // Send two updates for the same motor
                        vm.onMotorStateChanged(motorId, generateMotorInfo(position1));
                        vm.onMotorStateChanged(motorId, generateMotorInfo(position2));
                        
                        // Only the latest position should be stored
                        expect(vm.getPendingMotorPosition(motorId)).to.equal(position2);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle multiple motors independently', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            motorId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: -180, max: 180 })
                        }),
                        { minLength: 1, maxLength: 6 }
                    ),
                    function(motorUpdates) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = true;
                        
                        // Track expected final positions (last-write-wins per motor)
                        const expectedPositions = new Map();
                        
                        motorUpdates.forEach(update => {
                            vm.onMotorStateChanged(update.motorId, generateMotorInfo(update.position));
                            expectedPositions.set(update.motorId, update.position);
                        });
                        
                        // Verify all expected positions are in the queue
                        expectedPositions.forEach((position, motorId) => {
                            expect(vm.hasMotorPosition(motorId)).to.be.true;
                            expect(vm.getPendingMotorPosition(motorId)).to.equal(position);
                        });
                    }
                ),
                { numRuns: 100 }
            );
        });
    });


    /**
     * **Feature: 3d-realtime-device-sync, Property 2: Cylinder position queuing**
     * **Validates: Requirements 3.2**
     * 
     * For any CylinderService::cylinderPositionChanged signal with cylinderId (1-6)
     * and position (float), when autoUpdate is enabled, the pending cylinder positions
     * queue shall contain an entry with that cylinderId and position value.
     */
    describe('Property 2: Cylinder position queuing', function() {
        
        it('should queue cylinder position when autoUpdate is enabled', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),           // cylinderId (1-6)
                    fc.float({ min: 0, max: 150 }),           // position in mm
                    function(cylinderId, position) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = true;
                        
                        vm.onCylinderPositionChanged(cylinderId, position);
                        
                        // Verify the pending queue contains the cylinderId
                        expect(vm.hasCylinderPosition(cylinderId)).to.be.true;
                        
                        // Verify the position value matches
                        expect(vm.getPendingCylinderPosition(cylinderId)).to.equal(position);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should NOT queue cylinder position when autoUpdate is disabled', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),
                    fc.float({ min: 0, max: 150 }),
                    function(cylinderId, position) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = false;  // Disabled
                        
                        vm.onCylinderPositionChanged(cylinderId, position);
                        
                        // Queue should remain empty
                        expect(vm.hasCylinderPosition(cylinderId)).to.be.false;
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should overwrite previous position for same cylinderId (last-write-wins)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),
                    fc.float({ min: 0, max: 150 }),
                    fc.float({ min: 0, max: 150 }),
                    function(cylinderId, position1, position2) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = true;
                        
                        // Send two updates for the same cylinder
                        vm.onCylinderPositionChanged(cylinderId, position1);
                        vm.onCylinderPositionChanged(cylinderId, position2);
                        
                        // Only the latest position should be stored
                        expect(vm.getPendingCylinderPosition(cylinderId)).to.equal(position2);
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle multiple cylinders independently', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            cylinderId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: 0, max: 150 })
                        }),
                        { minLength: 1, maxLength: 6 }
                    ),
                    function(cylinderUpdates) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = true;
                        
                        // Track expected final positions (last-write-wins per cylinder)
                        const expectedPositions = new Map();
                        
                        cylinderUpdates.forEach(update => {
                            vm.onCylinderPositionChanged(update.cylinderId, update.position);
                            expectedPositions.set(update.cylinderId, update.position);
                        });
                        
                        // Verify all expected positions are in the queue
                        expectedPositions.forEach((position, cylinderId) => {
                            expect(vm.hasCylinderPosition(cylinderId)).to.be.true;
                            expect(vm.getPendingCylinderPosition(cylinderId)).to.equal(position);
                        });
                    }
                ),
                { numRuns: 100 }
            );
        });
        
        it('should handle position values at boundary (0 and 150 mm)', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),
                    fc.constantFrom(0, 150),  // Boundary values
                    function(cylinderId, position) {
                        const vm = new ThreeDViewModelSimulator();
                        vm.autoUpdate = true;
                        
                        vm.onCylinderPositionChanged(cylinderId, position);
                        
                        expect(vm.hasCylinderPosition(cylinderId)).to.be.true;
                        expect(vm.getPendingCylinderPosition(cylinderId)).to.equal(position);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });

    /**
     * **Feature: 3d-realtime-device-sync, Property 3: Batch update completeness**
     * **Validates: Requirements 2.3, 3.3**
     * 
     * For any set of pending motor and cylinder positions, after flush timer fires,
     * all pending positions shall be applied to ThreeDSceneAdapter and the pending
     * queues shall be empty.
     */
    describe('Property 3: Batch update completeness', function() {
        
        /**
         * Extended simulator that tracks applied positions
         * Simulates ThreeDSceneAdapter receiving updates
         */
        class ThreeDViewModelWithAdapter extends ThreeDViewModelSimulator {
            constructor() {
                super();
                this.appliedMotorPositions = new Map();
                this.appliedCylinderPositions = new Map();
            }

            /**
             * Simulates flushPending with ThreeDSceneAdapter updates
             * Mirrors ThreeDViewModel::flushPending
             */
            flushPending() {
                // Apply all pending motor positions to adapter
                this.pendingMotorPositions.forEach((position, motorId) => {
                    this.appliedMotorPositions.set(motorId, position);
                });
                
                // Apply all pending cylinder positions to adapter
                this.pendingCylinderPositions.forEach((position, cylinderId) => {
                    this.appliedCylinderPositions.set(cylinderId, position);
                });
                
                // Clear pending queues
                this.pendingMotorPositions.clear();
                this.pendingCylinderPositions.clear();
            }

            getAppliedMotorPosition(motorId) {
                return this.appliedMotorPositions.get(motorId);
            }

            getAppliedCylinderPosition(cylinderId) {
                return this.appliedCylinderPositions.get(cylinderId);
            }

            hasAppliedMotorPosition(motorId) {
                return this.appliedMotorPositions.has(motorId);
            }

            hasAppliedCylinderPosition(cylinderId) {
                return this.appliedCylinderPositions.has(cylinderId);
            }

            getPendingMotorCount() {
                return this.pendingMotorPositions.size;
            }

            getPendingCylinderCount() {
                return this.pendingCylinderPositions.size;
            }
        }

        it('should apply all pending motor positions and clear queue after flush', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            motorId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: -180, max: 180 })
                        }),
                        { minLength: 0, maxLength: 10 }
                    ),
                    function(motorUpdates) {
                        const vm = new ThreeDViewModelWithAdapter();
                        vm.autoUpdate = true;
                        
                        // Track expected final positions (last-write-wins per motor)
                        const expectedPositions = new Map();
                        
                        // Queue all motor updates
                        motorUpdates.forEach(update => {
                            vm.onMotorStateChanged(update.motorId, generateMotorInfo(update.position));
                            expectedPositions.set(update.motorId, update.position);
                        });
                        
                        // Flush pending (simulates timer fire)
                        vm.flushPending();
                        
                        // Verify all positions were applied to adapter
                        expectedPositions.forEach((position, motorId) => {
                            expect(vm.hasAppliedMotorPosition(motorId)).to.be.true;
                            expect(vm.getAppliedMotorPosition(motorId)).to.equal(position);
                        });
                        
                        // Verify pending queue is empty
                        expect(vm.getPendingMotorCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should apply all pending cylinder positions and clear queue after flush', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            cylinderId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: 0, max: 150 })
                        }),
                        { minLength: 0, maxLength: 10 }
                    ),
                    function(cylinderUpdates) {
                        const vm = new ThreeDViewModelWithAdapter();
                        vm.autoUpdate = true;
                        
                        // Track expected final positions (last-write-wins per cylinder)
                        const expectedPositions = new Map();
                        
                        // Queue all cylinder updates
                        cylinderUpdates.forEach(update => {
                            vm.onCylinderPositionChanged(update.cylinderId, update.position);
                            expectedPositions.set(update.cylinderId, update.position);
                        });
                        
                        // Flush pending (simulates timer fire)
                        vm.flushPending();
                        
                        // Verify all positions were applied to adapter
                        expectedPositions.forEach((position, cylinderId) => {
                            expect(vm.hasAppliedCylinderPosition(cylinderId)).to.be.true;
                            expect(vm.getAppliedCylinderPosition(cylinderId)).to.equal(position);
                        });
                        
                        // Verify pending queue is empty
                        expect(vm.getPendingCylinderCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should apply both motor and cylinder positions in single flush', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            motorId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: -180, max: 180 })
                        }),
                        { minLength: 0, maxLength: 6 }
                    ),
                    fc.array(
                        fc.record({
                            cylinderId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: 0, max: 150 })
                        }),
                        { minLength: 0, maxLength: 6 }
                    ),
                    function(motorUpdates, cylinderUpdates) {
                        const vm = new ThreeDViewModelWithAdapter();
                        vm.autoUpdate = true;
                        
                        const expectedMotorPositions = new Map();
                        const expectedCylinderPositions = new Map();
                        
                        // Queue motor updates
                        motorUpdates.forEach(update => {
                            vm.onMotorStateChanged(update.motorId, generateMotorInfo(update.position));
                            expectedMotorPositions.set(update.motorId, update.position);
                        });
                        
                        // Queue cylinder updates
                        cylinderUpdates.forEach(update => {
                            vm.onCylinderPositionChanged(update.cylinderId, update.position);
                            expectedCylinderPositions.set(update.cylinderId, update.position);
                        });
                        
                        // Flush pending (simulates timer fire)
                        vm.flushPending();
                        
                        // Verify all motor positions were applied
                        expectedMotorPositions.forEach((position, motorId) => {
                            expect(vm.hasAppliedMotorPosition(motorId)).to.be.true;
                            expect(vm.getAppliedMotorPosition(motorId)).to.equal(position);
                        });
                        
                        // Verify all cylinder positions were applied
                        expectedCylinderPositions.forEach((position, cylinderId) => {
                            expect(vm.hasAppliedCylinderPosition(cylinderId)).to.be.true;
                            expect(vm.getAppliedCylinderPosition(cylinderId)).to.equal(position);
                        });
                        
                        // Verify both pending queues are empty
                        expect(vm.getPendingMotorCount()).to.equal(0);
                        expect(vm.getPendingCylinderCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should handle empty pending queues gracefully', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constant(null),  // No input needed
                    function() {
                        const vm = new ThreeDViewModelWithAdapter();
                        vm.autoUpdate = true;
                        
                        // Flush with empty queues
                        vm.flushPending();
                        
                        // Verify queues remain empty and no errors
                        expect(vm.getPendingMotorCount()).to.equal(0);
                        expect(vm.getPendingCylinderCount()).to.equal(0);
                        expect(vm.appliedMotorPositions.size).to.equal(0);
                        expect(vm.appliedCylinderPositions.size).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should preserve applied positions across multiple flushes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.integer({ min: 1, max: 6 }),
                    fc.float({ min: -180, max: 180 }),
                    fc.float({ min: -180, max: 180 }),
                    function(motorId, position1, position2) {
                        const vm = new ThreeDViewModelWithAdapter();
                        vm.autoUpdate = true;
                        
                        // First update and flush
                        vm.onMotorStateChanged(motorId, generateMotorInfo(position1));
                        vm.flushPending();
                        
                        expect(vm.getAppliedMotorPosition(motorId)).to.equal(position1);
                        expect(vm.getPendingMotorCount()).to.equal(0);
                        
                        // Second update and flush
                        vm.onMotorStateChanged(motorId, generateMotorInfo(position2));
                        vm.flushPending();
                        
                        // Latest position should be applied
                        expect(vm.getAppliedMotorPosition(motorId)).to.equal(position2);
                        expect(vm.getPendingMotorCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });

    /**
     * **Feature: 3d-realtime-device-sync, Property 4: Sync all devices**
     * **Validates: Requirements 5.1, 5.2, 5.3**
     * 
     * For any set of registered motors and cylinders in the services,
     * when syncAllFromState is called, all current positions shall be
     * queried and applied to ThreeDSceneAdapter.
     */
    describe('Property 4: Sync all devices', function() {
        
        /**
         * Mock MotorService that returns predefined motor states
         */
        class MockMotorService {
            constructor(motorStates) {
                // motorStates: Map<motorId, MotorInfo>
                this.motorStates = motorStates;
            }

            getAllMotorIds() {
                return Array.from(this.motorStates.keys());
            }

            getMotorState(motorId) {
                return this.motorStates.get(motorId) || generateMotorInfo(0);
            }
        }

        /**
         * Mock CylinderService that returns predefined cylinder positions
         */
        class MockCylinderService {
            constructor(cylinderPositions) {
                // cylinderPositions: Map<cylinderId, position>
                this.cylinderPositions = cylinderPositions;
            }

            getAllCylinderIds() {
                return Array.from(this.cylinderPositions.keys());
            }

            getCylinderPosition(cylinderId) {
                return this.cylinderPositions.get(cylinderId) || 0;
            }
        }

        /**
         * Extended simulator with service injection and syncAllFromState
         * Mirrors ThreeDViewModel with MotorService and CylinderService dependencies
         */
        class ThreeDViewModelWithServices extends ThreeDViewModelSimulator {
            constructor() {
                super();
                this.motorService = null;
                this.cylinderService = null;
                this.appliedMotorPositions = new Map();
                this.appliedCylinderPositions = new Map();
            }

            setMotorService(motorService) {
                this.motorService = motorService;
            }

            setCylinderService(cylinderService) {
                this.cylinderService = cylinderService;
            }

            /**
             * Simulates syncAllFromState
             * Mirrors ThreeDViewModel::syncAllFromState
             */
            syncAllFromState() {
                // Query all motor states from MotorService
                if (this.motorService) {
                    const motorIds = this.motorService.getAllMotorIds();
                    motorIds.forEach(motorId => {
                        const info = this.motorService.getMotorState(motorId);
                        this.pendingMotorPositions.set(motorId, info.position);
                    });
                }

                // Query all cylinder positions from CylinderService
                if (this.cylinderService) {
                    const cylinderIds = this.cylinderService.getAllCylinderIds();
                    cylinderIds.forEach(cylinderId => {
                        const position = this.cylinderService.getCylinderPosition(cylinderId);
                        this.pendingCylinderPositions.set(cylinderId, position);
                    });
                }

                // Flush pending to apply all positions
                this.flushPending();
            }

            /**
             * Simulates flushPending with ThreeDSceneAdapter updates
             */
            flushPending() {
                // Apply all pending motor positions to adapter
                this.pendingMotorPositions.forEach((position, motorId) => {
                    this.appliedMotorPositions.set(motorId, position);
                });
                
                // Apply all pending cylinder positions to adapter
                this.pendingCylinderPositions.forEach((position, cylinderId) => {
                    this.appliedCylinderPositions.set(cylinderId, position);
                });
                
                // Clear pending queues
                this.pendingMotorPositions.clear();
                this.pendingCylinderPositions.clear();
            }

            getAppliedMotorPosition(motorId) {
                return this.appliedMotorPositions.get(motorId);
            }

            getAppliedCylinderPosition(cylinderId) {
                return this.appliedCylinderPositions.get(cylinderId);
            }

            hasAppliedMotorPosition(motorId) {
                return this.appliedMotorPositions.has(motorId);
            }

            hasAppliedCylinderPosition(cylinderId) {
                return this.appliedCylinderPositions.has(cylinderId);
            }

            getAppliedMotorCount() {
                return this.appliedMotorPositions.size;
            }

            getAppliedCylinderCount() {
                return this.appliedCylinderPositions.size;
            }
        }

        it('should query and apply all motor positions from MotorService', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            motorId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: -180, max: 180 })
                        }),
                        { minLength: 0, maxLength: 6 }
                    ).map(updates => {
                        // Ensure unique motor IDs (last-write-wins)
                        const motorStates = new Map();
                        updates.forEach(u => motorStates.set(u.motorId, generateMotorInfo(u.position)));
                        return motorStates;
                    }),
                    function(motorStates) {
                        const vm = new ThreeDViewModelWithServices();
                        vm.setMotorService(new MockMotorService(motorStates));
                        
                        vm.syncAllFromState();
                        
                        // Verify all motor positions were queried and applied
                        motorStates.forEach((info, motorId) => {
                            expect(vm.hasAppliedMotorPosition(motorId)).to.be.true;
                            expect(vm.getAppliedMotorPosition(motorId)).to.equal(info.position);
                        });
                        
                        // Verify count matches
                        expect(vm.getAppliedMotorCount()).to.equal(motorStates.size);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should query and apply all cylinder positions from CylinderService', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            cylinderId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: 0, max: 150 })
                        }),
                        { minLength: 0, maxLength: 6 }
                    ).map(updates => {
                        // Ensure unique cylinder IDs (last-write-wins)
                        const cylinderPositions = new Map();
                        updates.forEach(u => cylinderPositions.set(u.cylinderId, u.position));
                        return cylinderPositions;
                    }),
                    function(cylinderPositions) {
                        const vm = new ThreeDViewModelWithServices();
                        vm.setCylinderService(new MockCylinderService(cylinderPositions));
                        
                        vm.syncAllFromState();
                        
                        // Verify all cylinder positions were queried and applied
                        cylinderPositions.forEach((position, cylinderId) => {
                            expect(vm.hasAppliedCylinderPosition(cylinderId)).to.be.true;
                            expect(vm.getAppliedCylinderPosition(cylinderId)).to.equal(position);
                        });
                        
                        // Verify count matches
                        expect(vm.getAppliedCylinderCount()).to.equal(cylinderPositions.size);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should sync both motors and cylinders in single call', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            motorId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: -180, max: 180 })
                        }),
                        { minLength: 0, maxLength: 6 }
                    ).map(updates => {
                        const motorStates = new Map();
                        updates.forEach(u => motorStates.set(u.motorId, generateMotorInfo(u.position)));
                        return motorStates;
                    }),
                    fc.array(
                        fc.record({
                            cylinderId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: 0, max: 150 })
                        }),
                        { minLength: 0, maxLength: 6 }
                    ).map(updates => {
                        const cylinderPositions = new Map();
                        updates.forEach(u => cylinderPositions.set(u.cylinderId, u.position));
                        return cylinderPositions;
                    }),
                    function(motorStates, cylinderPositions) {
                        const vm = new ThreeDViewModelWithServices();
                        vm.setMotorService(new MockMotorService(motorStates));
                        vm.setCylinderService(new MockCylinderService(cylinderPositions));
                        
                        vm.syncAllFromState();
                        
                        // Verify all motor positions were applied
                        motorStates.forEach((info, motorId) => {
                            expect(vm.hasAppliedMotorPosition(motorId)).to.be.true;
                            expect(vm.getAppliedMotorPosition(motorId)).to.equal(info.position);
                        });
                        
                        // Verify all cylinder positions were applied
                        cylinderPositions.forEach((position, cylinderId) => {
                            expect(vm.hasAppliedCylinderPosition(cylinderId)).to.be.true;
                            expect(vm.getAppliedCylinderPosition(cylinderId)).to.equal(position);
                        });
                        
                        // Verify counts match
                        expect(vm.getAppliedMotorCount()).to.equal(motorStates.size);
                        expect(vm.getAppliedCylinderCount()).to.equal(cylinderPositions.size);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should handle null MotorService gracefully', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            cylinderId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: 0, max: 150 })
                        }),
                        { minLength: 1, maxLength: 6 }
                    ).map(updates => {
                        const cylinderPositions = new Map();
                        updates.forEach(u => cylinderPositions.set(u.cylinderId, u.position));
                        return cylinderPositions;
                    }),
                    function(cylinderPositions) {
                        const vm = new ThreeDViewModelWithServices();
                        // MotorService is null
                        vm.setCylinderService(new MockCylinderService(cylinderPositions));
                        
                        // Should not throw
                        vm.syncAllFromState();
                        
                        // Motor positions should be empty
                        expect(vm.getAppliedMotorCount()).to.equal(0);
                        
                        // Cylinder positions should still be applied
                        cylinderPositions.forEach((position, cylinderId) => {
                            expect(vm.hasAppliedCylinderPosition(cylinderId)).to.be.true;
                            expect(vm.getAppliedCylinderPosition(cylinderId)).to.equal(position);
                        });
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should handle null CylinderService gracefully', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            motorId: fc.integer({ min: 1, max: 6 }),
                            position: fc.float({ min: -180, max: 180 })
                        }),
                        { minLength: 1, maxLength: 6 }
                    ).map(updates => {
                        const motorStates = new Map();
                        updates.forEach(u => motorStates.set(u.motorId, generateMotorInfo(u.position)));
                        return motorStates;
                    }),
                    function(motorStates) {
                        const vm = new ThreeDViewModelWithServices();
                        vm.setMotorService(new MockMotorService(motorStates));
                        // CylinderService is null
                        
                        // Should not throw
                        vm.syncAllFromState();
                        
                        // Motor positions should still be applied
                        motorStates.forEach((info, motorId) => {
                            expect(vm.hasAppliedMotorPosition(motorId)).to.be.true;
                            expect(vm.getAppliedMotorPosition(motorId)).to.equal(info.position);
                        });
                        
                        // Cylinder positions should be empty
                        expect(vm.getAppliedCylinderCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should handle both services null gracefully', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constant(null),
                    function() {
                        const vm = new ThreeDViewModelWithServices();
                        // Both services are null
                        
                        // Should not throw
                        vm.syncAllFromState();
                        
                        // Both should be empty
                        expect(vm.getAppliedMotorCount()).to.equal(0);
                        expect(vm.getAppliedCylinderCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should handle empty services gracefully', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.constant(null),
                    function() {
                        const vm = new ThreeDViewModelWithServices();
                        vm.setMotorService(new MockMotorService(new Map()));
                        vm.setCylinderService(new MockCylinderService(new Map()));
                        
                        // Should not throw
                        vm.syncAllFromState();
                        
                        // Both should be empty
                        expect(vm.getAppliedMotorCount()).to.equal(0);
                        expect(vm.getAppliedCylinderCount()).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});


// ==================== ViewModelFactory Integration Tests ====================

/**
 * ViewModelFactory Integration Tests
 * 
 * Tests for ViewModelFactory's ThreeDViewModel creation and dependency injection
 * These tests validate Requirements 4.1, 4.2, 4.3
 * 
 * **Feature: 3d-realtime-device-sync**
 */

/**
 * Simulates ServiceContainer for dependency injection
 */
class MockServiceContainer {
    constructor() {
        this.services = new Map();
    }

    registerService(name, service) {
        this.services.set(name, service);
    }

    getService(name) {
        return this.services.get(name) || null;
    }
}

/**
 * Simulates ViewModelFactory's ThreeDViewModel creation behavior
 * Mirrors ViewModelFactory::createThreeDViewModel
 */
class ViewModelFactorySimulator {
    constructor(container) {
        this.container = container;
        this.createdViewModels = [];
        this.qmlContextProperties = new Map();
        this.threeDViewModel = null;
    }

    /**
     * Simulates createThreeDViewModel
     * Mirrors ViewModelFactory::createThreeDViewModel
     * @returns {object} ThreeDViewModel instance or null
     */
    createThreeDViewModel() {
        // Create ThreeDViewModel instance
        const viewModel = {
            motorService: null,
            cylinderService: null,
            initialized: false
        };

        // Inject MotorService and CylinderService from container
        if (this.container) {
            const motorService = this.container.getService('MotorService');
            if (motorService) {
                viewModel.motorService = motorService;
            }

            const cylinderService = this.container.getService('CylinderService');
            if (cylinderService) {
                viewModel.cylinderService = cylinderService;
            }
        }

        // Track created ViewModel
        this.createdViewModels.push(viewModel);
        
        // Cache for lifecycle management
        this.threeDViewModel = viewModel;

        return viewModel;
    }

    /**
     * Simulates registerToQmlContext
     * @param {string} name - Context property name
     * @param {object} viewModel - ViewModel instance
     */
    registerToQmlContext(name, viewModel) {
        if (viewModel) {
            this.qmlContextProperties.set(name, viewModel);
        }
    }

    /**
     * Simulates cleanupViewModels
     */
    cleanupViewModels() {
        this.createdViewModels = [];
        this.qmlContextProperties.clear();
        this.threeDViewModel = null;
    }

    /**
     * Gets QML context property
     */
    getQmlContextProperty(name) {
        return this.qmlContextProperties.get(name);
    }

    /**
     * Gets created ViewModel count
     */
    getCreatedViewModelCount() {
        return this.createdViewModels.length;
    }
}

describe('ViewModelFactory ThreeDViewModel Integration', function() {

    /**
     * Unit Test: createThreeDViewModel correctly creates instance
     * **Validates: Requirements 4.1**
     */
    describe('createThreeDViewModel instance creation', function() {

        it('should create ThreeDViewModel instance', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            const viewModel = factory.createThreeDViewModel();

            expect(viewModel).to.not.be.null;
            expect(factory.getCreatedViewModelCount()).to.equal(1);
        });

        it('should cache ThreeDViewModel for lifecycle management', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            const viewModel = factory.createThreeDViewModel();

            expect(factory.threeDViewModel).to.equal(viewModel);
        });

        it('should track created ViewModel in createdViewModels list', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            const viewModel = factory.createThreeDViewModel();

            expect(factory.createdViewModels).to.include(viewModel);
        });
    });

    /**
     * Unit Test: Dependency injection correctly executed
     * **Validates: Requirements 4.2**
     */
    describe('Dependency injection', function() {

        it('should inject MotorService when available', function() {
            const container = new MockServiceContainer();
            const mockMotorService = { name: 'MotorService' };
            container.registerService('MotorService', mockMotorService);

            const factory = new ViewModelFactorySimulator(container);
            const viewModel = factory.createThreeDViewModel();

            expect(viewModel.motorService).to.equal(mockMotorService);
        });

        it('should inject CylinderService when available', function() {
            const container = new MockServiceContainer();
            const mockCylinderService = { name: 'CylinderService' };
            container.registerService('CylinderService', mockCylinderService);

            const factory = new ViewModelFactorySimulator(container);
            const viewModel = factory.createThreeDViewModel();

            expect(viewModel.cylinderService).to.equal(mockCylinderService);
        });

        it('should inject both services when available', function() {
            const container = new MockServiceContainer();
            const mockMotorService = { name: 'MotorService' };
            const mockCylinderService = { name: 'CylinderService' };
            container.registerService('MotorService', mockMotorService);
            container.registerService('CylinderService', mockCylinderService);

            const factory = new ViewModelFactorySimulator(container);
            const viewModel = factory.createThreeDViewModel();

            expect(viewModel.motorService).to.equal(mockMotorService);
            expect(viewModel.cylinderService).to.equal(mockCylinderService);
        });

        it('should handle missing MotorService gracefully', function() {
            const container = new MockServiceContainer();
            const mockCylinderService = { name: 'CylinderService' };
            container.registerService('CylinderService', mockCylinderService);

            const factory = new ViewModelFactorySimulator(container);
            const viewModel = factory.createThreeDViewModel();

            expect(viewModel.motorService).to.be.null;
            expect(viewModel.cylinderService).to.equal(mockCylinderService);
        });

        it('should handle missing CylinderService gracefully', function() {
            const container = new MockServiceContainer();
            const mockMotorService = { name: 'MotorService' };
            container.registerService('MotorService', mockMotorService);

            const factory = new ViewModelFactorySimulator(container);
            const viewModel = factory.createThreeDViewModel();

            expect(viewModel.motorService).to.equal(mockMotorService);
            expect(viewModel.cylinderService).to.be.null;
        });

        it('should handle both services missing gracefully', function() {
            const container = new MockServiceContainer();

            const factory = new ViewModelFactorySimulator(container);
            const viewModel = factory.createThreeDViewModel();

            expect(viewModel.motorService).to.be.null;
            expect(viewModel.cylinderService).to.be.null;
        });

        it('should handle null container gracefully', function() {
            const factory = new ViewModelFactorySimulator(null);
            const viewModel = factory.createThreeDViewModel();

            expect(viewModel).to.not.be.null;
            expect(viewModel.motorService).to.be.null;
            expect(viewModel.cylinderService).to.be.null;
        });
    });

    /**
     * Unit Test: QML context registration
     * **Validates: Requirements 4.3**
     */
    describe('QML context registration', function() {

        it('should register ThreeDViewModel to QML context as "threeDViewModel"', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            const viewModel = factory.createThreeDViewModel();
            factory.registerToQmlContext('threeDViewModel', viewModel);

            expect(factory.getQmlContextProperty('threeDViewModel')).to.equal(viewModel);
        });

        it('should not register null ViewModel to QML context', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            factory.registerToQmlContext('threeDViewModel', null);

            expect(factory.getQmlContextProperty('threeDViewModel')).to.be.undefined;
        });

        it('should allow multiple ViewModels to be registered with different names', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            const viewModel1 = factory.createThreeDViewModel();
            factory.registerToQmlContext('threeDViewModel', viewModel1);

            const viewModel2 = { name: 'otherViewModel' };
            factory.registerToQmlContext('otherViewModel', viewModel2);

            expect(factory.getQmlContextProperty('threeDViewModel')).to.equal(viewModel1);
            expect(factory.getQmlContextProperty('otherViewModel')).to.equal(viewModel2);
        });
    });

    /**
     * Unit Test: Lifecycle management
     * **Validates: Requirements 4.1**
     */
    describe('Lifecycle management', function() {

        it('should cleanup ThreeDViewModel on cleanupViewModels', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            factory.createThreeDViewModel();
            factory.registerToQmlContext('threeDViewModel', factory.threeDViewModel);

            expect(factory.getCreatedViewModelCount()).to.equal(1);
            expect(factory.threeDViewModel).to.not.be.null;

            factory.cleanupViewModels();

            expect(factory.getCreatedViewModelCount()).to.equal(0);
            expect(factory.threeDViewModel).to.be.null;
            expect(factory.getQmlContextProperty('threeDViewModel')).to.be.undefined;
        });

        it('should handle multiple cleanup calls gracefully', function() {
            const container = new MockServiceContainer();
            const factory = new ViewModelFactorySimulator(container);

            factory.createThreeDViewModel();
            factory.cleanupViewModels();
            factory.cleanupViewModels(); // Second call should not throw

            expect(factory.getCreatedViewModelCount()).to.equal(0);
        });

        it('should allow creating new ThreeDViewModel after cleanup', function() {
            const container = new MockServiceContainer();
            const mockMotorService = { name: 'MotorService' };
            container.registerService('MotorService', mockMotorService);

            const factory = new ViewModelFactorySimulator(container);

            const viewModel1 = factory.createThreeDViewModel();
            factory.cleanupViewModels();

            const viewModel2 = factory.createThreeDViewModel();

            expect(viewModel2).to.not.be.null;
            expect(viewModel2.motorService).to.equal(mockMotorService);
            expect(factory.getCreatedViewModelCount()).to.equal(1);
        });
    });
});


// ==================== ThreeDSceneAdapter Property Tests ====================

/**
 * ThreeDSceneAdapter Property Tests
 * 
 * Tests for ThreeDSceneAdapter transform and validation behavior
 * These tests validate the correctness properties defined in the design document.
 * 
 * **Feature: 3d-realtime-device-sync**
 */

/**
 * Simulates ThreeDSceneAdapter's transform calculation behavior
 * This mirrors the C++ implementation for testing purposes
 */
class ThreeDSceneAdapterSimulator {
    constructor() {
        this.nodeCache = new Map();  // nodeName -> exists
        this.motorNodes = new Map(); // motorId -> NodeMapping
        this.cylinderNodes = new Map(); // cylinderId -> NodeMapping
        this.mappingConfig = null;
        this.nodeNotFoundSignals = [];  // Track emitted nodeNotFound signals
    }

    /**
     * Sets available nodes in the FBX model
     * @param {string[]} nodeNames - Array of node names that exist
     */
    setAvailableNodes(nodeNames) {
        this.nodeCache.clear();
        nodeNames.forEach(name => this.nodeCache.set(name, true));
    }

    /**
     * Checks if a node exists
     */
    nodeExists(nodeName) {
        return this.nodeCache.has(nodeName);
    }

    /**
     * Loads mapping configuration
     * Mirrors ThreeDSceneAdapter::loadMappingConfig
     */
    loadMappingConfig(config) {
        this.mappingConfig = config;
        return true;
    }

    /**
     * Rebuilds mappings based on config and available nodes
     * Mirrors ThreeDSceneAdapter::rebuildMappings
     */
    rebuildMappings() {
        this.motorNodes.clear();
        this.cylinderNodes.clear();
        this.nodeNotFoundSignals = [];

        if (!this.mappingConfig) return;

        // Map motors
        if (this.mappingConfig.motors) {
            Object.entries(this.mappingConfig.motors).forEach(([id, config]) => {
                const motorId = parseInt(id);
                if (this.nodeExists(config.node_name)) {
                    this.motorNodes.set(motorId, {
                        nodeName: config.node_name,
                        transformType: config.transform_type || 'rotation',
                        axis: config.axis || 'z',
                        scale: config.scale !== undefined ? config.scale : 1.0,
                        offset: config.offset !== undefined ? config.offset : 0.0,
                        minValue: config.min_value !== undefined ? config.min_value : -180,
                        maxValue: config.max_value !== undefined ? config.max_value : 180
                    });
                } else {
                    this.nodeNotFoundSignals.push(config.node_name);
                }
            });
        }

        // Map cylinders
        if (this.mappingConfig.cylinders) {
            Object.entries(this.mappingConfig.cylinders).forEach(([id, config]) => {
                const cylinderId = parseInt(id);
                if (this.nodeExists(config.node_name)) {
                    this.cylinderNodes.set(cylinderId, {
                        nodeName: config.node_name,
                        transformType: config.transform_type || 'translation',
                        axis: config.axis || 'z',
                        scale: config.scale !== undefined ? config.scale : 1.0,
                        offset: config.offset !== undefined ? config.offset : 0.0,
                        minValue: config.min_value !== undefined ? config.min_value : 0,
                        maxValue: config.max_value !== undefined ? config.max_value : 150
                    });
                } else {
                    this.nodeNotFoundSignals.push(config.node_name);
                }
            });
        }
    }

    /**
     * Applies transform formula: transformedValue = position * scale + offset
     * Then clamps to [minValue * scale, maxValue * scale]
     * Mirrors ThreeDSceneAdapter::applyTransform
     */
    applyTransform(mapping, value) {
        // Apply scale and offset
        let transformedValue = value * mapping.scale + mapping.offset;
        
        // Clamp to range [minValue * scale, maxValue * scale]
        const minBound = mapping.minValue * mapping.scale;
        const maxBound = mapping.maxValue * mapping.scale;
        const lowerBound = Math.min(minBound, maxBound);
        const upperBound = Math.max(minBound, maxBound);
        
        transformedValue = Math.max(lowerBound, Math.min(upperBound, transformedValue));
        
        return transformedValue;
    }

    /**
     * Gets motor count
     */
    getMotorCount() {
        return this.motorNodes.size;
    }

    /**
     * Gets cylinder count
     */
    getCylinderCount() {
        return this.cylinderNodes.size;
    }

    /**
     * Gets node not found signals
     */
    getNodeNotFoundSignals() {
        return [...this.nodeNotFoundSignals];
    }

    /**
     * Gets motor mapping
     */
    getMotorMapping(motorId) {
        return this.motorNodes.get(motorId);
    }

    /**
     * Gets cylinder mapping
     */
    getCylinderMapping(cylinderId) {
        return this.cylinderNodes.get(cylinderId);
    }
}

describe('ThreeDSceneAdapter Transform and Validation', function() {

    /**
     * **Feature: 3d-realtime-device-sync, Property 5: Transform formula application**
     * **Validates: Requirements 7.1, 7.2, 7.4**
     * 
     * For any position value, scale, and offset in the mapping configuration,
     * the transformed value shall equal `position * scale + offset`.
     */
    describe('Property 5: Transform formula application', function() {

        it('should apply transform formula: transformedValue = position * scale + offset', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -1000, max: 1000, noNaN: true }),  // position
                    fc.float({ min: -10, max: 10, noNaN: true }),      // scale (non-zero)
                    fc.float({ min: -100, max: 100, noNaN: true }),    // offset
                    fc.float({ min: -1000, max: 1000, noNaN: true }),  // minValue
                    fc.float({ min: -1000, max: 1000, noNaN: true }),  // maxValue
                    function(position, scale, offset, minValue, maxValue) {
                        // Skip if scale is too close to zero
                        if (Math.abs(scale) < 0.001) return;
                        
                        // Ensure minValue <= maxValue for valid range
                        const actualMin = Math.min(minValue, maxValue);
                        const actualMax = Math.max(minValue, maxValue);
                        
                        const adapter = new ThreeDSceneAdapterSimulator();
                        const mapping = {
                            scale: scale,
                            offset: offset,
                            minValue: actualMin,
                            maxValue: actualMax
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        const expectedBeforeClamping = position * scale + offset;
                        
                        // Calculate expected clamped value
                        const minBound = actualMin * scale;
                        const maxBound = actualMax * scale;
                        const lowerBound = Math.min(minBound, maxBound);
                        const upperBound = Math.max(minBound, maxBound);
                        const expectedClamped = Math.max(lowerBound, Math.min(upperBound, expectedBeforeClamping));
                        
                        // Result should match expected clamped value
                        expect(result).to.be.closeTo(expectedClamped, 0.0001);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should correctly reverse direction when scale is negative', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 0, max: 180, noNaN: true }),       // position (positive)
                    fc.float({ min: -10, max: -0.1, noNaN: true }),    // negative scale
                    fc.float({ min: -100, max: 100, noNaN: true }),    // offset
                    function(position, negativeScale, offset) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // Use wide range to avoid clamping affecting the test
                        const mapping = {
                            scale: negativeScale,
                            offset: offset,
                            minValue: -10000,
                            maxValue: 10000
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        const expected = position * negativeScale + offset;
                        
                        // With negative scale, positive position should result in negative contribution
                        expect(result).to.be.closeTo(expected, 0.0001);
                        
                        // Verify direction reversal: if position > 0 and scale < 0, 
                        // then position * scale < 0
                        if (position > 0) {
                            expect(position * negativeScale).to.be.lessThan(0);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should handle zero scale gracefully', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -1000, max: 1000, noNaN: true }),  // position
                    fc.float({ min: -100, max: 100, noNaN: true }),    // offset
                    function(position, offset) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        const mapping = {
                            scale: 0,
                            offset: offset,
                            minValue: -1000,
                            maxValue: 1000
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        
                        // With scale = 0, result should be just the offset (clamped to [0, 0])
                        expect(result).to.equal(0);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });

    /**
     * **Feature: 3d-realtime-device-sync, Property 6: Value clamping**
     * **Validates: Requirements 7.3**
     * 
     * For any transformed value that exceeds the configured min_value or max_value,
     * the applied value shall be clamped to the range [min_value * scale, max_value * scale].
     */
    describe('Property 6: Value clamping', function() {

        it('should clamp values exceeding max_value * scale', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: 200, max: 1000, noNaN: true }),    // position exceeding max
                    fc.float({ min: 0.1, max: 10, noNaN: true }),      // positive scale
                    fc.float({ min: -100, max: 100, noNaN: true }),    // offset
                    function(position, scale, offset) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        const mapping = {
                            scale: scale,
                            offset: offset,
                            minValue: -180,
                            maxValue: 180
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        const maxBound = 180 * scale;
                        
                        // Result should be clamped to maxBound
                        expect(result).to.be.at.most(maxBound + 0.0001);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should clamp values below min_value * scale', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -1000, max: -200, noNaN: true }),  // position below min
                    fc.float({ min: 0.1, max: 10, noNaN: true }),      // positive scale
                    fc.float({ min: -100, max: 100, noNaN: true }),    // offset
                    function(position, scale, offset) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        const mapping = {
                            scale: scale,
                            offset: offset,
                            minValue: -180,
                            maxValue: 180
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        const minBound = -180 * scale;
                        
                        // Result should be clamped to minBound
                        expect(result).to.be.at.least(minBound - 0.0001);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should handle negative scale clamping correctly', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -1000, max: 1000, noNaN: true }),  // position
                    fc.float({ min: -10, max: -0.1, noNaN: true }),    // negative scale
                    function(position, negativeScale) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        const mapping = {
                            scale: negativeScale,
                            offset: 0,
                            minValue: 0,
                            maxValue: 150
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        
                        // With negative scale, bounds are reversed
                        const minBound = 0 * negativeScale;      // = 0
                        const maxBound = 150 * negativeScale;    // negative value
                        const lowerBound = Math.min(minBound, maxBound);
                        const upperBound = Math.max(minBound, maxBound);
                        
                        // Result should be within [lowerBound, upperBound]
                        expect(result).to.be.at.least(lowerBound - 0.0001);
                        expect(result).to.be.at.most(upperBound + 0.0001);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should not modify values within valid range', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -180, max: 180, noNaN: true }),    // position within range
                    fc.float({ min: 0.5, max: 2, noNaN: true }),       // scale close to 1
                    function(position, scale) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        const mapping = {
                            scale: scale,
                            offset: 0,
                            minValue: -180,
                            maxValue: 180
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        const expected = position * scale;
                        
                        // If expected is within bounds, result should equal expected
                        const minBound = -180 * scale;
                        const maxBound = 180 * scale;
                        
                        if (expected >= minBound && expected <= maxBound) {
                            expect(result).to.be.closeTo(expected, 0.0001);
                        }
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should clamp cylinder positions to [0, max] range', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.float({ min: -100, max: 300, noNaN: true }),    // position (may exceed range)
                    fc.float({ min: 0.001, max: 0.01, noNaN: true }), // typical cylinder scale (mm to m)
                    function(position, scale) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        const mapping = {
                            scale: scale,
                            offset: 0,
                            minValue: 0,
                            maxValue: 150
                        };
                        
                        const result = adapter.applyTransform(mapping, position);
                        const minBound = 0 * scale;
                        const maxBound = 150 * scale;
                        
                        // Result should be within [minBound, maxBound]
                        expect(result).to.be.at.least(minBound - 0.0001);
                        expect(result).to.be.at.most(maxBound + 0.0001);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });

    /**
     * **Feature: 3d-realtime-device-sync, Property 7: Node validation reporting**
     * **Validates: Requirements 6.1, 6.3**
     * 
     * For any mapping configuration with N motor mappings and M cylinder mappings,
     * after validation, the reported motor count shall equal the number of successfully
     * found motor nodes, and the reported cylinder count shall equal the number of
     * successfully found cylinder nodes.
     */
    describe('Property 7: Node validation reporting', function() {

        it('should report correct motor count after validation', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 10 }),
                            nodeName: fc.string({ minLength: 1, maxLength: 20 }),
                            exists: fc.boolean()
                        }),
                        { minLength: 0, maxLength: 6 }
                    ),
                    function(motorConfigs) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // Set up available nodes (only those marked as exists)
                        const availableNodes = motorConfigs
                            .filter(c => c.exists)
                            .map(c => c.nodeName);
                        adapter.setAvailableNodes(availableNodes);
                        
                        // Build mapping config
                        const motors = {};
                        const uniqueIds = new Set();
                        motorConfigs.forEach(c => {
                            if (!uniqueIds.has(c.id)) {
                                uniqueIds.add(c.id);
                                motors[c.id] = { node_name: c.nodeName };
                            }
                        });
                        
                        adapter.loadMappingConfig({ motors, cylinders: {} });
                        adapter.rebuildMappings();
                        
                        // Count expected successful mappings
                        const expectedCount = Object.entries(motors)
                            .filter(([id, config]) => availableNodes.includes(config.node_name))
                            .length;
                        
                        expect(adapter.getMotorCount()).to.equal(expectedCount);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should report correct cylinder count after validation', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 10 }),
                            nodeName: fc.string({ minLength: 1, maxLength: 20 }),
                            exists: fc.boolean()
                        }),
                        { minLength: 0, maxLength: 6 }
                    ),
                    function(cylinderConfigs) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // Set up available nodes (only those marked as exists)
                        const availableNodes = cylinderConfigs
                            .filter(c => c.exists)
                            .map(c => c.nodeName);
                        adapter.setAvailableNodes(availableNodes);
                        
                        // Build mapping config
                        const cylinders = {};
                        const uniqueIds = new Set();
                        cylinderConfigs.forEach(c => {
                            if (!uniqueIds.has(c.id)) {
                                uniqueIds.add(c.id);
                                cylinders[c.id] = { node_name: c.nodeName };
                            }
                        });
                        
                        adapter.loadMappingConfig({ motors: {}, cylinders });
                        adapter.rebuildMappings();
                        
                        // Count expected successful mappings
                        const expectedCount = Object.entries(cylinders)
                            .filter(([id, config]) => availableNodes.includes(config.node_name))
                            .length;
                        
                        expect(adapter.getCylinderCount()).to.equal(expectedCount);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should report correct counts for mixed motor and cylinder mappings', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 6 }),
                            nodeName: fc.constantFrom('Motor1', 'Motor2', 'Motor3', 'Motor4', 'Motor5', 'Motor6'),
                            exists: fc.boolean()
                        }),
                        { minLength: 0, maxLength: 6 }
                    ),
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 6 }),
                            nodeName: fc.constantFrom('Cylinder1', 'Cylinder2', 'Cylinder3', 'Cylinder4', 'Cylinder5', 'Cylinder6'),
                            exists: fc.boolean()
                        }),
                        { minLength: 0, maxLength: 6 }
                    ),
                    function(motorConfigs, cylinderConfigs) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // Collect all available nodes
                        const availableNodes = [
                            ...motorConfigs.filter(c => c.exists).map(c => c.nodeName),
                            ...cylinderConfigs.filter(c => c.exists).map(c => c.nodeName)
                        ];
                        adapter.setAvailableNodes(availableNodes);
                        
                        // Build mapping config with unique IDs
                        const motors = {};
                        const cylinders = {};
                        const motorIds = new Set();
                        const cylinderIds = new Set();
                        
                        motorConfigs.forEach(c => {
                            if (!motorIds.has(c.id)) {
                                motorIds.add(c.id);
                                motors[c.id] = { node_name: c.nodeName };
                            }
                        });
                        
                        cylinderConfigs.forEach(c => {
                            if (!cylinderIds.has(c.id)) {
                                cylinderIds.add(c.id);
                                cylinders[c.id] = { node_name: c.nodeName };
                            }
                        });
                        
                        adapter.loadMappingConfig({ motors, cylinders });
                        adapter.rebuildMappings();
                        
                        // Count expected successful mappings
                        const expectedMotorCount = Object.entries(motors)
                            .filter(([id, config]) => availableNodes.includes(config.node_name))
                            .length;
                        const expectedCylinderCount = Object.entries(cylinders)
                            .filter(([id, config]) => availableNodes.includes(config.node_name))
                            .length;
                        
                        expect(adapter.getMotorCount()).to.equal(expectedMotorCount);
                        expect(adapter.getCylinderCount()).to.equal(expectedCylinderCount);
                    }
                ),
                { numRuns: 100 }
            );
        });
    });

    /**
     * **Feature: 3d-realtime-device-sync, Property 8: Missing node signaling**
     * **Validates: Requirements 6.2**
     * 
     * For any node_name in the mapping configuration that does not exist in the FBX model,
     * the nodeNotFound signal shall be emitted with that exact node_name.
     */
    describe('Property 8: Missing node signaling', function() {

        it('should emit nodeNotFound signal for missing motor nodes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 10 }),
                            nodeName: fc.string({ minLength: 1, maxLength: 20 })
                        }),
                        { minLength: 1, maxLength: 6 }
                    ),
                    function(motorConfigs) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // No nodes available - all should be missing
                        adapter.setAvailableNodes([]);
                        
                        // Build mapping config with unique IDs
                        const motors = {};
                        const uniqueIds = new Set();
                        const expectedMissingNodes = [];
                        
                        motorConfigs.forEach(c => {
                            if (!uniqueIds.has(c.id)) {
                                uniqueIds.add(c.id);
                                motors[c.id] = { node_name: c.nodeName };
                                expectedMissingNodes.push(c.nodeName);
                            }
                        });
                        
                        adapter.loadMappingConfig({ motors, cylinders: {} });
                        adapter.rebuildMappings();
                        
                        const signals = adapter.getNodeNotFoundSignals();
                        
                        // All configured nodes should have emitted nodeNotFound
                        expectedMissingNodes.forEach(nodeName => {
                            expect(signals).to.include(nodeName);
                        });
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should emit nodeNotFound signal for missing cylinder nodes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 10 }),
                            nodeName: fc.string({ minLength: 1, maxLength: 20 })
                        }),
                        { minLength: 1, maxLength: 6 }
                    ),
                    function(cylinderConfigs) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // No nodes available - all should be missing
                        adapter.setAvailableNodes([]);
                        
                        // Build mapping config with unique IDs
                        const cylinders = {};
                        const uniqueIds = new Set();
                        const expectedMissingNodes = [];
                        
                        cylinderConfigs.forEach(c => {
                            if (!uniqueIds.has(c.id)) {
                                uniqueIds.add(c.id);
                                cylinders[c.id] = { node_name: c.nodeName };
                                expectedMissingNodes.push(c.nodeName);
                            }
                        });
                        
                        adapter.loadMappingConfig({ motors: {}, cylinders });
                        adapter.rebuildMappings();
                        
                        const signals = adapter.getNodeNotFoundSignals();
                        
                        // All configured nodes should have emitted nodeNotFound
                        expectedMissingNodes.forEach(nodeName => {
                            expect(signals).to.include(nodeName);
                        });
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should NOT emit nodeNotFound signal for existing nodes', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 10 }),
                            nodeName: fc.string({ minLength: 1, maxLength: 20 })
                        }),
                        { minLength: 1, maxLength: 6 }
                    ),
                    function(motorConfigs) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // Build mapping config with unique IDs
                        const motors = {};
                        const uniqueIds = new Set();
                        const allNodeNames = [];
                        
                        motorConfigs.forEach(c => {
                            if (!uniqueIds.has(c.id)) {
                                uniqueIds.add(c.id);
                                motors[c.id] = { node_name: c.nodeName };
                                allNodeNames.push(c.nodeName);
                            }
                        });
                        
                        // All nodes are available
                        adapter.setAvailableNodes(allNodeNames);
                        
                        adapter.loadMappingConfig({ motors, cylinders: {} });
                        adapter.rebuildMappings();
                        
                        const signals = adapter.getNodeNotFoundSignals();
                        
                        // No nodeNotFound signals should be emitted
                        expect(signals).to.have.lengthOf(0);
                    }
                ),
                { numRuns: 100 }
            );
        });

        it('should emit nodeNotFound only for missing nodes in mixed scenario', function() {
            this.timeout(30000);
            
            fc.assert(
                fc.property(
                    fc.array(
                        fc.record({
                            id: fc.integer({ min: 1, max: 10 }),
                            nodeName: fc.string({ minLength: 1, maxLength: 20 }),
                            exists: fc.boolean()
                        }),
                        { minLength: 1, maxLength: 6 }
                    ),
                    function(motorConfigs) {
                        const adapter = new ThreeDSceneAdapterSimulator();
                        
                        // Build mapping config with unique IDs
                        const motors = {};
                        const uniqueIds = new Set();
                        const existingNodes = [];
                        const missingNodes = [];
                        
                        motorConfigs.forEach(c => {
                            if (!uniqueIds.has(c.id)) {
                                uniqueIds.add(c.id);
                                motors[c.id] = { node_name: c.nodeName };
                                if (c.exists) {
                                    existingNodes.push(c.nodeName);
                                } else {
                                    missingNodes.push(c.nodeName);
                                }
                            }
                        });
                        
                        // Set only existing nodes as available
                        adapter.setAvailableNodes(existingNodes);
                        
                        adapter.loadMappingConfig({ motors, cylinders: {} });
                        adapter.rebuildMappings();
                        
                        const signals = adapter.getNodeNotFoundSignals();
                        
                        // Only missing nodes should have emitted nodeNotFound
                        missingNodes.forEach(nodeName => {
                            expect(signals).to.include(nodeName);
                        });
                        
                        // Existing nodes should NOT have emitted nodeNotFound
                        existingNodes.forEach(nodeName => {
                            expect(signals).to.not.include(nodeName);
                        });
                    }
                ),
                { numRuns: 100 }
            );
        });
    });
});
