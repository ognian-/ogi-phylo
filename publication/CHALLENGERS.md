# R9 · Early challengers, restart selection and compact repairs

18 December 2026 · [R8](ADAPTIVE.md) · [Native commands](../README.production.md) · [Proof register](CHALLENGERS.tsv) · [Archive](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/)

**The strongest native d3 proof rose from 7,913 to 7,917.**
Both unrestricted continuation and the charged restart race reached
it. Increasing the continuation allowance sufficed on this case.
The [repeat with the final binary](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/confirm-d3/d3/control/run/)
produced the unrestricted proof byte for byte. Historical d3 remains
7,938. No historical bound was surpassed.

On d7 we recovered 4,247 with **19.2% less certification work**
along a ten-stage path. From the same 4,245 proof, an early integer
probe won at pass 35 and cost extra at pass 38. The best new search
starting from the literal tree alone reached 4,212.

| Case | Verified tree | Historical LB | Previous native | Best new trial | Retained native | Shortfall to history | Tree gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 10,996 | 10,996 | 10,996 | 19 | 874 |
| d3 | 9,364 | 7,938 | 7,913 | **7,917** | **7,917** | 21 | 1,447 |
| d4 | 14,227 | 11,044 | 11,025 | 11,020 | 11,025 | 19 | 3,202 |
| d7 | 4,247 | 4,247 | 4,247 | 4,247 | 4,247 | 0 | 0 |
| d10 | 629 | 628 | 613 | 613 | 613 | 15 | 16 |

The [strict comparison](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/strict.code) still fails on
four cases. Six optima survive independent replay. The register keeps
the previous d4 maximum and separates untested cases from ties.
All new controls remain optional. No score or case identifier enters
their decisions.

## What counts as an improvement

A record here requires a native, independently verified lower bound over
all topologies, with unit costs, free internal states and the fixed
reference and UA convention. We hold the tree fixed. Discovery receives
no historical support lists, prices or target scores. The [historical
intervals](../docs/atg/horizons_intervals.tsv) supply the reference
identities and endpoints for scoring. We carry forward the [R8
owners](ADAPTIVE.tsv) and the [five other closed cases](RECONSTRUCTION.md).
The [owner map](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/owners.tsv) identifies the original receipts.

The comparisons use the same caps for the competing policies within
each experiment. A smaller actual charge can reflect a different stop
condition. Work includes the search, any pilots and their required intake.
Internal checks and independent replay have separate budgets. Work
figures below are in billions of native units unless stated otherwise.
Raw reports include elapsed time and peak memory. Parallel workloads
and thermal throttling varied enough that a single timing difference
would be unreliable.

## Where the restore policy matters

Each [restart experiment](benchmark-restarts.md) starts at one R7
opening. We use challenger on d1 and d3, early on d4. Those choices
were fixed in R8. The unrestricted control gets 128 billion production
units and 120 billion verification units. The four pilot policies each
get at most two ordinary rounds, 16 billion production and 15 billion
verification units. The native race charges all four pilots against
the same caps as the control and continues the winning checkpoint.
The separate pilots explain the decision and have their own charges.

The [control results](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/restarts/results.tsv) show how much progress
the full checkpoint can still buy after a slow start.

| Case | Parent | First round | Second round | Replayed LB | Rounds | Work | With three R7 openings |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 10,996 | 10,996 | 10,996 | 10,996 | 2 | 120.002 | 205.012 |
| d3 | 7,887 | 7,908 | 7,914 | **7,917** | 3 | 118.139 | 203.061 |
| d4 | 11,003 | 11,010 | 11,013 | 11,020 | 8 | 119.062 | 202.157 |

On d3 the first full round cost 9.984 and the second ended at 48.580
cumulative discovery work. A 16 billion pilot sees only the first.
Proof-only reached 7,894 at 3.737 and 7,912 at 13.406. It beat the
full pilot, but the second full round would already have exceeded
that pilot's score. On d4 proof-only rose from
11,008 to 11,014 during the pilot. Full got through one round there.
Rows alone restored all the inequalities on all three cases and
completed zero ordinary rounds within the allowance. That is a cost
of restarting without numerical support. These runs cannot establish
the value of those rows once a longer fit has completed.

