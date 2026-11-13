# Owned prepared part refinement

Prepared refinement searches one proper current PLAN part against one unchanged
carrier, observation universe and required-clade set. It prepares the exact
attachment context once, runs several declared starts and continued NNI/SPR
descent, then publishes a bounded union of exact local alternatives. All global
weighted patterns remain in scope. TOTAL and UA remain separate; only a freshly
verified strict whole-TOTAL improvement adopts a new carrier.

This interface does not change the saved PLAN, leaf band or acquisition policy.
It does not carry preparation across publication, adoption or a changed domain.
The existing one-shot refinement API and its limits remain available; see
[generated starts and refinement payload v2](RS-LOCAL-STARTS-V2.md).
The explicitly admitted continued-large profile adds a finite one-time trial
extension, first-improving complete cuts and newly captured terminal starts;
see [continued prepared refinement](RS-CONTINUED-PREPARED-REFINEMENT.md).
The legacy/moderate/large defaults and wire contracts below remain held.

## Native and workspace API

Include `<ogi_phylo/rs_local_prepared_refinement.hpp>`. Obtain a current
`rs_local_query_basis` from `rs_local_domain::query_basis`, then use:

```cpp
bool begin_prepared_refinement(
    rs_local_query_basis, uint64_t port,
    const rs_local_prepared_start*, size_t count,
    rs_local_prepared_limits, rs_local_prepared_metrics&, error&,
    ogi::stop_token = {});

rs_local_refinement_outcome advance_prepared_refinement(
    rs_local_query_basis, uint64_t neighborhoods,
    rs_context_limits, rs_local_prepared_metrics&, error&,
    ogi::stop_token = {});

rs_local_refinement_outcome advance_prepared_refinement(
    rs_local_query_basis, rs_local_prepared_quantum,
    rs_context_limits, rs_local_prepared_metrics&, error&,
    ogi::stop_token = {});

rs_local_refinement_outcome publish_prepared_refinement(
    rs_local_query_basis, rs_context_limits,
    rs_local_prepared_metrics&, error&, ogi::stop_token = {});

bool discard_prepared_refinement(rs_local_prepared_metrics&, error&);
bool inspect_prepared_refinement(rs_local_prepared_metrics&, error&) const;
```

The workspace equivalents are `begin_rs_local_prepared_refinement`,
`advance_rs_local_prepared_refinement`, `publish_rs_local_prepared_refinement`,
`discard_rs_local_prepared_refinement` and
`inspect_rs_local_prepared_refinement`. They take the domain handle; begin,
advance and publish also take the expected revision. Their report is
`resident_rs_local_prepared_report`, containing `common` and `prepared` fields.

Only one prepared session may be open in a domain. Begin requires the current
owner/generation/revision, a proper admitted PLAN port and available private
context/local roles. It binds complete logical members and required clades.
Successful begin prepares and owns the search context, but evaluates no start
objective. Source wrappers need not supply local alternatives after begin;
the owning domain and its budget/provider lifetimes must remain valid.

The basis remains valid across successful quanta because they do not publish
language or carrier changes. Query-basis acquisition and inspection remain
available. Acquisition, one-shot refinement, combination query and checkpoint
reject while preparation is open. Publish or discard first. Reset/drop retires
the owner and its preparation; no unpublished alternative becomes a whole output.

## Starts, limits and continuation

`rs_local_prepared_start` contains `kind`, `generator_seed` and
`generator_depth`. There are one to eight declarations:

| Kind | Declaration |
| --- | --- |
| `current = 0` | Seed and depth must both be zero. |
| `independent = 4` | Explicit u64 seed; depth must be zero. |
| `perturbed = 5` | Explicit u64 seed and legal NNI depth1..64. |
| `prepared_terminal = 6` | Continued-large only: explicit terminal attempt/index; generator fields zero. |

Each start uses the same pinned current-part basis. Independent construction
preserves required clades; perturbation performs legal NNI edits. Construction
is not claimed uniform over legal trees. Exact canonical rooted topology keys
deduplicate basis-equal generated starts and previously constructed starts in
this session. Different seed labels do not establish genuine diversity.
Include `current` when the identity start is wanted; a list containing only
duplicate generated starts can produce no usable endpoint.

`rs_local_prepared_limits` contains an explicit `kernel` work/class/tile policy,
`max_neighborhoods`1..512, `max_spr_escapes`0..128 and `retain`1..16. The two
neighborhood limits apply per start. A neighborhood is an attempted NNI or SPR
scan; an accepted edit is a different counter. SPR scans occur after NNI reaches
a nonimproving neighborhood. The advance argument is a positive quantum of
at most512 neighborhoods on the active start. A later start begins on a later
advance call. The actual next NNI/SPR phase survives successful quanta.

