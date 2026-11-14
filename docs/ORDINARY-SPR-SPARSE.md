# Exact sparse ordinary-SPR queries

Ordinary indexed radius-SPR now defaults to
`fitch_options::trial_scoring = fitch_trial_scoring::sparse`.
`dense_control` explicitly selects the retained all-site affected-ancestor
query. Full working-tree Fitch generation/scoring/verification remains a
separate control. These are ordinary `working_tree` APIs with polytomies,
not the fixed-binary `rs_fold` numerical session or scaffold-SPR codec.

The ordinary intake contract is unchanged: source/UA genomes contain concrete
bases0..3. Internal optimum masks preserve every nonempty subset1..15. This
does not introduce ambiguous-leaf intake or convert an original ambiguous
observation into a concrete state. RS APIs retaining allowed observation masks
are unchanged. Ordinary scoring is unweighted native active coordinates;
there is no implicit mapping to RS weighted classes.

## Prepared support and exact deltas

Preparation discovers coordinates from original leaves AND the latched fixed
UA/boundary. The existing tiled baseline DP also captures each row's nondefault
child-support counts, outgoing mask and local cost. The default is all children
voting for the original-reference singleton, zero local cost, and that
singleton output. Leaf rows have zero child counts.

A record is retained whenever SUPPORT differs from that default, even when
the output mask is reference and its local cost is zero. For example,
children A,{A,B},{A,B} have a default A output yet require a support record:
removing A changes the optimum mask. A mask-only index would be incorrect.
Fixed-UA records also preserve an explicit boundary differing from reference.

Default sparse preparation retires the temporary node-by-site mask plane
after complete support capture. The sparse index retains support rows, source/
topology binding and per-row LOCAL cost sums. Dense control alone retains the
dense mask plane and optional0..16 high-degree support planes. Sparse supports
cover every row; the legacy support-cache-row request does not cap them.
Preparation is still a complete tiled baseline pass and can be expensive.
Pending capture vectors, retained rows and temporary masks can overlap at peak;
providers account their actual allocations/copies. No sublinear preparation
or lower peak-memory claim follows.
The existing active-site and one-pass node/site admission limits remain in
force; actual sparse query counters do not grant a larger logical envelope.

Each valid trial seeds coordinates from complete supports of structurally
changed parents and baseline messages of all removed/added edge endpoints.
A reference-only cut therefore still visits a destination's nonreference
support. Sites absent from all those complete supports/messages need no work:
all participating votes are reference, so changed degrees cannot change the
message or local cost there.

For each seeded coordinate, a sparse heap follows the CURRENT trial's Kahn
child-before-parent rank, including the fresh graft. It subtracts removed
baseline child contributions, adds final new-edge contributions, and applies
each surviving changed child message once. New edges are not corrected twice.
This handles suppression, retained polytomic parents, ancestor targets and the
fixed-UA closure through the existing ordinary topology transaction.

The node increment is degree minus maximum support (or degree minus fixed-state
support at UA). TOTAL is the sum of these LOCAL increments, not a sum of
subtree totals. Every changed local cost, including the removed parent's cost,
is subtracted/added once even if the outgoing mask is unchanged. Only normalized
message propagation stops at an unchanged mask. UA remains the ordinary
fixed-boundary/subtree-optimum-mask tie convention. It is not an RS relaxed
fixed/free adjustment.

Shared prepared subtree/support rows are reused across targets; per-trial
topology closure is rebuilt. No retained per-cut residual cursor, destination
bound, first-improvement switch, batch policy or numerical archive is implied.
Existing strict selection/ties/candidate order stay in their current consumers.

## Promotion, ownership and refusal

Joined query bindings retire before promotion. Promotion uses the actual
pending replay, verifies expected TOTAL/UA, stages sorted complete replacements
for changed rows and verifies their local-cost sums. A fresh graft merges from
an EMPTY spare row even when its final physical slot reuses the suppressed
parent. Returning-to-default records disappear; newly exceptional coordinates
are inserted. All allocations/checks and the final cancellation gate precede
the no-fail row swaps. Native runtime-ID/parent rebinding then follows the
existing admitted growth plan.

