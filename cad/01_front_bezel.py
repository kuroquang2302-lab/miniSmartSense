from build123d import *

# Clean-room parametric front bezel v11 — reconciled against:
#   1. User's real PCB photo (shows OLED glass sits inside white silkscreen, SMD solder pads flank switches)
#   2. User's caliper measurements (PCB 44.5x27.6x1.40 mm, glass 24.4x17.9 mm)
#   3. Cross-checked MakerWorld #2801206 window & button hole coordinates (X=-4.05 glass, X=+14.40 buttons)
# Solid backing frame (Z = 1.80 -> 5.10 mm) supports ALL non-component areas of the OLED PCB.

outer_w = 47.66
outer_h = 30.82
outer_r = 1.05
bezel_depth = 6.50     # Z = 5.10 (PCB seat) + 1.40 (real PCB thickness)
face_thick = 1.80
pcb_seat_z = 5.10

pcb_pocket_w = 45.10   # +0.30 mm/side clearance for 44.50 x 27.60 mm PCB
pcb_pocket_h = 28.20
pcb_pocket_r = 0.80

hole_x = 20.15
hole_y = 11.50
pin_dia = 1.90
pin_len = 2.00

# OLED glass pocket: X=-4.05, Y_view=-0.70 (Y_p=+0.70), 0.30 mm Z-clearance above 1.60 mm glass!
glass_xc = -4.05
glass_yc_p = 0.70
glass_pocket_w = 25.40  # +0.50 mm/side for 24.40 mm glass
glass_pocket_h = 18.60  # +0.35 mm/side for 17.90 mm glass
glass_pocket_r = 0.60
glass_seat_z = 3.20     # 0.30 mm foam-tape margin above glass at Z = 3.50..5.10

# Active display window shifted UP (Y_view=+0.60 -> Y_p=-0.60) to hide dark IC strip at glass bottom
win_xc = -4.05
win_yc_p = -0.60
win_w = 23.00
win_h = 12.20
win_r = 0.80

# Bottom FPC orange ribbon cable relief (user measured 11.2 mm from left edge, 19.6 mm from right edge -> X=[-11.05, +2.65], +0.25/side)
fpc_xc = -4.20
fpc_w = 14.20
fpc_h = 4.60
fpc_yc_p = 11.80

# Right tactile switch bay (clears SMD solder fillets on both sides of 3x6x2.5 switches)
# X = [+10.30, +18.50] -> leaves solid 1.65 mm divider wall between glass (+8.65) and switch bay (+10.30)
btn_xc = 14.40
btn_ys_p = (-9.18, -3.22, 2.75, 8.73)  # Y_view = +9.18, +3.22, -2.75, -8.73 (step 5.97 mm)
btn_hole_w = 5.20
btn_hole_h = 3.20
btn_hole_r = 1.10
sw_bay_w = 8.20
sw_bay_h = 23.40
sw_bay_yc_p = -0.22

# Top 8-pin header solder clearance trench
hdr_xc = -2.20
hdr_yc_p = -12.30
hdr_w = 22.00
hdr_h = 3.60
hdr_floor_z = 3.20

# 4 debossed side icons at right edge (X = +20.40, depth 0.45 mm)
icon_xc = 20.40
icon_depth = 0.45

# 4 snap-fit nubs on +/-X outer edges matching 03_outer_shell_d1mini_v8 detent pockets
nub_protrusion = 0.40
nub_y_min = 7.50
nub_y_max = 14.30
nub_z_min = 0.40
nub_z_max = 2.00

