"""Mensen voor Small Giveaway Bike II, gemodelleerd in Blender (headless, in CI).

    blender -b --factory-startup -P tools/blender/humans.py -- data/models

Per lichaamstype één .glb met:
  - een skelet van 53 botten (ook vingers), in A-houding;
  - LOD0/LOD1/LOD2: één doorlopend, geskind lichaam (Skin-modifier + subdivision + gebeeldhouwd hoofd),
    met oren en oogbollen;
  - HAIR0..HAIR9: kapsels (haarkap + haarkaarten), vast aan het hoofdbot.
Materialen: 'body' (de shader kiest per zone huid/shirt/broek/schoenen), 'eye', 'hair'.
UV0 = meters (voor stof- en huidtextures), UV1 = zone-info:
  hoofd: (10 + zijwaarts, omhoog) in hoofdhoeken  | armen: (arm_t 0..1, -1) | benen: (-1, been_t 0..1)
  romp: (-1, -1) | oog: (20 + x, y) rond de pupil.
Voorkant = Blender -Y (glTF +Z), voeten op z = 0.
"""
import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector, Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sdf_head  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "data/models"
UP = Vector((0, 0, 1))
FWD = Vector((0, -1, 0))


def sstep(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


# ------------------------------------------------------------------ lichaamsmaten
def body_spec(sex, build, height):
    f = sex == "f"
    m = {"slim": 0.88, "avg": 1.0, "heavy": 1.22}[build]
    H = height
    s = dict(H=H, f=f, m=m)
    s["sh_w"] = H * (0.112 if f else 0.128) * (0.97 + 0.03 * m)
    s["hip_w"] = H * (0.062 if f else 0.052) * (0.95 + 0.08 * m)
    return s


def skeleton(s):
    """Posities van de gewrichten (A-houding) en de straal (x zijwaarts, y voor-achter) van de huid."""
    H, f, m = s["H"], s["f"], s["m"]
    J = {}
    R = {}
    J["pelvis"] = Vector((0, 0, 0.555 * H)); R["pelvis"] = (0.150 * m * (1.08 if f else 1.0), 0.105 * m)
    J["spine1"] = Vector((0, 0.005, 0.615 * H)); R["spine1"] = ((0.128 if f else 0.138) * m * (1.0 + 0.12 * (m - 1)), 0.098 * m * (1.0 + 0.4 * (m - 1)))
    J["spine2"] = Vector((0, 0.0, 0.680 * H)); R["spine2"] = ((0.135 if f else 0.152) * m, 0.105 * m)
    J["spine3"] = Vector((0, 0.0, 0.745 * H)); R["spine3"] = ((0.145 if f else 0.165) * (0.92 + 0.1 * m), 0.112 * m * (1.06 if f else 1.0))
    J["neck"] = Vector((0, 0.012, 0.835 * H)); R["neck"] = (0.052 if f else 0.06, 0.055 if f else 0.062)
    J["head"] = Vector((0, -0.01, 0.905 * H)); R["head"] = (0.095, 0.105)
    J["headtop"] = Vector((0, 0.0, 0.975 * H)); R["headtop"] = (0.06, 0.07)
    for side, sx in (("L", -1.0), ("R", 1.0)):        # L = links van het personage = +x? kijkt naar -Y: rechts = -X
        sgn = -sx                                       # L ligt op +x
        sh = Vector((sgn * s["sh_w"], 0.01, 0.815 * H))
        J["clav." + side] = Vector((sgn * 0.03, 0.0, 0.81 * H)); R["clav." + side] = (0.06, 0.06)
        J["upperarm." + side] = sh; R["upperarm." + side] = (0.05 * m, 0.052 * m)
        a = math.radians(34)                             # A-houding
        d = Vector((sgn * math.sin(a), 0.02, -math.cos(a))).normalized()
        ua, fa = 0.172 * H, 0.155 * H
        J["forearm." + side] = sh + d * ua; R["forearm." + side] = (0.037 * m, 0.037 * m)
        J["hand." + side] = sh + d * (ua + fa); R["hand." + side] = (0.026, 0.022)
        J["mid_ua." + side] = sh + d * ua * 0.45; R["mid_ua." + side] = ((0.046 if f else 0.052) * m, (0.046 if f else 0.05) * m)
        J["mid_fa." + side] = sh + d * (ua + fa * 0.35); R["mid_fa." + side] = ((0.036 if f else 0.042) * m, 0.034 * m)
        hand = J["hand." + side]
        palm_c = hand + d * 0.055
        J["palm." + side] = palm_c; R["palm." + side] = (0.042, 0.016)
        # vingers: duim naar voren, de rest naast elkaar
        fing = [("thumb", Vector((0, -0.035, 0.0)), 0.75, 0.011), ("index", Vector((0.0, -0.022, 0.0)), 1.0, 0.0095),
                ("middle", Vector((0.0, -0.006, 0.0)), 1.08, 0.0098), ("ring", Vector((0.0, 0.010, 0.0)), 1.0, 0.0092),
                ("pinky", Vector((0.0, 0.024, 0.0)), 0.8, 0.0082)]
        for name, off, lf, rad in fing:
            base = palm_c + d * 0.035 + off
            if name == "thumb":
                base = hand + d * 0.025 + Vector((0, -0.03, 0))
                fd = (d + Vector((0, -0.8, 0))).normalized()
            else:
                fd = d
            seg = [0.045 * lf, 0.028 * lf, 0.022 * lf]
            p = base
            for k in range(3):
                J["%s%d.%s" % (name, k + 1, side)] = p; R["%s%d.%s" % (name, k + 1, side)] = (rad * (1 - 0.1 * k), rad * (1 - 0.1 * k) * 0.9)
                p = p + fd * seg[k]
            J["%s_tip.%s" % (name, side)] = p; R["%s_tip.%s" % (name, side)] = (rad * 0.7, rad * 0.6)
        hip = Vector((sgn * s["hip_w"], 0.005, 0.53 * H))
        J["thigh." + side] = hip; R["thigh." + side] = ((0.088 if f else 0.082) * m, (0.088 if f else 0.084) * m)
        J["mid_th." + side] = hip.lerp(Vector((sgn * 0.09, 0.0, 0.285 * H)), 0.45); R["mid_th." + side] = ((0.072 if f else 0.068) * m, 0.07 * m)
        J["calf." + side] = Vector((sgn * 0.09, -0.005, 0.285 * H)); R["calf." + side] = (0.05 * m, 0.052 * m)
        J["mid_ca." + side] = Vector((sgn * 0.088, 0.01, 0.2 * H)); R["mid_ca." + side] = (0.054 * m, 0.06 * m)
        J["foot." + side] = Vector((sgn * 0.085, 0.01, 0.05 * H)); R["foot." + side] = (0.033, 0.036)
        J["toe." + side] = Vector((sgn * 0.09, -0.12, 0.022)); R["toe." + side] = (0.036, 0.022)
        J["toe_tip." + side] = Vector((sgn * 0.092, -0.17, 0.02)); R["toe_tip." + side] = (0.033, 0.018)
        J["heel." + side] = Vector((sgn * 0.085, 0.045, 0.03)); R["heel." + side] = (0.03, 0.03)
    # subdivision maakt de Skin-modifier ~35% dunner: compenseren
    for k in R:
        R[k] = (R[k][0] * 1.45, R[k][1] * 1.45)
    for sd in ("L", "R"):
        R["clav." + sd] = (R["spine3"][0] * 0.55, R["spine3"][1] * 0.75)
    R["head"] = (0.05, 0.05)
    R["headtop"] = (0.035, 0.035)
    J["hc"] = Vector((0, 0.0, 0.932 * H))     # hoofdmidden voor het SDF-hoofd (ooghoogte, tussen de oren)
    return J, R


EDGES_CORE = [("pelvis", "spine1"), ("spine1", "spine2"), ("spine2", "spine3"), ("spine3", "neck"), ("neck", "head"), ("head", "headtop")]


def graph_edges():
    e = list(EDGES_CORE)
    for sd in ("L", "R"):
        e += [("spine3", "clav." + sd), ("clav." + sd, "upperarm." + sd), ("upperarm." + sd, "mid_ua." + sd), ("mid_ua." + sd, "forearm." + sd),
              ("forearm." + sd, "mid_fa." + sd), ("mid_fa." + sd, "hand." + sd), ("hand." + sd, "palm." + sd)]
        for fn in ("thumb", "index", "middle", "ring", "pinky"):
            first = "hand." + sd if fn == "thumb" else "palm." + sd
            e += [(first, fn + "1." + sd), (fn + "1." + sd, fn + "2." + sd), (fn + "2." + sd, fn + "3." + sd), (fn + "3." + sd, fn + "_tip." + sd)]
        e += [("pelvis", "thigh." + sd), ("thigh." + sd, "mid_th." + sd), ("mid_th." + sd, "calf." + sd), ("calf." + sd, "mid_ca." + sd),
              ("mid_ca." + sd, "foot." + sd), ("foot." + sd, "toe." + sd), ("toe." + sd, "toe_tip." + sd), ("foot." + sd, "heel." + sd)]
    return e


# ------------------------------------------------------------------ hoofd beeldhouwen
def head_radius(d, f, fat):
    """Afstand van het hoofdmidden tot de huid in richting d (Blender-assen; voorkant = -y)."""
    side, fwd, up = d.x, -d.y, d.z
    a = 0.074 if f else 0.078                     # halve breedte
    b_front, b_back = 0.093, 0.102
    c_up, c_down = 0.118, 0.125
    b = b_front if fwd > 0 else b_back
    c = c_up if up > 0 else c_down
    # kaak smaller naar beneden, kin naar voren
    a *= 1.0 - (0.28 if f else 0.22) * sstep(0.0, 0.85, -up) * sstep(-0.3, 0.6, fwd) + 0.05 * (fat - 1.0)
    b *= 1.0 - 0.25 * sstep(0.2, 0.9, -up) * sstep(-1.0, -0.2, -fwd)       # achterkant onder: nek
    r = 1.0 / math.sqrt((side / a) ** 2 + (fwd / b) ** 2 + (up / c) ** 2)
    # gezicht platter
    r -= 0.012 * sstep(0.55, 0.95, fwd) * sstep(-0.5, 0.2, up)

    def g(cs, cu, ws, wu, amp):
        # gaussische bult in (zijwaarts, omhoog) op de voorkant
        return amp * math.exp(-((side - cs) / ws) ** 2 - ((up - cu) / wu) ** 2) * sstep(0.2, 0.7, fwd)

    for sg in (-1, 1):
        r += g(sg * 0.33, 0.15, 0.14, 0.09, -0.016)             # oogkassen
        r += g(sg * 0.31, 0.29, 0.2, 0.05, 0.007 if not f else 0.004)   # wenkbrauwboog
        r += g(sg * 0.55, -0.02, 0.15, 0.12, 0.009)              # jukbeenderen
        r += g(sg * 0.16, -0.20, 0.05, 0.05, 0.006)              # neusvleugels
        r += g(sg * 0.24, -0.40, 0.05, 0.05, -0.003)             # mondhoeken
        r += g(sg * 0.45, -0.25, 0.18, 0.14, 0.004 * (fat - 1.0) * 6)   # wangen (zwaarder = boller)
    r += g(0.0, 0.06, 0.06, 0.22, 0.016)                          # neusrug
    r += g(0.0, -0.13, 0.08, 0.07, 0.024 if not f else 0.019)     # neuspunt
    r += g(0.0, -0.33, 0.24, 0.035, 0.010 if f else 0.008)        # bovenlip
    r += g(0.0, -0.38, 0.26, 0.012, -0.007)                       # mondspleet
    r += g(0.0, -0.44, 0.21, 0.035, 0.009 if f else 0.007)        # onderlip
    r += g(0.0, -0.62, 0.17, 0.09, 0.010 if not f else 0.007)     # kin
    return r


def sculpt_head(bm, center, f, fat, neck_z):
    for v in bm.verts:
        p = v.co - center
        if p.length < 1e-6:
            continue
        w = sstep(neck_z - 0.01, neck_z + 0.045, v.co.z)
        # achter/onder het hoofd gaat over in de nek: daar minder sterk
        if w <= 0.0:
            continue
        d = p.normalized()
        target = center + d * head_radius(d, f, fat)
        v.co = v.co.lerp(target, w)


# ------------------------------------------------------------------ hulpjes
def link(ob):
    bpy.context.scene.collection.objects.link(ob)
    return ob


def apply_modifiers(ob):
    bpy.context.view_layer.objects.active = ob
    for m in list(ob.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)


def mat(name):
    return bpy.data.materials.get(name) or bpy.data.materials.new(name)


def uv_sphere(name, center, radius, scale=(1, 1, 1), seg=16, rings=10):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=radius)
    for v in bm.verts:
        v.co = Vector((v.co.x * scale[0], v.co.y * scale[1], v.co.z * scale[2])) + center
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me))


