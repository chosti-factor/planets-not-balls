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


def torus_delta(a, b, size):
    d = (a - b) % size
    return np.where(d > size / 2, d - size, d)


def height_ice(size, seed):
    """Icy worlds: gentle swells, a network of crossing ridges (lineae, like Europa's) and some
    fracture cells. Lines run at integer slopes so they wrap around the tile."""
    rng = np.random.default_rng(seed)
    h = spectral(size, 4.4, rng, low=4) * 0.35
    ys, xs = np.mgrid[0:size, 0:size].astype(np.float32)
    ridges = np.zeros((size, size), np.float32)
    # no horizontal or vertical lines: they read as seams
    dirs = [(1, 1), (1, -1), (2, 1), (1, 2), (2, -1), (1, -2), (3, 1), (1, 3), (3, -1), (1, -3), (3, 2), (2, 3), (3, -2), (2, -3)]
    for _ in range(12):
        a, b = dirs[rng.integers(len(dirs))]
        if rng.random() < 0.5:
            a, b = b, a
        length = np.hypot(a, b)
        # distance to the line a*x + b*y = c on the torus (period size/gcd along the normal)
        period = size / length
        c = rng.uniform(0, size)
        t = ((a * xs + b * ys) / length - c / length) % period
        d = np.minimum(t, period - t)
        w = rng.uniform(4.0, 10.0) * px(size)
        ridge = np.exp(-(d / w) ** 2) - 0.6 * np.exp(-(d / (w * 0.35)) ** 2)   # double ridge
        ridges += ridge * rng.uniform(0.3, 1.0)
    cells = np.zeros((size, size), np.float32)
    pts = rng.uniform(0, size, (40, 2))
    d1 = np.full((size, size), 1e9, np.float32)
    d2 = np.full((size, size), 1e9, np.float32)
    for cy_, cx_ in pts:
        dd = np.hypot(torus_delta(ys, cy_, size), torus_delta(xs, cx_, size))
        d2 = np.where(dd < d1, d1, np.minimum(d2, dd))
        d1 = np.minimum(d1, dd)
    cells = np.exp(-((d2 - d1) / (6.0 * px(size))) ** 2)
    fine = spectral(size, 3.2, rng, low=64)
    out = h + ridges * 0.12 + cells * 0.12 + fine * 0.03
    return (out - out.mean()) / out.std()


def height_cratered(size, seed):
    """Cratered worlds: craters of all sizes (power-law, more small than large), bowl, raised rim
    and a soft ejecta skirt, overlapping, on rolling regolith. Wraps around the tile."""
    rng = np.random.default_rng(seed)
    h = spectral(size, 4.0, rng, low=6) * 0.3
    n = 2600
    radii = np.clip(2.5 * px(size) * (1 - rng.random(n)) ** (-1 / 1.4), 2.5 * px(size), size / 22)   # power law, none big enough to stand out
    centres = rng.uniform(0, size, (n, 2))
    for (cy, cx), r in sorted(zip(centres, radii), key=lambda t: -t[1]):
        R = int(r * 2.2) + 2
        y0, x0 = int(cy) - R, int(cx) - R
        ys = (np.arange(y0, y0 + 2 * R + 1) % size)
        xs = (np.arange(x0, x0 + 2 * R + 1) % size)
        gy, gx = np.meshgrid(np.arange(y0, y0 + 2 * R + 1) - cy, np.arange(x0, x0 + 2 * R + 1) - cx, indexing='ij')
        # a little out of round
        ang = np.arctan2(gy, gx)
        q = np.hypot(gy, gx) / (r * (1 + 0.035 * np.sin(3 * ang + rng.uniform(0, 6.3)) + 0.02 * np.sin(5 * ang + rng.uniform(0, 6.3))))
        depth = 0.25 * (r / px(size)) ** 0.8
        w = np.clip((q - 0.3) / 0.7, 0, 1)
        bowl = -(1 - w * w * (3 - 2 * w)) * depth   # flat floor, walls easing into the rim (no crease)
        rim = 0.3 * depth * np.exp(-((q - 1) / 0.28) ** 2)
        skirt = 0.12 * depth * np.minimum(1.0, np.maximum(q, 1e-3) ** -3) * np.clip((2.1 - q) / 0.7, 0, 1)   # continuous at the rim, gone before the window's edge
        # newer craters overwrite the floor they land in (smaller ones go last)
        patch = h[np.ix_(ys, xs)]
        floor = patch.mean()
        t = np.clip((1.05 - q) / 0.45, 0, 1)
        inner = t * t * (3 - 2 * t)   # smooth, so the old ground fades under the new rim without a crease
        h[np.ix_(ys, xs)] = patch * (1 - inner) + floor * inner + bowl + rim + skirt
    fine = spectral(size, 3.2, rng, low=64)
    out = h + fine * 0.05 * h.std()
    return (out - out.mean()) / out.std()


