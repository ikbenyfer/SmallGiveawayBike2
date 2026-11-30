"""Afbeeldingen voor de Steam-bibliotheek (grid, hero, logo, icoon) uit het logo; draait in CI."""
import sys
from PIL import Image, ImageDraw, ImageFilter

logo = Image.open(sys.argv[1]).convert("RGBA")
out = sys.argv[2]


def canvas(w, h):
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    for y in range(h):   # donkere, natte avondlucht
        t = y / max(1, h - 1)
        d.line([(0, y), (w, y)], fill=(int(18 + 40 * t), int(20 + 22 * t), int(30 + 10 * t)))
    return im


def put(im, scale):
    l = logo.copy()
    l.thumbnail((int(im.width * scale), int(im.height * scale)))
    im.paste(l, ((im.width - l.width) // 2, (im.height - l.height) // 2), l)
    return im


put(canvas(600, 900), 0.9).save(out + "/grid_p.png")
put(canvas(920, 430), 0.8).save(out + "/grid.png")
put(canvas(1920, 620), 0.55).filter(ImageFilter.GaussianBlur(1)).save(out + "/hero.png")
l = logo.copy(); l.thumbnail((1280, 720)); l.save(out + "/logo.png")
ic = logo.copy(); ic.thumbnail((256, 256)); sq = Image.new("RGBA", (256, 256), (0, 0, 0, 0)); sq.paste(ic, ((256 - ic.width) // 2, (256 - ic.height) // 2), ic); sq.save(out + "/icon.png")
