"""Builds every Saltmarket model and writes assets/models.bin.
Run: blender -b --factory-startup -P tools/build_assets.py -- assets/models.bin"""
import math, os, random, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mathutils import Matrix, Vector
from kit import *

CREAM, NAVY, TEAL, CORAL, MUSTARD = 0xF1E6D0, 0x22384F, 0x2F9C95, 0xE8735A, 0xE3A93B
PINE, OAK, DARKWOOD, BRASS, STEEL, CHAR, WHITE = 0xC99663, 0xA8743F, 0x6B4A33, 0xC9A14A, 0xB4BEC4, 0x30363D, 0xF4F2EC
models = []
def model(name, **k): m = Model(name, **k); models.append(m); return m
def rx(a): return Matrix.Rotation(a, 4, 'X')
def ry(a): return Matrix.Rotation(a, 4, 'Y')
def rz(a): return Matrix.Rotation(a, 4, 'Z')

# ------------------------------------------------------------------ packaging, all inside a 1x1x1 cell, y from 0
def front_uv(p, n):
    """Front and back show the label, the sides show the side strip."""
    if abs(n.z) >= abs(n.x) and abs(n.z) > .35: return ((p.x + .5 if n.z > 0 else .5 - p.x) * .75, 1 - p.y)
    if abs(n.x) > .35: return (.752 + .246 * (p.z + .5 if n.x < 0 else .5 - p.z), 1 - p.y)
    return (.76 + .02 * (p.x + .5), .02 + .02 * (p.z + .5))
def wrap_uv(p, n):
    a = math.atan2(p.x, p.z) / math.pi  # front half is the label
    return ((.5 + a * .75) * .75 if abs(a) < .66 else .752 + .24 * (abs(a) - .66) / .34, 1 - p.y)
L = dict(code=LABEL, uv=front_uv)

model('p_box', ao=0).box((0, .5, 0), (.97, .985, .97), WHITE, .012, rough=.55, **L)

m = model('p_bag', ao=0)
bm = __import__('bmesh').new(); rows = 9; cols = 10; grid = {}
for s in (1, -1):
    for r in range(rows + 1):
        for c in range(cols + 1):
            y, x = r / rows, c / cols - .5
            puff = (1 - abs(2 * x) ** 3) * (math.sin(min(1, y * 1.12) * math.pi) ** .45 if 0 < y < .892 else 0)
            z = s * (.012 + .46 * max(0, puff)); w = .96 - .10 * math.sin(y * math.pi) + (.04 if r in (0, rows) else 0)
            key = (s if 0 < c < cols else 0, r, c)
            if key not in grid: grid[key] = bm.verts.new((x * w, y * .985, z if key[0] else 0))
for s in (1, -1):
    for r in range(rows):
        for c in range(cols):
            q = [grid[(s if 0 < cc < cols else 0, rr, cc)] for rr, cc in ((r, c), (r, c + 1), (r + 1, c + 1), (r + 1, c))]
            bm.faces.new(q if s > 0 else q[::-1])
m.add(bm, WHITE, code=LABEL, rough=.38, sharp=75, uv=lambda p, n: ((p.x + .5 if p.z >= 0 else .5 - p.x) * .75, 1 - p.y))

m = model('p_can', ao=0)
m.lathe((0, 0, 0), [(.46, .06), (.46, .94)], WHITE, 18, code=LABEL, rough=.45, uv=wrap_uv)
m.lathe((0, 0, 0), [(0, .03), (.42, .03), (.47, 0), (.48, .03), (.46, .06)], STEEL, 18, rough=.3, metal=.9)
m.lathe((0, 0, 0), [(.46, .94), (.48, .97), (.47, 1.), (.42, .97), (0, .97)], STEEL, 18, rough=.3, metal=.9)

m = model('p_bottle', ao=0)
m.lathe((0, 0, 0), [(0, 0), (.42, 0), (.47, .02), (.47, .16)], WHITE, 16, code=TINT, rough=.12)
m.lathe((0, 0, 0), [(.475, .16), (.475, .60)], WHITE, 16, code=LABEL, rough=.4, uv=lambda p, n: (wrap_uv(p, n)[0], 1 - (p.y - .16) / .44))
m.lathe((0, 0, 0), [(.47, .60), (.44, .68), (.30, .79), (.19, .85), (.17, .92)], WHITE, 16, code=TINT, rough=.12, sharp=60)
m.lathe((0, 0, 0), [(.21, .91), (.21, .995), (0, 1.)], CREAM, 12, rough=.5)

m = model('p_carton', ao=0)
m.box((0, .39, 0), (.96, .78, .96), WHITE, .01, rough=.5, **L)
m.prism([(-.48, .78), (.48, .78), (.03, .96), (-.03, .96)], -.47, .47, WHITE, xf=ry(math.pi / 2), code=TINT, rough=.5)
m.box((0, .965, 0), (.94, .07, .05), CREAM, .005)
m.cyl((0, .90, .27), .13, .12, CREAM, 12, rot=rx(.75))

m = model('p_jar', ao=0)
m.lathe((0, 0, 0), [(0, 0), (.42, 0), (.47, .04), (.47, .14)], WHITE, 18, code=TINT, rough=.1)
m.lathe((0, 0, 0), [(.475, .14), (.475, .66)], WHITE, 18, code=LABEL, rough=.5, uv=lambda p, n: (wrap_uv(p, n)[0], 1 - (p.y - .14) / .52))
m.lathe((0, 0, 0), [(.47, .66), (.46, .74), (.38, .80)], WHITE, 18, code=TINT, rough=.1)
m.lathe((0, 0, 0), [(.42, .79), (.43, .82), (.43, .97), (.41, 1.), (0, 1.)], BRASS, 18, rough=.35, metal=.7)

m = model('p_tub', ao=0)
m.lathe((0, 0, 0), [(0, 0), (.37, 0), (.45, .84)], WHITE, 20, code=LABEL, rough=.45, uv=wrap_uv)
m.lathe((0, 0, 0), [(.45, .84), (.49, .85), (.49, .96), (.46, 1.), (0, .985)], CREAM, 20, rough=.4)

m = model('p_eggs', ao=0)
m.box((0, .24, 0), (.97, .46, .95), 0xA89B8C, .05, rough=.95)
m.box((0, .72, 0), (.93, .50, .90), 0xB5A898, .07, rough=.95)
m.box((0, .74, .455), (.66, .38, .01), WHITE, 0, code=LABEL, rough=.7, uv=lambda p, n: ((p.x + .33) / .66 * .75, 1 - (p.y - .55) / .38 * .62))

m = model('p_round', ao=0)
m.lathe((0, 0, 0), [(0, .03), (.2, .0), (.38, .12), (.485, .36), (.49, .56), (.41, .80), (.24, .95), (.08, .95), (0, .90)], WHITE, 14, code=LABEL, rough=.42, sharp=80, uv=lambda p, n: (.5 + p.x * .7, 1 - p.y))
m.tube([(0, .88, 0), (.03, 1.0, .01)], [.025, .02], DARKWOOD, 5)

m = model('p_leafy', ao=.3, ground=False)
m.ball((0, .48, 0), (.43, .47, .43), WHITE, 12, 8, code=LABEL, rough=.7, uv=lambda p, n: (.5 + math.atan2(p.x, p.z) / 6.3, 1 - p.y))
for k in range(6):
    a = k * math.tau / 6; m.ball((math.sin(a) * .16, .42, math.cos(a) * .16), (.33, .43, .12), 0x9CC967, 8, 6, rot=ry(a) @ rx(-.35), rough=.75)

m = model('p_roll', ao=0)
m.lathe((0, 0, 0), [(0, 0), (.48, 0), (.49, .01), (.49, .99), (.48, 1.), (.17, 1.), (.17, .9), (0, .9)], WHITE, 18, code=LABEL, rough=.9, uv=wrap_uv)

