# Surface Detail for the one-layer named planets (Mars, Luna): Test H.
#
# Mars and Luna use 1LayerStandard (their own unique maps on a single layer), so there are no
# layers 2-4 to carry the tiling relief. This gives them four layers: a Surface Detail material
# built for a similar airless planet (layers 2-4 with our tiling relief, its blenders and detail
# blend mask) is copied over, its layer 1 takes the named planet's own textures, and every
# resource ID that belongs to the source planet gets a new one in the named planet's namespace, so
# the two materials never share an object.
# Every object the source file defines is renamed; references to the game's templates stay.
import json, random, re

TEX = 'Data/Textures/PlanetsNotBalls/'
DETAIL = {'rock': 'PlanetDetailRock01', 'rock_dunes': 'PlanetDetailRockDunes01', 'rock_eroded': 'PlanetDetailRockEroded01',
          'rock_mesa': 'PlanetDetailRockMesa01', 'rock_lava': 'PlanetDetailRockLava01', 'cratered': 'PlanetDetailCratered01',
          'cratered_dusty': 'PlanetDetailCrateredDusty01', 'cratered_saturated': 'PlanetDetailCrateredSaturated01',
          'cratered_sparse': 'PlanetDetailCrateredSparse01'}


def objects(j):
    return {o.get('ID'): o for o in j['Objects'] if o.get('ID')}


def comp(o, cls, index=0):
    return next((c for c in o.get('Components', []) if c['Type'] == cls and c['Index'] == index), None)


def target(j, o, cls, index=0):
    c = comp(o, cls, index)
    return objects(j).get(c['Data']['ID']) if c and c['Data'].get('ID') else None


def namespace(res_id):
    return res_id.split(':', 2)[2]


def transplant(source, named, kinds, taken):
    """source: a built 4-layer planet material (Surface Detail on layers 2-4); named: the named
    planet's own material. kinds: the relief kind for layers 2, 3, 4. taken: resource IDs already
    in use (none may be reused). Returns the named planet's new material."""
    src_top, nam_top = source['Objects'][0], named['Objects'][0]
    nam_l1 = next(c['Data']['ID'] for c in nam_top['Components'] if c['Type'] == 'BSMaterial::LayerID')
    nam_ns = namespace(nam_l1)
    text = json.dumps(source)
    mapping = {}
    rng = random.Random(nam_l1)
    # every object the source file defines gets a new ID (they come from more than one namespace)
    for rid in sorted(objects(source)):
        while True:
            new = 'res:%08X:%s' % (rng.getrandbits(32), nam_ns)
            if new not in taken and new not in mapping.values():
                break
        mapping[rid] = new
    for old, new in mapping.items():
        text = text.replace(old, new)
    j = json.loads(text)
    top = j['Objects'][0]
    # the named planet's name, its own far version (LOD) and its own layer 1
    for c in top['Components']:
        if c['Type'] == 'BSComponentDB::CTName':
            c['Data']['Name'] = comp(nam_top, 'BSComponentDB::CTName')['Data']['Name']
    top['Components'] = [c for c in top['Components'] if c['Type'] != 'BSMaterial::LODMaterialID'] + \
        [c for c in nam_top['Components'] if c['Type'] == 'BSMaterial::LODMaterialID']
    nam_ts = target(named, target(named, target(named, nam_top, 'BSMaterial::LayerID', 0), 'BSMaterial::MaterialID'), 'BSMaterial::TextureSetID')
    ts1 = target(j, target(j, target(j, top, 'BSMaterial::LayerID', 0), 'BSMaterial::MaterialID'), 'BSMaterial::TextureSetID')
    keep = [c for c in ts1['Components'] if c['Type'] in ('BSComponentDB::CTName',)]
    ts1['Components'] = keep + [dict(c) for c in nam_ts['Components'] if c['Type'] != 'BSComponentDB::CTName']
    # layers 2-4: the relief kinds asked for
    for i, kind in zip((1, 2, 3), kinds):
        ts = target(j, target(j, target(j, top, 'BSMaterial::LayerID', i), 'BSMaterial::MaterialID'), 'BSMaterial::TextureSetID')
        f = comp(ts, 'BSMaterial::MRTextureFile', 1)
        f['Data']['FileName'] = TEX + DETAIL[kind] + '_normal.dds'
    j['Import'] = source.get('Import', [])
    return j, len(mapping)
