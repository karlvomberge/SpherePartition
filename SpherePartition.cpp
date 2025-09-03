// ModernSpherePartition.cpp — modernized version with core profile OpenGL
// Uses GLFW + OpenGL CORE profile with shaders and VAOs
// Build (Linux):
//   sudo apt-get install libglfw3-dev
//   g++ ModernSpherePartition.cpp -std=c++17 -O2 -Wall \
//      $(pkg-config --cflags --libs glfw3) -lGL -o ModernSpherePartition

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <vector>
#include <iostream>
#include <string>
#include <random>
#include <unordered_set>
#include <unordered_map>
#include <queue>
#include <algorithm>
#include <set>

#include "src/sp/geometry.hpp"
#include "src/sp/voronoi.hpp"
#include "src/sp/lloyd.hpp"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Patch generation parameters  
const double TARGET_PATCH_AREA = 0.02;     // Average patch area (about 4 triangles)
const double AREA_STD_DEVIATION = 0.5;     // 50% standard deviation  
const int MIN_TRIANGLES_PER_PATCH = 5;
const int MAX_TRIANGLES_PER_PATCH = 15;

// Dynamic resolution control
const int MIN_POINTS = 200;
const int MAX_POINTS = 5000;
const int RESOLUTION_STEP = 200;

// CGAL includes
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Delaunay_triangulation_3.h>
#include <CGAL/Triangulation_vertex_base_with_info_3.h>
#include <CGAL/Triangulation_cell_base_3.h>
#include <CGAL/convex_hull_3.h>
#include <CGAL/Polyhedron_3.h>
// Spherical triangulation includes
#include <CGAL/Delaunay_triangulation_on_sphere_2.h>
#include <CGAL/Projection_on_sphere_traits_3.h>
#include <CGAL/Delaunay_triangulation_on_sphere_traits_2.h>
#include <CGAL/Projection_on_sphere_traits_3.h>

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
// Using sp::Traits and sp::DToS2 from src/sp/geometry.hpp
typedef sp::Traits::Point_on_sphere_2 Point_on_sphere;

// Modern OpenGL: Vertex shader source
const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 position;
layout (location = 1) in vec3 color;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 fragColor;

void main() {
    gl_Position = projection * view * model * vec4(position, 1.0);
    fragColor = color;
}
)";

// Modern OpenGL: Fragment shader source
const char* fragmentShaderSource = R"(
#version 330 core
in vec3 fragColor;
out vec4 FragColor;

void main() {
    FragColor = vec4(fragColor, 1.0);
}
)";

// OpenGL error checking function
void checkOpenGLError(const std::string& operation) {
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        std::cerr << "OpenGL error after " << operation << ": " << error << std::endl;
    }
}

// Shader compilation function
unsigned int compileShader(unsigned int type, const char* source) {
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    
    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        std::cerr << "Shader compilation failed: " << infoLog << std::endl;
    }
    
    return shader;
}

// Shader program creation function
unsigned int createShaderProgram() {
    unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
    
    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);
    
    int success;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(shaderProgram, 512, nullptr, infoLog);
        std::cerr << "Shader program linking failed: " << infoLog << std::endl;
    }
    
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    
    return shaderProgram;
}

// Matrix multiplication function (4x4 matrices)
void multiplyMatrix4(const float* a, const float* b, float* result) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            result[i * 4 + j] = 0;
            for (int k = 0; k < 4; k++) {
                result[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
            }
        }
    }
}

// Create perspective projection matrix
void createPerspectiveMatrix(float* matrix, float fovy, float aspect, float zNear, float zFar) {
    float f = 1.0f / std::tan(fovy * 0.5f * M_PI / 180.0f);
    
    // Initialize to zero
    for (int i = 0; i < 16; i++) matrix[i] = 0.0f;
    
    matrix[0] = f / aspect;
    matrix[5] = f;
    matrix[10] = (zFar + zNear) / (zNear - zFar);
    matrix[11] = -1.0f;
    matrix[14] = (2.0f * zFar * zNear) / (zNear - zFar);
}

// Create translation matrix
void createTranslationMatrix(float* matrix, float x, float y, float z) {
    // Identity matrix
    for (int i = 0; i < 16; i++) matrix[i] = 0.0f;
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
    
    // Translation
    matrix[12] = x;
    matrix[13] = y;
    matrix[14] = z;
}

// Create rotation matrix around Y axis
void createRotationYMatrix(float* matrix, float angle) {
    float radians = angle * M_PI / 180.0f;
    float cosA = std::cos(radians);
    float sinA = std::sin(radians);
    
    // Identity matrix
    for (int i = 0; i < 16; i++) matrix[i] = 0.0f;
    matrix[0] = cosA;  matrix[2] = sinA;
    matrix[5] = 1.0f;
    matrix[8] = -sinA; matrix[10] = cosA;
    matrix[15] = 1.0f;
}

