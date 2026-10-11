
/*
 FEATURE PHONE
 FRONT FACE / TOP COVER
 Version 2.0

 All dimensions in millimetres.
 Screen dimensions are provisional.
*/

$fn = 64;

// ===============================
// 1. FRONT COVER
// ===============================

phone_width = 42;
phone_height = 100;
front_thickness = 2.5;
corner_radius = 5;

// ===============================
// 2. SCREEN CUTOUT
// ===============================

// Replace these with measured LCD
// visible-area/bezel dimensions.

screen_width = 36.72;
screen_height = 48.96;
screen_y = 22;
screen_radius = 3;


// ===============================
// 3. EARPIECE SPEAKER HOLES
// ===============================

speaker_y = 48;
speaker_hole_d = 1.5;
speaker_spacing = 2.5;
speaker_hole_count = 7;

// ===============================
// 4. NAVIGATION CONTROLS
// ===============================

nav_y = -11;
nav_center_d = 8;
nav_direction_d = 5.5;
nav_spacing = 5;

// ===============================
// 5. CALL BUTTONS
// ===============================

call_y = -9;
call_x = 12;
call_width= 7;
call_height = 4;

// ===============================
// 6. NUMERIC KEYPAD
// ===============================

key_width = 8;
key_height = 4;

key_column_spacing = 12.3;
key_row_spacing = 8.2;

key_first_y = -21;

key_corner_radius = 1.5;

// ===============================
// 7. HELPER FUNCTIONS
// ===============================

module rounded_rect(w, h, r) {

    hull() {
        for (x = [-w/2+r, w/2-r])
            for (y = [-h/2+r, h/2-r])
                translate([x,y])
                    circle(r=r);
    }
}

// A through-cut extending beyond
// both faces of the cover.
module through_cut() {

    translate([0,0,-0.5])
        linear_extrude(
            height=front_thickness+1
        )
            children();
}

// ===============================
// 8. MAIN FRONT PANEL
// ===============================

module front_panel() {

    linear_extrude(
        height=front_thickness
    )
        rounded_rect(
            phone_width,
            phone_height,
            corner_radius
        );
}

// ===============================
// 9. SCREEN OPENING
// ===============================

module screen_cutout() {

    translate([0,screen_y,0])
        through_cut()
            rounded_rect(
                screen_width,
                screen_height,
                screen_radius
            );
}

// ===============================
// 10. SPEAKER HOLES
// ===============================

module speaker_holes() {

    for (i=[0:speaker_hole_count-1]) {

        x = (i-(speaker_hole_count-1)/2)
            * speaker_spacing;

        translate([x,speaker_y,0])
            through_cut()
                circle(d=speaker_hole_d);
    }
}

// ===============================
// 11. NAVIGATION CUTOUTS
// ===============================

module navigation_cutouts() {

    // Centre OK / Select
    translate([0,nav_y,0])
        through_cut()
            rounded_rect(
                call_width -1,
                call_width -1,
                2
            );

    // Up
    translate([0,nav_y+nav_spacing,0])
        through_cut()
            rounded_rect(
                call_width -1,
                call_height - 2,
                1
            );

    // Down
    translate([0,nav_y-nav_spacing,0])
        through_cut()
            rounded_rect(
                call_width -1,
                call_height - 2,
                1
            );

    // Left
    translate([-nav_spacing,nav_y,0])
        through_cut()
            rounded_rect(
                call_height - 2,
                call_width -1,
                1
            );

    // Right
    translate([nav_spacing,nav_y,0])
        through_cut()
            rounded_rect(
                call_height - 2,
                call_width -1,
                1
            );
}

// ===============================
// 12. CALL / END BUTTON CUTOUTS
// ===============================

module call_button_cutouts() {

     // Options/Ok Button
    translate([-call_x,call_y + 1,0])
        through_cut()
            rounded_rect(
                call_width,
                call_height,
                2
            );

    // back/cancel/Escape
    translate([call_x,call_y + 1,0])
        through_cut()
            rounded_rect(
                call_width,
                call_height,
                2
            );

    // Call button
    translate([-call_x,call_y -6,0])
        through_cut()
            rounded_rect(
                call_width,
                call_height,
                2
            );

    // End / power button
    translate([call_x,call_y -6,0])
        through_cut()
            rounded_rect(
                call_width,
                call_height,
                2
            );
}

// ===============================
// 13. NUMERIC KEYPAD CUTOUTS
// ===============================

module numeric_keypad_cutouts() {

    for (row=[0:3]) {

        for (col=[-1:1]) {

            x = col*key_column_spacing;
            y = key_first_y
                - row*key_row_spacing;

            translate([x,y,0])
                through_cut()
                    rounded_rect(
                        key_width,
                        key_height,
                        key_corner_radius
                    );
        }
    }
}

// ===============================
// 14. COMPLETE FRONT FACE
// ===============================

module front_cover() {

    difference() {

        front_panel();

        screen_cutout();

        speaker_holes();

        navigation_cutouts();

        call_button_cutouts();

        numeric_keypad_cutouts();
    }
}

// ===============================
// 15. FINAL MODEL
// ===============================

front_cover();
