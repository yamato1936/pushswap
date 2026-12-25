#!/usr/bin/env python3
"""CayleyPy-inspired distance learning: random-walk warm-up and Bellman refinement.
Only NumPy is required; the exported MLP is consumed by research/beam.
"""
import argparse
import random
import subprocess
from bisect import bisect_left
from pathlib import Path
import numpy as np

OPS = ("sa", "sb", "ss", "pa", "pb", "ra", "rb", "rr", "rra", "rrb", "rrr")


def apply(state, op):
    a, b = state
    if op in ("sa", "ss") and len(a) > 1:
        a = (a[1], a[0]) + a[2:]
    if op in ("sb", "ss") and len(b) > 1:
        b = (b[1], b[0]) + b[2:]
    if op == "pa" and b:
        a, b = b[:1] + a, b[1:]
    if op == "pb" and a:
        a, b = a[1:], a[:1] + b
    if op in ("ra", "rr"):
        a = a[1:] + a[:1]
    if op in ("rb", "rr"):
        b = b[1:] + b[:1]
    if op in ("rra", "rrr"):
        a = a[-1:] + a[:-1]
    if op in ("rrb", "rrr"):
        b = b[-1:] + b[:-1]
    return a, b


def goal(n):
    return tuple(range(n)), ()


def neighbors(state):
    return sorted({s for op in OPS if (s := apply(state, op)) != state})


def lis(v):
    tails = []
    for x in v:
        i = bisect_left(tails, x)
        if i == len(tails):
            tails.append(x)
        else:
            tails[i] = x
    return len(tails)


def pairs(v):
    return zip(v, v[1:] + v[:1]) if len(v) > 1 else ()


def features(s):
    a, b = s
    n = len(a) + len(b)
    pos = min(a.index(0), len(a) - a.index(0)) / n if 0 in a else 1.0
    return np.array([
        1, len(b)/n,
        max(0, sum(x > y for x, y in pairs(a))-1)/n,
        max(0, sum(x < y for x, y in pairs(b))-1)/n,
        sum(y != (x+1) % n for x, y in pairs(a))/n,
        sum(x != (y+1) % n for x, y in pairs(b))/n,
        (len(a)-lis(a))/n, (len(b)-lis(b[::-1]))/n, pos, 1/n,
    ], dtype=np.float32)


def random_walks(n, count, steps, rng):
    """First visit lengths within a walk are upper bounds, not exact distances."""
    data = {goal(n): 0}
    for _ in range(count):
        s = goal(n)
        prev = None
        for k in range(1, steps+1):
            choices = [t for t in neighbors(s) if t != prev]
            if not choices:
                break
            prev, s = s, rng.choice(choices)
            data[s] = min(data.get(s, k), k)
    return data


