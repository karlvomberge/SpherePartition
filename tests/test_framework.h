#pragma once
#include <iostream>
#include <string>
#include <sstream>
#include <cmath>

namespace TestFramework {

class TestResults {
public:
    int passed = 0;
    int failed = 0;
    
    void pass(const std::string& test_name) {
        std::cout << "[PASS] " << test_name << std::endl;
        passed++;
    }
    
    void fail(const std::string& test_name, const std::string& message) {
        std::cout << "[FAIL] " << test_name << ": " << message << std::endl;
        failed++;
    }
    
    int total() const { return passed + failed; }
    
    void print_summary() const {
        std::cout << "\nTest Results: " << passed << "/" << total() << " passed";
        if (failed > 0) {
            std::cout << " (" << failed << " failed)";
        }
        std::cout << std::endl;
    }
    
    bool all_passed() const { return failed == 0 && passed > 0; }
};

#define ASSERT_TRUE(condition, message) \
    do { \
        if (condition) { \
            results.pass(__func__ + std::string(": ") + #condition); \
        } else { \
            results.fail(__func__, message); \
        } \
    } while(0)

#define ASSERT_FALSE(condition, message) \
    do { \
        if (!(condition)) { \
            results.pass(__func__ + std::string(": !") + #condition); \
        } else { \
            results.fail(__func__, message); \
        } \
    } while(0)

#define ASSERT_EQ(expected, actual, message) \
    do { \
        if ((expected) == (actual)) { \
            results.pass(__func__ + std::string(": ") + #expected + " == " + #actual); \
        } else { \
            std::ostringstream oss; \
            oss << message << " (expected: " << (expected) << ", actual: " << (actual) << ")"; \
            results.fail(__func__, oss.str()); \
        } \
    } while(0)

#define ASSERT_NEAR(expected, actual, tolerance, message) \
    do { \
        if (std::abs((expected) - (actual)) < (tolerance)) { \
            results.pass(__func__ + std::string(": ") + #expected + " ≈ " + #actual); \
        } else { \
            std::ostringstream oss; \
            oss << message << " (expected: " << (expected) << ", actual: " << (actual) \
                << ", tolerance: " << (tolerance) << ")"; \
            results.fail(__func__, oss.str()); \
        } \
    } while(0)

} // namespace TestFramework