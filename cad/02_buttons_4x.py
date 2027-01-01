from build123d import *

# Clean-room parametric 4-button strip v11 matching MakerWorld pitch (5.97 mm) & bezel v11
btn_ys = (-9.18, -3.22, 2.75, 8.73)
flange_w = 6.60
flange_h = 4.40
flange_r = 1.20
flange_t = 0.55

stem_w = 4.60
stem_h = 2.60
stem_r = 0.90
stem_top_z = 3.25   # flange 0.55 + stem 2.70 = 3.25 mm (0.90 mm proud of 1.80 mm bezel face)

with BuildPart() as bp:
    for by in btn_ys:
        with BuildSketch(Plane.XY):
            with Locations((0.0, by)):
                RectangleRounded(flange_w, flange_h, flange_r)
        extrude(amount=flange_t)

        with BuildSketch(Plane.XY.offset(flange_t)):
            with Locations((0.0, by)):
                RectangleRounded(stem_w, stem_h, stem_r)
        extrude(amount=stem_top_z - flange_t)

    top_faces = [f for f in bp.faces().sort_by(Axis.Z)[-4:] if f.center().Z > stem_top_z - 0.1]
    if top_faces:
        fillet([e for f in top_faces for e in f.edges()], radius=0.45)

    for i in range(3):
        ym = (btn_ys[i] + btn_ys[i + 1]) / 2.0
        span = abs(btn_ys[i + 1] - btn_ys[i]) - flange_h + 0.40
        with Locations((0.0, ym, 0.26)):
            Box(1.00, span, 0.52, align=(Align.CENTER, Align.CENTER, Align.CENTER))

part = bp.part
