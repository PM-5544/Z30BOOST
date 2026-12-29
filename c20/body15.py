"""Replay the two measured prefixes in the installed ARM code.
Raw TG87, paired TG86, IRQ96 and saved END fields are inputs. R47 omitted
the preceding END when rejecting the next TG87; the missing ONE timestamp
per shot is an explicit sensitivity parameter. Never substitute it in the archive.
Policy and STOP are the original ROM functions. External services are a fixture.
"""
from pathlib import Path
import sys,json,struct,gc
from unittest.mock import patch
R=Path(__file__).resolve().parent
baseline='--old' in sys.argv
old=R.parent/'c20_r47_v25'
if baseline:sys.path.insert(0,str(old))
import test_sustain as t
E=t.SustainEnv
destination=R/'evidence'/'body15'
destination.mkdir(exist_ok=True,parents=True)
def series(b):
    source=old/'real_logs/run15_20261228/Z30'/f'C3B00{b}.BIN'
    result=t.decode_c3b.decode_file(source)
    d=result['diagnostics']
    n=d['failed_index']+1
    trace=[]
    for i,f in enumerate(result['frames'][:n]):
        ed=f['edge_tick'];pre=ed-f['tg86_gap_ticks']
        end=f['frame_end_tick'] or f['poststop_end_probe']
        trace.append((pre,ed,f['notification'],end))
    assert [i for i,x in enumerate(trace) if not x[-1]]==[n-2]
    return trace,d
def sim(batch,case='retained',missing=1285680,extra=0):
    trace,d=series(batch)
    n=len(trace)
    def emit(e,i):
        origin=trace[0][1]
        base=origin+t.phase_ticks(i)
        if i<n:
            a,b,c,d0=trace[i]
            if not d0:d0=base+missing
        else:
            a,b,c,d0=base-4100,base,base+65600,base+1285680
        extra_tg=False
        if i==n-1:
            if case=='real_drift':a+=b-base
            if case=='duplicated':extra_tg=True
            if case=='old_notify':c+=6000
            if case=='no_end':d0=None
            if case=='late_end':d0+=2400
            if case=='limit':b=base+1920
            if case=='over':b=base+1921
            if case=='early':b=base-961
        shift=e.t0-origin
        if extra_tg:e.hw_events.append((a+100+shift,'tg87',(i,a+100+shift)))
        e.hw_events.extend([(a+shift,'tg86',a+shift),(b+shift,'tg87',(i,b+shift)),(c+shift,'irq96',(i+1,c+shift))])
        if d0 is not None:e.hw_events.append((d0+shift,'g0_end',d0+shift))
    orig=E._g0_prepare_launch
    def launch(e):
        v=orig(e);del e.hw_events[-4:]
        emit(e,e.current_gen_queued)
        return v
    def conf(e):
        t.oem(e)
        e.t0=(0xffb00000 if case=='wrap' else trace[0][1])
        # The edge-0 IRQs are normally created after configure(). Replace
        # that list at the time the photo task first starts.
        class Events(list):
            def sort(self,*args,**kwargs):
                if not getattr(self,'changed',False):
                    self.changed=True
                    assert len(self)==4
                    self.clear();emit(e,0)
                super().sort(*args,**kwargs)
        e.hw_events=Events()
    with patch.object(E,'_g0_prepare_launch',launch):
        e=t.run_sustain_scenario(configure=conf,release_after_gen=n-1+extra,mipu_ms=55,jpg_ms=53,sd_ms=113)
    assert all(not v['active'] for v in e.task_ctxs.values())
    p=destination/f'{"old" if baseline else "new"}_{batch}_{case}_{missing}_{extra}.bin'
    p.write_bytes(e.files[r'A:\Z30\C3B000.BIN'])
    x=t.decode_c3b.decode_file(p);g=x['diagnostics'];v=x['burst'];sus=x['sustain']
    w=v.get('witness',{})
    row=dict(batch=batch,label=case,input_length=n,simulated_extra_frames=extra,
             simulated_previous_end_ticks=missing,st=x['status'],reason=g['reason'],seen=sus['frames_admitted'],
             processed=sus['frames_mipu'],closed=x['frames_done'],held=x['fifo']['quarantine'],
             ordered=v['native']['ordered'],trace=w,terminal=v.get('terminal',{}),free=e.pool0_remain)
    print(p.name,x['status'],g['reason'],sus['frames_admitted'],x['frames_done'],w.get('confirmed'),flush=True)
    if baseline:
        assert x['status']==11 and g['reason']==32 and g['failed_index']==n-1
        assert g['due']==d['due'] and g['witnessed']==d['witnessed']
    elif case in ('retained','wrap','limit'):
        assert x['status']==3 and x['frames_done']==n+extra and w['confirmed']==w['staged']==1
        assert v['native']['ordered'] and v['cleanup_ok'] and not w['pending']
        assert [z['edge'] for z in v['frames'][:n]]==[(r[1]+e.t0-trace[0][1])&0xffffffff if case!='limit' or i!=n-1 else (e.t0+t.phase_ticks(i)+1920)&0xffffffff for i,r in enumerate(trace)]
    else:
        assert x['status']!=3 and not v['cleanup_ok'] and not v['g0_ok']
        assert sus['frames_mipu']<n and x['frames_done']<n
        assert w.get('confirmed')==0
    return row
if __name__=='__main__':
    out=[]
    for b in (0,1):
        out.append(sim(b));gc.collect()
        if baseline:continue
        for miss in (1285320,1286100):
            out.append(sim(b,missing=miss));gc.collect()
        out.append(sim(b,extra=2));gc.collect()
        out.append(sim(b,'wrap'));gc.collect()
    if not baseline:
        for c in ('real_drift','duplicated','no_end','late_end','old_notify','limit','over','early'):
            out.append(sim(1,c));gc.collect()
    (destination/('old.json' if baseline else 'new.json')).write_text(json.dumps(out,indent=2))
