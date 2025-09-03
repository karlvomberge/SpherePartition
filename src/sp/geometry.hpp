#pragma once
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Delaunay_triangulation_on_sphere_2.h>
#include <CGAL/Delaunay_triangulation_on_sphere_traits_2.h>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtx/norm.hpp>
#include <unordered_map>
#include <vector>
#include <cmath>

namespace sp {

using K      = CGAL::Exact_predicates_inexact_constructions_kernel;
using Traits = CGAL::Delaunay_triangulation_on_sphere_traits_2<K>;
using DToS2  = CGAL::Delaunay_triangulation_on_sphere_2<Traits>;
using P3     = Traits::Point_3;

inline P3 unitize(const P3& p){
  const double n = std::sqrt(p.x()*p.x()+p.y()*p.y()+p.z()*p.z());
  return P3(p.x()/n, p.y()/n, p.z()/n);
}
inline glm::vec3 to_glm(const P3& p){
  return glm::normalize(glm::vec3(p.x(), p.y(), p.z()));
}
inline P3 to_p3(const glm::vec3& g){
  glm::vec3 n = glm::normalize(g);
  return P3(n.x, n.y, n.z);
}

// spherical linear interpolation (great-circle)
inline glm::vec3 slerp(const glm::vec3& a, const glm::vec3& b, float t){
  float d = glm::clamp(glm::dot(a,b), -1.0f, 1.0f);
  float om = std::acos(d);
  if (om < 1e-6f) return glm::normalize((1.0f - t)*a + t*b);
  float s = std::sin(om);
  return glm::normalize(std::sin((1.0f - t)*om)/s * a + std::sin(t*om)/s * b);
}

// Build spherical Delaunay (projects inputs to S²)
inline DToS2 build_triangulation(const std::vector<glm::vec3>& pts_unit){
  Traits traits(CGAL::ORIGIN, 1.0); // radius = 1
  DToS2 dt(traits);
  dt.clear();
  for (auto& g : pts_unit) dt.insert(to_p3(g));
  return dt;
}

// Extract indexed triangles with enforced outward CCW winding
inline void extract_tri_mesh(const DToS2& dt,
                             std::vector<glm::vec3>& verts,
                             std::vector<uint32_t>&  idx)
{
  verts.clear(); idx.clear();
  struct Hash {
    size_t operator()(const glm::vec3& v) const noexcept {
      auto q = [](double x){ return (int64_t)llround(x*1e9); };
      uint64_t h = 1469598103934665603ull;
      auto mix=[&](int64_t k){ h^=(uint64_t)k; h*=1099511628211ull; };
      glm::vec3 n = glm::normalize(v);
      mix(q(n.x)); mix(q(n.y)); mix(q(n.z));
      return (size_t)h;
    }
  };
  std::unordered_map<glm::vec3,uint32_t,Hash> vmap;
  auto add_v = [&](const glm::vec3& v){
    auto it = vmap.find(v);
    if (it!=vmap.end()) return it->second;
    uint32_t id = (uint32_t)verts.size();
    verts.push_back(glm::normalize(v));
    vmap.emplace(verts.back(), id);
    return id;
  };

  for (auto f=dt.finite_faces_begin(); f!=dt.finite_faces_end(); ++f){
    glm::vec3 a = to_glm(f->vertex(0)->point());
    glm::vec3 b = to_glm(f->vertex(1)->point());
    glm::vec3 c = to_glm(f->vertex(2)->point());
    // outward normal should align with sphere normal ~ position
    glm::vec3 n = glm::normalize(glm::cross(b-a, c-a));
    if (glm::dot(n, a) < 0.0f) std::swap(b,c);
    uint32_t ia = add_v(a), ib = add_v(b), ic = add_v(c);
    idx.push_back(ia); idx.push_back(ib); idx.push_back(ic);
  }
}

// Euler sanity check on sphere: V - E + F ~ 2
inline bool euler_ok(const DToS2& dt){
  size_t V=0,F=0,E=0;
  for (auto v=dt.finite_vertices_begin(); v!=dt.finite_vertices_end(); ++v) ++V;
  for (auto f=dt.finite_faces_begin();    f!=dt.finite_faces_end();    ++f) ++F;
  for (auto e=dt.finite_edges_begin();    e!=dt.finite_edges_end();    ++e) ++E;
  return (int)V - (int)E + (int)F == 2;
}

} // namespace sp
