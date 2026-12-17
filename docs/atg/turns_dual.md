# D10 projection menus and the geometry of paid constraints

The new **paid-metric displacement rule** gave the highest full refit LP in all 18 historical comparisons against the seven initial alternatives. The six menus come from two adjacent d10 snapshots, so 18 wins describe these nested comparisons only. They are not 18 independent biological replicates. The matched rankings add no new verified integer lower bound.

## How to price complementary projections

Let \(x\) be the current LP solution on the site coordinates and \(P\) the site columns of the current positive-price inequalities with payments \(y\). A candidate inequality \(a_i x\ge b_i\) has deficit \(d_i=b_i-a_ix\). Include only deficits above \(10^{-6}\). A new constraint can be expensive to satisfy if it forces a change that disturbs already paid rows. Two individually strong constraints can be inexpensive together if one movement pays both.

To estimate this effect, give a site displacement \(v\) the quadratic cost \(v^\top Gv/2\), with

\[
G=\mathrm{diag}\left[(0.001+\mathrm{clip}(x_j,0,1))^{-1}\right]
     +25P^\top\mathrm{diag}(y)P+10\mathbf1\mathbf1^\top .
\]

The first term makes currently unused coordinates less mobile. The second penalizes disturbing high-price structural constraints. The last discourages changes to total score. Only site columns enter this heuristic. Occurrence variables stay free in every actual refit. The constants were fixed engineering choices. The quadratic is a predictor, with neither a feasibility guarantee nor a proof interpretation.

With candidate matrix \(M\), form the operator \(K=MG^{-1}M^\top\). This is a shared representation over the current paid constraints. Its modes are directions of candidate response under the induced Euclidean geometry. We apply the full operator using selected columns and avoid constructing the dense candidate Gram. In the soft constraint model one minimizes

\[
\tfrac12 v^\top Gv + \tfrac1{2\lambda}\|(d-Mv)_+\|_2^2.
\]

Its dual maximizes \(d^\top u - u^\top (K+\lambda I)u/2\) over \(u\ge0\). Starting at zero, add the unused row that maximizes the one-coordinate gain up to a common factor

\[
\frac{(d_i-(Ku)_i)_+^2}{K_{ii}+\lambda}.
\]

Use \(\lambda=\max(10^{-10},0.01\,\mathrm{median}(K_{ii}))\). Each inclusion receives three cyclic coordinate-ascent sweeps over the selected rows, clipping negative masses to zero. This downweights rows that share a cheap response and rewards opposition between their signed effects. The rule is named `pressure` in the artifacts. The `sphere` control repeats the same selection and reoptimization with identity geometry.

## Held-out design

The earlier [d10 comparison](cursors_dual.md) motivated this study. We restored all historical projections and cuts from each later snapshot, retaining only the preceding snapshot's prefix of paired constraints. Each fresh candidate is one of the later pairs with both source projections already available. Endpoints of the full later solves do not enter ranking. Projection supports are canonical sorted site sets. We hash their little-endian uint16 encodings by SHA-256, take the first four bytes in little-endian order and reduce modulo three. Both operands must hash to the same fold. The pair is otherwise excluded from the panel. Every exact operand set thus belongs to one fold, even when reused by another pair. Distinct sets can share individual sites. All folds share their baseline and its history.

| Archived menu | Fixed baseline rows | Baseline LP | Fresh pairs | Initially violated | Eligible per fold |
|---|---:|---:|---:|---:|---|
| Search | 906,234 | 625.538897 | 40,000 | 28,333 | 2,720 / 4,615 / 2,110 |
| Deeper | 956,554 | 626.042204 | 36,842 | 17,832 | 2,613 / 1,696 / 1,573 |

The transfer spectrum regresses each site coefficient on a constant and LP deficit using the other two folds. It projects held-out rows through the top 32 training eigenvectors and divides by the square root of the eigenvalue plus one percent of the largest eigenvalue. The score is LP deficit times marginal regularized log determinant, as in the earlier d10 comparison. Local spectrum estimates both transforms on the candidate group. Shuffle permutes transferred rows while retaining original deficits. Harmonic scores apply the reciprocal cumulative site count to each support including multiplicity. Joint uses the geometric mean of harmonic rarity and transferred spectral novelty, multiplied once by deficit.

Every policy and fold begins from the same baseline active rows. Rankings are saved before evaluation. The 8-, 32- and 128-row prefixes are added sequentially, with warm basis reuse only within an arm. The solver must restore every baseline inequality, all selected offers and no other offers. A full check of primal and dual constraints and an integer arithmetic check of the charged lower floor accompany each score.

## Historical results

Entries are mean LP gains over six menus at each quota. The last column counts strict gains versus harmonic over all 18 matched prefixes with tolerance \(10^{-7}\).

