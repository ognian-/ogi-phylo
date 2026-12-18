# R16 · Forecasting Startmat continuations

18 December 2026 · [Native experiment](R16-founder.md) · [R15](R15-startmat.md) · [Archive](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/)

[Inputs](benchmark-r16-startmat-inputs.tsv) · [All 16 controls](benchmark-r16-startmat-results.tsv) · [Partition census](benchmark-r16-startmat-partitions.tsv) · [Native comparisons](benchmark-r16-startmat-horizons.tsv)

## Does the R15 lead generalize?

**No strict wins, two ties and one loss** for the higher private-rule count
after three repairs on three new tied pairs. This verdict holds when
preserving the supplied bytes, after reassignment, at six billion units
of search work, and after the fourth repair. The modes and checkpoints
reuse the same three pairs, so they measure sensitivity. All starts
share the same 33,039-tip Startmat observations
and fixed reference. These are warm restarts. Costs exclude making the
starting trees.

The primary prediction was that the parent with more private named
partitions would reach a strictly lower checked total after indexed,
pairs and current, then remain ahead through wide. We recorded the
[late](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/late/forecast.txt),
[portfolio](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/portfolio/forecast.txt)
and [frontier](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/frontier/forecast.txt)
hypotheses before running those continuations. These pairs were held
out from the R15 restart study. Their upstream searches and initial
scores were already available in the research archive. The historical
donor pair is a separate calibration case.

The table preserves input order A / B throughout. Lower scores are
better and include the actual fixed-reference charge once.

| Pair and starting total | Private A / B | Forecast | Literal after three | Reassigned after three | Literal after four | Reassigned after four |
|---|---:|:---:|---:|---:|---:|---:|
| [Late](../../ogi-phylo-results/startmat-radius-band-comparison/REPORT.md) 59,451 | 66 / 126 | B | 59,434 / 59,434 | 59,433 / 59,433 | 59,431 / 59,431 | 59,430 / 59,430 |
| [Portfolio](../../ogi-phylo-results/atg-native.BSPHH5Oj/alternate/round-1/) 59,410 | 27 / 22 | A | 59,409 / 59,409 | 59,409 / 59,409 | 59,409 / 59,409 | 59,409 / 59,409 |
| [Frontier](../../ogi-phylo-results/startmat-59443-matched-frontiers/REPORT.md) 59,442 | 536 / 1,094 | B | 59,429 / 59,431 | 59,430 / 59,431 | 59,428 / 59,430 | 59,428 / 59,430 |

* **Late** compares ascending and wide-first radius passes. Both
  reached 59,442 and then 59,441. Normalizing the two starts saved
  one change in both branches. A normalizer alone can create an
  apparent sibling advantage if compared against a literal direct path.
* **Portfolio** compares current and wide proposals on a 59,412 parent.
  Current gained one with indexed at 2,915,806,195 units. Wide first
  gained with current at 3,017,839,538 units. This is a 102,033,343-unit
  lead in time to first gain on the literal runs, followed by a tie.
  A two-step readout would make the lead look durable.
* **Frontier** compares SPR and grammar repair of a 59,443 start. Actual
  reference charges differ, two and one. Both reached 59,434, then
  59,433. The third repair broke the tie against the forecast. This
  is the case where a short screen would miss a useful difference.

### Historical control and proof scope

The [prepared donors](R13-donors.md) at 59,408 had 6,338 and 3,494
private productions. The higher count reached **59,407** at the first
repair, and the other stayed at 59,408 in both modes. The pair has
known joint history and shares upstream components with the portfolio
pair. Counting this as a fresh success would overstate validation.
Neither result improves the historical prepared **59,406**.

