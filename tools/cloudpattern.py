# Cloud pattern variety (Test G round 3). The game has 9 planet-wide cloud patterns for ~400
# planets (Oceanic sparse/dense, Super Rotation dense; frames A-C), so many planets share one
# (Jemison and Washakie have the very same clouds). This blends two of the game's patterns into a
# planet's own: coverage and shadow are the brighter of the two, the cloud relief (normal) is
# weighted by each pattern's coverage. Both inputs are whole-planet maps, so the result has no seams.
# Usage: python3 cloudpattern.py <planet> <atmospheremaps folder> <pattern a> <pattern b> <out folder>
#   pattern: e.g. "oceanic_02_sparse_frameb"
import os, sys
import numpy as np
from colourmap3 import read
import icecaps

TEX = 'Data/Textures/PlanetsNotBalls/Planets/'


def one(x):
    return x if x.ndim == 2 else x[..., 0]


def build(planet, folder, a, b, out):
    os.makedirs(out, exist_ok=True)
    da = one(read(os.path.join(folder, a + '_depth_layer_full_mask.dds')))
    db = one(read(os.path.join(folder, b + '_depth_layer_full_mask.dds')))
    sa = one(read(os.path.join(folder, a + '_global_shadow_mask.dds')))
    sb = one(read(os.path.join(folder, b + '_global_shadow_mask.dds')))
    na = read(os.path.join(folder, a + '_global_normal.dds'))[..., :2]
    nb = read(os.path.join(folder, b + '_global_normal.dds'))[..., :2]
    wa, wb = da[..., None] + 1e-4, db[..., None] + 1e-4
    icecaps.write(os.path.join(out, planet + '_clouds_depth_mask.dds'), np.maximum(da, db), 1)
    icecaps.write(os.path.join(out, planet + '_clouds_shadow_mask.dds'), np.maximum(sa, sb), 1)
    icecaps.write(os.path.join(out, planet + '_clouds_normal.dds'), (na * wa + nb * wb) / (wa + wb), 2)
    return 'cover %.0f%% + %.0f%% -> %.0f%%' % (100 * da.mean(), 100 * db.mean(), 100 * np.maximum(da, db).mean())


def patch(j, planet):
    """Point the cloud shell's planet-wide layer and its two blenders at the planet's own pattern."""
    objs = {o.get('ID'): o for o in j['Objects']}

    def comp(o, cls, index=0):
        return next((c for c in o.get('Components', []) if c['Type'] == cls and c['Index'] == index), None)

    def target(o, cls, index=0):
        c = comp(o, cls, index)
        return objs.get(c['Data']['ID']) if c and c['Data'].get('ID') else None

    top = j['Objects'][0]
    ts = target(target(target(top, 'BSMaterial::LayerID', 0), 'BSMaterial::MaterialID'), 'BSMaterial::TextureSetID')
    comp(ts, 'BSMaterial::MRTextureFile', 1)['Data']['FileName'] = TEX + planet + '_clouds_normal.dds'
    comp(ts, 'BSMaterial::MRTextureFile', 2)['Data']['FileName'] = TEX + planet + '_clouds_depth_mask.dds'
    for bi, kind in ((0, 'shadow'), (1, 'depth')):
        comp(target(top, 'BSMaterial::BlenderID', bi), 'BSMaterial::MRTextureFile', 0)['Data']['FileName'] = TEX + '%s_clouds_%s_mask.dds' % (planet, kind)
    return j


