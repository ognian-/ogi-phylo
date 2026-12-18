# R10 · When to refit, restart or reuse a basis

18 December 2026 · [R9](CHALLENGERS.md) · [Native commands](../README.production.md) · [Proof register](TEMPORAL.tsv) · [Archive](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/)

**Restoring the row bank without its numerical state raised two native
global bounds.** d1 reached **10,997** and d3 reached **7,918**. Both
gains came from an existing restart option run long enough to finish
its first expensive fits. The new adaptive race matched the uninterrupted
control on all three cases. Neither native gain sets a historical record.

On d7, a fractional guard refit at the trigger sufficed to reach
**4,247** from the earlier 4,245 checkpoint. The integer search was
unnecessary for this result. On d10 a parent basis reduced pivots
per solve, but the next split changed quickly. The search kept more
progress without raising the bound.

| Case | Verified tree | Historical LB | R9 native | Best new trial | Retained native | Shortfall to history | Tree gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 10,996 | **10,997** | **10,997** | 18 | 873 |
| d3 | 9,364 | 7,938 | 7,917 | **7,918** | **7,918** | 20 | 1,446 |
| d4 | 14,227 | 11,044 | 11,025 | 11,020 | 11,025 | 19 | 3,202 |
| d7 | 4,247 | 4,247 | 4,247 | 4,247 | 4,247 | 0 | 0 |
| d10 | 629 | 628 | 613 | 613 | 613 | 15 | 16 |

The [historical gate](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/strict.code) still fails on four datasets.
d2, d5, d6, d7, d8 and d9 remain globally certified at their verified
tree scores. This phase holds the upper witnesses fixed throughout.
All proof comparisons use the same observations, reference and UA
under the all-topology objective. The other five datasets enter through
reverification of their retained certificates.

## Restart selection

The [comparison](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/adaptive/comparison.tsv) uses the frozen R7
parents from R9 and identical caps of 128 billion production units,
120 billion verification units, 4,800 seconds and 4,096 MiB per
route. The first two columns of results are independently replayed
R9 baselines. Both new columns are fresh R10 runs. Values in parentheses
are actual production work in billions, including all pilots.

| Case | Parent | Uninterrupted | R9 race | Adaptive | Rows only |
|---|---:|---:|---:|---:|---:|
| d1 | 10,996 | 10,996 (120.00) | 10,996 (123.13) | 10,996 (124.31) | **10,997 (109.32)** |
| d3 | 7,887 | 7,917 (118.14) | 7,917 (118.86) | 7,917 (123.13) | **7,918 (118.08)** |
| d4 | 11,003 | 11,020 (119.06) | 11,020 (118.46) | 11,020 (121.67) | 11,018 (116.36) |

### What the short pilots missed

In [R9](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/restarts/results.tsv)
none of the three rows-only pilots completed a round under a 16 billion
cap. Their first completed rounds here took 37.49, 21.81 and 24.65
billion discovery units respectively. A race that selects from such
short pilots starts with no direct measurement of their productivity.
Giving each route a full cap for diagnosis costs considerably more
than deploying one route. The [ledger](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/adaptive/results.tsv)
keeps the common ancestry, actual production, internal verification
and separate replay costs distinct.

- [d1](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/adaptive/d1/rows/discovery.json) stayed at 10,996 through
  two rounds. The final packing was exactly 65,976 / 6. The integer
  check excluded that target at the root using 3,350 pivots and
  22.35 billion branch units. Its version 6 proof establishes 10,997.
- [d3](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/adaptive/d3/rows/discovery.json) reached 7,906 in the first
  round, trailing uninterrupted continuation by two. They tied at
  7,914 on round two. A final fractional charge of 7,917.32205187
  supports 7,918 with a version 5 proof. The integer phase earned no
  additional point.
- [d4](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/adaptive/d4/rows/discovery.json) also completed a longer
  run. Its five rounds finished two points behind the control and
  seven below the retained native certificate.

Including the cost of the selected parent paths, the d1 and d3
rows-only proofs cost 194.335 and 202.999 billion producer units.
These numbers exclude competing trials and confirmation runs.

