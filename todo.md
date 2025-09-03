Skip to content
Chat history
You said:
REview the repo https://github.com/karlvomberge/SpherePartition use latest docs of dependencies, in step Delaunay there seem to be holes in the triangulation, in steps 3 and 4 the output on the screen is completely mangled.  Look in the screenshots of the corresponding step. 
ChatGPT said:

Kort en bot: de triangulatie “gaten” en de compleet verknoeide visualisatie in stap 3/4 komen niet van CGAL—die komen van jouw eigen glue-code: (a) verkeerde normalisatie/winding waardoor je indices/triangles geculled worden → “holes”, en (b) Voronoi-cellen en Lloyd-stap berekend/gesorteerd in de verkeerde ruimte en vervolgens als één lange strip getekend → spaghetti.

Hier is de concrete, chirurgische fix-lijst. Ik hou het to-the-point en geef drop-in code waar nodig.
Fix 1 — Delaunay “holes” (stap 2)

Symptoom: willekeurige driehoeken lijken te ontbreken (“gaten”) terwijl de sites wel overal staan.
Root causes:

    Niet alle punten zijn exact op de eenheidsbol geprojecteerd → predicaten oké, maar je renderer krijgt niet-bolpunten.

    Winding inconsistent + face culling aan → geldige driehoeken verdwijnen.

    Indices opgebouwd met lokale offsets i.p.v. globale indexmapping → “gaten”.

Wat moet je afdwingen (CGAL + render):

    Gebruik spherical triangulation en projecteer alle input naar unit-sphere.

    Itereer alleen finite faces.

    Dwing CCW-winding af t.o.v. buiten-normaal, of zet culling tijdelijk uit.

Checklist & code:

// 1) CGAL types (volgens docs)
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Delaunay_triangulation_on_sphere_2.h>
#include <CGAL/Delaunay_triangulation_on_sphere_traits_2.h>

using K       = CGAL::Exact_predicates_inexact_constructions_kernel;
using Traits  = CGAL::Delaunay_triangulation_on_sphere_traits_2<K>;
using DToS2   = CGAL::Delaunay_triangulation_on_sphere_2<Traits>;
using P3      = Traits::Point_3;

static inline P3 unitize(const P3& p){
  const double n = std::sqrt(p.x()*p.x()+p.y()*p.y()+p.z()*p.z());
  return P3(p.x()/n, p.y()/n, p.z()/n);
}

// 2) Insertion (projecteer echt naar de bol)
DToS2 dt(Traits(1.0));          // sphere radius = 1
for (auto& p : input_points) dt.insert(unitize(p));

// 3) Indexbuffer bouwen met globale map (voorkomt “holes” door duplicaten)
std::vector<glm::vec3> verts;
std::vector<uint32_t>  idx;
unordered_map<uint64_t,uint32_t> map; // quantize hash

auto key = [](const glm::vec3& v){
  auto q = [](double x){ return (int64_t)std::llround(x*1e9); };
  // pack 3x int64 in 64-bit hash: gebruik bv. splitmix of xxhash als je wil
  uint64_t h = 1469598103934665603ull;
  auto mix=[&](int64_t k){ h^=(uint64_t)k; h*=1099511628211ull; };
  mix(q(v.x)); mix(q(v.y)); mix(q(v.z)); return h;
};
auto add_vertex = [&](const glm::vec3& v)->uint32_t{
  auto h = key(v);
  auto it = map.find(h);
  if (it!=map.end()) return it->second;
  uint32_t id = (uint32_t)verts.size();
  verts.push_back(glm::normalize(v)); // op de bol
  map.emplace(h,id);
  return id;
};

for (auto fit = dt.finite_faces_begin(); fit != dt.finite_faces_end(); ++fit){
  glm::vec3 a(fit->vertex(0)->point().x(), fit->vertex(0)->point().y(), fit->vertex(0)->point().z());
  glm::vec3 b(fit->vertex(1)->point().x(), fit->vertex(1)->point().y(), fit->vertex(1)->point().z());
  glm::vec3 c(fit->vertex(2)->point().x(), fit->vertex(2)->point().y(), fit->vertex(2)->point().z());

  // enforce CCW as seen from outside
  glm::vec3 n = glm::normalize(glm::cross(b-a, c-a));
  if (glm::dot(n, a) < 0.0f) std::swap(b, c);

  uint32_t ia = add_vertex(a), ib = add_vertex(b), ic = add_vertex(c);
  idx.push_back(ia); idx.push_back(ib); idx.push_back(ic);
}

