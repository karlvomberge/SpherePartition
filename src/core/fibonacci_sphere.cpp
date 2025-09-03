#include "fibonacci_sphere.h"
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace SpherePartition {
namespace Core {

std::vector<std::array<double, 3>> fibonacci_sphere(int n) {
    std::vector<std::array<double, 3>> points;
    points.reserve(n);
    
    const double phi = (1.0 + std::sqrt(5.0)) / 2.0;  // Golden ratio
    const double ga = 2.0 - phi;  // Golden angle

    for (int i = 0; i < n; ++i) {
        double z = 1.0 - 2.0 * (i + 0.5) / n;
        double r = std::sqrt(std::max(0.0, 1.0 - z * z));
        double theta = 2.0 * M_PI * (std::fmod(i * ga, 1.0));

        double x = r * std::cos(theta);
        double y = r * std::sin(theta);
        points.push_back({x, y, z});
    }
    return points;
}

} // namespace Core
} // namespace SpherePartition