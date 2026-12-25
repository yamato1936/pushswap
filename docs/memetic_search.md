# Joint memetic search

## Representation

A previous multi/ALNS search modifies query order Q while keeping the split and the circular B order fixed. The new research solver models three permutations of the same removed rank set R:

- P: removal order (PB phase)
- C: circular order of B
- Q: insertion order (PA phase)
- K: complement of R, a nonempty circularly increasing subsequence of the initial A

C is canonicalized by rotating its smallest member to the front. The physical top of B is determined by the last PB. At each PB, rotate A to the chosen rank and B to its successor in C among the elements already in B, then push. At each PA, rotate B to the chosen rank and A to its successor in ascending rank order, then push. Finally rotate A to rank zero.

This represents only two-phase rotation-and-push paths with a nonempty retained subsequence; arbitrary swaps, extra push phases and more general paths are not represented. The verified incumbent remains a fallback even when it is not representable.

## Exact evaluation within the macro family

For stack sizes m and k and desired forward indices i and j, let the two signed choices be i and (i-m), and j and (j-k), with zero unchanged. The cheapest paired rotation has cost max(abs(a),abs(b)) if their signs agree; otherwise abs(a)+abs(b). Add one for the push.

Fenwick trees over original A positions and circular C indices count present elements during removal; a rank-indexed Fenwick tree replaces the original-position tree during reinsertion. Top indices are anchors in the underlying circles, even when an anchor has just been removed. Circular range counts give the exact rotation distances. A candidate costs O(n log n) time and O(n) auxiliary space. The score is an exact cost for the specified macro path, not a lower bound on unrestricted push_swap.

When a candidate beats the global incumbent, reconstruct its primitive operations, cross-check the score, and replay the full path before accepting. The final peephole optimizer also preserves validity and cannot increase the incumbent length.

## Evolution and local search

Seed the population from multiple C solutions and the supplied incumbent where representable, with random circular-LIS/greedy seeds when time allows. Select diverse circular B orders among good seeds. Mutate P, C and Q by swaps, relocation and reversal, and occasionally alter K or reconstruct one phase greedily. Order crossover repairs both parents to a common removed set. A low-temperature acceptance rule permits small uphill steps; stagnant lineages are restarted from perturbed elites or fresh seeds.

Exact fixed-last window DP can optimize Q. It also optimizes P after swapping stack roles and relabeling ranks by C, holding the first PB fixed. A window's final state is unchanged when only its order changes and its last push stays fixed. That preserves the remaining path cost across both phases. DP width is 7–10 during the evolutionary loop.

Neither a global optimum nor superiority to the external solver is guaranteed. This stage deliberately changes the search space rather than further tuning the rank model.

## Reproduction

```sh
make
make -C research
make -C research test
python3 benchmarks/compare_memetic.py --n 100 --cases 6 --budget-ms 1500 --warm
python3 benchmarks/compare_memetic.py --n 500 --cases 4 --budget-ms 1500 --warm
```

The tests compare Fenwick cost to primitive reconstruction, verify extraction, fixed-last DP monotonicity in both phases, crossover/keep mutation, and greedy reconstruction on 720 random states of sizes 3, 5, 10, 30, 100 and 500. The benchmark validates every output with both the independent Python verifier and the C checker. Time budget is approximate and the number of trials depends on CPU speed; seeded time-limited searches are not bitwise reproducible across machines. Warm uses a second time budget on top of multi, so compare it as an incremental stage, not as a matched-time competitor.

## Initial paired results

One CPU, 1.5-second budget per solver, Python RNG seed 2027+n,
signed 32-bit unique integers. Population 12, memetic seed 42; multi
uses width 128, branch 8, 4 starts, rollout depth 2. All outputs
passed both verifiers. Warm runs multi and then memetic for a further
1.5 seconds.

| n | Cases | C median | Multi median | Memetic median | Warm median |
|---:|---:|---:|---:|---:|---:|
| 100 | 6 | 480 | 446.5 | 440.5 | 439 |
| 500 | 4 | 3763 | 3642.5 | 3697.5 | 3642.5 |

100: memetic won 5/6 matched-budget comparisons; warm improved
6/6 multi outputs. 500: memetic lost 4/4 matched-budget comparisons;
warm improved 1/4 and tied 3/4. Raw per-case measurements:
[memetic100.csv](../benchmarks/results/memetic100.csv) and
[memetic500.csv](../benchmarks/results/memetic500.csv).

The matched-budget median gain for n=100 is only 6 instructions;
the n=500 result does not justify replacing multi. The external
reference medians (363 and 2970 in the user's reported samples)
remain well ahead; neither these small samples nor different
input/runtime conditions establish a direct competitive comparison.
The next bottleneck is large structural moves and evaluation throughput,
not just increasing time spent on the same neighborhood.