# delivery box: unit cube, scaled per product
CARD, CARD2, TAPE = 0xC8955C, 0xAE7C46, 0xE9D9B4
m = model('box_closed', ao=0)
m.box((0, .5, 0), (1, 1, 1), CARD, .012, rough=.92); m.box((0, 1.0, 0), (.16, .006, 1.004), TAPE, 0, rough=.4); m.box((0, .9, 0), (.16, .2, 1.006), TAPE, 0, rough=.4)
m.box((.28, .3, .5), (.26, .30, .008), CREAM, 0, rough=.7); [m.box((.28, .38 - k * .07, .5045), (.2, .025, .002), NAVY, 0) for k in range(3)]
m = model('box_open', ao=.5, ground=False)
for x in (-.49, .49): m.box((x, .5, 0), (.02, 1, 1), CARD, 0, rough=.92)
for z in (-.49, .49): m.box((0, .5, z), (.96, 1, .02), CARD, 0, rough=.92)
m.box((0, .012, 0), (.98, .024, .98), CARD2, 0, rough=.92)
for s in (-1, 1):
    m.box((s * .62, .93, 0), (.02, .32, .97), CARD, 0, rot=rz(-s * 1.95), rough=.92); m.box((0, .93, s * .62), (.95, .32, .02), CARD, 0, rot=rx(s * 1.95), rough=.92)
m.box((.28, .3, .5), (.26, .30, .012), CREAM, 0, rough=.7)

# ------------------------------------------------------------------ fixtures
m = model('shelf')
for x in (-.735, .735): m.box((x, .975, 0), (.03, 1.95, .48), PINE, .006, code=BOARDS)
m.box((0, .99, -.235), (1.46, 1.86, .015), 0xDDB98A, 0, code=BOARDS)
for y in (.15, .59, 1.03, 1.47): m.box((0, y - .014, .0), (1.45, .028, .47), PINE, .004, code=BOARDS); m.box((0, y - .022, .238), (1.45, .055, .012), TEAL, .003, rough=.5)
m.box((0, .06, .19), (1.45, .11, .02), DARKWOOD, .003); m.box((0, 1.925, 0), (1.496, .05, .49), TEAL, .01, rough=.5)

m = model('fridge')
m.box((0, 1.05, -.47), (1.5, 2.1, .06), WHITE, .01, rough=.35)
for x in (-.72, .72): m.box((x, 1.05, -.08), (.06, 2.1, .84), WHITE, .012, rough=.35)
m.box((0, .10, -.08), (1.42, .2, .84), CHAR, .01, rough=.5); m.box((0, 2.0, -.08), (1.44, .2, .84), WHITE, .012, rough=.35)
m.box((0, 2.0, .345), (1.38, .13, .012), 0x6FB7D6, .004, emis=.35)
for y in (.24, .66, 1.08, 1.50): m.box((0, y - .008, -.09), (1.38, .014, .60), 0xDCE6EA, .003, rough=.25, metal=.3)
for x in (-.685, .685): m.box((x, 1.05, .27), (.012, 1.66, .02), 0xF6FCFF, 0, emis=.9)
for x in (-.69, 0, .69): m.box((x, 1.05, .345), (.045, 1.72, .03), STEEL, .006, rough=.3, metal=.8)
for x in (-.05, .05): m.box((x, 1.05, .385), (.018, .5, .03), CHAR, .006)
model('fridge_glass', ao=0).box((0, 1.05, .345), (1.36, 1.68, .008), 0xBFE3EE, 0, rough=.05)

m = model('produce')
for x in (-.72, .72): m.prism([(-.48, 0), (.42, 0), (.42, .50), (-.48, .98)], x - .02, x + .02, PINE, .004, xf=ry(-math.pi / 2) @ Matrix.Diagonal((1, 1, 1, 1)), code=BOARDS)
for (y, z) in ((.42, .16), (.74, -.26)):
    r = Matrix.Translation(Vector((0, y, z))) @ rx(.22)
    for k in range(3):
        cx = (k - 1) * .48; q = lambda x, yy, zz: r @ Vector((x, yy, zz))
        m.box(q(cx, -.012, 0), (.46, .02, .41), OAK, .003, rot=rx(.22), code=BOARDS)
        for zz in (-.205, .205): m.box(q(cx, .045, zz), (.465, .11, .016), OAK, .003, rot=rx(.22), code=BOARDS)
        for xx in (-.232, .232): m.box(q(cx + xx, .045, 0), (.014, .11, .41), OAK, .003, rot=rx(.22), code=BOARDS)
m.box((0, .2, .39), (1.44, .34, .03), TEAL, .006, rough=.6); m.box((0, 1.05, -.48), (1.46, .2, .03), TEAL, .006, rough=.6)
for k in range(9): m.box((-.64 + k * .16, .94, -.462), (.08, .05, .008), CREAM, .002)

m = model('freezer')
m.box((0, .19, 0), (1.94, .36, .80), 0x2C6F8E, .02, rough=.4)
for z in (-.40, .40): m.box((0, .61, z), (1.98, .5, .05), WHITE, .015, rough=.35)
for x in (-.965, .965): m.box((x, .61, 0), (.05, .5, .80), WHITE, .015, rough=.35)
m.box((0, .385, 0), (1.9, .03, .78), 0xE8F3F7, 0, rough=.5)
for x in (-.31, .31): m.box((x, .56, 0), (.012, .34, .74), 0xCBDDE4, 0, rough=.3, metal=.3)
m.box((0, .88, -.41), (1.98, .04, .03), STEEL, .008, rough=.3, metal=.8); m.box((0, .88, .41), (1.98, .04, .03), STEEL, .008, rough=.3, metal=.8)
for k in range(5): m.lathe((-.7 + k * .35, .62, .427), [(0, 0), (.05, 0), (.05, .004), (0, .004)], 0x8FD0E6, 6, rot=rx(math.pi / 2))
model('freezer_glass', ao=0).box((0, .885, 0), (1.9, .01, .78), 0xCBEAF4, 0, rough=.05)

m = model('rack')
for x in (-.98, .98):
    for z in (-.23, .23): m.box((x, .925, z), (.04, 1.85, .04), 0x3B5168, .004, rough=.45, metal=.5)
for y in (.12, .68, 1.24):
    m.box((0, y - .015, 0), (1.94, .025, .47), OAK, .003, code=BOARDS)
    for z in (-.235, .235): m.box((0, y - .03, z), (1.98, .05, .015), CORAL, .003, rough=.5)
for s in (-1, 1): m.box((0, .95, -.235), (2.2, .02, .008), 0x3B5168, 0, rot=rz(s * .62), metal=.5)

m = model('till')
m.box((0, .44, .35), (2.46, .84, .64), 0xE9DCC2, .02, code=BOARDS); m.box((0, .05, .35), (2.40, .1, .60), CHAR, 0)
m.box((0, .885, .35), (2.5, .05, .70), DARKWOOD, .012, code=BOARDS)
m.box((-.58, .912, .35), (1.16, .012, .46), 0x23262B, .004, rough=.85); m.cyl((.0, .905, .35), .016, .46, STEEL, 10, axis='z', metal=.8, rough=.3)
m.box((.18, .914, .33), (.26, .012, .30), 0x14181C, .003, rough=.08); m.box((.18, .921, .33), (.012, .002, .24), 0xD83A3A, 0, emis=.6); m.box((.18, .921, .33), (.20, .002, .012), 0xD83A3A, 0, emis=.6)
m.box((.78, .915, .38), (.8, .015, .5), STEEL, .004, rough=.35, metal=.7)
m.cyl((.42, 1.0, .06), .02, .2, CHAR, 10); m.box((.42, 1.16, .05), (.36, .25, .03), CHAR, .012, rot=rx(-.2)); m.box((.42, 1.157, .033), (.33, .22, .004), 0x9FD8D2, 0, rot=rx(-.2), code=SCREEN, emis=.8)
m.box((.42, .945, .08), (.40, .08, .20), CHAR, .012)
m.box((-.22, .95, .62), (.09, .035, .14), CHAR, .012, rot=rx(.35)); m.box((-.22, .972, .60), (.07, .004, .05), 0xA8E0C0, 0, rot=rx(.35), emis=.6)
m.cyl((1.16, 1.25, .08), .018, .72, STEEL, 10, metal=.8, rough=.3); m.box((1.16, 1.62, .08), (.2, .2, .05), TEAL, .02, rough=.5)
for k in range(4): m.box((-1.0 + k * .62, .45, .675), (.5, .5, .012), TEAL if k % 2 else CORAL, .01, rough=.6)