The typed `rs_local_prepared_quantum { neighborhoods, spr_cuts }` adds a soft
complete-cut quota to that call. `neighborhoods` remains1..512; `spr_cuts` is
0..100000, with0 meaning no additional cut quota, as used by the old scalar
overload. Positive cut quotas span the call's SPR work. A cut completes only
after all admitted targets have complete active-pattern coverage, invariant
contributions and stable ordered reduction. Empty eligible cuts can advance
the cursor but are not positive numerical search evidence.

A soft cut yield retains the same active start, local topology, context,
best/ties and next-cut cursor. It does not increment `spr_attempted` again on
resume, consume another per-start neighborhood, replay the seed/generator, or
reset WORK/trials. Resuming that pending neighborhood does consume one unit of
the current call's neighborhood slice. An already admitted pending neighborhood
can finish when its original attempt reaches `max_neighborhoods`; that limit prohibits a new
neighborhood, not completion of the pending one. A nonimproving NNI quantum
can leave SPR next; a completed improving SPR step returns to NNI. FIRST keeps
width1 and may accept only its first complete improving cut. Best-complete
keeps ordered reduction and its batch8 route, narrowing batches to a positive
remaining cut quota when needed. The unlimited adapter retains its dispatch.

Complete exact neighborhood results may yield useful endpoints even when a
later neighborhood stops. Partial cuts/tiles are not resumable cursors.
After a terminal WORK/trial/key stop, publish the complete retained prefix or
discard it. Do not infer plateau from interruption or continue a terminal search
as if it were an unfinished complete-neighborhood quantum.

Retention is a bounded working subset: exact distinct structural arrivals are
admitted in deterministic order, and every new strict global best remains
represented. Neutral or worse alternatives may survive. When full, the last
slot may be displaced for a new strict best. It is not a union of every visited
tree. Report the actual retained count and declared cap. Endpoints are local
structures, not a whole-carrier copy per donor or independent whole-score receipts.

## Authored commands

```text
rs_local_prepare(NAME, REV, PORT, "STARTS", NEIGHBORHOODS, SPR_SCANS, RETAIN, WORK)
rs_local_refine_next(NAME, REV, NEIGHBORHOODS, WORK)
rs_local_refine_next_cuts(NAME, REV, NEIGHBORHOODS, CUTS, WORK)
rs_local_refine_publish(NAME, REV, WORK)
rs_local_refine_discard(NAME)
rs_local_refine_prepared_status(NAME)
```

`STARTS` is a quoted semicolon-separated list such as
`"current;independent:11;perturbed:17:8"`. Coordinates use unsigned decimal u64
text. Retained selectors, complete choice words and `last` are not prepared-start
declarations. Continued-large additionally admits `terminal:ATTEMPT:K` under
the linked extension contract. `PORT` must identify an explicit current proper part; it has no
automatic-LAST sentinel. `REV` must be the current domain revision.

Prepare's WORK is the session work ceiling. Next and publish supply separate
operation ceilings within that same session and the enclosing owner's remaining
allowance. The command surface admits positive WORK up to600000000000; effective
limits remain bounded by the saved owner and workspace policy. A publication
can change revision, so inspect the resulting domain before beginning another
session or querying the enriched language.

`rs_local_refine_next_cuts` requires CUTS1..100000. It uses the typed quantum;
the original command remains the unlimited-cut adapter. A quota is a control
boundary, not a promise that a complete cut fits the supplied WORK. Rejection
before numerical admission leaves the open session unchanged. Once admitted,
an interrupted cut, trial truncation, cancellation or hard WORK stop follows
the existing terminal rules; a later larger request cannot resume that partial
cut. Neither a new call nor a soft yield widens captured session/owner limits.

## Work, outcomes and publication

Preparation, generation, keys, numerical scoring, retention, staging,
verification and terminal accounting spend existing acquisition W. Persistence
spends existing P. Neither opening a session, advancing a quantum, publishing,
discarding nor restoring grants new allowances. Acquisition history/RNG do not
advance as an acquisition locus because of prepared refinement. Each declared
generator has its own explicit seed; actual generator counters are available
in the live per-start report.

Every complete initial start objective, including CURRENT, counts once as a
seed evaluation. Complete neighborhood candidate evaluations count separately.
Their actual completed prefixes are charged even if a later operation fails.
Let A be the carried acquisition-only actual trial history, O the old one-shot
refinement candidate plus seed evaluations, and P the prepared candidate plus
seed evaluations. The shared current trial usage is:

