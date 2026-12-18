# R14 · What did each new batch buy?

**Each of the first eight d3 batches raised the best attainable charge of its finite row bank.** All eight grew enough that their checked packings beat a rational upper bound on the preceding bank. The smallest certified gain was more than 0.52367. Rounds 2 and 4 improved the relaxation without changing the integer lower bound. On d4, the first batch improved the bank optimum by at most 0.00000000103. The next five each made a strict gain.

The [native continuations](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/growth/) ended this comparison at d3 **7,953** against a verified tree of 9,364 and d4 **11,045** against 14,227. The [R13 register](R13.tsv) already has an assisted d4 proof of 11,055. The d4 gain concerns the native path alone.

## Matched controls

Freeze the rows present immediately before a batch. Price that bank with the batch withheld, then compare with the packing after admitting the batch. All subsequent rows are outside this comparison. The [exact register](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/prefixes.tsv) gives numerators, denominators, pivots, independent control flags and bounds on the gain. Work below is in billions of pricing units.

| Case | Batch | Added | Withheld charge | Admitted charge | Gain | Withheld work | Admitted work |
|---|---:|---:|---:|---:|---:|---:|---:|
| d3 | 1 | 623 | 7943.82897259 | 7944.43536370 | 0.60639111 | 3.429 | 76.685 |
| d3 | 2 | 604 | 7944.43536486 | 7944.99967595 | 0.56431109 | 3.797 | 83.966 |
| d3 | 3 | 596 | 7944.99967595 | 7946.31982078 | 1.32014483 | 4.001 | 75.714 |
| d3 | 4 | 562 | 7946.31982078 | 7946.84350212 | 0.52368134 | 3.866 | 67.840 |
| d3 | 5 | 564 | 7946.84350212 | 7948.90406020 | 2.06055808 | 3.851 | 64.533 |
| d3 | 6 | 889 | 7948.90406020 | 7950.56250000 | 1.65843980 | 3.837 | 78.586 |
| d3 | 7 | 668 | 7950.56250000 | 7951.93916584 | 1.37666584 | 3.877 | 69.863 |
| d3 | 8 | 847 | 7951.93916788 | 7952.75033066 | 0.81116278 | 4.087 | 67.213 |
| d4 | 1 | 596 | 11038.15916955 | 11038.15916955 | 0.00000000 | 1.137 | 15.025 |
| d4 | 2 | 848 | 11038.15916955 | 11038.22154010 | 0.06237055 | 15.025 | 24.995 |
| d4 | 3 | 898 | 11038.22154010 | 11040.04027505 | 1.81873495 | 24.995 | 25.088 |
| d4 | 4 | 937 | 11040.04027505 | 11043.55040372 | 3.51012867 | 25.088 | 27.557 |
| d4 | 5 | 628 | 11043.55040527 | 11044.03667547 | 0.48627020 | 1.303 | 22.639 |
| d4 | 6 | 871 | 11044.03667547 | 11044.63541466 | 0.59873919 | 22.639 | 25.549 |

Every d3 control comes from a separate no-generation process. The [first four](R13-prices.md) reproduced the recorded restart work and pivots. The original discovery runs lack those full price vectors. For the later four, we compared all prices and payments with the recorded growth path. Two intermediate prefixes required their own certificates. Single-round repeats of steps 5 and 7 from the same parent reproduced both histories through their first growth frame byte for byte, including all numerical prices. Those prefixes verified at **7,949** and **7,952**.

All eight independent refits preserved the direct payment support. At prefixes 4 and 6 the refits reproduced every price bit. At 5 and 7 the largest changes were 1.02 × 10⁻⁹ and 4.71 × 10⁻¹⁰ or less. Rational reconstruction changed 297 masses at prefix 1 and 328 at prefix 7. The integer endpoints held. The [state table](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/states.tsv) marks unpaired price differences with `NA` and maximum −1.

For d4 the control is the actual pre-admission fit in the ongoing run. Its work can be the preceding batch's pricing work. There are no independent d4 prefix repeats here. Only the published checkpoint endpoints at steps 0, 4 and 6 carry proof credit on that path.

The [invocation ledger](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/runs.tsv) separates costs. The growing d3 path consumed 636.214 billion producer and 4.253 billion verification units after its starting bank. The d4 path consumed 211.876 and 1.682 billion respectively. The two d3 single-round reproductions cost a further 150.368 and 1.418 billion. The eight frozen controls together cost 44.610 and 5.670 billion across R13 and R14. The first four controls predate this round. Growth costs include generation and opening, so adding the pricing columns to those totals would double count work.

## How to distinguish a better bank from a better fit

