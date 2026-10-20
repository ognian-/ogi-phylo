// Campaign43 API-only point/stream final Fitch comparison, not independent large biology.
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/scored_spr.hpp>
#include "larch3_science_fixture.hpp"
using namespace ogi_phylo;
namespace {
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
struct configuration {const char* input{};const char* prefix{};storage_backend storage{storage_backend::chain};uint32_t workers{};fitch_genome_access access{fitch_genome_access::point};};
bool parse(int argc,char** argv,configuration& c){bool storage{},policy{};
  for(int i=1;i<argc;++i){const auto* key=argv[i];if(++i==argc)return false;const auto* v=argv[i];
    if(!strcmp(key,"--input")){if(c.input)return false;c.input=v;}else if(!strcmp(key,"--export-prefix")){if(c.prefix)return false;c.prefix=v;}
    else if(!strcmp(key,"--workers")){if(c.workers)return false;if(!strcmp(v,"1"))c.workers=1;else if(!strcmp(v,"4"))c.workers=4;else return false;}
    else if(!strcmp(key,"--fitch-genome-access")){if(policy)return false;policy=true;if(!strcmp(v,"point"))c.access=fitch_genome_access::point;else if(!strcmp(v,"stream"))c.access=fitch_genome_access::stream;else return false;}
    else if(!strcmp(key,"--storage")){if(storage)return false;storage=true;if(!strcmp(v,"chain"))c.storage=storage_backend::chain;else if(!strcmp(v,"cdra"))c.storage=storage_backend::cdra;else return false;}
    else return false;
  }return c.input&&c.prefix&&c.workers&&storage&&policy;
}
void number(const char* key,uint64_t n){printf("%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t n){printf("%s_seconds\t%.9f\n",key,double(n)/1e9);}
void value(const char* key,const char* v){printf("%s\t%s\n",key,v);}
FILE* create(const configuration& c,const char* suffix,error& err){char name[8192]{};const auto n=snprintf(name,sizeof(name),"%s.%s",c.prefix,suffix);
  if(n<0||size_t(n)>=sizeof(name)){fail(err,errc::resource_limit,0,"SPR observation path exceeds buffer");return nullptr;}
  auto* f=fopen(name,"wx");if(!f)fail(err,errc::io,0,"cannot exclusively create SPR observation");return f;
}
constexpr const char* summary_fields[]{"seed","start","trials","count","published","reserved_bytes","cancelled","runtime_workers_requested","runtime_workers_prepared","runtime_queue_bytes","runtime_stack_bytes","runtime_frame_bytes","runtime_scope_bytes","runtime_control_bytes","runtime_aggregate_reserved_bytes","runtime_owned_live_bytes","runtime_owned_peak_upper_bound_bytes","runtime_allocations","runtime_tracked_copy_bytes","runtime_planned_bytes","runtime_reserved_bytes","runtime_metadata_bytes","runtime_index_bytes","runtime_virtual_bytes","runtime_prepare_ns","search_started","search_workers_requested","search_workers_used","search_submitted","search_succeeded","search_failed","search_cancelled","search_reserved_bytes","search_ns","publication_started","publication_workers_requested","publication_workers_used","publication_submitted","publication_succeeded","publication_failed","publication_cancelled","publication_reserved_bytes","publication_ns","prepare_ns","total_ns","controller_limit_bytes","controller_current_bytes","controller_peak_bytes","controller_scratch_peak_bytes","controller_allocations","controller_tracked_copy_bytes"};
constexpr const char* job_fields[]{"initialized","status","search_status","publication_status","problem","problem_offset","initial_score","initial_ua_score","final_score","final_ua_score","initial_rng_state","final_rng_state","initial_node_slots","initial_edge_slots","completed_trials","accepted","ties","worse","query_count","exhausted","initial_nodes","initial_edges","initial_leaves","initial_active_sites","initial_tiles","initial_dp_passes","initial_node_site_cells","initial_edge_site_cells","initial_leaf_lookups","initial_leaf_point_lookups","initial_leaf_cursor_initializations","initial_leaf_cursor_advances","initial_leaf_cursor_entries","initial_workspace_bytes","initial_query_node_slots","initial_query_edge_slots","initial_leaf_cursor_record_bytes","initial_leaf_cursor_capacity","initial_leaf_cursor_workspace_bytes","initial_genome_branch_visits","initial_genome_leaf_visits","initial_genome_shared_subtrees_skipped","initial_genome_shared_entries_skipped","initial_leaf_projection_branch_visits","initial_leaf_projection_leaf_visits","initial_leaf_projection_shared_subtrees_skipped","initial_leaf_projection_shared_entries_skipped","working_attempted","working_applied","working_rejected","working_budget_failures","working_local_checks","working_ancestor_steps","working_live_nodes","working_live_edges","working_node_slots","working_edge_slots","working_planned_additional_node_slots","working_inventory_growths","working_inventory_copied_bytes","working_trial_started","working_trial_committed","working_trial_rolled_back","working_planned_bytes","working_reserved_bytes","working_metadata_bytes","working_virtual_bytes","working_index_bytes","compact_nodes","compact_edges","compact_mutations","compact_remap_bytes","compact_payload_copied_bytes","compact_count_edges","compact_write_edges","compact_ns","compact_strings","compact_samples","compact_annotations","compact_count_branch_visits","compact_count_leaf_visits","compact_count_shared_subtrees_skipped","compact_count_shared_entries_skipped","compact_write_branch_visits","compact_write_leaf_visits","compact_write_shared_subtrees_skipped","compact_write_shared_entries_skipped","assigned_nodes","assigned_edges","assigned_leaves","assigned_active_sites","publication_source_score","publication_source_ua_score","assigned_score","assigned_ua_score","assigned_mutations","assigned_alleles","assigned_tiles","assigned_dp_passes","assigned_node_site_cells","assigned_edge_site_cells","assigned_leaf_lookups","assigned_workspace_bytes","assigned_payload_copied_bytes","assigned_ns","assigned_genome_branch_visits","assigned_genome_leaf_visits","assigned_genome_shared_subtrees_skipped","assigned_genome_shared_entries_skipped","validation_nodes","validation_edges","validation_leaves","validation_active_sites","validation_score","validation_ua_score","validation_node_site_cells","validation_edge_site_cells","validation_ns","validation_tiles","validation_workspace_bytes","validation_genome_branch_visits","validation_genome_leaf_visits","validation_genome_shared_subtrees_skipped","validation_genome_shared_entries_skipped","working_limit_bytes","working_current_bytes","working_peak_bytes","working_scratch_peak_bytes","working_allocations","working_tracked_copy_bytes","output_limit_bytes","output_current_bytes","output_peak_bytes","output_scratch_peak_bytes","output_allocations","output_tracked_copy_bytes","prepare_ns","search_ns","publication_ns","assigned_leaf_projection_cells","assigned_leaf_projection_point_lookups","assigned_leaf_projection_cursor_initializations","assigned_leaf_projection_cursor_advances","assigned_leaf_projection_cursor_entries","assigned_leaf_projection_cursor_record_bytes","assigned_leaf_projection_cursor_capacity","assigned_leaf_projection_cursor_workspace_bytes","assigned_leaf_projection_genome_branch_visits","assigned_leaf_projection_genome_leaf_visits","assigned_leaf_projection_genome_shared_subtrees_skipped","assigned_leaf_projection_genome_shared_entries_skipped","validation_leaf_projection_cells","validation_leaf_projection_point_lookups","validation_leaf_projection_cursor_initializations","validation_leaf_projection_cursor_advances","validation_leaf_projection_cursor_entries","validation_leaf_projection_cursor_record_bytes","validation_leaf_projection_cursor_capacity","validation_leaf_projection_cursor_workspace_bytes","validation_leaf_projection_genome_branch_visits","validation_leaf_projection_genome_leaf_visits","validation_leaf_projection_genome_shared_subtrees_skipped","validation_leaf_projection_genome_shared_entries_skipped","validation_candidate_projection_cells","validation_candidate_projection_point_lookups","validation_candidate_projection_cursor_initializations","validation_candidate_projection_cursor_advances","validation_candidate_projection_cursor_entries","validation_candidate_projection_cursor_record_bytes","validation_candidate_projection_cursor_capacity","validation_candidate_projection_cursor_workspace_bytes","validation_candidate_projection_genome_branch_visits","validation_candidate_projection_genome_leaf_visits","validation_candidate_projection_genome_shared_subtrees_skipped","validation_candidate_projection_genome_shared_entries_skipped","output_genome_entries"};
constexpr const char* trial_fields[]{"state_before","state_after","attempts","invalid_proposals","incumbent_score","incumbent_ua_score","candidate_score","candidate_ua_score","accepted","src","dst","old_parent","old_destination_parent","new_parent","bridge_child","removed_count","new_count","suppressed","removed_edge0","removed_edge1","removed_edge2","removed_edge3","new_edge0","new_edge1","new_edge2","new_edge3","node_slots","edge_slots","candidate_nodes","candidate_edges","retained_nodes","retained_edges","query_score","query_ua_score","query_nodes","query_edges","query_leaves","query_active_sites","query_tiles","query_dp_passes","query_node_site_cells","query_edge_site_cells","query_leaf_lookups","query_leaf_point_lookups","query_leaf_cursor_initializations","query_leaf_cursor_advances","query_leaf_cursor_entries","query_workspace_bytes","query_node_slots","query_edge_slots","query_leaf_cursor_record_bytes","query_leaf_cursor_capacity","query_leaf_cursor_workspace_bytes","query_genome_branch_visits","query_genome_leaf_visits","query_genome_shared_subtrees_skipped","query_genome_shared_entries_skipped","query_leaf_projection_branch_visits","query_leaf_projection_leaf_visits","query_leaf_projection_shared_subtrees_skipped","query_leaf_projection_shared_entries_skipped","proposal_ns","decision_ns","query_ns","query_allocations","query_tracked_copy_bytes"};

struct job_record {uint64_t id{},source_slot{},source_generation{},slot{},generation{},values[sizeof(job_fields)/sizeof(*job_fields)]{};
 void set(const char* key,uint64_t v){for(size_t i=0;i<sizeof(job_fields)/sizeof(*job_fields);++i)if(!strcmp(key,job_fields[i])){values[i]=v;return;}}
 uint64_t get(const char* key)const{for(size_t i=0;i<sizeof(job_fields)/sizeof(*job_fields);++i)if(!strcmp(key,job_fields[i]))return values[i];return none;}};
struct trial_record {uint64_t id{},trial{},values[sizeof(trial_fields)/sizeof(*trial_fields)]{};
 uint64_t get(const char* key)const{for(size_t i=0;i<sizeof(trial_fields)/sizeof(*trial_fields);++i)if(!strcmp(key,trial_fields[i]))return values[i];return none;}};
struct response {uint64_t values[sizeof(summary_fields)/sizeof(*summary_fields)]{};job_record jobs[4]{};trial_record trials[4]{};
 uint64_t get(const char* key)const{for(size_t i=0;i<sizeof(summary_fields)/sizeof(*summary_fields);++i)if(!strcmp(key,summary_fields[i]))return values[i];return none;}};
bool read_reference(const char* path,graph& out,const load_options& o,error& err){input_source input{};
 return input.open(path,{},*o.memory,err)&&load_native(input.view(),o,out,err)&&finalize_graph(out,o,err);}
bool same_budget(const job_record& j,const memory_budget& b,const char* prefix){char key[128]{};
 auto equal=[&](const char* suffix,uint64_t value){snprintf(key,sizeof(key),"%s_%s",prefix,suffix);return j.get(key)==value;};
 return equal("limit_bytes",b.limit())&&equal("current_bytes",b.current())&&equal("peak_bytes",b.peak())&&
 equal("scratch_peak_bytes",b.scratch_peak())&&equal("allocations",b.allocation_count())&&equal("tracked_copy_bytes",b.tracked_copy_bytes());}

void normalize(const larch3::resident_spr_report& report,const larch3::object_handle (&outputs)[4],response& out){
 const auto& runtime=report.runtime;const auto& search=report.search;const auto& publication=report.publication;const auto& control=report.controller;
 const uint64_t summary[]{report.seed,report.start,report.trials,report.count,report.published,report.reserved_bytes,report.cancelled,runtime.workers_requested,runtime.workers_used,runtime.queue_bytes,runtime.stack_bytes,runtime.frame_bytes,runtime.scope_bytes,runtime.control_bytes,runtime.aggregate_reserved_bytes,runtime.owned_live_bytes,runtime.owned_peak_upper_bound_bytes,runtime.allocation_count,runtime.tracked_copy_bytes,runtime.planned_bytes,runtime.reserved_bytes,runtime.metadata_bytes,runtime.index_bytes,runtime.virtual_bytes,runtime.prepare_ns,search.started,search.workers_requested,search.workers_used,search.submitted,search.succeeded,search.failed,search.cancelled,search.aggregate_reserved_bytes,search.total_ns,publication.started,publication.workers_requested,publication.workers_used,publication.submitted,publication.succeeded,publication.failed,publication.cancelled,publication.aggregate_reserved_bytes,publication.total_ns,report.prepare_ns,report.total_ns,control.limit_bytes,control.current_bytes,control.peak_bytes,control.scratch_peak_bytes,control.allocations,control.tracked_copy_bytes};memcpy(out.values,summary,sizeof(summary));
 for(unsigned i=0;i<4;++i){const auto& job=report.jobs[i];const auto& initial=job.initial.direct;const auto& working=job.working;
  const auto& compact=job.compact;const auto& assigned=job.reassignment;const auto& validation=job.validation;
  const auto& work_budget=job.working_budget;const auto& budget=job.output_budget;
  auto& j=out.jobs[i];j.id=job.id;j.source_slot=job.source.slot;j.source_generation=job.source.generation;j.slot=outputs[i].slot;j.generation=outputs[i].generation;
  const uint64_t numbers[]{job.initialized,uint64_t(job.status),uint64_t(job.search_status),uint64_t(job.publication_status),uint64_t(job.problem),job.problem_offset,job.initial.score,job.initial.ua_score,job.final_score,job.final_ua_score,job.initial_rng_state,job.final_rng_state,job.initial_node_slots,job.initial_edge_slots,job.completed_trials,job.accepted,job.ties,job.worse,job.query_count,job.exhausted,initial.nodes,initial.edges,initial.leaves,initial.active_sites,initial.tiles,initial.dp_passes,initial.node_site_cells,initial.edge_site_cells,initial.leaf_lookups,initial.leaf_point_lookups,initial.leaf_cursor_initializations,initial.leaf_cursor_advances,initial.leaf_cursor_entries,initial.workspace_bytes,initial.node_slots,initial.edge_slots,initial.leaf_cursor_record_bytes,initial.leaf_cursor_capacity,initial.leaf_cursor_workspace_bytes,initial.genome.branch_visits,initial.genome.leaf_visits,initial.genome.shared_subtrees_skipped,initial.genome.shared_entries_skipped,initial.leaf_projection_genome.branch_visits,initial.leaf_projection_genome.leaf_visits,initial.leaf_projection_genome.shared_subtrees_skipped,initial.leaf_projection_genome.shared_entries_skipped,working.attempted,working.accepted,working.rejected,working.budget_failures,working.local_checks,working.ancestor_steps,working.live_nodes,working.live_edges,working.node_slots,working.edge_slots,working.planned_additional_node_slots,working.inventory_growths,working.inventory_copied_bytes,working.trial_started,working.trial_committed,working.trial_rolled_back,working.planned_bytes,working.reserved_bytes,working.metadata_bytes,working.virtual_bytes,working.working_index_bytes,compact.nodes,compact.edges,compact.mutations,compact.remap_bytes,compact.payload_copied_bytes,compact.count_edges,compact.write_edges,compact.total_ns,compact.strings,compact.samples,compact.annotations,compact.count_work.branch_visits,compact.count_work.leaf_visits,compact.count_work.shared_subtrees_skipped,compact.count_work.shared_entries_skipped,compact.write_work.branch_visits,compact.write_work.leaf_visits,compact.write_work.shared_subtrees_skipped,compact.write_work.shared_entries_skipped,assigned.nodes,assigned.edges,assigned.leaves,assigned.active_sites,assigned.source_score,assigned.source_ua_score,assigned.score,assigned.ua_score,assigned.mutations,assigned.alleles,assigned.tiles,assigned.dp_passes,assigned.node_site_cells,assigned.edge_site_cells,assigned.leaf_lookups,assigned.workspace_bytes,assigned.payload_copied_bytes,assigned.total_ns,assigned.genome.branch_visits,assigned.genome.leaf_visits,assigned.genome.shared_subtrees_skipped,assigned.genome.shared_entries_skipped,validation.nodes,validation.edges,validation.leaves,validation.active_sites,validation.score,validation.ua_score,validation.node_site_cells,validation.edge_site_cells,validation.total_ns,validation.tiles,validation.workspace_bytes,validation.genome.branch_visits,validation.genome.leaf_visits,validation.genome.shared_subtrees_skipped,validation.genome.shared_entries_skipped,work_budget.limit_bytes,work_budget.current_bytes,work_budget.peak_bytes,work_budget.scratch_peak_bytes,work_budget.allocations,work_budget.tracked_copy_bytes,budget.limit_bytes,budget.current_bytes,budget.peak_bytes,budget.scratch_peak_bytes,budget.allocations,budget.tracked_copy_bytes,job.prepare_ns,job.search_ns,job.publication_ns,assigned.leaf_projection.cells,assigned.leaf_projection.point_lookups,assigned.leaf_projection.cursor_initializations,assigned.leaf_projection.cursor_advances,assigned.leaf_projection.cursor_entries,assigned.leaf_projection.cursor_record_bytes,assigned.leaf_projection.cursor_capacity,assigned.leaf_projection.cursor_workspace_bytes,assigned.leaf_projection.genome.branch_visits,assigned.leaf_projection.genome.leaf_visits,assigned.leaf_projection.genome.shared_subtrees_skipped,assigned.leaf_projection.genome.shared_entries_skipped,validation.leaf_projection.cells,validation.leaf_projection.point_lookups,validation.leaf_projection.cursor_initializations,validation.leaf_projection.cursor_advances,validation.leaf_projection.cursor_entries,validation.leaf_projection.cursor_record_bytes,validation.leaf_projection.cursor_capacity,validation.leaf_projection.cursor_workspace_bytes,validation.leaf_projection.genome.branch_visits,validation.leaf_projection.genome.leaf_visits,validation.leaf_projection.genome.shared_subtrees_skipped,validation.leaf_projection.genome.shared_entries_skipped,validation.candidate_projection.cells,validation.candidate_projection.point_lookups,validation.candidate_projection.cursor_initializations,validation.candidate_projection.cursor_advances,validation.candidate_projection.cursor_entries,validation.candidate_projection.cursor_record_bytes,validation.candidate_projection.cursor_capacity,validation.candidate_projection.cursor_workspace_bytes,validation.candidate_projection.genome.branch_visits,validation.candidate_projection.genome.leaf_visits,validation.candidate_projection.genome.shared_subtrees_skipped,validation.candidate_projection.genome.shared_entries_skipped,0};memcpy(j.values,numbers,sizeof(numbers));
  const auto& trial=job.trials[0];const auto& move=trial.move;const auto& query=trial.query.direct;auto& t=out.trials[i];t.id=job.id;
  const uint64_t trial_numbers[]{trial.state_before,trial.state_after,trial.attempts,trial.invalid_proposals,trial.incumbent_score,trial.incumbent_ua_score,trial.candidate_score,trial.candidate_ua_score,trial.accepted,move.src,move.dst,move.old_parent,move.old_destination_parent,move.new_parent,move.bridge_child,move.removed_count,move.new_count,move.suppressed,move.removed_edges[0],move.removed_edges[1],move.removed_edges[2],move.removed_edges[3],move.new_edges[0],move.new_edges[1],move.new_edges[2],move.new_edges[3],trial.node_slots,trial.edge_slots,trial.candidate_nodes,trial.candidate_edges,trial.retained_nodes,trial.retained_edges,trial.query.score,trial.query.ua_score,query.nodes,query.edges,query.leaves,query.active_sites,query.tiles,query.dp_passes,query.node_site_cells,query.edge_site_cells,query.leaf_lookups,query.leaf_point_lookups,query.leaf_cursor_initializations,query.leaf_cursor_advances,query.leaf_cursor_entries,query.workspace_bytes,query.node_slots,query.edge_slots,query.leaf_cursor_record_bytes,query.leaf_cursor_capacity,query.leaf_cursor_workspace_bytes,query.genome.branch_visits,query.genome.leaf_visits,query.genome.shared_subtrees_skipped,query.genome.shared_entries_skipped,query.leaf_projection_genome.branch_visits,query.leaf_projection_genome.leaf_visits,query.leaf_projection_genome.shared_subtrees_skipped,query.leaf_projection_genome.shared_entries_skipped,trial.proposal_ns,trial.decision_ns,trial.query.total_ns,trial.query.allocation_delta,trial.query.copy_delta};memcpy(t.values,trial_numbers,sizeof(trial_numbers));
 }
}
bool summary_ok(const response& r,uint32_t workers,uint64_t dispatch_ns){
 if(r.get("seed")!=2718||r.get("start")!=12||r.get("trials")!=1||r.get("count")!=4||r.get("published")!=4||r.get("reserved_bytes")!=1568*mib||r.get("cancelled")||
 r.get("runtime_workers_requested")!=workers||r.get("runtime_workers_prepared")!=workers||r.get("controller_limit_bytes")!=32*mib||r.get("controller_current_bytes")||
 !r.get("controller_peak_bytes")||r.get("controller_peak_bytes")>32*mib||r.get("total_ns")>dispatch_ns)return false;
 const char* phases[]{"search","publication"};for(const auto* prefix:phases){char key[128]{};auto get=[&](const char* suffix){snprintf(key,sizeof(key),"%s_%s",prefix,suffix);return r.get(key);};
  if(get("started")!=1||get("workers_requested")!=workers||get("workers_used")!=workers||get("submitted")!=4||get("succeeded")!=4||get("failed")||get("cancelled"))return false;}
 return r.get("prepare_ns")+r.get("runtime_prepare_ns")+r.get("search_ns")+r.get("publication_ns")<=r.get("total_ns");
}
bool same_search(const job_record& j,const trial_record& t,const retained_spr_job& search,const working_tree& owner,const working_fitch_job& publication){
 const auto& initial=search.initial.direct;const auto& working=owner.metrics;const auto& compact=publication.compact;const auto& assigned=publication.reassignment;const auto& validation=publication.validation;
 if(j.get("initial_score")!=search.initial.score)return false;
 if(j.get("initial_ua_score")!=search.initial.ua_score)return false;
 if(j.get("final_score")!=search.final_score)return false;
 if(j.get("final_ua_score")!=search.final_ua_score)return false;
 if(j.get("initial_rng_state")!=search.initial_rng_state)return false;
 if(j.get("final_rng_state")!=search.final_rng_state)return false;
 if(j.get("initial_node_slots")!=search.initial_node_slots)return false;
 if(j.get("initial_edge_slots")!=search.initial_edge_slots)return false;
 if(j.get("completed_trials")!=search.completed_trials)return false;
 if(j.get("accepted")!=search.accepted)return false;
 if(j.get("ties")!=search.ties)return false;
 if(j.get("worse")!=search.worse)return false;
 if(j.get("query_count")!=search.query_count)return false;
 if(j.get("exhausted")!=search.exhausted)return false;
 if(j.get("initial_nodes")!=initial.nodes)return false;
 if(j.get("initial_edges")!=initial.edges)return false;
 if(j.get("initial_leaves")!=initial.leaves)return false;
 if(j.get("initial_active_sites")!=initial.active_sites)return false;
 if(j.get("initial_tiles")!=initial.tiles)return false;
 if(j.get("initial_dp_passes")!=initial.dp_passes)return false;
 if(j.get("initial_node_site_cells")!=initial.node_site_cells)return false;
 if(j.get("initial_edge_site_cells")!=initial.edge_site_cells)return false;
 if(j.get("initial_leaf_lookups")!=initial.leaf_lookups)return false;
 if(j.get("initial_leaf_point_lookups")!=initial.leaf_point_lookups)return false;
 if(j.get("initial_leaf_cursor_initializations")!=initial.leaf_cursor_initializations)return false;
 if(j.get("initial_leaf_cursor_advances")!=initial.leaf_cursor_advances)return false;
 if(j.get("initial_leaf_cursor_entries")!=initial.leaf_cursor_entries)return false;
 if(j.get("initial_workspace_bytes")!=initial.workspace_bytes)return false;
 if(j.get("initial_query_node_slots")!=initial.node_slots)return false;
 if(j.get("initial_query_edge_slots")!=initial.edge_slots)return false;
 if(j.get("initial_leaf_cursor_record_bytes")!=initial.leaf_cursor_record_bytes)return false;
 if(j.get("initial_leaf_cursor_capacity")!=initial.leaf_cursor_capacity)return false;
 if(j.get("initial_leaf_cursor_workspace_bytes")!=initial.leaf_cursor_workspace_bytes)return false;
 if(j.get("initial_genome_branch_visits")!=initial.genome.branch_visits)return false;
 if(j.get("initial_genome_leaf_visits")!=initial.genome.leaf_visits)return false;
 if(j.get("initial_genome_shared_subtrees_skipped")!=initial.genome.shared_subtrees_skipped)return false;
 if(j.get("initial_genome_shared_entries_skipped")!=initial.genome.shared_entries_skipped)return false;
 if(j.get("initial_leaf_projection_branch_visits")!=initial.leaf_projection_genome.branch_visits)return false;
 if(j.get("initial_leaf_projection_leaf_visits")!=initial.leaf_projection_genome.leaf_visits)return false;
 if(j.get("initial_leaf_projection_shared_subtrees_skipped")!=initial.leaf_projection_genome.shared_subtrees_skipped)return false;
 if(j.get("initial_leaf_projection_shared_entries_skipped")!=initial.leaf_projection_genome.shared_entries_skipped)return false;
 if(j.get("working_attempted")!=working.attempted)return false;
 if(j.get("working_applied")!=working.accepted)return false;
 if(j.get("working_rejected")!=working.rejected)return false;
 if(j.get("working_budget_failures")!=working.budget_failures)return false;
 if(j.get("working_local_checks")!=working.local_checks)return false;
 if(j.get("working_ancestor_steps")!=working.ancestor_steps)return false;
 if(j.get("working_live_nodes")!=working.live_nodes)return false;
 if(j.get("working_live_edges")!=working.live_edges)return false;
 if(j.get("working_node_slots")!=working.node_slots)return false;
 if(j.get("working_edge_slots")!=working.edge_slots)return false;
 if(j.get("working_planned_additional_node_slots")!=working.planned_additional_node_slots)return false;
 if(j.get("working_inventory_growths")!=working.inventory_growths)return false;
 if(j.get("working_inventory_copied_bytes")!=working.inventory_copied_bytes)return false;
 if(j.get("working_trial_started")!=working.trial_started)return false;
 if(j.get("working_trial_committed")!=working.trial_committed)return false;
 if(j.get("working_trial_rolled_back")!=working.trial_rolled_back)return false;
 if(j.get("working_planned_bytes")!=working.planned_bytes)return false;
 if(j.get("working_reserved_bytes")!=working.reserved_bytes)return false;
 if(j.get("working_metadata_bytes")!=working.metadata_bytes)return false;
 if(j.get("working_virtual_bytes")!=working.virtual_bytes)return false;
 if(j.get("working_index_bytes")!=working.working_index_bytes)return false;
 if(j.get("compact_nodes")!=compact.nodes)return false;
 if(j.get("compact_edges")!=compact.edges)return false;
 if(j.get("compact_mutations")!=compact.mutations)return false;
 if(j.get("compact_remap_bytes")!=compact.remap_bytes)return false;
 if(j.get("compact_payload_copied_bytes")!=compact.payload_copied_bytes)return false;
 if(j.get("compact_count_edges")!=compact.count_edges)return false;
 if(j.get("compact_write_edges")!=compact.write_edges)return false;
 if(j.get("compact_strings")!=compact.strings)return false;
 if(j.get("compact_samples")!=compact.samples)return false;
 if(j.get("compact_annotations")!=compact.annotations)return false;
 if(j.get("compact_count_branch_visits")!=compact.count_work.branch_visits)return false;
 if(j.get("compact_count_leaf_visits")!=compact.count_work.leaf_visits)return false;
 if(j.get("compact_count_shared_subtrees_skipped")!=compact.count_work.shared_subtrees_skipped)return false;
 if(j.get("compact_count_shared_entries_skipped")!=compact.count_work.shared_entries_skipped)return false;
 if(j.get("compact_write_branch_visits")!=compact.write_work.branch_visits)return false;
 if(j.get("compact_write_leaf_visits")!=compact.write_work.leaf_visits)return false;
 if(j.get("compact_write_shared_subtrees_skipped")!=compact.write_work.shared_subtrees_skipped)return false;
 if(j.get("compact_write_shared_entries_skipped")!=compact.write_work.shared_entries_skipped)return false;
 if(j.get("assigned_nodes")!=assigned.nodes)return false;
 if(j.get("assigned_edges")!=assigned.edges)return false;
 if(j.get("assigned_leaves")!=assigned.leaves)return false;
 if(j.get("assigned_active_sites")!=assigned.active_sites)return false;
 if(j.get("publication_source_score")!=assigned.source_score)return false;
 if(j.get("publication_source_ua_score")!=assigned.source_ua_score)return false;
 if(j.get("assigned_score")!=assigned.score)return false;
 if(j.get("assigned_ua_score")!=assigned.ua_score)return false;
 if(j.get("assigned_mutations")!=assigned.mutations)return false;
 if(j.get("assigned_alleles")!=assigned.alleles)return false;
 if(j.get("assigned_tiles")!=assigned.tiles)return false;
 if(j.get("assigned_dp_passes")!=assigned.dp_passes)return false;
 if(j.get("assigned_node_site_cells")!=assigned.node_site_cells)return false;
 if(j.get("assigned_edge_site_cells")!=assigned.edge_site_cells)return false;
 if(j.get("assigned_leaf_lookups")!=assigned.leaf_lookups)return false;
 if(j.get("validation_nodes")!=validation.nodes)return false;
 if(j.get("validation_edges")!=validation.edges)return false;
 if(j.get("validation_leaves")!=validation.leaves)return false;
 if(j.get("validation_active_sites")!=validation.active_sites)return false;
 if(j.get("validation_score")!=validation.score)return false;
 if(j.get("validation_ua_score")!=validation.ua_score)return false;
 if(j.get("validation_node_site_cells")!=validation.node_site_cells)return false;
 if(j.get("validation_edge_site_cells")!=validation.edge_site_cells)return false;
 if(j.get("validation_tiles")!=validation.tiles)return false;
 const auto& trial=search.trials[0];const auto& move=trial.move;const auto& query=trial.query.direct;
 if(t.get("state_before")!=trial.state_before)return false;
 if(t.get("state_after")!=trial.state_after)return false;
 if(t.get("attempts")!=trial.attempts)return false;
 if(t.get("invalid_proposals")!=trial.invalid_proposals)return false;
 if(t.get("incumbent_score")!=trial.incumbent_score)return false;
 if(t.get("incumbent_ua_score")!=trial.incumbent_ua_score)return false;
 if(t.get("candidate_score")!=trial.candidate_score)return false;
 if(t.get("candidate_ua_score")!=trial.candidate_ua_score)return false;
 if(t.get("accepted")!=trial.accepted)return false;
 if(t.get("src")!=move.src)return false;
 if(t.get("dst")!=move.dst)return false;
 if(t.get("old_parent")!=move.old_parent)return false;
 if(t.get("old_destination_parent")!=move.old_destination_parent)return false;
 if(t.get("new_parent")!=move.new_parent)return false;
 if(t.get("bridge_child")!=move.bridge_child)return false;
 if(t.get("removed_count")!=move.removed_count)return false;
 if(t.get("new_count")!=move.new_count)return false;
 if(t.get("suppressed")!=move.suppressed)return false;
 if(t.get("removed_edge0")!=move.removed_edges[0])return false;
 if(t.get("removed_edge1")!=move.removed_edges[1])return false;
 if(t.get("removed_edge2")!=move.removed_edges[2])return false;
 if(t.get("removed_edge3")!=move.removed_edges[3])return false;
 if(t.get("new_edge0")!=move.new_edges[0])return false;
 if(t.get("new_edge1")!=move.new_edges[1])return false;
 if(t.get("new_edge2")!=move.new_edges[2])return false;
 if(t.get("new_edge3")!=move.new_edges[3])return false;
 if(t.get("node_slots")!=trial.node_slots)return false;
 if(t.get("edge_slots")!=trial.edge_slots)return false;
 if(t.get("candidate_nodes")!=trial.candidate_nodes)return false;
 if(t.get("candidate_edges")!=trial.candidate_edges)return false;
 if(t.get("retained_nodes")!=trial.retained_nodes)return false;
 if(t.get("retained_edges")!=trial.retained_edges)return false;
 if(t.get("query_score")!=trial.query.score)return false;
 if(t.get("query_ua_score")!=trial.query.ua_score)return false;
 if(t.get("query_nodes")!=query.nodes)return false;
 if(t.get("query_edges")!=query.edges)return false;
 if(t.get("query_leaves")!=query.leaves)return false;
 if(t.get("query_active_sites")!=query.active_sites)return false;
 if(t.get("query_tiles")!=query.tiles)return false;
 if(t.get("query_dp_passes")!=query.dp_passes)return false;
 if(t.get("query_node_site_cells")!=query.node_site_cells)return false;
 if(t.get("query_edge_site_cells")!=query.edge_site_cells)return false;
 if(t.get("query_leaf_lookups")!=query.leaf_lookups)return false;
 if(t.get("query_leaf_point_lookups")!=query.leaf_point_lookups)return false;
 if(t.get("query_leaf_cursor_initializations")!=query.leaf_cursor_initializations)return false;
 if(t.get("query_leaf_cursor_advances")!=query.leaf_cursor_advances)return false;
 if(t.get("query_leaf_cursor_entries")!=query.leaf_cursor_entries)return false;
 if(t.get("query_workspace_bytes")!=query.workspace_bytes)return false;
 if(t.get("query_node_slots")!=query.node_slots)return false;
 if(t.get("query_edge_slots")!=query.edge_slots)return false;
 if(t.get("query_leaf_cursor_record_bytes")!=query.leaf_cursor_record_bytes)return false;
 if(t.get("query_leaf_cursor_capacity")!=query.leaf_cursor_capacity)return false;
 if(t.get("query_leaf_cursor_workspace_bytes")!=query.leaf_cursor_workspace_bytes)return false;
 if(t.get("query_genome_branch_visits")!=query.genome.branch_visits)return false;
 if(t.get("query_genome_leaf_visits")!=query.genome.leaf_visits)return false;
 if(t.get("query_genome_shared_subtrees_skipped")!=query.genome.shared_subtrees_skipped)return false;
 if(t.get("query_genome_shared_entries_skipped")!=query.genome.shared_entries_skipped)return false;
 if(t.get("query_leaf_projection_branch_visits")!=query.leaf_projection_genome.branch_visits)return false;
 if(t.get("query_leaf_projection_leaf_visits")!=query.leaf_projection_genome.leaf_visits)return false;
 if(t.get("query_leaf_projection_shared_subtrees_skipped")!=query.leaf_projection_genome.shared_subtrees_skipped)return false;
 if(t.get("query_leaf_projection_shared_entries_skipped")!=query.leaf_projection_genome.shared_entries_skipped)return false;
 if(t.get("query_allocations")!=trial.query.allocation_delta)return false;
 if(t.get("query_tracked_copy_bytes")!=trial.query.copy_delta)return false;
 return publication.score==search.final_score&&publication.ua_score==search.final_ua_score;
}


bool projection_shape(const fitch_projection_metrics& m,uint64_t cells,uint64_t records,uint64_t passes,uint64_t entries,fitch_genome_access access){
 if(m.cells!=cells)return false;
 if(access==fitch_genome_access::point)return m.point_lookups==cells&&!m.cursor_initializations&&!m.cursor_advances&&!m.cursor_entries&&!m.cursor_record_bytes&&!m.cursor_capacity&&!m.cursor_workspace_bytes;
 uint64_t initial{},payload{},total{};
 return access==fitch_genome_access::stream&&!m.point_lookups&&checked_mul(records,passes,initial)&&m.cursor_initializations==initial&&
  m.cursor_entries==entries&&checked_add(entries,initial,total)&&m.cursor_advances==total&&m.cursor_record_bytes&&m.cursor_capacity>=records&&
  checked_mul(m.cursor_capacity,m.cursor_record_bytes,payload)&&m.cursor_workspace_bytes==payload;
}
bool includes(const genome_work& total,const genome_work& first,const genome_work& second={}){
#define GW(f) {uint64_t n{};if(!checked_add(first.f,second.f,n)||total.f<n)return false;}
 GW(branch_visits);GW(leaf_visits);GW(shared_subtrees_skipped);GW(shared_entries_skipped);
#undef GW
 return true;
}
bool projections_ok(const fitch_metrics& a,const fitch_validation_metrics& v,uint64_t leaf_entries,uint64_t candidate_entries,fitch_genome_access access){
 uint64_t assigned_cells{},leaf_cells{},candidate_cells{},assigned_entries{},verify_payload{};
 return checked_mul(a.leaves,a.active_sites,leaf_cells)&&checked_mul(leaf_cells,2,assigned_cells)&&checked_mul(a.nodes,a.active_sites,candidate_cells)&&
 checked_mul(leaf_entries,2,assigned_entries)&&
 projection_shape(a.leaf_projection,assigned_cells,a.leaves,2,assigned_entries,access)&&
 projection_shape(v.leaf_projection,leaf_cells,a.leaves,1,leaf_entries,access)&&
 projection_shape(v.candidate_projection,candidate_cells,a.nodes,1,candidate_entries,access)&&
 a.leaf_projection.cursor_workspace_bytes<=a.workspace_bytes&&checked_add(v.leaf_projection.cursor_workspace_bytes,v.candidate_projection.cursor_workspace_bytes,verify_payload)&&
 verify_payload<=v.workspace_bytes&&includes(a.genome,a.leaf_projection.genome)&&includes(v.genome,v.leaf_projection.genome,v.candidate_projection.genome);
}
struct observations {
  FILE* jobs{};FILE* trials{};FILE* lifecycle{};
  ~observations(){if(jobs)fclose(jobs);if(trials)fclose(trials);if(lifecycle)fclose(lifecycle);}
  bool initialize(const configuration& c,error& err){jobs=create(c,"jobs.tsv",err);trials=create(c,"trials.tsv",err);lifecycle=create(c,"lifecycle.tsv",err);if(!jobs||!trials||!lifecycle)return false;
    if(fprintf(jobs,"id\tsource_slot\tsource_generation\tslot\tgeneration")<0)return false;
    for(const auto* field:job_fields)if(fprintf(jobs,"\t%s",field)<0)return false;if(fputc('\n',jobs)==EOF)return false;
    if(fprintf(trials,"id\ttrial")<0)return false;for(const auto* field:trial_fields)if(fprintf(trials,"\t%s",field)<0)return false;if(fputc('\n',trials)==EOF)return false;
    if(fprintf(lifecycle,"phase\tobjects\tloads\tinspections\tmain_current\tmain_limit\tmain_peak\tmain_allocations\tmain_copies\tprivate_current\tprivate_reserved\tprivate_peak_sum\tprivate_allocations\tprivate_copies\towned\treserved\taggregate\thas_run")<0)return false;
    const char* names[]{"source","tree","out_0","out_1","out_2","out_3"};
    const char* attrs[]{"slot","generation","kind","nodes","edges","mutations","load","private_current","private_limit","private_allocations","private_copies"};
    for(const auto* n:names)for(const auto* a:attrs)if(fprintf(lifecycle,"\t%s_%s",n,a)<0)return false;return fputc('\n',lifecycle)!=EOF;
  }
  bool phase(const char* name,larch3::workspace& w,const memory_budget& main,larch3::workspace_snapshot& s,error& err){
    if(!w.list_objects(s,err)||s.has_run||s.graph_count!=w.object_count()||s.main_owned_bytes!=main.current()||
        s.main_reserved_bytes!=main.limit()||s.load_count!=w.load_count()||s.inspection_count!=w.inspection_count()||
        s.owned_bytes!=w.owned_bytes()||s.reserved_bytes!=w.reserved_bytes())return fail(err,errc::invalid_graph,0,"Fitch-policy inventory/counter summary differs");
    uint64_t current{},limits{},peak{},allocations{},copies{};
    for(uint64_t i=0;i<s.graph_count;++i){const auto& r=s.graphs[i];const auto* g=w.graph_view(r.handle,err);if(!g)return false;
      if(r.private_budget){if(g->memory==&main||r.private_owned_bytes!=g->memory->current()||r.private_reserved_bytes!=g->memory->limit())return fail(err,errc::invalid_graph,i,"Fitch-policy private graph charges differ");
        current+=g->memory->current();limits+=g->memory->limit();peak+=g->memory->peak();allocations+=g->memory->allocation_count();copies+=g->memory->tracked_copy_bytes();}
    }
    if(current!=s.private_owned_bytes||limits!=s.private_reserved_bytes||s.owned_bytes!=main.current()+current||s.reserved_bytes!=main.limit()+limits)
      return fail(err,errc::invalid_graph,0,"Fitch-policy unique ownership/reservation sum differs");
    if(fprintf(lifecycle,"%s",name)<0)return false;
    const uint64_t counters[]{s.graph_count,s.load_count,s.inspection_count,main.current(),main.limit(),main.peak(),main.allocation_count(),main.tracked_copy_bytes(),
      current,limits,peak,allocations,copies,s.owned_bytes,s.reserved_bytes,s.aggregate_limit_bytes,uint64_t(s.has_run)};
    for(auto n:counters)if(fprintf(lifecycle,"\t%llu",(unsigned long long)n)<0)return false;
    const char* names[]{"source","tree","out_0","out_1","out_2","out_3"};for(const auto* n:names){const larch3::workspace_graph_row* row{};
      for(uint64_t i=0;i<s.graph_count;++i)if(!strcmp(s.graphs[i].name,n))row=&s.graphs[i];
      const graph* g=row?w.graph_view(row->handle,err):nullptr;const auto* budget=g&&row->private_budget?g->memory:nullptr;
      const uint64_t values[]{row?row->handle.slot:uint64_t(__UINT32_MAX__),row?row->handle.generation:0,row?uint64_t(row->kind):255,
        row?row->nodes:0,row?row->edges:0,row?row->mutations:0,row?row->load_number:0,budget?budget->current():0,budget?budget->limit():0,
        budget?budget->allocation_count():0,budget?budget->tracked_copy_bytes():0};
      for(auto x:values)if(fprintf(lifecycle,"\t%llu",(unsigned long long)x)<0)return false;
    }return fputc('\n',lifecycle)!=EOF;
  }
  bool job(const job_record& j,error& err){
    if(fprintf(jobs,"%llu\t%llu\t%llu\t%llu\t%llu",(unsigned long long)j.id,(unsigned long long)j.source_slot,(unsigned long long)j.source_generation,(unsigned long long)j.slot,(unsigned long long)j.generation)<0)return false;
    for(auto x:j.values)if(fprintf(jobs,"\t%llu",(unsigned long long)x)<0)return fail(err,errc::io,j.id,"Fitch-policy job observation failed");return fputc('\n',jobs)!=EOF;
  }
  bool trial(uint64_t id,const trial_record& t){if(fprintf(trials,"%llu\t0",(unsigned long long)id)<0)return false;for(auto x:t.values)if(fprintf(trials,"\t%llu",(unsigned long long)x)<0)return false;return fputc('\n',trials)!=EOF;}
  bool close(error& err){bool okay=true;if(trials&&fclose(trials))okay=false;trials=nullptr;if(jobs&&fclose(jobs))okay=false;jobs=nullptr;if(lifecycle&&fclose(lifecycle))okay=false;lifecycle=nullptr;
    return okay||fail(err,errc::io,0,"Fitch-policy observation close failed");}
};

int run(const configuration& c){
 error err{};auto failed=[&]{fprintf(stderr,"larch3_fitch_stream: %s (code%u offset%llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
 const auto started=clock_ns();memory_budget main{512*mib},reference_memory{128*mib},sample_memory{128*mib},direct_prepare_memory{32*mib};
 larch3::workspace_options o{.storage=c.storage,.workers=c.workers,.aggregate_bytes=2048*mib,.controller_bytes=32*mib,.working_bytes=128*mib,
  .output_bytes=128*mib,.max_search_nodes=16384,.max_search_leaves=10000,.genome_access=c.access};
 larch3::workspace w{main,o};observations files{};
 if(!files.initialize(c,err))return failed();larch3::object_handle source{},tree{},outputs[4]{};
 uint64_t api_ns{},direct_ns{},proof_ns{};auto before=clock_ns();if(!w.load("source",c.input,source,err))return failed();const auto load_ns=clock_ns()-before;api_ns+=load_ns;
 const graph* loaded=w.graph_view(source,err);if(!loaded)return failed();
 before=clock_ns();if(!w.sample("tree",source,1979,12,tree,err))return failed();const auto sample_ns=clock_ns()-before;api_ns+=sample_ns;
 const graph* sampled=w.graph_view(tree,err);if(!sampled)return failed();
 graph reference{},direct_sample{};load_options reference_options{.memory=&reference_memory,.storage=c.storage,.workers=1};
 load_options sample_options{.memory=&sample_memory,.storage=c.storage,.workers=1};
 before=clock_ns();if(!read_reference(c.input,reference,reference_options,err))return failed();
 {tree_sampler sampler{};auto init=reference_options;init.memory=&direct_prepare_memory;init.root_boundary={&reference.genome_storage,reference.nodes[reference.root].genome};
  sample_options.root_boundary=init.root_boundary;sampling_metrics sampled_work{};
  if(!sampler.initialize(reference,init,err)||!sampler.sample(1979,12,direct_sample,sample_options,sampled_work,err)||!sampler.verify(direct_sample,sample_options,err))return failed();}
 direct_ns+=clock_ns()-before;before=clock_ns();
 if(direct_prepare_memory.current()||!larch3_test::same_graph(*loaded,reference)||!larch3_test::same_graph(*sampled,direct_sample))
  return fail(err,errc::invalid_graph,0,"resident source/sample differs from separate reference"),failed();proof_ns+=clock_ns()-before;

 larch3::workspace_snapshot first{},after{},dropped{},cleared{};before=clock_ns();if(!files.phase("before-spr",w,main,first,err))return failed();proof_ns+=clock_ns()-before;
 const larch3::object_handle inputs[4]{tree,tree,tree,tree};larch3::resident_spr_report report{};before=clock_ns();
 if(!w.spr_trees("out",inputs,4,2718,12,1,outputs,report,err))return failed();
 const auto dispatch_ns=clock_ns()-before;api_ns+=dispatch_ns;before=clock_ns();response observed{};normalize(report,outputs,observed);
 if(!summary_ok(observed,c.workers,dispatch_ns))return fail(err,errc::invalid_graph,0,"actual SPR summary differs from frozen plan"),failed();
 const graph* result[4]{};uint64_t private_peak{},private_allocations{},private_copies{},temporary_peak{},temporary_allocations{},temporary_copies{};
 uint64_t accepted{},ties{},worse{},completed{},queries{},exhausted{};
 for(unsigned i=0;i<4;++i){char name[64]{};snprintf(name,sizeof(name),"out_%u",i);if(!w.lookup(name,outputs[i],err))return failed();result[i]=w.graph_view(outputs[i],err);if(!result[i])return failed();
  const auto& j=observed.jobs[i];if(j.id!=12+i||j.source_slot!=tree.slot||j.source_generation!=tree.generation||j.slot!=outputs[i].slot||j.generation!=outputs[i].generation||
   j.get("status")!=uint64_t(sampling_job_status::succeeded)||j.get("search_status")!=uint64_t(sampling_job_status::succeeded)||
   j.get("publication_status")!=uint64_t(sampling_job_status::succeeded)||j.get("problem")||j.get("problem_offset")||j.get("initialized")!=1||
   j.get("completed_trials")!=1||j.get("query_count")!=2||j.get("exhausted")||j.get("working_current_bytes")||
   j.get("working_limit_bytes")!=128*mib||!same_budget(j,*result[i]->memory,"output")||result[i]->memory==&main||result[i]==sampled||result[i]==loaded)
   return fail(err,errc::invalid_graph,i,"SPR output/report owner or phase differs"),failed();
  for(unsigned k=0;k<i;++k)if(result[k]==result[i]||result[k]->memory==result[i]->memory)return fail(err,errc::invalid_graph,i,"SPR output owners alias"),failed();
  uint64_t genome_entries{};for(uint64_t n=0;n<result[i]->nodes.size();++n)if(!checked_add(genome_entries,result[i]->nodes[n].genome.count,genome_entries))return fail(err,errc::overflow,i,"owned candidate genome entry sum overflow"),failed();
  observed.jobs[i].set("output_genome_entries",genome_entries);
  if(!projections_ok(report.jobs[i].reassignment,report.jobs[i].validation,j.get("initial_leaf_cursor_entries"),genome_entries,c.access))return fail(err,errc::invalid_graph,i,"actual role projection work differs from selected policy"),failed();
  private_peak+=result[i]->memory->peak();private_allocations+=result[i]->memory->allocation_count();private_copies+=result[i]->memory->tracked_copy_bytes();
  temporary_peak+=j.get("working_peak_bytes");temporary_allocations+=j.get("working_allocations");temporary_copies+=j.get("working_tracked_copy_bytes");
  accepted+=j.get("accepted");ties+=j.get("ties");worse+=j.get("worse");completed+=j.get("completed_trials");queries+=j.get("query_count");exhausted+=j.get("exhausted");}
 if(!files.phase("after-spr",w,main,after,err))return failed();
 const auto live_before=w.owned_bytes(),retained=w.reserved_bytes(),main_allocations=main.allocation_count(),main_copies=main.tracked_copy_bytes(),main_peak=main.peak();
 const auto envelope=main_peak+private_peak+temporary_peak+observed.get("controller_peak_bytes");

 if(!larch3_test::same_graph(*loaded,reference)||!larch3_test::same_graph(*sampled,direct_sample))
  return fail(err,errc::invalid_graph,0,"resident source/sample changed through actual SPR"),failed();
 const auto source_nodes=loaded->nodes.size(),source_edges=loaded->edges.size(),source_mutations=loaded->mutations.size(),source_alleles=loaded->alleles.size(),reference_bytes=loaded->reference_sequence.size;
 uint64_t leaves{};for(uint64_t i=0;i<sampled->nodes.size();++i)leaves+=sampled->nodes[i].kind==node_kind::leaf;
 // All application helpers borrowing these sources died at API return. Consume
 // every source comparison BEFORE drop; subsequent controls borrow direct_sample.
 loaded=nullptr;sampled=nullptr;proof_ns+=clock_ns()-before;before=clock_ns();if(!w.drop_graph(tree,err)||!w.drop_graph(source,err))return failed();
 const auto drop_ns=clock_ns()-before;api_ns+=drop_ns;before=clock_ns();
 if(!files.phase("inputs-dropped",w,main,dropped,err)||w.graph_view(tree,err))return fail(err,errc::invalid_graph,0,"resident tree did not retire"),failed();err={};
 if(w.graph_view(source,err))return fail(err,errc::invalid_graph,0,"resident loaded source did not retire"),failed();err={};
 const auto live_after=w.owned_bytes();if(w.object_count()!=4||w.load_count()!=1||w.inspection_count()||w.reserved_bytes()!=retained||
  main.allocation_count()!=main_allocations||main.tracked_copy_bytes()!=main_copies)return fail(err,errc::invalid_graph,0,"input drop changed publication history"),failed();proof_ns+=clock_ns()-before;
 uint64_t direct_working_peak{},direct_output_peak{},direct_point_lookups{};
 fitch_options algorithm{.tile_sites=o.tile_sites,.max_active_sites=o.max_active_sites,.max_node_site_work=o.max_node_site_work,.genome_access=fitch_genome_access::point};
 for(unsigned i=0;i<4;++i){
  memory_budget working_memory{128*mib},output_memory{128*mib};working_tree working{};graph projection{},assigned{};
  load_options working_options{.memory=&working_memory,.storage=c.storage,.workers=1,.max_nodes=o.max_nodes,.max_edges=o.max_edges,
    .root_boundary={&direct_sample.genome_storage,direct_sample.nodes[direct_sample.root].genome}};
  auto output_options=working_options;output_options.memory=&output_memory;
  retained_spr_trial trial{};before=clock_ns();if(!working.initialize(direct_sample,working_options,err,{.additional_node_slots=1}))return failed();
  retained_spr_job search{.id=12+i,.working=&working,.memory=&output_memory,.options=output_options,.algorithm=algorithm,
   .operation={.trials=1,.seed=2718,.attempts=1000},.mode=retained_spr_mode::direct,.leaf_access=working_fitch_leaf_access::stream,.trials=&trial,.trial_capacity=1};
  if(!run_retained_spr(search))return err=search.problem,failed();
  working_fitch_job publication{.id=12+i,.input=&working,.memory=&output_memory,.options=output_options,.algorithm=algorithm,
   .mode=working_fitch_mode::compact_snapshot,.leaf_access=working_fitch_leaf_access::point,.projection=&projection,.output=&assigned};
  if(!run_working_fitch(publication))return err=publication.problem,failed();direct_ns+=clock_ns()-before;before=clock_ns();
  if(!projections_ok(publication.reassignment,publication.validation,search.initial.direct.leaf_cursor_entries,observed.jobs[i].get("output_genome_entries"),fitch_genome_access::point))return fail(err,errc::invalid_graph,i,"serial control did not execute point projections"),failed();
  direct_point_lookups+=publication.reassignment.leaf_projection.point_lookups+publication.validation.leaf_projection.point_lookups+publication.validation.candidate_projection.point_lookups;
  if(!same_search(observed.jobs[i],observed.trials[i],search,working,publication)||!larch3_test::same_graph(*result[i],assigned)||
   !same_budget(observed.jobs[i],*result[i]->memory,"output")||
   !files.job(observed.jobs[i],err)||!files.trial(12+i,observed.trials[i]))
   return fail(err,errc::invalid_graph,i,"post-input-drop exact trajectory/direct publication differs"),failed();proof_ns+=clock_ns()-before;before=clock_ns();
  assigned.~graph();::new(static_cast<void*>(&assigned))graph{};projection.~graph();::new(static_cast<void*>(&projection))graph{};
  working.~working_tree();::new(static_cast<void*>(&working))working_tree{};direct_ns+=clock_ns()-before;
  if(working_memory.current()||output_memory.current())
   return fail(err,errc::invalid_graph,i,"direct private cleanup/report charges differ"),failed();
  if(working_memory.peak()>direct_working_peak)direct_working_peak=working_memory.peak();
  if(output_memory.peak()>direct_output_peak)direct_output_peak=output_memory.peak();
 }
 uint64_t graph_va{},graph_planned{},graph_reserved{},graph_metadata{},graph_index{};
 for(const auto* g:result){graph_va+=g->pool.metrics.virtual_bytes;graph_planned+=g->pool.metrics.planned_bytes;graph_reserved+=g->pool.metrics.reserved_bytes;
  graph_metadata+=g->pool.metrics.metadata_bytes;graph_index+=g->genome_storage.index_bytes();}
 value("schema","ogi-phylo-larch3-fitch-stream-v1");value("fitch_genome_access",c.access==fitch_genome_access::point?"point":"stream");value("storage",c.storage==storage_backend::chain?"chain":"cdra");number("workers",c.workers);number("load_count",w.load_count());
 number("source_nodes",source_nodes);number("source_edges",source_edges);number("source_mutations",source_mutations);number("source_alleles",source_alleles);number("source_leaves",leaves);number("reference_bytes",reference_bytes);
 for(size_t i=0;i<sizeof(summary_fields)/sizeof(*summary_fields);++i){char key[128]{};snprintf(key,sizeof(key),"spr_%s",summary_fields[i]);number(key,observed.values[i]);}
 number("completed_trials",completed);number("query_count",queries);number("accepted",accepted);number("ties",ties);number("worse",worse);number("exhausted",exhausted);
 number("workspace_owned_before_input_drop_bytes",live_before);number("workspace_owned_after_input_drop_bytes",live_after);number("workspace_reserved_bytes",retained);
 number("workspace_peak_upper_bound_bytes",envelope);number("main_budget_peak_bytes",main_peak);number("cumulative_graph_allocations",main_allocations+private_allocations);
 number("cumulative_graph_tracked_copy_bytes",main_copies+private_copies);number("temporary_working_peak_sum_bytes",temporary_peak);
 number("temporary_working_allocations",temporary_allocations);number("temporary_working_tracked_copy_bytes",temporary_copies);
 number("retained_output_graph_planned_bytes",graph_planned);number("retained_output_graph_reserved_bytes",graph_reserved);
 number("retained_output_graph_metadata_bytes",graph_metadata);number("retained_output_graph_genome_index_bytes",graph_index);number("retained_output_graph_virtual_bytes",graph_va);
 number("reference_budget_peak_bytes",reference_memory.peak());number("sample_budget_peak_bytes",sample_memory.peak());
 number("direct_prepare_budget_peak_bytes",direct_prepare_memory.peak());number("one_direct_working_budget_peak_bytes",direct_working_peak);number("one_direct_output_budget_peak_bytes",direct_output_peak);
 value("four_independent_outputs","pass");value("exact_post_input_drop_direct_trajectories","pass");value("exact_trial_rng_score_work","pass");value("source_genomes_preserved","pass");
 value("serial_point_controls","pass");value("stale_input_handles","pass");value("unique_workspace_accounting","pass");value("one_direct_working_output_at_a_time","pass");
 number("direct_publication_point_lookups",direct_point_lookups);
 seconds("resident_api_load",load_ns);seconds("resident_api_sample",sample_ns);seconds("resident_api_spr",dispatch_ns);seconds("resident_api_drop_inputs",drop_ns);
 seconds("resident_api_attribution",api_ns);before=clock_ns();w.clear();direct_sample.~graph();::new(static_cast<void*>(&direct_sample))graph{};
 reference.~graph();::new(static_cast<void*>(&reference))graph{};const auto cleanup_ns=clock_ns()-before;before=clock_ns();
 if(!files.phase("cleared",w,main,cleared,err)||main.current()||reference_memory.current()||sample_memory.current()||direct_prepare_memory.current()||!files.close(err))
  return fail(err,errc::invalid_graph,0,"SPR cleanup retained charged owners"),failed();proof_ns+=clock_ns()-before;
 value("zero_owned_after_cleanup","pass");seconds("direct_controls",direct_ns);seconds("proof_tsv",proof_ns);seconds("cleanup",cleanup_ns);
 value("measurement_scope","prepared runtime/per-phase workers not observed CPU overlap; resident API load/sample/SPR/drop only, typed dispatch/replay is tiny-test scope; actual source preserved then dropped before ONE serial POINT working/projection/output at a time; exact science/logical DP compared, policy work/peaks/copies NOT equalized; owner-peak sums exclude proof owners and are not RSS; shared kernels not independent large biology; no output serialization");
 seconds("paired_total",clock_ns()-started);return fflush(stdout)==0?0:1;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_larch3_fitch_stream --input PB --storage chain|cdra --workers 1|4 --fitch-genome-access point|stream --export-prefix PATH\n");return 2;}return run(c);}
