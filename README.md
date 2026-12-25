*This project has been created as part of the 42 curriculum by toyamagu.*

# pushswap

**Learning-guided combinatorial optimization for two-stack sorting.**

## Description

42 Push_swap の11命令を使って、命令数の少ない整列手順を探索する。提出用のC版と、LRE・CayleyPy RLに着想を得た学習型探索の研究版を分離したプロジェクト。

- C: リングバッファ、入力検証、5要素以下の厳密BFS、循環LIS、chunk分割、同時回転、複数戦略の最良解選択、等価な操作列の短縮。
- Bonus: 標準入力から11命令を読み込み、正しく整列されたか検証する独立の `checker`。
- C++: 8要素以下の厳密BFS、Pattern Database、macro-action beam search、短い区間の再探索。新たに Multi-start・Greedy Rollout・固定末尾の厳密Window DP・Fenwick Treeによる順序評価・Iterated Order Searchを追加。
- Python / NumPy: random-walk事前学習、baseline解からの学習、Bellman更新、厳密BFSラベルによる小規模学習・評価、C++推論用MLPのエクスポート。

**現在のステータス:** 実装済みの初期ソルバー。満点基準に対するランダム試験は合格したが、競合記録を超えるという研究目標は未達。

## Current benchmark

固定seed・各サイズ100ケース。全ケースを提供されたLinux checkerと独立のPythonシミュレータで検証。

| Input | Median | Min | Max | 42 threshold | Pass | Reference median |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 482 | 451 | 506 | <700 | 100/100 | 363 |
| 500 | 3,845 | 3,594 | 4,121 | <5,500 | 100/100 | 2,970 |

研究版の初期100要素10ケース比較は、C版中央値483.5 → 非学習ビーム版470、学習型ビーム版479。学習モデルの効果はまだ確認できず、非学習版が優位だった。

新しいMulti-start/Window DPの約2秒・同一入力比較では、100要素10ケースで旧ビーム中央値477.5 → **444**、500要素5ケースで3741 → **3628**。全15ケースで旧版より短い解を得た。詳細: [Multi-start experiment](docs/multi_search.md)。

詳細・生データ・制約: [Experimental results](docs/results.md)。研究の背景と設計: [Research plan](docs/research_plan.md)。

## Instructions

### C mandatory and bonus

```sh
make
make bonus
ARG="1 5 2 4 3"
./push_swap $ARG | ./checker $ARG
# OK

python3 tests/test_push_swap.py
python3 benchmarks/benchmark.py --sizes 100 500 --cases 100
# Optional: add --checker /path/to/checker_linux
```

No command argument → no output. Invalid, duplicate or out-of-range integer / malformed checker instruction → `Error` on stderr. Space-separated integer strings are accepted; empty arguments are invalid.

Only the root Makefile's C targets are intended for the 42 submission. Research sources, dependencies, weights and generated benchmark data are separate. Norminette and LeakSanitizer have not been fully validated; verify these on the school environment before submitting. Do not infer a guaranteed grade from benchmarks alone.

### C++ research: exact BFS / beam search

```sh
make -C research
research/exact 8
# n=8 states=362880 A-only max=16 mean=11.5904 all-state max=16

ARG="9 2 7 8 5 1 4 3 6 0"
./push_swap $ARG | research/beam 32 8 - 5 $ARG | ./checker $ARG
# beam WIDTH BRANCH MODEL|- PDB_SIZE(0..8) INT...
```

The beam executable reads an incumbent operation sequence on stdin, verifies it, explores alternative reinsertion paths, and emits a verified sequence no longer than the incumbent.

### C++ research: multi-start + rollout + window DP

```sh
make -C research
make -C research test
ARG=$(shuf -i 0-99999 -n 100 | xargs)
./push_swap $ARG > baseline.txt
research/multi 2000 128 8 4 2 $ARG < baseline.txt > multi.txt
wc -l baseline.txt multi.txt
./checker $ARG < multi.txt

# multi MILLISECONDS WIDTH BRANCH STARTS ROLLOUT_DEPTH INT...
# Paired comparison with the previous non-learning beam:
python3 benchmarks/compare_search.py --n 100 --cases 10 --budget-ms 2000 --old-width 512 --old-branch 16
```

