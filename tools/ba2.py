# Starfield BA2 (BTDX v2/v3, GNRL and DX10) reader: list and extract files. Research tool.
import struct, zlib, sys
def read_ba2(path):
    f=open(path,'rb'); d=f.read(24)
    magic,ver,typ,count,nameoff=struct.unpack('<4sI4sIQ',d)
    hdr=24
    if ver>=2: hdr+=8
    if ver==3: hdr+=4
    f.seek(nameoff); names=[]
    for i in range(count):
        l=struct.unpack('<H',f.read(2))[0]; names.append(f.read(l).decode('utf-8','replace'))
    f.seek(hdr); recs=[]
    if typ==b'GNRL':
        for i in range(count):
            nh,ext,dh,flags,off,psize,usize,align=struct.unpack('<I4sIIQIII',f.read(36))
            recs.append((names[i],off,psize,usize))
    else:
        for i in range(count):
            nh,ext,dh,unk,nchunks,chdr,h,w,mips,fmt,flags,tile=struct.unpack('<I4sIBBHHHBBBB',f.read(24))
            chunks=[]
            for c in range(nchunks):
                off,psize,usize,ms,me,sent=struct.unpack('<QIIHHI',f.read(24)); chunks.append((off,psize,usize))
            recs.append((names[i],w,h,fmt,mips,chunks))
    return magic,ver,typ,recs,f
def extract(f,off,psize,usize):
    f.seek(off)
    if psize: return zlib.decompress(f.read(psize))
    return f.read(usize)
if __name__=='__main__':
    m,v,t,recs,f=read_ba2(sys.argv[1]); print(m,v,t,len(recs))
    for r in recs[:int(sys.argv[2]) if len(sys.argv)>2 else 20]: print(r[:4])
