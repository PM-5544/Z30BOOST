"""Read-only C1.20 EG inspection. Arguments: start:end, @literal, >ThumbCallTarget (hex)."""
import capstone as cs, struct, re, sys, os
from pathlib import Path
import numpy as np
BASE=0x10020000
FW=Path(os.environ["Z30_EG"])
b=FW.read_bytes()
assert len(b)==33939514 and b[0x10143468-BASE:0x1014346c-BASE]==bytes.fromhex("95f82c02")
md=cs.Cs(cs.CS_ARCH_ARM,cs.CS_MODE_THUMB); md.skipdata=True
def u(a):
    if 0xc1800000<=a<0xc18f8258:a+=0x11f81c94-0xc1800000
    return struct.unpack_from("<I",b,a-BASE)[0]
def literal(a):return [m.start()+BASE for m in re.finditer(re.escape(struct.pack("<I",a)),b)]
def dis(a,e):
    for p,n,m,s in md.disasm_lite(b[a-BASE:e-BASE],a):
        k=re.match(r'.*\[pc(?:, #(-?0x[0-9a-f]+|-?\d+))?\]',s)
        if k and m.startswith("ldr"):
            addr=(p+4 & ~3)+int(k[1] or 0,0)
            s+=" =%08x"%u(addr)
        yield "%08x %-8s %s"%(p,m,s)
def branches():
    h=np.frombuffer(b[:0x570000],'<u2').astype(np.int64)
    i=np.where(((h[:-1]&0xf800)==0xf000)&((h[1:]&0xd000)>=0x9000)&((h[1:]&0x1000)!=0))[0]
    x,y=h[i],h[i+1]
    s=(x>>10)&1
    off=(-s<<24)|((1^s^((y>>13)&1))<<23)|((1^s^((y>>11)&1))<<22)|((x&1023)<<12)|((y&2047)<<1)
    return i*2+BASE,i*2+BASE+4+off
if __name__=="__main__":
    src,dst=branches()
    for q in sys.argv[1:]:
        if q.startswith(('@','>')):
            v=int(q[1:],16)
            print(q,*map(hex,literal(v) if q[0]=='@' else src[dst==v]))
        else:
            print(*dis(*[int(x,16) for x in q.split(':')]),sep='\n')
