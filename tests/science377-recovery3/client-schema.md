# Science377 recovery3 ORIGINAL native transport

This separate native source adds true mode3; it does not wrap or invoke the old
main. The original source/target/ELF remain unchanged. Mode3 restores an actual
large-owner checkpoint with its existing allowances, RNG, trials and complete
prepared/query histories, then executes exactly two remaining operations:
parent prepared publish, nested prepared publish. The already completed query
is never replayed. There is no fresh
initialization, deterministic topology reselection, refill or history reset.

CLI remains unchanged. Request version2 uses the 21-cell header below: the old
20 field positions remain, with `restore_P_prefix` appended immediately after
`operation_count` and before all operation rows. In mode3, W_spent/P_spent
and expected_TOTAL/UA describe Root's exact actual source checkpoint; Root also
declares its saved seed, cumulative limits and kernel policy for exact native
cross-checking. The initialization guard and import fields retain their transport
positions and validation but no PB import or initialization occurs. Restore
charges its actual fresh reload P once, through the normal persistence path.
Root supplies `restore_P_prefix=0`: this actual query checkpoint already embeds
all prior paid restore costs. The preserved accumulator path uses that value to
initialize the public restore's in/out extra-P accumulator. It must fit the
source's remaining P before the call. The returned accumulator must equal the
prior value plus this call's actual p.work, and installed P must equal literal
source-saved P plus that cumulative value. W remains unchanged. The source
checkpoint bytes and saved P are never rewritten or relabelled. Mode2 requires
prefix0 because its actual parent checkpoint already embeds prior paid costs.
Mode0 also requires prefix0. Recovery3 enforces prefix0 in all modes and never
re-adds a historical restore charge. Checkpoint calls always start with extra0.

The ordinary restore event's `extra_P` is cumulative. Additional `restore_costs`
telemetry, emitted even if restore fails, contains prior_extra,
current_call_work, cumulative_extra, source_saved_P, logical_paid_before_P,
logical_paid_after_P, installed_P, restore_okay and cost_accumulator_consistent.
The logical before value is savedP+prior_extra; only current_call_work is a new
physical debit. On failure the returned installed metric may be unavailable;
both the actual reported work and returned accumulator remain explicit.

After restore the client requires exactly two mandatory current public PLAN
ports. It identifies the parent by301..600 members and the nested part by151..300,
independently of current port ordinal. Immediately after each public inspect_port
call, `restored_port_observation` reports query_index/ordinal/parent/depth/leaves/
role without interpretation. Both complete member arrays must be sorted unique
ranks and nested must be a proper parent subset. Public parent, depth and ordinal
values supply no admission assumptions; parent/depth remain diagnostics only.
The parent must be proper in the full carrier.
They are stored in the declared selection provider. This passive inspection
must preserve all owner allowances and inventory/history. It emits two
`recovered_target_keys` rows containing target selector, current port, complete
members, hierarchy, revision, RNG and actual W/P; a metadata row explicitly
requires the host to compare them with the source archive's immutable epoch keys
and exact primary/protection metadata. No unavailable native metadata inspection
is invented. Every later prepared operation freshly resolves the stored exact
key against the current PLAN and acquires a fresh basis.

Mode3 then emits full patterns and state `restored-gate`, and waits on
`restored.ready`/`allow-restored`. Operations retain the existing finite request
transport and actual checkpoint gates. The two checkpoints are
`boundary-001.local` and `final.local`, with labels
`boundary-001` and `boundary-002`. Session indices are operation ordinals0
and1. `request` and `phase_complete` have protocol_version2
and recovery_version3;
completion has restored_continuation1, new_experiment0, restore_only0,
operations_executed2/prepared_sessions2/query_calls0/checkpoint_calls2.
Mode2 remains a zero-operation normal restore plus actual final checkpoint,
owned finish/reset/provider drain. Source-only mode0 retains its original
fresh-experiment transport but grants no recovery authority.

Root alone installs, builds and executes this source. No scientific values below
are defaults or runtime authorization. The old checkpoint/history remains
separate: start imports only its qualified full PB and declared paid W/P prefix.

CLI, exactly 11 arguments after the executable:

```text
adapter377 SOURCE OUTPUT_DIRECTORY REQUEST_TOKENS
  CONTROLLER_CAP DOMAIN_CAP OBSERVATIONS_CAP CONTEXT_CAP LOCAL_CAP SCRATCH_CAP PRIMARY_CAP ALTERNATE_CAP
```

SOURCE is the qualified PB in mode0 or an actual new large-profile checkpoint in
mode2/3. Tokens are unsigned decimal integers separated by whitespace; EOF must
follow the final declared row. The 21-cell header is exactly:

```text
2 mode W_limit P_limit W_spent P_spent seed max_loci kernel_work initialization_W_cap
import_P_cap checkpoint_P_cap clade_work_cap codec_cap graph_cap fold_cap selection_cap
expected_TOTAL expected_UA operation_count restore_P_prefix
```

Mode0 starts a fresh `rs_large_locus_policy` experiment. It requires carried
W471889541592/P598583853067, positive initialization guard and1..16 operations.
Mode2 restores an actual large checkpoint and has zero operations; W_spent and
P_spent describe that source checkpoint. Both cumulative limits are explicit,
at most2T. Kernel, import, checkpoint and clade-work caps are positive and at
most600b. The saved kernel is exactly `kernel_work`, full14966 classes/tile64.
The initialization guard is checked against actual postinitialize W minus the
carried W, before any prepared/query call. It does not narrow the saved policy
or promise a preinitialize stop. Root chooses every cap, seed and objective.

Each operation begins with kind0(prepared) or1(query). Prepared adds ten cells:

```text
publish target work neighborhoods spr retain starts advances publish_work fences
```

`publish` is0(discard) or1(publish); `target` is0(parent) or1(nested). Session
work is positive and at most the saved kernel and600b; neighborhoods1..512,
SPR0..128, retain1..16, starts1..8, advances1..512, publish_work1..session work,
fences0/1. Then exactly `starts` triples follow:

```text
kind seed depth
```

Kinds are CURRENT0(seed/depth0), INDEPENDENT4(depth0) and PERTURBED5(depth1..64).
Then exactly `advances` triples follow:

```text
start_index neighborhoods work
```

Every start has at least one row. Start indices are ordered, as the public API
advances only the current start and starts a later declaration on a later call;
round-robin switching is unavailable. Each quantum is1..512 neighborhoods with
positive WORK at most session WORK. Root supplies the complete finite schedule.
Completed starts skip unused rows; the first actual terminal WORK/trial/key
record stops the declared tail immediately. No extra quantum or retry is added.
Each nonterminal error-free advance must show public construction/start or
neighborhood progress. Without a recorded resource terminal, exhausting the
schedule requires every start to be finished at a public terminal stop1..5.
Native completed structural duplicates with zero seed evaluations also qualify;
all declarations must still be covered by the native completed-start count.
Otherwise `schedule_exhausted_incomplete` rejects, discards the working session,
and grants neither publication nor owned-finish success for that paid prefix.
Optional WORK1 refusal observations retain V2's cumulative acquisition-metric
correction and explicitly grant zero fence-order proof credit.

Query kind1 adds exactly `work prefixes`: positive WORK at most the saved kernel
and600b; prefixes1..100000. Actual query WORK is min(requested work, actual owner
remaining W), with a freshly acquired current query basis and a `query_admission`
record. A zero effective WORK rejects without a query. The final operation must
be a query or a prepared publish. A discard keeps all paid work/history and has
no checkpoint. Session identifiers equal operation indices, including query gaps.

The deterministic parent descends from the root through the larger binary child
(left on equal counts) until at most600 leaves, and must have301..600. The nested
part repeats that descent inside the parent until at most300, and must have
151..300. PLAN is exactly those two mandatory laminar parts, in parent/nested
order; PRIMARY is the parent and both exact clades are protected. Full source
load explicitly admits100000 nodes/200000 edges; the full binary source must
have66077 nodes and all33039 leaves/29903 sites/14966 weighted patterns. Exact
member keys survive as client metadata and are resolved uniquely against the
current public PLAN before every prepared session; historical port ordinals
never supply current authority.

Import follows CLOSED372's observed cost model: P entry1 per open/load/finalize/
fold-prepare/fresh-score phase, plus actual public fold preparation and fresh
score WORK. Deterministic source/selection visits debit W once. Native clade
repair uses its separately bounded/reported public meter. `initialize` reports
the native metric work separately; its before_W/before_P and W/P bind the native
call, with initialization_work_debit derived only from returned W minus before_W.
`input_cost_final.geometry_W` and `input_P` include their carried prefixes;
`new_geometry_W` and `new_input_P` report only this import's client costs.
Failure preserves every observed
paid prefix; absent authoritative returned allowances is explicitly unknown
initialization work. Old PLAN, trials, RNG/history, language and numerical state
receive no import credit. Input graph/fold/codec and selection providers are
explicit Root header caps; eight owner caps are CLI arguments. Inherited closed
checkpoint providers reserve writer1GiB/graph4GiB/fold4GiB/IO1GiB. Their cap sum,
all input caps and all owner caps must fit48GiB; this is a provider envelope,
not a promise about host/checker RSS or mapped file pages.

Initial telemetry includes `request`, import phases/score, `geometry`, two
`plan_port` rows, `protection`, `admission`, `initialize`, `initialization_guard`,
policy, complete before-history summaries, `patterns` and state
`initialized-gate`. It waits on `initialized.ready`/`allow-initialized` (or
`refuse-initialized`). Mode2 instead reports actual fresh native restore metrics,
policy/histories/patterns, state `restored-gate`, and waits on
`restored.ready`/`allow-restored`. Neither path creates a presearch checkpoint.

Each prepared operation emits `operation_request`, exact `target_binding` and
`target`, fresh-basis `prepared_request`, complete CLOSED376 operation/summary/
per-start rows, and state `after_prepared_session`. A query emits
`operation_request`, `query_admission`, the complete CLOSED375 query report and
state `after_query`. Every publication and query gets an actual native checkpoint
with distinct fresh source/reload scores and a host gate. `boundary_request`
binds operation index, checkpoint ordinal, actual file, label and usability.
Checkpoint ordinals count only checkpoints, starting1. Earlier files are
`boundary-NNN.local`; the final actual file is `final.local`. State and readiness
label are `boundary-NNN`, with `allow-boundary-NNN`/`refuse-boundary-NNN`. The
native `snapshot.file` is authoritative. Host may extract separately named PBs;
the native client invents no PB or qualification receipt. A failed retained
prefix can save `final.local` at an earlier ordinal and cannot run later rows.
Mode2 saves one actual `final.local` with the `boundary-001` gate.

After the final gate, the client inspects histories/state, finishes into an owned
fold, resets the domain, verifies the full observation universe, and reports
`retirement`. `phase_complete` has protocol_version2/campaign377/recovery_version3, actual counts of
operations/prepared/query/checkpoint calls, presearch_checkpoint_calls0 and
acquisition/refinement/fork calls0. Destruction reports all eight owner providers
and four input providers drained; `destroyed.result` and `providers_zero` remain
explicit. Root's host independently validates every actual boundary and performs
the required fresh whole qualification before releasing each publication/query.
