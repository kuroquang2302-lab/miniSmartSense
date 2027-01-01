from build123d import *

# Clean-room outer shell v8 for Wemos D1 Mini + DHT11 + LDR + new 01_front_bezel_v8.py
# Upgrades over v7:
#   1. Corner bezel/OLED stops lowered to Z = 13.30 mm (matching 6.70 mm bezel_v8) and widened to 3.40 mm
#      so they support both the bezel rim AND the back corners of the OLED PCB against button presses.
#   2. Two side finger-pull notches on +/-X lips (Y in [-5.0, +5.0], Z = 17.5..20.5) for tool-free opening.

bezel_body_w = 47.66
bezel_h = 30.82
bezel_depth = 6.70
fit_clear = 0.25

inner_w = bezel_body_w + 2 * fit_clear   # 48.16 mm (+/-24.08)
inner_h = bezel_h + 2 * fit_clear        # 31.32 mm (+/-15.66)
inner_r = 1.05

wall_x = 2.20
wall_y = 2.20
back_wall = 1.80
total_depth = 20.00

outer_w = inner_w + 2 * wall_x           # 52.56 mm (+/-26.28)
outer_h = inner_h + 2 * wall_y           # 35.72 mm (+/-17.86)
outer_r = 4.50
back_chamfer = 1.00
front_fillet = 1.00

# 4 snap-fit detent pockets matching 01_front_bezel_v8 nubs at Z_shell=[17.70..19.30]
nub_depth = 0.55
nub_y_min = 7.20
nub_y_max = 14.60
nub_z_min = 17.40
nub_z_max = 19.60

# Wemos D1 Mini flipped (ESP-12F down -Z, Micro-USB up +Z), shifted down 1.40 mm for centered LDR
d1_len = 33.80
d1_wid = 25.30
d1_yc = -1.40
d1_standoff_h = 3.80
d1_standoff_d = 3.00

esp_xc = -5.88
esp_yc = d1_yc

usb_z_center = 9.00
usb_recess_w = 9.70
usb_recess_h = 5.50
usb_recess_r = 1.20
usb_recess_depth = 0.90

rail_thick = 1.20
rail_h = 6.20
rail_bot_y = d1_yc - 13.55
rail_top_y = d1_yc + 13.55
rail_x_start = -inner_w / 2.0 - 0.40
rail_x_end = 9.40

dht_x = 16.68
dht_y = 6.20
dht_cut_w = 13.00
dht_cut_h = 16.70
dht_cut_r = 0.80

tab_protrusion = 1.20
tab_width_y = 5.00
tab_z_bot = 4.00
tab_z_top = 5.40

ldr_x = 0.00
ldr_z = 9.50
ldr_slot_w = 5.60
ldr_slot_h = 4.60
ldr_slot_r = 2.25

vent_dia = 2.00
vent_pitch = 3.60

# Corner stop ledges double as OLED PCB backing supports (Z = 13.30 mm, 3.40 mm wide)
stop_z_top = total_depth - bezel_depth   # 13.30 mm
stop_size = 3.40
stop_z_bot = stop_z_top - stop_size      # 9.90 mm