m = model('selfco')
m.box((0, .44, -.15), (.92, .86, .56), 0xE9DCC2, .03, code=BOARDS); m.box((0, .04, -.15), (.86, .08, .52), CHAR, 0); m.box((0, .885, -.15), (.96, .04, .60), DARKWOOD, .012)
m.box((-.18, .91, -.05), (.34, .012, .30), 0x14181C, .003, rough=.08); m.box((-.18, .917, -.05), (.2, .002, .012), 0xD83A3A, 0, emis=.6)
m.box((.28, .915, -.12), (.32, .015, .44), STEEL, .004, rough=.35, metal=.7)
m.box((-.18, 1.08, -.36), (.08, .4, .06), CHAR, .01); m.box((-.18, 1.29, -.31), (.42, .32, .04), CHAR, .016, rot=rx(-.18)); m.box((-.18, 1.292, -.286), (.38, .27, .006), 0x9FD8D2, 0, rot=rx(-.18), code=SCREEN, emis=.8)
m.box((.12, .97, .08), (.08, .1, .05), CHAR, .012, rot=rx(-.4)); m.cyl((.40, 1.18, -.36), .014, .6, STEEL, 8, metal=.8)

m = model('desk')
m.box((0, .735, -.1), (1.46, .035, .68), OAK, .008, code=BOARDS)
for x in (-.69, .69): m.box((x, .36, -.1), (.04, .72, .62), DARKWOOD, .006, code=BOARDS)
m.box((.42, .5, -.1), (.46, .42, .56), DARKWOOD, .008, code=BOARDS); [m.box((.42, y, .185), (.40, .16, .015), OAK, .006, code=BOARDS) for y in (.40, .60)]; [m.cyl((.42, y, .205), .014, .03, BRASS, 8, axis='z', metal=.9, rough=.3) for y in (.40, .60)]
m.box((-.1, .77, -.28), (.24, .02, .16), CHAR, .008); m.box((-.1, .86, -.31), (.05, .18, .03), CHAR, .006); m.box((-.1, 1.07, -.28), (.66, .42, .035), CHAR, .014); m.box((-.1, 1.075, -.261), (.61, .37, .004), 0xF1E6D0, 0, code=SCREEN, emis=.9)
m.box((-.1, .762, .02), (.44, .02, .15), WHITE, .006); [m.box((-.1, .776, -.03 + r * .042), (.40, .008, .03), 0xD5CDBC, .002) for r in range(3)]; m.ball((.2, .765, .03), (.032, .018, .05), WHITE, 10, 6)
m.lathe((.56, .752, -.26), [(0, 0), (.036, 0), (.042, .1), (.036, .1), (.034, .02), (0, .02)], CORAL, 12)

m = model('palm')
m.lathe((0, 0, 0), [(0, 0), (.13, 0), (.19, .30), (.20, .34), (.17, .34), (.16, .30), (0, .30)], CORAL, 16, rough=.8); m.tube([(0, .28, 0), (.02, .6, .01), (0, .82, 0)], [.03, .022, .018], DARKWOOD, 7)
g = random.Random(5)
for k in range(11):
    a = k * 2.4; l = g.uniform(.34, .5); up = g.uniform(.2, .55); pts = [(math.sin(a) * l * t, .8 + up * math.sin(t * 2.2) - .1 * t * t, math.cos(a) * l * t) for t in (0, .25, .5, .75, 1)]
    m.tube(pts, [(.012, .008), (.045, .006), (.055, .006), (.04, .005), (.004, .003)], 0x4E9A57 if k % 2 else 0x6CB565, 6, rough=.6)

m = model('bin')
m.lathe((0, 0, 0), [(0, 0), (.15, 0), (.20, .72), (.215, .74), (.215, .78), (.18, .78), (.17, .70), (.13, .04), (0, .04)], 0x5E7C8C, 18, rough=.5); m.lathe((0, 0, 0), [(.172, .36), (.177, .36), (.183, .46), (.178, .46)], CREAM, 18)

m = model('tank')
m.box((0, .33, 0), (1.46, .66, .46), DARKWOOD, .012, code=BOARDS); m.box((-.36, .33, .235), (.66, .52, .01), OAK, .01, code=BOARDS); m.box((.36, .33, .235), (.66, .52, .01), OAK, .01, code=BOARDS)
m.box((0, 1.42, 0), (1.48, .06, .48), NAVY, .01); m.box((0, 1.385, 0), (1.3, .01, .3), 0xF3FBFF, 0, emis=1.); m.box((0, .70, 0), (1.42, .08, .42), 0xE6CF9F, .01, rough=.95); m.box((0, 1.02, -.21), (1.42, .72, .01), 0x3E8FA8, 0, emis=.25)
for x, h, c in ((-.5, .34, 0x4E9A57), (-.42, .44, 0x6CB565), (.46, .4, 0x4E9A57), (.54, .28, CORAL)): m.tube([(x, .72, -.08), (x + .03, .72 + h * .5, -.06), (x - .01, .72 + h, -.09)], [(.03, .008), (.035, .008), (.006, .004)], c, 6)
m.ball((-.1, .76, -.1), (.12, .07, .08), 0x8C9298, 9, 6, rough=.9); m.ball((.2, .75, -.12), (.08, .05, .06), 0x777D84, 9, 6, rough=.9)
m = model('crab', ao=.1, ground=False)
m.ball((0, .06, 0), (.085, .045, .06), CORAL, 12, 8, rough=.4)
for s in (-1, 1):
    m.tube([(s * .07, .06, .03), (s * .13, .09, .06), (s * .12, .12, .10)], [.016, .014, .012], CORAL, 6); m.ball((s * .115, .135, .115), (.03, .024, .034), 0xF08B72, 8, 6)
    for k in range(3): m.tube([(s * .07, .05, -.03 + k * .025), (s * .12, .075, -.05 + k * .035), (s * .145, 0, -.055 + k * .04)], [.01, .009, .005], 0xD25F48, 5)
    m.tube([(s * .025, .09, .045), (s * .028, .125, .055)], [.006, .006], CORAL, 5); m.ball((s * .028, .132, .057), .013, 0x16181C, 8, 6, rough=.1)
model('tank_glass', ao=0).box((0, 1.03, 0), (1.44, .72, .44), 0x9FD9E6, .004, rough=.04)

m = model('lantern')
m.lathe((0, 0, 0), [(0, 0), (.15, 0), (.15, .03), (.03, .06), (.018, .1), (.018, 1.25), (.05, 1.27), (.1, 1.29), (.1, 1.31), (0, 1.31)], BRASS, 16, rough=.28, metal=.9)
m.lathe((0, 0, 0), [(.075, 1.31), (.085, 1.36), (.085, 1.50), (.075, 1.54)], 0xFFE2A8, 12, code=SHOPLAMP, emis=1.); m.lathe((0, 0, 0), [(.11, 1.53), (.06, 1.62), (.02, 1.64), (0, 1.64)], BRASS, 16, rough=.28, metal=.9)
for k in range(4): a = k * math.pi / 2 + .78; m.tube([(math.sin(a) * .095, 1.31, math.cos(a) * .095), (math.sin(a) * .095, 1.54, math.cos(a) * .095)], .006, BRASS, 6, metal=.9)
m.tube([(-.035, 1.64, 0), (-.03, 1.69, 0), (.03, 1.69, 0), (.035, 1.64, 0)], .006, BRASS, 6, metal=.9)

