"""The long Hermit: a four-wheel pickup, modelled in game space (x sideways, y up, z front, metres).

Only the geometry the game needs. tools/build_assets.py packs these parts into assets/models.bin.
Pivots: body, glass, head, tail and the tailgate's hinge are (0, 0, 0) except the tailgate, whose mesh is
local to its hinge (0, 0.80, -2.405). Wheels sit at (+-0.84, 0.34, +-1.50) and spin about x; the steering
wheel hub is at (0, 1.32, 0.62).
"""
import math
from math import pi, sin, cos, radians

import bmesh
from mathutils import Matrix, Vector

import kit
from kit import *
# palette (identical to tools/build_assets.py)
CREAM, NAVY, TEAL, CORAL, MUSTARD = 0xF1E6D0, 0x22384F, 0x2F9C95, 0xE8735A, 0xE3A93B
PINE, OAK, DARKWOOD, BRASS, STEEL, CHAR, WHITE = 0xC99663, 0xA8743F, 0x6B4A33, 0xC9A14A, 0xB4BEC4, 0x30363D, 0xF4F2EC
CARD, CARD2, TAPE = 0xC8955C, 0xAE7C46, 0xE9D9B4
GLASS = 0xBFE0E6
TAILRED = 0xD0362F

def rx(a): return Matrix.Rotation(a, 4, 'X')
def ry(a): return Matrix.Rotation(a, 4, 'Y')
def rz(a): return Matrix.Rotation(a, 4, 'Z')
def V(*a): return Vector(a)


# ----------------------------------------------------------------------------- small mesh helpers (game coords)
def side_prism(m, pts_zy, x0, x1, color, **k):
    """Extrude a (z, y) outline sideways from x0 to x1."""
    m.prism([(-z, y) for z, y in pts_zy], x0, x1, color, xf=ry(pi / 2), **k)

def slab(m, quad, offset, thick, color, **k):
    """Thin closed slab on a quad (game coords); offset/thick along the quad normal."""
    p = [Vector(q) for q in quad]
    n = (p[1] - p[0]).cross(p[3] - p[0])
    n.normalize()
    a = [q + n * (offset + thick / 2) for q in p]; b = [q + n * (offset - thick / 2) for q in p]
    bm = bmesh.new(); va = [bm.verts.new(q) for q in a]; vb = [bm.verts.new(q) for q in b]
    bm.faces.new(va); bm.faces.new(vb[::-1])
    for i in range(4):
        j = (i + 1) % 4; bm.faces.new((va[j], va[i], vb[i], vb[j]))
    m.add(bm, color, **k)

def arch(m, x0, x1, zc, yc, r0, r1, a0, a1, color, seg=8, **k):
    """Fender flare: annular band over a wheel, swept from angle a0 to a1 (degrees from +z, up is 90)."""
    bm = bmesh.new(); rings = []
    for i in range(seg + 1):
        a = radians(a0 + (a1 - a0) * i / seg); s, c = sin(a), cos(a)
        rings.append([bm.verts.new((x0, yc + r0 * s, zc + r0 * c)), bm.verts.new((x0, yc + r1 * s, zc + r1 * c)),
                      bm.verts.new((x1, yc + r1 * s, zc + r1 * c)), bm.verts.new((x1, yc + r0 * s, zc + r0 * c))])
    for a, b in zip(rings, rings[1:]):
        for i in range(4):
            j = (i + 1) % 4; bm.faces.new((a[i], a[j], b[j], b[i]))
    bm.faces.new(rings[0]); bm.faces.new(rings[-1][::-1])
    m.add(bm, color, **k)

def cbox(m, c, s, color, ch=.02, **k):
    """Chamfered box seen from front/back: octagonal section in x-y, extruded along z (28 tris)."""
    cx, cy, cz = c; hx, hy, hz = s[0] / 2, s[1] / 2, s[2] / 2
    ch = min(ch, hx * .6, hy * .6)
    pts = [(cx - hx + ch, cy - hy), (cx + hx - ch, cy - hy), (cx + hx, cy - hy + ch), (cx + hx, cy + hy - ch),
           (cx + hx - ch, cy + hy), (cx - hx + ch, cy + hy), (cx - hx, cy + hy - ch), (cx - hx, cy - hy + ch)]
    m.prism(pts, cz - hz, cz + hz, color, **k)

