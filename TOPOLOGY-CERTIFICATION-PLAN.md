# Score-only global topology certification

## Contract

Extend the private Larch3 workbench with a bounded query that starts from a
named Source tree or DAG, optionally accepts an independent checked tree,
and returns a certified global `TOTAL` bracket. Close the bracket when the
proof excludes every score below an attained upper bound. The query creates
no tree object or tree file. Its receipt carries the evidence of attainment
and the global exclusion proof.

Use the existing concrete observation contract. Pin the named leaves, all
original columns, unit mutation costs, free internal labels, and the fixed
reference at the unary ancestor. The Source determines the observations
and offers derivations for building an upper bound. The global proof ranges
over all topologies on those observations. Keep both scopes explicit in the
typed interface and receipt. Preserve existing `topology_bound` callers and
receipt replay. [Existing query](TOPOLOGY-BOUND.md)

Let `L` be the strongest certified lower bound and `U` the lowest checked
attained score. A budget stop may leave either or both endpoints unavailable.
When both are present, return `[L,U]` and the gap. A verified `U=0` closes with the
nonnegative floor. For positive `U`, the target is `U−1`. A certified floor
equal to `U`, or exhaustive exclusion at that target, closes at `U`.
Reject a contradiction between a verified attainable score and a claimed
floor above it. A better `U` tightens the target and can make more splits
provable. The open gap measures the remaining proof uncertainty.

## Attainment from a DAG

Verify the named basis and route consistency through the topology-bound
adapter. Reuse an explicit literal witness when present. For a Source that
already describes one tree, check its literal score or solve the fixed
topology without graph publication. For a DAG, use the native chart's
`seed_witness` and then advance coherently within the allowance. Both exact
and interrupted Source charts can propose an incumbent from a complete
coherent derivation. Preserve the best checked incumbent if further chart
work hits a cap.

