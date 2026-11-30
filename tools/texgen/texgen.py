"""Procedurele PBR-textures voor Small Giveaway Bike II (draait in CI).

Per materiaal drie naadloos herhalende PNG's in data/textures/:
    <naam>_a.png   albedo (sRGB)
    <naam>_n.png   normal map (tangent space, OpenGL: groen = omhoog)
    <naam>_m.png   R = AO, G = ruwheid, B = metaal
Plus data/textures/materials.txt: naam en hoeveel meter één herhaling beslaat.

    python tools/texgen/texgen.py data/textures [--size 1024] [--only naam]
"""
import os
import sys
import time

import numpy as np
from PIL import Image

N = 1024


# ------------------------------------------------------------------ naadloze ruis
def rng(seed):
    return np.random.default_rng(seed)


def value_noise(period, seed, n=None):
    """Naadloze value noise: `period` cellen per textuur, glad (smoothstep) geïnterpoleerd."""
    n = n or N
    g = rng(seed).random((period, period)).astype(np.float32)
    c = np.arange(n, dtype=np.float32) * period / n
    i0 = np.floor(c).astype(int) % period
    i1 = (i0 + 1) % period
    f = c - np.floor(c)
    f = f * f * (3 - 2 * f)
    a = g[i0][:, i0]
    b = g[i0][:, i1]
    cc = g[i1][:, i0]
    d = g[i1][:, i1]
    fx = f[None, :]
    fy = f[:, None]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (cc * (1 - fx) + d * fx) * fy


def fbm(period, seed, octaves=5, gain=0.5, n=None):
    s = np.zeros((n or N, n or N), np.float32)
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        p = period * (2 ** o)
        if p > (n or N):
            break
        s += amp * value_noise(p, seed + o * 101, n)
        tot += amp
        amp *= gain
    return s / tot


def voronoi(cells, seed, n=None):
    """Naadloze voronoi: (afstand tot dichtstbijzijnde punt, afstand tot de rand, cel-id), in celgrootte."""
    n = n or N
    r = rng(seed)
    pts = r.random((cells, cells, 2)).astype(np.float32)
    ids = r.random((cells, cells)).astype(np.float32)
    c = np.arange(n, dtype=np.float32) * cells / n
    py, px = np.meshgrid(c, c, indexing="ij")
    cy, cx = np.floor(py).astype(int), np.floor(px).astype(int)
    d1 = np.full((n, n), 9.0, np.float32)
    d2 = np.full((n, n), 9.0, np.float32)
    cid = np.zeros((n, n), np.float32)
    for oy in (-1, 0, 1):
        for ox in (-1, 0, 1):
            ny, nx = cy + oy, cx + ox
            p = pts[ny % cells, nx % cells]
            dy = ny + p[..., 1] - py
            dx = nx + p[..., 0] - px
            d = np.sqrt(dx * dx + dy * dy)
            closer = d < d1
            d2 = np.where(closer, d1, np.minimum(d2, d))
            cid = np.where(closer, ids[ny % cells, nx % cells], cid)
            d1 = np.where(closer, d, d1)
    return d1, d2 - d1, cid


def coords(n=None):
    n = n or N
    c = (np.arange(n, dtype=np.float32) + 0.5) / n
    return np.meshgrid(c, c, indexing="ij")   # (y, x) in 0..1


def sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def lerp(a, b, t):
    return a + (b - a) * t


def col(*rgb):
    return np.array(rgb, np.float32) / 255.0


def mix_col(c0, c1, t):
    return c0[None, None, :] * (1 - t[..., None]) + c1[None, None, :] * t[..., None]


