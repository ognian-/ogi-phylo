# A22 · Forecasting triple conflicts across signed refinements

**Matching the relaxation made the parent bank smaller and more predictive.** Across 83 eligible parent-child pairs the original acquisition gave 43,790 candidates. The matched version gave 21,854 and covered 3,355 more child violations. The evidence favors pricing parent and child against the same all-pairs relaxation before interpreting the change as a temporal effect.

| Parent point | Offers | Violations carried into the child | Fraction of offers | Fraction of 21,712 later violations |
|---|---:|---:|---:|---:|
| Original 6,007 rows | 43,790 | 15,727 | 35.9% | 72.4% |
| Same all-pair relaxation as child | 21,854 | 19,082 | 87.3% | 87.9% |

Both layers use d10. The observation unit is a triple of stable, signed event IDs within a particular parent. Shared ancestry and overlaps among events make the effective sample size much smaller than the number of triples. A violation here excludes one control witness. Only integer proof replay can establish an exclusion of the whole signed domain.

## Three observations on each triple

| At original parent | At matched parent | At child | Count |
|---|---|---|---:|
| Violated | Violated | Violated | 14,616 |
| Satisfied or unavailable | Violated | Violated | 4,466 |
| Violated | Satisfied | Violated | 1,111 |
| Satisfied or unavailable | Satisfied or unavailable | Violated | 1,519 |

The 1,111 revivals show why an update can lose rows that later become useful. The two parent views together covered 20,193 of 21,712 future violations. Of the 5,985 missed by the original parent view, 5,809 already had disjoint-support witnesses. Their inequalities became violated after the LP point changed. The other 176 all arose in parent 13, box 43, piece 1. Their old options had a joint realization at the level of projected clade compatibility. Refinement made those combinations incompatible. No example required exposing a pre-existing, hidden contradiction through a newly disjoint hub.

[Three-way membership](A22-B22/d10-modes-transitions.tsv) · [Per-parent attribution](A22-B22/d10-modes-transfer.tsv) · [Change of support](A22-B22/d10-modes-coverage.tsv)

## Sealed ranking performance

At the 32-slot cap direct hit 2,404 of 2,656 offers, compared with 2,392 for the spectral adjustment. Reassigning the residuals in 15 frozen shuffles produced 2,400 to 2,419 hits. The spectral adjustment exchanged 501 selections from direct. It added 429 hits and lost 441. The two methods had exactly the same hit count on 73 of the 83 parents. At eight slots direct found 614 and the adjusted order found 605. All 15 shuffles again exceeded the adjusted hit count. These results repeat the [A21](A21-modes.md) warning against promoting this particular low-rank correction on the strength of the local geometry alone.

[Full ranked comparisons](A22-B22/d10-modes-summary.tsv) · [Per-parent effects](A22-B22/d10-modes-ranks.tsv) · [Clustered contrasts and shuffles](A22-B22/d10-modes-controls.tsv)

## Did the matched spectral correction help?

The sign of the comparison changed under matched all-pairs pricing. At 32 slots the matched mode correction hit **2,555 of 2,649** offers. Matched direct hit 2,546. A post hoc replay of the 15 within-band shuffles on this view scored 2,530 to 2,539. The matched adjusted order changed 421 selections, gaining 414 hits and losing 405. These nine net hits came from three wins and one loss across 83 parents. At eight slots matched modes scored 644 and matched direct 645. Even at 32 the adjusted order had slightly lower summed deficit than direct.

This is a reason to test whether pricing removes distracting conflicts before decomposition. The reversal is small, concentrated and sensitive to the budget. The shuffle checks on the matched view came after observing that reversal. Keep the primary and matched estimates separate.

[Post hoc rank calibration](A22-B22/d10-modes-calibration.tsv) · [Clustered contrasts](A22-B22/d10-modes-contrast.tsv) · [Address-level changes](A22-B22/d10-modes-changes.tsv)

## Exclusion and retention

Each method was applied to the same 83 child representatives with a 32-position cap. Coverage is the share of their combined signed topology count removed by strict certificates. The 83 regions are a small selected part of the full cover.

| Offers | Strict exclusions | Coverage |
|---|---:|---:|
| Original parent direct | 34 | 41.36% |
| Original parent modes | 35 | 41.37% |
| Original parent deficit × capacity | 36 | 41.59% |
| Refreshed child direct | 34 | 31.13% |
| Refreshed child modes | 35 | 31.14% |
| Keep four parent direct | 35 | 41.37% |
| Keep seven parent direct | 35 | 41.37% |
| Keep four random parent direct, primary draw | 35 | 41.37% |
| Matched parent direct | 35 | 41.37% |
| Matched parent modes | 36 | 41.38% |
| Keep four or seven matched parent direct | 35 | 41.37% |

Fourteen of the 15 fixed four-slot draws closed 35 representatives and one closed 34. Holding the four highest direct priorities conveyed little specificity. The two direct orders closed the same number of representatives but lost different addresses. Their memberships matter more than the count alone. The higher closure count of matched modes relative to matched direct came entirely from parent 66. Refreshed modes used the same three paid triples there. The primary parent deficit-times-capacity and shuffled arms also closed that domain.

