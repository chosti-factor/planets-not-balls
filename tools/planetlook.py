# Planet look test mods (0.2.15 round): each effect on its own sample planets, as separate MO2 mods
# that can all be active at once (no two touch the same .mat file).
#   A Faster clouds     - atmosphere (cloud shell) FlowSpeed x4: Jemison, Volii Alpha, Niira, Hyla II
#   B Atmosphere rim    - clouds stay dense to the limb (edge falloff) and light through when backlit:
#                         Akila, Venus, Titan, Maheo
#   C Water             - ocean ripple normal 0.02 -> 0.3 (Jemison); the same plus the planet's own cloud
#                         flow map moving the ocean layer (Codos, experimental)
#   D Colour detail     - land layers 2-4 get a tiling colour texture made from their relief (lighter
#                         crests, darker hollows), tinted by the layer's own colour: Callisto, Washakie
#   E Gas giant flow    - Jupiter's single layer moved by a cloud flow map (experimental)
# C and D planets also carry the Surface Detail relief, so put these mods below Surface Detail.
# Usage: python3 planetlook.py <materialsbeta.cdb> <survey.json> <out dir>
import json, os, struct, subprocess, sys
import numpy as np
import matjson, planetdetail, detailnormal, icecaps, cloudpattern

FOLDER = 'MATERIALS\\Layered\\LayeredMaterials\\HoudiniPlanets\\%s.mat'
MODS = {
    'A': 'PlanetsNotBalls - Test A Faster Clouds',
    'B': 'PlanetsNotBalls - Test B Atmosphere Rim',
    'C': 'PlanetsNotBalls - Test C Water',
    'D': 'PlanetsNotBalls - Test D Colour Detail',
    'E': 'PlanetsNotBalls - Test E Gas Giant Flow',
    'G': 'PlanetsNotBalls - Test G Full Look',
    'H': 'PlanetsNotBalls - Test H New Planets',
}
# G: the colour map test planets with everything chosen so far in one place (load it below A-D):
# planet -> (rim look, ocean roughness or None for no ocean). Every planet gets the Surface Detail
# relief, and clouds x CLOUD_SPEED when it has a cloud shell.
# Round 6: Akila's relief too strong (its layer 2 has the plain rock relief at the game's 0.6)
FULL_LOOK = {'Jemison': ('fade', '0.15'), 'Akila': ('soft', '0.15'), 'Washakie': ('fade', None),
             'Callisto': ('soft', None), 'Linnaeus II': ('soft', '0.1')}
RELIEF_STRENGTH = {'Akila': 0.6}
# ...and the other way to calm it: the same strength, with smooth "valleys" where the relief fades
# out (about a quarter of the ground). Jemison has the same game settings as Akila (0.6 / 0.25).
VALLEYS = {'Jemison'}
# Polar caps as ice (icecaps.py makes the textures): layer 1 gets ice relief and roughness on the
# caps, and layers 2-3 (our rock relief) stop at the caps
ICE_CAPS = {'Jemison', 'Akila', 'Linnaeus II'}
# Round 3, clouds: Jemison fluffier tiling layers; Washakie (same clouds as Jemison in the game) its
# own pattern blended from two of the game's; Akila as before, to compare
CLOUD_FLUFFY = {'Jemison'}
# Round 3, oceans: roughness 0.15 and 0.45 looked the same (matte). Two guesses, one per planet:
# Jemison: layer 1's own roughness map is 0.1 under the oceans (icecaps.py --ocean-rough), in case
#   the ocean layer's blender doesn't pass roughness on;
# Akila: the ocean blender's flags 1-3 switched on (unnamed in the files; 0 is "blend colour",
#   4 "additive normals"), in case one of them is "blend roughness"
OCEAN_BLENDER_FLAGS = {'Akila': (1, 2, 3), 'Linnaeus II': (1, 2, 3)}
# Round 4: oceans were hard to judge under clouds: Linnaeus II has oceans and no cloud shell, and
# gets both ways at once (layer 1 at 0.08 under the oceans, the flags on, the ocean layer at 0.1)
CLOUD_BLEND = {'Washakie': ('oceanic_02_sparse_frameb', 'oceanic_02_dense_framea')}
CLOUD_SPEED = 3.0   # round 1: x4 a bit fast; round 2: x2.5 too slow; Test G: x3.5 a bit fast
# by the planet's cloud pattern (the start of the file name); anything else: CLOUD_SPEED
CLOUD_SPEEDS = {'oceanic_02_sparse': 3.0, 'oceanic_02_dense': 3.0, 'super rotation_01_dense': 3.0}
OCEAN_NORMAL = None   # Test C's 0.3 made Jemison's oceans look rough: back to the game's (0.02)
GAS_FLOWMAP = 'Data/Textures/Planets/HoudiniPlanets/AtmosphereMaps/Oceanic_02_Dense_FrameA_global_flow_normal.dds'
COLOUR_TEX = 'Data/Textures/PlanetsNotBalls/PlanetDetail%s01_color.dds'
COLOUR_SIZE = 1024


