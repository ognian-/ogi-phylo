# Combined topology lower bounds in the REPL

The next delivery is the [native port and public export plan](TOPOLOGY-CERTIFY-NATIVE-PORT.md). It covers the newer proof stages, Python-free receipt replay, and the public build.

## Command and result

Make the existing `topology_certify` command the canonical REPL
query for unrestricted topology lower bounds. Replace its current
proof schedule with the combined method validated in the research
frontier. Keep `topology_bound` available during migration for
scripts that consume its version-1 response. Retain the cheap
bound kernel inside the combined schedule.

```text
load(source, "/path/to/source.pb");
topology_certify(source, 2000000000, 268435456);
topology_certify(source, witness, 2000000000, 268435456, 10000);
topology_certify(source, 2000000000, 268435456, "proposals.plan");
```

The ordinary call is the delivery target. For each benchmark Source, one
request must discover, check and seal a lower bound at least as strong as
the corresponding best verified floor in the acceptance table. The user
supplies the Source and the resource allowance. All candidate groups, floor checks, proof weights,
split scopes and case searches come from the loaded data and the work of
that request. The runtime search uses general selection rules. Benchmark
targets, saved proofs and research tools belong to the acceptance harness.
A fresh workspace suffices. All proof stages run in-process within that
one request.

An optional independently checked witness can come from outside the
Source. The final plan argument supports version-1 compatibility and
explicit version-2 proof replay. Keep saved plans for calibration and
diagnosis. Their proposals acquire authority through checks on the
original observations. The automatic acceptance runs use a fresh workspace
with the Source as the sole input object.

Report the strongest sealed lower bound on `TOTAL` across all
topologies on the named observations, with the original columns,
unit mutation costs, free internal states and the fixed reference
at the unary ancestor. Report a checked attained upper and the gap
whenever available. A Source chart or literal witness supplies
attainment after independent scoring. A model allocation represents
integer change counts. Global optimality requires a checked attained
score and a matching unrestricted floor. A cap can leave a useful
lower bound even when attainment has not finished. Return availability
separately for the lower bound, upper bound and actual UA. The query
leaves the workspace objects available and creates no graph object.
[Current command](TOPOLOGY-BOUND.md) · [Research frontier](tools/topology_score_only/RESEARCH-FRONTIER.md)

## Native proof schedule

1. **Check the basis and seal the first floor.** Reuse the native
   intake, observation and reference digests, literal witness check,
   and score-only Source attainment. Seal the distinct-state floor
   once validated. Run the existing cheap pair and weighted-cover
   bounds early enough to preserve a useful short-budget result.
   Allow lower-bound work to proceed after a sliced attainment cap.
   Carry forward the native connector and complete conditional chart
   proofs that already contribute a floor. [Workspace owner](src/larch3_topology_certify.cpp)