def quad_pt(q, u, v):
    """Bilinear point in quad q = [bl, br, tr, tl]; u across (0..1 left->right), v up (0..1 bottom->top)."""
    p = [Vector(x) for x in q]
    return p[0].lerp(p[1], u).lerp(p[3].lerp(p[2], u), v)

def rect_ring(m, x0, x1, y0, y1, z0, z1, ix0, ix1, iy0, iy1, color, **k):
    """Rectangle with a rectangular opening (x-y plane, z0 back .. z1 front) as one clean manifold shell (32 tris)."""
    bm = bmesh.new()
    of = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)]
    ob = [(x, y, z1) for x, y, _ in of]
    inf = [(ix0, iy0, z0), (ix1, iy0, z0), (ix1, iy1, z0), (ix0, iy1, z0)]
    inb = [(x, y, z1) for x, y, _ in inf]
    V_ = lambda pts: [bm.verts.new(p) for p in pts]
    OF, OB, IF, IB = V_(of), V_(ob), V_(inf), V_(inb)
    for i in range(4):
        j = (i + 1) % 4
        bm.faces.new((OF[i], OF[j], IF[j], IF[i]))     # rear face ring
        bm.faces.new((OB[i], IB[i], IB[j], OB[j]))     # front (cabin) face ring
        bm.faces.new((OF[i], OB[i], OB[j], OF[j]))     # outer rim
        bm.faces.new((IF[i], IF[j], IB[j], IB[i]))     # opening reveal
    m.add(bm, color, **k)

# ----------------------------------------------------------------------------- dimensions (metres, game space)
WR, WW, WX, WZ = 0.34, 0.21, 0.84, 1.50       # wheel radius, width, half track, axle z (wheelbase = 3.00 m)
BED_X0, BED_X1 = -0.7775, 0.7775             # bed interior half width 0.7775 -> 1.555 m wide
BED_Z0, BED_Z1 = -2.40, -0.3275              # bed interior 2.0725 m long
BED_FLOOR, BED_TOP = 0.79, 1.2275            # oak floor slats top, side rail top
HINGE = (0.0, 0.80, -2.405)                  # tailgate hinge axis
STEER_POS = (0.0, 1.32, 0.62)                # steering wheel hub
GLASS_CORNERS = [(-0.735, 1.245, 1.108), (0.735, 1.245, 1.108), (0.685, 1.862, 0.895), (-0.685, 1.862, 0.895)]