Trial scoring does not modify the prepared baseline. Failed promotion
invalidates the private index; the caller resolves its actual topology token.
A later cohort failure releases that index. No ready cache may survive a
rollback to a different topology. Providers/source pins and query-private
scratch retain their existing ownership and retirement rules. No invocation
cancellation token is stored.

A prepared cohort keeps its query mode. Invalid enum values and stale mode
changes are refused; promotion mode mismatch is rejected before index stores.
The mode is an explicit process-local implementation policy, not new saved
search authority. Ordinary output checkpoints persist a freshly verified tree,
not a sparse numerical cache; existing RS numerical/archive tags are untouched.

## Native, workspace and authored observations

Existing `radius_spr_job`, parallel/packet scans and retained incremental
cohorts consume the sparse default. Native controls may set
`algorithm.trial_scoring=dense_control`. Native
`spr_checkpoint_options::trial_scoring` captures the requested mode in
`resident_spr_checkpoint_report::operation`; authored `spr_checkpoint`
and its grouped retained form keep their syntax and use sparse.

`working_fitch_index_metrics` reports preparation topology/discovery time,
summed DP-lane time, temporary `baseline_mask_bytes`, retained `mask_bytes`,
sparse records/payload, captured cells and sparse-row publication time.
Captured cells count each successfully processed node/site, including skipped
defaults and a completed partial row before a later capture allocation refusal.
Sparse preparation reserves its temporary mask plane for the current baseline
only; future dense growth is reserved solely by dense control. Sparse promotion
uses its owned row/growth plan, so it needs no future dense-mask reservation.
DP-lane time is summed work across preparation lanes, not elapsed wall time;
`prepare_ns` is preparation wall time. Sparse capture's per-cell cost is
included in DP time; `sparse_capture_ns` is row initialization/merge time.

Query observations include attempts/successes, structural ancestor/edge visits,
seeded coordinates, actual reduced row/site cells, changed/unchanged masks,
baseline support/default reductions, edge delta reads and queue pops. Unchanged
masks count normalized propagation stops, including nodes with changed scalar
cost. Geometry/storage observations are current snapshots or aggregate maxima;
work counters are cumulative. Maintenance counters remain separate from
candidate-query work.

Normal cancellation is checked during topology/discovery, baseline tiles,
joined capture, ancestor closure, coordinate/row propagation and before
promotion stores. Paid partial metrics survive failure and worker join;
completed packet counts remain distinct from incomplete packet work. Native
checkpoint reports retain them on failure, and authored checkpoint failures
emit the same diagnostic row before returning their error. No winner,
completion or publication is inferred from a partial report.

Existing soft MS limits are packet/coordinator boundaries and may overrun in
preparation or an in-flight packet. This change does not silently replace that
policy with a hard deadline. Use the existing invocation cancellation token
for normal interruption; an externally killed process is not promised a
returned diagnostic suffix. Actual output publication still requires the
existing complete assignment/verification gate and source observations.

## Existing retained WALK caller boundaries

WALK.options.memory must equal its actual nonnull WALK.memory. The parallel
packet.scan.options is a different initialization template and keeps its memory
null for the private lane owners. Candidate P capacity stays independent of
counted-neighborhood CAP in the existing packet specialization.

Segmented calls preserve the continuation object, MAIN/source/id/seed and fixed
trajectory policies. Rearm WALK.status, packet.scan.status AND each public lane
status to pending, then refresh the logical TOTAL/UA from the known current
endpoint. Joined cleanup reconstructs private WORK objects but does not rearm
public descriptors; other metadata is overwritten after admission. Private
caches rebuild across calls; actual RNG, spending and known scores continue.

A zero private LANE SCORE limit is invalid_graph at entry. A positive admitted
limit that cannot later satisfy allocation is resource_limit with paid progress.
This is not a blanket error classification for every WALK or workspace budget.
