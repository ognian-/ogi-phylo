# Which dormant rows should return together?

A projected row normal gave the strongest short forecast of minimax support. On four held catalogs it recovered **35 of 55 support rows**, including every member on 32 of 40 saved LP faces. Ranking current deficits recovered 14 rows. The learned spectral and direct scores each recovered five. **All eight selectors missed all seven support rows with negligible or negative current deficit.** Exact face pricing remains necessary as a fallback.

The useful d7 result came from repeating the selection after each batch. Four 24-row batches from the pre-closure fit restored the verified **4,247** endpoint with the direct model. The same quota of largest current deficits found the decisive projection but left the numerical optimum at 4,246. All proposals came from the existing 21,204-row catalog. This measures recovery and combination of known inequalities. It adds no new inequality or record.

## A spectral operator with an LP interpretation

Consider a restricted optimum for `min cᵀx` over `Ax ≥ b, x ≥ 0`, with optimal dual prices `m`. Here the historical columns are fractional LP assignments that survive the active inequalities. Integer challenger recovery remains a separate exact substitution test. The gap decomposes as `cᵀx − mᵀb = (c − Aᵀm)ᵀx + mᵀ(Ax − b)`. Every summand is nonnegative, so two facts hold at **every** primal optimum by complementary slackness.

* Coordinates with strict slack in `Aᵀm ≤ c` vanish.
* A row paid by `m` stays tight.

Write `F` for the remaining coordinates and `G` for paid normals restricted to `F`, scaled to unit length. The difference between any two optima lies in the kernel of `G` on these coordinates. For a dormant row normalized by its largest absolute coefficient, let `sᵢ` be its signed deficit at the current optimum and `dᵢ` its normal. If the projection of `dᵢ` onto that kernel vanishes, its deficit is constant over the entire face. A positive constant excludes every old optimum. The same argument applies to a nonnegative combination of rows whose projected normals cancel. Other constraints can further restrict motion, so a nonzero projection only gives a possible direction.

The [selector](foundry_signal.py) evaluates 32 Gaussian probes with seed 42. For probe matrix `R` it computes

```
Pε R = R − Gᵀ (G Gᵀ + ε I)⁻¹ G R
yᵢ   = dᵢ,F Pε R / √32
qᵢ   = sᵢ / (‖yᵢ‖₂ + 0.0001)
```

This filters a singular direction of size σ by ε/(σ²+ε), with ε = 10⁻¹¹. One sparse factorization serves every candidate. A paid price exceeds 10⁻⁸ and a free coordinate has reduced cost below 10⁻⁷. Different optimal LP bases can expose different paid rows and unpriced coordinates. These tolerances, the ridge and the random sketch make this a **forecast only**. Native verification uses integer catalog rows and rational payments.

* **Rule** sorts by signed current deficit. **History** sorts by row sums of the historical violation matrix `Vᵢⱼ = max(0, sᵢ(xⱼ))` on this bank's observed primal prefix.
* **Contact** sorts by `qᵢ`. **Coherent** reserves eight contact slots and asks whether opposing projected normals cancel. For each of up to 128 positive anchors it checks every remaining partner, including nonviolators. It compares `(sᵢ+sⱼ)/(‖yᵢ+yⱼ‖₂+0.0002)` with the stronger singleton and greedily keeps positive improvements, retaining at most three candidate partners per anchor. Unfilled slots use contact. This tests equal-weight pairs only.
* **Direct**, **spectral**, **residual** and **shuffle** share the same features. They include signed and clipped history, temporal arrivals and exits, support on free and occupied coordinates, reduced costs, row scale, projected length and contact score. The [shared models](memory_shared.py) fit weighted ridge, normalized incidence plus signed quadratic probes, a lifted residual correction and a within-frame residual permutation, respectively. All four have the projected geometry. Their comparison tests what the fitted lift adds to it.

## Frozen comparison

The [design](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/signal/plan.json) uses d1 for calibration. There are 16 frames and only 18 positive rows. The training label is zero off the minimax support and `(1 + normalized dual weight)/2` on it. Training includes all positives, 256 sampled rows and the first 64 rows from each heuristic before deduplication. Each frame has unit mass and positives get one quarter of it. Chronological d1 scoring trains only on earlier frames and uses contact at the first one. The d1 pilot informed the design, so those results are descriptive. Contact improved 16/16 d1 raw refits, rule 0/16.

The ranker and d1 model are pinned by SHA-256 in each case directory. Every held decision uses only the integer catalog, current active mask, current primal and dual, and preceding primals. The held labels, adversary and subsequent payments are absent from predictor inputs. One collaborator disclosed the three d7 first-frame support IDs before code freeze. These IDs play no role in the selector. The bank archives predate this experiment. This is a held-bank retrospective test, with strong dependence between frames. The slower d3 and d4 were capped at four decisions apiece before scoring, d7 and d10 at 16 each. Menus are fixed at 24 distinct dormant rows independently of the size of the full-game support.

