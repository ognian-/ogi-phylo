# What regional and exchange work can reach

**A neutral exchange can expand the represented topology set by orders of
magnitude while leaving every single-site minimum unchanged.** On d3, one
checked tree introduced 55 new connections between existing productions.
The number of distinct rooted named topologies grew by a factor of about
17.5 million. Neither the checked tree score nor the global proof improved.
A useful forecast needs a measure of which site demands can agree on the
*same* newly available topology.

## Matched trials

[Registration](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/plan.json) ·
[Starting owners](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/owners.tsv) ·
[Prior global register](resume_records_intervals.tsv) ·
[Executable and replay pins](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/launch.json)

The primary trial starts from the same ten verified incumbent tree files
as the [previous experiment](resume_policy.md). The separate physical
DAG trial restores access to the original grammar from which each tree
was extracted, starting directly from its source file. All 30 new DAG runs
reproduced the exact starting witness bytes. Inputs have the same named
tips, reference and unit-cost model in both trials. The controls compare
three native schedules.

* **Base** preserves fixed reserves and stops before a regional or exchange job.
* **Regions** enables both of those jobs with the same fixed reserves.
  A regional job receives half of remaining producer work. Exchange
  can use the remaining producer balance up to the native 60B limit.
* **Release** enables both jobs and reallocates future intake and producer
  work between slices. The target intake balance is the last settlement's
  measured intake multiplied by the number of remaining searches plus
  one. Increasing intake can reclaim at most half the producer balance.
  A decrease returns the difference to producers. The paid prefix, chart,
  trace, membership, publication and both proof balances stay protected.

Each primary call uses 512M native work including bootstrap, with separate
lifetime reserves of 3M proof and 7M internal verification. The schedule
uses seed 788039, immediate paths with a 1M step and 5M job cap, and eight
two-job slices so the fourteenth job can reach exchange. The first six
base jobs on every singleton agree with the archived path-resume schedule.
The accrued cost at each commit, including after a zero-job stop, is
recomputed from job ledgers, file sizes, profile events, session counters
and proof debits. We check the transfer formula and actual grants, parse
every submitted literal and compare its observations, total and reference
edge. Independent replay is outside the native allowance. At each barrier
we keep separate owners for the best literal and strongest verified global
floor, preserving previous proofs on ties.

## Results

Totals are aggregated across ten inputs. Work is in millions of native
units actually charged. Reaching exchange with no donor consumes a job
slot and gives no checked exchange candidate.

| Inputs | Schedule | Jobs | Work (M) | Regional jobs | Exchange slots | Verified exchange | Proposals | Admissions |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Singleton | Base | 60 | 299.717 | 0 | 0 | 0 | 0 | 0 |
| Singleton | Regions | 138 | 1,169.455 | 10 | 8 | 0 | 0 | 0 |
| Singleton | Release | 148 | 1,237.911 | 10 | 10 | 0 | 0 | 0 |
| Physical DAG | Base | 58 | 348.054 | 0 | 0 | 0 | 0 | 0 |
| Physical DAG | Regions | 134 | 1,969.306 | 12 | 4 | 4 | 13 | 8 |
| Physical DAG | Release | 158 | 2,633.338 | 13 | 7 | 7 | 18 | 13 |

[Singleton histories](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/main/history.tsv) ·
[DAG histories](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/dag/main/history.tsv) ·
[DAG grants](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/dag/main/jobs.tsv) ·
[DAG transfers](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/dag/main/transfers.tsv) ·
[Candidate files and hashes](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/dag/main/offers.tsv)

All six primary arms finished at aggregate score 46,064. Each had
seven live global floors, retaining all ten through prior receipts.
The new online work did not raise any record. In the singleton release arm,
seven regional calls completed without selecting a target and d1, d3 and
d4 exhausted their grants before selection. All exchange slots lacked
donors. On the DAG release arm, 12 of 13 regional calls reached a resource
stop. Eight partial regional offers were nevertheless admitted on d2,
d8 and d10. Exchange contributed five admissions on d1, d3, d4, d5 and
d6. The other five proposals left the grammar unchanged. None improved
the score on admission or via chart recombination.

## Distinct named topology counts

The [counting algorithm](reach_policy_language.py) compares the original
DAG, both terminal DAGs and all accepted literal donors jointly.
A physical production is identified structurally by its partition of named
descendants. An incidence connects a parent partition to a child partition
in the corresponding named slot. Different physical nodes may have the
same partition and different allowed child combinations.

For each named clade and rooted subtree shape, consider the set of physical
nodes across all inputs that can derive it. Keep the **count of distinct
shapes per exact support set**. Leaves initialize one shape per name.
Within a parent partition, project each child's support to all parents
that can choose any supported child in the corresponding slot. Intersect
these parent sets across slots and multiply their counts. Discard empty
intersections. Distinct child shape tuples in named slots identify distinct
parent shapes. Alternatives within a slot contribute logical membership,
so multiple physical copies of one shape are counted once. Different
partitions are disjoint by construction. The final reference-root table
gives exact set differences and intersections across inputs. The largest
number of classes on a single clade in these primary comparisons was 49.
There is an explicit product cap. The audit fails if it cannot complete.