def fluffy(j, large='CloudsLargeFluffyDense01', small_scale=1.5):
    """The cloud shell's tiling layers: the large one swapped for another of the game's tiling
    clouds, the small one repeated small_scale times more often (finer puffs)."""
    objs = {o.get('ID'): o for o in j['Objects']}

    def comp(o, cls, index=0):
        return next((c for c in o.get('Components', []) if c['Type'] == cls and c['Index'] == index), None)

    def target(o, cls, index=0):
        c = comp(o, cls, index)
        return objs.get(c['Data']['ID']) if c and c['Data'].get('ID') else None

    top = j['Objects'][0]
    l2 = target(top, 'BSMaterial::LayerID', 1)
    ts = target(target(l2, 'BSMaterial::MaterialID'), 'BSMaterial::TextureSetID')
    for slot, kind in ((0, 'color'), (1, 'normal'), (2, 'opacity')):
        comp(ts, 'BSMaterial::MRTextureFile', slot)['Data']['FileName'] = \
            'Data/Textures/Planets/HoudiniPlanets/TilingMetalRough/%s_%s.DDS' % (large, kind)
    uv = target(target(top, 'BSMaterial::LayerID', 2), 'BSMaterial::UVStreamID')
    sc = comp(uv, 'BSMaterial::Scale')['Data']['Value']['Data']
    sc['x'], sc['y'] = '%g' % (float(sc['x']) * small_scale), '%g' % (float(sc['y']) * small_scale)
    return j


if __name__ == '__main__':
    print(build(*sys.argv[1:6]))


BLANK = 'Data/Textures/Planets/HoudiniPlanets/BakedMaps/blank_white.DDS'


def haze(j, colour, opacity='0.6', patchy=None, scale=None, start='0', stop='88', edge='1'):
    """Test: the cloud shell's third layer becomes a haze, an even tint over the whole shell that is
    clear where you look straight down and thickens toward the planet's edge (the shell's edge
    falloff, now on for that layer too): an atmosphere seen from space. The small tiling clouds
    of that layer give way to it."""
    objs = {o.get('ID'): o for o in j['Objects']}

    def comp(o, cls, index=0):
        return next((c for c in o.get('Components', []) if c['Type'] == cls and c['Index'] == index), None)

    def target(o, cls, index=0):
        c = comp(o, cls, index)
        return objs.get(c['Data']['ID']) if c and c['Data'].get('ID') else None

    top = j['Objects'][0]
    l3 = target(top, 'BSMaterial::LayerID', 2)
    mat = target(l3, 'BSMaterial::MaterialID')
    ts = target(mat, 'BSMaterial::TextureSetID')
    def file(o, slot, name):
        # a planet's own value, or one it inherits from the template: set it here either way
        o['Components'] = [c for c in o.get('Components', []) if not (c['Type'] == 'BSMaterial::MRTextureFile' and c['Index'] == slot)]
        o['Components'].append({'Data': {'FileName': name}, 'Index': slot, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2})

    # patchy: one of the game's tiling cloud opacity textures, so the haze isn't uniform
    file(ts, 0, BLANK)
    file(ts, 2, 'Data/Textures/Planets/HoudiniPlanets/TilingMetalRough/%s_opacity.DDS' % patchy if patchy else BLANK)
    if scale:
        uv = target(l3, 'BSMaterial::UVStreamID')
        sc = comp(uv, 'BSMaterial::Scale')
        if sc:
            sc['Data']['Value']['Data'].update({'x': scale[0], 'y': scale[1]})
    r, g, b = colour
    mat['Components'] = [c for c in mat.get('Components', []) if c['Type'] != 'BSMaterial::Color']
    mat['Components'].append({'Data': {'Value': {'Data': {'x': r, 'y': g, 'z': b, 'w': opacity}, 'Type': 'XMFLOAT4'}}, 'Index': 0, 'Type': 'BSMaterial::Color'})
    # everywhere, not only where the cloud pattern has depth
    file(target(top, 'BSMaterial::BlenderID', 1), 0, BLANK)
    f = comp(top, 'BSMaterial::LayeredEdgeFalloffComponent')['Data']
    f['ActiveLayersMask'] = str(int(f.get('ActiveLayersMask', '1')) | 4)
    for k, v in (('FalloffStartAngles', start), ('FalloffStopAngles', stop), ('FalloffStartOpacities', '0'), ('FalloffStopOpacities', edge)):
        lst = f.setdefault(k, {'Data': ['0', '0', '0'], 'ElementType': 'float', 'Type': '<collection>'})
        lst['Data'][2] = v
    return j
