#pragma once
#include "geometry.hpp"
#include "voronoi.hpp"

namespace sp {

inline double ang(const glm::vec3& u, const glm::vec3& v){
  return std::acos(glm::clamp(glm::dot(u,v), -1.0f, 1.0f));
}

// spherical triangle area via l’Huilier (spherical excess)
inline double tri_area_spherical(const glm::vec3& A,
                                 const glm::vec3& B,
                                 const glm::vec3& C){
  double a = ang(B,C), b = ang(C,A), c = ang(A,B);
  double s = 0.5*(a+b+c);
  double t = std::tan(s/2)*std::tan((s-a)/2)*std::tan((s-b)/2)*std::tan((s-c)/2);
  return 4.0*std::atan(std::sqrt(std::max(0.0, t)));
}

// direction of “centroid” for a spherical polygon by area-weighted triangle fan
inline glm::vec3 spherical_polygon_centroid_dir(const std::vector<glm::vec3>& poly){
  glm::vec3 acc(0);
  for (size_t i=1;i+1<poly.size();++i){
    double area = tri_area_spherical(poly[0], poly[i], poly[i+1]);
    glm::vec3 dir = glm::normalize(poly[0] + poly[i] + poly[i+1]);
    acc += (float)area * dir;
  }
  return glm::normalize(acc);
}

// one Lloyd iteration: returns new unit sites
inline std::vector<glm::vec3> lloyd_step(const DToS2& dt, float alpha=0.5f){
  auto cells = build_voronoi(dt);
  std::vector<glm::vec3> out; out.reserve(cells.size());
  for (auto& c : cells){
    glm::vec3 target = spherical_polygon_centroid_dir(c.poly);
    out.push_back(slerp(c.site, target, alpha)); // stays on S²
  }
  return out;
}

} // namespace sp
