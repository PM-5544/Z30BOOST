"""Decode and validate C3B*.BIN telemetry logs from Route B (C20 v28: 26 detailed records plus per-frame proof and R51 bridge)."""
import json
import struct
import sys
import zlib
from collections import Counter
from statistics import median
from pathlib import Path

HZ = 48_000_000.0
HDR_FMT = "<31I"
HDR_SIZE = struct.calcsize(HDR_FMT)  # 124 B
FRAME_FMT = "<16I"
FRAME_SIZE = struct.calcsize(FRAME_FMT)  # 64 B
FRAMES = 26



def decode_file(path: Path) -> dict:
    raw = path.read_bytes()
    if raw[:4]==b"C2P3":
        if len(raw)!=128:raise ValueError("incomplete C2P3 record")
        v=struct.unpack("<32I",raw)
        if zlib.crc32(raw[:-4])!=v[-1]:raise ValueError("C2P3 CRC mismatch")
        keys="magic build batch point tick edge0 cb_cnt cb_frame_cnt cb_80x_cnt cb_last_r0 cb_last_r1 cb_first_tick de2a_cnt de2a_last_tick de2a_info de2a_r6_64 de2a_r6_270 hook_d_count evf_valid evf_q0 sw_q0 hw0 mipu0_busy evf_step cfg_rc res_rc snap oem80 oem7c oem_phase status_q crc".split()
        d=dict(zip(keys,v),crc_ok=True,elapsed_ms=round(((v[4]-v[5])&0xffffffff)/48000,3))
        info=d['de2a_info']
        d['de2a_decoded']={'r6_d':info&255,'r5_64':(info>>8)&255,'r5_74':(info>>16)&255,'r6_ok':(info>>24)&1}
        d['status']=d['status_q']&255; d['quarantine']=(d['status_q']>>8)&255
        return d
    if raw[:4]==b"C2P2":
        if len(raw)!=128:raise ValueError("incomplete C2P2 record")
        v=struct.unpack("<32I",raw)
        if zlib.crc32(raw[:-4])!=v[-1]:raise ValueError("C2P2 CRC mismatch")
        keys="magic build batch point tick edge0 admitted jpeg closed returned oem_m_done writer_seen evf_valid hook_d_count evf_q0 sw_q0 hw0 peer q0_busy q1_busy early_evf evf_wait_enter evf_wait_exit evf_wait_rc evf_resume_enter evf_resume_exit evf_resume_ret evf_cfg_cnt evf_bypass1 evf_bypass2 pool16_status crc".split()
        d=dict(zip(keys,v),crc_ok=True,elapsed_ms=round(((v[4]-v[5])&0xffffffff)/48000,3))
        if d['build'] in (0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            d['oem_errors']=d.pop('evf_bypass1')
            d['oem_bits']=d.pop('evf_bypass2')
        pv=d["pool16_status"]
        d.update(pool16_free=pv>>16,quarantine=(pv>>8)&255,status=pv&255)
        return d
    if raw[:4]==b"C2P1":
        if len(raw)!=128:raise ValueError("incomplete progress record")
        v=struct.unpack("<32I",raw)
        if zlib.crc32(raw[:-4])!=v[-1]:raise ValueError("progress CRC mismatch")
        keys="magic build batch point tick edge0 admitted visible mipu retired jpeg closed error mode used high irq96 queued notified stage reason failed_index due witnessed request ack off_done returned evf_updates writer_seen status crc".split()
        return dict(zip(keys,v),crc_ok=True,elapsed_ms=round(((v[4]-v[5])&0xffffffff)/48000,3))

    version = struct.unpack_from("<I",raw,4)[0]
    assert version in (1,2,3,4,5,6,7,8,9,10,11,24,25,26,27,28)
    stride = 64 if version == 1 else 80
    assert len(raw) == HDR_SIZE + FRAMES*stride + 4 + (432 if version>=3 else 0)+{4:416,5:536,6:568,7:600,8:1368,9:1472,10:1680,11:1816,24:1880,25:1944,26:2872,27:3192,28:3448}.get(version,0)
    calc_crc = zlib.crc32(raw[:-4]) & 0xFFFFFFFF
    stored_crc = struct.unpack_from("<I", raw, len(raw) - 4)[0]
    assert calc_crc == stored_crc, f"{path}: CRC mismatch {calc_crc:#x} != {stored_crc:#x}"

    hdr = struct.unpack_from(HDR_FMT, raw, 0)
    (
        magic, version, build, status, frames_target, frames_done,
        pool0_before, pool0_after, pool8_before, pool9_before, pool16_before, jpg_units,
        a_copy_ticks, a_copy_rc, evf_stop_ticks, evf_recfg_ticks,
        pipe_t0_lo, pipe_t0_hi, pipe_t1_lo, pipe_t1_hi,
        sd_t0_lo, sd_t0_hi, sd_t1_lo, sd_t1_hi,
        max_ring_occ, hook_d_rebuilt, hook_d_recfg_ret, err_detail,
        total_jpg_bytes, batch_idx, _rsvd,
    ) = hdr
    assert magic == 0x31423343, f"Bad magic: {magic:#x}"

    pipe_t0 = (pipe_t0_hi << 32) | pipe_t0_lo
    pipe_t1 = (pipe_t1_hi << 32) | pipe_t1_lo
    sd_t0 = (sd_t0_hi << 32) | sd_t0_lo
    sd_t1 = (sd_t1_hi << 32) | sd_t1_lo

    pipe_ms = (pipe_t1 - pipe_t0) * 1000.0 / HZ if pipe_t1 > pipe_t0 else 0.0
    sd_ms = (sd_t1 - sd_t0) * 1000.0 / HZ if sd_t1 > sd_t0 else 0.0

    diag={}
    if version>=5:
        off5=HDR_SIZE+FRAMES*stride+432
        names="point stage reason failed_index error_tick irq_count irq_tick tg_count g0_count contention request_lines request_b request_fine request_mode expected_b expected_fine sent_b adjustment_reason raw_lines raw_b raw_fine due witnessed tg_mask ctrl_mask cycle0 cycle1 period0 period1 ctrl0 ctrl1 queued notified end_mask checkpoint_tick evf_queue sw_queue hw0_busy peer_busy evf_calls evf_wait_ticks evf_reconfigured dropped period_ticks tolerance_ticks edge0 reserved missing_snapshots".split()
        assert len(names)==48
        diag=dict(zip(names,struct.unpack_from("<48I",raw,off5)))
        if build in (0x26122211,0x261220a1,0x261220a2,0x261220a3,0x261220a4,0x261225c1,0x261225d1,0x261225d2,0x261226a1,0x261226b1,0x261226b2,0x261226c1,0x261226c2,0x261226d1,0x261226d2,0x261226e1,0x261226e2,0x261226e3,0x261226f1,0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            v=diag["missing_snapshots"]
            diag.update(missing_snapshots=v&255,evf_valid=(v>>8)&255,evf_peak=(v>>16)&255,evf_remaining=v>>24)
        if build in (0x261220a3,0x261220a4,0x261225c1,0x261225d1,0x261225d2,0x261226a1,0x261226b1,0x261226b2,0x261226c1,0x261226c2,0x261226d1,0x261226d2,0x261226e1,0x261226e2,0x261226e3,0x261226f1,0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            diag["evf_update_success"]=diag.pop("evf_valid")
            diag["evf_observing"]=diag.pop("evf_remaining")
            diag["first_restore_commands_ok"]=diag.pop("evf_reconfigured")
            diag.pop("evf_peak")
        diag["checkpoint"]=["final","capture","encoded","evf_return","saved8","saved16"][diag["point"]]
        diag["failure"]={30:"TG setup",32:"edge drift",37:"future IRQ",40:"extra edge",46:"IRQ count jump",51:"exposure binding",52:"adjacent edge spacing",53:"late confirmation failed",54:"late evidence changed",55:"switch witness failed"}.get(diag["reason"])
        diag["evf_ticks"]=dict(zip(("cfg_enter","cfg_exit","first_update","stop_enter","stop_wait_exit","second_cfg_exit","second_resume_exit","rebuild_end"),struct.unpack_from("<8I",raw,off5+504)))
        if version in (8,9,10,11,24,25,26,27,28):
            diag["checks"]=[]
            for k in range(26):
                route,dt,irq,left,right,bridge,level,reason=struct.unpack_from("<I5iII",raw,off5+536+k*32)
                if level or reason:
                    diag["checks"].append(dict(index=k,route=route,delay_us=dt/48,irq_us=irq/48,
                        prev_end_us=left/48 if level>=2 or reason in (6,7,8,9,10) else None,
                        next_end_us=right/48 if level==3 or reason in (9,10) else None,
                        tg_pair_us=bridge/48 if level>=2 or reason in (6,7,8,9,10) else None,stage=level,rejection=reason))
        if version in (6,7):
            k,delay,*vals,confirmed=struct.unpack_from("<II5iI",raw,off5+536)
            diag["late"]=dict(index=k if k else None,delay_us=delay/48,confirmed=bool(confirmed),
               **dict(zip(("irq1_us","irq2_us","end_before_us","end_same_us","edge_pair_us"),[v/48 for v in vals])))
        if version==7:
            route,a,b,*deltas,ok=struct.unpack_from("<3I4iI",raw,off5+568)
            diag["proof"]=dict(route=route,phase_hits=a,lag_hits=b,g0_residual_us=[v/48 for v in deltas],final_end_checked=bool(ok))
        if diag["reason"] in (32,52,53):
            diag["edge_error_us"]=(((diag["witnessed"]-diag["due"]+2**31)%2**32)-2**31)/48
    if version>=26:
        diag.pop("checks",None)  # these words now hold handoff data
        why={48:"legacy END/ACK",60:"TG OFF missing or failed",61:"OEM policy count",
             62:"STOP count or caller",63:"unconfirmed ACK",64:"invalid OFF/END/STOP order",
             65:"bank or IRQ count",66:"extra frame edge"}
        if diag["reason"] in why:diag["failure"]=why[diag["reason"]]
    rows = []
    prev_end = None
    for i in range(FRAMES):
        off = HDR_SIZE + i * stride
        f = struct.unpack_from(FRAME_FMT, raw, off)
        (
            mipu_t0, mipu_t1, mipu_ticks, mipu_ret,
            jpg_t0, jpg_t1, jpg_ticks, jpg_rc,
            sd_open_ticks, sd_write_ticks, sd_close_ticks, sd_rc,
            jpg_bytes, jpg_crc, ring_slot, ring_occ,
        ) = f
        gap = ((mipu_t0-prev_end)&0xffffffff)/48000 if prev_end is not None and mipu_ticks else 0
        prev_end = mipu_t1
        extra = {}
        if version >= 2:
            profile, first, size, final = struct.unpack_from("<4I",raw,off+64)
            extra = dict(quality=profile&255, feedback_requested=bool(profile&256),
                         attempts=jpg_crc, first_scale=first, first_bytes=size, final_scale=final)
            if build in (0x26122210,0x26122211,0x261220a1,0x261220a2,0x261220a3,0x261220a4,0x261225c1,0x261225d1,0x261225d2,0x261226a1,0x261226b1,0x261226b2,0x261226c1,0x261226c2,0x261226d1,0x261226d2,0x261226e1,0x261226e2,0x261226e3,0x261226f1,0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
                extra.update(guard_checked=bool(profile&512),guard_changed=profile>>16,
                             capacity=10377216-(65536 if i else 0),allocated_units=3 if i else 5)
            if build in (0x26122211,0x261220a1,0x261220a2,0x261220a3,0x261220a4,0x261225c1,0x261225d1,0x261225d2,0x261226a1,0x261226b1,0x261226b2,0x261226c1,0x261226c2,0x261226d1,0x261226d2,0x261226e1,0x261226e2,0x261226e3,0x261226f1,0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
                if not i:extra.update(capacity=7340032,inside_changed=bool(profile&1024))
                extra.update(serial_tail=i>=22)
        if version in (11,24,25,26,27,28):
            off=off5+1680
            if not i:
                fifo_stats=dict(zip(('base0','base1','segment_bytes','high_water','published','closed','held_bytes','quarantine'),struct.unpack_from('<8I',raw,off)))
            extra.pop('allocated_units',None)
            extra.update(window_bytes=5*3459072,output=struct.unpack_from('<I',raw,off+32+4*i)[0])
        if version in (24,25,26,27,28) and not i:
            sus_names=('sustain_magic','frames_admitted','frames_visible','frames_mipu','frames_retired','frames_jpg','frames_sd','ctl_mode','ctl_stop','ctl_error','max_raw_depth','max_yc_depth','max_jpg_depth','rate_switch_gen','tg_target_lines','fifo_wraps')
            sustain_stats=dict(zip(sus_names,struct.unpack_from('<16I',raw,off5+1816)))
        if version>=9:
            flags=struct.unpack_from("<I",raw,off5+1368+4*i)[0]
            names=("raw_A","image_A","meta_A","scratch","aux","template","writer","shutter_bits")
            if version==11:
                names+=("source_raw_A","source_yc_present","source_meta_A","sample_nonzero","compared","matches_32B")
            extra["early"]={k:bool(flags&(1<<j)) for j,k in enumerate(names)} if flags>>31 else None
        if version>=10:
            tg_gap=struct.unpack_from("<I",raw,off5+1472+4*i)[0]
            end_probe=struct.unpack_from("<I",raw,off5+1576+4*i)[0]
            extra.update(tg86_gap_ticks=tg_gap-1 if tg_gap else None,poststop_end_probe=end_probe or None)
        if version>=3:
            pos=HDR_SIZE+FRAMES*stride+i*4
            edge=struct.unpack_from("<I",raw,pos+208)[0]
            done=struct.unpack_from("<I",raw,pos+312)[0]
            extra.update(edge_tick=edge,frame_end_tick=done,active_ms=round(((done-edge)&0xffffffff)/48000,5) if done else None)
            start=struct.unpack_from("<I",raw,pos)[0]
            end=struct.unpack_from("<I",raw,pos+104)[0]
            if i<frames_done or start or end:
                extra.update(write_start_ms=round(((start-pipe_t0_lo)&0xffffffff)/48000,4),
                             write_end_ms=round(((end-pipe_t0_lo)&0xffffffff)/48000,4),
                             publish_delay_ms=round(((start-jpg_t1)&0xffffffff)/48000,4))
        if version==4:
            before,after,wait,last=struct.unpack_from("<4I",raw,HDR_SIZE+FRAMES*stride+432+16*i)
            extra.update(busy_pre=before,busy_post=after&255,ordered_ack=bool(after&512),prestart_refusal=bool(after&256),wait_ms=wait/48000,busy_final=last)
        if version>=5:
            notify,launch,busy=(struct.unpack_from("<I",raw,off5+192+104*k+i*4)[0] for k in range(3))
            extra.update(notification=notify,launch_return=launch,busy_flags=busy&15,
                         peer_sleeps=(busy>>4)&0x7ffffff,peer_timeout=bool(busy>>31))
        rows.append({
            **extra,
            "mipu_gap_ms":round(gap,4),
            "frame": i,
            "ring_slot": ring_slot,
            "ring_occ": ring_occ,
            "mipu_ms": round(mipu_ticks * 1000.0 / HZ, 3),
            "mipu_ret": mipu_ret,
            "jpg_ms": round(jpg_ticks * 1000.0 / HZ, 3),
            "jpg_rc": jpg_rc,
            "jpg_bytes": jpg_bytes,
            "sd_open_ms": round(sd_open_ticks * 1000.0 / HZ, 3),
            "sd_write_ms": round(sd_write_ticks * 1000.0 / HZ, 3),
            "sd_close_ms": round(sd_close_ticks * 1000.0 / HZ, 3),
            "sd_rc": sd_rc,
        })

    good = [r for r in rows if r["jpg_bytes"] and not r["jpg_rc"]]
    metrics = dict(mipu_intercall_ms=round(sum(r["mipu_gap_ms"] for r in rows),3))
    if version>=2:
        warm=[r for r in good if r["feedback_requested"]]
        metrics.update(attempts_hist=dict(Counter(r["attempts"] for r in good)),
                       feedback_frames=len(warm),
                       feedback_single=sum(r["attempts"]==1 for r in warm),
                       feedback_median_ms=median(r["jpg_ms"] for r in warm) if warm else None)
    if version in (11,24,25,26,27,28):metrics["fifo"]=fifo_stats
    if version in (26,27,28):
        cap={26:60,27:80,28:96,29:104}[version]
        vals=struct.unpack_from(f"<{8+4*cap}I",raw,off5+1880)
        proof=dict(zip("stop_request stop_ack g0_ok cleanup_ok jpeg_at_stop sd_at_stop first_sd last_sd".split(),vals))
        ticks,ends,sizes,closes=[vals[i:i+cap] for i in range(8,len(vals),cap)]
        n=sustain_stats["frames_admitted"]
        assert n<=cap
        def elapsed(x,y): return (x-y)&0xffffffff
        if n>1:
            span=elapsed(ticks[n-1],ticks[0])
            proof["fps"]=round((n-1)*HZ/span,6) if span else None
            proof["max_phase_error_ticks"]=max(abs(elapsed(ticks[i],ticks[0])-(i*7348*980+1)//3) for i in range(n))
        if frames_done:
            proof["first_sd_ms"]=round(elapsed(proof["first_sd"],ticks[0])/48000,3)
            proof["last_close_ms"]=round(elapsed(proof["last_sd"],ticks[0])/48000,3)
        proof["frames"]=[dict(index=i,edge=ticks[i],end=ends[i],size=sizes[i],close=closes[i]) for i in range(n)]
        if build in (0x261226c2,0x261226d1,0x261226d2,0x261226e1,0x261226e2,0x261226e3,0x261226f1,0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            a,b,rc=struct.unpack_from("<3I",raw,off5+536)
            proof["off_path"]=dict(release=a,after_off=b,off_rc=rc if b else None)
        if build in (0x261226d1,0x261226d2,0x261226e1,0x261226e2,0x261226e3,0x261226f1,0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            z=struct.unpack_from("<24I",raw,off5+536)
            def ms(t):return round(elapsed(t,ticks[0])/48000,3) if t else None
            proof["handoff"]=dict(oem_release_ms=ms(z[3]),processed=z[4],closed=z[5],
                oem_m_done_ms=ms(z[8]),first_update_ms=ms(z[9]),first_q1_ms=ms(z[10]),
                q1_jobs=z[11],updates=z[12],writer_seen=z[13],conflict=z[14],pool_free=z[16:20])
            if version>=27: proof["handoff"]["last_jpeg_ms"]=ms(z[20])
            if version==28:
                extra=struct.unpack_from("<4I",raw,off5+536+128)
                if build in (0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):proof["bank_snapshot"]=dict(zip(["early_evf","q0_busy","q1_busy","pair"],extra))
                else:proof["last_extension"]=dict(zip(["admitted","retired","closed","held_bytes"],extra))
        if build in (0x261226f1,0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            v=struct.unpack_from("<11I",raw,off5+536+5*32)
            proof['recovery']=dict(zip("published before status detail result rescued finish held oem80 oem7c original_status".split(),v))
            proof['recovery']['meaning']=['not needed','drained','storage blocked','ownership','no writer','conflict','bad JPEG','write failed','no OFF','not joined'][v[4]]
            if build in (0x261226f2,0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
                lo,hi,retired=struct.unpack_from("<3I",raw,off5+536+7*32)
                proof["recovery"]["skipped"]=[i for i in range(n) if (((retired if build in (0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867) else 0)<<64)|(hi<<32)|lo)&(1<<i)]
                proof["recovery"]["retired_prefix"]=fifo_stats["closed"]
            if build in (0x261226f3,0x261227a1,0x261227a2,0x261227a3,0x261227b1,0x261227c2,0x261227d3,0x261227e4,0x261227f5,0x261227f6,0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
                proof["last_foreground_sd_ms"]=ms(struct.unpack_from("<I",raw,off5+536+7*32+12)[0])
        if build in (0x26122847,0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            names="off policy request policy_count generation request_count caller deferred mask_before mask_after ack_raw m_enter m_rc writer_rc writer_tick errors first_caller error_tick bits pending dispatcher aux phase template_tick".split()
            native=dict(zip(names,struct.unpack_from("<24I",raw,off5+536+8*32)))
            if n:
                last=ticks[n-1]
                native["relative_to_last_ms"]={k:round((((t-last+2**31)%2**32)-2**31)/48000,6) if t else None
                    for k,t in dict(off=native["off"],end=ends[n-1],policy=native["policy"],request=native["request"],ack=proof["stop_ack"]).items()}
                native["ordered"]=bool(proof["g0_ok"] and native["request_count"]==1 and
                    native["policy_count"]==1 and native["generation"]==n and native["deferred"]==n-1 and
                    native["caller"]==0x100b3ea7 and native["request"]==proof["stop_request"] and
                    0<elapsed(native["off"],last)<elapsed(ends[n-1],last)<=elapsed(native["policy"],last)<=
                    elapsed(native["request"],last)<elapsed(proof["stop_ack"],last)<2400347)
            proof["native"]=native
            display={}
            for i,name in enumerate(('capture','drain','stock')):
                metrics8=struct.unpack_from("<8I",raw,off5+536+(11+i)*32)
                disp=dict(zip("gpu_calls icon_calls last_ui_flags overlay720 photo_context first_tick last_tick image_surface".split(),metrics8))
                if disp['photo_context']>1:
                    disp["span_ms"]=round(elapsed(disp['last_tick'],disp['first_tick'])/48000,3)
                display[name]=disp
            proof['display']=display
        if build in (0x26122850,0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            w=dict(zip("staged confirmed rejected pending cause index late_limit pre_limit".split(),struct.unpack_from("<8I",raw,off5+536+14*32)))
            w['events']=[]
            for no in range(max(0,w['staged']-8),w['staged']):
                m=dict(zip("index due edge pre irq prior_end end verdict".split(),struct.unpack_from("<8I",raw,off5+536+(15+(no&7))*32)))
                m['edge_us']=(((m['edge']-m['due']+2**31)%2**32)-2**31)/48
                w['events'].append(m)
            proof['witness']=w
            proof['terminal']=dict(zip("index edge irq end queued notified rejected off_return".split(),struct.unpack_from("<8I",raw,off5+536+23*32)))
            if diag.get("reason")==67:diag["failure"]="late TG87 not corroborated by END"
        if build in (0x26122851,0x26122852,0x26122853,0x26122854,0x26122855,0x26122856,0x26122857,0x26122858,0x26122859,0x26122860,0x26122862,0x26122863,0x26122864,0x26122865,0x26122866,0x26122867,0x26122868,0x26122869,0x2612286a,0x2612286b,0x2612286c,0x2612286d,0x2612286e,0x2612286f,0x26122871,0x26122872,0x26122873,0x26122874,0x26122876,0x26122877,0x26122878,0x26122879,0x2612287a,0x2612287b,0x2612287c,0x2612287d,0x2612287e,0x26123090):
            proof["bridge"]=dict(zip("release_return release_count cfg_tick wait_enter wait_exit wait_rc resume_enter resume_exit resume_rc stock_updates first_tail q1_done cut_tick late_fallback q0_last gate".split(),struct.unpack_from("<16I",raw,off5+536+24*32)))
        metrics["burst"]=proof
    if version == 25:
        keys="trace_count trace_overflow start finish sensor_rc tg_rc sent_b step lines0 lines1 ctrl0 ctrl1 edge59 edge60 edge61 edge62".split()
        probe=dict(zip(keys,struct.unpack_from("<16I",raw,off5+1880)))
        for i in range(59,62):
            a,b=probe[f"edge{i}"],probe[f"edge{i+1}"]
            if a and b: probe[f"interval_{i}_ms"]=round(((b-a)&0xffffffff)/48000,6)
        metrics["switch_probe"]=probe
    if version in (24,25,26,27,28):metrics["sustain"]=sustain_stats
    if diag:metrics["diagnostics"]=diag
    if version in (26,27,28) and status==3:
        metrics["edge_fps"]=proof.get("fps")
    elif version>=3 and status==3 and rows[-1].get("frame_end_tick"):
        first=rows[0]["edge_tick"]
        last=rows[-1]["frame_end_tick"]
        span=(rows[-1]["edge_tick"]-first)&0xffffffff
        assert span and all(0<r["active_ms"]<(51 if version>=9 else 34) for r in rows)
        metrics["edge_fps"]=round(25*48_000_000/span,5)
        metrics["end_to_pipe_ms"]=round(((pipe_t0_lo-last)&0xffffffff)/48000,4)
        stamps=struct.unpack_from("<4I",raw,HDR_SIZE+FRAMES*stride+416)
        metrics["ms_after_end"]={k:round(((t-last)&0xffffffff)/48000,4) if t else None for k,t in zip(("template_ready","writer_observed","idle_ready","evf_return"),stamps)}
        metrics["edge_to_last_write_ms"]=round(((sd_t1_lo-first)&0xffffffff)/48000,3)
    if pipe_t1>pipe_t0 and sd_t1>sd_t0:
        metrics.update(overlap_ms=round(max(0,min(pipe_t1,sd_t1)-max(pipe_t0,sd_t0))/48000,3),
                       combined_ms=round((max(pipe_t1,sd_t1)-min(pipe_t0,sd_t0))/48000,3))
    return {
        **metrics,
        "file": str(path),
        "crc_ok": True,
        "crc": hex(stored_crc),
        "version": version,
        "build": hex(build),
        "status": status,
        "batch_idx": batch_idx,
        "frames_target": frames_target,
        "frames_done": frames_done,
        "pools": {
            "pool0_before": pool0_before,
            "pool0_after": pool0_after,
            "pool8_before": pool8_before,
            "pool9_before": pool9_before,
            "pool16_before": pool16_before,
            "jpg_units": jpg_units,
        },
        "a_copy_ms": round(a_copy_ticks * 1000.0 / HZ, 3),
        "a_copy_rc": a_copy_rc,
        "evf_stop_ms": round(evf_stop_ticks * 1000.0 / HZ, 3),
        "evf_recfg_ms": round(evf_recfg_ticks * 1000.0 / HZ, 3),
        "pipe_wall_ms": round(pipe_ms, 3),
        "pipe_fps": round((frames_done if version in (26,27,28) else len(good)) * 1000.0 / pipe_ms, 2) if pipe_ms > 0 else 0.0,
        "sd_wall_ms": round(sd_ms, 3),
        "sd_mb_s": round((total_jpg_bytes / 1e6) / (sd_ms / 1000.0), 2) if sd_ms > 0 else 0.0,
        "total_jpg_bytes": total_jpg_bytes,
        "early_isp_tpl": bool(_rsvd & 0x0200),
        "hook_mipu_tpl": bool(_rsvd & 0x0100),
        "early_isp_fallback_rc": (_rsvd >> 12) & 0xf,
        "rsvd": hex(_rsvd),
        "max_ring_occ": max_ring_occ,
        "hook_d_rebuilt": hook_d_rebuilt,
        "hook_d_recfg_ret": hex(hook_d_recfg_ret),
        "err_detail": hex(err_detail),
        "frames": rows,
    }


if __name__ == "__main__":
    p = Path(sys.argv[1])
    out = decode_file(p)
    out_json = p.with_suffix(".decoded.json")
    out_json.write_text(json.dumps(out, indent=2), encoding="utf-8")
    print(json.dumps({k: v for k, v in out.items() if k != "frames"}, indent=2))



