#!/usr/bin/env python3
"""Zet Small Giveaway Bike II als 'niet-Steam-game' in de Steam-bibliotheek (Steam Deck / Linux).

Schrijft een snelkoppeling in elke ~/.steam/steam/userdata/<id>/config/shortcuts.vdf (binaire VDF)
en zet de afbeeldingen (grid, hero, logo, icoon) klaar. Steam moet DICHT zijn tijdens het schrijven,
anders overschrijft Steam het bestand bij afsluiten; install.sh regelt dat.

    python3 add_to_steam.py <installatiemap>
"""
import binascii
import glob
import os
import re
import shutil
import struct
import sys

NAME = "Small Giveaway Bike II"


def s(key, val):   # tekstveld
    return b"\x01" + key.encode() + b"\x00" + val.encode("utf-8") + b"\x00"


def i32(key, val):  # 32-bit veld
    return b"\x02" + key.encode() + b"\x00" + struct.pack("<i", val)


def shortcut_id(exe, name):
    """Zelfde berekening als Steam: crc32(exe + naam) | 0x80000000."""
    return (binascii.crc32((exe + name).encode("utf-8")) & 0xFFFFFFFF) | 0x80000000


def entry(idx, appid, exe, start_dir, icon):
    signed = struct.unpack("<i", struct.pack("<I", appid))[0]
    b = b"\x00" + str(idx).encode() + b"\x00"
    b += i32("appid", signed)
    b += s("AppName", NAME) + s("Exe", exe) + s("StartDir", start_dir) + s("icon", icon)
    b += s("ShortcutPath", "") + s("LaunchOptions", "")
    b += i32("IsHidden", 0) + i32("AllowDesktopConfig", 1) + i32("AllowOverlay", 1) + i32("OpenVR", 0)
    b += i32("Devkit", 0) + s("DevkitGameID", "") + i32("DevkitOverrideAppID", 0) + i32("LastPlayTime", 0)
    b += s("FlatpakAppID", "")
    b += b"\x00tags\x00" + b"\x01" + b"0\x00" + b"Small Giveaway Bike\x00" + b"\x08"
    b += b"\x08"
    return b


def steam_roots():
    home = os.path.expanduser("~")
    cands = [os.path.join(home, ".steam", "steam"), os.path.join(home, ".local", "share", "Steam"),
             os.path.join(home, ".var", "app", "com.valvesoftware.Steam", ".local", "share", "Steam")]
    seen, out = set(), []
    for c in cands:
        r = os.path.realpath(c)
        if os.path.isdir(os.path.join(r, "userdata")) and r not in seen:
            seen.add(r)
            out.append(r)
    return out


def main():
    inst = os.path.abspath(sys.argv[1])
    exe = '"' + os.path.join(inst, "start.sh") + '"'
    start_dir = '"' + inst + '"'
    icon = os.path.join(inst, "steam", "icon.png")
    appid = shortcut_id(exe, NAME)
    roots = steam_roots()
    if not roots:
        print("Geen Steam-map gevonden (userdata). Start Steam eerst een keer.")
        return 1
    n = 0
    for root in roots:
        for user in glob.glob(os.path.join(root, "userdata", "*")):
            if not os.path.basename(user).isdigit() or os.path.basename(user) == "0":
                continue
            cfg = os.path.join(user, "config")
            os.makedirs(cfg, exist_ok=True)
            path = os.path.join(cfg, "shortcuts.vdf")
            data = open(path, "rb").read() if os.path.exists(path) else b""
            if NAME.encode() in data:
                print("staat al in de bibliotheek van gebruiker", os.path.basename(user))
            else:
                if not data.startswith(b"\x00shortcuts\x00") or not data.endswith(b"\x08\x08"):
                    if data:
                        shutil.copy(path, path + ".bak")
                    data = b"\x00shortcuts\x00\x08\x08"
                idx = [int(m) for m in re.findall(rb"\x00(\d+)\x00\x02appid\x00", data, re.IGNORECASE)]
                new = entry(max(idx) + 1 if idx else 0, appid, exe, start_dir, icon)
                if os.path.exists(path):
                    shutil.copy(path, path + ".sgb2.bak")
                data = data[:-2] + new + b"\x08\x08"
                open(path, "wb").write(data)
                print("toegevoegd aan de bibliotheek van gebruiker", os.path.basename(user))
            # afbeeldingen voor de bibliotheek
            grid = os.path.join(cfg, "grid")
            os.makedirs(grid, exist_ok=True)
            art = os.path.join(inst, "steam")
            for src, dst in (("grid_p.png", "%dp.png"), ("grid.png", "%d.png"), ("hero.png", "%d_hero.png"), ("logo.png", "%d_logo.png")):
                if os.path.exists(os.path.join(art, src)):
                    shutil.copy(os.path.join(art, src), os.path.join(grid, dst % appid))
            n += 1
    return 0 if n else 1


if __name__ == "__main__":
    sys.exit(main())
