#include "land_plot.h"
#include "../core/error_handling.h"
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace SpherePartition {
namespace Data {

LandPlot::LandPlot() 
    : plot_id(-1)
    , area(0.0)
    , centroid(0, 0, 0)
    , owner("")
    , assessed_value(0.0)
    , land_use(LandUseType::UNDEVELOPED)
    , color{0.5f, 0.5f, 0.5f}
    , description("")
{
}

double LandPlot::calculate_area() const {
    if (boundary_points.size() < 3) return 0.0;
    
    // Calculate spherical area using spherical excess formula
    // For small plots on unit sphere, approximate with planar area
    double total_area = 0.0;
    const size_t n = boundary_points.size();
    
    for (size_t i = 0; i < n; ++i) {
        const auto& p1 = boundary_points[i];
        const auto& p2 = boundary_points[(i + 1) % n];
        
        // Cross product for triangle area (centroid to consecutive boundary points)
        auto v1 = Geometry::Point_3(p1.x() - centroid.x(), p1.y() - centroid.y(), p1.z() - centroid.z());
        auto v2 = Geometry::Point_3(p2.x() - centroid.x(), p2.y() - centroid.y(), p2.z() - centroid.z());
        
        double cross_x = v1.y() * v2.z() - v1.z() * v2.y();
        double cross_y = v1.z() * v2.x() - v1.x() * v2.z();
        double cross_z = v1.x() * v2.y() - v1.y() * v2.x();
        
        total_area += 0.5 * std::sqrt(cross_x * cross_x + cross_y * cross_y + cross_z * cross_z);
    }
    
    return total_area;
}

Geometry::Point_3 LandPlot::calculate_centroid() const {
    if (boundary_points.empty()) return Geometry::Point_3(0, 0, 0);
    
    double x = 0, y = 0, z = 0;
    for (const auto& point : boundary_points) {
        x += point.x();
        y += point.y();
        z += point.z();
    }
    
    const double n = static_cast<double>(boundary_points.size());
    Geometry::Point_3 avg_point(x / n, y / n, z / n);
    
    // Normalize to sphere surface
    double length = std::sqrt(avg_point.x() * avg_point.x() + 
                             avg_point.y() * avg_point.y() + 
                             avg_point.z() * avg_point.z());
    
    if (length > 0) {
        return Geometry::Point_3(avg_point.x() / length, 
                                avg_point.y() / length, 
                                avg_point.z() / length);
    }
    
    return Geometry::Point_3(1, 0, 0); // Default to (1,0,0)
}

bool LandPlot::contains_point(const Geometry::Point_3& point) const {
    // Simplified point-in-polygon test for spherical surface
    // This is a basic implementation - more sophisticated algorithms exist
    // for spherical geometry
    
    if (boundary_points.size() < 3) return false;
    
    // Use winding number algorithm adapted for sphere
    // For now, use a simple distance-based approximation
    double min_distance = std::numeric_limits<double>::max();
    
    for (const auto& boundary_point : boundary_points) {
        double dx = point.x() - boundary_point.x();
        double dy = point.y() - boundary_point.y();  
        double dz = point.z() - boundary_point.z();
        double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        min_distance = std::min(min_distance, distance);
    }
    
    // If point is very close to boundary, consider it inside
    return min_distance < 0.1; // Adjust threshold as needed
}

std::string LandPlot::land_use_to_string() const {
    switch (land_use) {
        case LandUseType::RESIDENTIAL: return "Residential";
        case LandUseType::COMMERCIAL: return "Commercial";
        case LandUseType::INDUSTRIAL: return "Industrial";
        case LandUseType::AGRICULTURAL: return "Agricultural";
        case LandUseType::PROTECTED: return "Protected";
        case LandUseType::RECREATIONAL: return "Recreational";
        case LandUseType::MIXED_USE: return "Mixed Use";
        case LandUseType::UNDEVELOPED: return "Undeveloped";
        default: return "Unknown";
    }
}

std::vector<std::array<double, 2>> LandPlot::boundary_to_geographic() const {
    std::vector<std::array<double, 2>> geographic_coords;
    geographic_coords.reserve(boundary_points.size());
    
    for (const auto& point : boundary_points) {
        // Convert from Cartesian to spherical coordinates
        double longitude = std::atan2(point.y(), point.x()) * 180.0 / M_PI;
        double latitude = std::asin(std::clamp(point.z(), -1.0, 1.0)) * 180.0 / M_PI;
        
        geographic_coords.push_back({latitude, longitude});
    }
    
    return geographic_coords;
}

} // namespace Data
} // namespace SpherePartition