// Fibonacci sphere function
std::vector<std::vector<double>> fibonacci_sphere(int n) {
    std::vector<std::vector<double>> points;
    double phi = (1.0 + std::sqrt(5.0)) / 2.0;
    double ga = 2.0 - phi;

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

struct RenderData {
    unsigned int VAO, VBO, EBO; // Added EBO
    std::vector<float> vertices;
    std::vector<uint32_t> indices; // Added indices
    size_t vertexCount; // This will be the count of vertices in 'vertices'
    size_t indexCount; // New: count of indices in 'indices'
    GLenum renderMode = GL_TRIANGLES;  // Default to triangles, can be GL_LINES for wireframe
};

// Triangle structure for patch generation
struct Triangle {
    Point_3 vertices[3];
    double area;
    int patchId;
    
    Triangle(const Point_3& v1, const Point_3& v2, const Point_3& v3) 
        : vertices{v1, v2, v3}, patchId(-1) {
        // Calculate area using cross product
        auto edge1 = Point_3(v2.x() - v1.x(), v2.y() - v1.y(), v2.z() - v1.z());
        auto edge2 = Point_3(v3.x() - v1.x(), v3.y() - v1.y(), v3.z() - v1.z());
        
        double cross_x = edge1.y() * edge2.z() - edge1.z() * edge2.y();
        double cross_y = edge1.z() * edge2.x() - edge1.x() * edge2.z();
        double cross_z = edge1.x() * edge2.y() - edge1.y() * edge2.x();
        
        area = 0.5 * std::sqrt(cross_x * cross_x + cross_y * cross_y + cross_z * cross_z);
    }
    
    Point_3 centroid() const {
        return Point_3((vertices[0].x() + vertices[1].x() + vertices[2].x()) / 3.0,
                       (vertices[0].y() + vertices[1].y() + vertices[2].y()) / 3.0,
                       (vertices[0].z() + vertices[1].z() + vertices[2].z()) / 3.0);
    }
};

// Patch structure
struct Patch {
    std::vector<int> triangleIds;
    double totalArea;
    Point_3 centroid;
    std::vector<float> color;  // RGB color for visualization
    
    Patch() : totalArea(0.0), color{0.5f, 0.5f, 0.5f} {}
    
    void calculateCentroid(const std::vector<Triangle>& triangles) {
        double x = 0, y = 0, z = 0, totalWeight = 0;
        for (int id : triangleIds) {
            const auto& tri = triangles[id];
            auto triCentroid = tri.centroid();
            double weight = tri.area;
            x += triCentroid.x() * weight;
            y += triCentroid.y() * weight;
            z += triCentroid.z() * weight;
            totalWeight += weight;
        }
        if (totalWeight > 0) {
            centroid = Point_3(x / totalWeight, y / totalWeight, z / totalWeight);
        }
    }
    
    void generateRandomColor(std::mt19937& rng) {
        std::uniform_real_distribution<float> colorDist(0.3f, 1.0f);
        color[0] = colorDist(rng);
        color[1] = colorDist(rng);
        color[2] = colorDist(rng);
    }
};

// Spherical Voronoi patch structure
struct SphericalVoronoiPatch {
    Point_on_sphere generator;  // Generator point (centroid)
    std::vector<Point_on_sphere> boundary;  // Boundary vertices
    double area;
    std::vector<float> color;  // RGB color for visualization
    
    SphericalVoronoiPatch() : area(0.0), color{0.5f, 0.5f, 0.5f} {}
    
    void generateRandomColor(std::mt19937& rng) {
        std::uniform_real_distribution<float> colorDist(0.3f, 1.0f);
        color[0] = colorDist(rng);
        color[1] = colorDist(rng);
        color[2] = colorDist(rng);
    }
};

// Simple mesh (positions + per-vertex color), triangles indexed by triples
struct Mesh {
    std::vector<std::array<float,3>> positions;
    std::vector<std::array<float,3>> colors;
    std::vector<std::array<uint32_t,3>> indices; // Back to triples for triangles
    std::vector<uint32_t> line_indices; // New: for line drawing
};

// A Voronoi cell on the sphere
struct SphericalCell {
    std::vector<Point_3> vertices_on_sphere; // ordered CCW around the site (dual of incident faces)
    sp::DToS2::Vertex_handle vh;                 // vertex handle for stable mapping
    Point_3 site;                             // generator (on unit sphere)
    std::array<float,3> color;                // stable color per site
};

// Lloyd step: move each generator toward geodesic centroid of its Voronoi cell; return new generators and max move (radians).
// Also returns a mapping from new vertex handles to original indices after reinsertion (to keep colors stable).
struct LloydStepOut {
    std::vector<Point_3> new_sites;
    long double max_move = 0.0L;
};

// High level Lloyd relaxation loop. Returns final triangulation and a handle->index map for stable colors.
struct LloydResult {
    sp::DToS2 dt;
    std::unordered_map<sp::DToS2::Vertex_handle, size_t> vh_to_index;
};

// Utilities ------------------------------------------------------------------------------------

static inline Point_3 normalize_to_sphere(const Point_3& p) {
    long double xd = CGAL::to_double(p.x());
    long double yd = CGAL::to_double(p.y());
    long double zd = CGAL::to_double(p.z());
    long double n = std::sqrt(xd*xd + yd*yd + zd*zd);
    if (n == 0.0L) return Point_3(1,0,0);
    return Point_3(static_cast<FT>(xd/n), static_cast<FT>(yd/n), static_cast<FT>(zd/n));
}

static inline long double dot(const Point_3& a, const Point_3& b) {
    long double ax = CGAL::to_double(a.x());
    long double ay = CGAL::to_double(a.y());
    long double az = CGAL::to_double(a.z());
    long double bx = CGAL::to_double(b.x());
    long double by = CGAL::to_double(b.y());
    long double bz = CGAL::to_double(b.z());
    return ax*bx + ay*by + az*bz;
}

static inline std::array<long double,3> cross_ld(const Point_3& a, const Point_3& b) {
    long double ax = CGAL::to_double(a.x());
    long double ay = CGAL::to_double(a.y());
    long double az = CGAL::to_double(a.z());
    long double bx = CGAL::to_double(b.x());
    long double by = CGAL::to_double(b.y());
    long double bz = CGAL::to_double(b.z());
    return { ay*bz - az*by, az*bx - ax*bz, ax*by - ay*bx };
}

static inline long double norm_ld(const std::array<long double,3>& v) {
    return std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
}

static inline Point_3 from_ld(const std::array<long double,3>& v) {
    return Point_3(static_cast<FT>(v[0]), static_cast<FT>(v[1]), static_cast<FT>(v[2]));
}

// Great-circle SLERP between unit vectors a,b (t in [0,1])
static Point_3 slerp(const Point_3& a, const Point_3& b, long double t) {
    long double cosAB = std::clamp(dot(a,b), (long double)-1.0, (long double)1.0);
    long double theta = std::acos(cosAB);
    if (theta < 1e-12L) return a; // nearly identical
    long double s = std::sin(theta);
    long double w1 = std::sin((1-t)*theta)/s;
    long double w2 = std::sin(t*theta)/s;
    long double ax = CGAL::to_double(a.x());
    long double ay = CGAL::to_double(a.y());
    long double az = CGAL::to_double(a.z());
    long double bx = CGAL::to_double(b.x());
    long double by = CGAL::to_double(b.y());
    long double bz = CGAL::to_double(b.z());
    Point_3 p(static_cast<FT>(ax*w1 + bx*w2), static_cast<FT>(ay*w1 + by*w2), static_cast<FT>(az*w1 + bz*w2));
    return normalize_to_sphere(p);
}

// Geodesic distance (radians) on unit sphere
static long double geodesic_distance(const Point_3& a, const Point_3& b) {
    long double c = std::clamp(dot(a,b), (long double)-1.0, (long double)1.0);
    return std::acos(c);
}

// Chamberlain–Duquette-style vector-area centroid direction for a spherical polygon with great-circle edges.
// Good for small-ish convex cells (Lloyd will quickly make them so). Returns unit vector (Point_3).
static Point_3 spherical_polygon_centroid_direction(const std::vector<Point_3>& poly) {
    if (poly.size() < 3) {
        if (poly.empty()) return Point_3(1,0,0);
        if (poly.size()==1) return poly[0];
        return normalize_to_sphere(Point_3(static_cast<FT>(CGAL::to_double(poly[0].x())+CGAL::to_double(poly[1].x())),
                                           static_cast<FT>(CGAL::to_double(poly[0].y())+CGAL::to_double(poly[1].y())),
                                           static_cast<FT>(CGAL::to_double(poly[0].z())+CGAL::to_double(poly[1].z()))));
    }
    std::array<long double,3> accum = {0,0,0};
    const size_t n = poly.size();
    for (size_t i=0; i<n; ++i) {
        const Point_3& p = poly[i];
        const Point_3& q = poly[(i+1)%n];
        auto c = cross_ld(p,q);
        long double d = std::clamp(dot(p,q), (long double)-1.0, (long double)1.0);
        long double ang = std::atan2(norm_ld(c), d); // unsigned angle between p and q
        if (ang > 0) {         
            accum[0] += c[0] * (ang);
            accum[1] += c[1] * (ang);
            accum[2] += c[2] * (ang);
        }
    }
    long double nrm = norm_ld(accum);
    if (nrm < 1e-18L) {
        // fallback: normalized arithmetic mean
        std::array<long double,3> s{0,0,0};
        for (auto& v : poly) {
            s[0] += CGAL::to_double(v.x());
            s[1] += CGAL::to_double(v.y());
            s[2] += CGAL::to_double(v.z());
        }
        return normalize_to_sphere(from_ld(s));
    }
    return normalize_to_sphere(from_ld(accum));
}

// Compute Voronoi cell polygon around a site (vertex v) as the ordered list of dual_on_sphere(face) points.
static std::vector<Point_3> voronoi_cell_vertices_ccw(const sp::DToS2& dt, sp::DToS2::Vertex_handle v) {
    std::vector<Point_3> verts;
    auto fc = dt.incident_faces(v);
    if (fc == 0) return verts;
    auto start = fc;
    do {
        if (!dt.is_ghost(fc)) {
            verts.push_back(dt.dual_on_sphere(fc));
        }
        ++fc;
    } while(fc != start);
    // Deduplicate nearly-equal consecutive vertices
    std::vector<Point_3> cleaned;
    cleaned.reserve(verts.size());
    const long double EPS = 1e-12L;
    for (size_t i=0; i<verts.size(); ++i) {
        const Point_3& a = verts[i];
        const Point_3& b = verts[(i+1)%verts.size()];
        if (geodesic_distance(a,b) > EPS) cleaned.push_back(a);
    }
    return cleaned;
}

// Lloyd step: move each generator toward geodesic centroid of its Voronoi cell; return new generators and max move (radians).
// Also returns a mapping from new vertex handles to original indices after reinsertion (to keep colors stable).
static LloydStepOut lloyd_step(const sp::DToS2& dt) {
    LloydStepOut out;
    out.new_sites.reserve(dt.number_of_vertices());
    long double max_move = 0.0L;

    for (auto vh_it = dt.vertex_handles().begin(); vh_it != dt.vertex_handles().end(); ++vh_it) {
        auto vh = *vh_it;
        auto current_point = vh->point();
        auto poly = voronoi_cell_vertices_ccw(dt, vh);
        if (poly.size() < 3) {
            out.new_sites.push_back(current_point);
            continue;
        }
        Point_3 dir = spherical_polygon_centroid_direction(poly);
        long double move = geodesic_distance(current_point, dir);
        max_move = std::max(max_move, move);
        out.new_sites.push_back(dir);
    }
    out.max_move = max_move;
    return out;
}

// Build a new triangulation from generators (unit vectors), also return a map from vertex handle to site index.
static std::pair<sp::DToS2, std::unordered_map<sp::DToS2::Vertex_handle, size_t>>
build_from_generators_with_map(const std::vector<Point_3>& gens, const sp::Traits& traits) {
    sp::DToS2 dt(traits);
    std::unordered_map<sp::DToS2::Vertex_handle, size_t> vh2idx;
    vh2idx.reserve(gens.size());
    for (size_t i=0;i<gens.size();++i) {
        auto vh = dt.insert(gens[i]);
        vh2idx[vh] = i;
    }
    return {dt, vh2idx};
}

// High level Lloyd relaxation loop. Returns final triangulation and a handle->index map for stable colors.
static LloydResult spherical_lloyd_relaxation(const std::vector<Point_3>& initial_gens,
                                              const sp::Traits& traits,
                                              size_t max_iters,
                                              long double move_threshold_rad) {
    auto [dt, vh2idx] = build_from_generators_with_map(initial_gens, traits);

    for (size_t it = 0; it < max_iters; ++it){
        std::vector<glm::vec3> glm_next_sites = sp::lloyd_step(dt, /*alpha=*/0.5f); // spherical-excess centroid + slerp
        std::vector<Point_3> cgal_next_sites;
        cgal_next_sites.reserve(glm_next_sites.size());
        for (const auto& p : glm_next_sites) {
            cgal_next_sites.push_back(sp::to_p3(p));
        }
        std::tie(dt, vh2idx) = build_from_generators_with_map(cgal_next_sites, traits);
    }
    return {dt, vh2idx};
}

// Extract all Voronoi cells with colors stable by the original index mapping.
static std::vector<SphericalCell>
extract_cells_with_colors(const sp::DToS2& dt,
                          const std::unordered_map<sp::DToS2::Vertex_handle, size_t>& vh2idx,
                          const std::vector<std::array<float,3>>& colors_by_index) {
    std::vector<SphericalCell> out;
    out.reserve(dt.number_of_vertices());
    
    size_t mapping_hits = 0, mapping_misses = 0;

    for (auto vit = dt.vertex_handles().begin(); vit != dt.vertex_handles().end(); ++vit) {
        auto vh = *vit;
        if (vh == sp::DToS2::Vertex_handle()) continue;
        SphericalCell c;
        c.vh = vh;
        c.site = vh->point();
        c.vertices_on_sphere = voronoi_cell_vertices_ccw(dt, vh);
        size_t idx = 0;
        auto it = vh2idx.find(vh);
        if (it != vh2idx.end()) {
            idx = it->second;
            mapping_hits++;
            if (idx < colors_by_index.size()) c.color = colors_by_index[idx];
            else c.color = {0.7f,0.7f,0.7f}; // fallback color
        } else {
            // If mapping fails, use a fallback color based on vertex index
            // This provides some color diversity even when mapping fails
            size_t fallback_idx = out.size() % colors_by_index.size();
            c.color = colors_by_index[fallback_idx];
            mapping_misses++;
        }
        out.push_back(std::move(c));
    }
    
    // Only show debug info if there are issues
    if (mapping_misses > mapping_hits) {
        std::cout << "Using fallback coloring (" << mapping_misses << " cells)" << std::endl;
    }
    return out;
}

// Phase 3: Convert cells to a triangle mesh approximating geodesic boundaries via SLERP subdivision.
static Mesh cells_to_mesh(const std::vector<SphericalCell>& cells,
                          long double max_edge_angle_deg = 5.0L) {
    Mesh mesh;
    const long double max_ang = std::max<long double>(1.0L * M_PI / 180.0L, max_edge_angle_deg * M_PI / 180.0L);

    for (const auto& cell : cells) {
        if (cell.vertices_on_sphere.size() < 3) continue;
        // Approximate boundary with polyline
        std::vector<Point_3> boundary;
        const auto& V = cell.vertices_on_sphere;
        for (size_t i=0; i<V.size(); ++i) {
            const Point_3& a = V[i];
            const Point_3& b = V[(i+1)%V.size()];
            boundary.push_back(a);
            long double ang = geodesic_distance(a,b);
            int sub = (int)std::ceil(ang / max_ang);
            for (int k=1;k<sub;++k) {
                long double t = (long double)k/(long double)sub;
                boundary.push_back(slerp(a,b,t));
            }
        }

        // Spherical centroid direction used as fan center
        Point_3 cdir = spherical_polygon_centroid_direction(V);

        // Emit vertices: first center, then boundary ring
        uint32_t baseIndex = (uint32_t)mesh.positions.size();
        // center
        mesh.positions.push_back({(float)CGAL::to_double(cdir.x()),
                                  (float)CGAL::to_double(cdir.y()),
                                  (float)CGAL::to_double(cdir.z())});
        mesh.colors.push_back(cell.color);

        // boundary ring
        for (const auto& p : boundary) {
            mesh.positions.push_back({(float)CGAL::to_double(p.x()),
                                      (float)CGAL::to_double(p.y()),
                                      (float)CGAL::to_double(p.z())});
            mesh.colors.push_back(cell.color);
        }

        // Triangulate: fan triangles (center, bi, bi+1)
        for (size_t i=0; i<boundary.size(); ++i) {
            uint32_t i0 = baseIndex;             // center
            uint32_t i1 = baseIndex + 1 + (uint32_t)i;
            uint32_t i2 = baseIndex + 1 + (uint32_t)((i+1)%boundary.size());
            mesh.indices.push_back({i0,i1,i2});
        }
    }
    return mesh;
}

// Generate sphere wireframe data
RenderData generateSphereWireframe() {
    RenderData data;
    int lats = 30, longs = 30;
    
    for (int i = 0; i <= lats; i++) {
        double lat0 = M_PI * (-0.5 + (double)(i - 1) / lats);
        double z0 = sin(lat0);
        double zr0 = cos(lat0);

        double lat1 = M_PI * (-0.5 + (double)i / lats);
        double z1 = sin(lat1);
        double zr1 = cos(lat1);

        for (int j = 0; j <= longs; j++) {
            double lng = 2 * M_PI * (double)j / longs;
            double x = cos(lng);
            double y = sin(lng);

            // Latitude lines
            data.vertices.insert(data.vertices.end(), {
                (float)(x * zr0), (float)(y * zr0), (float)z0, 0.0f, 0.0f, 1.0f,  // Blue
                (float)(x * zr1), (float)(y * zr1), (float)z1, 0.0f, 0.0f, 1.0f   // Blue
            });

            // Longitude lines
            if (i > 0 && i < lats) {
                double lng2 = 2 * M_PI * (double)(j - 1) / longs;
                double x2 = cos(lng2);
                double y2 = sin(lng2);
                
                data.vertices.insert(data.vertices.end(), {
                    (float)(x * zr1), (float)(y * zr1), (float)z1, 0.0f, 0.0f, 1.0f,   // Blue
                    (float)(x2 * zr1), (float)(y2 * zr1), (float)z1, 0.0f, 0.0f, 1.0f  // Blue
                });
            }
        }
    }
    
    data.vertexCount = data.vertices.size() / 6; // 6 floats per vertex (3 pos + 3 color) 
    
    glGenVertexArrays(1, &data.VAO);
    glGenBuffers(1, &data.VBO);
    
    glBindVertexArray(data.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                 data.vertices.data(), GL_STATIC_DRAW);
    
    // Position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    // Color attribute  
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    return data;
}

// Extract triangles from convex hull
std::vector<Triangle> extractTrianglesFromHull(const std::vector<Point_3>& points) {
    std::vector<Triangle> triangles;
    
    // Create convex hull
    Polyhedron hull;
    CGAL::convex_hull_3(points.begin(), points.end(), hull);
    
    // Extract triangles from faces
    for (auto face_it = hull.facets_begin(); face_it != hull.facets_end(); ++face_it) {
        auto halfedge = face_it->facet_begin();
        Point_3 v1 = halfedge->vertex()->point();
        ++halfedge;
        Point_3 v2 = halfedge->vertex()->point();
        ++halfedge;  
        Point_3 v3 = halfedge->vertex()->point();
        
        triangles.emplace_back(v1, v2, v3);
    }
    
    return triangles;
}

// Generate patches using region growing algorithm
std::vector<Patch> generatePatches(std::vector<Triangle>& triangles, std::mt19937& rng) {
    std::vector<Patch> patches;
    std::vector<bool> used(triangles.size(), false);
    
    // Create adjacency information using spatial proximity (more efficient)
    auto buildAdjacency = [&triangles]() {
        std::vector<std::vector<int>> adj(triangles.size());
        const double proximity_threshold = 0.1;  // Distance between centroids
        
        for (int i = 0; i < triangles.size(); ++i) {
            auto centroid_i = triangles[i].centroid();
            for (int j = i + 1; j < triangles.size(); ++j) {
                auto centroid_j = triangles[j].centroid();
                
                // Check if triangle centroids are close (indicating adjacency)
                double dx = centroid_i.x() - centroid_j.x();
                double dy = centroid_i.y() - centroid_j.y();
                double dz = centroid_i.z() - centroid_j.z();
                double dist = std::sqrt(dx*dx + dy*dy + dz*dz);
                
                if (dist < proximity_threshold) {
                    adj[i].push_back(j);
                    adj[j].push_back(i);
                }
            }
        }
        return adj;
    };
    
    auto adjacency = buildAdjacency();
    
    // Generate target areas with variation
    std::normal_distribution<double> areaDist(TARGET_PATCH_AREA, TARGET_PATCH_AREA * AREA_STD_DEVIATION);
    
    for (int startTriangle = 0; startTriangle < triangles.size(); ++startTriangle) {
        if (used[startTriangle]) continue;
        
        // Generate target area for this patch
        double targetArea = std::max(areaDist(rng), TARGET_PATCH_AREA * 0.3);
        
        Patch patch;
        patch.generateRandomColor(rng);
        std::queue<int> toProcess;
        
        // Start region growing from this triangle
        toProcess.push(startTriangle);
        used[startTriangle] = true;
        patch.triangleIds.push_back(startTriangle);
        patch.totalArea += triangles[startTriangle].area;
        triangles[startTriangle].patchId = patches.size();
        
        // Grow the region
        while (!toProcess.empty() && patch.triangleIds.size() < MAX_TRIANGLES_PER_PATCH && 
               patch.totalArea < targetArea) {
            int current = toProcess.front();
            toProcess.pop();
            
            // Add neighboring triangles
            for (int neighbor : adjacency[current]) {
                if (!used[neighbor] && patch.triangleIds.size() < MAX_TRIANGLES_PER_PATCH) {
                    used[neighbor] = true;
                    patch.triangleIds.push_back(neighbor);
                    patch.totalArea += triangles[neighbor].area;
                    triangles[neighbor].patchId = patches.size();
                    toProcess.push(neighbor);
                    
                    if (patch.totalArea >= targetArea) break;
                }
            }
        }
        
        // Ensure minimum patch size
        if (patch.triangleIds.size() >= MIN_TRIANGLES_PER_PATCH) {
            patch.calculateCentroid(triangles);
            patches.push_back(patch);
        } else {
            // Mark triangles as unused if patch is too small
            for (int id : patch.triangleIds) {
                used[id] = false;
                triangles[id].patchId = -1;
            }
        }
    }
    
    // Cleanup pass: Assign remaining unassigned triangles to nearest patches
    for (int i = 0; i < triangles.size(); ++i) {
        if (triangles[i].patchId == -1) {  // Unassigned triangle
            auto triCentroid = triangles[i].centroid();
            
            // Find the nearest patch
            double minDistance = 1e9;
            int nearestPatch = -1;
            
            for (int p = 0; p < patches.size(); ++p) {
                double dx = triCentroid.x() - patches[p].centroid.x();
                double dy = triCentroid.y() - patches[p].centroid.y();
                double dz = triCentroid.z() - patches[p].centroid.z();
                double dist = std::sqrt(dx*dx + dy*dy + dz*dz);
                
                if (dist < minDistance) {
                    minDistance = dist;
                    nearestPatch = p;
                }
            }
            
            // Assign to nearest patch
            if (nearestPatch >= 0) {
                triangles[i].patchId = nearestPatch;
                patches[nearestPatch].triangleIds.push_back(i);
                patches[nearestPatch].totalArea += triangles[i].area;
                // Recalculate centroid
                patches[nearestPatch].calculateCentroid(triangles);
            }
        }
    }
    
    return patches;
}

// Generate surface triangulation edges using convex hull
RenderData generateSurfaceTriangulationEdges(const std::vector<Point_3>& points) {
    RenderData data;
    
    // seeds = jouw Fibonacci punten, genormaliseerd
    std::vector<glm::vec3> glm_points;
    glm_points.reserve(points.size());
    for (const auto& p : points) {
        glm_points.push_back(sp::to_glm(p));
    }
    sp::DToS2 dt = sp::build_triangulation(glm_points); // 'points' are the seeds
    if (!sp::euler_ok(dt)) { std::cerr << "Euler check failed\n"; /* early return of assert */ }

    std::vector<glm::vec3> triV_glm; // Use glm::vec3 for vertices
    std::vector<uint32_t>  triI;
    sp::extract_tri_mesh(dt, triV_glm, triI);

    // Populate RenderData
    data.vertices.reserve(triV_glm.size() * 6); // 3 pos + 3 color
    for (const auto& p : triV_glm) { // Iterate over glm::vec3
        data.vertices.push_back(p.x);
        data.vertices.push_back(p.y);
        data.vertices.push_back(p.z);
        data.vertices.push_back(0.0f); // Green color for Delaunay
        data.vertices.push_back(1.0f);
        data.vertices.push_back(0.0f);
    }
    data.vertexCount = triV_glm.size();
    
    data.indices = triI;
    data.indexCount = triI.size();

    // OpenGL setup for indexed drawing
    glGenVertexArrays(1, &data.VAO);
    glGenBuffers(1, &data.VBO);
    glGenBuffers(1, &data.EBO); // Generate EBO

    glBindVertexArray(data.VAO);

    glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                 data.vertices.data(), GL_STATIC_DRAW);
    
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, data.EBO); // Bind EBO
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, data.indices.size() * sizeof(uint32_t), 
                 data.indices.data(), GL_STATIC_DRAW); // Populate EBO
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    data.renderMode = GL_TRIANGLES; // Set render mode to triangles
    
    // Renderer sanity (from user's patch)
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);                 // pas later aan als winding bevestigd
    
    return data;
}