### How the adaptive race spent its budget

The [adaptive scheduler](benchmark-adaptive-restarts.md) keeps full
restoration as the incumbent. A half-budget pilot and a proof-only
eighth each have two ordinary rounds available. A trailing route can
buy one more round for at most another eighth. It must have a current
checkpoint, a plausible winning gain and a projected cost no higher
than another round on the leader. A tie favors the restored state.
The winner continues on the remaining budget. This is a forecast
with a hard cap. No forecast earns proof credit.

The [milestone audit](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/milestones.tsv) identifies two different
sources of error. All costs below are billions of production units.

| Case | Full pilot LB | Proof pilot LB | Projected work for full / proof | Extra pilot | Selected route | Final LB |
|---|---:|---:|---:|---|---|---:|
| d1 | 10,996 | 10,996 | 43.85 / 3.07 | Proof, 6.30 | Full | 10,996 |
| d3 | 7,914 | 7,912 | 54.60 / 13.82 | Proof, 15.00 | Full | 7,917 |
| d4 | 11,013 | 11,014 | 9.47 / 4.57 | Skipped | Proof | 11,020 |

- On d1 the fractional charge was rising on the proof-only route.
  The scheduler projected one more point. The extra fit completed
  but took more than twice the predicted work and gained nothing.
- On d3 the proof-only price jump implied a projected 18 points.
  It had only two rounds of evidence. Its extra lease ran out
  before the first new round completed. The incumbent's continuation
  completed one round and gained three points.
- On d4 proof-only led by one. Projected cost prevented another
  restored pilot. The continuation gained six points in seven rounds.

A useful forecast needs two probabilities. First estimate whether a
new round can finish inside the lease, including startup, snapshot
and proof reserves. Then estimate the gain conditional on completion.
An interrupted round supplies a lower limit on cost. Treating it as a
completed zero-gain observation would conflate the two events.


## When to pay for an intervention

All [six policies](benchmark-temporal.md) meter the same measurements
and collect the same witness counts before scheduling. Ordinary,
guards and early integer use `--probe observe`. Refit generates one
extra batch of guards at fractional prices at the early trigger, without
advancing the ordinary generation cursor. Deferred keeps ordinary
growth until a full-bank survivor activates guards, allowing a probe
at the trigger. Temporal chooses again after each complete fit. All
six disable final branching. A probe can still prove an exclusion
directly. The threshold is within a quarter point of the current
integer ceiling, including equality.

There are [four 96 billion trials per policy](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/main/results.tsv)
and [seven shorter 16 billion trials](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/panel/results.tsv).
All allow 3,600 seconds, 4,096 MiB and 120 billion verification units.
Cold trials include a 2.4 billion starter allowance. Each late start
pins a parent proof and a separate discovery state. The two d7
checkpoints and the pairs on d1, d3 and d10 test different states
sharing the same parent proof within each pair. The d4 arm supplies
a single extra parent. No historical pricing support or winning
inequality list is an input.

### Cold starts and the two d7 states

The table gives the verified endpoint followed by actual producer
work in billions. All four columns have the same 96 billion allowance.
The late d7 columns pay only for continuation here.

| Policy | Cold d7 | Cold d10 | d7 pass 35 | d7 pass 38 |
|---|---:|---:|---:|---:|
| Ordinary | 4,212 (73.03) | 611 (39.63) | 4,245 (67.37) | 4,245 (79.80) |
| Guards | 4,203 (74.66) | **613 (44.55)** | 4,246 (64.07) | **4,247 (42.87)** |
| Immediate refit | **4,217 (82.51)** | 612 (49.20) | **4,247 (74.51)** | 4,247 (44.02) |
| Early integer | 4,203 (79.85) | 611 (39.87) | 4,247 (79.31) | 4,247 (61.08) |
| Deferred | 4,212 (77.17) | 611 (39.87) | 4,247 (78.37) | 4,247 (61.08) |
| Temporal | 4,212 (77.17) | 611 (45.24) | 4,246 (64.07) | 4,247 (61.08) |

### A small batch can change which old rows matter