m = model('pendant', ao=0); m.cyl((0, .28, 0), .006, .5, CHAR, 6); m.lathe((0, 0, 0), [(.19, 0), (.17, .06), (.08, .12), (.03, .17), (0, .17)], TEAL, 20, rough=.4); m.lathe((0, 0, 0), [(0, .0), (.06, .005), (.085, .03), (.06, .06), (0, .07)], 0xFFF1CF, 14, code=SHOPLAMP, emis=1.)
m = model('tag', ao=0); m.box((0, 0, 0), (.13, .055, .006), CREAM, .002, rough=.5); m.box((0, .023, .0005), (.13, .009, .0062), CORAL, 0, rough=.5)
m = model('switch', ao=0); m.box((0, 0, 0), (.10, .13, .02), WHITE, .006, rough=.3); m.box((0, .01, .014), (.045, .07, .014), BRASS, .005, rot=rx(.2), metal=.7)
m = model('litter0', ao=0); m.box((0, .012, 0), (.15, .012, .10), CORAL, .003, rot=ry(.5) @ rz(.12)); m.box((.04, .02, .03), (.07, .01, .06), CREAM, .003, rot=rz(-.3))
m = model('litter1', ao=0); m.ball((0, .035, 0), (.05, .035, .045), CREAM, 7, 5, sharp=10)
m = model('litter2', ao=0); m.lathe((0, .002, 0), [(0, 0), (.13, 0), (.15, .004), (0, .007)], 0x7FA9B8, 14, rough=.05, squash=.7); m.lathe((.12, .002, .1), [(0, 0), (.05, 0), (.05, .004), (0, .005)], 0x7FA9B8, 10, rough=.05)
m = model('bag', ao=.2, ground=False)
for x in (-.135, .135): m.box((x, -.17, 0), (.006, .34, .15), 0xD2A56D, 0, rough=.95)
for z in (-.075, .075): m.box((0, -.17, z), (.27, .34, .006), 0xDDB27C, 0, rough=.95)
m.box((0, -.335, 0), (.27, .01, .15), 0xD2A56D, 0); m.box((0, -.17, .0795), (.15, .13, .002), TEAL, .02); [m.tube([(-.05, 0, z), (-.04, .07, z), (.04, .07, z), (.05, 0, z)], .005, OAK, 5) for z in (-.07, .07)]

# ------------------------------------------------------------------ people: one skinned body, swappable tops
PEL, CHE, HEA, ULA, FLA, URA, FRA, TL, SL, FL, TR, SR, FR = range(13)
def blend(a, b, t): t = max(0., min(1., t)); return ((a, b), (1 - t, t))
def body(name, heavy):
    m = model(name, ao=.22, ground=False); w = 1.16 if heavy else 1.
    torso = lambda p: blend(PEL, CHE, (p.y - .92) / .16)
    m.loft([(.86, .135 * w, .10 * w, 0, 0), (.93, .155 * w, .115 * w, 0, .0), (1.04, .150 * w, .115 * w, 0, .008), (1.16, .165 * w, .118 * w, 0, .008), (1.28, .185 * w, .115 * w, 0, 0), (1.36, .175 * w, .10, 0, -.004), (1.41, .10, .075, 0, -.006), (1.425, .062, .06, 0, -.004)], WHITE, 18, code=SHIRT, rough=.9, bone=torso)
    m.loft([(.80, .142 * w, .105 * w, 0, 0), (.87, .150 * w, .112 * w, 0, 0), (.945, .160 * w, .119 * w, 0, 0)], WHITE, 18, code=TROUSERS, rough=.9, bone=lambda p: ((PEL, 0), (1, 0)))
    m.lathe((0, 0, 0), [(.161 * w, .925), (.165 * w, .93), (.165 * w, .955), (.158 * w, .96)], DARKWOOD, 18, squash=.75, rough=.6)
    m.tube([(0, 1.39, -.004), (0, 1.47, .004)], [.052, .047], WHITE, 10, code=SKIN, bone=lambda p: blend(CHE, HEA, (p.y - 1.40) / .06), rough=.6)
    for s, U, F, T, S, O in ((1, ULA, FLA, TL, SL, FL), (-1, URA, FRA, TR, SR, FR)):
        arm = lambda p, U=U, F=F: blend(U, F, (1.13 - p.y) / .07) if p.y < 1.2 else blend(CHE, U, (abs(p.x) - .14 * w) / .05)
        sx = .195 * w
        m.tube([(s * (sx - .05), 1.355, 0), (s * sx, 1.345, 0), (s * (sx + .018), 1.29, 0), (s * (sx + .026), 1.20, 0), (s * (sx + .03), 1.13, 0), (s * (sx + .032), 1.06, .002), (s * (sx + .034), .93, .006)], [.05, .062, .061, .054, .049, .046, .040], WHITE, 11, code=SHIRT, bone=arm, rough=.9)
        m.tube([(s * (sx + .034), .94, .006), (s * (sx + .034), .90, .008)], [.030, .029], WHITE, 9, code=SKIN, bone=lambda p, F=F: ((F, 0), (1, 0)), rough=.6)
        m.ball((s * (sx + .034), .855, .012), (.030, .056, .042), WHITE, 10, 8, code=SKIN, bone=lambda p, F=F: ((F, 0), (1, 0)), rough=.6); m.tube([(s * (sx + .024), .88, .035), (s * (sx + .016), .84, .058)], [.014, .011], WHITE, 6, code=SKIN, bone=lambda p, F=F: ((F, 0), (1, 0)), rough=.6)
        lx = .088 * w
        leg = lambda p, T=T, S=S: blend(T, S, (.54 - p.y) / .10) if p.y < .7 else blend(PEL, T, (.90 - p.y) / .12)
        m.tube([(s * lx * .9, .90, 0), (s * lx, .82, 0), (s * lx, .68, .004), (s * lx, .54, .004), (s * lx, .49, .004), (s * lx, .44, 0), (s * lx, .28, -.006), (s * lx, .085, 0)], [.080 * w, .086 * w, .076 * w, .063, .060, .058, .056, .052], WHITE, 12, code=TROUSERS, bone=leg, rough=.9)
        foot = lambda p, O=O: ((O, 0), (1, 0))
        m.loft([(.0, .047, .118, s * lx, .038), (.025, .050, .122, s * lx, .038), (.055, .046, .10, s * lx, .022), (.10, .038, .055, s * lx, -.008)], 0x4A3B32, 14, power=2.6, bone=foot, rough=.55); m.loft([(-.004, .050, .124, s * lx, .038), (.012, .052, .126, s * lx, .038)], CREAM, 14, power=2.6, bone=foot)
    return m
body('ch_body', False); body('ch_body_wide', True)
H = dict(bone=lambda p: ((HEA, 0), (1, 0)))
m = model('ch_head', ao=.12, ground=False)
m.loft([(1.445, .055, .062, 0, .022), (1.462, .078, .086, 0, .018), (1.50, .096, .106, 0, .010), (1.56, .106, .114, 0, .004), (1.62, .107, .113, 0, .0), (1.675, .094, .100, 0, -.004), (1.71, .064, .070, 0, -.006), (1.725, .025, .03, 0, -.006)], WHITE, 20, power=2.25, code=SKIN, rough=.55, **H)
m.ball((0, 1.555, .118), (.018, .026, .022), WHITE, 10, 7, code=SKIN, rough=.55, **H)
for s in (-1, 1):
    m.ball((s * .106, 1.565, -.002), (.014, .030, .022), WHITE, 8, 7, code=SKIN, rough=.55, **H); m.ball((s * .040, 1.585, .1065), (.0115, .0165, .008), 0x1B1D22, 9, 7, rough=.12, **H); m.ball((s * .036, 1.591, .1135), .0033, WHITE, 5, 4, emis=.5, **H)
    m.tube([(s * .022, 1.618, .112), (s * .040, 1.625, .108), (s * .060, 1.617, .098)], [.0045, .0055, .0035], WHITE, 6, code=HAIR, **H)
m.tube([(-.026, 1.512, .1045), (-.012, 1.505, .1095), (.012, 1.505, .1095), (.026, 1.512, .1045)], [.0022, .0042, .0042, .0022], 0x9A4B42, 6, **H)
def cap(m, lo, top=1.745, grow=1.09, back=0., code=HAIR, color=WHITE, **k):
    m.loft([(lo, .104 * grow, .100 * grow, 0, -.022 - back), (1.60, .108 * grow, .108 * grow, 0, -.016 - back * .7), (1.655, .102 * grow, .108 * grow, 0, -.008), (1.70, .082 * grow, .088 * grow, 0, -.008), (top - .012, .048 * grow, .052 * grow, 0, -.01), (top, .015, .018, 0, -.01)], color, 18, code=code, rough=.85, **H, **k)
