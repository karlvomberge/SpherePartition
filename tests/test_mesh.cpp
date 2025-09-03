#include "test_framework.h"
#include "../src/data/mesh.h"

using namespace TestFramework;
using namespace SpherePartition::Data;

TestResults results;

void test_mesh_creation() {
    Mesh mesh;
    
    ASSERT_TRUE(mesh.empty(), "New mesh should be empty");
    ASSERT_EQ(0, mesh.vertex_count(), "New mesh should have 0 vertices");
    ASSERT_EQ(0, mesh.triangle_count(), "New mesh should have 0 triangles");
}

void test_mesh_operations() {
    Mesh mesh;
    
    // Add some vertices
    mesh.positions.push_back({0.0f, 0.0f, 1.0f});
    mesh.positions.push_back({1.0f, 0.0f, 0.0f});
    mesh.positions.push_back({0.0f, 1.0f, 0.0f});
    
    mesh.colors.push_back({1.0f, 0.0f, 0.0f});
    mesh.colors.push_back({0.0f, 1.0f, 0.0f});
    mesh.colors.push_back({0.0f, 0.0f, 1.0f});
    
    mesh.indices.push_back({0, 1, 2});
    
    ASSERT_FALSE(mesh.empty(), "Mesh with data should not be empty");
    ASSERT_EQ(3, mesh.vertex_count(), "Should have 3 vertices");
    ASSERT_EQ(1, mesh.triangle_count(), "Should have 1 triangle");
    
    // Test clearing
    mesh.clear();
    ASSERT_TRUE(mesh.empty(), "Cleared mesh should be empty");
    ASSERT_EQ(0, mesh.vertex_count(), "Cleared mesh should have 0 vertices");
    ASSERT_EQ(0, mesh.triangle_count(), "Cleared mesh should have 0 triangles");
}

int main() {
    std::cout << "Testing Mesh Data Structure...\n" << std::endl;
    
    test_mesh_creation();
    test_mesh_operations();
    
    results.print_summary();
    
    return results.all_passed() ? 0 : 1;
}