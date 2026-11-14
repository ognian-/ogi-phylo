# RS ordinary enrichment of two proper parts

C353/App385 development API contract. Qualification and measured results belong
in the shared campaign account and actual ledger. This contract alone grants no
runtime, scientific or completion credit and no new input/part/budget window.

## Entry points

Include `ogi_phylo/rs_local_ordinary_enrichment.hpp`. Native:

```
bool rs_local_domain::enrich_ordinary_part(rs_local_query_basis,
    const graph& matching_whole_ordinary, uint64_t port,
    rs_local_enrichment_limits, rs_local_enrichment_metrics&, error&,
    ogi::stop_token = {}) noexcept;
bool rs_local_domain::inspect_enrichment(rs_local_enrichment_summary&, error&) const noexcept;
```

Take a fresh `query_basis` before each call. The owner must contain exactly TWO
proper, disjoint, mandatory PLAN ports; primary must equal one of them. `port`
is the CURRENT PLAN ordinal 0 or 1, not a source/native/form ID. Both PLAN clades,
primary, and every genuine protected member set must bind to current complete
clades. Required providers are the owner's existing eight distinct roles; CONTEXT
and LOCAL_OWNER must be empty/exclusive, and immutable language sources may not
borrow either role or SCRATCH. The explicit graph's provider differs from all
eight roles. All inputs/providers stay alive and immutable for the synchronous
call; no reentry/concurrent mutation is supported.

The explicit whole graph must be a noncondensed fixed binary tree with one
reference UA and concrete ordinary terminal states. Its full names, reference
identity/states, EVERY original per-site leaf mask, and normalized whole topology
must match the current RS carrier. Exact full names bind original RS logical
ranks; native IDs never alias those ranks. A retained single sample and a
compatibility sample must spell the same full name. Ambiguous original RS leaf
masks, graph/DAG/polytomy mismatch, condensed names, anchored WORK or different
observations are refused, never combed or concretized. Internal ordinary Fitch
masks retain all states1..15. The current RS carrier's original observation and
normalization/provenance backing is preserved; the temporary ordinary
observation owner never replaces it.

Workspace (report definitions in `ogi_phylo/larch3_rs_refinement.hpp`):

```
bool workspace::enrich_rs_local_domain(rs_local_domain_handle, object_handle graph,
    uint64_t expected_revision, uint64_t port, rs_local_enrichment_limits,
    resident_rs_local_enrichment_report&, error&, ogi::stop_token = {}) noexcept;
bool workspace::inspect_rs_local_enrichment(rs_local_domain_handle,
    rs_local_enrichment_summary&, error&) const noexcept;
```

The workspace validates real owned-domain and graph generations/currentness,
clamps numerical settings to its held options, then invokes the same native
method. The actual owned language can be inspected through the existing
read-only language-view callback/port APIs, not `common.builder` provenance.

Authored, decoupled syntax/semantics/native-handler route:

```
rs_local_domain_enrich(NAME,SOURCE,REV,PORT,RADIUS,CAP,NEUTRAL,IMPROVING,WORK);
rs_local_domain_enrich_status(NAME);
```

SOURCE is an ordinary resident graph. REV>0, PORT0..1, RADIUS/CAP>0,
NEUTRAL/IMPROVING0..128 with positive sum<=128, WORK1..600000000000. WORK also
sets the ordinary one-preparation node/site ceiling before workspace clamping.
The authored route uses the public cumulative defaults below. It prints history
and call diagnostics even when a later operation fails.

## Search, union and ownership

The entire ordinary MAIN supplies an exact sparse baseline/outside context.
Lateral pairs are filtered to the selected part and all genuine protections
before trials. CAP counts filtered emitted pairs, including any native-invalid
pair, not filtered-away whole-tree pairs. Every valid pair is scored on one
baseline. Capture runs WHILE THE TRIAL IS PENDING and owns a canonical compact
original-rank topology key before unconditional rollback. The part-root can be
suppressed/replaced; capture locates its correct pending root. No proposal copies
a whole fold. Separate neutral and strictly improving quotas retain the best
distinct keys by `(TOTAL, native_src, native_dst)`; identical keys deduplicate,
equal scores or equal response rows do not. Every scan is a fresh finite
neighborhood; there is no numerical scan cursor/checkpoint or random refill.

Captured keys receive exact full weighted-class four-state F/G contextual
admission scores, which must equal their ordinary TOTAL. Existing
splice/project/merge preserves the old TWO-part language and rejects outside or
other-part changes. The complete union and compiled language remain private
until a final cancellation/current-owner boundary. Allocation, capture,
conditional score, compile or cancellation failure publishes no language change;
paid work/objectives/captured-prefix counts survive in the owner summary.

