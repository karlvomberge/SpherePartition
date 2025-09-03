// Program to generate step-by-step visualization data and save as text files
// This allows analysis without requiring GUI/OpenGL

#include "src/core/fibonacci_sphere.h"
#include "src/core/error_handling.h"
#include <iostream>
#include <fstream>
#include <random>

using namespace SpherePartition::Core;

void savePointsToFile(const std::vector<std::array<double, 3>>& points, const std::string& filename) {
    std::ofstream file(filename);
    file << "# Fibonacci Sphere Points (x, y, z)\n";
    for (const auto& point : points) {
        file << point[0] << " " << point[1] << " " << point[2] << "\n";
    }
    std::cout << "Saved " << points.size() << " points to " << filename << std::endl;
}

int main() {
    std::cout << "Generating step-by-step visualization data...\n" << std::endl;
    
    int numPoints = 1200;
    std::mt19937 rng(42);
    
    try {
        // Step 1: Generate Fibonacci points
        std::cout << "Step 1: Generating Fibonacci sphere points..." << std::endl;
        auto fibPoints = fibonacci_sphere(numPoints);
        savePointsToFile(fibPoints, "step1_fibonacci_points.txt");
        
        std::cout << "\nStep-by-step data generation completed!" << std::endl;
        std::cout << "Files created:" << std::endl;
        std::cout << "- step1_fibonacci_points.txt (Fibonacci point cloud)" << std::endl;
        
        std::cout << "\nTo visualize these steps, run the main application:" << std::endl;
        std::cout << "DISPLAY=:0 ./SpherePartition" << std::endl;
        std::cout << "Then press 'T' to enter tutorial mode and use LEFT/RIGHT arrows" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}