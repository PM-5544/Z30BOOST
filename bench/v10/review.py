"""Read-only offline analysis. Usage: python -B review.py <archived Z30 folder>."""
from pathlib import Path
import io,struct,sys,zlib,json
from PIL import Image
import numpy as np
status=['ready','starting','loading','serial','pair','done','file error','pool unavailable','init','busy','service','output','old file','sample','peer','device']
def read(folder):
    folder=Path(folder)
    def ticks(t):return round(t/48000,6)
    def delta(t,start):return (t-start)&0xffffffff
    def need(ok,msg):
        if not ok:raise ValueError(msg)
    valid={};errors=[]
    for f in sorted(folder.glob('E6P[0-8].BIN')):
        b=f.read_bytes()
        if len(b)!=708 or struct.unpack_from('<I',b,704)[0]!=zlib.crc32(b[:704]):
            errors.append('CRC or size '+f.name);continue
        d=struct.unpack('<177I',b);k=int(f.stem[-1])
        need(d[:2]==(0x31423645,1) and d[5]==k and d[2]<2 and d[3]<len(status) and d[4]<=8,'bad identity')
        valid[k]=d
    need(valid,'no usable E6P checkpoint')
    step=max(valid);d=valid[step];n=d[4];mode=d[2]
    if step!=8 or d[3]!=5:errors.append('unfinished or failed; see status')
    if not errors:
        need(n==(1 if mode else 8),'wrong count')
        need(set(valid)==({0,1,2,8} if mode else set(range(9))),'missing checkpoints')
    for k,w in valid.items():
        need(w[2]==mode and w[4]<=n and w[6:10]==d[6:10] and w[16:16+w[4]*20]==d[16:16+w[4]*20],'conflicting checkpoints')
    result=dict(status=status[d[3]],checkpoint=step,mode='primary' if mode else 'dual',count=n,errors=errors,
        pool_0_8_9_16=[None if x==0xffffffff else x for x in d[6:10]],sd_ms=[ticks(x) for x in d[10:12]],devices=list(map(hex,d[12:14])),
        samples=[],pairs=[],scope='48 MHz synchronous service windows; no silicon concurrency claim')
    rows=[d[16+i*20:36+i*20] for i in range(8)]
    if errors:result['partial_rows']=rows
    planes=[]
    for i in range(1 if mode else 2):
        path=folder/f'E6S{i}.BIN'
        if not path.exists():
            planes.append(None);errors.append('missing '+path.name);continue
        raw=path.read_bytes()
        if len(raw)!=1425408 or zlib.crc32(raw)!=[0xf157d68c,0x2da5c47c][i]:
            planes.append(None);errors.append('bad sample '+path.name);continue
        planes.append(np.frombuffer(raw,'u1',712704).astype('i2').reshape(128,5568))
    for i,x in enumerate(rows[:n]):
        sample=(i^(i>>1))&1
        need(x[3:5]==(sample,i%2) and x[9]==x[12]==0 and x[13]==[0xf157d68c,0x2da5c47c][sample],'identity or guard failure')
        need(x[14:]==(0,32768,x[10],1,32768,x[10]),'service history')
        data=(folder/f'E6J{i}.JPG').read_bytes()
        need(len(data)==x[10] and zlib.crc32(data)==x[11],'JPEG length or CRC')
        if i>=4:need(x[11]==rows[i-4][11],'changed JPEG')
        if i%2==0:need(x[11]==[0xf2007ef8,0x2b95068b][sample],'primary reference mismatch')
        with Image.open(io.BytesIO(data)) as im:
            need(im.size==(5568,128) and im.format=='JPEG','geometry')
            y=np.asarray(im.convert('YCbCr'))[:,:,0].astype('i2')
        mae=[round(float(np.mean(abs(y-p))),3) if p is not None else None for p in planes]
        if None not in mae and (mae[sample]>12 or (not mode and mae[sample]>=mae[1-sample])):errors.append(f'check sample assignment {i}')
        result['samples'].append(dict(index=i,lane=i%2,sample=sample,bytes=x[10],sync_ms=ticks(delta(x[8],x[7])),memcpy_ms=ticks(x[5]),clean_ms=ticks(x[6]),mae_y=mae))
    for i in range(4,n,2):
        if i+1>=n:break
        t=d[14+(i-4)//2]
        a,b=[[delta(row[j],t) for j in (7,8)] for row in rows[i:i+2]]
        serial=sum(delta(x[8],x[7]) for x in rows[i-4:i-2])
        wall=max(a[1],b[1])
        need(wall and a[0]<=a[1] and b[0]<=b[1] and wall<480000000,'ambiguous counter')
        result['pairs'].append(dict(indices=[i,i+1],sum_serial_service_ms=ticks(serial),post_to_last_return_ms=ticks(wall),
             overlap_ms=ticks(max(0,min(a[1],b[1])-max(a[0],b[0]))),ratio=round(serial/wall,4)))
    return result
if __name__=='__main__':
    report=read(sys.argv[1]);print(json.dumps(report,indent=2))
    sys.exit(int(bool(report['errors'])))
