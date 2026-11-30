"""Voertuigen voor Small Giveaway Bike II, gemodelleerd in Blender (headless, in CI).

    blender -b --factory-startup -P tools/blender/vehicles.py -- data/models

Auto's: één carrosserie als loft van doorsneden (motorkap, voorruit, dak, achterruit, kofferbak, tumblehome),
opgedeeld in losse panelen met naden (SHELL, HOOD, TRUNK, DOOR_FL/FR/RL/RR, BUMPER_F/R), GLASS, INTERIOR
(stoelen, dashboard, stuur, spiegel) en een WHEEL-mesh (band, velg met spaken, remschijf, remklauw).
Alles in LOD0 en een eenvoudige LOD1 (SHELL_LOD1 = hele auto in één, minder doorsneden).
Voorkant = Blender -Y (glTF +Z). Wielposities, maten en massa staan in vehicles.txt.
Namen zijn eigen merken: Ardent (sedan), Volta Cab (taxi), Interceptor (politie), Kestrel GT (sport),
Rattler 650 (motor), Giveaway Bike II (koeriersfiets), Trail X (racefiets).
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "data/models"


def link(ob):
    bpy.context.scene.collection.objects.link(ob)
    return ob


def mat(name):
    return bpy.data.materials.get(name) or bpy.data.materials.new(name)


class MB:
    def __init__(self):
        self.v, self.f, self.mats = [], [], []

    def m(self, name):
        if name not in self.mats:
            self.mats.append(name)
        return self.mats.index(name)

    def face(self, pts, name, smooth=True):
        b = len(self.v)
        self.v.extend(Vector(p) for p in pts)
        self.f.append((list(range(b, b + len(pts))), self.m(name), smooth))

    def box(self, c, s, name, smooth=False):
        c, h = Vector(c), Vector(s) / 2
        X, Y, Z = Vector((h.x, 0, 0)), Vector((0, h.y, 0)), Vector((0, 0, h.z))
        corners = [c + sx * X + sy * Y + sz * Z for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
        q = lambda a, b, cc, d: self.face([corners[a], corners[b], corners[cc], corners[d]], name, smooth)
        q(0, 1, 3, 2); q(4, 6, 7, 5); q(0, 4, 5, 1); q(2, 3, 7, 6); q(0, 2, 6, 4); q(1, 5, 7, 3)   # normalen naar buiten

    def lathe(self, profile, center, axis, seg, name, smooth=True, spoke=None):
        """Draaivorm rond 'axis' (genormaliseerd) door 'center'; profile = [(radius, offset langs as)]."""
        center, axis = Vector(center), Vector(axis).normalized()
        t = axis.orthogonal().normalized()
        b = axis.cross(t)
        rings = []
        for r, o in profile:
            ring = []
            for i in range(seg):
                a = 2 * math.pi * i / seg
                ring.append(center + axis * o + (t * math.cos(a) + b * math.sin(a)) * r)
            rings.append(ring)
        for k in range(len(rings) - 1):
            for i in range(seg):
                j = (i + 1) % seg
                self.face([rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]], name, smooth)

    def tube(self, a, b, r, name, seg=8):
        a, b = Vector(a), Vector(b)
        d = b - a
        self.lathe([(r, 0.0), (r, d.length)], a, d, seg, name)

    def build(self, name, recalc=True):
        me = bpy.data.meshes.new(name)
        bm = bmesh.new()
        vs = [bm.verts.new(p) for p in self.v]
        for idx, mi, sm in self.f:
            try:
                fc = bm.faces.new([vs[i] for i in idx])
            except ValueError:
                continue
            fc.material_index = mi
            fc.smooth = sm
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        if recalc:   # alleen voor gesloten vormen: op open stukken gokt Blender soms verkeerd (zwarte wiggen)
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        uv = bm.loops.layers.uv.new("UVMap")
        for fc in bm.faces:
            n = fc.normal
            for l in fc.loops:
                p = l.vert.co
                if abs(n.z) >= abs(n.x) and abs(n.z) >= abs(n.y):
                    l[uv].uv = (p.x, p.y)
                elif abs(n.x) >= abs(n.y):
                    l[uv].uv = (p.y, p.z)
                else:
                    l[uv].uv = (p.x, p.z)
        bm.to_mesh(me)
        bm.free()
        for m in self.mats:
            me.materials.append(mat(m))
        return link(bpy.data.objects.new(name, me))


# ------------------------------------------------------------------ auto's
CARS = {
    # L lengte, W breedte, H hoogte, wb wielbasis, wr wielstraal, gc bodemvrijheid,
    # hood = eind motorkap/begin voorruit, roof0/roof1 = dak, deck = begin kofferbak (fractie van L), belt = gordellijn (fractie van H)
    "ardent": dict(L=4.75, W=1.84, H=1.46, wb=2.82, wr=0.33, gc=0.15, hood=0.31, roof0=0.44, roof1=0.70, deck=0.82, belt=0.62, doors=4, extra=None),
    "volta_cab": dict(L=4.82, W=1.85, H=1.50, wb=2.86, wr=0.33, gc=0.16, hood=0.30, roof0=0.43, roof1=0.71, deck=0.83, belt=0.62, doors=4, extra="taxi"),
    "interceptor": dict(L=4.98, W=1.90, H=1.48, wb=2.95, wr=0.34, gc=0.15, hood=0.32, roof0=0.45, roof1=0.70, deck=0.82, belt=0.62, doors=4, extra="police"),
    "kestrel_gt": dict(L=4.45, W=1.96, H=1.20, wb=2.62, wr=0.34, gc=0.11, hood=0.40, roof0=0.53, roof1=0.63, deck=0.90, belt=0.60, doors=2, extra="sport"),
}


def sm(x):
    x = max(0.0, min(1.0, x))
    return x * x * (3 - 2 * x)


def car_profile(spec, u):
    """Zijprofiel en bovenaanzicht op lengte-fractie u (0 = neus, 1 = achterkant).
    Geeft (bodem, gordellijn, dakhoogte, halve breedte)."""
    L, W, H, gc = spec["L"], spec["W"], spec["H"], spec["gc"]
    hood, r0, r1, deck = spec["hood"], spec["roof0"], spec["roof1"], spec["deck"]
    belt = spec["belt"] * H
    fast = spec["extra"] == "sport"
    if u < 0.05:                                    # afgeronde neus
        top = belt - 0.2 + 0.09 * math.sin(u / 0.05 * math.pi / 2)
    elif u < hood:                                  # motorkap: loopt naar voren af
        h = (u - 0.05) / (hood - 0.05)
        top = belt - 0.11 + 0.15 * (1 - (1 - h) ** 1.8)
    elif u < r0:                                    # voorruit (schuin, iets bol)
        t = (u - hood) / (r0 - hood)
        top = belt + 0.045 + (H - belt - 0.045) * (1 - (1 - t) ** 1.7)
    elif u < r1:                                    # dak met lichte welving
        t = (u - r0) / (r1 - r0)
        top = H - 0.025 * (2 * t - 1) ** 2
    elif u < deck:                                  # achterruit (sport: lange fastback)
        t = (u - r1) / (deck - r1)
        top = H - (H - belt - 0.06) * (t ** (1.0 if fast else 1.5))
    elif u < 0.965:                                 # kofferbak
        top = belt + 0.06 - 0.03 * sm((u - deck) / (0.965 - deck))
    else:                                           # afgeronde achterkant
        top = belt + 0.03 - 0.10 * math.sin((u - 0.965) / 0.035 * math.pi / 2)
    bot = gc + 0.07 * (1 - sm(u / 0.03)) + 0.05 * sm((u - 0.97) / 0.03)
    # bovenaanzicht: afgeronde hoeken voor en achter
    hw = W / 2
    if u < 0.07:
        hw *= 1.0 - 0.22 * (1 - u / 0.07) ** 2.4
    if u > 0.93:
        hw *= 1.0 - 0.16 * ((u - 0.93) / 0.07) ** 2.4
    # bij neus en kont zakt de bovenkant onder de gordellijn: dan de gordellijn mee laten zakken,
    # anders vouwt de zijkant terug (zwarte wiggen = je ziet de binnenkant)
    belt = min(belt, top - 0.035)
    return bot, belt, top, hw


def axle_u(spec):
    L = spec["L"]
    f = (L - spec["wb"]) * 0.47 / L
    return f, f + spec["wb"] / L


def car_point(spec, u, a, flare=True):
    """Punt op de carrosserie: u langs de auto, a rondom de doorsnede (0 = onder rechts .. 1 = onder links).
    Geeft (punt, s) met s = 0..1 hoogte-parameter langs de zijkant/het dak (0.55 = gordellijn, > 0.82 = dakmidden)."""
    L = spec["L"]
    bot, belt, top, hw = car_profile(spec, u)
    side = 1.0 if a < 0.5 else -1.0
    t = a / 0.5 if a < 0.5 else (1 - a) / 0.5          # 0 = onderkant midden, 1 = dakmidden
    cab = sm((top - belt - 0.05) / 0.25)                 # 0 bij motorkap/kofferbak, 1 bij de cabine
    tumble = 1.0 - 0.22 * cab
    if t < 0.12:                                         # onderkant naar de dorpel
        q = t / 0.12
        x = hw * (0.82 + 0.16 * math.sin(q * math.pi / 2))
        z = bot + 0.04 * q
    elif t < 0.55:                                       # zijkant tot de gordellijn, licht bol
        q = (t - 0.12) / 0.43
        x = hw * (0.98 + 0.02 * math.sin(q * math.pi))
        z = bot + 0.04 + (belt - bot - 0.04) * q
    elif t < 0.82:                                       # raamband (cabine) of schouder (motorkap)
        q = (t - 0.55) / 0.27
        x = hw * (0.985 - (0.985 - tumble) * q ** 0.9)
        z = belt + (top - belt - 0.035 * cab - 0.01) * (q ** (0.9 if cab > 0.5 else 0.6))
    else:                                                # dak / motorkap-midden
        q = (t - 0.82) / 0.18
        x = hw * tumble * (1 - q) * (1 + 0.0 * q)
        z = top - (0.035 * cab + 0.01) * (1 - q) ** 2
    # wielkasten: alleen de onderste zijkant gaat omhoog rond het wiel
    fu, ru = axle_u(spec)
    for ax in (fu, ru):
        dx = (u - ax) * L
        rr = spec["wr"] + 0.075
        if abs(dx) < rr and t < 0.42:
            arch = spec["wr"] + math.sqrt(max(0.0, rr * rr - dx * dx)) * 0.96
            if z < arch:
                z = arch
                if flare and spec["extra"] == "sport":
                    x *= 1.025
    return Vector((side * x, -L / 2 + u * L, z)), t


def build_car(name, spec):
    L = spec["L"]
    NU, NV = 140, 56
    grid = [[car_point(spec, i / NU, k / NV) for k in range(NV + 1)] for i in range(NU + 1)]
    parts = {}

    def pmb(p):
        if p not in parts:
            parts[p] = MB()
        return parts[p]

    hood, r0, r1, deck = spec["hood"], spec["roof0"], spec["roof1"], spec["deck"]
    fu, ru = axle_u(spec)
    door0 = fu + (spec["wr"] + 0.14) / L
    door1 = ru - (spec["wr"] + 0.14) / L
    bpil = (r0 + r1) / 2 if spec["doors"] == 4 else None
    for i in range(NU):
        u = (i + 0.5) / NU
        bot, belt, top, hw = car_profile(spec, u)
        for k in range(NV):
            q = [grid[i][k][0], grid[i + 1][k][0], grid[i + 1][k + 1][0], grid[i][k + 1][0]]
            t = (grid[i][k][1] + grid[i][k + 1][1]) * 0.5
            c = sum(q, Vector()) / 4
            part, m = "SHELL", "carpaint"
            win_side = hood + 0.03 < u < r1 - 0.012 and 0.585 < t < 0.785
            win_front = hood + 0.012 < u < r0 - 0.004 and t > 0.835
            win_rear = r1 + 0.006 < u < deck - 0.012 and t > 0.835
            if bpil is not None and abs(u - bpil) < 0.009:
                win_side = False
            if spec["extra"] == "sport" and hood + 0.03 < u < deck - 0.03 and 0.585 < t < 0.785:
                win_side = u < r1 + 0.08          # klein zijruitje achter
            if win_side or win_front or win_rear:
                part, m = "GLASS", "glass_car"
            else:
                # raamlijsten en stijlen zwart
                frame = (hood + 0.015 < u < r1 + 0.01 and (0.56 < t < 0.585 or 0.785 < t < 0.81)) or \
                        (hood + 0.012 < u < hood + 0.03 and 0.56 < t < 0.81) or \
                        (bpil is not None and abs(u - bpil) < 0.009 and 0.56 < t < 0.81)
                if frame:
                    m = "plastic_black"
                elif t < 0.12:
                    m = "plastic_black"                       # onderkant/dorpel
                if u < hood - 0.005 and t > 0.62 and u > 0.035:
                    part = "HOOD"
                elif u > deck + 0.005 and t > 0.62 and u < 0.962:
                    part = "TRUNK"
                elif u < 0.045 and t < 0.6:
                    part = "BUMPER_F"
                elif u > 0.958 and t < 0.6:
                    part = "BUMPER_R"
                elif 0.12 < t < 0.585:
                    sd = "L" if c.x > 0 else "R"
                    mid = bpil if bpil is not None else door1
                    if door0 < u < mid - 0.004 and c.z > bot + 0.05:
                        part = "DOOR_F" + sd
                    elif bpil is not None and mid + 0.004 < u < door1 and c.z > bot + 0.05:
                        part = "DOOR_R" + sd
            pmb(part).face(q, m)
    sh = pmb("SHELL")
    for i in range(NU):            # bodem dicht
        sh.face([grid[i][NV][0], grid[i + 1][NV][0], grid[i + 1][0][0], grid[i][0][0]], "plastic_black", smooth=False)
    # neus en kont dichtmaken (waaier naar het midden)
    for i, nm in ((0, "BUMPER_F"), (NU, "BUMPER_R")):
        ring = [g[0] for g in grid[i]]
        cen = sum(ring, Vector()) / len(ring)
        for k in range(NV):
            pmb(nm).face([cen, ring[k], ring[k + 1]] if i == 0 else [cen, ring[k + 1], ring[k]], "carpaint", smooth=False)
    bot_f, belt_f0, top_f, hw_f = car_profile(spec, 0.02)
    belt_f = top_f - 0.02                     # lampen net onder de neusrand
    yf = -L / 2
    # koplampen (lenzen), grille, mistlampen, kenteken
    for sx in (-1, 1):
        lx = sx * (hw_f - 0.27)
        f = pmb("BUMPER_F")
        f.box((lx, yf + 0.0, belt_f - 0.075), (0.38, 0.09, 0.13), "light_head")
        f.box((lx + sx * 0.22, yf + 0.01, belt_f - 0.075), (0.06, 0.08, 0.12), "light_ind")
        f.box((sx * (hw_f - 0.25), yf + 0.03, bot_f + 0.15), (0.16, 0.05, 0.06), "light_head")
    pmb("BUMPER_F").box((0, yf + 0.02, belt_f - 0.15), (0.78 if spec["extra"] != "sport" else 0.6, 0.05, 0.15), "plastic_black")
    pmb("BUMPER_F").box((0, yf + 0.015, bot_f + 0.12), (0.9, 0.04, 0.09), "plastic_black")
    pmb("BUMPER_F").box((0, yf - 0.005, bot_f + 0.24), (0.52, 0.01, 0.11), "plate")
    bot_r, belt_r, top_r, hw_r = car_profile(spec, 0.98)
    yr = L / 2
    for sx in (-1, 1):
        r = pmb("BUMPER_R")
        r.box((sx * (hw_r - 0.2), yr - 0.0, belt_r - 0.04), (0.36, 0.08, 0.13), "light_tail")
        r.box((sx * (hw_r - 0.42), yr - 0.04, belt_r - 0.04), (0.08, 0.07, 0.1), "light_ind")
        r.box((sx * 0.35, yr + 0.0, bot_r + 0.08), (0.08, 0.1, 0.06), "chrome")      # uitlaat
    pmb("TRUNK").box((0, yr + 0.0, belt_r - 0.12), (0.52, 0.012, 0.11), "plate")
    # buitenspiegels aan de A-stijl
    ya = -L / 2 + (hood + 0.035) * L
    b_a, belt_a, top_a, hw_a = car_profile(spec, hood + 0.035)
    for sx in (-1, 1):
        mb = pmb("SHELL")
        mb.box((sx * (hw_a + 0.03), ya, belt_a + 0.05), (0.06, 0.05, 0.04), "plastic_black")
        mb.box((sx * (hw_a + 0.11), ya + 0.01, belt_a + 0.08), (0.14, 0.09, 0.11), "carpaint")
        mb.box((sx * (hw_a + 0.11), ya + 0.058, belt_a + 0.08), (0.11, 0.006, 0.08), "chrome")
        # deurgrepen
        mid = bpil if bpil is not None else door1
        for u in [(door0 + mid) / 2 + 0.04] + ([(mid + door1) / 2 + 0.04] if bpil is not None else []):
            gx = car_profile(spec, u)[3] + 0.005
            mb.box((sx * gx, -L / 2 + u * L, belt_a - 0.07), (0.02, 0.14, 0.03), "chrome")
    # interieur
    it = pmb("INTERIOR")
    cab0 = -L / 2 + r0 * L
    floor = spec["gc"] + 0.17
    belt = car_profile(spec, 0.5)[1]
    rows = [cab0 + 0.45] + ([cab0 + 1.3] if spec["doors"] == 4 else [])
    for ri, sy in enumerate(rows):
        for sx in ((-0.37, 0.37) if ri == 0 else (-0.4, 0.0, 0.4)):
            w = 0.46 if ri == 0 else 0.4
            # zitting en rugleuning, iets schuin en afgerond via kleine blokjes
            it.box((sx, sy, floor + 0.18), (w, 0.5, 0.1), "interior")
            it.box((sx, sy + 0.05, floor + 0.24), (w * 0.8, 0.4, 0.04), "interior")
            for j in range(4):
                it.box((sx, sy + 0.24 + j * 0.025, floor + 0.3 + j * 0.13), (w * (0.98 - 0.04 * j), 0.1, 0.14), "interior")
            if ri == 0:
                it.box((sx, sy + 0.33, floor + 0.88), (0.24, 0.1, 0.17), "interior")
    it.box((0, cab0 - 0.12, belt - 0.03), (spec["W"] * 0.84, 0.5, 0.14), "plastic_black")     # dashboard
    it.box((0, cab0 - 0.3, belt + 0.02), (spec["W"] * 0.8, 0.2, 0.04), "plastic_black")       # dashboard-top
    it.box((0.37, cab0 - 0.0, belt + 0.03), (0.3, 0.05, 0.12), "plastic_black")                 # instrumenten
    it.box((0, cab0 + 0.25, floor + 0.12), (0.22, 0.9, 0.22), "plastic_black")                  # middenconsole
    sw = Vector((0.37, cab0 + 0.08, belt + 0.0))
    it.lathe([(0.17, -0.015), (0.19, 0.0), (0.17, 0.015), (0.15, 0.0), (0.17, -0.015)], sw, (0, 1, -0.75), 24, "plastic_black")
    it.tube(sw, sw + Vector((0, -0.28, -0.2)), 0.024, "plastic_black")
    it.box((0, cab0 + 0.02, car_profile(spec, r0 + 0.02)[2] - 0.08), (0.24, 0.03, 0.06), "chrome")   # binnenspiegel
    # extra's
    roof_z = car_profile(spec, (r0 + r1) / 2)[2]
    ym = -L / 2 + (r0 + r1) / 2 * L
    if spec["extra"] == "taxi":
        pmb("SHELL").box((0, ym, roof_z + 0.02), (0.9, 0.3, 0.04), "plastic_black")
        pmb("SHELL").box((0, ym, roof_z + 0.13), (0.75, 0.26, 0.2), "light_taxi")
    if spec["extra"] == "police":
        lb = pmb("SHELL")
        lb.box((0, ym, roof_z + 0.01), (1.25, 0.3, 0.06), "plastic_black")
        lb.box((-0.33, ym, roof_z + 0.08), (0.55, 0.26, 0.09), "light_red")
        lb.box((0.33, ym, roof_z + 0.08), (0.55, 0.26, 0.09), "light_blue")
        pmb("BUMPER_F").box((0, yf - 0.1, spec["gc"] + 0.35), (1.0, 0.06, 0.3), "plastic_black")   # pushbar
    if spec["extra"] == "sport":
        sp = pmb("TRUNK")
        dz = car_profile(spec, 0.95)[2]
        sp.box((0, L / 2 - 0.22, dz + 0.17), (1.5, 0.26, 0.025), "plastic_black")
        for sx in (-0.5, 0.5):
            sp.box((sx, L / 2 - 0.2, dz + 0.08), (0.035, 0.14, 0.17), "plastic_black")
        for sx in (-1, 1):   # luchtinlaat in de zijkant
            pmb("SHELL").box((sx * (car_profile(spec, ru - 0.12)[3] + 0.0), -L / 2 + (ru - 0.12) * L, 0.55), (0.03, 0.3, 0.12), "plastic_black")
    objs = {}
    for pname, mb in parts.items():
        ob = mb.build(pname, recalc=(pname == "INTERIOR"))
        if pname.startswith(("HOOD", "TRUNK", "DOOR", "BUMPER")):
            cen = sum((v.co for v in ob.data.vertices), Vector()) / max(1, len(ob.data.vertices))
            for v in ob.data.vertices:
                d = v.co - cen
                v.co = cen + Vector((d.x * 0.996, d.y * 0.994, d.z * 0.996))
        objs[pname] = ob
    # LOD1: hele auto in één, grof
    lod = MB()
    st = 5
    for i in range(0, NU, st):
        j = min(i + st, NU)
        for k in range(0, NV, 2):
            q = [grid[i][k][0], grid[j][k][0], grid[j][k + 2][0], grid[i][k + 2][0]]
            u = (i + st / 2) / NU
            t = grid[i][k + 1][1]
            win = 0.585 < t < 0.785 and r0 < u < r1 or (t > 0.835 and (hood < u < r0 or r1 < u < deck))
            lod.face(q, "glass_car" if win else "carpaint")
    lod.build("SHELL_LOD1", recalc=False)
    return objs


def build_wheel(r, w):
    mb = MB()
    tire = [(r - 0.11, -w / 2), (r - 0.02, -w / 2 - 0.005), (r, -w / 2 + 0.03), (r + 0.003, 0.0), (r, w / 2 - 0.03),
            (r - 0.02, w / 2 + 0.005), (r - 0.11, w / 2)]
    mb.lathe(tire, (0, 0, 0), (1, 0, 0), 32, "rubber")
    rim_r = r - 0.11
    mb.lathe([(rim_r, w / 2 - 0.01), (rim_r - 0.02, w / 2 - 0.02), (rim_r - 0.03, w / 2 - 0.05)], (0, 0, 0), (1, 0, 0), 32, "chrome")
    mb.lathe([(rim_r, -w / 2 + 0.01), (rim_r, w / 2 - 0.01)], (0, 0, 0), (1, 0, 0), 32, "rim_dark")
    # spaken (5 dubbele) en naaf
    hub = Vector((w / 2 - 0.04, 0, 0))
    for i in range(10):
        a = 2 * math.pi * (i // 2) / 5 + (i % 2 - 0.5) * 0.16
        tip = hub + Vector((-0.01, math.cos(a) * (rim_r - 0.03), math.sin(a) * (rim_r - 0.03)))
        mb.tube(hub, tip, 0.016, "chrome", 6)
    mb.lathe([(0.0, w / 2 - 0.03), (0.06, w / 2 - 0.03), (0.06, w / 2 - 0.08)], (0, 0, 0), (1, 0, 0), 16, "chrome")
    # remschijf en remklauw (achter de spaken)
    mb.lathe([(0.04, -0.01), (rim_r - 0.05, -0.01), (rim_r - 0.05, 0.015), (0.04, 0.015)], (0, 0, 0), (1, 0, 0), 32, "disc")
    mb.box((0.0, 0.0, rim_r - 0.08), (0.08, 0.12, 0.07), "caliper")
    return mb


# ------------------------------------------------------------------ tweewielers
def build_bike(kind):
    mb = MB()
    if kind == "rattler":
        wr, wb = 0.32, 1.45
        fr, rr = Vector((0, -wb / 2, wr)), Vector((0, wb / 2, wr))
        mb.box((0, 0.05, 0.62), (0.32, 0.5, 0.36), "metal_engine")                    # motorblok
        mb.lathe([(0.0, -0.1), (0.13, -0.08), (0.14, 0.15), (0.11, 0.3), (0.0, 0.33)], (0, -0.2, 0.92), (0, 1, 0.15), 16, "carpaint")  # tank
        mb.box((0, 0.35, 0.92), (0.26, 0.55, 0.1), "interior")                        # zadel
        mb.tube(fr + Vector((0.09, 0, 0)), Vector((0.09, -0.48, 1.08)), 0.025, "chrome")   # voorvork
        mb.tube(fr + Vector((-0.09, 0, 0)), Vector((-0.09, -0.48, 1.08)), 0.025, "chrome")
        mb.tube(Vector((-0.38, -0.46, 1.12)), Vector((0.38, -0.46, 1.12)), 0.014, "plastic_black")   # stuur
        mb.tube(Vector((0, -0.42, 0.95)), Vector((0, 0.3, 0.8)), 0.035, "metal_black")  # frame
        mb.tube(rr, Vector((0, 0.1, 0.55)), 0.03, "metal_black")                         # achterbrug
        mb.tube(Vector((0.12, 0.3, 0.45)), Vector((0.14, 0.85, 0.55)), 0.045, "chrome")  # uitlaat
        mb.box((0, -0.56, 1.0), (0.18, 0.08, 0.14), "light_head")
        mb.box((0, 0.84, 0.82), (0.14, 0.06, 0.06), "light_tail")
        return mb, wr, (fr, rr)
    wr, wb = 0.34, 1.05
    fr, rr = Vector((0, -wb / 2, wr)), Vector((0, wb / 2, wr))
    seat = Vector((0, 0.2, 0.95))
    head = Vector((0, -0.38, 0.98))
    bb = Vector((0, 0.05, 0.3))
    mb.tube(bb, seat - Vector((0, 0, 0.1)), 0.018, "carpaint")       # zitbuis
    mb.tube(bb, head - Vector((0, 0, 0.12)), 0.02, "carpaint")       # onderbuis
    mb.tube(seat - Vector((0, 0, 0.12)), head - Vector((0, 0, 0.05)), 0.017, "carpaint")   # bovenbuis
    for sx in (-0.05, 0.05):
        mb.tube(rr + Vector((sx, 0, 0)), bb + Vector((sx, 0, 0)), 0.01, "carpaint")
        mb.tube(rr + Vector((sx, 0, 0)), seat + Vector((sx, 0, -0.12)), 0.01, "carpaint")
        mb.tube(fr + Vector((sx, 0, 0)), head - Vector((0, 0, 0.12)), 0.012, "chrome")
    mb.tube(head - Vector((0, 0, 0.12)), head + Vector((0, 0.04, 0.12)), 0.018, "chrome")
    mb.tube(head + Vector((-0.3, 0.06, 0.12)), head + Vector((0.3, 0.06, 0.12)), 0.012, "plastic_black")
    mb.box(seat + Vector((0, 0, 0.0)), (0.14, 0.26, 0.05), "interior")
    mb.lathe([(0.09, -0.01), (0.09, 0.01)], bb, (1, 0, 0), 16, "chrome")       # kettingblad
    mb.tube(bb + Vector((0.06, 0, 0)), rr + Vector((0.06, 0, 0)), 0.004, "metal_black", 4)   # ketting
    if kind == "giveaway":
        # koeriersbak achterop met het logo-rood, bagagedrager, spatborden, lamp
        mb.box(rr + Vector((0, 0.02, 0.62)), (0.42, 0.42, 0.38), "giveaway_box")
        mb.box(rr + Vector((0, 0.0, 0.42)), (0.2, 0.42, 0.02), "metal_black")
        mb.box(head + Vector((0, -0.06, -0.05)), (0.08, 0.05, 0.06), "light_head")
        mb.box(rr + Vector((0, 0.22, 0.4)), (0.06, 0.03, 0.03), "light_tail")
        for w in (fr, rr):
            mb.lathe([(wr + 0.03, -0.03), (wr + 0.04, 0.0), (wr + 0.03, 0.03)], w, (1, 0, 0), 24, "metal_black")
    return mb, wr, (fr, rr)


def build_bike_wheel(r, spokes=True):
    mb = MB()
    mb.lathe([(r - 0.03, -0.017), (r, -0.012), (r + 0.004, 0.0), (r, 0.012), (r - 0.03, 0.017)], (0, 0, 0), (1, 0, 0), 32, "rubber")
    mb.lathe([(r - 0.03, -0.01), (r - 0.05, 0.0), (r - 0.03, 0.01)], (0, 0, 0), (1, 0, 0), 32, "chrome")
    mb.lathe([(0.0, -0.04), (0.025, -0.04), (0.025, 0.04), (0.0, 0.04)], (0, 0, 0), (1, 0, 0), 12, "chrome")
    for i in range(24 if spokes else 6):
        a = 2 * math.pi * i / (24 if spokes else 6)
        side = 0.035 if i % 2 else -0.035
        mb.tube(Vector((side, 0, 0)), Vector((0, math.cos(a) * (r - 0.045), math.sin(a) * (r - 0.045))), 0.0018 if spokes else 0.02, "chrome", 4)
    return mb


def export(name, rows):
    path = os.path.join(OUT, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=False, export_apply=True,
                              export_texcoords=True, export_normals=True, export_materials="EXPORT", export_yup=True)
    tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in bpy.context.scene.objects if o.type == "MESH")
    print("%-14s %6d driehoeken" % (name, tris))


PREVIEW_COL = {"carpaint": (0.5, 0.04, 0.03, 1), "glass_car": (0.02, 0.025, 0.03, 1), "rubber": (0.02, 0.02, 0.02, 1),
               "plastic_black": (0.03, 0.03, 0.03, 1), "chrome": (0.8, 0.8, 0.8, 1), "interior": (0.12, 0.1, 0.09, 1),
               "light_head": (0.9, 0.9, 0.85, 1), "light_tail": (0.6, 0.02, 0.02, 1), "light_ind": (0.9, 0.4, 0.02, 1),
               "rim_dark": (0.15, 0.15, 0.16, 1), "disc": (0.4, 0.4, 0.4, 1), "caliper": (0.6, 0.05, 0.03, 1),
               "giveaway_box": (0.6, 0.05, 0.04, 1), "light_taxi": (0.9, 0.8, 0.3, 1), "plate": (0.9, 0.9, 0.85, 1)}


def preview(name, wheel_pos, wr):
    """Cycles-weergave (CPU) van het voertuig, om de vorm te beoordelen."""
    prev = os.path.join(os.path.dirname(OUT.rstrip("/")), "previews")
    os.makedirs(prev, exist_ok=True)
    sc = bpy.context.scene
    for m in bpy.data.materials:
        m.use_nodes = True
        bsdf = m.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            bsdf.inputs["Base Color"].default_value = PREVIEW_COL.get(m.name, (0.4, 0.4, 0.4, 1))
            bsdf.inputs["Roughness"].default_value = 0.08 if m.name in ("glass_car", "chrome", "carpaint") else 0.6
            bsdf.inputs["Metallic"].default_value = 1.0 if m.name in ("chrome", "disc") else 0.0
            if m.name == "glass_car":   # doorzichtig in de voorbeeldweergave (zoals in het spel)
                for nm in ("Transmission Weight", "Transmission"):
                    if nm in bsdf.inputs:
                        bsdf.inputs[nm].default_value = 1.0
                bsdf.inputs["Base Color"].default_value = (0.8, 0.85, 0.9, 1)
                bsdf.inputs["Roughness"].default_value = 0.02
    wheel = bpy.data.objects.get("WHEEL")
    lod = bpy.data.objects.get("SHELL_LOD1")
    if lod:
        lod.hide_render = True
    if wheel:
        for i, (x, y) in enumerate(wheel_pos):
            w = wheel.copy()
            w.location = (x, y, wr)
            if x < 0:
                w.rotation_euler = (0, 0, math.pi)
            link(w)
        wheel.hide_render = True
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 24
    sc.cycles.device = "CPU"
    sc.render.resolution_x, sc.render.resolution_y = 800, 450
    w = bpy.data.worlds.new("w")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.45, 0.5, 0.55, 1)
    sc.world = w
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(50), 0, math.radians(30))
    link(sun)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    link(cam)
    sc.camera = cam
    for tag, pos in (("34", Vector((3.8, -5.0, 1.6))), ("zij", Vector((6.5, 0.0, 1.0)))):
        cam.location = pos
        cam.data.lens = 40
        d = (Vector((0, 0, 0.6)) - pos).normalized()
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(prev, "%s_%s.png" % (name, tag))
        bpy.ops.render.render(write_still=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    rows = []
    for name, spec in CARS.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        build_car(name, spec)
        build_wheel(spec["wr"], 0.24 if spec["extra"] != "sport" else 0.27).build("WHEEL")
        export("veh_" + name, rows)
        L = spec["L"]
        f_ax = -L / 2 + (L - spec["wb"]) * 0.47
        r_ax = f_ax + spec["wb"]
        tw = spec["W"] / 2 - 0.14
        mass = 1350 if spec["extra"] != "sport" else 1250
        # glTF-coördinaten: x, y omhoog, z = -Blender-y (voor = +z)
        rows.append("veh_%s car %.3f %.3f %.3f %.3f %.3f %.3f %d %d" % (name, L, spec["W"], spec["H"], tw, -f_ax, -r_ax, int(spec["wr"] * 1000), mass))
        preview("veh_" + name, [(tw, f_ax), (-tw, f_ax), (tw, r_ax), (-tw, r_ax)], spec["wr"])
    for kind in ("rattler", "giveaway", "trail"):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        mb, wr, (fr, rr) = build_bike(kind)
        mb.build("SHELL")
        (build_wheel(wr, 0.14) if kind == "rattler" else build_bike_wheel(wr, True)).build("WHEEL")
        export("veh_" + kind, rows)
        rows.append("veh_%s %s %.3f %.3f %.3f %.3f %.3f %.3f %d %d" % (kind, "motor" if kind == "rattler" else "bike",
                    abs(rr.y - fr.y) + 2 * wr, 0.7, 1.2, 0.0, -fr.y, -rr.y, int(wr * 1000), 200 if kind == "rattler" else 18))
        preview("veh_" + kind, [(0, fr.y), (0, rr.y)], wr)
    with open(os.path.join(OUT, "vehicles.txt"), "w", newline="\n") as f:
        f.write("\n".join(rows) + "\n")


if __name__ == "__main__":
    main()
