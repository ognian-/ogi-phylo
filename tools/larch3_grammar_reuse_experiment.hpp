#pragma once
#include "larch3_grammar_experiment.hpp"
#include <ogi_phylo/native_grammar_outside.hpp>
#include <ogi_phylo/native_grammar_profile_bank.hpp>

// Public executable contract for independent black-box tests:
// larch3-grammar-reuse-experiment SOURCE WITNESS REPORT [--output-prefix P]
// [--screen-only] [--expected-score N] [--scan-seconds N]. REPORT is exclusive
// JSONL. --producer three|four chooses the structural producer (default three).
// Three requires complete outside>=2 and at least4 changed distinct structural
// attachments. Four requires complete outside>=1 and at least1 true changed
// distinct attachment; neither gate reads a score. No qualifying port gives summary
// qualified=false,stop="no_qualifying_port", without pair comparisons/artifacts.
// Qualified complete execution emits two patch_comparison directions per bank
// proposal (complete,observations_preserved,productions_preserved), one complete
// equal profile_comparison, and comparison with repair_exact,
// outside_exact_for_accumulated_bank,equal and the compared numerical values.
// summary includes qualified,complete,stop,bank,patch_pairs_complete,
// profile_pairs_complete,root_comparisons,selected_context_verified,
// final_repair_exact. retirement includes execute_succeeded and enforced
// all_owned_roles_retired. Optional P.family.pb is the owned final grammar and
// P.context.pb a freshly assigned/independently verified whole Source-member
// tree. Exit0 includes honest caps/noqualifier;1 semantic/IO/ownership;2 CLI.
// --screen-mode materialize|preflight|paired controls structural screening
// (materialize is the initial default). --replay-port P:C restricts the
// catalogue to one actual proper Source port, preserving raw request order.
// Paired screening uses independent serial owners on the same raw prefix.
// screen_decision gives the full tuple, mode, complete decision and build flag.
// screen_arm gives attempts/decision/build/clone counts and complete phase cost;
// screen_mode_comparison gives complete/equal tuple+bank parity, and
// screen_source_comparison gives bidirectional final grammar equality.
// Unknown prefixes never grant complete parity. Qualification is unchanged.
// Explicit replay audits the raw structural prefix even when outside width or
// changed-count qualification fails; it does not authorize numerical queries
// or publication for an unqualified port. Decision/mode fields are strings:
// changed|represented|unsupported|unavailable and materialize|preflight.
// Four enumerates at most16 connected binary four-block skeletons per actual
// proper port, then all form0..14 for each (at most240 raw tuples). In four mode
// --geometry-limit bounds only catalogue ports; the raw cap is independently240.
// Four defaults to minimum16 leaves if --min-leaves is omitted; explicit4..128
// remains available for bounded generic use. The scientific trial explicitly
// selects16..128. Three retains default minimum4. The effective limits appear
// in reuse_policy. The catalogue is the first<=256 eligible ports in runtime
// parent/clade order. Four ranks larger
// leaf sets first, then pressure; three retains pressure first, then leaves.
// Both use ascending parent/clade/representative-root ties and screen at most4
// exact W matches. Every selected connector is an actual binary Source node;
// block order and fixed genome origins follow native_grammar_patch.hpp.
// Skeleton order: stored root alternatives, stored first root edge; balanced
// second root edges in the other group with second_edge>first_edge, then stored
// edges below the first connector. Forms ascend0..14 within each skeleton.
// Decisions/frozen recipes log producer,parent,clade,root,nested_edge,variant,
// second_nested_edge,topology; topology is the four-form ID. Patch/preflight
// rows log connector_count/block_count and connectorI_node/anchor/origin/reused
// (I0..2), blockI_parent/clade (I0..3) for checked structural receipts.
// response_novelty_initialization imports the union of ALL original port-child
// complete Base functions. response_novelty compares each complete pending
// function against that frozen union and the cumulative accepted union BEFORE
// this candidate: new_masks_vs_original/cumulative,
// cheaper_existing_masks_vs_original/cumulative,
// equal_represented_vs_original/cumulative, dominated_vs_original/cumulative.
// Dominated means strictly larger B for the identical full mask vector; hash
// matches always receive exact comparison. These are numerical row comparisons,
// without future-edit equivalence or guaranteed whole-score improvement.
// Counts require complete=true/counts_available=true; otherwise unknown=true.
// response_novelty_adoption updates the cumulative union only after actual
// Source/chart/bank adoption. Costs include work/copy_bytes/ns; adoption WORK
// is precharged at prepare. The 128MiB/1M-mask/200M-WORK lifetime diagnostic
// takes WORK from the SAME paired ledger, and an incomplete metric never gates
// selection, pricing, root repair or publication.
//
// Exact public JSONL field schema (all records use string "kind" as their tag):
// U below means a JSON integer emitted from uint64_t, B a JSON boolean, S a
// JSON string. UINT64_MAX is the numeric unavailable/unknown sentinel, including
// saturated copy counters; it is not a successful numerical result.
// reuse_policy effective selection fields:
//   S producer (three|four),screen_mode (materialize|preflight|paired),rank,
//     pressure;
//   U min_leaves,max_leaves,accepted_bank_cap,max_ports,catalogue_prefix,
//     raw_recipe_prefix_per_port,four_skeleton_cap,four_forms_per_skeleton,
//     minimum_outside_rows,minimum_changed_attachments,
//     screen_materialize_attempt_cap,screen_preflight_attempt_cap;
//   B screen_only,replay_port,score_based_selection,
//     external_input_membership_precheck_required;
//   U replay_parent,replay_clade only when replay_port=true.
// --bank maps to accepted_bank_cap; --geometry-limit maps to catalogue_prefix.
// Four raw_recipe_prefix_per_port=240 regardless of geometry-limit; three uses
// geometry-limit for both. Catalogue truncation is reported separately by B
// screen_summary.catalogue_prefix_capped and is not a global ranking claim.
// reuse_policy resource fields (all U): discovery_work,screen_work,pair_work,
//   screen_soft_ns,pair_soft_ns,chart_work_per_owner,cold_local_chart_work,
//   outside_work_per_port,outside_rows,outside_products,outside_context_edges,
//   profile_states,profile_products,profile_choices,reserved_bytes,expected_score,
//   response_novelty_work,response_novelty_unique_mask_cap,
//   response_novelty_owner_bytes; B response_novelty_selection_gate=false.
//
// frozen_recipe: U proposal (zero-based accepted-bank index),parent,clade,root,
//   nested_edge,variant,second_nested_edge,topology; S producer (three|four).
// Three uses variant0/1,second_nested_edge=UINT64_MAX,topology=0. Four uses
// variant=0 (unused),two actual selected edges,topology0..14. The proposal index
// links to patch_comparison,profile_comparison,query,regional_support,comparison,
// response_novelty and response_novelty_adoption records' U proposal, and to U
// patch.recipe when patch.phase is prepared|cold. Screening patch.recipe and
// screen_decision.raw_recipe instead index the raw stream within port_index;
// skipped represented/unsupported tuples need not occur in frozen_recipe.
// With --probe-context-prefixes, reuse_policy emits B probe_context_prefixes=true.
// query_prefix joins query on (proposal,regional_row). U requested_rows is 1 or
// 3; expected_rows is min(requested_rows, the retained outside row count).
// U rows_evaluated,work,ns describe the paid query. B attempted,available
// indicate whether it ran and covered the full nonempty expected prefix.
// U upper,outside_row are UINT64_MAX when unavailable. This is a minimum over
// the chosen coherent contexts. It is evidence of an attained completion,
// not a global lower bound or pruning authority. The first row is native
// owner order. Full outside preparation and full regional acquisition are
// shared with the separate complete query and its independent root check.
//
// budget: S role; U limit_bytes,current_bytes,peak_bytes,copy_bytes. The18 common
// roles also emit U scratch_peak_bytes. The21 roles are source,witness,baseline,
// base_chart,repair_chart,outside,candidate0,candidate1,query,metadata,
// witness_preparation,local_graph,local_chart,local_scratch,raw,assigned,
// verification,writer,patch_preparation,profile_bank,response_novelty.
// They are emitted after execution for every invocation that opened REPORT.
// retirement: B execute_succeeded,all_owned_roles_retired. Every budget's
// current_bytes must be0 on successful retirement; a nonretired owner fails the
// executable. Extra roles omit scratch_peak_bytes rather than inventing0.
//
// response_novelty_initialization:
//   B complete,unknown,selection_gate (false); S reason;
//   U original_children,imported_rows,original_union_rows,work,lifetime_work,
//     copy_bytes,ns,error. original_union_rows is authoritative only if complete.
// response_novelty:
//   U proposal,pending_rows,original_union_rows,cumulative_union_rows_before,
//     new_masks_vs_original,cheaper_existing_masks_vs_original,
//     equal_represented_vs_original,dominated_vs_original,
//     new_masks_vs_cumulative,cheaper_existing_masks_vs_cumulative,
//     equal_represented_vs_cumulative,dominated_vs_cumulative,
//     work,lifetime_work,copy_bytes,ns,error;
//   B complete,unknown,counts_available,selection_gate (false),
//     future_edit_equivalence_claim (false),adopted (false); S reason.
// For complete=true each four-category sum equals pending_rows. Unknown counts
// are zero placeholders with counts_available=false, not measured zero novelty.
// response_novelty_adoption:
//   U proposal,cumulative_union_rows,precharged_commit_work,copy_bytes,ns;
//   B complete,unknown,adopted (true),selection_gate (false).
// Full paired summary also emits B response_novelty_initialized and U
// response_novelty_measurements,response_novelty_unknown; these fields are absent
// from no-qualifier/screen-only summaries, which do not price pending functions.

