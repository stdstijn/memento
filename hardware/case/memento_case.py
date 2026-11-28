"""
Memento case - "light line" status indicator and back-shell changes for the Soldered Inkplate 6COLOR case
=========================================================================================================

Builds four printed parts from Soldered's official case:
  Bezel      : official Top + a through slot with a front chamfer, a locating recess for the lens
               flange and two blind-hole bosses. Nothing LED-specific.
  Lens       : translucent bar that fills the slot + 0.8 mm flange, hollowed from the back so the
               front face is thicker over the LED than at the ends.
  LED holder : light chamber + LED friction socket with a positive stop + two pins that go into
               the bezel bosses. It clamps the lens flange.
  Back shell : official Bottom + a pocket for the LED flange, engraved text removed, new text and
               a QR-sticker outline on the back.

Changing the LED only touches the LED parameters and the holder; the bezel only depends on the
slot and boss parameters.

Inputs, next to this script (not included, download them from Soldered):
  Soldered Inkplate 6Color v1.2.0. Top v1.1.2..step     https://github.com/SolderedElectronics/Soldered-Inkplate-6-COLOR-hardware-design/tree/main/CAD/V1.2.1/Source%203D%20files
  Soldered Inkplate 6Color v1.2.0. Bottom v1.1.4..step  (same folder)
  Soldered Inkplate 6COLOR 3D.step                      https://github.com/SolderedElectronics/Soldered-Inkplate-6-COLOR-hardware-design/tree/main/OUTPUTS/V1.2.1
  Noto Sans Bold (NotoSans-Bold.ttf next to the script, or installed under /usr/share/fonts/noto/)

Run:   freecadcmd memento_case.py
freecadcmd can't store colours; for a coloured FCStd run it from the FreeCAD GUI.

Coordinate frame = official Case.step: x right, y up (seen from the front), z toward
the viewer. Units mm.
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
# --- LED (5 mm diffused RGB, common cathode)
# Centred on the display window. The LED flange would hit the z=4 ledge along the inside of the
# back-shell wall there, so the back shell gets a small notch in that ledge (LEDGE_NOTCH).
LED_X, LED_Y = 0.175, -55.55
LED_D = 5.0  # body diameter
LED_FLANGE_D = 5.8
LED_FLANGE_T = 1.0
LED_L = 8.6  # length incl. dome
LEG_ROOM = 1.5  # free length under the flange for bending the legs
TIP_GAP = 0.0  # LED tip below the holder top (= lens flange back face)
LED_MIN_GAP = 0.3  # gap between the LED itself and the back shell

# --- Slot + lens
SLOT_L = 25.0
SLOT_W = 1.6
SLOT_CHAMFER = 0.3  # 45 deg on the front edge of the slot
LENS_CLEAR = 0.1  # side clearance, lens in slot and flange in recess
FLANGE_EXTRA = 1.0  # flange is this much wider than the slot all round
FLANGE_T = 0.8
RECESS_D = 0.7  # recess depth in the plate (flange sticks out 0.1 -> clamped by the holder)
LENS_WALL = 0.35  # side walls of the hollow lens bar
LENS_FACE_CENTER = 1.0  # front face thickness over the LED
LENS_FACE_END = 0.5  # ... and at the slot ends (linear ramp)

# --- Bosses on the bezel (holder pins go in here)
BOSS_D = 4.6  # 4.6 = 1.2 mm wall around the 2.2 hole
BOSS_HOLE_D = 2.2
BOSS_H = 3.0  # boss length below the plate (= hole depth, plate stays 2 mm)
BOSSES = [
    (-17.9, -55.375),  # left: mirror of the right one about the LED, over the tab x -24.5..-4.4,
    #       centred in the 4.65 mm band between the tab and the PCB
    (18.25, -55.375),
]  # right: in the tab-free gap x 15.4..21.1, same y as the left one

# --- Holder
CH_MARGIN = 0.1  # chamber inside = slot + this margin all round
CH_WALL = 1.0  # chamber wall (sits on the lens flange)
CH_DEPTH = 2.5  # chamber depth at the LED (floor = top of the LED body cylinder)
CH_DEPTH_END = 1.2  # chamber depth at the slot ends (taper = fade)
SOCKET_ID = 5.1
SOCKET_WALL = 1.6  # wanted socket wall; trimmed by the case where needed
SOCKET_LEN = 4.5  # grip length on the LED body, measured down from the dome
MIN_WALL = 0.6  # PCB side: if the wall would be thinner, leave it open
STOP_D = 4.0  # positive stop: lip that the dome rests on
PIN_D = 2.0
PIN_L = 2.8
EAR_D = 4.6  # pad under each boss
ARM_W = 3.0

# --- Case geometry (measured)
PLATE_BACK_Z = 11.5
PLATE_FRONT_Z = 13.5
PCB_EDGE_Y = -52.75
PCB_Z = (8.85, 10.45)
SKIRT_LIP = dict(y=-59.4, z=8.5)  # bezel skirt snap lip, from z 8.5 up
SHELL_WALL_Y = -60.0  # inside of the back-shell outer wall
FLOOR_Z, FLOOR_HIGH_Z = 1.0, 4.0
FLOOR_HIGH_X = [(-200, -49.0), (-40.0, -36.0), (8.5, 200)]
LEDGE = dict(
    x=(-31.5, 4.0), y_max=-58.0, z_top=4.0
)  # z=4 ledge inside the bottom wall (pocketed for the LED flange)
SHELL_OUTER_Y = -62.0  # outside face of the back-shell wall
# --- Back-shell modification: straight pocket in the ledge around the LED
LEDGE_NOTCH = True
NOTCH_X_END = (
    4.6  # past the 45 deg end of the ledge (x 3.6 at its face, 4.35 at y -58.75): no sliver left
)
# --- Back-shell modification: fill engraved text flush with the surface
# (the I/O and WAKE labels next to the switch and the wake button are kept)
DEBRAND = True
BRANDING = {  # name: (x0, x1, y0, y1, z0, z1) box that ends exactly on the original surface
    "Soldered logo, top wall outside": (-2.6, 2.6, 56.8, 57.4, 1.9, 7.2),
    "Soldered URL, inner floor": (-18.8, -12.8, -16.9, 33.1, 0.4, 1.0),
    "USB logo, right wall outside": (69.5, 70.2, -56.5, -46.0, 1.5, 7.3),
    "OPEN HERE, bottom wall outside": (38.4, 62.0, -62.0, -61.3, 2.6, 5.9),
}
# --- Back-shell modification: engraved text on the back face (bed side when printing)
BACK_TEXT = [  # (text, height of the line in mm, centre y, letter spacing in font units); centred on BACK_TEXT_X
    ("memento", 4.8, -22.7, 0.0),
    ("110519", 3.5, -28.65, 0.6),  # a date
]
BACK_TEXT_X = 0.0
BACK_TEXT_DEPTH = 0.4  # two 0.2 mm layers
FONT_FILES = [
    "NotoSans-Bold.ttf",
    "/usr/share/fonts/noto/NotoSans-Bold.ttf",
]  # next to the script first
# --- QR sticker (captive portal): engraved rounded outline on the back, above the text
QR_STICKER = 33.8  # square sticker, as wide as "memento" so its edges line up with the text
QR_CORNER_R = 2.5  # sticker corner radius
QR_TEXT_GAP = 3.0  # outline to the top of the text
QR_GAP = 0.25  # outline sits this far outside the sticker edge
QR_LINE_W = 0.6  # groove width
QR_DEPTH = 0.4  # groove depth (like the text)
KEYHOLES = [
    (-37.75, -20.0, 20.0, 37.75),
    (20.0, 30.0, 20.0, 37.75),
    (-37.75, -20.0, -30.0, -20.0),
]  # x0,x1,y0,y1
STAND_PLATE_Y0 = 27.0  # the desk stand's plate starts here (memento_case_stand.py, locked position)
# clip tabs: (x0, x1, inner face y up to z=6, inner face y from z=10 up; sloped in between)
TABS = [
    (-63.2, -57.2, -57.5, -58.0),
    (-55.2, -49.2, -57.5, -58.0),
    (-24.5, -4.4, -58.0, -58.0),
    (9.4, 15.4, -57.5, -58.0),
    (21.1, 27.1, -57.5, -58.0),
    (32.8, 38.8, -57.5, -58.0),
    (44.5, 50.5, -57.5, -58.0),
    (56.2, 62.2, -57.5, -58.0),
]
TAB_X_MARGIN = 0.05  # measured tab edges are up to 0.03 mm outside the nominal x values
WINDOW_X = (-59.6, 59.95)
CLEAR = 0.3
FAIL_VOLUME = 0.01
COUPON_BOX = (-21.0, 22.0, -62.0, -44.0)  # bezel test coupon (includes both bosses)
BACK_COUPON_BOX = (-10.0, 10.0, -63.0, -50.0, 0.0, 8.0)  # x0, x1, y0, y1, z0, z1 around the notch
TEST_BAR_L = 15.0
TEST_FACES = (0.5, 0.7, 1.0)
# =======================================================================================

CASE_TOP = "Soldered Inkplate 6Color v1.2.0. Top v1.1.2..step"
CASE_BOTTOM = "Soldered Inkplate 6Color v1.2.0. Bottom v1.1.4..step"
BOARD = "Soldered Inkplate 6COLOR 3D.step"
URL_SOURCE = "https://github.com/SolderedElectronics/Soldered-Inkplate-6-COLOR-hardware-design/tree/main/CAD/V1.2.1/Source%203D%20files"
URL_BOARD = "https://github.com/SolderedElectronics/Soldered-Inkplate-6-COLOR-hardware-design/tree/main/OUTPUTS/V1.2.1"
BEZEL_PLACEMENT = App.Placement(App.Vector(0, -1.3, 13.5), App.Rotation(App.Vector(0, 1, 0), 180))
V = App.Vector
REPORT, FAILS = [], []

# derived heights (case frame)
HOLDER_TOP = PLATE_BACK_Z - (FLANGE_T - RECESS_D)  # lens flange back face = holder top
RECESS_Z = PLATE_BACK_Z + RECESS_D  # recess bottom = lens flange front face
TIP_Z = HOLDER_TOP - TIP_GAP
LED_BASE_Z = TIP_Z - LED_L
BODY_TOP_Z = TIP_Z - LED_D / 2.0  # where the dome starts
HOLDER_BOT = BODY_TOP_Z - SOCKET_LEN
BOSS_BOT = PLATE_BACK_Z - BOSS_H


def log(msg):
    REPORT.append(str(msg))
    App.Console.PrintMessage("[Memento] %s\n" % msg)


# --------------------------------------------------------------- loading
def find_paths():
    """Inputs must be next to this script (see the header)."""
    try:
        here = os.path.dirname(os.path.abspath(__file__))
    except NameError:
        here = os.getcwd()
    for name, url in ((CASE_TOP, URL_SOURCE), (CASE_BOTTOM, URL_SOURCE), (BOARD, URL_BOARD)):
        if not os.path.exists(os.path.join(here, name)):
            raise RuntimeError(
                "'%s' not found next to the script. Download it from %s" % (name, url)
            )
    return here, os.path.join(here, BOARD)


def moved(shape, placement):
    s = shape.copy()
    s.transformShape(placement.toMatrix())
    return s


def shifted(shape, dx=0.0, dy=0.0, dz=0.0):
    return moved(shape, App.Placement(V(dx, dy, dz), App.Rotation()))


def leaves(shape):
    if shape.ShapeType == "Compound":
        return [l for c in shape.childShapes() for l in leaves(c)]
    return [shape]


def place_board(board_shape):
    """Flip + move the KiCad board export into the case frame."""
    L = [l for l in leaves(board_shape) if l.BoundBox.isValid()]
    pcb = max(
        (
            l
            for l in L
            if l.BoundBox.XLength > 120 and l.BoundBox.YLength > 95 and l.BoundBox.ZLength < 2.5
        ),
        key=lambda l: l.BoundBox.XLength * l.BoundBox.YLength,
    )
    for rot in (App.Rotation(V(0, 1, 0), 180), App.Rotation(V(1, 0, 0), 180)):
        pl = App.Placement(V(), rot)
        p = moved(pcb, pl)
        bb = p.BoundBox
        others = [moved(l, pl) for l in L if l is not pcb]
        disp = [o for o in others if o.BoundBox.ZMin >= bb.ZMax - 0.05]
        comp = [o for o in others if o.BoundBox.ZMin < bb.ZMax - 0.05]
        top = max([d.BoundBox.ZMax for d in disp] or [bb.ZMax])
        t = App.Placement(V(-bb.Center.x, -bb.Center.y, PLATE_BACK_Z - top), App.Rotation())
        p, disp, comp = moved(p, t), [moved(d, t) for d in disp], [moved(c, t) for c in comp]
        usb_ok = any(
            abs(c.BoundBox.Center.x - 62.0) < 5
            and abs(c.BoundBox.Center.y + 37.75) < 5
            and 6 < max(c.BoundBox.XLength, c.BoundBox.YLength) < 14
            for c in comp
        )
        if usb_ok and disp:
            log(
                "Board placed, USB-C self-check OK. PCB z %.2f..%.2f, display front z %.2f"
                % (p.BoundBox.ZMin, p.BoundBox.ZMax, max(d.BoundBox.ZMax for d in disp))
            )
            return p, disp, comp
    raise RuntimeError("USB-C self-check failed: board orientation unknown")


# --------------------------------------------------------------------- geometry helpers
def stadium(cx, cy, length, width, z0, h):
    """Rounded slot along x, total length incl. the round ends."""
    r = width / 2.0
    s = Part.makeBox(length - width, width, h, V(cx - length / 2.0 + r, cy - r, z0))
    for ex in (cx - length / 2.0 + r, cx + length / 2.0 - r):
        s = s.fuse(Part.makeCylinder(r, h, V(ex, cy, z0)))
    return s.removeSplitter()


def stadium_chamfer(cx, cy, length, width, z_top, c):
    """Cutting tool for a 45 deg chamfer of size c on a stadium slot edge at z_top."""
    r, e = width / 2.0, 0.1
    x0, x1 = cx - length / 2.0 + r, cx + length / 2.0 - r
    tool = prism_yz(
        [
            (cy - r, z_top - c),
            (cy + r, z_top - c),
            (cy + r + c + e, z_top + e),
            (cy - r - c - e, z_top + e),
        ],
        x0,
        x1,
    )
    for ex in (x0, x1):
        tool = tool.fuse(Part.makeCone(r, r + c + e, c + e, V(ex, cy, z_top - c)))
    return tool


def prism_xz(points_xz, y0, y1):
    pts = [V(x, y0, z) for x, z in points_xz]
    return Part.Face(Part.makePolygon(pts + [pts[0]])).extrude(V(0, y1 - y0, 0))


def prism_yz(points_yz, x0, x1):
    pts = [V(x0, y, z) for y, z in points_yz]
    return Part.Face(Part.makePolygon(pts + [pts[0]])).extrude(V(x1 - x0, 0, 0))


def big_box(x=(-200, 200), y=(-200, 200), z=(-50, 50)):
    return Part.makeBox(x[1] - x[0], y[1] - y[0], z[1] - z[0], V(x[0], y[0], z[0]))


def make_led(x, y, tip_z):
    r = LED_D / 2.0
    base = tip_z - LED_L
    body = Part.makeCylinder(r, LED_L - r, V(x, y, base))
    dome = Part.makeSphere(r, V(x, y, base + LED_L - r)).common(
        Part.makeCylinder(r + 0.01, r + 0.01, V(x, y, base + LED_L - r))
    )
    body = body.fuse(dome).fuse(Part.makeCylinder(LED_FLANGE_D / 2.0, LED_FLANGE_T, V(x, y, base)))
    for dx in (-1.9, -0.635, 0.635, 1.9):  # 4 leg stubs down to the bend
        body = body.fuse(
            Part.makeBox(0.5, 0.5, LEG_ROOM, V(x + dx - 0.25, y - 0.25, base - LEG_ROOM))
        )
    return body.removeSplitter()


def notch_box():
    """Pocket in the ledge: from LED flange radius + CLEAR left of the LED to NOTCH_X_END,
    back to LED flange radius + CLEAR behind the LED axis, full ledge height."""
    r = LED_FLANGE_D / 2.0 + CLEAR
    return dict(
        x=(LED_X - r, NOTCH_X_END), y=(LED_Y - r, LEDGE["y_max"] + 0.1), z=(FLOOR_Z, LEDGE["z_top"])
    )


def debrand(back):
    """Fill the engraved branding: add only the empty part of each box (the engraving itself)."""
    filled = {}
    for name, (x0, x1, y0, y1, z0, z1) in BRANDING.items():
        box = big_box(x=(x0, x1), y=(y0, y1), z=(z0, z1))
        fill = box.cut(back)
        filled[name] = fill.Volume
        back = back.fuse(fill)
    return back.removeSplitter(), filled


def font_file():
    for f in FONT_FILES:
        p = f if os.path.isabs(f) else os.path.join(find_paths()[0], f)
        if os.path.exists(p):
            return p
    raise RuntimeError("font not found: %s" % FONT_FILES)


def back_text():
    """Text solids on the back face, mirrored so they read correctly from behind, BACK_TEXT_DEPTH deep."""
    solids = []
    for text, height, yc, tracking in BACK_TEXT:
        chars = Part.makeWireString(text, font_file(), 10.0, tracking)
        faces = [Part.makeFace(w, "Part::FaceMakerBullseye") for w in chars if w]
        f = Part.makeCompound(faces).mirror(
            V(0, 0, 0), V(1, 0, 0)
        )  # x -> -x: reads right from behind
        f.scale(height / f.BoundBox.YLength)
        bb = f.BoundBox
        f.translate(V(BACK_TEXT_X - bb.Center.x, yc - bb.Center.y, -0.01))
        solids.append(f.extrude(V(0, 0, BACK_TEXT_DEPTH + 0.01)))
        b = solids[-1].BoundBox
        log(
            "  back text '%s': %.1f x %.1f mm at x %.1f..%.1f, y %.1f..%.1f"
            % (text, b.XLength, b.YLength, b.XMin, b.XMax, b.YMin, b.YMax)
        )
    return Part.makeCompound(solids)


def rounded_box(cx, cy, w, h, r, z0, z1):
    b = Part.makeBox(w, h, z1 - z0, V(cx - w / 2.0, cy - h / 2.0, z0))
    vertical = [e for e in b.Edges if abs(e.Vertexes[0].Point.z - e.Vertexes[1].Point.z) > 1e-6]
    return b.makeFillet(r, vertical)


def qr_outline(text_top_y):
    """Rounded-rectangle groove QR_GAP outside a QR_STICKER square, QR_TEXT_GAP above the text."""
    w = QR_STICKER + 2 * QR_GAP
    cy = text_top_y + QR_TEXT_GAP + QR_LINE_W + w / 2.0
    outer = rounded_box(
        BACK_TEXT_X,
        cy,
        w + 2 * QR_LINE_W,
        w + 2 * QR_LINE_W,
        QR_CORNER_R + QR_GAP + QR_LINE_W,
        -0.01,
        QR_DEPTH,
    )
    inner = rounded_box(BACK_TEXT_X, cy, w, w, QR_CORNER_R + QR_GAP, -1, 1)
    return outer.cut(inner), cy


def build_back(back):
    """Back shell with a straight pocket in the z=4 ledge (only ledge material is removed)."""
    if not LEDGE_NOTCH:
        return back, 0.0
    n = notch_box()
    tool = big_box(x=n["x"], y=n["y"], z=(n["z"][0], n["z"][1] + 0.05))
    new = back.cut(tool).removeSplitter()
    return new, back.Volume - new.Volume


def keepout():
    """Space the holder may not enter: case, PCB and bezel skirt grown by CLEAR (measured geometry)."""
    c = CLEAR
    parts = [
        big_box(y=(PCB_EDGE_Y - c, 200)),  # PCB edge, pads, rib
        big_box(y=(-200, SKIRT_LIP["y"] + c), z=(SKIRT_LIP["z"] - c, 50)),  # skirt lip
        big_box(y=(-200, SHELL_WALL_Y + c)),  # back-shell outer wall
        big_box(z=(-50, FLOOR_Z + c)),
    ]  # floor
    for x0, x1 in FLOOR_HIGH_X:
        parts.append(big_box(x=(x0 - c, x1 + c), z=(-50, FLOOR_HIGH_Z + c)))
    ledge = big_box(
        x=(LEDGE["x"][0] - c, LEDGE["x"][1] + c),
        y=(-200, LEDGE["y_max"] + c),
        z=(-50, LEDGE["z_top"] + c),
    )
    if LEDGE_NOTCH:
        n = notch_box()
        ledge = ledge.cut(big_box(x=(n["x"][0] + c, 200), y=(n["y"][0] + c, 200)))
    parts.append(ledge)
    for x0, x1, yb, yt in TABS:  # sloped inner face
        parts.append(
            prism_yz(
                [(-70, -50), (yb + c, -50), (yb + c, 6.0), (yt + c, 10.0), (yt + c, 50), (-70, 50)],
                x0 - TAB_X_MARGIN - c,
                x1 + TAB_X_MARGIN + c,
            )
        )
    return parts[0].multiFuse(parts[1:])


# ------------------------------------------------------------------------------ parts
def build_bezel(bezel):
    cx, cy = LED_X, LED_Y
    slot = stadium(cx, cy, SLOT_L, SLOT_W, PLATE_BACK_Z - 0.1, PLATE_FRONT_Z - PLATE_BACK_Z + 0.2)
    chamfer = stadium_chamfer(cx, cy, SLOT_L, SLOT_W, PLATE_FRONT_Z, SLOT_CHAMFER)
    fl_l, fl_w = SLOT_L + 2 * FLANGE_EXTRA, SLOT_W + 2 * FLANGE_EXTRA
    recess = stadium(
        cx, cy, fl_l + 2 * LENS_CLEAR, fl_w + 2 * LENS_CLEAR, PLATE_BACK_Z - 0.1, RECESS_D + 0.1
    )
    bosses = []
    for bx, by in BOSSES:
        b = Part.makeCylinder(BOSS_D / 2.0, BOSS_H + 0.3, V(bx, by, BOSS_BOT))  # 0.3 into the plate
        b = b.cut(Part.makeCylinder(BOSS_HOLE_D / 2.0, BOSS_H + 0.1, V(bx, by, BOSS_BOT - 0.1)))
        bosses.append(b)
    new = bezel.fuse(bosses).cut(slot.fuse(chamfer).fuse(recess)).removeSplitter()
    boss_only = Part.makeCompound(
        [b.common(big_box(z=(-50, PLATE_BACK_Z - 0.001))) for b in bosses]
    )
    return new, boss_only


def build_lens(face_center, face_end, bar_len=SLOT_L):
    """Lens in case frame, centred on the LED."""
    cx, cy = LED_X, LED_Y
    bar_l, bar_w = bar_len - 2 * LENS_CLEAR, SLOT_W - 2 * LENS_CLEAR
    fl_l, fl_w = bar_len + 2 * FLANGE_EXTRA, SLOT_W + 2 * FLANGE_EXTRA
    bar = stadium(cx, cy, bar_l, bar_w, RECESS_Z - 0.01, PLATE_FRONT_Z - RECESS_Z + 0.01)
    flange = stadium(cx, cy, fl_l, fl_w, HOLDER_TOP, FLANGE_T)
    lens = bar.fuse(flange)
    # hollow (also through the flange): front face ramps from face_center (middle) to face_end (ends)
    h_l, h_w = bar_l - 2 * LENS_WALL, bar_w - 2 * LENS_WALL
    x0, x1 = cx - h_l / 2.0, cx + h_l / 2.0
    roof = prism_xz(
        [
            (x0, HOLDER_TOP - 1),
            (x1, HOLDER_TOP - 1),
            (x1, PLATE_FRONT_Z - face_end),
            (cx, PLATE_FRONT_Z - face_center),
            (x0, PLATE_FRONT_Z - face_end),
        ],
        cy - 5,
        cy + 5,
    )
    hollow = stadium(cx, cy, h_l, h_w, HOLDER_TOP - 0.5, PLATE_FRONT_Z).common(roof)
    return lens.cut(hollow).removeSplitter()


def build_holder():
    cx, cy, top, bot = LED_X, LED_Y, HOLDER_TOP, HOLDER_BOT
    ri = SOCKET_ID / 2.0
    in_l, in_w = SLOT_L + 2 * CH_MARGIN, SLOT_W + 2 * CH_MARGIN
    out_l, out_w = in_l + 2 * CH_WALL, in_w + 2 * CH_WALL

    # solid: chamber block + socket ring + arms, ears and pins
    solid = [
        stadium(cx, cy, out_l, out_w, bot, top - bot),
        Part.makeCylinder(ri + SOCKET_WALL, top - bot, V(cx, cy, bot)),
    ]
    for bx, by in BOSSES:
        end_x = cx + math.copysign(out_l / 2.0 - 1.0, bx - cx)
        solid.append(
            Part.makeBox(
                abs(bx - end_x), ARM_W, BOSS_BOT - bot, V(min(bx, end_x), by - ARM_W / 2.0, bot)
            )
        )
        solid.append(Part.makeCylinder(EAR_D / 2.0, BOSS_BOT - bot, V(bx, by, bot)))
        solid.append(Part.makeCylinder(PIN_D / 2.0, PIN_L + 0.01, V(bx, by, BOSS_BOT - 0.01)))
    solid = solid[0].multiFuse(solid[1:])

    # cavity: tapered chamber channel + socket bore + PCB-side opening
    d_end = CH_DEPTH_END
    floor = prism_xz(
        [
            (cx - in_l / 2.0, top - d_end),
            (cx - ri, top - CH_DEPTH),
            (cx + ri, top - CH_DEPTH),
            (cx + in_l / 2.0, top - d_end),
            (cx + in_l / 2.0, top + 1),
            (cx - in_l / 2.0, top + 1),
        ],
        cy - 5,
        cy + 5,
    )
    channel = stadium(cx, cy, in_l, in_w, top - CH_DEPTH - 1, CH_DEPTH + 2).common(floor)
    bore = Part.makeCylinder(ri, top - bot + 0.2, V(cx, cy, bot - 0.1))
    y_keep = PCB_EDGE_Y - CLEAR
    open_w = 0.0
    a = y_keep - cy - MIN_WALL  # PCB side: open where the wall would be < MIN_WALL
    if a < ri:
        open_w = 2 * math.sqrt(ri * ri - a * a)
    opening = (
        Part.makeBox(open_w, ri + 2, top - bot + 0.2, V(cx - open_w / 2.0, cy, bot - 0.1))
        if open_w
        else None
    )

    # positive stop: lip of diameter STOP_D where the dome touches, 45 deg underneath (prints without support)
    rs = STOP_D / 2.0
    z_stop = (TIP_Z - LED_D / 2.0) + math.sqrt((LED_D / 2.0) ** 2 - rs * rs)
    lip = Part.makeCylinder(ri, top - (z_stop - (ri - rs)), V(cx, cy, z_stop - (ri - rs)))
    lip = lip.cut(Part.makeCone(ri, rs, ri - rs, V(cx, cy, z_stop - (ri - rs))))
    lip = lip.cut(Part.makeCylinder(rs, top - z_stop + 0.1, V(cx, cy, z_stop)))

    lip = lip.cut(channel)  # no lip pieces bridging the chamber channel
    cavity = channel.fuse(bore)
    if opening:
        cavity = cavity.fuse(opening)
        lip = lip.cut(opening)
    holder = solid.cut(cavity).fuse(lip)
    holder = holder.cut(keepout()).removeSplitter()
    info = dict(in_l=in_l, in_w=in_w, out_l=out_l, out_w=out_w, open_w=open_w, z_stop=z_stop)
    return holder, info


def build_test_strip():
    """Three short lens bars (constant face) on one base, in print frame (fronts on the bed)."""
    parts = []
    for i, face in enumerate(TEST_FACES):
        dy = i * 5.0
        lens = build_lens(face, face, TEST_BAR_L)
        # move this bar to the origin, front face on the bed
        lens = moved(lens, App.Placement(V(0, 0, 0), App.Rotation(V(1, 0, 0), 180)))
        bb = lens.BoundBox
        lens = shifted(lens, -bb.Center.x, -bb.Center.y + dy, -bb.ZMin)
        parts.append(lens)
        # 1/2/3 dots on the back of the flange to tell them apart
        for k in range(i + 1):
            parts.append(
                Part.makeCylinder(
                    0.4,
                    0.4,
                    V(-TEST_BAR_L / 2.0 + 1.5 + k * 1.2, dy + 1.4, PLATE_FRONT_Z - HOLDER_TOP),
                )
            )
    fl_w = SLOT_W + 2 * FLANGE_EXTRA
    z_fl = PLATE_FRONT_Z - RECESS_Z  # flange front face height above the bed
    base = Part.makeBox(
        TEST_BAR_L + 2 * FLANGE_EXTRA,
        2 * 5.0 + fl_w,
        0.6,
        V(-(TEST_BAR_L + 2 * FLANGE_EXTRA) / 2.0, -fl_w / 2.0, z_fl + FLANGE_T - 0.6),
    )
    # tie the three flanges together, but keep each hollow open
    tie = base
    for i in range(3):
        tie = tie.cut(
            stadium(
                0,
                i * 5.0,
                TEST_BAR_L - 2 * (LENS_CLEAR + LENS_WALL),
                SLOT_W - 2 * (LENS_CLEAR + LENS_WALL),
                0,
                10,
            )
        )
    return parts[0].multiFuse(parts[1:] + [tie]).removeSplitter()


# ------------------------------------------------------------------------------ checks
def check(label, shape, obstacles, min_gap=None):
    for oname, osh in obstacles:
        hit = shape.BoundBox.intersect(osh.BoundBox)
        v = shape.common(osh).Volume if hit else 0.0
        line = "  %-8s vs %-12s overlap %.4f mm3" % (label, oname, v)
        if min_gap is not None:
            d = shape.distToShape(osh)[0]
            line += ", min gap %.2f mm" % d
            if d < min_gap - 0.005:
                p = shape.distToShape(osh)[1][0][0]
                FAILS.append(
                    "%s too close to %s (%.2f mm) near x %.2f y %.2f z %.2f"
                    % (label, oname, d, p.x, p.y, p.z)
                )
                line += "  <-- TOO CLOSE"
        if v > FAIL_VOLUME:
            FAILS.append("%s collides with %s (%.3f mm3)" % (label, oname, v))
            line += "  <-- FAIL"
        log(line)


def wall(shape, x, y, z, ang_deg, r0, rmax=6.0, step=0.025):
    """Material thickness of `shape` along a horizontal ray starting r0 from (x, y)."""
    a = math.radians(ang_deg)
    r, t = r0 + step / 2.0, 0.0
    while r < rmax:
        if shape.isInside(V(x + r * math.cos(a), y + r * math.sin(a), z), 1e-4, True):
            t += step
        elif t > 0:
            break
        r += step
    return t


def to_print(shape, flip):
    """Centre on x/y and put the lowest face on the bed. flip=True: front face (+z) down."""
    s = moved(shape, App.Placement(V(), App.Rotation(V(1, 0, 0), 180))) if flip else shape.copy()
    bb = s.BoundBox
    return shifted(s, -bb.Center.x, -bb.Center.y, -bb.ZMin)


def main():
    here, board_path = find_paths()
    out = lambda n: os.path.join(here, n)
    back_orig = Part.read(out(CASE_BOTTOM))
    back, notch_vol = build_back(back_orig)
    branding = {}
    if DEBRAND:
        bb0 = back.BoundBox
        back, branding = debrand(back)
    text_solid = None
    if BACK_TEXT:
        text_solid = back_text()
        back = back.cut(text_solid).removeSplitter()
        qr_solid, qr_cy = qr_outline(text_solid.BoundBox.YMax)
        keyhole_voids = [
            big_box(x=(a, b), y=(c, d), z=(0, 1.0)).cut(back) for a, b, c, d in KEYHOLES
        ]
        back = back.cut(qr_solid).removeSplitter()
        if not back.BoundBox.isInside(bb0) and (
            back.BoundBox.XLength,
            back.BoundBox.YLength,
            back.BoundBox.ZLength,
        ) != (bb0.XLength, bb0.YLength, bb0.ZLength):
            FAILS.append("branding fill changed the back-shell outline")
    bezel = moved(Part.read(out(CASE_TOP)), BEZEL_PLACEMENT)
    log("Bezel z %.2f..%.2f" % (bezel.BoundBox.ZMin, bezel.BoundBox.ZMax))
    log("Reading board STEP...")
    pcb, disp, comp = place_board(Part.read(board_path))

    new_bezel, bosses = build_bezel(bezel)
    lens = build_lens(LENS_FACE_CENTER, LENS_FACE_END)
    holder, hinfo = build_holder()
    led = make_led(LED_X, LED_Y, TIP_Z)

    # ---- obstacles near the new parts (clipped for speed)
    xs = [b[0] for b in BOSSES] + [LED_X - SLOT_L / 2.0, LED_X + SLOT_L / 2.0]
    work = big_box(x=(min(xs) - 6, max(xs) + 6), y=(LED_Y - 7, LED_Y + 7), z=(-1, 14))
    bezel_rest = bezel.common(big_box(z=(-50, PLATE_BACK_Z - 0.001)))  # original skirt + rib
    raw = (
        [("Case_Back", back), ("PCB", pcb), ("Display", Part.makeCompound(disp))]
        + [("Comp_%d" % i, c) for i, c in enumerate(comp)]
        + [("Bezel_skirt", bezel_rest)]
    )
    near = []
    for n, s in raw:
        if s.BoundBox.intersect(work.BoundBox):
            c = s.common(work)
            if c.Volume > 1e-6:
                near.append((n, c))
    far = [n for n, s in raw if n not in dict(near)]
    log("Obstacles near the new parts: %s" % ", ".join(n for n, s in near))
    log(
        "Not within 3 mm of the new parts: %s"
        % ", ".join(
            [n for n in far if not n.startswith("Comp_")]
            + [
                "%d of %d board components"
                % (len([n for n in far if n.startswith("Comp_")]), len(comp))
            ]
        )
    )
    case_only = [(n, s) for n, s in near if n != "Bezel_skirt"]

    log("")
    log("Interference / clearance (fail: overlap > %.2f mm3, or gap below the rule):" % FAIL_VOLUME)
    check("Holder", holder, near, CLEAR)
    check("Bosses", bosses, case_only, CLEAR)
    check("LED", led, [n for n in near if n[0] == "Case_Back"], LED_MIN_GAP)
    check("LED", led, [n for n in near if n[0] != "Case_Back"], CLEAR)
    log("  Mating parts (overlap only, contact is intended):")
    nb_local = new_bezel.common(work)
    check("Holder", holder, [("Bezel", nb_local), ("Lens", lens)])
    check("LED", led, [("Holder", holder), ("Lens", lens), ("Bezel", nb_local)])
    check("Lens", lens, [("Bezel", nb_local)])
    bar_part = lens.common(big_box(z=(RECESS_Z + 0.05, 50)))
    flange_part = lens.common(big_box(z=(-50, RECESS_Z - 0.2)))
    log(
        "  Lens bar to slot wall: %.2f mm, lens flange to recess wall: %.2f mm, holder top to plate: %.2f mm"
        % (
            bar_part.distToShape(nb_local)[0],
            flange_part.distToShape(nb_local)[0],
            PLATE_BACK_Z - HOLDER_TOP,
        )
    )
    log(
        "  LED gap to holder: %.2f mm (0 = dome resting on the stop lip)"
        % led.distToShape(holder)[0]
    )
    log(
        "  LED to back shell (notched ledge): %.2f mm" % led.distToShape(dict(near)["Case_Back"])[0]
    )

    # ---- report
    wc = 0.5 * (WINDOW_X[0] + WINDOW_X[1])
    log("")
    log(
        "LED: centre x %.2f y %.2f (window centre x %.3f -> offset %+.2f mm), tip z %.2f, flange z %.2f..%.2f, "
        "legs free down to z %.2f"
        % (
            LED_X,
            LED_Y,
            wc,
            LED_X - wc,
            TIP_Z,
            LED_BASE_Z,
            LED_BASE_Z + LED_FLANGE_T,
            LED_BASE_Z - LEG_ROOM,
        )
    )
    log(
        "LED tip to back of the lens face: %.2f mm at the centre (face %.1f mm), face %.1f mm at the slot ends"
        % (PLATE_FRONT_Z - LENS_FACE_CENTER - TIP_Z, LENS_FACE_CENTER, LENS_FACE_END)
    )
    log(
        "Slot: %.1f x %.1f mm through, %.1f mm 45 deg chamfer at the front; recess %.1f x %.1f x %.1f deep "
        "(plate left %.1f mm)"
        % (
            SLOT_L,
            SLOT_W,
            SLOT_CHAMFER,
            SLOT_L + 2 * (FLANGE_EXTRA + LENS_CLEAR),
            SLOT_W + 2 * (FLANGE_EXTRA + LENS_CLEAR),
            RECESS_D,
            PLATE_FRONT_Z - RECESS_Z,
        )
    )
    log(
        "Lens: bar %.1f x %.1f x %.1f, flange %.1f x %.1f x %.1f, hollow %.2f wide, face %.1f -> %.1f mm"
        % (
            SLOT_L - 2 * LENS_CLEAR,
            SLOT_W - 2 * LENS_CLEAR,
            PLATE_FRONT_Z - RECESS_Z,
            SLOT_L + 2 * FLANGE_EXTRA,
            SLOT_W + 2 * FLANGE_EXTRA,
            FLANGE_T,
            SLOT_W - 2 * LENS_CLEAR - 2 * LENS_WALL,
            LENS_FACE_CENTER,
            LENS_FACE_END,
        )
    )
    log(
        "Chamber: inside %.1f x %.1f, outside %.1f x %.1f, depth %.1f at the LED -> %.1f at the ends, closed white floor"
        % (hinfo["in_l"], hinfo["in_w"], hinfo["out_l"], hinfo["out_w"], CH_DEPTH, CH_DEPTH_END)
    )
    log(
        "Socket: ID %.1f, grips z %.2f..%.2f (%.1f mm), stop lip D%.1f touches the dome at z %.2f, "
        "PCB-side opening %.2f mm wide"
        % (SOCKET_ID, HOLDER_BOT, BODY_TOP_Z, SOCKET_LEN, STOP_D, hinfo["z_stop"], hinfo["open_w"])
    )
    ri = SOCKET_ID / 2.0
    for z in (HOLDER_BOT + 0.5, 0.5 * (HOLDER_BOT + BODY_TOP_Z), BODY_TOP_Z - 0.3):
        w = {
            name: wall(holder, LED_X, LED_Y, z, ang, ri)
            for name, ang in (
                ("+x", 0),
                ("-x", 180),
                ("-y (case wall)", 270),
                ("+y (PCB)", 90),
                ("+y at 45deg", 45),
            )
        }
        log("  socket wall at z %.2f: %s" % (z, ", ".join("%s %.2f" % kv for kv in w.items())))
    for bx, by in BOSSES:
        log(
            "Boss D%.1f (hole D%.1f, %.1f deep) at x %.2f y %.2f, z %.2f..%.2f; holder pin D%.1f x %.1f"
            % (BOSS_D, BOSS_HOLE_D, BOSS_H, bx, by, BOSS_BOT, PLATE_BACK_Z, PIN_D, PIN_L)
        )
    hb = holder.BoundBox
    log(
        "Holder bbox: x %.2f..%.2f, y %.2f..%.2f, z %.2f..%.2f"
        % (hb.XMin, hb.XMax, hb.YMin, hb.YMax, hb.ZMin, hb.ZMax)
    )

    # ---- back-shell notch
    if LEDGE_NOTCH:
        n = notch_box()
        tab_box = big_box(x=(-24.6, -4.3), y=(-62.5, -52), z=(-1, 12))
        tab_change = back_orig.common(tab_box).Volume - back.common(tab_box).Volume
        sliver = back.common(
            big_box(
                x=(n["x"][0], n["x"][1] + 1),
                y=(n["y"][0] + 0.01, LEDGE["y_max"]),
                z=(n["z"][0] + 0.01, n["z"][1] - 0.01),
            )
        ).Volume
        log("")
        log(
            "Back shell: straight pocket in the z=%.0f ledge, x %.3f..%.2f (up to and past the 45 deg ledge end), "
            "%.2f mm deep (y %.2f..%.1f), z %.1f..%.1f"
            % (
                LEDGE["z_top"],
                n["x"][0],
                n["x"][1],
                LEDGE["y_max"] - n["y"][0],
                n["y"][0],
                LEDGE["y_max"],
                n["z"][0],
                n["z"][1],
            )
        )
        log(
            "  ledge material removed: %.2f mm3; ledge left inside the pocket: %.3f mm3; wall behind the pocket: "
            "%.2f mm (to the outer face y %.1f); clip tab x -24.5..-4.4 changed by %.3f mm3"
            % (notch_vol, sliver, n["y"][0] - SHELL_OUTER_Y, SHELL_OUTER_Y, tab_change)
        )
        if n["y"][0] - SHELL_OUTER_Y < 1.2 or tab_change > FAIL_VOLUME or sliver > FAIL_VOLUME:
            FAILS.append(
                "back-shell pocket: < 1.2 mm wall, touches the clip tab, or leaves ledge material"
            )

    if DEBRAND:
        log("  text filled flush: " + ", ".join("%s %.2f mm3" % kv for kv in branding.items()))

    if BACK_TEXT:
        tb = text_solid.BoundBox
        behind = back.common(
            big_box(x=(tb.XMin, tb.XMax), y=(tb.YMin, tb.YMax), z=(BACK_TEXT_DEPTH + 0.05, 1.0))
        )
        full = tb.XLength * tb.YLength * (1.0 - BACK_TEXT_DEPTH - 0.05)
        log(
            "  back text %s: x %.1f..%.1f, y %.1f..%.1f, %.1f mm deep (%s); floor behind it solid: %s"
            % (
                " / ".join("'%s'" % t[0] for t in BACK_TEXT),
                tb.XMin,
                tb.XMax,
                tb.YMin,
                tb.YMax,
                BACK_TEXT_DEPTH,
                os.path.basename(font_file()),
                abs(behind.Volume - full) < 0.01,
            )
        )
        qb = qr_solid.BoundBox
        q_behind = back.common(
            big_box(x=(qb.XMin, qb.XMax), y=(qb.YMin, qb.YMax), z=(QR_DEPTH + 0.05, 1.0))
        )
        q_full = qb.XLength * qb.YLength * (1.0 - QR_DEPTH - 0.05)
        kh_gap = min(qr_solid.distToShape(k)[0] for k in keyhole_voids)
        txt_gap = min(text_solid.distToShape(k)[0] for k in keyhole_voids)
        log(
            "  QR sticker %.1f mm square (R%.1f) centred at (%.2f, %.2f), sides in line with the text; outline groove "
            "%.1f mm wide, %.1f mm deep, %.2f mm outside the sticker: x %.2f..%.2f, y %.2f..%.2f"
            % (
                QR_STICKER,
                QR_CORNER_R,
                BACK_TEXT_X,
                qr_cy,
                QR_LINE_W,
                QR_DEPTH,
                QR_GAP,
                qb.XMin,
                qb.XMax,
                qb.YMin,
                qb.YMax,
            )
        )
        log(
            "  outline %.1f mm above the text; %.2f mm from the nearest keyhole (text: %.2f mm); stand plate "
            "starts %.1f mm above it; floor behind it solid: %s"
            % (
                qb.YMin - tb.YMax,
                kh_gap,
                txt_gap,
                STAND_PLATE_Y0 - qb.YMax,
                abs(q_behind.Volume - q_full) < 0.01,
            )
        )
        if (
            abs(behind.Volume - full) >= 0.01
            or abs(q_behind.Volume - q_full) >= 0.01
            or min(kh_gap, txt_gap) < 1.0
            or qb.YMax > STAND_PLATE_Y0
        ):
            FAILS.append(
                "back text / QR outline: breaks into the floor, or too close to a keyhole or the stand"
            )

    # ---- exports
    back.exportStl(out("part_back_shell.stl"))  # same orientation as the original STEP
    back.exportStep(out("part_back_shell.step"))
    x0, x1, y0, y1, z0, z1 = BACK_COUPON_BOX
    back.common(big_box(x=(x0, x1), y=(y0, y1), z=(z0, z1))).exportStl(
        out("test_back_shell_coupon.stl")
    )
    inv = BEZEL_PLACEMENT.inverse()
    p_bezel = moved(new_bezel, inv)
    p_bezel.exportStl(out("part_bezel.stl"))
    p_bezel.exportStep(out("part_bezel.step"))
    x0, x1, y0, y1 = COUPON_BOX
    moved(new_bezel.common(big_box(x=(x0, x1), y=(y0, y1))), inv).exportStl(
        out("test_bezel_coupon.stl")
    )
    p_lens = to_print(lens, flip=True)
    p_lens.exportStl(out("part_lens.stl"))
    p_lens.exportStep(out("part_lens.step"))
    p_holder = to_print(holder, flip=False)
    p_holder.exportStl(out("part_led_holder.stl"))
    p_holder.exportStep(out("part_led_holder.step"))
    strip = build_test_strip()
    strip.exportStl(out("test_lens_strip.stl"))
    log("")
    log("Exported (print orientation):")
    log(
        "  part_back_shell.stl/.step  - back shell with the ledge notch, original orientation (floor on the bed)"
    )
    log(
        "  test_back_shell_coupon.stl - notch area, case x %.0f..%.0f, y %.0f..%.0f, z %.0f..%.0f"
        % BACK_COUPON_BOX
    )
    log("  part_bezel.stl/.step       - front face on the bed (bezel frame, as the official STL)")
    log(
        "  test_bezel_coupon.stl      - same orientation, case x %.0f..%.0f, y %.0f..%.0f"
        % COUPON_BOX
    )
    log(
        "  part_lens.stl/.step        - front face on the bed, %.1f mm tall"
        % p_lens.BoundBox.ZLength
    )
    log(
        "  part_led_holder.stl/.step  - back face (socket entry) on the bed, pins and chamber pointing up, "
        "%.1f mm tall" % p_holder.BoundBox.ZLength
    )
    log(
        "  test_lens_strip.stl        - front faces on the bed; faces %s mm (1/2/3 dots)"
        % " / ".join("%.1f" % f for f in TEST_FACES)
    )
    for name, s in (
        ("bezel", p_bezel),
        ("lens", p_lens),
        ("holder", p_holder),
        ("test strip", strip),
    ):
        log(
            "  %-10s solids %d, valid %s, volume %.0f mm3"
            % (name, len(s.Solids), s.isValid(), s.Volume)
        )

    # ---- document
    doc = App.newDocument("Memento_case")
    items = [
        ("Back_shell", back, (0.85, 0.85, 0.82), 0),
        ("PCB", pcb, (0.10, 0.45, 0.20), 0),
        ("Display", Part.makeCompound(disp), (0.35, 0.38, 0.40), 0),
        ("Components", Part.makeCompound(comp), (0.20, 0.20, 0.22), 0),
        ("Bezel", new_bezel, (0.72, 0.52, 0.32), 30),
        ("lens", lens, (0.45, 0.45, 0.50), 40),
        ("led_holder", holder, (0.97, 0.97, 0.97), 0),
        ("LED", led, (0.2, 0.6, 1.0), 0),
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
    doc.saveAs(out("memento_case.FCStd"))
    log(
        "Saved memento_case.FCStd (%s)" % ("coloured" if coloured else "no colours: run in the GUI")
    )

    log("")
    log("RESULT: " + ("ALL CHECKS PASSED" if not FAILS else "FAILED:\n  " + "\n  ".join(FAILS)))
    with open(out("memento_case_report.txt"), "w") as f:
        f.write("\n".join(REPORT) + "\n")


main()