# ----------------------------------------------------------------------------- the Hermit Pickup models
def pickup_body():
    m = kit.Model('body', ao=.5)
    # ---------------- chassis, axles, running boards
    m.box((0, .50, -.04), (.84, .17, 4.62), CHAR, .02, rough=.6)
    for z in (WZ, -WZ):
        m.cyl((0, WR, z), .055, 1.50, CHAR, 6, axis='x', rough=.6)
    m.ball((0, WR, -WZ), (.145, .135, .145), CHAR, 8, 5, rough=.6)
    for s in (-1, 1):   # running boards: top edge tucked 8 mm into the cab tub side (tub bottom y=.63)
        m.box((s * .855, .60, .50), (.15, .075, 1.10), CHAR, .025, rough=.55)

    # ---------------- hood / nose: teal shell + cream cap (the Hermit's two-tone pod, grown long)
    m.loft([(.60, .70, .72, 0, 1.61), (.66, .785, .782, 0, 1.595), (.74, .80, .79, 0, 1.59),
            (1.00, .80, .79, 0, 1.59), (1.145, .755, .745, 0, 1.58)], TEAL, 24, power=5.0, rough=.28)
    m.loft([(1.125, .762, .752, 0, 1.58), (1.19, .745, .725, 0, 1.57), (1.235, .685, .64, 0, 1.54),
            (1.262, .56, .54, 0, 1.50), (1.275, .42, .40, 0, 1.48)], CREAM, 24, power=4.6, rough=.3)
    # fender flares over all four wheels
    for s in (-1, 1):
        for z, xa in ((WZ, .795), (-WZ, .815)):
            arch(m, s * xa, s * .975, z, WR, .395, .495, 20, 160, TEAL, 7, rough=.3)

    # ---------------- cab lower tub: floor, side walls, rounded rear corners, rear wall
    m.box((0, .655, .36), (1.50, .055, 1.32), CHAR, 0, rough=.7)
    for s in (-1, 1):
        side_prism(m, [(-.18, .63), (1.00, .63), (1.00, 1.24), (-.14, 1.24), (-.225, 1.165), (-.225, .705)], s * .75, s * .82, TEAL, rough=.28)
        # one clean teal rear corner per side: flush with the door skin (x .84), meets the door edge (z -.065)
        # and overlaps the bed front wall (bed wall front face z -.3275, back face z -.2525) by 3.25 cm
        m.box((s * .775, .945, -.175), (.13, .60, .22), TEAL, .04, rough=.28)
    m.box((0, .945, -.20), (1.56, .60, .17), TEAL, .02, rough=.28)

    # ---------------- doors (teal skin panels, coral handles), belt weatherstrip
    for s in (-1, 1):
        m.box((s * .81, .955, .505), (.06, .565, 1.14), TEAL, .024, rough=.28)
        m.box((s * .842, 1.155, -.005), (.022, .042, .15), CORAL, 0, rough=.45)
        m.box((s * .735, 1.252, .50), (.06, .028, 1.13), NAVY, 0, rough=.45)

    # ---------------- greenhouse: cream roof cap, rear wall, pillars, window gaskets
    m.loft([(1.83, .735, .57, 0, .40), (1.88, .75, .60, 0, .395),
            (1.955, .62, .48, 0, .385), (1.972, .42, .32, 0, .38), (1.978, .20, .15, 0, .38)], CREAM, 24, power=4.2, rough=.3)
    # rear wall: one cream ring with a real window opening (x +-0.456, y 1.459..1.711), nothing behind the glass
    RWZ, RWD = -.163, .115
    rect_ring(m, -.72, .72, 1.24, 1.88, -.2205, -.1055, -.456, .456, 1.459, 1.711, CREAM, rough=.28)
    for s in (-1, 1):
        m.tube([(s * .715, 1.235, 1.10), (s * .665, 1.845, .895)], .042, CREAM, 8, rough=.3)
        m.box((s * .70, 1.56, -.06), (.085, .64, .095), CREAM, 0, rough=.28)
        # rear window gasket bars (navy), around the opening
        m.box((0, 1.585 + s * .143, -.224), (.98, .034, .024), NAVY, 0, rough=.45)
        m.box((s * .473, 1.585, -.224), (.034, .252, .024), NAVY, 0, rough=.45)
    # windscreen gasket: four navy bars swept inside the quad (no slab, so the driver sees through)
    q = GLASS_CORNERS; ga, gb = .045, .055
    O = lambda u, v: quad_pt(q, u, v); I = lambda u, v: quad_pt(q, ga + (1 - 2 * ga) * u, gb + (1 - 2 * gb) * v)
    slab(m, [O(0, 0), O(1, 0), I(1, 0), I(0, 0)], .0, .03, NAVY, rough=.45)
    slab(m, [O(0, 1), I(0, 1), I(1, 1), O(1, 1)], .0, .03, NAVY, rough=.45)
    slab(m, [O(0, 0), I(0, 0), I(0, 1), O(0, 1)], .0, .03, NAVY, rough=.45)
    slab(m, [O(1, 0), O(1, 1), I(1, 1), I(1, 0)], .0, .03, NAVY, rough=.45)

    # ---------------- wipers, nose badge, grille
    for s in (-1, 1):
        m.box((s * .30, 1.268, 1.148), (.30, .016, .022), NAVY, 0, rot=ry(s * .16), rough=.4)
    m.lathe((0, 1.07, 2.345), [(.098, 0), (.105, .012), (.105, .028), (.092, .034)], STEEL, 12, rot=rx(pi / 2), metal=.85, rough=.25)
    m.lathe((0, 1.07, 2.36), [(0, 0), (.088, 0), (.088, .022), (.06, .032), (0, .034)], CORAL, 12, rot=rx(pi / 2), rough=.35)
    m.box((0, .80, 2.384), (.46, .075, .03), CORAL, .013, rough=.35)
    for x in (-.13, 0, .13):
        m.box((x, .80, 2.396), (.024, .048, .014), STEEL, 0, metal=.8, rough=.3)

    # ---------------- mirrors
    for s in (-1, 1):
        m.tube([(s * .835, 1.27, .96), (s * .91, 1.33, 1.02), (s * .955, 1.375, 1.07)], .018, STEEL, 6, metal=.8, rough=.3)
        m.box((s * .965, 1.385, 1.085), (.12, .165, .04), TEAL, .035, rough=.3)
        m.box((s * .965, 1.385, 1.06), (.095, .125, .012), 0xCFE6EE, 0, rough=.08, metal=.5)

    # ---------------- bumpers (steel mustache tubes, like the Hermit's) + brackets
    fb = [(-.80, .555, 2.12), (-.875, .555, 2.30), (-.78, .555, 2.43), (0, .555, 2.462),
          (.78, .555, 2.43), (.875, .555, 2.30), (.80, .555, 2.12)]
    rb = [(-.80, .555, -2.30), (-.875, .555, -2.40), (-.78, .555, -2.465), (0, .555, -2.49),
          (.78, .555, -2.465), (.875, .555, -2.40), (.80, .555, -2.30)]
    m.tube(fb, .055, STEEL, 8, metal=.85, rough=.26)
    m.tube(rb, .055, STEEL, 8, metal=.85, rough=.26)
    for s in (-1, 1):
        m.box((s * .42, .585, 2.31), (.07, .11, .24), CHAR, 0, rough=.55)
        m.box((s * .42, .60, -2.44), (.07, .12, .20), CHAR, 0, rough=.55)
    m.box((0, .52, -2.535), (.36, .11, .016), CREAM, 0, rough=.45)

    # ---------------- cargo bed: floor, boards, under-box, side walls, rails, stakes, coach line
    m.box((0, .755, -1.36), (1.56, .05, 2.06), DARKWOOD, .01, rough=.55)
    for k in range(5):
        m.box((-.60 + k * .30, .784, -1.36), (.20, .012, 2.02), OAK, 0, rough=.55)
    m.box((0, .68, -1.38), (1.40, .10, 2.04), CHAR, 0, rough=.6)
    for s in (-1, 1):
        m.box((s * .82, .985, -1.36), (.085, .42, 2.20), TEAL, .022, rough=.28)
        m.box((s * .82, 1.205, -1.36), (.11, .045, 2.21), OAK, .016, rough=.45)
        m.box((s * .867, 1.10, -1.36), (.012, .055, 2.12), CREAM, 0, rough=.35)
        for z in (-.50, -1.36, -2.22):
            m.box((s * .876, .985, z), (.03, .395, .08), TEAL, 0, rough=.3)
    m.box((0, .985, -.29), (1.56, .42, .075), TEAL, .02, rough=.28)
    m.box((0, 1.205, -.29), (1.76, .045, .10), OAK, .016, rough=.45)
    m.lathe((-.858, .89, -.40), [(0, 0), (.062, 0), (.066, .008), (.062, .022), (0, .026)], CORAL, 10, rot=rz(pi / 2), rough=.4)

    # ---------------- dashboard, cluster, steering column, pedals, rear-view mirror
    m.box((0, 1.19, 1.00), (1.46, .15, .22), TEAL, .04, rough=.32)
    m.box((0, 1.268, 1.00), (1.48, .026, .24), CREAM, .012, rough=.3)
    m.lathe((-.38, 1.205, .888), [(.096, 0), (.104, .010), (.104, .026), (.090, .032)], STEEL, 12, rot=rx(-pi / 2), metal=.85, rough=.25)
    m.lathe((-.38, 1.205, .880), [(.091, 0), (.091, .026), (0, .030)], 0xFFF3D0, 12, rot=rx(-pi / 2), emis=.12, rough=.35)
    m.box((-.365, 1.225, .848), (.011, .062, .006), CORAL, 0, rot=rz(-.6), rough=.4)
    m.box((0, 1.20, .888), (.32, .075, .02), NAVY, .008, rough=.4)
    for x in (-.11, .11):
        m.cyl((x, 1.20, .872), .018, .022, CORAL, 6, axis='z', rough=.45)
    m.box((.44, 1.19, .886), (.34, .10, .016), CREAM, 0, rough=.35)
    m.box((.44, 1.225, .875), (.08, .018, .012), CORAL, 0, rough=.45)
    m.tube([(0, 1.15, .96), (0, 1.315, .638)], .032, CHAR, 8, rough=.5)
    for x, z in ((-.09, 1.00), (-.01, 1.015), (.07, 1.00)):
        m.box((x, .755, z), (.05, .09, .02), CHAR, 0, rot=rx(-.45), rough=.5)
    m.tube([(0, 1.845, .955), (0, 1.80, .94)], .014, CHAR, 6)
    m.box((0, 1.785, .935), (.24, .055, .022), CHAR, .02, rough=.5)
    m.box((0, 1.785, .921), (.21, .04, .008), 0xCFE6EE, 0, metal=.5, rough=.1)

    # ---------------- bench seat (coral, like the Hermit's) and door cards
    m.box((0, .79, .275), (1.30, .12, .46), CHAR, 0, rough=.6)
    m.box((0, .935, .28), (1.36, .17, .54), CORAL, .055, rough=.8)
    m.box((0, 1.29, .07), (1.36, .62, .14), CORAL, .055, rot=rx(-.13), rough=.8)
    m.box((0, 1.635, .025), (1.30, .13, .11), CORAL, .045, rot=rx(-.13), rough=.8)
    for s in (-1, 1):
        m.box((s * .742, 1.02, .50), (.02, .28, 1.02), CREAM, 0, rough=.35)
        m.box((s * .726, 1.09, .45), (.05, .035, .34), CORAL, 0, rough=.5)
    return m