### Did the reduced fit install the basis?

We found a distinction between restoring a checkpoint and using its
numerical basis. In the [initial pilots](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/restarts/results.tsv)
the active subset on d1 contained 1,837 of 17,486 rows. On d3 it
contained 1,284 of 12,856. The solver retained the paid rows and
binding keys, yet neither reduced fit installed the supplied basis.
A column can lose all its positive entries when a row becomes dormant.
Ordinary compression can then remove a slot needed by a degenerate
basis even if its current payment is zero.

[Active projection](../src/topology_certify_active.cpp) now protects
the named columns for an explicit basis restart. It still checks
the packing in full coordinates. A [regression](../tests/topology_certify/production_restore.cpp)
isolates a zero-capacity column with a sole positive coefficient in
a dormant row. Keeping its slot restores the basis without changing
the exact charge. Separate [d1](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/test-d1/producer.json) and
[d3](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/test-d3/producer.json) diagnostics confirmed installation
of 1,539 and 1,024 keys respectively. The d4 parent contains 326 paid
rows and no binding keys. Its reduced fit starts from the packing.

The [rerun](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/pinned-race/results.tsv) confirms the reduction
in first-fit work. On d1 the charge fell from 500 to 406 million units
and on d3 from 134 to 119 million. The rest of the trajectory changed
as well. The corrected d1 pilot finished no ordinary round in budget.
The corrected d3 pilot improved from 7,905 to 7,907. Both results
remain below or equal to their full-checkpoint pilots.

### Does paying for the pilots help?

The [stage audit](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/stages.tsv) matches the corrected internal
pilots against the corresponding standalone runs on proof hash,
production work, verification work, restore status and rounds. It
uses the rerun for the two affected arms, basis and race. All twelve
pilot comparisons matched. Every winner continued from its own output.

| Case | Proof | Rows | Basis | Full | Pilot work | Continuation work | Race LB | Control LB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d1 | 10,996 | 10,996 | 10,996 | 10,996 | 50.108 | 73.017 | 10,996 | 10,996 |
| d3 | 7,912 | 7,887 | 7,907 | 7,908 | 50.042 | 68.814 | 7,917 | 7,917 |
| d4 | 11,014 | 11,003 | 11,013 | 11,010 | 47.983 | 70.475 | 11,020 | 11,020 |

Proof-only won all three selections. On d1 its estimated next-round
work of 2.646 broke the tie. The other cases had unique leaders.
No race beat unrestricted continuation. On d3 the race used 118.856
billion production units and 6.447 billion verification units.
The control used 118.139 billion and 1.425 billion respectively.
An inexpensive proof-only pilot might be useful as an alternative
when the restored route stalls. These results give no reason to run
all four on every input.

## Does an early integer assignment help?

The [cold harness](benchmark-challengers.md) starts all three policies
at the same R5 literal tree with no checkpoint. It caps production at
96 billion units, the automatic starter at 2.4 billion, internal
verification at 120 billion and memory at 4,096 MiB. All six calls
disable final branching. The [comparison](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/challengers/comparison.tsv)
confirms identical starter observables within each case, including a
digest of the retained premises and the actual starter work.

| Case | Starter | Ordinary LB | Fractional guards LB | Early probe and guards LB | Work in the same order |
|---|---:|---:|---:|---:|---|
| d7 | 4,202 | **4,212** | 4,203 | 4,203 | 73.027 / 74.658 / 79.853 |
| d10 | 601 | 611 | **613** | 611 | 39.628 / 44.552 / 39.866 |

The [probe](../src/topology_certify_wide.cpp) fires at most once.
For a completed fit with charge $n/d$ including the checked modular
bonus and current bound $L$, it tests $0 \le Ld-n \le \lfloor d/4 \rfloor$
in integer arithmetic. It reserves no more than a quarter of remaining
uncommitted work and time, at most 24 billion units and 127 nodes.
A compact survivor can guide the next guard refit only after it has
passed every omitted inequality. This is a feasible integer assignment
of the relaxation. It need not describe a tree.

