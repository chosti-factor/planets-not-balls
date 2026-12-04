# Planet surface detail for every rocky world: each land layer's planet-wide normal map gives way to
# a tiling relief of the same kind (rock, ice or cratered, read from the map the layer uses now), on
# its own Wrap UV stream; an anti-repeat mask breaks the tiling up. Oceans and gas giants are left
# alone. Writes one .mat per planet, the game's own material with only these changes.
# Usage: python3 planetdetail.py <materialsbeta.cdb> <survey.json> <out dir> [only,these,bodies]
# (layerclues.json, the layers' colours and normal intensities, sits next to survey.json)
import json, os, re, sys
import matjson
import crc

TEX = 'Data/Textures/PlanetsNotBalls/'
VARIANTS = ['rock', 'rock_eroded', 'rock_mesa', 'rock_dunes', 'rock_lava',
            'ice', 'ice_snow', 'ice_chaos', 'ice_pitted',
            'cratered', 'cratered_sparse', 'cratered_saturated', 'cratered_dusty']


def texture(variant):
    return TEX + 'PlanetDetail%s01_normal.dds' % ''.join(w.capitalize() for w in variant.split('_'))


MASK = TEX + 'PlanetDetailMask01_mask.dds'
# Test: wider, deeper calm areas ("valleys" where the relief fades out)
VALLEY_MASK = TEX + 'PlanetDetailMask02_mask.dds'
MASK_SCALE = ('7.31', '14.62')
# Each layer its own scale, so where layers overlap their repeats don't line up (x:y = 1:2, the
# planet maps' shape).
SCALES = {2: ('40', '80'), 3: ('29', '58'), 4: ('23', '46')}
MASK_MEAN = 0.82   # the mask's average: blend intensities are raised by 1/0.82 to keep the strength
UVSTREAMS = 'Data\\Materials\\Layered\\Root\\UVStreams.mat'


def family(f):
    m = re.match(r'(rock|ice|cratered)_(\d+)_(thermal|mixed)_normal', (f or '').lower())
    return (m.group(1), int(m.group(2))) if m else (None, 0)


def variant(fam, number, colour, intensity):
    """The relief for one layer, from the clues the game's own material gives: the terrain family and
    map number Bethesda picked, the layer's colour tint and its normal-map intensity."""
    lum = sat = 0.0
    warm = False
    if colour:
        r, g, b = colour
        hi, lo = max(colour), min(colour)
        lum = (r + g + b) / 3
        sat = (hi - lo) / hi if hi > 0 else 0.0
        warm = r > b + 0.08 and r >= g
    # Rock layers rarely carry a colour, and their normal intensity follows the layer's place
    # (surfaces 0.15-0.25, terrain 0.6-0.7), not the ground: the map number Bethesda picked
    # (rock_01-10, ten terrain characters) chooses among the five rock reliefs.
    if fam == 'rock':
        if colour and warm and sat > 0.18 and lum > 0.35:
            return 'rock_dunes'                    # sand-coloured
        if colour and lum < 0.22:
            return 'rock_lava'                     # dark basalt
        return ['rock', 'rock_eroded', 'rock_mesa', 'rock_dunes', 'rock_lava'][(number - 1) % 5]
    if fam == 'ice':
        if (colour and lum > 0.6 and sat < 0.12) or (intensity is not None and intensity <= 0.1):
            return 'ice_snow'                      # bright and clean, or very soft: snowfields
        return ['ice', 'ice_chaos', 'ice_pitted'][(number - 1) % 3]
    if fam == 'cratered':
        if colour and lum < 0.3:
            return 'cratered_sparse'               # dark plains, like the Moon's maria
        if intensity is not None and intensity >= 0.7:
            return 'cratered_saturated'
        if intensity is not None and intensity <= 0.25:
            return 'cratered_dusty'
        return ['cratered', 'cratered_saturated', 'cratered_sparse', 'cratered', 'cratered_dusty'][(number - 1) % 5]
    return None


def jitter(body, layer):
    """0.8-1.25: each planet's layers tile at their own size, so no two planets look alike."""
    return 0.8 + 0.45 * ((crc.crc('%s|%d' % (body.lower(), layer)) % 1000) / 999.0)


# Three relief looks, all liked in Test G: full (the game's strengths), light (60%), and valleys
# (full, with smooth patches where it fades out). Which one a planet gets follows its nature,
# with a fixed per-planet dice roll so neighbours differ: airless worlds keep sharp relief (nothing
# wears it down), worlds with an atmosphere are mixed, and worlds with oceans are the most worn.
STYLES = {'full': (1.0, MASK), 'light': (0.6, MASK), 'valleys': (1.0, VALLEY_MASK)}
ODDS = {'airless': (('full', 70), ('valleys', 30)),
        'atmosphere': (('full', 34), ('valleys', 33), ('light', 33)),
        'ocean': (('valleys', 50), ('light', 50))}