At pass 5 on cold d7 the guard, refit and early arms have 146 paid
rows and an exact charge of 4,203. The integer probe used 126 nodes,
hit a limit and supplied no point to the refit. Deferred avoided the
nine-point loss from turning on guards early. It spent more work
than ordinary growth and finished with the same bound.

The [extra fractional refit](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/main/cold7/refit/temporal.json)
added 128 guard rows. Payment support grew **from 146 to 868**.
It lost 14 payments and gained 736. Since this intervention can
append only its guard batch, **at least 608 newly paid rows were
already present**. The measurement distinguishes newly inserted
primitives from old cuts even when their storage offsets change.
The charge rose to 4,204.02162062, crossing two integer thresholds.
Subsequent ordinary rounds reached 4,210 and 4,217. The independently
checked final interval is 4,217–4,247.

This is evidence for recording how a proposed batch changes the
use of existing constraints. The count alone cannot show which
rows were necessary. A further control should refit the old matrix
at the same instant without appending anything, then compare with
adding the batch while keeping the old support fixed.

### Same proof, different timing

On [pass 35](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/main/control7/) the refit and early arms have
identical pre-action features and work through the trigger at pass
36. Both had spent 35,139,386,390 discovery units. They reached
the next candidate, 4,246, by 39.765 and 47.614 billion respectively.
The refit produced a slightly *higher* charge immediately after the
intervention, 4,245.18316063 versus 4,245.15044872. The ordering
reversed by the end, 4,246.34338153 versus 4,246.37228217. Both
round up to the verified optimum. The integer point changed the
search without being necessary for that final point of improvement.

[Pass 38](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/main/control7b/) has the same 4,245 proof but a
different checkpoint. Here ordinary growth alone retained 4,245.
Guards, refit and early all closed. Guards spent 42.868 billion,
refit 44.024 and early 61.077. Deferred and temporal chose the same
initial probe as early. This explains why a single snapshot of
the integer bound cannot price an intervention.

The [full path comparison](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/paths.tsv) includes the ancestors.
The pass-35 refit reaches 4,247 in ten stages costing **597.601
billion**, down 4.798 billion from 602.399 in R9. The 42.868 billion
continuation on the later state brings a more expensive history
with it, 619.629 billion already spent. It costs 662.497 billion
end to end. These figures describe selected paths and omit the cost
of searching for the winning schedule.

### What the shorter comparison adds

| Parent | Plain | Guards | Refit | Early | Deferred | Temporal |
|---|---:|---:|---:|---:|---:|---:|
| d1, both states | 10,996 | 10,996 | 10,996 | 10,996 | 10,996 | 10,996 |
| d3, original | 7,908 | 7,908 | 7,908 | 7,908 | 7,908 | 7,908 |
| d3, rows pilot | 7,903 | 7,903 | **7,906** | 7,904 | 7,904 | 7,903 |
| d4 | 11,010 | 11,010 | **11,011** | **11,011** | 11,010 | **11,011** |
| d10, both states | 613 | 613 | 613 | 613 | 613 | 613 |

On the [d3 rows checkpoint](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/panel/rows3/) the extra refit
gained three points against guards and two against the integer probe.
The original parent, carrying the same proof, finished higher with
every policy. Comparing outcomes across parents without matching
their discovery states would reverse the apparent effect of refitting.

The temporal rule also illustrates the risk of a sharp cutoff. On
the d7 pass-35 path at the next trigger, the paid set gained 239
members and lost 255, giving 494 / 1,904 = 25.95% turnover. On the
d3 rows path it was 238 / 834 = 28.54%. Both exceeded the rule's 25%
threshold. It continued with guards and missed a profitable immediate
refit in both cases. In contrast, the later d7 state had turnover of
only 33 / 1,845 and triggered an unnecessary integer probe. Stability
alone poorly distinguishes the value of those two actions.

The [separate handoff](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/handoff/trace.json) resumed the 7,904
d3 integer receipt with a new eight billion allowance. Its first
frame correctly recovered 1,003,158,697 prior repair work units from
`L3DISC02` and the final bound rose to 7,906. This tests persistence.
It is excluded from all training and matched treatment comparisons.


## Forecasting the value of a probe