Search diagnostics go to stderr; stdout contains only the verified operation sequence. The time budget is approximate. The new solver is model-free for now: [algorithm and experiment](docs/multi_search.md).

### C++ research: learned ranking and adaptive portfolio

```sh
make -C research
ARG=$(shuf -i 0-99999 -n 100 | xargs)
./push_swap $ARG > baseline.txt
research/multi 5000 128 8 4 2 --adaptive --alns $ARG < baseline.txt > ranked.txt
./checker $ARG < ranked.txt
wc -l baseline.txt ranked.txt
```

The optional example model can be used by adding `--rank-model research/models/rank100.txt` before the integers. In the initial end-to-end ablations, model-free adaptive ALNS was more promising than adding the ranker. The committed example model was trained on query-relative achieved completion costs, rather than random-walk distances. `--adaptive` races a larger partition portfolio, `--alns` adds regret-based query repair, and `--rank-model` is optional. In the initial 8-case, 2-second 100-element comparison, adaptive ALNS reduced median 445.5 → **433.5** (best 405); ranked ALNS median 436.5. For 500 elements, adaptive alone was stronger than ALNS in the small 2-second experiment. For details, training and ablations, see [rank search](docs/rank_search.md). The options do not change the mandatory C program.

### C++ research: joint memetic search

The genome encodes the removed set (and therefore the retained circular increasing subsequence), removal order, circular B order, and reinsertion order. Unlike the previous order-only search it can change the initial distribution and both phases. Each candidate is scored exactly within its rotation/push macro family using Fenwick trees.

```sh
make -C research
make -C research test
research/memetic 5000 12 --seed 42 $ARG < best.txt > memetic.txt
./checker $ARG < memetic.txt
wc -l best.txt memetic.txt

# Paired comparison with multi, and a second-budget warm start
python3 benchmarks/compare_memetic.py --n 100 --cases 10 --budget-ms 2000 --warm
```

See [joint memetic search](docs/memetic_search.md) for invariants, limitations, and measurements. The C submission is unchanged.

### C++ research: inverse-permutation symmetry

If a path sorts the rank permutation p, reversing its effective operations and
inverting each instruction sorts p^-1. This gives alternative heuristic
search trajectories without changing the optimal distance.

```sh
make -C research
# $ARG must be the same input used to produce memetic.txt.
research/memetic 10000 12 --inverse $ARG < memetic.txt > inverse.txt
research/memetic 10000 12 --dual $ARG < memetic.txt > dual.txt
research/memetic 10000 12 --sym-seeds $ARG < memetic.txt > sym-seeds.txt
./checker $ARG < inverse.txt
./checker $ARG < dual.txt
./checker $ARG < sym-seeds.txt
wc -l memetic.txt inverse.txt dual.txt sym-seeds.txt

# Compare equal search budgets (same warm-start solution for all modes).
python3 benchmarks/compare_symmetry.py --n 100 --cases 6 --budget-ms 1000 --warm-ms 1000
```

Default memetic behavior is unchanged for nontrivial inputs. `--inverse` spends
the full budget on the inverse permutation; `--dual` alternates two persistent
populations and migrates global improvements; `--sym-seeds` imports inverse C
solutions into a single forward population. See [symmetry search](docs/symmetry_search.md).

### C++ research: unrestricted trajectory patching

The two-phase genome cannot represent every push_swap solution. The patch
solver searches between intermediate states of a verified incumbent using
all eleven operations, including arbitrary interleavings of PA and PB.
It can also index overlapping graph neighborhoods around many trajectory
states to identify shortcuts.

```sh
make -C research
make -C research test
# $ARG must match the input used to produce best.txt.
research/patch 10000 12 --plateau $ARG < best.txt > patched.txt
./checker $ARG < patched.txt
wc -l best.txt patched.txt

# Strict fixed-window search without collision indexing or equal moves.
research/patch 10000 12 --collision-depth 0 $ARG < best.txt > strict.txt

# Equal-budget ablation after identical memetic warm starts.
python3 benchmarks/compare_patch.py --n 100 --cases 4 --budget-ms 1500 --warm-ms 1000
```