m = model('hair_short', ao=0); cap(m, 1.56); m.loft([(1.655, .088, .045, .0, .066), (1.69, .085, .055, .012, .06), (1.725, .060, .045, .015, .035)], WHITE, 14, code=HAIR, rough=.85, **H)
m = model('hair_bun', ao=0); cap(m, 1.52); m.ball((0, 1.755, -.055), (.052, .046, .052), WHITE, 10, 8, code=HAIR, rough=.85, **H); m.loft([(1.66, .09, .035, 0, .075), (1.70, .07, .05, 0, .05)], WHITE, 14, code=HAIR, **H)
m = model('hair_bob', ao=0); cap(m, 1.44, back=.012, grow=1.13); [m.loft([(1.44, .022, .055, s * .108, .01), (1.53, .024, .070, s * .112, .015), (1.64, .02, .07, s * .096, .02)], WHITE, 10, code=HAIR, **H) for s in (-1, 1)]; m.loft([(1.648, .09, .025, 0, .088), (1.70, .075, .05, 0, .055)], WHITE, 14, code=HAIR, **H)
m = model('hair_curly', ao=.08, ground=False); g = random.Random(3); cap(m, 1.56)
for k in range(30): a, e = g.uniform(0, 6.28), g.uniform(.1, 1.5); d = Vector((math.cos(e) * math.sin(a), math.sin(e), math.cos(e) * math.cos(a))); m.ball((d.x * .108, 1.625 + d.y * .11, d.z * .112 - .012) if d.z < .75 or d.y > .5 else (0, 1.72, 0), g.uniform(.028, .040), WHITE, 7, 5, code=HAIR, rough=.9, **H)
m = model('hair_beanie', ao=0); cap(m, 1.63, top=1.79, grow=1.13, code=TINT); m.lathe((0, 0, -.008), [(.112, 1.615), (.124, 1.62), (.126, 1.655), (.116, 1.665)], WHITE, 18, code=TINT, squash=1.02, rough=.95, **H); m.ball((0, 1.80, -.01), .026, CREAM, 8, 6, **H); m.loft([(1.53, .100, .05, 0, -.062), (1.62, .108, .06, 0, -.055)], WHITE, 14, code=HAIR, **H)
m = model('hair_sunhat', ao=0); m.lathe((0, 0, -.008), [(.108, 1.66), (.215, 1.635), (.22, 1.642), (.118, 1.675), (.112, 1.73), (.085, 1.765), (0, 1.775)], 0xE8CE93, 22, rough=.9, **H); m.lathe((0, 0, -.008), [(.119, 1.672), (.1195, 1.70), (.115, 1.70)], WHITE, 22, code=TINT, **H); m.loft([(1.47, .098, .05, 0, -.062), (1.65, .108, .075, 0, -.040)], WHITE, 14, code=HAIR, **H)
m = model('beard', ao=0); m.loft([(1.425, .038, .035, 0, .055), (1.455, .075, .070, 0, .036), (1.50, .099, .088, 0, .026), (1.535, .106, .06, 0, .02)], WHITE, 18, code=HAIR, rough=.9, **H)
m = model('glasses', ao=0)
for s in (-1, 1): m.tube([(s * .040 + math.sin(a / 12 * 6.283) * .026, 1.585 + math.cos(a / 12 * 6.283) * .024, .121) for a in range(13)], .0032, NAVY, 5, cap=False, **H); m.tube([(s * .066, 1.588, .119), (s * .110, 1.585, .0)], .003, NAVY, 5, **H)
m.tube([(-.014, 1.588, .122), (.014, 1.588, .122)], .003, NAVY, 5, **H)
m = model('apron', ao=0)
wrap = lambda y: blend(PEL, CHE, (y.y - .92) / .16)
bm = __import__('bmesh').new(); ys = [.62, .72, .82, .92, 1.0, 1.08, 1.16, 1.24, 1.30]; pr = []
for y in ys:
    hw = 1.25 if y < 1.05 else .62; r = []
    for k in range(9): a = (k / 8 - .5) * 2 * hw; r.append(bm.verts.new((math.sin(a) * .185, y, math.cos(a) * .142 + (.012 if y < .92 else 0))))
    pr.append(r)
for a, b in zip(pr, pr[1:]):
    for k in range(8): bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
__import__('bmesh').ops.solidify(bm, geom=list(bm.faces), thickness=.008); m.add(bm, WHITE, code=TINT, rough=.9, sharp=60, bone=wrap)
m.box((0, .84, .163), (.16, .09, .006), CREAM, .01, bone=wrap); [m.tube([(s * .085, 1.30, .115), (s * .075, 1.40, .06), (s * .05, 1.43, -.03)], .008, CREAM, 5, bone=lambda p: ((CHE, 0), (1, 0))) for s in (-1, 1)]
m = model('skirt', ao=0); m.lathe((0, 0, 0), [(.235, .52), (.225, .60), (.195, .75), (.170, .88), (.160, .965)], WHITE, 22, code=TROUSERS, squash=.80, rough=.9, bone=lambda p: blend(PEL, TL if p.x > 0 else TR, min(.55, (.86 - p.y) * 2) * min(1, abs(p.x) / .06)))
m = model('scarf', ao=0); m.lathe((0, 0, 0), [(.075, 1.385), (.092, 1.395), (.096, 1.42), (.080, 1.445), (.066, 1.445)], WHITE, 16, code=TINT, rough=.95, bone=lambda p: ((CHE, 0), (1, 0))); m.box((.045, 1.31, .108), (.055, .17, .02), WHITE, .008, rot=rx(-.1), code=TINT, bone=lambda p: ((CHE, 0), (1, 0)))
m = model('basket', ao=.2, ground=False)
m.box((0, -.30, 0), (.30, .015, .20), MUSTARD, .004)
for z in (-.105, .105): [m.box((0, -.27 + k * .045, z), (.33, .02, .008), MUSTARD, .003) for k in range(4)]
for x in (-.165, .165): [m.box((x, -.27 + k * .045, 0), (.008, .02, .21), MUSTARD, .003) for k in range(4)]; [m.box((x, -.20, z), (.012, .19, .012), OAK, .003) for z in (-.1, .1)]
m.tube([(-.16, -.11, 0), (-.13, -.02, 0), (0, .02, 0), (.13, -.02, 0), (.16, -.11, 0)], .009, OAK, 6)

# ------------------------------------------------------------------ the Hermit, a three-wheeled carrier
m = model('truck', ao=.5)
m.box((0, .56, -.75), (1.36, .08, 1.78), DARKWOOD, .01, code=BOARDS); m.box((0, .44, -.3), (.8, .16, 2.4), CHAR, .02)
for x in (-.68, .68): [m.box((x, .72 + k * .15, -.75), (.03, .10, 1.78), OAK, .008, code=BOARDS) for k in range(3)]; [m.box((x * .985, .86, z), (.05, .52, .05), TEAL, .008) for z in (-1.58, -.75, .08)]
[m.box((0, .72 + k * .15, .12), (1.34, .10, .03), OAK, .008, code=BOARDS) for k in range(3)]; m.box((0, .68, -1.63), (1.36, .22, .035), TEAL, .01, rough=.35)
m.loft([(.42, .52, .60, 0, .80), (.50, .60, .68, 0, .80), (.80, .63, .70, 0, .80), (.98, .62, .67, 0, .78)], TEAL, 28, power=4.5, rough=.28); m.loft([(.80, .634, .704, 0, .80), (.90, .632, .694, 0, .79)], CREAM, 28, power=4.5, rough=.28)
for x in (-.55, .55): m.tube([(x, .96, 1.36), (x * .93, 1.72, 1.10)], .032, TEAL, 8, rough=.3); m.tube([(x, .96, .20), (x * .96, 1.72, .22)], .034, TEAL, 8, rough=.3)
m.loft([(1.70, .58, .52, 0, .66), (1.76, .60, .55, 0, .66), (1.82, .53, .48, 0, .65), (1.845, .3, .28, 0, .64)], CREAM, 28, power=4.2, rough=.35)
m.box((0, .80, .42), (.96, .12, .38), CORAL, .04, rough=.8); m.box((0, 1.10, .24), (.96, .5, .09), CORAL, .04, rough=.8); m.box((0, 1.02, 1.20), (1.0, .14, .22), CHAR, .04)
for s in (-1, 1):
    m.lathe((s * .36, .72, 1.44), [(0, 0), (.095, 0), (.105, .02), (.095, .05), (0, .06)], CREAM, 18, rot=rx(math.pi / 2), code=NIGHTLAMP, rough=.2); m.lathe((s * .36, .72, 1.425), [(.095, 0), (.12, .01), (.115, .045), (.098, .05)], STEEL, 18, rot=rx(math.pi / 2), metal=.9, rough=.2)
    m.box((s * .52, .60, -1.655), (.12, .09, .02), 0xD0362F, .01, emis=.35, rough=.3); m.box((s * .68, 1.16, 1.24), (.05, .14, .10), TEAL, .02); m.box((s * .56, .50, -1.0), (.30, .10, .66), TEAL, .04, rough=.3)