def comp(o, cls, index=0):
    for c in o.get('Components', []):
        if c['Type'] == cls and c['Index'] == index:
            return c
    return None


def put(o, c):
    o['Components'] = [x for x in o['Components'] if not (x['Type'] == c['Type'] and x['Index'] == c['Index'])]
    o['Components'].append(c)


def objects(j):
    return {o.get('ID', '<top>'): o for o in j['Objects']}


def target(j, o, cls, index=0):
    c = comp(o, cls, index)
    return objects(j).get(c['Data']['ID']) if c and c['Data'].get('ID') else None


def write(out, mod, name, j):
    folder = os.path.join(out, MODS[mod], 'Materials', 'Layered', 'LayeredMaterials', 'HoudiniPlanets')
    os.makedirs(folder, exist_ok=True)
    j['Filename'] = FOLDER % name
    with open(os.path.join(folder, name + '.mat'), 'w', newline='\n') as f:
        f.write(json.dumps(j, indent=2))


def atmosphere(db, body):
    return db.material('HoudiniPlanet_%s_atmosphere' % body)


def versions(j):
    """The material and its far version (LOD 2), which has its own flow and edge settings: change
    both, or the clouds go back to the game's look from far away."""
    top = j['Objects'][0]
    out = [top]
    for c in top.get('Components', []):
        if c['Type'] == 'BSMaterial::LODMaterialID' and c['Data'].get('ID') in objects(j):
            out.append(objects(j)[c['Data']['ID']])
    return out


def cloud_speed(j):
    names = json.dumps(j).lower()
    for pattern, k in CLOUD_SPEEDS.items():
        if pattern + '_frame' in names:
            return k
    return CLOUD_SPEED


def faster_clouds(db, body, j=None):
    j = j or atmosphere(db, body)
    said = []
    for o in versions(j):
        c = comp(o, 'BSMaterial::FlowSettingsComponent')
        if not c:
            continue
        old = float(c['Data'].get('FlowSpeed', '0.02'))
        c['Data']['FlowSpeed'] = '%g' % round(old * cloud_speed(j), 4)
        said.append('%g -> %s' % (old, c['Data']['FlowSpeed']))
    return j, 'FlowSpeed ' + ', far '.join(said)


# round 1 (backlight 0.6, limb opacity 0.85): the rim showed, but far too bright and high above
# the planet. Round 2 tries two softer looks: (backlight, limb opacity, start angle)
RIM_LOOKS = {'soft': ('0', '0.35', '55'), 'glow': ('0.15', '0.6', '50'),
             # round 4: the shell less like a shell: unchanged looking down, fading out to nothing
             # toward the edge, on every cloud layer
             'fade': ('0', '0', '50')}


def rim(db, body, look, j=None):
    backlight, limb, start = RIM_LOOKS[look]
    j = j or atmosphere(db, body)
    for o in versions(j):
        e = comp(o, 'BSMaterial::EffectSettingsComponent')
        if e and float(backlight) > 0:
            e = e['Data']
            e['BackLightingEnable'] = 'true'
            e['BacklightingScale'] = backlight
            e['BacklightingSharpness'] = '0'
            e['BacklightingTransparencyFactor'] = '0.5'
        f = comp(o, 'BSMaterial::LayeredEdgeFalloffComponent')
        if not f:
            continue
        every = look == 'fade'
        n = 3 if every else 1
        for k, v in (('FalloffStartAngles', start), ('FalloffStopAngles', '85' if every else '89'),
                     ('FalloffStartOpacities', '1'), ('FalloffStopOpacities', limb)):
            f['Data'][k] = {'Data': [v] * n + ['0'] * (3 - n), 'ElementType': 'float', 'Type': '<collection>'}
        if every:
            f['Data']['ActiveLayersMask'] = '7'
    return j, '%s: backlight %s, edge %s-%s deg, limb opacity %s (near and far)' % (look, backlight or 'off', start, '85' if look == 'fade' else '89', limb)


