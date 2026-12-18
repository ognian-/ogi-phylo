# R11 · Predicting row payments and preserving integer search

18 December 2026 · [R10](TEMPORAL.md) · [Native commands](../README.production.md) · [Proof register](ACTIVATION.tsv) · [Archive](../../ogi-phylo-results/larch3-activation.r4byyuCr/)

**No retained global lower bound changed.** The most useful improvements
were in search cost and recovery. Starting from the parent basis cut
numerical fit work by **58.2%** on 594 d10 boxes that both methods
independently excluded. The corrected compact log recovered all 11,452
saved exclusions. Only the larger log kept new progress after resuming.

**An immediate increase can mislead the scheduler.** Cold d7 reached
**4,219** after adding guards while holding all old weights fixed, two
points above R10's best comparable cold trial. From a later d7 parent
a full refit instead won. The residual spectrum improved average forecast
accuracy on the primary panel without improving the selected endpoints.
There is no basis yet for enabling an adaptive policy by default.

| Case | Verified tree | Historical LB | R10 native | Best new trial | Retained native | Shortfall to history | Tree gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 10,997 | 10,997 | 10,997 | 18 | 873 |
| d2 | 493 | 493 | 493 | — | 493 | 0 | 0 |
| d3 | 9,364 | 7,938 | 7,918 | 7,918 | 7,918 | 20 | 1,446 |
| d4 | 14,227 | 11,044 | 11,025 | 11,018 | 11,025 | 19 | 3,202 |
| d5 | 392 | 392 | 392 | — | 392 | 0 | 0 |
| d6 | 853 | 853 | 853 | — | 853 | 0 | 0 |
| d7 | 4,247 | 4,247 | 4,247 | 4,247 | 4,247 | 0 | 0 |
| d8 | 2,217 | 2,217 | 2,217 | — | 2,217 | 0 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | — | 1,770 | 0 | 0 |
| d10 | 629 | 628 | 613 | 613 | 613 | 15 | 16 |

The [verification ledger](../../ogi-phylo-results/larch3-activation.r4byyuCr/verified.tsv)
covers **100 fresh endpoints and ten retained proofs**. A dash means
replay only. The six closed cases remain globally optimal. On d4 the
archived full control reached 11,020. The best **new** d4 trial reached
11,018. Neither displaced 11,025. The strict historical comparison
returned 1 as expected, with four native reconstruction gaps.