The [batch grader](foundry_signal_grade.py) restores the same LP basis for each proposal, admits **all 24 rows** and checks primal and dual feasibility and objective agreement. The separate [restricted minimax evaluation](foundry_face_grade.py) prices each shortlist on the whole optimal face and then admits only positive support. The following tables use raw refits. A changed dual basis can substitute equivalent rows, so exact support recovery and objective improvement are different measurements.

| Selector | Support / 55 | Complete / 40 | Sum of support weights / 40 | Positive raw refits / 40 | Newly paid rows / 960 | Rank + refit CPU s | Including load and prefix CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|
| Rule | 14 | 14 | 14.00 | 28 | 60 | 1.45 | 6.03 |
| History | 3 | 3 | 3.00 | 28 | 125 | 1.79 | 6.37 |
| Contact | 35 | 32 | 32.65 | 39 | 297 | 5.15 | 9.73 |
| Direct | 5 | 2 | 2.65 | 39 | 314 | 10.66 | 15.24 |
| Spectral | 5 | 2 | 2.65 | 39 | 298 | 16.16 | 20.74 |
| Residual | 4 | 1 | 1.65 | 39 | 307 | 16.80 | 21.38 |
| Shuffle | 4 | 1 | 1.65 | 39 | 296 | 16.57 | 21.15 |
| Coherent | 35 | 32 | 32.65 | 39 | 323 | 30.20 | 34.78 |

CPU seconds are single-thread process measurements. The per-policy reset costs charge the computations required by that policy, a bank load per case, warm prefix solves and the 24-row refit. The d1 calibration run across all eight arms took 16.52 CPU seconds once. The common oracle sequence, full ranking archival and native replay are separate. A positive gain exceeds 10⁻⁷. A newly paid row carries more than 10⁻⁸ dual mass after refit. The seven missed support rows had signed price ≤10⁻⁸. A few initially invisible alternatives still earned payment, including four in residual and two in coherent. These were outside the oracle support.

| Sum of reset objective gains | d3 | d4 | d7 | d10 |
|---|---:|---:|---:|---:|
| Rule | 0 | 0 | 0.000523 | 3.8821 |
| History | 0 | 0 | 0.000523 | 24.1095 |
| Contact | 7.3957 | 2.0305 | 0.030087 | 6.5091 |
| Direct | 7.3735 | 2.0305 | 0.013531 | 21.8221 |
| Spectral | 7.5076 | 2.0305 | 0.015990 | 1.5560 |
| Residual | 6.7320 | 2.0305 | 0.013296 | 23.1609 |
| Shuffle | 5.3917 | 1.8643 | 0.013164 | 19.9035 |
| Coherent | 6.0027 | 2.0612 | 0.029687 | 8.9721 |

These sums count the same opportunity again when successive oracle prefixes leave it available. They cannot be added to a bound. On d10, contact recovered 15 of 16 support rows, history three and direct none. Yet history and direct gained far more per batch. A bottleneck in normalized deficit can be cheap to repair in the LP objective.

Restricting the face game to the 24 proposals gives a second diagnostic. Contact matched the full-game margin within 10⁻⁶ on **34/40** faces, two more than its exact support matches. The restricted solutions selected 49 support occurrences. Of these, 33 received payment at a later full-game step and 34 were paid at the last scored step, which can include the current step. Direct matched four margins and the spectral lift five. Selection, restricted face solve and support-only refit together consumed 59.04 CPU seconds for contact, 64.23 for direct and 60.32 for spectral across the held panel. These figures are separate from the raw-batch totals. The underlying [d3](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d3/grades.json), [d4](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d4/grades.json), [d7](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d7/grades.json) and [d10](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d10/grades.json) records include all margins and support changes.

## Independent four-step trajectories

The [secondary experiment](foundry_signal_path.py) rebuilds each policy's own primal and dual after every 24 rows, with no reset or oracle additions. The first menu must equal the corresponding frozen decision. These are numerical terminal LP values, except where a separate receipt is provided.

| Selector | d3 | d4 | d7 | d10 | Charged CPU s | Measured CPU s |
|---|---:|---:|---:|---:|---:|---:|
| Start | 7928.375 | 11037.53472 | 4246 | 611.24574 | | |
| Rule | 7928.375 | 11037.53472 | 4246 | 613.95916 | 9.03 | 9.03 |
| History | 7928.375 | 11037.53472 | 4246 | 614.16898 | 9.50 | 9.51 |
| Contact | 7930.84599 | 11039.14257 | 4246.003828 | 612.99433 | 13.66 | 50.75 |
| Direct | 7930.73547 | 11038.58824 | 4246.004823 | 613.04789 | 21.89 | 58.73 |
| Spectral | 7930.84247 | 11038.58140 | 4246 | 611.34681 | 22.12 | 40.82 |
| Residual | 7930.71973 | 11038.58824 | 4246 | 613.59637 | 15.78 | 26.73 |
| Shuffle | 7930.77933 | 11038.58824 | 4246.003613 | 613.93396 | 15.56 | 26.33 |
| Coherent | 7930.89175 | 11038.66379 | 4246.004737 | 613.36591 | 21.92 | 23.21 |

