# Planet detail test, option 2: a tiling detail normal map made from noise.
# Spectral synthesis (random phases, 1/f amplitudes) tiles seamlessly by construction; a ridged
# octave adds crests like eroded terrain. Written as BC5 SNORM with mipmaps, the format of the game's
# normal maps ("BC5S"), plus a lit PNG preview.
# Usage: python3 detailnormal.py <out.dds> [preview.png] [size] [seed] [strength]
#        python3 detailnormal.py --mask <out.dds> [size] [seed] [floor]   (the anti-repeat mask, BC4)
import struct, sys
import numpy as np


def spectral(size, beta, rng, low=2, high=None):
    """Tileable noise with power ~ 1/f^beta between frequencies low..high (cycles per tile)."""
    fx = np.fft.fftfreq(size) * size
    f = np.sqrt(fx[None, :] ** 2 + fx[:, None] ** 2)
    amp = np.zeros_like(f)
    band = (f >= low) & ((f <= high) if high else True)
    amp[band] = f[band] ** (-beta / 2.0)
    phase = rng.uniform(0, 2 * np.pi, (size, size))
    spec = amp * np.exp(1j * phase)
    h = np.real(np.fft.ifft2(spec))
    return (h - h.mean()) / (h.std() + 1e-9)


def height(size, seed):
    rng = np.random.default_rng(seed)
    # Steep spectra (beta ~4): a normal map is the height's slope, which lifts high frequencies by f,
    # so a flatter spectrum reads as uniform grit instead of landforms.
    # No single feature bigger than a sixth of the tile, so the repeat doesn't show as a pattern.
    base = spectral(size, 4.2, rng, low=6)                   # uplands and basins
    ridge = 1.0 - np.abs(spectral(size, 3.8, rng, low=8))    # crests and valleys
    ridge = (ridge - ridge.mean()) / ridge.std()
    hills = spectral(size, 3.6, rng, low=12)                 # hills inside them
    fine = spectral(size, 3.2, rng, low=64)                  # a little grit for close views
    return base * 0.45 + ridge * 0.35 + hills * 0.15 + fine * 0.05


