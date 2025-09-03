#pragma once
#include <vector>
#include <array>

namespace SpherePartition {
namespace Core {

/// Generate uniformly distributed points on a unit sphere using Fibonacci spiral
/// @param n Number of points to generate
/// @return Vector of 3D points on unit sphere
std::vector<std::array<double, 3>> fibonacci_sphere(int n);

} // namespace Core
} // namespace SpherePartition