# ---- variations (0.2.7 test): sub-types of each kind ----

def px(size):
    """Sizes in pixels are written for a 2048 tile; this scales them to the tile being made, so a
    4096 tile has the same pattern, twice as sharp."""
    return size / 2048.0


def blur(h, sigma):
    """Gaussian blur that wraps around the tile (sigma in 2048-tile pixels)."""
    size = h.shape[0]
    sigma = sigma * px(size)
    f = np.fft.fftfreq(size)
    g = np.exp(-2 * (np.pi * sigma) ** 2 * (f[None, :] ** 2 + f[:, None] ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(h) * g))


def norm(h):
    return (h - h.mean()) / (h.std() + 1e-9)


def waves(size, rng, cycles, direction, warp, profile_slip=0.75):
    """Tileable parallel ridges (dunes, ripples): integer wave numbers along a direction, meandering
    with a noise warp; asymmetric profile (gentle windward side, steep slip face)."""
    a, b = direction
    ys, xs = np.mgrid[0:size, 0:size].astype(np.float32)
    phase = (a * xs + b * ys) * cycles / size + warp
    t = phase % 1.0
    up = np.clip(t / profile_slip, 0, 1)
    down = np.clip((1 - t) / (1 - profile_slip), 0, 1)
    prof = np.minimum(up, down)
    return prof * prof * (3 - 2 * prof)


def height_rock_dunes(size, seed):
    """Sandy worlds: soft swells and dune fields, with a crossing set of smaller ripples."""
    rng = np.random.default_rng(seed)
    swell = spectral(size, 4.6, rng, low=3)
    warp1 = spectral(size, 4.2, rng, low=2) * 0.9
    warp2 = spectral(size, 4.0, rng, low=3) * 0.6
    d1 = blur(waves(size, rng, 9, (2, 1), warp1, 0.62), 4.0)
    d2 = blur(waves(size, rng, 23, (1, -2), warp2, 0.55), 1.5)
    fine = spectral(size, 3.4, rng, low=48)
    return norm(swell * 0.6 + norm(d1) * 0.3 + norm(d2) * 0.08 + fine * 0.03)


def height_rock_mesa(size, seed):
    """Plateaus and mesas: stepped terraces with steep scarps, eroded at the edges."""
    rng = np.random.default_rng(seed)
    h = norm(spectral(size, 3.9, rng, low=5))
    k = 0.6   # three or four levels across the tile's range
    v = h * k
    t = np.clip((v - np.floor(v) - 0.45) / 0.55, 0, 1)
    stepped = (np.floor(v) + t * t * (3 - 2 * t)) / k
    stepped = blur(stepped, 1.5)
    rough = spectral(size, 3.3, rng, low=32)
    return norm(stepped + rough * 0.04)


def height_rock_eroded(size, seed):
    """Eroded uplands: branching valleys cut into rolling ground."""
    rng = np.random.default_rng(seed)
    base = spectral(size, 4.2, rng, low=4)
    v1 = blur(np.clip(1 - np.abs(spectral(size, 3.7, rng, low=6)), 0, None) ** 1.5, 3.0)
    v2 = blur(np.clip(1 - np.abs(spectral(size, 3.4, rng, low=18)), 0, None) ** 1.5, 1.5)
    fine = spectral(size, 3.2, rng, low=64)
    return norm(base * 0.4 - norm(v1) * 0.8 - norm(v2) * 0.35 + fine * 0.04)


