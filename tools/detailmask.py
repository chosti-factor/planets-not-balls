# Planet detail test, option 1: add a tiling detail blend mask to a planet's 4LayerStandard material.
# The mask multiplies the blend masks of the land blenders (1 and 2) so the layer changes break up
# into fine detail. Blender 3 (ocean) is left alone so coastlines stay where they are.
# Usage: python3 detailmask.py <in.mat> <out.mat> [mask] [scaleX] [scaleY]
#        python3 detailmask.py --color <texture> <in.mat> <out.mat>   (also swap the planet's colour map:
#        an unmistakable check that the game reads the loose file at all)
#        --color-near: only the near material; the far LOD keeps the planet's own map
#        python3 detailmask.py --layer2 <normal texture> <in.mat> <out.mat> [scaleX] [scaleY]   (option 2)
import json, sys
import crc

MASK = 'Data\\Textures\\Common\\Mask\\MaskGrungeBlotch03_mask.DDS'
UVSTREAMS = 'Data\\Materials\\Layered\\Root\\UVStreams.mat'
LAND_BLENDERS = ('_Blender1', '_Blender2')


def new_id(material_name):
    # Our own ID family, so it can't clash with the game's objects.
    return 'res:%08X:%08X:%08X' % (crc.crc(material_name.lower() + '_pnb_detailuv'), 0x00070001, crc.crc('planetsnotballs'))


def name_of(o):
    for c in o.get('Components', []):
        if c['Type'] == 'BSComponentDB::CTName':
            return c['Data']['Name']
    return ''


def apply(j, mask=MASK, sx='40', sy='80', blenders=LAND_BLENDERS):
    top = j['Objects'][0]
    mat = name_of(top)
    uv = new_id(mat)
    top['Components'] = [c for c in top['Components'] if c['Type'] != 'BSMaterial::DetailBlenderSettingsComponent']
    top['Components'].append({
        'Data': {'DetailBlenderSettings': {'Data': {
            'DetailBlendMask': {'Data': {'Texture': {'Data': {'FileName': mask},
                                                     'Type': 'BSMaterial::MRTextureFile', 'Version': 2}},
                                'Type': 'BSMaterial::SourceTextureWithReplacement'},
            'DetailBlendMaskUVStream': {'Data': {'ID': uv}, 'Type': 'BSMaterial::UVStreamID'},
            'IsDetailBlendMaskSupported': 'true'},
            'Type': 'BSMaterial::DetailBlenderSettings'}},
        'Index': 0, 'Type': 'BSMaterial::DetailBlenderSettingsComponent'})
    j['Objects'].append({
        'Components': [
            {'Data': {'Name': mat + '_PNB_DetailUVStream'}, 'Index': 0, 'Type': 'BSComponentDB::CTName'},
            {'Data': {'Value': {'Data': {'x': sx, 'y': sy}, 'Type': 'XMFLOAT2'}}, 'Index': 0, 'Type': 'BSMaterial::Scale'},
            {'Data': {'Value': 'Wrap'}, 'Index': 0, 'Type': 'BSMaterial::TextureAddressModeComponent'}],
        'Edges': [{'EdgeIndex': 0, 'To': '<this>', 'Type': 'BSComponentDB2::OuterEdge'}],
        'ID': uv,
        'Parent': UVSTREAMS})
    changed = []
    for o in j['Objects']:
        n = name_of(o)
        if n.endswith(tuple(blenders)):
            o['Components'] = [c for c in o['Components'] if not (c['Type'] == 'BSMaterial::ParamBool' and c['Index'] == 7)]
            o['Components'].append({'Data': {'Value': 'true'}, 'Index': 7, 'Type': 'BSMaterial::ParamBool'})
            changed.append(n)
    if len(changed) != len(blenders):
        raise SystemExit('%s: expected blenders %s, found %s' % (mat, blenders, changed))
    return uv, changed


