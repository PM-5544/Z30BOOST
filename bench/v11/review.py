"""Read-only offline analysis. Usage: python -B review.py <archived Z30 folder>."""
from pathlib import Path
import io,struct,sys,zlib,json
from PIL import Image
import numpy as np
status=['ready','starting','loading','serial','pair','done','file error','pool unavailable','init','busy','service','output','old file','sample','peer','device']
def read(folder,crc=(1005748966,818825793)):
    folder=Path(folder)
    def ticks(t):return round(t/48000,6)
    def delta(t,start):return (t-start)&0xffffffff
    def need(ok,msg):
        if not ok:raise ValueError(msg)
    valid={};errors=[]
    for f in sorted(folder.glob('F6P[0-8].BIN')):
        b=f.read_bytes()
        if len(b)!=1316 or struct.unpack_from('<I',b,1312)[0]!=zlib.crc32(b[:1312]):
            errors.append('CRC or size '+f.name);continue
        d=struct.unpack('<329I',b);k=int(f.stem[-1])
        need(d[:2]==(0x32423646,2) and d[5]==k and d[2]<2 and d[3]<len(status) and d[4]<=8,'bad identity')
        valid[k]=d
    need(valid,'no usable F6P checkpoint')
    step=max(valid);d=valid[step];n=d[4];mode=d[2]
    if step!=8 or d[3]!=5:errors.append('unfinished or failed; see status')
    if not errors:
        need(n==(2 if mode else 8),'wrong count')
        need(set(valid)==({0,1,2,8} if mode else {0,1,2,3,4,5,8}),'missing checkpoints')
    for k,w in valid.items():
        need(w[2]==mode and w[4]<=n and w[6:10]==d[6:10] and w[24:24+w[4]*38]==d[24:24+w[4]*38],'conflicting checkpoints')
    result=dict(status=status[d[3]],checkpoint=step,mode='primary' if mode else 'dual',count=n,errors=errors,
        pool_0_8_9_16=[None if x==0xffffffff else x for x in d[6:10]],sd_ms=[ticks(x) for x in d[10:12]],devices=list(map(hex,d[12:14])),
        samples=[],pairs=[],scope='48 MHz synchronous service windows; no silicon concurrency claim')
    rows=[d[24+i*38:62+i*38] for i in range(8)]
    if errors:result['partial_rows']=rows
    if n:
        leases=[d[16:20],d[20:24]]+[x[:4] for x in rows[:n]]
        for i,(h,r,a,size) in enumerate(leases):
            need(h and r and size==(12 if i<2 else 4)*3459072 and a%512==0 and 0xd4e00000<=a<=0xe55e8000-size,'invalid lease')
            need(all(a+size<=j[2] or a>=j[2]+j[3] for j in leases[:i]),'alias')
    planes=[]
    for i in range(2):
        path=folder/f'F6S{i}.BIN'
        if not path.exists():
            planes.append(None);errors.append('missing '+path.name);continue
        raw=path.read_bytes()
        if len(raw)!=41336832 or zlib.crc32(raw)!=crc[i]:
            planes.append(None);errors.append('bad sample '+path.name);continue
        planes.append(np.frombuffer(raw,'u1',20668416).astype('i2').reshape(3712,5568))
    for i,x in enumerate(rows[:n]):
        sample=(i^(i>>1))&1
        lane=i//2 if i<4 else i%2
        need(x[4:6]==(sample,lane) and x[9]==x[12]==0 and x[13]==crc[sample],'identity or guard failure')
        attempts=x[17]
        need(x[14]==0 and 1<=attempts<=10 and 0<x[10]<=12582912,'service status')
        history=[list(x[18+j*2:20+j*2]) for j in range(attempts)]
        need(history[-1]==[x[15],x[10]] and x[16]==x[10],'service history')
        data=(folder/f'F6J{i}.JPG').read_bytes()
        need(len(data)==x[10] and zlib.crc32(data)==x[11],'JPEG length or CRC')
        if i>=4:
            prev=3-sample if lane else sample
            need(data==(folder/f'F6J{prev}.JPG').read_bytes(),'parallel vs serial output mismatch')
        with Image.open(io.BytesIO(data)) as im:
            need(im.size==(5568,3712) and im.format=='JPEG','geometry')
            y=np.asarray(im.convert('YCbCr'))[:,:,0].astype('i2')
        mae=[round(float(np.mean(abs(y-p))),3) if p is not None else None for p in planes]
        if None not in mae and (mae[sample]>12 or (mae[sample]>=mae[1-sample])):errors.append(f'check sample assignment {i}')
        result['samples'].append(dict(index=i,lane=lane,sample=sample,bytes=x[10],sync_ms=ticks(delta(x[8],x[7])),history_scale_bytes=history,clean_ms=ticks(x[6]),mae_y=mae))
    def elapsed(i):
        wall=delta(rows[i+1][8],rows[i][7])
        need(0<wall<480000000 and delta(rows[i][8],rows[i][7])<=delta(rows[i+1][7],rows[i][7])<=wall,'serial clock')
        return wall
    if n>=2:result['primary_two_ms']=ticks(elapsed(0))
    if n>=4:result['secondary_two_ms']=ticks(elapsed(2))
    for i in range(4,n,2):
        if i+1>=n:break
        t=d[14+(i-4)//2]
        a,b=[[delta(row[j],t) for j in (7,8)] for row in rows[i:i+2]]
        serial=elapsed(0)
        refs=[0,2] if i==4 else [1,3]
        mixed=sum(delta(rows[k][8],rows[k][7]) for k in refs)
        wall=max(a[1],b[1])
        need(wall and a[0]<=a[1] and b[0]<=b[1] and wall<480000000,'ambiguous counter')
        result['pairs'].append(dict(indices=[i,i+1],matched_mixed_sum_ms=ticks(mixed),post_to_last_return_ms=ticks(wall),
             overlap_ms=ticks(max(0,min(a[1],b[1])-max(a[0],b[0]))),vs_primary_speedup=round(serial/wall,4),matched_mixed_speedup=round(mixed/wall,4),attempts=[rows[i][17],rows[i+1][17]]))
    if folder.name in ('model','model1'):
        result['scope']='Unicorn fixture only. Host JPEG pixels and simulated time; not a camera benchmark.'
    return result
if __name__=='__main__':
    import argparse
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('folder', type=Path)
    ap.add_argument('--report',type=Path,help='build-report.json for a custom sample pair')
    args=ap.parse_args()
    opts={}
    if args.report:
        meta=json.loads(args.report.read_text(encoding='utf8'))
        if meta['features']['burst_observer']['iteration']!='F6B2':
            ap.error('Wrong benchmark version')
        opts['crc']=tuple(meta['input_crc32'])
    result=read(args.folder,**opts)
    print(json.dumps(result,indent=2))
    sys.exit(int(bool(result['errors'])))
