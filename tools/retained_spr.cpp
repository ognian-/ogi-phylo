#include <ogi_phylo/input.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/retained_spr.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <sys/resource.h>

using namespace ogi_phylo;
namespace {
struct configuration {
  const char* input{};const char* prefix{};
  retained_spr_mode mode{retained_spr_mode::direct};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::point};
  storage_backend storage{storage_backend::chain};genome_mode genomes{genome_mode::shared};
  retained_spr_options operation{};fitch_options algorithm{};
  uint64_t count{4},start{12},seed{1979};uint32_t workers{1};
  uint64_t source_bytes{uint64_t{512}<<20},working_bytes{uint64_t{128}<<20},score_bytes{uint64_t{512}<<20};
  uint64_t controller_bytes{uint64_t{64}<<20},merge_bytes{uint64_t{512}<<20},output_bytes{uint64_t{512}<<20};
  uint64_t aggregate_bytes{uint64_t{5}<<30},max_nodes{100000},max_leaves{10000};
};
void usage(FILE* out) {
  fprintf(out,"usage: ogi_phylo_retained_spr [options] NATIVE.pb\n"
    "  --mode direct|snapshot --leaf-access point|stream (direct only; default point)\n"
    "  --storage chain|cdra --genomes shared|copied --workers N (1..64)\n"
    "  --samples N (1..64; default4) --sample-start N (12) --sample-seed N (1979)\n"
    "  --trials N (1..64; default8) --spr-seed N (2718) --attempts N (1000); NO warm-up moves\n"
    "  --source-bytes N --working-bytes N --score-bytes N --controller-bytes N\n"
    "  --merge-bytes N --output-bytes N --aggregate-bytes N\n"
    "  --max-nodes N (100000) --max-leaves N (10000) --tile-sites N (16)\n"
    "  --max-active-sites N (1000000) --max-node-site-work N (1000000000)\n"
    "  --save-prefix PATH exclusive PATH.ID.initial.pb/.working.pb/.fitch.pb, PATH.merged.pb/.trials.tsv AFTER timers\n");
}
bool number(const char* text,uint64_t& out) {
  if(!text||!*text)return false;out=0;
  for(;*text;++text){if(*text<'0'||*text>'9'||out>(__UINT64_MAX__-uint64_t(*text-'0'))/10)return false;out=out*10+uint64_t(*text-'0');}
  return true;
}
bool parse(int argc,char** argv,configuration& c) {
  for(int i=1;i<argc;++i) {
    const char* key=argv[i];if(*key!='-'){if(c.input)return false;c.input=key;continue;}
    if(i+1>=argc)return false;const char* value=argv[++i];
    if(!strcmp(key,"--mode")) {
      if(!strcmp(value,"direct"))c.mode=retained_spr_mode::direct;
      else if(!strcmp(value,"snapshot"))c.mode=retained_spr_mode::snapshot;else return false;
    } else if(!strcmp(key,"--leaf-access")) {
      if(!strcmp(value,"point"))c.leaf_access=working_fitch_leaf_access::point;
      else if(!strcmp(value,"stream"))c.leaf_access=working_fitch_leaf_access::stream;else return false;
    } else if(!strcmp(key,"--storage")) {
      if(!strcmp(value,"chain"))c.storage=storage_backend::chain;
      else if(!strcmp(value,"cdra"))c.storage=storage_backend::cdra;else return false;
    } else if(!strcmp(key,"--genomes")) {
      if(!strcmp(value,"shared"))c.genomes=genome_mode::shared;
      else if(!strcmp(value,"copied"))c.genomes=genome_mode::copied;else return false;
    } else if(!strcmp(key,"--save-prefix")){if(c.prefix||!*value)return false;c.prefix=value;}
    else {
      uint64_t n{};if(!number(value,n))return false;
      if(!strcmp(key,"--workers")){if(!n||n>64)return false;c.workers=uint32_t(n);}
      else if(!strcmp(key,"--samples"))c.count=n;
      else if(!strcmp(key,"--sample-start")||!strcmp(key,"--start"))c.start=n;
      else if(!strcmp(key,"--sample-seed")||!strcmp(key,"--seed"))c.seed=n;
      else if(!strcmp(key,"--trials"))c.operation.trials=n;
      else if(!strcmp(key,"--spr-seed"))c.operation.seed=n;
      else if(!strcmp(key,"--attempts"))c.operation.attempts=n;
      else if(!strcmp(key,"--source-bytes"))c.source_bytes=n;
      else if(!strcmp(key,"--working-bytes"))c.working_bytes=n;
      else if(!strcmp(key,"--score-bytes"))c.score_bytes=n;
      else if(!strcmp(key,"--controller-bytes"))c.controller_bytes=n;
      else if(!strcmp(key,"--merge-bytes"))c.merge_bytes=n;
      else if(!strcmp(key,"--output-bytes"))c.output_bytes=n;
      else if(!strcmp(key,"--aggregate-bytes"))c.aggregate_bytes=n;
      else if(!strcmp(key,"--max-nodes"))c.max_nodes=n;
      else if(!strcmp(key,"--max-leaves"))c.max_leaves=n;
      else if(!strcmp(key,"--tile-sites"))c.algorithm.tile_sites=n;
      else if(!strcmp(key,"--max-active-sites"))c.algorithm.max_active_sites=n;
      else if(!strcmp(key,"--max-node-site-work"))c.algorithm.max_node_site_work=n;
      else return false;
    }
  }
  uint64_t end{};
  return c.input&&c.count&&c.count<=64&&c.operation.trials&&c.operation.trials<=64&&c.operation.attempts&&
    (c.mode!=retained_spr_mode::snapshot||c.leaf_access==working_fitch_leaf_access::point)&&
    c.source_bytes&&c.working_bytes&&c.score_bytes&&c.controller_bytes&&c.merge_bytes&&c.output_bytes&&c.aggregate_bytes&&
    c.max_nodes&&c.max_nodes<=100000&&c.max_leaves&&c.max_leaves<=10000&&c.algorithm.tile_sites&&
    checked_add(c.start,c.count-1,end);
}
void integer(const char* key,uint64_t n){printf("retained_spr_%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t ns){printf("retained_spr_%s_seconds\t%.9f\n",key,double(ns)/1e9);}
struct slot {
  memory_budget working_memory,score_memory;
  sampled_tree_view view{};working_tree working{};graph projection{},output{};retained_spr_trial trials[64]{};
  slot(uint64_t working_bytes,uint64_t score_bytes):working_memory{working_bytes},score_memory{score_bytes}{}
};
struct slot_owner {
  memory_budget& controller;slot* values{};size_t count{};
  ~slot_owner(){if(values){for(size_t i=count;i;i--)values[i-1].~slot();controller.deallocate(values);}}
  bool initialize(size_t n,uint64_t working_bytes,uint64_t score_bytes,error& err) {
    uint64_t size{};if(!checked_mul(n,sizeof(slot),size)||size>__SIZE_MAX__)return fail(err,errc::overflow,0,"retained SPR slot span overflow");
    values=static_cast<slot*>(controller.allocate(size_t(size),err));if(!values)return false;
    for(;count<n;++count)::new(static_cast<void*>(values+count))slot{working_bytes,score_bytes};return true;
  }
};
bool make_path(buffer<char>& name,const char* prefix,uint64_t id,const char* suffix,error& err) {
  uint64_t size{};if(!checked_add(strlen(prefix),strlen(suffix)+32,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"retained SPR export path overflow");
  if(!name.resize(size_t(size),err))return false;
  snprintf(name.data(),name.size(),"%s.%llu.%s",prefix,(unsigned long long)id,suffix);return true;
}
bool global_path(buffer<char>& name,const char* prefix,const char* suffix,error& err) {
  uint64_t size{};if(!checked_add(strlen(prefix),strlen(suffix)+2,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"retained SPR export path overflow");
  if(!name.resize(size_t(size),err))return false;
  snprintf(name.data(),name.size(),"%s.%s",prefix,suffix);return true;
}
bool export_results(const configuration& c,const slot_owner& slots,const retained_spr_job* jobs,
                    const graph& merged,memory_budget& controller,error& err) {
  if(!c.prefix)return true;buffer<char> name{controller,true};
  for(size_t i=0;i<c.count;++i) {
    const auto& s=slots.values[i];
    if(!make_path(name,c.prefix,jobs[i].id,"working.pb",err)||!save_native(s.projection,name.data(),controller,err)||
        !make_path(name,c.prefix,jobs[i].id,"fitch.pb",err)||!save_native(s.output,name.data(),controller,err))return false;
    // Reconstruct ONLY the initial proof after the measured timers/accounting.
    // Never reconstruct the retained trajectory after a rejected candidate.
    memory_budget proof_memory{c.score_bytes};working_tree initial{};graph initial_graph{};
    const auto& source=*s.working.source();load_options proof{.memory=&proof_memory,.storage=c.storage,.genomes=c.genomes,
      .root_boundary={&source.genome_storage,source.nodes[source.root].genome}};
    if(!initial.initialize(s.view,proof,err)||!initial.snapshot(initial_graph,proof,err)||
        !initial.verify_snapshot(initial_graph,err)||!validate_semantics(initial_graph,proof,err)||
        !make_path(name,c.prefix,jobs[i].id,"initial.pb",err)||!save_native(initial_graph,name.data(),controller,err))return false;
  }
  if(!global_path(name,c.prefix,"merged.pb",err)||!save_native(merged,name.data(),controller,err)||
      !global_path(name,c.prefix,"trials.tsv",err))return false;
  FILE* file=fopen(name.data(),"wx");if(!file)return fail(err,errc::io,0,"cannot exclusively create retained SPR transcript");
  bool ok=fprintf(file,"id\ttrial\tstate_before\tstate_after\tattempts\tinvalid_proposals\tincumbent_score\tincumbent_ua_score\tcandidate_score\tcandidate_ua_score\taccepted\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\tremoved_count\tnew_count\tremoved_edge_0\tremoved_edge_1\tremoved_edge_2\tremoved_edge_3\tnew_edge_0\tnew_edge_1\tnew_edge_2\tnew_edge_3\tnode_slots\tedge_slots\tcandidate_nodes\tcandidate_edges\tretained_nodes\tretained_edges\n")>=0;
  for(size_t i=0;i<c.count&&ok;++i)for(uint64_t k=0;k<jobs[i].completed_trials&&ok;++k) {
    const auto& t=jobs[i].trials[k];const auto& m=t.move;
    const uint64_t values[]{jobs[i].id,k+1,t.state_before,t.state_after,t.attempts,t.invalid_proposals,
      t.incumbent_score,t.incumbent_ua_score,t.candidate_score,t.candidate_ua_score,uint64_t(t.accepted),
      m.src,m.dst,m.old_parent,m.old_destination_parent,m.new_parent,m.bridge_child,uint64_t(m.suppressed),
      m.removed_count,m.new_count,m.removed_edges[0],m.removed_edges[1],m.removed_edges[2],m.removed_edges[3],
      m.new_edges[0],m.new_edges[1],m.new_edges[2],m.new_edges[3],t.node_slots,t.edge_slots,
      t.candidate_nodes,t.candidate_edges,t.retained_nodes,t.retained_edges};
    for(size_t q=0;q<sizeof(values)/sizeof(values[0])&&ok;++q)
      ok=fprintf(file,q?"\t%llu":"%llu",(unsigned long long)values[q])>=0;
    if(ok)ok=fputc('\n',file)!=EOF;
  }
  if(fclose(file))ok=false;return ok||fail(err,errc::io,0,"cannot write retained SPR transcript");
}
struct job_printer {
  char prefix[128]{};
  void integer(const char* key,uint64_t n) const {printf("%s%s\t%llu\n",prefix,key,(unsigned long long)n);}
  void seconds(const char* key,uint64_t ns) const {printf("%s%s_seconds\t%.9f\n",prefix,key,double(ns)/1e9);}
  void query(const retained_spr_query& q,retained_spr_mode mode) const {
    integer("score",q.score);integer("ua_score",q.ua_score);
    integer("allocation_delta",q.allocation_delta);integer("tracked_copy_delta_bytes",q.copy_delta);
#define QUERY(name) integer(#name,mode==retained_spr_mode::direct?q.direct.name:q.reassignment.name)
    QUERY(nodes);QUERY(edges);QUERY(leaves);QUERY(active_sites);QUERY(tiles);QUERY(dp_passes);
    QUERY(node_site_cells);QUERY(edge_site_cells);QUERY(leaf_lookups);QUERY(workspace_bytes);
#undef QUERY
#define LEAF(name) integer(#name,q.direct.name)
    LEAF(leaf_point_lookups);LEAF(leaf_cursor_initializations);LEAF(leaf_cursor_advances);LEAF(leaf_cursor_entries);
    LEAF(leaf_cursor_record_bytes);LEAF(leaf_cursor_capacity);LEAF(leaf_cursor_workspace_bytes);
#undef LEAF
#define GENOME(name) integer("genome_" #name,q.direct.genome.name);integer("leaf_projection_genome_" #name,q.direct.leaf_projection_genome.name)
    GENOME(branch_visits);GENOME(leaf_visits);GENOME(shared_subtrees_skipped);GENOME(shared_entries_skipped);
#undef GENOME
    seconds("snapshot",q.snapshot_ns);seconds("verification",q.verification_ns);seconds("initialize",q.initialize_ns);
    seconds("score",q.score_ns);seconds("total",q.total_ns);seconds("topology",q.direct.topology_ns);
    seconds("discovery",mode==retained_spr_mode::direct?q.direct.discovery_ns:q.reassignment.discovery_ns);
    seconds("direct_dp",q.direct.score_ns);
    seconds("leaf_projection",q.direct.leaf_projection_ns);seconds("internal_dp",q.direct.internal_dp_ns);
#define VERIFY(name) integer("verification_" #name,q.validation.name)
    VERIFY(nodes);VERIFY(edges);VERIFY(leaves);VERIFY(active_sites);VERIFY(score);VERIFY(ua_score);VERIFY(tiles);
    VERIFY(node_site_cells);VERIFY(edge_site_cells);VERIFY(workspace_bytes);
#undef VERIFY
#define GEOMETRY(name) integer(#name,q.name)
    GEOMETRY(projection_planned_bytes);GEOMETRY(projection_reserved_bytes);GEOMETRY(projection_index_bytes);GEOMETRY(projection_virtual_bytes);
    GEOMETRY(output_planned_bytes);GEOMETRY(output_reserved_bytes);GEOMETRY(output_index_bytes);GEOMETRY(output_virtual_bytes);
#undef GEOMETRY
  }
};
int run(const configuration& c) {
  error err{};auto failed=[&]{fprintf(stderr,"ogi_phylo_retained_spr: %s (code %u, offset %llu)\n",
    err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  uint64_t per_slot{},private_reserve{},reserve{};
  if(!checked_add(c.working_bytes,c.score_bytes,per_slot)||!checked_mul(c.count,per_slot,private_reserve)||
      !checked_add(c.source_bytes,c.controller_bytes,reserve)||!checked_add(reserve,private_reserve,reserve)||
      !checked_add(reserve,c.merge_bytes,reserve)||!checked_add(reserve,c.output_bytes,reserve)) {
    fail(err,errc::overflow,0,"retained SPR aggregate quota overflow");return failed();
  }
  if(reserve>c.aggregate_bytes){fail(err,errc::resource_limit,0,"retained SPR complete-workload quota exceeded");return failed();}
  memory_budget source_memory{c.source_bytes},controller{c.controller_bytes},merge_memory{c.merge_bytes},output_memory{c.output_bytes};
  const auto started=clock_ns();input_source input{};graph source{};
  load_options source_options{.memory=&source_memory,.storage=c.storage,.genomes=c.genomes,
    .workers=1,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4};
  if(!input.open(c.input,{},source_memory,err)||!load_native(input.view(),source_options,source,err)||
      !finalize_graph(source,source_options,err))return failed();
  const auto loaded=clock_ns();uint64_t source_leaves{};
  for(uint64_t i=0;i<source.nodes.size();++i)source_leaves+=source.nodes[i].kind==node_kind::leaf;
  if(source_leaves>c.max_leaves){fail(err,errc::resource_limit,0,"retained SPR source leaf cap exceeded");return failed();}
  tree_sampler sampler{};if(!sampler.initialize(source,source_options,err))return failed();
  const auto source_prepared=clock_ns();slot_owner slots{controller};
  buffer<sampling_job> samples{controller};buffer<spr_merge_job> initialization{controller};
  buffer<retained_spr_job> jobs{controller};buffer<working_fitch_job> final_scores{controller};
  if(!slots.initialize(size_t(c.count),c.working_bytes,c.score_bytes,err)||!samples.resize(size_t(c.count),err)||
      !initialization.resize(size_t(c.count),err)||!jobs.resize(size_t(c.count),err)||!final_scores.resize(size_t(c.count),err))return failed();
  sampling_batch_options batch_options{.memory=&controller,.workers=c.workers,.aggregate_owned_bytes=c.aggregate_bytes};
  sampling_executor executor{};if(!executor.initialize(size_t(c.count),batch_options,err))return failed();
  const auto prepared=clock_ns();
  for(size_t i=0;i<c.count;++i) {
    auto& s=slots.values[i];samples[i]={.id=c.start+i,.options={.memory=&s.working_memory,.storage=c.storage,.genomes=c.genomes},
      .view=&s.view,.mode=sampling_output_mode::source_view,.consume=true};
    initialization[i]={.sample=samples.data()+i,.working=&s.working};
    jobs[i]={.id=c.start+i,.working=&s.working,.memory=&s.score_memory,
      .options={.memory=&s.score_memory,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4},
      .algorithm=c.algorithm,.operation=c.operation,.mode=c.mode,.leaf_access=c.leaf_access,.trials=s.trials,.trial_capacity=64};
    final_scores[i]={.id=c.start+i,.input=&s.working,.memory=&s.score_memory,
      .options={.memory=&s.score_memory,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4},
      .algorithm=c.algorithm,.mode=working_fitch_mode::snapshot,.projection=&s.projection,.output=&s.output};
  }
  sampling_batch_metrics sampling{};if(!executor.run(sampler,c.seed,samples.data(),size_t(c.count),sampling,err))return failed();
  const auto sampled=clock_ns();sampling_spr_batch_metrics initialized{},trajectory{},publication{};
  spr_merge_options init{};init.spr.moves=0;init.capacity.additional_node_slots=c.operation.trials;
  if(!executor.run_spr_merge(sampler,init,initialization.data(),size_t(c.count),initialized,err))return failed();
  const auto initialized_at=clock_ns();
  if(!executor.run_retained_spr(jobs.data(),size_t(c.count),trajectory,err)) {
    for(size_t i=0;i<c.count;++i)printf("retained_spr_job_failure\t%llu\t%u\t%u\t%llu\n",
      (unsigned long long)jobs[i].id,unsigned(jobs[i].status),unsigned(jobs[i].problem.code),(unsigned long long)jobs[i].completed_trials);
    return failed();
  }
  const auto trajectory_done=clock_ns();
  if(!executor.run_working_fitch(final_scores.data(),size_t(c.count),publication,err))return failed();
  for(size_t i=0;i<c.count;++i)if(final_scores[i].score!=jobs[i].final_score||final_scores[i].ua_score!=jobs[i].final_ua_score) {
    fail(err,errc::invalid_graph,jobs[i].id,"chosen publication disagrees with retained score");return failed();
  }
  const auto assigned=clock_ns();merge_dag merged{};
  load_options merge_options{.memory=&merge_memory,.storage=c.storage,.genomes=c.genomes};
  if(!merged.initialize(merge_options,err))return failed();
  for(size_t i=0;i<c.count;++i)if(!merged.add(slots.values[i].output,err))return failed();
  const auto merged_at=clock_ns();graph output{};
  load_options output_options{.memory=&output_memory,.storage=c.storage,.genomes=c.genomes};
  if(!merged.snapshot(output,output_options,err))return failed();const auto snapshot_at=clock_ns();
  if(!validate_semantics(output,output_options,err))return failed();const auto validated=clock_ns();
  sampling_consumer_metrics consumer{};if(!consume_graph(output,consumer,err))return failed();const auto completed=clock_ns();
  struct rusage resource{};const bool have_resource=!getrusage(RUSAGE_SELF,&resource);
  printf("retained_spr_mode\t%s\nretained_spr_storage\t%s\nretained_spr_genomes\t%s\n",
    c.mode==retained_spr_mode::direct?"direct":"snapshot",c.storage==storage_backend::chain?"chain":"cdra",
    c.genomes==genome_mode::shared?"shared":"copied");
  printf("retained_spr_leaf_access\t%s\n",c.leaf_access==working_fitch_leaf_access::point?"point":"stream");
  integer("workers_requested",c.workers);integer("workers_used",trajectory.workers_used);
  integer("samples",c.count);integer("sample_start",c.start);integer("sample_seed",c.seed);
  integer("trials_per_sample",c.operation.trials);integer("spr_seed",c.operation.seed);integer("attempts",c.operation.attempts);
  integer("warmup_moves",0);integer("source_nodes",source.nodes.size());integer("source_edges",source.edges.size());integer("source_leaves",source_leaves);
  integer("source_encoded_bytes",input.metrics().source_bytes);integer("source_decoded_bytes",input.metrics().decoded_bytes);
  integer("source_preparations",1);integer("executor_preparations",1);integer("decoder_workers",1);
  integer("max_nodes",c.max_nodes);integer("max_leaves",c.max_leaves);integer("tile_sites",c.algorithm.tile_sites);
  integer("max_active_sites",c.algorithm.max_active_sites);integer("max_node_site_work",c.algorithm.max_node_site_work);
  integer("source_limit_bytes",c.source_bytes);integer("working_limit_bytes",c.working_bytes);integer("score_limit_bytes",c.score_bytes);
  integer("controller_limit_bytes",c.controller_bytes);integer("merge_limit_bytes",c.merge_bytes);integer("output_limit_bytes",c.output_bytes);
  integer("aggregate_limit_bytes",c.aggregate_bytes);integer("aggregate_reserved_bytes",reserve);
  integer("queue_bytes",sampling.queue_bytes);integer("worker_stack_bytes",sampling.stack_bytes);integer("frame_bytes",sampling.frame_bytes);
  integer("scope_bytes",sampling.scope_bytes);integer("runtime_control_bytes",sampling.control_bytes);integer("runtime_virtual_bytes",executor.metrics().virtual_bytes);
  auto batch=[&](const char* prefix,const sampling_spr_batch_metrics& value) {
    char key[128]{};auto scalar=[&](const char* name,uint64_t n){snprintf(key,sizeof(key),"%s_%s",prefix,name);integer(key,n);};
    scalar("submitted",value.submitted);scalar("succeeded",value.succeeded);scalar("failed",value.failed);scalar("cancelled",value.cancelled);
  };
  batch("initialization",initialized);batch("trajectory",trajectory);batch("publication",publication);
  uint64_t live{},peak{},scratch_peak{},allocations{},copies{};
  auto budget=[&](const char* prefix,const memory_budget& m) {
    live+=m.current();peak+=m.peak();scratch_peak+=m.scratch_peak();allocations+=m.allocation_count();copies+=m.tracked_copy_bytes();
    char key[192]{};auto field=[&](const char* name,uint64_t value){snprintf(key,sizeof(key),"%s_%s",prefix,name);integer(key,value);};
    field("limit_bytes",m.limit());field("owned_live_bytes",m.current());field("owned_peak_bytes",m.peak());field("scratch_peak_bytes",m.scratch_peak());
    field("allocation_count",m.allocation_count());field("tracked_copy_bytes",m.tracked_copy_bytes());
  };
  budget("source_budget",source_memory);budget("controller_budget",controller);budget("merge_budget",merge_memory);budget("output_budget",output_memory);
  uint64_t accepted{},ties{},worse{},queries{},attempts{},invalid{},score{},ua{},trajectory_work{},query_work{},proposal_work{},decision_work{};
  uint64_t working_planned{},working_reserved{},working_metadata{},working_index{},working_virtual{};
  uint64_t view_planned{},view_reserved{},view_metadata{},view_virtual{};
  uint64_t projection_planned{},projection_reserved{},projection_index{},projection_virtual{},publication_planned{},publication_reserved{},publication_index{},publication_virtual{};
  for(size_t i=0;i<c.count;++i) {
    const auto& j=jobs[i];const auto& s=slots.values[i];const auto& f=final_scores[i];
    char prefix[128]{};snprintf(prefix,sizeof(prefix),"job_%llu_working_budget",(unsigned long long)j.id);budget(prefix,s.working_memory);
    snprintf(prefix,sizeof(prefix),"job_%llu_score_budget",(unsigned long long)j.id);budget(prefix,s.score_memory);
    job_printer p{};snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_",(unsigned long long)j.id);
    printf("%sstatus\tsucceeded\n",p.prefix);p.integer("initial_score",j.initial.score);p.integer("initial_ua_score",j.initial.ua_score);
    p.integer("final_score",j.final_score);p.integer("final_ua_score",j.final_ua_score);p.integer("completed_trials",j.completed_trials);
    p.integer("accepted",j.accepted);p.integer("ties",j.ties);p.integer("worse",j.worse);p.integer("query_count",j.query_count);
    p.integer("initial_rng_state",j.initial_rng_state);p.integer("final_rng_state",j.final_rng_state);
    p.integer("initial_node_slots",j.initial_node_slots);p.integer("initial_edge_slots",j.initial_edge_slots);
    p.integer("node_slots",s.working.node_slots());p.integer("edge_slots",s.working.edge_slots());
    p.integer("retained_nodes",s.working.live_node_count());p.integer("retained_edges",s.working.live_edge_count());
    p.integer("allocation_delta",j.allocation_delta);p.integer("tracked_copy_delta_bytes",j.copy_delta);p.integer("trial_pending",s.working.trial_pending());
    p.seconds("initial_score",j.initial_score_ns);p.seconds("trials",j.trials_ns);p.seconds("validation",j.validation_ns);p.seconds("total",j.total_ns);
    const auto& sm=samples[i].sampling;
#define SAMPLE(name) p.integer(#name,sm.name)
    SAMPLE(selected_nodes);SAMPLE(selected_edges);SAMPLE(selected_mutations);SAMPLE(selected_alleles);SAMPLE(clades);SAMPLE(choice_groups);
    SAMPLE(rng_draws);SAMPLE(source_edges_examined);SAMPLE(selection_signature);
#undef SAMPLE
#define SAMPLE_CONSUMER(name) p.integer("consumer_" #name,samples[i].consumer.name)
    SAMPLE_CONSUMER(nodes);SAMPLE_CONSUMER(edges);SAMPLE_CONSUMER(leaves);SAMPLE_CONSUMER(samples);
    SAMPLE_CONSUMER(annotations);SAMPLE_CONSUMER(mutations);SAMPLE_CONSUMER(alleles);SAMPLE_CONSUMER(text_bytes);
    SAMPLE_CONSUMER(genome_entries);SAMPLE_CONSUMER(signature);
#undef SAMPLE_CONSUMER
    p.integer("validation_nodes",samples[i].validation.nodes);p.integer("validation_edges",samples[i].validation.edges);
    p.integer("validation_clades",samples[i].validation.clades);p.integer("validation_leaves",samples[i].validation.leaves);
    const auto& wm=s.working.metrics;
#define WORKING(name) p.integer("working_" #name,wm.name)
    WORKING(attempted);WORKING(accepted);WORKING(rejected);WORKING(budget_failures);WORKING(exhausted);
    WORKING(initial_nodes);WORKING(initial_edges);WORKING(live_nodes);WORKING(live_edges);WORKING(node_slots);WORKING(edge_slots);
    WORKING(planned_additional_node_slots);WORKING(inventory_growths);WORKING(inventory_copied_bytes);
    WORKING(planned_bytes);WORKING(reserved_bytes);WORKING(metadata_bytes);WORKING(working_index_bytes);WORKING(virtual_bytes);
    WORKING(trial_started);WORKING(trial_committed);WORKING(trial_rolled_back);WORKING(snapshot_calls);WORKING(snapshot_failures);
#undef WORKING
    p.seconds("working_trial_begin",wm.trial_begin_ns);p.seconds("working_trial_commit",wm.trial_commit_ns);p.seconds("working_trial_rollback",wm.trial_rollback_ns);
    snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_initial_query_",(unsigned long long)j.id);p.query(j.initial,c.mode);
    query_work+=j.initial.total_ns;
    for(uint64_t k=0;k<j.completed_trials;++k) {
      const auto& t=j.trials[k];const auto& m=t.move;
      snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_trial_%llu_",(unsigned long long)j.id,(unsigned long long)(k+1));
#define TRIAL(name) p.integer(#name,t.name)
      TRIAL(state_before);TRIAL(state_after);TRIAL(attempts);TRIAL(invalid_proposals);TRIAL(incumbent_score);TRIAL(incumbent_ua_score);
      TRIAL(candidate_score);TRIAL(candidate_ua_score);TRIAL(accepted);TRIAL(node_slots);TRIAL(edge_slots);
      TRIAL(candidate_nodes);TRIAL(candidate_edges);TRIAL(retained_nodes);TRIAL(retained_edges);
#undef TRIAL
#define MOVE(name) p.integer(#name,m.name)
      MOVE(src);MOVE(dst);MOVE(old_parent);MOVE(old_destination_parent);MOVE(new_parent);MOVE(bridge_child);MOVE(suppressed);MOVE(removed_count);MOVE(new_count);
#undef MOVE
      char key[40]{};for(unsigned q=0;q<4;++q){snprintf(key,sizeof(key),"removed_edge_%u",q);p.integer(key,m.removed_edges[q]);
        snprintf(key,sizeof(key),"new_edge_%u",q);p.integer(key,m.new_edges[q]);}
      p.seconds("proposal",t.proposal_ns);p.seconds("decision",t.decision_ns);
      snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_trial_%llu_query_",(unsigned long long)j.id,(unsigned long long)(k+1));p.query(t.query,c.mode);
      attempts+=t.attempts;invalid+=t.invalid_proposals;query_work+=t.query.total_ns;proposal_work+=t.proposal_ns;decision_work+=t.decision_ns;
    }
    snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_publication_",(unsigned long long)j.id);
    p.integer("score",f.score);p.integer("ua_score",f.ua_score);p.integer("mutations",f.reassignment.mutations);p.integer("alleles",f.reassignment.alleles);
    p.integer("active_sites",f.reassignment.active_sites);p.integer("node_site_cells",f.reassignment.node_site_cells);p.integer("edge_site_cells",f.reassignment.edge_site_cells);
    p.integer("allocation_delta",f.allocation_delta);p.integer("tracked_copy_delta_bytes",f.copy_delta);
#define VERIFY(name) p.integer("verification_" #name,f.validation.name)
    VERIFY(nodes);VERIFY(edges);VERIFY(leaves);VERIFY(active_sites);VERIFY(score);VERIFY(ua_score);VERIFY(tiles);
    VERIFY(node_site_cells);VERIFY(edge_site_cells);VERIFY(workspace_bytes);
#undef VERIFY
    p.seconds("snapshot",f.snapshot_ns);p.seconds("verification",f.verification_ns);p.seconds("initialize",f.initialize_ns);p.seconds("score",f.score_ns);p.seconds("total",f.total_ns);
    accepted+=j.accepted;ties+=j.ties;worse+=j.worse;queries+=j.query_count;score+=j.final_score;ua+=j.final_ua_score;trajectory_work+=j.total_ns;
    working_planned+=wm.planned_bytes;working_reserved+=wm.reserved_bytes;working_metadata+=wm.metadata_bytes;
    working_index+=wm.working_index_bytes;working_virtual+=wm.virtual_bytes;
    const auto view=s.view.pool_metrics();view_planned+=view.planned_bytes;view_reserved+=view.reserved_bytes;view_metadata+=view.metadata_bytes;view_virtual+=view.virtual_bytes;
    projection_planned+=s.projection.metrics.planned_bytes;projection_reserved+=s.projection.metrics.reserved_bytes;
    projection_index+=s.projection.genome_storage.index_bytes();projection_virtual+=s.projection.metrics.virtual_bytes;
    publication_planned+=s.output.metrics.planned_bytes;publication_reserved+=s.output.metrics.reserved_bytes;
    publication_index+=s.output.genome_storage.index_bytes();publication_virtual+=s.output.metrics.virtual_bytes;
  }
  integer("accepted",accepted);integer("ties",ties);integer("worse",worse);integer("query_count",queries);integer("valid_trials",accepted+ties+worse);
  integer("proposal_attempts",attempts);integer("invalid_proposals",invalid);integer("score",score);integer("ua_score",ua);
  integer("owned_live_bytes",live);integer("owned_peak_upper_bound_bytes",peak);integer("scratch_peak_upper_bound_bytes",scratch_peak);
  integer("allocation_count",allocations);integer("tracked_copy_bytes",copies);
#define GEOMETRY(prefix) integer(#prefix "_planned_bytes",prefix##_planned);integer(#prefix "_reserved_bytes",prefix##_reserved);integer(#prefix "_index_bytes",prefix##_index);integer(#prefix "_virtual_bytes",prefix##_virtual)
  GEOMETRY(working);GEOMETRY(projection);GEOMETRY(publication);
#undef GEOMETRY
  integer("working_metadata_bytes",working_metadata);integer("view_planned_bytes",view_planned);integer("view_reserved_bytes",view_reserved);
  integer("view_metadata_bytes",view_metadata);integer("view_index_bytes",0);integer("view_virtual_bytes",view_virtual);
  auto graph_geometry=[&](const char* prefix,const auto& g) {
    char key[96]{};auto field=[&](const char* name,uint64_t n){snprintf(key,sizeof(key),"%s_%s",prefix,name);integer(key,n);};
    field("planned_bytes",g.metrics.planned_bytes);field("reserved_bytes",g.metrics.reserved_bytes);field("metadata_bytes",g.metrics.metadata_bytes);
    field("index_bytes",g.genome_storage.index_bytes());field("virtual_bytes",g.metrics.virtual_bytes);
  };
  graph_geometry("source",source);graph_geometry("output",output);
  integer("merge_planned_bytes",merged.metrics.planned_bytes);integer("merge_reserved_bytes",merged.metrics.reserved_bytes);
  integer("merge_metadata_bytes",merged.metrics.metadata_bytes);integer("merge_index_bytes",merged.metrics.index_bytes);integer("merge_virtual_bytes",merged.metrics.virtual_bytes);
  integer("merge_graphs_added",merged.metrics.graphs_added);integer("merge_source_nodes",merged.metrics.source_nodes);integer("merge_source_edges",merged.metrics.source_edges);
  integer("merge_duplicate_nodes",merged.metrics.duplicate_nodes);integer("merge_duplicate_edges",merged.metrics.duplicate_edges);
#define CONSUMER(name) integer("consumer_" #name,consumer.name)
  CONSUMER(nodes);CONSUMER(edges);CONSUMER(leaves);CONSUMER(samples);CONSUMER(annotations);CONSUMER(mutations);CONSUMER(alleles);CONSUMER(text_bytes);CONSUMER(genome_entries);CONSUMER(signature);
#undef CONSUMER
  seconds("source_load",loaded-started);seconds("source_prepare",source_prepared-loaded);seconds("runtime_prepare",prepared-source_prepared);
  seconds("sampling",sampled-prepared);seconds("working_initialize",initialized_at-sampled);seconds("trajectory",trajectory_done-initialized_at);
  seconds("publication",assigned-trajectory_done);seconds("merge",merged_at-assigned);seconds("snapshot",snapshot_at-merged_at);
  seconds("validation",validated-snapshot_at);seconds("consumer",completed-validated);seconds("total",completed-started);
  seconds("trajectory_work",trajectory_work);seconds("query_work",query_work);seconds("proposal_work",proposal_work);seconds("decision_work",decision_work);
  if(have_resource) {
    integer("peak_rss_kib",uint64_t(resource.ru_maxrss));integer("minor_faults",uint64_t(resource.ru_minflt));integer("major_faults",uint64_t(resource.ru_majflt));
    integer("voluntary_context_switches",uint64_t(resource.ru_nvcsw));integer("involuntary_context_switches",uint64_t(resource.ru_nivcsw));
    seconds("user",uint64_t(resource.ru_utime.tv_sec)*1000000000+uint64_t(resource.ru_utime.tv_usec)*1000);
    seconds("system",uint64_t(resource.ru_stime.tv_sec)*1000000000+uint64_t(resource.ru_stime.tv_usec)*1000);
  }
  if(!export_results(c,slots,jobs.data(),output,controller,err))return failed();return 0;
}
}
int main(int argc,char** argv){configuration config{};if(!parse(argc,argv,config)){usage(stderr);return 2;}return run(config);}