Factor the selection walk already used by chart materialization into a
bounded borrowed view of the root closure and chosen productions. Record
choices with stable parent, group, and edge identities on a pinned Source.
Check one valid choice per selected child group, one occurrence
of every expected named leaf, Source identity, and reference closure.
Independently recompute `TOTAL` with bounded four-state scoring over all
original columns. Seal attainment after the checker finishes and release
chart state once the compact receipt suffices. Actual UA is available when
established by the checked assignment. The chart's closure gap stays a
separate diagnostic. A per-pattern relaxation or an unverified chart value
has no attainment authority. [Native chart interface](include/larch3/dag_fitch_chart.hpp) · [Selected-edge walk](src/dag_fitch_chart.cpp#L824) · [Chart workspace adapter](src/larch3_native_dag_chart.cpp)

## Global proof stages

### Connector bounds

Establish the distinct projected-genome floor with the reference included
as an observed terminal. Expanding changes to unit edges and attaching
zero-cost named tips makes the concrete parsimony problem equivalent to
connecting those terminals by a tree in Hamming space. For `k` distinct
observed genomes, connecting them with at least `p` distinct unobserved
genomes pays at least `k+p−1` changes.

Build the observed Hamming-distance-one components on the active coordinate
basis. A fixed spanning forest within them can occur in an optimum by
adding an observed unit edge and removing a unit edge outside that forest
from the resulting cycle. With `c` components the forest costs `k−c`.
Contract it when working on connectors and count its cost once.
Retain actual endpoint genomes and allow several external contacts per
component. Contraction of genome vertices imposes no single attachment
or clade constraint on their named leaves. The exchange is exact for an
unconstrained topology. Its global floor also applies inside a split case.
Any contracted solve that uses required or forbidden splits needs a proof
that the contraction still covers that case or relaxes it safely.

When there is more than one component, each must reach an unobserved
neighbor. Pack components with disjoint external one-mutation neighborhoods.
The first native replay uses isolated observations at pairwise distance at
least three. Strengthen it with certified neighborhood sharing bounds and
disjoint shells when useful. A proposed sharing bound needs a complete
check of the relevant shared neighborhoods or a conservative allowance for
the remaining cases. Exact small Steiner solves may tighten a certified
block or conditional region. Solves restricted to enumerated connectors may
generate grammar alternatives and upper witnesses. A global debit needs a
relaxation that covers omitted connectors or a certificate excluding them.

### Disjoint original-column accounting

Give every bound an explicit original-coordinate domain, observation pin,
and set of topology assumptions. On one case, use `max` for competing
bounds on the same domain and sum certified costs over disjoint original
coordinates. A mixed proof combines a connector floor on retained columns
with the distinct-state floor, weighted conflict cover, and disjoint joint
blocks on complementary columns. Match each delta to the columns and
baseline that authorize it. Preserve multiplicities after partition
grouping and charge any paid conflict only once. Remove coordinates owned
by disjoint joint blocks before pricing their complementary residual cover.

Try a bounded portfolio of partitions. Recompute connector obligations on
each projection. Preserving distinct genomes alone may still merge
components or let formerly disjoint neighborhoods overlap. Rank a partition
by its certified combined floor and charge its discovery and checking.
Include the proposed 6,108-column complement as a comparison once its
coordinates and retained basis are pinned. Keep the best complete bound
from the full basis or any partition. [Current cover implementation](src/topology_bound_cover.cpp)

### Target-directed shared topology

For each candidate split, produce a bound for trees that omit it under the
currently proved assumptions. For a binary partition whose minimum is one,
omission forces each such original column to pay extra. Debit those copies
and reprice the residual graph and any intersecting proof blocks. A floor
strictly greater than `U−1` in the omission case forces the split at that
target. A split observed in a winner or suggested by a connector is a
candidate until this proof completes. Two incompatible required splits
exclude the target. Compatible ones form a scaffold for stronger bounds
over all its refinements. Recompute conditional site and block floors and
retain only the conflict costs that remain unpaid. [d9 proof and accounting](../ogi-phylo-results/same-tree-drift-qualification.lvUGGl18/D9-BACKBONE-BOUND.md)

Carry each implication with its target and parent assumptions. An
implication remains valid at the same or a lower target under stronger
assumptions. Close the target only when every compatible case is excluded.
If branching on a split, account for both presence and omission, with
certified floors for every live branch if publishing a partial proof.
Retain the parent floor during an unfinished expansion. Once all children
are represented, combine exhaustive alternatives by taking the smallest
floor. A case excluded only through a cutoff `T` contributes `T+1` to
this bound. A conditional floor can lift a global floor at most through the
cutoff that established its assumptions, unless a separate proof covers the
omitted cases.

Use the full-column chart to test which candidate connector derivations and
split choices coexist and to lower `U` when possible. A chart may close a
global branch only with certified coverage of every case that the branch
still allows. An empty or expensive partial grammar leaves uncovered cases
open. [Source-chart direction](SPR-CHART-DIRECTION.md)

### Disjoint-block baseline and next delivery

The December 2026 prototype uses the original named observations and fixed
reference throughout. The checked d1 and d10 upper bounds are 11,870 and 629,
both with zero UA changes. At six times the previous work cap, the native
command still gives floors 7,472 and 485. The d1 request reaches its 120 s
deadline and d10 completes all configured stages.

| Dataset | Distinct rows and first connectors | With component cover | With shared splits and connector exclusions | Reported MinMax Squeeze floor |
|---|---:|---:|---:|---:|
| d1 | 10,426 | 10,639 | 10,675 | 10,660 |
| d10 | 589 | 592 | 594 | 597 |

The prototype evidence is in the external results directory
`topology-certify.lD1gEaw1/d1-d10-controls`. The d1 records are
`d1-disjoint-connectors.json`, `d1-bridge-conflict-probe.json`, and
`d1-connector-cover-probe.json`. The d10 records are
`d10-merge-probe-exchange.json` and `d10-merge-probe-bridges.json`. These
are replayable lower bounds. Both global brackets remain open.

1. Search a portfolio of disjoint original-column blocks. Cache projected
   tuple counts for proposal evaluation, then independently count distinct
   projected rows and required unseen connectors for accepted blocks. Every
   disconnected observed component must touch at least one unseen vertex.
   Count the smallest cover of components by unseen one-step neighbors when
   it fits, with a conservative bound otherwise.
2. Price each block on checked witnesses, including an attained Source-chart
   derivation when available, and spend strengthening work where a block
   still has headroom. Extract bridge-implied splits at the connected-block
   floor. Incompatible required splits from two disjoint blocks force another
   change. Charge each block at most once in a matched pair proof.
3. Use a complete conditional chart when the remaining case is small.
   When a connector count equals the minimum contact cover, all connectors
   must touch observed components. Enumerate those choices and test joint
   connectivity before excluding the case. Preserve the previous floor when
   coverage or budget is incomplete. Keep the Source chart's attainment and
   proposal roles separate from the exhaustive case proof.

Benchmark time to the reported MinMax Squeeze floors on matched inputs, then
compare floors at equal limits. Record construction and independent replay
costs. Compare counting, split coupling, and conditional chart contributions
separately. [Holland et al.](https://doi.org/10.1093/molbev/msi010)

### Native disjoint-block result

The private `topology_certify` command now includes the above proof steps.
It also accepts a `count_block` plan to replay a particular partition as a
bounded proof. All scores and coordinates use the original fixed-UA basis.

| Dataset and search | Connector floor | Shared-split floor | Conditional floor | Checked upper | Elapsed |
|---|---:|---:|---:|---:|---:|
| d1 supplied partition | 10,639 | 10,666 | 10,691 | 11,870 | 1.68 s |
| d1 automatic partition search | 10,691 | 10,714 | 10,728 | 11,870 | 9.34 s |
| d10 supplied partition | 592 | 593 | 594 | 629 | 0.087 s |
| d10 automatic partition search | 594 | 594 | 595 | 629 | 0.90 s |

The automatic d1 proof exceeds the reported MinMax Squeeze floor by 68.
The automatic d10 proof remains two points below its reported comparison.
Both optima remain open. The independent replayer checked the new proof
and feasible endpoints on both inputs. The general replay of the d1
automatic receipt spent its allowance on two additional legacy mixed
proofs after establishing both endpoints. Nine focused checks pass in
Release and in the combined ASan/UBSan build. The archived d5 and d9
optima remain 392 and 1,770. Native receipts, scripts and logs are in the
external `topology-certify.lD1gEaw1/native-multiblock` evidence directory.

### Score-only scaffold refinement experiments

The private [research tools](tools/topology_score_only/README.md) reproduce
the d1 global floor of 10,741 using Source-guided split proposals, a block
conflict cover, and a checked joint split proof. The upper endpoint remains
11,870 from the pinned Source derivation. No split tested there is forced at
the improving target of 11,869.

A separate exact chart covers every binary refinement of the 159 splits
shared by the optimized DAG. It compares inside responses against a
per-column outside relaxation before constructing joins. The cutoff of
11,869 closed in 185,447 response joins with grouped pruning. The
unpruned chart stopped at three million joins in the 108-leaf connector.
Both site-3389 cases closed. Their exact conditional minima are 11,870
with the split and 11,914 without it. These scores cover the entire assumed
scaffold and supply no exclusion for topologies outside it. Evidence is in
the external `topology-certify.lD1gEaw1/native-multiblock/join-pruning-3389`
directory.

## Budget and replay

Route the query through an authored private command that calls a typed
certification owner. A provisional form is
`topology_certify(SOURCE[, WITNESS], WORK, BYTES[, MILLIS])`. Use one
finite allowance across intake, chart, proof construction, verification,
and receipt handling. Each phase spends from the same allowance. Check
monotonic elapsed time and cancellation at bounded work boundaries.
Charge held states, temporary storage, growth overlap, and receipt
buffers to aggregate workspace admission. Estimate expensive allocations
before starting a stage. Return the last sealed bounds whenever work,
memory, elapsed time, or cancellation stops a later stage.

Report which endpoints are available, gap, proof scope and target, phase
and stop, remaining branches or unresolved coverage, and measured work,
deadline and peak owned bytes. Distinguish a closed certificate from an
open bracket at the end of the implemented proof stages. A receipt should
pin the basis, Source production identity or independent witness artifact,
the scoring model and proof version, original column domains and
multiplicities, the checked incumbent evidence, and each sealed proof step
with its assumptions and coverage. Pin the live Source incarnation while
acquiring the derivation. Record the measured work checkpoint and enough
evidence for a separate checker to replay the saved proof independently of
wall-clock timing. An interrupted or damaged record grants no new bound.
Reuse libogi budgeted storage and the existing observation identity.
Defer resumable state until the one-shot query and proof replay expose a
concrete need. [Current receipt](TOPOLOGY-BOUND.md)

## Delivery order and acceptance

1. **Score-only bracket.** Start with the narrow typed incumbent and
   no-publication path, reuse the existing global floors, and connect the
   authored command. Prove d5 at **392** using a Source whose span contains
   the verified 392 tree, plus the existing independent witness as a
   control. Test a valid derivation from a capped chart and caps before
   attainment. On tiny cases compare score-only TOTAL and any assigned UA
   with independently scored materialized controls. Include unary and
   multifurcating trees, repeated patterns, nonzero UA, and a Source whose
   exact score is higher than the unrestricted optimum.
2. **Connector and mixed proofs.** Replay the isolated packing to **44,542**
   on full Startmat. Match the fixed-UA quotient census of **33,040** genomes,
   **15,517** components, and a **17,523**-change spanning forest. Verify
   mixed proofs on tiny exhaustively scored problems and then on pinned real
   inputs, using each proof's own projections.
   Record both costs for every tested partition, discovery cost, and the
   strongest certified sum. Preserve existing d1–d10 cheap floors and
   completed weighted-cover controls.
3. **Target proof.** Port replay of supplied disjoint blocks and the d9
   forcing sequence before searching for blocks or splits automatically.
   Reproduce **1,767** from blocks and residual cover, then **1,770** at
   target **1,769** from the forced scaffold, without materialization by the
   new query. Compare with the independent d9 replay. Test incompatibility
   between forced splits, payment overlap, and caps with a live exclusion
   case. Then measure bounded discovery and split ordering.
4. **Startmat scale.** Use the pinned optimized Source and the independently
   verified **59,420** witness as an attainment control. Preserve the full
   **33,039** leaves, **29,903** columns, reference digest and actual UA 1
   when checked. At target **59,419**, the full Hamming formulation permits
   at most **26,380** unobserved genomes. Compare direct proof, one pinned
   partition and a bounded portfolio at comparable allowances. Record the
   achieved bracket, proof work and memory per stage, interrupted versus
   exhausted scope, and which constraints raised the floor. Success is an
   auditable bracket or a checked closed proof. [Startmat proofs and receipts](../ogi-phylo-results/topology-bound.XPZT3Vfe/REPORT.md) · [Witness score audit](../ogi-phylo-results/startmat-hamming-one.js9vnYuf/hybrid-fourstate.json)

At each stage exercise the applicable failures. Include provenance mismatch,
one-site and zero-score cases, a changed target or paid vertex, overlapping
coordinates, an omitted proof branch, stale Source handles, damaged receipts,
and interruption before a sealed resource boundary.
Record Release and affected tests, then apply the shared sanitizer policy to
changed storage, lifetime and arithmetic. Use small exact cases to catch
invalid exclusions before running large proof searches.
[Verification policy](../ckit/VERIFICATION-POLICY.md)
