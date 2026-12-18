"""Recompute published metrics without camera files, firmware or external packages."""
import json
from math import isclose
from pathlib import Path
from statistics import mean, median
from bench_evidence import main as bench_checks
from c30_timing import split, elapsed

ROOT = Path(__file__).resolve().parents[1]
PIXELS = 5600 * 3728
RAW = PIXELS * 3 // 2


def read(name):
    return json.loads((ROOT / "data" / f"{name}.json").read_text(encoding="utf-8"))


def twenty():
    c = read("c30-v11")
    frames, hz = c["frames"], c["clock_hz"]
    assert c["build"]=="0x20261240" and c["lossless"] and not c["dropped"]
    assert [c[k] for k in ("task","tg","g0")] == [565,506,244]
    assert hz==48_000_000 and c["lease_count"]==21 and c["deferred_stops"]==19
    assert "".join(f["frame"] for f in frames)=="ABCDEFGHIJKLMNOPQRST"
    ticks = [f["tick"] for f in frames]
    assert all(abs(b-a-1600013)<=480 for a,b in zip(ticks,ticks[1:]))
    assert c["source_A_equal"] and c["raw_checked"]==20*PIXELS and c["rows_checked"]==20*3728
    assert c["bytes"]==sum(f["bytes"] for f in frames)==792750592
    for i,(f,stop) in enumerate(zip(frames,ticks[1:]+[c["stop_tick"]])):
        assert f["tick"]<f["notify"]<f["end"]<=stop
        assert f["bytes"]==f["prefix_bytes"]+RAW and f["prefix_bytes"]%512==0
        assert not f["flagged_rows"] and not f["clipped"] and 1085<=f["peak"]<=1275
        assert len(f["green_DN"])==3 and all(len(row)==16 for row in f["green_DN"])
        codes = {int("".join("1" if x<th else "0" for x in row),2)
                 for row in f["green_DN"] for th in (80,120,160,200,240)}
        assert codes=={f["code"]} and f["code"]==f["display_frame"]+1==7021+2*i
        assert abs(f["display_ms"]-frames[0]["display_ms"]-(ticks[i]-ticks[0])/48000)<2
    e = c["events"]
    assert e["group0_cpu_start_request"]<e["still_exposure_plan"]<e["shutter_packet_pre_send"]<ticks[0]
    assert c["stop_tick"]<c["ack"]<e["raw_snapshot"]-c["copy_ticks"]<e["raw_snapshot"]
    assert e["raw_snapshot"]<e["raw_pool_return"]<e["dcf_writer_return"]<frames[0]["start"]
    p = c["exposure"]["plan"]
    assert p["source_lines"]-2*p["source_b8"]==p["applied_lines"]-2*p["applied_b8"]==178
    assert p["fine_bc"]==4140 and c["exposure"]["packet"]["request_b8"]==p["applied_b8"]==2360
    rows = list(split(frames))
    total = sum(map(sum,rows))
    assert total==frames[-1]["start"]-frames[0]["start"]+elapsed(frames[-1]["start"],frames[-1]["low32"][-1])
    assert total/hz==c["save_s"] and not c["checkpoint_failure_mask"]
    probe = c["probe"]
    assert probe["source_unchanged"] and probe["guard_bits"]==probe["service_rc"]==0
    assert probe["bytes"]==172960 and probe["status"]==72 and probe["scale"]==32768
    assert elapsed(*probe["low32"][3:5])==94494
    host = read("preview-host")["frames"]
    assert len(host)==19
    for x,y in zip(host,frames[1:]):
        assert x["frame"]==y["frame"] and x["offset"]==210264
        assert all(x[k]>0 for k in ("thumb_ns","small_ns","medium_ns","main_ns","write_ns","sync_ns"))
    print(f'4594: {19*hz/(ticks[-1]-ticks[0]):.5f} fps; export {total/hz:.6f} s; '
          f'main preview {sum(x[2] for x in rows)/total:.2%}; '
          f'host RGB thumbnail median {median(x["thumb_ns"] for x in host)/1e6:.4f} ms')

    m = read("c30-v111")
    v, cases, cost = m["validation"], m["cases"], m["cost"]
    assert not m["physical_v111"] and not m["full_qemu_exfat"]
    assert v["pixels"]==20*PIXELS and v["mismatch"]==0 and v["band"]["real_band_exact_on_substitution"]
    assert v["old"]==c["bytes"] and v["total"]==sum(x["file_bytes"] for x in v["frames"])
    assert len(v["frames"])==v["windows"]==20 and len(m["band_bytes"])==19
    for i,(x,y) in enumerate(zip(v["frames"],frames)):
        assert x["frame"]==y["frame"] and x["old_bytes"]==y["bytes"] and x["raw_mismatch"]==0
        assert x["previous_main"]==y["preview_bytes"]
        if i:
            bands = m["band_bytes"][i-1]
            assert len(bands)==29 and 600<=min(bands)<=max(bands)<2**20
            # 29 independent headers and tails -> one header, DRI, 28 RST, EOI.
            assert x["restarts"]==28 and x["main_bytes"]==sum(bands)-29*(589+2)+589+6+28*2+2
        else:
            assert x["main_bytes"]==x["previous_main"]
    assert cases["ok"]==cases["collision"]==dict(status=72,done=20,submitted=551,joined=551,hw_rc=0)
    for key in ("timeout","guard","source","bad_output","header","stale"):
        result = cases[key]
        assert [result[k] for k in ("done","submitted","joined","status")]==[1,3,2,71]
    assert cases["no_pool"]["submitted"]==0 and cases["no_pool"]["done"]==20
    assert cases["corrupt"]["done"]==19 and cases["lost"]["count"]==cases["missing"]["count"]==0
    assert cost["all_29_YC_and_joined_JPEG_exact"] and isclose(1-cost["striped"]/cost["old"],cost["fraction_saved"])
    assert v["old"]-v["total"]==v["saved"]
    print(f'v11.1 model: {v["saved"]/v["old"]:.2%} fewer bytes; '
          f'B main instruction estimate down {cost["fraction_saved"]:.2%}')


