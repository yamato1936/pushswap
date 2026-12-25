#!/usr/bin/env python3
"""Held-out paired ablation for adaptive allocation and sibling ranking."""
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
    p.add_argument("--seed",type=int,default=2027)
    p.add_argument("--budget-ms",type=int,default=2000)
    p.add_argument("--width",type=int,default=128)
    p.add_argument("--branch",type=int,default=8)
    p.add_argument("--starts",type=int,default=4)
    p.add_argument("--rollout-depth",type=int,default=2)
    p.add_argument("--model",type=Path,default=ROOT/"research/models/rank100.txt")
    p.add_argument("--adaptive-only",action="store_true")
    p.add_argument("--alns",action="store_true",help="also evaluate regret-2 large-neighborhood repair")
    p.add_argument("--only",nargs="+",choices=("multi","adaptive","rank","combined","alns","rank_alns"))
    p.add_argument("--checker",type=Path)
    p.add_argument("--csv",type=Path)
    args=p.parse_args()
    if args.n<1 or args.cases<1:p.error("positive n/cases required")
    rng=random.Random(args.seed+args.n)
    basecmd=[str(ROOT/"research/multi"),str(args.budget_ms),str(args.width),str(args.branch),str(args.starts),str(args.rollout_depth)]
    variants={"multi":[],"adaptive":["--adaptive"]}
    if not args.adaptive_only:
        variants["rank"]=["--rank-model",str(args.model.resolve())]
        variants["combined"]=["--adaptive","--rank-model",str(args.model.resolve())]
    if args.alns:
        variants["alns"]=["--adaptive","--alns"]
        if not args.adaptive_only:
            variants["rank_alns"]=["--adaptive","--alns","--rank-model",str(args.model.resolve())]
    if args.only:
        variants={k:v for k,v in variants.items() if k in set(args.only)|{"multi"}}
    rows=[]
    for case in range(args.cases):
        values=rng.sample(range(-2**31,2**31),args.n)
        argv=list(map(str,values))
        baseline=subprocess.check_output([str(ROOT/"push_swap"),*argv],timeout=60)
        c=verify(values,baseline)
        row={"n":args.n,"seed":args.seed+args.n,"case":case,"baseline_moves":c}
        for name,flags in variants.items():
            tick=time.perf_counter()
            ops=subprocess.check_output([*basecmd,*flags,*argv],input=baseline,stderr=subprocess.DEVNULL,
                                        timeout=max(60,args.budget_ms/1000+20))
            row[name+"_seconds"]=time.perf_counter()-tick
            count=verify(values,ops)
            if count>c:raise RuntimeError("incumbent regression")
            row[name+"_moves"]=count
            if args.checker:
                check=subprocess.run([str(args.checker.resolve()),*argv],input=ops,capture_output=True,timeout=20)
                if check.returncode or check.stdout!=b"OK\n":raise RuntimeError("checker rejected")
        rows.append(row)
        print(f"case {case+1}: C={c} "+" ".join(f"{v}={row[v+'_moves']} ({row[v+'_seconds']:.3f}s)" for v in variants),flush=True)
    for name in ["baseline",*variants]:
        vals=[r[name+"_moves"] for r in rows]
        print(f"{name}: median={statistics.median(vals)} mean={statistics.mean(vals):.2f} min={min(vals)} max={max(vals)}",flush=True)
        if name not in ("baseline","multi"):
            win=sum(r[name+"_moves"]<r["multi_moves"] for r in rows)
            tie=sum(r[name+"_moves"]==r["multi_moves"] for r in rows)
            print(f"  vs multi: win/tie/loss={win}/{tie}/{len(rows)-win-tie} mean seconds={statistics.mean(r[name+'_seconds'] for r in rows):.3f}",flush=True)
    print(f"multi mean seconds={statistics.mean(r['multi_seconds'] for r in rows):.3f}",flush=True)
    if args.csv:
        with args.csv.open("w") as f:
            w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader();w.writerows(rows)

if __name__=="__main__":main()
