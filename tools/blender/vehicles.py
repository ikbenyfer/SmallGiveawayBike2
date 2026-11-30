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
        q(0, 2, 3, 1); q(4, 5, 7, 6); q(0, 1, 5, 4); q(2, 6, 7, 3); q(0, 4, 6, 2); q(1, 3, 7, 5)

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

    def build(self, name):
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
    # naam: lengte, breedte, hoogte, wielbasis, wielstraal, bodemvrijheid, kap-eind, dak-begin, dak-eind, kont-begin, deuren, extra
    "ardent": dict(L=4.75, W=1.84, H=1.46, wb=2.82, wr=0.33, gc=0.16, hood=0.30, roof0=0.43, roof1=0.68, deck=0.80, doors=4, extra=None),
    "volta_cab": dict(L=4.80, W=1.85, H=1.50, wb=2.86, wr=0.33, gc=0.17, hood=0.29, roof0=0.42, roof1=0.69, deck=0.80, doors=4, extra="taxi"),
    "interceptor": dict(L=4.95, W=1.90, H=1.48, wb=2.95, wr=0.34, gc=0.15, hood=0.31, roof0=0.44, roof1=0.68, deck=0.81, doors=4, extra="police"),
    "kestrel_gt": dict(L=4.45, W=1.95, H=1.20, wb=2.60, wr=0.34, gc=0.11, hood=0.38, roof0=0.52, roof1=0.70, deck=0.78, doors=2, extra="sport"),
}


def car_section(spec, u):
    """Doorsnede op lengte-fractie u (0 = neus, 1 = achterkant): (z_onder, z_band, z_boven, halve breedte, tumblehome)."""
    L, W, H, gc = spec["L"], spec["W"], spec["H"], spec["gc"]
    hood, r0, r1, deck = spec["hood"], spec["roof0"], spec["roof1"], spec["deck"]
    sport = spec["extra"] == "sport"
    belt = H * (0.56 if not sport else 0.6)
    # bovenlijn: neus -> motorkap -> voorruit -> dak -> achterruit -> kofferbak -> achterkant
    nose_z = belt - 0.12
    if u < 0.04:
        top = nose_z + (belt - 0.02 - nose_z) * (u / 0.04) ** 0.5
    elif u < hood:
        top = belt - 0.02 + 0.06 * (u - 0.04) / (hood - 0.04)
    elif u < r0:
        t = (u - hood) / (r0 - hood)
        top = belt + 0.04 + (H - belt - 0.04) * (1 - (1 - t) ** 1.6)
    elif u < r1:
        t = (u - r0) / (r1 - r0)
        top = H - 0.02 * (2 * t - 1) ** 2
    elif u < deck:
        t = (u - r1) / (deck - r1)
        top = H - (H - belt - 0.06) * t ** 1.2
    elif u < 0.97:
        top = belt + 0.06 - 0.02 * (u - deck) / (0.97 - deck)
    else:
        top = belt + 0.04 - (belt - 0.25) * ((u - 0.97) / 0.03) ** 2
    # onderkant: wielkasten
    bot = gc
    f_ax, r_ax = (L - spec["wb"]) * 0.47 / L, (L - spec["wb"]) * 0.47 / L + spec["wb"] / L
    for ax in (f_ax, r_ax):
        dx = (u - ax) * L
        rr = spec["wr"] + 0.06
        if abs(dx) < rr:
            bot = max(bot, spec["wr"] + math.sqrt(max(0.0, rr * rr - dx * dx)) * 0.9)
    # neus en kont lager en ronder
    if u < 0.03:
        bot = max(bot, gc + 0.15 * (1 - u / 0.03))
    if u > 0.975:
        bot = max(bot, gc + 0.12 * (u - 0.975) / 0.025)
    hw = W / 2 * (1.0 - 0.10 * max(0.0, 1 - u / 0.12) ** 2 - 0.06 * max(0.0, (u - 0.9) / 0.1) ** 2)
    in_cabin = hood < u < deck
    tumble = 0.78 if in_cabin else 0.95
    return bot, belt, top, hw, tumble


