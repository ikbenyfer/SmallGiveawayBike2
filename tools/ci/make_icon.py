"""Maakt het exe-icoon uit het logo: een vierkant uit het midden (de tekst)."""
import sys
from PIL import Image

src, dst = sys.argv[1], sys.argv[2]
im = Image.open(src).convert("RGBA")
w, h = im.size
s = int(h * 0.62)
cx, cy = w // 2 + 40, int(h * 0.47)
ic = im.crop((cx - s // 2, cy - s // 2, cx + s // 2, cy + s // 2))
ic.save(dst, sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
print("icoon:", dst)
