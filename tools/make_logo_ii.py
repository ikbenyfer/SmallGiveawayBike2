"""Maakt het logo van Small Giveaway Bike II uit het logo van deel 1.

Kopieert de echte letter 'I' uit 'BIKE' (met textuur, zwarte rand en rode gloed) twee keer
achter 'BIKE', zodat er 'BIKE II' staat. Deel 1 wordt alleen gelezen, niet veranderd.

    python tools/make_logo_ii.py assets/logo_source_deel1.jpg assets/logo_ii.png
"""
import sys
import numpy as np
from PIL import Image, ImageFilter

src, dst = sys.argv[1], sys.argv[2]
img = Image.open(src).convert('RGB')
a = np.asarray(img).astype(np.float32)
lum = a.mean(2)

# Letter 'I' in 'BIKE' (gemeten): x 638-675, y 437-556. Uitsnede met rand en gloed eromheen.
X0, X1, Y0, Y1 = 616, 698, 418, 578
crop = a[Y0:Y1, X0:X1]
white = (lum[Y0:Y1, X0:X1] > 170).astype(np.uint8) * 255
# alleen de 'I' zelf (niet de randen van B en K, of de onderkant van de regel erboven)
keep = np.zeros_like(white); keep[437 - Y0:557 - Y0, 638 - X0:676 - X0] = 1
white *= keep
m = Image.fromarray(white).filter(ImageFilter.MaxFilter(25)).filter(ImageFilter.GaussianBlur(4))
mask = np.asarray(m).astype(np.float32)[..., None] / 255.0

out = a.copy()
def paste(x, crop, mask):
    h, w = crop.shape[:2]
    reg = out[Y0:Y0 + h, x:x + w]
    out[Y0:Y0 + h, x:x + w] = reg * (1 - mask) + crop * mask

gap = int(sys.argv[3]) if len(sys.argv) > 3 else 46   # ruimte na 'E' (eind x 878)
pitch = 52                                            # afstand tussen de twee I's
x1 = 878 + gap - (638 - X0)
paste(x1, crop, mask)
paste(x1 + pitch, crop[:, ::-1], mask[:, ::-1])       # gespiegeld: andere krassen
Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).save(dst)
print('klaar:', dst)
