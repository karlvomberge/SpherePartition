#pragma once

// CGAL includes
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Delaunay_triangulation_3.h>
#include <CGAL/Triangulation_vertex_base_with_info_3.h>
#include <CGAL/Triangulation_cell_base_3.h>
#include <CGAL/convex_hull_3.h>
#include <CGAL/Polyhedron_3.h>
#include <CGAL/Delaunay_triangulation_on_sphere_2.h>
#include <CGAL/Projection_on_sphere_traits_3.h>
#include <CGAL/Delaunay_triangulation_on_sphere_traits_2.h>

namespace SpherePartition {
namespace Geometry {

// Define CGAL types
typedef CGAL::Exact_predicates_inexact_constructions_kernel K;
typedef K::FT FT;
typedef CGAL::Triangulation_vertex_base_with_info_3<unsigned int, K> Vb;
typedef CGAL::Triangulation_cell_base_3<K> Cb;
typedef CGAL::Triangulation_data_structure_3<Vb, Cb> Tds;
typedef CGAL::Delaunay_triangulation_3<K, Tds> Delaunay;
typedef CGAL::Polyhedron_3<K> Polyhedron;
typedef K::Point_3 Point_3;

// Spherical triangulation types
typedef CGAL::Projection_on_sphere_traits_3<K> Spherical_traits;
typedef CGAL::Delaunay_triangulation_on_sphere_2<Spherical_traits> Spherical_DT;
typedef Spherical_traits::Point_on_sphere_2 Point_on_sphere;

} // namespace Geometry
} // namespace SpherePartition