The [frozen forecast](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/design.md) predicts the gain of guards and
early integer over ordinary growth. Its [held-out choices](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/forecast/predictions.tsv)
use only the ordinary arm's first pre-action state. Each fold excludes
all states from one dataset. The three-action training baseline picks
one action from the other datasets. The two kernels predict gains
separately for each input using the same training split. Dataset
weights sum to one per dataset before applying the similarity kernel.
The native temporal schedule can react after each fit. Refit and
deferred are separate diagnostics outside the three-action menu.

There were [864 observations](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/forecast/frames.tsv) with no drops.
Every first fit was available by the first cutoff. All initial state
features matched across policies on each input. Initial timestamps
varied by up to 36 charged units on cold d7 and 34 on cold d10.
The [horizon table](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/forecast/horizons.tsv) adds receipt intake to
each discovery stamp and uses the latest completed observation capped
by the final replayed endpoint. Completed runs use their endpoint.
Only the final column consists entirely of independently replayed
results. Quarters refer to fractions of the applicable cap, 96 or 16
billion. Equal fractions need not mean equal work across datasets.

[Mean gains over ordinary growth](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/forecast/summary.tsv), with
equal weight for each of the five datasets, are in parsimony points.

| Policy | Quarter | Half | Three quarters | Final |
|---|---:|---:|---:|---:|
| Guards | 0.20 | 0.20 | 0.27 | −0.27 |
| Early integer | 0.13 | 0.07 | 0.43 | −0.03 |
| Best simple rule from training | 0.20 | 0.20 | 0.23 | −0.33 |
| Static kernel | 0.20 | 0.20 | 0.43 | −0.03 |
| History kernel | 0.20 | 0.20 | 0.43 | −0.03 |
| Best of three per input in hindsight | 0.20 | 0.33 | 0.63 | 0.70 |
| Deferred | 0.07 | 0.00 | 0.30 | 0.37 |
| Native temporal | 0.00 | 0.00 | 0.40 | 0.40 |
| Immediate refit | 0.13 | 0.33 | 1.17 | **1.17** |

**History changed none of the 44 kernel decisions.** At the endpoint
both predictors gained 0.30 over the held-out training rule, yet lost
0.03 to always using ordinary growth, the best simple constant in
hindsight. They chose early ten times and ordinary once. They hit or
tied the best of three on nine inputs. Only six of eleven had unequal
outcomes. The two misses cost nine points on cold d7 and two on cold
d10. Mean regret was 0.73 points versus 1.03 for the training rule.

The [feature table](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/forecast/features.tsv) shows how little history
these tests supply. Only three starting states show nonzero turnover.
Both cold inputs lack a prior fit. Every input starts with zero stored
repair costs and point ages. The old checkpoints predate these fields.
This experiment gives no evidence that the extra variables improved
prediction. It has little power to test learning from a longer history.

Immediate refit matched or exceeded the best of three on ten inputs.
It gained five beyond that menu on cold d7 and two on the d3 rows
checkpoint, and lost one on cold d10. Its lead therefore depends on
a few lineages. Cold d7 illustrates the timing risk. Guards and early
led ordinary by one at 24 billion but trailed by nine at the end.
The refit followed the same early lead and ended five ahead.
A recommendation to make refit a default would need fresh lineages
and comparisons at equal realized work.


## What changed in d10 search

The [depth experiment](benchmark-pivots.md) starts all three policies
at the same R7 checkpoint. The proof already certifies **613–629** and
the partial branch traversal has 954 records. The native solver checks
the matrix, proposed inverse, feasibility and residuals before using
a saved basis. Every completed proof still goes through standalone
verification. A survivor satisfies the enlarged bank. It does not
supply a tree or an exclusion.

| Policy | New solves | Pivots | Pivots per solve | Saved records | Work, billions | Peak MB |
|---|---:|---:|---:|---:|---:|---:|
| Measure | 3,776 | 327,680 | 86.8 | 4,728 | 19.024 | 27.3 |
| Siblings | 5,115 | 240,718 | 47.1 | 6,066 | 15.887 | 40.1 |
| Siblings and growth | 5,115 | 239,844 | 46.9 | 6,067 | 15.955 | 38.3 |