with BuildPart() as bp:
    with BuildSketch(Plane.XY):
        RectangleRounded(outer_w, outer_h, outer_r)
    extrude(amount=bezel_depth)

    chamfer(bp.faces().sort_by(Axis.Z)[0].edges(), length=0.40)

    nub_len_y = nub_y_max - nub_y_min
    nub_yc = (nub_y_min + nub_y_max) / 2.0
    for sx in (-1.0, 1.0):
        wx = sx * (outer_w / 2.0 - 0.15)
        ox = sx * (outer_w / 2.0 + nub_protrusion)
        for sy in (-1.0, 1.0):
            with BuildSketch(Plane.XZ.offset(-sy * nub_yc)):
                Polygon(
                    (wx, nub_z_min),
                    (ox, nub_z_min + 0.35),
                    (ox, nub_z_max - 0.35),
                    (wx, nub_z_max),
                    align=None,
                )
            extrude(amount=nub_len_y / 2.0, both=True)

    # 1. Exact 1.40 mm deep PCB pocket (Z = 5.10 -> 6.50 mm)
    with BuildSketch(Plane.XY.offset(pcb_seat_z)):
        RectangleRounded(pcb_pocket_w, pcb_pocket_h, pcb_pocket_r)
    extrude(amount=bezel_depth - pcb_seat_z + 1.0, mode=Mode.SUBTRACT)

    # 2. OLED glass pocket (Z = 3.20 -> 5.20 mm, 0.30 mm front clearance)
    with BuildSketch(Plane.XY.offset(glass_seat_z)):
        with Locations((glass_xc, glass_yc_p)):
            RectangleRounded(glass_pocket_w, glass_pocket_h, glass_pocket_r)
    extrude(amount=pcb_seat_z - glass_seat_z + 0.5, mode=Mode.SUBTRACT)

    # 3. Bottom FPC ribbon cable relief (Z = 3.20 -> 5.20 mm)
    with BuildSketch(Plane.XY.offset(glass_seat_z)):
        with Locations((fpc_xc, fpc_yc_p)):
            RectangleRounded(fpc_w, fpc_h, 0.80)
    extrude(amount=pcb_seat_z - glass_seat_z + 0.5, mode=Mode.SUBTRACT)

    # 4. Right tactile switch & SMD solder pad bay (Z = 1.80 -> 5.20 mm)
    with BuildSketch(Plane.XY.offset(face_thick)):
        with Locations((btn_xc, sw_bay_yc_p)):
            RectangleRounded(sw_bay_w, sw_bay_h, 1.00)
    extrude(amount=pcb_seat_z - face_thick + 0.5, mode=Mode.SUBTRACT)

    # 5. Top 8-pin header solder joint trench (Z = 3.20 -> 5.20 mm)
    with BuildSketch(Plane.XY.offset(hdr_floor_z)):
        with Locations((hdr_xc, hdr_yc_p)):
            RectangleRounded(hdr_w, hdr_h, 0.60)
    extrude(amount=pcb_seat_z - hdr_floor_z + 0.5, mode=Mode.SUBTRACT)

    # 6. 4 corner alignment pins (Z = 5.10 -> 7.10 mm)
    for sx in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            with Locations((sx * hole_x, sy * hole_y, pcb_seat_z)):
                Cylinder(
                    radius=pin_dia / 2.0,
                    height=pin_len,
                    align=(Align.CENTER, Align.CENTER, Align.MIN),
                )

    pin_top_faces = [f for f in bp.faces().sort_by(Axis.Z)[-4:] if f.center().Z > pcb_seat_z + pin_len - 0.1]
    if pin_top_faces:
        chamfer([e for f in pin_top_faces for e in f.edges()], length=0.30)

    # 7. OLED viewing window through front face & baffle lip
    with BuildSketch(Plane.XY.offset(-0.5)):
        with Locations((win_xc, win_yc_p)):
            RectangleRounded(win_w, win_h, win_r)
    extrude(amount=glass_seat_z + 1.0, mode=Mode.SUBTRACT)

    with BuildSketch(Plane.XY.offset(-0.01)):
        with Locations((win_xc, win_yc_p)):
            RectangleRounded(win_w + 3.00, win_h + 3.00, win_r + 0.70)
    with BuildSketch(Plane.XY.offset(1.50)):
        with Locations((win_xc, win_yc_p)):
            RectangleRounded(win_w, win_h, win_r)
    loft(ruled=True, mode=Mode.SUBTRACT)

    # 8. 4 button holes through front face
    for by in btn_ys_p:
        with BuildSketch(Plane.XY.offset(-0.5)):
            with Locations((btn_xc, by)):
                RectangleRounded(btn_hole_w, btn_hole_h, btn_hole_r)
        extrude(amount=face_thick + 1.0, mode=Mode.SUBTRACT)

    # 9. 4 debossed side icons at front face Z = 0 (depth 0.45 mm)
    with BuildSketch(Plane.XY.offset(-0.05)):
        Polygon(
            (icon_xc - 0.90, btn_ys_p[0] + 1.05),
            (icon_xc + 1.05, btn_ys_p[0]),
            (icon_xc - 0.90, btn_ys_p[0] - 1.05),
            (icon_xc - 0.90, btn_ys_p[0] - 0.48),
            (icon_xc + 0.12, btn_ys_p[0]),
            (icon_xc - 0.90, btn_ys_p[0] + 0.48),
            align=None,
        )
    extrude(amount=icon_depth + 0.05, mode=Mode.SUBTRACT)

    with BuildSketch(Plane.XY.offset(-0.05)):
        with Locations((icon_xc, btn_ys_p[1])):
            Circle(radius=1.10)
            Circle(radius=0.55, mode=Mode.SUBTRACT)
    extrude(amount=icon_depth + 0.05, mode=Mode.SUBTRACT)

    with BuildSketch(Plane.XY.offset(-0.05)):
        with Locations((icon_xc, btn_ys_p[2])):
            Rectangle(2.15, 0.58)
            Rectangle(0.58, 2.15)
    extrude(amount=icon_depth + 0.05, mode=Mode.SUBTRACT)

    with BuildSketch(Plane.XY.offset(-0.05)):
        with Locations((icon_xc, btn_ys_p[3])):
            Rectangle(2.15, 0.58)
    extrude(amount=icon_depth + 0.05, mode=Mode.SUBTRACT)

part = bp.part
