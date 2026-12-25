#!/usr/bin/env python3
"""Reproducible fixed-seed benchmark; validates every solution independently."""
import argparse
import csv
import random
import statistics
import subprocess
import sys
import time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"tests"))
from test_push_swap import verify


def benchmark(args,n):
    rng=random.Random(args.seed+n)
    counts=[]; times=[]; rows=[]
    checker=Path(args.checker).resolve() if args.checker else None
    for case in range(args.cases):
        values=rng.sample(range(-2**31,2**31),n)
        argv=list(map(str,values))
        start=time.perf_counter()
        baseline=subprocess.check_output([str(ROOT/"push_swap"),*argv],timeout=60)
        if args.multi:
            output=subprocess.check_output([str(ROOT/"research/multi"),str(args.budget_ms),
                     str(args.width),str(args.branch),str(args.starts),str(args.rollout_depth),*argv],
                     input=baseline,timeout=max(60,args.budget_ms/1000+10),stderr=subprocess.DEVNULL)
        elif args.beam:
            output=subprocess.check_output([str(ROOT/"research/beam"),str(args.width),
                     str(args.branch),args.model,str(args.pdb),*argv],input=baseline,timeout=60)
        else:
            output=baseline
        elapsed=time.perf_counter()-start
        count=verify(values,output)
        if checker:
            r=subprocess.run([str(checker),*argv],input=output,capture_output=True,timeout=20)
            if r.returncode!=0 or r.stdout!=b"OK\n":
                raise RuntimeError(f"checker rejected n={n}, case={case}")
        counts.append(count);times.append(elapsed)
        rows.append({"n":n,"case":case,"seed":args.seed+n,"moves":count,
                     "baseline_moves":len(baseline.splitlines()),"seconds":elapsed})
    threshold={100:700,500:5500}.get(n)
    p95=statistics.quantiles(counts,n=20,method="inclusive")[18] if len(counts)>1 else counts[0]
    print(f"n={n} cases={len(counts)} mean={statistics.mean(counts):.2f} median={statistics.median(counts)} min={min(counts)} max={max(counts)} p95={p95:.1f} mean_seconds={statistics.mean(times):.4f}",flush=True)
    if threshold:
        print(f"  threshold pass {sum(v<threshold for v in counts)}/{len(counts)}",flush=True)
    return rows


def main():
    p=argparse.ArgumentParser()
    p.add_argument("--sizes",type=int,nargs="+",default=[100,500]);p.add_argument("--cases",type=int,default=100)
    p.add_argument("--seed",type=int,default=42);p.add_argument("--checker")
    mode=p.add_mutually_exclusive_group();mode.add_argument("--beam",action="store_true");mode.add_argument("--multi",action="store_true")
    p.add_argument("--budget-ms",type=int,default=2000);p.add_argument("--starts",type=int,default=4);p.add_argument("--rollout-depth",type=int,default=2)
    p.add_argument("--width",type=int,default=16)
    p.add_argument("--branch",type=int,default=6);p.add_argument("--model",default="-")
    p.add_argument("--pdb",type=int,default=0);p.add_argument("--csv",type=Path)
    args=p.parse_args()
    if args.cases<1 or min(args.sizes)<1:p.error("positive sizes/cases required")
    rows=[]
    for n in args.sizes:rows.extend(benchmark(args,n))
    if args.csv:
        with args.csv.open("w") as f:
            w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader();w.writerows(rows)


if __name__=="__main__":
    main()
