# Science384 finite Root intent

request-schema.json is the machine shape. All fields are explicit; none grants
a run by default. Required top-level keys are authorized_by,scope,phase,root,
exclusive_science_reservation,native_builds_drained,global_native_jobs_max,
window_authorized_by,window_decision,window_start_utc,window_seconds,source_first,
original_manifest,adapter,compile_record,link_record,parent,parent_payload,
qualified_predecessor,parent_handoff,parent_workflow,historical_accounting,
current_input_domain_metadata,scaffold_anchor_metadata,previous_stage,
expected_saved,expected_trial_ceiling,expected_query_current,workspace,persistence,
scaffold,query,intent,request,new_domain_authorized_by,new_domain_decision,
carry_spent_binding,experiment_budget,language_observation.

Scope is SCIENCE384_ROOTED_SPR. Phases scaffold/query/normal_restore use mode0/1/2.
The phase label scaffold now means the actual typed rooted-SPR operation. Root
authorization, explicit new UTC window, exclusive reservation/build drainage
and global native jobs1..4 are required. Output is a unique new directory.
Python assertions stay enabled and all u64 fields remain exact JSON/Python
integers, never rounded through JavaScript Number. No executable sample exists.

Pins have path/sha256 and optional bytes. Source-first is exactly the two-field
pin in pins.json; its body remains opaque. The public parent handoff/current
2334/anchor1167/history and qualification/workflow identities are fixed by the
schema. Rootqualification is hash-bound without guessing its private body
format. Only Root runtime opens the exact pinned prior scientific workflow to
bind public expected/logical/history and complete C351 cost. Its nested old
artifact pointers are not followed. Parent CP/PB initially equal the handoff;
later stages equal the previous qualified Science384 final CP/PB exactly.

expected_saved is W_limit,P_limit,W_spent,P_spent,TOTAL,UA,RNG,J,profile,revision,
query_ordinal,closed_words. Trial ceiling/currentness are separate guards.
Initial source facts are2T limits,W1912006069494/P360678708125,J178/cap8192,
RNG383038301/profile4/model5/currentquery1/closed5,TOTAL59863/UA2. These are
bindings, not fresh allowances. Current input2334 is separate from the original
1167 carving anchor. Historical node IDs have no current alias authority.

experiment_budget has authorized_by:Root, decision:
explicit_distinct_rooted_spr_experiment and four explicit numeric fields in
order W_limit,P_limit,W_spent,P_spent. Limits are positive and<=2T, with spent
strictly below each limit. No numeric default is supplied. The same block stays
fixed as provenance in later query/normal grants and is not reapplied then.
Mode0 requires new_domain_decision:explicit_rooted_spr_profile4 and
carry_spent_binding:distinct_experiment_budget_old_epoch_separate. Old saved
W/P/J/RNG/history remain separate once; Source8's continuing owner is never
refilled. Any Root nonzero initial fresh spent is declared budget state, not
automatically added to new physical spend or asserted newly executed work.

workspace keeps sixteen positive Root fields:
main_cap,aggregate,workers,controller,seed,working,score,merge,output,max_nodes,
max_edges,search_nodes,search_leaves,node_work,active_sites,tile_sites.
Workers1..4/aggregate<=48GiB/full33039-name fixed-tree extents/all14966 classes
and independent tile1..64 remain. Every old/source/fresh provider overlap must
fit the actual supplied caps. No resource fit is promised.

persistence is cp_work,cp_bytes,cp_record,export_work,export_bytes,export_record.
Each work is positive and<=600B, record<=bytes<=1GiB. Restore and local CP pay
actual fresh native DP under their owner P; public owned-fold PB export pays
separate external P. The first stage has old restore/old CP and fresh final CP
in different budget epochs, not one monotonic saved counter. Both are paid.

scaffold keeps twelve Root fields:
pilot_work,discovery_work,discovery_bytes,minimum_envelope_members,target_atoms,
max_atoms,max_neighborhoods,max_candidates,retain,new_seed,max_loci,new_J_cap.
Pilot is positive<=600B and fits the distinct fresh remaining W; metered
discovery shares it. Minimum is explicit1168..33038, target exact>=2 and fits
the actual proper envelope; max_atoms is caller uint64>=target, no fixed64/90
ceiling. Complete neighborhoods1..64, objectives1..1000000, retained1..8 and
loci1..16 remain independent limits. Root supplies fresh seed/J; requested
max_candidates fits the new declared J ceiling. All twelve fields are0 in
query/normal. Intent holds the exact sorted original1167 key, required_nodes:[],
and target/max atom provenance. No inherited protection or pruning appears.

