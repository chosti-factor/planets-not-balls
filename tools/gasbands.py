# Gas giant bands that drift (Test H).
#
# A gas giant's bands come from its "_atmosphere" material (226 of them, all on one layered
# template, with the band masks in NoiseMaps), drawn over the planet. Effect materials can flow
# (the cloud shells do), so this gives that material a flow map: zonal jets, alternating east and
# west with latitude like Jupiter's, so neighbouring bands slide past each other.
#
# The planet maps are two hemisphere squares stacked (north on top), each with its pole at the
# centre; lines of latitude are rounded squares around it (see the band masks), so "along the
# latitude" is the tangent of those rings.
# Usage: python3 gasbands.py <out flow map .dds> [width]
import sys
import numpy as np
import icecaps

FLOW_MAP = 'Data/Textures/PlanetsNotBalls/Planets/GasGiantJets01_flow_normal.dds'
JETS = 7          # bands of alternating flow from pole to equator
P = 8             # how square the latitude rings are (the band masks look like p ~ 8)


def jets(width=1024):
    h, w = width * 2, width
    out = np.zeros((h, w, 2), np.float32)
    for half, sign in ((0, 1.0), (1, -1.0)):
        y, x = np.mgrid[0:w, 0:w].astype(np.float32)
        u = (x + 0.5) / w * 2 - 1
        v = (y + 0.5) / w * 2 - 1
        L = (np.abs(u) ** P + np.abs(v) ** P) ** (1.0 / P)      # 0 at the pole, 1 at the equator
        gx = np.sign(u) * np.abs(u) ** (P - 1)
        gy = np.sign(v) * np.abs(v) ** (P - 1)
        n = np.maximum(np.sqrt(gx * gx + gy * gy), 1e-6)
        tx, ty = -gy / n, gx / n                                 # along the ring
        speed = np.sin(np.pi * JETS * np.clip(L, 0, 1)) * (0.35 + 0.65 * np.clip(L, 0, 1)) * np.clip(L * 6, 0, 1)
        out[half * w:(half + 1) * w, :, 0] = sign * tx * speed
        out[half * w:(half + 1) * w, :, 1] = sign * ty * speed
    return out * 0.9


def write(path, width=1024):
    f = jets(width)
    icecaps.write(path, f * 0.5 + 0.5, 2)   # BC5 SNORM, like the game's flow maps
    return f


def add_flow(j, speed='0.03', extent='0.05'):
    """Give a gas giant's _atmosphere material the jets flow, on its first layer's UV stream."""
    objs = {o.get('ID'): o for o in j['Objects']}
    top = j['Objects'][0]
    l1 = objs[next(c['Data']['ID'] for c in top['Components'] if c['Type'] == 'BSMaterial::LayerID' and c['Index'] == 0)]
    uv = next(c['Data']['ID'] for c in l1['Components'] if c['Type'] == 'BSMaterial::UVStreamID')
    top['Components'] = [c for c in top['Components'] if c['Type'] != 'BSMaterial::FlowSettingsComponent']
    top['Components'].append({'Data': {'FlowExtent': extent, 'FlowSpeed': speed,
                                       'TargetUVStream': {'Data': {'ID': uv}, 'Type': 'BSMaterial::UVStreamID'},
                                       'FlowMap': {'Data': {'FileName': FLOW_MAP}, 'Type': 'BSMaterial::TextureFile', 'Version': 1}},
                              'Index': 0, 'Type': 'BSMaterial::FlowSettingsComponent', 'Version': 1})
    return j


if __name__ == '__main__':
    write(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 1024)