def normals(h, strength):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5
    scale = strength / (np.sqrt(dx ** 2 + dy ** 2).std() + 1e-9)
    n = np.stack([-dx * scale, -dy * scale, np.ones_like(h)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def bc4_snorm(ch):
    """ch: (H, W) int values -127..127 -> BC4 SNORM blocks (bytes)."""
    hgt, wid = ch.shape
    b = ch.reshape(hgt // 4, 4, wid // 4, 4).transpose(0, 2, 1, 3).reshape(-1, 16).astype(np.int32)
    r0 = b.max(1)
    r1 = b.min(1)
    same = r0 == r1
    r0 = np.where(same, np.minimum(r1 + 1, 127), r0)
    r1 = np.where(same & (r0 == r1), r1 - 1, r1)
    k = np.arange(1, 7)
    pal = np.concatenate([r0[:, None], r1[:, None], ((7 - k)[None, :] * r0[:, None] + k[None, :] * r1[:, None]) / 7.0], 1)
    idx = np.abs(b[:, :, None] - pal[:, None, :]).argmin(2).astype(np.uint64)
    bits = np.zeros(len(b), dtype=np.uint64)
    for t in range(16):
        bits |= idx[:, t] << np.uint64(3 * t)
    out = np.zeros((len(b), 8), dtype=np.uint8)
    out[:, 0] = (r0 & 0xFF).astype(np.uint8)
    out[:, 1] = (r1 & 0xFF).astype(np.uint8)
    for i in range(6):
        out[:, 2 + i] = ((bits >> np.uint64(8 * i)) & np.uint64(0xFF)).astype(np.uint8)
    return out


def bc4_unorm(ch):
    """ch: (H, W) int values 0..255 -> BC4 UNORM blocks (bytes)."""
    hgt, wid = ch.shape
    b = ch.reshape(hgt // 4, 4, wid // 4, 4).transpose(0, 2, 1, 3).reshape(-1, 16).astype(np.int32)
    r0 = b.max(1)
    r1 = b.min(1)
    same = r0 == r1
    r0 = np.where(same & (r1 < 255), r1 + 1, r0)
    r1 = np.where(same & (r0 == r1), r1 - 1, r1)
    k = np.arange(1, 7)
    pal = np.concatenate([r0[:, None], r1[:, None], ((7 - k)[None, :] * r0[:, None] + k[None, :] * r1[:, None]) / 7.0], 1)
    idx = np.abs(b[:, :, None] - pal[:, None, :]).argmin(2).astype(np.uint64)
    bits = np.zeros(len(b), dtype=np.uint64)
    for t in range(16):
        bits |= idx[:, t] << np.uint64(3 * t)
    out = np.zeros((len(b), 8), dtype=np.uint8)
    out[:, 0] = r0.astype(np.uint8)
    out[:, 1] = r1.astype(np.uint8)
    for i in range(6):
        out[:, 2 + i] = ((bits >> np.uint64(8 * i)) & np.uint64(0xFF)).astype(np.uint8)
    return out


def mask(size, seed, floor=0.6):
    """A tileable blotch mask that is mostly near 1 with scattered dips down to floor: the detail
    relief shows almost everywhere, at varying strength, so its repeat breaks up without leaving
    many smooth areas."""
    rng = np.random.default_rng(seed)
    n = spectral(size, 3.4, rng, low=2) * 0.8 + spectral(size, 2.8, rng, low=8) * 0.2
    n = (n - n.mean()) / n.std()
    t = np.clip((n + 1.7) / 1.6, 0, 1)
    t = t * t * (3 - 2 * t)                    # smoothstep: dips where the noise is low
    return floor + (1.0 - floor) * t


def write_mask_dds(path, m):
    levels = []
    cur = m
    while True:
        c = cur if cur.shape[0] >= 4 else np.tile(cur, (4 // cur.shape[0], 4 // cur.shape[0]))
        levels.append(bc4_unorm(np.clip(np.round(c * 255), 0, 255).astype(np.int32)).tobytes())
        if cur.shape[0] == 1:
            break
        s = cur.shape[0] // 2
        cur = cur.reshape(s, 2, s, 2).mean((1, 3))
    size = m.shape[0]
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000
    header = struct.pack('<4s7I44x', b'DDS ', 124, flags, size, size, len(levels[0]), 1, len(levels))
    pixfmt = struct.pack('<2I4s5I', 32, 0x4, b'BC4U', 0, 0, 0, 0, 0)
    caps = struct.pack('<5I', 0x1000 | 0x8 | 0x400000, 0, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(header + pixfmt + caps)
        for lv in levels:
            f.write(lv)
    return len(levels)


def bc5_level(n):
    size = n.shape[0]
    if size < 4:
        n = np.tile(n, (4 // size, 4 // size, 1))
    q = np.clip(np.round(n[..., :2] * 127.0), -127, 127).astype(np.int32)
    r = bc4_snorm(q[..., 0])
    g = bc4_snorm(q[..., 1])
    return np.concatenate([r, g], 1).tobytes()


def write_dds(path, n):
    size = n.shape[0]
    levels = []
    cur = n
    while True:
        levels.append(bc5_level(cur))
        if cur.shape[0] == 1:
            break
        s = cur.shape[0] // 2
        cur = cur.reshape(s, 2, s, 2, 3).mean((1, 3))
        cur = cur / np.linalg.norm(cur, axis=-1, keepdims=True)
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000   # caps, height, width, pixelformat, mipmapcount, linearsize
    header = struct.pack('<4s7I44x', b'DDS ', 124, flags, size, size, len(levels[0]), 1, len(levels))
    pixfmt = struct.pack('<2I4s5I', 32, 0x4, b'BC5S', 0, 0, 0, 0, 0)
    caps = struct.pack('<5I', 0x1000 | 0x8 | 0x400000, 0, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(header + pixfmt + caps)
        for lv in levels:
            f.write(lv)
    return len(levels)


def preview(path, n):
    from PIL import Image
    light = np.array([0.5, 0.4, 0.75]); light /= np.linalg.norm(light)
    shade = np.clip((n * light).sum(-1), 0, 1)
    img = (np.clip(0.15 + 0.85 * shade, 0, 1) * 255).astype(np.uint8)
    Image.fromarray(np.tile(img, (2, 2))).resize((1024, 1024)).save(path)


if __name__ == '__main__':
    if sys.argv[1] == '--mask':
        # --mask <out.dds> [size] [seed] [floor]
        size = int(sys.argv[3]) if len(sys.argv) > 3 else 1024
        m = mask(size, int(sys.argv[4]) if len(sys.argv) > 4 else 11, float(sys.argv[5]) if len(sys.argv) > 5 else 0.6)
        print(sys.argv[2], size, 'mips', write_mask_dds(sys.argv[2], m), 'below 0.7: %.0f%%' % (100 * (m < 0.7).mean()))
        raise SystemExit
    out = sys.argv[1]
    prev = sys.argv[2] if len(sys.argv) > 2 else None
    size = int(sys.argv[3]) if len(sys.argv) > 3 else 2048
    seed = int(sys.argv[4]) if len(sys.argv) > 4 else 7
    strength = float(sys.argv[5]) if len(sys.argv) > 5 else 0.45
    n = normals(height(size, seed), strength)
    print(out, size, 'mips', write_dds(out, n))
    if prev:
        preview(prev, n)
