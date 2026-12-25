#!/usr/bin/env python3
"""Paired comparison; same inputs and cached C incumbent for every variant."""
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


def main():
    p=argparse.ArgumentParser()
    p.add_argument("--n",type=int,default=100)
    p.add_argument("--cases",type=int,default=10)
    p.add_argument("--seed",type=int,default=2026)
    p.add_argument("--budget-ms",type=int,default=2000)
    p.add_argument("--old-width",type=int,default=512)
    p.add_argument("--old-branch",type=int,default=16)
    p.add_argument("--width",type=int,default=128)
    p.add_argument("--branch",type=int,default=8)
    p.add_argument("--starts",type=int,default=4)
    p.add_argument("--rollout-depth",type=int,default=2)
    p.add_argument("--checker",type=Path)
    p.add_argument("--csv",type=Path)
    args=p.parse_args()
    if args.n<1 or args.cases<1:p.error("positive n/cases required")
    rng=random.Random(args.seed+args.n)
    rows=[]
    for case in range(args.cases):
        values=rng.sample(range(-2**31,2**31),args.n)
        argv=list(map(str,values))
        baseline=subprocess.check_output([str(ROOT/"push_swap"),*argv],timeout=60)
        count=verify(values,baseline)
        row={"n":args.n,"seed":args.seed+args.n,"case":case,"baseline_moves":count}
        commands={
            "beam":[str(ROOT/"research/beam"),str(args.old_width),str(args.old_branch),"-","5"],
            "multi":[str(ROOT/"research/multi"),str(args.budget_ms),str(args.width),str(args.branch),str(args.starts),str(args.rollout_depth)],
        }
        for name,cmd in commands.items():
            before=time.perf_counter()
            output=subprocess.check_output([*cmd,*argv],input=baseline,stderr=subprocess.DEVNULL,
                                           timeout=max(60,args.budget_ms/1000+15))
            row[name+"_seconds"]=time.perf_counter()-before
            row[name+"_moves"]=verify(values,output)
            if row[name+"_moves"]>count:raise RuntimeError("incumbent regression")
            if args.checker:
                check=subprocess.run([str(args.checker.resolve()),*argv],input=output,capture_output=True,timeout=20)
                if check.returncode!=0 or check.stdout!=b"OK\n":raise RuntimeError("checker rejected")
        rows.append(row)
        print(f"case {case+1}: C={count} beam={row['beam_moves']} ({row['beam_seconds']:.3f}s) multi={row['multi_moves']} ({row['multi_seconds']:.3f}s)",flush=True)
    for name in ("baseline","beam","multi"):
        counts=[r[name+"_moves"] for r in rows]
        print(f"{name}: median={statistics.median(counts)} mean={statistics.mean(counts):.2f} min={min(counts)} max={max(counts)}")
    print(f"multi wins={sum(r['multi_moves']<r['beam_moves'] for r in rows)}/{len(rows)}; "
          f"mean seconds beam={statistics.mean(r['beam_seconds'] for r in rows):.3f}, multi={statistics.mean(r['multi_seconds'] for r in rows):.3f}")
    if args.csv:
        with args.csv.open("w") as f:
            w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader();w.writerows(rows)

if __name__=="__main__":main()
