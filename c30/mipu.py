"""C30 v11.2: observation only. Durations are not DMA retirement."""
from pathlib import Path
import json,sys
from DECODER import decode

def analyze(d):
    if d['build']!='0x20261252':raise ValueError('expected C30 v11.2')
    events=d['events']
    edges=[e['frame_boundary']['tick'] for e in events if 'frame_boundary' in e]
    origin=edges[0] if edges else events[0]['tick'] if events else 0
    ms=lambda t:round((t-origin)/48000,6)
    ends={e['burst_frame']['backing']:e['burst_frame'] for e in events
          if e.get('burst_frame',{}).get('step')=='readout_end_candidate'}
    irq=[x for x in d['tg_irqs'] if x['irq'] in (99,100)]
    notes=[];active={};jobs=[];gaps=[]
    # v11.2 gates task events at full press. IRQ timestamps also cover half press.
    press=next((x['tick'] for x in events if x['session_window']),None)
    pre=[x for x in irq if press is not None and x['tick']<press]
    stream=None
    if not d['lossless']:notes.append('trace loss or health flags')
    if len(edges)!=20 or len(ends)!=20:notes.append('incomplete capture boundaries')
    if not any(x['session_window'] for x in events):notes.append('no full press gate')
    seq=['mipu_config','mipu_start','mipu_close','mipu_close_tail']
    for e in events:
        k=e['event']
        if k not in seq:continue
        v=e['operands'];bank=v[1];key=(bank,v[0])
        if bank not in (0,1):notes.append('unknown bank');continue
        if (stream and k==seq[0] and e['lr']=='0x100c9fc3' and
            key==stream['key'] and v[2]==stream['cmd'] and v[3]==0):
            stream['updates_ms'].append(ms(e['tick']))
            continue
        if k==seq[0]:
            if key in active:notes.append('replaced configuration')
            active[key]=[]
        a=active.get(key)
        if a is None or seq[len(a)]!=k:
            notes.append(f"unmatched {k} at {e['seq']}");active.pop(key,None);continue
        a.append(e)
        if (k=='mipu_start' and bank==0 and e['lr']=='0x100c913d' and
            a[0]['lr']=='0x100c9bf7' and stream is None):
            stream=dict(key=key,cmd=a[0]['operands'][2],start=e['tick'],updates_ms=[])
        if len(a)!=4:continue
        active.pop(key)
        config,start,close,tail=[x['tick'] for x in a]
        if not config<=start<=close<=tail:notes.append('clock order');continue
        x=a[0]['operands'];raw=hex(x[5])
        pulses=[q for q in irq if q['irq']==99+bank and start<=q['tick']<=close]
        if not pulses:notes.append('no IRQ between launch and close')
        jobs.append(dict(bank=bank,object=hex(v[0]),cmd=hex(x[2]),pair_field=x[4],raw=raw,
            y=hex(x[6]),c=hex(x[7]),config_ms=ms(config),start_ms=ms(start),
            irq_ms=[ms(q['tick']) for q in pulses],close_ms=ms(close),close_tail_ms=ms(tail),
            matched_backing_frame=ends[raw]['frame'] if raw in ends else None,
            frame_end_candidate_ms=ms(ends[raw]['end_candidate_tick']) if raw in ends else None))
    tail=[]
    if stream and stream['key'] in active and len(active[stream['key']])==2 and stream['updates_ms']:
        # Observed repeated update calls. Right-censored; never count as free time.
        tail=[q for q in irq if q['irq']==99 and q['tick']>=stream['start']]
        stream.update(right_censored=True,irq99_count=len(tail))
        active.pop(stream['key'])
    if active:notes.append('incomplete job')
    if len(pre)+len(tail)+sum(len(j['irq_ms']) for j in jobs)!=len(irq):notes.append('IRQ accounting mismatch')
    if not jobs:notes.append('no complete MIPU cycles')
    aux=sorted((j for j in jobs if j['bank']==0),key=lambda j:j['config_ms'])
    for prev,nxt in zip(aux,aux[1:]):
        if edges and 0<=prev['close_tail_ms']<=nxt['config_ms']<=ms(edges[-1]):
            gaps.append(round(nxt['config_ms']-prev['close_tail_ms'],6))
    return dict(build=d['build'],trace_lossless=d['lossless'],notes=notes,
        boundary_ms=list(map(ms,edges)),jobs=jobs,aux_inner_gaps_ms=gaps if not notes else None,
        pre_gate_irqs=len(pre),stream=stream,mipu_irq_count=len(irq),raw_task_ms=[ms(x['tick']) for x in events if x['event']=='raw_postproc'],
        interpretation='TG A origin. IRQ entry and close tail are not DMA fences. No observed cycle does not prove idle.')
if __name__=='__main__':
    print(json.dumps(analyze(decode(Path(sys.argv[1]).read_bytes())),indent=2))
