# Enhanced planet colour maps (Test F): the planet's own <body>_color.dds (8192x4096 BC1 in the
# High-Resolution Planet Textures mod) with more definition: local contrast at two scales and a
# fractal grain in brightness only, so the map reads less "painted in broad strokes" from orbit.
# The map is two square halves stacked (4096x8192: each hemisphere around its pole), so blurs
# reflect at the edges instead of wrapping.
# Usage: python3 colourmap.py <in.dds> <out.dds> [preview.png]
import struct, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter

CLARITY = 0.35   # large-scale local contrast (radius ~ 1/256 of the width)
DEFINITION = 0.45  # fine local contrast (a few texels)
GRAIN = 0.07     # fractal brightness variation, +-


def srgb_to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype(np.float32)


def lin_to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055).astype(np.float32)


def blur(img, sigma):
    return gaussian_filter(img, sigma=(sigma, sigma) + ((0,) if img.ndim == 3 else ()), mode='reflect')


def fractal(h, w, seed=11):
    rng = np.random.default_rng(seed)
    f = np.fft.rfft2(rng.standard_normal((h, w)).astype(np.float32))
    ky = np.fft.fftfreq(h)[:, None]
    kx = np.fft.rfftfreq(w)[None, :]
    k = np.sqrt(kx * kx + ky * ky).astype(np.float32)
    k[0, 0] = 1.0
    # pink-ish spectrum between ~2 and ~256 texels
    amp = k ** -0.9 * np.exp(-(k * 2.0) ** 2) * (1 - np.exp(-(k * 256.0) ** 2))
    n = np.fft.irfft2(f * amp, s=(h, w)).astype(np.float32)
    return n / (n.std() + 1e-6)


def enhance(rgb):
    lin = srgb_to_lin(rgb)
    lum = (0.2126 * lin[..., 0] + 0.7152 * lin[..., 1] + 0.0722 * lin[..., 2]).astype(np.float32)
    w = rgb.shape[1]
    big = blur(lum, w / 256.0)
    eps = 1e-4
    ratio = (lum + eps) / (big + eps)                       # clarity
    ratio = ratio ** CLARITY
    detail = (lum + eps) / (blur(lum, 4.0) + eps)           # definition
    ratio *= detail ** DEFINITION
    ratio *= 1.0 + GRAIN * np.tanh(fractal(*lum.shape))
    out = lin * ratio[..., None]
    return lin_to_srgb(out)


def bc1(rgb8):
    """rgb8: (H, W, 3) uint8 -> BC1 blocks (bounding-box endpoints with inset, 4-colour mode)."""
    h, w, _ = rgb8.shape
    out = bytearray()
    for y0 in range(0, h, 256):
        blk = rgb8[y0:y0 + 256].reshape(-1, 4, w // 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 3).astype(np.float32)
        lo, hi = blk.min(1), blk.max(1)
        inset = (hi - lo) / 16.0
        lo, hi = lo + inset, hi - inset

        def q(c):
            r = np.clip(np.round(c[:, 0] * 31 / 255), 0, 31).astype(np.int32)
            g = np.clip(np.round(c[:, 1] * 63 / 255), 0, 63).astype(np.int32)
            b = np.clip(np.round(c[:, 2] * 31 / 255), 0, 31).astype(np.int32)
            return (r << 11) | (g << 5) | b, np.stack([r * 255 / 31.0, g * 255 / 63.0, b * 255 / 31.0], 1).astype(np.float32)
        c0, v0 = q(hi)
        c1, v1 = q(lo)
        swap = c0 < c1
        c0, c1 = np.where(swap, c1, c0), np.where(swap, c0, c1)
        v0, v1 = np.where(swap[:, None], v1, v0), np.where(swap[:, None], v0, v1)
        pal = np.stack([v0, v1, (2 * v0 + v1) / 3, (v0 + 2 * v1) / 3], 1)   # (n, 4, 3)
        d = ((blk[:, :, None, :] - pal[:, None, :, :]) ** 2).sum(-1)       # (n, 16, 4)
        idx = d.argmin(2).astype(np.uint32)
        idx = np.where((c0 == c1)[:, None], 0, idx)
        bits = np.zeros(len(blk), dtype=np.uint32)
        for t in range(16):
            bits |= idx[:, t] << np.uint32(2 * t)
        rec = np.zeros(len(blk), dtype=[('c0', '<u2'), ('c1', '<u2'), ('i', '<u4')])
        rec['c0'], rec['c1'], rec['i'] = c0, c1, bits
        out += rec.tobytes()
    return bytes(out)


def write_dds(path, rgb):
    """rgb float sRGB 0..1, (H, W, 3) -> BC1 with a full mip chain (legacy DXT1 header, like the original)."""
    levels = []
    cur = rgb
    while True:
        hh, ww = cur.shape[:2]
        pad = cur
        if hh < 4 or ww < 4:
            pad = np.pad(cur, ((0, max(0, 4 - hh)), (0, max(0, 4 - ww)), (0, 0)), mode='edge')
        levels.append(bc1(np.round(np.clip(pad, 0, 1) * 255).astype(np.uint8)))
        if hh == 1 and ww == 1:
            break
        lin = srgb_to_lin(cur)
        nh, nw = max(1, hh // 2), max(1, ww // 2)
        lin = lin[: nh * 2 if hh > 1 else 1, : nw * 2 if ww > 1 else 1]
        lin = lin.reshape(nh, lin.shape[0] // nh, nw, lin.shape[1] // nw, 3).mean((1, 3))
        cur = lin_to_srgb(lin)
    h, w = rgb.shape[:2]
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000
    header = struct.pack('<4s7I44x', b'DDS ', 124, flags, h, w, len(levels[0]), 0, len(levels))
    pixfmt = struct.pack('<2I4s5I', 32, 0x4, b'DXT1', 0, 0, 0, 0, 0)
    caps = struct.pack('<5I', 0x1000 | 0x8 | 0x400000, 0, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(header + pixfmt + caps)
        for lv in levels:
            f.write(lv)
    return len(levels)


if __name__ == '__main__':
    src, dst = sys.argv[1], sys.argv[2]
    im = Image.open(src).convert('RGB')
    rgb = (np.asarray(im, dtype=np.float32) / 255.0)
    out = enhance(rgb)
    n = write_dds(dst, out)
    print(dst, rgb.shape, n, 'levels')
    if len(sys.argv) > 3:
        # preview: the same window before and after, at full resolution
        h, w = rgb.shape[:2]
        y, x = h // 4 - 384, w // 2 - 384
        a = (rgb[y:y + 768, x:x + 768] * 255).astype(np.uint8)
        b = (out[y:y + 768, x:x + 768] * 255).astype(np.uint8)
        Image.fromarray(np.hstack([a, np.full((768, 12, 3), 20, np.uint8), b])).save(sys.argv[3])