These [first three trials](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/depth/results.tsv) all allow
327,680 pivots and 5,115 new nodes. The control exhausted its pivot
allowance. Both reuse policies reached the node ceiling first. The
control reproduced the R9 long uncached state and exact work count.
Sibling restoration reduced the producer bill by 16.5% and increased
the number of new solves by 35.5%. The second reuse mechanism saved
874 pivots relative to siblings alone while increasing billed work.
Wall times in policy order were 25.7, 34.2 and 28.4 seconds. The
host was shared, with substantial changes in CPU frequency. The
work advantage alone does not establish a wall-time advantage.

[Depth counts](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/depth/depth.tsv) show why counting cold starts
alone misses the effect. Every solve in these three trials restored
a basis and every solve required a pivot. At depths 16–31, pivots
per solve fell from 91.4 to 51.3 under sibling reuse. From depth
32 onward they fell from 77.8 to 41.0. Restoring a parent can be
more useful than restoring the most recent basis from another box.

The [prefix comparison](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/depth-prefix.tsv) also shows why the
timings do not isolate basis quality. All policies agree on the
inherited prefix including 460 leaves. The control and sibling runs
share only eight more records, five of them leaves. The next split
changes from column 651 at 1 to column 602 at 6. The two reuse
policies agree for 1,642 records. They can diverge because several
bases yield equivalent relaxation values and different split choices.

### Equal production caps

With a multiplier of 64 and a **22 billion** cap, the [combined
policy](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/depth/comparison.tsv) reached 5,677 solves against
3,587 at nearly the same branch work, 17.728 billion. It kept 6,626
records against 4,539. Siblings alone reached 6,094 solves and
7,041 records but spent 20.278 billion total, compared with 18.088
for measurement and 18.090 for both kinds of reuse. It found a
survivor and made five repairs. These are different paths, even
with the same requested allowance.

The follow-up [96 billion](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/stretch/results.tsv) and
[200 billion](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/saturation/results.tsv) caps were exploratory.
The smaller test had produced a survivor on the sibling path.
The larger one repeats the R9 stress budget to observe saturation.

| Cap, billions | Policy | Actual, billions | New solves | Saved records | Replay visits | Repairs | Survivors |
|---:|---|---:|---:|---:|---:|---:|---:|
| 96 | Measure | 84.92 | 13,108 | 14,055 | 43,916 | 5 | 1 |
| 96 | Siblings | 80.99 | 16,891 | 17,836 | 53,123 | 7 | 1 |
| 96 | Both | 81.53 | 17,751 | 18,693 | 92,450 | 10 | 1 |
| 200 | Measure | 178.54 | 22,823 | 22,745 | 93,507 | 7 | 2 |
| 200 | Siblings | 166.31 | 31,305 | 22,723 | 98,569 | 9 | 1 |
| 200 | Both | 166.85 | 29,799 | 22,866 | 202,401 | 15 | 1 |

All twelve d10 branch trials verified 613. At 96 billion, both
mechanisms together saved 33.0% more records than the control.
At 200 billion, each path filled its 8 MiB prefix. The control
matched the R9 long uncached stress run's work, pivots, saved
nodes and survivors. The [first refused records](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/saturation/depth.tsv)
fell at depth 32 or deeper once for the control. Siblings hit that
limit three times at depths 16–31 and both mechanisms together
hit it four times in the same bin. Those are events across traversals.
The final writer for each reuse policy advanced by zero records.

This suggests measuring **new retained exclusions per unit of work**
alongside solves. The work goes into recomputing a traversal that
may no longer fit. The control found two surviving assignments at
the highest cap while both reuse paths found one. More solves do
not guarantee better separation or a stronger certificate.

## Reproduction and integrity

The [design](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/design.md) froze the horizons, holdout and two
kernel comparisons before scoring. The [revision](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/revision.md)
documents the discarded first build. Three pilot campaigns were
interrupted and the first pivot campaign superseded. The corrected
build charges witness collection to all trace arms, includes failed
basis attempts in component costs and includes discovery startup in
the adaptive bid. We check identical initial state variables across
arms and preserve actual timestamps. A small difference in cold
intake work can change a timestamp even with identical features.

