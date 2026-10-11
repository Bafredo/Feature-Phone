
/*
 FEATURE PHONE ENCLOSURE
 Draft Version 1.0

 Units: millimetres
 Design: Classic candybar phone

 Includes:
 - Front shell
 - Hollow interior
 - Display opening
 - Numeric keypad
 - Navigation controls
 - Speaker and microphone
 - USB port
 - PCB mounting posts
 - Battery support rails
 - Removable screw-on back cover

 NOTE: Concept design.
 Dimensions must be checked against
 real hardware before manufacturing.
*/

$fn = 48;

// ===================================
// 1. DISPLAY SETTINGS
// ===================================

// "assembled", "exploded", "front",
// "shell", "back", "print"
view_mode = "exploded";

show_buttons = true;
show_screen = true;
show_battery = false;

// ===================================
// 2. MAIN PHONE DIMENSIONS
// ===================================

phone_w = 55;
phone_h = 125;

shell_depth = 16;
back_thickness = 2;

wall = 2;
front_thickness = 2.5;

corner_r = 8;

clearance = 0.35;

// ===================================
// 3. DISPLAY DIMENSIONS
// ===================================

screen_w = 38;
screen_h = 30;
screen_y = 29;

screen_cut_w = screen_w + 0.6;
screen_cut_h = screen_h + 0.6;

// ===================================
// 4. KEYPAD DIMENSIONS
// ===================================

key_w = 10;
key_h = 7;
key_r = 1.5;

key_spacing_x = 14;
key_spacing_y = 10;

key_start_y = -25;

button_gap = 0.35;

// ===================================
// 5. NAVIGATION DIMENSIONS
// ===================================

nav_y = 4;
nav_offset = 10.5;

nav_center_r = 5;
nav_arrow_r = 3.1;

function key_y(row) =
    key_start_y - row * key_spacing_y;

// ===================================
// 6. MOUNTING DIMENSIONS
// ===================================

screw_x = 22.5;
screw_y = 53;

screw_hole_r = 1.1;
screw_boss_r = 4;

pcb_post_height = 5;
pcb_post_r = 3;
pcb_hole_r = 1.1;

// Preliminary PCB positions
pcb_mounts = [
    [-17, -5],
    [ 17, -5],
    [-17, 36],
    [ 17, 36]
];

// ===================================
// 7. BATTERY PLACEHOLDER
// ===================================

battery_w = 34;
battery_h = 42;
battery_d = 6;

battery_y = -19;

// ===================================
// 8. HELPER SHAPES
// ===================================

module rounded_rectangle(w, h, r) {
    offset(r = r)
        square([
            w - 2*r,
            h - 2*r
        ], center = true);
}

module rounded_box(w, h, d, r) {
    linear_extrude(height = d)
        rounded_rectangle(w, h, r);
}

module key_shape(w, h, d, r) {
    rounded_box(w, h, d, r);
}

// ===================================
// 9. KEYPAD OPENINGS
// ===================================

module keypad_openings() {

    for (row = [0:3]) {
        for (col = [-1:1]) {

            translate([
                col * key_spacing_x,
                key_y(row),
                -0.5
            ])
                key_shape(
                    key_w + 2*button_gap,
                    key_h + 2*button_gap,
                    front_thickness + 1,
                    key_r
                );
        }
    }
}

// ===================================
// 10. NAVIGATION OPENINGS
// ===================================

module navigation_openings() {

    // Centre select button
    translate([0, nav_y, -0.5])
        cylinder(
            h = front_thickness + 1,
            r = nav_center_r + button_gap
        );

    // Four directional controls
    for (a = [0:90:270]) {

        translate([
            nav_offset*cos(a),
            nav_y + nav_offset*sin(a),
            -0.5
        ])
            cylinder(
                h = front_thickness + 1,
                r = nav_arrow_r + button_gap
            );
    }

    // Call and end buttons
    for (x = [-16, 16]) {

        translate([x, -12, -0.5])
            key_shape(
                9,
                6,
                front_thickness + 1,
                2
            );
    }
}

// ===================================
// 11. DISPLAY OPENING
// ===================================

module display_opening() {

    translate([
        0,
        screen_y,
        -0.5
    ])
        rounded_box(
            screen_cut_w,
            screen_cut_h,
            front_thickness + 1,
            2
        );
}

// ===================================
// 12. SPEAKER OPENINGS
// ===================================

module speaker_openings() {

    for (i = [-3:3]) {

        translate([
            i * 3,
            53,
            -0.5
        ])
            cylinder(
                h = front_thickness + 1,
                r = 0.75
            );
    }
}

// ===================================
// 13. MICROPHONE OPENING
// ===================================

module microphone_opening() {

    translate([0, -59.5, -0.5])
        cylinder(
            h = front_thickness + 1,
            r = 0.85
        );
}

// ===================================
// 14. USB CHARGING PORT
// ===================================

module usb_opening() {

    // Generic USB-C sized opening.
    // Actual connector alignment TBD.

    translate([
        0,
        -phone_h/2,
        9
    ])
        cube(
            [10, 7, 4],
            center = true
        );
}

// ===================================
// 15. INTERNAL CAVITY
// ===================================

module internal_cavity() {

    translate([0, 0, front_thickness])
        rounded_box(
            phone_w - 2*wall,
            phone_h - 2*wall,
            shell_depth + 1,
            max(0.5, corner_r - wall)
        );
}

// ===================================
// 16. SCREW BOSSES
// ===================================

module screw_bosses() {

    for (x = [-screw_x, screw_x]) {
        for (y = [-screw_y, screw_y]) {

            translate([x, y, front_thickness])
                cylinder(
                    h = shell_depth
                        - front_thickness,
                    r = screw_boss_r
                );
        }
    }
}