`true` means the complete captured prefix was admitted, or completed without an
addition. It does not assert a full neighborhood or plateau. A pair-cap prefix
may be successfully admitted with `stop=incomplete`; narrowing by remaining
ordinary-objective allowance uses `objective_limit`. `published` means actual
new structural choices. `no_addition` is distinct from a cap/budget/cancel stop.
`captured` is the final private bank size (also counted on failure), not all
replacement copies or current grammar inventory. `admitted/new_contexts` count
only published union. Replaced/private banks and displaced language/model
storage retire before post-call CURRENT observations. No ordinary input borrow
escapes, so it may retire after the call.

Use repeated calls for BOTH parts, inspect exact choices, then the existing
`query_and_adopt`/workspace/authored query route. Enrichment never adopts a whole
tree. Only a coherent freshly verified strict TOTAL reduction may adopt; its
existing rebase/refresh preserves old alternatives. Adoption makes an older
ordinary graph stale. Supply an explicitly refreshed matching whole graph for
later enrichment. There is no implicit fold-to-ordinary conversion.

## Finite history and accounting

Defaults: max_rounds16, max_objectives100000, max_cells1000000000000,
max_retained128; per call radius2/CAP1000/neutral4/improving4. Native callers may
supply explicit finite policies. First admitted policy binds the owner; later
calls take componentwise minima, and normal restore retains them. Quotas must
fit remaining cumulative captured retention. Existing language option/product,
provider memory, W/P/J, class/tile and operation ceilings still apply first.
No field widens an existing RS allowance.

`ordinary_objectives = index.serial_baseline_objective +
index.sparse_trial_objectives`, including a reduction whose later capture,
index-publication or final cancellation gate fails. `baseline_scored` and
`scored_pairs` retain their older successful-return/receipt meanings. The two
new counters are diagnostic completion boundaries, not cache or score authority.
`ordinary_cells` is
the actual sum of baseline/query node-site and edge-site cells, including failed
numerical prefixes. It is a soft stop at complete candidate boundaries: one
query can cross the held cumulative cell bound, then later calls refuse.
`max_node_site_work` independently bounds each ordinary preparation. Native
reports retain full sparse index and topology/physical copy/time observations.
Policies must leave checked-u64 counter headroom for a conservative32 times the
per-preparation node/site ceiling beyond the soft cumulative cell bound; refusal
occurs before admission, without granting work or changing the requested cap.

`context_objectives` counts complete part/context weighted reductions, including
the identity reduction completed during context construction and every captured
endpoint admission reduction, even if a later store fails. These are conditional
checks in the selected part's whole-carrier context, not materialized whole
receipts. Ordinary and conditional checks add ZERO RS joint J. Mature
`rs_tree::initialize` rebuilds observations/classes and does NOT call the separate
`rs_tree::score`. Existing query/adoption trial and verification semantics are
unchanged. RS preparation/structural/control work debits the SAME owner's W;
nineteen terminal summary cells remain reserved through every admitted attempt.
Ordinary physical cells/objectives have their separately held cumulative limits.

Summary fields persist attempts/finished/failures, W, ordinary objectives/cells,
context objectives, captured/admitted/new contexts, last part, input/result
revisions and stop. Refusals before admission preserve the owner history;
failures after admission consume one round and retain paid prefixes. Stops
distinguish complete, no_addition, round_limit, objective_limit, work_limit,
retention_limit, incomplete, cancelled and invalid. A stale basis is refused
before work. Call `copy_bytes` observes all eight actual provider deltas; the
legacy `domain.copy_bytes` is not a complete refinement/enrichment aggregate.

Normal owned-domain archive outer framing remains v3. New enrichment uses
refinement subpayload v5 (ordinary) or v6 (continued-large), with a fixed19-cell
extension. Old v1–4 payloads remain readable and their wire layout is unchanged;
mixed profile tags or hidden unbound history are rejected. No ordinary WORK,
query cache, callback or numerical cursor is serialized. Actual grammar,
original observation identity, existing W/P/J/RNG and new enrichment history
survive normal restore. No restore grants a new round/objective/cell/retention
allowance.

## Remaining qualification and honest costs

Root must compile and independently exercise two-part growth, repeated calls,
neutral equal-row topology diversity, full four-state context, protected seams,
name/mask/topology/currentness refusals, atomic failed admission, exact old-choice
preservation through query/adopt/refresh and normal restore, and actual paid
cancellation/budget prefixes. No biological gain is forced.

The compatibility pass is intentionally full-observation validation; it can be
O(leaves*sites) and uses a temporary mature RS observation owner. Preparation
retains one whole ordinary sparse index per call; admission is O(part*classes)
per bounded retained endpoint. These are real costs, not cross-call warm reuse
or matOptimize parity. Existing dependency-internal observation preparation has
synchronous cancellation latency until it returns; its actual work prefix is
retained. No performance or runtime qualification is claimed by Source.