Each arm is charged loading, initial LP, its own scoring components and four cold refits. Measured CPU also includes auxiliary features and rankings computed by the shared diagnostic routine, especially the pair scan. The path arm costs exclude original catalog generation, d1 training, final native work and logging. The charge is a component estimate. Raw times vary with machine load. The quotas match, the runtime budgets differ.

### Why d7 moved

The [earlier recovery study](active_retention.md) built 1,115 retained rows before the decisive new projection. The experiment starts from these same ordinals remapped into the final catalog. At its first optimum the full minimax game selects rows 21, 20,691 and 21,203 with normalized weights 1/2, 1/4 and 1/4. The first two prices are within 2 × 10⁻¹¹ of zero. Every initial shortlist misses all three.

* Direct found rows 21 and 20,691 in batch two, then 21,203 in batch three. Its numerical price first exceeded 4,246 in batch three. Contact found the three in successive batches two through four.
* Rule found 21 and 20,691 but stalled. The [leave-one-out refits](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/signal/d7/ablate.tsv) show that removing 20,691 from the final 96 additions erased the gain for all four successful trajectories. Removing either of the other two individually still allowed an improvement. The final companions can substitute for members of the first bundle.
* The [direct receipt](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/signal/direct-proof/d7/native/end/checked.json) paid 979 rows, including 20,691 and 21,203. Exact total 42460048223491/10000000000, verified lower bound 4,247, native work 21,846,260,342. The [replay driver](foundry_face_native.py) checks warm payments are a subset of available IDs, reconstructs the whole catalog under the prior premise with one pivot, checks exact equality of the resulting charge, independently audits the proof and runs a fresh topology verifier. Native work excludes the Python selector, LP fits and standalone verification.
* The [contact receipt](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/signal/contact-proof/d7/native/end/checked.json) paid 978 rows, also including 20,691 and 21,203. Exact total 21230019136599/5000000000, verified lower bound 4,247, native work 21,836,607,621. Both replays use the same earlier 4,208 premise and the same v5 binary. Row 21 receives no final payment in either receipt. This does not rule out an effect on the earlier choices.

## Exploratory objective conversion

The [follow-up](foundry_signal_value.py) estimates the multiplier a row could actually support. Fit its normalized normal by least squares on paid rows over saturated coordinates. Subtract the implied old prices as the new row enters, limiting the step by nonnegative paid masses, remaining column slack and a unit cap. Penalize uncovered site coefficients by the global rescaling needed to restore site capacity. Reject positive residuals on saturated auxiliaries above 10⁻⁸. This is numerical advice. It cannot certify feasibility. The candidate pool is the union of the first 128 contact and 64 history rows. A blend keeps eight bids, up to eight extra contact entries and fills with history.

After seeing the primary results, this diagnostic took four additional frames per d3 and d4. On d3 frames 4–7 its summed gain was 3.27869 versus contact 2.87099. On d4 both gave 0.14847. On the original 16 d10 frames conversion raised contact's 6.50907 to 8.94295. Blending gave 20.99679, still below history at 24.10946. The shared proposal calculation took 6.84 CPU seconds across 32 frames. This limited evidence favors separate targets for removing the old face and increasing the objective. Preserve the inexpensive history baseline, use projected contact as an additional proposer, and price the union against the complete face when progress stalls. The learned lift does not justify replacing either.

## Reproduction

The [summary](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/signal/summary.json) aggregates the per-bank `frames.tsv`, `batches.tsv`, `support.tsv`, `paths.tsv` and `value.tsv` files. The [input generator](foundry_face.py) supplies immutable bank and frame snapshots. The following commands check the archived artifacts from the repository root. Generation in a fresh output directory with the same `face` inputs omits `--check`. The two prefix cases use only the first four frames for primary predictions.

```bash
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
P=/tmp/larch-atg/env/bin/python
F=../ogi-phylo-results/atg-foundry.uqqJNBeF
"$P" -B docs/atg/foundry_signal_test.py
"$P" -B docs/atg/foundry_signal.py "$F" d1 d7 d10 --check
"$P" -B docs/atg/foundry_signal_prefix.py "$F" d3 d4 --check
"$P" -B docs/atg/foundry_signal_grade.py "$F" d1 d7 d10 d3 d4 --check
"$P" -B docs/atg/foundry_signal_path.py "$F" d3 d4 d7 d10 --check
"$P" -B docs/atg/foundry_signal_ablate.py "$F" --check
"$P" -B docs/atg/foundry_signal_value.py "$F" d3 d4 d10 --check
"$P" -B docs/atg/foundry_signal_summary.py "$F" --check
"$P" -B docs/atg/foundry_signal_native.py "$F" d7 direct contact --check
```