def planet_with_detail(db, survey, clues, body, strength=1.0, valleys=False):
    j, what = planetdetail.build(db, survey, clues, body, strength,
                                 planetdetail.VALLEY_MASK if valleys else planetdetail.MASK)
    if j and valleys:
        what += ' (valleys mask)'
    if j and strength != 1.0:
        what += ' (relief x%g)' % strength
    if not j:
        j = db.material('HoudiniPlanet_' + body)
        what = 'no relief (%s)' % what
    return j, what


def water(db, survey, clues, body, flow, red=False, rough=None, strength=1.0, valleys=False):
    j, what = planet_with_detail(db, survey, clues, body, strength, valleys)
    top = j['Objects'][0]
    layer = target(j, top, 'BSMaterial::LayerID', 3)
    mat = target(j, layer, 'BSMaterial::MaterialID')
    ts = target(j, mat, 'BSMaterial::TextureSetID')
    if OCEAN_NORMAL is not None:
        put(ts, {'Data': {'Value': OCEAN_NORMAL}, 'Index': 0, 'Type': 'BSMaterial::MaterialParamFloat'})
        what += '; ocean normal 0.02 -> ' + OCEAN_NORMAL
    if rough is not None:
        # round 4: the ocean's roughness (texture slot 3's flat value, 0.3 in the game): lower is a
        # tighter, brighter sun glint; higher a broader, softer sheen
        r = comp(ts, 'BSMaterial::TextureReplacement', 3)
        r['Data']['Color']['Data']['Value']['Data'].update({'x': rough, 'y': rough, 'z': rough})
        what += '; ocean roughness 0.3 -> ' + rough
    if red:
        # diagnostic: show where the ocean layer is (its blender's mask), painted red
        col = comp(mat, 'BSMaterial::Color')
        col['Data']['Value']['Data'].update({'x': '1', 'y': '0', 'z': '0'})
        blender = target(j, top, 'BSMaterial::BlenderID', 2)
        put(blender, {'Data': {'Value': 'true'}, 'Index': 0, 'Type': 'BSMaterial::ParamBool'})
        what += '; ocean layer painted red (blend colour on)'
    if flow:
        a = comp(atmosphere(db, body)['Objects'][0], 'BSMaterial::FlowSettingsComponent')['Data']
        uv = comp(layer, 'BSMaterial::UVStreamID')['Data']['ID']
        put(top, {'Data': {'FlowExtent': '0.04', 'FlowSpeed': '0.03', 'FlowIsAnimated': 'true',
                           'TargetUVStream': {'Data': {'ID': uv}, 'Type': 'BSMaterial::UVStreamID'},
                           'UVStreamTargetLayer': 'Layer4', 'ApplyFlowOnANMR': 'true',
                           'FlowMap': a['FlowMap']},
                  'Index': 0, 'Type': 'BSMaterial::FlowSettingsComponent', 'Version': 1})
        what += '; ocean flow (' + a['FlowMap']['Data']['FileName'].rsplit('/', 1)[1] + ')'
    return j, what


def colour_name(var):
    return ''.join(w.capitalize() for w in var.split('_'))


