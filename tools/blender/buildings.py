"""Gebouwen voor Big Giveaway City, gemodelleerd in Blender (headless, in CI).

    blender -b --factory-startup -P tools/blender/buildings.py -- data/models

Per gebouw één .glb met drie meshes: LOD0 (alles), LOD1 (platte ramen, geen kleine details), LOD2 (blok).
De voorgevel kijkt naar Blender -Y (in glTF/de engine: +Z). De onderkant ligt op 0, het midden op x = y = 0.
Materiaalnamen = namen uit tools/texgen (plus 'window' = glas met nep-kamer erachter).
UV's zijn in meters (vlakprojectie); de engine deelt door de herhaalmaat van het materiaal.
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Vector

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "data/models"


# ------------------------------------------------------------------ mesh-bouwer
class MB:
    """Verzamelt vlakken met een materiaal; maakt er aan het eind één Blender-object van."""

    def __init__(self):
        self.verts = []
        self.faces = []      # (indices, materiaal, smooth, uvs of None)
        self.mats = []
        self.win_id = 0

    def mat(self, name):
        if name not in self.mats:
            self.mats.append(name)
        return self.mats.index(name)

    def face(self, pts, mat, smooth=False, uvs=None):
        b = len(self.verts)
        self.verts.extend(Vector(p) for p in pts)
        self.faces.append((list(range(b, b + len(pts))), self.mat(mat), smooth, uvs))

    def window_quad(self, o, u, v, shop=False):
        """Ruit: UV 0..1 over het glas, met een eigen geheel getal per raam (voor de nep-kamer).
        Etalages krijgen v = 2..3: daarachter tekent de shader een winkel in plaats van een kamer."""
        o, u, v = Vector(o), Vector(u), Vector(v)
        k = float(self.win_id * 3 % 4093)
        self.win_id += 1
        b = 2.0 if shop else 0.0
        self.face([o, o + u, o + u + v, o + v], "window", uvs=[(k, b), (k + 1, b), (k + 1, b + 1), (k, b + 1)])

    def quad(self, o, u, v, mat):
        """Rechthoek: hoek o, randen u en v (normaal = u x v)."""
        o, u, v = Vector(o), Vector(u), Vector(v)
        self.face([o, o + u, o + u + v, o + v], mat)

    def box(self, c, s, mat, skip_bottom=False):
        """As-uitgelijnde doos: midden c, maten s."""
        c, h = Vector(c), Vector(s) / 2
        x, y, z = Vector((h.x, 0, 0)), Vector((0, h.y, 0)), Vector((0, 0, h.z))
        X, Y, Z = 2 * x, 2 * y, 2 * z
        self.quad(c + x - y - z, Y, Z, mat)          # +x
        self.quad(c - x + y - z, -Y, Z, mat)         # -x
        self.quad(c + x + y - z, -X, Z, mat)         # +y
        self.quad(c - x - y - z, X, Z, mat)          # -y
        self.quad(c - x - y + z, X, Y, mat)          # +z
        if not skip_bottom:
            self.quad(c - x + y - z, X, -Y, mat)     # -z

    def obox(self, c, right, up, out, sr, su, so, mat):
        """Georiënteerde doos: midden c, assen right/up/out (genormaliseerd), halve maten."""
        c = Vector(c)
        r, u, o = Vector(right) * sr, Vector(up) * su, Vector(out) * so
        R, U, O = 2 * r, 2 * u, 2 * o
        self.quad(c - r - u + o, R, U, mat)          # voor (+out)
        self.quad(c + r - u - o, -R, U, mat)         # achter
        self.quad(c + r - u + o, -O, U, mat)         # rechts
        self.quad(c - r - u - o, O, U, mat)          # links
        self.quad(c - r + u + o, R, -O, mat)         # boven
        self.quad(c - r - u - o, R, O, mat)          # onder

    def cylinder(self, base, axis, radius, length, mat, seg=8):
        base, axis = Vector(base), Vector(axis).normalized()
        t = axis.orthogonal().normalized()
        b = axis.cross(t)
        ring0, ring1 = [], []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            d = t * math.cos(a) * radius + b * math.sin(a) * radius
            ring0.append(base + d)
            ring1.append(base + d + axis * length)
        for i in range(seg):
            j = (i + 1) % seg
            self.face([ring0[i], ring0[j], ring1[j], ring1[i]], mat, smooth=True)
        self.face(list(reversed(ring0)), mat)
        self.face(ring1, mat)

    def build(self, name):
        me = bpy.data.meshes.new(name)
        bm = bmesh.new()
        vs = [bm.verts.new(v) for v in self.verts]
        fixed = []   # (vlak, vaste uv's) voor ruiten
        for idx, m, sm, uvs in self.faces:
            try:
                f = bm.faces.new([vs[i] for i in idx])
            except ValueError:
                continue
            f.material_index = m
            f.smooth = sm
            f.tag = bool(uvs)
            if uvs:
                fixed.append((f, uvs))
        bm.normal_update()
        # UV's in meters: vlakprojectie langs de grootste as van de normaal (ruiten: eigen UV's)
        uv = bm.loops.layers.uv.new("UVMap")
        for f, uvs in fixed:
            for l, t in zip(f.loops, uvs):
                l[uv].uv = t
        for f in bm.faces:
            if f.tag:
                continue
            n = f.normal
            ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
            for l in f.loops:
                p = l.vert.co
                if az >= ax and az >= ay:
                    l[uv].uv = (p.x, p.y)
                elif ax >= ay:
                    l[uv].uv = (p.y * (1 if n.x > 0 else -1), p.z)
                else:
                    l[uv].uv = (p.x * (-1 if n.y > 0 else 1), p.z)
        bm.to_mesh(me)
        bm.free()
        for m in self.mats:
            mat = bpy.data.materials.get(m) or bpy.data.materials.new(m)
            me.materials.append(mat)
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        return ob


# ------------------------------------------------------------------ gevel met ramen
def facade(mb, lod, o, right, width, height, out, floors, floor_h, ground_h, win_w, win_h, n_cols,
           wall, frame, rnd, shopfront=False, sill=True, ac=0.0, balcony=0.0):
    """Eén gevel: o = linksonder (buitenkant), right = richting langs de gevel, out = naar buiten."""
    o, right, out = Vector(o), Vector(right), Vector(out)
    up = Vector((0, 0, 1))
    depth = 0.28 if lod == 0 else 0.0                   # ramen liggen echt naar binnen
    col_w = width / n_cols
    # verticale indeling: begane grond + verdiepingen + kroonlijst
    ys = [0.0, ground_h]
    for f in range(floors):
        ys.append(ground_h + (f + 1) * floor_h)
    top = height
    # x-indeling per kolom: muur | raam | muur
    def wall_rect(x0, x1, y0, y1):
        if x1 - x0 < 1e-4 or y1 - y0 < 1e-4:
            return
        mb.quad(o + right * x0 + up * y0, right * (x1 - x0), up * (y1 - y0), wall)

    # begane grond
    if shopfront:
        shop(mb, lod, o, right, out, width, ground_h, wall, rnd)
    else:
        for c in range(n_cols):
            x0 = c * col_w
            if c == n_cols // 2 and n_cols >= 2:
                door(mb, lod, o, right, out, x0, col_w, ground_h, wall, frame)
                continue
            window(mb, lod, o, right, out, x0, col_w, 0.0, ground_h, win_w, min(win_h, ground_h - 1.0), wall, frame, depth, sill, rnd, 0.0)
    # verdiepingen
    for f in range(floors):
        y0 = ys[f + 1]
        for c in range(n_cols):
            x0 = c * col_w
            window(mb, lod, o, right, out, x0, col_w, y0, floor_h, win_w, win_h, wall, frame, depth, sill, rnd,
                   ac if f < floors - 1 else 0.0)
        if lod == 0 and balcony > 0 and f % 2 == 1 and rnd.random() < balcony:
            c = rnd.randrange(n_cols)
            bal(mb, o, right, out, c * col_w + col_w * 0.5, y0, col_w * 0.9)
    # strook boven de laatste verdieping tot de dakrand
    yt = ys[-1]
    wall_rect(0, width, yt, top)
    if lod <= 1:
        # banden: boven de begane grond en een kroonlijst bovenaan
        band = 0.12 if lod == 0 else 0.06
        mb.obox(o + right * (width / 2) + up * (ground_h + 0.12) + out * band * 0.5, right, up, out, width / 2 + 0.05, 0.12, band * 0.5 + 0.01, "concrete")
        mb.obox(o + right * (width / 2) + up * (top - 0.3) + out * 0.2, right, up, out, width / 2 + 0.2, 0.3, 0.22, "concrete")


def window(mb, lod, o, right, out, x0, col_w, y0, cell_h, ww, wh, wall, frame, depth, sill, rnd, ac):
    up = Vector((0, 0, 1))
    ww = min(ww, col_w - 0.4)
    wh = min(wh, cell_h - 0.5)
    lx = x0 + (col_w - ww) / 2
    rx = lx + ww
    by = y0 + max(0.25, (cell_h - wh) * 0.55)
    ty = by + wh
    # muur rond het raam
    def rect(a0, a1, b0, b1):
        if a1 - a0 > 1e-4 and b1 - b0 > 1e-4:
            mb.quad(o + right * a0 + up * b0, right * (a1 - a0), up * (b1 - b0), wall)
    rect(x0, x0 + col_w, y0, by)
    rect(x0, x0 + col_w, ty, y0 + cell_h)
    rect(x0, lx, by, ty)
    rect(rx, x0 + col_w, by, ty)
    inward = -out * depth
    p00 = o + right * lx + up * by
    if depth > 0:
        # neggen (de binnenkanten van het gat in de muur)
        mb.quad(p00, inward, up * wh, wall)                                        # links
        mb.quad(o + right * rx + up * by + inward, -inward, up * wh, wall)          # rechts
        mb.quad(o + right * lx + up * ty + inward, right * ww, -inward, wall)       # boven
        mb.quad(p00, right * ww, inward, wall)                                      # onder
    # glas (met nep-kamer erachter in de shader)
    mb.window_quad(p00 + inward, right * ww, up * wh)
    if lod == 0:
        fw, fd = 0.06, 0.05
        g = inward + out * fd                                   # kozijn steekt iets voor het glas
        c = o + right * (lx + ww / 2) + up * (by + wh / 2)
        mb.obox(c + g + up * (wh / 2 - fw / 2), right, up, out, ww / 2, fw / 2, fd, frame)     # boven
        mb.obox(c + g - up * (wh / 2 - fw / 2), right, up, out, ww / 2, fw / 2, fd, frame)     # onder
        mb.obox(c + g - right * (ww / 2 - fw / 2), right, up, out, fw / 2, wh / 2, fd, frame)  # links
        mb.obox(c + g + right * (ww / 2 - fw / 2), right, up, out, fw / 2, wh / 2, fd, frame)  # rechts
        mb.obox(c + g, right, up, out, 0.025, wh / 2, fd * 0.8, frame)                          # middenstijl
        mb.obox(c + g + up * (wh * 0.18), right, up, out, ww / 2, 0.02, fd * 0.8, frame)        # kalf
        if sill:
            mb.obox(o + right * (lx + ww / 2) + up * (by - 0.04) + out * 0.06, right, up, out, ww / 2 + 0.08, 0.04, 0.12, "concrete")
        if ac > 0 and rnd.random() < ac:
            # airco onder het raam, met steunen
            mb.obox(o + right * (lx + ww / 2) + up * (by - 0.45) + out * 0.3, right, up, out, 0.38, 0.22, 0.28, "alu")
            mb.obox(o + right * (lx + ww / 2) + up * (by - 0.7) + out * 0.2, right, up, out, 0.3, 0.02, 0.2, "metal_black")


def door(mb, lod, o, right, out, x0, col_w, gh, wall, frame):
    up = Vector((0, 0, 1))
    w, h, d = min(1.1, col_w - 0.4), 2.3, 0.3 if lod == 0 else 0.02
    cx = x0 + col_w / 2
    lx, rx = cx - w / 2, cx + w / 2
    def rect(a0, a1, b0, b1):
        mb.quad(o + right * a0 + up * b0, right * (a1 - a0), up * (b1 - b0), wall)
    rect(x0, lx, 0, h)
    rect(rx, x0 + col_w, 0, h)
    rect(x0, x0 + col_w, h, gh)
    inward = -out * d
    if lod == 0:
        mb.quad(o + right * lx, inward, up * h, wall)
        mb.quad(o + right * rx + inward, -inward, up * h, wall)
        mb.quad(o + right * lx + up * h + inward, right * w, -inward, wall)
        mb.quad(o + right * lx, right * w, inward, "concrete")
        # stoep (trapje) voor de deur
        mb.obox(o + right * cx + up * 0.09 + out * 0.4, right, up, out, w / 2 + 0.3, 0.09, 0.4, "concrete")
        mb.obox(o + right * cx + up * 0.27 + out * 0.15, right, up, out, w / 2 + 0.25, 0.09, 0.15, "concrete")
    mb.quad(o + right * lx + inward, right * w, up * h, "wood")
    if lod == 0:
        mb.obox(o + right * cx + up * (h * 0.72) + inward + out * 0.01, right, up, out, w * 0.35, h * 0.12, 0.01, "glass")


def shop(mb, lod, o, right, out, width, gh, wall, rnd):
    """Winkelpui: grote etalage met aluminium kozijn, deur, luifel en een bord."""
    up = Vector((0, 0, 1))
    pil = 0.5
    inset = 0.35 if lod == 0 else 0.02
    inward = -out * inset
    # pilasters links en rechts + balk boven
    mb.quad(o, right * pil, up * gh, wall)
    mb.quad(o + right * (width - pil), right * pil, up * gh, wall)
    top_h = 0.9
    mb.quad(o + right * pil + up * (gh - top_h), right * (width - 2 * pil), up * top_h, wall)
    # plint onder de etalage
    mb.quad(o + right * pil + inward, right * (width - 2 * pil), up * 0.45, "frame_dark")
    glass_o = o + right * pil + up * 0.45 + inward
    gw, gh2 = width - 2 * pil, gh - top_h - 0.45
    if lod == 0:
        mb.quad(o + right * pil, inward, up * (gh - top_h), wall)
        mb.quad(o + right * (width - pil) + inward, -inward, up * (gh - top_h), wall)
        mb.quad(o + right * pil + up * (gh - top_h) + inward, right * gw, -inward, wall)
        mb.quad(o + right * pil, right * gw, inward, "concrete")
    mb.window_quad(glass_o, right * gw, up * gh2, shop=True)
    if lod == 0:
        n = max(2, int(gw / 1.6))
        for i in range(n + 1):
            x = pil + gw * i / n
            mb.obox(o + right * x + up * (0.45 + gh2 / 2) + inward + out * 0.03, right, up, out, 0.035, gh2 / 2, 0.04, "alu")
        mb.obox(o + right * (width / 2) + up * (0.45 + gh2) + inward + out * 0.03, right, up, out, gw / 2, 0.04, 0.04, "alu")
        # luifel (schuin naar buiten) met steunen
        aw = width - 0.6
        a0 = o + right * 0.3 + up * (gh - 0.15)
        mb.face([a0, a0 + right * aw, a0 + right * aw + out * 1.3 - up * 0.55, a0 + out * 1.3 - up * 0.55],
                rnd.choice(["metal_green", "frame_dark"]))
        mb.face([a0 + out * 1.3 - up * 0.55, a0 + right * aw + out * 1.3 - up * 0.55, a0 + right * aw, a0],
                "frame_dark")
        # bord boven de luifel
        mb.obox(o + right * (width / 2) + up * (gh - top_h * 0.45) + out * 0.08, right, up, out, width * 0.32, 0.28, 0.06, "frame_dark")


def bal(mb, o, right, out, cx, y0, w):
    up = Vector((0, 0, 1))
    c = o + right * cx + up * y0 + out * 0.6
    mb.obox(c, right, up, out, w / 2, 0.08, 0.6, "concrete")                     # vloer
    for s in (-1, 1):
        mb.obox(c + right * (s * w / 2) + up * 0.5, right, up, out, 0.025, 0.45, 0.6, "metal_black")
    mb.obox(c + out * 0.58 + up * 0.95, right, up, out, w / 2, 0.025, 0.025, "metal_black")
    for i in range(int(w / 0.12)):
        x = -w / 2 + 0.06 + i * 0.12
        mb.obox(c + right * x + out * 0.58 + up * 0.5, right, up, out, 0.008, 0.45, 0.008, "metal_black")


def fire_escape(mb, o, right, out, x0, floors, ground_h, floor_h, w=3.2):
    """Brandtrap: bordessen per verdieping, hekwerk en trappen ertussen."""
    up = Vector((0, 0, 1))
    for f in range(floors):
        y = ground_h + f * floor_h + 0.05
        c = o + right * (x0 + w / 2) + up * y + out * 0.65
        mb.obox(c, right, up, out, w / 2, 0.03, 0.62, "metal_black")
        mb.obox(c + out * 0.6 + up * 0.5, right, up, out, w / 2, 0.02, 0.02, "metal_black")
        mb.obox(c + out * 0.6 + up * 0.25, right, up, out, w / 2, 0.012, 0.012, "metal_black")
        for s in (-1, 1):
            mb.obox(c + right * (s * w / 2) + up * 0.5, right, up, out, 0.02, 0.5, 0.62, "metal_black")
        for i in range(int(w / 0.5) + 1):
            mb.obox(c + right * (-w / 2 + i * 0.5) + out * 0.6 + up * 0.25, right, up, out, 0.012, 0.25, 0.012, "metal_black")
        if f < floors - 1:
            # schuine trap naar het volgende bordes (afwisselend links/rechts)
            s = 1 if f % 2 == 0 else -1
            a = c + right * (-s * w * 0.35) + out * 0.25
            b = c + right * (s * w * 0.35) + out * 0.25 + up * floor_h
            d = b - a
            n = 12
            for i in range(n):
                p = a + d * ((i + 0.5) / n)
                mb.obox(p, right, up, out, 0.14, 0.015, 0.3, "metal_black")
            for side in (-0.31, 0.31):
                mb.cylinder(a + out * side, d, 0.02, d.length, "metal_black", 4)


def drainpipe(mb, p, height):
    mb.cylinder(Vector(p), (0, 0, 1), 0.055, height, "metal_black", 8)
    for z in range(1, int(height / 2.5)):
        mb.box(Vector(p) + Vector((0, 0, z * 2.5)), (0.14, 0.14, 0.05), "metal_black")


# ------------------------------------------------------------------ hele gebouwen
def building(lod, kind, seed):
    rnd = random.Random(seed)
    mb = MB()
    spec = KINDS[kind](rnd)
    w, d, floors, fh, gh = spec["w"], spec["d"], spec["floors"], spec["fh"], spec["gh"]
    h = gh + floors * fh + spec.get("parapet", 0.8)
    wall, frame = spec["wall"], spec["frame"]
    cols_front = max(2, int(w / spec["col"]))
    cols_side = max(2, int(d / spec["col"]))
    x0, x1, y0, y1 = -w / 2, w / 2, -d / 2, d / 2
    if lod == 2:
        mb.box((0, 0, h / 2), (w, d, h), wall, skip_bottom=True)
        # ramen als platte vlakken (net voor de muur): de stad blijft van ver herkenbaar
        for (o, r, out, length, cols) in sides(x0, x1, y0, y1, cols_front, cols_side):
            for f in range(floors):
                for c in range(cols):
                    cw = length / cols
                    ww, wh = min(spec["ww"], cw - 0.4), min(spec["wh"], fh - 0.5)
                    p = o + r * (c * cw + (cw - ww) / 2) + Vector((0, 0, gh + f * fh + (fh - wh) * 0.55)) + out * 0.02
                    mb.window_quad(p, r * ww, Vector((0, 0, wh)))
        roof(mb, 2, spec, w, d, h, rnd)
        return mb
    for i, (o, r, out, length, cols) in enumerate(sides(x0, x1, y0, y1, cols_front, cols_side)):
        front = i == 0
        facade(mb, lod, o, r, length, h, out, floors, fh, gh, spec["ww"], spec["wh"], cols, wall, frame, rnd,
               shopfront=front and spec.get("shop", False), sill=spec.get("sill", True),
               ac=spec.get("ac", 0.0) if lod == 0 else 0.0, balcony=spec.get("balcony", 0.0))
    if lod == 0:
        if spec.get("fire_escape"):
            o, r, out, length, cols = sides(x0, x1, y0, y1, cols_front, cols_side)[1]
            fire_escape(mb, o, r, out, length * 0.25, floors, gh, fh)
        drainpipe(mb, (x0 + 0.1, y0 - 0.1, 0), h - 0.2)
        drainpipe(mb, (x1 - 0.1, y0 - 0.1, 0), h - 0.2)
    roof(mb, lod, spec, w, d, h, rnd)
    return mb


def sides(x0, x1, y0, y1, cf, cs):
    """(linksonder, richting, naar buiten, lengte, kolommen) voor voor-, rechter-, achter- en linkergevel."""
    return [
        (Vector((x0, y0, 0)), Vector((1, 0, 0)), Vector((0, -1, 0)), x1 - x0, cf),
        (Vector((x1, y0, 0)), Vector((0, 1, 0)), Vector((1, 0, 0)), y1 - y0, cs),
        (Vector((x1, y1, 0)), Vector((-1, 0, 0)), Vector((0, 1, 0)), x1 - x0, cf),
        (Vector((x0, y1, 0)), Vector((0, -1, 0)), Vector((-1, 0, 0)), y1 - y0, cs),
    ]


def roof(mb, lod, spec, w, d, h, rnd):
    if spec.get("pitched"):
        ridge = h + spec.get("roof_h", 3.0)
        a, b = Vector((-w / 2 - 0.3, -d / 2 - 0.4, h)), Vector((w / 2 + 0.3, -d / 2 - 0.4, h))
        c, e = Vector((w / 2 + 0.3, d / 2 + 0.4, h)), Vector((-w / 2 - 0.3, d / 2 + 0.4, h))
        r0, r1 = Vector((-w / 2 - 0.3, 0, ridge)), Vector((w / 2 + 0.3, 0, ridge))
        mb.face([a, b, r1, r0], "roof_tiles")
        mb.face([c, e, r0, r1], "roof_tiles")
        mb.face([Vector((-w / 2, -d / 2, h)), Vector((-w / 2, 0, ridge)), Vector((-w / 2, d / 2, h))], spec["wall"])
        mb.face([Vector((w / 2, d / 2, h)), Vector((w / 2, 0, ridge)), Vector((w / 2, -d / 2, h))], spec["wall"])
        if lod == 0:
            mb.box((w * 0.25, d * 0.15, ridge - 0.6), (0.6, 0.5, 2.2), spec["wall"])   # schoorsteen
        return
    # plat dak met grind, dakrand en installaties
    mb.quad(Vector((-w / 2, -d / 2, h - 0.6)), Vector((w, 0, 0)), Vector((0, d, 0)), "roof_gravel")
    if lod <= 1:
        t = 0.3
        for (c, s) in (((0, -d / 2 + t / 2, h - 0.3), (w, t, 0.6)), ((0, d / 2 - t / 2, h - 0.3), (w, t, 0.6)),
                       ((-w / 2 + t / 2, 0, h - 0.3), (t, d, 0.6)), ((w / 2 - t / 2, 0, h - 0.3), (t, d, 0.6))):
            mb.box(c, s, "concrete")
    if lod == 0:
        for _ in range(rnd.randint(1, 3)):
            sx, sy = rnd.uniform(1.2, 2.5), rnd.uniform(1.0, 2.0)
            mb.box((rnd.uniform(-w / 3, w / 3), rnd.uniform(-d / 3, d / 3), h - 0.6 + 0.6), (sx, sy, 1.2), "alu")
        if spec.get("tank") and w > 10:
            # houten watertank op poten (klassiek voor deze stad)
            tx, ty = rnd.uniform(-w / 4, w / 4), rnd.uniform(-d / 4, d / 4)
            for px in (-1, 1):
                for py in (-1, 1):
                    mb.cylinder((tx + px * 1.1, ty + py * 1.1, h - 0.6), (0, 0, 1), 0.08, 3.0, "metal_black", 6)
            mb.cylinder((tx, ty, h + 2.4), (0, 0, 1), 1.6, 3.2, "wood", 16)
            mb.cylinder((tx, ty, h + 5.6), (0, 0, 1), 1.65, 0.6, "metal_black", 16)
        mb.box((w / 2 - 1.5, -d / 2 + 1.5, h - 0.6 + 1.25), (1.6, 1.6, 2.5), spec["wall"])   # trappenhuis


KINDS = {
    "rowhouse": lambda r: dict(w=r.uniform(6.5, 8.5), d=r.uniform(10, 12), floors=r.randint(2, 3), fh=3.1, gh=3.2,
                               wall=r.choice(["brick_red", "brick_brown", "brick_yellow"]), frame="frame_white",
                               col=2.6, ww=1.2, wh=1.7, pitched=True, roof_h=r.uniform(2.5, 3.5), parapet=0.4, ac=0.15),
    "walkup": lambda r: dict(w=r.uniform(12, 16), d=r.uniform(14, 18), floors=r.randint(4, 6), fh=3.1, gh=4.0,
                             wall=r.choice(["brick_red", "brick_brown"]), frame=r.choice(["frame_white", "frame_dark"]),
                             col=2.5, ww=1.15, wh=1.8, shop=True, fire_escape=True, tank=True, ac=0.3),
    "office": lambda r: dict(w=r.uniform(18, 24), d=r.uniform(18, 24), floors=r.randint(7, 11), fh=3.4, gh=4.6,
                             wall=r.choice(["concrete", "plaster", "brick_yellow"]), frame="frame_dark",
                             col=2.2, ww=1.6, wh=2.1, shop=True, sill=False, ac=0.1),
    "tower": lambda r: dict(w=r.uniform(20, 26), d=r.uniform(20, 26), floors=r.randint(16, 24), fh=3.3, gh=5.0,
                            wall=r.choice(["brick_brown", "plaster", "concrete"]), frame="frame_dark",
                            col=2.4, ww=1.4, wh=2.0, shop=True, tank=True, balcony=0.2, ac=0.08),
}

VARIANTS = [("rowhouse", 1), ("rowhouse", 2), ("rowhouse", 3), ("rowhouse", 4),
            ("walkup", 11), ("walkup", 12), ("walkup", 13),
            ("office", 21), ("office", 22), ("office", 23),
            ("tower", 31), ("tower", 32)]


def main():
    os.makedirs(OUT, exist_ok=True)
    index = []
    for kind, seed in VARIANTS:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        name = "bld_%s_%d" % (kind, seed)
        tris = []
        for lod in range(3):
            mb = building(lod, kind, seed)
            ob = mb.build("LOD%d" % lod)
            tris.append(sum(len(p.vertices) - 2 for p in ob.data.polygons))
        path = os.path.join(OUT, name + ".glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=False, export_apply=True,
                                  export_texcoords=True, export_normals=True, export_materials="EXPORT",
                                  export_yup=True)
        spec = KINDS[kind](random.Random(seed))
        index.append("%s %s %.2f %.2f" % (name, kind, spec["w"], spec["d"]))
        print("%-22s LOD0 %6d  LOD1 %6d  LOD2 %5d driehoeken" % (name, tris[0], tris[1], tris[2]))
    with open(os.path.join(OUT, "buildings.txt"), "w", newline="\n") as f:
        f.write("\n".join(index) + "\n")


main()
