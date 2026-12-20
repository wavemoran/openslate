// =====================================================================
//  OpenSlate case for the Waveshare ESP32-S3-Touch-LCD-3.5B (SKU 31137)
//  with an internal LiPo battery. See README.md for how to choose a
//  button style, print it and put it together.
//
//  Tuned for ordering from an online print service in
//  MJF nylon (PA12), e.g. JLC3DP: tolerance ~±0.3 mm, no supports.
//
//  Dimensions come from Waveshare's outline drawing and 3D STEP model.
//
//  How it goes together:
//    - The cover glass (92.44 x 61.00 mm) sits flush in a recess,
//      resting on a 2 mm ledge.
//    - 4x M2 x 10 mm screws come up through the floor into the board's
//      threaded standoffs and pull the glass down onto the ledge.
//    - The battery lies flat on the floor under the board.
//    - Only the PWR button can be reached from outside. OpenSlate does
//      not use BOOT and RST, so the wall covers them.
//    - The power button comes in two styles:
//        "flex"    - a springy tab cut into the wall (no loose parts)
//        "plunger" - a hole plus a separate printed pin
//
//  Parts to export (set `part`, F6, File > Export > STL):
//    "case_flex"      case with the built-in flexible button
//    "case_plunger"   case with a hole for the pin
//    "plunger_sprue"  4 pins on a snap-off bar (two lengths, two of each)
//
//  Coordinates (looking at the screen, landscape):
//    origin = glass center, +x = USB-C end, +y = button edge,
//    z = 0 at the case bottom, glass top at z = H.
// =====================================================================

part = "assembled_flex";
// "assembled_flex" | "assembled_plunger" |
// "case_flex" | "case_plunger" | "plunger_sprue"

/* ---------- Board (Waveshare drawing + STEP) ---------- */
glass_l    = 92.44;
glass_w    = 61.00;
glass_r    = 6.0;
glass_t    = 1.10;
back_depth = 11.5;   // glass top -> bottom of the M2 standoffs
hole_dx    = 72.0;
hole_dy    = 48.5;
pcb_inset  = 3.24;   // PCB edge distance inside the glass edge (long sides)
active_l   = 73.44;
active_w   = 48.96;

/* ---------- Openings (STEP) ---------- */
usb_depth  = 8.7;    // USB-C center below glass top, +x end, centered
usb_open_w = 12.6;   // room for a cable's plastic overmold
usb_open_h = 7.2;

// Side buttons on the +y edge: PWR is at x = 25, RESET at 16.5, BOOT at 8.
// Add a position to this list to open the wall for that button too.
btn_x         = [25.0];
btn_depth     = 8.2;                // button center below glass top
btn_tip_inset = 3.65;               // button tips, inside the glass edge

/* ---------- Battery ---------- */
// 603450: 50 x 34 x 6 mm (~1200 mAh). For 103450 (2000 mAh) set batt_t = 10.
batt_l = 50.0;
batt_w = 34.0;
batt_t = 6.0;
gap    = 0.6;

/* ---------- Case ---------- */
wall     = 1.8;
floor_t  = 2.0;
ledge    = 2.0;
clr      = 0.3;    // glass-to-recess clearance per side (MJF ±0.3)
post_gap = 0.3;

/* ---------- Screws ---------- */
screw_len    = 10.0;
screw_engage = 3.0;   // thread depth into the standoff (keep <= 3.5)
screw_d      = 2.5;
head_d       = 4.4;
post_d       = 5.6;

/* ---------- Flex button ---------- */
flex_t      = 0.8;   // tab thickness: thinner = softer press
tab_w       = 5.5;   // tab width
tab_top     = 4.0;   // free end of the tab, depth below glass top
tab_hinge   = 15.0;  // hinged (attached) end, depth below glass top
slot_g      = 0.6;   // cut around the tab (MJF moving-part minimum 0.5)
nub_w       = 3.0;
nub_h       = 2.4;
nub_gap     = 0.5;   // nub tip to button tip at rest

/* ---------- Plunger ---------- */
plunger_d      = 2.9;
plunger_hole   = 3.5;  // 0.3 mm per side, allows for MJF hole tolerance
plunger_head_d = 4.0;
plunger_head_t = 1.1;
plunger_outs   = [1.0, 1.5];  // two lengths, to choose how far the pin sticks out
plunger_count  = 2;           // pins of each length (one is a spare)

rib_h = 1.6;
rib_t = 1.2;

$fn = 64;

/* ---------- Derived ---------- */
H  = floor_t + batt_t + gap + back_depth;
RL = glass_l + 2*clr;  RW = glass_w + 2*clr;
OL = RL + 2*wall;      OW = RW + 2*wall;
CL = glass_l - 2*ledge; CW = glass_w - 2*ledge;
post_top = H - back_depth - post_gap;
cb_depth = (H - back_depth) - (screw_len - screw_engage);
side_t   = OW/2 - CW/2;
y_out    = OW/2;                      // outer face of the +y wall
y_tip    = glass_w/2 - btn_tip_inset; // button tips

echo(str("Case outside: ", OL, " x ", OW, " x ", H, " mm"));
echo(str("Screw counterbore depth: ", cb_depth, " mm"));
if (cb_depth < 1.3) echo("WARNING: screw heads will stick out; use shorter screws");
if (y_tip + nub_gap < glass_w/2 - pcb_inset)
  echo("WARNING: flex nub would overlap the PCB edge");

