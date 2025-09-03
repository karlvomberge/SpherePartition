#!/bin/bash

# Auto Screenshot Script for SpherePartition Step-by-Step Mode
# This script provides instructions for manual screenshot capture

echo "=== SpherePartition Step-by-Step Screenshot Guide ==="
echo ""

# Clean up any existing screenshots
rm -f step_*.png

echo "MANUAL PROCESS (Recommended):"
echo "1. Open a new terminal and run:"
echo "   cd $(pwd)"
echo "   DISPLAY=:0 ./SpherePartition"
echo ""
echo "2. When the sphere appears, press 'T' to enter step-by-step mode"
echo ""
echo "3. For each step, run these commands in another terminal:"
echo ""
echo "Step 1 (Fibonacci Points - current view):"
echo "   gnome-screenshot -w -f step_1_fibonacci_points.png"
echo ""
echo "Step 2 (Press RIGHT arrow, then):"
echo "   gnome-screenshot -w -f step_2_delaunay_triangulation.png"
echo ""
echo "Step 3 (Press RIGHT arrow, then):"
echo "   gnome-screenshot -w -f step_3_initial_voronoi.png"
echo ""
echo "Step 4 (Press RIGHT arrow, then):"
echo "   gnome-screenshot -w -f step_4_lloyd_relaxation.png"
echo ""
echo "Step 5 (Press RIGHT arrow, then):"
echo "   gnome-screenshot -w -f step_5_final_patches.png"
echo ""
echo "4. After taking all screenshots, close the application"
echo ""
echo "ALTERNATIVELY - Quick screenshot commands:"
echo "You can copy-paste these commands one by one while navigating:"

cat << 'EOF'

# After starting the app and pressing T:
gnome-screenshot -w -f step_1_fibonacci_points.png

# Press RIGHT, then:
gnome-screenshot -w -f step_2_delaunay_triangulation.png

# Press RIGHT, then:
gnome-screenshot -w -f step_3_initial_voronoi.png

# Press RIGHT, then:
gnome-screenshot -w -f step_4_lloyd_relaxation.png

# Press RIGHT, then:
gnome-screenshot -w -f step_5_final_patches.png

EOF

echo ""
echo "Once you have the screenshots, I can analyze them to verify the improvements!"