def colour_detail(db, survey, clues, body, means):
    j, what = planetdetail.build(db, survey, clues, body)
    if not j:
        return None, what, []
    top = j['Objects'][0]
    used = []
    for part in what.split(', '):
        li, var = int(part.split()[0][1:]), part.split()[1]
        layer = target(j, top, 'BSMaterial::LayerID', li - 1)
        mat = target(j, layer, 'BSMaterial::MaterialID')
        ts = target(j, mat, 'BSMaterial::TextureSetID')
        r = comp(ts, 'BSMaterial::TextureReplacement', 0)
        if r:
            r['Data']['Enabled'] = 'false'
        put(ts, {'Data': {'FileName': COLOUR_TEX % colour_name(var)}, 'Index': 0, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2})
        # the texture averages below 1: raise the layer's tint to keep its brightness
        col = comp(mat, 'BSMaterial::Color')
        if col:
            v = col['Data']['Value']['Data']
            rgb = [float(v[k]) for k in 'xyz']
            k = min(1.0 / means[var], 1.0 / max(max(rgb), 1e-3))
            for key, x in zip('xyz', rgb):
                v[key] = '%g' % round(x * k, 4)
        used.append(var)
    return j, what + '; colour on ' + ', '.join('L' + p.split()[0][1:] for p in what.split(', ')), used


# --- the tiling colour textures ---

def srgb(lin):
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * np.power(lin, 1 / 2.4) - 0.055)


def albedo(var, seed=7, master=4096):
    """Linear albedo from the same relief the normal map shows: crests lighter, hollows darker."""
    h = detailnormal.KINDS[var](master, seed)
    f = master // COLOUR_SIZE
    h = h.reshape(COLOUR_SIZE, f, COLOUR_SIZE, f).mean((1, 3))
    cav = detailnormal.norm(h - detailnormal.blur(h, 4.0))
    a = 0.74 + 0.18 * np.tanh(h * 0.8) + 0.14 * np.tanh(cav * 1.2)
    return np.clip(a, 0.3, 1.0)


