"""
Memento case - desk stand (landscape) that hooks into the back-shell keyhole slots
==================================================================================

The back shell has keyhole slots for wall screws (Ø10 entry, narrowing to Ø3.5 over 11 mm,
1.1 mm floor, 1.9 mm tall head pocket behind it). The two upward-pointing ones are 50 mm
apart at y = 25. This stand carries two M3 button-head screws (ISO 7380, M3x6) at that spacing:
put the screw heads into the Ø10 entries, let the frame drop 11 mm, and it hangs on the stand
under its own weight. The frame stands on its rear bottom edge, leaning back TILT degrees onto
the stand's foot.

Printing: on its side (the profile is extruded across the width), so every layer is the same
easel outline: no supports, and the leg is loaded along the layer lines.
Screws: self-tap M3x6 button heads into the Ø2.5 holes until the head is STANDOFF above the
plate (= the floor thickness + a little play).

Run:   freecadcmd memento_case_stand.py
Run it after memento_case.py: it reads part_back_shell.step and part_bezel.step.
Coordinate frame = official Case.step: x right, y up (seen from the front), z toward the viewer.
"""

import math
import os

import FreeCAD as App
import Part

try:
    import FreeCADGui as Gui
except ImportError:
    Gui = None

# ============================================================================ PARAMETERS
TILT = 15.0  # frame leans back this many degrees from vertical
WIDTH = 64.0  # stand width (x), centred
# keyholes (measured on the back shell): entry circle centres, slide 11 mm to the narrow end
KEYHOLES_X = (-25.0, 25.0)
KEYHOLE_ENTRY_Y = 25.0
KEYHOLE_SLIDE = 11.0  # entry centre -> narrow-end centre
KEYHOLE_FLOOR = 1.1  # floor thickness; head pocket behind it up to z 3.0
POCKET_TOP_Z = 3.0
# screws: ISO 7380 M3x6 button head
SCREW_D, SCREW_L = 3.0, 6.0
HEAD_D, HEAD_H = 5.7, 1.65
STANDOFF = 1.2  # head underside above the stand plate (floor 1.1 + 0.1 play)
PILOT_D = 2.5  # self-tapping hole for M3 in PLA
# stand outline (profile in the y-z plane)
PLATE_T = 6.0  # mounting plate thickness (screw engagement = SCREW_L - STANDOFF)
PLATE_Y = (27.0, 47.0)  # plate y range when locked (screws at y = 25 + 11 = 36)
LEG_T = 5.0  # leg thickness
FOOT_DIST = 55.0  # where the leg centre line meets the desk, behind the frame's rear bottom edge
# (the leg end is cut flat along the desk: no separate foot pad)
GUSSET = 22.0  # gusset along the leg below the plate
# frame contact with the desk: the back shell's rear bottom edge
REAR_EDGE = (-62.0, 0.0)  # (y, z)
# mass estimate for the stability margin (g/cm3)
DENSITY = dict(PLA=1.24, PCB=1.85, DISPLAY=2.5)
# =======================================================================================

BEZEL_PLACEMENT = App.Placement(App.Vector(0, -1.3, 13.5), App.Rotation(App.Vector(0, 1, 0), 180))
V = App.Vector
REPORT, FAILS = [], []
LOCK_Y = KEYHOLE_ENTRY_Y + KEYHOLE_SLIDE


def log(msg):
    REPORT.append(str(msg))
    App.Console.PrintMessage(f"[Memento] {msg}\n")


def here():
    try:
        return os.path.dirname(os.path.abspath(__file__))
    except NameError:
        return os.getcwd()


def find(name):
    p = os.path.join(here(), name)
    if not os.path.exists(p):
        raise RuntimeError(f"'{name}' not found next to the script: run memento_case.py first")
    return p


def moved(shape, placement):
    s = shape.copy()
    s.transformShape(placement.toMatrix())
    return s


def big_box(x=(-200, 200), y=(-200, 200), z=(-200, 200)):
    return Part.makeBox(x[1] - x[0], y[1] - y[0], z[1] - z[0], V(x[0], y[0], z[0]))


# ----------------------------------------------------------------------- desk geometry
t = math.radians(TILT)
UP = (math.cos(t), math.sin(t))  # world "up" in (y, z) case coordinates
ALONG = (math.sin(t), -math.cos(t))  # along the desk, going behind the frame


def desk_point(s, h=0.0):
    """Point s mm behind the rear bottom edge along the desk, h mm above the desk, as (y, z)."""
    return (REAR_EDGE[0] + s * ALONG[0] + h * UP[0], REAR_EDGE[1] + s * ALONG[1] + h * UP[1])


def height(y, z):
    return (y - REAR_EDGE[0]) * UP[0] + (z - REAR_EDGE[1]) * UP[1]


def profile_face(points_yz):
    pts = [V(-WIDTH / 2.0, y, z) for y, z in points_yz]
    return Part.Face(Part.makePolygon(pts + [pts[0]]))


