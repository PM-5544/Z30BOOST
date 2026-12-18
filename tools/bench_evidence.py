"""Recompute C30 v11.2, H+ and JPEG Bench series from public measurements."""
import json
from pathlib import Path
from statistics import mean, median

DATA = Path(__file__).resolve().parents[1] / "data"


def read(name):
    return json.loads((DATA / (name + ".json")).read_text(encoding="utf8"))


def ms(end, begin):
    return ((end - begin) & 0xffffffff) / 48000


def window(jobs, start):
    intervals = [(ms(j["begin"], start), ms(j["end"], start)) for j in jobs]
    assert all(0 <= a < b < 10000 for a, b in intervals)
    for lane in (0, 1):
        chain = [x for x, job in zip(intervals, jobs) if job["lane"] == lane]
        assert all(a[1] <= b[0] for a, b in zip(chain, chain[1:]))
    return max(b for a, b in intervals)


def fronts():
    cap = read("c30-v112")
    frames, t = cap["frames"], cap["timeline"]
    assert len(frames) == 20 and cap["lossless"] and not cap["trace"]["dropped"]
    assert sum(f["bytes"] for f in frames) == cap["bytes"] == 787509760
    for i, f in enumerate(frames):
        bits = f["green_DN"]
        assert len(bits) == 3 and all(len(row) == 16 for row in bits)
        for level in range(40, 101, 10):
            assert {sum((v < level) << (15-k) for k, v in enumerate(row)) for row in bits} == {4960 + 4*i}
        assert abs(t["boundaries"][i] - (f["tick"]-frames[0]["tick"])/48000) < 1e-6
    stamp = t["stamps"]
    assert t["boundaries"][-1] < t["ends"][-1] <= stamp["stop"] < stamp["ack"]
    assert not any(t["phases"][k] for k in ("press to A", "A to T", "drain"))
    aux, photo = t["jobs"]
    assert stamp["ack"] < aux["config_ms"] < stamp["raw_postproc"] < stamp["raw_snapshot"] < photo["start_ms"]
    assert [len(x["irq_ms"]) for x in (aux, photo)] == [3, 14]
    assert photo["matched_backing_frame"] == "A" and photo["close_tail_ms"] < stamp["raw_pool_return"]
    h = read("hplus-wbq1")
    assert h["health"]["full"] and h["health"]["irq_full"] and h["health"]["contention"]
    times = h["relative_s"]
    assert len(times) == len(h["file_bytes"]) == 225 and times[108:110] == [9.74, 10.05]
    assert len(h["write_intervals_ms"]) == 36 and len(h["aux_busy_gap_ms"]) == 73
    assert len(h["mipu1_irq_ms"]) == 59 and len(h["iip_ms"]) == 57
    assert round(median(x[-1] for x in h["mipu1_irq_ms"]), 3) == 104.333
    assert round(median(x[0] for x in h["iip_ms"]), 3) == 101.146
    assert sum(x >= 90 for x in h["iip_overlap_ms"]) == 53
    rate = sum(h["file_bytes"][1:37]) / sum(h["write_intervals_ms"]) / 1000
    assert round(rate, 2) == 36.52
    print(f"C30 4820: {19000/t['boundaries'][-1]:.6f} fps, 20 optical states; "
          f"H+ segments {108/times[108]:.3f} / {115/(times[-1]-times[109]):.3f} fps; prefix {rate:.2f} MB/s")


def verify_jobs(d, version):
    jobs = d["jobs"]
    assert d["clock_hz"] == 48000000 and d["version"] == f"1.{version}"
    assert d["geometry"] == [5568, 3712 if version else 128]
    pattern = ["01010101", "00110101", "001100000001000100"][version]
    scenes = "ABBAABBA" if version < 2 else "ABBAABBAABABBABAAB"
    assert len(pattern) == len(jobs) == len(scenes)
    for i, j in enumerate(jobs):
        assert j["index"] == i and j["lane"] == int(pattern[i]) and j["sample"] == scenes[i]
        assert j["guard"] == j["rc"] == 0 and j["bytes"] == j["history"][-1][1]
        assert 1 <= len(j["history"]) <= 10 and j["bytes"] > 600
        if not version:
            assert j["history"] == [[32768, j["bytes"]]]
        else:
            assert 4127628 <= j["bytes"] <= 6711180
            for _, size in j["history"][:-1]:
                assert size < 4127628 or size > 6711180
        if version == 2:
            seed = j["history_from"]
            assert len(j["history"]) == (1 if 4 <= i < 16 else 2)
            if i < 4:
                assert seed is None
            else:
                assert 0 <= seed < 4 and jobs[seed]["lane"] == j["lane"]
                assert (jobs[seed]["sample"] == j["sample"]) == (i < 16)
                assert j["history"][0][0] == (16937 if scenes[seed] == "A" else 9445)
            if j["saved"] is not None:
                q = d["quality"][f"W6J{j['saved']}.JPG"]
                assert (q["scale"], q["bytes"], q["sample"]) == (*j["history"][-1], j["sample"])
    return jobs


def main():
    if not __debug__:
        raise SystemExit("Assertions required; disable -O")
    fronts()
    for v in range(3):
        d = read(f"bench-v1{v}")
        jobs = verify_jobs(d, v)
        if v < 2:
            a = sum(ms(j["end"], j["begin"]) for j in (jobs[0], jobs[2])) if v == 0 else window(jobs[:2], jobs[0]["begin"])
            pairs = [window(jobs[4+2*i:6+2*i], p) for i, p in enumerate(d["post_ticks"])]
            assert all(w > a for w in pairs)
            print(f"Bench 1.{v}: primary {'sum' if not v else 'wall'} {a:.3f} ms; 1+1 {pairs[0]:.3f} / {pairs[1]:.3f} ms")
    windows = [window(jobs[i:k], start) for (i, k), start in
               zip([(0, 2), (2, 4), (4, 8), (8, 12), (12, 16), (16, 18)], d["group_start"])]
    assert len(windows) == 6 and d["group_start"][3:5] == d["post_ticks"]
    assert sum(len(j["history"]) for j in jobs) == 24
    assert [round(w, 3) for w in windows] == [207.251, 563.495, 207.766, 155.643, 155.799, 207.324]
    check = sum(d["initial_crc_ticks"] + d["audit_ticks"]) + sum(j["crc_ticks"] for j in jobs)
    assert round(check/d["elapsed_ticks"]*100, 2) == 91.79
    print(f"Bench 1.2: 18 jobs / 24 attempts; four main {4000/windows[2]:.3f} fps; "
          f"3+1 {8000/sum(windows[3:5]):.3f} fps; verification {check/48e6:.3f} s")


if __name__ == "__main__":
    main()
