"""Validate the 4594 buffer map; optionally emit one CSV row per RAW allocation."""
import argparse
import csv
import json
from pathlib import Path
import sys

DATA = Path(__file__).resolve().parents[1] / "data"


def load(name):
    return json.loads((DATA / name).read_text(encoding="utf-8"))


def check():
    d = load("buffers-4594.json")
    m = load("c30-v11.json")
    assert d["build"] == m["build"] == "0x20261240" and m["stock"] == 4594
    assert d["clock_hz"] == m["clock_hz"] == 48_000_000
    slots, frames = d["leases"], m["frames"]
    assert len(slots) == m["lease_count"] == 21 and len(frames) == 20
    assert len({r["handle"] for r in slots}) == 21
    assert len(d["queue"]) == len(d["defer_ticks"]) == m["deferred_stops"] == 19
    ranges, rows = [], []
    origin = frames[0]["tick"]
    for i, slot in enumerate(slots):
        addr = int(slot["backing"], 16)
        end = addr + slot["allocation_bytes"]
        assert slot["index"] == i and slot["frame"] == (chr(65+i) if i < 20 else "A_copy")
        assert addr % 64 == 0 and end - addr == 31_343_616
        assert slot["width"] * 3 == 2 * slot["stride"] == 16800
        assert slot["height"] * slot["stride"] == slot["extent"] == 31_315_200
        assert all(end <= lo or addr >= hi for lo, hi in ranges)
        ranges.append((addr, end))
        row = dict(frame=slot["frame"], handle=slot["handle"], backing=slot["backing"],
                   end_exclusive=hex(end), payload_B=slot["extent"], slot_B=end-addr)
        rows.append(row)
        if i == 20:
            continue
        f = frames[i]
        assert f["frame"] == slot["frame"] and f["tick"] < f["notify"] < f["end"]
        assert abs(f["tick"] - origin - i * 1_600_013) <= 480
        row["edge_ms"] = round((f["tick"] - origin) / 48000, 6)
        if not i:
            continue
        q, stop = d["queue"][i-1], d["defer_ticks"][i-1]
        prev = frames[i-1]
        assert all(q[k] == slot[k] for k in ("index", "frame", "handle", "backing"))
        assert q["cpu_store_operands"] == [slot["backing"], "0x0", "0x0", "0x0"]
        assert q["return_code"] == 1 and prev["notify"] <= q["begin_tick"] < q["end_tick"]
        assert q["end_tick"] < prev["end"] < stop < f["tick"]
        assert q["end_tick"] < origin + i * 1_600_013 - 480
        row["submit_us"] = round((q["end_tick"] - q["begin_tick"]) / 48, 3)
        row["lead_before_previous_stop_ms"] = round((stop - q["end_tick"]) / 48000, 6)
    assert frames[-1]["end"] < m["stop_tick"] < m["ack"]
    assert m["ack"] < m["events"]["raw_snapshot"] < m["events"]["raw_pool_return"]
    j = d["jpeg"]
    base, y, dst = (int(j[k], 16) for k in ("base", "y", "dst"))
    plane, guard, capacity = 5568 * 128, 4096, 1 << 20
    assert j["raw"] == slots[1]["backing"] and y == base + guard
    assert dst == y + 2*plane + guard and dst + capacity + guard <= base + j["span"]
    assert all(base + j["span"] <= lo or base >= hi for lo, hi in ranges)
    p = m["probe"]
    assert j["result_words"] == [0, p["scale"], p["bytes"], 1, p["scale"], p["bytes"]]
    assert 600 <= p["bytes"] < capacity and not p["guard_bits"] and p["source_unchanged"]
    return rows


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Assertions must be enabled")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--csv", action="store_true")
    args = parser.parse_args()
    rows = check()
    if args.csv:
        writer = csv.DictWriter(sys.stdout, fieldnames=list(rows[1]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    else:
        print(f'{len(rows)} disjoint RAW allocations: {sum(r["slot_B"] for r in rows):,} B')
        for field in ("submit_us", "lead_before_previous_stop_ms"):
            values = [r[field] for r in rows if field in r]
            print(f"{field}: {min(values)} .. {max(values)}")
        print("JPEG single stripe: workspace and result cross-check passed")
