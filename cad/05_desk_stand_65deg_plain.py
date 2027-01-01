from build123d import *
import math

# Anti-glare 65-deg detachable desk stand for 03_outer_shell_d1mini_v7.stl
# Clean vertical front skirt (10.50 mm tall) prepared for debossed cat-on-moon outline.
# (Cat-on-moon outline is subtracted cleanly in engrave_cat_moon_stand.py via manifold3d.)

shell_w = 52.56
fit_clear = 0.30
inner_w = shell_w + 2 * fit_clear      # 53.16 mm
side_wall = 2.00
outer_w = inner_w + 2 * side_wall      # 57.16 mm

cradle_depth = 20.50
tilt_deg = 25.0                        # screen face = 90 - 25 = 65 deg from desk
rad = math.radians(tilt_deg)
cos_t = math.cos(rad)
sin_t = math.sin(rad)

anchor_y = 7.00
seat_z = 3.20

def uv(u, v):
    y = anchor_y - u * cos_t + v * sin_t
    z = seat_z + u * sin_t + v * cos_t
    return (y, z)

p_bb = uv(0.0, 0.0)
p_fb = uv(cradle_depth, 0.0)
p_flip_in = uv(cradle_depth, 3.80)
p_rspine_in = uv(0.0, 10.50)

base_y_front = p_flip_in[0] - 4.20
front_skirt_h = 11.00
base_y_back = p_rspine_in[0] + 6.50

with BuildPart() as bp:
    with BuildSketch(Plane.YZ):
        Polygon(
            (base_y_front, 0.0),
            (base_y_back, 0.0),
            (p_rspine_in[0] + 2.80, p_rspine_in[1]),
            p_rspine_in,
            p_bb,
            p_fb,
            p_flip_in,
            (p_flip_in[0] - 2.60, p_flip_in[1]),
            (base_y_front, front_skirt_h),
            align=None,
        )
    extrude(amount=outer_w / 2.0, both=True)

    for sx in (-1.0, 1.0):
        x_mid = sx * (inner_w / 2.0 + side_wall / 2.0)
        with BuildSketch(Plane.YZ.offset(x_mid)):
            Polygon(
                uv(0.0, 0.0),
                uv(cradle_depth, 0.0),
                uv(cradle_depth, 3.80),
                uv(0.0, 4.40),
                align=None,
            )
        extrude(amount=side_wall / 2.0, both=True)

    chamfer(bp.faces().sort_by(Axis.Z)[0].edges(), length=0.80)

part = bp.part