# ------------------------------------------------------------------ lichaam
def build_body(s, J, R):
    names = [n for n in J.keys() if n != "hc"]
    idx = {n: i for i, n in enumerate(names)}
    me = bpy.data.meshes.new("body")
    me.from_pydata([J[n] for n in names], [(idx[a], idx[b]) for a, b in graph_edges()], [])
    ob = link(bpy.data.objects.new("body", me))
    sk = ob.modifiers.new("skin", "SKIN")
    sk.use_smooth_shade = True
    sk.branch_smoothing = 0.6
    for i, n in enumerate(names):
        sv = me.skin_vertices[0].data[i]
        sv.radius = R[n]
        sv.use_root = n == "pelvis"
    sub = ob.modifiers.new("sub", "SUBSURF")
    sub.levels = 3
    sub.render_levels = 3
    apply_modifiers(ob)
    # hoofd beeldhouwen en het lichaam gladder maken
    # hoofd + nek uit het signed distance field (2 mm), met surface nets
    hv, hq = sdf_head.build_head(np.array(J["hc"]), s["f"], s["m"])
    hme = bpy.data.meshes.new("sdfhead")
    hme.from_pydata([tuple(v) for v in hv], [], [tuple(int(i) for i in q) for q in hq])
    hob = link(bpy.data.objects.new("sdfhead", hme))
    hbm = bmesh.new()
    hbm.from_mesh(hme)
    bmesh.ops.remove_doubles(hbm, verts=hbm.verts, dist=1e-6)
    bmesh.ops.recalc_face_normals(hbm, faces=hbm.faces)
    bmesh.ops.smooth_vert(hbm, verts=hbm.verts, factor=0.35, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    hbm.to_mesh(hme)
    hbm.free()
    # hoofd apart vereenvoudigen (houdt de vormen beter vast dan samen met het lichaam)
    ntri = sum(len(pp.vertices) - 2 for pp in hme.polygons)
    dh = hob.modifiers.new("dec", "DECIMATE")
    dh.ratio = min(1.0, 14000.0 / max(1, ntri))
    apply_modifiers(hob)
    # samenvoegen (de nek van het hoofd steekt de romp in; een boolean bleek niet betrouwbaar)
    bpy.ops.object.select_all(action="DESELECT")
    hob.select_set(True)
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.join()
    print("hoofd: %d vertices uit surface nets" % len(hv))
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    # de naad tussen nek en romp gladstrijken
    nz = J["neck"].z
    band = [v for v in bm.verts if nz - 0.07 < v.co.z < nz + 0.03]
    for _ in range(3):
        bmesh.ops.smooth_vert(bm, verts=band, factor=0.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    # borst/heupen/buik (vormen die de skin-modifier mist)
    for v in bm.verts:
        p = v.co
        if s["f"]:
            for sg in (-1, 1):
                c = Vector((sg * 0.085, -0.075 * s["m"], 0.735 * s["H"]))
                dd = (p - c)
                if dd.length < 0.11 and p.y < 0:
                    v.co.y -= 0.035 * math.exp(-(dd.length / 0.06) ** 2) * (0.9 + 0.3 * s["m"])
        if s["m"] > 1.05:
            c = Vector((0, -0.06, 0.6 * s["H"]))
            dd = p - c
            if p.y < 0 and dd.length < 0.2:
                v.co.y -= 0.06 * (s["m"] - 1.0) * math.exp(-(dd.length / 0.12) ** 2) * 2.5
        # bilspieren
        for sg in (-1, 1):
            c = Vector((sg * 0.07, 0.09, 0.52 * s["H"]))
            dd = p - c
            if p.y > 0 and dd.length < 0.15:
                v.co.y += (0.03 if s["f"] else 0.02) * math.exp(-(dd.length / 0.08) ** 2)
    bmesh.ops.smooth_vert(bm, verts=[v for v in bm.verts if v.co.z < J["neck"].z - 0.07], factor=0.4, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    bm.to_mesh(ob.data)
    bm.free()
    ob.data.materials.append(mat("body"))
    return ob


def add_ears_eyes(s, J, body):
    c = J["hc"]
    parts = []
    for sg in ():
        d = Vector((sg, 0.12, 0.02)).normalized()
        r = head_radius(d, s["f"], s["m"])
        ear = uv_sphere("ear", c + d * (r - 0.004) + Vector((0, 0.01, 0.005)), 0.03, scale=(0.32, 0.55, 1.0), seg=12, rings=8)
        # oorschelp: holte aan de buitenkant
        bm = bmesh.new()
        bm.from_mesh(ear.data)
        ec = c + d * (r - 0.004) + Vector((0, 0.01, 0.005))
        for v in bm.verts:
            q = v.co - ec
            if q.x * sg > 0.004:
                v.co.x -= sg * 0.006 * math.exp(-((q.y / 0.012) ** 2 + (q.z / 0.02) ** 2))
        bm.to_mesh(ear.data)
        bm.free()
        ear.data.materials.append(mat("body"))
        parts.append(ear)
    eyes = []
    sc = 0.95 if s["f"] else 1.0
    for off in sdf_head.EYE_OFFSETS:
        ec = c + Vector(off) * sc
        e = uv_sphere("eye", ec, 0.0118 * sc, seg=20, rings=14)
        # UV1: positie rond de pupil (voorkant = -y)
        e.data.uv_layers.new(name="UVMap")
        e.data.uv_layers.new(name="zone")
        zl = e.data.uv_layers["zone"].data
        for poly in e.data.polygons:
            for li in poly.loop_indices:
                vco = e.data.vertices[e.data.loops[li].vertex_index].co - ec
                n = vco.normalized()
                zl[li].uv = (20.0 + n.x * (1 if n.y < 0 else 3), n.z if n.y < 0 else 3.0)
        e.data.materials.append(mat("eye"))
        eyes.append(e)
    return parts, eyes


def zone_uvs(ob, s, J):
    """UV0 in meters (vlakprojectie) en UV1 met zone-informatie (zie de kop van dit bestand)."""
    me = ob.data
    while len(me.uv_layers) < 2:
        me.uv_layers.new(name="UVMap" if len(me.uv_layers) == 0 else "zone")
    uv0 = me.uv_layers[0].data
    uv1 = me.uv_layers[1].data
    c = J["hc"]
    neck_z = J["neck"].z + 0.02
    sh_w = s["sh_w"]
    hip_z = J["thigh.L"].z

    def arm_t(p):
        sgn = 1 if p.x > 0 else -1
        sd = "L" if sgn > 0 else "R"
        a, b = J["upperarm." + sd], J["hand." + sd]
        ab = b - a
        t = (p - a).dot(ab) / ab.length_squared
        return t

    for poly in me.polygons:
        n = poly.normal
        for li in poly.loop_indices:
            p = me.vertices[me.loops[li].vertex_index].co
            ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
            if az >= ax and az >= ay:
                uv0[li].uv = (p.x, p.y)
            elif ax >= ay:
                uv0[li].uv = (p.y, p.z)
            else:
                uv0[li].uv = (p.x, p.z)
            z = (-1.0, -1.0)
            if p.z > neck_z:
                d = (p - c).normalized()
                z = (10.0 + math.atan2(d.x, -d.y) / math.pi, math.asin(max(-1, min(1, d.z))) / (math.pi / 2))
            elif abs(p.x) > sh_w * 0.82 and p.z > hip_z - 0.05 and arm_t(p) > -0.05:
                z = (max(0.0, min(1.2, arm_t(p))), -1.0)
            elif p.z < hip_z + 0.02 and abs(p.x) > 0.015:
                z = (-1.0, max(0.0, min(1.0, (hip_z - p.z) / (hip_z - 0.0))))
            else:
                z = (-1.0, -1.0 - p.z / s["H"])     # romp: hoogte (voor de riem en de hals)
            uv1[li].uv = z


# ------------------------------------------------------------------ haar
HAIR_STYLES = [
    # naam, haarlijn (hoogte), lengte, volume, krul, kaarten
    ("bald", None, 0, 0, 0, 0),
    ("buzz", -0.05, 0.0, 0.003, 0, 0),
    ("short", -0.05, 0.05, 0.010, 0.1, 160),
    ("messy", -0.05, 0.07, 0.016, 0.35, 200),
    ("side_part", -0.05, 0.08, 0.012, 0.05, 180),
    ("medium", -0.08, 0.16, 0.014, 0.15, 230),
    ("long", -0.1, 0.32, 0.012, 0.1, 280),
    ("ponytail", -0.08, 0.10, 0.008, 0.05, 160),
    ("bob", -0.1, 0.17, 0.016, 0.1, 240),
    ("curly", -0.06, 0.07, 0.028, 0.8, 260),
]


def sdf_radius(d, s, c):
    """Afstand van het hoofdmidden tot de huid in richting d (zoeken in het SDF)."""
    lo, hi = 0.02, 0.2
    for _ in range(18):
        m = 0.5 * (lo + hi)
        p = np.array([[c.x + d.x * m, c.y + d.y * m, c.z + d.z * m]], np.float32)
        if sdf_head.head_sdf(p, np.array(c, np.float32), s["f"], s["m"])[0] < 0:
            lo = m
        else:
            hi = m
    return lo


_RT = {}


def radius_table(s, c, nt=64, npi=128):
    """Straal van de schedel per richting (lat-long), in één keer gevectoriseerd gezocht."""
    key = (s["f"], s["m"], round(c.z, 4))
    if key in _RT:
        return _RT[key]
    th = np.linspace(0, math.pi, nt)
    ph = np.linspace(0, 2 * math.pi, npi, endpoint=False)
    T, Ph = np.meshgrid(th, ph, indexing="ij")
    D = np.stack([np.sin(T) * np.cos(Ph), np.sin(T) * np.sin(Ph), np.cos(T)], -1).astype(np.float32)
    lo = np.full(T.shape, 0.02, np.float32)
    hi = np.full(T.shape, 0.2, np.float32)
    cc = np.array(c, np.float32)
    for _ in range(18):
        m = 0.5 * (lo + hi)
        P = cc + D * m[..., None]
        inside = sdf_head.head_sdf(P, cc - np.array([0, 0.012, 0.025], np.float32), s["f"], s["m"]) < 0
        lo = np.where(inside, m, lo)
        hi = np.where(inside, hi, m)
    _RT[key] = lo
    return lo


def hair_mesh(name, style, s, J, rnd):
    nm, hairline, length, vol, curl, ncards = style
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    zl = bm.loops.layers.uv.new("zone")
    c = J["hc"] + Vector((0, 0.012, 0.025))
    if hairline is None:
        bm.to_mesh(me)
        bm.free()
        return link(bpy.data.objects.new(name, me))

    tab = radius_table(s, c)

    def hr(d):
        th = math.acos(max(-1.0, min(1.0, d.z)))
        ph = math.atan2(d.y, d.x) % (2 * math.pi)
        fi, fj = th / math.pi * (tab.shape[0] - 1), ph / (2 * math.pi) * tab.shape[1]
        i0, j0 = int(fi), int(fj) % tab.shape[1]
        i1, j1 = min(i0 + 1, tab.shape[0] - 1), (j0 + 1) % tab.shape[1]
        a, b = fi - int(fi), fj - int(fj)
        return float((tab[i0, j0] * (1 - b) + tab[i0, j1] * b) * (1 - a) + (tab[i1, j0] * (1 - b) + tab[i1, j1] * b) * a)

    def scalp(d):
        return c + d * (hr(d) + 0.003 + vol)

    def on_scalp(d):
        side, fwd, up = d.x, -d.y, d.z
        if up < hairline - 0.35 * max(0.0, fwd):          # haarlijn: voor hoger, achter lager
            return False
        if fwd > 0.55 and up < 0.42:                      # gezicht vrij
            return False
        if abs(side) > 0.8 and up < 0.25 and fwd > -0.3:  # oren vrij
            return False
        return True

    # 1. haarkap: bol rond de schedel, alleen waar haar groeit
    seg, rings = 40, 24
    grid = {}
    for i in range(rings + 1):
        th = math.pi * i / rings
        for j in range(seg):
            ph = 2 * math.pi * j / seg
            d = Vector((math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph), math.cos(th)))
            grid[(i, j)] = (bm.verts.new(scalp(d)), on_scalp(d), d)
    for i in range(rings):
        for j in range(seg):
            q = [grid[(i, j)], grid[(i, (j + 1) % seg)], grid[(i + 1, (j + 1) % seg)], grid[(i + 1, j)]]
            if all(x[1] for x in q):
                f = bm.faces.new([x[0] for x in reversed(q)])
                for l in f.loops:
                    l[uvl].uv = (0.5, 0.5)
                    l[zl].uv = (30.0, 0.0)        # 30 = haarkap (dekkend)
    # 2. haarkaarten
    for k in range(ncards):
        while True:
            d = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-0.4, 1)))
            if d.length > 0.2:
                d.normalize()
                if on_scalp(d):
                    break
        root = scalp(d)
        L = length * rnd.uniform(0.7, 1.15)
        if nm == "ponytail" and k > ncards * 0.6:
            root = c + Vector((0, 0.11, 0.02)) + Vector((rnd.uniform(-0.01, 0.01), 0, rnd.uniform(-0.01, 0.01)))
            d = Vector((0, 0.3, -1)).normalized()
            L = 0.28 * rnd.uniform(0.8, 1.1)
        w = 0.022 * rnd.uniform(0.8, 1.3)
        side = d.cross(UP)
        if side.length < 1e-3:
            side = Vector((1, 0, 0))
        side.normalize()
        nseg = 5
        pts = []
        p = root
        dirv = (d * 0.6 + Vector((0, 0.15, -0.3))).normalized() if length > 0.06 else d
        for t in range(nseg + 1):
            pts.append(p)
            step = L / nseg
            g = Vector((0, 0.05, -1.0)) * (0.35 + 0.5 * t / nseg)
            dirv = (dirv + g * 0.35).normalized()
            if curl > 0:
                dirv = (dirv + side * math.sin(t * 2.3 + k) * curl * 0.6).normalized()
            p = p + dirv * step
            # niet door het hoofd heen
            q = p - c
            r = hr(q.normalized()) + 0.006 + vol * 0.6
            if q.length < r:
                p = c + q.normalized() * r
        row = []
        for t, pt in enumerate(pts):
            ww = w * (1.0 - 0.5 * t / nseg)
            row.append((bm.verts.new(pt - side * ww), bm.verts.new(pt + side * ww), t / nseg))
        for t in range(nseg):
            a0, a1, va = row[t]
            b0, b1, vb = row[t + 1]
            for verts, uvs in (([a0, a1, b1, b0], [(0, va), (1, va), (1, vb), (0, vb)]),
                               ([a1, a0, b0, b1], [(1, va), (0, va), (0, vb), (1, vb)])):
                try:
                    f = bm.faces.new(verts)
                except ValueError:
                    continue
                for l, uv in zip(f.loops, uvs):
                    l[uvl].uv = (uv[0] * 0.25 + (k % 4) * 0.25, uv[1])
                    l[zl].uv = (31.0, uv[1])     # 31 = haarkaart (alpha)
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    ob.data.materials.append(mat("hair"))
    return ob


