"""Full-buffer RAW12 diagnostics, separate Bayer demosaic, and conservative gates.

Byte unpacking never uses Bayer interpolation. No statistical test proves a new
exposure; acceptance also needs the frame's native hardware causal chain.
"""
import argparse
import csv
import json
import struct
from pathlib import Path
import numpy as np

WIDTH, HEIGHT, STRIDE = 5600, 3728, 8400
EXTENT = HEIGHT * STRIDE
CFA = {'RGGB': ((0,1),(1,2)), 'BGGR': ((2,1),(1,0)),
       'GRBG': ((1,0),(2,1)), 'GBRG': ((1,2),(0,1))}


def unpack(data, packing='le'):
    if len(data) != EXTENT:
        raise ValueError(f'RAW extent: {len(data)}; expected {EXTENT} = {HEIGHT} x {STRIDE}')
    t = np.frombuffer(data, np.uint8).reshape(HEIGHT, WIDTH//2, 3).astype(np.uint16)
    x = np.empty((HEIGHT, WIDTH), np.uint16)
    if packing == 'le':
        x[:,::2] = t[:,:,0] | ((t[:,:,1]&15)<<8)
        x[:,1::2] = (t[:,:,1]>>4) | (t[:,:,2]<<4)
    elif packing == 'be':
        x[:,::2] = (t[:,:,0]<<4) | (t[:,:,1]>>4)
        x[:,1::2] = ((t[:,:,1]&15)<<8) | t[:,:,2]
    elif packing == 'mipi':
        x[:,::2] = (t[:,:,0]<<4) | (t[:,:,2]&15)
        x[:,1::2] = (t[:,:,1]<<4) | (t[:,:,2]>>4)
    else:
        raise ValueError(packing)
    return x


def pack(x, packing='le'):
    a,b = x[:,::2], x[:,1::2]
    t = np.empty((*a.shape,3), np.uint8)
    if packing == 'le':
        t[:,:,0] = a&255; t[:,:,1] = (a>>8)|((b&15)<<4); t[:,:,2] = b>>4
    elif packing == 'be':
        t[:,:,0] = a>>4; t[:,:,1] = ((a&15)<<4)|(b>>8); t[:,:,2] = b&255
    elif packing == 'mipi':
        t[:,:,0] = a>>4; t[:,:,1] = b>>4; t[:,:,2] = (a&15)|((b&15)<<4)
    else:
        raise ValueError(packing)
    return t.tobytes()


def nef_metadata(path):
    """Read standard TIFF IFDs only. Nikon MakerNote black calibration is opaque."""
    data=path.read_bytes(); endian='<' if data[:2]==b'II' else '>'
    if data[:2] not in (b'II',b'MM') or struct.unpack_from(endian+'H',data,2)[0]!=42:
        raise ValueError('Not a TIFF/NEF')
    seen=set(); out=[]
    def walk(off):
        if off in seen or off+2>len(data): return
        seen.add(off); n=struct.unpack_from(endian+'H',data,off)[0]
        if n>500 or off+2+n*12+4>len(data): return
        tags={}; subs=[]
        for i in range(n):
            p=off+2+i*12; tag,typ,num,val=struct.unpack_from(endian+'HHII',data,p)
            size={1:1,2:1,3:2,4:4,5:8,7:1,9:4,10:8}.get(typ)
            if not size or num*size>len(data): continue
            at=p+8 if num*size<=4 else val
            if at+num*size>len(data): continue
            raw=data[at:at+num*size]
            if typ in (1,3,4):
                values=list(struct.unpack(endian+{1:'B',3:'H',4:'I'}[typ]*num,raw))
                tags[tag]=values
                if tag in (330,34665): subs+=values
        if tags.get(262)==[32803]:
            cf=tags.get(33422)
            result={str(k):v for k,v in tags.items() if k in
                    (256,257,258,259,262,273,278,279,33421,33422,50714,50717,50719,50720,50829)}
            result['cfa_name']=next((name for name,tile in CFA.items() if cf==np.array(tile).ravel().tolist()),None)
            result['ifd_offset']=off; out.append(result)
        for sub in subs:walk(sub)
        nxt=struct.unpack_from(endian+'I',data,off+2+n*12)[0]
        if nxt:walk(nxt)
    walk(struct.unpack_from(endian+'I',data,4)[0])
    return out