The frozen R12 CLI separately certified and reopened the literal
[59,407](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/donors-1-literal-proof/checked.json)
and [59,408](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/donors-2-literal-proof/checked.json)
controls and the strongest new pair,
[59,409 A](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/portfolio-1-literal-proof/checked.json)
and [59,409 B](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/portfolio-2-literal-proof/checked.json).
These pins use the 59,946 source and a quick floor of 48,615. The
[separate verified floor](R12.md#startmat-from-one-founder) of 52,783
on matching observation and reference identities leaves gaps of 6,624
and 6,626 to the best calibration and held-out witnesses respectively.
This study contributes no new lower bound.

## What a pairwise count measures

For sets of complete named productions A and B, the difference between
their private counts is exactly
\[
|A\setminus B|-|B\setminus A| = |A|-|B|.
\]
A tree contributes one partition per branching node. At equal scores,
this two-tree predictor chooses the more resolved tree. At a shared
parent cover with different partitions each tree contributes exactly
one private production. The shared-cover counts therefore tie by
construction. Three or more distinct trees allow different multiplicities
of the same partition across the family.

We also measured a post hoc representation change. Suppress every
non-root internal node whose incoming edge carries no endpoint
difference, attach its children to its parent, then rebuild the
dictionary of complete named partitions. This preserves the displayed
assignment cost. It can change future move options. No optimization ran
on a contracted tree. The offline implementation uses exact named covers
and child partitions, with hashes used only for indexing. Endpoint
totals and reference charges matched the frozen checker.

| Pair | Branching nodes A / B | Suppressed A / B | Private after contraction A / B | Shared-cover private per tree before → after |
|---|---:|---:|---:|---:|
| Late | 11,677 / 11,737 | 0 / 61 | 7 / 6 | 62 → 3 |
| Portfolio | 12,353 / 12,348 | 744 / 737 | 8 / 10 | 7 → 4 |
| Frontier | 12,043 / 12,601 | 359 / 910 | 70 / 77 | 428 → 29 |
| Historical control | 15,228 / 12,384 | 3,583 / 773 | 534 / 500 | 2,817 → 180 |

The ordering flips in both tied families. Frontier's 558-rule lead
shrinks to seven, still favoring the losing parent. The sign of a count
can hinge on uncharged resolution. Simply choosing the more resolved
contracted tree would still miss the informative held-out case.

The [retention columns](benchmark-r16-startmat-partitions.tsv) count
rules initially private to the row's parent and present at each final
endpoint. In late, each branch kept all its contracted private rules and
acquired none from the other parent. On frontier, B kept all 77 and A
kept 68 of 70, acquiring one from B. A still won. Portfolio is different.
Both endpoints contain four of A's eight and five of B's ten contracted
rules. Equal counts do not establish equal sets. Acquiring a sibling's
rule here means **independent rediscovery**. These control processes
never received one another's bytes.

## Protected native comparisons

The [frozen native plan](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/forward/PLAN.md)
used late A as the direct tree with B as its only donor. Portfolio
uses B as direct, A and a 59,411 current-pairs tree C as donors. This
menu tests the actual nomination and accounting against known controls.
Its outcomes do not supply additional held-out examples. The
[frontier extension](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/extra.plan)
uses A as direct and B as donor, then reverses the order to test
abstention. Both orders were specified before those continuations.

Nomination uses whole-family privacy with two rules subtracted per
extra change at intake. The raw forecast favors late B by 60. The
portfolio menu has 23 / 18 / 2 private rules in A / B / C order. A's
five-rule advantage survives inclusion of C. C has an additional
one-change debit. The contracted portfolio menu has 4 / 5 / 0 rules.
This diagnostic representation would have abstained on late and
portfolio. Frontier B would still be nominated from A by seven rules,
and A rejected from B. That observation needs a fresh test.

Each native call reserves a full 9.6 billion units for the four direct
repairs including assignment, 2.4 billion for audit, and adds a separate
12 billion family allowance. Screening and a single donor assignment
are debited from the latter. The remaining work is split equally across
the literal and reassigned three-call donor paths. The direct checkpoint
for comparison comes from its third call. A family can win this forecast
and still fail to improve the already available fourth direct result.

| Integrated case | Forecast | Direct at three | Donor literal / reassigned at three | Published | Direct work | Extra family work |
|---|---:|---:|---:|---:|---:|---:|
| Portfolio | +5 | 59,409 | 59,409 / 59,409 | 59,409 | 3,059,112,966 | 4,698,089,041 |
| Late | +60 | 59,434 | Both censored | 59,431 | 7,174,950,946 | 7,513,563,879 |
| Frontier A direct | +558 | 59,429 | Both censored | 59,428 | 7,143,579,134 | 7,566,398,348 |
| Frontier B direct | 0 | 59,431 | Declined | 59,430 | 7,272,827,193 | 28,990,666 |

All four direct prefixes matched their standalone controls through the
fourth repair, including verified tree bytes and work. Every completed
donor call matched its corresponding standalone call too. The native
replay checked [nine portfolio files](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/portfolio-horizon-replay/checked.tsv)
and [13 late files](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/late-horizon-replay/checked.tsv).
None of the integrated trials improved on its sequential endpoint.

The late and portfolio pilots each wrote a bounded result, stdout and timings.
I changed the running shell driver to add the pre-run census, and Bash
failed to parse its remaining commands. The native exit codes and end
timestamps were therefore lost. I separately sealed the artifacts and
performed the manifest checks, control comparisons and independent
verification. The archive retains the wrapper logs and a `WRAPPER.md`
note in both directories. Subsequent runs use a frozen driver.

### What the reversed order missed

The pinned [frontier trial](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/frontier-horizon/run/RESULT.json)
kept SPR A as direct. The highest forecast of the study nominated
grammar repair B. Both donor branches reached 59,433 after two calls
then stopped at the same verification limit as late. A reached 59,428.
An independent replay checked [13 files](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/frontier-horizon-replay/checked.tsv).
The screen spent 28,990,346. Total extra family cost exceeded the
direct path's cost with no improvement.

The [reverse trial](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/frontier-reverse/run/RESULT.json)
kept grammar repair B as direct. SPR A was a distinct topology with
536 new rules. Its private-rule contrast was −558, clipped to zero.
The screen consumed 28,990,666 units and declined the donor without
paying for assignment or repair. The direct tree finished at 59,430.
The [eight verified files](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/frontier-reverse-replay/checked.tsv)
include both input trees. In the independent literal control A had
already reached 59,429 on the third call, beating B's fourth-call
endpoint by one. A's fourth call gained a further point. This is
an observed missed nomination. Whether the screened-out branch
would have completed all those calls on a smaller lease is separate.

The [predicted frontier censoring](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/forecast-frontier-extra.txt)
used known standalone traces and the preceding late results. The
[frontier admission calculation](benchmark-r16-startmat-frontier-cap.tsv)
gives a joint threshold of 12,607,889,903 for the unchanged B traces.
Paying for both full third repairs at their standalone costs would
consume 10,329,323,518 including the integrated screen and assignment.
This is a conditional calculation. Only late received a full 13 billion
diagnostic.

### Why the late comparison was censored

The late donor's literal and normalized paths each reached 59,441 after
two calls. Both then reported `verification_resource_cap`. Their separate
third-call control scores cannot be credited to this integrated run.
The [admission calculation](benchmark-r16-startmat-cap.tsv) accounts for
the stop without assuming either path was inherently unaffordable.

1. The native screen used 32,073,580 units and donor assignment used
   1,375,633,513. Splitting the remainder gave each path 5,296,146,453.
   The literal path had 2,299,710,474 left before its third call.
2. The [producer](../src/larch3_production_optimize.cpp) reserved the
   smaller of one quarter and the [500 million search limit](../include/larch3/larch3_plateau.hpp).
   Publication could therefore spend 1,799,710,474. After layout work
   of 480,471 the [admission check](../src/larch3_plateau_pairs.cpp)
   divided the remainder by three. The resulting limit was 599,743,334
   cells per pass.
3. The [independent record count](benchmark-r16-startmat-cap.pl)
   found 44,982 nodes and 15,079 distinct mutation sites in the matching
   standalone tree. The 678,283,578 cells exceed that limit. With
   [transition journal emission](../src/fitch.cpp), one assignment
   pass and one verification pass suffice. Twice the cells plus layout
   equals the standalone publication charge of 1,357,047,627 exactly.
   The reassigned path has two more nodes and the same issue.

Holding the two search traces fixed, the current three-pass reservation
requires at least 12,471,562,647 family units for both calls. A
mode-specific reservation of two passes for journal emission, with
three retained for two-pass emission plus verification, would admit
both under the original 12 billion. Check each pass against the actual
remaining meter and preserve the independent verification. This is a
proposed change to admission only.

### Diagnostic with a larger allowance

We repeated the late comparison as a diagnostic after observing the
cap. The pinned R16 binary had SHA-256
`fe5319c78e1b13f7ac5f3fedec84ab5b91264ca6c01f11e16f576950e7493e1d`.
CPU 13 ran this comparison with a 1,150-second wall limit and 13
billion family units. Direct work, horizon, menu, original bytes and
selection rule stayed fixed. The [native result](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/late-13b/run/RESULT.json)
reports `compared`. Both previously censored repairs finished and
matched the independent control trees byte for byte. All 15
[diagnostic reopens](benchmark-r16-startmat-diagnostic.tsv) passed,
including the [published witness](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/late-13b-replay/checked.tsv).

| Three-call comparison | Direct | Donor | Donor advantage |
|---|---:|---:|---:|
| Literal | 59,434 | 59,434 | 0 |
| Normalized | 59,433 | 59,433 | 0 |

The normalized direct value comes from the standalone control. The
apparent one-point lead against the literal direct path disappears
when both receive the same normalization. The published direct tree
remained **59,431**. Full family work was **10,226,758,507**, exactly
the [prediction from the control traces](../../ogi-phylo-results/larch3-r16.ukqoVen2/founder/forecast13.txt)
including screening and assignment. That is 1,773,241,493 below the
original allowance. The experiment demonstrates the distinction
between a conservative admission limit and actual expense. Only a
test of the proposed change itself could establish the behavior of
the revised two-pass reservation at 12 billion.

## Measurement and replay

Each standalone launch used the installed R15 binary, one thread,
one round, 3,600 seconds, 8,192 MiB and the same 12 billion founder
allowance. The literal arm paid for exactly the same chart assignment
as its normalized mate but resumed the original tied bytes. All eight
assignments preserved the named topology, total and actual reference
charge. All eight changed the semantic literal digest. Underlying
node ordering, child ordering and optimal internal assignments can
change together. This experiment cannot isolate their individual effects.

The [R15 independent checker driver](benchmark-r15-startmat-replay.sh)
reopened 72 files for the three held-out pairs and 14 for the
historical pair. This counts all verified event paths and the final
witness on each run, including repeats. It sums all 29,903 columns
against the original source with the frozen R12 implementation. We
carry forward the best checked score through a completed repair menu
with no strict proposal. Unfinished actions invalidate the comparison.
The six-billion checkpoint includes all completed search actions up
to that amount, including assignment and publication. The 12 held-out
processes spent 69,793,778,958 search units plus 891,019,544 audit
and 1,480,647,261 intake. Each arm ran with the same cap. Actual
consumption varied sharply with accepted repairs. The shared host had
substantial contention and clock throttling, so wall and CPU columns
are descriptive.

The [horizon replay](benchmark-r16-startmat-replay.pl) also checks
the raw inputs, remaps event IDs to fresh R15 controls and checks
producer, parents, stop, score, work and output bytes. It tests that
all family charges, including screening and equal leases, reconcile
against the trajectory and that all candidate witnesses score on the
original observations. The independent reopens, proof pins and
diagnostic partition census lie outside the search budgets.

### Reproduce

Use the archive root containing the pinned R12, R14 and R15 directories
and the R16 optimizer pilot. The pilot has SHA-256
`69026f3912905edff9e8549f1c977be226edb701bce79164d55271c8249bced6`.
The [native binary](R16-founder.md) is sufficient for ordinary horizon
use. This experimental harness also uses Bash, core Perl modules,
GNU tools and a separate C++ census against the frozen R14 build.
Search and independent checking run with an empty executable path.

~~~bash
A=$HOME/github/ogi-phylo-results
L=$A/larch3-r16.ukqoVen2/optimizer/larch3
W=$(mktemp -d)
P=publication/benchmark-r16-startmat
cpu=1
for g in late portfolio frontier donors; do
    "$P.sh" "$A" "$L" "$W" "$cpu" "$g" menu
    for i in 1 2; do
        "$P.sh" "$A" "$L" "$W" "$cpu" "$g" "single$i"
    done
done
"$P-report.sh" "$W" > "$W/comparison.tsv"
for g in portfolio donors; do
    "$P.sh" "$A" "$L" "$W" "$cpu" "$g" pin
done
for g in late portfolio; do
    "$P.sh" "$A" "$L" "$W" "$cpu" "$g" horizon
    taskset -c "$cpu" "$P-replay.pl" "$A" "$W/$g-horizon"
done
L13=$A/larch3-r16.ukqoVen2/pinned/larch3
for mode in horizon reverse; do
    "$P.sh" "$A" "$L13" "$W" "$cpu" frontier "$mode"
    taskset -c "$cpu" "$P-replay.pl" "$A" "$W/frontier-$mode"
done
"$P-tables.sh" "$W" horizons > "$W/horizons.tsv"
"$P-cap.pl" "$W" > "$W/cap.tsv"
"$P-cap.pl" "$W" frontier > "$W/frontier-cap.tsv"
"$P.sh" "$A" "$L13" "$W" "$cpu" late 13b
taskset -c "$cpu" "$P-replay.pl" "$A" "$W/late-13b"
taskset -c "$cpu" "$P-build.sh" "$A/larch3-r14.Gf6cTdtK" "$W/census"
"$P-census.sh" "$A" "$W" "$cpu"
"$P-tables.sh" "$W" partitions > "$W/partitions.tsv"
~~~

The archived controls used the same R15 commands directly, split
across CPUs 1 and 9. The `menu` action reproduces their pre-run pair
counts and writes a new timestamped prediction. In the archived run
the longer forecast notes preceded the launches. The integrated table
covers four calls at the original 12 billion family allowance and
keeps the direct checkpoint and fourth-step endpoint separate.

## Where to take the signal

Keep the sequential path protected. On a new panel, record the
individual changed partitions at shared covers and the site costs they
enable after each producer. Separate neutral resolution, reassignment
and actual sibling contrasts with a matched normalized direct path.
At a fixed work horizon, score a sibling by its gain beyond the best
of both direct modes after paying for screening. Report the first
improvement separately from a persistent lead. A useful next test is
to predict which sibling rules a direct-only path will independently
recover. This targets additional reach while distinguishing the
converging portfolio pair from the diverging frontier pair.
