#pragma once
#include "geometry.hpp"
#include <map>
#include <algorithm>

namespace sp {

struct VoronoiCell {
  glm::vec3 site;                 // generator on S²
  std::vector<glm::vec3> poly;    // CCW polygon vertices on S² (circumcenters)
};

// local 2D basis in tangent plane at s
inline void tangent_basis(const glm::vec3& s, glm::vec3& e1, glm::vec3& e2){
  glm::vec3 ref = (std::abs(s.z) < 0.9f) ? glm::vec3(0,0,1) : glm::vec3(0,1,0);
  e1 = glm::normalize(glm::cross(ref, s));
  e2 = glm::cross(s, e1);
}

// build Voronoi cells: circumcenters of incident faces, projected to S² and sorted around the site
inline std::vector<VoronoiCell> build_voronoi(const DToS2& dt){
  std::unordered_map<DToS2::Face_handle, glm::vec3> face_cc;
  face_cc.reserve( (size_t)std::distance(dt.finite_faces_begin(), dt.finite_faces_end()) );

  // precompute circumcenters (3D) and project to sphere surface
  for (auto f=dt.finite_faces_begin(); f!=dt.finite_faces_end(); ++f){
    const auto& A = f->vertex(0)->point();
    const auto& B = f->vertex(1)->point();
    const auto& C = f->vertex(2)->point();
    auto cc = CGAL::circumcenter(A,B,C); // 3-point circumcenter in 3D
    face_cc[f] = glm::normalize(glm::vec3(cc.x(), cc.y(), cc.z()));
  }

  std::vector<VoronoiCell> cells; cells.reserve(1024);
  for (auto v=dt.finite_vertices_begin(); v!=dt.finite_vertices_end(); ++v){
    glm::vec3 s = to_glm(v->point());
    std::vector<glm::vec3> ring;
    DToS2::Face_circulator fc = dt.incident_faces(v), done(fc);
    if(fc!=nullptr){
      do { if (!dt.is_infinite(fc)) ring.push_back(face_cc[fc]); }
      while(++fc != done);
    }
    if (ring.size() < 3) continue;

    glm::vec3 e1,e2; tangent_basis(s,e1,e2);
    auto ang = [&](const glm::vec3& p){ return std::atan2(glm::dot(p,e2), glm::dot(p,e1)); };
    std::sort(ring.begin(), ring.end(), [&](auto& a, auto& b){ return ang(a) < ang(b); });

    cells.push_back({s, std::move(ring)});
  }
  return cells;
}

} // namespace sp
