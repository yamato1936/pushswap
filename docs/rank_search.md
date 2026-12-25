# Learned sibling ranking and adaptive allocation

## Motivation

The first distance-estimation MLP (random-walk pretraining + Bellman updates) did not improve the end-to-end beam search. The next iteration treats candidate selection as a **relative ranking problem**, preserving the established valid-incumbent invariant.

## Query-level teacher labels

Starting from a verified Multi-start/Window DP solution, extract its cyclically ascending A partition and the order of PA queries. At sampled states, take the cheapest immediate candidates (and the teacher's actual next rank if excluded from that list).

For candidate x, compute two valid completion costs:

1. Force x to be inserted first and follow the teacher's remaining insertion order with x removed from its former location.
2. Force x to be inserted first and then complete the child by greedy rollout.

The teacher label is the minimum of these achieved completion lengths, including final alignment. These are upper bounds within the macro-action family, not ground-truth global graph distances. Ranking labels are compared only among siblings in the same state.

The ranker uses 24 engineered features, including immediate joint-rotation cost, relative cost, signed rotation choices, remaining B fraction, relative rank and circular-neighbor gaps, and exact one-step costs to a bounded neighborhood of successor/predecessor ranks.

At a state with candidate x at position j, the position of another rank y in the future A is the number of present A ranks in the circular interval [x,y), including x after insertion. The future B position follows directly from the circular order with x removed. These quantities can be computed without copying and replaying the candidate state. The differential tests compare this closed-form next-cost feature with actual macro transitions.

## Pairwise model

For two candidates from the same state, g (lower achieved teacher cost) and b (higher), learn a score s(x) such that s(g) < s(b) using the logistic loss:

$$
\mathcal L(w)=\sum_{(g,b)}\alpha_{gb}\log(1+\exp[-(s_w(b)-s_w(g))])+\lambda\|w\|_2^2.
$$

Here s is linear over standardized features and the pair weight increases with the observed cost difference up to a cap. Input-level train/validation separation prevents sibling states from the same input appearing on both sides.

The inference model is an opt-in C++ dot product. Each parent keeps the cheaper immediate half of its branch slots, and the remaining slots are filled by the model-ranked candidates from a larger immediate-cost shortlist. The global beam continues to use actual accumulated commands and concrete short rollout costs, because pairwise scores are not calibrated across states.

## Adaptive multi-start

`--adaptive` races a larger portfolio (up to 3 × STARTS) before selecting beam starts. It includes diverse circular B adjacencies, not merely copies whose initial stack tops differ. Partition racing uses a bounded exact-window sweep. The best candidates receive beam time weighted by their observed solution costs.

All shortlisted partitions remain available during the order-improvement phase. A UCB-inspired allocation policy combines current solution quality, observed improvement per millisecond, and exploration. Each arm receives initial/periodic forced exploration. The original nonadaptive mode remains the default.

## Adaptive large-neighborhood search (experimental)

`--alns` adds regret-2 insertion-order repair. Destroy a handful of randomly selected or expensive PA queries, evaluate insertion slots in the retained backbone using partial-order Fenwick cost, and insert the rank for which the difference between its best and second-best placement is largest. For large inputs, sample insertion slots. A complete order is then evaluated and any emitted improvement is replay-verified.

If a rank model is loaded, `--alns` also sometimes uses it to guide greedy reconstruction, among candidates within two immediate moves of the cheapest choice. These are experimental search operators, not exact search or guaranteed improvements. The default multi remains unchanged.

## Build, train and run

```sh
make
make bonus
make -C research
make -C research test

# A small 100-element example model is committed at research/models/rank100.txt.
# Regenerate it with NumPy:
OPENBLAS_NUM_THREADS=1 python3 research/rank_train.py --n 100 --cases 32 \
  --teacher-ms 400 --stride 6 --candidates 24 --seed 1701 \
  --output research/models/rank100.txt --dataset research/rank100.npz

ARG=$(shuf -i 0-99999 -n 100 | xargs)
./push_swap $ARG > baseline.txt
research/multi 5000 128 8 4 2 --adaptive --alns \
  --rank-model research/models/rank100.txt $ARG < baseline.txt > ranked.txt
./checker $ARG < ranked.txt
wc -l baseline.txt ranked.txt

# Reproducible paired ablation, on a different input seed:
python3 benchmarks/compare_rank.py --n 100 --cases 8 --budget-ms 2000 --checker ./checker
python3 benchmarks/compare_rank.py --n 100 --cases 8 --budget-ms 2000 --alns --only adaptive alns rank_alns --checker ./checker
python3 benchmarks/compare_rank.py --n 500 --cases 5 --budget-ms 2000 --adaptive-only --alns --checker ./checker
```

A model trained on 100 elements is not assumed to generalize to 500. Train a separate model with `--n 500`, a larger teacher budget, and a larger sampling stride (e.g. 30). The optional `--seed N` on multi varies order-search randomness. All approximate time-bounded searches may produce different results across machines or runs.

## First ranking experiment

- Teacher inputs: 32 (26 train, 6 validation), signed int32 values sampled without replacement.
- Generated candidate observations: 9,400.
- Training sibling pairs: 31,308.
- Validation groups: 84.
- Training seed 1701, input RNG seed 1801, no evaluation inputs in training.

| Ranker | Mean regret (moves) | Top-1 accuracy | Pair accuracy |
|---|---:|---:|---:|
| Immediate command cost | 0.786 | 79.8% | 91.2% |
| Immediate + two-step rollout | 2.143 | 66.7% | 82.7% |
| Learned linear pairwise model | 0.417 | 85.7% | 91.5% |

Regret is the chosen candidate's achieved completion label minus the minimum label in the same candidate group. The lower value demonstrates better held-out **ranking against these labels**, not necessarily shorter final solver outputs or closer estimates of the unrestricted optimum.

## First end-to-end ablation

Eight held-out 100-element inputs with seed 2027+n, approximately 2 seconds per variant. Each shares its own verified C incumbent. All outputs passed the supplied Linux checker.

| Variant | Median | Mean | Min | Max | Wins/ties/losses vs multi |
|---|---:|---:|---:|---:|---:|
| C baseline | 476 | 478.25 | 459 | 508 | — |
| Existing multi | 446 | 445.88 | 436 | 454 | — |
| Adaptive allocation | 442 | 441.12 | 425 | 454 | 5/2/1 |
| Ranker only | 446.5 | 445.88 | 436 | 454 | 1/6/1 |
| Adaptive + ranker | 442 | 441.75 | 424 | 453 | 5/1/2 |

The ranker alone did not improve end-to-end mean commands in this small trial, despite improving its supervised ranking metric. Adaptive allocation is the more promising component in this ablation. Do not confuse holdout ranking accuracy with solver quality.

Raw data: [rank_ablation100.csv](../benchmarks/results/rank_ablation100.csv).

Tests: research window/next-cost differential tests and 40 large order-cost tests; sorted, small, reverse and random solver tests with optional flags. The C mandatory/bonus build is unchanged.


## Regret-2 ALNS ablation

Second paired run (same 8 held-out inputs, fresh time-bounded runs; small timing/iteration differences can change the baseline result). All outputs passed the independent simulator and supplied Linux checker.

| Variant | 100-element median | Mean | Min | Max | Win/tie/loss vs multi |
|---|---:|---:|---:|---:|---:|
| Existing multi | 445.5 | 445.75 | 436 | 454 | — |
| Adaptive | 443 | 440.62 | 426 | 450 | 5/1/2 |
| Adaptive + ALNS | 433.5 | 432.38 | 405 | 443 | 8/0/0 |
| Adaptive + ALNS + ranker | 436.5 | 435.12 | 405 | 448 | 7/0/1 |

The model-free Adaptive ALNS had the lowest mean and median in this experiment, about 2.7% lower median than existing multi, at similar ~2.01-second search time. The ranked variant did not beat model-free ALNS on aggregate.

Five 500-element held-out inputs, 2 seconds, **no rank model**:

| Variant | Median | Mean | Min | Max | Win/tie/loss vs multi |
|---|---:|---:|---:|---:|---:|
| Existing multi | 3696 | 3661.60 | 3551 | 3768 | — |
| Adaptive | 3674 | 3650.60 | 3524 | 3766 | 4/0/1 |
| Adaptive + ALNS | 3692 | 3662.80 | 3534 | 3761 | 3/0/2 |

The expensive regret repair did not help 500 elements on this very small 2-second experiment. Adaptive alone is the safer starting point there. Allocation and ranking are opt-in; do not treat these small-sample means as guarantees or a comparison to the external reference.

Raw data: [100-element ALNS ablation](../benchmarks/results/alns_ablation100.csv), [500-element ALNS ablation](../benchmarks/results/alns_ablation500.csv).

Next bottlenecks: adaptive neighborhood sizing for larger n, faster insertion-order delta evaluation, initial A/B partition reconstruction, and whether observed search reward can train a stronger operator-selection model.
