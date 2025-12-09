const { expect } = require('chai');
const fc = require('fast-check');

/**
 * **Feature: motor-curve-display, Property 1: Toggle mode round-trip**
 * **Validates: Requirements 1.1, 1.2**
 * 
 * For any ParameterDisplayPanel in motor mode, clicking the curve toggle button 
 * twice SHALL return the display to its original mode (showCurve value unchanged 
 * after two clicks).
 */

/**
 * Simulates the ParameterDisplayPanel toggle behavior
 * This mirrors the QML showCurve toggle logic for testing purposes
 */
class ParameterDisplayPanelSimulator {
  constructor(initialShowCurve = false) {
    this.showCurve = initialShowCurve;
    this.controlType = 'motor';
  }

  toggleCurve() {
    // Only toggle if in motor mode (as per Requirements 1.1, 1.2)
    if (this.controlType === 'motor') {
      this.showCurve = !this.showCurve;
    }
  }

  setControlType(type) {
    this.controlType = type;
  }
}

describe('ParameterDisplayPanel Toggle Mode', function() {
  /**
   * **Feature: motor-curve-display, Property 1: Toggle mode round-trip**
   * **Validates: Requirements 1.1, 1.2**
   */
  it('Property 1: should return to original mode after two toggles', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        // Initial showCurve state
        fc.boolean(),
        // Number of double-toggle operations
        fc.integer({ min: 1, max: 50 }),
        function(initialState, numDoubleToggles) {
          var panel = new ParameterDisplayPanelSimulator(initialState);
          
          // Perform double toggles
          for (var i = 0; i < numDoubleToggles; i++) {
            panel.toggleCurve(); // First toggle
            panel.toggleCurve(); // Second toggle (round-trip)
          }
          
          // Should return to original state
          expect(panel.showCurve).to.equal(initialState);
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 1: single toggle should invert the state', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        fc.boolean(),
        function(initialState) {
          var panel = new ParameterDisplayPanelSimulator(initialState);
          
          panel.toggleCurve();
          
          // State should be inverted
          expect(panel.showCurve).to.equal(!initialState);
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 1: toggle should not work in non-motor mode', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        fc.boolean(),
        fc.constantFrom('cylinder', 'camera', ''),
        fc.integer({ min: 1, max: 10 }),
        function(initialState, controlType, numToggles) {
          var panel = new ParameterDisplayPanelSimulator(initialState);
          panel.setControlType(controlType);
          
          // Try to toggle multiple times
          for (var i = 0; i < numToggles; i++) {
            panel.toggleCurve();
          }
          
          // State should remain unchanged in non-motor mode
          expect(panel.showCurve).to.equal(initialState);
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 1: any even number of toggles returns to original state', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        fc.boolean(),
        fc.integer({ min: 1, max: 25 }),
        function(initialState, halfToggles) {
          var panel = new ParameterDisplayPanelSimulator(initialState);
          var evenToggles = halfToggles * 2; // Ensure even number
          
          for (var i = 0; i < evenToggles; i++) {
            panel.toggleCurve();
          }
          
          // Even number of toggles should return to original state
          expect(panel.showCurve).to.equal(initialState);
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 1: any odd number of toggles inverts the state', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        fc.boolean(),
        fc.integer({ min: 0, max: 24 }),
        function(initialState, halfToggles) {
          var panel = new ParameterDisplayPanelSimulator(initialState);
          var oddToggles = halfToggles * 2 + 1; // Ensure odd number
          
          for (var i = 0; i < oddToggles; i++) {
            panel.toggleCurve();
          }
          
          // Odd number of toggles should invert the state
          expect(panel.showCurve).to.equal(!initialState);
        }
      ),
      { numRuns: 100 }
    );
  });
});

/**
 * **Feature: motor-curve-display, Property 3: Y-axis auto-scale calculation**
 * **Validates: Requirements 4.1**
 * 
 * For any non-empty LineSeries with varying values, the calculated Y-axis range 
 * SHALL include all data points with exactly 10% padding on both ends 
 * (minY = dataMin - 0.1*range, maxY = dataMax + 0.1*range).
 */

/**
 * Pure JavaScript implementation of the Y-axis range calculation
 * This mirrors the QML calculateYRange function for testing purposes
 */
function calculateYRange(dataPoints) {
  if (!dataPoints || dataPoints.length === 0) {
    return { min: 0, max: 100 };
  }

  var min = Number.MAX_VALUE;
  var max = -Number.MAX_VALUE;

  for (var i = 0; i < dataPoints.length; i++) {
    var point = dataPoints[i];
    if (point.y < min) min = point.y;
    if (point.y > max) max = point.y;
  }

  // If all values are identical, use default range centered on that value
  if (min === max) {
    return { min: min - 10, max: max + 10 };
  }

  // Add 10% padding (Requirements 4.1)
  var range = max - min;
  var padding = range * 0.1;
  return {
    min: min - padding,
    max: max + padding
  };
}

describe('ParameterChart Y-axis calculation', function() {
  /**
   * **Feature: motor-curve-display, Property 3: Y-axis auto-scale calculation**
   * **Validates: Requirements 4.1**
   */
  it('Property 3: should calculate Y-axis range with exactly 10% padding for varying values', function() {
    this.timeout(30000); // Allow more time for property tests
    
    fc.assert(
      fc.property(
        // Generate array of data points with at least 2 different y values
        fc.array(
          fc.record({
            x: fc.double({ min: 0, max: 30, noNaN: true }),
            y: fc.double({ min: -1000, max: 1000, noNaN: true })
          }),
          { minLength: 2, maxLength: 300 }
        ).filter(function(points) {
          // Ensure we have at least 2 different y values
          var ySet = {};
          for (var i = 0; i < points.length; i++) {
            ySet[points[i].y] = true;
          }
          return Object.keys(ySet).length >= 2;
        }),
        function(dataPoints) {
          var result = calculateYRange(dataPoints);
          
          // Find actual min and max from data
          var dataMin = dataPoints[0].y;
          var dataMax = dataPoints[0].y;
          for (var i = 1; i < dataPoints.length; i++) {
            if (dataPoints[i].y < dataMin) dataMin = dataPoints[i].y;
            if (dataPoints[i].y > dataMax) dataMax = dataPoints[i].y;
          }
          var dataRange = dataMax - dataMin;
          var expectedPadding = dataRange * 0.1;
          
          // Verify the calculated range includes all data points with 10% padding
          var expectedMin = dataMin - expectedPadding;
          var expectedMax = dataMax + expectedPadding;
          
          // Use approximate equality due to floating point precision
          var tolerance = Math.abs(dataRange) * 1e-10 + 1e-10;
          
          expect(Math.abs(result.min - expectedMin)).to.be.lessThan(tolerance);
          expect(Math.abs(result.max - expectedMax)).to.be.lessThan(tolerance);
          
          // All data points should be within the calculated range
          for (var j = 0; j < dataPoints.length; j++) {
            expect(dataPoints[j].y).to.be.at.least(result.min);
            expect(dataPoints[j].y).to.be.at.most(result.max);
          }
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 3: should use default range centered on value when all values are identical', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        fc.double({ min: -1000, max: 1000, noNaN: true }),
        fc.integer({ min: 1, max: 100 }),
        function(value, count) {
          // Create array with identical y values
          var dataPoints = [];
          for (var i = 0; i < count; i++) {
            dataPoints.push({ x: i, y: value });
          }
          
          var result = calculateYRange(dataPoints);
          
          // Should be centered on the value with ±10 range
          expect(result.min).to.equal(value - 10);
          expect(result.max).to.equal(value + 10);
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 3: should return default range for empty data', function() {
    var result = calculateYRange([]);
    expect(result.min).to.equal(0);
    expect(result.max).to.equal(100);
    
    var resultNull = calculateYRange(null);
    expect(resultNull.min).to.equal(0);
    expect(resultNull.max).to.equal(100);
  });
});

/**
 * **Feature: motor-curve-display, Property 2: Data buffer size constraint**
 * **Validates: Requirements 2.3**
 * 
 * For any sequence of data points added to the curve display, the LineSeries 
 * SHALL never contain points with x-values spanning more than 30 seconds.
 */

/**
 * Simulates the data buffer management logic from ParameterChart.qml
 * This mirrors the appendPoint function behavior for testing purposes
 */
class DataBuffer {
  constructor(historyDuration = 30, maxPoints = 300) {
    this.historyDuration = historyDuration;
    this.maxPoints = maxPoints;
    this.points = [];
  }

  appendPoint(x, y) {
    // Add new point
    this.points.push({ x: x, y: y });

    // Remove points outside the time window (Requirements 2.3)
    while (this.points.length > 0 && this.points[0].x < x - this.historyDuration) {
      this.points.shift();
    }

    // Limit maximum points
    while (this.points.length > this.maxPoints) {
      this.points.shift();
    }
  }

  clear() {
    this.points = [];
  }

  getTimeSpan() {
    if (this.points.length < 2) return 0;
    return this.points[this.points.length - 1].x - this.points[0].x;
  }

  count() {
    return this.points.length;
  }
}

describe('MotorCurveDisplay Data Buffer', function() {
  /**
   * **Feature: motor-curve-display, Property 2: Data buffer size constraint**
   * **Validates: Requirements 2.3**
   */
  it('Property 2: should never contain points spanning more than 30 seconds', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        // Generate a sequence of time values (monotonically increasing)
        fc.array(
          fc.double({ min: 0.1, max: 2.0, noNaN: true }),
          { minLength: 10, maxLength: 500 }
        ),
        // Generate corresponding y values
        fc.array(
          fc.double({ min: -1000, max: 1000, noNaN: true }),
          { minLength: 10, maxLength: 500 }
        ),
        function(timeDeltas, yValues) {
          var buffer = new DataBuffer(30, 300);
          var currentTime = 0;
          
          // Use the shorter array length
          var length = Math.min(timeDeltas.length, yValues.length);
          
          for (var i = 0; i < length; i++) {
            currentTime += timeDeltas[i];
            buffer.appendPoint(currentTime, yValues[i]);
            
            // After each append, verify the time span constraint
            var timeSpan = buffer.getTimeSpan();
            expect(timeSpan).to.be.at.most(30, 
              'Time span ' + timeSpan + ' exceeds 30 seconds at step ' + i);
          }
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 2: should maintain constraint even with rapid data additions', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        // Generate total time span (can be much larger than 30 seconds)
        fc.double({ min: 0, max: 120, noNaN: true }),
        // Generate number of points
        fc.integer({ min: 50, max: 400 }),
        function(totalTime, numPoints) {
          var buffer = new DataBuffer(30, 300);
          var timeStep = totalTime / numPoints;
          
          for (var i = 0; i < numPoints; i++) {
            var time = i * timeStep;
            buffer.appendPoint(time, Math.sin(time));
            
            // Verify constraint after each addition
            var timeSpan = buffer.getTimeSpan();
            expect(timeSpan).to.be.at.most(30);
          }
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 2: should respect maxPoints limit', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        fc.integer({ min: 10, max: 100 }),
        fc.integer({ min: 200, max: 600 }),
        function(maxPoints, numAdditions) {
          var buffer = new DataBuffer(30, maxPoints);
          
          for (var i = 0; i < numAdditions; i++) {
            // Add points with small time increments to avoid time-based removal
            buffer.appendPoint(i * 0.05, i);
          }
          
          // Buffer should never exceed maxPoints
          expect(buffer.count()).to.be.at.most(maxPoints);
        }
      ),
      { numRuns: 100 }
    );
  });
});

/**
 * **Feature: motor-curve-display, Property 4: Context change clears buffer**
 * **Validates: Requirements 5.1, 5.3**
 * 
 * For any change in motor ID or control type, all LineSeries SHALL be cleared 
 * (count becomes 0).
 */

/**
 * Simulates the MotorCurveDisplay component's buffer management
 */
class MotorCurveDisplaySimulator {
  constructor() {
    this.motorId = -1;
    this.controlType = '';
    this.speedBuffer = new DataBuffer();
    this.positionBuffer = new DataBuffer();
    this.torqueBuffer = new DataBuffer();
    this.voltageBuffer = new DataBuffer();
  }

  setMotorId(newId) {
    if (this.motorId !== newId) {
      this.motorId = newId;
      this.clearAllData();
    }
  }

  setControlType(newType) {
    if (this.controlType !== newType) {
      this.controlType = newType;
      this.clearAllData();
    }
  }

  clearAllData() {
    this.speedBuffer.clear();
    this.positionBuffer.clear();
    this.torqueBuffer.clear();
    this.voltageBuffer.clear();
  }

  addDataPoint(time, speed, position, torque, voltage) {
    this.speedBuffer.appendPoint(time, speed);
    this.positionBuffer.appendPoint(time, position);
    this.torqueBuffer.appendPoint(time, torque);
    this.voltageBuffer.appendPoint(time, voltage);
  }

  getTotalPointCount() {
    return this.speedBuffer.count() + 
           this.positionBuffer.count() + 
           this.torqueBuffer.count() + 
           this.voltageBuffer.count();
  }

  allBuffersEmpty() {
    return this.speedBuffer.count() === 0 &&
           this.positionBuffer.count() === 0 &&
           this.torqueBuffer.count() === 0 &&
           this.voltageBuffer.count() === 0;
  }
}

describe('MotorCurveDisplay Context Change', function() {
  /**
   * **Feature: motor-curve-display, Property 4: Context change clears buffer**
   * **Validates: Requirements 5.1, 5.3**
   */
  it('Property 4: should clear all buffers when motor ID changes', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        // Initial motor ID
        fc.integer({ min: 1, max: 10 }),
        // New motor ID (different from initial)
        fc.integer({ min: 1, max: 10 }),
        // Number of data points to add before change
        fc.integer({ min: 5, max: 50 }),
        function(initialId, newId, numPoints) {
          // Skip if IDs are the same (no context change)
          if (initialId === newId) return true;
          
          var display = new MotorCurveDisplaySimulator();
          display.setMotorId(initialId);
          
          // Add some data points
          for (var i = 0; i < numPoints; i++) {
            display.addDataPoint(i * 0.1, i, i * 2, i * 0.5, 24 + i * 0.1);
          }
          
          // Verify we have data
          expect(display.getTotalPointCount()).to.be.greaterThan(0);
          
          // Change motor ID
          display.setMotorId(newId);
          
          // All buffers should be cleared
          expect(display.allBuffersEmpty()).to.be.true;
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 4: should clear all buffers when control type changes', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        // Control types
        fc.constantFrom('motor', 'cylinder', 'camera'),
        fc.constantFrom('motor', 'cylinder', 'camera'),
        // Number of data points
        fc.integer({ min: 5, max: 50 }),
        function(initialType, newType, numPoints) {
          // Skip if types are the same
          if (initialType === newType) return true;
          
          var display = new MotorCurveDisplaySimulator();
          display.setControlType(initialType);
          
          // Add some data points
          for (var i = 0; i < numPoints; i++) {
            display.addDataPoint(i * 0.1, i, i * 2, i * 0.5, 24 + i * 0.1);
          }
          
          // Verify we have data
          expect(display.getTotalPointCount()).to.be.greaterThan(0);
          
          // Change control type
          display.setControlType(newType);
          
          // All buffers should be cleared
          expect(display.allBuffersEmpty()).to.be.true;
        }
      ),
      { numRuns: 100 }
    );
  });

  it('Property 4: should not clear buffers when setting same motor ID', function() {
    this.timeout(30000);
    
    fc.assert(
      fc.property(
        fc.integer({ min: 1, max: 10 }),
        fc.integer({ min: 5, max: 50 }),
        function(motorId, numPoints) {
          var display = new MotorCurveDisplaySimulator();
          display.setMotorId(motorId);
          
          // Add some data points
          for (var i = 0; i < numPoints; i++) {
            display.addDataPoint(i * 0.1, i, i * 2, i * 0.5, 24 + i * 0.1);
          }
          
          var countBefore = display.getTotalPointCount();
          
          // Set same motor ID again
          display.setMotorId(motorId);
          
          // Data should be preserved
          expect(display.getTotalPointCount()).to.equal(countBefore);
        }
      ),
      { numRuns: 100 }
    );
  });
});
