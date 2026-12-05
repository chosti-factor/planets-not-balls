# Polar caps as ice (Test G round 2). Many planets have their white caps only in the colour map:
# every layer covers the whole planet, so the caps get the rock's relief and roughness. This makes,
# for one planet, from the game's own files:
#   - the cap mask, from the colour map (bright and nearly grey, filled, soft-edged);
#   - layer 1's relief, roughness and AO: the planet's rock set outside the caps, a game ice set
#     inside (the far version of the planet reads the same files);
#   - layer 2's and 3's blend masks with the caps cut out, so the tiling rock relief stops at the ice.
# Usage: python3 icecaps.py <planet> <vanilla houdiniplanets folder> <rock set> <ice set> <surface_a mask name> <out textures folder>
#   e.g. icecaps.py Jemison ".../houdiniplanets" rock_04_thermal ice_03_thermal jemison_surface_a_mask.dds out/Textures/PlanetsNotBalls/Planets
import os, struct, sys
import numpy as np
from scipy.ndimage import gaussian_filter, binary_opening, binary_closing, binary_fill_holes, label
from colourmap3 import read
import detailnormal

TEX = 'Data/Textures/PlanetsNotBalls/Planets/'
# The game's ice sets are only a little smoother than its rock (roughness about 0.52-0.58 against
# 0.62-0.70), too little to read as ice from orbit: the caps get the ice set's roughness x0.75.
CAP_ROUGH = 0.75


def cap_mask(colour):
    hi, lo, lum = colour.max(2), colour.min(2), colour.mean(2)
    sat = (hi - lo) / np.maximum(hi, 1e-3)
    s = gaussian_filter(((lum > 0.5) & (sat < 0.12)).astype(np.float32), 4) > 0.5
    s = binary_fill_holes(binary_closing(binary_opening(s, iterations=3), iterations=12))
    lab, n = label(s)
    sizes = np.bincount(lab.ravel())
    # caps, not snowy specks or pale ground elsewhere: big enough, and reaching the pole's
    # neighbourhood (each hemisphere is a square with its pole at the centre)
    h, w = s.shape
    yy, xx = np.mgrid[0:h, 0:w]
    half = h // 2
    cy = np.where(yy < half, half / 2, half + half / 2)
    near = (np.abs(yy - cy) < half * 0.22) & (np.abs(xx - w / 2) < w * 0.22)
    keep = np.isin(lab, [i for i in range(1, n + 1) if sizes[i] > 20000 and near[lab == i].any()])
    return np.clip(gaussian_filter(keep.astype(np.float32), 10) * 1.6 - 0.3, 0, 1)