def build_car(name, spec):
    L = spec["L"]
    NU, NV = 120, 48
    # punten: rondgang per doorsnede (van onder-midden via rechts, dak, links terug)
    grid = []
    for i in range(NU + 1):
        u = i / NU
        bot, belt, top, hw, tumble = car_section(spec, u)
        y = -L / 2 + u * L
        ring = []
        for k in range(NV + 1):
            a = k / NV                       # 0 = onder rechts ... 1 = onder links
            if a < 0.5:
                side, t = 1.0, a / 0.5
            else:
                side, t = -1.0, (1 - a) / 0.5
            # t: 0 onderkant .. 1 dakmidden ; superellips-achtig profiel
            if t < 0.15:                     # onderkant naar zijkant
                z = bot + 0.03 * (t / 0.15)
                x = hw * (0.75 + 0.25 * math.sin(t / 0.15 * math.pi / 2))
            elif t < 0.55:                   # zijkant tot de band
                s = (t - 0.15) / 0.4
                z = bot + 0.03 + (belt - bot - 0.03) * s
                x = hw * (1.0 - 0.02 * (2 * s - 1) ** 2)
            else:                            # boven de band: ruit/stijlen tot het dak (tumblehome)
                s = (t - 0.55) / 0.45
                z = belt + (top - belt) * math.sin(s * math.pi / 2) ** 0.8
                x = hw * (1.0 - (1.0 - tumble) * s ** 1.2) * math.cos(s * math.pi / 2) ** 0.35
                if top - belt < 0.12:        # motorkap/kofferbak: geen kas
                    x = hw * math.cos(s * math.pi / 2) ** 0.5
                    z = belt + (top - belt) * math.sin(s * math.pi / 2)
            ring.append(Vector((side * x, y, z)))
        grid.append(ring)
    parts = {}

    def pmb(p):
        if p not in parts:
            parts[p] = MB()
        return parts[p]

    f_ax = -L / 2 + (L - spec["wb"]) * 0.47
    r_ax = f_ax + spec["wb"]
    for i in range(NU):
        u = (i + 0.5) / NU
        bot, belt, top, hw, tumble = car_section(spec, u)
        for k in range(NV):
            q = [grid[i][k], grid[i + 1][k], grid[i + 1][k + 1], grid[i][k + 1]]
            c = sum(q, Vector()) / 4
            a = (k + 0.5) / NV
            t = a / 0.5 if a < 0.5 else (1 - a) / 0.5
            upper = t > 0.55
            part, m = "SHELL", "carpaint"
            # ruiten
            cabin = spec["roof0"] - 0.1 < u < spec["roof1"] + 0.1
            pillar = False
            if upper and spec["hood"] + 0.01 < u < spec["deck"] - 0.01 and top - belt > 0.15:
                side_win = t < 0.93 and spec["roof0"] + 0.015 < u < spec["roof1"] - 0.015
                bpil = abs(u - (spec["roof0"] + spec["roof1"]) / 2) < 0.012 and spec["doors"] == 4
                ws = u < spec["roof0"] and t < 0.985 and t > 0.62
                rw = u > spec["roof1"] and t < 0.985 and t > 0.62
                if (side_win and not bpil) or ws or rw:
                    part, m = "GLASS", "glass_car"
                else:
                    pillar = True
            if part != "GLASS":
                if u < spec["hood"] and c.z > belt - 0.06 and t > 0.5:
                    part = "HOOD"
                elif u > spec["deck"] and c.z > belt - 0.04 and t > 0.5 and u < 0.97:
                    part = "TRUNK"
                elif u < 0.055 and c.z < belt - 0.1:
                    part = "BUMPER_F"
                elif u > 0.945 and c.z < belt - 0.08:
                    part = "BUMPER_R"
                elif not upper and t > 0.15:
                    door0 = (f_ax + spec["wr"] + 0.12 + L / 2) / L
                    door1 = (r_ax - spec["wr"] - 0.12 + L / 2) / L
                    mid = (door0 + door1) / 2 if spec["doors"] == 4 else door1
                    sd = "R" if a < 0.5 else "L"    # +x = links van de auto (voorkant -Y)
                    sd = "L" if c.x > 0 else "R"
                    if door0 < u < mid - 0.003 and c.z > bot + 0.06:
                        part = "DOOR_F" + sd
                    elif spec["doors"] == 4 and mid + 0.003 < u < door1 and c.z > bot + 0.06:
                        part = "DOOR_R" + sd
                # lampen, grille, zwarte onderrand
                if u < 0.025 and belt - 0.16 < c.z < belt - 0.02 and abs(c.x) > hw * 0.45:
                    m = "light_head"
                elif u < 0.025 and belt - 0.3 < c.z < belt - 0.12 and abs(c.x) < hw * 0.4:
                    m = "plastic_black"
                elif u > 0.975 and belt - 0.18 < c.z < belt - 0.02 and abs(c.x) > hw * 0.5:
                    m = "light_tail"
                elif u > 0.975 and belt - 0.18 < c.z < belt - 0.02 and abs(c.x) > hw * 0.4:
                    m = "light_ind"
                elif t < 0.17:
                    m = "plastic_black"
                elif pillar and spec["extra"] != "taxi":
                    m = "plastic_black" if (t < 0.93 and spec["roof0"] < u < spec["roof1"]) else "carpaint"
            pmb(part).face(q, m)
    # bodem dicht
    sh = pmb("SHELL")
    for i in range(NU):
        sh.face([grid[i][NV], grid[i + 1][NV], grid[i + 1][0], grid[i][0]], "plastic_black", smooth=False)
    # interieur: stoelen, dashboard, stuur, binnenspiegel, middenconsole
    it = pmb("INTERIOR")
    cab0 = -L / 2 + spec["roof0"] * L
    floor = spec["gc"] + 0.18
    belt = car_section(spec, 0.5)[1]
    seat_rows = [cab0 + 0.55] + ([cab0 + 1.45] if spec["doors"] == 4 else [])
    for ri, sy in enumerate(seat_rows):
        for sx in ((-0.38, 0.38) if ri == 0 else (-0.42, 0.0, 0.42)):
            w = 0.48 if ri == 0 else 0.36
            it.box((sx, sy, floor + 0.2), (w, 0.5, 0.12), "interior")
            it.box((sx, sy + 0.24, floor + 0.55), (w, 0.12, 0.62), "interior")
            if ri == 0:
                it.box((sx, sy + 0.26, floor + 0.95), (0.22, 0.1, 0.18), "interior")
    it.box((0, cab0 - 0.05, belt - 0.05), (spec["W"] * 0.82, 0.45, 0.18), "plastic_black")     # dashboard
    it.box((0, cab0 + 0.4, floor + 0.15), (0.2, 0.8, 0.25), "plastic_black")                   # middenconsole
    sw_c = Vector((0.38, cab0 + 0.18, belt + 0.02))
    it.lathe([(0.17, -0.015), (0.19, 0.0), (0.17, 0.015), (0.15, 0.0), (0.17, -0.015)], sw_c, (0, 1, -0.6), 20, "plastic_black")
    it.tube(sw_c, sw_c + Vector((0, -0.25, -0.15)), 0.025, "plastic_black")
    it.box((0, cab0 + 0.05, car_section(spec, 0.5)[2] - 0.06), (0.22, 0.03, 0.06), "chrome")    # binnenspiegel
    # buitenspiegels
    for sx in (-1, 1):
        mb = pmb("SHELL")
        mb.box((sx * (spec["W"] / 2 + 0.07), cab0 + 0.05, belt + 0.06), (0.14, 0.1, 0.11), "carpaint")
        mb.box((sx * (spec["W"] / 2 + 0.07), cab0 + 0.105, belt + 0.06), (0.11, 0.005, 0.08), "chrome")
    # extra's
    roof_z = car_section(spec, 0.55)[2]
    if spec["extra"] == "taxi":
        pmb("SHELL").box((0, -L / 2 + 0.55 * L, roof_z + 0.13), (0.8, 0.28, 0.24), "light_taxi")
    if spec["extra"] == "police":
        lb = pmb("SHELL")
        lb.box((0, -L / 2 + 0.5 * L, roof_z + 0.06), (1.2, 0.28, 0.1), "plastic_black")
        lb.box((-0.32, -L / 2 + 0.5 * L, roof_z + 0.14), (0.5, 0.24, 0.08), "light_red")
        lb.box((0.32, -L / 2 + 0.5 * L, roof_z + 0.14), (0.5, 0.24, 0.08), "light_blue")
        pmb("BUMPER_F").box((0, -L / 2 - 0.12, spec["gc"] + 0.35), (1.0, 0.08, 0.3), "plastic_black")   # pushbar
    if spec["extra"] == "sport":
        sp = pmb("TRUNK")
        dz = car_section(spec, 0.9)[2]
        sp.box((0, L / 2 - 0.25, dz + 0.22), (1.5, 0.28, 0.03), "plastic_black")
        for sx in (-0.5, 0.5):
            sp.box((sx, L / 2 - 0.22, dz + 0.11), (0.04, 0.15, 0.22), "plastic_black")
    # kentekens
    pmb("BUMPER_F").box((0, -L / 2 - 0.005, spec["gc"] + 0.3), (0.52, 0.01, 0.11), "plate")
    pmb("BUMPER_R").box((0, L / 2 + 0.005, belt - 0.25), (0.52, 0.01, 0.11), "plate")
    objs = {}
    for pname, mb in parts.items():
        ob = mb.build(pname)
        # naden: elk paneel een fractie naar zijn midden (zichtbare spleet)
        if pname.startswith(("HOOD", "TRUNK", "DOOR", "BUMPER")):
            cen = sum((v.co for v in ob.data.vertices), Vector()) / max(1, len(ob.data.vertices))
            for v in ob.data.vertices:
                d = v.co - cen
                v.co = cen + Vector((d.x * 0.995, d.y * 0.993, d.z * 0.995))
        objs[pname] = ob
    # LOD1: hele auto in één, grof
    lod = MB()
    for i in range(0, NU, 4):
        j = min(i + 4, NU)
        for k in range(0, NV, 2):
            q = [grid[i][k], grid[j][k], grid[j][k + 2], grid[i][k + 2]]
            u = (i + 2) / NU
            t = (k + 1) / NV
            t = t / 0.5 if t < 0.5 else (1 - t) / 0.5
            win = t > 0.6 and spec["roof0"] - 0.05 < u < spec["roof1"] + 0.05 and t < 0.95
            lod.face(q, "glass_car" if win else "carpaint")
    lod.build("SHELL_LOD1")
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


main()