def nature(db, info, body):
    if any('ocean' in L['name'].lower() for L in info['layers']):
        return 'ocean'
    return 'atmosphere' if 'HoudiniPlanet_%s_atmosphere' % body in db.by_name else 'airless'


def relief_style(db, info, body):
    roll = crc.crc(body.lower() + '_pnb_relief') % 100
    for style, odds in ODDS[nature(db, info, body)]:
        if roll < odds:
            return style
        roll -= odds
    return 'full'


def build(db, survey, clues, body, strength=None, mask=None):
    """strength: multiplies the changed layers' normal intensity (the game's own value); 1 = as is.
    strength and mask left out: the planet's own style (relief_style)."""
    if strength is None and mask is None:
        strength, mask = STYLES[relief_style(db, survey[body], body)]
    strength = 1.0 if strength is None else strength
    mask = mask or MASK
    name = 'HoudiniPlanet_' + body
    info = survey[body]
    if info['shader'] != '4LayerStandard' or not info['layers'] or not info['layers'][0]['name'].endswith('terrain'):
        return None, 'not a rocky world'
    j = db.material(name)
    j['Filename'] = 'MATERIALS\\Layered\\LayeredMaterials\\HoudiniPlanets\\%s.mat' % name
    objs = {o.get('ID', '<top>'): o for o in j['Objects']}
    top = j['Objects'][0]

    def comp(o, cls, index=0):
        for c in o.get('Components', []):
            if c['Type'] == cls and c['Index'] == index:
                return c
        return None

    def target(o, cls, index=0):
        c = comp(o, cls, index)
        return objs.get(c['Data']['ID']) if c and c['Data'].get('ID') else None

    def owners(oid):
        return [o for o in j['Objects'] if any(e['To'] in (oid, '<this>') and o.get('ID') == oid for e in o.get('Edges', []))]

    # how many objects point at each UV stream (a shared one isn't changed)
    uv_users = {}
    for o in j['Objects']:
        c = comp(o, 'BSMaterial::UVStreamID')
        if c and c['Data'].get('ID'):
            uv_users[c['Data']['ID']] = uv_users.get(c['Data']['ID'], 0) + 1

    done = []
    blenders_on = []
    used = set()
    for li in (2, 3, 4):
        lay = info['layers'][li - 1] if li - 1 < len(info['layers']) else None
        if not lay or lay['name'].lower().endswith('ocean'):
            continue
        fam, number = family(lay['files'].get('1'))
        if not fam:
            continue
        colour, intensity = clues.get((body, li), (None, None))
        var = variant(fam, number, colour, intensity)
        # 0.2.7 test 3: one planet never repeats a relief: a layer whose pick is already in use on
        # this planet takes the next one of its kind.
        family_list = [v for v in VARIANTS if v.split('_')[0] == fam]
        while var in used and len(used) < len(family_list) + 3:
            var = family_list[(family_list.index(var) + 1) % len(family_list)]
            if all(v in used for v in family_list):
                break
        used.add(var)
        layer = target(top, 'BSMaterial::LayerID', li - 1)
        mat = target(layer, 'BSMaterial::MaterialID') if layer else None
        ts = target(mat, 'BSMaterial::TextureSetID') if mat else None
        uvc = comp(layer, 'BSMaterial::UVStreamID') if layer else None
        uv = objs.get(uvc['Data']['ID']) if uvc and uvc['Data'].get('ID') else None
        if not (ts and uv) or uv_users.get(uv['ID'], 0) != 1:
            continue   # parts not in this file, or shared: leave the layer as it is
        ts['Components'] = [c for c in ts.get('Components', []) if not (c['Type'] == 'BSMaterial::MRTextureFile' and c['Index'] == 1)
                            and c['Type'] != 'BSMaterial::TextureResolutionSetting']
        ts['Components'].append({'Data': {'FileName': texture(var)}, 'Index': 1, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2})
        ts['Components'].append({'Data': {'ResolutionHint': 'Tiling'}, 'Index': 0, 'Type': 'BSMaterial::TextureResolutionSetting'})
        if strength != 1.0:
            p = comp(ts, 'BSMaterial::MaterialParamFloat', 0)
            if p:
                p['Data']['Value'] = '%g' % round(float(p['Data']['Value']) * strength, 3)
        k = jitter(body, li)
        sx, sy = ('%g' % round(float(SCALES[li][0]) * k, 1), '%g' % round(float(SCALES[li][1]) * k, 1))
        uv['Components'] = [c for c in uv.get('Components', []) if c['Type'] not in ('BSMaterial::TextureAddressModeComponent', 'BSMaterial::Scale')]
        uv['Components'].append({'Data': {'Value': {'Data': {'x': sx, 'y': sy}, 'Type': 'XMFLOAT2'}}, 'Index': 0, 'Type': 'BSMaterial::Scale'})
        uv['Components'].append({'Data': {'Value': 'Wrap'}, 'Index': 0, 'Type': 'BSMaterial::TextureAddressModeComponent'})
        done.append('L%d %s' % (li, var))
        blenders_on.append(li - 2)   # layer N is mixed in by blender N-1 (index N-2)

    if not done:
        return None, 'no layer to change'

    # The anti-repeat mask, on the blenders of the changed layers.
    uvid = 'res:%08X:%08X:%08X' % (crc.crc(name.lower() + '_pnb_detailuv'), 0x00070001, crc.crc('planetsnotballs'))
    top['Components'] = [c for c in top['Components'] if c['Type'] != 'BSMaterial::DetailBlenderSettingsComponent']
    top['Components'].append({
        'Data': {'DetailBlenderSettings': {'Data': {
            'DetailBlendMask': {'Data': {'Texture': {'Data': {'FileName': mask}, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2}},
                                'Type': 'BSMaterial::SourceTextureWithReplacement'},
            'DetailBlendMaskUVStream': {'Data': {'ID': uvid}, 'Type': 'BSMaterial::UVStreamID'},
            'IsDetailBlendMaskSupported': 'true'}, 'Type': 'BSMaterial::DetailBlenderSettings'}},
        'Index': 0, 'Type': 'BSMaterial::DetailBlenderSettingsComponent'})
    j['Objects'].append({
        'Components': [{'Data': {'Name': name + '_PNB_DetailUVStream'}, 'Index': 0, 'Type': 'BSComponentDB::CTName'},
                       {'Data': {'Value': {'Data': {'x': MASK_SCALE[0], 'y': MASK_SCALE[1]}, 'Type': 'XMFLOAT2'}}, 'Index': 0, 'Type': 'BSMaterial::Scale'},
                       {'Data': {'Value': 'Wrap'}, 'Index': 0, 'Type': 'BSMaterial::TextureAddressModeComponent'}],
        'Edges': [{'EdgeIndex': 0, 'To': '<this>', 'Type': 'BSComponentDB2::OuterEdge'}],
        'ID': uvid, 'Parent': UVSTREAMS})
    for bi in blenders_on:
        b = target(top, 'BSMaterial::BlenderID', bi)
        if not b:
            continue
        b['Components'] = [c for c in b['Components'] if not (c['Type'] == 'BSMaterial::ParamBool' and c['Index'] == 7)]
        b['Components'].append({'Data': {'Value': 'true'}, 'Index': 7, 'Type': 'BSMaterial::ParamBool'})
        inten = info['blenders'][bi]['float'].get('4') if bi < len(info['blenders']) else None
        if inten is not None:
            new = min(1.0, float(inten) / MASK_MEAN)
            b['Components'] = [c for c in b['Components'] if not (c['Type'] == 'BSMaterial::MaterialParamFloat' and c['Index'] == 4)]
            b['Components'].append({'Data': {'Value': '%g' % round(new, 3)}, 'Index': 4, 'Type': 'BSMaterial::MaterialParamFloat'})
    return j, ', '.join(done)


