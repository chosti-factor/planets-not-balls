# Planet detail test, option 1: add a tiling detail blend mask to a planet's 4LayerStandard material.
# The mask multiplies the blend masks of the land blenders (1 and 2) so the layer changes break up
# into fine detail. Blender 3 (ocean) is left alone so coastlines stay where they are.
# Usage: python3 detailmask.py <in.mat> <out.mat> [mask] [scaleX] [scaleY]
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


def apply(j, mask=MASK, sx='40', sy='80'):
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
        if n.endswith(LAND_BLENDERS):
            o['Components'] = [c for c in o['Components'] if not (c['Type'] == 'BSMaterial::ParamBool' and c['Index'] == 7)]
            o['Components'].append({'Data': {'Value': 'true'}, 'Index': 7, 'Type': 'BSMaterial::ParamBool'})
            changed.append(n)
    if len(changed) != 2:
        raise SystemExit('%s: expected 2 land blenders, found %s' % (mat, changed))
    return uv, changed


if __name__ == '__main__':
    j = json.load(open(sys.argv[1]))
    args = sys.argv[3:]
    uv, changed = apply(j, *args)
    open(sys.argv[2], 'w', newline='\n').write(json.dumps(j, indent=2))
    print(sys.argv[2], 'detail UV stream', uv, 'blenders', changed)
