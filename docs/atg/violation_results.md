# Forecasting new inequalities from the history of surviving assignments

*16 December 2026 · [Joint continuation](reach_results.md#recommended-continuation) · [Optimal-face experiments](adapt_face.md) · [Archive](../../../ogi-phylo-results/atg-violations.73611F9F/README.md)*

**Include this experiment in the next phase.** The most useful predictor in the initial replay was a simple sum over historical violation responses. Filtering the spectrum gave mixed results. Preserve signed margins, exposure times and actual coefficient recipes so that we can test what positive violations leave out. Keep exact scans of dormant rows on every new survivor.

## What the entries mean

Use the covering convention $Ax\ge b$. Store the signed matrix $S=b\mathbf1^T-AX$, where columns of $X$ are relaxation assignments. The proposed $V=[S]_+$ records how strongly each row would exclude each assignment. Store row birth, retirement and reactivation, the generating action, current bank, assignment type, objective and column map alongside it.

* A point satisfying the active bank has zero positive violation on every active row. Counting those enforced zeros as predictive successes measures the solver schedule. Back-price new rows against older points and dormant rows against later ones. Keep unavailable entries masked.
* A large inner product of two rows of $V$ identifies similar failures. Complementarity depends on what each row adds after the other rows and a new fit. Separate repeated near-identical optima from genuinely different weaknesses.
* A positively rescaled constraint is the same inequality. Use a canonical integer image for deduplication and a declared scale for geometry. Keep named sites distinct in arithmetic. Align signed occurrence columns by their actual definitions and observation identities. A missing auxiliary coordinate cannot be silently filled with zero.
* A factorization of $V$ cannot assign an embedding to an inequality with no observed entries. A reusable action, such as a starting site pattern, can have a history even when the exact new support and debit are unknown.

## Pilot on new rows

[Forecast code](violation_pilot.py) · [Refit code](violation_grade.py) · [d2](../../../ogi-phylo-results/atg-violations.73611F9F/replay/d2-grade.json) · [d8](../../../ogi-phylo-results/atg-violations.73611F9F/replay/d8-grade.json) · [d10](../../../ogi-phylo-results/atg-violations.73611F9F/replay/d10-grade.json)

We reran the [terminal partition generator](reach_records.cpp) and covering LP, reproducing the entire ordered pools of 4,935, 7,334 and 4,254 new rows. At each step a starting pattern can produce one inequality, chargeable to several starts if the same support recurs within the batch. Prior active rows cannot be issued again because each proposed row must be violated and the LP prefix is checked. The extra d8 initial cap proposals enter the common bank without receiving credit as LP-generated actions.

After four warm-up rounds, predict which starting patterns to query **before running that round's generator**. Each policy chooses the same number of starts, rounded up from one quarter. This gives 43 of 169 on d2, 85 of 340 on d8 and 45 of 180 on d10. The common generator runs exhaustively for evaluation so the seeded random draws are identical. In production, isolate the random stream by anchor. This experiment measures choices at a fixed query count. It measures neither runtime savings nor an autonomous trajectory.

At round $t$, each earlier action $g$ on round $r<t$ issued a support $I_{gr}$ with right side $b_{gr}$ or issued nothing. For the LP point $x_j$ before generation on round $j$, construct

$$
F_{gj}=\frac{1}{t-j}\sum_{r=j}^{t-1}
\frac{[b_{gr}-\sum_{s\in I_{gr}}x_{js}]_+}{\sqrt{|I_{gr}|}},\qquad j<t.
$$

An unsuccessful attempt contributes zero. The denominator counts eligible rounds. This is the action-by-assignment view of $V$ with unit-normal scaling and an exposure mask. It excludes mechanically satisfied later points.

The history score sums each row of $F$. The payment control credits each earlier projection's current LP mass equally among its originating starts. For the geometric portfolios, first normalize each column of $F$ to unit length to get $U\Sigma W^T$. Compare its unfiltered geometry, its top three modes and a regularized whitening filter $s/\sqrt{s^2+(s_1/4)^2}$. Normalize the resulting row directions and scale them by one plus the average tie rank divided by the number of patterns, using current payment. Greedily maximize $\log\det(I+\sum_{g\in B}z_g z_g^T)$. The shuffled control permutes the filtered directions across patterns and preserves each pattern's own payment. The full-generation screen sees all new supports and debits before picking starts by current normalized violation. It costs a complete scan.

Refit the chosen batch on the original prefix. Then reset to the original trajectory. The reported percentage divides summed one-step fractional LP increases by the sum using every new projection. The denominator was 4.09155 on d2 and 6.34175 on d8. We check numerical feasibility to $10^{-6}$ and treat gains at most $10^{-7}$ as zero.

| Selection | d2, 44 steps | d8, 25 steps |
|---|---:|---:|
| Seeded random | 60.8% | 63.1% |
| Current payment | 83.6% | 84.0% |
| **Historical violation sum** | **84.7%** | **87.0%** |
| Unfiltered diverse batch | 78.3% | 81.2% |
| Leading three modes | 79.8% | 80.9% |
| Regularized spectral batch | 83.5% | 82.8% |
| Shuffled spectral directions | 76.6% | 83.3% |
| Current violation after complete generation | 92.0% | 93.3% |

Compared with unfiltered diversity, the spectral batch won 32, tied eight and lost four on d2. Against the history sum it won 18, tied eight and lost 18. On d8 it won five, tied eight and lost 12 against the history sum. The shuffle also slightly exceeded it on d8. These are dependent decisions on historical trajectories. Only one random and shuffle realization per round was used. The result supports further study of the representation. Incremental benefit from this decomposition remains uncertain.

On **d10** the last 20 batches gave 3,550 new violated rows. Even taking every row left the fractional objective at 602, below the prior global 604. There is no positive denominator to report. The number of violated inequalities would have been a misleading reward.

### Which part of the history matters?

These [additional controls](violation_controls.py) were designed after seeing the primary comparison. They reuse the same anchors and LP prefixes. The two history baselines were recomputed and matched every prior selection and refit exactly. The field named `direct` in the [control outputs](../../../ogi-phylo-results/atg-violations.73611F9F/controls.log) denotes the history sum. In the [primary outputs](../../../ogi-phylo-results/atg-violations.73611F9F/grade.log) it denotes unfiltered diversity.

| Score from prior attempts | d2 | d8 |
|---|---:|---:|
| Frequency of issuing a row | 76.3% | 61.0% |
| Violation only at discovery | 79.9% | 73.2% |
| Violation at discovery weighted by inverse age | 86.7% | 77.5% |
| Back-price only on strictly earlier points | 82.4% | 87.9% |
| First three quarters by history, then filtered diversity | 84.5% | 85.9% |
| Same prefix, shuffled directions for remaining slots | 84.2% | 86.7% |

Strict back-pricing drops the $r=j$ term and divides by the remaining opportunities, using zero if there are none. On d8 this worked even better than including the point that generated the proposal. d2 preferred a recent signal. A future study could compare these two clocks on held trajectories. No global proof or tree record follows from any of these refits.

## Two exact diagnostics

**d7 and the rare direction.** [Replay](violation_d7.py) · [Full diagnostic](../../../ogi-phylo-results/atg-violations.73611F9F/d7.log) · [Original proof](reach_bridge.md)

All 24,364 archived projections were rebuilt from the source and deduplicated to 23,014 rows. Four integer assignments at 4,246 were checked by exact substitution against their own banks. They violated 228, 45, 178 and one of these rows. There were 22,637 rows with no hits, 308 with one, 63 with two and six with three. The singular values of the four-column matrix were about 35.01, 21.33, 13.43 and 1.00. The smallest mode carried only 0.054% of squared norm. A rank-three SVD retained **99.946%** of total squared norm while reconstructing the decisive last violation of 1 as just **0.001826**. It put 34 larger estimates on rows whose actual final violation was zero. This reconstruction saw the last column. It tests information loss, independently of forecasting.

The six-site row that finished the proof had signed deficits **(+1, +1, −1, +1)**. With the last point withheld, 32 rows shared its binary profile, five shared its clipped magnitudes and only one had its signed profile. Its leading-mode leverage ranked 51–55, versus 6–37 by inverse hit-frequency weighting. The signed profile distinguishes the row without identifying in advance which profile will matter. The pool was collected adaptively. This is retrospective retrieval with one positive example.

**d8 and parity.** [Exact half-integral checks](violation_d8.py) · [Output](../../../ogi-phylo-results/atg-violations.73611F9F/d8-parity.log) · [Original proof](reach_records.md)

Two different half-integral assignments at 2,216 satisfy all 12,352 rows before selection. Their violation columns are identically zero. Of 5,306 retained rows, 2,694 and 2,682 respectively are tight. All 138 ingredients of the decisive parity cut are tight on both. Rebuilding the rounded row over all columns gives activity 516.5 against 517. Preserve near-tight masks and exact coefficient residues separately from $V$.

## What complementarity requires

Even two *identical* clipped response matrices on all the vertices of a face can hide different refit outcomes. The [small test](violation_test.py) minimizes $u+v+p+q$ with nonnegative variables, $u+v\ge2$, $2p\ge u$ and $2q\ge v$. The optimal face has endpoints $(0,2,0,1)$ and $(2,0,1,0)$. Its value is three.

* Add $u\ge1$ and $v\ge1$. The midpoint survives and the value remains three.
* Add $p\ge1$ and $q\ge1$. The value becomes four.

In both cases $V=I_2$. Signed margins retain the difference. For the current optimal covering face $P$ and proposed batch $B$, use the [existing robust margin](adapt_face.md)

$$
\rho(B)=\min_{x\in P}\max_{i\in B}(b_i-a_i^T x).
$$

A positive value excludes the entire face. On a finite sample from **that same face**, solve the LP over the convex hull of its columns using the signed matrix. This yields an optimistic margin. A surviving convex combination rules out an immediate increase. A positive sample margin calls for a search over the full face for another counterexample. Historical columns from different banks or objectives may forecast where to look but cannot justify this exclusion. The prior fitted mixture lost on all 18 next adversarial responses, a reason to require the adversarial test.

## Integration into the next phase

1. **Archive and recovery.** Keep original rows, recipes, cuts and basis lineage. Recheck known rows exactly against compatible integral challengers. Keep fractional pricing tolerances explicit. Record signed margins and activation times separately. Pin the d7 row and d8 parity cut as regressions.
2. **Choose actions before spending the oracle budget.** Use families defined by site patterns, partial genotype partitions, width, normal, panel and the generator that can extend them. For a known normal with an expensive unknown debit, the entire new row depends on a single scalar $b$. Estimate $\Pr(b>a^Tx_j)$ or expected positive excess using a common distribution for $b$. An observed feasible tree supplies an upper cap where the scoring conventions agree. For cheap distinct-word counts evaluate the debit directly. For unknown normals predict useful extensions of the current partial partition.
3. **Target uncovered directions.** Couple signed and clipped responses to an action-by-recipe incidence matrix and a chronological transition graph of surviving supports. Compare direct history and rare-hit coverage against filtered directions after conditioning on those baselines. Preserve a small exploration budget for rare states. Solve the signed face game for promising batches, alternate with adverse witnesses, and feed tight combinations to native modular separation. Evaluate batch value after refitting, including delayed effects of retaining an initially unpaid row.
4. **Run autonomous held tests.** Freeze family and ancestry splits, seeds and prices before each choice. Use independent random streams per anchor. Give each arm its own evolving bank on d6, d10 and larger open cases. Compare at both equal query count and equal charged work, including basis updates, generation, replay, memory and elapsed time. Report verified endpoint gain over the strongest register, exact fractional gain, time to the next certificate, and discoveries missed by direct policies. Keep failure cases even when the experiments are expensive.

## Replay

Run from the checkout with the sibling archives present. The LP selection path is sensitive to floating-point tie breaking. Preserving the original order of adding and subtracting one in the generator costs was necessary to reproduce the archived proposal order. The scripts reject changes to the ordered pools.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=$(realpath ../ogi-phylo-results/atg-reach.AOhb4FEy)
N=$(realpath ../ogi-phylo-results/atg-violations.73611F9F)
D=$(mktemp -d)
python -B -m unittest discover -s docs/atg -p 'violation*test.py'
python -B docs/atg/violation_d7.py "$Q" --prior
python -B docs/atg/violation_d8.py "$Q"
g++ -std=c++20 -O3 -march=native -shared -fPIC docs/atg/reach_records.cpp -o "$D/grow.so"
for name in d2 d8 d10; do
  python -B docs/atg/violation_pilot.py "$Q" "$D/grow.so" "$name" "$D"
  cmp "$D/$name.json" "$N/replay/$name.json"
  cmp "$D/$name.npy" "$N/replay/$name.npy"
done
python -B docs/atg/violation_grade.py "$Q" "$D" --jobs 4
python -B docs/atg/violation_controls.py "$Q" "$D" "$D/controls" --jobs 4
python -B docs/atg/violation_grade.py "$Q" "$N/replay" --jobs 4 --check
~~~