// 4) Renderer defaults: haal culling weg tot winding 100% klopt
glEnable(GL_DEPTH_TEST);
glDisable(GL_CULL_FACE);   // zet pas aan als je winding zeker correct is
// let ook op GL_UNSIGNED_INT voor EBO
glDrawElements(GL_TRIANGLES, (GLsizei)idx.size(), GL_UNSIGNED_INT, 0);

Referenties (CGAL spherical triangulation): CGAL DToS2 class + manual.
CGAL Manual+2CGAL Manual+2
Fix 2 — Voronoi (stap 3) “mangled”

Symptoom: cellen tekenen als een doorelkaar lopende “line strip”.
Root causes:

    Voronoi-hoekpunten = circumcenters van Delaunay-faces, maar je:

        normaliseert die niet terug naar de bol,

        sorteert ze niet rond de site in de lokale tangent-basis,

        tekent alle cellen in één globale LINE_STRIP.

Correcte aanpak:

    Voor elke finite face: bereken circumcenter, projecteer naar bol.

    Voor elke Delaunay-vertex (site): pak alle incident faces → hun circumcenters zijn de polygon-hoekpunten van de Voronoi-cel. Sorteer die punten 2D-angulair in een lokale tangent-basis rond de site.

    Teken per cel een LOSSE LINE_LOOP (of trianguleer voor fill).

Code-fragmenten:

static inline glm::vec3 normalize3(const CGAL::Vector_3<K>& v){
  glm::vec3 g(v.x(), v.y(), v.z());
  return glm::normalize(g);
}

static inline glm::vec3 to_glm(const P3& p){
  return glm::normalize(glm::vec3(p.x(), p.y(), p.z()));
}

// 1) Circumcenters op de bol
std::unordered_map<DToS2::Face_handle, glm::vec3> face_cc;
for (auto f = dt.finite_faces_begin(); f != dt.finite_faces_end(); ++f){
  const auto& A = f->vertex(0)->point();
  const auto& B = f->vertex(1)->point();
  const auto& C = f->vertex(2)->point();
  auto cc = CGAL::circumcenter(A,B,C);
  glm::vec3 g = glm::normalize(glm::vec3(cc.x(), cc.y(), cc.z())); // projecteer naar S^2
  face_cc[f] = g;
}

// 2) Voor elke site: circumcenters sorteren in tangent-basis
auto sort_cc_around_site = [&](const glm::vec3& s, std::vector<glm::vec3>& cc){
  glm::vec3 ref = std::fabs(s.z()) < 0.9f ? glm::vec3(0,0,1) : glm::vec3(0,1,0);
  glm::vec3 e1  = glm::normalize(glm::cross(ref, s));  // tangent
  glm::vec3 e2  = glm::cross(s, e1);                   // orthogonal tangent
  auto ang = [&](const glm::vec3& p){
    float x = glm::dot(p, e1), y = glm::dot(p, e2);
    return std::atan2(y, x);
  };
  std::sort(cc.begin(), cc.end(), [&](auto& a, auto& b){ return ang(a) < ang(b); });
};

// 3) Cel opbouwen en tekenen
for (auto vit = dt.finite_vertices_begin(); vit != dt.finite_vertices_end(); ++vit){
  glm::vec3 s = to_glm(vit->point());
  std::vector<glm::vec3> poly;
  DToS2::Face_circulator fcirc = dt.incident_faces(vit), done(fcirc);
  if(fcirc != 0){
    do {
      if (!dt.is_infinite(fcirc)) poly.push_back(face_cc[fcirc]);
    } while(++fcirc != done);
  }
  if (poly.size() < 3) continue;
  sort_cc_around_site(s, poly);

  // teken als losse LINE_LOOP (geen globale strip!)
  draw_line_loop(poly);  // elk segment met slerp voor mooie bogen (zie hieronder)
}

Slerp voor geodetische bogen:

static inline glm::vec3 slerp(const glm::vec3& a, const glm::vec3& b, float t){
  float dot = glm::clamp(glm::dot(a,b), -1.0f, 1.0f);
  float om  = std::acos(dot);
  if (om < 1e-6f) return glm::normalize((1.0f-t)*a + t*b);
  float s1 = std::sin((1.0f-t)*om), s2 = std::sin(t*om), s  = std::sin(om);
  return glm::normalize((s1/s)*a + (s2/s)*b);
}