# ------------------------------------------------------------------ uitvoer
def normal_from_height(h, strength):
    """Hoogte (0..1, in 'texels x strength') -> tangent-space normal (naadloos, met wrap)."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    # de engine uploadt de bovenste rij eerst (v loopt omlaag in het beeld) en leidt de bitangent af uit +v
    nx, ny, nz = -dx, -dy, np.ones_like(h)
    l = np.sqrt(nx * nx + ny * ny + nz * nz)
    return np.stack([nx / l, ny / l, nz / l], -1)


def cavity_ao(h, radius=6):
    """Simpele AO uit de hoogte: lager dan de omgeving = donkerder."""
    blur = h.copy()
    k = 0
    for s in (radius // 2, radius):
        for dy, dx in ((s, 0), (-s, 0), (0, s), (0, -s), (s, s), (-s, -s), (s, -s), (-s, s)):
            blur = blur + np.roll(np.roll(h, dy, 0), dx, 1)
            k += 1
    blur /= (k + 1)
    return np.clip(1.0 - np.maximum(blur - h, 0) * 6.0, 0.35, 1.0)


def save(outdir, name, albedo, height, rough, metal, nstrength, ao_extra=None, alpha=None):
    albedo = np.clip(albedo, 0, 1)
    ao = cavity_ao(height)
    if ao_extra is not None:
        ao = ao * ao_extra
    a8 = (albedo * 255 + 0.5).astype(np.uint8)
    if alpha is not None:
        a8 = np.concatenate([a8, (np.clip(alpha, 0, 1)[..., None] * 255 + 0.5).astype(np.uint8)], -1)
    Image.fromarray(a8).save(os.path.join(outdir, name + "_a.png"), optimize=False, compress_level=6)
    nrm = normal_from_height(height, nstrength)
    Image.fromarray(((nrm * 0.5 + 0.5) * 255 + 0.5).astype(np.uint8)).save(os.path.join(outdir, name + "_n.png"), compress_level=6)
    m = np.stack([ao, np.clip(rough, 0.02, 1), np.clip(metal, 0, 1)], -1)
    Image.fromarray((m * 255 + 0.5).astype(np.uint8)).save(os.path.join(outdir, name + "_m.png"), compress_level=6)


# ------------------------------------------------------------------ materialen
def asphalt(out):
    y, x = coords()
    base = fbm(8, 11, 6)
    grit = value_noise(N // 3, 12) * 0.6 + value_noise(N // 6, 13) * 0.4
    speck = (grit > 0.78).astype(np.float32) * 0.6 + (grit < 0.16).astype(np.float32) * -0.4
    tone = 0.20 + 0.06 * (base - 0.5) + 0.05 * speck
    # scheuren: voronoi-randen, alleen waar een grote ruiskaart het toelaat
    _, edge, _ = voronoi(5, 14)
    mask = sstep(0.55, 0.7, fbm(3, 15, 3))
    crack = (1 - sstep(0.0, 0.025 + 0.015 * value_noise(64, 16), edge)) * mask
    # reparatieplekken (donker, glad) en olievlekken
    patch = sstep(0.62, 0.66, fbm(4, 17, 4))
    oil = sstep(0.68, 0.8, fbm(6, 18, 5)) * (1 - patch)
    tone = tone * (1 - 0.25 * patch) * (1 - 0.45 * oil) * (1 - 0.7 * crack)
    albedo = np.stack([tone * 1.0, tone * 1.0, tone * 1.04], -1)
    height = grit * 0.5 + base * 0.3 - crack * 0.8 + patch * 0.1
    rough = 0.88 - 0.12 * patch - 0.45 * oil + 0.05 * speck
    save(out, "asphalt", albedo, height, rough, np.zeros_like(tone), 6.0)
    return 4.0


def sidewalk(out):
    y, x = coords()
    tiles = 4                                  # 4 x 4 tegels van 0,6 m
    ty, tx = y * tiles, x * tiles
    fy, fx = ty - np.floor(ty), tx - np.floor(tx)
    tid = (np.floor(ty) * 7 + np.floor(tx) * 13) % 17 / 17.0
    edge = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy))
    wob = (value_noise(96, 21) - 0.5) * 0.012
    joint = 1 - sstep(0.012, 0.028, edge + wob)
    bevel = sstep(0.0, 0.06, edge + wob)
    n = fbm(16, 22, 5)
    tone = 0.52 + 0.08 * (tid - 0.5) + 0.08 * (n - 0.5)
    dirt = sstep(0.5, 0.85, fbm(5, 23, 4)) * 0.25
    tone = tone * (1 - dirt) * (1 - 0.55 * joint)
    gum = (value_noise(200, 24) > 0.93).astype(np.float32) * (1 - joint)
    tone = tone * (1 - 0.3 * gum)
    albedo = np.stack([tone * 1.0, tone * 0.98, tone * 0.94], -1)
    height = bevel * 0.7 + n * 0.25 + value_noise(N // 4, 25) * 0.1
    rough = 0.8 + 0.15 * joint - 0.1 * gum
    save(out, "sidewalk", albedo, height, rough, np.zeros_like(tone), 5.0, ao_extra=1 - 0.4 * joint)
    return 2.4


def brick(out, name, c_main, c_alt, c_mortar, seed):
    y, x = coords()
    courses, per = 12, 4                        # 0,9 m: 12 lagen, 4 stenen per laag
    ry = y * courses
    row = np.floor(ry)
    fy = ry - row
    rx = x * per + (row % 2) * 0.5
    bx = np.floor(rx)
    fx = rx - bx
    bid = np.mod(bx * 31.7 + row * 17.3, 97.0) / 97.0
    mort_w, mort_h = 0.045, 0.13
    wob = (value_noise(120, seed) - 0.5) * 0.03
    ex = np.minimum(fx, 1 - fx) / mort_w
    ey = np.minimum(fy, 1 - fy) / mort_h
    e = np.minimum(ex, ey) + wob * 10
    mortar = 1 - sstep(0.9, 1.25, e)
    chip = sstep(0.72, 0.8, value_noise(180, seed + 1)) * (1 - sstep(1.2, 2.2, e))
    mortar = np.maximum(mortar, chip * 0.9)
    var = (bid - 0.5)
    burnt = (bid > 0.86).astype(np.float32)
    n = fbm(32, seed + 2, 5)
    t = np.clip(0.5 + var * 0.9 + (n - 0.5) * 0.6, 0, 1)
    b_col = mix_col(c_main, c_alt, t) * (1 - 0.45 * burnt[..., None])
    b_col = b_col * (0.85 + 0.3 * value_noise(N // 5, seed + 3))[..., None]
    m_col = c_mortar[None, None, :] * (0.85 + 0.3 * fbm(64, seed + 4, 3))[..., None]
    albedo = b_col * (1 - mortar[..., None]) + m_col * mortar[..., None]
    # roet en vuil, vooral in banen naar beneden
    grime = sstep(0.45, 0.9, fbm(3, seed + 5, 4) * 0.6 + value_noise(6, seed + 6) * 0.4)
    albedo = albedo * (1 - 0.35 * grime)[..., None]
    height = (1 - mortar) * (0.75 + 0.25 * sstep(0, 3, e)) + n * 0.15 + value_noise(N // 3, seed + 7) * 0.08
    rough = 0.85 + 0.1 * mortar
    save(out, name, albedo, height, rough, np.zeros_like(t), 7.0, ao_extra=1 - 0.35 * mortar)
    return 0.9


def concrete(out):
    n = fbm(6, 31, 6)
    pores = (value_noise(N // 2, 32) > 0.83).astype(np.float32)
    y, x = coords()
    # verticale strepen van regenwater + bekistingsnaden
    streak = fbm(2, 33, 3)[:, :1] * 0 + value_noise(24, 34)[0:1, :] * sstep(0.2, 1.0, y)
    seam = 1 - sstep(0.0, 0.004, np.abs(y - 0.5))
    tone = 0.50 + 0.10 * (n - 0.5) - 0.12 * pores - 0.10 * streak * 0.6 - 0.12 * seam
    albedo = np.stack([tone, tone * 0.99, tone * 0.96], -1)
    height = n * 0.4 - pores * 0.5 - seam * 0.6 + value_noise(N // 4, 35) * 0.1
    save(out, "concrete", albedo, height, 0.9 - 0.08 * n, np.zeros_like(tone), 4.0)
    return 2.0


def plaster(out):
    n = fbm(10, 41, 6)
    fine = value_noise(N // 3, 42)
    _, edge, _ = voronoi(3, 43)
    crack = (1 - sstep(0.0, 0.012, edge)) * sstep(0.6, 0.7, fbm(2, 44, 3))
    tone = 0.72 + 0.06 * (n - 0.5) - 0.3 * crack
    stain = sstep(0.5, 0.9, fbm(3, 45, 4))
    tone = tone * (1 - 0.18 * stain)
    albedo = np.stack([tone * 1.0, tone * 0.96, tone * 0.88], -1)
    height = n * 0.5 + fine * 0.25 - crack
    save(out, "plaster", albedo, height, 0.92 - 0.05 * fine, np.zeros_like(tone), 4.5)
    return 2.0


def metal_painted(out, name, c_paint, seed):
    n = fbm(8, seed, 5)
    y, x = coords()
    scratch_l = value_noise(N // 2, seed + 1, None)
    # krassen: dunne lijnen langs x (uitgerekte ruis)
    sx = value_noise(4, seed + 2)
    line = np.abs(np.sin((y * 90 + sx * 6) * np.pi))
    scratch = (line > 0.995).astype(np.float32) * sstep(0.6, 0.8, value_noise(12, seed + 3))
    chip = sstep(0.78, 0.82, fbm(12, seed + 4, 4))
    bare = np.clip(scratch + chip, 0, 1)
    rust = sstep(0.7, 0.9, fbm(5, seed + 5, 5)) * chip
    paint = c_paint[None, None, :] * (0.9 + 0.2 * n)[..., None]
    metal_c = col(150, 150, 152)[None, None, :] * np.ones_like(paint)
    rust_c = col(110, 55, 25)[None, None, :] * np.ones_like(paint)
    albedo = paint * (1 - bare[..., None]) + metal_c * bare[..., None]
    albedo = albedo * (1 - rust[..., None]) + rust_c * rust[..., None]
    height = 0.5 + 0.2 * n - 0.3 * chip - 0.2 * scratch + 0.05 * scratch_l
    rough = 0.42 + 0.1 * n - 0.15 * bare + 0.45 * rust
    metal = bare * (1 - rust)
    save(out, name, albedo, height, rough, metal, 3.0)
    return 1.5


def rust(out):
    n = fbm(6, 51, 6)
    flake = value_noise(N // 4, 52)
    t = np.clip(n * 1.2 - 0.1, 0, 1)
    albedo = mix_col(col(70, 30, 14), col(150, 75, 30), t) * (0.8 + 0.3 * flake)[..., None]
    height = n * 0.6 + flake * 0.4
    metal = sstep(0.75, 0.85, 1 - n) * 0.6
    save(out, "rust", albedo, height, 0.85 + 0.1 * flake - 0.3 * metal, metal, 6.0)
    return 1.0


def glass(out):
    smudge = fbm(6, 61, 5)
    dust = sstep(0.5, 0.95, fbm(3, 62, 4))
    tone = 0.03 + 0.02 * dust
    albedo = np.stack([tone, tone * 1.05, tone * 1.12], -1)
    height = smudge * 0.05
    rough = 0.04 + 0.12 * sstep(0.55, 0.8, smudge) + 0.25 * dust
    save(out, "glass", albedo, height, rough, np.zeros_like(tone), 1.0)
    return 1.5


def wood(out):
    y, x = coords()
    planks = 6
    py = y * planks
    pid = np.floor(py)
    fy = py - pid
    off = (pid * 0.37) % 1.0
    grain_n = value_noise(8, 71)
    g = np.sin((fy * 18 + grain_n * 6 + off * 40) * np.pi * 2 + value_noise(64, 72) * 3)
    fine = value_noise(N // 2, 73)
    rings = 0.5 + 0.5 * g
    seam = 1 - sstep(0.0, 0.02, np.minimum(fy, 1 - fy))
    endseam = 1 - sstep(0.0, 0.004, np.abs(((x + off) % 1.0) - 0.5))
    tint = (pid * 0.61) % 1.0
    albedo = mix_col(col(92, 60, 36), col(150, 104, 62), np.clip(rings * 0.6 + tint * 0.4, 0, 1))
    albedo = albedo * (0.85 + 0.2 * fine)[..., None] * (1 - 0.6 * np.maximum(seam, endseam))[..., None]
    height = rings * 0.2 + fine * 0.1 - np.maximum(seam, endseam) * 0.8
    save(out, "wood", albedo, height, 0.7 + 0.15 * fine, np.zeros_like(fy), 4.0)
    return 1.8


def roof_tiles(out):
    y, x = coords()
    rows, per = 10, 6
    ry = y * rows
    row = np.floor(ry)
    fy = ry - row
    rx = x * per + (row % 2) * 0.5
    bx = np.floor(rx)
    fx = rx - bx
    bid = np.mod(bx * 13.1 + row * 7.7, 23.0) / 23.0
    curve = np.sin(fx * np.pi) ** 0.6
    lap = sstep(0.0, 0.9, fy)                 # onderkant van elke pan ligt hoger (overlap)
    edge = np.minimum(fx, 1 - fx)
    gap = 1 - sstep(0.0, 0.05, edge)
    albedo = mix_col(col(120, 48, 30), col(160, 72, 44), bid) * (0.8 + 0.3 * fbm(16, 81, 4))[..., None]
    moss = sstep(0.6, 0.8, fbm(4, 82, 5)) * (1 - lap)
    albedo = albedo * (1 - moss[..., None]) + col(60, 70, 35)[None, None, :] * moss[..., None]
    albedo = albedo * (1 - 0.5 * gap)[..., None] * (0.7 + 0.3 * lap)[..., None]
    height = curve * 0.4 + lap * 0.6 - gap * 0.4
    save(out, "roof_tiles", albedo, height, 0.75 + 0.15 * moss, np.zeros_like(fx), 8.0)
    return 2.0


def roof_gravel(out):
    d1, edge, cid = voronoi(90, 91)
    stone = 1 - sstep(0.15, 0.5, d1)
    tone = 0.32 + 0.22 * cid
    albedo = np.stack([tone, tone * 0.98, tone * 0.93], -1) * (0.6 + 0.4 * stone)[..., None]
    save(out, "roof_gravel", albedo, stone * 0.8, 0.9 - 0.1 * stone, np.zeros_like(tone), 6.0)
    return 1.5


def grass(out):
    n = fbm(8, 101, 5)
    blades = value_noise(N // 2, 102) * 0.5 + value_noise(N // 4, 103) * 0.5
    dry = sstep(0.55, 0.8, fbm(4, 104, 4))
    t = np.clip(blades * 0.7 + n * 0.3, 0, 1)
    albedo = mix_col(col(32, 52, 18), col(78, 104, 38), t)
    albedo = albedo * (1 - dry[..., None]) + mix_col(col(90, 85, 45), col(130, 118, 70), t) * dry[..., None]
    save(out, "grass", albedo, blades * 0.7 + n * 0.3, 0.85 + 0.1 * dry, np.zeros_like(t), 5.0)
    return 2.0


def water(out):
    # havenwater: donker groenblauw, kleine golfjes (normal map), heel glad voor spiegelingen
    w = fbm(16, 901, 4) * 0.6 + value_noise(N // 6, 902) * 0.4
    t = fbm(3, 903, 3)
    albedo = mix_col(col(8, 16, 18), col(14, 26, 28), t)
    save(out, "water", albedo, w, np.full_like(w, 0.05), np.zeros_like(w), 2.5)
    return 6.0


def dirt(out):
    n = fbm(6, 111, 6)
    d1, _, cid = voronoi(60, 112)
    peb = (1 - sstep(0.1, 0.35, d1)) * (cid > 0.6)
    albedo = mix_col(col(62, 46, 32), col(104, 82, 58), n) * (1 - 0.2 * peb)[..., None] + col(120, 112, 100)[None, None, :] * (peb * 0.4)[..., None]
    save(out, "dirt", albedo, n * 0.5 + peb * 0.6, 0.92 - 0.1 * peb, np.zeros_like(n), 6.0)
    return 2.0


def frame_paint(out, name, c, seed):
    n = fbm(12, seed, 5)
    crack = (1 - sstep(0.0, 0.01, voronoi(10, seed + 1)[1])) * sstep(0.6, 0.7, fbm(3, seed + 2, 3))
    dirt_ = sstep(0.55, 0.9, fbm(4, seed + 3, 4))
    albedo = c[None, None, :] * (0.92 + 0.1 * n)[..., None] * (1 - 0.12 * dirt_ - 0.4 * crack)[..., None]
    save(out, name, albedo, n * 0.2 - crack * 0.5, 0.45 + 0.2 * dirt_ + 0.2 * crack, np.zeros_like(n), 2.0)
    return 1.0


def alu(out):
    y, x = coords()
    brushed = value_noise(4, 121)[:, :1] * 0 + np.repeat(value_noise(N // 2, 122)[:, :1], N, 1)
    brushed = brushed * 0.6 + value_noise(64, 123) * 0.4
    tone = 0.55 + 0.1 * (brushed - 0.5)
    albedo = np.stack([tone, tone, tone * 1.02], -1)
    save(out, "alu", albedo, brushed * 0.1, 0.32 + 0.08 * brushed, np.ones_like(tone), 1.0)
    return 1.0


def skin(out):
    """Huid: poriën, fijne lijntjes, lichte kleurvariatie (de tint komt per persoon uit de shader)."""
    pores = (value_noise(N // 2, 141) > 0.72).astype(np.float32) * value_noise(N // 3, 142)
    fine = value_noise(N // 4, 143)
    blot = fbm(6, 144, 5)
    tone = 0.78 + 0.08 * (blot - 0.5)
    albedo = np.stack([tone * 1.0, tone * 0.93, tone * 0.88], -1) * (1 - 0.06 * pores)[..., None]
    height = 0.5 - pores * 0.5 + fine * 0.2 + blot * 0.1
    save(out, "skin", albedo, height, 0.55 + 0.1 * fine + 0.1 * pores, np.zeros_like(tone), 2.5)
    return 0.12


def hair(out):
    """Haarkaarten: lokken met alpha. Vier varianten naast elkaar (u 0-0.25, ...)."""
    y, x = coords()
    a = np.zeros((N, N), np.float32)
    shade = np.zeros((N, N), np.float32)
    r = rng(151)
    for strip in range(4):
        for k in range(70):
            cx = (strip + r.uniform(0.08, 0.92)) / 4.0
            wid = r.uniform(0.0015, 0.004)
            wav = r.uniform(0.0, 0.01)
            ln = r.uniform(0.6, 1.0)
            xx = cx + wav * np.sin(y * r.uniform(8, 20) + r.uniform(0, 6))
            d = np.abs(x - xx)
            m = (1 - sstep(wid * 0.3, wid, d)) * (y < ln) * (1 - sstep(ln - 0.15, ln, y))
            a = np.maximum(a, m)
            shade = np.maximum(shade, m * r.uniform(0.6, 1.0))
    a = a * (1 - sstep(0.85, 1.0, y))
    tone = 0.55 + 0.45 * shade
    albedo = np.stack([tone, tone, tone], -1)
    height = shade * 0.5
    save(out, "hair", albedo, height, 0.45 + 0.2 * (1 - shade), np.zeros_like(tone), 2.0, alpha=a)
    return 1.0


def cotton(out):
    y, x = coords()
    weave = (np.sin(x * N * 0.9) * np.sin(y * N * 0.9)) * 0.5 + 0.5
    n = fbm(8, 161, 5)
    wr = fbm(3, 162, 4)
    wrinkles = np.abs(np.sin((x * 3 + wr * 2.5) * np.pi * 2)) ** 3
    tone = 0.78 + 0.08 * (n - 0.5)
    albedo = np.stack([tone, tone, tone], -1) * (0.95 + 0.05 * weave)[..., None]
    height = weave * 0.15 + wrinkles * 0.6 + n * 0.2
    save(out, "cotton", albedo, height, 0.85 + 0.05 * weave, np.zeros_like(tone), 3.0)
    return 0.6


def denim(out):
    y, x = coords()
    twill = np.sin((x + y) * N * 0.7) * 0.5 + 0.5
    n = fbm(10, 171, 5)
    fade = sstep(0.5, 0.9, fbm(3, 172, 4))
    wr = np.abs(np.sin((y * 4 + fbm(4, 173, 3) * 2) * np.pi * 2)) ** 4
    t = np.clip(0.35 * twill + 0.3 * n + 0.3 * fade, 0, 1)
    albedo = mix_col(col(130, 140, 160), col(215, 220, 230), t)
    height = twill * 0.25 + wr * 0.5 + n * 0.15
    save(out, "denim", albedo, height, 0.9 - 0.05 * twill, np.zeros_like(t), 3.5)
    return 0.5


def leather(out):
    d1, edge, cid = voronoi(60, 181)
    n = fbm(8, 182, 5)
    grain = 1 - sstep(0.0, 0.08, edge)
    tone = 0.75 + 0.1 * (cid - 0.5) + 0.1 * (n - 0.5)
    albedo = np.stack([tone, tone, tone], -1) * (1 - 0.15 * grain)[..., None]
    save(out, "leather", albedo, (1 - grain) * 0.4 + n * 0.2, 0.45 + 0.2 * grain, np.zeros_like(tone), 3.0)
    return 0.3


def bark(out):
    y, x = coords()
    ridges = np.abs(np.sin((x * 9 + value_noise(6, 191) * 1.5) * np.pi)) ** 0.6
    n = fbm(10, 192, 5)
    cracks = 1 - sstep(0.0, 0.12, np.abs(np.sin((x * 9 + value_noise(6, 191) * 1.5) * np.pi)))
    tone = 0.32 + 0.12 * (n - 0.5) - 0.15 * cracks
    albedo = np.stack([tone * 1.0, tone * 0.82, tone * 0.66], -1)
    moss = sstep(0.62, 0.8, fbm(4, 193, 4))
    albedo = albedo * (1 - moss[..., None] * 0.6) + col(50, 70, 30)[None, None, :] * (moss * 0.6)[..., None]
    save(out, "bark", albedo, ridges * 0.6 + n * 0.3 - cracks * 0.4, np.full_like(n, 0.9), np.zeros_like(n), 8.0)
    return 1.2


def leaves(out):
    """Bladkaart: losse blaadjes (ellipsen met nerf) met alpha, wisselende groentinten."""
    y, x = coords()
    a = np.zeros((N, N), np.float32)
    shade = np.zeros((N, N), np.float32)
    r = rng(201)
    for k in range(140):
        cx, cy = r.uniform(0.08, 0.92), r.uniform(0.08, 0.92)
        ang = r.uniform(0, np.pi)
        sx, sy = r.uniform(0.035, 0.06), r.uniform(0.018, 0.03)
        dx, dy = x - cx, y - cy
        u = dx * np.cos(ang) + dy * np.sin(ang)
        v = -dx * np.sin(ang) + dy * np.cos(ang)
        d = (u / sx) ** 2 + (v / sy) ** 2
        m = (d < 1.0).astype(np.float32)
        vein = 1 - sstep(0.0, 0.08, np.abs(v / sy))
        newer = m > a
        shade = np.where(newer, r.uniform(0.6, 1.0) * (1 - 0.25 * vein) * (1 - 0.3 * np.clip(d, 0, 1)), shade)
        a = np.maximum(a, m)
    t = shade
    albedo = mix_col(col(28, 52, 14), col(92, 120, 34), np.clip(t, 0, 1))
    save(out, "leaves", albedo, shade * 0.4, 0.6 + 0.2 * (1 - shade), np.zeros_like(t), 2.0, alpha=a)
    return 1.0


def detail(out):
    """Fijne detail-normal (dichtbij), algemeen bruikbaar."""
    h = value_noise(N // 2, 131) * 0.5 + value_noise(N // 4, 132) * 0.3 + value_noise(N // 8, 133) * 0.2
    nrm = normal_from_height(h, 4.0)
    Image.fromarray(((nrm * 0.5 + 0.5) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "detail_n.png"))


MATERIALS = [
    ("asphalt", asphalt),
    ("sidewalk", sidewalk),
    ("brick_red", lambda o: brick(o, "brick_red", col(128, 52, 36), col(160, 78, 52), col(150, 142, 128), 201)),
    ("brick_brown", lambda o: brick(o, "brick_brown", col(88, 50, 36), col(122, 76, 52), col(130, 124, 112), 211)),
    ("brick_yellow", lambda o: brick(o, "brick_yellow", col(176, 146, 96), col(198, 170, 120), col(120, 116, 108), 221)),
    ("concrete", concrete),
    ("plaster", plaster),
    ("metal_green", lambda o: metal_painted(o, "metal_green", col(42, 62, 48), 231)),
    ("metal_black", lambda o: metal_painted(o, "metal_black", col(28, 28, 30), 241)),
    ("rust", rust),
    ("glass", glass),
    ("wood", wood),
    ("roof_tiles", roof_tiles),
    ("roof_gravel", roof_gravel),
    ("grass", grass),
    ("dirt", dirt),
    ("frame_white", lambda o: frame_paint(o, "frame_white", col(214, 210, 198), 251)),
    ("frame_dark", lambda o: frame_paint(o, "frame_dark", col(40, 44, 42), 261)),
    ("alu", alu),
    ("skin", skin),
    ("hair", hair),
    ("cotton", cotton),
    ("denim", denim),
    ("leather", leather),
    ("bark", bark),
    ("leaves", leaves),
    ("paint_red", lambda o: metal_painted(o, "paint_red", col(150, 22, 16), 271)),
    ("sign_white", lambda o: frame_paint(o, "sign_white", col(225, 225, 220), 281)),
    ("sign_green", lambda o: frame_paint(o, "sign_green", col(20, 90, 50), 291)),
    ("water", water),
]


def main():
    global N
    out = sys.argv[1] if len(sys.argv) > 1 else "data/textures"
    only = None
    a = sys.argv[2:]
    if "--size" in a:
        N = int(a[a.index("--size") + 1])
    if "--only" in a:
        only = a[a.index("--only") + 1]
    os.makedirs(out, exist_ok=True)
    lines = []
    for name, fn in MATERIALS:
        if only and name != only:
            continue
        t0 = time.time()
        tile = fn(out)
        lines.append("%s %.3f" % (name, tile))
        print("%-14s %.1f s  (herhaalt elke %.2f m)" % (name, time.time() - t0, tile))
    detail(out)
    if not only:
        with open(os.path.join(out, "materials.txt"), "w", newline="\n") as f:
            f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