def down(a):
    h, w = a.shape[:2]
    return a.reshape(h // 2, 2, w // 2, 2, *a.shape[2:]).mean((1, 3))


def bc4_blocks(ch, enc=detailnormal.bc4_unorm):
    rows = []
    for y in range(0, ch.shape[0], 512):   # in strips: the encoder is memory-hungry
        rows.append(enc(np.ascontiguousarray(ch[y:y + 512])))
    return np.concatenate(rows)


def level_bytes(a, channels):
    h, w = a.shape[:2]
    if h < 4 or w < 4:
        a = np.tile(a, (max(1, 4 // h), max(1, 4 // w)) + (1,) * (a.ndim - 2))[:max(h, 4), :max(w, 4)]
    if channels == 1:
        return bc4_blocks(np.clip(np.round(a * 255), 0, 255).astype(np.int32)).tobytes()
    # the game's normal maps are BC5 SNORM (DXGI 84); read() hands them over as 0-1
    q = np.clip(np.round((a * 2 - 1) * 127), -127, 127).astype(np.int32)
    r, g = bc4_blocks(q[..., 0], detailnormal.bc4_snorm), bc4_blocks(q[..., 1], detailnormal.bc4_snorm)
    return np.concatenate([r, g], 1).tobytes()


def write(path, a, channels):
    """BC4 UNORM (1 channel, DXGI 80) or BC5 SNORM (2 channels, DXGI 84), every mip, DX10 header."""
    h, w = a.shape[:2]
    levels = []
    cur = a
    while True:
        levels.append(level_bytes(cur, channels))
        if cur.shape[0] == 1 and cur.shape[1] == 1:
            break
        if cur.shape[0] > 1 and cur.shape[1] > 1:
            cur = down(cur)
        elif cur.shape[0] > 1:
            cur = (cur[0::2] + cur[1::2]) / 2
        else:
            cur = (cur[:, 0::2] + cur[:, 1::2]) / 2
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000
    header = struct.pack('<4s7I44x', b'DDS ', 124, flags, h, w, len(levels[0]), 1, len(levels))
    pixfmt = struct.pack('<2I4s5I', 32, 0x4, b'DX10', 0, 0, 0, 0, 0)
    caps = struct.pack('<5I', 0x1000 | 0x8 | 0x400000, 0, 0, 0, 0)
    dx10 = struct.pack('<5I', 80 if channels == 1 else 84, 3, 0, 1, 0)
    with open(path, 'wb') as f:
        f.write(header + pixfmt + caps + dx10)
        for lv in levels:
            f.write(lv)
    return len(levels)


def one(x):
    return x if x.ndim == 2 else x[..., 0]


def build(planet, vanilla, rock, ice, surface_a, out, ocean_rough=None, cap_normal=1.0, cap_rough=None):
    """ocean_rough: also set layer 1's roughness under the oceans (the planet's ocean mask) to this.
    cap_normal: how much of the ice relief the caps get (0: flat, smooth snow; 1: the ice set's).
    cap_rough: the caps' roughness (None: the ice set's x CAP_ROUGH)."""
    os.makedirs(out, exist_ok=True)
    shared = os.path.join(vanilla, 'terrainmapsshared')
    cap = cap_mask(read(os.path.join(vanilla, 'biomemasks', planet.lower() + '_color.dds'), 'RGB'))
    k = cap[..., None]
    nr = read(os.path.join(shared, rock + '_normal.dds'))[..., :2]
    ni = read(os.path.join(shared, ice + '_normal.dds'))[..., :2]
    flat = np.full_like(ni, 0.5)
    ni = flat + (ni - flat) * cap_normal
    write(os.path.join(out, planet + '_l1_normal.dds'), nr * (1 - k) + ni * k, 2)
    for kind in ('rough', 'ao'):
        r = one(read(os.path.join(shared, '%s_%s.dds' % (rock, kind))))
        i = one(read(os.path.join(shared, '%s_%s.dds' % (ice, kind))))
        if kind == 'rough':
            i = i * CAP_ROUGH if cap_rough is None else np.full_like(i, float(cap_rough))
        elif cap_normal < 1.0:
            i = 1 - (1 - i) * cap_normal   # AO: less relief, less shading
        v = r * (1 - cap) + i * cap
        if kind == 'rough' and ocean_rough is not None:
            # the ocean mask is 512x1024 (white water): up to the relief's size, soft at the coast
            from scipy.ndimage import zoom
            m = one(read(os.path.join(vanilla, 'biomemasks', planet.lower() + '_ocean_mask.dds')))
            m = np.clip(zoom(m, 4, order=1), 0, 1)[:v.shape[0], :v.shape[1]]
            v = v * (1 - m) + float(ocean_rough) * m
        write(os.path.join(out, '%s_l1_%s.dds' % (planet, kind)), v, 1)
    small = down(cap)
    small = down(small)                                   # 2048x4096 -> 512x1024, the masks' size
    write(os.path.join(out, planet + '_l2_mask.dds'), 1 - small, 1)
    a = one(read(os.path.join(vanilla, 'biomemasks', surface_a)))
    write(os.path.join(out, planet + '_l3_mask.dds'), a * (1 - small), 1)
    return '%.1f%% of the map is cap' % (100 * (cap > 0.5).mean())


def patch(j, planet):
    """Point the planet's material at the files above: layer 1's normal, roughness and AO, and the
    blend masks of layers 2 and 3."""
    def objs():
        return {o.get('ID'): o for o in j['Objects']}

    def comp(o, cls, index=0):
        return next((c for c in o.get('Components', []) if c['Type'] == cls and c['Index'] == index), None)

    def target(o, cls, index=0):
        c = comp(o, cls, index)
        return objs().get(c['Data']['ID']) if c and c['Data'].get('ID') else None

    top = j['Objects'][0]
    layer = target(top, 'BSMaterial::LayerID', 0)
    ts = target(target(layer, 'BSMaterial::MaterialID'), 'BSMaterial::TextureSetID')
    for slot, kind in ((1, 'normal'), (3, 'rough'), (5, 'ao')):
        comp(ts, 'BSMaterial::MRTextureFile', slot)['Data']['FileName'] = TEX + '%s_l1_%s.dds' % (planet, kind)
    for bi, name in ((0, 'l2'), (1, 'l3')):
        comp(target(top, 'BSMaterial::BlenderID', bi), 'BSMaterial::MRTextureFile', 0)['Data']['FileName'] = TEX + '%s_%s_mask.dds' % (planet, name)
    return j


if __name__ == '__main__':
    print(build(*sys.argv[1:7]))
