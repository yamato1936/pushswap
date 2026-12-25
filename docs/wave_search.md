# Wave search: interleaved removal and return

## Representation

The initial A is a circular permutation. Choose a nonempty retained
circularly increasing subset K; every rank x outside K has a removal
event PB(x) and a later return event PA(x), exactly once each. Earlier
genomes required all PB events before all PA events. The new model allows
any interleaving satisfying the pairwise precedence constraints.

Define two static circular reference orders:

- B contains all moved ranks in an arbitrary circular order C.
- A contains the original slot x of every rank, plus the returned slot
  n+x for each moved rank. Its projection onto original slots is the
  initial circular order; its projection onto retained original slots
  and all returned slots is the final ascending circular order.

Such an A circle is a merge of original outgoing slots and ascending
incoming slots between consecutive retained anchors. During execution
only some slots are occupied. A PB deletes the original slot and
inserts the rank before its active successor in C. A PA deletes the B
slot and inserts the returned slot before its active successor in A.
The retained anchors keep A nonempty. After all events, the final A
projection is sorted circularly, so a final rotation completes sorting.

The same sorted two-phase path is representable in this model if it
satisfies the original circular backbone and fixed B circle constraints.
The model permits multiple push phases, but is not unrestricted:
ranks cannot be removed twice, and arbitrary swaps are not included.
Verified primitive paths outside the model can remain the incumbent.

## Exact candidate cost

Fenwick trees over A and C reference positions track occupied slots.
Two rotations bring the source slot to the top and the destination
to its active successor; choose the least expensive combination of
forward/reverse rotations (including simultaneous rotations), then
push. This gives exact macro cost for the specified circles and events
in O(n log n) time. The reconstructed operations are replayed to verify
correctness before acceptance.

An existing compatible path can be extracted by inserting each
new reference slot immediately before its active successor. Removed
slots remain in the reference circle. Actual swaps on stacks larger
than two and repeated removals are rejected conservatively. The
extracted candidate is accepted only if its reconstructed cost does
not exceed the source path.

## Optimal interleaving DP

Let P and Q be fixed removal and return orders. In cell (i,j), exactly
the first i PB events and first j PA events have occurred. A cell is
feasible iff every returned rank in the Q prefix has been removed in
the P prefix. This determines every occupied slot of both circles.
The last event type (PB or PA) determines both physical tops:

- PB: top of A is the active successor of the removed original slot,
  top of B is the just-pushed rank.
- PA: top of A is the just-returned slot, top of B is the active
  successor of the removed B slot.

Hence D[i,j,last] is sufficient. Transition to the next PB or feasible
PA, adding the exact paired rotation and push cost. The DP has O(r²)
states, r=|P|=|Q|. With row-wise Fenwick updates and counts the
implementation uses O(r² log n) time and O(r²+n) memory, including
parent pointers. The fixed last return rank determines the final
alignment cost. This is a provably optimal schedule for fixed P,Q
and both circles, not a global push_swap optimum.

An additional exact subset DP reorders windows of up to 12 arbitrary
events. The occupied slots depend only on the executed mask; the
last event determines the stack tops. Enforce pairwise PB→PA
dependencies inside the window. Fix the window's last event so the
state at its end is unchanged and the suffix remains valid. The
mask transition costs use precomputed circular ranges and popcounts.
Complexity O(k² 2^k) after preparing the prefix and edges.

## Search

Seed from forward/inverse C portfolios, the supplied incumbent and
any provided compatible seed files. Maintain diverse B circles.
Mutations alter event order (including early returns), B-circle order,
the temporary/returned slot merge, retained set, and fixed P/Q orders.
Periodic exact schedule DP and event-window DP optimize the candidates;
annealing permits small uphill moves, and restarts use the elite.

The best verified primitive path remains separate from the evolutionary
population. Optional --candidate-file and --multi-file write the best
represented candidate and best represented multi-phase candidate,
respectively, even when longer than the incumbent. These can be passed
to the unrestricted patch solver in a subsequent step. Stdout never
regresses. Candidate paths must be distinct from input seed filenames
and stdout; absent candidates produce an empty sidecar. --inverse
orients all inputs and outputs consistently. Time budget is approximate,
and seed/DP cutoff depends on CPU speed. For large n one DP call can
exceed the remaining time budget; research input is limited to 2000.
The C mandatory/bonus programs are not modified.

The reported dp_savings statistic sums per-call reductions within the
model (including resetting order to a two-phase schedule). It is not
the number of instructions removed from the incumbent. model_best
and multi_best describe raw model paths before the final generic
peephole optimizer. push_runs counts maximal PB/PA runs ignoring
rotations and swaps.

## Tests and initial results

```sh
make -C research test
python3 benchmarks/compare_wave.py --n 100 --cases 4 --budget-ms 1500 --warm-ms 1000
python3 benchmarks/compare_wave.py --n 500 --cases 3 --budget-ms 1500 --warm-ms 1000
```

Unit tests cover 240 exhaustive fixed-order schedule oracles, 135 larger
random states, 156 exhaustive event-window oracles, reconstruction and
trace extraction. In the final seeded test run 186/375 schedules chosen
by the exact DP involve more than two push runs.

Matched-budget comparison: all variants use the same one-second
memetic warm start and then 1.5 seconds each (population 12, seed 43).
All results passed the independent Python verifier and C checker.

| n | Cases | Incumbent median | Continued memetic | Wave |
|---:|---:|---:|---:|---:|
| 100 | 4 | 439 | 433 | 435.5 |
| 500 | 3 | 3728 | 3718 | 3682 |

Wave was worse in 3/4 and tied 1/4 at n=100, but won 3/3 at n=500.
For n=100 case 0, the wave result improved 435 to 421 and changed
push runs from 2 to 6. The continued two-phase search reached 417
on the same input. The 500-element winning paths still used two runs.
Thus the n=500 gain is not evidence that interleaving alone accounts
for the improvement: symmetric seeding and new neighborhoods also
differ. These are small CPU/time-dependent samples, not a claim of
superiority to the external reference.

On a stronger single n=100 incumbent of 414 moves (after memetic and
patching), the five-second forward wave run retained 414; raw best
model 417 and best multi-phase model 418. This motivated exposing
model-only candidate files for subsequent patching.

Raw data: [100](../benchmarks/results/wave100.csv),
[500](../benchmarks/results/wave500.csv).

Continuing that same stronger 414-move trace for five seconds in
inverse orientation produced a verified 414-move raw model with
four push runs (the stdout incumbent remained the original 414).
Patching the model candidate for another three seconds reduced it
to **409 moves**, with four push runs still present. This is a single
staged smoke experiment, not a controlled matched-budget aggregate,
but demonstrates that a multi-phase candidate can open a new
shortening opportunity even when the wave-only objective ties.
