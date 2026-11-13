# Prepared FIRST: one-cut outside responses

Prepared `first_improving_cut` keeps its serial cut coordinator and declared
batch width1. The FIRST numerical binding uses the existing `numeric_batch`
leaf through scalar `execute_batch(nullptr, ...)` with exactly one cut row.
It prepares the residual outside H responses once per cut/tile, replacing this
consumer's repeated target ancestor walks. Default best-complete/batch8 and
direct/one-shot batch1 retain their existing numerical dispatch.

The numerical binding adds no scoring objective, lookahead, width field, wire
revision, trial grant or W/P refill. Existing `rs_local_prepare_first` and
`rs_local_prepared_limits::spr_policy` select FIRST. Its start generation,
canonical keys, target eligibility/admission/order, best-target strict `<` tie
rule, full-cut requirement and truncated trial-tail rejection stay held. A
later better cut cannot replace the first complete improving cut.

Every weighted pattern remains in scope. The existing invariant contribution
initializes each admitted candidate total once per cut; active global class IDs
use the same tiles/map. `execute_batch` accumulates into those existing totals
with initialization disabled. Only the final active tile receives the actual
completed-target journal pointer. All-invariant cuts use the existing complete
objective counts without allocating H. Target/class leases are not new trials.

A complete improving cut remains a neighborhood prefix. Only exhaustive
nonimprovement permits `spr_completed`/SPR plateau. Partial outside preparation,
an incomplete class/target, WORK/TRIAL interruption or cancellation cannot
accept a provisional best or claim plateau. Actual completed objective prefixes
remain charged once even if a later comparison, realization or retention fails.
The selected structure still passes fresh identity scoring; language publication,
strict whole-TOTAL adoption, separate UA, terminal ownership and rollback keep
their existing gates.

## Scratch lifetime and actual costs

One existing `batch_scratch` owns H for one FIRST invocation or complete-cut
slice. Its capacity is reused across that slice's cuts/tiles; contents rebuild
for each current cut/tile. The one-row plans borrow existing stable
path/patched/target and interval views
until synchronous execution returns. No worker, new allocator or whole-carrier
clone is introduced. H retires before each slice returns and does not survive
adoption, publication or restart. A soft yield retains only the prepared
scalar cut/best/tie cursor; it does not retain H rows or claim cross-call H
capacity reuse. Repeated allocation/release and their actual control/copy
costs remain charged. No numerical plane is persisted as authority.

Logical H capacity is `N × stride × sizeof(cost_row)`, with checked geometry.
For505 binary local members, N1009/stride64/four-u64 rows give2,066,432 bytes.
Actual stride can be smaller. Real provider current/peak includes headers,
existing numeric storage and allocation/growth overlap; this is no memory-fit
guarantee. Existing fallible scratch admission applies without raising caps or
falling back to another scoring policy.

Caller-created cut/plan views, H allocation control, H/subtotal stores,
comparisons, actual copies/growth and ownership cleanup debit existing WORK.
The cleanup tail is reserved, and only actual retirement is charged. Allocation,
WORK or cancellation failures expose their actual diagnostics and retire the
scan's private H. Insufficient unadmitted calls remain open/unchanged under the
existing prepared admission rules. Resource-prefix publication and fatal/cancel
closure rules do not gain authority merely because private storage survived.

Actual WORK/space/copy costs differ from ancestor propagation, so tight-budget
stop points can differ. This numerical reuse establishes no timing, cap-fit,
score or biological improvement claim.

## Live SPR/H diagnostics

`rs_local_prepared_metrics::spr` is `rs_local_prepared_spr_metrics`. It describes
the current or just-closed live session and has:

| Native member | Meaning |
|---|---|
|`attempted`|At least one SPR scan was entered in this live session.|
|`work`|Actual scan component WORK, including scan numerical/coordinator/H cleanup; it excludes surrounding protection, accepted-step and publication phases.|
|`candidates_scored`|Actual full-pattern SPR candidate completions, including complete targets in a later interrupted cut. Seeds/NNI are outside this component.|
|`cuts_completed`|Complete-cut observations from the attempted scans. This is not a whole-neighborhood plateau assertion.|
|`neighborhood`, `next_cut`, `neighborhood_cuts`|Current/last SPR ordinal within its start, next stable-order cut index and completed cuts there; interpret with the active start and unchanged context/basis.|
|`advances`|SPR coordinator invocations across this session, including resumed slices; one call can enter several neighborhoods.|
|`pending`, `yielded`|A pending same-topology SPR neighborhood and a soft complete-cut boundary. These do not denote a partial numerical cursor or plateau.|
|`tiles`, `frozen_cells`, `patched_cells`, `reused_rows`|Actual SPR response observations; they are distinct from the existing NNI response counters.|
|`batch`|Existing `rs_local_spr_batch_metrics`: requested/used width, bundles, freezes, cut replays, target/class leases, copies and capacity gauges. `outside_capacity_bytes` is logical outside/H payload capacity.|
|`scratch_entry_bytes`|Provider current bytes at the first observed scan entry.|
|`scratch_return_bytes`|Provider current bytes at the latest observed scan return, after its H retirement.|
|`scratch_peak_bytes`|Maximum observed peak of the external scratch provider over its lifetime; it can include preparation and earlier uses. It is not H-only peak.|

Counters accumulate attempted call deltas once; capacities/widths/peaks take
maxima. The component is a **subset** of existing search work/candidates/copies,
not another charge to W or joint J. `batch.target_rows` counts completed target/
class leases, not full-pattern candidates. Attempted phase statistics merge
before failure returns. Export/inspection do not re-add old numerical deltas.

Workspace prepared reports embed the native diagnostics. Existing authored
prepared responses emit `spr_scope=live_session_totals`,
`spr_accounting=diagnostic_subset`, `spr_scan_work`, `spr_candidates_scored`,
`spr_cuts_completed`, `spr_neighborhood`, `spr_next_cut`,
`spr_neighborhood_cuts`, `spr_advances`, `spr_pending`, `spr_yielded`,
the response-row counters, `spr_scratch_*`, `spr_batch_*`
and `spr_batches_*`. `spr_batch_target_class_leases` has explicit lease units;
`spr_batch_outside_capacity_bytes` describes H payload capacity;
`spr_scratch_peak_scope=provider_lifetime` identifies the peak gauge. Failure
responses include these fields as well. Generic batch responses also expose
`outside_capacity_bytes`.

These diagnostics are not new durable history or a restored SPR breakdown.
The optional `rs_local_refine_next_cuts` command supplies the public typed
complete-cut quantum described in [prepared refinement](RS-PREPARED-REFINEMENT.md).
The original advance remains the no-additional-cut-quota adapter; FIRST retains
width1 and its first complete improving cut, including across soft yields.
For active FIRST cuts, metadata capacity is the fixed logical one-row/one-plan
view payload, not an assertion that those stack views allocate provider bytes.
Copy counts cover actually constructed views. Generic outside-capacity gauges
are live observations as well; old archive formats do not reconstruct them.
Existing checkpoint W/P/J, query/prepared histories, policy fields and terminal
structures remain literal. A fresh inspection after preparation has retired
or a restore has no live diagnostic session to reconstruct; zeros do not claim
that historical work was absent. The closing operation's returned report keeps
its actual session diagnostics.
