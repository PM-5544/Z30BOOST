"""Read an archived W6 run without writing to it: python -B review.py <Z30>."""
import io,json,sys,struct,zlib
from pathlib import Path
import numpy as np
from PIL import Image
STATUS=['ready','starting','load','serial','parallel','done','file','pool','task','busy','service','output','collision','sample','peer','device','partial']
GROUPS=[('cold_main',[0,1]),('cold_peer',[2,3]),('warm_main',[4,5,6,7]),('peer_B',[8,9,10,11]),('peer_A',[12,13,14,15]),('wrong_history',[16,17])]
SAMPLES=[0,1,1,0,0,1,1,0,0,1,0,1,1,0,1,0,0,1]
FILES={0:0,1:1,4:2,5:3,11:4,15:5,16:6,17:7}
def ms(v):return round(v/48000,6)
def diff(b,a):return (b-a)&0xffffffff
def rows(d):return [d[46+42*i:88+42*i] for i in range(18)]
def read(folder,sim=False,crc=(1005748966,818825793)):
    folder=Path(folder)
    errors=[];valid={}
    for p in sorted(folder.glob('W6P[0-8].BIN')):
        buf=p.read_bytes()
        if len(buf)!=3212 or zlib.crc32(buf[:-4])!=int.from_bytes(buf[-4:],'little'):
            errors.append('bad size/CRC '+p.name);continue
        d=struct.unpack('<803I',buf);k=int(p.stem[-1])
        if d[:2]!=(0x33423657,3) or d[5]!=k or d[3]>=len(STATUS) or d[4]>18:
            errors.append('bad header '+p.name);continue
        valid[k]=d
    if not valid:raise ValueError('No valid W6P checkpoint')
    step=max(valid);d=valid[step];dual=bool(d[43]);groups=[(i,g) for i,g in enumerate(GROUPS) if dual or i in (0,2,5)]
    order=[k for i,(_,indices) in groups for k in indices];n=d[4]
    done=step==8 and d[3] in (5,16)
    if not done:errors.append('incomplete: preserve last checkpoint')
    if d[3]==16:errors.append('primary fallback: dual measurement absent')
    if done:
        if n!=len(order) or set(valid)!={0,1,8,*(i+2 for i,_ in groups)}:errors.append('unexpected checkpoint coverage')
        if d[24:26]!=crc or d[26:28]!=crc:errors.append('input ownership/CRC')
    R=rows(d)
    for k,z in valid.items():
        if z[2]!=d[2] or z[6:10]!=d[6:10] or z[40]!=d[40] or z[44]!=d[44] or z[4]>n or any(rows(z)[j]!=R[j] for j in order[:z[4]]):
            errors.append(f'conflicting checkpoint {k}')
    rep=dict(status=STATUS[d[3]],step=step,dual=dual,completed=n,errors=errors,initial_pools=d[6:10],remaining=d[42],jobs={},groups={})
    if not done:rep['diagnostic_rows']=R
    if not sim:
        rep['phase_ms']=dict(read_stage=list(map(ms,d[10:12])),initial_crc=list(map(ms,d[28:30])),final_invalidate_crc=list(map(ms,d[30:32])),input_clean=list(map(ms,d[32:34])))
        if step==8:rep['phase_ms']['total_before_final_log']=ms((d[45]<<32)+d[41]-(d[44]<<32)-d[40])
    planes=[]
    for i in range(2):
        p=folder/f'F6S{i}.BIN'
        if p.exists() and p.stat().st_size==41336832 and zlib.crc32(p.read_bytes())==crc[i]:
            planes.append(np.memmap(p,dtype='u1',mode='r',shape=(2,3712,5568)))
        else:planes.append(None);errors.append(f'input {i} missing or wrong')
    allocations=[]
    if 1 in valid:
        for j in [-2,-1]+order:
            h,rec,a,span=d[24+4*j:28+4*j] if j<0 else R[j][:4]
            units=12 if j<0 else 3 if j<4 else 2 if j<16 else 4
            if not h or not rec or span!=units*3459072 or not 0xd4e00000<=a<=0xe55e8000-span or a%512 or any(a<y and x<a+span for x,y in allocations):errors.append(f'invalid lease {j}')
            allocations.append((a,a+span))
    for i in order[:n]:
        x=R[i];sample=SAMPLES[i];lane=int(i in (2,3,11,15));prior=sample^(i>=16)
        seed=0 if i<4 else 1+(3-prior if lane else prior)
        if x[4:6]!=(sample,lane) or x[9] or x[12] or x[13]!=seed or x[41]!=FILES.get(i,-1)+1 or x[38]!= (10369024 if i<4 else 6717440 if i<16 else 12582912):
            errors.append(f'identity, capacity or guard {i}')
        hist=[x[18+2*j:20+2*j] for j in range(min(x[17],10))]
        if x[14] or not 0<x[17]<=10 or hist[-1]!=(x[15],x[10]) or not 600<=x[10]==x[16]<=x[38]:errors.append(f'history {i}')
        if i>=6 and i<16 and not lane and R[4+sample][10:12]!=x[10:12]: errors.append(f'repeat {i}')
        job=rep['jobs'][i]=dict(sample='AB'[sample],lane=lane,history_from=seed-1 if seed else None,scale_bytes=hist,attempts=x[17],bytes=x[10])
        if not sim:job.update(service_ms=ms(diff(x[8],x[7])),output_crc_ms=ms(x[39]),write_ms=ms(x[40]),guard_clean_ms=ms(x[6]))
        if i not in FILES:continue
        p=folder/f'W6J{FILES[i]}.JPG';job['file']=p.name
        if not p.exists() or p.stat().st_size!=x[10] or zlib.crc32(p.read_bytes())!=x[11]:
            errors.append('missing or damaged '+p.name);continue
        try:
            with Image.open(p) as im:
                if im.size!=(5568,3712) or im.format!='JPEG' or im.layer!=[(1,2,1,0),(2,1,1,1),(3,1,1,1)]:
                    errors.append('geometry '+p.name);continue
                im.draft('YCbCr',im.size)
                ycc=np.asarray(im.convert('YCbCr'))
            if all(a is not None for a in planes):
                y=ycc[:,:,0].astype('i2')
                mae=[round(float(np.mean(np.abs(y-a[0]))),4) for a in planes]
                job['mae_y']=mae
                job['mae_cbcr']=[round(float(np.mean(np.abs(ycc[:,::2,k+1].astype('i2')-planes[sample][1,:,k::2]))),4) for k in (0,1)]
                if mae[sample]>12 or mae[sample]>=mae[1-sample] or max(job['mae_cbcr'])>12:errors.append(f'wrong content {p.name}')
        except OSError as ex:errors.append(str(ex))
    for g,(label,ids) in groups:
        if not set(ids)<=set(order[:n]):continue
        t=d[34+g]
        intervals=[(diff(R[j][7],t),diff(R[j][8],t)) for j in ids]
        wall=max(v for u,v in intervals)
        if any(not u<v<480000000 for u,v in intervals):errors.append('counter '+label);continue
        pair=g in (3,4)
        main=intervals[:-1] if pair else intervals
        if any(a[1]>b[0] for a,b in zip(main,main[1:])):errors.append('ordering '+label)
        z=rep['groups'][label]=dict(indices=ids,attempts=sum(R[i][17] for i in ids))
        if not sim:
            z.update(wall_ms=ms(wall),interval_ms=[[ms(u),ms(v)] for u,v in intervals])
            if pair:
                a,b=intervals[-1]
                z['overlap_ms']=ms(sum(max(0,min(b,v)-max(a,u)) for u,v in main))
                if 'warm_main' in rep['groups']:z['speedup_vs_main4']=round(rep['groups']['warm_main']['wall_ms']/z['wall_ms'],4)
    if not sim:
        stats=rep['phase_ms'];stats['output_crc']=ms(sum(R[k][39] for k in order[:n]));stats['write']=ms(sum(R[k][40] for k in order[:n]))
        stats['service_windows']=sum(g['wall_ms'] for g in rep['groups'].values())
        if 4 in rep['jobs'] and 5 in rep['jobs']:rep['matched_history_speedup_AB']=round(sum(rep['jobs'][j]['service_ms'] for j in (0,1))/sum(rep['jobs'][j]['service_ms'] for j in (4,5)),4)
    else:rep['scope']='ARM replay with host-encoded pixels, clocks omitted'
    return rep
if __name__=='__main__':
    import argparse
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('folder', type=Path)
    ap.add_argument('--report',type=Path,help='build-report.json for a custom sample pair')
    args=ap.parse_args()
    opts={}
    if args.report:
        meta=json.loads(args.report.read_text(encoding='utf8'))
        if meta['features']['burst_observer']['iteration']!='W6B3':
            ap.error('Wrong benchmark version')
        opts['crc']=tuple(meta['input_crc32'])
    result=read(args.folder,**opts)
    print(json.dumps(result,indent=2))
    sys.exit(int(bool(result['errors'])))
