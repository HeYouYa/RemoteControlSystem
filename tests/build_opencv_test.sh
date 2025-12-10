#!/bin/bash
# Build script for OpenCV availability test
# Requirements: 0.1

set -e

echo "Building OpenCV availability test..."

# Check if OpenCV is available via pkg-config
if pkg-config --exists opencv4; then
    echo "OpenCV 4.x found via pkg-config"
    OPENCV_CFLAGS=$(pkg-config --cflags opencv4)
    OPENCV_LIBS=$(pkg-config --libs opencv4)
    OPENCV_DEFINE="-DOPENCV_AVAILABLE=1"
else
    echo "OpenCV 4.x not found, building without OpenCV support"
    OPENCV_CFLAGS=""
    OPENCV_LIBS=""
    OPENCV_DEFINE=""
fi

# Compile the test
g++ -std=c++17 -o opencv_availability_test \
    opencv_availability_test.cpp \
    $OPENCV_DEFINE \
    $OPENCV_CFLAGS \
    $OPENCV_LIBS

echo "Build successful!"
echo ""
echo "Running test..."
./opencv_availability_test
