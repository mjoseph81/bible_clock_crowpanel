// ============================================================================
// Elecrow CrowPanel 4.2" E-Paper (With Case) - Picture Frame Desk Stand
// Orientation: Landscape | Viewing Window: 90mm x 70mm | Tilt: 15 deg
// Cased Unit Outer Dimensions: 108mm (W) x 88mm (H) x 9.5mm (Thickness)
// Active Screen Offsets: 14mm from bottom edge, 7.8mm symmetric side indent
// Side Openings: Both Left & Right span 18mm from bottom to 18mm from top
// ============================================================================

// --- Viewing Window & Front Picture Frame ---
win_w       = 90.0;    // Visible screen width (mm)
win_h       = 70.0;    // Visible screen height (mm)
side_wing   = 50.8;    // 2.0-inch solid frame extension on each side
bot_border  = 17.0;    // 3.0 mm bottom cage wall + 14.0 mm display bottom chin
top_border  = 14.0;    // Top picture frame border above viewing window

frame_w     = win_w + 2 * side_wing;              // 191.6 mm total front frame width
frame_h     = win_h + bot_border + top_border;    // 101.0 mm total front frame height
bezel_t     = 3.5;     // Front bezel thickness

// Vertical offset of the 90x70 viewing window from the center of the front frame
win_y_off   = (-frame_h / 2) + bot_border + (win_h / 2);

// --- Cased Display Dimensions + Slide-In Tolerances ---
disp_h      = 88.0;    // Exact height of cased display (mm)
pcb_w       = 109.0;   // 108.0 mm cased width + 1.0 mm slide clearance (0.5 mm/side)
pcb_h       = 88.6;    // 88.0 mm cased height + 0.6 mm clearance
cage_d      = 10.5;    // 9.5 mm cased thickness + 1.0 mm depth clearance
wall        = 3.0;     // Rear cage wall thickness
rear_lip    = 5.0;     // Rear retaining lip width

cage_w      = pcb_w + 2 * wall;          // 115.0 mm narrow rear cage width
tilt        = 15.0;    // Backward tilt angle (degrees)
base_d      = 60.0;    // Front-to-back desk base depth (mm)
base_t      = 4.5;     // Base plate thickness (mm)

// --- 1. Solid Outer Body (Wide Front Bezel + Narrow Center Wedge + Base) ---
module outer_body() {
    total_d = bezel_t + cage_d + wall;
    top_y   = frame_h * sin(tilt);
    top_z   = base_t + frame_h * cos(tilt);
    back_y  = top_y + total_d * cos(tilt);
    back_z  = top_z - total_d * sin(tilt);

    union() {
        // A. Narrow Center Wedge + Desk Base (115.0 mm wide, supports cased unit)
        rotate([90, 0, 90])
            linear_extrude(height = cage_w, center = true)
                polygon([
                    [0,      0],        // Front-bottom on desk
                    [base_d, 0],        // Rear-bottom on desk
                    [base_d, base_t],   // Top of rear desk foot
                    [back_y, back_z],   // Top-rear of cage
                    [top_y,  top_z],    // Top-front of frame
                    [0,      base_t]    // Front step
                ]);

        // B. Wide Front Picture-Frame Bezel (191.6 mm wide, solid 2" wings)
        translate([0, 0, base_t])
            rotate([90 - tilt, 0, 0])
                rotate([0, 180, 0])
                    translate([0, frame_h / 2, bezel_t / 2])
                        cube([frame_w, frame_h, bezel_t], center = true);

        // C. Full-Width Front Base Lip (191.6 mm wide along bottom edge for stability)
        translate([0, base_t, base_t / 2])
            cube([frame_w, base_t * 2.5, base_t], center = true);
    }
}

// --- 2. Cutouts in the Tilted Frame Coordinate System ---
module tilted_cutouts() {
    cage_h    = pcb_h + wall;
    cage_y    = -frame_h / 2 + cage_h / 2;

    // Display bottom sits at (-frame_h / 2 + wall); top sits at (-frame_h / 2 + wall + disp_h)
    disp_bot_y = -frame_h / 2 + wall;
    disp_top_y = disp_bot_y + disp_h;

    // Symmetric side openings: 18 mm from bottom edge to 18 mm from top edge of display
    side_cut_h = (disp_top_y - 18.0) - (disp_bot_y + 18.0);   // 52.0 mm span
    side_cut_y = (disp_bot_y + 18.0) + (side_cut_h / 2);      // Centered at -3.5 mm

    translate([0, 0, base_t])
        rotate([90 - tilt, 0, 0])
            rotate([0, 180, 0])
                translate([0, frame_h / 2, 0]) {
                    // A. Front 90 x 70 mm Viewing Cutout (aligned 14 mm above pocket floor)
                    translate([0, win_y_off, 0])
                        cube([win_w, win_h, bezel_t * 6], center = true);

                    // B. Internal Slide-In Slot (109.0 x 88.6 x 10.5 mm, open at top)
                    translate([0, cage_y + wall / 2 + 8.0, bezel_t + cage_d / 2])
                        cube([pcb_w, pcb_h + 16.0, cage_d], center = true);

                    // C. Rear Open Window (cuts cleanly through sloped back wall)
                    translate([0, cage_y + rear_lip / 2 + 8.0, bezel_t + cage_d + 12.0])
                        cube([pcb_w - 2 * rear_lip, pcb_h - rear_lip + 16.0, 28.0], center = true);

                    // D. Left Cage Wall Opening: Spans 18mm from bottom to 18mm from top
                    translate([-(pcb_w / 2 + wall / 2), side_cut_y, bezel_t + cage_d / 2])
                        cube([wall * 4, side_cut_h, cage_d], center = true);

                    // E. Right Cage Wall Opening: Spans 18mm from bottom to 18mm from top
                    translate([(pcb_w / 2 + wall / 2), side_cut_y, bezel_t + cage_d / 2])
                        cube([wall * 4, side_cut_h, cage_d], center = true);
                }
}

difference() {
    outer_body();
    tilted_cutouts();
}
