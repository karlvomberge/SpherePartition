#include "test_framework.h"
#include "../src/data/land_plot.h"

using namespace TestFramework;
using namespace SpherePartition::Data;
using namespace SpherePartition::Geometry;

TestResults results;

void test_land_plot_creation() {
    LandPlot plot;
    
    ASSERT_EQ(-1, plot.plot_id, "Default plot ID should be -1");
    ASSERT_EQ(0.0, plot.area, "Default area should be 0");
    ASSERT_EQ("", plot.owner, "Default owner should be empty");
    ASSERT_TRUE(plot.land_use == LandUseType::UNDEVELOPED, "Default land use should be undeveloped");
}

void test_land_use_string_conversion() {
    LandPlot plot;
    
    plot.land_use = LandUseType::RESIDENTIAL;
    ASSERT_EQ("Residential", plot.land_use_to_string(), "Should convert residential correctly");
    
    plot.land_use = LandUseType::COMMERCIAL;
    ASSERT_EQ("Commercial", plot.land_use_to_string(), "Should convert commercial correctly");
    
    plot.land_use = LandUseType::PROTECTED;
    ASSERT_EQ("Protected", plot.land_use_to_string(), "Should convert protected correctly");
}

void test_centroid_calculation() {
    LandPlot plot;
    
    // Create a simple triangle on the sphere
    plot.boundary_points = {
        Point_3(1.0, 0.0, 0.0),
        Point_3(0.0, 1.0, 0.0),
        Point_3(0.0, 0.0, 1.0)
    };
    
    Point_3 centroid = plot.calculate_centroid();
    
    // Centroid should be normalized to unit sphere
    double length = std::sqrt(centroid.x() * centroid.x() + 
                             centroid.y() * centroid.y() + 
                             centroid.z() * centroid.z());
    
    ASSERT_NEAR(1.0, length, 1e-10, "Centroid should be on unit sphere");
}

void test_geographic_conversion() {
    LandPlot plot;
    
    // Add points at known geographic locations
    plot.boundary_points = {
        Point_3(1.0, 0.0, 0.0),   // Equator, 0° longitude
        Point_3(0.0, 1.0, 0.0),   // Equator, 90° longitude
        Point_3(0.0, 0.0, 1.0)    // North pole
    };
    
    auto geographic = plot.boundary_to_geographic();
    
    ASSERT_EQ(3, geographic.size(), "Should convert all points");
    
    // Check first point (equator, 0° longitude)
    ASSERT_NEAR(0.0, geographic[0][0], 1e-10, "First point should be at equator (lat=0)");
    ASSERT_NEAR(0.0, geographic[0][1], 1e-10, "First point should be at 0° longitude");
    
    // Check second point (equator, 90° longitude)
    ASSERT_NEAR(0.0, geographic[1][0], 1e-10, "Second point should be at equator (lat=0)");
    ASSERT_NEAR(90.0, geographic[1][1], 1e-10, "Second point should be at 90° longitude");
    
    // Check third point (north pole)
    ASSERT_NEAR(90.0, geographic[2][0], 1e-10, "Third point should be at north pole (lat=90)");
}

int main() {
    std::cout << "Testing Land Plot Data Structure...\n" << std::endl;
    
    test_land_plot_creation();
    test_land_use_string_conversion();
    test_centroid_calculation();
    test_geographic_conversion();
    
    results.print_summary();
    
    return results.all_passed() ? 0 : 1;
}