m.ball((0, .56, 1.18), (.26, .22, .34), TEAL, 16, 10, rough=.28); m.box((0, .64, -1.655), (.34, .11, .012), CREAM, .006); m.tube([(0, .52, 1.52), (.35, .52, 1.44), (.52, .52, 1.2)], .025, STEEL, 8, metal=.9, rough=.25); m.tube([(0, .52, 1.52), (-.35, .52, 1.44), (-.52, .52, 1.2)], .025, STEEL, 8, metal=.9, rough=.25)
m = model('truck_glass', ao=0); m.prism([(-.53, 0), (.53, 0), (.49, .72), (-.49, .72)], -.004, .004, 0xBFE0E6, xf=Matrix.Translation(Vector((0, .98, 1.345))) @ rx(-.33), rough=.04)
m = model('wheel', ao=0); m.lathe((0, 0, 0), [(.16, -.06), (.25, -.075), (.28, -.05), (.28, .05), (.25, .075), (.16, .06)], 0x24272B, 22, rot=rz(math.pi / 2), rough=.9); m.lathe((0, 0, 0), [(0, -.05), (.10, -.055), (.16, -.035), (.16, .035), (.10, .055), (0, .05)], CREAM, 18, rot=rz(math.pi / 2), rough=.4); m.lathe((0, 0, 0), [(0, -.07), (.045, -.065), (.045, .065), (0, .07)], STEEL, 12, rot=rz(math.pi / 2), metal=.9, rough=.25)
m = model('steering', ao=0); m.tube([(math.sin(a / 16 * math.tau) * .17, math.cos(a / 16 * math.tau) * .17, 0) for a in range(17)], .014, CHAR, 7, cap=False); m.tube([(-.16, 0, 0), (.16, 0, 0)], .011, CHAR, 6); m.tube([(0, -.16, 0), (0, 0, 0)], .011, CHAR, 6); m.ball((0, 0, .0), (.04, .04, .02), CORAL, 10, 6)

# ------------------------------------------------------------------ town
Model.min_bevel = .035  # small trim on houses reads fine with plain edges
glow = random.Random(7)  # each window gets its own number, which decides whether it is lit at night
def window(m, x, y, z, w, h, shutter=None, sill=True):
    m.box((x, y, z + .005), (w, h, .03), 0x36505F, 0, code=WINDOW, rough=.08, emis=glow.random())
    for dx in (-w / 2, 0, w / 2): m.box((x + dx, y, z), (.05, h + .05, .07), CREAM, .006)
    for dy in (-h / 2, h * .12, h / 2): m.box((x, y + dy, z), (w + .05, .05, .07), CREAM, .006)
    if sill: m.box((x, y - h / 2 - .06, z + .06), (w + .24, .06, .2), 0xD9CDB6, .01)
    if shutter is not None:
        for s in (-1, 1):
            m.box((x + s * (w * .75 + .06), y, z + .02), (w * .46, h + .04, .05), shutter, .01)
            for k in range(5): m.box((x + s * (w * .75 + .06), y - h * .38 + k * h * .19, z + .05), (w * .36, h * .1, .02), shutter, .004, rot=rx(.4))
def roof(m, w, d, y, rise, over=.35, cz=0.):
    a = math.atan2(rise, d / 2 + over); l = math.hypot(rise, d / 2 + over)
    for s in (-1, 1): m.box((0, y + rise / 2, cz + s * (d / 2 + over) / 2), (w + .3, .12, l), 0xC8694A, .02, rot=rx(s * a), code=TILES, rough=.85)
    m.box((0, y + rise + .04, cz), (w + .34, .14, .22), 0xB0573B, .04)
def door(m, x, z, c, w=1.):
    m.box((x, 1.12, z), (w + .24, 2.3, .06), CREAM, .01); m.box((x, 1.06, z + .03), (w, 2.1, .06), c, .012, code=BOARDS); m.box((x, 1.72, z + .065), (w * .55, .42, .02), 0x36505F, .004, code=WINDOW, rough=.08); m.ball((x + w * .36, 1.02, z + .09), .035, BRASS, 8, 6, metal=.9, rough=.25); m.box((x, .06, z + .2), (w + .4, .12, .4), 0xBFB5A3, .02, code=STONE)
def house(name, w, floors, shutter, seed, gable=False, shop=False, d=8.):
    m = model(name, ao=.9); g = random.Random(seed); fh = 2.9; h = floors * fh + .5; z = d / 2  # built with the front at +z, centre at the origin
    m.box((0, h / 2, 0), (w, h, d), WHITE, .03, code=PLASTER, rough=.95); m.box((0, .35, 0), (w + .08, .7, d + .08), 0xB9AE9B, .02, code=STONE, rough=.95)
    for s in (-1, 1): m.box((s * (w / 2 - .12), h / 2 + .3, z), (.3, h - .6, .09), CREAM, .01, code=STONE)
    n = max(2, int(w / 2.3)); xs = [(i - (n - 1) / 2) * (w / n) for i in range(n)]; di = g.randrange(n)
    for f in range(floors):
        y = f * fh + 1.75
        m.box((0, f * fh + fh + .12, z + .02), (w + .06, .12, .12), CREAM, .02) if f < floors - 1 else None
        for i, x in enumerate(xs):
            if f == 0 and i == di: door(m, x, z, shutter)
            elif f == 0 and shop: window(m, x, 1.5, z, min(1.9, w / n - .35), 1.5, None)
            else: window(m, x, y, z, .95, 1.35, shutter)
            if f > 0 and g.random() < .35:
                m.box((x, y - .80, z + .26), (1.3, .2, .3), OAK, .02, code=BOARDS); [m.ball((x - .5 + k * .2, y - .64, z + .26 + g.uniform(-.05, .05)), g.uniform(.08, .13), g.choice((CORAL, MUSTARD, 0xD36A9A, 0x5E9E57, 0x5E9E57)), 7, 5, rough=.9) for k in range(6)]
    if shop:
        r = Matrix.Translation(Vector((0, 2.72, z + .5))) @ rx(.45); m.box(r @ Vector((0, 0, 0)), (w * .86, .04, 1.15), WHITE, .006, rot=rx(.45), code=STRIPES, rough=.9)
    if gable:
        m.prism([(-w / 2, h), (w / 2, h), (0, h + w * .42)], -z + .02, z - .02, WHITE, code=PLASTER, rough=.95); a = math.atan2(w * .42, w / 2); l = math.hypot(w * .42, w / 2) + .4
        for s in (-1, 1): m.box((s * w / 4 * 1.06, h + w * .21 - .02, 0), (l, .12, d + .5), 0xC8694A, .02, rot=rz(-s * a), code=TILES, rough=.85)
        m.lathe((0, h + w * .16, z), [(0, 0), (.36, 0), (.36, .05), (0, .05)], CREAM, 18, rot=rx(math.pi / 2)); m.lathe((0, h + w * .16, z + .03), [(0, 0), (.28, 0), (.28, .04), (0, .04)], 0x36505F, 18, rot=rx(math.pi / 2), code=WINDOW)
    else: roof(m, w, d, h, 1.9)
    cx = g.choice((-1, 1)) * w * .3; m.box((cx, h + 1.6, -.8), (.6, 2.2, .6), 0xB9A58C, .02, code=STONE); m.box((cx, h + 2.75, -.8), (.76, .12, .76), CREAM, .02); [m.cyl((cx + q, h + 2.95, -.8), .09, .34, 0xC8694A, 10) for q in (-.15, .15)]
house('house_a', 7, 2, TEAL, 1); house('house_b', 6, 3, 0x3D5A9E, 2, gable=True); house('house_c', 8, 2, CORAL, 3, shop=True); house('house_d', 5.5, 3, 0x5E8A57, 4); house('house_e', 7.5, 3, 0x8A5A7A, 5, shop=True); house('house_f', 6.5, 2, MUSTARD, 6, gable=True)

