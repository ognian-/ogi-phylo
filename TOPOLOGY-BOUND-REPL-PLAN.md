# Combined topology lower bounds in the REPL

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

The ordinary call runs the complete supported schedule from the
loaded Source without a proposal file. The optional checked witness
can come from outside the Source. The existing final plan argument
continues to accept version-1 directives. New directives can supply
coordinate groups, split candidates and bounded proof proposals.
They acquire authority only through replay against the command's
original observations.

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
   native multiblock partition. Port the measured exchange and merge
   proposals, including bounded three-block exchanges. Recompute the
   ownership, projected multiplicities and connector floors before
   accepting a replacement. Cache projections within the pinned
   observation basis. Compare every sealed partition by its certified
   floor, keeping the previous best while candidate work is pending.
3. **Account for the shared tree.** On each promising partition,
   derive full projected-genotype incidence cycle ranks and verified
   connector and split obligations. An incidence pair with rank
   `r` charges at least `r` units of combined block surplus. Keep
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
   complete integral slate as an early candidate, then try
   sparse, deterministic weight proposals within the allowance.
   On matched inputs, measure where larger weight searches pay
   before expanding the proposer. Recheck every positive proof
   term and allocation with exact nonnegative rational arithmetic.
   Each original site can spend at most one unit of capacity.
   Round up only the final exact total. A matching exact dual
   establishes the continuous optimum of that finite bank.
   When several optimal allocations are tight at the same integer
   score, test the implied equalities for a replayable congruence
   contradiction. The command should generate its own proposals
   in-process. Use the archived LP proposals to calibrate the kernels
   and guide proposer work. [Joint proof and parity](tools/topology_score_only/joint_column_proof.py)
5. **Reprice the winning proof at a fresh cutoff.** Start by asking
   whether the best sealed lower score can be attained. Use the
   checked upper to limit the search and close the bracket when
   its improving cutoff is excluded. Reprice the actual selected
   groups, thresholds and leftover site capacities under the
   newly proved named split scope. Try repeated-genotype debits,
   palette scoring and complete exact- or next-floor connector
   cases on the most relevant groups. Allocate work for targeted
   probes after split propagation so the final scope receives
   palette work. Test both arms of a nominated split and take
   the weaker bound across exhaustive cases. A cutoff-specific
   exclusion proves a global floor of at most `cutoff + 1`.
   After an improvement, derive implications afresh at the higher
   cutoff. When proved splits leave a small scaffold, score every
   remaining refinement through the bounded full-column proof chart
   or exact enumeration. An open next-floor graph is a candidate
   for that topology work. A Source chart can exclude a global
   case only when the proof establishes that it covers the entire
   case. [Weighted cutoff](tools/topology_score_only/cutoff_column_proof.py) · [Hybrid cutoff](tools/topology_score_only/cutoff_hybrid_proof.py) · [Refinement research](tools/topology_score_only/refinement_chart.py)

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

- **First end-to-end slice.** Wire the versioned command result and
  port frozen structural replay, including the integer model.
  Keep the existing cheap stages and independently reproduce the
  d1 10,941 structural floor from the pinned proposal bank. Exercise
  the call with no witness and with a separately verified literal
  witness.
- **Automatic structure and weighted proof.** Port proposal generation
  as well as replay. Verify exact packing, the dual and parity with
  pinned inputs. Confirm the d3 exclusion of 7,747 and exercise
  automatic partition and proof-bank construction from the ordinary
  REPL call.
- **Fresh cutoff and cutover.** Reproduce the d2 exclusion of 483
  and the open d10 cutoff at 602 with the selected terms. Verify
  the d9 forced scaffold with a native exhaustive case check. Run
  the no-plan command on the same panel and publish its own results.
  Move help, examples and callers to the upgraded query. Retire
  the old `topology_bound` grammar and response path after the
  in-tree callers migrate and the archived receipt tests pass.
  Keep its internal bound kernel and independent archived replay.

## Acceptance

Use the following pinned outcomes as replay controls. Report
automatic one-call brackets separately, with the same input,
witness policy and stated limits. Replayed proposal banks exercise
the native proof rules. A no-plan run measures the quality and cost
of native discovery. Record which rows or cases kept any automatic
run below its pinned replay control.

| Dataset | Verified interval | Distinguishing control |
|---|---:|---|
| d1 | 10,941–11,870 | Full ranks and coherent threshold solve |
| d2 | 484–493 | Complete connector exclusion and both arms of site 1179 |
| d3 | 7,748–9,364 | Exact rational packing and integer parity |
| d4 | 10,519–14,229 | Joint packing and rounding |
| d5 | 392 exact | Global closure |
| d6 | 832–853 | Open control with retained floor |
| d7 | 4,181–4,247 | Combined network and weighted proof |
| d8 | 2,203–2,217 | Completed connector incompatibilities |
| d9 | 1,770 exact | Forced scaffold and complete refinement proof |
| d10 | 602–629 | Selected-term repricing with open cutoff |

Use exhaustive small-tree controls for connector cases, full ranks,
rational overlap and parity. Check stale handles, observation
mismatch, nonzero actual UA, missing branches, foreign coordinates,
an overweight ledger and a scope reused at the wrong cutoff.
Exercise work, memory, deadline and cancellation stops before and
after a useful seal. Test both receipt versions and the regular
REPL and machine-session entry points. Run affected Release tests
and focused storage and arithmetic sanitizer checks under the
shared policy. After the small-panel replays, measure one bounded
Startmat run for intake, peak storage, time to the first floor
and the stop point of each advanced stage. An auditable open gap
is a valid outcome at that scale. [Earlier panel](../ogi-phylo-results/topology-certify.lD1gEaw1/native-multiblock/all-open-d2-signature-dec10/REPORT.md) · [Latest evidence](../ogi-phylo-results/topology-certify.lD1gEaw1/native-multiblock/full-proof-cutoff-dec10/REPORT.md) · [Verification policy](../ckit/VERIFICATION-POLICY.md)

## Implemented command

The private REPL, script runner and machine session use the same combined
owner. `topology_certify` uses version 2 by default. A version-1 plan
selects the earlier schedule, and `topology_bound` remains a migration
command. The independent Python checker accepts both receipt versions.
It rechecks native proof banks against the original observations, including
the weighted ownership ledger and each fresh split scope.

Automatic weighted discovery uses deterministic sparse slates and bounded
marker and triangle searches. A version-2 plan can supply larger exact
slates, duals and congruences for native verification. The no-plan run and a
pinned proposal replay therefore measure different parts of the implementation.
The combined owner runs up to two fresh lower-cutoff attempts and reports
the best sealed unrestricted lower bound. Open cases remain visible in the
receipt. [Command guide](TOPOLOGY-BOUND.md) · [Native validation and independent replay](../ogi-phylo-results/topology-certify-combined-repl.eRTzWkKx/REPORT.md)