GLASS_INSET = (.045 * .8, .055 * .8)     # windscreen glass sits just under the gasket bars
REAR_GLASS = (0.0, 1.585, -.226)          # rear window glass centre (inside gasket thickness)
REAR_GLASS_SIZE = (.95, .284, .012)

def pickup_glass():
    g = kit.Model('glass', ao=0)
    # windscreen: recessed inside the navy gasket frame, edges hidden under the bars
    ga, gb = GLASS_INSET
    gq = [tuple(quad_pt(GLASS_CORNERS, u, v)) for u, v in ((ga, gb), (1 - ga, gb), (1 - ga, 1 - gb), (ga, 1 - gb))]
    slab(g, gq, .0035, .009, GLASS, rough=.04)
    # side windows: tucked into the A-pillar tube in front, the B-pillar behind and the roof above
    for s in (-1, 1):
        side_prism(g, [(1.065, 1.255), (-.05, 1.255), (-.05, 1.85), (.885, 1.85)], s * .684, s * .704, GLASS, rough=.04)
    # rear window: edges tucked behind the navy gasket bars
    g.box(REAR_GLASS, REAR_GLASS_SIZE, GLASS, 0, rough=.04)
    return g

def pickup_wheel():
    w = kit.Model('wheel', ao=0)
    w.lathe((0, 0, 0), [(.17, -.10), (.30, -.105), (.34, -.07), (.34, .07), (.30, .105), (.17, .10)], 0x24272B, 14, rot=rz(pi / 2), rough=.9)
    w.lathe((0, 0, 0), [(0, -.09), (.10, -.094), (.24, -.055), (.24, .055), (.10, .094), (0, .09)], CREAM, 10, rot=rz(pi / 2), rough=.4)
    for sgn in (1, -1):
        w.lathe((0, 0, 0), [(0, sgn * .118), (.05, sgn * .108), (.058, sgn * .08), (0, sgn * .075)], STEEL, 6, rot=rz(pi / 2), metal=.9, rough=.25)
    return w