m = model('shop_upper', ao=.9, ground=False)  # sits over the shop; x 0..18, front at z 0, y from 3.4
m.box((9, 6.55, 7), (18.0, 6.2, 14), WHITE, .03, code=PLASTER, rough=.95); m.box((9, 3.52, 7), (18.24, .22, 14.24), CREAM, .03, code=STONE)
FR = Matrix.Translation(Vector((9, 0, 0))) @ ry(math.pi)
tmp = Model('t'); [window(tmp, -7.5 + i * 2.5, y, 0, 1.0, 1.5, TEAL) for i in range(7) for y in (5.35, 8.05)]; tmp.box((0, 6.72, .02), (18.06, .14, .14), CREAM, .02); [tmp.box((s * 8.85, 6.6, .0), (.34, 6., .1), CREAM, .01, code=STONE) for s in (-1, 1)]
roof(tmp, 18, 14, 9.6, 2.7, cz=-7)
for v in tmp.v: v[0] = tuple(FR @ Vector(v[0])); v[1] = tuple(FR.to_3x3() @ Vector(v[1]))
o = len(m.v); m.v += tmp.v; m.i += [o + k for k in tmp.i]

Model.min_bevel = 0.
m = model('lamp'); m.lathe((0, 0, 0), [(0, 0), (.16, 0), (.16, .10), (.09, .16), (.06, .6), (.045, .7), (.04, 3.1), (.06, 3.14), (0, 3.16)], NAVY, 12, rough=.4, metal=.4); m.tube([(0, 3.1, 0), (0, 3.35, .1), (0, 3.42, .4), (0, 3.34, .58)], .025, NAVY, 7, metal=.4); m.lathe((0, 3.0, .58), [(.05, .34), (.17, .22), (.18, .18), (.15, .18)], NAVY, 12, metal=.4); m.lathe((0, 3.0, .58), [(0, .02), (.07, .04), (.12, .12), (.12, .20)], 0xFFE3AE, 12, code=NIGHTLAMP, rough=.3)
m = model('bench'); [m.box((0, .44, -.12 + k * .11), (1.7, .035, .09), OAK, .008, code=BOARDS) for k in range(4)]; [m.box((0, .62 + k * .13, -.23 - k * .03), (1.7, .10, .03), OAK, .008, code=BOARDS) for k in range(3)]; [(m.box((x, .22, .02), (.06, .44, .42), NAVY, .01), m.box((x, .68, -.25), (.06, .5, .05), NAVY, .01, rot=rx(-.2))) for x in (-.72, .72)]
m = model('bollard'); m.lathe((0, 0, 0), [(0, 0), (.17, 0), (.17, .08), (.12, .12), (.10, .42), (.17, .48), (.18, .56), (.12, .62), (0, .63)], NAVY, 14, rough=.5, metal=.5)
m = model('tree', ao=.8); m.tube([(0, 0, 0), (.06, 1.0, .03), (-.04, 1.9, 0), (.08, 2.7, .05)], [.16, .12, .10, .06], DARKWOOD, 8, rough=.95); g = random.Random(8)
for k in range(13): a, r = k * 2.4, .95 * math.sqrt(k / 13); m.ball((math.sin(a) * r, 2.75 + g.uniform(-.25, .75) - r * .25, math.cos(a) * r), (g.uniform(.5, .72),) * 3, g.choice((0x6D9B4E, 0x7FAD58, 0x5C8A47)), 9, 6, sharp=20, rough=.95)
m = model('cypress', ao=.8); m.cyl((0, .3, 0), .1, .6, DARKWOOD, 8); m.lathe((0, 0, 0), [(0, .4), (.5, .7), (.62, 1.5), (.55, 2.8), (.32, 4.2), (0, 5.2)], 0x4B7A4C, 10, sharp=20, rough=.95)
m = model('planter'); m.box((0, .22, 0), (1.3, .44, .45), OAK, .015, code=BOARDS); g = random.Random(9); [m.ball((g.uniform(-.55, .55), .5 + g.uniform(0, .14), g.uniform(-.14, .14)), g.uniform(.09, .16), g.choice((0x5E9E57, 0x6CB565, CORAL, MUSTARD, 0xB98AD0)), 7, 5, rough=.95) for _ in range(26)]
m = model('crate'); [m.box((0, .07 + k * .11, z), (.62, .09, .02), PINE, .006, code=BOARDS) for k in range(4) for z in (-.2, .2)]; [m.box((x, .07 + k * .11, 0), (.02, .09, .4), PINE, .006, code=BOARDS) for k in range(4) for x in (-.3, .3)]; m.box((0, .03, 0), (.6, .03, .4), OAK, 0); m.box((0, .25, 0), (.56, .3, .36), 0xA9C3CC, .03, rough=.3)
m = model('barrel'); m.lathe((0, 0, 0), [(0, 0), (.26, 0), (.33, .22), (.35, .42), (.33, .62), (.26, .84), (0, .82)], OAK, 16, code=BOARDS); [m.lathe((0, 0, 0), [(r, y - .025), (r + .012, y - .02), (r + .012, y + .02), (r, y + .025)], CHAR, 16, metal=.7) for r, y in ((.30, .12), (.345, .30), (.345, .54), (.30, .72))]
m = model('potstack', ao=.4); [m.lathe((x, y, z), [(.24, 0), (.26, .02), (.25, .22), (.14, .32), (.12, .32)], c, 12, sharp=20, rough=.95) for x, y, z, c in ((-.3, 0, 0, 0xC9A66B), (.28, 0, .05, 0xB48F56), (0, .3, 0, TEAL), (.75, 0, -.05, CORAL))]
m = model('skip'); m.box((0, .5, 0), (1.56, .9, .92), 0x3F7F6E, .03, rough=.6); m.box((0, 1.0, -.03), (1.6, .10, .98), 0x2F6456, .03, rot=rx(.06), rough=.6); [m.box((x, .5, .47), (.06, .84, .05), 0x2F6456, .01) for x in (-.6, -.2, .2, .6)]; [m.cyl((x, .06, z), .06, .06, CHAR, 10, axis='x') for x in (-.6, .6) for z in (-.3, .3)]
m = model('gull', ao=.15, ground=False); m.ball((0, .16, 0), (.065, .07, .15), WHITE, 12, 8); m.ball((0, .27, .11), .05, WHITE, 10, 8); m.tube([(0, .20, .08), (0, .27, .11)], [.045, .04], WHITE, 8); m.tube([(0, .262, .15), (0, .252, .205)], [.014, .004], MUSTARD, 6); [m.ball((s * .036, .285, .135), .008, CHAR, 6, 5) for s in (-1, 1)]; [m.ball((s * .058, .175, -.02), (.018, .05, .15), 0x9AA7B0, 9, 6, rot=rx(.15)) for s in (-1, 1)]; [m.tube([(s * .025, .1, 0), (s * .025, 0, .01)], .006, MUSTARD, 5) for s in (-1, 1)]
m = model('gull_wing', ao=0); m.prism([(0, -.06), (.30, -.04), (.62, .02), (.34, .07), (0, .08)], -.006, .006, 0xDDE3E6, xf=rx(math.pi / 2))
def boat(name, hull, sail):
    m = model(name, ao=.5, ground=False); n = 9; bm = __import__('bmesh').new(); rings = []
    for i in range(n + 1):
        t = i / n; z = -2.4 + t * 5; w = .95 * (1 - max(0, (t - .45) / .55) ** 2.2) ** .8 if t < .999 else .02; top = .62 + .38 * t * t; rings.append([bm.verts.new((x * w, y, z + (.25 * t if y > .3 else 0))) for x, y in ((-1, top), (-.88, .1), (-.45, -.32), (0, -.42), (.45, -.32), (.88, .1), (1, top))])
    for a, b in zip(rings, rings[1:]): [bm.faces.new((a[k], a[k + 1], b[k + 1], b[k])) for k in range(6)]
    bm.faces.new(rings[0]); [bm.faces.new((a[6], a[0], b[0], b[6])) for a, b in zip(rings, rings[1:])]
    m.add(bm, lambda p: CREAM if p.y > .55 else hull, rough=.45, sharp=30); m.box((0, .72, -.6), (1.3, .06, 2.4), OAK, .01, code=BOARDS)
    if sail: m.cyl((0, 3.2, .5), .05, 5.2, OAK, 8); m.prism([(0, 1.35), (2.1, 1.35), (0, 5.5)], -.012, .012, CREAM, xf=Matrix.Translation(Vector((0, 0, .42))) @ ry(math.pi / 2)); m.prism([(0, 1.1), (1.6, 1.1), (0, 4.7)], -.01, .01, sail, xf=Matrix.Translation(Vector((0, 0, .6))) @ ry(-math.pi / 2)); m.tube([(0, 1.3, .5), (0, 1.3, -1.7)], .035, OAK, 7)
    else: m.box((0, 1.4, -.7), (1.1, 1.3, 1.2), CREAM, .04); m.box((0, 2.1, -.65), (1.3, .1, 1.5), hull, .03); m.box((0, 1.65, -.095), (.9, .5, .02), 0x36505F, 0, code=WINDOW, rough=.08); [m.box((s * .555, 1.65, -.7), (.02, .5, .8), 0x36505F, 0, code=WINDOW, rough=.08) for s in (-1, 1)]; m.cyl((0, 2.8, -.9), .035, 1.4, CHAR, 7); m.potted = None
    [m.lathe((s * .98, .45, z), [(.10, -.05), (.17, -.05), (.17, .05), (.10, .05)], CORAL, 12, rot=rz(math.pi / 2)) for s in (-1, 1) for z in (-1.2, .3)]
