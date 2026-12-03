# Planet colour maps, third try (Test F3): the game's own colour map with the planet's own relief
# baked in, so the new detail follows the terrain the game lights:
#   - the base layer's shared relief (terrainmapsshared/<set>_ao.dds and _normal.dds, laid out like
#     the colour map): valleys darker and a little richer, crests lighter and a little drier;
#   - larger tone patches and fine grain on land, strongest where the map is flat;
#   - oceans from the planet's own ocean mask (<planet>_ocean_mask.dds: white water, black land,
#     soft near the coasts): smooth water, darker with depth, a light teal shelf where it's shallow;
#   - 2x upscale first, half a pixel of blur last.
# Usage: python3 colourmap3.py <color.dds> <ao.dds> <normal.dds> <ocean_mask.dds|-> <out.dds|-> <subtle|medium|strong>
import io, struct, sys
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, zoom as nd_zoom
from colourmap2 import srgb_to_lin, lin_to_srgb, blur, fractal, write_dds

LOOKS = {  # AO, curvature, patches, grain, colour variation, ocean depth, shelf
    'subtle': (0.45, 0.6, 0.05, 0.04, 0.02, 0.15, 0.30),
    'medium': (0.80, 1.0, 0.09, 0.07, 0.035, 0.22, 0.45),
    'strong': (1.20, 1.5, 0.14, 0.10, 0.05, 0.30, 0.60),
}


def read(path, mode=None):
    b = bytearray(open(path, 'rb').read())
    if b[84:88] == b'DX10' and struct.unpack_from('<I', b, 128)[0] == 72:
        struct.pack_into('<I', b, 128, 71)
    im = Image.open(io.BytesIO(bytes(b)))
    if mode:
        im = im.convert(mode)
    return np.asarray(im, dtype=np.float32) / 255.0


def up(a, f):
    if a.ndim == 3:
        return np.stack([nd_zoom(a[..., c], f, order=3, mode='reflect', grid_mode=True) for c in range(a.shape[2])], -1).astype(np.float32)
    return nd_zoom(a, f, order=3, mode='reflect', grid_mode=True).astype(np.float32)


def enhance(rgb, ao, nrm, ocean, look):
    k_ao, k_curv, patches, grain, tint, depthK, shelfK = LOOKS[look]
    lin = np.clip(up(srgb_to_lin(rgb), 2), 0, 1)
    h, w = lin.shape[:2]
    ao = np.clip(up(ao, h / ao.shape[0]), 0.02, 1.0)
    nx = up(nrm[..., 0] * 2 - 1, h / nrm.shape[0])
    ny = up(nrm[..., 1] * 2 - 1, h / nrm.shape[0])
    # curvature: + on crests, - in valleys (the normal map's divergence, smoothed a little)
    curv = -(np.gradient(nx, axis=1) + np.gradient(ny, axis=0))
    curv = gaussian_filter(curv, 1.5)
    curv = np.tanh(curv / (curv.std() * 2.0 + 1e-6))
    if ocean is not None:
        water = np.clip(up(ocean, h / ocean.shape[0]), 0, 1)
    else:
        water = np.zeros((h, w), np.float32)
    wet = np.clip((water - 0.35) / 0.3, 0, 1)            # 0 land .. 1 water, soft at the coast
    land = 1.0 - wet
    lum = (0.2126 * lin[..., 0] + 0.7152 * lin[..., 1] + 0.0722 * lin[..., 2]).astype(np.float32)
    edge = np.abs(lum - blur(lum, 3.0)) / (blur(lum, 3.0) + 0.02)
    flat = np.clip(1.0 - edge / 0.12, 0.0, 1.0)

    out = lin.copy()
    # relief: AO darkens, curvature lightens crests / darkens valleys; valleys a little richer
    shade = (ao ** k_ao) * (1.0 + 0.10 * k_curv * curv)
    shade = 1.0 + (shade - 1.0) * land
    out *= shade[..., None]
    grey = (0.2126 * out[..., 0] + 0.7152 * out[..., 1] + 0.0722 * out[..., 2])[..., None]
    sat = 1.0 + (-0.10 * curv * k_curv * land)[..., None]          # crests drier, valleys richer
    out = grey + (out - grey) * sat
    # tone patches and grain, mostly where the map is flat
    wgt = (0.35 + 0.65 * flat) * land
    out *= (1.0 + patches * np.tanh(fractal(h, w, 31, lo=24.0, hi=700.0, slope=1.1)) * wgt)[..., None]
    out *= (1.0 + grain * np.tanh(fractal(h, w, 11)) * wgt)[..., None]
    for c, seed in enumerate((21, 22, 23)):
        out[..., c] *= 1.0 + tint * np.tanh(fractal(h, w, seed, lo=6.0, hi=200.0)) * wgt
    # oceans: smooth water, darker with depth, a teal shelf where it's shallow
    if ocean is not None:
        deep = np.clip((water - 0.5) / 0.5, 0, 1) ** 0.7        # the mask's soft rise from the coast
        shelf = np.clip(1.0 - np.abs(water - 0.55) / 0.2, 0, 1) * (1 - deep)
        # water-only blur (land colour mustn't bleed into the sea along the coasts)
        smooth = blur(out * wet[..., None], 3.0) / (blur(wet, 3.0)[..., None] + 1e-4)
        wc = smooth * (1.0 - depthK * deep)[..., None]
        wc *= 1.0 + shelfK * shelf[..., None] * np.array([0.55, 1.0, 1.05], np.float32)
        out = out * land[..., None] + wc * wet[..., None]
    out = blur(out, 0.5)
    return lin_to_srgb(out)


if __name__ == '__main__':
    rgb = read(sys.argv[1], 'RGB')
    ao = read(sys.argv[2], 'L')
    nrm = read(sys.argv[3], 'RGB')
    ocean = read(sys.argv[4], 'L') if sys.argv[4] != '-' else None
    out = enhance(rgb, ao, nrm, ocean, sys.argv[6])
    if sys.argv[5] != '-':
        print(sys.argv[5], out.shape, write_dds(sys.argv[5], out), 'levels')
    np.save((sys.argv[5] if sys.argv[5] != '-' else '/tmp/cm3') + '.npy', (out * 255).astype(np.uint8))
