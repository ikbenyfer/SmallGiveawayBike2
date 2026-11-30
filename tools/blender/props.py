"""Bomen en straatmeubilair voor Small Giveaway Bike II, gemodelleerd in Blender (headless, in CI).

    blender -b --factory-startup -P tools/blender/props.py -- data/models

Bomen: stam met wortelvoet, recursieve takken (3 niveaus, taps), bladkaarten met alpha in clusters
(materiaal 'leaves'; de shader laat ze in de wind bewegen). Soorten: loofboom (eik-achtig), linde (smal, hoog), den.
Straatmeubilair: sierlijke lantaarnpaal, verkeerslicht, bank, prullenbak, brandkraan, telefooncel, bushokje,
kiosk, hek, container, straatnaambord, fietsenrek, bloembak.
Per model LOD0 en LOD1 (bomen: LOD1 = minder takken en grotere bladkaarten). Voorkant = Blender -Y.
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vehicles import MB, link, mat  # noqa: E402  (zelfde mesh-bouwer)

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "data/models"


# ------------------------------------------------------------------ bomen
def branch(mb, rnd, p, d, length, r0, r1, depth, spec, leaves):
    """Taps toelopende tak als buis met een paar knikken; op het eind takken of bladclusters."""
    segs = 4 if depth == 0 else 3
    pts = [p]
    dd = d.normalized()
    for i in range(segs):
        bend = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-0.3, 0.6))) * spec["wobble"]
        dd = (dd + bend * 0.25 + Vector((0, 0, spec["up"])) * 0.15).normalized()
        pts.append(pts[-1] + dd * length / segs)
    for i in range(segs):
        ra = r0 + (r1 - r0) * i / segs
        rb = r0 + (r1 - r0) * (i + 1) / segs
        a, b = pts[i], pts[i + 1]
        ax = (b - a)
        mb.lathe([(ra, 0.0), (rb, ax.length)], a, ax, 10 if depth == 0 else 6, "bark")
    tip = pts[-1]
    if depth < spec["depth"]:
        n = spec["kids"][depth]
        for k in range(n):
            t = rnd.uniform(0.45, 1.0)
            i = min(segs - 1, int(t * segs))
            base = pts[i].lerp(pts[i + 1], t * segs - i)
            ang = 2 * math.pi * k / n + rnd.uniform(-0.4, 0.4)
            side = Vector((math.cos(ang), math.sin(ang), 0))
            nd = (dd * spec["follow"] + side * (1 - spec["follow"]) + Vector((0, 0, spec["up"]))).normalized()
            branch(mb, rnd, base, nd, length * spec["shrink"] * rnd.uniform(0.8, 1.1), (r0 + r1) * 0.5 * 0.55, r1 * 0.35,
                   depth + 1, spec, leaves)
    else:
        leaves.append((tip, dd))


def leaf_cluster(mb, rnd, c, d, size, n):
    """Bladkaarten: kruisende vlakken met een bladtextuur (alpha), willekeurig gedraaid."""
    for k in range(n):
        o = c + Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-0.6, 1.0))) * size * 0.6
        a = rnd.uniform(0, math.pi)
        u = Vector((math.cos(a), math.sin(a), rnd.uniform(-0.3, 0.3))).normalized() * size
        v = Vector((rnd.uniform(-0.3, 0.3), rnd.uniform(-0.3, 0.3), 1.0)).normalized().cross(u).normalized() * size
        v = (v + Vector((0, 0, size * 0.3)))
        q = [o - u - v, o + u - v, o + u + v, o - u + v]
        nrm = u.cross(v).normalized() * 0.003
        mb.face(q, "leaves")
        mb.face([p - nrm for p in reversed(q)], "leaves")   # achterkant iets verschoven (niet samengevoegd)


TREES = {
    "tree_oak": dict(h=4.2, r=0.26, depth=2, kids=[6, 4], shrink=0.55, follow=0.45, up=0.35, wobble=0.5, leaf=0.55, nleaf=9),
    "tree_linden": dict(h=6.5, r=0.22, depth=2, kids=[7, 3], shrink=0.45, follow=0.7, up=0.7, wobble=0.3, leaf=0.45, nleaf=8),
    "tree_pine": dict(h=9.0, r=0.2, depth=1, kids=[14], shrink=0.3, follow=0.1, up=-0.25, wobble=0.15, leaf=0.5, nleaf=7),
}


def build_tree(name, spec, seed, lod):
    rnd = random.Random(seed)
    mb = MB()
    # wortelvoet
    mb.lathe([(spec["r"] * 1.9, -0.05), (spec["r"] * 1.35, 0.15), (spec["r"] * 1.05, 0.5)], Vector((0, 0, 0)), Vector((0, 0, 1)), 12, "bark")
    leaves = []
    sp = dict(spec)
    if lod == 1:
        sp["kids"] = [max(3, k // 2) for k in spec["kids"]]
    if name == "tree_pine":
        # den: rechte stam, kransen van hangende takken
        mb.lathe([(spec["r"], 0.4), (spec["r"] * 0.15, spec["h"])], Vector((0, 0, 0)), Vector((0, 0, 1)), 10, "bark")
        rings = 9 if lod == 0 else 5
        for k in range(rings):
            z = 2.0 + k * (spec["h"] - 2.4) / rings
            ln = (1.0 - k / rings) * 2.6 + 0.5
            for j in range(7 if lod == 0 else 4):
                a = j * 2 * math.pi / 7 + k
                d = Vector((math.cos(a), math.sin(a), -0.25)).normalized()
                p = Vector((0, 0, z))
                mb.tube(p, p + d * ln, 0.04 * (1 - k / rings) + 0.015, "bark", 5)
                for t in (0.45, 0.8, 1.0):
                    leaves.append((p + d * ln * t, d))
        for c, d in leaves:
            leaf_cluster(mb, rnd, c, d, spec["leaf"] * (1.4 if lod else 1.0), spec["nleaf"] if lod == 0 else 3)
        return mb
    branch(mb, rnd, Vector((0, 0, 0.3)), Vector((0, 0, 1)), spec["h"] * 0.55, spec["r"], spec["r"] * 0.6, 0, sp, leaves)
    for c, d in leaves:
        leaf_cluster(mb, rnd, c, d, spec["leaf"] * (1.5 if lod else 1.0), spec["nleaf"] if lod == 0 else 3)
    return mb


# ------------------------------------------------------------------ straatmeubilair
def lamppost(mb):
    """Sierlijke gietijzeren lantaarnpaal (6 m) met een armatuur aan een gebogen arm."""
    mb.lathe([(0.16, 0.0), (0.16, 0.08), (0.12, 0.12), (0.12, 0.35), (0.09, 0.4), (0.075, 0.7), (0.065, 2.5), (0.06, 5.6), (0.05, 6.0)],
             Vector((0, 0, 0)), Vector((0, 0, 1)), 14, "metal_green")
    for z in (0.5, 2.6):
        mb.lathe([(0.09, z), (0.11, z + 0.03), (0.09, z + 0.06)], Vector((0, 0, 0)), Vector((0, 0, 1)), 14, "metal_green")
    pts = [Vector((0, 0, 5.9))]
    for i in range(1, 9):
        a = i / 8 * math.pi / 2
        pts.append(Vector((0, -math.sin(a) * 1.1, 5.9 + math.sin(a * 2) * 0.25)))
    for a, b in zip(pts, pts[1:]):
        mb.tube(a, b, 0.035, "metal_green", 8)
    head = pts[-1]
    mb.lathe([(0.03, 0.0), (0.22, -0.12), (0.26, -0.18), (0.0, -0.2)], head, Vector((0, 0, 1)), 16, "metal_green")
    mb.lathe([(0.2, -0.19), (0.12, -0.3), (0.0, -0.32)], head, Vector((0, 0, 1)), 16, "lamp_glass")


def traffic_light(mb):
    mb.lathe([(0.09, 0.0), (0.07, 0.1), (0.07, 4.6)], Vector((0, 0, 0)), Vector((0, 0, 1)), 12, "metal_black")
    mb.tube(Vector((0, 0, 4.5)), Vector((0, -3.5, 4.6)), 0.06, "metal_black", 10)
    for x, y, z in ((0, -0.25, 2.6), (0, -3.3, 4.2)):
        mb.box((x, y, z), (0.3, 0.25, 0.85), "metal_black")
        for k, m in enumerate(("light_red", "light_amber", "light_green")):
            c = Vector((x, y - 0.13, z + 0.26 - k * 0.26))
            mb.lathe([(0.0, 0.0), (0.09, 0.0), (0.09, 0.02)], c, Vector((0, -1, 0)), 14, m)
            mb.lathe([(0.11, 0.0), (0.11, 0.12)], c + Vector((0, 0, 0.04)), Vector((0, -1, 0)), 10, "metal_black")


def bench(mb):
    for x in (-0.8, 0.8):
        mb.box((x, 0, 0.22), (0.06, 0.5, 0.44), "metal_black")
        mb.box((x, 0.2, 0.62), (0.05, 0.06, 0.4), "metal_black")
    for k in range(4):
        mb.box((0, -0.18 + k * 0.12, 0.45), (1.8, 0.09, 0.035), "wood")
    for k in range(3):
        mb.box((0, 0.24, 0.58 + k * 0.11), (1.8, 0.035, 0.08), "wood")


def bin_(mb):
    mb.lathe([(0.0, 0.0), (0.24, 0.0), (0.26, 0.85), (0.28, 0.88), (0.22, 0.9), (0.0, 0.9)], Vector((0, 0, 0)), Vector((0, 0, 1)), 18, "metal_green")
    mb.lathe([(0.1, 0.9), (0.1, 0.95), (0.0, 0.97)], Vector((0, 0, 0)), Vector((0, 0, 1)), 12, "metal_green")


def hydrant(mb):
    mb.lathe([(0.15, 0.0), (0.12, 0.06), (0.11, 0.55), (0.13, 0.6), (0.1, 0.72), (0.04, 0.8)], Vector((0, 0, 0)), Vector((0, 0, 1)), 14, "paint_red")
    for d in (Vector((1, 0, 0)), Vector((-1, 0, 0)), Vector((0, -1, 0))):
        mb.lathe([(0.05, 0.0), (0.05, 0.12), (0.06, 0.14)], Vector((0, 0, 0.45)) + d * 0.1, d, 10, "paint_red")


def phone_booth(mb):
    w, h = 0.95, 2.4
    for sx in (-1, 1):
        mb.box((sx * w / 2, 0, h / 2), (0.06, w, h), "paint_red")
        mb.box((0, sx * w / 2, h / 2), (w, 0.06, h), "paint_red")
    for z in (0.8, 1.3, 1.8):
        mb.box((0, -w / 2, z), (w, 0.07, 0.04), "paint_red")
    mb.box((0, -w / 2 + 0.01, 1.35), (w - 0.1, 0.02, 1.4), "glass")
    mb.box((0, 0, h + 0.06), (w + 0.1, w + 0.1, 0.12), "paint_red")
    mb.box((0, -w / 2 - 0.01, h - 0.12), (0.7, 0.02, 0.12), "sign_white")
    mb.box((0, w / 2 - 0.1, 1.4), (0.25, 0.1, 0.35), "metal_black")


def bus_stop(mb):
    L, D, H = 3.6, 1.4, 2.4
    for x in (-L / 2, L / 2):
        for y in (-D / 2 + 0.1, D / 2):
            mb.box((x, y, H / 2), (0.08, 0.08, H), "alu")
    mb.box((0, D / 2, H / 2 + 0.1), (L, 0.03, H - 0.4), "glass")
    mb.box((L / 2, 0, H / 2 + 0.1), (0.03, D, H - 0.4), "glass")
    mb.box((0, 0.05, H + 0.05), (L + 0.3, D + 0.3, 0.1), "alu")
    mb.box((0, D / 2 - 0.25, 0.45), (L * 0.7, 0.35, 0.05), "wood")
    mb.box((-L / 2 - 0.2, D / 2, 1.2), (0.3, 0.06, 1.8), "sign_white")


def kiosk(mb):
    mb.box((0, 0, 1.2), (2.4, 2.0, 2.4), "wood")
    mb.box((0, -1.01, 1.4), (1.8, 0.03, 1.0), "glass")
    mb.box((0, -1.2, 1.0), (2.2, 0.4, 0.06), "wood")
    roof = [Vector((-1.4, -1.25, 2.4)), Vector((1.4, -1.25, 2.4)), Vector((1.4, 1.15, 2.7)), Vector((-1.4, 1.15, 2.7))]
    mb.face(roof, "metal_green")
    mb.face([p - Vector((0, 0, 0.01)) for p in reversed(roof)], "metal_green")
    mb.box((0, -1.05, 2.25), (2.2, 0.06, 0.3), "sign_white")


def fence(mb):
    for i in range(6):
        x = -1.25 + i * 0.5
        mb.box((x, 0, 0.6), (0.04, 0.04, 1.2), "metal_black")
        mb.lathe([(0.03, 0.0), (0.0, 0.1)], Vector((x, 0, 1.2)), Vector((0, 0, 1)), 6, "metal_black")
    for z in (0.15, 1.05):
        mb.box((0, 0, z), (2.6, 0.03, 0.04), "metal_black")


def dumpster(mb):
    mb.box((0, 0, 0.7), (1.9, 1.1, 1.1), "metal_green")
    mb.box((0, 0.02, 1.3), (1.95, 1.15, 0.08), "plastic_black")
    for x in (-0.8, 0.8):
        for y in (-0.45, 0.45):
            mb.lathe([(0.07, -0.03), (0.07, 0.03)], Vector((x, y, 0.08)), Vector((1, 0, 0)), 10, "plastic_black")
    mb.box((0, -0.56, 0.9), (1.7, 0.03, 0.08), "metal_green")


def street_sign(mb):
    mb.lathe([(0.04, 0.0), (0.04, 2.9)], Vector((0, 0, 0)), Vector((0, 0, 1)), 10, "alu")
    mb.box((0.35, 0, 2.75), (0.7, 0.03, 0.18), "sign_green")
    mb.box((0, 0.35, 2.52), (0.03, 0.7, 0.18), "sign_green")


def bike_rack(mb):
    for i in range(4):
        x = -0.9 + i * 0.6
        pts = [Vector((x, -0.35, 0)), Vector((x, -0.35, 0.65)), Vector((x, -0.2, 0.8)), Vector((x, 0.2, 0.8)), Vector((x, 0.35, 0.65)), Vector((x, 0.35, 0))]
        for a, b in zip(pts, pts[1:]):
            mb.tube(a, b, 0.025, "alu", 8)


def planter(mb):
    mb.box((0, 0, 0.3), (1.6, 0.6, 0.6), "concrete")
    mb.box((0, 0, 0.58), (1.45, 0.45, 0.06), "dirt")


PROPS = {"prop_lamppost": lamppost, "prop_traffic_light": traffic_light, "prop_bench": bench, "prop_bin": bin_,
         "prop_hydrant": hydrant, "prop_phone_booth": phone_booth, "prop_bus_stop": bus_stop, "prop_kiosk": kiosk,
         "prop_fence": fence, "prop_dumpster": dumpster, "prop_street_sign": street_sign, "prop_bike_rack": bike_rack,
         "prop_planter": planter}


def export(name):
    path = os.path.join(OUT, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=False, export_apply=True,
                              export_texcoords=True, export_normals=True, export_materials="EXPORT", export_yup=True)
    tris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in bpy.context.scene.objects if o.type == "MESH")
    print("%-20s %6d driehoeken" % (name, tris))


def preview_all(names):
    """Eén Cycles-weergave met alle props naast elkaar (om te beoordelen)."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    prev = os.path.join(os.path.dirname(OUT.rstrip("/")), "previews")
    os.makedirs(prev, exist_ok=True)
    x = 0.0
    for n in names:
        bpy.ops.import_scene.gltf(filepath=os.path.join(OUT, n + ".glb"))
        for o in bpy.context.selected_objects:
            if o.name.startswith("LOD1"):
                o.hide_render = True
            o.location.x += x
        x += 4.5 if "tree" in n else 3.0
    cols = {"bark": (0.18, 0.12, 0.08), "leaves": (0.12, 0.3, 0.06), "metal_green": (0.05, 0.12, 0.08), "metal_black": (0.03, 0.03, 0.03),
            "wood": (0.4, 0.25, 0.12), "paint_red": (0.5, 0.04, 0.03), "glass": (0.6, 0.7, 0.75), "alu": (0.6, 0.6, 0.62)}
    for m in bpy.data.materials:
        m.use_nodes = True
        b = m.node_tree.nodes.get("Principled BSDF")
        if b:
            c = cols.get(m.name, (0.5, 0.5, 0.5))
            b.inputs["Base Color"].default_value = (c[0], c[1], c[2], 1)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 16
    sc.cycles.device = "CPU"
    sc.render.resolution_x, sc.render.resolution_y = 1600, 600
    w = bpy.data.worlds.new("w")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.5, 0.55, 0.6, 1)
    sc.world = w
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(45), 0, math.radians(30))
    link(sun)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    link(cam)
    sc.camera = cam
    cam.location = (x / 2, -x * 0.42, 5.0)
    cam.data.lens = 35
    d = (Vector((x / 2, 0, 2.0)) - Vector(cam.location)).normalized()
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.join(prev, "props_overzicht.png")
    bpy.ops.render.render(write_still=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    rows = []
    for name, spec in TREES.items():
        for v in range(2):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            nm = "%s_%d" % (name, v)
            for lod in range(2):
                build_tree(name, spec, 100 + v * 17 + len(name), lod).build("LOD%d" % lod)
            export(nm)
            rows.append("%s tree" % nm)
    for name, fn in PROPS.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        mb = MB()
        fn(mb)
        mb.build("LOD0")
        export(name)
        rows.append("%s prop" % name)
    with open(os.path.join(OUT, "props.txt"), "w", newline="\n") as f:
        f.write("\n".join(rows) + "\n")
    preview_all([r.split()[0] for r in rows if r.endswith("tree")][::2] + [r.split()[0] for r in rows if r.endswith("prop")])


main()