def height_rock_lava(size, seed):
    """Volcanic plains: overlapping lobes of old flows with smooth tops and steep fronts, wrinkle ridges."""
    rng = np.random.default_rng(seed)
    h = np.zeros((size, size))
    for i in range(5):
        warp = spectral(size, 3.8, rng, low=4)
        n = spectral(size, 3.6, rng, low=5) + warp * 0.6
        h += np.clip((n - rng.uniform(-0.3, 0.6)) / 0.25, 0, 1) * rng.uniform(0.5, 1.0)
    wrinkles = (1 - np.abs(spectral(size, 3.2, rng, low=10))) ** 6
    fine = spectral(size, 3.0, rng, low=64)
    return norm(blur(h, 2.0) + norm(wrinkles) * 0.08 + fine * 0.03)


def height_ice_snow(size, seed):
    """Snowfields: very soft swells, wind-carved ripples (sastrugi), almost no edges."""
    rng = np.random.default_rng(seed)
    swell = spectral(size, 4.8, rng, low=3)
    warp = spectral(size, 4.2, rng, low=3) * 0.5
    rip = blur(waves(size, rng, 35, (3, 1), warp * 2.0, 0.6), 1.5)
    fine = spectral(size, 3.6, rng, low=40)
    return norm(swell + norm(rip) * 0.03 + fine * 0.03)


def voronoi(size, rng, n):
    ys, xs = np.mgrid[0:size, 0:size].astype(np.float32)
    pts = rng.uniform(0, size, (n, 2))
    d1 = np.full((size, size), 1e9, np.float32)
    d2 = np.full((size, size), 1e9, np.float32)
    idx = np.zeros((size, size), np.int32)
    for i, (py, px) in enumerate(pts):
        dd = np.hypot(torus_delta(ys, py, size), torus_delta(xs, px, size))
        closer = dd < d1
        d2 = np.where(closer, d1, np.minimum(d2, dd))
        idx = np.where(closer, i, idx)
        d1 = np.where(closer, dd, d1)
    return d1, d2, idx, pts


def height_ice_chaos(size, seed):
    """Chaos terrain: broken ice plates, each tilted and lifted a little, in a frozen matrix."""
    rng = np.random.default_rng(seed)
    d1, d2, idx, pts = voronoi(size, rng, 70)
    ys, xs = np.mgrid[0:size, 0:size].astype(np.float32)
    n = len(pts)
    tilt = rng.normal(0, 0.004, (n, 2)) / px(size)
    lift = rng.normal(0, 0.6, n)
    dy = torus_delta(ys, pts[idx, 0], size)
    dx = torus_delta(xs, pts[idx, 1], size)
    plates = lift[idx] + tilt[idx, 0] * dy + tilt[idx, 1] * dx
    gap = d2 - d1
    plates = plates * np.clip(gap / (10.0 * px(size)), 0, 1)          # sink into the matrix at the edges
    matrix = spectral(size, 3.4, rng, low=24) * 0.1
    return norm(blur(plates, 1.0) + matrix + spectral(size, 4.4, rng, low=3) * 0.3)


def height_ice_pitted(size, seed):
    """Pitted ice: dense fields of small rimless pits and knobs over gentle swells."""
    rng = np.random.default_rng(seed)
    h = spectral(size, 4.4, rng, low=4) * 0.5
    n = 5000
    radii = np.clip(2.0 * px(size) * (1 - rng.random(n)) ** (-1 / 2.2), 2.0 * px(size), 18 * px(size))
    for (cy, cx), r in zip(rng.uniform(0, size, (n, 2)), radii):
        R = int(r * 1.6) + 2
        ys = np.arange(int(cy) - R, int(cy) + R + 1) % size
        xs = np.arange(int(cx) - R, int(cx) + R + 1) % size
        gy, gx = np.meshgrid(np.arange(int(cy) - R, int(cy) + R + 1) - cy, np.arange(int(cx) - R, int(cx) + R + 1) - cx, indexing='ij')
        q = np.hypot(gy, gx) / r
        w = np.clip(1 - q, 0, 1)
        h[np.ix_(ys, xs)] -= w * w * (3 - 2 * w) * 0.12 * (r / px(size)) ** 0.7 * (1 if rng.random() < 0.85 else -0.7)
    return norm(h + spectral(size, 3.2, rng, low=64) * 0.03 * h.std())


