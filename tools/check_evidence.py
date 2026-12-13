"""Recompute published metrics without camera files, firmware or external packages."""
import json
from math import isclose
from pathlib import Path
from statistics import mean, median

ROOT = Path(__file__).resolve().parents[1]
PIXELS = 5600 * 3728
RAW = PIXELS * 3 // 2


def read(name):
    return json.loads((ROOT / "data" / f"{name}.json").read_text(encoding="utf-8"))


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
    print(f'JPEG model: {rate:.2f} fps ideal; peak {max(counts)} inputs; full bridge {traffic:.3f} GB/s')


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O; checks require assertions.")
    capture()
    bayer()
    pipeline()
