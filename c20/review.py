"""Read-only body review. Pass a LOCAL archive containing Z30 and DCIM. No writes to SD."""
from pathlib import Path
import sys,re,statistics,json
import numpy as np
from PIL import Image
from decode_c3b import decode_file
root=Path(__file__).resolve().parent

def item(jpg):
    with Image.open(jpg) as im:
        im.load()
        ex=im.getexif().get_ifd(34665)
        meta={'file':jpg.name,'bytes':jpg.stat().st_size,'size':list(im.size),
            'time':str(ex.get(36867,'')),'exposure':str(ex.get(33434,'')),'iso':str(ex.get(34855,''))}
        small=np.array(im.convert("L").resize((160,106)),dtype=np.float32)
        meta['luma']=round(float(small.mean()),2)
        return meta,small
def ms(x,y):
    return round((((x-y+2**31)%2**32)-2**31)/48000,4) if x and y else None

def review(folder):
    folder=Path(folder).resolve()
    if folder.drive.lower()!=root.drive.lower() or folder==root:raise ValueError('provide a local archived run')
    z=folder/'Z30'
    p=z/'WL.PATCH'
    out={'input':str(folder),'exact_patch':p.exists() and p.read_bytes()==(root/'candidate/WL.PATCH').read_bytes(),
         'loading':(z/'WL.LOG').read_text(errors='replace').strip()[:120] if (z/'WL.LOG').exists() else None,
         'batches':{},'photos':[],'unparsed':[]}
    dcf=[]
    for f in sorted((folder/'DCIM').rglob('DSC_*.JPG')):
        try:
            m,a=item(f)
            out['photos'].append(m);dcf.append((f.name,a))
        except Exception as e:out['photos'].append(dict(file=f.name,error=repr(e)))
    def batch(i):
        return out['batches'].setdefault(str(i),{'points':{},'problems':[],'images':[]})
    prior=set()
    out['other_builds']=[]
    for f in sorted(z.glob('C3*.BIN')):
        try:
            d=decode_file(f)
            i=d.get('batch',d.get('batch_idx'))
            if int(str(d['build']),0)!=0x2612287e:
                prior.add(i)
                out['other_builds'].append({'file':f.name,'build':d['build'],'batch':i})
                continue
            b=batch(i)
            if d.get('version'):
                b['final']=d
                v=d['burst'];g=d['diagnostics'];s=d['sustain'];h=v['handoff']
                b['timeline']={'admitted':s['frames_admitted'],'encoded':s['frames_jpg'],'written':d['frames_done'],
                        'status':d['status'],'detail':d['err_detail'],'reason':g['reason'],'stage':g['stage'],
                        'fps':v.get('fps'),'last_edge':ms(v['frames'][-1]['edge'],g['edge0']) if v['frames'] else None,
                        'stop':v['native'].get('relative_to_last_ms'),'ordered':v['native'].get('ordered'),
                        'handoff':h['oem_release_ms'],'oem_m':h['oem_m_done_ms'],'writer':ms(v['native']['writer_tick'],g['edge0']),
                        'first_display':h['first_update_ms'],'display_count':h['updates'],'oem_errors':v['native']['errors'],
                        'last_close':v.get('last_close_ms'),'cleanup':v['cleanup_ok'],'display':v['display'],'bridge':v['bridge']}
                problems=b['problems']
                if d['status']!=3:problems.append('internal status '+str(d['status']))
                if not v['native'].get('ordered'):problems.append('native STOP proof missing')
                if not v['cleanup_ok'] or d['fifo']['held_bytes'] or d['fifo']['quarantine']:problems.append('resources retained')
                if not h['writer_seen'] or v['native']['writer_rc']:problems.append('no matching successful OEM writer')
                if not h['first_update_ms'] or h['updates']<2:problems.append('no 2 live updates')
                if v['native']['errors']:problems.append('original result dispatcher saw error')
                if not len({s[k] for k in ('frames_admitted','frames_visible','frames_retired','frames_jpg','frames_sd')})==1:problems.append('pipeline incomplete')
                if h['q1_jobs'] and (v['bridge']['stock_updates']<2 or not h['first_q1_ms'] or not h['first_update_ms'] or h['first_q1_ms']<=h['first_update_ms']):problems.append('tail before live')
                if h['processed']+h['q1_jobs']!=s['frames_mipu']:problems.append('unaccounted ISP generation')
                if any(r.get('guard_changed') for r in d['frames']):problems.append('JPEG guard')
            else:b['points'][f.name]=d
        except Exception as err:out['unparsed'].append([f.name,str(err)])
    prev={}
    for f in sorted(z.glob('J*_*.JPG')):
        k=re.fullmatch(r'J([0-9A-V])_(\d{4})\.JPG',f.name)
        if not k:continue
        i=int(k.group(1),36);ix=int(k.group(2))
        if i in prior and str(i) not in out['batches']:continue
        b=batch(i);bad=b['problems']
        try:
            m,a=item(f)
            m['index']=ix
            if m['size']!=[5568,3712]:bad.append(f.name+': geometry')
            if i in prev:m['delta']=round(float(np.abs(prev[i]-a).mean()),3)
            elif dcf and a.std()>0:
                m['best_dcf_luma_match']=max((round(float(np.corrcoef(a.ravel(),im.ravel())[0,1]),5),name) for name,im in dcf if im.std()>0)
            prev[i]=a
            b['images'].append(m)
        except Exception as e:bad.append(f.name+': '+repr(e))
    for i,b in out['batches'].items():
        if int(i) in prior:b['problems'].append('mixed builds in same batch: verify provenance')
        d=b.get('final')
        if d is None:b['problems'].append('missing C3B final record')
        else:
            sizes={v['index']:v['size'] for v in d['burst']['frames'] if v['size'] and v['close']}
            actual={v['index']:v['bytes'] for v in b['images']}
            if actual!=sizes or len(sizes)!=d['frames_done'] or sum(actual.values())!=d['total_jpg_bytes']:b['problems'].append('files differ from close receipts')
        b['nfiles']=len(b['images'])
    (folder/'review.json').write_text(json.dumps(out,indent=2,ensure_ascii=False),encoding='utf8')
    print('exact patch',out['exact_patch'],out['loading'],'OEM photos',len(dcf))
    for i,b in out['batches'].items():print('batch',i,b.get('timeline'),b['problems'],'files',b['nfiles'],'points',list(b['points']))
    print('older records separated',len(out['other_builds']),'unparsed',out['unparsed'])
    return out
if __name__=='__main__':review(sys.argv[1])