def capture():
    c = read("c30")
    hz = c["clock_hz"]
    assert hz == 48_000_000 and len(c["v10"]) == 2
    for log in c["v10"] + c["logs"]:
        edges = log["ticks"]
        assert len(edges) == 5 and all(abs(b - a - 1600013) <= 480 for a, b in zip(edges, edges[1:]))
        assert isclose(4 * hz / (edges[-1] - edges[0]), log["mean_fps"])
    for old in c["v10"]:
        assert old["A_samples_different"] == 0 and len(old["frames"]) == 5
        for frame in old["frames"]:
            assert frame["previews"][0] == [768, 512] and frame["LibRaw_vs_TIFF_mismatch"] == 0
    assert len(c["windows_v101_replay"]) == 10
    assert all(r["Preview"] == "5568x3712" for r in c["windows_v101_replay"])
    pair = c["v101_pair"]
    assert pair["F5A_vs_DSC4589_different_samples"] == 0
    assert round(pair["samples"][1]["patch_delta_EV"], 2) == 4.51
    lost, old, new = c["logs"]
    assert [(r["stock"], r["files"]) for r in c["logs"]] == [(4590, 0), (4592, 5), (4593, 5)]
    assert lost["trace_health"]["dropped"] == lost["trace_health"]["contention"] == 1
    assert old["trace_health"]["lossless"] and new["trace_health"]["lossless"]
    assert [(r["menu_status"], r["attempted_encoder_allocation"])
            for r in c["error_replay"]["cases"]] == [(24, False), (23, True)]
    assert len(new["ends"]) == 5
    assert all(a < e < b for a, e, b in zip(new["ticks"], new["ends"], new["ticks"][1:] + [new["ack"]]))
    ex = new["exposure"]
    plan, packet = ex["plan"], ex["packet"]
    assert plan["source_lines"] - 2 * plan["source_b8"] == 178
    assert plan["applied_lines"] - 2 * plan["applied_b8"] == 178
    assert packet["matched_once"] and packet["formatted_b8"] == plan["applied_b8"] == 2360
    assert packet["fine_bc"] == plan["fine_bc"] == 4140
    photos, frames = c["photos"][-5:], c["frames"]
    assert [p["code"] for p in photos] == [6076, 6078, 6080, 6082, 6084]
    assert c["stock_4593_vs_A_changed"] == 0 and len(frames) == 5
    for p, f in zip(photos, frames):
        assert p["file"] == f["file"] and p["clipped"] == 0
        assert f["raw_pixels"] == PIXELS and f["LibRaw_vs_TIFF_mismatch"] == 0
        assert f["raw_bytes"] == RAW == f["bytes"] - f["raw_offset"]
        assert f["compression"] == 1 and f["previews"][0] == [5568, 3712]
    assert sum(f["bytes"] for f in frames) == c["file_bytes"] == 193702144
    scan = read("exposure")
    assert len(scan["sweep"]) == 22 and len(scan["seeds"]) == 4
    for row in scan["sweep"]:
        a, b, fine = row["standard"]
        x, y, correction = row["fixed"]
        assert x == 4898 and x - 2*y == a - 2*b and correction == fine
    assert len(read("faults")["cases"]) == 29
    print(f'C30: {new["mean_fps"]:.5f} fps over 4 intervals; {PIXELS*5:,} samples; 178 lines')