2. **Build disjoint original-column proofs.** Seed the search with the
   native multiblock partition and retain it alongside promising variants
   from exchanges, merges and three-block cycles. Recompute the
   ownership, projected multiplicities and connector floors before
   accepting a replacement. Cache projections within the pinned
   observation basis. Seal cheap block floors first, then reserve work to
   deepen promising capped checks with metric, disjoint-shell and exact
   connector proofs. Choose follow-up checks from the projected data and
   measured work. Preserve completed partial improvements when a later
   strategy hits its cap. Compare the seed and refined partitions under
   the same pricing policy, retaining the strongest sealed proof while
   other work is pending. [Native block pricing](src/topology_certify_structure.cpp#L125) · [D4 fixed-group control](../ogi-phylo-results/topology-d4-floor-ablation.yakqdQVY/combined-summary.json)
3. **Account for the shared tree.** On each promising partition,
   derive full projected-genotype incidence cycle ranks and verified
   connector and split obligations. Prioritize checks by their possible
   contribution to the current proof and estimated cost. An incidence pair
   with rank `r` charges at least `r` units of combined block surplus. Keep
   the full rank and the original thresholds of coherent
   disjunctions. Rebuild exact-floor graph families within bounds.
   A completed graph comparison can exclude a combination, and an
   incomplete family leaves that combination open. Solve the frozen
   block model using the checked threshold flow and bounded integer
   branching. Use proved per-block ranges to direct later topology
   work at the same cutoff. Check joint constraints when combining
   allowed values from different blocks. [Structural replay](tools/topology_score_only/structural_surplus_proof.py) · [Integer solver](tools/topology_score_only/integer_surplus.py)
4. **Pack overlapping original-column inequalities exactly.** Build
   a bounded bank of checked projected groups, crossing markers,
   block bounds, ranks and coherent threshold rows. Combine these
   through one original-coordinate capacity ledger. Retain a
   complete integral slate as an early candidate. Use checked ranks,
   unresolved shared-tree obligations and cross-block splits to propose
   stronger terms. Search the resulting finite bank for rational packings
   and dual prices, retaining distinct tight allocations when they can
   force an integer contradiction. Measure the extra proof gain against
   the cost of constructing and solving the bank. Recheck every positive
   proof term and allocation with exact nonnegative rational arithmetic.
   Each original site can spend at most one unit of capacity.
   Round up only the final exact total. A matching exact dual
   establishes the continuous optimum of that finite bank.
   When several optimal allocations are tight at the same integer
   score, derive and check a replayable congruence contradiction. Use
   bounded original-site integer branching when the tight rows leave the
   needed case open. Generate these proofs in-process. Use archived LP
   proposals to calibrate the kernels during development. [Joint proof and parity](tools/topology_score_only/joint_column_proof.py)
5. **Reprice the winning proof at a fresh cutoff.** Start by asking
   whether the best sealed lower score can be attained. Use the
   checked upper to limit the search and close the bracket when
   its improving cutoff is excluded. Reprice the actual selected
   groups, thresholds and leftover site capacities under the
   newly proved named split scope. Try repeated-genotype debits,
   palette scoring and complete exact- or next-floor connector
   cases on the most relevant groups. Allocate work for targeted
   probes after split propagation so the final scope receives
   palette work. Keep checked scopes within the request and revisit open
   cases at the same cutoff when additional work is justified. Replace
   the fixed two-attempt schedule with a bounded continuation governed by
   proof progress and the caller's remaining allowance. Test both arms of
   a nominated split and take the weaker bound across exhaustive cases.
   Excluding cutoff `T` establishes the unrestricted lower bound `T + 1`.
   After an improvement, derive implications afresh at the higher
   cutoff. Use exact enumeration for a small scaffold and a pruned
   score-only refinement chart for larger cases. Widen a scaffold through
   cumulative split release only as its exhaustive cases close. An open
   next-floor graph is a candidate for that topology work. A Source chart
   can exclude a global case only when the proof establishes that it covers the entire
   case. [Weighted cutoff](tools/topology_score_only/cutoff_column_proof.py) · [Hybrid cutoff](tools/topology_score_only/cutoff_hybrid_proof.py) · [Refinement research](tools/topology_score_only/refinement_chart.py)
6. **Prioritize productive projections at large scale.** Run the
   retained-connector and disjoint-complement proof early where whole-basis
   advanced stages have poor coverage. Generate candidate complements that
   preserve observed genome distinctions, then rank them by the checked
   sum of the retained and complementary floors. Compare the existing
   ascending and descending proposals and locally vary promising
   complements under the same allowance. Derive and verify the winning
   partition from the Source. [Startmat research controls](../ogi-phylo-results/topology-certify.lD1gEaw1/REPORT.md#final-startmat-scheduling-and-sparse-census)

Keep the existing packed representation for projections of up to
32 columns. A wider weighted term can own a list of original
coordinates and prove its bound through narrower projections and
marker cases. This covers the 34-coordinate d2 term without
truncation. Keep intrinsic floors, overlapping excess constraints,
and cutoff-scoped implications distinct in the typed inputs.
Take the maximum across independently valid whole-domain floors.
Combine charges only through disjoint ownership or the checked
capacity ledger.

## Owner, budgets and receipts

Extend the existing typed certification owner and authored command.
Keep grammar recognition, numeric argument checks and response
printing at the current boundaries. Put the proof components in
small compiled units with explicit inputs and buffers. Reuse
libogi storage, I/O and work controls. Use checked fixed-width
arithmetic where it suffices and the existing libogi natural
arithmetic and budget bindings for larger exact values. Meter limb
work and intermediate storage. The REPL executes the proof in
process. Python remains an independent development and receipt
checker. [Native interface](include/larch3/topology_certify.hpp) · [Exact-work bindings](src/exact_count_work_internal.hpp)

Use the one caller-supplied work, byte and optional time allowance
across intake, attainment, search, validation and receipt handling.
Charge held evidence, caches, allocation growth overlap and temporary
storage under the same admission. Use local stage shares to keep a
single expensive search from consuming the request. Distinguish a
local stage cap from terminal cancellation or deadline. Reserve
space for the last sealed receipt before growing a new proof so an
interrupted stage can return the previous endpoints and its actual
stop. Record work and peak bytes per stage, completeness of the
checked scope and the strongest contribution each stage sealed.

Add a version-2 `topology_certify` receipt. Keep the existing
observation, reference, Source or witness identities and endpoint
fields. Include original coordinate maps, exact coefficients,
catalogue and branch coverage, cutoff and parent split assumptions,
the attainment proof, and a final seal. Point the reported lower at
the proof that establishes it. Expose open or exhausted candidate
search separately from a solved finite model and a closed global
bracket. Independently replay each sealed claim from pinned data,
with work caps independent of the recorded wall-clock deadline.
An interrupted or damaged frame carries no new bound. Keep
version-1 response parsing and replay available for archived
`topology_bound` and `topology_certify` receipts. Use the existing
command path for interactive, script and machine-session calls.
[Response writer](src/larch3_topology_certify_response.cpp) · [Independent replay](tests/topology_certify/replay.py) · [Machine session](MACHINE-SESSION.md)

## Delivery order

- **Automatic block pricing on d4.** Retain the seed and refined
  partitions. Add selective deepening and show that the automatic call
  recovers the intrinsic floor of 10,206 or proves a stronger route to the
  final floor. The automatic seed already found all 91 multi-column groups
  in the saved proof. On those fixed groups, requesting deeper checks
  raised the checked intrinsic floor from 9,750 to 10,206. Use this
  control to distinguish candidate selection from insufficient proof work.
  [D4 audit and matched controls](../ogi-phylo-results/topology-certify-combined-repl.eRTzWkKx/REPORT.md#brackets)
- **Automatic structural and weighted search.** Exercise extra ranks,
  connector proofs, candidate portfolios, exact rational packing and
  integer exclusions on d1, d3, d4, d7 and d10. Measure the strongest
  sealed floor and charged work after each stage. Keep the saved-plan
  replays as focused checks for the proof rules.
- **Cutoff continuation and large-input scheduling.** Derive the d2
  exclusion at 483 automatically. Exercise the d8 connector cases and d9
  exact closure. Use d10 to measure cut search coverage and report 602
  as open when the proof leaves unresolved cases at that cutoff. Validate
  the large-input projection path on Startmat under the historical proof
  allowance. Run the entire acceptance panel on the final integrated
  controller before declaring independent discovery complete.
- **Migration.** Update the command guide with the demonstrated budgets
  and stop semantics. Retire the old `topology_bound` entry point after
  in-tree callers migrate and the archived receipt tests pass. Keep the
  internal cheap bound kernel and the archived replay checker.

## Acceptance

Run the ordinary command once per pinned Source in a fresh process. Pass
only the Source handle and the common work, bytes and time allowances for
the corresponding profile. The benchmark runner checks the target floor
after the command has run. It passes only the original Source and the
resulting receipt to the independent checker. A qualification run requires
the checker to verify the reported unrestricted floor and that floor to
meet or exceed the table target. Require checked attainment at the same
score on d5 and d9. Record checked upper bounds and actual UA separately
for open brackets. A conditional floor stays within its proved scope.

| Dataset | Measured short-budget lower | Required automatic lower | Checked upper in reference run |
|---|---:|---:|---:|
| d1 | 10,840 | 10,941 | 11,870 |
| d2 | 482 | 484 | 493 |
| d3 | 7,729 | 7,750 | 9,364 |
| d4 | 10,077 | 10,521 | 14,229 |
| d5 | 392 | 392 exact | 392 |
| d6 | 828 | 833 | 853 |
| d7 | 4,178 | 4,183 | 4,247 |
| d8 | 2,203 | 2,205 | 2,217 |
| d9 | 1,770 | 1,770 exact | 1,770 |
| d10 | 597 | 602 | 629 |
| Startmat | 48,461 with a supplied witness | 48,513 | 59,420 |

Use the existing 2 billion work, 256 MiB and 10 second profile to track
quick results on d1–d10. Qualify those datasets under one deeper profile
of 12 billion work, 1 GiB and 40 seconds, as exercised by the d4 budget
control. Qualify Startmat under the historical 120 billion work, 4 GiB
and 120 second profile. The Startmat short-budget measurement used 2
billion work, 512 MiB and 10 seconds with a supplied witness. The new
qualification uses the optimized Source alone. Publish the exact commands
and budgets with the results. [Current panel](../ogi-phylo-results/topology-certify-combined-repl.eRTzWkKx/REPORT.md) · [D4 budget control](../ogi-phylo-results/topology-d4-budget-control.MeRH7OXI/combined-summary.json) · [Historical Startmat controls](../ogi-phylo-results/topology-certify.lD1gEaw1/REPORT.md#final-startmat-scheduling-and-sparse-census)

Keep the strongest sealed proof and its actual stop reason at each cap.
Record an unmet target as a qualification miss and identify the stage and
remaining work. Only a fully verified ordinary call can satisfy the gate.
Saved-plan replays and independently checked prefixes remain regression
evidence. Review the discovery code for benchmark-specific selectors and
run the panel with renamed inputs to exercise normal path handling.

Use exhaustive small-tree controls for connector cases, full ranks,
rational overlap and parity. Check stale handles, observation
mismatch, nonzero actual UA, missing branches, foreign coordinates,
an overweight ledger and a scope reused at the wrong cutoff.
Exercise work, memory, deadline and cancellation stops before and
after a useful seal. Test both receipt versions and the regular
REPL and machine-session entry points. Run affected Release tests
and focused storage and arithmetic sanitizer checks under the
shared policy. Record intake, peak owned storage, time to the first floor
and the stop point of each advanced stage on Startmat. A verified floor of
48,513 with an open global gap satisfies the lower-bound target. [Earlier panel](../ogi-phylo-results/topology-certify.lD1gEaw1/native-multiblock/all-open-d2-signature-dec10/REPORT.md) · [Verification policy](../ckit/VERIFICATION-POLICY.md)

## Implemented command

The private REPL, script runner and machine session use the same combined
owner. `topology_certify` uses version 2 by default. A version-1 plan
selects the earlier schedule, and `topology_bound` remains a migration
command. The independent Python checker accepts both receipt versions.
It rechecks native proof banks against the original observations, including
the weighted ownership ledger and each fresh split scope.

The automatic controller retains the original seed and checks alternatives
with the same structural pricing. Small portfolios can try both counted
and metric-priced exchanges. It deepens selected block floors, checks
grouped incidence ranks and more connector families, and derives weighted
allocations and parity proofs natively. Fresh cutoffs share the remaining
request allowance. Large requests try a genome-preserving complement early.

Native scaffold checking uses bounded enumeration with cached regional
site responses. The larger score-only refinement chart and cumulative
split-release experiments live in the research tools. The short-budget
column above records the automatic baseline. [Command guide](TOPOLOGY-BOUND.md) · [Earlier panel](../ogi-phylo-results/topology-certify-combined-repl.eRTzWkKx/REPORT.md)

## Source-only qualification

All eleven datasets met the acceptance targets on one Release executable.
Each request generated its proof from the Source in a fresh process, and
the independent checker verified the full reported bracket. D1 reached
10,953, d3 reached 7,770 and d4 reached 10,564. D5 and d9 closed exactly.
Startmat generated its complement in-process and verified 48,516–59,423
with actual UA 1. Its deadline left the global gap open. [Qualification report](../ogi-phylo-results/topology-independent-discovery.1YLaNJsN/REPORT.md) · [Case summaries](../ogi-phylo-results/topology-independent-discovery.1YLaNJsN/source-only-qualification.json)

## Shared topology in connector and cutoff proofs

At a verified cutoff, derive the connector budgets from the exact rational
column packing. A positive coefficient fixes its projected score when the
packing has no slack. Otherwise, each bound retains the available weighted
slack and the original-coordinate ownership. Catalogues cover every score
they claim to exclude. Above the intrinsic floor, permit distinct occurrences
of equal genotypes and account for named attachments to those occurrences.
Derive split implications again when the cutoff changes.

Use the independent bridge and individual-cut checks on complete affordable
catalogues first. A surviving catalogue case can check required and forbidden
cuts together on one positive-edge spanning tree, with zero-cost refinements
at its vertices. The exact local topology grammar factors spanning choices
at articulation vertices and uses the named leaf sets on adjacent branches
and attached tips. Retain the joint child choices when interning equivalent
subproblems. Subsumption is valid within a common boundary and proof scope.
Any overlap that affects the result is resolved through a bounded product.
An incomplete catalogue or search leaves its affected case open.

Full-column refinement keeps a coherent original-column state response for
each topology alternative. Reuse local tables across a laminar scaffold,
combine named child partitions and close the root against the fixed UA.
This calculation can run even when the number of refinements exceeds the
integer count range. Empty root at a complete cutoff excludes that cutoff.
A feasible root from an exact grammar establishes attainment without a tree
or an assigned UA contribution. A relaxed survivor or resource stop keeps the
case open. A verified lower endpoint and a separately verified attainable
score close the global interval when they agree.

A Source-only qualification raised d10 to **603–629** through the coherent
connector check. The new cutoff at 603 derived its own split scope, revisited
the previously productive projection and checked the affordable required
regions before the wide root left it open. An independent REPL control also
closed 60–60 from a Source scoring 72 using chart attainment. [Verification and fresh cutoff measurements](../ogi-phylo-results/topology-tlf-full.FjSKvHiN/REPORT.md)
