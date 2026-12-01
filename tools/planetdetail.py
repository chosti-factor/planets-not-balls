# Planet surface detail for every rocky world: each land layer's planet-wide normal map gives way to
# a tiling relief of the same kind (rock, ice or cratered, read from the map the layer uses now), on
# its own Wrap UV stream; an anti-repeat mask breaks the tiling up. Oceans and gas giants are left
# alone. Writes one .mat per planet, the game's own material with only these changes.
# Usage: python3 planetdetail.py <materialsbeta.cdb> <survey.json> <out dir> [only,these,bodies]
import json, os, re, sys
import matjson
import crc

TEX = 'Data/Textures/PlanetsNotBalls/'
RELIEF = {'rock': TEX + 'PlanetDetailRock01_normal.dds',
          'ice': TEX + 'PlanetDetailIce01_normal.dds',
          'cratered': TEX + 'PlanetDetailCratered01_normal.dds'}
MASK = TEX + 'PlanetDetailMask01_mask.dds'
MASK_SCALE = ('7.31', '14.62')
# Each layer its own scale, so where layers overlap their repeats don't line up (x:y = 1:2, the
# planet maps' shape).
SCALES = {2: ('40', '80'), 3: ('29', '58'), 4: ('23', '46')}
MASK_MEAN = 0.82   # the mask's average: blend intensities are raised by 1/0.82 to keep the strength
UVSTREAMS = 'Data\\Materials\\Layered\\Root\\UVStreams.mat'


def family(f):
    m = re.match(r'(rock|ice|cratered)_\d+_(thermal|mixed)_normal', (f or '').lower())
    return m.group(1) if m else None


def build(db, survey, body):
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
    for li in (2, 3, 4):
        lay = info['layers'][li - 1] if li - 1 < len(info['layers']) else None
        if not lay or lay['name'].lower().endswith('ocean'):
            continue
        fam = family(lay['files'].get('1'))
        if not fam:
            continue
        layer = target(top, 'BSMaterial::LayerID', li - 1)
        mat = target(layer, 'BSMaterial::MaterialID') if layer else None
        ts = target(mat, 'BSMaterial::TextureSetID') if mat else None
        uvc = comp(layer, 'BSMaterial::UVStreamID') if layer else None
        uv = objs.get(uvc['Data']['ID']) if uvc and uvc['Data'].get('ID') else None
        if not (ts and uv) or uv_users.get(uv['ID'], 0) != 1:
            continue   # parts not in this file, or shared: leave the layer as it is
        ts['Components'] = [c for c in ts.get('Components', []) if not (c['Type'] == 'BSMaterial::MRTextureFile' and c['Index'] == 1)
                            and c['Type'] != 'BSMaterial::TextureResolutionSetting']
        ts['Components'].append({'Data': {'FileName': RELIEF[fam]}, 'Index': 1, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2})
        ts['Components'].append({'Data': {'ResolutionHint': 'Tiling'}, 'Index': 0, 'Type': 'BSMaterial::TextureResolutionSetting'})
        sx, sy = SCALES[li]
        uv['Components'] = [c for c in uv.get('Components', []) if c['Type'] not in ('BSMaterial::TextureAddressModeComponent', 'BSMaterial::Scale')]
        uv['Components'].append({'Data': {'Value': {'Data': {'x': sx, 'y': sy}, 'Type': 'XMFLOAT2'}}, 'Index': 0, 'Type': 'BSMaterial::Scale'})
        uv['Components'].append({'Data': {'Value': 'Wrap'}, 'Index': 0, 'Type': 'BSMaterial::TextureAddressModeComponent'})
        done.append('L%d %s' % (li, fam))
        blenders_on.append(li - 2)   # layer N is mixed in by blender N-1 (index N-2)

    if not done:
        return None, 'no layer to change'

    # The anti-repeat mask, on the blenders of the changed layers.
    uvid = 'res:%08X:%08X:%08X' % (crc.crc(name.lower() + '_pnb_detailuv'), 0x00070001, crc.crc('planetsnotballs'))
    top['Components'] = [c for c in top['Components'] if c['Type'] != 'BSMaterial::DetailBlenderSettingsComponent']
    top['Components'].append({
        'Data': {'DetailBlenderSettings': {'Data': {
            'DetailBlendMask': {'Data': {'Texture': {'Data': {'FileName': MASK}, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2}},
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


if __name__ == '__main__':
    db = matjson.Db(sys.argv[1])
    survey = json.load(open(sys.argv[2]))
    out = sys.argv[3]
    only = set(sys.argv[4].split(',')) if len(sys.argv) > 4 else None
    folder = os.path.join(out, 'Materials', 'Layered', 'LayeredMaterials', 'HoudiniPlanets')
    os.makedirs(folder, exist_ok=True)
    report = {}
    for body in sorted(survey):
        if only and body not in only:
            continue
        j, what = build(db, survey, body)
        report[body] = what
        if j:
            with open(os.path.join(folder, 'HoudiniPlanet_%s.mat' % body), 'w', newline='\n') as f:
                f.write(json.dumps(j, indent=2))
    json.dump(report, open(os.path.join(out, 'planetdetail_report.json'), 'w'), indent=1, sort_keys=True)
    from collections import Counter
    print(Counter(report.values()).most_common(12))
    print(sum(1 for v in report.values() if v and v[0] == 'L'), 'planets written')