def bayer():
    strips, budget = read("strips"), read("budget")
    frames = strips["frames"]
    assert len(frames) == 20 and len(budget["groups"]) == 4
    savings = []
    for i, group in enumerate(budget["groups"]):
        batch = frames[5*i:5*i+5]
        a = batch[0]
        assert a["match"] and a["unequal_samples"] == 0 and a["strip_bytes"] == a["bytes_ceil"]
        assert all(r["source"] == "offline" for r in batch[1:])
        assert all(r["bytes_ceil"] == (r["bits"] + 7)//8 for r in batch)
        total = sum(r["bytes_ceil"] for r in batch)
        assert total == group["packed_five"] and group["saved"] == 5*RAW - total
        savings.append(1 - total/(5*RAW))
        assert isclose(savings[-1], group["saved_fraction"])
    archive = [size for w, h, bits, comp, size in budget["headers"]
               if (w, h, bits, comp) == (5600, 3728, 12, 34713)]
    assert len(archive) == 93 and median(archive) == 29952636
    print(f'RAW12: {min(savings):.2%} to {max(savings):.2%} modeled savings; '
          f'historical median {1-median(archive)/RAW:.2%}')


def pipeline():
    rows = read("jpeg-body")["rows"]
    labels = read("feedback")["rows"]
    assert len(rows) == len(labels) == 84
    ready = [0.0, 0.0]
    pending, delays, counts, retry = [], [], [], []
    for i, (r, label) in enumerate(zip(rows, labels)):
        assert r["owner"] == label["owner"] == i+1
        assert r["EOI_end"] == r["DQT"] - 2 + r["main"]
        assert r["main_ms"] == label["main_ms"]
        if label["group"] == "retry_candidate":
            retry.append(r["owner"])
        now = i * 1000 / 30
        lane = ready.index(min(ready))
        start = max(now, ready[lane])
        ready[lane] = start + r["main_ms"]
        pending = [end for end in pending if end > now] + [ready[lane]]
        counts.append(len(pending))
        delays.append(start - now)
    assert retry == [4, 14, 16, 30, 41, 74, 80, 83]
    assert max(counts) == 4 and counts.index(4)+1 == 19 and round(max(delays), 2) == 71.57
    waits = read("vpu-body")["rows"]
    assert len(waits) == 13 and round(median(x["wait"] for x in waits), 3) == 106.047
    rate = 2000/mean(r["main_ms"] for r in rows)
    traffic = (2*RAW + 8*5568*3712 + mean(r["main"] for r in rows))*30/1e9
    assert round(rate, 2) == 30.25 and round(traffic, 3) == 7.001
    print(f'WB011 equal-lane counterfactual: {rate:.2f} fps ideal; peak {max(counts)} inputs; full bridge {traffic:.3f} GB/s')


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O; checks require assertions.")
    capture()
    twenty()
    bayer()
    pipeline()
    bench_checks()