# ------------------------------------------------------------------ skelet
BONES = None


def build_armature(J):
    """53 botten. Elk bot: z-as naar voren, zodat 'draaien om de lokale x-as' overal 'naar voren buigen' is."""
    ad = bpy.data.armatures.new("skel")
    arm = link(bpy.data.objects.new("skel", ad))
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    eb = ad.edit_bones
    made = {}

    def bone(name, head, tail, parent):
        b = eb.new(name)
        b.head = head
        b.tail = tail if (tail - head).length > 1e-4 else head + Vector((0, 0, 0.05))
        b.align_roll(FWD)
        if parent:
            b.parent = made[parent]
            b.use_connect = False
        made[name] = b

    bone("root", Vector((0, 0, 0)), Vector((0, 0, 0.1)), None)
    bone("pelvis", J["pelvis"], J["spine1"], "root")
    bone("spine1", J["spine1"], J["spine2"], "pelvis")
    bone("spine2", J["spine2"], J["spine3"], "spine1")
    bone("spine3", J["spine3"], J["neck"], "spine2")
    bone("neck", J["neck"], J["head"], "spine3")
    bone("head", J["head"], J["headtop"], "neck")
    for sd in ("L", "R"):
        bone("clav." + sd, J["clav." + sd], J["upperarm." + sd], "spine3")
        bone("upperarm." + sd, J["upperarm." + sd], J["forearm." + sd], "clav." + sd)
        bone("forearm." + sd, J["forearm." + sd], J["hand." + sd], "upperarm." + sd)
        bone("hand." + sd, J["hand." + sd], J["palm." + sd], "forearm." + sd)
        for fn in ("thumb", "index", "middle", "ring", "pinky"):
            par = "hand." + sd
            for k in range(1, 4):
                nxt = J["%s%d.%s" % (fn, k + 1, sd)] if k < 3 else J["%s_tip.%s" % (fn, sd)]
                bone("%s%d.%s" % (fn, k, sd), J["%s%d.%s" % (fn, k, sd)], nxt, par)
                par = "%s%d.%s" % (fn, k, sd)
        bone("thigh." + sd, J["thigh." + sd], J["calf." + sd], "pelvis")
        bone("calf." + sd, J["calf." + sd], J["foot." + sd], "thigh." + sd)
        bone("foot." + sd, J["foot." + sd], J["toe." + sd], "calf." + sd)
        bone("toe." + sd, J["toe." + sd], J["toe_tip." + sd], "foot." + sd)
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm


def bind(arm, ob, head_only=False):
    ob.parent = arm
    mod = ob.modifiers.new("arm", "ARMATURE")
    mod.object = arm
    if head_only:
        g = ob.vertex_groups.new(name="head")
        g.add([v.index for v in ob.data.vertices], 1.0, "REPLACE")
        return True
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    ob.modifiers.remove(mod)
    try:
        bpy.ops.object.parent_set(type="ARMATURE_AUTO")
        ok = len(ob.vertex_groups) > 10
    except Exception as e:
        print("auto-gewichten mislukt:", e)
        ok = False
    if not ok:
        print("terugval: envelope-gewichten")
        bpy.ops.object.parent_set(type="ARMATURE_ENVELOPE")
    # 'root' mag niets vasthouden
    if "root" in ob.vertex_groups:
        ob.vertex_groups.remove(ob.vertex_groups["root"])
    return ok


def decimated_copy(ob, name, ratio):
    c = ob.copy()
    c.data = ob.data.copy()
    c.name = name
    link(c)
    if ratio < 0.999:
        d = c.modifiers.new("dec", "DECIMATE")
        d.ratio = ratio
        if "keep" in c.vertex_groups and ratio > 0.2:   # gezicht en handen iets meer detail (alleen LOD0/1)
            d.vertex_group = "keep"
            d.invert_vertex_group = True
            d.vertex_group_factor = 0.6
        # decimate vóór de armature-modifier toepassen
        bpy.context.view_layer.objects.active = c
        while c.modifiers[0].name != "dec":
            bpy.ops.object.modifier_move_up(modifier="dec")
        bpy.ops.object.modifier_apply(modifier="dec")
    for poly in c.data.polygons:
        poly.use_smooth = True
    if "keep" in c.vertex_groups:
        c.vertex_groups.remove(c.vertex_groups["keep"])
    return c