Arguments: `patch MILLISECONDS MAX_WINDOW [--nodes N] [--collision-depth 0..4] [--plateau] [--seed N] INT...`.
The default collision radius is 3. Maximum window is 4–14; the budget and
node caps limit enumeration. Full correctness is checked before output.
See [trajectory patching](docs/patch_search.md). The C submission is unchanged.

### C++ research: interleaved push schedules (wave search)

Wave search allows each moved rank's PB and PA to be interleaved with
other ranks' events. Two static reference circles encode temporary and
returned slots, and an exact dynamic program chooses the best
interleaving for fixed removal and return orders.

```sh
make -C research
make -C research test
# Both inputs must sort the same $ARG.
research/wave 10000 12 --seed-file best.txt \
    --candidate-file wave-model.txt --multi-file wave-multi.txt \
    $ARG < patched.txt > wave.txt
./checker $ARG < wave.txt
wc -l patched.txt wave.txt

# A model-only or multiple-phase candidate might be longer than the
# incumbent; try unrestricted patching on it before deciding.
research/patch 10000 12 --plateau $ARG < wave-model.txt > wave-model-patched.txt
./checker $ARG < wave-model-patched.txt
```

The stdout result never exceeds the validated incumbent. Optional candidate
files may contain longer verified solutions (or be empty if no candidate
exists); check that they are nonempty and keep filenames distinct before
patching. `--inverse` runs the evolutionary search on the inverse
permutation and maps the result back. The research input limit is 2000.

See [interleaved push schedules](docs/wave_search.md) for representation,
DP invariants, tests and benchmark results. The C solvers are unchanged.

### Learning experiment

Train outside the C submission; only NumPy is required (Python 3.10+).

```sh
python3 -m pip install -r research/requirements.txt
python3 research/train.py --n 100 --walks 30 --steps 100 --traces 18 --warmup 60 --bellman 10 --output research/model100.txt

python3 benchmarks/benchmark.py --sizes 100 --cases 10 --beam --width 32 --branch 8 --model research/model100.txt --pdb 5
```

For exact-label learning / held-out error at small n, use `--n 5 --exact-samples 500` after building `research/exact`. Model weights are generated locally and ignored by Git.

## Repository

```text
include/      # Common C declarations
src/          # C parser, stacks, operations, algorithms and main
bonus/        # checker_bonus.c
research/     # C++ exact/beam/optimizer, Python trainer
tests/        # Independent semantic tests
benchmarks/   # Reproducible benchmark and raw results
docs/         # Research plan and initial results
```

## Roadmap

- [x] C stack operations, parser, mandatory solver, and checker
- [x] Exact BFS for n ≤ 5 in C and n ≤ 8 in C++
- [x] Multiple deterministic strategies and local equivalent rewrites
- [x] PDB projection lower bound and reinsertion beam search
- [x] Experimental diffusion-distance / Bellman MLP training and C++ inference
- [x] Initial reproducible tests and ablations
- [ ] Full Norminette and leak checks in the 42 environment
- [x] Multi-start distribution / rollout / exact insertion-window DP / iterated order search (initial implementation)
- [x] Learning to Rank with query-level rollout targets, adaptive portfolio allocation and initial ablations
- [x] Joint removal/circular-order/reinsertion memetic search and differential tests
- [x] Inverse-permutation search, dual-population migration, symmetric seeding
- [x] Unrestricted local trajectory patching, bidirectional search and multi-source collisions
- [x] Interleaved PB/PA genome with exact schedule and event-window DP
- [ ] Improve learned ranking end-to-end utility and larger-budget ALNS
- [ ] Improve feature representations and learned cost model
- [ ] Same-input and matched-runtime comparison with reference solver
- [ ] Reach the competitive medians (100: <350, 500: <2900), then stretch targets (<330/<2600)

## Resources

- [An Upper Bound for Sorting Rn with LRE](https://arxiv.org/abs/2002.07342)
- [CayleyPy RL](https://arxiv.org/abs/2502.18663)
- [aaax8/push_swap](https://github.com/aaax8/push_swap) — external performance reference.
- 42 Push_swap subject and supplied checker.
- AI usage: ChatGPT assisted with mathematical formulation, implementation of the initial C/C++/Python code, tests, benchmarks, and documentation. The author should review and understand the code and verify compliance with the current 42 subject before defense. No claim is made that the experimental algorithm is novel or provably optimal at large n.