- On [d7](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/challengers/d7/early/discovery.json) the trigger fired
  on pass five at 4,203. It spent 5.196 billion on 126 nodes with
  1,102 rows and ended limited without a full-bank survivor. Both guard
  policies added 767 rows in six rounds. Ordinary separation completed
  eight rounds and finished nine points higher. The extra probe cost
  explains little of this deficit since fractional guards alone tied
  the probe arm.
- On [d10](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/challengers/d10/early/discovery.json) the first fit
  at 601 triggered the probe. It needed 60 nodes and three repairs
  covering 47 violations to return a survivor. The guard pass added
  128 rows immediately. The first point appeared at 0.336 billion
  discovery units and the first higher candidate at 1.872 billion,
  or **2.577 and 4.114 billion from cold entry** including the starter.
  The corresponding producer observations were 0.958 and 5.833 seconds
  after entering autonomous widening. The candidate was 602. Final
  independent replay verified 611. All d10 arms reached the 64-round
  limit. The fractional arm added 706 guard rows and finished two
  points above the early arm, which added 808.

These observations separate finding a point, emitting a higher
candidate and winning at the final horizon. A later verified bound
can cover the candidate without independently verifying the exact
time at which the solver first produced it. The [star regression](../tests/topology_certify/production_branch.cmake)
also exercises a successful early refit from 61 to 62 and replays
the resulting version 5 receipt with the source alone.

### Returning to a late d7 checkpoint

The [late comparison](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/comparison7.tsv) uses 96 billion
additional units per continuation, a 1,200 second limit, no final
branching and the same verification and memory caps as the cold tests.
The R7 `control7b` checkpoint already had 38 pricing rounds behind it.
An earlier [ordinary run](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/plain7/producer.json)
with this cap on that parent had stayed at 4,245.

The [early probe](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/late-early-challenger/producer.json)
examined 17 nodes and repaired 3,635 omitted violations. It found a
point at 19.716 billion discovery units. The resulting 128 guard
proposals helped produce a 4,246 candidate by 23.843 billion. The
final version 5 receipt proved 4,247 with 61.077 billion total work.
The [fractional control](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/late-guards/producer.json)
reached the same endpoint in 42.868 billion units, pricing no
integer point. Both completed three ordinary rounds. Fractional
guards alone reached 4,246 by the first completed round at 21.124.
The R8 observation that an integer point accompanied a successful
proof is compatible with both outcomes. This control shows the
point was unnecessary here.

The [previous lineage](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/lineage.tsv)
spent 745.689 billion on certification in twelve stages. From
`control7b` we can skip the separate compact search and reach the
same optimum in [eleven stages](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/late-guards/lineage.tsv)
and 662.496 billion units. These figures count the selected ancestry
once, starting at the first R5 certificate. They exclude founder
optimization, independent replay and trials off that path.

We then went back one more checkpoint. The two R7 parents have
**identical proof bytes and different search states**. They give a
particularly useful test of whether a scheduling decision should
depend on the state of the search even at a fixed lower bound.

| Parent | Policy | Replayed LB | Ordinary rounds | New work | Selected lineage work |
|---|---|---:|---:|---:|---:|
| `control7`, pass 35 | Fractional guards | 4,246 | 2 | 64.073 | 587.161 |
| `control7`, pass 35 | Early probe and guards | **4,247** | 3 | 79.311 | **602.399** |
| `control7b`, pass 38 | Fractional guards | **4,247** | 3 | 42.868 | 662.496 |
| `control7b`, pass 38 | Early probe and guards | **4,247** | 3 | 61.077 | 680.706 |

At the earlier parent both arms spent exactly 35,139,311,147
discovery units through round one and still held 4,245.
The [probe](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/late-first-early-challenger/producer.json)
then fired on pass 36. It processed 14 nodes, repaired 2,292
violations and generated 128 immediate guard rows. It reached
the first 4,246 candidate at 47.494 billion units. The second
ordinary round ended at 62.969 cumulative units compared with
63.932 for [fractional guards](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/late-first-guards/producer.json).
Only the probe arm completed a third round. Its final charge was
4,246.37228217, compared with 4,245.21233567 in the control.
This is a win under equal caps with different actual spend. The
timing of the next refit and the availability of the point both
changed. We cannot assign the extra integer solely to the point.