The [native source](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/larch3-native-source.tar.gz) and
[Linux executable](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/larch3-native-linux-musl.tar.gz) are the
standalone export built with GCC 17, libogi and Ckit, with Python
discovery disabled. The [installed binary](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/qualification.log)
matches the measured `final` executable byte for byte, SHA-256
`1dfd7fb8a07dbfc4463f4231ef3740667d72b958cc075039962582b133b282bd`.
The research-only shell tools and analysis stay out of the export.
The [synchronization test](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/export-test.log) used a disposable
clone. The two public checkouts were untouched.

- All [63 production tests](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/verified/test.log) and [110 research
  regressions](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/research-clean.log) passed. Two initial research
  timeouts under shared load passed on [isolated rerun](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/research-rerun.log)
  and in the full serial run with unchanged limits.
- [The charged restart comparison](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/adaptive.cmd) and its
  [two repeats](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/confirm.cmd) use the same parent bytes and caps.
  The d1 and d3 confirmation runs reproduced the work, proof,
  source and discovery files exactly. The [main](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/main.cmd)
  and [shorter](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/panel.cmd) campaigns, [basis tests](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/depth.cmd),
  [extension](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/stretch.cmd), [saturation test](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/saturation.cmd)
  and [handoff](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/handoff.cmd) each record the invocation and raw
  outcomes.
- The [audit](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/audit.sh) checks discovery status and replay
  identity and runs a separate verifier on only the tree and proof.
  The [ledger](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/verified.tsv) includes 87 fresh trials and 10
  retained certificates. Repeats and diagnostic runs count as work,
  never as independent datasets. Archived controls have their own
  fresh replay in the restart harness and are excluded from the count
  of new trials.
- [Registration](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/register.awk) checks observations, reference,
  tree, UA, objective and prior owner before comparing endpoints.
  On equal scores it retains the earlier proof except for the less
  expensive d7 lineage. Both the R9 verifier and the unpacked current
  executable checked the [ten proof pairs](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/larch3-d-series-proofs.tar.gz).
  See [replay results](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/bundle.log), [package digests](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/packages.sha256),
  [proof digest](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/proofs.sha256) and the [archive index](../../ogi-phylo-results/larch3-temporal.EpAFvvTL/SHA256SUMS).

## What to test next

1. **Estimate how much work a rows-only restart needs.** On d1,
   d3 and d4 reserve enough work for one complete rows-only fit.
   Learn completion cost from startup, matrix dimensions, pivot growth
   and interrupted rounds. Compare keeping a live restored incumbent
   against restarting it after pilots. Match total work and report
   how much each pilot delays the incumbent. On d1 specifically test
   the cost of a root integer exclusion as soon as the fractional
   charge becomes integral. Compare with the new bounds of 10,997
   and 7,918 and the retained 11,025 on d4.
2. **Predict which dormant rows will become paid.** Freeze a bank
   immediately before the trigger. Compare no intervention, refitting
   the same bank, inserting a guard batch without repricing old rows,
   unrestricted refit and integer search. Build the matrix of
   violations by row and surviving assignment from past
   observations only. Compare
   direct violations and a low-rank residual after accounting for
   support size, slack and row age. Forecast the number and mass of
   old rows that become paid and the downstream bound per work unit.
   Hold out entire lineages and include histories generated by the
   new build. Include refit as a selectable action. Use the best
   simple schedule, including refit, as the baseline.
3. **Separate fixed-box speed from retained progress.** Replay
   identical boxes against identical row sets with the last basis
   and the parent basis. Check the same exclusions independently.
   In free search compare a larger log with compacting repeated
   payment witnesses and retaining a frontier of unresolved boxes.
   Charge encoding and replay. Measure new distinct exclusions,
   progress recovered on restart and time to the next survivor.
   A d10 proof of 614 would advance the native result. The historical
   target remains 628.

Keep every new policy optional. The strongest native gains in this
round came from allowing the rows-only route to finish, while the
best time to intervene depended on the parent state.
