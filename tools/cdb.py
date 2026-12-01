# Starfield component database (materialsbeta.cdb) reader, ported from Gibbed.Starfield (MIT).
import struct, sys
from collections import deque
BUILTIN={0xFFFFFF01:'Null',0xFFFFFF02:'String',0xFFFFFF03:'List',0xFFFFFF04:'Map',0xFFFFFF05:'Ref',0xFFFFFF08:'Int8',0xFFFFFF09:'UInt8',
 0xFFFFFF0A:'Int16',0xFFFFFF0B:'UInt16',0xFFFFFF0C:'Int32',0xFFFFFF0D:'UInt32',0xFFFFFF0E:'Int64',0xFFFFFF0F:'UInt64',0xFFFFFF10:'Bool',0xFFFFFF11:'Float',0xFFFFFF12:'Double'}
PRIM={'Int8':'<b','UInt8':'<B','Int16':'<h','UInt16':'<H','Int32':'<i','UInt32':'<I','Int64':'<q','UInt64':'<Q','Bool':'<?','Float':'<f','Double':'<d'}
IS_USER=4
class R:
    def __init__(s,b): s.b=b; s.p=0
    def u(s,f):
        v=struct.unpack_from(f,s.b,s.p); s.p+=struct.calcsize(f); return v[0]
class Obj(dict):
    def __init__(s,t): super().__init__(); s.type=t
class CDB:
    def __init__(s,data):
        s.d=data; r=R(data)
        assert r.u('<I')==0x48544542 and r.u('<I')==8 and r.u('<I')==4
        n=r.u('<I')-1; s.q=deque()
        for i in range(n):
            t=data[r.p:r.p+4].decode(); r.p+=4; sz=r.u('<I'); s.q.append((t,r.p,sz)); r.p+=sz
        s.strt=s.chunk('STRT'); tc=struct.unpack('<I',s.chunk('TYPE'))[0]
        s.types={}
        for i in range(tc):
            c=R(s.chunk('CLAS')); no=c.u('<i'); tid=c.u('<I'); fl=c.u('<H'); fc=c.u('<H'); fields=[]
            for j in range(fc):
                fn=s.str(c.u('<i')); ft=c.u('<i'); off=c.u('<H'); fs=c.u('<H'); fields.append((fn,ft))
            s.types[no]=(s.str(no),fl,fields)
        s.items=[]
        while s.q:
            t=s.q[0][0]
            if t in('OBJT','USER','DIFF','USRD'): s.items.append(s.obj())
            elif t=='MAPC': s.items.append(s.map(False))
            elif t=='LIST': s.items.append(s.lst(False))
            else: raise Exception(t)
    def str(s,o):
        e=s.d.index(b'\0',0) if False else None
        end=s.strt.index(b'\0',o); return s.strt[o:end].decode('ascii','replace')
    def chunk(s,t):
        ct,p,sz=s.q.popleft(); assert ct==t,(ct,t); return s.d[p:p+sz]
    def ischunk(s,tid):
        if tid<0: return BUILTIN.get(tid&0xffffffff) in('List','Map')
        return bool(s.types[tid][1]&IS_USER)
    def obj(s):
        t=s.q[0][0]; cast=t in('USER','USRD'); diff=t in('DIFF','USRD')
        r=R(s.chunk(t))
        if not cast: tid=r.u('<i')
        else: r.u('<i'); tid=r.u('<i')
        v=s.val(tid,r,diff)
        if cast: r.u('<I')
        return v
    def val(s,tid,r,diff):
        if tid<0:
            b=BUILTIN[tid&0xffffffff]
            if b=='Null': return None
            if b=='String': n=r.u('<H'); v=r.b[r.p:r.p+n]; r.p+=n; return v.rstrip(b'\0').decode('ascii','replace')
            if b=='Ref':
                t2=r.u('<i')
                if t2<0: return s.val(t2,r,diff)
                if s.types[t2][1]&IS_USER: return s.obj()
                return s.val(t2,r,diff)
            return r.u(PRIM[b])
        name,fl,fields=s.types[tid]; o=Obj(name); later=[]
        if not diff:
            for fn,ft in fields:
                if not s.ischunk(ft): o[fn]=s.val(ft,r,diff)
                else: later.append((fn,ft))
        else:
            while True:
                i=r.u('<H')
                if i==0xFFFF: break
                fn,ft=fields[i]
                if not s.ischunk(ft): o[fn]=s.val(ft,r,diff)
                else: later.append((fn,ft))
        for fn,ft in later:
            if ft<0:
                b=BUILTIN[ft&0xffffffff]
                o[fn]=s.map(diff) if b=='Map' else s.lst(diff)
            else: o[fn]=s.obj()
        return o
    def lst(s,diff):
        r=R(s.chunk('LIST')); tid=r.u('<i'); n=r.u('<i'); return [s.val(tid,r,diff) for _ in range(n)]
    def mp(s,diff): return s.map(diff)
    def map(s,diff):
        r=R(s.chunk('MAPC')); kt=r.u('<i'); vt=r.u('<i'); n=r.u('<i'); out=[]
        for _ in range(n): out.append((s.val(kt,r,diff),s.val(vt,r,diff)))
        return out
if __name__=='__main__':
    import pickle,time
    t=time.time(); c=CDB(open(sys.argv[1],'rb').read()); print('items',len(c.items),'types',len(c.types),time.time()-t)
    pickle.dump(c.items,open('cdb.pkl','wb'))
    for no,(n,fl,f) in list(c.types.items())[:5]: print(n,fl,f[:6])