The supplementary union closed 36 representatives. All were already covered by the primary union's 37. The supplementary prices add no global exclusions. The [full price report](A22-forecast.md) separates ancestor proofs and the effect on the entire ledger.

[Scored menus](A22-B22/d10-modes-priced.tsv) · [Paired changes from refreshed direct](A22-B22/d10-modes-paired-signs.tsv) · [Frontier accounting](A22-B22/d10-modes-frontier.tsv)

## Acquisition and timing

[Primary protocol](../tests/topology_family/a22_modes_protocol.txt) · [Seal](A22-B22/d10-modes-seal.sha256) · [Parent generator](../tests/topology_family/a22_modes.py)

The A22 parent seal closed at 16:48:52 UTC on 22 December 2026 before running the wave-twelve queue. Its SHA-256 digest was `9a3af4447d6032af799525a4dd52e0129ea8da86e37e7160353becc141685c87`. The inputs were the 96 largest remaining wave-eleven signed regions by named topology count and exact feasible points from A19's 6,007-row relaxation. They spanned 14 source boxes. The child decision rules, the two retention quotas and 15 fixed draws per parent were sealed alongside the parent lists.

We used the [A21 shared-index operator](A21-modes.md#design) unchanged. For a tight central event, a neighbor's support is the subset of available options admitting a compatible choice for that neighbor. A triple qualifies when its two nonempty supports on the same event are disjoint, the two neighbors are mutually compatible and the three slacks sum to less than one at that address's control point. The triple rules out that point. All three pair checks alone would pass.

* **Primal** ranks the current triple deficit multiplied by the largest isolated site-capacity multiplier.
* **Direct** multiplies that score by $(1+L)/2$, where $L$ is the negative correlation of the two centered support indicators.
* **Modes** projects the indicators onto the two leading left singular directions of the option-by-neighbor matrix, retaining ties at the cutoff. The neighbor columns are centered, normalized and weighted by the square root of one minus their slack. The projected negative inner product is regressed on the measured support, price and size features within each parent. Its clipped residual adjusts the direct score by at most 20%. **Shuffle** reassigns this adjustment within contiguous bands of direct rank.

All orders shared each candidate bank. [Parent work](A22-B22/d10-modes-work.tsv) included 6,896,957 hub-neighbor tests and 27,203,118 pairs of partial supports. Removing repeated orientations left 50,112 candidate triples. One parent had only 27 offers. Factorization used 1,357 matrices with 3,522,642 entries, additional work for the spectral arms. Sealing the full bank and all orderings took 94 seconds elapsed and 67 user CPU seconds with one BLAS thread. CPU frequency and host load varied.

Wave twelve generated 152 surviving descendants for the 96 parents. Two parents had no surviving child. We kept each other parent's largest surviving child. All 94 representatives had stronger signs than their parents. Eleven closed under the all-pairs relaxation. Every remaining control has an explicit feasible witness checked against all 6,007 original rows, unary constraints, the score cap and every indexed pair. The 83 remaining representatives span 12 source boxes. Counts of closed domains can differ substantially from the fraction of surviving topology mass they remove.

## Decision rules and matched comparison

Each method receives 32 positions per address. The two refresh methods regenerate the direct or mode order from the child signs and its all-pairs witness. The primary retention arm keeps the first four parent direct entries and fills in child direct order, skipping repetitions. We also retained seven and drew four from the parent's top 32 by seeded permutation. Every retained row consumes its slot even when stronger signs now forbid a constituent event, yield a pair conflict or make the row redundant. We never use child pricing to reorder the sealed parent list.

The original and refreshed views differ both in signs and in the number of constraints applied. A [supplementary protocol](../tests/topology_family/a22_modes_paired_protocol.txt) fixed the matched comparison at 16:53:26 UTC while the split queue was running, before any child price outcomes were available. Parent bank sizes and progress on parent-only controls were visible. Its SHA-256 digest was `4cf294aeb6bbfb438d5fc369c3665a73fd353e47eee4ea6a03c76cbfc218250e`. We solved the same all-pairs relaxation on the original parent signs. Ten of 96 parents already closed. We independently regenerated [86 matched parent banks](A22-B22/d10-modes-matched-work.tsv) with 22,852 candidate triples. We kept the original ranking function, age of the decision and opportunity budget fixed. LP points can still be nonunique at both layers.

For a child all-pairs feasible point, a parent contradiction with positive current deficit must remain admissible. Removing options preserves their disjointness. An empty individual or pair support would force the corresponding slack sum to at least one, contradicting positive deficit. Our [audit](../tests/topology_family/a22_modes_grade.py) enumerates the child bank and checks this implication in both directions. The hit tables report violation of a particular point. A strict exclusion requires an authenticated integer price for the complete signed region at score 628.

## Comparing paid rows

The supplementary pricing study tested 14 more four-slot draws fixed by the parent seal, the direct and spectral orders regenerated on matched parent signs, and quotas four and seven from the matched parent direct list. Each quota filled remaining seats in child direct order. The pooled supplementary menu was a proof-sharing control with a larger budget. Every generated price had its integer certificate or rational opposite witness checked. The [supplementary driver](../tests/topology_family/a22_modes_paired.py) uses the [same exact transfer rules](../tests/topology_family/a22_forecast_reuse.py) as the primary study. A donor proof covers a new menu if all positively priced triple debits are available. For an omitted debit, one can retain the underlying event floors and site loads while subtracting that debit's multiplier from the margin. A strictly positive remaining margin suffices.

A satisfied row might nevertheless be essential to a strict certificate. We tested this by searching for one verified point satisfying every other purchased row. We also tested pairs of verified points and solved for a common rational mixing coefficient satisfying all of those other rows simultaneously. The points belong to the same signed region and obey all base and pair constraints. If such a point violates only the selected triple, omitting it leaves a feasible relaxation. The test establishes necessity for that specific menu. When no such point was found we made no redundancy claim.

Across 1,084 overlapping successful menu receipts, all 2,422 positively priced triple uses were already available in the original parent acquisition bank. The smaller matched bank included 2,409 of them. These totals count repeated uses across controls and nested portfolios. They give no estimate of the number of independent discoveries.

**A positive price did not establish the need to keep an already satisfied row.** Fifty receipts across parents 6, 8 and 67 assigned positive price to 52 triple uses satisfied by the child control witness. [Deleting every satisfied triple](A22-B22/d10-modes-drop.tsv) from each of these menus preserved all 50 strict exclusions. Four additional fits and exact price transfers settled the reduced menus. All remaining successful receipts had charged only violated rows. Every previously feasible menu stays feasible under deletion. This settles the deletion experiment on these particular witnesses. It does not justify discarding satisfied rows on other frontiers.

The next test should reprice the original parent bank against the child all-pairs witness, retain only current violations and choose a diversified set of site loads. Measure whether the resulting 32 rows suffice for the known strict exclusions. This separates the opportunity cost of missing new conflicts from the problem of selecting complementary prices within an adequate bank.

[Single-row opposite witnesses](A22-B22/d10-modes-sensitive.tsv) · [Deletion audit](../tests/topology_family/a22_modes_drop.py) · [Price manifest](A22-B22/d10-modes-paired.sha256) · [Outcome manifest](A22-B22/d10-modes-readout.sha256) · [Deletion manifest](A22-B22/d10-modes-drop.sha256)

## Verification and replay

[Driver](../tests/topology_family/a22_modes.sh) · [Small controls](../tests/topology_family/a22_modes_checks.py) · [Primary seal](A22-B22/d10-modes-seal.sha256) · [Matched bank](A22-B22/d10-modes-matched.sha256) · [Child orders](A22-B22/d10-modes-results.sha256)

This is a research pipeline using Python and NumPy. The parent and child order generation used NumPy 2.5.5 with one BLAS thread. Use `PYTHON` to select an interpreter if needed. The feature hash contains floating-point output. A compatible stack is needed for byte-identical regeneration.

Run the following from the repository root using the existing authenticated A22 wave and price archive. Choose a fresh directory for `work`.

```sh
data=../ogi-phylo-results
run=$data/larch3-A22-B22.UlN4aieW
work=/tmp/a22-mode-replay
driver=tests/topology_family/a22_modes.sh
"$driver" check "$data" "$run" "$run/modes"
"$driver" seal "$data" "$run" "$work"
cmp "$work/lock.tsv" "$run/modes/lock.tsv"
"$driver" matched "$data" "$run" "$work"
"$driver" grade "$data" "$run" "$work"
cmp "$work/after.tsv" "$run/modes/after.tsv"
"$driver" paired "$data" "$run" "$work"
"$driver" frontier "$data" "$run" "$work"
"$driver" calibrate "$data" "$run" "$work"
"$driver" paid "$data" "$run" "$work"
"$driver" drop "$data" "$run" "$work"
```

For prospective execution, freeze the parent menus before splitting. Grade them and create child decisions only after acquiring the all-pairs witnesses. The original run read completed control price records in order and required them to match the final control ledger. Replay uses that final ledger directly. The `paired` stage authenticates stored numerical proposals with integer checks. Optional generation with `A22_REFIT=1` used SciPy 1.17.1 and NumPy 2.4.6 in a separate environment. The `frontier` and `paid` stages also require the verified primary price receipts from the [pricing driver](../tests/topology_family/a22_forecast.sh).

The seal uses unprefixed paths relative to the modes directory, `proof/` relative to the A22 root, `A21/` relative to the prior proof directory and `code/` relative to `tests/topology_family`. Other manifests are relative to the A22 root.

A separate replay from the frozen orders checked all 129 supplementary LP fits and four deletion fits without invoking the optimizer. It reproduced the pricing, [frontier](A22-B22/d10-modes-frontier.sha256), outcome and deletion manifests byte for byte. The small controls also cover 384 differential projections, 49 retention cases and a rational midpoint that restores feasibility only after one triple is omitted.