def detail_layer(j, texture, sx='40', sy='80', hint='Tiling'):
    """Option 2: the second terrain layer's normal map becomes a tiling detail normal on a Wrap UV
    stream. Blender 1 adds that layer's normals over the whole planet (blank white mask, intensity
    0.6, ParamBool 4 additive normals), so the detail covers every biome; the layer's own
    planet-wide normal map (rock_10 on Jemison) is what gives way."""
    done = []
    for o in j['Objects']:
        n = name_of(o)
        if n.endswith('_textureset_2_terrain_secondary'):
            comps = [c for c in o['Components'] if not (c['Type'] == 'BSMaterial::MRTextureFile' and c['Index'] == 1)
                     and c['Type'] != 'BSMaterial::TextureResolutionSetting']
            comps.append({'Data': {'FileName': texture}, 'Index': 1, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2})
            comps.append({'Data': {'ResolutionHint': hint}, 'Index': 0, 'Type': 'BSMaterial::TextureResolutionSetting'})
            o['Components'] = comps
            done.append(n)
        elif n.endswith('_uvstream_2_terrain_secondary'):
            comps = [c for c in o['Components'] if c['Type'] not in ('BSMaterial::TextureAddressModeComponent', 'BSMaterial::Scale')]
            comps.append({'Data': {'Value': {'Data': {'x': sx, 'y': sy}, 'Type': 'XMFLOAT2'}}, 'Index': 0, 'Type': 'BSMaterial::Scale'})
            comps.append({'Data': {'Value': 'Wrap'}, 'Index': 0, 'Type': 'BSMaterial::TextureAddressModeComponent'})
            o['Components'] = comps
            done.append(n)
    if len(done) != 2:
        raise SystemExit('expected the layer 2 texture set and UV stream, found %s' % done)
    return done


def swap_color(j, texture, near_only=False):
    # The terrain colour map, and the same file wherever else it's named (the far LOD material).
    old = None
    for o in j['Objects']:
        if name_of(o).endswith('_textureset_1_terrain'):
            for c in o['Components']:
                if c['Type'] == 'BSMaterial::MRTextureFile' and c['Index'] == 0:
                    old = c['Data']['FileName']
    if not old:
        raise SystemExit('no terrain colour map found')
    count = 0
    # Objects that inherit the terrain texture set (the far LOD's) get the file written out too:
    # inheritance may be resolved from the game's database copy, not from this file.
    terrain_ids = {o.get('ID') for o in j['Objects'] if name_of(o).endswith('_textureset_1_terrain')}
    for o in j['Objects']:
        if o.get('Parent') in terrain_ids and not any(
                c['Type'] == 'BSMaterial::MRTextureFile' and c['Index'] == 0 for c in o.get('Components', [])):
            o.setdefault('Components', []).append(
                {'Data': {'FileName': old}, 'Index': 0, 'Type': 'BSMaterial::MRTextureFile', 'Version': 2})
    for o in j['Objects']:
        if near_only and o.get('Parent') in terrain_ids:
            continue   # the far LOD keeps the planet's own map
        for c in o.get('Components', []):
            if c['Type'] == 'BSMaterial::MRTextureFile' and c['Data'].get('FileName', '').lower() == old.lower():
                c['Data']['FileName'] = texture
                count += 1
    return '%s (%d places)' % (old, count)


if __name__ == '__main__':
    if sys.argv[1] == '--layer2':
        # --layer2 <texture> <in.mat> <out.mat> [scaleX] [scaleY]
        texture = sys.argv[2]
        j = json.load(open(sys.argv[3]))
        print('option 2:', detail_layer(j, texture, *sys.argv[5:7]))
        # Against the repeat: the detail layer's blender also takes a grunge mask at a scale that
        # doesn't line up with the detail's (7.31 x 14.62 against 40 x 80), so each repeat of the
        # relief is shown at a different strength and the pattern breaks up.
        # 0.2.5 test, round 2: our own mask (mostly near 1, dips to 0.6) instead of the game's
        # grunge mask, which left too many smooth areas; Blender 1's intensity 0.6 -> 0.7 so the
        # average strength stays about the same (0.64).
        print('anti-repeat mask:', apply(j, 'Data/Textures/PlanetsNotBalls/PlanetDetailMask01_mask.dds', '7.31', '14.62', ('_Blender1',)))
        for o in j['Objects']:
            if name_of(o).endswith('_Blender1'):
                o['Components'] = [c for c in o['Components'] if not (c['Type'] == 'BSMaterial::MaterialParamFloat' and c['Index'] == 4)]
                o['Components'].append({'Data': {'Value': '0.7'}, 'Index': 4, 'Type': 'BSMaterial::MaterialParamFloat'})
        open(sys.argv[4], 'w', newline='\n').write(json.dumps(j, indent=2))
        raise SystemExit
    color = None
    near_only = False
    if sys.argv[1] in ('--color', '--color-near'):
        near_only = sys.argv[1] == '--color-near'
        color = sys.argv[2]
        del sys.argv[1:3]
    j = json.load(open(sys.argv[1]))
    if color:
        print('colour map', swap_color(j, color, near_only), '->', color, '(near LOD only)' if near_only else '')
    args = sys.argv[3:]
    uv, changed = apply(j, *args)
    open(sys.argv[2], 'w', newline='\n').write(json.dumps(j, indent=2))
    print(sys.argv[2], 'detail UV stream', uv, 'blenders', changed)