with BuildPart() as bp:
    with BuildSketch(Plane.XY):
        RectangleRounded(outer_w, outer_h, outer_r)
    extrude(amount=total_depth)
    chamfer(bp.faces().sort_by(Axis.Z)[0].edges(), length=back_chamfer)
    fillet(bp.faces().sort_by(Axis.Z)[-1].edges(), radius=front_fillet)

    # Inner hollow cavity
    with BuildSketch(Plane.XY.offset(back_wall)):
        RectangleRounded(inner_w, inner_h, inner_r)
    extrude(amount=total_depth, mode=Mode.SUBTRACT)

    # 4 snap-fit detent pockets inside +/-X walls
    nub_len_y = nub_y_max - nub_y_min
    nub_yc = (nub_y_min + nub_y_max) / 2.0
    nub_h_z = nub_z_max - nub_z_min
    nub_zc = (nub_z_min + nub_z_max) / 2.0
    for sx in (-1.0, 1.0):
        px = sx * (inner_w / 2.0 + nub_depth / 2.0 - 0.10)
        for sy in (-1.0, 1.0):
            with Locations((px, sy * nub_yc, nub_zc)):
                Box(nub_depth + 0.20, nub_len_y, nub_h_z,
                    align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

    # 2 side finger-pull notches on +/-X lips (clear of snap pockets at Y=+/-[7.2..14.6] & USB at Z=7..11)
    for sx in (-1.0, 1.0):
        with BuildSketch(Plane.YZ.offset(sx * outer_w / 2.0)):
            Polygon(
                (-5.00, total_depth + 0.50),
                ( 5.00, total_depth + 0.50),
                ( 3.20, 17.50),
                (-3.20, 17.50),
                align=None,
            )
        extrude(amount=-sx * (wall_x + 1.0), mode=Mode.SUBTRACT)

    # Inverted-trapezoid Micro-USB inner through-hole
    with BuildSketch(Plane.YZ.offset(-outer_w / 2.0 - 1.0)):
        Polygon(
            (d1_yc - 3.00, 7.15),
            (d1_yc + 3.00, 7.15),
            (d1_yc + 4.00, 8.15),
            (d1_yc + 4.00, 10.85),
            (d1_yc - 4.00, 10.85),
            (d1_yc - 4.00, 8.15),
            align=None,
        )
    extrude(amount=wall_x + 3.0, mode=Mode.SUBTRACT)

    # Outer 0.90 mm cable-collar recess
    with BuildSketch(Plane.YZ.offset(-outer_w / 2.0 - 0.50)):
        with Locations((d1_yc, usb_z_center)):
            RectangleRounded(usb_recess_w, usb_recess_h, usb_recess_r)
    extrude(amount=0.50 + usb_recess_depth, mode=Mode.SUBTRACT)

    # DHT11 blue sensor cutout on back wall
    with BuildSketch(Plane.XY.offset(-0.5)):
        with Locations((dht_x, dht_y)):
            RectangleRounded(dht_cut_w, dht_cut_h, dht_cut_r)
    extrude(amount=back_wall + 1.0, mode=Mode.SUBTRACT)

    # Centered oval LDR slot on top roof (+Y)
    with BuildSketch(Plane.XZ.offset(-(outer_h / 2.0 + 0.5))):
        with Locations((ldr_x, ldr_z)):
            RectangleRounded(ldr_slot_w, ldr_slot_h, ldr_slot_r)
    extrude(amount=wall_y + 2.0, mode=Mode.SUBTRACT)

    # 4x3 vent grid centered behind ESP-12F Wi-Fi shield
    for ix in range(4):
        vx = esp_xc + (ix - 1.5) * vent_pitch
        for iy in range(3):
            vy = esp_yc + (iy - 1.0) * vent_pitch
            with Locations((vx, vy, -0.5)):
                Cylinder(radius=vent_dia / 2.0, height=back_wall + 1.0,
                         align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 4 D1 Mini standoffs
    for sx in (-16.00, 4.50):
        for sy in (d1_yc - 9.00, d1_yc + 9.00):
            with Locations((sx, sy, back_wall)):
                Cylinder(radius=d1_standoff_d / 2.0, height=d1_standoff_h,
                         align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Bottom guide rail
    bot_len = rail_x_end - rail_x_start
    with Locations(((rail_x_start + rail_x_end) / 2.0, rail_bot_y, back_wall)):
        Box(bot_len, rail_thick, rail_h,
            align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Top guide rail split around centered LDR
    for seg_start, seg_end in ((rail_x_start, -4.00), (4.00, rail_x_end)):
        seg_len = seg_end - seg_start
        with Locations(((seg_start + seg_end) / 2.0, rail_top_y, back_wall)):
            Box(seg_len, rail_thick, rail_h,
                align=(Align.CENTER, Align.CENTER, Align.MIN))

    # 2 retaining tabs fused into +X inner wall for DHT11 PCB
    for ty in (-7.50, 7.50):
        with BuildSketch(Plane.XZ.offset(-ty)):
            Polygon(
                (inner_w / 2.0 + 0.40, tab_z_bot - 0.80),
                (inner_w / 2.0 + 0.40, tab_z_top),
                (inner_w / 2.0 - tab_protrusion, tab_z_top),
                (inner_w / 2.0 - tab_protrusion, tab_z_bot + 0.40),
                (inner_w / 2.0 - tab_protrusion + 1.20, tab_z_bot - 0.80),
                align=None,
            )
        extrude(amount=tab_width_y / 2.0, both=True)

    # 4 corner stop ledges (Z = 13.30 mm, 3.40 mm wide) supporting bezel & OLED PCB back corners
    for sx in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            wx = sx * (inner_w / 2.0 + 0.40)
            ix = sx * (inner_w / 2.0 - stop_size)
            cy = sy * (inner_h / 2.0 - stop_size / 2.0 + 0.20)
            with BuildSketch(Plane.XZ.offset(-cy)):
                Polygon(
                    (wx, stop_z_bot),
                    (wx, stop_z_top),
                    (ix, stop_z_top),
                    align=None,
                )
            extrude(amount=stop_size / 2.0 + 0.20, both=True)

    # 2 tuned friction-lock ribs on +/-Y inner walls
    rib_w_x = 8.00
    rib_p = 0.20
    for sy in (-1.0, 1.0):
        wy = sy * (inner_h / 2.0 + 0.40)
        iy = sy * (inner_h / 2.0 - rib_p)
        with BuildSketch(Plane.YZ):
            Polygon(
                (wy, 14.30),
                (iy, 14.50),
                (iy, 18.80),
                (wy, 19.00),
                align=None,
            )
        extrude(amount=rib_w_x / 2.0, both=True)

part = bp.part