// Generate filled patches for visualization
RenderData generatePatchTriangles(const std::vector<Triangle>& triangles, const std::vector<Patch>& patches) {
    RenderData data;
    
    for (const auto& patch : patches) {
        for (int triId : patch.triangleIds) {
            const auto& tri = triangles[triId];
            
            // Add triangle vertices with patch color
            for (int i = 0; i < 3; ++i) {
                data.vertices.insert(data.vertices.end(), {
                    (float)tri.vertices[i].x(), 
                    (float)tri.vertices[i].y(), 
                    (float)tri.vertices[i].z(),
                    patch.color[0], patch.color[1], patch.color[2]  // Patch color
                });
            }
        }
    }
    
    data.vertexCount = data.vertices.size() / 6;
    
    glGenVertexArrays(1, &data.VAO);
    glGenBuffers(1, &data.VBO);
    
    glBindVertexArray(data.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                 data.vertices.data(), GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    return data;
}

// Generate unassigned triangles for visualization (to show holes)
RenderData generateUnassignedTriangles(const std::vector<Triangle>& triangles) {
    RenderData data;
    
    for (int i = 0; i < triangles.size(); ++i) {
        if (triangles[i].patchId < 0) {  // Unassigned triangle
            const auto& tri = triangles[i];
            
            // Add triangle vertices with red color to highlight missing triangles
            for (int j = 0; j < 3; ++j) {
                data.vertices.insert(data.vertices.end(), {
                    (float)tri.vertices[j].x(), 
                    (float)tri.vertices[j].y(), 
                    (float)tri.vertices[j].z(),
                    1.0f, 0.0f, 0.0f  // Red color for unassigned
                });
            }
        }
    }
    
    data.vertexCount = data.vertices.size() / 6;
    
    if (data.vertexCount > 0) {
        glGenVertexArrays(1, &data.VAO);
        glGenBuffers(1, &data.VBO);
        
        glBindVertexArray(data.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
        glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                     data.vertices.data(), GL_STATIC_DRAW);
        
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                              (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
    }
    
    return data;
}

// Generate smooth patch boundaries using spherical distance fields
RenderData generateSmoothPatchBoundaries(const std::vector<Patch>& patches, int subdivisionLevel = 4) {
    RenderData data;
    
    if (patches.empty()) return data;
    
    // Generate a higher-resolution icosphere for smooth boundaries
    std::vector<Point_3> spherePoints;
    std::vector<std::vector<int>> sphereTriangles;
    
    // Create initial icosahedron vertices
    const double phi = (1.0 + std::sqrt(5.0)) / 2.0;  // Golden ratio
    const double invLen = 1.0 / std::sqrt(phi * phi + 1.0);
    
    std::vector<Point_3> icoVertices = {
        Point_3(-1 * invLen, phi * invLen, 0), Point_3(1 * invLen, phi * invLen, 0),
        Point_3(-1 * invLen, -phi * invLen, 0), Point_3(1 * invLen, -phi * invLen, 0),
        Point_3(0, -1 * invLen, phi * invLen), Point_3(0, 1 * invLen, phi * invLen),
        Point_3(0, -1 * invLen, -phi * invLen), Point_3(0, 1 * invLen, -phi * invLen),
        Point_3(phi * invLen, 0, -1 * invLen), Point_3(phi * invLen, 0, 1 * invLen),
        Point_3(-phi * invLen, 0, -1 * invLen), Point_3(-phi * invLen, 0, 1 * invLen)
    };
    
    // Create initial icosahedron faces
    std::vector<std::vector<int>> icoFaces = {
        {0,11,5}, {0,5,1}, {0,1,7}, {0,7,10}, {0,10,11},
        {1,5,9}, {5,11,4}, {11,10,2}, {10,7,6}, {7,1,8},
        {3,9,4}, {3,4,2}, {3,2,6}, {3,6,8}, {3,8,9},
        {4,9,5}, {2,4,11}, {6,2,10}, {8,6,7}, {9,8,1}
    };
    
    // Subdivide and project to sphere
    spherePoints = icoVertices;
    sphereTriangles = icoFaces;
    
    for (int level = 0; level < subdivisionLevel; ++level) {
        std::vector<std::vector<int>> newTriangles;
        std::map<std::pair<int,int>, int> edgeMidpoints;
        
        for (const auto& triangle : sphereTriangles) {
            int v0 = triangle[0], v1 = triangle[1], v2 = triangle[2];
            
            // Get midpoint indices
            auto getMidpoint = [&](int a, int b) -> int {
                if (a > b) std::swap(a, b);
                auto key = std::make_pair(a, b);
                if (edgeMidpoints.find(key) == edgeMidpoints.end()) {
                    Point_3 mid((spherePoints[a].x() + spherePoints[b].x()) * 0.5,
                               (spherePoints[a].y() + spherePoints[b].y()) * 0.5,
                               (spherePoints[a].z() + spherePoints[b].z()) * 0.5);
                    // Normalize to sphere
                    double len = std::sqrt(mid.x()*mid.x() + mid.y()*mid.y() + mid.z()*mid.z());
                    mid = Point_3(mid.x()/len, mid.y()/len, mid.z()/len);
                    
                    edgeMidpoints[key] = spherePoints.size();
                    spherePoints.push_back(mid);
                }
                return edgeMidpoints[key];
            };
            
            int m01 = getMidpoint(v0, v1);
            int m12 = getMidpoint(v1, v2);
            int m20 = getMidpoint(v2, v0);
            
            // Create 4 new triangles
            newTriangles.push_back({v0, m01, m20});
            newTriangles.push_back({v1, m12, m01});
            newTriangles.push_back({v2, m20, m12});
            newTriangles.push_back({m01, m12, m20});
        }
        sphereTriangles = newTriangles;
    }
    
    // Assign each sphere point to nearest patch centroid
    std::vector<int> pointToPatch(spherePoints.size());
    
    for (int i = 0; i < spherePoints.size(); ++i) {
        const Point_3& point = spherePoints[i];
        double minDist = 1e9;
        int nearestPatch = 0;
        
        for (int p = 0; p < patches.size(); ++p) {
            const Point_3& centroid = patches[p].centroid;
            
            // Spherical distance (great circle distance)
            double dot = point.x() * centroid.x() + point.y() * centroid.y() + point.z() * centroid.z();
            dot = std::max(-1.0, std::min(1.0, dot)); // Clamp for numerical stability
            double distance = std::acos(dot);
            
            if (distance < minDist) {
                minDist = distance;
                nearestPatch = p;
            }
        }
        pointToPatch[i] = nearestPatch;
    }
    
    // Generate triangles with patch colors
    for (const auto& triangle : sphereTriangles) {
        for (int i = 0; i < 3; ++i) {
            int vertexIndex = triangle[i];
            int patchId = pointToPatch[vertexIndex];
            const Point_3& vertex = spherePoints[vertexIndex];
            const auto& color = patches[patchId].color;
            
            data.vertices.insert(data.vertices.end(), {
                (float)vertex.x(), (float)vertex.y(), (float)vertex.z(),
                color[0], color[1], color[2]
            });
        }
    }
    
    data.vertexCount = data.vertices.size() / 6;
    
    if (data.vertexCount > 0) {
        glGenVertexArrays(1, &data.VAO);
        glGenBuffers(1, &data.VBO);
        
        glBindVertexArray(data.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
        glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                     data.vertices.data(), GL_STATIC_DRAW);
        
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                              (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
    }
    
    return data;
}

// Generate spherical Voronoi tessellation from Fibonacci points
Mesh generateSphericalVoronoi(int numPoints, std::mt19937& rng, bool applyLloyd = true) {
    std::cout << "Starting spherical Voronoi generation with " << numPoints << " points..." << std::endl;
    Mesh mesh;
    
    if (numPoints < 4) {
        std::cout << "Too few points for spherical Voronoi: " << numPoints << std::endl;
        return mesh;
    }
    
    // Generate Fibonacci sphere points as initial generators
    std::vector<std::vector<double>> fibPoints = fibonacci_sphere(numPoints);
    std::vector<Point_3> initial_gens;
    initial_gens.reserve(numPoints);
    for (const auto& point : fibPoints) {
        Point_3 p3d(static_cast<FT>(point[0]), static_cast<FT>(point[1]), static_cast<FT>(point[2]));
        initial_gens.push_back(normalize_to_sphere(p3d));
    }
    
    // Stable color palette by index - enhanced diversity
    std::vector<std::array<float,3>> colors(initial_gens.size());
    std::uniform_real_distribution<float> ud(0.2f, 0.95f);
    
    // Generate more diverse colors
    for (size_t i = 0; i < colors.size(); ++i) {
        // Use different color generation strategy for better visual diversity
        float hue = static_cast<float>(i) / static_cast<float>(colors.size()) * 6.28f; // full circle
        float saturation = 0.7f + 0.3f * ud(rng);
        float value = 0.6f + 0.4f * ud(rng);
        
        // Convert HSV to RGB for better color diversity
        float c = value * saturation;
        float x = c * (1 - std::abs(std::fmod(hue / 1.047f, 2) - 1)); // 1.047 ≈ π/3
        float m = value - c;
        
        float r, g, b;
        if (hue < 1.047f) { r = c; g = x; b = 0; }
        else if (hue < 2.094f) { r = x; g = c; b = 0; }
        else if (hue < 3.141f) { r = 0; g = c; b = x; }
        else if (hue < 4.188f) { r = 0; g = x; b = c; }
        else if (hue < 5.236f) { r = x; g = 0; b = c; }
        else { r = c; g = 0; b = x; }
        
        colors[i] = {r + m, g + m, b + m};
    }
    
    std::cout << "Generated " << colors.size() << " diverse colors for Voronoi cells." << std::endl;

    std::cout << "Creating spherical triangulation traits..." << std::endl;
    
    try {
        // Create spherical triangulation traits for unit sphere at origin
        sp::Traits traits(Point_3(0, 0, 0), 1.0);
        
        LloydResult LR;
        if (applyLloyd) {
            std::cout << "Created traits, now running Lloyd relaxation..." << std::endl;
            LR = spherical_lloyd_relaxation(initial_gens, traits, /*max_iters=*/40, /*move_threshold_deg=*/0.03);
            std::cout << "Lloyd relaxation completed. Final triangulation has " << LR.dt.number_of_vertices() 
                      << " vertices and " << LR.dt.number_of_faces() << " faces" << std::endl;
        } else {
            std::cout << "Creating initial triangulation without Lloyd relaxation..." << std::endl;
            auto [dt, vh2idx] = build_from_generators_with_map(initial_gens, traits);
            LR.dt = std::move(dt);
            LR.vh_to_index = std::move(vh2idx);
            std::cout << "Initial triangulation has " << LR.dt.number_of_vertices() 
                      << " vertices and " << LR.dt.number_of_faces() << " faces" << std::endl;
        }
        
        auto cells = sp::build_voronoi(LR.dt);      // circumcenters → op S² → lokaal gesorteerd
        std::cout << "Built " << cells.size() << " Voronoi cells." << std::endl;

        // Convert to Mesh for LINE_LOOP drawing
        // This will create a mesh where each cell is a series of connected line segments.
        // We need to ensure colors are assigned.
        mesh.positions.clear();
        mesh.colors.clear();
        mesh.indices.clear(); // This is for triangles, so clear it.
        mesh.line_indices.clear(); // Clear the new line_indices

        for (auto& cell : cells) {
            // Assign a color to the cell (e.g., based on its generator's original index)
            // For now, use a default color or generate a random one.
            // The original `colors` vector is based on `initial_gens` index.
            // We need a way to map `cell` back to its original generator index for stable colors.
            // For simplicity, I'll use a random color for each cell for now.
            std::array<float,3> cell_color = {ud(rng), ud(rng), ud(rng)}; // Random color

            uint32_t base_vertex_idx = mesh.positions.size();
            for (const auto& p : cell.poly) {
                mesh.positions.push_back(std::array<float,3>{(float)CGAL::to_double(p.x()), (float)CGAL::to_double(p.y()), (float)CGAL::to_double(p.z())});
                mesh.colors.push_back(cell_color);
            }
            // Create indices for LINE_LOOP in line_indices
            for (size_t i = 0; i < cell.poly.size(); ++i) {
                mesh.line_indices.push_back(base_vertex_idx + i);
                mesh.line_indices.push_back(base_vertex_idx + (i + 1) % cell.poly.size());
            }
        }
        std::cout << "Generated mesh for Voronoi wireframe with " << mesh.positions.size() << " vertices and " << mesh.indices.size() / 2 << " lines." << std::endl;
        std::cout << "Generated mesh with " << mesh.positions.size() << " vertices and " << mesh.indices.size() << " triangles." << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error in spherical Voronoi generation: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error in spherical Voronoi generation" << std::endl;
    }
    
    return mesh;
}

// Generate render data for spherical Voronoi patches
RenderData generateSphericalVoronoiRender(const Mesh& mesh) {
    RenderData data;
    
    if (mesh.positions.empty() || mesh.indices.empty()) return data;
    
    // Prepare vertex data for OpenGL
    // Each vertex will have position (3 floats) and color (3 floats)
    data.vertices.reserve(mesh.positions.size() * 6); // 3 pos + 3 color
    for (size_t i = 0; i < mesh.positions.size(); ++i) {
        data.vertices.push_back(mesh.positions[i][0]);
        data.vertices.push_back(mesh.positions[i][1]);
        data.vertices.push_back(mesh.positions[i][2]);
        data.vertices.push_back(mesh.colors[i][0]);
        data.vertices.push_back(mesh.colors[i][1]);
        data.vertices.push_back(mesh.colors[i][2]);
    }
    data.vertexCount = mesh.positions.size();

    // Flatten mesh.indices (std::vector<std::array<uint32_t,3>>) into data.indices (std::vector<uint32_t>)
    data.indices.reserve(mesh.indices.size() * 3);
    for (const auto& tri_indices : mesh.indices) {
        data.indices.push_back(tri_indices[0]);
        data.indices.push_back(tri_indices[1]);
        data.indices.push_back(tri_indices[2]);
    }
    data.indexCount = data.indices.size();
    
    // Create and bind VAO
    glGenVertexArrays(1, &data.VAO);
    glGenBuffers(1, &data.VBO);
    glGenBuffers(1, &data.EBO); // Generate EBO
    
    glBindVertexArray(data.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
    
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                 data.vertices.data(), GL_STATIC_DRAW);
    
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, data.EBO); // Bind EBO
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, data.indices.size() * sizeof(uint32_t), 
                 data.indices.data(), GL_STATIC_DRAW); // Populate EBO
    
    // Position attribute (location = 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    // Color attribute (location = 1)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    std::cout << "Generated render data for spherical Voronoi mesh with " << data.vertexCount << " vertices." << std::endl;
    
    return data;
}

// Function to regenerate triangulation with new point count
struct TriangulationData {
    std::vector<Triangle> triangles;
    std::vector<Patch> patches;
    Mesh sphericalMesh;
    Mesh sphericalVoronoiMesh;  // Add mesh data for Voronoi
    RenderData triangulationRender;
    RenderData patchRender;
    RenderData unassignedRender;
    RenderData smoothBoundaryRender;
    RenderData sphericalVoronoiRender;
    int pointCount;
};

TriangulationData generateTriangulationData(int numPoints, std::mt19937& rng) {
    TriangulationData data;
    data.pointCount = numPoints;
    
    // Generate points and triangulation
    std::vector<std::vector<double>> fib_points = fibonacci_sphere(numPoints);
    std::vector<Point_3> cgal_points;
    for (const auto& p : fib_points) {
        cgal_points.push_back(Point_3(p[0], p[1], p[2]));
    }
    
    // Extract triangles and generate patches
    data.triangles = extractTrianglesFromHull(cgal_points);
    data.patches = generatePatches(data.triangles, rng);
    
    // Generate render data
    data.triangulationRender = generateSurfaceTriangulationEdges(cgal_points);
    data.patchRender = generatePatchTriangles(data.triangles, data.patches);
    data.unassignedRender = generateUnassignedTriangles(data.triangles);
    data.smoothBoundaryRender = generateSmoothPatchBoundaries(data.patches);
    std::cout << "Finished smooth boundaries, now starting spherical Voronoi..." << std::endl;
    
    // Generate spherical Voronoi tessellation
    data.sphericalVoronoiMesh = generateSphericalVoronoi(numPoints, rng);
    std::cout << "Finished spherical Voronoi generation, creating render data..." << std::endl;
    data.sphericalVoronoiRender = generateSphericalVoronoiRender(data.sphericalVoronoiMesh);
    std::cout << "Finished spherical Voronoi render data" << std::endl;
    
    std::cout << "Generated " << numPoints << " points -> " 
              << data.triangles.size() << " triangles -> " 
              << data.patches.size() << " patches -> "
              << data.sphericalMesh.positions.size() << " spherical mesh vertices" << std::endl;
    
    return data;
}

void cleanupTriangulationData(TriangulationData& data) {
    if (data.triangulationRender.vertexCount > 0) {
        glDeleteVertexArrays(1, &data.triangulationRender.VAO);
        glDeleteBuffers(1, &data.triangulationRender.VBO);
    }
    if (data.patchRender.vertexCount > 0) {
        glDeleteVertexArrays(1, &data.patchRender.VAO);
        glDeleteBuffers(1, &data.patchRender.VBO);
    }
    if (data.unassignedRender.vertexCount > 0) {
        glDeleteVertexArrays(1, &data.unassignedRender.VAO);
        glDeleteBuffers(1, &data.unassignedRender.VBO);
    }
    if (data.smoothBoundaryRender.vertexCount > 0) {
        glDeleteVertexArrays(1, &data.smoothBoundaryRender.VAO);
        glDeleteBuffers(1, &data.smoothBoundaryRender.VBO);
    }
    // No need to clean up sphericalMesh directly, its render data is handled by sphericalVoronoiRender
    if (data.sphericalVoronoiRender.vertexCount > 0) {
        glDeleteVertexArrays(1, &data.sphericalVoronoiRender.VAO);
        glDeleteBuffers(1, &data.sphericalVoronoiRender.VBO);
    }
}

// Generate render data for step 1: Fibonacci point cloud
RenderData generateFibonacciPointsRender(int numPoints, std::mt19937& rng) {
    RenderData data;
    
    // Generate Fibonacci sphere points
    std::vector<std::vector<double>> fibPoints = fibonacci_sphere(numPoints);
    
    // Create render data for points (as small spherical patches)
    data.vertices.reserve(fibPoints.size() * 6); // 6 floats per point (pos + color)
    
    // Generate diverse colors for points
    std::uniform_real_distribution<float> colorDist(0.3f, 1.0f);
    
    for (const auto& point : fibPoints) {
        // Position
        data.vertices.push_back(static_cast<float>(point[0]));
        data.vertices.push_back(static_cast<float>(point[1]));
        data.vertices.push_back(static_cast<float>(point[2]));
        
        // Color (bright distinctive colors)
        data.vertices.push_back(colorDist(rng));  // R
        data.vertices.push_back(colorDist(rng));  // G
        data.vertices.push_back(0.8f);            // B - more blue for points
    }
    
    data.vertexCount = fibPoints.size();
    
    // Create VAO/VBO for point rendering
    glGenVertexArrays(1, &data.VAO);
    glGenBuffers(1, &data.VBO);
    
    glBindVertexArray(data.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                 data.vertices.data(), GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    std::cout << "Generated render data for " << fibPoints.size() << " Fibonacci points." << std::endl;
    
    return data;
}

// Generate render data for step 3: Initial Voronoi cells (before Lloyd relaxation)
RenderData generateVoronoiWireframeRender(const Mesh& voronoiMesh) {
    RenderData data;
    data.renderMode = GL_LINES;
    
    // The voronoiMesh now directly contains the vertices and line_indices for LINE_LOOPs
    // Flatten positions and colors into a single vertex buffer
    data.vertices.reserve(voronoiMesh.positions.size() * 6); // 3 pos + 3 color
    for (size_t i = 0; i < voronoiMesh.positions.size(); ++i) {
        data.vertices.push_back(voronoiMesh.positions[i][0]);
        data.vertices.push_back(voronoiMesh.positions[i][1]);
        data.vertices.push_back(voronoiMesh.positions[i][2]);
        data.vertices.push_back(voronoiMesh.colors[i][0]);
        data.vertices.push_back(voronoiMesh.colors[i][1]);
        data.vertices.push_back(voronoiMesh.colors[i][2]);
    }
    data.vertexCount = voronoiMesh.positions.size();
    data.indices = voronoiMesh.line_indices; // Use line_indices
    data.indexCount = voronoiMesh.line_indices.size(); // Use line_indices size
    
    glGenVertexArrays(1, &data.VAO);
    glGenBuffers(1, &data.VBO);
    glGenBuffers(1, &data.EBO); // Generate EBO
    
    glBindVertexArray(data.VAO);
    
    glBindBuffer(GL_ARRAY_BUFFER, data.VBO);
    glBufferData(GL_ARRAY_BUFFER, data.vertices.size() * sizeof(float), 
                 data.vertices.data(), GL_STATIC_DRAW);
    
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, data.EBO); // Bind EBO
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, data.indices.size() * sizeof(uint32_t), 
                 data.indices.data(), GL_STATIC_DRAW); // Populate EBO
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    std::cout << "Generated Voronoi wireframe with " << data.vertexCount << " vertices and " << data.indexCount / 2 << " lines." << std::endl;
    
    return data;
}