```text
joint_trials = A + O + P
             = acquisition_trials + old_refinement.candidates_scored
                                  + old_refinement.seed_evaluations
acquisition_trials = A + prepared.candidates_scored + prepared.seed_evaluations
```

Here `acquisition_trials` is the historical refinement-base accounting field,
not the acquired-locus trial counter in the epoch. Prepared candidate/seed
completions increment that base field exactly once. The epoch's acquired-locus
rows and their trial total remain acquisition-only; they gain no prepared
trials, locus credit or RNG movement. A includes any explicitly carried actual
acquisition prefixes, so committed epoch rows alone need not reconstruct A.
The separate prepared summary describes P; do not add P a second time to the
base-field expression. Old one-shot attempts remain separate. Prepared admission
respects the smaller of12672320 and the saved local trial ceiling. Existing spent
costs and old histories remain intact.
The one-time continued-large transition instead binds its explicit saved joint
target; it does not reset this actual trial expression or add a per-call refill.

The saved local ceiling is `policy.search.local.max_trials`, available through
`rs_local_domain::inspect_policy(policy, geometry, error)` or workspace
`inspect_rs_local_domain_policy(handle, policy, geometry, error)`. Inspect the
restored policy before admission; a fresh request cannot enlarge this value.
On the wire it is **cell25 of section4, the acquisition epoch payload**:
zero-based epoch array `e[24]`, byte offset192 within that section, encoded u64
little-endian. This coordinate is identical in epoch versions1 and2; moderate
epoch-v2's extra experiment/batch cells occur later. It is a saved policy ceiling,
distinct from epoch cell9 (`moves`, the acquired-locus trial total), refinement
base cell3 (A+P usage), and the old one-shot refinement policy's own trial field.
Prepared remaining trial allowance is
`min(12672320, e[24]) - joint_trials`, when the carried usage fits that ceiling.