def height_cratered_saturated(size, seed):
    """Ancient highlands: saturated with overlapping, worn craters, then fresh small ones."""
    old = blur(height_cratered(size, seed), 2.5)
    rng = np.random.default_rng(seed + 100)
    young = height_cratered_population(size, rng, 3000, 2.0 * px(size), size / 40)
    return norm(old * 0.8 + young * 0.5)


def height_cratered_population(size, rng, n, rmin, rmax):
    h = np.zeros((size, size))
    radii = np.clip(rmin * (1 - rng.random(n)) ** (-1 / 1.5), rmin, rmax)
    for (cy, cx), r in sorted(zip(rng.uniform(0, size, (n, 2)), radii), key=lambda t: -t[1]):
        R = int(r * 2.2) + 2
        ys = np.arange(int(cy) - R, int(cy) + R + 1) % size
        xs = np.arange(int(cx) - R, int(cx) + R + 1) % size
        gy, gx = np.meshgrid(np.arange(int(cy) - R, int(cy) + R + 1) - cy, np.arange(int(cx) - R, int(cx) + R + 1) - cx, indexing='ij')
        q = np.hypot(gy, gx) / r
        depth = 0.25 * (r / px(size)) ** 0.8
        w = np.clip((q - 0.3) / 0.7, 0, 1)
        bowl = -(1 - w * w * (3 - 2 * w)) * depth
        rim = 0.3 * depth * np.exp(-((q - 1) / 0.28) ** 2)
        skirt = 0.12 * depth * np.minimum(1.0, np.maximum(q, 1e-3) ** -3) * np.clip((2.1 - q) / 0.7, 0, 1)
        h[np.ix_(ys, xs)] += bowl + rim + skirt
    return norm(h)


def harmonics(ang, rng, kmax, amp, slope=0.6):
    """A random wobble around a circle: sum of sines of 2..kmax lobes, weaker as they get finer."""
    out = np.zeros_like(ang)
    for k in range(2, kmax + 1):
        out += rng.normal(0, amp / k ** slope) * np.sin(k * ang + rng.uniform(0, 2 * np.pi))
    return out