RenderData generateInitialVoronoiRender(int numPoints, std::mt19937& rng) {
    // For initial Voronoi, we'll create a wireframe version with the original points
    // This represents the Voronoi cell boundaries before Lloyd relaxation
    
    std::vector<std::vector<double>> fibPoints = fibonacci_sphere(numPoints);
    std::vector<Point_3> cgalPoints;
    for (const auto& p : fibPoints) {
        cgalPoints.push_back(Point_3(p[0], p[1], p[2]));
    }
    
    // Generate initial Voronoi without Lloyd relaxation
    Mesh initialMesh = generateSphericalVoronoi(numPoints, rng, false); // false = no Lloyd
    
    return generateVoronoiWireframeRender(initialMesh);
}

RenderData generateLloydVoronoiRender(int numPoints, std::mt19937& rng) {
    // Generate Voronoi WITH Lloyd relaxation for step 4
    // This should be different from the initial Voronoi (step 3)
    
    std::cout << "Generating Lloyd-relaxed Voronoi for step-by-step visualization..." << std::endl;
    Mesh lloydMesh = generateSphericalVoronoi(numPoints, rng, true); // true = apply Lloyd
    
    return generateVoronoiWireframeRender(lloydMesh);
}

// Function to save OpenGL framebuffer to PNG
void saveFramebufferToPNG(const std::string& filename, int width, int height) {
    // Read pixels from OpenGL framebuffer
    std::vector<unsigned char> pixels(width * height * 3);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    
    // Flip image vertically (OpenGL origin is bottom-left, PNG expects top-left)
    std::vector<unsigned char> flipped(pixels.size());
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int src_idx = ((height - 1 - y) * width + x) * 3;
            int dst_idx = (y * width + x) * 3;
            flipped[dst_idx] = pixels[src_idx];
            flipped[dst_idx + 1] = pixels[src_idx + 1]; 
            flipped[dst_idx + 2] = pixels[src_idx + 2];
        }
    }
    
    // Save as PPM format (simple format, can convert later)
    std::ofstream file(filename.substr(0, filename.find_last_of('.')) + ".ppm");
    file << "P6\n" << width << " " << height << "\n255\n";
    file.write(reinterpret_cast<char*>(flipped.data()), flipped.size());
    
    std::cout << "Saved screenshot: " << filename.substr(0, filename.find_last_of('.')) + ".ppm" << std::endl;
}

