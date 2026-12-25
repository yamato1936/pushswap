# Multi-start rollout search and exact insertion-window improvement

## Goal

The first learned heuristic was slower and less effective than the ordinary beam in the initial paired experiments. The second research iteration improves the search space and creates a better foundation for later ranking-model training. It does not replace the mandatory C executable or claim a new learned model.

## Search

`research/multi` takes an incumbent operation list on stdin. The incumbent must be valid. It always outputs a verified command sequence at least as short as the incumbent.

```
multi MILLISECONDS WIDTH BRANCH STARTS ROLLOUT_DEPTH INT... < baseline.ops
```

- **Multi-start:** enumerate the existing C solver's circular-LIS / sweep / chunk / greedy distribution strategies, extract the states just before the first PA, deduplicate them, and retain the strongest candidate partitions. A must be cyclically ascending; B can have arbitrary order.
- **Exact-window sweep:** reoptimize overlapping windows of a fixed insertion query order, preserving the last rank of each window.
- **Macro beam:** first shortlist candidates by accumulated actual command cost; optionally evaluate a bounded number of immediate future greedy insertions. Periodically roll out to a complete verified solution.
- **Iterated order search:** alternate relocations, swaps, exact-window optimization, and random partial destruction of the insertion order followed by greedy reconstruction. Keep the best solution across partitions, accepting equal or improving local moves and perturbing stalled searches.
- **Anytime incumbent:** retain a valid solution at every stage. Time is an approximate search budget, not a strict process deadline; the final bounded peephole optimizer and verification take additional time. The search has a fixed RNG seed, but time-bounded iteration counts vary across machines.

The new command does not use the learned MLP or PDB. The original research/beam remains available unchanged for comparisons and model inference.

## Structural observation

The PA phase preserves the circular ascending order of A and the circular relative order of B. Fix a subset of ranks that have already been moved from B to A, and fix the last rank inserted.

- A contains the original ranks plus the subset. Its top is the last inserted rank.
- B contains the original circular sequence with those ranks removed. Its top is the first surviving element after the last inserted rank in that original circle.

Therefore, within this restricted macro-action family, the full state after a query prefix is determined by the inserted subset and the last inserted rank. The order of earlier insertions is irrelevant to the resulting state.

This observation yields two optimizations.

### Fast evaluation

Fenwick trees track A's present ranks and B's surviving positions in its original circular ordering. For each requested rank, the distances to its A insertion target and to its position in B are circular interval counts. The actual least rotation cost including joint rotations plus PA is computed directly.

Evaluating an insertion order takes O(n log n) rather than O(n²) vector scans and rotations. The cost-only evaluation is cross-checked against full primitive reconstruction and the checker.

### Fixed-last exact window DP

Let W be a window of k distinct ranks to insert. A DP state (S, l) stores the shortest macro-command cost to insert subset S of W, ending with rank l. Starting with the supplied window start state, transition by inserting x outside S:

$$
D[S\cup\{x\},x]=\min_{l\in S}\left(D[S,l]+c(S,l,x)\right).
$$

The rotation costs can be computed from precomputed interval counts and bit masks. The last element of the original window is required to remain the last element, which guarantees the same full end state and leaves the subsequent queries unchanged. Complexity is O(k² 2^k) time and O(k 2^k) space; k ≤ 12 is used.

This is exact over the specified PA/rotation macro family and fixed-last constraint, not over arbitrary Push_swap commands. It is a specific structural extension of the original LRE/CayleyPy research plan.

## Tests

```sh
make -C research test
```

- 100 randomized small windows: compare exact window DP with exhaustive permutations of the window that keep the final rank fixed; also verify primitive/macro equivalence and ending states.
- 40 additional large random order tests (n=100,500): Fenwick evaluation versus reconstructed instruction count, successful replay, and closed-form prefix state reconstruction.
- Small, sorted, reverse and random inputs verified against the checker. The C mandatory and bonus executables are unchanged.

## Reproducible experiment

```sh
make && make bonus && make -C research
python3 benchmarks/compare_search.py --n 100 --cases 10 --budget-ms 2000 \
    --old-width 512 --old-branch 16 --checker ./checker
python3 benchmarks/compare_search.py --n 500 --cases 5 --budget-ms 2000 \
    --old-width 72 --old-branch 6 --checker ./checker
```

Each variant starts with exactly the same cached C incumbent. This is a paired, small-sample experiment and not a comparison with the external reference solver. The C generation time is excluded from the search-only timings for both solvers; the new solver's additional partition enumeration is included.

## Initial paired experiment (search-only wall time)

Fixed seed 2026+n; 100 elements × 10 cases, 500 elements × 5 cases. Multi parameters: 2,000 ms, width 128, branch 8, 4 starts, rollout depth 2. Old beam: width 512 / branch 16 (100), width 72 / branch 6 (500), PDB size 5. All outputs passed the independent Python verifier and supplied Linux checker.

| n | Cases | C median | Previous beam median | Multi median | Previous beam mean seconds | Multi mean seconds | Multi wins |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 10 | 484.5 | 477.5 | 444 | 2.134 | 2.008 | 10/10 |
| 500 | 5 | 3752 | 3741 | 3628 | 2.177 | 2.047 | 5/5 |

- 100: multi mean 445.10, min 422, max 469; median reduction vs previous beam 7.02%.
- 500: multi mean 3655.20, min 3614, max 3780; median reduction vs previous beam 3.02%.
- Budget-limited results can vary slightly across machines and runs. Similar wall time was measured, not an identical deterministic number of expansions; no claim of statistical significance is made.
- The 500-element old width-32 trial used only ~0.9 s (not a comparable budget), so its data is included separately but is not used in the above table.

Raw CSVs: [100 elements](../benchmarks/results/multi_100.csv), [500 elements](../benchmarks/results/multi_500.csv), [500 elements, old width 32](../benchmarks/results/multi_500_width32.csv).

## Next steps

- Generate query-level training labels using full greedy rollouts and exact-window-improved solutions; predict relative rankings of sibling macro-actions rather than random-walk lengths.
- Ablate the initial-partition portfolio, rollout depth, exact-window sweep, and iterated order search individually under equal budgets.
- Improve the initial A/B partition and explore stronger noncontiguous destroy/repair.
- Target the external reference performance on a larger held-out set; current results are still above 363/2970.