| Ranking | 8 | 32 | 128 | Wins vs harmonic |
|---|---:|---:|---:|---:|
| Direct deficit | .092204 | .110475 | .118540 | 1 |
| Harmonic rarity | .170462 | .196302 | .207713 | — |
| Transfer spectrum | .113954 | .189098 | .234469 | 11 |
| Local spectrum | .126128 | .194595 | .233578 | 11 |
| Permuted transfer | .086310 | .129380 | .172298 | 0 |
| Harmonic × transfer | .127703 | .205139 | .227549 | 13 |
| Spherical displacement | .147192 | .164852 | .171288 | 2 |
| Paid-metric displacement | **.200041** | **.254919** | **.259201** | **18** |

The transferred operator and harmonic rarity have different budget responses. Transferred diversity is weakest at eight slots. Its average at 128 slots exceeds harmonic, while the two spectra are close there. The strongest increment comes from modeling displacement jointly with the already paid rows. The median paired advantage over harmonic was .047924. Even the winning controls stay below 626 on Search and below 627 on Deeper. Sum of gains over resets is a descriptive statistic only.

These are slot-matched comparisons. Freezing the initial eight menus of rankings on the two archives used 6.83 and 4.96 CPU seconds across the three folds per archive. Their 144 refits used 92.80 and 163.74 CPU seconds respectively. Host frequency varied substantially. These timings do not establish equal work or a speed ranking.

## Rounding and the integer boundary

On the separate 1,013,160-row Triad system, we also sought integral cuts involving the new pair and triple rows. For example, summing three inequalities \(s_i+s_j\ge1\) around a triangle gives \(\sum_i s_i\ge2\) by integrality. The implementation searches more general parity dependencies. It keeps one low-slack row per coefficient parity on positive columns including an RHS bit, searches GF(2) for odd RHS and even coefficient dependencies, then performs exact signed ceiling division by two on **all** columns. Existing rounded rows cannot be used as primitives. Every candidate must actually cut the current fractional point.

Three batches of 350 rows each raised the full LP from 626.257764 to 626.276910, 626.288864 and 626.293591. The final 18 paid new cuts each used at least one pair or triple. These computations consumed 26.63 CPU seconds. The checked integer dual charge was \(62629358645425/10^{11}\) on this numerical system. There is no new issued receipt. The cuts preserve integral solutions by construction and cannot remove a valid score-627 assignment on the same system. Their value would be tighter fractional pricing at later branches.


## Sensitivity to the paid geometry

These additional controls were chosen after the primary comparison. They use the same frozen candidates, quotas, ridge rule, three coordinate passes, and full pricing tests. They required 169.05 and 154.86 CPU seconds for the two archives.

| Displacement metric | 8 | 32 | 128 | Sum of all 18 gains |
|---|---:|---:|---:|---:|
| Identity | .147192 | .164852 | .171288 | 2.899995 |
| Site scale alone | .159496 | .165644 | .171854 | 2.981967 |
| Diagonal of full precision | .152879 | .158786 | .165170 | 2.861010 |
| Scale and budget | .156813 | .182752 | .188830 | 3.170367 |
| Scale, budget, 32 paid modes | .179814 | .242967 | .257063 | 4.079065 |
| Full | .200041 | .254919 | .259201 | 4.284970 |
| Full without budget | .202992 | .253296 | .259195 | 4.292897 |

For the 32-mode approximation, write the site scale term as \(D\) and the paid term as \(Q\). Truncate the eigendecomposition of \(D^{-1/2}QD^{-1/2}\), then unscale it, preserving the original diagonal scale and budget. This retains 95% of the full model's aggregate gain over the starting LP. The no-budget variant had five wins, nine ties and four losses against the full variant. Both beat the diagonal control in every primary cell. The paid cross-site terms are the most promising signal. The separate budget term has little empirical support here.

## New growth menus

For each new menu, the transferred spectrum trained on 6,000 positive-deficit pairs sampled from Search after removing all candidates containing any exact operand of the evaluation menu. Pressure still used the current paid rows. All rules saw the same LP-violating pool. Below are refitted LP objectives after adding the stated prefixes.

* **Tight pairs.** Starting at 626.214625, there were 233 positive-deficit rows. Transfer spectrum, local spectrum, joint, pressure and sphere all reached 626.239025 with eight offers. Harmonic reached 626.233984 and direct reached 626.231564. Every arm reached 626.239025 by 32.
* **Near pairs.** The next panel contained 12,000 proposals at the Union baseline of 626.239025. These rows had been selected for proximity to the current LP and known replacement assignments. Each eight-slot selection excluded all 41 historical assignments in `branch/known.points`, which were already excluded by Union itself. No arm eliminated any of the 11 challengers in `branch/broad.points` even at 128 slots. The 41 hits confer no new evidence.