int main(int argc, char* argv[]) {
    // Auto-screenshot mode
    bool autoScreenshot = false;
    if (argc > 1 && std::string(argv[1]) == "--screenshots") {
        autoScreenshot = true;
        std::cout << "Starting auto-screenshot mode..." << std::endl;
    }
    
    // Test mode for headless environments
    if (argc > 1 && std::string(argv[1]) == "--test") {
        std::cout << "SpherePartition built successfully!" << std::endl;
        std::cout << "Generating " << 1200 << " Fibonacci sphere points..." << std::endl;
        
        auto points = fibonacci_sphere(6000);
        std::cout << "Generated " << points.size() << " points" << std::endl;
        
        std::vector<Point_3> cgal_points;
        for (const auto& p : points) {
            cgal_points.push_back(Point_3(p[0], p[1], p[2]));
        }
        
        // Extract triangles and generate patches
        std::vector<Triangle> triangles = extractTrianglesFromHull(cgal_points);
        std::cout << "Extracted " << triangles.size() << " triangles from surface" << std::endl;
        
        // Debug: show triangle area statistics
        double totalTriArea = 0.0, minTriArea = 1e9, maxTriArea = 0.0;
        for (const auto& tri : triangles) {
            totalTriArea += tri.area;
            minTriArea = std::min(minTriArea, tri.area);
            maxTriArea = std::max(maxTriArea, tri.area);
        }
        double avgTriArea = totalTriArea / triangles.size();
        std::cout << "Triangle areas - Avg: " << avgTriArea << ", Min: " << minTriArea << ", Max: " << maxTriArea << std::endl;
        
        // Generate patches for land ownership
        std::mt19937 rng(42);
        std::vector<Patch> patches = generatePatches(triangles, rng);
        std::cout << "Generated " << patches.size() << " land patches" << std::endl;
        
        // Debug: Check triangle assignment coverage
        int assignedTriangles = 0;
        int unassignedTriangles = 0;
        for (const auto& tri : triangles) {
            if (tri.patchId >= 0) {
                assignedTriangles++;
            } else {
                unassignedTriangles++;
            }
        }
        std::cout << "Triangle assignment - Assigned: " << assignedTriangles 
                  << ", Unassigned: " << unassignedTriangles << std::endl;
        
        // Calculate statistics
        double totalArea = 0.0, minArea = 1e9, maxArea = 0.0;
        for (const auto& patch : patches) {
            totalArea += patch.totalArea;
            minArea = std::min(minArea, patch.totalArea);
            maxArea = std::max(maxArea, patch.totalArea);
        }
        double avgArea = totalArea / patches.size();
        std::cout << "Average patch area: " << avgArea << ", Min: " << minArea << ", Max: " << maxArea << std::endl;
        
        // Test spherical Voronoi generation
        std::cout << "Testing spherical Voronoi tessellation..." << std::endl;
        Mesh sphericalPatches = generateSphericalVoronoi(1200, rng);
        std::cout << "Spherical Voronoi test completed with " << sphericalPatches.positions.size() << " vertices" << std::endl;
        
        return 0;
    }
    // Initialize GLFW
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }

    // Configure GLFW for modern OpenGL