language_observation has capture_work,capture_bytes,capture_cells,max_words,
normalize_work, all positive. Native capture_work is one aggregate per native
process cap<=600B, capture_bytes<=1GiB and capture_cells<=bytes/8. Preallocation
initializes the full cell capacity and charges that actual work. Every copied
cell, getter and name-order comparison is charged; captures share the cap.
Mode0 captures restored/old-preserved/final, other modes restored/final.
max_words bounds actual coherent derivations, not merely distinct retained
endpoints. normalize_work is a separate per-process host observation cap<=600B.
Visited cells/name bytes/canonical-key comparisons and copied key tokens are
counted; normalization start/finally receipts preserve actual prefix counters.
These are external observation W, never numerical J or a refill of owner W.
Actual provider and whole-process peaks/copies/CPU measurements remain visible.

The native callback sees the actual current owned builder synchronously and
uses inspect* only. Caller storage is preallocated before invocation. Only
scalars are copied; no source/error-message/view pointer escapes. No workspace
reentry, query/search/persistence, owner/source/provider mutation/control occurs
inside it. Every bound name is checked against the original-qualified PB names
and exact unsigned-byte lexical order, shorter prefix first. Noncanonical name
order is an honest unsupported lane; no guessed map or PB/native-node alias.

The independent normalizer accepts one mandatory proper port without selected
references. It validates complete member keys, partition-side disjoint unions,
every context's full binary geometry and unique indegree0 root, then combines
all coherent contexts and canonicalizes child commutation/exact duplicates.
Provenance and process-local numbering are not semantic word identity. Old and
new words are lifted through the actual fixed source tree into their common
clade. Exact equality or exact sublanguage skips reDFS. Actual admitted current-
bank choices permit a separately granted query; same count/revision is never
enough. Global-history novelty remains UNKNOWN in all cases.

Query has work,prefixes,sources,options,derivations,witnesses, positive only for
mode1 under the retained finite limits; all six are0 otherwise. The actual
restored static language must equal the previous qualified final one before
work is admitted. Query requires cold/noncurrent native query and exact admitted
choices. Actual complete materialized witness/whole score evidence remains;
strict whole-TOTAL adoption alone permits refresh, with UA separate. No gain or
refresh is manufactured. Unchanged/drop-only banks retain cold query=false and
do not fake an old query record. Two fresh normal processes may preserve that
state; actual-query evidence stays false and engineering completion partial.

Token order is384,mode; expected12; workspace16; persistence6; scaffold12;
experiment4; observation4; query6; count1167 and complete sorted anchor ranks.
Observation4 is capture_work,capture_bytes,capture_cells,max_words; host-only
normalize_work stays in the pinned grant. No trailing tokens or hidden defaults.

Rooted-SPR family/cut/pair counters establish actual complete all-pattern work.
All candidates include identities and charge J once; pair/descriptor/source/
expanded/observer diagnostics are nonadditive. Optional direct pair callback
is disabled. Partial cuts publish no new endpoints; scoped plateau never means
global or unrestricted biological SPR convergence. Published round/final remain
fresh positive-work; winner is mandatory only on strict adoption. No-adoption
winner is default/unavailable and exact actual whole structure remains source.

Every old/gain/final CP and both chained fresh normal processes require native
fresh source/reload Fitch, original MAT/reference/name/all-mask audit AND
SEPARATELY EXECUTED complete four-state verification. Full site4/reference
vectors and class mapping/weights remain; parser/static capture/Fitch are no
substitute. Owner/output/source/provider lifetime and actual descendant drains
stay required. Four reviewed host-control spans are byte-identical.

Historical receipt joins prior through-C350 floors + complete C351 once + zero
current C351 failure, yielding W5385806426710/P1725611724830 with five UNKNOWN
tails. These are floors, never exact totals or fresh owner spent. New qualified
old/fresh epoch costs and external observations/exports remain separate from
unqualified failed prefixes, joined externally once. Returned restore.extra_P
survives missing domain state. Terminal native0 accounting can be known after
an observer refusal only when both owner epochs and observation counters fully
returned; killed/crashed/deadline/missing suffix stays UNKNOWN without estimates,
free zero, reset, refill or automatic retry.
