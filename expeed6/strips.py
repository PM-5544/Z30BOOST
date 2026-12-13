"""Rebuild Z30 RAW12 lossless strips, using the exact codebook selected by EG."""
import json, sys
from pathlib import Path
import numpy as np
import rawpy
HERE=Path(__file__).resolve().parent
import os
CAP=Path(os.environ["Z30_SAMPLES"])
sys.path.insert(0,str(HERE.parent/"c30"))
from validate_raw_v7 import unpack,nef_metadata,EXTENT
# Standalone rawpy venv does not need Capstone.
import os
fw=Path(os.environ["Z30_EG"])
with fw.open('rb') as f:
    def table(a):
        f.seek(a-0x10020000)
        return np.frombuffer(f.read(13*4),'<u4')
    lens=table(0x115a5608)
    code=table(0x115a5518)>>(14-lens)
assert lens.tolist()==[5,5,4,3,3,2,3,3,4,5,6,7,7]
def predict(img):
    # Differential pair predictor; first pair of each row references two rows up.
    d=img.view(np.int16).copy()
    d[:,2:]-=img[:,:-2].view(np.int16)
    d[2:,:2]-=img[:-2,:2].view(np.int16)
    d[:2,:2]-=512
    return d.ravel()
def encode(d,full):
    # Size-only pass uses the exact same residuals and table as the bit test.
    hist=np.bincount(np.abs(d),minlength=4096)
    sizes=np.array([k.bit_length() for k in range(4096)],dtype=np.uint32)
    nbits=int(hist @ (sizes+lens[sizes]).astype(np.int64))
    if not full:return nbits,None
    result=bytearray()
    rem=np.zeros(0,dtype=np.uint8)
    shift=np.arange(18,-1,-1,dtype=np.uint32)
    for a in range(0,len(d),256000):
        delta=d[a:a+256000].astype(np.int32)
        k=sizes[np.abs(delta)]
        mag=(delta-(delta<0)).astype(np.uint32)&((1<<k)-1)
        stream=(code[k]<<k)|mag
        bits=((stream[:,None]>>shift)&1).astype(np.uint8)
        bits=np.concatenate((rem,bits[shift<(lens[k]+k)[:,None]]))
        end=len(bits)//8*8
        result.extend(np.packbits(bits[:end]).tobytes())
        rem=bits[end:].copy()
    assert 8*len(result)+len(rem)==nbits
    if len(rem):result.extend(np.packbits(np.pad(rem,(0,8-len(rem)),constant_values=1)).tobytes())
    return nbits,bytes(result)
def main():
    rows=[]
    for i,num in enumerate([4580,4581,4582,4584],1):
        folder=CAP/f'body-v81-{i:02}'
        nef=folder/f'DSC_{num}.NEF'
        m,=nef_metadata(nef)
        assert [m[str(t)] for t in (256,257,258,259,278)]==[[5600],[3728],[12],[34713],[3728]]
        off,=m['273']; length,=m['279']
        for frame in "ABCDE":
            raw=folder/f'F5{frame}{i:03}.RAW'
            img=unpack(raw.read_bytes(),"le")
            n,stream=encode(predict(img),frame=="A")
            row=dict(raw=raw.name,bits=n,bytes_ceil=(n+7)//8,bpp=n/img.size,source="offline")
            if frame=="A":
                strip=nef.read_bytes()[off:off+length]
                with rawpy.imread(str(nef)) as r:
                    assert r.raw_image.shape==img.shape
                    different=int(np.count_nonzero(r.raw_image!=img))
                row.update(nef=nef.name,source="measured+offline",strip_offset=off,strip_bytes=length,
                           unequal_samples=different,match=stream==strip,pad_bits=len(stream)*8-n)
                if not row['match']:
                    row.update(first_diff=next((j for j,(s,t) in enumerate(zip(stream,strip)) if s!=t),None),
                               predicted_tail=stream[-8:].hex(),actual_tail=strip[-8:].hex())
            print(row,flush=True)
            rows.append(row)
    worst=19*5600*3728//8
    checker=np.tile(np.array([0,0,4095,4095],np.uint16),(3728,1400))
    adversarial=encode(predict(checker),False)[0]
    data=dict(rawpy=rawpy.__version__,libraw=list(rawpy.libraw_version),raw_bytes=EXTENT,frames=rows,
              codebook=[format(c,'0%db'%l) for c,l in zip(code,lens)],
              max_bits_per_sample=19,loose_ceiling_bytes=worst,synthetic_stripes_bits=adversarial)
    (HERE/"out").mkdir(exist_ok=True)
    (HERE/"out"/"strips.json").write_text(json.dumps(data,indent=2)+'\n')
    assert all(r["match"] and not r["unequal_samples"] for r in rows if "match" in r)
if __name__=="__main__":main()