#ifdef __APPLE__
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#endif

    // Create window
    GLFWwindow* window = glfwCreateWindow(800, 600, "Modern Sphere Partition Visualization", 
                                          nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    
    // Initialize GLEW
    if (glewInit() != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW" << std::endl;
        glfwTerminate();
        return -1;
    }

    // Set viewport callback
    auto framebuffer_size_callback = [](GLFWwindow*, int w, int h) { 
        glViewport(0, 0, w, h); 
    };
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    
    int fbw, fbh; 
    glfwGetFramebufferSize(window, &fbw, &fbh); 
    glViewport(0, 0, fbw, fbh);

    // OpenGL settings
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);        // Enable back-face culling
    glCullFace(GL_BACK);           // Cull back-facing triangles
    glFrontFace(GL_CCW);           // Counter-clockwise winding is front-facing
    glClearColor(0.1f, 0.1f, 0.12f, 1.0f);

    // Create shader program
    unsigned int shaderProgram = createShaderProgram();
    checkOpenGLError("shader program creation");

    // Initialize dynamic triangulation
    int currentPoints = 1200;
    std::mt19937 rng(42);
    TriangulationData triData = generateTriangulationData(currentPoints, rng);
    
    // Step-by-step algorithm visualization data
    struct StepData {
        RenderData fibonacciPoints;      // Step 1: Points
        RenderData delaunayMesh;         // Step 2: Delaunay triangulation
        RenderData initialVoronoi;       // Step 3: Initial Voronoi cells
        RenderData lloydVoronoi;         // Step 4: After Lloyd relaxation
        RenderData finalPatches;         // Step 5: Final patches
    } stepData;
    
    // Generate step-by-step visualization data
    stepData.fibonacciPoints = generateFibonacciPointsRender(currentPoints, rng);
    stepData.delaunayMesh = triData.triangulationRender;
    stepData.initialVoronoi = generateInitialVoronoiRender(currentPoints, rng);
    stepData.lloydVoronoi = generateLloydVoronoiRender(currentPoints, rng);
    stepData.finalPatches = triData.smoothBoundaryRender;
    
    // Generate static render data  
    RenderData sphereData = generateSphereWireframe();
    checkOpenGLError("buffer creation");

    // Create coordinate axes data
    std::vector<float> axesVertices = {
        -1.0f, 0.0f, 0.0f,  1.0f, 1.0f, 1.0f,  // X axis - white
         1.0f, 0.0f, 0.0f,  1.0f, 1.0f, 1.0f,
         0.0f,-1.0f, 0.0f,  1.0f, 1.0f, 1.0f,  // Y axis - white
         0.0f, 1.0f, 0.0f,  1.0f, 1.0f, 1.0f,
         0.0f, 0.0f,-1.0f,  1.0f, 1.0f, 1.0f,  // Z axis - white
         0.0f, 0.0f, 1.0f,  1.0f, 1.0f, 1.0f
    };
    
    unsigned int axesVAO, axesVBO;
    glGenVertexArrays(1, &axesVAO);
    glGenBuffers(1, &axesVBO);
    
    glBindVertexArray(axesVAO);
    glBindBuffer(GL_ARRAY_BUFFER, axesVBO);
    glBufferData(GL_ARRAY_BUFFER, axesVertices.size() * sizeof(float), 
                 axesVertices.data(), GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), 
                          (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    float angle = 0.0f;
    bool showPatches = true;  // Toggle between wireframe and patch view
    bool showSmoothBoundaries = false;  // Toggle for smooth boundaries
    bool showSphericalVoronoi = false;  // Toggle for spherical Voronoi
    
    // Step-by-step algorithm visualization
    enum class AlgorithmStep {
        FIBONACCI_POINTS = 0,   // 1) Fibonacci point cloud
        DELAUNAY_MESH,          // 2) Delaunay triangulation
        VORONOI_CELLS,          // 3) Initial Voronoi cells
        LLOYD_RELAXATION,       // 4) After Lloyd relaxation
        FINAL_PATCHES           // 5) Final piecewise arcs patches
    };
    
    AlgorithmStep currentStep = AlgorithmStep::FINAL_PATCHES;  // Start with full view
    bool stepByStepMode = false;
    
    // Struct to pass multiple variables to callback
    struct CallbackData {
        bool* showPatches;
        bool* showSmoothBoundaries;
        bool* showSphericalVoronoi;
        bool* stepByStepMode;
        AlgorithmStep* currentStep;
        int* currentPoints;
        TriangulationData* triData;
        StepData* stepData;
        std::mt19937* rng;
    } callbackData = {&showPatches, &showSmoothBoundaries, &showSphericalVoronoi, 
                      &stepByStepMode, &currentStep, &currentPoints, &triData, &stepData, &rng};
    
    // Input callback for controls
    glfwSetWindowUserPointer(window, &callbackData);
    auto key_callback = [](GLFWwindow* win, int key, int scancode, int action, int mods) {
        CallbackData* data = (CallbackData*)glfwGetWindowUserPointer(win);
        
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_SPACE) {
                *(data->showPatches) = !*(data->showPatches);
                std::cout << "Toggled to " << (*(data->showPatches) ? "patch view" : "wireframe view") << std::endl;
            }
            else if (key == GLFW_KEY_S) {
                *(data->showSmoothBoundaries) = !*(data->showSmoothBoundaries);
                std::cout << "Toggled smooth boundaries " << (*(data->showSmoothBoundaries) ? "ON" : "OFF") << std::endl;
            }
            else if (key == GLFW_KEY_V) {
                *(data->showSphericalVoronoi) = !*(data->showSphericalVoronoi);
                std::cout << "Toggled spherical Voronoi " << (*(data->showSphericalVoronoi) ? "ON" : "OFF") << std::endl;
            }
            else if (key == GLFW_KEY_T) {  // T for "Tutorial" or "sTep-by-step"
                *(data->stepByStepMode) = !*(data->stepByStepMode);
                if (*(data->stepByStepMode)) {
                    *(data->currentStep) = AlgorithmStep::FIBONACCI_POINTS;
                    std::cout << "Entered step-by-step mode. Use LEFT/RIGHT arrows to navigate steps." << std::endl;
                    std::cout << "Step 1/5: Fibonacci Point Cloud" << std::endl;
                } else {
                    *(data->currentStep) = AlgorithmStep::FINAL_PATCHES;
                    std::cout << "Exited step-by-step mode." << std::endl;
                }
            }
            else if (key == GLFW_KEY_LEFT) {  // Previous step
                std::cout << "LEFT arrow pressed. Step mode: " << (*(data->stepByStepMode) ? "ON" : "OFF") << std::endl;
                if (*(data->stepByStepMode)) {
                    int step = static_cast<int>(*(data->currentStep));
                    std::cout << "Current step: " << step << std::endl;
                    if (step > 0) {
                        step--;
                        *(data->currentStep) = static_cast<AlgorithmStep>(step);
                        
                        const char* stepNames[] = {"Fibonacci Point Cloud", "Delaunay Triangulation", 
                                                 "Initial Voronoi Cells", "Lloyd Relaxation", "Final Patches"};
                        std::cout << "Step " << (step + 1) << "/5: " << stepNames[step] << std::endl;
                    } else {
                        std::cout << "Already at first step." << std::endl;
                    }
                }
            }
            else if (key == GLFW_KEY_RIGHT) {  // Next step
                std::cout << "RIGHT arrow pressed. Step mode: " << (*(data->stepByStepMode) ? "ON" : "OFF") << std::endl;
                if (*(data->stepByStepMode)) {
                    int step = static_cast<int>(*(data->currentStep));
                    std::cout << "Current step: " << step << std::endl;
                    if (step < 4) {  // 0-4 for 5 steps
                        step++;
                        *(data->currentStep) = static_cast<AlgorithmStep>(step);
                        
                        const char* stepNames[] = {"Fibonacci Point Cloud", "Delaunay Triangulation", 
                                                 "Initial Voronoi Cells", "Lloyd Relaxation", "Final Patches"};
                        std::cout << "Step " << (step + 1) << "/5: " << stepNames[step] << std::endl;
                    } else {
                        std::cout << "Already at last step." << std::endl;
                    }
                }
            }
            else if (key == GLFW_KEY_UP) {  // UP arrow key
                if (*(data->currentPoints) < MAX_POINTS) {
                    *(data->currentPoints) += RESOLUTION_STEP;
                    *(data->currentPoints) = std::min(*(data->currentPoints), MAX_POINTS);
                    std::cout << "Increasing resolution to " << *(data->currentPoints) << " points..." << std::endl;
                    
                    // Regenerate triangulation
                    cleanupTriangulationData(*(data->triData));
                    *(data->triData) = generateTriangulationData(*(data->currentPoints), *(data->rng));
                }
            }
            else if (key == GLFW_KEY_DOWN) {  // DOWN arrow key
                if (*(data->currentPoints) > MIN_POINTS) {
                    *(data->currentPoints) -= RESOLUTION_STEP;
                    *(data->currentPoints) = std::max(*(data->currentPoints), MIN_POINTS);
                    std::cout << "Decreasing resolution to " << *(data->currentPoints) << " points..." << std::endl;
                    
                    // Regenerate triangulation
                    cleanupTriangulationData(*(data->triData));
                    *(data->triData) = generateTriangulationData(*(data->currentPoints), *(data->rng));
                }
            }
        }
    };
    glfwSetKeyCallback(window, key_callback);
    
    std::cout << "Controls:" << std::endl;
    std::cout << "  SPACE = toggle view mode" << std::endl;
    std::cout << "  S = smooth boundaries" << std::endl;
    std::cout << "  V = spherical Voronoi" << std::endl;
    std::cout << "  T = step-by-step tutorial mode" << std::endl;
    std::cout << "  LEFT/RIGHT = navigate steps (in tutorial mode)" << std::endl;
    std::cout << "  UP/DOWN = adjust resolution" << std::endl;
    
    // Main render loop
    while (!glfwWindowShouldClose(window)) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        // Use shader program
        glUseProgram(shaderProgram);
        
        // Create matrices
        float projection[16], view[16], model[16];
        
        glfwGetFramebufferSize(window, &fbw, &fbh);
        float aspect = (float)fbw / (float)(fbh ? fbh : 1);
        createPerspectiveMatrix(projection, 45.0f, aspect, 0.1f, 100.0f);
        
        // View matrix: camera positioned back along Z-axis
        createTranslationMatrix(view, 0.0f, 0.0f, -2.5f);
        
        // Model matrix: rotate the object
        createRotationYMatrix(model, angle);
        
        // Set uniforms
        int modelLoc = glGetUniformLocation(shaderProgram, "model");
        int viewLoc = glGetUniformLocation(shaderProgram, "view");
        int projLoc = glGetUniformLocation(shaderProgram, "projection");
        
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, model);
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, view);
        glUniformMatrix4fv(projLoc, 1, GL_FALSE, projection);
        
        // Step-by-step mode rendering
        if (stepByStepMode) {
            // Always show sphere wireframe as background in tutorial mode
            glBindVertexArray(sphereData.VAO);
            glDrawArrays(GL_LINES, 0, sphereData.vertexCount);
            
            // Render current step
            switch (currentStep) {
                case AlgorithmStep::FIBONACCI_POINTS:
                    // Render Fibonacci points as larger points
                    glPointSize(8.0f);  // Make points visible
                    glBindVertexArray(stepData.fibonacciPoints.VAO);
                    glDrawArrays(GL_POINTS, 0, stepData.fibonacciPoints.vertexCount);
                    break;
                    
                case AlgorithmStep::DELAUNAY_MESH:
                    // Render Delaunay triangulation
                    glBindVertexArray(stepData.delaunayMesh.VAO);
                    glDrawElements(GL_TRIANGLES, stepData.delaunayMesh.indexCount, GL_UNSIGNED_INT, 0);
                    break;
                    
                case AlgorithmStep::VORONOI_CELLS:
                    // Render initial Voronoi cells (wireframe)
                    glBindVertexArray(stepData.initialVoronoi.VAO);
                    glDrawElements(stepData.initialVoronoi.renderMode, stepData.initialVoronoi.indexCount, GL_UNSIGNED_INT, 0);
                    break;
                    
                case AlgorithmStep::LLOYD_RELAXATION:
                    // Render after Lloyd relaxation (wireframe)
                    glBindVertexArray(stepData.lloydVoronoi.VAO);
                    glDrawElements(stepData.lloydVoronoi.renderMode, stepData.lloydVoronoi.indexCount, GL_UNSIGNED_INT, 0);
                    break;
                    
                case AlgorithmStep::FINAL_PATCHES:
                    // Render final smooth patches
                    glBindVertexArray(stepData.finalPatches.VAO);
                    glDrawArrays(GL_TRIANGLES, 0, stepData.finalPatches.vertexCount);
                    break;
            }
        } else {
            // Normal rendering mode (existing logic)
            if (showPatches) {
                if (showSphericalVoronoi) {
                    // Render spherical Voronoi mesh
                    glBindVertexArray(triData.sphericalVoronoiRender.VAO);
                    glDrawArrays(GL_TRIANGLES, 0, triData.sphericalVoronoiRender.vertexCount);
                } else if (showSmoothBoundaries) {
                    // Render smooth patch boundaries
                    glBindVertexArray(triData.smoothBoundaryRender.VAO);
                    glDrawArrays(GL_TRIANGLES, 0, triData.smoothBoundaryRender.vertexCount);
                } else {
                    // Render filled land patches
                    glBindVertexArray(triData.patchRender.VAO);
                    glDrawArrays(GL_TRIANGLES, 0, triData.patchRender.vertexCount);
                    
                    // Render unassigned triangles in red (holes)
                    if (triData.unassignedRender.vertexCount > 0) {
                        glBindVertexArray(triData.unassignedRender.VAO);
                        glDrawArrays(GL_TRIANGLES, 0, triData.unassignedRender.vertexCount);
                    }
                    
                    // Render patch boundaries (triangulation) in darker color  
                    glBindVertexArray(triData.triangulationRender.VAO);
                    glDrawElements(GL_TRIANGLES, triData.triangulationRender.indexCount, GL_UNSIGNED_INT, 0);
                }
            } else {
                // Render sphere wireframe
                glBindVertexArray(sphereData.VAO);
                glDrawArrays(GL_LINES, 0, sphereData.vertexCount);
                
                // Render surface triangulation edges
                glBindVertexArray(triData.triangulationRender.VAO);
                glDrawArrays(GL_LINES, 0, triData.triangulationRender.vertexCount);
            }
        }
        
        // Always render coordinate axes
        glBindVertexArray(axesVAO);
        glDrawArrays(GL_LINES, 0, 6);
        
        // Auto-screenshot mode
        static bool screenshotsTaken = false;
        static int screenshotStep = 0;
        static int frameCount = 0;
        
        if (autoScreenshot && !screenshotsTaken) {
            frameCount++;
            
            // Wait a few frames for rendering to stabilize, then start taking screenshots
            if (frameCount == 10) {
                // Enter step-by-step mode automatically
                stepByStepMode = true;
                currentStep = AlgorithmStep::FIBONACCI_POINTS;
                std::cout << "Auto-screenshot: Entered step-by-step mode" << std::endl;
            }
            
            if (frameCount > 10 && stepByStepMode) {
                // Take screenshot every 30 frames to allow for smooth rotation
                if ((frameCount - 10) % 30 == 0 && screenshotStep < 5) {
                    const char* stepNames[] = {"fibonacci_points", "delaunay_triangulation", 
                                             "initial_voronoi", "lloyd_relaxation", "final_patches"};
                    
                    std::string filename = std::string("step_") + std::to_string(screenshotStep + 1) + "_" + stepNames[screenshotStep];
                    saveFramebufferToPNG(filename, fbw, fbh);
                    
                    screenshotStep++;
                    
                    // Advance to next step
                    if (screenshotStep < 5) {
                        currentStep = static_cast<AlgorithmStep>(screenshotStep);
                        const char* displayNames[] = {"Fibonacci Point Cloud", "Delaunay Triangulation", 
                                                     "Initial Voronoi Cells", "Lloyd Relaxation", "Final Patches"};
                        std::cout << "Auto-screenshot: Step " << (screenshotStep + 1) << "/5: " << displayNames[screenshotStep] << std::endl;
                    } else {
                        screenshotsTaken = true;
                        std::cout << "Auto-screenshot: All screenshots completed!" << std::endl;
                        std::cout << "Continuing normal operation. Press ESC to exit." << std::endl;
                    }
                }
            }
        }
        
        angle += 0.1f;  // Much slower, planet-like rotation
        
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    glDeleteVertexArrays(1, &sphereData.VAO);
    glDeleteBuffers(1, &sphereData.VBO);
    cleanupTriangulationData(triData);
    glDeleteVertexArrays(1, &axesVAO);
    glDeleteBuffers(1, &axesVBO);
    glDeleteProgram(shaderProgram);
    
    glfwTerminate();
    return 0;
}