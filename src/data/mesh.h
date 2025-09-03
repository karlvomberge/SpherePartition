#pragma once
#include <vector>
#include <array>
#include <cstdint>

namespace SpherePartition {
namespace Data {

/// Simple mesh structure with positions, colors, and indexed triangles
struct Mesh {
    std::vector<std::array<float, 3>> positions;
    std::vector<std::array<float, 3>> colors;
    std::vector<std::array<uint32_t, 3>> indices;
    
    /// Clear all mesh data
    void clear();
    
    /// Get number of vertices
    size_t vertex_count() const { return positions.size(); }
    
    /// Get number of triangles
    size_t triangle_count() const { return indices.size(); }
    
    /// Check if mesh is empty
    bool empty() const { return positions.empty() || indices.empty(); }
};

} // namespace Data
} // namespace SpherePartition