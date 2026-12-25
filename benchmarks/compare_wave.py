#!/usr/bin/env python3
"""Compare unrestricted interleaving to two-phase continuation on identical inputs."""
import argparse
import csv
import random
import statistics
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
from test_push_swap import verify

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--n", type=int, default=100)
    p.add_argument("--cases", type=int, default=6)
    p.add_argument("--seed", type=int, default=2027)
    p.add_argument("--budget-ms", type=int, default=2000)
    p.add_argument("--warm-ms", type=int, default=1500)
    p.add_argument("--population", type=int, default=12)
    p.add_argument("--csv", type=Path)
    args = p.parse_args()
    if min(args.n, args.cases, args.budget_ms, args.population) < 1 or args.warm_ms < 0:
        p.error("invalid settings")
    rng = random.Random(args.seed + args.n)
    rows = []
    for case in range(args.cases):
        values = rng.sample(range(-2**31, 2**31), args.n)
        argv = list(map(str, values))
        baseline = subprocess.check_output([str(ROOT / "push_swap"), *argv], timeout=60)
        row = {"n": args.n, "seed": args.seed + args.n, "case": case, "budget_ms": args.budget_ms,
               "warm_ms": args.warm_ms, "baseline_moves": verify(values, baseline)}
        def run(name, executable, incumbent, budget, seed):
            tick = time.perf_counter()
            out = subprocess.check_output([str(ROOT / "research" / executable), str(budget),
                str(args.population), "--seed", str(seed), *argv], input=incumbent, stderr=subprocess.DEVNULL,
                timeout=max(60, budget / 1000 + 20))
            row[name + "_seconds"] = time.perf_counter() - tick
            count = verify(values, out)
            if count > verify(values, incumbent):
                raise RuntimeError("incumbent regression")
            check = subprocess.check_output([str(ROOT / "checker"), *argv], input=out, timeout=20)
            if check != b"OK\n":
                raise RuntimeError("checker rejected")
            row[name + "_moves"] = count
            pushes = [op for op in out.splitlines() if op in (b"pa", b"pb")]
            row[name + "_runs"] = sum(i == 0 or op != pushes[i-1] for i, op in enumerate(pushes))
            return out
        incumbent = baseline
        if args.warm_ms:
            incumbent = run("incumbent", "memetic", baseline, args.warm_ms, 42)
        else:
            row["incumbent_moves"] = row["baseline_moves"]
        run("continued", "memetic", incumbent, args.budget_ms, 43)
        run("wave", "wave", incumbent, args.budget_ms, 43)
        rows.append(row)
        print(f"case {case+1}: " + " ".join(f"{k}={v}" for k, v in row.items() if k.endswith(("_moves", "_runs"))), flush=True)
    for name in ["baseline", "incumbent", "continued", "wave"]:
        vals = [r[name + "_moves"] for r in rows]
        print(f"{name}: median={statistics.median(vals)} mean={statistics.mean(vals):.2f} min={min(vals)} max={max(vals)}", flush=True)
    if args.csv:
        with args.csv.open("w") as f:
            w = csv.DictWriter(f, fieldnames=rows[0]);w.writeheader();w.writerows(rows)

if __name__ == "__main__":
    main()
