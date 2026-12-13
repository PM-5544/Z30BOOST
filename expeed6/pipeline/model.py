"""Full-height chroma control, using recovered tables with a host JPEG library.
Not an ISP or silicon simulator. No user image is processed or written."""
from pathlib import Path
import json
from PIL import Image
ROOT=Path(__file__).resolve().parents[2]/"data"
import numpy as np
from io import BytesIO
from statistics import mean
W,H=5568,3712
N=W*H
A=31315200
def control(start,half):
    y=np.full((H,W),128,np.uint8)
    c=np.empty((H,W),np.uint8)
    c[::2,0::2]=78;c[::2,1::2]=174
    c[1::2,0::2]=174;c[1::2,1::2]=78
    c[-16:,0::2]=112;c[-16:,1::2]=140
    # Difference is invisible to an old half-height consumer.
    rows=np.arange(H)//(2 if half else 1)
    p=np.empty((H,W,3),np.uint8)
    p[:,:,0]=y
    for k in range(2):p[:,:,1+k]=c[rows,k::2].repeat(2,axis=1)
    f=BytesIO()
    qt=[start['dqt_y'],start['dqt_c']]
    Image.frombytes('YCbCr',(W,H),p.tobytes()).save(f,format='JPEG',qtables=qt,subsampling=2 if half else 1)
    with Image.open(f) as im:
        assert im.size==(W,H) and [im.quantization[i] for i in (0,1)]==qt
        layer=im.layer
        im.draft('YCbCr',im.size)
        assert im.mode=='YCbCr'
        sample=np.array(im)[:,W//2,1:].astype(int)
    errors=np.abs(sample-c[:,:2].astype(int)).max(axis=1)
    return dict(sampling=layer,source_chroma_bytes=int((rows.max()+1)*W),
                decoded_chroma_rows_with_error_over_5=int((errors>5).sum()),
                worst_error=int(errors.max()),tail=sample[-1].tolist(),bytes=f.tell())
def schedule(rows,lanes):
    # Work-conserving hypothetical scheduler. All Y/C images arrive at 30 fps.
    ready=[0.]*lanes; result=[];peak=0
    for i,row in enumerate(rows):
        now=i*1000/30
        k=ready.index(min(ready))
        start=max(now,ready[k]);ready[k]=start+row['main_ms']
        result.append(dict(i=i+1,arrival=now,lane=k,start=start,end=ready[k]))
        peak=max(peak,sum(x['end']>now for x in result))
    return dict(peak_inputs_including_running=peak,first_over_three=next((x['i'] for x in result
                 if sum(t['end']>x['arrival'] and t['arrival']<=x['arrival'] for t in result)>3),None),
                max_queue_delay_ms=max(x['start']-x['arrival'] for x in result),
                throughput_if_saturated=1000*lanes/mean(x['main_ms'] for x in rows),rows=result)
if __name__=='__main__':
    data=json.loads((ROOT/'jpeg-body.json').read_text())
    rows=data['rows']
    for k in ('pool8_starts','pool9_starts'):
        a=[int(x,16) for x in data[k]]
        assert a[1]-a[0]==a[2]-a[1]==2*N
    assert all(r['seq']==sorted(r['seq']) for r in rows)
    route=json.loads((ROOT.parent/'expeed6'/'out'/'route.json').read_text())['cases']['reference']
    c=[control(route['starts'][0],half) for half in (False,True)]
    assert c[0]['decoded_chroma_rows_with_error_over_5']==0
    assert c[1]['decoded_chroma_rows_with_error_over_5']>=H//2
    average=mean(r['main'] for r in rows)
    traffic={'capture_only':A,'capture_and_transfer':3*A,
        'direct_420_synthetic':2*A+3*N+average,
        'direct_422':2*A+4*N+average,
        '422_full_bridge':2*A+8*N+average}
    report=dict(host_control=c,
        nominal_30_MBps={k:v*30/1e6 for k,v in traffic.items()},
        jpeg_only={str(k):schedule(rows,k) for k in (1,2)})
    print(c,report['nominal_30_MBps'])
    for k,r in report['jpeg_only'].items():print(k,{a:v for a,v in r.items() if a!='rows'})
    (ROOT.parent/'expeed6'/'out'/'model.json').write_text(json.dumps(report,indent=2))