def pickup_steering():
    st = kit.Model('steering', ao=0)
    N = 14; R = .195
    st.tube([(sin(a / N * math.tau) * R, 0, cos(a / N * math.tau) * R) for a in range(N + 1)], .017, CHAR, 5, cap=False, rough=.55)
    for ang in (0, pi, -pi / 2):
        st.tube([(sin(ang) * .03, 0, cos(ang) * .03), (sin(ang) * R * .97, 0, cos(ang) * R * .97)], .013, CHAR, 4, rough=.55)
    st.ball((0, 0, 0), (.055, .032, .055), CORAL, 8, 5, rough=.45)
    st.ball((0, -.032, 0), (.03, .012, .03), STEEL, 6, 4, metal=.8, rough=.3)
    return st

def pickup_headlamps():
    h = kit.Model('head_lamps', ao=.3)
    for s in (-1, 1):
        h.lathe((s * .55, .90, 2.352), [(.098, 0), (.106, .020), (.09, .05), (0, .06)], CREAM, 10, rot=rx(pi / 2), code=NIGHTLAMP, emis=.30, rough=.2)
        h.lathe((s * .55, .90, 2.335), [(.098, 0), (.126, .012), (.122, .048), (.104, .055)], STEEL, 10, rot=rx(pi / 2), metal=.9, rough=.2)
        h.lathe((s * .60, .705, 2.325), [(.046, 0), (.05, .026), (0, .032)], 0xF2B23A, 8, rot=rx(pi / 2), code=NIGHTLAMP, emis=.22, rough=.25)
        h.lathe((s * .60, .705, 2.315), [(.046, 0), (.064, .008), (.060, .026), (.050, .032)], STEEL, 8, rot=rx(pi / 2), metal=.9, rough=.2)
    return h

