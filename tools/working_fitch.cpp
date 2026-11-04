#include <ogi_phylo/input.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <stdio.h>
#include <sys/resource.h>

using namespace ogi_phylo;
namespace {
struct configuration {
  const char* input{};const char* prefix{};
  working_fitch_mode mode{working_fitch_mode::direct};
  storage_backend storage{storage_backend::chain};genome_mode genomes{genome_mode::shared};
  spr_merge_options operation{};fitch_options algorithm{};
  uint64_t count{4},start{12},seed{1979};uint32_t workers{1};
  uint64_t source_bytes{uint64_t{512}<<20},working_bytes{uint64_t{128}<<20},score_bytes{uint64_t{512}<<20};
  uint64_t controller_bytes{uint64_t{64}<<20},aggregate_bytes{uint64_t{4}<<30};
  uint64_t max_nodes{100000},max_leaves{10000};
};
void usage(FILE* out) {
  fprintf(out,"usage: ogi_phylo_working_fitch [options] NATIVE.pb\n"
    "  --mode direct|snapshot --storage chain|cdra --genomes shared|copied --workers N (1..64)\n"
    "  --samples N (1..64; default4) --sample-start N (12) --sample-seed N (1979)\n"
    "  --moves N (0..64; default4) --spr-seed N (2718) --attempts N (1000)\n"
    "  --source-bytes N --working-bytes N --score-bytes N --controller-bytes N --aggregate-bytes N\n"
    "  --max-nodes N (100000) --max-leaves N (10000) --tile-sites N (16)\n"
    "  --max-active-sites N (1000000) --max-node-site-work N (1000000000)\n"
    "  --save-prefix PATH exclusive PATH.ID.working.pb, optional PATH.ID.fitch.pb, PATH.moves.tsv AFTER timers\n");
}
bool number(const char* text,uint64_t& out) {
  if(!text||!*text)return false;
  return ogi::parse_decimal_u64(ogi::string_view{text},out);
}
bool parse(int argc,char** argv,configuration& c) {
  for(int i=1;i<argc;++i) {
    const char* key=argv[i];if(*key!='-'){if(c.input)return false;c.input=key;continue;}
    if(i+1>=argc)return false;const char* value=argv[++i];
    if(!strcmp(key,"--mode")) {
      if(!strcmp(value,"direct"))c.mode=working_fitch_mode::direct;
      else if(!strcmp(value,"snapshot"))c.mode=working_fitch_mode::snapshot;else return false;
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
      else if(!strcmp(key,"--moves"))c.operation.spr.moves=n;
      else if(!strcmp(key,"--spr-seed"))c.operation.spr.seed=n;
      else if(!strcmp(key,"--attempts"))c.operation.spr.attempts=n;
      else if(!strcmp(key,"--source-bytes"))c.source_bytes=n;
      else if(!strcmp(key,"--working-bytes"))c.working_bytes=n;
      else if(!strcmp(key,"--score-bytes"))c.score_bytes=n;
      else if(!strcmp(key,"--controller-bytes"))c.controller_bytes=n;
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
  return c.input&&c.count&&c.count<=64&&c.operation.spr.moves<=64&&c.operation.spr.attempts&&
    c.source_bytes&&c.working_bytes&&c.score_bytes&&c.controller_bytes&&c.aggregate_bytes&&
    c.max_nodes&&c.max_nodes<=100000&&c.max_leaves&&c.max_leaves<=10000&&c.algorithm.tile_sites&&
    checked_add(c.start,c.count-1,end);
}
void integer(const char* key,uint64_t n){printf("working_fitch_%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t ns){printf("working_fitch_%s_seconds\t%.9f\n",key,double(ns)/1e9);}
struct slot {
  memory_budget working_memory,score_memory;
  sampled_tree_view view{};working_tree working{};graph projection{},output{};spr_result moves[64]{};
  slot(uint64_t working_bytes,uint64_t score_bytes):working_memory{working_bytes},score_memory{score_bytes}{}
};
struct slot_owner {
  memory_budget& controller;slot* values{};size_t count{};
  ~slot_owner(){if(values){for(size_t i=count;i;i--)values[i-1].~slot();controller.deallocate(values);}}
  bool initialize(size_t n,uint64_t working_bytes,uint64_t score_bytes,error& err) {
    uint64_t size{};if(!checked_mul(n,sizeof(slot),size)||size>__SIZE_MAX__)return fail(err,errc::overflow,0,"working Fitch slot span overflow");
    values=static_cast<slot*>(controller.allocate(size_t(size),err));if(!values)return false;
    for(;count<n;++count)::new(static_cast<void*>(values+count))slot{working_bytes,score_bytes};return true;
  }
};
bool make_path(buffer<char>& name,const char* prefix,uint64_t id,const char* suffix,error& err) {
  uint64_t size{};if(!checked_add(strlen(prefix),strlen(suffix)+32,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"working Fitch export path overflow");
  if(!name.resize(size_t(size),err))return false;
  char digits[20]{};
  const auto used=ogi::try_format_decimal_u64(digits,sizeof(digits),id);
  if(!used)return fail(err,errc::overflow,0,"working Fitch export path overflow");
  const ogi::string_view fragments[]{{prefix,strlen(prefix)},{".",1},{digits,*used},{".",1},{suffix,strlen(suffix)}};
  return bool(ogi::try_build_c_string(name.data(),name.size(),fragments,5))||
    fail(err,errc::overflow,0,"working Fitch export path overflow");
}
bool export_results(const configuration& c,const slot_owner& slots,const spr_merge_job* variants,
                    memory_budget& controller,error& err) {
  if(!c.prefix)return true;buffer<char> name{controller,true};
  for(size_t i=0;i<c.count;++i) {
    const auto& slot=slots.values[i];
    if(!make_path(name,c.prefix,c.start+i,"working.pb",err))return false;
    if(c.mode==working_fitch_mode::snapshot) {
      if(!save_native(slot.projection,name.data(),controller,err)||
          !make_path(name,c.prefix,c.start+i,"fitch.pb",err)||!save_native(slot.output,name.data(),controller,err))return false;
    } else {
      // Proof-only owned graph and memory are created AFTER every measured
      // timer/resource/copy snapshot. The scoring path itself owns no graph.
      memory_budget proof_memory{c.score_bytes};graph proof{};
      const auto& source=*slot.working.source();
      load_options options{.memory=&proof_memory,.storage=c.storage,.genomes=c.genomes,
        .root_boundary={&source.genome_storage,source.nodes[source.root].genome}};
      if(!slot.working.snapshot(proof,options,err)||!slot.working.verify_snapshot(proof,err)||
          !validate_semantics(proof,options,err)||!save_native(proof,name.data(),controller,err))return false;
    }
  }
  uint64_t size{};if(!checked_add(strlen(c.prefix),11,size)||size>__SIZE_MAX__||!name.resize(size_t(size),err))return false;
  const ogi::string_view fragments[]{{c.prefix,strlen(c.prefix)},{".moves.tsv",10}};
  if(!ogi::try_build_c_string(name.data(),name.size(),fragments,2))
    return fail(err,errc::overflow,0,"working Fitch export path overflow");
  FILE* file=fopen(name.data(),"wx");
  if(!file)return fail(err,errc::io,0,"cannot exclusively create working Fitch transcript");
  bool ok=fprintf(file,"id\tstep\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n")>=0;
  for(size_t i=0;i<c.count&&ok;++i)for(uint64_t k=0;k<variants[i].completed_moves&&ok;++k) {
    const auto& m=variants[i].moves[k];
    ok=fprintf(file,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\n",
      (unsigned long long)(c.start+i),(unsigned long long)(k+1),(unsigned long long)m.src,(unsigned long long)m.dst,
      (unsigned long long)m.old_parent,(unsigned long long)m.old_destination_parent,(unsigned long long)m.new_parent,
      (unsigned long long)m.bridge_child,unsigned(m.suppressed))>=0;
  }
  if(fclose(file))ok=false;return ok||fail(err,errc::io,0,"cannot write working Fitch transcript");
}
int run(const configuration& c) {
  error err{};auto failed=[&]{fprintf(stderr,"ogi_phylo_working_fitch: %s (code %u, offset %llu)\n",
    err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  uint64_t per_slot{},private_reserve{},reserve{};
  if(!checked_add(c.working_bytes,c.score_bytes,per_slot)||!checked_mul(c.count,per_slot,private_reserve)||
      !checked_add(c.source_bytes,c.controller_bytes,reserve)||!checked_add(reserve,private_reserve,reserve)) {
    fail(err,errc::overflow,0,"working Fitch aggregate quota overflow");return failed();
  }
  if(reserve>c.aggregate_bytes){fail(err,errc::resource_limit,0,"working Fitch complete-workload quota exceeded");return failed();}
  memory_budget source_memory{c.source_bytes},controller{c.controller_bytes};
  const auto started=clock_ns();input_source input{};graph source{};
  load_options source_options{.memory=&source_memory,.storage=c.storage,.genomes=c.genomes,
    .workers=1,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4};
  if(!input.open(c.input,{},source_memory,err)||!load_native(input.view(),source_options,source,err)||
      !finalize_graph(source,source_options,err))return failed();
  const auto loaded=clock_ns();uint64_t source_leaves{};
  for(uint64_t i=0;i<source.nodes.size();++i)source_leaves+=source.nodes[i].kind==node_kind::leaf;
  if(source_leaves>c.max_leaves){fail(err,errc::resource_limit,0,"working Fitch bounded source leaf cap exceeded");return failed();}
  tree_sampler sampler{};if(!sampler.initialize(source,source_options,err))return failed();
  const auto source_prepared=clock_ns();slot_owner slots{controller};
  buffer<sampling_job> samples{controller};buffer<spr_merge_job> variants{controller};buffer<working_fitch_job> scores{controller};
  if(!slots.initialize(size_t(c.count),c.working_bytes,c.score_bytes,err)||!samples.resize(size_t(c.count),err)||
      !variants.resize(size_t(c.count),err)||!scores.resize(size_t(c.count),err))return failed();
  sampling_batch_options batch_options{.memory=&controller,.workers=c.workers,.aggregate_owned_bytes=c.aggregate_bytes};
  sampling_executor executor{};if(!executor.initialize(size_t(c.count),batch_options,err))return failed();
  const auto prepared=clock_ns();
  for(size_t i=0;i<c.count;++i) {
    auto& s=slots.values[i];samples[i]={.id=c.start+i,
      .options={.memory=&s.working_memory,.storage=c.storage,.genomes=c.genomes},
      .view=&s.view,.mode=sampling_output_mode::source_view,.consume=true};
    variants[i]={.sample=samples.data()+i,.working=&s.working,.moves=s.moves,.move_capacity=size_t(c.operation.spr.moves)};
    scores[i]={.id=c.start+i,.input=&s.working,.memory=&s.score_memory,
      .options={.memory=&s.score_memory,.storage=c.storage,.genomes=c.genomes,
        .max_nodes=c.max_nodes+64,.max_edges=c.max_nodes+64},.algorithm=c.algorithm,.mode=c.mode,
      .projection=c.mode==working_fitch_mode::snapshot?&s.projection:nullptr,
      .output=c.mode==working_fitch_mode::snapshot?&s.output:nullptr};
  }
  sampling_batch_metrics sampling{};if(!executor.run(sampler,c.seed,samples.data(),size_t(c.count),sampling,err))return failed();
  const auto sampled=clock_ns();sampling_spr_batch_metrics variant_batch{},score_batch{};
  if(!executor.run_spr_merge(sampler,c.operation,variants.data(),size_t(c.count),variant_batch,err))return failed();
  const auto variants_done=clock_ns();
  if(!executor.run_working_fitch(scores.data(),size_t(c.count),score_batch,err)) {
    for(size_t i=0;i<c.count;++i)printf("working_fitch_job_failure\t%llu\t%u\t%u\n",
      (unsigned long long)scores[i].id,unsigned(scores[i].status),unsigned(scores[i].problem.code));return failed();
  }
  const auto completed=clock_ns();
  printf("working_fitch_mode\t%s\nworking_fitch_storage\t%s\nworking_fitch_genomes\t%s\n",
    c.mode==working_fitch_mode::direct?"direct":"snapshot",c.storage==storage_backend::chain?"chain":"cdra",
    c.genomes==genome_mode::shared?"shared":"copied");
  integer("workers_requested",c.workers);integer("workers_used",score_batch.workers_used);
  integer("samples",c.count);integer("sample_start",c.start);integer("sample_seed",c.seed);
  integer("moves_per_sample",c.operation.spr.moves);integer("spr_seed",c.operation.spr.seed);integer("attempts",c.operation.spr.attempts);
  integer("source_nodes",source.nodes.size());integer("source_edges",source.edges.size());integer("source_leaves",source_leaves);
  integer("source_encoded_bytes",input.metrics().source_bytes);integer("source_decoded_bytes",input.metrics().decoded_bytes);
  integer("source_preparations",1);integer("executor_preparations",1);integer("decoder_workers",1);
  integer("max_nodes",c.max_nodes);integer("max_leaves",c.max_leaves);integer("tile_sites",c.algorithm.tile_sites);
  integer("max_active_sites",c.algorithm.max_active_sites);integer("max_node_site_work",c.algorithm.max_node_site_work);
  integer("source_limit_bytes",c.source_bytes);integer("working_limit_bytes",c.working_bytes);integer("score_limit_bytes",c.score_bytes);
  integer("controller_limit_bytes",c.controller_bytes);integer("aggregate_limit_bytes",c.aggregate_bytes);integer("aggregate_reserved_bytes",reserve);
  integer("queue_bytes",sampling.queue_bytes);integer("worker_stack_bytes",sampling.stack_bytes);integer("frame_bytes",sampling.frame_bytes);
  integer("scope_bytes",sampling.scope_bytes);integer("runtime_control_bytes",sampling.control_bytes);integer("runtime_virtual_bytes",executor.metrics().virtual_bytes);
  integer("variant_submitted",variant_batch.submitted);integer("variant_succeeded",variant_batch.succeeded);
  integer("variant_failed",variant_batch.failed);integer("variant_cancelled",variant_batch.cancelled);
  integer("score_submitted",score_batch.submitted);integer("score_succeeded",score_batch.succeeded);
  integer("score_failed",score_batch.failed);integer("score_cancelled",score_batch.cancelled);
  uint64_t live{},peak{},scratch_peak{},allocations{},copies{};
  auto budget=[&](const char* prefix,const memory_budget& m) {
    live+=m.current();peak+=m.peak();scratch_peak+=m.scratch_peak();allocations+=m.allocation_count();copies+=m.tracked_copy_bytes();
    char key[160]{};auto field=[&](const char* name,uint64_t value){snprintf(key,sizeof(key),"%s_%s",prefix,name);integer(key,value);};
    field("limit_bytes",m.limit());field("owned_live_bytes",m.current());field("owned_peak_bytes",m.peak());field("scratch_peak_bytes",m.scratch_peak());
    field("allocation_count",m.allocation_count());field("tracked_copy_bytes",m.tracked_copy_bytes());
  };
  budget("source_budget",source_memory);budget("controller_budget",controller);
  uint64_t score_sum{},ua_sum{},score_work{},snapshot_work{},verification_work{},initialize_work{},variant_work{};
  uint64_t topology_work{},discovery_work{},working_planned{},working_reserved{},working_metadata{},working_index{},working_virtual{};
  uint64_t view_planned{},view_reserved{},view_metadata{},view_virtual{};
  uint64_t projection_planned{},projection_reserved{},projection_index{},projection_virtual{},output_planned{},output_reserved{},output_index{},output_virtual{};
  for(size_t i=0;i<c.count;++i) {
    const auto& j=scores[i];const auto& v=variants[i];const auto& s=slots.values[i];
    char budget_prefix[80]{};snprintf(budget_prefix,sizeof(budget_prefix),"job_%llu_working_budget",(unsigned long long)j.id);budget(budget_prefix,s.working_memory);
    snprintf(budget_prefix,sizeof(budget_prefix),"job_%llu_score_budget",(unsigned long long)j.id);budget(budget_prefix,s.score_memory);
    char key[192]{},prefix[96]{};auto scalar=[&](const char* name,uint64_t value){snprintf(key,sizeof(key),"%s%s",prefix,name);printf("%s\t%llu\n",key,(unsigned long long)value);};
    auto duration=[&](const char* name,uint64_t ns){snprintf(key,sizeof(key),"%s%s_seconds",prefix,name);printf("%s\t%.9f\n",key,double(ns)/1e9);};
    snprintf(prefix,sizeof(prefix),"sample_%llu_",(unsigned long long)j.id);snprintf(key,sizeof(key),"%sstatus",prefix);printf("%s\tsucceeded\n",key);
#define SAMPLE(name) scalar(#name,samples[i].sampling.name)
    SAMPLE(selected_nodes);SAMPLE(selected_edges);SAMPLE(selected_mutations);SAMPLE(selected_alleles);SAMPLE(clades);SAMPLE(choice_groups);SAMPLE(rng_draws);SAMPLE(source_edges_examined);SAMPLE(selection_signature);
#undef SAMPLE
    scalar("validation_nodes",samples[i].validation.nodes);scalar("validation_edges",samples[i].validation.edges);scalar("validation_clades",samples[i].validation.clades);scalar("validation_leaves",samples[i].validation.leaves);
#define CONSUMER(name) scalar("consumer_" #name,samples[i].consumer.name)
    CONSUMER(nodes);CONSUMER(edges);CONSUMER(leaves);CONSUMER(samples);CONSUMER(annotations);CONSUMER(mutations);CONSUMER(alleles);CONSUMER(text_bytes);CONSUMER(genome_entries);CONSUMER(signature);
#undef CONSUMER
    snprintf(prefix,sizeof(prefix),"sample_%llu_spr_",(unsigned long long)j.id);snprintf(key,sizeof(key),"%sstatus",prefix);printf("%s\tsucceeded\n",key);
    scalar("initial_rng_state",v.initial_rng_state);scalar("final_rng_state",v.final_rng_state);scalar("completed_moves",v.completed_moves);
    scalar("allocation_delta",v.allocation_delta);scalar("tracked_copy_delta_bytes",v.copy_delta);scalar("working_released",0);
#define WORKING(name) scalar("working_" #name,v.spr.name)
    WORKING(attempted);WORKING(accepted);WORKING(rejected);WORKING(budget_failures);WORKING(exhausted);WORKING(local_checks);WORKING(ancestor_steps);
    WORKING(initial_nodes);WORKING(initial_edges);WORKING(live_nodes);WORKING(live_edges);WORKING(node_slots);WORKING(edge_slots);
    WORKING(planned_additional_node_slots);WORKING(inventory_growths);WORKING(inventory_copied_bytes);WORKING(planned_bytes);WORKING(reserved_bytes);WORKING(metadata_bytes);WORKING(virtual_bytes);WORKING(snapshot_calls);WORKING(snapshot_failures);WORKING(snapshot_plan_bytes);
#undef WORKING
    duration("initialize",v.initialize_ns);duration("moves",v.moves_ns);duration("validation",v.validation_ns);duration("total",v.total_ns);
    for(uint64_t k=0;k<v.completed_moves;++k) {
      const auto& m=v.moves[k];snprintf(prefix,sizeof(prefix),"sample_%llu_spr_move_%llu_",(unsigned long long)j.id,(unsigned long long)(k+1));
#define MOVE(name) scalar(#name,m.name)
      MOVE(src);MOVE(dst);MOVE(old_parent);MOVE(old_destination_parent);MOVE(new_parent);MOVE(bridge_child);MOVE(suppressed);MOVE(removed_count);MOVE(new_count);
#undef MOVE
      char name[40]{};for(unsigned q=0;q<m.removed_count;++q){snprintf(name,sizeof(name),"removed_edge_%u",q);scalar(name,m.removed_edges[q]);}
      for(unsigned q=0;q<m.new_count;++q){snprintf(name,sizeof(name),"new_edge_%u",q);scalar(name,m.new_edges[q]);}
    }
    snprintf(prefix,sizeof(prefix),"sample_%llu_fitch_",(unsigned long long)j.id);snprintf(key,sizeof(key),"%sstatus",prefix);printf("%s\tsucceeded\n",key);
    scalar("score",j.score);scalar("ua_score",j.ua_score);scalar("allocation_delta",j.allocation_delta);scalar("tracked_copy_delta_bytes",j.copy_delta);
    scalar("node_slots",s.working.node_slots());scalar("edge_slots",s.working.edge_slots());
#define QUERY(name) scalar(#name,c.mode==working_fitch_mode::direct?j.direct.name:j.reassignment.name)
    QUERY(nodes);QUERY(edges);QUERY(leaves);QUERY(active_sites);QUERY(tiles);QUERY(dp_passes);QUERY(node_site_cells);QUERY(edge_site_cells);QUERY(leaf_lookups);QUERY(workspace_bytes);
#undef QUERY
    duration("snapshot",j.snapshot_ns);duration("verification",j.verification_ns);duration("initialize",j.initialize_ns);duration("score",j.score_ns);duration("total",j.total_ns);
    duration("topology",j.direct.topology_ns);duration("discovery",c.mode==working_fitch_mode::direct?j.direct.discovery_ns:j.reassignment.discovery_ns);
#define VALIDATION(name) scalar("validation_" #name,j.validation.name)
    VALIDATION(nodes);VALIDATION(edges);VALIDATION(leaves);VALIDATION(active_sites);VALIDATION(score);VALIDATION(ua_score);VALIDATION(tiles);VALIDATION(node_site_cells);VALIDATION(edge_site_cells);VALIDATION(workspace_bytes);
#undef VALIDATION
    score_sum+=j.score;ua_sum+=j.ua_score;score_work+=j.score_ns;snapshot_work+=j.snapshot_ns;verification_work+=j.verification_ns;
    initialize_work+=j.initialize_ns;variant_work+=v.total_ns;topology_work+=j.direct.topology_ns;
    discovery_work+=c.mode==working_fitch_mode::direct?j.direct.discovery_ns:j.reassignment.discovery_ns;
    working_planned+=v.spr.planned_bytes;working_reserved+=v.spr.reserved_bytes;working_metadata+=v.spr.metadata_bytes;working_index+=v.spr.working_index_bytes;working_virtual+=v.spr.virtual_bytes;
    const auto view=s.view.pool_metrics();view_planned+=view.planned_bytes;view_reserved+=view.reserved_bytes;view_metadata+=view.metadata_bytes;view_virtual+=view.virtual_bytes;
    projection_planned+=s.projection.metrics.planned_bytes;projection_reserved+=s.projection.metrics.reserved_bytes;
    projection_index+=s.projection.genome_storage.index_bytes();projection_virtual+=s.projection.metrics.virtual_bytes;
    output_planned+=s.output.metrics.planned_bytes;output_reserved+=s.output.metrics.reserved_bytes;
    output_index+=s.output.genome_storage.index_bytes();output_virtual+=s.output.metrics.virtual_bytes;
  }
  integer("score",score_sum);integer("ua_score",ua_sum);integer("owned_live_bytes",live);integer("owned_peak_upper_bound_bytes",peak);
  integer("scratch_peak_upper_bound_bytes",scratch_peak);integer("allocation_count",allocations);integer("tracked_copy_bytes",copies);
  integer("working_planned_bytes",working_planned);integer("working_reserved_bytes",working_reserved);integer("working_metadata_bytes",working_metadata);integer("working_index_bytes",working_index);integer("working_virtual_bytes",working_virtual);
  integer("view_planned_bytes",view_planned);integer("view_reserved_bytes",view_reserved);integer("view_metadata_bytes",view_metadata);integer("view_index_bytes",0);integer("view_virtual_bytes",view_virtual);
  integer("projection_planned_bytes",projection_planned);integer("projection_reserved_bytes",projection_reserved);integer("projection_index_bytes",projection_index);integer("projection_virtual_bytes",projection_virtual);
  integer("output_planned_bytes",output_planned);integer("output_reserved_bytes",output_reserved);integer("output_index_bytes",output_index);integer("output_virtual_bytes",output_virtual);
  integer("source_planned_bytes",source.metrics.planned_bytes);integer("source_reserved_bytes",source.metrics.reserved_bytes);integer("source_metadata_bytes",source.metrics.metadata_bytes);integer("source_index_bytes",source.genome_storage.index_bytes());integer("source_virtual_bytes",source.metrics.virtual_bytes);
  seconds("source_load",loaded-started);seconds("source_prepare",source_prepared-loaded);seconds("runtime_prepare",prepared-source_prepared);
  seconds("sampling",sampled-prepared);seconds("variants",variants_done-sampled);seconds("scoring",completed-variants_done);seconds("total",completed-started);
  seconds("score_work",score_work);seconds("snapshot_work",snapshot_work);seconds("verification_work",verification_work);
  seconds("initialize_work",initialize_work);seconds("variant_work",variant_work);seconds("topology_work",topology_work);seconds("discovery_work",discovery_work);
  struct rusage usage{};if(!getrusage(RUSAGE_SELF,&usage)) {
    integer("peak_rss_kib",uint64_t(usage.ru_maxrss));integer("minor_faults",uint64_t(usage.ru_minflt));integer("major_faults",uint64_t(usage.ru_majflt));
    integer("voluntary_context_switches",uint64_t(usage.ru_nvcsw));integer("involuntary_context_switches",uint64_t(usage.ru_nivcsw));
    seconds("user",uint64_t(usage.ru_utime.tv_sec)*1000000000+uint64_t(usage.ru_utime.tv_usec)*1000);
    seconds("system",uint64_t(usage.ru_stime.tv_sec)*1000000000+uint64_t(usage.ru_stime.tv_usec)*1000);
  }
  if(!export_results(c,slots,variants.data(),controller,err))return failed();return 0;
}
}
int main(int argc,char** argv){configuration config{};if(!parse(argc,argv,config)){usage(stderr);return 2;}return run(config);}
