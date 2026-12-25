# Inverse-permutation symmetry

Let p be the rank permutation in stack A, with B empty, and let e be the
identity permutation. Let W be a word of push_swap operations with W(p)=e.
Operations depend on stack positions and sizes, not rank labels. Relabel
every rank x by p^-1(x); the same W maps e to p^-1. Thus the inverse word
W^-1 sorts p^-1. Reversing the order of instructions and inverting each
instruction constructs W^-1. This establishes equality of the unrestricted
optimal distances d(p,e)=d(p^-1,e).

The inversion pairs are pa/pb, ra/rra, rb/rrb and rr/rrr; sa, sb, ss are
self-inverse. Push instructions on an empty source are not reversible
edges, so remove these no-ops before reversing. The other operations
are reversible at their fixed stack sizes, including their no-ops.
Every transformed word is independently replayed and validated.

## Search modes

- **Forward (default)**: previous memetic search on p.
- **Inverse**: translate the supplied incumbent onto p^-1, run the same
  solver there and translate the best word back. The full budget is available
  to that orientation.
- **Dual**: keep two persistent populations on p and p^-1. Spend the
  approximate total budget in alternating slices (20–500ms depending on
  budget). When one population improves the global solution, translate
  and inject it into the other orientation. Keep the complete word even
  when it cannot be decomposed into a two-phase genome. If representable
  and competitive, it replaces a worse individual. Population size is
  per orientation, not total, while time budget is shared.
- **Symmetric seeds**: split the initialization budget between the native C
  portfolio and the inverse C portfolio. Translate inverse solutions and
  seed a single forward population; retain the best verified word.

Inverse search is not an enlargement of the unrestricted operation graph,
nor a meet-in-the-middle shortest-path proof. It exploits an exact symmetry
to generate different heuristic seeds and search trajectories. A translated
two-phase genome path is still two-phase, possibly with different rank labels
and optimal macro decompositions; paths with swaps may not be representable.

All modes retain the supplied verified incumbent and finish with the existing
non-increasing peephole optimizer. Timing is approximate, including final
replay/optimization overhead; the number of trials is CPU-dependent.

## Testing

```sh
make -C research test
python3 benchmarks/compare_symmetry.py --n 100 --cases 6 --budget-ms 1000 --warm-ms 1000
python3 benchmarks/compare_symmetry.py --n 500 --cases 4 --budget-ms 1000
```

The symmetry unit test exhausts all 873 permutations for n=1..6 using an
exact BFS oracle, including distance equality and deliberate empty-source
pushes. It also tests 100 randomly generated valid paths at n=100 and
n=500, inverse round-trip and replay validity. The benchmark checks all
output with both the independent Python verifier and the C checker.

## Initial matched-budget results

Six 100-element and four 500-element signed 32-bit random inputs, Python
seed 2027+n, population 12 per orientation, one second per mode on one CPU.
For n=100 all four modes receive the same one-second forward-memetic
warm start; n=500 starts from the C solution. Thus the warm-start cost is
equal for the n=100 modes. All outputs passed both checkers.

| n | Cases | Incumbent median | Forward | Inverse | Dual | Symmetric seeds |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 6 | 445.5 | 443.5 | 438.5 | 441.5 | 435.5 |
| 500 | 4 | 3763 | 3699.5 | 3692.5 | 3677.5 | 3728.5 |

At n=100, inverse wins 5/6 head-to-head against forward, dual 3/6
(with one tie), symmetric seeds 2/6 (with one tie). Inverse also has
the lowest mean (435.17), though symmetric seeds has the lower median.
At n=500, dual wins 4/4 over forward, inverse wins 2/4 and symmetric
seeds wins 0/4. The samples are small and the results are CPU/time-budget
dependent. In particular, the C enumeration cutoff can change the
initial portfolio appreciably at n=500. These are initial directional
results, not evidence that any mode beats the external reference
or always improves an already strongly optimized incumbent.

Raw data: [100](../benchmarks/results/symmetry100.csv),
[500](../benchmarks/results/symmetry500.csv).