def irregular_craters(size, rng, n, rmin, rmax, warp, power=1.5, depth_scale=1.0):
    """Fresh craters that don't look stamped: scalloped, out-of-round rims of uneven height, some
    elongated (oblique hits), lobed ejecta, varied depth, flat floors and central peaks on the big
    ones, and a few worn ones. warp: a tileable field that wobbles every rim a little more."""
    h = np.zeros((size, size))
    radii = np.clip(rmin * (1 - rng.random(n)) ** (-1 / power), rmin, rmax)
    centres = rng.uniform(0, size, (n, 2))
    for (cy, cx), r in sorted(zip(centres, radii), key=lambda t: -t[1]):
        oblique = rng.random() < 0.12
        e = rng.uniform(1.4, 2.2) if oblique else rng.uniform(1.0, 1.2)
        R = int(r * 2.9 * e) + 3
        ys = np.arange(int(cy) - R, int(cy) + R + 1) % size
        xs = np.arange(int(cx) - R, int(cx) + R + 1) % size
        gy, gx = np.meshgrid(np.arange(int(cy) - R, int(cy) + R + 1) - cy, np.arange(int(cx) - R, int(cx) + R + 1) - cx, indexing='ij')
        t = rng.uniform(0, np.pi)
        u = (gx * np.cos(t) + gy * np.sin(t)) / e
        v = -gx * np.sin(t) + gy * np.cos(t)
        ang = np.arctan2(v, u)
        shape = 1 + harmonics(ang, rng, 9, 0.055) + 0.05 * warp[np.ix_(ys, xs)]
        q = np.hypot(u, v) / (r * np.maximum(shape, 0.6))
        worn = rng.random() < 0.2
        depth = 0.25 * (r / px(size)) ** 0.8 * depth_scale * rng.uniform(0.6, 1.2) * (0.45 if worn else 1.0)
        big = r > 9 * px(size)
        f0 = 0.35 if big else 0.08                      # small craters are bowls, big ones have flat floors
        w = np.clip((q - f0) / (1 - f0), 0, 1)
        bowl = -(1 - w * w * (3 - 2 * w)) * depth
        if big and rng.random() < 0.7:                  # central peak
            bowl += 0.35 * depth * np.exp(-(q / rng.uniform(0.12, 0.2)) ** 2)
        rim_h = np.clip(1 + harmonics(ang, rng, 10, 0.5, 0.5), 0.25, 1.7)
        rim_w = 0.4 if worn else 0.24
        rim_h = 1 + (rim_h - 1) * np.clip(q / 0.7, 0, 1)
        rim = 0.3 * depth * rim_h * np.exp(-((q - 1) / rim_w) ** 2)
        lobes = np.clip(1 + harmonics(ang + 0.5, rng, 10, 0.6, 0.5), 0.2, 1.8)
        if oblique:                                     # butterfly ejecta: little up- and downrange
            lobes *= 0.25 + 0.75 * np.abs(np.sin(ang)) ** 0.7
        reach = 1.7 + 0.35 * lobes
        skirt = 0.12 * depth * lobes * np.minimum(1.0, np.maximum(q, 1e-3) ** -2.5) * np.clip((reach - q) / 0.6, 0, 1)
        outside = np.clip((q - 0.85) / 0.25, 0, 1)
        skirt *= outside * outside * (3 - 2 * outside)   # lobes only outside the rim: no spokes in the bowl
        patch = h[np.ix_(ys, xs)]
        tt = np.clip((1.05 - q) / 0.45, 0, 1)
        inner = tt * tt * (3 - 2 * tt)
        h[np.ix_(ys, xs)] = patch * (1 - inner) + bowl + rim + skirt
        if big and rng.random() < 0.6:                  # a short chain of secondaries thrown downrange
            a0 = rng.uniform(0, 2 * np.pi)
            for j in range(rng.integers(3, 8)):
                d = r * rng.uniform(2.2, 4.5)
                a = a0 + rng.normal(0, 0.25)
                sy, sx = cy + d * np.sin(a), cx + d * np.cos(a)
                sr = r * rng.uniform(0.06, 0.14)
                SR = int(sr * 2.5) + 2
                sys_ = np.arange(int(sy) - SR, int(sy) + SR + 1) % size
                sxs = np.arange(int(sx) - SR, int(sx) + SR + 1) % size
                py, pxx = np.meshgrid(np.arange(int(sy) - SR, int(sy) + SR + 1) - sy, np.arange(int(sx) - SR, int(sx) + SR + 1) - sx, indexing='ij')
                su = (pxx * np.cos(a) + py * np.sin(a)) / 1.6   # stretched along the throw
                sv = -pxx * np.sin(a) + py * np.cos(a)
                sq = np.hypot(su, sv) / sr
                sd = 0.15 * (sr / px(size)) ** 0.8
                h[np.ix_(sys_, sxs)] += -sd * np.exp(-(sq / 0.7) ** 2) + 0.25 * sd * np.exp(-((sq - 1) / 0.3) ** 2)
    return h


def height_cratered_sparse(size, seed):
    """Young plains (maria): low rolling ground with wrinkle ridges, a sprinkle of tiny pits, and
    scattered fresh craters that are irregular rather than round bubbles."""
    rng = np.random.default_rng(seed)
    plains = spectral(size, 3.8, rng, low=3)
    wrinkles = (1 - np.abs(spectral(size, 3.4, rng, low=5))) ** 10
    warp = spectral(size, 2.6, rng, low=10)
    warp = warp / warp.std()
    craters = irregular_craters(size, rng, 420, 2.5 * px(size), size / 26, warp)
    tiny = irregular_craters(size, rng, 2500, 1.1 * px(size), 3.0 * px(size), warp, power=2.0, depth_scale=0.5)
    c = craters / craters.std()
    return norm(plains * 0.35 + norm(wrinkles) * 0.18 + c * 0.6 + tiny / tiny.std() * 0.08
                + spectral(size, 3.0, rng, low=48) * 0.05)


def height_cratered_dusty(size, seed):
    """Dusty, worn craters: soft rims half buried in regolith."""
    h = blur(height_cratered(size, seed), 5.0)
    rng = np.random.default_rng(seed + 7)
    return norm(h + spectral(size, 4.2, rng, low=4) * 0.4)


# How strong each relief is (the normal map's typical slope): soft kinds low, rough ones high.
STRENGTH = {'rock': 0.45, 'ice': 0.4, 'cratered': 0.45, 'rock_dunes': 0.22, 'rock_mesa': 0.45,
            'rock_eroded': 0.45, 'rock_lava': 0.4, 'ice_snow': 0.18, 'ice_chaos': 0.4,
            'ice_pitted': 0.35, 'cratered_saturated': 0.5, 'cratered_sparse': 0.35, 'cratered_dusty': 0.28}

