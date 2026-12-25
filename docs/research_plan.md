# pushswap

**Learning-guided combinatorial optimization for the two-stack sorting problem.**

42 の Push_swap を題材に、LRE の数学的構造と CayleyPy RL の学習型探索を組み合わせ、命令数を最小化するソルバーを研究・実装する。

> Status: Research proposal. アルゴリズムの実装・性能検証はこれから行う。

## Goals

- 42 の mandatory と bonus checker を満点で通過し、125 点を取得する。
- C による提出版と C++ / Python による研究版を分離する。
- [aaax8/push_swap](https://github.com/aaax8/push_swap) のベンチマークを超える。
- 命令数と計算時間のトレードオフを実験的に評価し、再現可能な結果を残す。

### Performance targets

| Input size | 42 full-score threshold (per case) | Reference median | Initial target (median) | Stretch target (median) |
| ---: | ---: | ---: | ---: | ---: |
| 100 | < 700 | 363 | < 350 | < 330 |
| 500 | < 5,500 | 2,970 | < 2,900 | < 2,600 |

参照値は競合実装の提示された500ケースの測定結果（100要素 max/min = 397/338、500要素 max/min = 3,177/2,854）。同一入力・同一条件での再測定が必要であり、本プロジェクトの達成値ではない。42の合格条件は中央値だけではなく、各ケースの正しさと命令数を評価する。

## 1. Problem formulation

入力を座標圧縮し、0 から n-1 までの順列に変換する。

状態は $s=(A,B)$、ゴールは $s^*=([0,1,\ldots,n-1],[])$ とする。標準の11命令を各1コストの遷移とした状態グラフ上の最短経路問題として考える。

$$
d(s,s^*)=\min_{a_1,\ldots,a_k}\{k\mid T_{a_k}\circ\cdots\circ T_{a_1}(s)=s^*\}.
$$

| Operation type | Instructions |
| --- | --- |
| Swap | `sa`, `sb`, `ss` |
| Push | `pa`, `pb` |
| Rotate | `ra`, `rb`, `rr` |
| Reverse rotate | `rra`, `rrb`, `rrr` |

スタック内の順序と分割位置を考慮すると、全状態数は $(n+1)n!$。

| n | State count |
| ---: | ---: |
| 5 | 720 |
| 7 | 40,320 |
| 8 | 362,880 |
| 10 | 39,916,800 |

LRE は単一スタックでの回転・交換を扱う Cayley graph の問題であり、Push_swap ではスタックのサイズが変化する。したがって Push_swap のグラフをそのまま同じ Cayley graph と仮定しない。実際に状態を変える遷移は逆操作を持つが、空スタックなどでの no-op を考慮する。

## 2. Proposed hybrid solver

```mermaid
flowchart TD
    A["Parse and coordinate compression"] --> B["Deterministic baseline"]
    A --> C["Exact BFS / Pattern database"]
    C --> D["Distance-estimator training"]
    B --> D
    B --> E["Initial valid solution"]
    D --> F["Learning-guided macro-action beam search"]
    C --> F
    E --> F
    F --> G["Local path optimization"]
    E --> H["Independent checker"]
    G --> H
    H --> I["Shortest verified solution found"]
```

### 2.1 LRE-inspired structural optimization

LRE（left rotation, right rotation, exchange）を Push_swap の `ra`, `rra`, `sa` に対応させ、単一スタックでの回転と交換の性質を利用する。論文の逆順列向け構成を一般のランダム順列に直接移植するのではなく、局所操作と探索効率の改善に活用する。

- 逆操作の打ち消し（実際に有効な push の逆操作など）
- 独立な A/B 操作の交換可能性
- `ra rb` → `rr`、`rra rrb` → `rrr`、`sa sb` → `ss`
- 局所的な操作列の等価変換と短縮
- 循環昇順を保つ挿入・同時回転のコスト計算
- 重複状態の排除

操作列の変換は同じ始状態から同じ終状態に到達することを検証する。特に no-op を含む push の相殺や、既に昇順の2要素の swap の除外は無条件に安全ではない。

### 2.2 Exact BFS and Pattern Database (PDB)

ゴールから BFS を行い、小規模状態の最短距離を全て計算する。未知のヒューリスティックの精度を評価する ground truth として利用する。

| n | States | Worst optimal length (B initially empty) | Mean optimal length (B initially empty) |
| ---: | ---: | ---: | ---: |
| 3 | 24 | 2 | 1.167 |
| 5 | 720 | 8 | 4.858 |
| 6 | 5,040 | 10 | 7.060 |
| 7 | 40,320 | 13 | 9.306 |

上記は先行の簡易 Python BFS 実験値。リポジトリ内に再現用コードを追加する予定。

大規模な状態から固定のランク集合 P の要素だけを取り出し、順序を保って射影した状態を $\pi_P(s)$ とする。各元の命令は部分問題上の高々1命令（または no-op）に対応するので、

$$
d(\pi_P(s),\pi_P(s^*))\leq d(s,s^*).
$$

複数の PDB の最大値は許容的な下界になる。ただし、下界の単純な加算は一般には正当化できない。大規模入力では下界が弱い可能性もあるため、実験で有効性を確認する。

### 2.3 CayleyPy-inspired distance estimation

モデル $V_\theta(s)$ でゴールまでの残り命令数を推定する。

1. ゴールから non-backtracking random walk を生成し、経路長を教師値として事前学習する。経路長は最短距離ではなく上界である。
2. 小規模 BFS の厳密距離と、大規模 baseline の解経路から得た上界を追加する。
3. Bellman 更新によって距離推定を改善する。

$$
V^*(s)=1+\min_{a\in\mathcal A(s)}V^*(T_a(s)),\qquad V^*(s^*)=0.
$$

学習時は有効な遷移のみを使い、ゴールの値を固定する。既知の有効解の長さで教師値をクリップする方式も比較する。

Candidate features:

- スタック A/B のサイズと相対順序
- 循環的な順序の破綻箇所（breakpoints）
- LIS / circular LIS の長さ
- 挿入候補ごとの回転コスト
- PDB による下界
- スタックサイズで正規化した特徴量

モデルの出力は原則として探索の順位付けに使い、許容的な下界とは区別する。ランダムウォークで生成した状態とランダム順列の分布の違いも検証する。

### 2.4 Macro-action Beam Search

100 / 500 要素では11命令を一つずつ展開すると探索が巨大になる。そのため、複数の命令をまとめた挿入操作などをマクロ操作とする。

例: Aを2回、Bを1回回転してからpushする場合、`ra ra rb pa` ではなく `rr ra pa` を候補にする。

A/B のサイズを m, k、目的位置を i, j（0-indexed）とすると、両スタックをそれぞれ指定位置まで回転する最小コストは、非空スタックについて、

$$
C_{\mathrm{rot}}(i,j)=\min\left\{
\max(i,j),\max(\bar i,\bar j),i+\bar j,\bar i+j
\right\},
$$

where $\bar i=(m-i)\bmod m$, $\bar j=(k-j)\bmod k$.

push を含む候補の実コストは $c(s,a)=C_{\mathrm{rot}}+1$。空のスタックや特殊ケースは別途扱う。

ビーム探索では、累積命令数 $g$ と推定残り命令数を用いて候補の順位を決める。

$$
f(s,a)=g(s)+c(s,a)+V_\theta(T_a(s)).
$$

- 循環昇順の維持を使った挿入候補を優先する。
- Beam width、候補数、探索時間を制限し、候補状態を重複排除する。
- 同じ深さでもマクロ操作の実コストは異なるため、展開回数でなく累積命令数を評価する。
- 必要に応じて swap を含む候補や複数の初期解も比較する。
- マクロ操作への制限・有限幅ビームは最適性を保証しない。
- 常に検証済みの baseline 解を保持し、探索が失敗した場合も正しい命令列を返す。

### 2.5 Local optimization

命令列の部分区間を同じ終状態に到達する短い経路に置き換える。

- Peephole optimization（逆操作の除去、同時操作への結合）
- 短い区間の BFS / bidirectional BFS
- 複数の初期解と再挿入順序の比較
- 最終的な全命令列の独立検証

## 3. Experiment design

同じ固定 seed の入力群を全アルゴリズムで使用する。整数範囲は signed 32-bit、重複なし。

| ID | Variant |
| --- | --- |
| B0 | Radix sort |
| B1 | Greedy insertion (deterministic baseline) |
| B2 | B1 + structural optimization |
| B3 | B2 + macro-action beam search |
| B4 | B3 + PDB |
| B5 | B4 + diffusion-distance model |
| B6 | B5 + Bellman refinement |
| B7 | B6 + local path optimization |

Metrics:

- 100 / 500 要素の平均・中央値・最小・最大・P95 命令数
- Checker success rate（100%必須）
- 42 threshold pass rate（各ケース）
- Wall-clock execution time（P50 / P95）、peak RSS
- 小規模状態での最短距離との差、距離推定誤差、順位相関
- 各要素の ablation と、固定探索時間における解品質

開発時は100ケース程度、最終比較は各サイズ500ケース以上を目安にする。訓練・検証・最終評価用の seed / 入力を分離し、昇順・逆順・ほぼ整列済みなどの adversarial / edge cases も用意する。

## 4. Planned repository structure

```text
pushswap/
├── include/
├── src/
│   ├── core/
│   ├── parser/
│   ├── operations/
│   ├── algorithms/
│   ├── search/
│   ├── heuristics/
│   └── optimizer/
├── bonus/
├── research/
│   ├── bfs/
│   ├── pattern_database/
│   ├── diffusion/
│   ├── models/
│   ├── training/
│   └── experiments/
├── tests/
├── benchmarks/
├── docs/
├── Makefile
└── README.md
```

- C: 42-compatible submission and checker
- C++: fast search prototypes and experiments
- Python / PyTorch: dataset generation, training, evaluation

研究版は提出用 Makefile から切り離す。C 版は課題の許可関数、Norm、メモリ管理、エラー処理に従う。学習済みモデルを提出版に使う場合は外部 ML ライブラリを不要とし、パラメータの扱いを含めて実際の subject に適合するか確認する。不適合の場合は学習部分を研究版のみに残す。

## 5. Roadmap

- [ ] Phase 1: State representation, 11 operations, parser, checker and unit tests
- [ ] Phase 2: Exact BFS for n ≤ 8, exhaustive small-input tests
- [ ] Phase 3: Radix / greedy-insertion baselines, reproducible benchmark harness
- [ ] Phase 4: LRE-inspired structural optimization, PDB
- [ ] Phase 5: Macro-action beam search
- [ ] Phase 6: Diffusion-distance pretraining
- [ ] Phase 7: Bellman refinement and learned search
- [ ] Phase 8: Local command-sequence optimization
- [ ] Phase 9: Ablations, runtime profiling, comparison with reference solver
- [ ] Phase 10: 42-compatible C implementation, leak checks, bonus validation

## References

1. [An Upper Bound for Sorting Rn with LRE](https://arxiv.org/abs/2002.07342) (2020). Single-stack rotation/exchange, reverse-permutation upper bounds.
2. [CayleyPy RL](https://arxiv.org/abs/2502.18663). Learned distance estimation, diffusion-distance training, Bellman refinement and guided beam search for permutation graphs.
3. [aaax8/push_swap](https://github.com/aaax8/push_swap). Performance reference.

The proposed two-stack hybrid is a research hypothesis, not an established improvement or a claim of novelty. The main research question is whether a learned global cost estimate, combined with exact local structure and macro-action search, can improve upon strong deterministic and metaheuristic solvers under a practical runtime budget.