Let \(A_i\) and \(b_i\) denote a row's signed coefficients and right-hand side after division by its scale. A packing of nonnegative weights \(y\) must satisfy \(A^\top y\le c\), with unit site capacities and zero private occurrence capacities. Its objective is the baseline plus \(b^\top y\). Any nonnegative price vector \(x\) satisfying \(Ax\ge b\) bounds that objective above by the baseline plus \(c^\top x\).

The [analysis](benchmark-r14-prices.cpp) tries the packing denominator and a scale of \(10^{11}\) for each price vector. It rounds to nonnegative integers, repairs occurrence-only inequalities first, then increases site coordinates to satisfy the remaining rows. All nonzero site coefficients here are positive. Every repaired candidate must pass a full exact check of the stored inequalities. The smallest accepted [cover](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/covers.tsv) bounds the finite LP. It says nothing about a tree upper bound. Only the native proof checker certifies the all-topology lower bound.

For each prefix we also reconstruct the exact packing objective, signed loads and unused capacities. Blocks, original site and occurrence coordinates, weight premises and earlier recipes must agree across histories. Primitive and cut IDs remain separate when appending primitives. The gap between any admitted charge and its corresponding upper bound was less than 0.000003. Subtracting the old upper bound from the new charge gives a rigorous lower bound on the gain, even if a numerical solve stopped shy of the optimum.

The [negative controls](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/reject/negative.sh) independently altered the parent proof identity, a payment, a coefficient and an unused capacity. The analysis rejected all four files.

For the inherited cover \(x\), the exact excess of the new packing above the old upper bound is

\[
\sum_i y_i (b_i-A_i x) - x^\top(c-A^\top y).
\]

Only newly added rows can contribute a positive first term. Other paid rows and unused capacity can absorb much of it. At d3 step 5 just four new payments supplied 2.07185 units of positive violation and 2.06056 remained. Step 6 paid 25 violating rows for 2.66233 units. Other new rows absorbed 0.25000, earlier rows 0.52562 and unused capacity 0.22828, leaving 1.65844. The [balance table](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/balance.tsv) checks this identity on common integer scales.

## Persistence, delayed first payments and returns

A new row can be paid immediately, first paid later, or stay unpaid throughout observation. A return is a positive direct payment after at least one unpaid step and an earlier payment. Indirect use through a cut is outside these counts. No new cuts were added and all inherited cuts keep their original inputs. Later cohorts have less time to activate.

| Case | New family | Added | Paid at birth | First paid later | Paid at end | Of those, delayed first payments |
|---|---|---:|---:|---:|---:|---:|
| d3 | Incidence | 775 | 85 | 47 | 63 | 26 |
| d3 | Shape | 4,578 | 18 | 16 | 30 | 13 |
| d4 | Incidence | 744 | 48 | 18 | 43 | 10 |
| d4 | Shape | 4,034 | 6 | 0 | 5 | 0 |

Of the 63 delayed d3 additions, 27 first paid one step later and 36 needed at least two more steps. One waited six. The d3 trajectory recorded 107 return events including 17 on new rows, and d4 recorded 25 including five on new rows. These events can recur on the same row. The [cohorts](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/classes.tsv) separate the starting bank, where first appearances are left-censored, from newly admitted rows.

At d3 step 8, 357 of the initial 478 payees still appeared. Of these, 336 paid continuously and 21 returned after a gap. On d4, 252 of the initial 339 appeared at step 6, 244 continuously. The [full overlap table](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/retention.tsv) tracks all pairs of steps.

## A recurring payment with an exact substitute

Classifying new inequalities by the preceding feasible cover separates some useful candidates. On d3, 68 of 321 violating incidence rows paid immediately, versus 17 of 454 others. However, 28 of those other rows first paid later. For shapes just 16 of 2,784 violations earned immediate weight. These counts use strict inequality on the integer cover and depend on which feasible cover was chosen. A violation can disappear when the dual moves along an optimal face.

The two d3 shapes `p28784` and `p28457` illustrate a second problem with learning directly from payments. On entry at step 6 their margins were **+0.5** and **−0.5** respectively. Both immediately took weight 1/2. Their positive and negative contributions to the inherited cover cancelled. Both stayed active through step 8.

| Row | Introduced | One-based sites | Right-hand side |
|---|---|---|---:|
| p28784 | Step 6 | 6189, 7560 | 1 |
| p28457 | Step 6 | 8532, 9438 | 1 |
| p130 | Starting bank | 6189, 9438 | 1 |
| p142 | Starting bank | 7560, 8532 | 1 |

Every listed coefficient is one. The sum of the first two inequalities equals the sum of the last two. Moving the same amount from each new row to each original one preserves every site load, occurrence load and the exact objective. At steps 6, 7 and 8 the second new row carried at least as much mass as the first. The [exchange audit](benchmark-r14-prices-exchange.sh) therefore eliminated the entire first payment at each step, moving 1/2, 0.49708879 and 0.26876903 respectively. These are three separate packing identities. The same test found no other exchange of this form among paid new two-site shapes on the primary d3 and d4 paths. Longer cycles and other dependencies remain possible.