[Completed fits](#what-did-a-completed-pricing-round-buy) ·
[Action outcomes](#repricing-now-and-gaining-later) ·
[Forecasts](#what-the-spectral-operator-predicted) ·
[Checked history](#earlier-checked-assignments) ·
[Integer search](#d10--separate-the-cost-of-a-box-from-the-path-through-the-tree) ·
[Reproduction](#how-to-reproduce) · [Next tests](#what-to-test-next)

## What did a completed pricing round buy?

The [completion comparison](../../ogi-phylo-results/larch3-activation.r4byyuCr/completion/comparison.tsv)
starts on the same three R7 parents as R10. Each arm has 128B production
units and 120B verification units. Full and rows are archived controls
with fresh independent replay. Each new schedule buys the first ordinary
rows-only round using at most half the budget, then starts full restoration
from the same input. On a tie or lead at the first full round, `keep`
can continue that process. `restart` stops and chooses an eligible output
to resume. The rows receipts, work, full caps and first measured full
round agreed in all three pairs.

| Case | Parent | Full | Rows | Restart | Keep | Rows + integral check | Delayed start of full B |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 10,996 | 10,996 | **10,997** | 10,996 | 10,996 | **10,997** | 37.528 |
| d3 | 7,887 | 7,917 | **7,918** | **7,918** | 7,914 | **7,918** | 21.876 |
| d4 | 11,003 | **11,020** | 11,018 | 11,016 | 11,017 | 11,018 | 24.694 |

**All six rows pilots completed.** First-round pivots were 5,015,
4,599 and 1,907, respectively. All selected full restoration. The
first rows and full bounds were tied on d1, 7,906 versus 7,908 on
d3 and 11,009 versus 11,010 on d4. In particular, d1's rows route
was tied before the expensive second fit that eventually justified
its higher bound. Completing one pilot did not settle which route
deserved the remaining work.

The [cost estimates](../../ogi-phylo-results/larch3-activation.r4byyuCr/completion/forecasts.tsv)
use measured startup, first ordinary interval, bank dimensions and extra
pivot scans plus publication reserve. The full route's predicted versus
observed work to a first completed round after restart was **14.83 vs
17.82B** on d1, **10.82 vs 26.19B** on d3 and **10.56 vs 8.44B** on d4.
On d3 the opening full fit needed 1,024 pivots and the first round
3,527, while the subsequent restart needed 2,000 and 6,154. The model
underestimated that shift. No interrupted round on these three pairs
supports a real-data estimate for censored cost. The harness tests that
case separately. Live continuation avoided startup but changed the
search path and lost four points on d3. Leave both policies optional.

**The timing of the root test matters on d1.** With the modular bonus,
the first ordinary charge reached 10,996 even though the raw fraction
was 197,926/18. One root check spent 5.729B and 1,253 pivots without an
exclusion. The ordinary final search proved 10,997 after the next
pricing round, spending 22.351B and 3,350 pivots at a single node.
The full producer spent 115.054B versus 109.325B in the archived rows
control. Neither d3 nor d4 triggered this early check.

We had worried that reserving half the remaining work for another
round could starve the successful root. The [terminal allowance repeat](../../ogi-phylo-results/larch3-activation.r4byyuCr/terminal/integral.tsv)
showed the first check actually happened **before** that point and
the outcome was unchanged. The shipped allowance can spend the
remaining unreserved work, up to 32B, when a repeat of the last pricing
round no longer fits.

A separate [one-line sensitivity test](../../ogi-phylo-results/larch3-activation.r4byyuCr/charge/charge.patch)
required the raw fraction itself to equal the target. An unchanged
relink first matched the corrected executable byte for byte. At
65,976/6 on pass two, the [raw trigger](../../ogi-phylo-results/larch3-activation.r4byyuCr/rawcheck/integral.tsv)
proved 10,997 directly for 22.345B. Final branching then spent 9.364B
testing a higher target, taking total work to 118.683B. The three
tested root schedules and ordinary rows produced the same proof bytes.
The raw trigger remains an archived diagnostic. The simple rows
control remains the cheapest of these d1 proofs.

## Repricing now and gaining later

The [five-arm experiment](benchmark-activation.md) used the same
ordinary guard schedule in every arm. At the first eligible fit we
compared continuing (`none`), an unchanged-bank refit (`same`), adding
guards while preserving old payments (`frozen`), unrestricted guard
repricing (`refit`) and a short integer search (`integer`).
The first four parents had 96B each. The two cold starts allowed 2.4B
for the starter. Cells show **replayed lower bound (actual production B)**.

| Parent | None | Same | Frozen | Refit | Integer |
|---|---:|---:|---:|---:|---:|
| Cold d7 | 4,203 (74.66) | 4,210 (90.15) | **4,219 (87.23)** | 4,217 (82.52) | 4,203 (79.86) |
| Cold d10 | **613 (44.55)** | **613 (44.56)** | **613 (44.56)** | 612 (49.20) | 611 (39.87) |
| d7 from pass 35 | 4,246 (64.10) | 4,246 (67.62) | 4,246 (66.05) | **4,247 (74.54)** | **4,247 (79.34)** |
| d7 from pass 38 | 4,247 (42.88) | 4,247 (47.61) | 4,247 (42.75) | 4,247 (44.04) | 4,247 (61.09) |

**The immediate response can rank actions backwards.** On cold d7
the common pass-five candidate was 4,203. Frozen guards cost 19.5M,
left the current integer bound unchanged and paid no previously unpaid
rows. Unrestricted refitting spent 11.16B immediately, raised the
candidate to 4,205 and activated 670 old rows. Frozen guards ultimately
won by two points at a cost of 4.72B more total work. The previous best
of these comparable R10 cold arms was 4,217. No claim follows about a
higher bound than the existing global d7 proof.

The earlier d7 continuation reversed that ordering. At pass 36, both
refit and integer search activated 29 previously unpaid rows and
reached 4,246 immediately. Both later proved optimality. The
[complete lineage](../../ogi-phylo-results/larch3-activation.r4byyuCr/paths.tsv)
with refit cost 597.626B units, slightly above R10's 597.601B. Starting
from pass 38 made it easy to close the last two points using any arm,
but required a longer parent history.

On the [16B panel](../../ogi-phylo-results/larch3-activation.r4byyuCr/panel/results.tsv),
`rows3` rose from 7,903 in the control to 7,906 with either refit.
Frozen stayed at 7,903 and integer reached 7,904. On `base4` both
refits and integer reached 11,011 versus 11,010 for none and frozen.
The d1 endpoints were all 10,996. Three other parents never reached
the trigger. All endpoint comparisons include the work of building
the rankings, including when a later intervention ran out of budget.

## What the spectral operator predicted

The candidate matrix has one row per old unpaid inequality and one
column per stored assignment or rounded hint. Its entries are positive
shortfalls divided by the row divisor. The direct score is the row
sum. Regress out the intercept, support size, slack and age, then
estimate the leading mode using the at-most-eight-column Gram matrix.
The mode and overlap with the direct nominations supply additional
forecast features. Neither prediction changes which constraints count
toward a proof.

The [coverage audit](../../ogi-phylo-results/larch3-activation.r4byyuCr/scored/coverage.tsv)
matched **8 of 11 parents** across five datasets. `base3`, `base10` and
`chain10` had no trigger. All 40 matched arms supplied endpoints.
Only 30 supplied a next payment slate. Missing outcomes were censored.
All pre-action histories here contained rounded hints alone. The
checked-assignment test follows separately.

Hold out each entire dataset including alternate starts. Give each
training dataset equal weight before applying the similarity kernel.
The target is the verified gain from the common trigger candidate per
billion units of **total** production, relative to `none`. Only the
independently verified endpoints enter the record table. Count and mass
forecasts use per-dormant-row rates and rescale to the test bank.

| Forecast | Rate MAE | Count MAE | Mass MAE | Selected rate gain vs none | Selected LB gain vs none |
|---|---:|---:|---:|---:|---:|
| Training mean / best training action | 0.06378 | 35.89 | 6.067 | **0.07213** | 1.067 |
| Direct features | 0.05625 | 35.46 | 6.157 | 0.06947 | 1.067 |
| Direct + residual | **0.05444** | **34.65** | **5.847** | 0.06961 | 1.067 |

Errors and gains are averaged within dataset before averaging across
datasets. The residual reduced rate error on four of five datasets,
with d4 the exception. Only `base4` changed action between the two
models, from unrestricted refit to the cheaper unchanged-bank refit.
Both reached 11,011. **No selected endpoint improved over the simple
held-out schedule.** In hindsight, always using `same` gave the largest
fixed rate gain (0.08128), while always using `refit` gave the largest
fixed mean endpoint gain (1.600). The rate oracle achieved 0.08966.
These last three are in-sample references. See the [decisions](../../ogi-phylo-results/larch3-activation.r4byyuCr/scored/decisions.tsv)
and [forecast errors](../../ogi-phylo-results/larch3-activation.r4byyuCr/scored/accuracy.tsv).

**Identifying individual rows was much harder.** Across the 30 measured
slates, 1,072 old row payments turned positive. The top 64 direct ranks
found two and the residual ranks found three, all on the cold d7 refit.
For each slate with `n` dormant rows, `a` activations and `k` nominations,
uniform sampling without replacement has expectation `k × a / n`.
Summed over slates this gives **3.70** hits. The same calculation for
payment mass gives 0.444 expected versus 0.0177 direct and 0.0700
residual. These [descriptive checks](../../ogi-phylo-results/larch3-activation.r4byyuCr/diagnostics.tsv)
provide no evidence of useful top-64 enrichment. They do not assume
that the five arms are independent replications.

## Earlier checked assignments

The [supplemental experiment](benchmark-harvest.md) stopped the producer
immediately after a point had survived every inequality, before guards
could eliminate it. Another process rechecked the point on the old bank,
allowed one ordinary generation and then waited for the next eligible
decision. The three [handoffs](../../ogi-phylo-results/larch3-activation.r4byyuCr/harvest/results.tsv)
took 2.578B, 43.397B and 19.850B production units. Each child then
had a separate 96B cap. This selected sample is kept separate from
the main forecasts.

| Parent | Earlier checked point violated | None | Same | Frozen | Refit | Integer |
|---|---:|---:|---:|---:|---:|---:|
| `held10` | 2,584 / 4,733 | **613** | 611 | 611 | 612 | **613** |
| `held7` | 132 / 136,818 | **4,247** | **4,247** | 4,246 | **4,247** | **4,247** |
| `held7b` | No new trigger | 4,247 | 4,247 | 4,247 | 4,247 | 4,247 |

The denominator counts dormant rows at the trigger. On `held10` none
of the next five slates paid an old dormant row despite the many
violations. On `held7` the control activated 94, the unchanged-bank
refit 98 and the unrestricted refit 71. Frozen activated zero by
construction. The integer proof closed without a subsequent measured
slate. None of those 263 activations was nominated by either top-64
ranking. Uniform expectation was only 0.123 hits at this scale. This
sample has little ability to discriminate sparse ranking methods.

The [held-out comparison](../../ogi-phylo-results/larch3-activation.r4byyuCr/held-score/accuracy.tsv)
has just two eligible parents from two datasets. Each fold has one
training parent. Its kernel weight cancels upon normalization, so the
forecast methods must tie. Nine observed slates give eight testable
predictions for count and mass because the other dataset lacks the
integer label. This demonstrates that genuine past violations can
be preserved. More independent histories are needed to measure
their incremental predictive value.

To reproduce the descriptive expectations and dataset-specific errors,
run the following from the research checkout with `RUN` set to either
scored directory.

~~~sh
awk -f publication/benchmark-activation-diagnostics.awk \
    "$RUN/arms.tsv" "$RUN/ranking.tsv" "$RUN/predictions.tsv"
~~~

## d10 · Separate the cost of a box from the path through the tree

All runs started from the R7 `deeper/s2` opening with 954 records,
including 460 closed leaves. Its verified interval was **613–629**.
The [driver](benchmark-persistence.md) rechecked the opening and every
result. No diagnostic solve, log record or survivor can raise a bound
on its own.

**Same box.** On eligible right children we pinned the union of basis
representatives and solved twice on exactly the same rows and bounds.
Only the parent basis drove traversal. The previous basis produced
a separate witness. Of 1,324 attempts, 1,323 completed with both bases
installed. The two checks agreed on all 1,323. They closed 594 and
neither closed 729. The shadow cost **8.451B** of 18.088B total work,
including unsuccessful attempts.

The original speed comparison also required both fits to converge to the
same checked packing objective. Just **five** pairs met that standard.
Those fits used 10.203M work and 152 pivots from the parent versus
29.260M and 551 from the previous basis. This subset is too small to
describe all siblings.

A separate [repeat](../../ogi-phylo-results/larch3-activation.r4byyuCr/matched/boxes-paired/s1/discovery.json)
added cost counters for the **594 boxes independently excluded by both
fits**. The parent was cheaper on **575** of them. Fit work fell from
3,534,913,946 to 1,477,903,376 (**58.2% less**) and pivots from 66,753
to 23,763. This is a conditional comparison. The rows, bounds and
exclusion outcome match, while payments can differ. The aggregate
producer charge in the repeat was identical to the first run.

**Free search.** The previous-basis control produced 3,587 new solves
and 1,800 fresh exclusions for 18.088B work. The sibling policy produced
6,094 solves and 3,051 fresh exclusions for 20.278B work. Both had
a 22B cap. Only the sibling policy found a full-bank survivor, after
17.370B production units. Different branch decisions prevent attributing
this entire throughput difference to basis reuse.

**Persistence.** Each policy had 200B work for the first search and
22B to resume its own output. No unused work rolled forward.
[The initial comparison](../../ogi-phylo-results/larch3-activation.r4byyuCr/persistence/recovery.tsv)
exposed a bug in the compact writer. Its 8,387,155-byte payload left
477 bytes of allocated space for a 496-byte row mask. Translating rows
had consumed part of the allowance for copying the payload. On exhaustion
the writer could save a saturated prefix without the mask. The resumed
search then recovered **zero** of its 11,452 saved leaves. All 5,838
leaves with repeated multipliers came from repairs within the second
process. They gave no evidence of external recovery.

The corrected writer reserves mask capacity whenever the payload grows
and charges row translation before assigning the next solve its budget.
A regression forces the same failure on a small bank, then checks the
recovered split, exclusion, repeated multiplier and final proof.

[All three corrected runs](../../ogi-phylo-results/larch3-activation.r4byyuCr/recovery/recovery.tsv)
recovered every saved split and leaf. Every second process made fresh
exclusions. Only the larger log advanced the saved frontier.

| Prefix | First saved leaves | Recovered | Fresh exclusions on resume | Net saved leaves | Final open boxes | Final bytes | Total work B |
|---|---:|---:|---:|---:|---:|---:|---:|
| Standard, 8 MiB | 11,356 | 11,356 | 1,513 | 0 | 12 | 8,387,480 | 184.436 |
| Large, 32 MiB | 15,888 | 15,888 | 1,507 | **+1,507** | 7 | 12,802,814 | 184.412 |
| Dictionary, 8 MiB | 11,452 | 11,452 | 1,451 | 0 | 10 | 8,387,651 | 184.437 |

Each incomplete binary preorder encodes `nodes + 1 − 2 × leaves`
open boxes. They form a disjoint frontier within that search, with
no guarantee of equal difficulty. The dictionary shortened 35,647
multiplier literals by 75,372 bytes. The cap still saturated.
The large run retained 17,395 exclusions. Its peak was about 153 MB
versus 88–89 MB for the two smaller logs. In order of the table,
writing cost 152M, 168M and 143M units, and accepted leaf replay
cost 389M, 465M and 323M. These charges are included in total work.

Each first process found a full-bank survivor at about 17.37B units
and repaired its bank. No second process found another survivor.
The [per-call ledger](../../ogi-phylo-results/larch3-activation.r4byyuCr/recovery/progress.tsv)
distinguishes fresh leaves, prior leaves and repeat visits after repair.
Adding these counters across calls overstates progress. None of these
runs proved **614**. The historical target stays **628**.

## Experimental contract

The [design](../../ogi-phylo-results/larch3-activation.r4byyuCr/design.md)
was fixed before launching the comparisons. The
[additional checks](../../ogi-phylo-results/larch3-activation.r4byyuCr/supplement.md)
address questions raised by code review and the first measurements.
The original runs remain in the comparison. The corrected writer gets
a separate repetition of all three prefix policies at the original caps.

* Start with the same literal tree and the same parent proof and discovery
  state within each comparison. The producer receives no evaluation label
  or historical support list.
* Verify `source.pb` and `proof.txt` in a separate native process.
  Match observations, reference, UA, tree cost, hashes and interval.
  Ignore search metadata when checking the proof. Only that proof
  establishes a global lower bound across all topologies.
* Compare to both the R10 ten-case owner register and the historical
  [all-topology intervals](../docs/atg/horizons_intervals.tsv).
  A newly reproduced tie keeps the old owner. A better packing,
  incumbent-relative gain, survivor or additional search depth is
  insufficient to establish a record.
* Work units are the native counters. B denotes a billion and M a
  million. Budgets are ceilings. Report production, producer verification
  and independent replay separately. The campaigns ran concurrently on
  a shared machine with variable clock speeds. Elapsed times and peak
  memory are recorded. We draw no speed conclusion from elapsed time.
* This phase holds the verified trees fixed and studies certification.
  The optimizer and its default policy are unchanged.

## How to reproduce

The [native command guide](../README.production.md) covers every new
option. The [completion](benchmark-completion.md),
[activation](benchmark-activation.md), [survivor handoff](benchmark-harvest.md)
and [persistence](benchmark-persistence.md) drivers run only in the
research checkout. Their metadata, scoring scripts and benchmark inputs
are excluded from the standalone source export. The new native paths
are optional.

| Revision | Purpose |
|---|---|
| `11476000` | Frozen primary producer, controls and held-out scorer |
| `67cae43d` | Follow-up root allowance and cost counters on the same closed boxes |
| `ada87319` | Stop before eliminating a checked assignment and hand it to another process |
| `478accda` | Preserve row masks at the log capacity limit, repeat all prefix comparisons |

The primary activation experiment spent 1,680.559B production, 35.006B
internal verification and 19.726B independent replay units on 55 arms.
Of the production work, 0.302B paid for activation diagnostics.
[The complete ledger](../../ogi-phylo-results/larch3-activation.r4byyuCr/scored/arms.tsv)
keeps each arm's elapsed time, memory, charge and proof identity. Parent
preparation and verification are recorded separately. The supplementary
panel uses a separate build and separate scoring.

The isolated source export passed all **66 production tests** and its
installed binary matched the corrected research build byte for byte.
The **110** topology certification and plateau regression tests passed.
A clean export matched the simulated sync into a temporary clone of
public main. The official checkouts were untouched. The standalone
build uses libogi and ckit and requires no Python runtime.
The R10 verifier and the unpacked current verifier independently
replayed the ten retained proofs. The following artifacts are local
to the [research archive](../../ogi-phylo-results/larch3-activation.r4byyuCr/).

* [Native source](../../ogi-phylo-results/larch3-activation.r4byyuCr/larch3-native-source.tar.gz)
  and [Linux binary](../../ogi-phylo-results/larch3-activation.r4byyuCr/larch3-native-linux-musl.tar.gz)
  with [package digests](../../ogi-phylo-results/larch3-activation.r4byyuCr/packages.sha256)
* [Ten proof and tree pairs](../../ogi-phylo-results/larch3-activation.r4byyuCr/larch3-d-series-proofs.tar.gz)
  with [proof archive digest](../../ogi-phylo-results/larch3-activation.r4byyuCr/proofs.sha256)
* [Build and test log](../../ogi-phylo-results/larch3-activation.r4byyuCr/qualification.log),
  [regression results](../../ogi-phylo-results/larch3-activation.r4byyuCr/research-tests.log)
  and [archive digest index](../../ogi-phylo-results/larch3-activation.r4byyuCr/SHA256SUMS)

## What to test next

1. **Keep the unresolved d10 boxes moving.** Resume the large log
   through several processes. Measure net saved exclusions, first
   unseen box, repeated replay and the next fully checked survivor.
   Test storing disjoint completed subtrees with a separately verified
   frontier so writing can continue after a log fills. Share recurring
   row sequences as well as multipliers. Keep the final proof standalone
   and require fresh checks for every reused exclusion. A verified 614
   advances native reconstruction. Matching history requires 628.
2. **Predict whether another round will change the decision.** Replay
   full and rows after one and two rounds on independent parents from
   d1, d3 and d4. Track the raw rational charge and the modular bonus
   separately. Measure pivot growth after reloading the same rows,
   successful root exclusion and time to the next integer gain. Hold
   out whole lineages and compare with uninterrupted rows and full
   policies at equal total caps. The native thresholds are 10,997,
   7,918 and 11,025.
3. **Predict changes in the set of useful rows over time.** Collect
   multiple checked assignments per parent across successive repairs,
   keeping the exact row set each survived. Compare the violation matrix
   with the change in violations when a batch is added. Group rows by
   shared binding columns or interchangeable payment support and forecast
   group mass before trying to name individual rows. Score the next
   slate, two and four rounds later, and final verified gain at fixed
   cumulative work. Include uniform and slack-matched controls. Require
   multiple independent training histories in each held-out fold before
   interpreting a spectral scheduling result. Retain all five simple
   interventions, especially the frozen and unchanged-bank controls.