def bc1_gray(g):
    """g: (H, W) 0..255 grey -> BC1 blocks (4-colour mode, grey endpoints)."""
    hgt, wid = g.shape
    b = g.reshape(hgt // 4, 4, wid // 4, 4).transpose(0, 2, 1, 3).reshape(-1, 16).astype(np.float64)
    hi, lo = b.max(1), b.min(1)

    def q565(v):
        r = np.round(v * 31 / 255).astype(np.int64)
        gg = np.round(v * 63 / 255).astype(np.int64)
        return (r << 11) | (gg << 5) | r, r * 255 / 31.0
    c0, v0 = q565(hi)
    c1, v1 = q565(lo)
    swap = c0 < c1
    c0, c1 = np.where(swap, c1, c0), np.where(swap, c0, c1)
    v0, v1 = np.where(swap, v1, v0), np.where(swap, v0, v1)
    pal = np.stack([v0, v1, (2 * v0 + v1) / 3, (v0 + 2 * v1) / 3], 1)
    idx = np.abs(b[:, :, None] - pal[:, None, :]).argmin(2)
    idx = np.where((c0 == c1)[:, None], 0, idx).astype(np.uint32)
    bits = np.zeros(len(b), dtype=np.uint32)
    for t in range(16):
        bits |= idx[:, t] << np.uint32(2 * t)
    out = np.zeros(len(b), dtype=[('c0', '<u2'), ('c1', '<u2'), ('i', '<u4')])
    out['c0'], out['c1'], out['i'] = c0, c1, bits
    return out.tobytes()


def write_colour_dds(path, lin):
    levels = []
    cur = lin
    while True:
        c = cur if cur.shape[0] >= 4 else np.tile(cur, (4 // cur.shape[0], 4 // cur.shape[0]))
        levels.append(bc1_gray(np.clip(np.round(srgb(c) * 255), 0, 255)))
        if cur.shape[0] == 1:
            break
        s = cur.shape[0] // 2
        cur = cur.reshape(s, 2, s, 2).mean((1, 3))
    size = lin.shape[0]
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000
    header = struct.pack('<4s7I44x', b'DDS ', 124, flags, size, size, len(levels[0]), 1, len(levels))
    pixfmt = struct.pack('<2I4s5I', 32, 0x4, b'DX10', 0, 0, 0, 0, 0)
    caps = struct.pack('<5I', 0x1000 | 0x8 | 0x400000, 0, 0, 0, 0)
    dx10 = struct.pack('<5I', 72, 3, 0, 1, 0)   # BC1_UNORM_SRGB, 2D
    with open(path, 'wb') as f:
        f.write(header + pixfmt + caps + dx10)
        for lv in levels:
            f.write(lv)
    return len(levels)


# the reliefs planetdetail picks for Callisto and Washakie (checked below)
COLOUR_VARIANTS = ['cratered', 'cratered_saturated', 'cratered_sparse', 'rock_dunes', 'rock_mesa', 'rock_lava']


def main():
    out = sys.argv[3]
    # colour textures first, each relief in its own process (a 4096 relief next to the loaded
    # database runs out of memory)
    tex = os.path.join(out, MODS['D'], 'Textures', 'PlanetsNotBalls')
    os.makedirs(tex, exist_ok=True)
    means = {}
    for var in COLOUR_VARIANTS:
        r = subprocess.run([sys.executable, os.path.abspath(__file__), '--colour', var,
                            os.path.join(tex, 'PlanetDetail%s01_color.dds' % colour_name(var)),
                            os.path.join(out, 'preview_%s.png' % var)], capture_output=True, text=True, check=True)
        means[var] = float(r.stdout.split()[-1])
    db = matjson.Db(sys.argv[1])
    survey = json.load(open(sys.argv[2]))
    rows = json.load(open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[2])), 'layerclues.json')))
    clues = {(b, l): (tuple(c) if c else None, f) for b, l, _, c, f in rows}
    report = {}
    for b in ('Jemison', 'Volii Alpha', 'Niira', 'Hyla II'):
        j, w = faster_clouds(db, b)
        write(out, 'A', 'HoudiniPlanet_%s_atmosphere' % b, j)
        report['A ' + b] = w
    for b, look in (('Akila', 'soft'), ('Titan', 'soft'), ('Venus', 'glow'), ('Maheo', 'glow')):
        j, w = rim(db, b, look)
        write(out, 'B', 'HoudiniPlanet_%s_atmosphere' % b, j)
        report['B ' + b] = w
    # round 2's red ocean sat right where the oceans are
    for b, flow, red, rough in (('Jemison', False, False, '0.15'), ('Akila', False, False, '0.45'), ('Codos', True, False, None)):
        j, w = water(db, survey, clues, b, flow, red, rough)
        write(out, 'C', 'HoudiniPlanet_' + b, j)
        report['C ' + b] = w
    for b in ('Callisto', 'Washakie'):
        j, w, used = colour_detail(db, survey, clues, b, means)
        assert set(used) <= set(COLOUR_VARIANTS), used
        write(out, 'D', 'HoudiniPlanet_' + b, j)
        report['D ' + b] = w
    # round 1: Jupiter's bands stayed still (seen from far, maybe its far version). Round 2: much
    # faster, and Mars (one layer, no atmosphere) as a check of flow on a planet surface at all
    for b, speed in (('Jupiter', '0.15'), ('Mars', '0.3')):
        j = db.material('HoudiniPlanet_' + b)
        top = j['Objects'][0]
        layer = target(j, top, 'BSMaterial::LayerID', 0)
        uv = comp(layer, 'BSMaterial::UVStreamID')['Data']['ID']
        put(top, {'Data': {'FlowExtent': '0.05', 'FlowSpeed': speed, 'FlowIsAnimated': 'true',
                           'TargetUVStream': {'Data': {'ID': uv}, 'Type': 'BSMaterial::UVStreamID'},
                           'UVStreamTargetLayer': 'Layer1', 'ApplyFlowOnANMR': 'true',
                           'FlowMap': {'Data': {'FileName': GAS_FLOWMAP}, 'Type': 'BSMaterial::TextureFile', 'Version': 1}},
                  'Index': 0, 'Type': 'BSMaterial::FlowSettingsComponent', 'Version': 1})
        write(out, 'E', 'HoudiniPlanet_' + b, j)
        report['E ' + b] = 'layer 1 flow, speed %s extent 0.05 (Akila dense cloud flow map)' % speed
    json.dump(report, open(os.path.join(out, 'planetlook_report.json'), 'w'), indent=1)
    for k, v in report.items():
        print(k, '-', v)


