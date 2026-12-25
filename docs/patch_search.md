# Unrestricted trajectory patching

## Motivation

The memetic genome encodes a path made of one removal phase and one
reinsertion phase, using a circularly increasing retained subsequence.
Its neighborhoods cannot directly introduce additional push phases or
arbitrary swaps into a solved path. Instead of changing the genome,
we take an already verified primitive operation trace and search
locally in the full state graph.

Let S_i be the state after the first i instructions of a valid trace.
If a word V transforms S_i to S_j and |V| < j-i, replacing the original
subsequence leaves the suffix unchanged and reduces the total length.
All eleven operations are legal search edges (except no-ops, which never
help a shortest path). Neither the number nor order of PA/PB is restricted.

## Fast graph representation

Each stack is a circular doubly linked list with a distinct sentinel.
A complete state is uniquely encoded by its directed successor edges,
including the sentinels. Every primitive changes only a constant number
of links. Rings support constant-time step and undo; vector copies are
not required per search node.

Maintain two independently mixed 64-bit XOR fingerprints of the
successor edges and update only changed links. These fingerprints are
used for duplicate elimination and frontier matching. A hash collision
could suppress a candidate, so enumeration completeness is conditional
on absence of collisions. It cannot cause an incorrect output: every
candidate bridge is replayed against its exact endpoint, and accepted
full paths are independently replayed against the goal.

For a fixed endpoint let q be the number of ranks in the wrong stack
and e the number of mismatching directed successor edges. At least q
pushes are required. A push changes at most 3 edges, any other
instruction at most 6, giving the admissible lower bound

    h = max(q, ceil((e + 3q) / 6))

Both mismatch counts are maintained incrementally.

## Fixed-window bidirectional BFS

For each selected window, independently build BFS frontiers from
its initial and final states. Expand the smaller frontier, use the
admissible lower bound to prune nodes that cannot reach the opposite
endpoint within the length limit, and join matching fingerprints by
reversing the endpoint-side word. Paths are encoded in 4 bits per
instruction; each BFS node stores its packed word rather than copying
the stacks. Replayed paths recover the mutable ring at expansion time.

Without caps or collisions and within the length limit, completed
bidirectional BFS finds a shortest bridge. Each local search is
subject to a node cap and deadline. The patch scheduler increases
window widths, rechecks overlaps after a shortcut, and caches attempted
unsuccessful endpoint pairs. This remains a heuristic globally, and
incomplete windows may be cached to avoid repeatedly spending the
entire budget on them.

## Multi-source collision index

For a block of trajectory states enumerate overlapping balls of radius
r (0–4) in the full operation graph. When states S_i and S_j reach a
common node at distances u and v, the bridge costs u+v and its savings
are (j-i)-(u+v). For a given node retain the earlier arrival minimizing
i+u; this maximizes the savings of any later arrival at that same node.
Reconstruct and replay before accepting. Within a block this can bridge
segments much longer than a fixed-window search, provided the replacement
is short. Blocks overlap and have a shared node cap. Up to one quarter
of the approximate budget is reserved for this stage (disabled at
collision depth 0).

## Plateau transitions

With --plateau, after a period without shortening, occasionally search
for an alternative *equal-length* bridge. This may move to a different
trace with new opportunities across the window boundary. Repeated
complete traces are suppressed; length never increases. Mixed-push
bridges are counted, but such a bridge may simply cross an existing
phase boundary. The push_runs diagnostic counts maximal PA/PB runs
ignoring rotations/swaps, before and after, so extra phases can be
distinguished from ordinary two-phase shortcuts.

The complete incumbent is checked before search and every accepted
replacement is validated. Memory for trajectory snapshots is O(n*m)
for m operations; local frontier and collision indexes are capped.
The elapsed budget is approximate due to setup, replay and output.
The C mandatory/bonus solvers are unaffected.

## Tests and measurements

```sh
make -C research test
python3 benchmarks/compare_patch.py --n 100 --cases 4 --budget-ms 1500 --warm-ms 1000
python3 benchmarks/compare_patch.py --n 500 --cases 3 --budget-ms 1500 --warm-ms 1000
```

Unit tests cover 16,800 linked-ring transitions against the vector
simulator, 250 random small-state shortest-path queries against an
independent BFS (including unreachable shorter limits), 80 large
random bridges, and 40 multi-source collision queries against an
exhaustive pairwise BFS oracle.

The matched-budget benchmark first generates a common one-second
memetic incumbent. Each variant then receives 1.5 seconds: continued
memetic (seed 43), strict patch without collision indexing, hybrid
patch with radius-3 collision indexing and plateau transitions.
All solutions pass both the independent Python verifier and C checker.

| n | Cases | Incumbent median | Continued memetic | Strict patch | Hybrid patch |
|---:|---:|---:|---:|---:|---:|
| 100 | 4 | 439 | 433 | 436 | 436 |
| 500 | 3 | 3778 | 3755 | 3758 | 3761 |

Every patch run shortened its incumbent, but on these small and weakly
warm-started samples continuing memetic is stronger by median.
Strict patch won one of three matched-budget comparisons at n=500
and none at n=100; hybrid did the same. This does not establish a
benefit for plateau or collision indexing under these short budgets.
Patching is complementary, particularly worth testing on a trace
whose genome-based search has stopped improving. It does not establish
that the external reference has been surpassed.

Raw data: [100](../benchmarks/results/patch100.csv),
[500](../benchmarks/results/patch500.csv).

One additional 100-element smoke experiment on benchmark case 0
(seed 2127): C 469 -> five-second memetic 420 -> five-second hybrid
patch 414. The patch found 6 shortcuts (3 from collision indexing)
and accepted 5 neutral moves. Push runs remained 2 -> 2 in this case,
so the improved path did not require an additional push phase.
This is a single run, not a matched-budget aggregate.