The [ten-stage path](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/late-first-early-challenger/lineage.tsv)
saves **143.290 billion units, or 19.2%**, from R8. The
[R8 verifier](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/late-first-early-challenger/r8.json) accepted
the receipt without a checkpoint. This is the least expensive
successful lineage observed in this comparison. Selecting it
retrospectively excludes the other three trials. Running all four
from their shared ancestry would cost more than the R8 path.

## What compact repairs cost on d10

All [four policies](benchmark-exclusions.md) resume the same R7
954-node prefix at 613 and reserve 100% of remaining discovery for
compact branching. Each arm has a total allowance of 200 billion
production units, 120 billion verification units and 6,000 seconds.
The short chains divide those caps across five processes. The long
arms multiply the node and pivot limits by five. All four used
327,680 pivots and made two repairs for 71 violated inequalities.
Every proof independently verified **613–629**, still 15 below
the historical lower bound.

The [first version](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/exclusions/results.tsv) saved 6,272,368
production units on the long arm and cost 2,192,920 extra on the
short chain. The copy made at the end of each exhausted traversal
had no possible consumer. The [compact controller](../src/topology_certify_branch_bank.cpp)
can request another traversal only after an integer survivor has
violated omitted inequalities. The revised cache skips the copy if
no survivor exists.

| Final policy | Work | New nodes | Final saved nodes | Initial and fresh leaf visits | Repeat visits in repairs | Direct checks saved | Cache work, millions |
|---|---:|---:|---:|---:|---:|---:|---:|
| Five short | 20.0477 | 3,812 | 4,764 | 8,155 | 2,904 | 0 | 0 |
| Five short, cached | 20.0383 | 3,812 | 4,764 | 8,155 | 2,904 | 2,904 | 6.239 |
| One long | 19.0241 | 3,776 | 4,728 | 2,356 | 2,966 | 0 | 0 |
| One long, cached | 19.0145 | 3,776 | 4,728 | 2,356 | 2,966 | 2,966 | 6.376 |

In the [rerun](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/lean/results.tsv) the cache saved **0.047%**
across five calls and **0.051%** on one long call. In both pairs
the difference in work exactly equals skipped exclusion arithmetic
minus cache work. All [paired state digests](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/lean/progress.tsv)
agree at each corresponding call. Every writer reports that its
prefix reached the saved checkpoint. One long call saves 5.1% of
producer work compared with five uncached calls, but visits 36 fewer
new nodes. It also reduces internal verification from five calls to one.

The cache never imports a prior payment on trust. It first checks
the old ordered matrix as a submatrix of the growing bank. It requires
the same columns and byte equality against its own last checked
traversal, including target, split paths and multipliers. With that
evidence the residual calculation for the same box cannot change.
Only that arithmetic is skipped. Every split and payment is decoded
and written to the proof for independent replay. A change to an operand
requires recomputation. An unavailable cache falls back to recalculation.
The repeated counts identify replays of a private prefix inside one
compact attempt. Initial visits, newly solved leaves and later
rediscoveries of the same box can all contribute to the distinct
counter. These are not globally deduplicated box counts.

### Beyond the pivot ceiling

A separate [stress test](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/stretch/results.tsv) used the first
version with a multiplier of 64 under the same 200 billion cap.
Both searches found two full-bank assignments, made seven repairs
for 171 violations and reached the 8 MiB prefix limit. The writer
reported 22,745 nodes in each arm. The uncached run used 2,693,801
pivots and 178.537 billion producer units. Caching saved 32,769
repeat checks and the solver used 1,046 more pivots, finishing at
178.517 billion. The different paths and nearly exhausted private
leases prevent a clean estimate of speedup. The 613 bound held.
The strongest evidence about caching comes from the matched paths
above. Even eliminating the entire uncached leaf arithmetic in
those comparisons would save less than 0.4% of branch work.

## Reproduction and verification

The [cold](benchmark-challengers.md), [restart](benchmark-restarts.md)
and [exclusion](benchmark-exclusions.md) harnesses run the native CLI
with an empty executable search path. For each of the measured
configurations the archive includes commands, identities, resource
caps, stage charges and verifier output. The archive's executable
named `final` is the first measurement build, SHA-256
`b147c71fc7da9ba0b23b7bae579deba6dfcaad4bf5f1f6b9eff45dcea95bda3c`.
It generated the original six cold trials, eighteen restart trials,
the initial cache comparison and the stress test. The two basis
diagnostics used a separate development build named `pinned`.