def full_look(db, survey, clues, out):
    report = {}
    for b, (look, rough) in FULL_LOOK.items():
        k = RELIEF_STRENGTH.get(b, 1.0)
        if rough is not None:
            j, w = water(db, survey, clues, b, False, False, rough, k, b in VALLEYS)
        else:
            j, w = planet_with_detail(db, survey, clues, b, k, b in VALLEYS)
        if b in ICE_CAPS:
            icecaps.patch(j, b)
            w += '; ice caps'
        for f in OCEAN_BLENDER_FLAGS.get(b, ()):
            bl = target(j, j['Objects'][0], 'BSMaterial::BlenderID', 2)
            put(bl, {'Data': {'Value': 'true'}, 'Index': f, 'Type': 'BSMaterial::ParamBool'})
        if b in OCEAN_BLENDER_FLAGS:
            w += '; ocean blender flags %s on' % (OCEAN_BLENDER_FLAGS[b],)
        write(out, 'G', 'HoudiniPlanet_' + b, j)
        report['G ' + b] = w
        try:
            a = atmosphere(db, b)
        except KeyError:
            report['G %s clouds' % b] = 'no cloud shell'
            continue
        a, w1 = faster_clouds(db, b, a)
        a, w2 = rim(db, b, look, a)
        if b in CLOUD_FLUFFY:
            cloudpattern.fluffy(a)
            w2 += '; fluffier tiling (large fluffy dense, small x1.5)'
        if b in CLOUD_BLEND:
            cloudpattern.patch(a, b)
            w2 += '; own pattern (%s + %s)' % CLOUD_BLEND[b]
        write(out, 'G', 'HoudiniPlanet_%s_atmosphere' % b, a)
        report['G %s clouds' % b] = w1 + '; rim ' + w2
    return report



# Test H: everything approved so far, chosen automatically per planet (no hand-tuning), on planets
# we haven't touched: the relief look from planetdetail.relief_style, ice caps where the colour map
# has white caps, the colour map rebuilt from layer 1's relief ("strong"), clouds xCLOUD_SPEED with
# the fading edge, and for some a cloud pattern of their own.
TEST_H = ('Gagarin', 'Kreet', 'Europa', 'Volii Alpha')
TEST_H_BLEND = {'Gagarin': ('oceanic_02_dense_framea', 'oceanic_02_sparse_framec'),
                'Volii Alpha': ('oceanic_02_dense_framea', 'oceanic_02_dense_framec')}
CAP_MIN = 0.01  # at least 1% of the map white caps, or no caps


def test_h_textures(survey, vanilla, tex_out, cmap_out):
    """Phase 1, without the material database loaded (both together run out of memory): ice caps,
    colour maps and cloud patterns, each in its own process."""
    import subprocess
    shared = os.path.join(vanilla, 'terrainmapsshared')
    here = os.path.dirname(os.path.abspath(__file__))
    for b in TEST_H:
        info = survey[b]
        files = {L['layer']: L['files'] for L in info['layers']}
        lower = b.lower()
        cmap = os.path.join(vanilla, 'biomemasks', lower + '_color.dds')
        ocean = os.path.join(vanilla, 'biomemasks', lower + '_ocean_mask.dds')
        if files[1].get('0') and os.path.exists(cmap):
            rock = os.path.basename(files[1]['1']).rsplit('_normal', 1)[0]
            bl2 = next((x['mask'] for x in info['blenders'] if x['blender'] == 2), '')
            sa = os.path.basename(bl2).lower()
            code = ("import icecaps,sys\nfrom colourmap3 import read\n"
                    "cap=icecaps.cap_mask(read(sys.argv[1],'RGB'))\nprint((cap>0.5).mean())")
            frac = float(subprocess.run([sys.executable, '-c', code, cmap], cwd=here, capture_output=True, text=True, check=True).stdout.split()[-1])
            ao, nrm = os.path.join(shared, rock + '_ao.dds'), os.path.join(shared, rock + '_normal.dds')
            if frac >= CAP_MIN and os.path.exists(os.path.join(vanilla, 'biomemasks', sa)):
                code = ("import icecaps,sys\nprint(icecaps.build(sys.argv[1],sys.argv[2],sys.argv[3],'ice_02_thermal',sys.argv[4],sys.argv[5],"
                        "cap_normal=0.3,cap_rough=0.5))")
                r = subprocess.run([sys.executable, '-c', code, b, vanilla, rock, sa, tex_out], cwd=here, capture_output=True, text=True, check=True)
                print(b, 'ice caps:', r.stdout.strip())
                ao, nrm = os.path.join(tex_out, b + '_l1_ao.dds'), os.path.join(tex_out, b + '_l1_normal.dds')
            else:
                print(b, 'no ice caps (%.1f%% white caps)' % (100 * frac))
            os.makedirs(cmap_out, exist_ok=True)
            subprocess.run([sys.executable, os.path.join(here, 'colourmap3.py'), cmap, ao, nrm, ocean if os.path.exists(ocean) else '-',
                            os.path.join(cmap_out, lower + '_color.dds'), 'strong'], cwd=here, check=True, capture_output=True)
            print(b, 'colour map')
        if b in TEST_H_BLEND:
            pa, pb = TEST_H_BLEND[b]
            r = subprocess.run([sys.executable, os.path.join(here, 'cloudpattern.py'), b, os.path.join(vanilla, 'atmospheremaps'), pa, pb, tex_out],
                               cwd=here, capture_output=True, text=True, check=True)
            print(b, 'cloud pattern:', r.stdout.strip())


