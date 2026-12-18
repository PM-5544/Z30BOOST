"""Conditional in-memory throughput, with a finite number of independent Y/C planes."""
import argparse
from statistics import mean
from bench_evidence import read, ms


def simulate(period, slots, jobs, split, count=240):
    """One producer, in-order allocation, output always available. Times in ms."""
    def service(indices):
        return mean(ms(jobs[k]["end"], jobs[k]["begin"]) for k in indices)

    main = service([8, 9, 10, 12, 13, 14] if split else [4, 5, 6, 7])
    peer = service([11, 15])
    free = [0.] * slots
    engines = [0., 0.]
    producer = 0.
    for i in range(count):
        slot = free.index(min(free))
        producer = max(producer, free[slot]) + period
        lane = int(split and i % 4 == 0)
        finish = max(producer, engines[lane]) + (peer if lane else main)
        engines[lane] = free[slot] = finish
    return 1000 * count / max(engines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--period", type=float, nargs="+", default=[104.333, 56.938, 1000/30],
                        help="assumed producer service time per output, ms")
    args = parser.parse_args()
    jobs = read("bench-v12")["jobs"]
    print("Model: 240 frames; no IIP, storage, contention or extra retries")
    print("producer_ms  slots  main_fps  split_3_to_1_fps")
    for period in args.period:
        if not 0 < period < float("inf"):
            parser.error("Expected finite positive periods")
        for slots in (2, 3):
            a, b = (simulate(period, slots, jobs, split) for split in (False, True))
            print(f"{period:11.3f}  {slots:5}  {a:8.3f}  {b:16.3f}")


if __name__ == "__main__":
    main()
