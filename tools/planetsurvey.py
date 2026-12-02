# Survey every HoudiniPlanet material: shader model, layers (name, normal/colour maps, UV), blenders;
# and each layer's clues (colour tint, normal-map intensity) for choosing its relief.
# Usage: python3 planetsurvey.py <materialsbeta.cdb> <survey.json>   (writes layerclues.json next to it)
import json, os, sys, re
import matjson

db = None


def comps(o):
    return db.comps.get(o, [])


def ref(v):
    return v.get('ID', {}).get('Value', 0) if isinstance(v, dict) else 0


def chain(o):
    """The object and its parents, nearest first."""
    out = []
    while o:
        out.append(o)
        o = db.obj[o]['Parent']['Value'] if o in db.obj else 0
    return out


def find(o, cls, index=None):
    """A component on the object or the nearest parent that has it."""
    for x in chain(o):
        for cl, ix, v in comps(x):
            if cl == cls and (index is None or ix == index):
                return v
    return None


def files(ts):
    out = {}
    for idx in range(10):
        v = find(ts, 'BSMaterial::MRTextureFile', idx)
        if v and isinstance(v.get('FileName'), str) and v['FileName']:
            out[idx] = v['FileName'].replace('\\', '/').split('/')[-1]
    return out


def survey(database):
    global db
    db = database
    result = {}
    for name, top in db.by_name.items():
        one = survey_one(name, top)
        if one:
            result[name[len('HoudiniPlanet_'):]] = one
    return result


def survey_one(name, top):
    if not (isinstance(name, str) and name.startswith('HoudiniPlanet_')) or name.count('_') != 1:
        return None
    shader = next((db.name.get(x) for x in chain(top)[1:] if db.name.get(x) in ('1LayerStandard', '2LayerStandard', '3LayerStandard', '4LayerStandard')), None)
    layers, blenders = [], []
    for i in range(4):
        lay = find(top, 'BSMaterial::LayerID', i)
        lo = ref(lay) if lay else 0
        if not lo:
            continue
        mat = ref(find(lo, 'BSMaterial::MaterialID') or {})
        ts = ref(find(mat, 'BSMaterial::TextureSetID') or {}) if mat else 0
        uv = ref(find(lo, 'BSMaterial::UVStreamID') or {})
        scale = find(uv, 'BSMaterial::Scale') if uv else None
        mode = find(uv, 'BSMaterial::TextureAddressModeComponent') if uv else None
        lname = db.name.get(lo, '')
        layers.append({'layer': i + 1, 'name': re.sub('^' + re.escape(name) + '_', '', db.name.get(mat, '') or lname),
                       'files': files(ts) if ts else {},
                       'scale': [scale['Value']['x'], scale['Value']['y']] if scale else None,
                       'mode': mode.get('Value') if mode else None})
    for i in range(3):
        b = find(top, 'BSMaterial::BlenderID', i)
        bo = ref(b) if b else 0
        if not bo:
            continue
        mask = find(bo, 'BSMaterial::MRTextureFile', 0)
        fl = {ix: find(bo, 'BSMaterial::MaterialParamFloat', ix) for ix in range(5)}
        bl = {ix: find(bo, 'BSMaterial::ParamBool', ix) for ix in range(8)}
        blenders.append({'blender': i + 1,
                         'mask': (mask or {}).get('FileName', '').replace('\\', '/').split('/')[-1],
                         'float': {k: round(v['Value'], 3) for k, v in fl.items() if v},
                         'bool': {k: v['Value'] for k, v in bl.items() if v}})
    return {'shader': shader, 'layers': layers, 'blenders': blenders}



def clues(database, result):
    """Per rocky-world layer: its colour tint (BSMaterial::Color on the layer's material) and the
    texture set's normal intensity (MaterialParamFloat 0). [[body, layer, normal file, rgb, intensity]]"""
    global db
    db = database
    rows = []
    for body, info in result.items():
        if info['shader'] != '4LayerStandard' or not info['layers'] or not info['layers'][0]['name'].endswith('terrain'):
            continue
        top = db.by_name['HoudiniPlanet_' + body]
        for li in range(4):
            lay = ref(find(top, 'BSMaterial::LayerID', li) or {})
            mat = ref(find(lay, 'BSMaterial::MaterialID') or {}) if lay else 0
            ts = ref(find(mat, 'BSMaterial::TextureSetID') or {}) if mat else 0
            col = find(mat, 'BSMaterial::Color') if mat else None
            c = col['Value'] if col else None
            f0 = find(ts, 'BSMaterial::MaterialParamFloat', 0) if ts else None
            normal = info['layers'][li]['files'].get(1, info['layers'][li]['files'].get('1', '')) if li < len(info['layers']) else ''
            rows.append([body, li + 1, normal, [round(c['x'], 2), round(c['y'], 2), round(c['z'], 2)] if c else None, f0['Value'] if f0 else None])
    return rows


if __name__ == '__main__':
    result = survey(matjson.Db(sys.argv[1]))
    json.dump(result, open(sys.argv[2], 'w'), indent=1, default=str)
    json.dump(clues(db, result), open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[2])), 'layerclues.json'), 'w'))
    print(len(result), 'planets')