/* ---------- Helpers ---------- */
module rbox(l, w, h, r) {
  rr = max(min(r, l/2 - 0.01, w/2 - 0.01), 0.1);
  linear_extrude(height = h)
    offset(r = rr) square([l - 2*rr, w - 2*rr], center = true);
}
module slot_x(len, w, h) {
  hull() for (s = [-1, 1])
    translate([0, s * max(w - h, 0) / 2, 0])
      rotate([0, 90, 0]) cylinder(d = h, h = len, center = true);
}
module corners() {
  for (sx = [-1, 1], sy = [-1, 1])
    translate([sx * hole_dx/2, sy * hole_dy/2, 0]) children();
}
// axis-aligned box from depth d0 to d1 (below glass top)
module zbox(x0, x1, y0, y1, d0, d1) {
  translate([x0, y0, H - d1]) cube([x1 - x0, y1 - y0, d1 - d0]);
}

/* ---------- Shell ---------- */
module shell_body() {
  difference() {
    rbox(OL, OW, H, glass_r + clr + wall);
    translate([0, 0, H - glass_t]) rbox(RL, RW, glass_t + 1, glass_r + clr);
    translate([0, 0, floor_t])     rbox(CL, CW, H, glass_r - ledge);
  }
}
module posts() { corners() cylinder(d = post_d, h = post_top); }
module ribs() {
  translate([0, 0, floor_t])
    difference() {
      rbox(batt_l + 2*clr + 2*rib_t, batt_w + 2*clr + 2*rib_t, rib_h, 1.5);
      translate([0, 0, -1]) rbox(batt_l + 2*clr, batt_w + 2*clr, rib_h + 2, 1);
      cube([batt_l + 10, 12, 2*rib_h + 2], center = true);  // wire gaps
    }
}
module screw_holes() {
  corners() {
    translate([0, 0, -1]) cylinder(d = screw_d, h = post_top + 2);
    translate([0, 0, -1]) cylinder(d = head_d, h = max(cb_depth, 0) + 1);
  }
}
module usb_opening() {
  translate([(CL/2 + OL/2) / 2, 0, H - usb_depth])
    slot_x(OL/2 - CL/2 + 2, usb_open_w, usb_open_h);
}

/* ---------- Flex buttons ---------- */
module flex_cuts() {
  for (x = btn_x) {
    // U-shaped slot through the wall, open at the top, hinged at the bottom
    difference() {
      zbox(x - tab_w/2 - slot_g, x + tab_w/2 + slot_g, CW/2 - 1, y_out + 1,
           tab_top - slot_g, tab_hinge);
      zbox(x - tab_w/2, x + tab_w/2, CW/2 - 2, y_out + 2,
           tab_top, tab_hinge + 1);
    }
    // thin the tab from the inside
    zbox(x - tab_w/2, x + tab_w/2, CW/2 - 1, y_out - flex_t,
         tab_top, tab_hinge);
  }
}
module flex_nubs() {
  for (x = btn_x)
    zbox(x - nub_w/2, x + nub_w/2, y_tip + nub_gap, y_out - flex_t + 0.01,
         btn_depth - nub_h/2, btn_depth + nub_h/2);
}

/* ---------- Plunger buttons ---------- */
module plunger_holes() {
  for (x = btn_x)
    translate([x, (CW/2 + OW/2) / 2, H - btn_depth])
      rotate([90, 0, 0]) cylinder(d = plunger_hole, h = side_t + 2, center = true);
}
module plunger(out) {   // along +z, head at z = 0
  cylinder(d = plunger_head_d, h = plunger_head_t);
  cylinder(d = plunger_d, h = plunger_head_t + side_t + out);
}
module plunger_sprue() {
  // two rows of pins on a snap-off bar:
  //   pins on the -y side of the bar = short (plunger_outs[0])
  //   pins on the +y side of the bar = long  (plunger_outs[1])
  pitch = 7;
  n = plunger_count;
  bar_l = pitch * (n - 1) + plunger_head_d + 4;
  translate([-bar_l/2, -1, 0]) cube([bar_l, 2, plunger_head_t]);
  for (row = [0, 1], i = [0 : n - 1]) {
    s = row == 0 ? -1 : 1;
    y = s * (1 + 0.8 + plunger_head_d/2);
    translate([(i - (n - 1)/2) * pitch, y, 0]) plunger(plunger_outs[row]);
    // thin breakaway tab bridging the 0.8 mm gap from bar to head
    translate([(i - (n - 1)/2) * pitch - 0.4, s > 0 ? 0.9 : -2.1, 0])
      cube([0.8, 1.2, plunger_head_t * 0.6]);
  }
}

/* ---------- Cases ---------- */
module case_flex() {
  difference() {
    union() { shell_body(); posts(); ribs(); }
    screw_holes(); usb_opening(); flex_cuts();
  }
  flex_nubs();
}
module case_plunger() {
  difference() {
    union() { shell_body(); posts(); ribs(); }
    screw_holes(); usb_opening(); plunger_holes();
  }
}

module ghosts() {
  %translate([0, 0, H - glass_t]) rbox(glass_l, glass_w, glass_t, glass_r);
  %translate([0, 0, H - back_depth]) rbox(78, 54.5, back_depth - glass_t, 1);
  %translate([0, 0, floor_t]) rbox(batt_l, batt_w, batt_t, 2);
  color("black") translate([0, 0, H - 0.01]) rbox(active_l, active_w, 0.02, 0.5);
}

/* ---------- Output ---------- */
if (part == "case_flex") case_flex();
else if (part == "case_plunger") case_plunger();
else if (part == "plunger_sprue") plunger_sprue();
else if (part == "assembled_plunger") {
  case_plunger();
  color("orange") for (x = btn_x)
    translate([x, CW/2 - plunger_head_t, H - btn_depth])
      rotate([-90, 0, 0]) plunger(plunger_outs[0]);
  ghosts();
}
else { case_flex(); ghosts(); }
