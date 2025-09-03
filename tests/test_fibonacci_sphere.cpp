#include "test_framework.h"
#include "../src/core/fibonacci_sphere.h"
#include <cmath>

using namespace TestFramework;
using namespace SpherePartition::Core;

TestResults results;

void test_basic_generation() {
    auto points = fibonacci_sphere(100);
    
    ASSERT_EQ(100, points.size(), "Should generate exact number of points requested");
    
    // Check that all points are on unit sphere (within tolerance)
    for (const auto& point : points) {
        double length = std::sqrt(point[0]*point[0] + point[1]*point[1] + point[2]*point[2]);
        ASSERT_NEAR(1.0, length, 1e-10, "All points should be on unit sphere");
    }
}

void test_edge_cases() {
    auto zero_points = fibonacci_sphere(0);
    ASSERT_EQ(0, zero_points.size(), "Zero points should return empty vector");
    
    auto one_point = fibonacci_sphere(1);
    ASSERT_EQ(1, one_point.size(), "One point should return single point");
    
    // Single point should still be on unit sphere
    if (!one_point.empty()) {
        const auto& point = one_point[0];
        double length = std::sqrt(point[0]*point[0] + point[1]*point[1] + point[2]*point[2]);
        ASSERT_NEAR(1.0, length, 1e-10, "Single point should be on unit sphere");
    }
}

void test_distribution_quality() {
    auto points = fibonacci_sphere(1000);
    
    // Check that points span the full range [-1, 1] for each coordinate
    double min_x = 1.0, max_x = -1.0;
    double min_y = 1.0, max_y = -1.0; 
    double min_z = 1.0, max_z = -1.0;
    
    for (const auto& point : points) {
        min_x = std::min(min_x, point[0]);
        max_x = std::max(max_x, point[0]);
        min_y = std::min(min_y, point[1]);
        max_y = std::max(max_y, point[1]);
        min_z = std::min(min_z, point[2]);
        max_z = std::max(max_z, point[2]);
    }
    
    // Points should span most of the sphere
    ASSERT_TRUE(max_x - min_x > 1.8, "X coordinates should span most of [-1,1]");
    ASSERT_TRUE(max_y - min_y > 1.8, "Y coordinates should span most of [-1,1]");
    ASSERT_TRUE(max_z - min_z > 1.8, "Z coordinates should span most of [-1,1]");
}

int main() {
    std::cout << "Testing Fibonacci Sphere Generation...\n" << std::endl;
    
    test_basic_generation();
    test_edge_cases(); 
    test_distribution_quality();
    
    results.print_summary();
    
    return results.all_passed() ? 0 : 1;
}