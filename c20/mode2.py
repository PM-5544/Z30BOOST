"""ARM patch with measured service times, synthetic IRQs and synthetic JPEG markers."""
import json,sys,gc
from pathlib import Path
from unittest.mock import patch
import test_sustain as t
from tempfile import TemporaryDirectory
R=Path(__file__).resolve().parent
E=t.SustainEnv
base=R.parent
logs=[base/'sustain27/real_logs/run6_20261226/C3B000.BIN',base/'sustain27/real_logs/run5_20261226/C3B000.BIN',base/'c20_tg25/real_logs/run4_20261226/C3B000.BIN',base/'c20_sustain/real_logs/run3_20261226/C3B000.BIN',base/'c20_sustain/real_logs/run2_20261226/C3B001.BIN']
def one(case,source=0):
    src=base/"c20_recovery36/real_logs/run8_20261227/C3B000.BIN" if case=="zero8" else logs[source]
    log=t.decode_c3b.decode_file(src)
    frames=[f for f in log['frames'] if f['mipu_ms'] and f['jpg_ms'] and f['jpg_bytes']]
    sd=[sum(f[k] for k in ('sd_open_ms','sd_write_ms','sd_close_ms')) for f in frames if f['sd_close_ms']]
    if source==0 and case!='zero8':
        # Use all measured file lengths/close periods; codec details stop after 26.
        v=log["burst"]
        sd=[((x["close"]-(v["frames"][i-1]["close"] if i else v["first_sd"]))&0xffffffff)/48000 for i,x in enumerate(v["frames"])]
    if case=="zero8":sd=sd[:1] # rescue gaps include handoff and cannot be modeled as media time
    def length(i):
        return v["frames"][i%60]["size"] if source==0 and case!='zero8' else sample(i)["jpg_bytes"]
    def sample(i):
        return frames[i if i<len(frames) else 1+(i-1)%(len(frames)-1)]
    def setup(e):
        e.put(t.ADDR_EVF_Q0,0)
        e.model_oem=True
        if case=="dense":
            for i in range(1,97):
                e.hw_events.append((e.t0+t.phase_ticks(i)-12000,"dense_irq",i))
        e.pool8_remain=e.pool9_remain=3
        e.p16_remain=80
        e.overlaps=0
        if case in ("hold","busy","fail_q1"):
            put=e.put
            def hardware(a,v,*rest):
                if a==e.state_addr+e.layout["shutter_mode_off"]:v=0
                return put(a,v,*rest)
            e.put=hardware
            e.put(t.ADDR_SW,0xc0000000)
            e.hw_events.append((e.t0+(4100 if case=="hold" else 3200)*t.CPU_MS,"button",0))
            if case=="busy":
                e.hw_events.extend([(e.t0+3400*t.CPU_MS,"bank1",1),(e.t0+4400*t.CPU_MS,"bank1",0)])
            if case=="fail_q1":e.force_mipu_fail_at=48
        e.skip_oem=case in ("drift","mipu","sd_fail","drift_io","unaligned","fail_close")
        e.drop=case if case in ("evf_tick","oem_writer","oem_m") else None
        e.writes=[]
        e.path_attempts=[]
        if case in ('zero8','bad_marker','rescue_io','new_photo','writer_late','foreign_writer'):e.drop='evf_tick'
        e.fault_case=case
        e.raw_generation={}
        e.yc_generation={}
        e.dma_until={}
        e.jpeg_until={}
        e.pending_files=[]
        e.size_for=length
        if case=='wrap':e.t0=0xff000000
        if case=='mipu':e.force_mipu_fail_at=4
        if case=='collision':e.files[r'A:\Z30\J0_0037.JPG']=bytearray(b'preserve')
    def replace(name,fn):
        orig=getattr(E,name)
        return patch.object(E,name,lambda e,*args:fn(e,orig,*args))
    def sleep(e,old,delay,ret):
        if delay==22*t.CPU_MS:
            e.raw_generation[e.idmac1_calls[-1][1]]=0
            delay=round(log['a_copy_ms']*t.CPU_MS)
            e.copy_due=e.now+delay
        if delay==e.mipu_ms*t.CPU_MS and e.cur_task=='main':
            idx=len(e.mipu_calls)-1
            raw=e.pool0_handles[e.mipu_calls[-1][1]][0]
            y=e.mipu_calls[-1][2]
            assert e.raw_generation[raw]==idx and e.now>=e.jpeg_until.get(y,0)
            assert any(live and y==base for pool,base,live in e.yc_handles.values())
            if e.mipu_calls[-1][0]==1 and max(e.jpeg_until.values(),default=0)>e.now:e.overlaps+=1
            e.yc_generation[y]=idx
            delay=round((sample(len(e.mipu_calls)-1)['mipu_ms']+1)*t.CPU_MS)
            if e.mipu_calls[-1][0]==1:delay=106*t.CPU_MS
            e.dma_until[raw]=e.now+delay
        if delay==e.jpg_ms*t.CPU_MS and e.cur_task=='jpg':
            idx=len(e.jpg_calls)-1
            y=e.word(e.reg(0)+20)
            assert e.yc_generation[y]==idx
            if e.mipu_calls[-1][0]==1 and max(e.dma_until.values(),default=0)>e.now:e.overlaps+=1
            dest=e.jpg_calls[-1][1]
            for start,end,until in e.pending_files:
                assert e.now>=until or dest+5*t.OUT_UNIT<=start or dest>=end
            delay=round(sample(idx)['jpg_ms']*t.CPU_MS)
            e.jpeg_until[y]=e.now+delay
        if delay==e.sd_ms*t.CPU_MS and e.cur_task in ('sd','main'):
            idx=int(e.active[e.reg(0)][0].split("_")[-1].split(".")[0])
            e.writes.append(e.now)
            stall=1000 if (case=="pause" and idx==3) or (case.startswith("stall") and idx==int(case[5:])) else 0
            delay=round((sd[idx%len(sd)]+stall)*t.CPU_MS)
            if stall:e.stall_seen=True
            start=e.reg(1)
            assert start==e.jpg_calls[idx][1] and e.reg(2)==length(idx)
            e.pending_files.append((start,start+e.reg(2),e.now+delay))
        if case=='fast_card' and e.cur_task=='sd' and delay>10*t.CPU_MS:delay=round(delay*.65)
        if case=='slow' and delay>10*t.CPU_MS:delay=round(delay*1.1)
        if case=='saturation' and e.cur_task=='sd' and delay>10*t.CPU_MS:delay*=4
        return old(e,delay,ret)
    def launch(e,old):
        bk=e.word(e.word(e.reg(0)+12)+0x34)
        assert e.now>=e.dma_until.get(bk,0)
        rc=old(e);i=e.current_gen_queued
        assert e.raw_generation.get(bk,i-25)==i-25
        e.raw_generation[bk]=i
        skew=961 if (case=='drift' and i==2) or (case in ('drift28','drift_io') and i==28) or (case=='drift59' and i==59) else 0
        for n in range(-4,0):
            tick,k,p=e.hw_events[n]
            e.hw_events[n]=(tick+skew,k,(p[0],p[1]+skew) if isinstance(p,tuple) else p+skew)
        if case=='no_end' and i==7:e.hw_events.pop()
        return rc
    def stop(e,old):
        result=old(e)
        if case=='no_ack':e.hw_events=[x for x in e.hw_events if x[1]!='g0_ack']
        return result
    def free(e,old):
        assert e.now>=getattr(e,'copy_due',0)
        assert e.pool0_handles[e.reg(0)][1]
        return old(e)
    def write(e,old,*args):
        if not hasattr(e,'writes'):e.writes=[]
        fd=e.reg(0)
        name=e.active[fd][0]
        if name.endswith(".JPG"):
            if case=="short_ok" and name.endswith("0004.JPG"):
                if not getattr(e,"chunked",False):
                    e.chunked=True
                    e.files[name].extend(e.read(e.reg(1),4096))
                    e.put(e.reg(3),4096)
                    return 0
                e.files[name].extend(e.read(e.reg(1),e.reg(2)))
                e.put(e.reg(3),e.reg(2))
                e.writes.append(e.now)
                return 0
            if case=="unaligned" and name.endswith("0004.JPG"):
                e.files[name].extend(e.read(e.reg(1),63))
                e.put(e.reg(3),63)
                return 0
            assert name not in e.path_attempts
            e.path_attempts.append(name)
            if len(e.path_attempts)=={"sd_fail":5,"rescue_io":25}.get(case):
                e.put(e.reg(3),0)
                return 1
        progress=e.active[fd][0].endswith(".BIN") and e.reg(2)==128
        result=old(e,*args)
        if progress and e.cur_task:e._yield_task(9*t.CPU_MS,0)
        return result
    def close(e,old):
        fd=e.reg(0)
        if case=="drift_io" and e.active[fd][0].endswith("0009.JPG"):
            assert e.g0_stop_at and e.now>=e.g0_stop_at
            e.close_unconfirmed=True
            return 1
        if case=="fail_close" and e.active[fd][0].endswith("0004.JPG"):
            e.close_unconfirmed=True
            return 1
        return old(e)
    early=case in ['no_end','no_ack','drift','tap']
    with replace('_yield_task',sleep),replace('_g0_prepare_launch',launch),replace('_g0_stop',stop),replace('_raw_free',free),replace('write',write),replace('close',close):
        e=t.run_sustain_scenario(target_frames=0,configure=setup,release_after_gen=7 if case=='zero8' else 6 if case=='seven' else 8 if case=='short' else (1 if case=='tap' else 7) if early else None,full=True)
    assert all(not x["active"] for x in e.task_ctxs.values()) and e.task_ctxs["photo"]["done"]
    assert not e.sensor_exp_calls and not e.tg_period_calls and e.mmio==[(0x200632e0,0x103),(0x200632e4,1)]
    path=R/'mode2'/f'{t.root.name}_{case}_{source}.bin'
    path.parent.mkdir(exist_ok=True)
    batch=1 if case=='collision' else 0
    path.write_bytes(e.files[rf'A:\Z30\C3B00{batch}.BIN'])
    d=t.decode_c3b.decode_file(path)
    b=d['burst'];s=d['sustain']
    row=dict(case=case,source=src.parent.name,status=d['status'],reason=d['diagnostics']['reason'],admitted=s['frames_admitted'],saved=s['frames_sd'],raw=s['max_raw_depth'],yc=s['max_yc_depth'],fifo=d['fifo']['high_water'],held=d['fifo']['held_bytes'],**{k:v for k,v in b.items() if k!='frames'})
    row.update(target=d["frames_target"],tail_overlap=e.overlaps,stop=s["ctl_stop"],off_ms=(e.off_start-e.t0)/48000,exit_ms=(e.off_exit-e.t0)/48000)
    row["stall_seen"]=bool(getattr(e,"stall_seen",False))
    row['encoded']=s['frames_jpg']
    row['rescued']=b['recovery']['rescued']
    print(case,row['saved'],row['encoded'],row['status'],row['reason'],b['native']['ordered'],round(row['off_ms'],3),round(row['exit_ms'],3),b.get('last_close_ms'),flush=True)
    assert d['frames_done']==s['frames_sd']<=s['frames_jpg']
    available=[f["index"] for f in b["frames"] if f["size"]]
    assert len(available)==s["frames_sd"]
    for i in available:
        data=e.files[rf'A:\Z30\J{batch}_{i:04d}.JPG']
        n,h,tail=e.gen_jpg_bytes[i]
        assert data[:len(h)]==h and data[-len(tail):]==tail and len(data)==n==b['frames'][i]['size']
    assert sum(f['size'] for f in b['frames'])==d['total_jpg_bytes']

    h=row["handoff"]
    row['free_end']=[e.pool0_remain,e.pool8_remain,e.pool9_remain,e.p16_remain]
    assert [m[0] for m in e.mipu_calls]==sorted(m[0] for m in e.mipu_calls)
    assert not e.overlaps
    if h['q1_jobs']:
        assert h['first_q1_ms']>=h['first_update_ms'] and b['bridge']['stock_updates']>=2
    if case in ('evf_tick','zero8','oem_m','bad_marker','oem_writer','foreign_writer','new_photo'):
        assert row['status']!=3 and not h['q1_jobs']
        if case in ('evf_tick','zero8'):
            assert row['status']==32 and row['saved']==row['encoded'] and row['free_end']==[157,3,3,80]
        if case=='zero8':assert row['admitted']==8
        return row
    if case=='fail_q1':
        assert row['status']==21 and h['q1_jobs']>0 and row['saved']==row['encoded'] and row['saved']<row['admitted']
        return row
    if case in ('sd_fail','fail_close','unaligned','drift59','drift28','drift','no_ack','no_end','mipu'):
        assert row['status']!=3 and not b['cleanup_ok']
        if case in ('sd_fail','fail_close','unaligned'):assert row['saved']==4 and not row['rescued']
        return row
    assert row['admitted']==row['encoded']==h['processed']+h['q1_jobs']
    assert h['pool_free'][0]==157-6*h['q1_jobs'] and min(h['pool_free'][1:3])>=2 and h['pool_free'][3]>=8
    assert b['bridge']['release_count']==h['processed']
    if row['admitted']<=9:assert not h['processed'] and d['hook_mipu_tpl'] and not d['early_isp_tpl']
    if row['last_foreground_sd_ms'] is not None:assert row['last_foreground_sd_ms']<=h['oem_release_ms']
    assert b['native']['ordered'] and row['yc']<=2
    assert row['raw']<=23 and b['g0_ok'] and b['max_phase_error_ticks']<=480
    assert row['status']==3 and row['saved']==row['admitted'] and not row['held'] and b['cleanup_ok']
    assert row['free_end']==[157,3,3,80] and h['updates']>=2
    if case=='run' and source==0:assert row['admitted']==60
    if case=='fast_card':assert row['admitted']==60
    return row
if __name__=='__main__':
    rows=[]
    for case in sys.argv[1:]:
        rows.append(one('run' if case.isdigit() else case,int(case) if case.isdigit() else 0))
        gc.collect()
        (R/'mode2'/(sys.argv[1]+'.json')).write_text(json.dumps(rows,indent=2))
