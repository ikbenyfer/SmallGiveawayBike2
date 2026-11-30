"""Wapens voor Small Giveaway Bike II (eigen ontwerpen), gemodelleerd in Blender (headless, in CI).

    blender -b --factory-startup -P tools/blender/weapons.py -- data/models

Coördinaten: loop langs Blender -Y (glTF +Z = vooruit), greep onder de oorsprong (de hand pakt de greep op 0,0,0).
Modellen: wpn_pistol (Hollis P9), wpn_smg (Vektor 45), wpn_rifle (Ranger AR), wpn_shotgun (Brakk 12).
"""
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vehicles import MB  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "data/models"


def barrel(mb, y0, y1, r, z, name="gun_metal"):
    mb.lathe([(r, 0.0), (r, y1 - y0)], Vector((0, y0, z)), Vector((0, 1, 0)), 12, name)
    mb.lathe([(r * 0.6, 0.0), (r * 0.6, 0.004)], Vector((0, y0 - 0.004, z)), Vector((0, 1, 0)), 12, "gun_dark")


def grip(mb, y, z, h=0.11, tilt=0.25, name="gun_grip"):
    for k in range(5):
        t = k / 4
        mb.box((0, y + tilt * h * t, z - h * t), (0.03, 0.045, h / 4 + 0.004), name)


def trigger_guard(mb, y, z):
    pts = [Vector((0, y - 0.045, z)), Vector((0, y - 0.05, z - 0.03)), Vector((0, y - 0.02, z - 0.04)), Vector((0, y + 0.01, z - 0.03))]
    for a, b in zip(pts, pts[1:]):
        mb.tube(a, b, 0.004, "gun_metal", 6)
    mb.box((0, y - 0.025, z - 0.015), (0.006, 0.006, 0.025), "gun_metal")


def pistol(mb):
    mb.box((0, -0.06, 0.035), (0.03, 0.2, 0.035), "gun_metal")        # slede
    for i in range(6):
        mb.box((0, 0.015 + i * 0.008, 0.035), (0.031, 0.003, 0.025), "gun_dark")   # grepen in de slede
    mb.box((0, -0.05, 0.008), (0.028, 0.17, 0.02), "gun_dark")        # frame
    barrel(mb, -0.17, -0.155, 0.006, 0.035)
    mb.box((0, -0.155, 0.056), (0.005, 0.006, 0.006), "gun_dark")     # korrel
    mb.box((0, 0.03, 0.056), (0.016, 0.006, 0.006), "gun_dark")       # vizier
    grip(mb, 0.0, -0.01)
    trigger_guard(mb, -0.02, 0.0)
    mb.box((0, 0.025, -0.115), (0.024, 0.04, 0.012), "gun_dark")      # magazijnbodem


def smg(mb):
    mb.box((0, -0.08, 0.04), (0.04, 0.3, 0.06), "gun_dark")
    barrel(mb, -0.3, -0.23, 0.009, 0.045)
    mb.box((0, -0.04, -0.07), (0.025, 0.035, 0.15), "gun_metal")      # magazijn
    grip(mb, 0.06, 0.0)
    trigger_guard(mb, 0.035, 0.008)
    mb.box((0, 0.13, 0.04), (0.02, 0.18, 0.02), "gun_metal")          # uitklapkolf
    mb.box((0, 0.22, 0.01), (0.022, 0.02, 0.07), "gun_metal")
    mb.box((0, -0.1, 0.08), (0.012, 0.08, 0.012), "gun_metal")        # rail
    mb.box((0, -0.18, 0.02), (0.03, 0.06, 0.04), "gun_grip")          # voorgreep


def rifle(mb):
    mb.box((0, -0.05, 0.045), (0.045, 0.32, 0.07), "gun_dark")       # opbouw
    mb.box((0, -0.32, 0.05), (0.05, 0.25, 0.055), "gun_grip")         # handkap
    for i in range(8):
        mb.box((0, -0.42 + i * 0.03, 0.05), (0.052, 0.008, 0.02), "gun_dark")   # koelsleuven
    barrel(mb, -0.6, -0.44, 0.009, 0.05)
    mb.lathe([(0.014, 0.0), (0.014, 0.04)], Vector((0, -0.64, 0.05)), Vector((0, 1, 0)), 10, "gun_dark")   # vlamdemper
    mb.box((0, -0.02, -0.06), (0.026, 0.05, 0.16), "gun_metal")       # gebogen magazijn
    mb.box((0, -0.005, -0.15), (0.026, 0.05, 0.05), "gun_metal")
    grip(mb, 0.08, 0.0)
    trigger_guard(mb, 0.055, 0.01)
    mb.box((0, 0.24, 0.04), (0.04, 0.22, 0.07), "gun_grip")           # kolf
    mb.box((0, 0.36, 0.01), (0.042, 0.03, 0.13), "gun_dark")
    mb.box((0, -0.05, 0.095), (0.016, 0.22, 0.012), "gun_metal")      # rail
    mb.box((0, -0.06, 0.12), (0.03, 0.08, 0.04), "gun_dark")          # richtkijker-huis
    mb.lathe([(0.016, 0.0), (0.016, 0.08)], Vector((0, -0.1, 0.12)), Vector((0, 1, 0)), 12, "gun_dark")
    mb.box((0, -0.1, 0.12), (0.024, 0.002, 0.024), "gun_glass")


def shotgun(mb):
    barrel(mb, -0.7, -0.1, 0.012, 0.06)
    mb.lathe([(0.013, 0.0), (0.013, 0.45)], Vector((0, -0.55, 0.035)), Vector((0, 1, 0)), 12, "gun_dark")   # buismagazijn
    mb.box((0, -0.3, 0.03), (0.05, 0.16, 0.045), "gun_wood")          # pomp
    for i in range(5):
        mb.box((0, -0.36 + i * 0.03, 0.03), (0.052, 0.006, 0.047), "gun_dark")
    mb.box((0, -0.02, 0.05), (0.048, 0.18, 0.07), "gun_metal")        # behuizing
    grip(mb, 0.08, 0.01, h=0.09)
    trigger_guard(mb, 0.055, 0.015)
    pts = [Vector((0, 0.07, 0.04)), Vector((0, 0.2, 0.02)), Vector((0, 0.36, 0.0))]
    for a, b in zip(pts, pts[1:]):
        mb.box(((a + b) / 2).to_tuple(), (0.045, (b - a).length, 0.08), "gun_wood")   # houten kolf


WEAPONS = {"wpn_pistol": pistol, "wpn_smg": smg, "wpn_rifle": rifle, "wpn_shotgun": shotgun}


def main():
    os.makedirs(OUT, exist_ok=True)
    rows = []
    for name, fn in WEAPONS.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        mb = MB()
        fn(mb)
        mb.build("LOD0")
        path = os.path.join(OUT, name + ".glb")
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=False, export_apply=True,
                                  export_texcoords=True, export_normals=True, export_materials="EXPORT", export_yup=True)
        rows.append("%s weapon" % name)
        print(name, "klaar")
    with open(os.path.join(OUT, "weapons.txt"), "w", newline="\n") as f:
        f.write("\n".join(rows) + "\n")


if __name__ == "__main__":
    main()