def thick_segment(a, b, thick):
    """Rectangle of width `thick` around the segment a-b, as a list of (y, z)."""
    dy, dz = b[0] - a[0], b[1] - a[1]
    n = math.hypot(dy, dz)
    oy, oz = -dz / n * thick / 2.0, dy / n * thick / 2.0
    return [
        (a[0] + oy, a[1] + oz),
        (b[0] + oy, b[1] + oz),
        (b[0] - oy, b[1] - oz),
        (a[0] - oy, a[1] - oz),
    ]


# ------------------------------------------------------------------------------- parts
def build_stand():
    y0, y1 = PLATE_Y
    plate = [(y0, -PLATE_T), (y1, -PLATE_T), (y1, 0.0), (y0, 0.0)]
    foot = desk_point(FOOT_DIST)
    leg_top = (y0 + LEG_T / 2.0, -PLATE_T + LEG_T / 2.0)
    ux, uz = foot[0] - leg_top[0], foot[1] - leg_top[1]
    n = math.hypot(ux, uz)
    leg_end = (
        foot[0] + ux / n * 2 * LEG_T,
        foot[1] + uz / n * 2 * LEG_T,
    )  # past the desk, cut off below
    leg = thick_segment(leg_top, leg_end, LEG_T)
    # gusset: plate back face -> a point GUSSET mm down the leg
    g = (leg_top[0] + ux / n * GUSSET, leg_top[1] + uz / n * GUSSET)
    gusset = [(y0, -PLATE_T + 0.01), (y1 - 4.0, -PLATE_T + 0.01), g]
    faces = [profile_face(p) for p in (plate, leg, gusset)]
    solids = [f.extrude(V(WIDTH, 0, 0)) for f in faces]
    stand = solids[0].multiFuse(solids[1:]).cut(below_desk()).removeSplitter()
    # pilot holes for the screws
    for x in KEYHOLES_X:
        stand = stand.cut(
            Part.makeCylinder(PILOT_D / 2.0, PLATE_T + 1, V(x, LOCK_Y, -PLATE_T - 0.5))
        )
    return stand.removeSplitter()


def build_screws(lock_y):
    out = []
    for x in KEYHOLES_X:
        head = Part.makeCylinder(HEAD_D / 2.0, HEAD_H, V(x, lock_y, STANDOFF))
        shank = Part.makeCylinder(SCREW_D / 2.0, SCREW_L, V(x, lock_y, STANDOFF - SCREW_L))
        out.append(head.fuse(shank))
    return Part.makeCompound(out)


def desk_box(thick, length=150.0, width=220.0):
    """Box under the desk plane (local: y along the desk, z up), placed in case coordinates."""
    box = Part.makeBox(width, length, thick, V(-width / 2.0, -25, -thick))
    pl = App.Placement(V(0, REAR_EDGE[0], REAR_EDGE[1]), App.Rotation(V(1, 0, 0), -(90.0 - TILT)))
    return moved(box, pl)


def build_desk():
    return desk_box(2.0)


def below_desk():
    return desk_box(50.0, length=300.0)


# ------------------------------------------------------------------------------ checks
def check(label, shape, others, min_gap=None):
    for name, o in others:
        v = shape.common(o).Volume if shape.BoundBox.intersect(o.BoundBox) else 0.0
        line = f"  {label:<8} vs {name:<12} overlap {v:.4f} mm3"
        if min_gap is not None:
            d = shape.distToShape(o)[0]
            line += f", min gap {d:.2f} mm"
            if d < min_gap - 0.005:
                FAILS.append(f"{label} too close to {name} ({d:.2f} mm)")
                line += "  <-- TOO CLOSE"
        if v > 0.01:
            FAILS.append(f"{label} collides with {name} ({v:.3f} mm3)")
            line += "  <-- FAIL"
        log(line)