def generate(db, survey, clue_rows, out, only=None):
    """Write HoudiniPlanet_<body>.mat for every rocky world under out/Materials/...; returns the
    report {body: what was done}. clue_rows: planetsurvey.clues() rows."""
    clues = {(b, l): (tuple(c) if c else None, f) for b, l, _, c, f in clue_rows}
    folder = os.path.join(out, 'Materials', 'Layered', 'LayeredMaterials', 'HoudiniPlanets')
    os.makedirs(folder, exist_ok=True)
    report = {}
    for body in sorted(survey):
        if only and body not in only:
            continue
        j, what = build(db, survey, clues, body)
        report[body] = what
        if j:
            with open(os.path.join(folder, 'HoudiniPlanet_%s.mat' % body), 'w', newline='\n') as f:
                f.write(json.dumps(j, indent=2))
    return report


if __name__ == '__main__':
    db = matjson.Db(sys.argv[1])
    survey = json.load(open(sys.argv[2]))
    rows = json.load(open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[2])), 'layerclues.json')))
    out = sys.argv[3]
    only = set(sys.argv[4].split(',')) if len(sys.argv) > 4 else None
    report = generate(db, survey, rows, out, only)
    json.dump(report, open(os.path.join(out, 'planetdetail_report.json'), 'w'), indent=1, sort_keys=True)
    from collections import Counter
    print(Counter(report.values()).most_common(12))
    print(sum(1 for v in report.values() if v and v[0] == 'L'), 'planets written')
