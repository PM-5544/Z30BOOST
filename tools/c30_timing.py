"""Reconstruct the v11.0 export timeline in ticks and print milliseconds."""
import json
from pathlib import Path

DATA = Path(__file__).resolve().parents[1] / "data"
STAGES = ("prepare", "prefix", "main", "pack1", "write_other", "pack2", "verify_other", "gap")


def elapsed(start, end):
    return (end-start) & 0xffffffff


def split(frames):
    for i, f in enumerate(frames):
        start = f["start"]
        head, main, built, written, verified = f["low32"]
        p, q = f["pack_ticks"]
        assert (main is None) == (i == 0)
        if main is None:  # A reuses the DCF previews
            main = built
        end = start + elapsed(start, verified)
        gap = frames[i+1]["start"]-end if i+1 < len(frames) else 0
        row = (elapsed(start, head), elapsed(head, main), elapsed(main, built),
               p, elapsed(built, written)-p, q, elapsed(written, verified)-q, gap)
        assert min(row) >= 0 and sum(row) == end-start+gap < 2**32
        yield row


if __name__ == "__main__":
    capture = json.loads((DATA/"c30-v11.json").read_text(encoding="utf-8"))
    rows = list(split(capture["frames"]))
    print("frame", *STAGES, "total_ms", sep="\t")
    for name, row in zip("ABCDEFGHIJKLMNOPQRST", rows):
        print(name, *(f"{x/48000:.4f}" for x in (*row,sum(row))), sep="\t")
    print("total", *(f"{sum(c)/48000:.4f}" for c in zip(*rows)),
          f"{sum(map(sum,rows))/48000:.4f}", sep="\t")