def baseline_traces(n, count, rng, solver):
    data = {}
    for _ in range(count):
        v = list(range(n))
        rng.shuffle(v)
        ops = subprocess.check_output([str(solver), *map(str, v)], text=True).splitlines()
        s = tuple(v), ()
        # Sample trajectory states and use the remaining certified solution length.
        stride = max(1, len(ops)//100)
        for i, op in enumerate(ops):
            if i % stride == 0:
                remaining = len(ops)-i
                data[s] = min(data.get(s, remaining), remaining)
            s = apply(s, op)
        if s != goal(n):
            raise RuntimeError("baseline failed")
        data[s] = 0
    return data


class MLP:
    def __init__(self, rng, hidden):
        self.w1 = rng.normal(0, .2, (10, hidden)).astype(np.float32)
        self.b1 = np.zeros(hidden, dtype=np.float32)
        self.w2 = rng.normal(0, .2, hidden).astype(np.float32)
        self.b2 = np.float32(0)

    def predict(self, x):
        return np.maximum(0, x @ self.w1 + self.b1) @ self.w2 + self.b2

    def fit(self, x, y, epochs, rng, lr=.015):
        for _ in range(epochs):
            order = rng.permutation(len(x))
            for idx in np.array_split(order, max(1, (len(x)+127)//128)):
                z = x[idx] @ self.w1 + self.b1
                h = np.maximum(0, z)
                e = np.clip(2*(h @ self.w2 + self.b2-y[idx])/len(idx), -1, 1)
                dz = (e[:, None]*self.w2[None, :])*(z > 0)
                self.w2 -= lr * (h.T @ e)
                self.b2 -= lr * e.sum()
                self.w1 -= lr * (x[idx].T @ dz)
                self.b1 -= lr * dz.sum(axis=0)

    def export(self, path):
        with open(path, "w") as f:
            print("PSMLP1", 10, len(self.b1), file=f)
            for col in self.w1.T:
                print(*map(float, col), file=f)
            print(*map(float, self.b1), file=f)
            print(*map(float, self.w2), file=f)
            print(float(self.b2), file=f)


def exact_data(n, executable):
    """Load a C++ BFS table; keys encode A/B concatenation and A length."""
    rows = subprocess.check_output([str(executable), str(n), "--csv"], text=True)
    data = {}
    for row in rows.splitlines():
        key, distance = map(int, row.split(","))
        split, key = key & 15, key >> 4
        permutation = [0]*n
        for i in range(n-1, -1, -1):
            permutation[i], key = key & 7, key >> 3
        data[(tuple(permutation[:split]),tuple(permutation[split:]))] = distance
    return data


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--n", type=int, default=100)
    p.add_argument("--walks", type=int, default=40)
    p.add_argument("--steps", type=int, default=100)
    p.add_argument("--traces", type=int, default=12)
    p.add_argument("--warmup", type=int, default=20)
    p.add_argument("--bellman", type=int, default=10)
    p.add_argument("--hidden", type=int, default=32)
    p.add_argument("--seed", type=int, default=42)
    p.add_argument("--exact-samples", type=int, default=0, help="add exact BFS labels for n <= 8; reserve disjoint holdout")
    p.add_argument("--exact", type=Path, default=Path("research/exact"))
    p.add_argument("--output", type=Path, default=Path("research/model.txt"))
    p.add_argument("--solver", type=Path, default=Path("push_swap"))
    args = p.parse_args()
    if args.n < 2 or min(args.walks,args.steps,args.traces,args.warmup,args.bellman)<0 or not 1<=args.hidden<=128:
        p.error("invalid training configuration")
    rng = random.Random(args.seed)
    nrng = np.random.default_rng(args.seed)
    data = random_walks(args.n, args.walks, args.steps, rng)
    traces = baseline_traces(args.n, args.traces, rng, args.solver.resolve())
    for s, d in traces.items():
        data[s] = min(data.get(s, d), d)
    truth, holdout = {}, {}
    if args.exact_samples:
        if args.n > 8 or args.exact_samples < 0:
            p.error("exact samples require 2 <= n <= 8")
        table = exact_data(args.n, args.exact.resolve())
        keys = sorted(table)
        rng.shuffle(keys)
        split = max(1, len(keys)//5)
        holdout = {s:table[s] for s in keys[:split] if s != goal(args.n)}
        for s in holdout:
            data.pop(s,None)
        for s in keys[split:split+args.exact_samples]:
            truth[s] = table[s]
            data[s] = table[s]
    states = list(data)
    x = np.stack([features(s) for s in states])
    y = np.array([data[s]/args.n for s in states], dtype=np.float32)
    model = MLP(nrng, args.hidden)
    model.fit(x, y, args.warmup, nrng)
    if holdout:
        hx = np.stack([features(s) for s in holdout])
        hy = np.array(list(holdout.values()))
        print(f"warmup exact holdout MAE={np.mean(abs(model.predict(hx)*args.n-hy)):.3f}")
    print(f"states={len(states)}, warmup upper-label MAE={np.mean(abs(model.predict(x)-y))*args.n:.3f}")
    # Precompute features of all effective primitive neighbors for frozen-target updates.
    if args.bellman:
        nx = np.stack([np.stack([features(apply(s, op)) for op in OPS])
                       for s in states])
        effective = np.array([[apply(s, op) != s for op in OPS] for s in states])
        solved = np.array([[apply(s, op) == goal(args.n) for op in OPS] for s in states])
        is_goal = np.array([s == goal(args.n) for s in states])
        for epoch in range(args.bellman):
            predicted = np.maximum(0,model.predict(nx.reshape(-1,10))).reshape(len(states),11)
            predicted[solved] = 0
            predicted[~effective] = np.inf
            targets = np.minimum(y, 1/args.n + predicted.min(axis=1))
            targets[is_goal] = 0
            for i, s in enumerate(states):
                if s in truth:
                    targets[i] = truth[s]/args.n
            model.fit(x, targets, 2, nrng, lr=.008)
        print(f"Bellman rounds={args.bellman}, upper-label MAE={np.mean(abs(model.predict(x)-y))*args.n:.3f} (not true-distance error)")
    if holdout:
        print(f"final exact holdout MAE={np.mean(abs(model.predict(hx)*args.n-hy)):.3f}")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    model.export(args.output)
    print(f"exported {args.output}")


if __name__ == "__main__":
    main()
