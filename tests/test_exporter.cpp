#include "test_framework.h"
#include "../src/data/exporter.h"
#include "../src/data/mesh.h"
#include "../src/data/land_plot.h"
#include <fstream>
#include <filesystem>

using namespace TestFramework;
using namespace SpherePartition::Data;

TestResults results;

void test_obj_export() {
    Mesh mesh;
    
    // Create simple triangle
    mesh.positions = {{0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}};
    mesh.colors = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    mesh.indices = {{0, 1, 2}};
    
    std::string filename = "test_output.obj";
    bool success = Exporter::export_to_obj(mesh, filename);
    
    ASSERT_TRUE(success, "OBJ export should succeed");
    
    // Check file exists and has content
    if (std::filesystem::exists(filename)) {
        std::ifstream file(filename);
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        file.close();
        
        ASSERT_TRUE(content.find("v ") != std::string::npos, "OBJ file should contain vertices");
        ASSERT_TRUE(content.find("f ") != std::string::npos, "OBJ file should contain faces");
        
        // Cleanup
        std::filesystem::remove(filename);
    }
}

void test_csv_export() {
    std::vector<LandPlot> plots;
    
    LandPlot plot;
    plot.plot_id = 1;
    plot.area = 0.5;
    plot.owner = "Test Owner";
    plot.assessed_value = 1000.0;
    plot.description = "Test plot";
    plots.push_back(plot);
    
    std::string filename = "test_output.csv";
    bool success = Exporter::export_to_csv(plots, filename);
    
    ASSERT_TRUE(success, "CSV export should succeed");
    
    // Check file exists and has content
    if (std::filesystem::exists(filename)) {
        std::ifstream file(filename);
        std::string content((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        file.close();
        
        ASSERT_TRUE(content.find("plot_id") != std::string::npos, "CSV should contain header");
        ASSERT_TRUE(content.find("Test Owner") != std::string::npos, "CSV should contain data");
        
        // Cleanup
        std::filesystem::remove(filename);
    }
}

int main() {
    std::cout << "Testing Export Functionality...\n" << std::endl;
    
    test_obj_export();
    test_csv_export();
    
    results.print_summary();
    
    return results.all_passed() ? 0 : 1;
}