def tri_count(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


BODIES = []
for sex in ("m", "f"):
    for build in ("slim", "avg", "heavy"):
        for hgt in (0, 1):
            H = (1.72 if sex == "m" else 1.62) + (0.10 if hgt else -0.04) + (0.01 if build == "heavy" else 0)
            BODIES.append((sex, build, round(H, 2)))


def preview(name, lod0, hair, J):
    """Kleiweergave (Cycles, CPU) van het hele lichaam en het gezicht, om de vorm te beoordelen."""
    prev = os.path.join(os.path.dirname(OUT.rstrip("/")), "previews")
    os.makedirs(prev, exist_ok=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 24
    sc.cycles.device = "CPU"
    sc.render.resolution_x, sc.render.resolution_y = 640, 800
    clay = bpy.data.materials.new("clay")
    clay.use_nodes = True
    clay.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.75, 0.62, 0.55, 1)
    clay.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.6
    hairm = bpy.data.materials.new("hairclay")
    hairm.use_nodes = True
    hairm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.08, 0.05, 0.03, 1)
    for ob in (lod0, hair):
        ob.data.materials.clear()
    lod0.data.materials.append(clay)
    hair.data.materials.append(hairm)
    for o in sc.objects:
        o.hide_render = o.type == "MESH" and o not in (lod0, hair)
    w = bpy.data.worlds.new("w")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.35, 0.38, 0.42, 1)
    sc.world = w
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(50), 0, math.radians(-35))
    link(sun)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    link(cam)
    sc.camera = cam
    for tag, pos, tgt, lens in (("body", Vector((0.9, -3.2, 1.0)), Vector((0, 0, 0.9)), 50),
                                ("face", Vector((0.22, -0.8, J["hc"].z + 0.01)), J["hc"] + Vector((0, -0.05, -0.02)), 70),
                                ("face_hair", Vector((-0.3, -0.85, J["hc"].z + 0.03)), J["hc"] + Vector((0, -0.02, 0.0)), 60)):
        hair.hide_render = tag == "face"
        cam.location = pos
        cam.data.lens = lens
        d = (tgt - pos).normalized()
        cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(prev, "%s_%s.png" % (name, tag))
        bpy.ops.render.render(write_still=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    rows = []
    for bi, (sex, build, H) in enumerate(BODIES):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        rnd = random.Random(1000 + bi)
        s = body_spec(sex, build, H)
        J, R = skeleton(s)
        body = build_body(s, J, R)
        ears, eyes = add_ears_eyes(s, J, body)
        zone_uvs(body, s, J)
        hi = tri_count(body)
        arm = build_armature(J)
        ok = bind(arm, body)
        # ogen: vast aan het hoofd, daarna bij het lichaam
        for e in eyes:
            bind(arm, e, head_only=True)
        bpy.ops.object.select_all(action="DESELECT")
        for e in eyes:
            e.select_set(True)
        body.select_set(True)
        bpy.context.view_layer.objects.active = body
        bpy.ops.object.join()
        # vertex-groep 'keep': hoofd en handen minder vereenvoudigen
        keep = body.vertex_groups.new(name="keep")
        hz = J["neck"].z + 0.02
        for v in body.data.vertices:
            wk = 1.0 if v.co.z > hz else 0.0
            for sd in ("L", "R"):
                if (v.co - J["palm." + sd]).length < 0.11:
                    wk = 0.8
            if wk > 0:
                keep.add([v.index], wk, "REPLACE")
        for poly in body.data.polygons:
            poly.use_smooth = True
        target0 = 24000.0
        r0 = min(1.0, target0 / max(1, tri_count(body)))
        lod0 = decimated_copy(body, "LOD0", r0)
        lod1 = decimated_copy(body, "LOD1", min(1.0, 6000.0 / max(1, tri_count(body))))
        lod2 = decimated_copy(body, "LOD2", min(1.0, 1500.0 / max(1, tri_count(body))))
        bpy.data.objects.remove(body)
        hairs = []
        for k, st in enumerate(HAIR_STYLES):
            h = hair_mesh("HAIR%d" % k, st, s, J, rnd)
            bind(arm, h, head_only=True)
            hairs.append(h)
        name = "human_%s_%s_%d" % (sex, build, int(H * 100))
        path = os.path.join(OUT, name + ".glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=False, export_apply=False,
                                  export_texcoords=True, export_normals=True, export_materials="EXPORT", export_yup=True,
                                  export_skins=True, export_animations=False, export_morph=False)
        print("%-24s hoog %6d  LOD0 %6d  LOD1 %5d  LOD2 %5d  gewichten %s  haar %s" % (
            name, hi, tri_count(lod0), tri_count(lod1), tri_count(lod2), "auto" if ok else "envelope",
            ",".join(str(tri_count(h)) for h in hairs)))
        rows.append("%s %s %s %.2f" % (name, sex, build, H))
        if bi in (2, 8):
            preview(name, lod0, hairs[5 if sex == "f" else 3], J)
    with open(os.path.join(OUT, "humans.txt"), "w", newline="\n") as f:
        f.write("\n".join(rows) + "\n")


main()
