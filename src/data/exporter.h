#pragma once
#include "mesh.h"
#include "land_plot.h"
#include <string>
#include <vector>

namespace SpherePartition {
namespace Data {

class Exporter {
public:
    /// Export mesh to Wavefront OBJ format
    static bool export_to_obj(const Mesh& mesh, const std::string& filename);
    
    /// Export land plots to GeoJSON format
    static bool export_to_geojson(const std::vector<LandPlot>& plots, const std::string& filename);
    
    /// Export land plots to CSV format
    static bool export_to_csv(const std::vector<LandPlot>& plots, const std::string& filename);
    
    /// Export mesh vertices to PLY format
    static bool export_to_ply(const Mesh& mesh, const std::string& filename);
    
private:
    static std::string generate_obj_content(const Mesh& mesh);
    static std::string generate_geojson_content(const std::vector<LandPlot>& plots);
    static std::string generate_csv_content(const std::vector<LandPlot>& plots);
    static std::string generate_ply_content(const Mesh& mesh);
};

} // namespace Data
} // namespace SpherePartition