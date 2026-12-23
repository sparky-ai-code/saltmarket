"""Small modelling kit on top of Blender's bmesh. Works in game space: +y up, +z is the front of a model."""
import math, random, struct
import bmesh
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

# Surface codes, matched by assets/shaders. 255 is plain vertex colour.
SHIRT, TROUSERS, SKIN, HAIR, TINT = 1, 2, 3, 4, 5
LABEL, WINDOW, NIGHTLAMP, SHOPLAMP, SCREEN = 10, 11, 12, 13, 14
PLASTER, TILES, STONE, BOARDS = 20, 21, 22, 23
GRASS, STRIPES = 31, 32

def rgb(h): return ((h >> 16) & 255, (h >> 8) & 255, h & 255)
def V(*a): return Vector(a)

class Model:
    seg, min_bevel = 1, 0.  # lowered further for scenery
    def __init__(self, name, ao=.45, ground=True):
        self.name, self.ao, self.ground = name, ao, ground
        self.v, self.i, self.cache = [], [], {}

    def add(self, bm, color, code=255, rough=.7, metal=0., emis=0., sharp=38, uv=None, bone=None, xf=None):
        if xf is not None: bmesh.ops.transform(bm, matrix=xf, verts=bm.verts)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces) if len(bm.faces) > 1 else None
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.normal_update()
        cs = math.cos(math.radians(sharp)); c = rgb(color) if isinstance(color, int) else None
        part = len(self.v)
        for f in bm.faces:
            if f.calc_area() < 1e-10: continue
            for l in f.loops:
                n = V(0, 0, 0)
                for g in l.vert.link_faces:
                    if g.normal.dot(f.normal) >= cs: n += g.normal * g.calc_area()
                n = n.normalized() if n.length > 1e-9 else f.normal
                p = l.vert.co
                t = uv(p, f.normal) if uv else (0., 0.)
                col = c or rgb(color(p))
                b = bone(p) if bone else ((0, 0), (1., 0.))
                key = (part, tuple(round(x, 5) for x in p), tuple(round(x, 2) for x in n), tuple(round(x, 4) for x in t), col)
                k = self.cache.get(key)
                if k is None:
                    k = self.cache[key] = len(self.v)
                    self.v.append([tuple(p), tuple(n), t, (*col, code), [int(rough * 255), int(metal * 255), int(emis * 255), 255], b])
                self.i.append(k)
        bm.free()
        return self

    # ---- primitives ----
    def box(self, c, s, color, bevel=.008, rot=None, seg=None, **k):
        bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
        bmesh.ops.scale(bm, vec=V(*s), verts=bm.verts)
        bevel = min(bevel, min(s) * .45)
        if bevel > max(.0005, Model.min_bevel): bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=seg or Model.seg, affect='EDGES', profile=.5, clamp_overlap=True)
        m = Matrix.Translation(V(*c))
        if rot: m = m @ rot
        return self.add(bm, color, xf=m, **k)

    def cyl(self, c, r, h, color, seg=16, r2=None, axis='y', bevel=0, rot=None, **k):
        r2 = r if r2 is None else r2
        prof = [(0, -h / 2), (r - bevel, -h / 2), (r, -h / 2 + bevel), (r2, h / 2 - bevel), (r2 - bevel, h / 2), (0, h / 2)] if bevel else [(0, -h / 2), (r, -h / 2), (r2, h / 2), (0, h / 2)]
        m = {'y': Matrix(), 'x': Matrix.Rotation(-math.pi / 2, 4, 'Z'), 'z': Matrix.Rotation(math.pi / 2, 4, 'X')}[axis]
        return self.lathe(c, prof, color, seg, rot=(rot or Matrix()) @ m, **k)

    def lathe(self, c, prof, color, seg=16, rot=None, squash=1., **k):
        bm = bmesh.new(); rings = []
        for r, y in prof:
            if r <= 1e-6: rings.append([bm.verts.new((0, y, 0))])
            else: rings.append([bm.verts.new((math.sin(a / seg * math.tau) * r, y, math.cos(a / seg * math.tau) * r * squash)) for a in range(seg)])
        self._skin(bm, rings, seg)
        return self.add(bm, color, xf=Matrix.Translation(V(*c)) @ (rot or Matrix()), **k)

    @staticmethod
    def _skin(bm, rings, seg):
        for a, b in zip(rings, rings[1:]):
            for i in range(seg):
                j = (i + 1) % seg
                if len(a) == 1 and len(b) == 1: continue
                if len(a) == 1: bm.faces.new((a[0], b[j], b[i]))
                elif len(b) == 1: bm.faces.new((a[i], a[j], b[0]))
                else: bm.faces.new((a[i], a[j], b[j], b[i]))

    def ball(self, c, r, color, seg=14, rings=9, rot=None, **k):
        r = (r, r, r) if isinstance(r, (int, float)) else r
        bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=1)
        m = Matrix.Translation(V(*c)) @ (rot or Matrix()) @ Matrix.Diagonal((*r, 1)) @ Matrix.Rotation(-math.pi / 2, 4, 'X')
        return self.add(bm, color, xf=m, sharp=k.pop('sharp', 70), **k)

    def tube(self, pts, radii, color, seg=10, cap=True, **k):
        """Round tube through points. A radius may be a number or an (across, deep) pair."""
        bm = bmesh.new(); rings = []; pts = [V(*p) for p in pts]
        ref = V(0, 0, 1)
        for i, p in enumerate(pts):
            d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            if abs(d.dot(ref)) > .95: ref = V(1, 0, 0) if abs(d.x) < .9 else V(0, 1, 0)
            u = ref.cross(d).normalized(); w = d.cross(u); r = radii[i] if isinstance(radii, (list, tuple)) else radii
            ru, rw = r if isinstance(r, tuple) else (r, r)
            rings.append([bm.verts.new(p + u * math.sin(a / seg * math.tau) * ru + w * math.cos(a / seg * math.tau) * rw) for a in range(seg)])
        if cap: rings = [[bm.verts.new(pts[0])]] + rings + [[bm.verts.new(pts[-1])]]
        self._skin(bm, rings, seg)
        return self.add(bm, color, sharp=k.pop('sharp', 60), **k)

    def loft(self, rings, color, seg=20, power=2.4, **k):
        """Stack of rounded sections: (y, half width, half depth, centre x, centre z)."""
        bm = bmesh.new(); out = []
        for y, rx, rz, cx, cz in rings:
            def pt(a):
                s, c = math.sin(a), math.cos(a); e = 2 / power
                return (cx + math.copysign(abs(s) ** e, s) * rx, y, cz + math.copysign(abs(c) ** e, c) * rz)
            out.append([bm.verts.new(pt(i / seg * math.tau)) for i in range(seg)])
        out = [[bm.verts.new((rings[0][3], rings[0][0], rings[0][4]))]] + out + [[bm.verts.new((rings[-1][3], rings[-1][0], rings[-1][4]))]]
        self._skin(bm, out, seg)
        return self.add(bm, color, sharp=k.pop('sharp', 60), **k)

    def prism(self, pts, z0, z1, color, bevel=0, xf=None, **k):
        """Extrude an x,y outline from z0 to z1."""
        bm = bmesh.new(); a = [bm.verts.new((x, y, z0)) for x, y in pts]; b = [bm.verts.new((x, y, z1)) for x, y in pts]; n = len(pts)
        bm.faces.new(a[::-1]); bm.faces.new(b)
        for i in range(n): bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
        if bevel: bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=2, affect='EDGES', profile=.5, clamp_overlap=True)
        return self.add(bm, color, xf=xf, **k)

    # ---- finishing ----
    def bake_ao(self, rays=36):
        if not self.ao or not self.v: return
        pos = [Vector(v[0]) for v in self.v]; tris = [tuple(self.i[k:k + 3]) for k in range(0, len(self.i), 3)]
        if self.ground:
            y = min(p.y for p in pos) - .002; n = len(pos); R = 60
            pos = pos + [V(-R, y, -R), V(R, y, -R), V(R, y, R), V(-R, y, R)]; tris = tris + [(n, n + 2, n + 1), (n, n + 3, n + 2)]
        tree = BVHTree.FromPolygons(pos, tris); g = random.Random(1); dirs = []
        for k in range(rays):  # cosine-weighted spiral
            u = (k + .5) / rays; a = k * 2.39996; r = math.sqrt(u); dirs.append((r * math.cos(a), r * math.sin(a), math.sqrt(1 - u)))
        memo = {}
        for v in self.v:
            key = (tuple(round(x, 4) for x in v[0]), tuple(round(x, 1) for x in v[1]))
            if key not in memo:
                n = Vector(v[1]); t = n.orthogonal().normalized(); b = n.cross(t); o = Vector(v[0]) + n * .004; hit = 0.
                for x, y, z in dirs:
                    h = tree.ray_cast(o, t * x + b * y + n * z, self.ao)
                    if h[0] is not None: hit += 1 - (h[3] / self.ao) ** 2
                memo[key] = 1 - hit / rays
            v[4][3] = max(0, min(255, int(255 * (.18 + .82 * memo[key]))))

    def pack(self):
        out = bytearray(struct.pack('<32sII', self.name.encode(), len(self.v), len(self.i)))
        for p, n, t, c, m, (b, w) in self.v:
            out += struct.pack('<3f3f2f4B4B4B4B', *p, *n, *t, *c, *m, b[0], b[1], 0, 0, int(w[0] * 255), 255 - int(w[0] * 255), 0, 0)
        return bytes(out + struct.pack(f'<{len(self.i)}I', *self.i))
