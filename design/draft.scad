
/* Feature Phone Enclosure — Version 1 */

// Phone dimensions in millimetres
phone_width = 55;
phone_height = 125;
phone_thickness = 18;
corner_radius = 8;

// Rounded rectangular body
module phone_body() {
    linear_extrude(height = phone_thickness)
        offset(r = corner_radius)
            square([
                phone_width - 2*corner_radius,
                phone_height - 2*corner_radius
            ], center = true);
}

// Display the phone body
phone_body();