[Exact counts](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/dag/main/language.tsv)
below compare release with the initial grammar. The ratios are rounded.
The independent-site column is the sum of separate single-site minima
inside the stored grammar, each including the fixed reference edge.

| Dataset | New clades | New partitions | New incidences | Named topology ratio | Independent sites | Coherent score |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| d1 | 0 | 0 | 4 | 3.083 | 11,685 | 11,870 |
| d2 | 1 | 4 | 12 | 1.875 | 485 | 493 |
| d3 | 0 | 0 | 55 | 17,525,082 | 9,285 | 9,364 |
| d4 | 0 | 0 | 61 | 716.719 | 14,036 | 14,229 |
| d5 | 0 | 0 | 15 | 228.802 | 390 | 392 |
| d6 | 0 | 0 | 6 | 1.836 | 848 | 853 |
| d7 | 0 | 0 | 0 | 1 | 4,233 | 4,247 |
| d8 | 3 | 5 | 12 | 1.4 | 2,213 | 2,217 |
| d9 | 0 | 0 | 0 | 1 | 1,762 | 1,770 |
| d10 | 26 | 34 | 76 | 3.141 | 616 | 629 |

The [all-site calculation](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/dag/main/sites.tsv)
uses four-state Sankoff messages at the actual physical nodes, minimizing
over child alternatives within each slot. Every stored tree in the base
grammar remained available. **No individual site improved its minimum**
under either enriched arm. These values cannot serve as global lower
bounds. A free topology can lie outside the stored grammar, and different
sites can realize their minima on different topologies. The d5 control
already has a global proof at 392 despite the large increase in its
topology count.

The d10 sets are non-nested. Regions added about 1.603 quadrillion
topologies and release added 10.733 quadrillion. About 1.455 quadrillion
additions are shared. Larger grants alter which proposals and combinations
survive. A next test could carry the exact support sets through time,
weighted by the number of near-optimal coherent site blocks they satisfy.
Price a change in **overlap of joint supports at fixed cost** against the
simple number of new incidences and evaluate on future grammar changes.
This targets a signal that neither raw language size nor the vector of
single-site minima resolved here.

## Supplemental probes and limits

* The [48M singleton trial](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/tight/summary.tsv)
  on d2, d5 and d10 completed 18, 42 and 48 jobs respectively for base,
  regions and release. All six regional attempts exhausted their grants.
* The [one-job probe](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/single/history.tsv)
  on d1 and d4 stopped after six and five jobs with either fixed-reserve
  arm. Release reached all eight per problem. Added work yielded no offers.
* A [fourfold allowance](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/scaled/main/jobs.tsv)
  of 2.048B on d1, d3 and d4 tested the three pre-selection exhaustions
  from the primary singleton trial, using their full DAGs. Release on
  d1 selected 20 targets and attempted one without completing a trial.
  All other enabled regional calls stopped before selection. Both
  enabled schedules reached verified exchange on all three inputs,
  producing exactly the [same new topology sets](../../../ogi-phylo-results/atg-reach.AOhb4FEy/policy/scaled/main/language.tsv).
  No endpoint improved. This suggests testing incremental reuse of
  regional preparation and an explicit budget for the first target
  before spending the remainder on target enumeration.

All 84 runs completed external replay. No native work, stage time or
run time overruns were observed. The maximum measured search was
42.53 seconds against 60 nominal, and the maximum full solver process
was 100.57 seconds against 240. The largest debit was 368,443,128 at
512M, 30,440,250 at 48M and 1,016,443,129 at 2.048B. Native work counts
the instrumented operations. It does not bound wall time or represent
all elapsed CPU effort. All supplemental studies used the same internal
proof and verification limits. These historical probes provide no
independent validation of a policy selected from their outcomes.

## Reproduction

Use the pinned installation in the sibling archive with the ATG Python
environment active. The commands below check the saved calls, receipts
and derived tables. The solver dispatch scripts use the existing replay
outputs. The independently parsed grammar and site calculations are
recomputed when checking their tables.

~~~sh
Q="$HOME/github/ogi-phylo-results/atg-reach.AOhb4FEy"
cd docs/atg
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
python -B -m unittest reach_policy_test
python -B reach_policy_plan.py "$Q" --check
python -B reach_policy_run.py "$Q" "$Q/online/install" --cpus 0,1 --check
python -B reach_policy_grade.py "$Q" --cpus 0,1 --check
python -B reach_policy_dag.py "$Q" --cpus 0,1 --check
python -B reach_policy_scaled.py "$Q" --cpus 0,1 --check
python -B reach_policy_shapes.py "$Q/policy/dag/main" --check
python -B reach_policy_shapes.py "$Q/policy/scaled/main" --check
python -B reach_policy_sites.py "$Q/policy/dag/main" --check
~~~
