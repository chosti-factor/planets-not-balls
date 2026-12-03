# Planet colour maps, second try (Test F2), from the game's own maps (2048x4096 BC1, two square
# halves, one per hemisphere around its pole):
#   1. upscaled 2x (smooth), so new detail can be finer than the original texels;
#   2. land: fractal brightness and slight colour variation, strongest where the map is flat, so
#      the soft transitions between regions stay soft; a little broad contrast, no fine sharpening
#      (0.2.17's Test F left dark rims along coasts);
#   3. oceans (optional): smoother water, deeper water darker and a lighter, slightly teal shelf
#      along the coasts, from the distance to land;
#   4. a very light blur (half a pixel) at the end.
# Usage: python3 colourmap2.py <in.dds> <out.dds|-> <look: subtle|medium|strong> [oceans 0|1]
import struct, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, distance_transform_edt, zoom as nd_zoom

LOOKS = {  # grain, colour variation, broad contrast, flat-only weight
    'subtle': (0.05, 0.02, 0.15),
    'medium': (0.09, 0.035, 0.22),
    'strong': (0.14, 0.05, 0.30),
}


def srgb_to_lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype(np.float32)


def lin_to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055).astype(np.float32)


def blur(img, sigma):
    return gaussian_filter(img, sigma=(sigma, sigma) + ((0,) if img.ndim == 3 else ()), mode='reflect')


def fractal(h, w, seed, lo=2.0, hi=192.0, slope=0.9):
    rng = np.random.default_rng(seed)
    f = np.fft.rfft2(rng.standard_normal((h, w)).astype(np.float32))
    ky = np.fft.fftfreq(h)[:, None].astype(np.float32)
    kx = np.fft.rfftfreq(w)[None, :].astype(np.float32)
    k = np.sqrt(kx * kx + ky * ky)
    k[0, 0] = 1.0
    amp = k ** -slope * np.exp(-(k * lo) ** 2) * (1 - np.exp(-(k * hi) ** 2))
    n = np.fft.irfft2(f * amp, s=(h, w)).astype(np.float32)
    return n / (n.std() + 1e-6)


def ocean_mask(lin):
    """Water: darker, bluish-grey, not green (the game's oceans on these maps)."""
    r, g, b = lin[..., 0], lin[..., 1], lin[..., 2]
    lum = 0.2126 * r + 0.7152 * g + 0.0722 * b
    m = (lum < 0.06) & (b >= g * 0.9) & (g < r * 1.6 + 0.02)
    m = gaussian_filter(m.astype(np.float32), 2.0) > 0.5
    return m


def enhance(rgb, look, oceans):
    grain, tint, clarity = LOOKS[look]
    lin = srgb_to_lin(rgb)
    # 1. 2x, smooth
    lin = np.stack([nd_zoom(lin[..., c], 2, order=3, mode='reflect', grid_mode=True) for c in range(3)], -1).astype(np.float32)
    lin = np.clip(lin, 0, 1)
    h, w = lin.shape[:2]
    lum = (0.2126 * lin[..., 0] + 0.7152 * lin[..., 1] + 0.0722 * lin[..., 2]).astype(np.float32)
    water = ocean_mask(lin) if oceans else np.zeros((h, w), bool)
    land = 1.0 - gaussian_filter(water.astype(np.float32), 3.0)
    # 2. land detail, strongest where the map is flat
    edge = np.abs(lum - blur(lum, 3.0)) / (blur(lum, 3.0) + 0.02)
    flat = np.clip(1.0 - edge / 0.12, 0.0, 1.0)
    weight = (0.35 + 0.65 * flat) * land
    n1 = np.tanh(fractal(h, w, 11))
    ratio = 1.0 + grain * n1 * weight
    big = blur(lum, w / 256.0)
    ratio *= ((lum + 1e-4) / (big + 1e-4)) ** (clarity * land)
    out = lin * ratio[..., None]
    for c, seed in enumerate((21, 22, 23)):
        out[..., c] *= 1.0 + tint * np.tanh(fractal(h, w, seed, lo=6.0, hi=96.0)) * weight
    # 3. oceans
    if oceans and water.any():
        dist = distance_transform_edt(water).astype(np.float32)  # pixels from the coast, at 2x
        shelf = np.exp(-dist / 18.0)             # within ~20 px (2x) of land
        deep = 1.0 - np.exp(-dist / 120.0)
        smooth = blur(out, 2.5)
        wm = gaussian_filter(water.astype(np.float32), 1.5)[..., None]
        water_col = smooth * (1.0 - 0.18 * deep)[..., None]
        water_col = water_col * (1.0 + 0.45 * shelf[..., None] * np.array([0.6, 1.0, 1.05], np.float32))
        out = out * (1 - wm) + water_col * wm
    # 4. half a pixel of blur
    out = blur(out, 0.5)
    return lin_to_srgb(out)


def bc1(rgb8):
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
        pal = np.stack([v0, v1, (2 * v0 + v1) / 3, (v0 + 2 * v1) / 3], 1)
        d = ((blk[:, :, None, :] - pal[:, None, :, :]) ** 2).sum(-1)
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
    """BC1 sRGB (DX10 header, format 72, like the game's own maps) with a full mip chain."""
    levels = []
    cur = rgb
    while True:
        hh, ww = cur.shape[:2]
        pad = cur if hh >= 4 and ww >= 4 else np.pad(cur, ((0, max(0, 4 - hh)), (0, max(0, 4 - ww)), (0, 0)), mode='edge')
        levels.append(bc1(np.round(np.clip(pad, 0, 1) * 255).astype(np.uint8)))
        if hh == 1 and ww == 1:
            break
        lin = srgb_to_lin(cur)
        nh, nw = max(1, hh // 2), max(1, ww // 2)
        lin = lin[: nh * (2 if hh > 1 else 1), : nw * (2 if ww > 1 else 1)]
        lin = lin.reshape(nh, lin.shape[0] // nh, nw, lin.shape[1] // nw, 3).mean((1, 3))
        cur = lin_to_srgb(lin)
    h, w = rgb.shape[:2]
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000
    header = struct.pack('<4s7I44x', b'DDS ', 124, flags, h, w, len(levels[0]), 0, len(levels))
    pixfmt = struct.pack('<2I4s5I', 32, 0x4, b'DX10', 0, 0, 0, 0, 0)
    caps = struct.pack('<5I', 0x1000 | 0x8 | 0x400000, 0, 0, 0, 0)
    dx10 = struct.pack('<5I', 72, 3, 0, 1, 0)
    with open(path, 'wb') as f:
        f.write(header + pixfmt + caps + dx10)
        for lv in levels:
            f.write(lv)
    return len(levels)


def read_dds(path):
    b = bytearray(open(path, 'rb').read())
    if b[84:88] == b'DX10' and struct.unpack_from('<I', b, 128)[0] == 72:
        struct.pack_into('<I', b, 128, 71)  # Pillow reads BC1 but not its sRGB tag; same bytes
    import io
    return np.asarray(Image.open(io.BytesIO(bytes(b))).convert('RGB'), dtype=np.float32) / 255.0


if __name__ == '__main__':
    rgb = read_dds(sys.argv[1])
    out = enhance(rgb, sys.argv[3], len(sys.argv) > 4 and sys.argv[4] == '1')
    if sys.argv[2] != '-':
        print(sys.argv[2], out.shape, write_dds(sys.argv[2], out), 'levels')
    np.save(sys.argv[2] + '.npy' if sys.argv[2] != '-' else '/tmp/cm2_out.npy', (out * 255).astype(np.uint8))