The step 6 replacement retains charge \(8395794/1056 = 7950.5625\) on the bank with `p28784` removed. The full bank's cover bounds the charge above by 7950.56250000143. This leaves at most \(1.43\times10^{-9}\) of possible loss in the finite optimum. Both packings round up to **7,951**. These identities refer to the observed banks. Removing a row during growth could change the prices used to generate later batches.

The [switch script](benchmark-r14-prices-switch.sh) rewrites the three v5 packings directly, without solving another LP. It leaves all cut premises intact. The [native replays](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/switched/) verified **7,951**, **7,952** and **7,953** using 708,882,902, 708,880,878 and 709,334,896 verifier units respectively.

## One native omission

The [omission test](benchmark-r14-prices-omit.sh) reconstructs the step 6 catalogue from its recorded recipes and removes only `p28784`. It keeps `p28457` and every other inequality, including every inherited cut. The native `BANK1` reader rebuilds all coefficients. It starts with the step 5 receipt's selection and has no saved numerical basis. The [comparison](benchmark-r14-prices-check.sh) checks the source, partition, coordinates and all 30,667 remaining rows after adjusting the shifted primitive ordinals. It then verifies the resulting proof in a fresh process.

The [native omission](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/omission/) exactly recovered \(890463/112=7950.5625\). Independent replay verified **7,951** against 9,364, leaving a gap of 1,413. The fit took 15,230 pivots and 144,980,690,040 producer work units, followed by 708,749,812 verifier units. It reused 511 selected rows. Its initialization differs from the original growth fit, so this is not a matched timing comparison.

The explicit exchange leaves 512 paid rows. The new native fit paid 494. They share 455 payees but only 185 identical positive weights. **Payment turnover alone can overstate how much the relaxation changed**, even with the same bank and identical charge.

## Forecasting implications

A durable payment can be entirely interchangeable. For a proposed change \(z\) of row weights, test

\[
A^\top z=0,\qquad b^\top z=0,\qquad y+z\ge0.
\]

The first two equalities define a null space of the combined incidence and objective matrix. Include the signed private occurrence coefficients. The last condition determines whether the current support can actually make the exchange. A projection onto a linear subspace alone drops this constraint.

For future tests, group equivalent payment changes before scoring forecasts of retained value. Report direct payment as one outcome, and estimate the loss in attainable charge under omission as a separate outcome. Use the same inherited bank and family mix, pin feature timestamps before generation, and score later first payments separately from returns. This single example was chosen after seeing the trajectory. Estimating how often exchanges matter requires a new held-out path.

## Follow-up on four more batches

The [separate extension](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/additional/prefixes.tsv) follows each trajectory four steps further. It uses the actual pre-admission fits. Each of the eight new batches strictly increased the finite optimum. The d3 minimum gains in order exceeded 0.31490, 0.31081, 1.99111 and 2.64085, taking the checked bound to **7,959** at step 12. The d4 gains exceeded 0.72627, 0.25185, 0.03932 and 0.21845. Its integer bound reached **11,046** and stayed there for three more steps.

Of the additions already in the primary study, 53 on d3 and 18 on d4 received their first payment only in the extension. At the new endpoints, 25 and nine of these still paid. Including the new batches, 55 of 128 paid additions on d3 and 20 of 68 on d4 first paid after admission. The [extended exchange audit](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/additional/exchanges.tsv) found `p28784` paid and fully replaceable for all four extra steps too. That makes **seven consecutive payments** with an exact substitute. The follow-up tested algebraic substitution only. The three rewritten proof replays and one LP omission above remain the independent checks.

## Two incremental rounds on the longer paths

The [supplementary table](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/tail/prefixes.tsv) follows the R14 incremental solver from the ordinary four-round endpoints. Both calls successfully [reused the basis](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/tail/reuse.tsv) twice. We use each call's initial prices as the first withheld control and its next prices as the second. The new initial cover values differ from the preceding terminal values by at most \(3\times10^{-10}\). The earlier tables remain unchanged. No paired restart tests the speed benefit of reuse here.

| Case | Batch | Added | Withheld charge | Admitted charge | Certified interval for finite optimum gain | Admission pricing work |
|---|---:|---:|---:|---:|---:|---:|
| d3 | 13 | 723 | 7958.00803280 | 7959.64201505 | [1.63397896882, 1.63398461069] | 57,236,407,229 |
| d3 | 14 | 852 | 7959.64201505 | 7960.16958496 | [0.52756754931, 0.52757209465] | 72,364,631,026 |
| d4 | 11 | 591 | 11045.87133489 | 11046.02379284 | [0.15245565804, 0.15246038228] | 15,830,733,751 |
| d4 | 12 | 848 | 11046.02379284 | 11046.12711394 | [0.10331866772, 0.10332240793] | 13,122,513,816 |

