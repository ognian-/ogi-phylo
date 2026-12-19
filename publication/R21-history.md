# R21 · d10 historical pricing audit

The historical 628 used two distinct capabilities. First, repeated pricing against a large pool of previously discovered projections produced a fractional charge of **626.4567714848**, certifying 627. Then 884 triples defeated surviving cost assignments at 627 while leaving the fitted objective unchanged. A [separate exhaustive split proof](../docs/atg/turns_branch.md) certified **628** against a tree costing 629. These are historical results. No historical offers, points or prices enter a public trial.

## Where the fractional gains came from

The [stage audit](R21-history-stages.tsv) matches every paid pair and triple by its unordered set of exact support and debit pairs plus its rank bonus. It assigns each match to its first stored occurrence in the [cumulative list](../../ogi-phylo-results/atg-turns.jvVVmx1v/branch/pass6.extra). Matching accounts for all 69 interactions in the final direct proof and all 1,917 different interaction rows in the split proof.

| Stage | Fitted floor | New interactions | Paid in final direct proof | Used in split proof |
|---|---:|---:|---:|---:|
| Search | 626.034772 | 40,000 pairs | 1 | 334 |
| Deeper | 626.214579 | 36,842 pairs | 4 | 347 |
| Triad | 626.257764 | 4,299 triples | 19 | 200 |
| Pass 2 | 626.363523 | 13,818 pairs | 6 | 101 |
| Pass 3 | 626.447338 | 12,000 pairs | 10 | 229 |
| Pass 5 | 626.456772 | 11,503 pairs | 27 | 152 |
| Pass 6 | 626.456772 | 884 triples | 0 | 29 |

Selected stages shown. The [full history](R21-history-stages.tsv) includes intermediate batches. The fitted floors are numerical diagnostics. A row’s direct charge is its clipped payment times the complete right-hand side. Reoptimization changes other payments, so these charges cannot be interpreted as marginal gains.

* **Generate partners from paid supports.** The [mutation search](../docs/atg/cursors_growth_mutate.py) samples three one-site deletions, permits an unedited core below width 32, and tries insertions from the cheapest informative representatives. Five [Search rounds](R21-history-rounds.tsv) tested 437,216 mutations, including 194,036 attachment queries, and 25,834,960 candidate pairs against 143–153 paid pivots. They kept 16,797 new projections and 40,000 pairs. The fitted floor rose from 625.506339 to 626.034772. Of 55 paid pairs at this first 627, 22 included an operand first offered in the last round. Those 22 contributed 87.417 of 179.589 weighted pair charge. The [operand timeline](R21-history-origins.tsv) assigns each row to the latest first appearance among its operands. Prior means unseen in either mutation log.
* **Reprice old partners after each fit.** Passes 2, 3 and 5 supplied 43 of the 49 paid pairs in the final direct proof. The [paid-pivot search](../docs/atg/turns_growth_slack.py) compares paid singles and pair operands against previously discovered projections, counting the full [cycle rank](../docs/atg/cursors_branch.cpp) even on overlapping supports. The [second sweep](../../ogi-phylo-results/atg-turns.jvVVmx1v/growth/second.log) checked 73,708,027 pairs in slack window 1.12. The [third](../../ogi-phylo-results/atg-turns.jvVVmx1v/growth/third.log) used 153 pivots among 302,293 candidates in window 0.66. Its 46,239,048 tests yielded 11,515 violations, including 5,103 rank-two hits. The [branch assembly](../docs/atg/turns_branch.sh) mixes menus, so only the stored batch has a direct attribution.
* **Test under a fixed work allowance.** The [R20 pivot comparison](R20-d10.md) priced up to 768 offers against 48 pivots before pruning to 192. A bounded experiment could rotate dormant near-tight projections alongside fresh edits, stratify by shared sites and rank, and retain offers using combined slack. Measure newly paid interactions and independently checked charge per unit of work. Historical loop counts cannot be converted to production work.

## Projection quality

The [role comparison](R21-history-roles.tsv) counts individual occurrences of unit projection operands in directly paid singles (`w`), pairs (`r`) and triples (`t`). For the split proof each row used by any leaf counts once and a dash marks each inapplicable mass field. `r10` is R20 step 10, `r20` its public cold certificate, and `r625` the later warm pivot trial. Words count distinct projected genotypes including the reference. Repeats count site occurrences after the first within each row.

| Triple operands | Rows | Median width | Median words | Median components | Median repeats per triple | Attachment lifts |
|---|---:|---:|---:|---:|---:|---:|
| Historical pass 6 | 20 | 31 | 72 | 7 | 14 | 41 of 60 |
| R20 cold 624 | 57 | 31 | 54 | 3 | 6 | 35 of 171 |
| R20 warm 625 | 51 | 32 | 63 | 3 | 6 | 27 of 153 |

The [historical price calculation](../docs/atg/cursors_growth_pairs.py) reproduced each selected operand’s debit. A lift exceeds both the contact and metric bounds. Of 667 sites, 199 have more observations outside the largest allele class than their singleton floor, giving 180 distinct informative partitions. Removing all other coordinates and recomputing each row’s joint debit including binary nullity preserved every selected row’s right-hand side in this audit. In the cold 624 this removed 1,542 uses or 51.030 payment-weighted site units. The final historical direct proof used zero such slots. This identifies room for regrowth. The removed sites may carry no useful excess and a narrower row alone need not improve the fit.

## Why the last 884 matter

The [tight wedge search](../docs/atg/turns_triple_wedges.py) joins two positive pairs at a center whose integer residual pays each side’s bonus, with zero residual at both neighbors. It [checked 4,740,737 triples](../../ogi-phylo-results/atg-turns.jvVVmx1v/triples/tight.log). In the 884 retained rows, one width-32 center with debit 78 and residual one occurred **884 times**. Three center-neighbor pairs covered 295, 295 and 294 cases. Each pair had rank bonus one.

The [independent calculation](../../ogi-phylo-results/larch3-r21.e5SIe8JE/history/late.out) recomputed all 884 triple nullities and checked each of the 24 saved integer assignments on all 1,053,600 preceding inequalities. All passed. Of the 884 additions, 869 each exclude all 24 assignments and the other 15 each exclude 14. Just one row separated the pass 3 fractional prices, and none separated pass 5. The final split proof uses 29 additions across 144 of 467 leaves. This supports a separate quota for violations of feasible integer assignments even at nonnegative fractional slack. Defeating a finite panel alone supplies no global proof.

## Reproduction and limits

The [driver](benchmark-r21-history.py) rebuilds the four tables from archived measurements. Add `--refresh` in the historical Python environment to rerun the five hash-pinned [readers](../../ogi-phylo-results/larch3-r21.e5SIe8JE/history/) with NumPy, SciPy and the original pricing libraries. The driver requires a fresh output directory and checks refreshed text against the archive.

~~~bash
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
out=$(mktemp -d)/report
taskset -c 10 /tmp/larch-atg/env/bin/python -B publication/benchmark-r21-history.py ../ogi-phylo-results "$out"
for file in "$out"/*.tsv; do cmp "$file" "publication/${file##*/}"; done
~~~

Two optional R20 development exports were stopped during sustained host throttling, both with exit 143. A separate [checkpoint reconstruction](../../ogi-phylo-results/larch3-r21.e5SIe8JE/history/sweep.log) reproduced the saved payment 623.40523836 and checked its capacity constraints. Its floating fit of 623.40619483 differed by more than the chosen 0.0001 agreement tolerance. The proposed mutation comparison therefore never ran. Neither diagnostic contributes a solver result.