// Trial-admission public contract: --admission legacy|structural|demand|paired
// (default legacy). New modes require --producer four; --bank defaults8/max8.
// The common port screen uses describe_trial only, not Source materialization;
// complete outside>=1 and at least1 supported changed description qualify it.
// Structural takes the first8 supported changed raw tuples. Demand reranks the
// remaining frozen prefix against CURRENT after each adoption, <=8 rounds:
// completed exact joined Q ascending then raw ordinal; Q<V strict first, then
// <=2 total exploratory Q>=V (including Q>V). No forced fill/synergy claim.
// Each serial arm has fresh Repair/outside/preparation/bank owners, identical
// finite caps and6.4B WORK/30s starting BEFORE RepairBase bootstrap. Selection
// caps1.2B WORK/10s accumulated selection time; chosen CURRENT refresh reserves
// 400M within that total, never refills it. Preparation attempts<=1936 cover
// 8*240 descriptions+8refresh+8build. All21 roles remain; copied complete trial
// functions use existing128MiB metadata, <=1M rows. Copy before build revokes
// lease, discard_trial, compare complete actual prepared+cold functions. Exact
// H transfers by full-function equality (no second H query); private exact
// Repair must equal min(V,Q) BEFORE prep/bank/CURRENT adoption. On cap retain old
// Source/V/support and keep rejected candidate alive until private chart dies.
// Baseline TREE support capture is common setup before outside binding, counted
// separately from proposal Source clones. Completed arms publish one verified
// retained best, even no gain. Prefix/WORK/deadline refusals remain explicit.
// Artifacts: PREFIX.structural.{family,context}.pb and
// PREFIX.demand.{family,context}.pb. Legacy --screen-mode remains unchanged.
// New JSONL schemas (U/B/S as above); legacy helper records inside arm_begin/end
// inherit that arm even when their historical fields omit an explicit arm.
// frozen_raw_recipe: U raw_recipe plus the complete frozen_recipe tuple.
// arm_begin: S arm(structural|demand); U baseline,source_nodes,source_edges.
// arm_end: S arm. admission_policy: S mode; U max_admissions,max_exploratory,
// max_rounds,raw_count,selection_work,selection_soft_ns,refresh_work,arm_work,
// arm_soft_ns,max_preparation_attempts,copy_max_rows,function_storage_limit_bytes;
// B trials_construct_source(false),inter_macro_synergy_claim(false).
// trial_description: S arm,stage(scan|refresh|structural),decision; U round,
// raw_recipe,work,copy_bytes,ns,error; B complete,source_constructed(false).
// trial_function: S arm,stage; U round,raw_recipe,rows,patterns,work,copy_bytes,ns;
// B complete,unknown,source_constructed(false).
// trial_value: S arm,stage; U round,raw_recipe,exact_value,attained_upper,queries,
// work,ns; B complete,exact,attained_upper_available,unknown. Unknown exact_value
// is UINT64_MAX; attained_upper remains a bound, never an exact selection value.
// admission_choice: S arm; U round,proposal,raw_recipe,current_before,
// ranked_exact_value; B strict,exploratory,ranking_complete_prefix,
// refresh_required(true),global_ranking_claim(false).
// preview_actual_comparison: S arm; U proposal,raw_recipe,rows,patterns,work,ns;
// B complete,equal,h_verified_by_full_function_equality(true),
// actual_h_requeried(false).
// admission_comparison: S arm; U proposal,raw_recipe,current_before,joined_exact,
// predicted_union,repaired_root,work,ns; B repair_exact,equal,
// private_chart_adopted,source_adopted(false).
// admission_commit: S arm; U proposal,raw_recipe,current_best,nodes,edges;
// B strict,exploratory,source_adopted(true).
// arm_summary: S arm,stop; U initial_value,retained_value,adoptions,
// strict_adoptions,exploratory_adoptions,descriptions,complete_trials,
// unknown_trials,prepared_build_calls,cold_build_calls,prepared_clone_outputs,
// cold_clone_outputs,selection_work,selection_ns,refresh_work,arm_work,ns;
// B complete,capped,deadline,retained_root_exact,staged_chart_matches_retained,
// publication_verified. admission_summary: U structural_clone_outputs,
// demand_clone_outputs,saved_clone_outputs; B demand_uses_fewer_clones.
// These are observed paired Source outputs, not hypothetical savings for every
// discarded description. All21 budget/retirement records are emitted ONCE
// globally after both arms/shared Source/Base retire, not inside arm markers.
// Novelty records retain their schema inside each arm and never gate admission.
// Existing --pair-work,--screen-work,--discovery-work,--chart-work,--local-work,
// --outside-work,--scan-seconds are accepted finite cap controls. Lowering a
// total never raises it to a stage cap. Within the SAME total, 200M publication
// WORK and the existing200M novelty allowance are reserved alongside refresh;
// unused reservations can pay final publication, never restart selection.
// admission_policy also emits U publication_work_reserve,novelty_work_reserve.
// trial_function.copy_bytes is caller-copy/growth delta; U bank_copy_bytes is
// the separate bank's per-call copy delta. trial_value also emits U lower_bound
// (0 while unknown),winning_regional_row,winning_outside_row. Final context
// verification checks literal TOTAL including actual UA, with no final UA0 gate.
// arm_profile_bank_final is a live lifetime snapshot before teardown, after
// discard_trial cleanup. S arm; B available,initialized,pending,trial,complete,
// trial_complete; U stop,error,work,copy_bytes,states,active_states,products,
// choices,attempts,adoptions,discards,imported_nodes,imported_rows,reused_nodes,
// composed_nodes,composition_rows,cached_families,family_hits,family_profile_rows,
// pending_rows,trial_rows,trial_attempts,trial_discards,trial_work,trial_states,
// trial_products,trial_choices,trial_composed_nodes,owner_current_bytes,
// owner_peak_bytes. A terminal bank cap remains unknown/resource-limited;
// another trial is refused without resetting/refilling or turning it fatal.
// Directed donor generation: --generation fixed|directed (default fixed).
// Directed requires --producer four and --admission demand|paired. Directed
// paired compares TWO demand policies, arms fixed_four_demand/directed_donors,
// not structural
// first8 versus demand. Fixed generation/default/all historical modes remain.
// Common port selection ranks geometry before Q and needs only an actual
// attached proper binary root plus complete outside; no changed four probe or
// nonempty frozen four bank is required. The fixed control may honestly be empty.
// reuse_policy.minimum_changed_attachments=0 reports that common qualification.
// Every CURRENT round enumerates<=32 attached binary roots ascending actualID;
// represented donor_join self-trials price each COMPLETE FULL-R function via H.
// An attached complete Q<V is an invariant failure, never a strict seed gain.
// Only complete/exact observed seeds enter the best<=4 by Q,actualID; unknown
// prefixes/truncation are explicit and imply no globally best seed claim.
// Their descendant-union yields<=256 complete proper donor families, deduped by
// exact child sets and ranked min(|D|,|R|-|D|) descending,parent/clade ascending;
// <=256 ordinal i<j exact disjoint covers of R generate donor_join requests.
// The best seed alone anchors every pair's actual metadata/genome; no salt.
// Pair Q ranks completion margin V-1-Q descending (equivalently Q ascending),
// then pair ordinal. Strict Q<V precedes<=2 TOTAL non-improving exploratory
// adoptions. Accepted request keys persist<=8, and represented requests skip.
// Root/pair regeneration and seed repricing happen after each actual adoption.
// All prior preview/refresh/full-function/H/root/commit/publication checks hold.
// Attempt cap=2336 (2320 descriptions/refresh/build +16 catalogue calls), all
// sharing the same lifetime WORK; no new roles/ceilings or budget refills.
// Artifacts: PREFIX.fixed_four_demand.{family,context}.pb and
// PREFIX.directed_donors.{family,context}.pb; fixed-generation paths unchanged.
// New schema: request tuples add U donor0_parent,donor0_clade,donor1_parent,
// donor1_clade; producer S donor_join identifies generated joins. Trial stages
// add S seed; raw_recipe there indexes roots, scan/refresh index that round's
// directed_request records. Those tuples grant no frame/adoption authority.
// generation_policy: S generation,control_arm,directed_arm; U root_cap,
// seed_beam,donor_family_cap,donor_pair_cap,description_attempt_cap,
// catalogue_call_cap,total_preparation_attempt_cap; B global_seed_claim(false).
// directed_catalogue: S arm,stage(roots|donors); U round,preparation_generation,
// preparation_revision,seeds,roots,visited_nodes,visited_groups,families,
// duplicate_hits,pairs,compatible_pairs,requests,work,copy_bytes,set_node_visits,
// set_ns,ns,error; B complete,unknown,family_truncated,request_truncated,
// source_constructed(false).
// directed_seed_value: S arm; U round,raw_recipe,root,current_before,exact_value;
// B complete,exact,unknown,represented,existing_root_invariant_ok.
// directed_seed_choice: S arm; U round,ordinal,root,exact_value,identity_anchor;
// B seed_prefix_complete,global_seed_claim(false).
// directed_request: S arm; U round,raw_recipe plus the full request tuple.
// directed_candidate: S arm,completion_margin(signed decimal or emptyunknown);
// U round,raw_recipe,current_before,exact_value; B complete,exact,unknown,
// strict_eligible,used_key_skip. Margin is exact only when complete=true.
// S decision adds used to changed|represented|unsupported|unavailable. A known
// represented/unsupported/used decision may have no numerical price: complete
// and exact are false, exact_value=UINT64_MAX, margin empty, unknown=false.
// directed_seed_value also carries its full self-request tuple. Donor fields
// are emitted only for donor_join requests; historical fixed tuples stay intact.
// generation_summary: U fixed_four_demand_clone_outputs,
// directed_donors_clone_outputs,saved_clone_outputs; B directed_uses_fewer_clones.
// Observed clone differences are not a compulsory win or a global search proof.
// Successful committed admissions still emit2 patch_comparison directions,
// 1 profile_comparison,1 preview_actual_comparison,1 admission_comparison and
// admission_commit. patch uses B complete, U recipe=nextacceptedproposalindex;
// refused attempts can stop before later tags. Build-call counters include
// attempted Native calls; clone counters count finalized nonempty Source
// outputs even if a later validation/completion flag is false.
// Productive multi-port screening: --port-selection first|productive defaults
// first; --port-probes N(1..32, default32) applies only to productive. Productive
// requires directed+four+demand|paired. Existing --screen-ports N<=4 caps NUMERIC
// promotions; first-mode semantics and defaults are unchanged. Geometry-first
// catalogue/ordering and exact W membership determine the matched-port prefix
// independently of Q. Per port ONE preparation owner runs a cheap HEURISTIC: roots<=32,
// first<=4 actualID seeds, first seed anchor, donor families/pairs<=256, preflight
// first<=32 pairs until a COMPLETE changed decision. No bank/outside or Source
// graph is created by this cheap gate. False positives/negatives relative to the
// true demand pool are possible; this is not a closure or optimality proof.
// Promote the first<=screen-ports positives, incrementing promotion BEFORE any
// outside/bank initialization, including capped/unavailable initialization.
// Regenerate the unchanged exact best4-Q seed donor pool and price new pairs'
// COMPLETE full-R functions/H. Supported changed + exact Q is eligible even if
// Q>=V. Select the lowest observed WHOLE joined Q, ties parent/clade/root IDs;
// never compare regional B or masks across ports. Unknown prefixes remain
// unresolved even when a complete observed value ranks. No candidate Source,
// cold chart or repair chart is constructed in the screen.
// Discovery100M and ONE persistent screen3.2B WORK/30s include all initialization,
// catalogues, preflight, numeric calls, copied profiles and refused prefixes.
// Attempt cap =34*port-probes +290*screen-ports (max2248); per-port max324.
// Bank per-port caps remain1M states/1M products/4M choices; aggregate caps are
// screen-ports times those values (max4M/4M/16M), and counters never refund on
// owner retirement. Terminal bank caps end that port; no same-port reset/refill.
// Existing21 roles are reused serially. Cheap+numeric share ONE preparation;
// all port owners retire before the next. Only port/request/scalar evidence is
// retained. Both arms reacquire the ONE chosen port with fresh Current owners;
// no screen leases/context ordinals grant adoption or rejection authority.
// None follows existing no-qualifier/no-output semantics. Interior-fragment
// fallback is NOT implemented or inferred from unknown/bounded negative data.
// New JSONL (types U/B/S as above): port_selection_policy S mode,prefilter_seeds,
// numeric_seeds; U port_probes,numeric_port_cap,cheap_pair_cap,root_cap,seed_cap,
// family_cap,pair_cap,screen_work,screen_soft_ns,aggregate_attempt_cap,
// aggregate_state_cap,aggregate_product_cap,aggregate_choice_cap;
// B heuristic_gate(true),global_closure_claim(false),source_constructed(false).
// port_probe_begin/end: U port_index,parent,clade. prefilter_description:
// U port_index,raw_recipe,work,copy_bytes,ns,error,rejection_code,rejection_offset;
// S decision,rejection_reason; B complete,unknown,source_constructed(false).
// productive_port_probe: U port_index,parent,clade,exact_Q,work,ns,attempts,
// states,products,choices; B structural_changed,promoted,exact_value_available,
// prefix_complete,unknown,source_constructed(false). exact_Q=UINT64_MAX if absent.
// productive_screen_summary: U matched_ports,promoted_ports,unknown_ports,
// attempts,states,products,choices; B selected,incomplete,global_closure_claim(false).
// selected_port adds U screen_exact_Q and B screen_evidence_not_authority(true).
// All inherited directed/trial numeric records between port_probe_begin/end
// use S arm="productive_screen", round=0. Seed raw_recipe indexes that port's
// numeric root catalogue (0..31); scan raw_recipe indexes regenerated numeric
// directed_request rows (0..255). Those namespaces do not identify cheap pairs.
// Cheap catalogues use kind=prefilter_catalogue with the directed_catalogue
// field types and stage=roots|donors. prefilter_description includes its full
// request tuple; its raw_recipe indexes the cheap donor catalogue (prefix<=32).
// No numeric trial tags appear for a nonpromoted port. Every PROMOTED port
// emits arm_profile_bank_final before port_probe_end; available=false is valid
// if outside/bank initialization refused. Snapshot and context rows are local
// to that probe, never reusable by the chosen arm.
// productive_port_probe, when emitted, is INSIDE its matching port_probe_begin
// and port_probe_end, after any bank-final snapshot and before port_probe_end.
// Fatal semantic/invariant failures may omit the result row; they do not move
// it outside the probe scope. Ordinary completed/capped probes emit the row.
// Existing port_match(catalogue,parent,clade,carrier,matched,work,error) remains
// explicit. Productive selected_port also gives parent,clade,source_root,
// witness_carrier,leaves and its exact screen value; it corresponds to a matched
// port_match and a productive_port_probe with exact_value_available=true.
// Complete bounded none gives summary.qualified=false,stop=no_qualifying_port
// and no outputs. Unknown/resource-limited none gives stop=screen_cap and no
// outputs. Incomplete screen status is preserved even if an exact observation
// permits choosing a port; it never becomes a global no-novelty proof.
// Such a chosen productive run exposes summary.screen_incomplete=true and
// complete=false even if its arm-level exactness/publication checks complete.
// Shared preparation / region-local union opt-ins (both default to legacy behavior):
// --preparation per-port|shared (default per-port). Shared requires productive;
// it owns ONE immutable-Base preparation across the entire SCREEN. All numeric
// bank/outside owners retire and preparation.discard revokes the trial before
// rebind_port; Current==Base, adoptions==0 and no pending/trial lease are checked.
// Initialization is invoked at most once, including failed initialization. No
// initialization reset/retry/refill is used after refusal. Rebind stages only a new actual port;
// failure preserves the old binding and its paid WORK/attempts/growth. Shared
// aggregate attempts=35*port-probes+290*screen-ports (max2280), including rebind;
// per-port mode retains34*probes+290*numericcap (max2248). ONE screen WORK/time
// ledger and all existing state/product/choice caps remain. The selected arm(s)
// always construct fresh private preparation owners; no screen lease is reused.
// --root-union refuse|local (default refuse). Local requires directed+four+
// demand|paired. It captures allow_region_local_union in every preparation and
// cold-build limit, including the paired fixed-four control. Non-donor requests
// remain unchanged; only the Core-approved already-attached exclusive regional
// DONOR_JOIN root may enlarge. Old alternatives/keys/genomes stay; intermediate
// or externally shared nodes are never completed. A captured flag is not proof
// of actual enlargement. Full enlarged-root functions are recomposed under the
// SAME bank lifetime caps; existing pending/composition counters report costs.
// Exact preview/actual full-function equality, H/private-root check and fresh
// owned publication remain mandatory; no new Source score/acceptance authority.
// New/additive JSONL (same U/B/S convention and21 global roles):
// reuse_policy and port_selection_policy add S preparation(per-port|shared),
// root_union(refuse|local), B allow_region_local_union. The latter reports the
// selected aggregate_attempt_cap formula. All patch/preflight/description rows
// add S root_action(unavailable|created|represented|family_union) and B
// connectorI_enlarged for each reported connectorI (0..2). Reused remains true
// for an enlarged existing root; represented can still have a new attachment.
// patch_preparation adds U generation,rebind_attempts,rebind_work,
// rebind_successes and B trial. New phases productive_rebind/productive_discard/
// productive_final/arm_final carry cumulative snapshots and work_delta for ONLY
// the just-debited call; final snapshots use work_delta0 (no second debit).
// screen_preparation_binding appears inside a port probe for initialize/rebind/
// discard: S phase,mode; U port_index,parent,clade,generation,revision_before,
// revision_after,work,work_delta,attempts,rebind_attempts,rebind_work,
// rebind_successes,copy_bytes; B complete,numeric_owners_retired,source_constructed(false).
// screen_preparation_final appears ONCE only in shared mode, after all probes
// and before the owner retires: U initialize_calls,generation,revision,work,
// initialization_work,attempts,adoptions,rebind_attempts,rebind_work,
// rebind_successes,copy_bytes,owner_current_bytes,owner_peak_bytes;
// B attempted,available,prepared,pending,trial. All counters are actual lifetime
// observations, including failed prefixes. UINT64_MAX copy_bytes remains unknown,
// not a refundable value. No new memory role, cross-port numerical plane or
// catalogue/seed closure claim is introduced.
// Placement and accounting clarification: productive_initialize (first shared
// probe only) or productive_rebind is INSIDE that probe, before its cheap
// catalogues/descriptions and before any numeric initialization. A promoted
// probe's arm_profile_bank_final appears while its bank is inspectable; then
// bank/outside/copied-function owners retire. Preparation.discard follows that
// retirement, emitting productive_discard + binding(discard), then the final
// per-probe preparation snapshot, productive_port_probe and port_probe_end.
// This explicit discard precedes every subsequent rebind; no pending/trial
// lease is allowed at the next binding. Uninitialized failed prefixes may emit
// only their known cumulative snapshot, without pretending to discard a ready
// owner. Failed first shared initialize stops the remaining screen immediately;
// no later port retries initialization or acquires fresh allowance.
// productive_port_probe.work is this probe's FULL screen-ledger delta (prep,
// outside, bank, copied functions, refused prefixes and any discard cost).
// Its attempts is the prep-attempt DELTA, including rebind, not the lifetime
// snapshot. patch_preparation, screen_preparation_binding and shared final
// counters are CUMULATIVE in one owner; work_delta alone is charged per call.
// For ordinary complete/capped probes, shared sum(probe.attempts) equals the
// final preparation attempts (fatal errors may omit a probe result). Per-probe
// WORK includes init/rebind exactly once, whereas final preparation.work covers
// only preparation work, not the independent outside/bank/copy operations.
// Final snapshots never debit again and occur before owner teardown. arm_final
// is an all-exit selected-arm scope footer: after arm_summary if emitted, before
// arm_end. A readable shared final snapshot (available=true) is not a readiness
// claim; prepared/pending/trial separately describe failed or idle prefixes.
// Donor-derived interior fragments / deterministic catalogue diversification:
// --donor-operator join|fragment (default join) and --donor-catalogue
// balanced|diverse (default balanced). Nondefault choices require directed+
// four+demand|paired. One operator/order is captured per invocation: cheap
// preflight and exact numeric catalogues BOTH regenerate that SAME policy,
// with their existing different seed heuristics (first actual IDs vs best Q).
// There is no automatic operator expansion or policy/RNG restart. The arms and
// output suffixes remain fixed_four_demand/directed_donors:
// the fixed-four control is unchanged; the directed arm uses the captured donor
// operator. Separate invocations compare fragment/diverse, join/diverse and
// legacy join/balanced without branching either arm or granting extra budgets.
// Fragment requests use three COMPLETE actual Current families A/B/C that are
// nonempty/pairwise disjoint and cover R. topology0/1/2 is ((A,B),C),((A,C),B),
// ((B,C),A); the two postorder joins BOTH use actual attached ROOT metadata,
// genome and Base origin. Sufficient canonical cells retain their FULL extras;
// every insufficient intermediate/root collision refuses, including when
// --root-union local remains captured. Captured local-union is not fragment
// enlargement authority; it is still passed consistently to prep/cold and
// applies only to Core-approved donor_join operations (including seed probes).
// Seed self-trials remain binary donor_join COMPLETE FULL-R functions even in
// fragment mode. No proper-subset/intermediate H is queried or compared.
// Balanced retains the existing global balance/ID order. Diverse changes the
// actual family retention AND emitted prefix to first distinct complete groups
// in deterministic seed-root BFS/stored-group/outgoing order; first duplicate
// child-set representative wins. This is a heuristic breadth prefix, not RNG,
// fairness, closure, or a best-possible family/proposal coverage claim.
// Both operators retain<=256families and configure max_requests256. Join emits
// <=256 pairs; fragment scans<=32640 i<j pairs and exact-checks k>j complements,
// using fingerprints ONLY as prefilters. Each retained output triple emits ALL3
// forms in order, request ceiling rounded down to a multiple3 (<=255). family/request/
// pair truncation are SEPARATE from COMPLETE finite-scan status; no output from
// a failed catalogue becomes authoritative. Cheap preflight still visits at
// most32 FORM requests; it may cut a form batch and remains a false-negative
// heuristic. Numeric selection prices every available retained form under the
// existing caps, then performs the same fresh CURRENT refresh, complete trial/
// actual/cold function equality, H transfer, private exact root and owned output.
// Existing work/time/state/product/choice/byte/attempt caps and21 roles do NOT
// increase: <=255fragment forms fits the old<=256description ceiling. Shared
// screening remains<=2280 attempts; directed arms remain<=2336. No cap refill.
// New/additive JSONL fields (U/B/S above): reuse_policy, port_selection_policy,
// generation_policy, directed_catalogue and prefilter_catalogue add S
// donor_operator(join|fragment),donor_catalogue(balanced|diverse).
// port_selection_policy/generation_policy add U donor_request_cap(256|255),
// fragment_pair_cap(0|32640),fragment_forms_per_triple(0|3). Historical pair_cap/
// donor_pair_cap remain the configured request ceiling256, NOT fragment pair
// scan counts; the new fields name the effective form/pair bounds explicitly.
// Catalogue rows add U fragment_triples,fingerprint_matches,exact_cover_checks
// and B pair_truncated, all actual Native counters/flags. fragment_triples counts
// ALL exact covers found in the configured pair scan, including output-omitted
// covers; compatible_pairs counts pairs with at least one exact triple. Filling
// the output ceiling sets request_truncated but DOES NOT stop the declared pair
// scan. pair_truncated means configured pair cap left unvisited pairs; work/
// memory/cancel failures instead return false/completefalse. These are not Source
// graphs, H/prices, or proof of complete unbounded coverage. The existing work/
// copy/counter fields include refused prefixes and all native catalogue costs.
// A request with S producer=donor_fragment adds U donor2_parent,donor2_clade to
// donor0/1 coordinates; its topology is0..2. donor_join seed/old requests retain
// exactly two donor coordinates. All identity/used-key/refresh/actual joins
// distinguish three coordinates AND binary form (inner unordered pair/outer
// family), so different fragment forms cannot alias a prior accepted key.
// Every regenerated request still joins by arm+round+raw_recipe; the SAME raw
// number in another round/pool is not identity. No new row/lease authority.
// Current continuation v1: --continuation off|current (default off). Current
// requires directed+four+demand+productive+shared and excludes screen-only.
// One arm current_mixed; outputs PREFIX.current_mixed.{family,context}.pb.
// Family is committed Current; context is retained BEST verified whole TREE.
// One WORK cap=checked(screen_work+pair_work), one soft horizon=checked(2*scan_ns)
// from entry. All assignment/verification cells, bootstrap/chart/copies,
// discovery, trials, builds, repair, failed prefixes and publication are paid.
// Input IO bytes are separate. Discovery shares one discovery_work subcap.
// Lifetime caps: <=port_probes<=32 matched probes, <=max_ports<=4 promotions,
// <=min(bank,max_ports) commits,2336 preparation operations,2 exploratory TOTAL;
// aggregate bank states/products=max_ports*1M,choices=max_ports*4M.
// Eager uses one numeric promotion per epoch; the opt-in pool below reserves
// a fresh selected promotion. Probe/WORK/state shares reserve remaining
// opportunities. Epoch order rotates the ranked Current port prefix and skips
// the immediately preceding numeric port while an alternative is available.
// Latest accepted attained TREE supplies geometry, even after worse enrichment;
// retained best support stays separate. This is bounded heuristic coverage.
// Mixed request prefix60 FOUR+100 JOIN+96 FRAGMENT (<=256); whole15-/3-form
// batches. Round-robin starts join,four,fragment or fragment,four,join according
// to donor_operator; every cheap gate considers all available operators before
// continuing one stream. Numeric seeds are unchanged exact full-R best4 Q/ID.
// Candidate rank is exact Q then mixed ordinal; max2 nonimproving TOTAL.
// Captured catalogue/union flags persist; fragments never gain union authority.
// Retained exact chart is immutable inside each epoch. Copy complete refreshed
// preview/actual/cold functions,H and actual support, then retire bank/outside
// BEFORE extend_source/solve. Hold prep pending,oldCurrent,candidate. Check root
// ==min(V,Q), then prep.adopt; no bank.accept_pending. Destroy prep before old
// Current. Adopted incomplete chart resets before candidate dies. Fresh owners
// bind exact Current observations/patterns; no row/context/Q lease crosses epochs.
// JSONL continuation_* records and exact field schemas are frozen separately in
// PUBLIC-CONTINUATION-v1.md. Existing numeric records join by enclosing epoch+
// port,round=epoch,arm=current_mixed,raw_recipe; request tuples include all3 donors
// and form. Global21 budget/retirement records remain unchanged. Defaults off
// preserve the qualified controller. No global exhaustion/forced gain claim.
// Scaling controls: --call-work and --publication-reserve-work default200M;
// --selection-work/--selection-seconds/--refresh-work retain fixed1.2B/10s/400M.
// Explicit Current phase ceilings are cumulative across epochs; omitted ones
// inherit the qualified global/epoch budget. All values positive finite; no new
// WORK, memory, pattern or leaf allowance is granted. See PUBLIC-STARTMAT-LIMITS.md.
// expected-score verifies input W exactly. Complete Source baseline V<=W is
// admitted; numerical support/predictions start at V, initial attained geometry
// stays W. Bootstrap span gain W-V is distinct from new_edit_gain V-final.
// --neutral-pooling eager|ports defaults eager and ports requires Current.
// Ports holds <=2 Current-bound owned recipe/scalar descriptors, drains the
// collection frames and reserves one of the SAME four promotions for fresh
// selected validation. A completed strict gain ends collection immediately.
// With <3 remaining promotions the eager path is used. No function/Source/owner
// loan survives collection; all quotas remain global. Additive pool records
// follow PUBLIC-POOL.md; event WORK/promotions and lifetime summary counters.
namespace grammar_reuse_experiment {
using namespace grammar_experiment;
enum class structural_screen_mode : uint8_t {materialize,preflight,paired};
enum class grammar_producer : uint8_t {three,four};
enum class admission_mode : uint8_t {legacy,structural,demand,paired};
enum class proposal_generation : uint8_t {fixed,directed};
enum class port_selection : uint8_t {first,productive};
enum class preparation_mode : uint8_t {per_port,shared};
enum class root_union_mode : uint8_t {refuse,local};
enum class donor_operator_mode : uint8_t {join,fragment};
enum class donor_catalogue_mode : uint8_t {balanced,diverse};
enum class continuation_mode : uint8_t {off,current};
enum class value_policy_mode : uint8_t {price,response};
enum class neutral_pooling_mode : uint8_t {eager,ports};
struct policy {
 options common{};
 uint64_t proposal_seed{},proposal_attempts{};
 uint64_t max_ports{4},screen_work{3200000000ULL},pair_work{6400000000ULL};
 uint64_t census_ports{};
 uint64_t call_work{200000000},publication_reserve_work{200000000},selection_work{1200000000},selection_ns{10000000000ULL},refresh_work{400000000};
 bool selection_work_explicit{},selection_time_explicit{},refresh_work_explicit{};
 bool screen_only{},replay_port{},probe_context_prefixes{};
 structural_screen_mode screen_mode{structural_screen_mode::materialize};
 grammar_producer producer{grammar_producer::three};
 admission_mode admission{admission_mode::legacy};
 proposal_generation generation{proposal_generation::fixed};
 port_selection ports{port_selection::first};uint64_t port_probes{32};
 preparation_mode preparation{preparation_mode::per_port};root_union_mode root_union{root_union_mode::refuse};
 donor_operator_mode donor_operator{donor_operator_mode::join};donor_catalogue_mode donor_catalogue{donor_catalogue_mode::balanced};
 continuation_mode continuation{continuation_mode::off};value_policy_mode value_policy{value_policy_mode::price};
 neutral_pooling_mode neutral_pooling{neutral_pooling_mode::eager};
 native_grammar_port replay{};
};
struct extra_roles {
 memory_budget preparation{256*mib},profiles{256*mib},novelty{128*mib};
 uint64_t reservation() const noexcept {return preparation.limit()+profiles.limit()+novelty.limit();}
 bool retired() const noexcept {return !preparation.current()&&!profiles.current()&&!novelty.current();}
 void report(report_file&) const noexcept;
};
struct port_plan {
 native_grammar_port port{};uint64_t root{},leaves{},pressure{},carrier{none},recipes{},raw_count{},skeletons{};
 bool skeleton_prefix_capped{};
 native_grammar_patch_request recipe[16]{},raw[256]{};
};
struct screen_result {
 port_plan selected{};uint64_t matched_ports{},examined_ports{},changed{},attempted{},discovery_work{},work{},ns{};
 uint64_t exact_screen_value{none};
 uint64_t census_complete{};
 bool census_catalogue_exhausted{};
 bool qualified{},capped{},deadline{},geometry_prefix_capped{};
};
struct productive_preparation {
 native_grammar_patch_preparation owner;native_grammar_patch_preparation_report report{};
 uint64_t initialize_calls{};bool attempted{},ready{},available{};
};
struct productive_screen_totals {uint64_t attempts{},states{},products{},choices{},promoted{},unknown_ports{};};
struct productive_port_result {
 native_grammar_patch_request request{};uint64_t value{none},work{},ns{},attempts{},states{},products{},choices{};
 bool structural_changed{},promoted{},exact{},prefix_complete{},unknown{};
};
bool probe_productive_port(const graph&,const dag_fitch_chart&,const buffer<dag_fitch_chart_pattern_descriptor>&,
 const port_plan&,uint64_t,const policy&,roles&,extra_roles&,ledger&,productive_screen_totals&,uint64_t,
 productive_port_result&,report_file&,error&,productive_preparation* shared=nullptr) noexcept;
bool setup_chart(const graph&,dag_fitch_chart&,memory_budget&,memory_budget&,const options&,dag_fitch_chart_metrics&,report_file&,const char*,error&) noexcept;
bool parse_cli(int,char**,policy&) noexcept;void usage_cli() noexcept;
const char* producer_name(grammar_producer) noexcept;
uint64_t minimum_changes(const policy&) noexcept;uint64_t minimum_outside_rows(const policy&) noexcept;
void request_fields(json_row&,const native_grammar_patch_request&) noexcept;
const char* admission_name(admission_mode) noexcept;
const char* preparation_name(preparation_mode) noexcept;const char* root_union_name(root_union_mode) noexcept;
const char* root_action_name(native_grammar_patch_root_action) noexcept;
const char* donor_operator_name(donor_operator_mode) noexcept;const char* donor_catalogue_name(donor_catalogue_mode) noexcept;
void preflight_fields(json_row&,const native_grammar_patch_preflight_report&) noexcept;
// New admission modes are implemented in the separate compiled caller unit.
bool execute_current(const graph&,const graph&,const policy&,roles&,extra_roles&,uint64_t,report_file&,error&) noexcept;
bool current_ports(const graph&,const graph&,const native_context_witness&,const dag_fitch_chart&,const policy&,roles&,ledger&,uint64_t,uint64_t,uint64_t,uint64_t,
 buffer<port_plan>&,uint64_t&,uint64_t&,uint64_t&,bool&,report_file&,error&) noexcept;
bool execute_admission(const graph&,const graph&,dag_fitch_chart&,const buffer<dag_fitch_chart_pattern_descriptor>&,
 const policy&,roles&,extra_roles&,uint64_t,report_file&,error&) noexcept;
void patch_event(report_file&,const char*,uint64_t,uint64_t,const native_grammar_patch_report&,uint64_t,const error&) noexcept;
void preparation_event(report_file&,const char*,uint64_t,const native_grammar_patch_preparation_report&,uint64_t) noexcept;
// Diagnostic full-mask/minB comparison only. Unknown/capped measurements do
// not gate selection or exact repair. Updates commit only after all adopters.
class response_novelty {
 struct row {uint64_t hash{},original{none},current{none};};
 struct change {uint64_t row{},baseline{};};
 struct counts {uint64_t new_masks{},cheaper{},represented{},dominated{};};
 memory_budget& memory_;const buffer<dag_fitch_chart_pattern_descriptor>& patterns_;ledger& work_;const policy& policy_;
 buffer<row> rows_;buffer<uint8_t> masks_,scratch_;buffer<change> pending_;
 uint64_t began_{},spent_{},original_rows_{},stage_rows_{},stage_bytes_{},pending_rows_{};bool available_{},staged_{};
 bool charge(uint64_t,error&) noexcept;
 bool read(const dag_fitch_chart*,const native_grammar_profile_bank*,uint64_t,uint64_t,error&) noexcept;
 bool locate(uint64_t&,uint64_t&,error&) noexcept;
 bool append(uint64_t,uint64_t&,error&) noexcept;
 bool initialize_impl(const graph&,const dag_fitch_chart&,native_grammar_port,uint64_t&,uint64_t&,error&) noexcept;
 bool prepare_impl(const native_grammar_profile_bank&,counts&,counts&,error&) noexcept;
 void discard() noexcept;
 public:
 static constexpr uint64_t max_work=200000000,max_rows=1000000;
 response_novelty(memory_budget&,const buffer<dag_fitch_chart_pattern_descriptor>&,ledger&,uint64_t,const policy&) noexcept;
 void initialize(const graph&,const dag_fitch_chart&,native_grammar_port,report_file&) noexcept;
 void prepare(const native_grammar_profile_bank&,uint64_t,report_file&) noexcept;
 void accept(uint64_t,report_file&) noexcept;
 bool known() const noexcept {return available_;}
};
bool screen(const graph&,const graph&,const dag_fitch_chart&,const policy&,roles&,extra_roles&,
 native_grammar_outside&,screen_result&,report_file&,error&,const buffer<dag_fitch_chart_pattern_descriptor>* patterns=nullptr) noexcept;
struct cold_local {
 graph local;buffer<uint64_t> nodes,edges,active,terminals;buffer<uint8_t> masks;
 dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};uint64_t root{none};
 cold_local(roles& r) noexcept:nodes{r.local_graph},edges{r.local_graph},active{r.local_scratch},terminals{r.local_scratch},masks{r.local_scratch}{}
};
bool prepare_cold_local(const graph&,uint64_t,uint64_t,const buffer<dag_fitch_chart_pattern_descriptor>&,
 const policy&,roles&,ledger&,cold_local&,report_file&,error&) noexcept;
bool compare_profiles(const cold_local&,const native_grammar_profile_bank&,uint64_t,uint64_t,
 const buffer<dag_fitch_chart_pattern_descriptor>&,uint64_t,const policy&,ledger&,report_file&,error&) noexcept;
bool compare_patch_graphs(const graph&,uint64_t,const graph&,uint64_t,uint64_t,roles&,ledger&,report_file&,error&,uint64_t max_call_work=200000000) noexcept;
} // namespace grammar_reuse_experiment