TAIL_LAMP = (.845, 1.02, -2.468)   # bezel centre: on the rear end of the bed side wall (wall x .7775..0.8625, back face z -2.46)

def pickup_taillamps():
    t = kit.Model('tail_lamps', ao=.3)
    x, y, z = TAIL_LAMP
    for s in (-1, 1):
        cbox(t, (s * x, y, z), (.12, .24, .032), STEEL, .028, metal=.8, rough=.3)
        cbox(t, (s * x, y, z - .018), (.088, .20, .036), TAILRED, .022, emis=.35, rough=.25)
    return t

# letter strokes as square-capped bars: (width, [(x1, y1, x2, y2), ...]) in H units, letters 1 H tall
LETTERS = {
    'H': (.68, [(.06, 0, .06, 1), (.62, 0, .62, 1), (.06, .50, .62, .50)]),
    'E': (.58, [(.06, 0, .06, 1), (.06, .94, .51, .94), (.06, .50, .44, .50), (.06, .06, .51, .06)]),
    'R': (.64, [(.06, 0, .06, 1), (.06, .94, .50, .94), (.58, .94, .58, .50), (.06, .50, .53, .50), (.36, .50, .60, .02)]),
    'M': (.80, [(.06, 0, .06, 1), (.74, 0, .74, 1), (.10, .98, .40, .20), (.70, .98, .40, .20)]),
    'I': (.34, [(.17, 0, .17, 1), (.06, .94, .28, .94), (.06, .06, .28, .06)]),
    'T': (.66, [(.06, .94, .60, .94), (.33, 0, .33, .94)]),
}
LETTER_T = .12                           # bar thickness in H units

def stroke_text(m, text, H, depth, centre_x, base_y, plane_z, color, gap=.16, face='rear', **k):
    """Block letters in the X-Y plane based at z=plane_z, extruded `depth` outward (-z).
    face='rear': the reader stands behind the truck (at -z looking +z), so the text runs from +x to -x
    (their left to their right) and every bar is mapped endpoint by endpoint in world space."""
    M = -1.0 if face == 'rear' else 1.0
    total = sum(LETTERS[c][0] + gap for c in text) - gap
    cur = -total / 2
    th = LETTER_T * H
    for c in text:
        lw, segs = LETTERS[c]
        for ax, ay, bx, by in segs:
            x1 = centre_x + M * (cur + ax) * H
            y1 = base_y + ay * H
            x2 = centre_x + M * (cur + bx) * H
            y2 = base_y + by * H
            ln = math.hypot(x2 - x1, y2 - y1) + th
            ang = math.atan2(y2 - y1, x2 - x1)
            m.box(((x1 + x2) / 2, (y1 + y2) / 2, plane_z - depth / 2), (ln, th, depth), color, 0, rot=rz(ang), **k)
        cur += lw + gap

GATE_FACE_Z = -2.46                      # outer (rear) face of the tailgate panel
HANDLE_POS = (.60, 1.115, -2.470)        # tailgate handle centres (truck coords)

def pickup_tailgate():
    t = kit.Model('tailgate', ao=.55)
    hx, hy, hz = HINGE
    def L(x, y, z): return (x - hx, y - hy, z - hz)
    # panel: truck z -2.46..-2.40, x +-0.7775, y 0.775..1.195  -> local z -0.055..+0.005
    t.box(L(0, .985, -2.43), (1.555, .42, .06), TEAL, .02, rough=.28)
    t.box(L(0, 1.205, -2.43), (1.56, .045, .075), OAK, .016, rough=.45)
    # HERMIT lettering: raised navy bars on the outer face, readable from behind (runs +x -> -x)
    stroke_text(t, 'HERMIT', .20, .014, 0.0, .885 - hy, GATE_FACE_Z - hz, NAVY, gap=.16, face='rear', rough=.5)
    for s in (-1, 1):
        t.cyl((s * .42, 0, 0), .03, .13, STEEL, 6, axis='x', metal=.8, rough=.3)          # hinge on the pivot axis
        t.box((s * .60, .315, -.065), (.075, .05, .03), CORAL, 0, rough=.45)              # handle, local y .315 = truck 1.115
    return t
