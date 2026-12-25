#!/usr/bin/env python3
"""Generate sibling-action labels from real solution traces and fit a linear pairwise ranker."""
import argparse
import random
import subprocess
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
DIM = 24


def generate(args):
    rng = random.Random(args.seed + args.n)
    rows = []
    for case in range(args.cases):
        values = rng.sample(range(-2**31, 2**31), args.n)
        argv = list(map(str, values))
        baseline = subprocess.check_output([str(ROOT / "push_swap"), *argv], timeout=60)
        teacher = baseline
        if args.teacher_ms:
            teacher = subprocess.check_output(
                [str(ROOT / "research/multi"), str(args.teacher_ms), "96", "8", "4", "2", *argv],
                input=baseline, stderr=subprocess.DEVNULL, timeout=max(60, args.teacher_ms / 1000 + 20))
        data = subprocess.check_output(
            [str(ROOT / "research/rank_data"), str(args.stride), str(args.candidates), *argv],
            input=teacher, timeout=120).decode()
        for line in data.splitlines():
            fields = line.split(",")
            if len(fields) != 6 + DIM:
                raise RuntimeError("malformed ranking sample")
            rows.append([case, *map(float, fields)])
        if (case + 1) % 8 == 0 or case + 1 == args.cases:
            print(f"generated {case + 1}/{args.cases} teacher inputs, rows={len(rows)}", flush=True)
    if not rows:
        raise RuntimeError("no valid PA ranking groups generated")
    return np.asarray(rows, dtype=np.float64)


def groups(rows):
    by = {}
    for i, row in enumerate(rows):
        by.setdefault((int(row[0]), int(row[1])), []).append(i)
    return [np.asarray(v) for v in by.values() if len(v) > 1]


def split_inputs(rows, seed):
    ids = np.unique(rows[:, 0]).astype(int)
    if len(ids) < 3:
        raise RuntimeError("need at least three distinct teacher inputs")
    rng = np.random.default_rng(seed)
    rng.shuffle(ids)
    cut = max(1, len(ids) // 5)
    val = rows[np.isin(rows[:, 0], ids[:cut])]
    train = rows[~np.isin(rows[:, 0], ids[:cut])]
    return train, val


def pairs(rows, x, rng, max_pairs=96):
    dx, importance = [], []
    for idx in groups(rows):
        a, b = np.triu_indices(len(idx), 1)
        la, lb = rows[idx[a], 3], rows[idx[b], 3]
        different = np.flatnonzero(la != lb)
        if len(different) > max_pairs:
            different = rng.choice(different, max_pairs, replace=False)
        for p in different:
            good, bad = (idx[a[p]], idx[b[p]]) if la[p] < lb[p] else (idx[b[p]], idx[a[p]])
            dx.append(x[bad] - x[good])
            importance.append(min(4., np.sqrt(abs(la[p] - lb[p]))))
    if not dx:
        raise RuntimeError("all sibling labels are tied")
    return np.asarray(dx), np.asarray(importance)


def fit(dx, importance, rng, epochs):
    w = np.zeros(DIM)
    m = np.zeros(DIM)
    v = np.zeros(DIM)
    step = 0
    for _ in range(epochs):
        order = rng.permutation(len(dx))
        for off in range(0, len(order), 256):
            idx = order[off:off + 256]
            margin = np.clip(dx[idx] @ w, -50, 50)
            derivative = -importance[idx] / (1 + np.exp(margin))
            grad = dx[idx].T @ derivative / len(idx) + 0.015 * w
            step += 1
            m = .9 * m + .1 * grad
            v = .999 * v + .001 * grad * grad
            w -= .01 * (m / (1 - .9 ** step)) / (np.sqrt(v / (1 - .999 ** step)) + 1e-8)
    return w


def evaluate(rows, score, name):
    regrets, hit, correct, count = [], 0, 0., 0
    for idx in groups(rows):
        label = rows[idx, 3]
        scores = score[idx]
        selected = label[np.argmin(scores)]
        regret = selected - label.min()
        regrets.append(regret)
        hit += int(regret == 0)
        a, b = np.triu_indices(len(idx), 1)
        diff = label[a] - label[b]
        pred = scores[a] - scores[b]
        use = diff != 0
        correct += float(np.sum(diff[use] * pred[use] > 0) + .5 * np.sum(pred[use] == 0))
        count += int(np.sum(use))
    result = {
        "mean_regret": float(np.mean(regrets)),
        "top1": float(hit / len(regrets)),
        "pair_accuracy": float(correct / max(1, count)),
        "groups": len(regrets),
    }
    print(f"{name}: groups={result['groups']} mean_regret={result['mean_regret']:.3f} "
          f"top1={result['top1']:.3f} pair_accuracy={result['pair_accuracy']:.3f}")
    return result


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--n", type=int, default=100)
    p.add_argument("--cases", type=int, default=32)
    p.add_argument("--teacher-ms", type=int, default=400)
    p.add_argument("--stride", type=int, default=6)
    p.add_argument("--candidates", type=int, default=24)
    p.add_argument("--seed", type=int, default=1701)
    p.add_argument("--epochs", type=int, default=30)
    p.add_argument("--dataset", type=Path)
    p.add_argument("--load-dataset", type=Path)
    p.add_argument("--output", type=Path, default=ROOT / "research/models/rank100.txt")
    args = p.parse_args()
    if args.n < 6 or args.cases < 3 or args.teacher_ms < 0 or args.stride < 1 or not 2 <= args.candidates <= 512 or args.epochs < 1:
        p.error("invalid ranking training configuration")
    rows = np.load(args.load_dataset)["rows"] if args.load_dataset else generate(args)
    if rows.ndim != 2 or rows.shape[1] != 7 + DIM or not np.isfinite(rows).all():
        raise RuntimeError("invalid dataset")
    if args.dataset:
        args.dataset.parent.mkdir(parents=True, exist_ok=True)
        np.savez_compressed(args.dataset, rows=rows)
    train, val = split_inputs(rows, args.seed)
    # case, group, rank, label, immediate, lookahead, teacher-choice, features...
    mean = train[:, 7:].mean(axis=0)
    scale = train[:, 7:].std(axis=0)
    scale[scale < 1e-6] = 1.
    x = (train[:, 7:] - mean) / scale
    rng = np.random.default_rng(args.seed)
    dx, importance = pairs(train, x, rng)
    print(f"train inputs={len(np.unique(train[:,0]))} validation inputs={len(np.unique(val[:,0]))} training pairs={len(dx)}")
    w = fit(dx, importance, rng, args.epochs)
    print("Held-out sibling rankings (achieved completion upper-bound labels, not true optimum):")
    evaluate(val, val[:, 4], "immediate")
    evaluate(val, val[:, 5], "2-step")
    evaluate(val, ((val[:, 7:] - mean) / scale) @ w, "learned")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w") as f:
        print("PSRANK1", DIM, file=f)
        print(*mean, file=f)
        print(*scale, file=f)
        print(*w, file=f)
    print(f"exported {args.output}")


if __name__ == "__main__":
    main()