def main():
    back = Part.read(find("part_back_shell.step"))
    bezel = moved(Part.read(find("part_bezel.step")), BEZEL_PLACEMENT)
    stand = build_stand()
    screws = build_screws(LOCK_Y)
    screws_entry = build_screws(KEYHOLE_ENTRY_Y)
    desk = build_desk()

    log(
        f"Stand: {WIDTH:.0f} mm wide, "
        f"plate {PLATE_Y[1] - PLATE_Y[0]:.0f} x {PLATE_T:.0f} mm, tilt {TILT:.0f} deg, "
        f"foot {FOOT_DIST:.0f} mm behind the rear edge"
    )
    log(
        f"Screws: 2x M3x{SCREW_L:.0f} button head (ISO 7380) at x {KEYHOLES_X}, "
        f"y {LOCK_Y:.1f} (locked) / {KEYHOLE_ENTRY_Y:.1f} (entry), head underside "
        f"{STANDOFF:.1f} mm above the plate, engagement {SCREW_L - STANDOFF:.1f} mm"
    )

    # ---- fit checks
    log("")
    log("Fit (overlap > 0.01 mm3 fails):")
    check("Stand", stand, [("Back_shell", back), ("Bezel", bezel), ("Desk", desk)])
    check("Screws", screws, [("Back_shell", back)])
    check("Screws@in", screws_entry, [("Back_shell", back)])
    head_top = STANDOFF + HEAD_H
    log(
        f"  head in pocket: {STANDOFF - KEYHOLE_FLOOR:.2f} mm to the floor, "
        f"{POCKET_TOP_Z - head_top:.2f} mm to the pocket roof; "
        f"shank D{SCREW_D:.1f} in the D3.5 slot end"
    )
    low = min(height(v.Point.y, v.Point.z) for v in stand.Vertexes)
    frame_low = min(height(v.Point.y, v.Point.z) for v in back.Vertexes)
    log(
        f"  lowest stand point {low:.2f} mm above the desk (leg end on the desk = 0), "
        f"lowest frame point {frame_low:.2f} mm"
    )
    if low < -0.01 or frame_low < -0.05:
        FAILS.append("something is below the desk")

    # ---- stability (rough mass model: PLA case + PCB + display glass)
    parts = [
        (back, DENSITY["PLA"]),
        (bezel, DENSITY["PLA"]),
        (big_box(x=(-65.7, 65.7), y=(-52.75, 52.75), z=(8.85, 10.45)), DENSITY["PCB"]),
        (big_box(x=(-62.7, 62.7), y=(-49.75, 49.75), z=(10.5, 11.5)), DENSITY["DISPLAY"]),
    ]
    solids = [(so, d) for s, d in parts for so in s.Solids]
    m = sum(s.Volume * d for s, d in solids)
    cy = sum(s.CenterOfMass.y * s.Volume * d for s, d in solids) / m
    cz = sum(s.CenterOfMass.z * s.Volume * d for s, d in solids) / m
    # horizontal position along the desk (positive = behind the rear edge)
    s_com = (cy - REAR_EDGE[0]) * ALONG[0] + (cz - REAR_EDGE[1]) * ALONG[1]
    on_desk = [v.Point for v in stand.Vertexes if abs(height(v.Point.y, v.Point.z)) < 0.01]

    def s_of(point):
        return (point.y - REAR_EDGE[0]) * ALONG[0] + (point.z - REAR_EDGE[1]) * ALONG[1]

    foot_front, foot_back = min(s_of(p) for p in on_desk), max(s_of(p) for p in on_desk)
    log(
        "Foot: leg end cut flat on the desk, "
        f"contact {foot_front:.1f}..{foot_back:.1f} mm behind the rear edge "
        f"({foot_back - foot_front:.1f} mm deep, {WIDTH:.0f} mm wide)"
    )
    log("")
    log(
        f"Stability: frame mass ~{m / 1000.0:.0f} g (estimate), "
        f"centre of mass y {cy:.1f} z {cz:.1f}"
    )
    log(
        f"  centre of mass {s_com:.1f} mm behind the rear bottom edge (> 0: leans on the stand), "
        f"{foot_back - s_com:.1f} mm in front of the back of the foot"
    )
    if s_com < 3.0:
        FAILS.append(f"frame barely leans on the stand ({s_com:.1f} mm)")

    # ---- exports

    def out(name):
        return os.path.join(here(), name)

    p = moved(stand, App.Placement(V(), App.Rotation(V(0, 1, 0), -90)))  # width (x) -> up
    bb = p.BoundBox
    p = moved(p, App.Placement(V(-bb.Center.x, -bb.Center.y, -bb.ZMin), App.Rotation()))
    p.exportStl(out("part_stand.stl"))
    p.exportStep(out("part_stand.step"))
    log("")
    log(
        "Exported part_stand.stl/.step: lying on its side (one side face on the bed), "
        f"{bb.XLength:.0f} x {bb.YLength:.0f} x {bb.ZLength:.0f} mm, "
        f"{p.Volume / 1000.0:.1f} cm3, solids {len(p.Solids)}, valid {p.isValid()}"
    )

    doc = App.newDocument("Memento_case_stand")
    items = [
        ("Back_shell", back, (0.85, 0.85, 0.82), 0),
        ("Bezel", bezel, (0.72, 0.52, 0.32), 0),
        ("Stand", stand, (0.30, 0.30, 0.32), 0),
        ("Screws", screws, (0.75, 0.75, 0.78), 0),
        ("Desk", desk, (0.55, 0.45, 0.35), 60),
    ]
    coloured = False
    for name, shape, colour, transp in items:
        obj = doc.addObject("Part::Feature", name)
        obj.Shape = shape
        if Gui and getattr(obj, "ViewObject", None):
            obj.ViewObject.ShapeColor = colour
            obj.ViewObject.Transparency = transp
            coloured = True
    doc.recompute()
    doc.saveAs(out("memento_case_stand.FCStd"))
    log(
        "Saved memento_case_stand.FCStd (%s)"
        % ("coloured" if coloured else "no colours: run in the GUI")
    )
    log("")
    log("RESULT: " + ("ALL CHECKS PASSED" if not FAILS else "FAILED:\n  " + "\n  ".join(FAILS)))
    with open(out("memento_case_stand_report.txt"), "w") as f:
        f.write("\n".join(REPORT) + "\n")


main()