The packaged build is **`native-bin`**, SHA-256
`bf43570c8412a4fa0ffc8d5db4110ed1956e1113a896857ae72ef239aff5b2df`.
It generated the corrected basis and race trials, final compact
comparison, d3 control repeat and all four late d7 trials. The initial
cold probes and the multiplier-64 stress trial were not rerun with
the package. Their receipts are included in the independent replay.
All [61 production tests](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/verified/test.log), [110 research
regressions](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/research-tests.log), [harness fixtures](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/fixtures.log)
and [d5 and d10 smoke checks](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/final-fixtures.log) passed.
The [standalone build](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/qualification.log) and [incremental
requalification](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/requalify.log) used GCC 17, libogi and Ckit
with Python discovery disabled. The resulting installed binary
matched the final benchmark build. [Export checks](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/sync-test.log)
used a disposable clone. The public trees were left unchanged.

To verify a retained bound independently, extract the [native Linux
package](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/larch3-native-linux-musl.tar.gz) and [proofs](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/larch3-d-series-proofs.tar.gz)
in a fresh directory. The [source](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/larch3-native-source.tar.gz)
is also available. Check the [package digests](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/packages.sha256)
and [proof digest](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/proofs.sha256).

~~~sh
tar xzf larch3-native-linux-musl.tar.gz
tar xzf larch3-d-series-proofs.tar.gz
install/bin/larch3 verify --certificate proofs/d3 \
    --verify-work 120000000000 --seconds 600 --memory-mib 4096
~~~

The [independent replay ledger](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/verified.tsv) contains 73
directories. Ten were prior owners and 63 were new trials including
diagnostics and repeats. Several directories have identical proof
digests. The [audit](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/audit.sh) checks the source, proof,
observation and reference hashes, both endpoints and the UA. It
runs on the tree and proof alone. On ties the register retains the
previous proof except for the shorter d7 lineage. For the new d3
maximum it uses the repeated control, which consumed less production
and verification work than the race. The [bundle check](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/replay.log)
compares all ten extracted receipts with the R8 verifier. The archive
also includes [checksums](../../ogi-phylo-results/larch3-challengers.DbpbLTAU/SHA256SUMS) for its individual
files.

## Next experiments

1. **Predict when a probe pays for itself.** Use the two d7 checkpoints
   as a controlled example. Add other parents with the same verified
   proof and different row banks. Compare ordinary separation, fractional
   guards, a guard refit at the trigger without integer search, and the
   actual probe. Match the cap and also report gains at fixed cumulative
   work. Record charge movement, turnover of paid rows, changed binding
   columns, past repair costs and point lifetimes *before* each choice.
   Hold out entire lineages. Test whether a temporal model can predict
   the extra checked gain over the best simple rule. A necessary cold
   control keeps ordinary growth until a point passes the full bank.
   The cold d7 deficit appeared even without paying for the probe.
2. **Make the restored route an explicit incumbent.** On d1, d3 and d4
   compare uninterrupted continuation with a single proof-only
   challenger. Extrapolate how much work is needed to finish another
   round from completed fits and price changes. Allow a second pilot
   only if it can plausibly change the choice before the next refit.
   Charge all speculative work and verification. Include longer
   rows-only runs separately to study the fits missed by the short
   pilot. The next comparison needs to beat the retained d3 and d4
   proofs, including 7,917 and 11,025 respectively.
3. **Account for pivots and saved search progress on d10.** First
   measure repeated factorizations, pivots, basis changes and prefix
   saturation by depth. Try a parent basis for sibling boxes and
   restore it after row growth only when the projected inverse and
   residuals check out. Recompute on failure and require unchanged
   independent receipt replay. Compare equal pivot caps and equal
   production caps separately. Going past 613 still leaves the
   historical benchmark at 628.

Keep every new policy optional until it has a measured advantage
on additional lineages. A smaller work bill on a known proof,
a higher retained native bound and a new historical record are three
different results.