module screw_pilot_holes() {

    for (x = [-screw_x, screw_x]) {
        for (y = [-screw_y, screw_y]) {

            translate([
                x, y,
                shell_depth - 8
            ])
                cylinder(
                    h = 9,
                    r = screw_hole_r
                );
        }
    }
}

// ===================================
// 17. PCB MOUNTING POSTS
// ===================================

module pcb_mounting_posts() {

    for (p = pcb_mounts) {

        translate([
            p[0],
            p[1],
            front_thickness
        ])
        difference() {

            cylinder(
                h = pcb_post_height,
                r = pcb_post_r
            );

            translate([0, 0, -0.1])
                cylinder(
                    h = pcb_post_height + 0.2,
                    r = pcb_hole_r
                );
        }
    }
}

// ===================================
// 18. BATTERY SUPPORT RAILS
// ===================================

module battery_rails() {

    rail_x = battery_w/2 + 1.5;

    for (x = [-rail_x, rail_x]) {

        translate([
            x,
            battery_y,
            front_thickness
        ])
            cube(
                [2, battery_h, 4],
                center = false
            );
    }
}

// ===================================
// 19. FRONT SHELL
// ===================================

module front_shell() {

    color("dimgray")
    union() {

        difference() {

            union() {

                // Outer enclosure
                rounded_box(
                    phone_w,
                    phone_h,
                    shell_depth,
                    corner_r
                );

                // Internal screw bosses
                screw_bosses();
            }

            // Hollow interior
            internal_cavity();

            // Display
            display_opening();

            // Keypad
            keypad_openings();

            // Navigation
            navigation_openings();

            // Audio openings
            speaker_openings();
            microphone_opening();

            // Charging port
            usb_opening();

            // Screw pilot holes
            screw_pilot_holes();
        }

        // Internal component mounts
        pcb_mounting_posts();
        battery_rails();
    }
}

// ===================================
// 20. BACK COVER
// ===================================

module back_cover() {

    color("slategray")
    difference() {

        rounded_box(
            phone_w,
            phone_h,
            back_thickness,
            corner_r
        );

        // Through holes for M2 screws
        for (x = [-screw_x, screw_x]) {
            for (y = [-screw_y, screw_y]) {

                translate([x, y, -0.5])
                    cylinder(
                        h = back_thickness + 1,
                        r = 1.35
                    );
            }
        }
    }
}

// ===================================
// 21. SCREEN PLACEHOLDER
// ===================================

module screen_placeholder() {

    color([0.08, 0.42, 0.66])
        translate([
            0,
            screen_y,
            -0.35
        ])
            rounded_box(
                screen_w,
                screen_h,
                0.8,
                2
            );
}

// ===================================
// 22. KEYPAD BUTTONS
// ===================================

module keypad_buttons() {

    for (row = [0:3]) {
        for (col = [-1:1]) {

            translate([
                col * key_spacing_x,
                key_y(row),
                -0.7
            ])
                color("silver")
                    key_shape(
                        key_w,
                        key_h,
                        2,
                        key_r
                    );
        }
    }
}

// ===================================
// 23. NAVIGATION BUTTONS
// ===================================

module navigation_buttons() {

    color("silver") {

        translate([0, nav_y, -0.7])
            cylinder(h = 2, r = nav_center_r);

        for (a = [0:90:270]) {

            translate([
                nav_offset*cos(a),
                nav_y + nav_offset*sin(a),
                -0.7
            ])
                cylinder(
                    h = 2,
                    r = nav_arrow_r
                );
        }
    }

    // Green call button
    color("limegreen")
        translate([-16, -12, -0.7])
            key_shape(8.2, 5.2, 2, 1.8);

    // Red end button
    color("red")
        translate([16, -12, -0.7])
            key_shape(8.2, 5.2, 2, 1.8);
}

// ===================================
// 24. BATTERY PLACEHOLDER
// ===================================

module battery_placeholder() {

    color([0.2, 0.2, 0.3, 0.6])
        translate([
            0,
            battery_y,
            7
        ])
            cube(
                [
                    battery_w,
                    battery_h,
                    battery_d
                ],
                center = true
            );
}

// ===================================
// 25. ASSEMBLED PHONE
// ===================================

module assembled_phone() {

    front_shell();

    translate([
        0, 0, shell_depth
    ])
        back_cover();

    if (show_screen)
        screen_placeholder();

    if (show_buttons) {
        keypad_buttons();
        navigation_buttons();
    }

    if (show_battery)
        battery_placeholder();
}

// ===================================
// 26. EXPLODED VIEW
// ===================================

module exploded_phone() {

    // Main front shell
    front_shell();

    // Screen and controls
    if (show_screen)
        screen_placeholder();

    if (show_buttons) {
        keypad_buttons();
        navigation_buttons();
    }

    // Back cover separated on X axis
    translate([
        phone_w + 20,
        0,
        0
    ])
        back_cover();
}

// ===================================
// 27. PRINT LAYOUT
// ===================================

module print_layout() {

    front_shell();

    translate([
        phone_w + 15,
        0,
        0
    ])
        back_cover();
}

// ===================================
// 28. FINAL RENDER SELECTION
// ===================================

// if (view_mode == "assembled") {

//     assembled_phone();

// } else if (view_mode == "exploded") {

    exploded_phone();

// } else if (view_mode == "front") {

//     front_shell();

//     if (show_screen)
//         screen_placeholder();

//     if (show_buttons) {
//         keypad_buttons();
//         navigation_buttons();
//     }

// } else if (view_mode == "shell") {

//     front_shell();

// } else if (view_mode == "back") {

//     back_cover();

// } else if (view_mode == "print") {

//     print_layout();
// }