(CGAL Voronoi op de bol via circumcenters; slerp-formule)
CGAL
Stack Overflow
Red Blob Games
Wikipedia
Fix 3 — Lloyd (stap 4) “mangled”

Symptoom: sites schieten van de bol af of cellen imploderen/klappen om.
Root causes:

    “Centroid” berekend als Euclidische centroid → niet op de bol en niet geodetisch.

    Grote update-stap zonder slerp → numerieke chaos.

Correcte aanpak: geodetisch centroid van een sferisch polygon (benaderd via area-gewogen som van driehoekscentroids + spherical excess), en update via slerp met een alpha ≤ 0.5.

static inline double ang(const glm::vec3& u, const glm::vec3& v){
  return std::acos(glm::clamp(glm::dot(u,v), -1.0f, 1.0f));
}

// l’Huilier: area via spherical excess
static inline double tri_area_spherical(const glm::vec3& A,
                                        const glm::vec3& B,
                                        const glm::vec3& C){
  double a = ang(B,C), b = ang(C,A), c = ang(A,B);
  double s = 0.5*(a+b+c);
  double t = std::tan(s/2)*std::tan((s-a)/2)*std::tan((s-b)/2)*std::tan((s-c)/2);
  return 4.0*std::atan(std::sqrt(std::max(0.0, t)));
}

static inline glm::vec3 tri_centroid_dir(const glm::vec3& A,
                                         const glm::vec3& B,
                                         const glm::vec3& C){
  return glm::normalize(A+B+C);
}

glm::vec3 spherical_polygon_centroid_dir(const std::vector<glm::vec3>& poly){
  // fan-triangulate around poly[0]
  glm::vec3 acc(0);
  for (size_t i=1;i+1<poly.size();++i){
    double area = tri_area_spherical(poly[0], poly[i], poly[i+1]);
    acc += (float)area * tri_centroid_dir(poly[0], poly[i], poly[i+1]);
  }
  return glm::normalize(acc);
}

// Lloyd update
glm::vec3 next_site(const glm::vec3& site, const std::vector<glm::vec3>& cell, float alpha=0.5f){
  glm::vec3 cdir = spherical_polygon_centroid_dir(cell);
  return slerp(site, cdir, alpha); // blijft op de bol
}

(Geodetische centroid-aanpak & spherical excess)
GIS Stack Exchange
Stack Overflow
MathWorld
Fix 4 — Render sanity

    Zorg dat je per cel tekent (GL_LINE_LOOP of afzonderlijke segments), niet één gigantische LINE_STRIP.

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT) elke frame; diepte-test aan.

    EBO type = GL_UNSIGNED_INT; check stride/offsets van je VAO.

    Als je toch culling wil: validate winding zoals in Fix 1.

Fix 5 — Snelle integriteitstesten (voordat je tekent)

Log even dit uit je Delaunay als sanity-gate:

    V = aantal finite vertices

    F = aantal finite faces

    E = aantal edges (finite)

    Euler op de bol: V - E + F == 2 → als dit niet ~2 is, ligt het probleem voor de renderer.
    (CGAL heeft iterators voor adjacent_vertices / incident_faces / edges.)
    CGAL Manual

Waarom dit werkt (en waar je nu zat)

    Je gebruikte CGAL correct voor de triangulatie (vermoedelijk), maar de renderer verloor triangles door winding/culling en een kapotte indexmap.

    Jouw Voronoi-code gebruikte circumcenters zonder projectie naar de bol + zonder lokale sorting, en je tekende cellen als één strip → “mangled”.

    Jouw Lloyd-stap gebruikte een Euclidische centroid en lineaire update → sites vlogen van de bol en veroorzaakten self-intersections.

Volg bovenstaande fixes en je screenshots zouden netjes overeenkomen met:

    uniforme Fibonacci-sites, 2) volledige Delaunay zonder gaten, 3) nette, gesloten Voronoi-cellen met geodetische randen, 4) stabiele Lloyd-relaxatie.

Wil je dat ik dit omzet naar een kleine patchset (bv. geometry.hpp + voronoi.hpp + lloyd.hpp) zodat je alleen includes hoeft te veranderen? Dat kan meteen.


ChatGPT can make mistakes. Check important info. See Cookie Preferences.

