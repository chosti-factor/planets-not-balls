# Dumps one material (and its layers, blenders, texture sets and UV streams, parents resolved) from materialsbeta.cdb to JSON: python planetmats.py "HoudiniPlanet_Abetti". Research tool.
import cdb, json, sys
from collections import defaultdict
c=cdb.CDB(open('materialsbeta.cdb','rb').read()); items=c.items; fi=items[1]
ctype=dict((k,v['Class']) for k,v in fi['ComponentTypes'])
comps=defaultdict(list)   # dbid -> [(class, index, value)]
for i,ci in enumerate(fi['Components']):
    comps[ci['ObjectID']['Value']].append((ctype[ci['Type']], ci['Index'], items[2+i]))
parent={o['DBID']['Value']:o['Parent']['Value'] for o in fi['Objects']}
name={}
for oid,lst in comps.items():
    for cl,ix,v in lst:
        if cl=='BSComponentDB::CTName': name[oid]=v.get('Name')
byname={}
for oid,n in name.items(): byname.setdefault(n,oid)
edges=defaultdict(list)
for e in fi['Edges']: edges[e['SourceID']['Value']].append((e['TargetID']['Value'],e['Index'],ctype.get(e['Type'],e['Type'])))
def merged(oid,depth=0):
    out={}
    p=parent.get(oid,0)
    if p and depth<10: out.update(merged(p,depth+1))
    for cl,ix,v in comps.get(oid,[]):
        key=(cl,ix)
        if key in out and isinstance(v,dict) and isinstance(out[key],dict):
            nv=dict(out[key]); nv.update(v); out[key]=nv
        else: out[key]=v
    return out
def simple(v):
    if isinstance(v,dict): return {k:simple(x) for k,x in v.items()}
    if isinstance(v,list): return [simple(x) for x in v]
    return v
def dump(oid,seen,depth=0):
    if oid in seen or depth>6: return {'ref':name.get(oid,oid)}
    seen.add(oid)
    m=merged(oid); d={'name':name.get(oid),'id':oid,'parent':name.get(parent.get(oid,0)),'components':{f'{k[0]}#{k[1]}':simple(v) for k,v in m.items() if k[0]!='BSComponentDB::CTName'}}
    kids={}
    for k,v in m.items():
        if k[0] in('BSMaterial::LayerID','BSMaterial::MaterialID','BSMaterial::TextureSetID','BSMaterial::UVStreamID','BSMaterial::BlenderID','BSMaterial::LODMaterialID'):
            t=v.get('ID',{}).get('Value') if isinstance(v,dict) else None
            if t: kids[f'{k[0]}#{k[1]}']=dump(t,seen,depth+1)
    d['children']=kids
    return d
target=sys.argv[1]
oid=byname.get(target)
print('object',target,oid,'parent',name.get(parent.get(oid,0)))
json.dump(dump(oid,set()),open(target.replace(' ','_')+'.json','w'),indent=1)
# also list objects whose names start with HoudiniPlanet and are top-level materials (no suffix)
import re
tops=sorted(n for n in byname if isinstance(n,str) and re.fullmatch(r'HoudiniPlanet_[^_]+',n))
print(len(tops), tops[:20])