boat('boat_sail', NAVY, CORAL); boat('boat_fish', 0xB8443A, None); boat('boat_teal', TEAL, MUSTARD)
m = model('buoy', ao=0); m.lathe((0, 0, 0), [(0, -.3), (.4, -.2), (.45, .1), (.18, .5), (.10, 1.1), (0, 1.15)], CORAL, 14, rough=.4); m.lathe((0, 0, 0), [(.30, .31), (.33, .27), (.24, .44), (.21, .45)], CREAM, 14); m.ball((0, 1.22, 0), .09, 0xFFE3AE, 8, 6, code=NIGHTLAMP)
m = model('lighthouse', ao=2.5); m.lathe((0, 0, 0), [(0, -3), (9, -3), (8, .2), (6.5, 1.3), (4.5, 2.0), (0, 2.2)], 0x8D8A80, 11, sharp=15, rough=.95)
for k in range(5): m.lathe((0, 2 + k * 3, 0), [(2.3 - k * .22, 0), (2.3 - (k + 1) * .22, 3)], CREAM if k % 2 == 0 else CORAL, 24, rough=.8)
m.lathe((0, 17, 0), [(1.2, 0), (1.9, .1), (1.9, .3), (0, .3)], NAVY, 24); m.lathe((0, 17.3, 0), [(.95, 0), (.95, 1.8)], 0xFFE9B8, 14, code=NIGHTLAMP, rough=.1); m.lathe((0, 19.1, 0), [(1.3, 0), (1.0, .5), (.3, 1.2), (.08, 1.3), (.08, 2.0), (0, 2.0)], CORAL, 20); [m.tube([(math.sin(a / 12 * math.tau) * 1.8, 17.3, math.cos(a / 12 * math.tau) * 1.8), (math.sin(a / 12 * math.tau) * 1.8, 18.1, math.cos(a / 12 * math.tau) * 1.8)], .04, NAVY, 5) for a in range(12)]; m.tube([(math.sin(a / 24 * math.tau) * 1.8, 18.1, math.cos(a / 24 * math.tau) * 1.8) for a in range(25)], .04, NAVY, 5, cap=False); m.box((5.2, 2.6, 0), (3, 2.6, 3), CREAM, .05); m.prism([(-1.8, 0), (1.8, 0), (0, 1.5)], -1.7, 1.7, 0xC8694A, xf=Matrix.Translation(Vector((5.2, 3.9, 0))), code=TILES)
m = model('depot', ao=1.2); m.box((0, 2.6, 0), (14, 5.2, 8), WHITE, .04, code=PLASTER, rough=.95); m.box((0, .35, 0), (14.1, .7, 8.1), 0xB9AE9B, .02, code=STONE); roof(m, 14, 8, 5.2, 1.8)
for x in (-4, 0, 4): m.box((x, 1.7, 4.0), (3.1, 3.4, .1), CREAM, .02); m.box((x, 1.6, 4.04), (2.7, 3.2, .1), TEAL, .02, code=BOARDS); [m.box((x + s * .68, 1.6, 4.1), (.1, 3.1, .03), 0x22756F, .006) for s in (-1, 1)]
m.box((0, 4.35, 4.06), (8, .9, .12), NAVY, .03); [m.box((x, .06, 5.1), (1.2, .1, 1.), OAK, .01, code=BOARDS) for x in (-5.4, 5.4)]
Model.min_bevel = .035
def hills(name, seed, w, d, h, c):
    m = model(name, ao=0); g = random.Random(seed); bm = __import__('bmesh').new(); nx, nz = 26, 9; b = [(g.uniform(0, 1), g.uniform(.3, .75), g.uniform(.08, .2), g.uniform(.5, 1)) for _ in range(7)]; vs = []
    for j in range(nz + 1):
        for i in range(nx + 1): u, v = i / nx, j / nz; y = max(q[3] * math.exp(-((u - q[0]) ** 2) / q[2] ** 2 / 2 - ((v - q[1]) ** 2) / .06) for q in b); edge = min(1, min(v, 1 - v) * 5, min(u, 1 - u) * 6); vs.append(bm.verts.new(((u - .5) * w + g.uniform(-2, 2), y * h * edge + g.uniform(0, .6) * edge - .5, (.5 - v) * d + g.uniform(-2, 2))))
    for j in range(nz):
        for i in range(nx): a = j * (nx + 1) + i; bm.faces.new((vs[a], vs[a + 1], vs[a + nx + 2], vs[a + nx + 1]))
    m.add(bm, lambda p: c if p.y < h * .5 else 0xA9B07A, code=GRASS, rough=1, sharp=12)
hills('hills', 3, 260, 90, 34, 0x86A862); hills('island', 5, 120, 40, 14, 0x7F9E68)
Model.min_bevel = 0.
m = model('broom', ao=0); m.cyl((0, .75, 0), .014, 1.2, OAK, 8); m.box((0, .14, 0), (.30, .05, .06), CORAL, .015); m.box((0, .06, 0), (.28, .13, .045), 0xE0C37E, .01, rough=1)
m = model('reader', ao=0); m.box((0, 0, 0), (.09, .16, .03), CHAR, .014); m.box((0, .035, .0155), (.07, .055, .003), 0xA8E0C0, 0, emis=.6); [m.box((-.022 + c * .022, -.012 - r * .02, .0155), (.016, .013, .004), CREAM, .002) for r in range(4) for c in range(3)]

# ------------------------------------------------------------------ the long Hermit, a four-wheel pickup (geometry in hermit_pickup.py)
# Appended after everything else, so every model above keeps exactly the bytes it had.
import hermit_pickup as hp
for name, part in (('pickup_body', hp.pickup_body), ('pickup_glass', hp.pickup_glass), ('pickup_head', hp.pickup_headlamps),
                   ('pickup_tail', hp.pickup_taillamps), ('pickup_wheel', hp.pickup_wheel), ('pickup_steering', hp.pickup_steering),
                   ('pickup_tailgate', hp.pickup_tailgate)):
    m = part(); m.name = name; models.append(m)

# ------------------------------------------------------------------ write
only = sys.argv[sys.argv.index('--') + 1:]; t0 = time.time()
for k in models: k.bake_ao()
with open(only[0], 'wb') as f:
    f.write(struct.pack('<4sII', b'SMK1', 48, len(models)))
    for k in models: f.write(k.pack())
print(f"MODELS {len(models)} tris {sum(len(k.i) for k in models) // 3} ao {time.time() - t0:.1f}s bytes {os.path.getsize(only[0])}")
big = sorted(models, key=lambda k: -len(k.i))[:12]; print(' '.join(f"{k.name}:{len(k.i) // 3}" for k in big))