def test_h(db, survey, clues, out, tex_out):
    """Phase 2: the materials, pointing at what phase 1 made."""
    report = {}
    for b in TEST_H:
        info = survey[b]
        style = planetdetail.relief_style(db, info, b)
        j, w = planetdetail.build(db, survey, clues, b)  # its own style
        if not j:
            j, w = db.material('HoudiniPlanet_' + b), 'no relief (%s)' % w
        w = '%s relief: %s' % (style, w)
        if os.path.exists(os.path.join(tex_out, b + '_l1_normal.dds')):
            icecaps.patch(j, b)
            w += '; ice caps'
        write(out, 'H', 'HoudiniPlanet_' + b, j)
        report['H ' + b] = w
        try:
            a = atmosphere(db, b)
        except KeyError:
            report['H %s clouds' % b] = 'no cloud shell'
            continue
        a, w1 = faster_clouds(db, b, a)
        a, w2 = rim(db, b, 'fade', a)
        if os.path.exists(os.path.join(tex_out, b + '_clouds_normal.dds')):
            cloudpattern.patch(a, b)
            w2 += '; own pattern %s + %s' % TEST_H_BLEND[b]
        write(out, 'H', 'HoudiniPlanet_%s_atmosphere' % b, a)
        report['H %s clouds' % b] = w1 + '; ' + w2
    return report


if __name__ == '__main__':
    if sys.argv[1] == '--test-h':
        # python3 planetlook.py --test-h <materialsbeta.cdb> <survey.json> <vanilla houdiniplanets> <out dir>
        survey = json.load(open(sys.argv[3]))
        mod = os.path.join(sys.argv[5], MODS['H'])
        tex = os.path.join(mod, 'Textures', 'PlanetsNotBalls', 'Planets')
        test_h_textures(survey, sys.argv[4], tex, os.path.join(mod, 'textures', 'planets', 'houdiniplanets', 'biomemasks'))
        db = matjson.Db(sys.argv[2])
        rows = json.load(open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[3])), 'layerclues.json')))
        clues = {(b, l): (tuple(c) if c else None, f) for b, l, _, c, f in rows}
        for k, v in test_h(db, survey, clues, sys.argv[5], tex).items():
            print(k, '-', v)
    elif sys.argv[1] == '--full':
        # python3 planetlook.py --full <materialsbeta.cdb> <survey.json> <out dir>
        db = matjson.Db(sys.argv[2])
        survey = json.load(open(sys.argv[3]))
        rows = json.load(open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[3])), 'layerclues.json')))
        clues = {(b, l): (tuple(c) if c else None, f) for b, l, _, c, f in rows}
        for k, v in full_look(db, survey, clues, sys.argv[4]).items():
            print(k, '-', v)
    elif sys.argv[1] == '--colour':
        a = albedo(sys.argv[2])
        write_colour_dds(sys.argv[3], a)
        from PIL import Image
        Image.fromarray((srgb(a) * 255).astype(np.uint8)).save(sys.argv[4])
        print(float(a.mean()))
    else:
        main()

