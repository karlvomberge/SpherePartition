#pragma once
#include <stdexcept>
#include <string>

namespace SpherePartition {
namespace Core {

enum class ErrorCode {
    SUCCESS = 0,
    INVALID_POINT_COUNT,
    CGAL_COMPUTATION_FAILED,
    OPENGL_INIT_ERROR,
    FILE_IO_ERROR,
    INSUFFICIENT_MEMORY,
    INVALID_PARAMETERS
};

class SpherePartitionException : public std::runtime_error {
private:
    ErrorCode error_code_;

public:
    explicit SpherePartitionException(ErrorCode code, const std::string& message)
        : std::runtime_error(message), error_code_(code) {}
    
    ErrorCode code() const noexcept { return error_code_; }
    
    static std::string error_code_to_string(ErrorCode code);
};

// Convenience macros for error handling
#define SP_THROW(code, msg) throw SpherePartition::Core::SpherePartitionException(code, msg)
#define SP_CHECK(condition, code, msg) if (!(condition)) { SP_THROW(code, msg); }

} // namespace Core
} // namespace SpherePartition