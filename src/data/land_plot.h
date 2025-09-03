#pragma once
#include "../geometry/cgal_types.h"
#include <vector>
#include <string>
#include <array>

namespace SpherePartition {
namespace Data {

enum class LandUseType {
    RESIDENTIAL,
    COMMERCIAL,
    INDUSTRIAL,
    AGRICULTURAL,
    PROTECTED,
    RECREATIONAL,
    MIXED_USE,
    UNDEVELOPED
};

/// Represents a land plot on the spherical surface
struct LandPlot {
    int plot_id;
    double area;
    Geometry::Point_3 centroid;
    std::vector<Geometry::Point_3> boundary_points;
    
    // Property information
    std::string owner;
    double assessed_value;
    LandUseType land_use;
    
    // Visual properties
    std::array<float, 3> color;
    
    // Metadata
    std::string description;
    std::vector<std::string> tags;
    
    LandPlot();
    
    /// Calculate the area of the plot based on boundary points
    double calculate_area() const;
    
    /// Calculate the centroid from boundary points
    Geometry::Point_3 calculate_centroid() const;
    
    /// Check if a point is inside the plot boundary
    bool contains_point(const Geometry::Point_3& point) const;
    
    /// Convert land use type to string
    std::string land_use_to_string() const;
    
    /// Convert from spherical coordinates to geographic (lat/lon)
    std::vector<std::array<double, 2>> boundary_to_geographic() const;
};

} // namespace Data
} // namespace SpherePartition