For an outer-v3 checkpoint, the epoch starts after its392-byte magic/header
prefix and sections1–3. If L1,L2,L3 are the section byte lengths in outer header
cells32–34, the local ceiling's file offset is
`392 + L1 + L2 + L3 + 192`. The
[outer framing table](RS-LOCAL-ARCHIVE-V3.md#framing-and-compatibility) describes
those length fields; max_trials is in the epoch section, not an outer header
ceiling. Read it only as part of a fully framed, validated checkpoint.

Live and closing `rs_local_prepared_metrics` work, phase, copy and numerical
counters are session totals, including earlier quanta. The additive
[`spr` diagnostics](RS-PREPARED-FIRST-H.md) distinguish scan component work,
full-pattern candidate completions, target/class leases and H/provider capacity;
they do not add to actual W/J or alter checkpoint history. After closure, a fresh
inspection has no live numerical state; its `summary` contains completed history.
Role-budget observations remain separate from logical work and copy counts.

The live `spr.neighborhood` is the current/last SPR ordinal within its start;
`spr.next_cut` is its next published stable-order index and `spr.neighborhood_cuts`
its published completed-cut count. Without a retained cursor, `spr.next_cut` is
UINT64_MAX (unavailable). On a hard failure these coordinates describe the last
published safe boundary, while `spr.cuts_completed` still reports every actually
completed cut in the failed prefix. `spr.advances` counts SPR coordinator invocations across
the session, including resumed slices; one call can enter several neighborhoods.
Interpret these with `active_start`, the unchanged context and basis.
`spr.pending`/`spr.yielded` mark only a resumable complete-cut return, not a
hard terminal stop. Whole-neighborhood completion and accepted-edit counters remain
separate. Multiple calls with positive candidate/tile/cut deltas, one SPR
attempt and no repeated preparation/seed evaluation demonstrate useful
same-neighborhood continuation. Status calls or different neighborhoods do not.

| Outcome or stop | Meaning |
| --- | --- |
| Successful begin | Preparation is open; no seed objective or published union yet. |
| Advance `retained_incomplete` | The configured session remains incomplete; inspect per-start stops and readiness. |
| Soft complete-cut yield | The same pending SPR neighborhood can resume; no partial cut result or plateau is published. |
| Advance `complete` / `completed` | All declared starts were processed to their declared terminals, including bounded per-start stops or duplicate skips. |
| `nni_plateau`, `spr_plateau`, `no_eligible` | Completion only of the declared protected local neighborhood. |
| `neighborhood_limit`, `spr_limit` | A configured per-start bound; not proof of a local optimum. |
| `trial_limit`, `work_limit`, `key_limit` | Incomplete numerical search; prior complete exact endpoints may still publish. |
| Cancellation or an invalid admitted search | Ends the session without publishing; actual spent costs remain. |
| Explicit discard | Retires unpublished preparation and records `discarded`, separately from failures/resource exhaustion. |

An unadmitted stale-basis or insufficient-work request leaves the open session
unchanged. Publication stages the retained union once, freshly verifies its
whole candidate/round/final boundary, and adopts only a strict whole-TOTAL
improvement. Successful publication closes preparation even without adoption.
A failed admitted publication closes it while preserving the previous committed
carrier/language and actual costs. A late cancellation cannot relabel an already
committed publication as cancelled. No outcome proves unrestricted tree optimality.

## Completed-history payload version3

The [owned local archive](RS-LOCAL-ARCHIVE-V3.md) outer framing and sections remain
unchanged. Its refinement section reads inner payload versions1,2 and3. Writers
use inner version2 when no prepared attempt has closed; completed prepared history
selects inner version3. Version1/2 imports default the new prepared history to
zero, preserving old logical values, policies, LAST banks, lineage and spent W/P.

All cells are the existing little-endian u64 encoding. Booleans are0/1; enums
use their public numeric values. Inner version3 has168 fixed cells: the held
101-cell v2 prefix (cell1 now contains3), followed by **67 new cells**. The old
five variable LAST banks follow unchanged. The table uses one-based absolute
cell positions; values within each row are in wire order.

The unchanged base **cell3** carries `acquisition_trials = A + P`. In a decoded
zero-based u64 array h, this is `h[2]`, with `h[0]` holding the inner version.
Prepared aggregate candidates and seeds occupy cells108 and109, respectively
(`h[107]` and `h[108]`). At a saved completed boundary:

```text
h[2] = A + h[107] + h[108]
joint_trials = h[2] + old_refinement.candidates_scored
                   + old_refinement.seed_evaluations
```

The epoch section still carries its acquisition-only locus history. No prepared
trial charge is copied into its acquired-locus trial total. Checkpointing is
fenced while preparation is open, so the new prepared aggregate in a saved
payload covers all prepared candidate/seed charges already included in cell3.

| Cells | Values |
| --- | --- |
| 102–114 | Prepared aggregate `attempts`, `finished`, `failures`, `discards`, `adoptions`, `work`, `candidates_scored`, `seed_evaluations`, `starts_started`, `starts_completed`, `accepted_nni`, `accepted_spr`, `retained`. |
| 115–121 | LAST `ordinal`, `input_revision`, `result_revision`, `part`, `before_work`, `after_work`, `work`. |
| 122–125 | LAST `before_total`, `before_ua`, `after_total`, `after_ua`. |
| 126–133 | LAST `starts`, `starts_started`, `starts_completed`, `candidates_scored`, `seed_evaluations`, `accepted_nni`, `accepted_spr`, `retained`. |
| 134–136 | LAST `new_contexts`, `retired_ports`, `retired_contexts`. |
| 137–139 | LAST `max_neighborhoods`, `max_spr_escapes`, `retain_limit`. |
| 140–144 | LAST `published`, `adopted`, `cancelled`, `discarded`, `error_code`. |
| 145–168 | Eight declaration triples, each `kind`, `generator_seed`, `generator_depth`, in declaration order. Triple i occupies145+3i through147+3i for i=0..7. Unused triples are CURRENT/0/0. |

Prepared `part` identifies the original epoch's owned exact member key, not a
possibly rebound current port ordinal. UINT64_MAX is permitted only for an early
failed boundary before any start was constructed and exact binding completed.
Completed summaries distinguish publications, failures and explicit discards:
`attempts = finished + failures + discards`. Every closed prepared attempt
includes96 terminal work units. Validation checks counts, work/trial bounds,
aggregate-minus-LAST feasibility, declarations and strict adoption consistency.

The archive retains the completed language/current carrier and aggregate plus
LAST prepared metadata. It does not serialize prepared response planes, the
active phase, partial scans, the working endpoint subset or detailed live
per-start generator rows. Restore creates no open preparation and grants no
paused numerical-search continuation. Begin a new cold session against the
restored current carrier, retaining all actual old costs.

Complete-cut cursors and their live scalar diagnostics are also process-local.
Open-session checkpoint fencing is unchanged; soft cut continuation introduces
no numerical archive state or wire-version change.
