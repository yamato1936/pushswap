# Initial implementation results

## C solver (mandatory + bonus)

Build: `cc -Wall -Wextra -Werror -O2`. Test input: unique signed-32-bit integers, 100 cases for each size, PRNG seed 42 + input size. Every output was validated by the independent Python simulator and the supplied Linux checker.

| n | Cases | Mean | Median | Min | Max | P95 | Mean wall seconds | Threshold pass |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 100 | 481.66 | 482 | 451 | 506 | 500.1 | 0.0217 | 100/100 |
| 500 | 100 | 3842.44 | 3845 | 3594 | 4121 | 4035.9 | 0.4556 | 100/100 |

The C solver tries multiple circular LIS anchors and distribution methods (cost-based insertion, sweep and chunks), followed by joint-rotation greedy insertion. Actual effective instructions are logged, and adjacent equivalent operations are reduced. The shortest valid candidate is emitted.

These results satisfy the given full-score instruction thresholds on the tested inputs, but do **not** imply that a 125-point evaluation is guaranteed or that the reference solver has been surpassed. Runtime measurements are machine-specific.

Raw results: [c_baseline.csv](../benchmarks/results/c_baseline.csv).

## C++ research solver

Same first 10 cases of the 100-element benchmark. Width 32, branch 8, PDB size 5. Beam search reconstructs the splitting phase of the incumbent C solution, searches reinsertion paths with a cumulative-cost score, and applies up to two passes of exact local 3-to-2 instruction rewriting; it always retains a verified incumbent.

| Variant | Cases | Mean | Median | Max | Improvements vs. C | Mean saved moves |
|---|---:|---:|---:|---:|---:|---:|
| C baseline | 10 | 480.60 | 483.5 | 494 | — | — |
| Beam + PDB + local optimizer | 10 | 473.40 | 470 | 494 | 7/10 | 7.2 |
| Learned beam + PDB + local optimizer | 10 | 477.60 | 479 | 494 | 7/10 | 3.0 |

**The learned model did not outperform the deterministic beam in this small experiment.** Neither variant is close to the reference median of 363 yet. The PDB bound can be weak at large n; it is combined with the trivial B-size lower bound.

Raw results: [beam_100.csv](../benchmarks/results/beam_100.csv), [learned_beam_100.csv](../benchmarks/results/learned_beam_100.csv).

Training command for the 100-element model:

```sh
OPENBLAS_NUM_THREADS=1 python research/train.py --n 100 --walks 30 --steps 100 --traces 18 --warmup 60 --bellman 10 --output research/model100.txt
```

The training set comprised 4,972 distinct states. Training upper-bound-label MAE was 15.362 after warm-up and 28.654 after Bellman updates; that is not ground-truth shortest-distance MAE. The learned model should be treated as an experimental ranking function.

Small exact-label evaluation: for n=5, 541 training states, disjoint exact BFS holdout, warm-up MAE 1.324 and final MAE 0.850 moves. Command:

```sh
python research/train.py --n 5 --walks 10 --steps 50 --traces 0 --warmup 30 --bellman 8 --exact-samples 500 --output research/model5.txt
```

## Correctness and limitations

- All initial permutations of size 1–5 were compared with independent exact BFS; all returned optimal lengths.
- C++ reverse BFS for n=8 found all 362,880 states; A-only worst optimal length 16 and mean 11.5904.
- Independent tests cover invalid/duplicate/overflow input, whitespace and integer boundaries, strict bonus instruction parsing, empty/already sorted inputs, random and edge cases, and projection properties.
- ASan/UBSan smoke tests were run, including a separate wrapped malloc/free allocation-count check and injected allocation failures. LeakSanitizer is blocked by ptrace restrictions in the execution environment, so final leak checks on the 42 machine remain necessary.
- Norminette is unavailable in the execution environment. Actual Norm compliance and defense eligibility have not been certified.
- No external ML dependencies are linked into the C solver. The Python trainer needs NumPy; the model is loaded by the separate C++ solver only.
- The current beam explores a single baseline partition, not the full state graph. Further research should diversify the initial partitions, train better cost models, use stronger insertion-order optimization, and evaluate hundreds of held-out cases against the actual reference solver at matched time budgets.
