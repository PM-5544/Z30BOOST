"""R50 8-frame recorded IRQ trace. EVF absent/live are explicit test inputs. No missing ENDs."""
from pathlib import Path
import sys,json,struct,gc
from unittest.mock import patch
R=Path(__file__).resolve().parent
baseline=False
old=R.parent/'c20_rephase50'
import test_sustain as t
E=t.SustainEnv
destination=R/'evidence'/'body16'
destination.mkdir(exist_ok=True,parents=True)
def series(b):
    source=old/'real_logs/run16_20261228/Z30'/f'C3B00{b}.BIN'
    result=t.decode_c3b.decode_file(source)
    d=result['diagnostics']
    n=d['notified']
    trace=[]
    for i,f in enumerate(result['frames'][:n]):
        ed=f['edge_tick'];pre=ed-f['tg86_gap_ticks']
        end=f['frame_end_tick'] or f['poststop_end_probe']
        trace.append((pre,ed,f['notification'],end))
    assert [i for i,x in enumerate(trace) if not x[-1]]==[]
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
        if case=='absent':e.drop='evf_tick'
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
             handoff=v['handoff'],bridge=v['bridge'],st=x['status'],reason=g['reason'],seen=sus['frames_admitted'],
             processed=sus['frames_mipu'],closed=x['frames_done'],held=x['fifo']['quarantine'],
             ordered=v['native']['ordered'],trace=w,terminal=v.get('terminal',{}),free=e.pool0_remain)
    print(p.name,x['status'],g['reason'],sus['frames_admitted'],x['frames_done'],w.get('confirmed'),flush=True)
    assert w['staged']==w['confirmed']==1 and not w['rejected'] and v['native']['ordered']
    assert [f['edge'] for f in v['frames']]==[r[1] for r in trace]
    assert v['handoff']['processed']==0 and x['hook_mipu_tpl']
    if case=='absent':assert x['status']==32 and not e.mipu_calls and not x['frames_done']
    else:assert x['status']==3 and x['frames_done']==v['handoff']['q1_jobs']==n
    return row
if __name__=='__main__':
    rows=[sim(1,'absent'),sim(1,'live')]
    (destination/'results.json').write_text(json.dumps(rows,indent=2))
