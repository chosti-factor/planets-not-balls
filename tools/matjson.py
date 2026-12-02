# Write one material from materialsbeta.cdb as a Creation Kit style .mat JSON file.
# The format follows the game's own Tools\ContentResources.zip .mat files.
# Usage: python3 matjson.py <materialsbeta.cdb> <material name> <out.mat> [MATERIALS\\path\\name.mat]
import json, sys
from collections import defaultdict
import cdb, crc

# Top-level files that objects may inherit from, with the path the CK writes for them.
KNOWN_FILES = [
    'Data\\MATERIALS\\Layered\\ShaderModels\\1LayerStandard.mat',
    'Data\\MATERIALS\\Layered\\ShaderModels\\2LayerStandard.mat',
    'Data\\MATERIALS\\Layered\\ShaderModels\\4LayerStandard.mat',
    'Data\\Materials\\Layered\\Root\\UVStreams.mat',
    'Data\\Materials\\Layered\\Root\\Blenders.mat',
    'Data\\Materials\\Layered\\Root\\Layers.mat',
    'Data\\Materials\\Layered\\Root\\Materials.mat',
    'Data\\Materials\\Layered\\Root\\TextureSets.mat',
]
NO_IMPORT = {'Data\\Materials\\Layered\\Root\\UVStreams.mat', 'Data\\Materials\\Layered\\Root\\Blenders.mat',
             'Data\\Materials\\Layered\\Root\\Layers.mat', 'Data\\Materials\\Layered\\Root\\Materials.mat',
             'Data\\Materials\\Layered\\Root\\TextureSets.mat'}


def file_key(path):
    p = path.lower().replace('/', '\\')
    if p.startswith('data\\'):
        p = p[5:]
    d, f = p.rsplit('\\', 1)
    return (crc.crc(f.rsplit('.', 1)[0]), crc.ext('mat'), crc.crc(d))   # (Dir, File, Ext) as cdb.py labels them


class Db:
    def __init__(self, path):
        c = cdb.CDB(open(path, 'rb').read())
        self.items = c.items
        fi = c.items[1]
        self.ctype = {k: v['Class'] for k, v in fi['ComponentTypes']}
        self.version = {v['Class']: v['Version'] for k, v in fi['ComponentTypes']}
        self.obj = {o['DBID']['Value']: o for o in fi['Objects']}
        self.comps = defaultdict(list)
        for i, ci in enumerate(fi['Components']):
            self.comps[ci['ObjectID']['Value']].append((self.ctype[ci['Type']], ci['Index'], c.items[2 + i]))
        self.edges_from = defaultdict(list)
        self.edges_to = defaultdict(list)
        for e in fi['Edges']:
            self.edges_from[e['SourceID']['Value']].append((e['TargetID']['Value'], e['Index']))
            self.edges_to[e['TargetID']['Value']].append(e['SourceID']['Value'])
        self.name = {}
        for o, l in self.comps.items():
            for cl, ix, v in l:
                if cl == 'BSComponentDB::CTName':
                    self.name[o] = v.get('Name')
        self.by_name = {}
        for o, n in self.name.items():
            self.by_name.setdefault(n, o)
        self.path_hint = {}   # material name -> 'MATERIALS\\...\\Name.mat' (the CK writes it without Data\\)
        self.files = {}
        keys = {file_key(p): p for p in KNOWN_FILES}
        for o, ob in self.obj.items():
            p = ob['PersistentID']
            k = (p['Dir'], p['File'], p['Ext'])
            if k in keys:
                self.files[o] = keys[k]

    def res(self, dbid):
        if not dbid:
            return ''
        p = self.obj[dbid]['PersistentID']
        return 'res:%08X:%08X:%08X' % (p['Ext'], p['Dir'], p['File'])

    def ref(self, dbid, top):
        if dbid == top:
            return '<this>'
        if dbid in self.files:
            return self.files[dbid]
        return self.res(dbid)

    def value(self, v, top):
        if isinstance(v, cdb.Obj):
            if v.type == 'BSComponentDB2::ID':
                return self.ref(v.get('Value', 0), top) if v.get('Value', 0) != top else self.res(top)
            out = {'Data': {k: self.value(x, top) for k, x in v.items()}, 'Type': v.type}
            if self.version.get(v.type):
                out['Version'] = self.version[v.type]
            return out
        if isinstance(v, bool):
            return 'true' if v else 'false'
        if isinstance(v, float):
            s = '%g' % v
            return s
        if isinstance(v, int):
            return str(v)
        if isinstance(v, str):
            return v
        if isinstance(v, (list, tuple)):
            # a list: the CK writes {"Data": [...], "ElementType": ..., "Type": "<collection>"}
            # (vanilla HoudiniPlanet_Jupiter.mat: FalloffStartAngles, ElementType "float")
            items = [self.value(x, top) for x in v]
            if v and isinstance(v[0], cdb.Obj):
                et = v[0].type
            elif v and isinstance(v[0], bool):
                et = 'bool'
            elif v and isinstance(v[0], str):
                et = 'BSFixedString'
            elif v and isinstance(v[0], int) and not isinstance(v[0], float):
                et = 'uint32_t'
            else:
                et = 'float'
            return {'Data': items, 'ElementType': et, 'Type': '<collection>'}
        raise ValueError('unhandled value %r' % (v,))

    def component(self, cl, ix, data, top):
        d = self.value(data, top)['Data'] if isinstance(data, cdb.Obj) else data
        out = {'Data': d, 'Index': ix, 'Type': cl}
        if self.version.get(cl):
            out['Version'] = self.version[cl]
        return out

    def members(self, top):
        seen = [top]
        q = [top]
        while q:
            o = q.pop(0)
            for s in self.edges_to.get(o, []):
                if s not in seen:
                    seen.append(s)
                    q.append(s)
        return seen

    def material(self, name):
        top = self.by_name[name]
        objs = []
        imports = set()
        for o in self.members(top):
            ob = self.obj[o]
            entry = {}
            comps = [self.component(cl, ix, v, top) for cl, ix, v in self.comps.get(o, [])]
            if comps:
                entry['Components'] = comps
            if o != top:
                edges = [{'EdgeIndex': ix, 'To': self.ref(t, top), 'Type': 'BSComponentDB2::OuterEdge'}
                         for t, ix in self.edges_from.get(o, [])]
                if edges:
                    entry['Edges'] = edges
                entry['ID'] = self.res(o)
            parent = ob['Parent']['Value']
            if parent:
                entry['Parent'] = self.ref(parent, top)
                if parent in self.files and self.files[parent] not in NO_IMPORT:
                    imports.add(self.files[parent])
            objs.append((o != top, entry.get('ID', ''), entry))
        objs.sort(key=lambda t: (t[0], t[1]))
        return {'Filename': self.path_hint.get(name, ''),
                'Import': sorted(imports, key=lambda p: (0 if '4Layer' in p else 1, p)),
                'Objects': [e for _, _, e in objs],
                'Version': 1}


if __name__ == '__main__':
    db = Db(sys.argv[1])
    if len(sys.argv) > 4:
        db.path_hint[sys.argv[2]] = sys.argv[4]
    m = db.material(sys.argv[2])
    open(sys.argv[3], 'w', newline='\n').write(json.dumps(m, indent=2))