The two calls produced checked bounds of **7,961** on d3 and **11,047** on d4. In all, 14 of 14 d3 batches and 11 of 12 d4 batches provably raised the finite optimum. The d4 native result remains eight below the assisted record.

The [longer histories](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/tail/follow.tsv) identify 26 d3 and nine d4 earlier additions that first paid in these two rounds. Of these, 19 and eight still paid at the endpoint. Across all cohorts, 58 of 140 d3 paid additions and 17 of 66 d4 paid additions first paid after admission. The [exchange test](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/tail/exchanges.tsv) still eliminates `p28784` at both new steps, for nine consecutive payments. A second identity at step 13 replaces `p33241` plus `p27233` with `p131` plus `p27236` at weight 0.01411413 each.

### A shape with demonstrable value within a two-row subset

Only two of the 848 new d4 inequalities receive positive weight at step 12, the incidence row `p46669` and the four-site shape `p46698`. There were no new cuts. Keeping all 50,435 previous inequalities and just these two additions therefore suffices for the recorded packing.

What can that smaller bank pay if we remove the shape? The incidence row violates the preceding cover by 0.01167315174. Raise private occurrence price 5930 by that amount and raise site price 917 by the same amount to preserve bridge `p2512`. These are zero-based history coordinates. Only the site increase costs objective. The [integer check](benchmark-r14-prices-pair.awk) rechecks every old inequality and the added incidence row.

The resulting [cover](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/tail/pair.tsv) caps the incidence-only extension at 11046.03546842402. The pair pays 11046.12711394, so the shape contributes **at least 0.09164551598** within that restricted comparison. Both numbers have ceiling 11,047. Only a feasible packing can earn that lower bound.

Of the other 846 additions, 519 already satisfy this cover and can stay in the comparison. The remaining [327 violations](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/prices/tail/complements.tsv) comprise 36 of 99 incidence rows and 291 of 747 shapes. To match the recorded charge without `p46698`, a packing must pay at least one of those 327 and their total payment-weighted deficit must reach 0.09164551598. This follows from the same charge identity used for the batches. It leaves open whether the full bank can replace the shape.

## Reproduction

The inputs are the archived R12, R13 and R14 sibling directories, including the R13 installed executable, R13 frozen fits and R14 growth controls. The scripts use Bash, standard Unix tools and a C++20 compiler supporting 128-bit integers. The native commands use CPU 6 with an empty executable search path.

```bash
A=$HOME/github/ogi-phylo-results
S=$A/larch3-r13.0nYf7N7K
R=$A/larch3-r14.Gf6cTdtK
D=$(mktemp -d)
P=$D/prices
publication/benchmark-r14-prices.sh "$S" "$R" "$P" 6
publication/benchmark-r14-prices-exchange.sh "$S" "$R" "$P"
publication/benchmark-r14-prices-switch.sh "$S" "$R" "$P" 6
publication/benchmark-r14-prices-omit.sh "$S" "$P" "$P/omission" 6
publication/benchmark-r14-prices-check.sh "$S" "$P" 6
(cd "$P" && sha256sum --quiet -c SHA256SUMS exchange.sha256)
(cd "$P/switched" && sha256sum --quiet -c SHA256SUMS inputs.sha256)
(cd "$P/omission" && sha256sum --quiet -c SHA256SUMS check.sha256)
cmp "$P/prefixes.tsv" "$R/prices/prefixes.tsv"
```

With a copy of the controls in place, append `analyze` after the CPU argument to the first script to rebuild the prefix tables without running any LPs. The following commands rebuild both follow-ups from recorded growth histories. The four-round tables go to `additional/` and the final two incremental rounds use `tail/`. Each directory contains its own complete prefix history.

```bash
publication/benchmark-r14-prices.sh "$S" "$R" "$P" 6 extended
publication/benchmark-r14-prices-follow.sh "$S" "$R" "$P" extended 6
publication/benchmark-r14-prices.sh "$S" "$R" "$P" 6 tail
publication/benchmark-r14-prices-follow.sh "$S" "$R" "$P" tail 6
for part in additional tail; do
    (cd "$P/$part" && sha256sum --quiet -c SHA256SUMS follow.sha256)
    for file in prefixes follow exchanges; do
        cmp "$P/$part/$file.tsv" "$R/prices/$part/$file.tsv"
    done
done
for file in pair complements reuse; do
    cmp "$P/tail/$file.tsv" "$R/prices/tail/$file.tsv"
done
```
