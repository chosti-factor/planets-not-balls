import zlib
def crc(s):
    # Bethesda: CRC32 table update without init/final xor, on lower-case backslash paths
    r=0
    for ch in s.lower().replace('/','\\').encode():
        r=TABLE[(ch^r)&0xff]^(r>>8)
    return r
TABLE=[]
for i in range(256):
    c=i
    for _ in range(8): c=(c>>1)^0xEDB88320 if c&1 else c>>1
    TABLE.append(c)
def ext(e):
    b=e.encode()[:4]; return int.from_bytes(b.ljust(4,b'\0'),'little')
def resid(path):
    p=path.replace('/','\\'); s=p.rfind('\\'); d=p.rfind('.')
    return crc(p[:s]), crc(p[s+1:d]), ext(p[d+1:])
