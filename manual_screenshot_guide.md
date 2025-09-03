# Manual Screenshot Guide for Step Analysis

## Instructions:

1. **Start the program:**
   ```bash
   cd /home/karl-vom-berge/Development/SpherePartition
   DISPLAY=:0 ./SpherePartition
   ```

2. **Enter step-by-step mode:**
   - Press `T` key to enter tutorial mode
   - You should see "Entered step-by-step mode. Use LEFT/RIGHT arrows to navigate steps."

3. **Take screenshots for each step:**

   **Step 1 - Fibonacci Points:**
   - Should be automatically displayed
   - Take screenshot: `gnome-screenshot -w -f step_1_fibonacci.png`

   **Step 2 - Delaunay Triangulation:**
   - Press `RIGHT arrow`
   - Take screenshot: `gnome-screenshot -w -f step_2_delaunay.png`

   **Step 3 - Initial Voronoi:**
   - Press `RIGHT arrow`
   - Take screenshot: `gnome-screenshot -w -f step_3_voronoi.png`

   **Step 4 - Lloyd Relaxation:**
   - Press `RIGHT arrow`
   - Take screenshot: `gnome-screenshot -w -f step_4_lloyd.png`

   **Step 5 - Final Patches:**
   - Press `RIGHT arrow`
   - Take screenshot: `gnome-screenshot -w -f step_5_final.png`

4. **Alternative screenshot commands:**
   - `scrot -s filename.png` (select window)
   - `import filename.png` (ImageMagick)
   - Or use your system's screenshot tool

5. **Then analyze:**
   ```bash
   ls -la step_*.png
   ```

## Expected Results:
- Step 1: Colored point cloud on sphere
- Step 2: Green triangulation wireframe  
- Step 3: Sparse colored wireframe (Voronoi cells)
- Step 4: Similar but more uniform structure (Lloyd relaxed)
- Step 5: Smooth patch boundaries

The key improvement should be that Steps 3 and 4 now show clean, readable wireframes instead of dense visual clutter.