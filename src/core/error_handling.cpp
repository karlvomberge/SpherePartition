#include "error_handling.h"

namespace SpherePartition {
namespace Core {

std::string SpherePartitionException::error_code_to_string(ErrorCode code) {
    switch (code) {
        case ErrorCode::SUCCESS:
            return "Success";
        case ErrorCode::INVALID_POINT_COUNT:
            return "Invalid point count";
        case ErrorCode::CGAL_COMPUTATION_FAILED:
            return "CGAL computation failed";
        case ErrorCode::OPENGL_INIT_ERROR:
            return "OpenGL initialization error";
        case ErrorCode::FILE_IO_ERROR:
            return "File I/O error";
        case ErrorCode::INSUFFICIENT_MEMORY:
            return "Insufficient memory";
        case ErrorCode::INVALID_PARAMETERS:
            return "Invalid parameters";
        default:
            return "Unknown error";
    }
}

} // namespace Core
} // namespace SpherePartition