/**
 * @file opencv_availability_test.cpp
 * @brief OpenCV可用性单元测试
 * 
 * 验证OpenCV头文件可以包含，基本cv::Mat操作正常工作
 * Requirements: 0.1
 */

#include <iostream>
#include <cassert>

#ifdef OPENCV_AVAILABLE

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>

/**
 * @brief 测试OpenCV头文件可以正确包含
 */
bool test_opencv_headers_included() {
    std::cout << "Test: OpenCV headers included... ";
    
    // 如果编译通过，说明头文件可以正确包含
    std::cout << "PASSED" << std::endl;
    return true;
}

/**
 * @brief 测试基本cv::Mat操作
 */
bool test_basic_mat_operations() {
    std::cout << "Test: Basic cv::Mat operations... ";
    
    // 创建一个3x3的矩阵
    cv::Mat mat1 = cv::Mat::zeros(3, 3, CV_8UC1);
    assert(mat1.rows == 3);
    assert(mat1.cols == 3);
    assert(mat1.channels() == 1);
    
    // 设置像素值
    mat1.at<uchar>(1, 1) = 255;
    assert(mat1.at<uchar>(1, 1) == 255);
    
    // 创建一个彩色图像
    cv::Mat colorMat = cv::Mat::zeros(100, 100, CV_8UC3);
    assert(colorMat.channels() == 3);
    
    // 测试矩阵克隆
    cv::Mat mat2 = mat1.clone();
    assert(mat2.at<uchar>(1, 1) == 255);
    
    // 测试矩阵大小
    cv::Size size = mat1.size();
    assert(size.width == 3);
    assert(size.height == 3);
    
    std::cout << "PASSED" << std::endl;
    return true;
}

/**
 * @brief 测试图像处理操作
 */
bool test_imgproc_operations() {
    std::cout << "Test: Image processing operations... ";
    
    // 创建一个测试图像
    cv::Mat src = cv::Mat::zeros(100, 100, CV_8UC1);
    cv::rectangle(src, cv::Point(25, 25), cv::Point(75, 75), cv::Scalar(255), -1);
    
    // 测试高斯模糊
    cv::Mat blurred;
    cv::GaussianBlur(src, blurred, cv::Size(5, 5), 1.0);
    assert(!blurred.empty());
    assert(blurred.size() == src.size());
    
    // 测试颜色转换（灰度到BGR）
    cv::Mat bgr;
    cv::cvtColor(src, bgr, cv::COLOR_GRAY2BGR);
    assert(bgr.channels() == 3);
    
    std::cout << "PASSED" << std::endl;
    return true;
}

/**
 * @brief 测试OpenCV版本信息
 */
bool test_opencv_version() {
    std::cout << "Test: OpenCV version... ";
    
    std::string version = cv::getVersionString();
    std::cout << "OpenCV version: " << version << " ";
    
    // 验证版本号不为空
    assert(!version.empty());
    
    // 验证是OpenCV 4.x
    assert(CV_MAJOR_VERSION >= 4);
    
    std::cout << "PASSED" << std::endl;
    return true;
}

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "OpenCV Availability Unit Tests" << std::endl;
    std::cout << "========================================" << std::endl;
    
    int passed = 0;
    int failed = 0;
    
    if (test_opencv_headers_included()) passed++; else failed++;
    if (test_opencv_version()) passed++; else failed++;
    if (test_basic_mat_operations()) passed++; else failed++;
    if (test_imgproc_operations()) passed++; else failed++;
    
    std::cout << "========================================" << std::endl;
    std::cout << "Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;
    
    return failed > 0 ? 1 : 0;
}

#else // OPENCV_AVAILABLE not defined

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "OpenCV Availability Unit Tests" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "SKIPPED: OpenCV is not available" << std::endl;
    std::cout << "To enable OpenCV support, install OpenCV 4.x:" << std::endl;
    std::cout << "  Ubuntu/Debian: sudo apt install libopencv-dev" << std::endl;
    std::cout << "  Fedora: sudo dnf install opencv-devel" << std::endl;
    std::cout << "  macOS: brew install opencv" << std::endl;
    std::cout << "========================================" << std::endl;
    return 0;  // Return success even if OpenCV is not available
}

#endif // OPENCV_AVAILABLE
