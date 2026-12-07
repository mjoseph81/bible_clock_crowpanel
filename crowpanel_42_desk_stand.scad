// ============================================================================
// Elecrow CrowPanel 4.2" E-Paper (With Case) - Picture Frame Desk Stand
// Orientation: Landscape | Viewing Window: 90mm x 70mm | Tilt: 15 deg
// Cased Unit Outer Dimensions: 108mm (W) x 88mm (H) x 9.5mm (Thickness)
// Active Screen Offsets: 14mm from bottom edge, 7.8mm symmetric side indent
// Uniform Bezel: 26.0mm on all 4 sides | Flush Sloped Front Edge on Z=0
// ============================================================================

// --- Viewing Window & Uniform Front Picture Frame ---
win_w        = 90.0;   // Visible screen width (mm)
win_h        = 70.0;   // Visible screen height (mm)
bezel_border = 26.0;   // Uniform border on top, bottom, left, and right (mm)

side_wing    = bezel_border;
bot_border   = bezel_border;
top_border   = bezel_border;

frame_w      = win_w + 2 * side_wing;              // 142.0 mm total front frame width
frame_h      = win_h + bot_border + top_border;    // 122.0 mm total front frame height
bezel_t      = 3.5;    // Front bezel thickness

// --- Cased Display Dimensions + Slide-In Tolerances ---
disp_h       = 88.0;   // Exact height of cased display (mm)
pcb_w        = 109.0;  // 108.0 mm cased width + 1.0 mm slide clearance (0.5 mm/side)
pcb_h        = 88.6;   // 88.0 mm cased height + 0.6 mm clearance
cage_d       = 10.5;   // 9.5 mm cased thickness + 1.0 mm depth clearance
wall         = 3.0;    // Uniform rear cage wall thickness
rear_lip     = 5.0;    // Rear retaining lip width

// Align display bottom (14mm chin) with bottom of centered 90x70 viewing window
cage_bot_off = bot_border - 14.0 - wall;           // 9.0 mm step from bottom of frame to cage floor

cage_w       = pcb_w + 2 * wall;         // 115.0 mm rear cage width
tilt         = 15.0;   // Backward tilt angle (degrees)
base_d       = 60.0;   // Front-to-back desk base depth (mm)
base_t       = 4.5;    // Base plate thickness (mm)
leg_w        = 10.0;   // Width of each left/right rear support leg (mm)

// --- 1. Solid Outer Body (Flush Sloped Bezel on Z=0 + Slim Rear Cage + Twin Legs) ---
module outer_body() {
    total_d   = bezel_t + cage_d + wall;   // 17.0 mm uniform shell depth
    cage_h    = pcb_h + wall;              // 91.6 mm cage height
    leg_top_h = cage_bot_off + cage_h * 0.72;

    // Desk contact coordinates starting directly from Z = 0
    leg_y     = leg_top_h * sin(tilt);
    leg_z     = leg_top_h * cos(tilt);
    back_y    = leg_y + total_d * cos(tilt);
    back_z    = leg_z - total_d * sin(tilt);

    difference() {
        union() {
            // A. Uniform Front Picture-Frame Bezel starting directly at Z = 0
            rotate([90 - tilt, 0, 0])
                rotate([0, 180, 0])
                    translate([0, frame_h / 2, bezel_t / 2])
                        cube([frame_w, frame_h, bezel_t], center = true);

            // B. Slim Uniform-Wall Rear Cage Housing starting directly at Z = 0
            rotate([90 - tilt, 0, 0])
                rotate([0, 180, 0])
                    translate([0, cage_bot_off + cage_h / 2, total_d / 2])
                        cube([cage_w, cage_h, total_d], center = true);

            // C. Twin Left & Right Rear Support Legs + Desk Base (flush at front Z = 0)
            for (side = [-1, 1]) {
                translate([side * (cage_w / 2 - leg_w / 2), 0, 0])
                    rotate([90, 0, 90])
                        linear_extrude(height = leg_w, center = true)
                            polygon([
                                [0,      0],        // Front-bottom edge on desk (no vertical step)
                                [base_d, 0],        // Rear-bottom on desk
                                [base_d, base_t],   // Top of rear desk foot
                                [back_y, back_z],   // Gusset attachment to rear cage
                                [leg_y,  leg_z]     // Front-top of gusset
                            ]);
            }

            // D. Full-Width Front Base Plate tucked behind sloped front edge (Z = 0)
            translate([0, base_t * 1.8, base_t / 2])
                cube([frame_w, base_t * 2.6, base_t], center = true);
        }

        // Trim any tilted corner dipping below Z = 0 so the entire bottom rests flat on the build plate
        translate([0, 0, -10.0])
            cube([frame_w + 20.0, base_d + 40.0, 20.0], center = true);
    }
}

// --- 2. Cutouts in the Tilted Frame Coordinate System ---
module tilted_cutouts() {
    cage_h    = pcb_h + wall;
    cage_y    = -frame_h / 2 + cage_bot_off + cage_h / 2;

    disp_bot_y = -frame_h / 2 + cage_bot_off + wall;
    disp_top_y = disp_bot_y + disp_h;

    // Symmetric side openings: 18 mm from bottom edge to 18 mm from top edge of display
    side_cut_h = (disp_top_y - 18.0) - (disp_bot_y + 18.0);   // 52.0 mm span
    side_cut_y = (disp_bot_y + 18.0) + (side_cut_h / 2);

    rotate([90 - tilt, 0, 0])
        rotate([0, 180, 0])
            translate([0, frame_h / 2, 0]) {
                // A. Centered Front 90 x 70 mm Viewing Cutout
                cube([win_w, win_h, bezel_t * 6], center = true);

                // B. Internal Slide-In Slot (109.0 x 88.6 x 10.5 mm, open at top)
                translate([0, cage_y + wall / 2 + 12.0, bezel_t + cage_d / 2])
                    cube([pcb_w, pcb_h + 24.0, cage_d], center = true);

                // C. Rear Open Window (cuts cleanly through 3mm back wall)
                translate([0, cage_y + rear_lip / 2 + 12.0, bezel_t + cage_d + 6.0])
                    cube([pcb_w - 2 * rear_lip, pcb_h - rear_lip + 24.0, 16.0], center = true);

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