| Near-pair selection | 8 | 32 | 128 |
|---|---:|---:|---:|
| Direct | 626.323406 | 626.326316 | 626.331234 |
| Harmonic | 626.329880 | **626.339353** | 626.339710 |
| Transfer spectrum | 626.328425 | 626.329989 | 626.336596 |
| Local spectrum | **626.330973** | 626.331057 | 626.331210 |
| Permuted transfer | 626.330569 | 626.330724 | 626.331360 |
| Joint | 626.329913 | 626.336596 | **626.339831** |
| Pressure | 626.323702 | 626.333626 | **626.339831** |
| Sphere | 626.323836 | 626.326143 | 626.331360 |

These new menus limit the historical claim. The first saturates rapidly. On the second, harmonic outperforms pressure at eight and 32 slots. Paid geometry is most useful when the cheap policy still leaves a broad range of structural alternatives to distinguish. Test that conjecture prospectively on other datasets, with the current controls intact and replacement exclusion measured independently of LP gain.

## New triple menu and integer replacements

Of 4,299 proposed triples, 100 violated the Union LP. The held spectral basis again used 6,000 disjoint Search candidates. At eight rows, paid displacement alone reached **626.254856** from 626.239025. All seven alternatives reached 626.242581. At 32 rows, transferred spectrum led at **626.255121**, followed by local spectrum at 626.255053. Paid displacement and harmonic both reached 626.254875. We omitted 128 slots because only 100 candidates qualified. The full triple menu reached 626.257764. Of 14 triples receiving final payment, four failed the initial LP-deficit threshold. This is a concrete reason to retain promising initially tight or slack offers for the next round.

Across the eight fresh menu/quota combinations, paid displacement beat harmonic three times, tied three times and lost twice. It led or tied the highest price in five of eight. These 64 fresh refits used 22.08 CPU seconds on tight pairs, 119.78 on near pairs and 29.25 on triples. The fresh comparisons used the earlier formulas. Their results were evaluated after seeing the historical controls. They are transfer diagnostics at new banks on the same d10 data.

The separate `cross.json` assay tests the late set of 14 feasible score-627 assignments on Pass3. The 12,000 Union near proposals, second 12,000 proposals and 4,299 initial triples each excluded zero. The third 11,515-row menu contained only LP violations and excluded six. Two deliberately targeted `late.extra` inequalities also excluded six while both were slack or tight at the LP solution. Neither selection method alone demonstrates a stronger certified lower bound. Keep dedicated integer separation alongside the fractional pricing policy. The counts measure individual assignment exclusion, with no inference about future replacements.

**Suggested continuation.** Grow a first batch from the paid-site operator, then recompute prices and include initially nonviolated rows whose response opposes the paid displacement. Retain the harmonic rule at small budgets on a concentrated menu. Validate both under matched work using separate datasets and a held-out stopping rule. Keep score proofs independent of the predictive operator.

## Reproduction

Results live under `../ogi-phylo-results/atg-turns.jvVVmx1v/dual`. Use the existing sibling archives and a new output directory. The `*-freeze.json` files preserve the ordered nominations. The `*-grade.json` and `*-payments.json` files preserve full refit diagnostics and rational terms. The latter use full bank row ordinals with masses in units of \(10^{-11}\). The site sets are held out only between candidate folds. Historical baselines, the original projection generators and later snapshots can reuse observations.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH
export PYTHONPATH=docs/atg OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
W=../ogi-phylo-results/atg-cursors.dIplKHsI
D=../ogi-phylo-results/atg-turns.jvVVmx1v
X=$D/dual-repeat
python -B docs/atg/turns_dual_test.py -v
python -B docs/atg/turns_dual_data.py "$W" "$X"
python -B docs/atg/turns_dual_rank.py "$W" "$X"
python -B docs/atg/turns_dual_grade.py "$W" "$X"
python -B docs/atg/turns_dual_report.py "$X" primary search deeper
python -B docs/atg/turns_dual_ablate.py "$W" "$X"
python -B docs/atg/turns_dual_report.py "$X" ablation search deeper search-ablate deeper-ablate --reference pressure
python -B docs/atg/turns_dual_fresh.py "$W" "$X" --labels pair near triple
python -B docs/atg/turns_dual_report.py "$X" new fresh-pair fresh-near fresh-triple --reference harmonic
python -B docs/atg/turns_dual_round.py "$X" "$D/branch/triad" rounded --rounds 3 --passes 10 --limit 350
python -B docs/atg/turns_dual_survivors.py "$X"
```