KINDS = {'rock': height, 'ice': height_ice, 'cratered': height_cratered,
         'rock_dunes': height_rock_dunes, 'rock_mesa': height_rock_mesa, 'rock_eroded': height_rock_eroded,
         'rock_lava': height_rock_lava, 'ice_snow': height_ice_snow, 'ice_chaos': height_ice_chaos,
         'ice_pitted': height_ice_pitted, 'cratered_saturated': height_cratered_saturated,
         'cratered_sparse': height_cratered_sparse, 'cratered_dusty': height_cratered_dusty}


def normals_master(h, strength):
    """Normals for a 4096 (or any) master tile whose 2048 downsample has the given slope, so both
    packs show the same relief: the scale comes from the 2048 version's slopes."""
    size = h.shape[0]
    f = size // 2048
    h2 = h.reshape(2048, f, 2048, f).mean((1, 3)) if f > 1 else h
    dx2 = (np.roll(h2, -1, 1) - np.roll(h2, 1, 1)) * 0.5
    dy2 = (np.roll(h2, -1, 0) - np.roll(h2, 1, 0)) * 0.5
    scale = strength / (np.sqrt(dx2 ** 2 + dy2 ** 2).std() + 1e-9)
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * f   # per 2048-pixel, as the scale was measured
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * f
    n = np.stack([-dx * scale, -dy * scale, np.ones_like(h)], -1).astype(np.float32)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def write_packs(kind, paths, seed=7, master=4096):
    """One relief at master size, written at each size in paths ({4096: path, 2048: path}): the
    smaller ones are the master's own mip levels, so every pack shows the same ground."""
    h = KINDS[kind](master, seed)
    n = normals_master(h, STRENGTH[kind])
    del h
    for size in sorted(paths, reverse=True):
        cur = n
        while cur.shape[0] > size:
            s2 = cur.shape[0] // 2
            cur = cur.reshape(s2, 2, s2, 2, 3).mean((1, 3))
            cur = cur / np.linalg.norm(cur, axis=-1, keepdims=True)
        write_dds(paths[size], cur)
    return n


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


def mask(size, seed, floor=0.6, calm=0.0):
    """A tileable blotch mask that is mostly near 1 with scattered dips down to floor: the detail
    relief shows almost everywhere, at varying strength, so its repeat breaks up without leaving
    many smooth areas. calm > 0 widens the dips into smooth "valleys" (calm 1: about a third of
    the ground near floor)."""
    rng = np.random.default_rng(seed)
    n = spectral(size, 3.4, rng, low=2) * 0.8 + spectral(size, 2.8, rng, low=8) * 0.2
    n = (n - n.mean()) / n.std()
    t = np.clip((n + 1.7 - 1.3 * calm) / 1.6, 0, 1)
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
    # Light from the top left (x right, y down, z out of the surface; DirectX-style normal: G is
    # the downward component, as Bethesda's)
    light = np.array([-0.5, -0.4, 0.75]); light /= np.linalg.norm(light)
    shade = np.clip((n * light).sum(-1), 0, 1)
    img = (np.clip(0.15 + 0.85 * shade, 0, 1) * 255).astype(np.uint8)
    Image.fromarray(np.tile(img, (2, 2))).resize((1024, 1024)).save(path)


if __name__ == '__main__':
    if sys.argv[1] == '--kind':
        # --kind <rock|ice|cratered> <out.dds> [preview.png] [size] [seed] [strength]
        kind = sys.argv[2]
        size = int(sys.argv[5]) if len(sys.argv) > 5 else 2048
        seed = int(sys.argv[6]) if len(sys.argv) > 6 else 7
        strength = float(sys.argv[7]) if len(sys.argv) > 7 else STRENGTH[kind]
        n = normals(KINDS[kind](size, seed), strength)
        print(sys.argv[3], kind, size, 'mips', write_dds(sys.argv[3], n))
        if len(sys.argv) > 4 and sys.argv[4] != '-':
            preview(sys.argv[4], n)
        raise SystemExit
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
