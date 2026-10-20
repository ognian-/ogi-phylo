// Campaign44/45/46: paired native Fitch, not a resident/SPR workload.
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,aggregate=2048*mib,all_limits=1344*mib;
enum class comparison_kind {emission,candidate_events,bulk_leaves};
struct configuration {const char* input{};const char* prefix{};storage_backend storage{storage_backend::chain};uint32_t workers{};comparison_kind comparison{};};
bool parse(int argc,char** argv,configuration& c){bool storage{},comparison{};
 for(int i=1;i<argc;++i){const auto* key=argv[i];if(++i==argc)return false;const auto* value=argv[i];
  if(!strcmp(key,"--input")){if(c.input)return false;c.input=value;}
  else if(!strcmp(key,"--export-prefix")){if(c.prefix)return false;c.prefix=value;}
  else if(!strcmp(key,"--storage")){if(storage)return false;storage=true;if(!strcmp(value,"chain"))c.storage=storage_backend::chain;else if(!strcmp(value,"cdra"))c.storage=storage_backend::cdra;else return false;}
  else if(!strcmp(key,"--workers")){if(c.workers)return false;if(!strcmp(value,"1"))c.workers=1;else if(!strcmp(value,"4"))c.workers=4;else return false;}
  else if(!strcmp(key,"--comparison")){if(comparison)return false;comparison=true;if(!strcmp(value,"candidate-events"))c.comparison=comparison_kind::candidate_events;else if(!strcmp(value,"bulk-leaves"))c.comparison=comparison_kind::bulk_leaves;else if(strcmp(value,"emission"))return false;}else return false;
 }return c.input&&c.prefix&&c.workers&&storage;
}
void number(const char* key,uint64_t n){printf("%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t ns){printf("%s_seconds\t%.9f\n",key,double(ns)/1e9);}
bool read_source(const char* path,graph& g,const load_options& o,error& err){input_source input{};
 return input.open(path,{},*o.memory,err)&&load_native(input.view(),o,g,err)&&finalize_graph(g,o,err);}
inline bool same_text(const graph& a,text_ref x,const graph& b,text_ref y) {
  if(x.size!=y.size)return false;
  for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;
  return true;
}
inline bool same_genome(const graph& a,uint64_t x,const graph& b,uint64_t y) {
  auto ac=a.genome_storage.begin(a.nodes[x].genome),bc=b.genome_storage.begin(b.nodes[y].genome);
  for(;;){genome_entry ae{},be{};const auto ah=a.genome_storage.next(ac,ae),bh=b.genome_storage.next(bc,be);
    if(ah!=bh)return false;if(!ah)return true;if(ae.position!=be.position||ae.base!=be.base)return false;}
}
inline uint32_t float_bits(float value){uint32_t result{};memcpy(&result,&value,sizeof(result));return result;}
inline bool same_node_payload(const graph& a,uint64_t x,const graph& b,uint64_t y,bool source_ids=true) {
  const auto& u=a.nodes[x];const auto& v=b.nodes[y];
  if((source_ids&&u.source_id!=v.source_id)||u.kind!=v.kind||u.compat_sample_present!=v.compat_sample_present||
     u.sample_count!=v.sample_count||u.annotation_count!=v.annotation_count||
     !same_text(a,u.label,b,v.label)||!same_text(a,u.compat_sample,b,v.compat_sample)||!same_genome(a,x,b,y))return false;
  for(uint64_t i=0;i<u.sample_count;++i)if(!same_text(a,a.samples[u.samples_begin+i],b,b.samples[v.samples_begin+i]))return false;
  for(uint64_t i=0;i<u.annotation_count;++i)if(!same_text(a,a.annotations[u.annotations_begin+i],b,b.annotations[v.annotations_begin+i]))return false;
  return true;
}
inline bool same_edge_payload(const graph& a,uint64_t x,const graph& b,uint64_t y,bool source_ids=true) {
  const auto& u=a.edges[x];const auto& v=b.edges[y];
  if((source_ids&&u.source_id!=v.source_id)||u.clade!=v.clade||float_bits(u.weight)!=float_bits(v.weight)||u.mutation_count!=v.mutation_count)return false;
  for(uint64_t i=0;i<u.mutation_count;++i){const auto& m=a.mutations[u.mutation_begin+i];const auto& n=b.mutations[v.mutation_begin+i];
    if(m.position!=n.position||m.parent!=n.parent||m.reference!=n.reference||m.has_reference!=n.has_reference||m.allele_count!=n.allele_count||
       !same_text(a,m.chromosome,b,n.chromosome))return false;
    for(uint64_t k=0;k<m.allele_count;++k)if(a.alleles[m.alleles_begin+k]!=b.alleles[n.alleles_begin+k])return false;}
  return true;
}
inline bool same_graph(const graph& a,const graph& b) {
  if(a.finalized!=b.finalized||a.format!=b.format||a.root!=b.root||a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||
     a.mutations.size()!=b.mutations.size()||a.alleles.size()!=b.alleles.size()||a.samples.size()!=b.samples.size()||
     a.annotations.size()!=b.annotations.size()||!same_text(a,a.reference_sequence,b,b.reference_sequence)||
     !same_text(a,a.reference_id,b,b.reference_id)||!same_text(a,a.newick,b,b.newick))return false;
  for(uint64_t n=0;n<a.nodes.size();++n){if(!same_node_payload(a,n,b,n))return false;
    const auto& u=a.nodes[n];const auto& v=b.nodes[n];
    if(u.outgoing_count!=v.outgoing_count||u.incoming_count!=v.incoming_count||a.topological[n]!=b.topological[n])return false;
    for(uint64_t k=0;k<u.outgoing_count;++k)if(a.outgoing[u.outgoing_begin+k]!=b.outgoing[v.outgoing_begin+k])return false;
    for(uint64_t k=0;k<u.incoming_count;++k)if(a.incoming[u.incoming_begin+k]!=b.incoming[v.incoming_begin+k])return false;}
  for(uint64_t e=0;e<a.edges.size();++e)if(a.edges[e].parent!=b.edges[e].parent||a.edges[e].child!=b.edges[e].child||!same_edge_payload(a,e,b,e))return false;
  return true;
}


struct output_owner {memory_budget memory{128*mib};graph value{};};
constexpr const char* columns[]{"id","status","nodes","edges","leaves","active_sites","source_score","source_ua_score","score","ua_score","mutations","alleles","dp_passes","tiles","node_site_cells","edge_site_cells","leaf_lookups","workspace_bytes","payload_copied_bytes","leaf_cells","leaf_cursor_initializations","leaf_cursor_advances","leaf_cursor_entries","leaf_cursor_record_bytes","leaf_cursor_capacity","leaf_cursor_workspace_bytes","journal_limit","journal_capacity","journal_record_bytes","journal_workspace_bytes","journal_entries","journal_scattered_records","validation_score","validation_ua_score","validation_tiles","validation_node_site_cells","validation_edge_site_cells","validation_workspace_bytes","validation_leaf_cells","validation_leaf_cursor_initializations","validation_leaf_cursor_entries","candidate_cells","candidate_cursor_initializations","candidate_cursor_entries","candidate_cursor_workspace_bytes","projection_point_lookups","output_genome_entries","owned_live_bytes","owned_peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes","discovery_ns","count_ns","emit_ns","finalize_ns","reassignment_ns","validation_semantics_ns","validation_policy_ns","validation_ns"};
constexpr const char* bulk_columns[]{"leaf_reference_fill_cells","leaf_reference_fill_bytes","leaf_sparse_overrides","leaf_reference_template_bytes","leaf_tile_projection_ns","validation_leaf_reference_fill_cells","validation_leaf_reference_fill_bytes","validation_leaf_sparse_overrides","validation_leaf_reference_template_bytes","validation_leaf_tile_projection_ns"};
bool write_job(FILE* file,const char* strategy,const fitch_job& j,uint64_t genome_entries,bool candidate_events,bool bulk_leaves){
 const auto& a=j.reassignment;const auto& v=j.validation;const auto& memory=*j.options.memory;
 const uint64_t values[]{j.id,uint64_t(j.status),a.nodes,a.edges,a.leaves,a.active_sites,a.source_score,a.source_ua_score,a.score,a.ua_score,a.mutations,a.alleles,a.dp_passes,a.tiles,a.node_site_cells,a.edge_site_cells,a.leaf_lookups,a.workspace_bytes,a.payload_copied_bytes,a.leaf_projection.cells,a.leaf_projection.cursor_initializations,a.leaf_projection.cursor_advances,a.leaf_projection.cursor_entries,a.leaf_projection.cursor_record_bytes,a.leaf_projection.cursor_capacity,a.leaf_projection.cursor_workspace_bytes,a.journal.limit,a.journal.capacity,a.journal.record_bytes,a.journal.workspace_bytes,a.journal.entries,a.journal.scattered_records,v.score,v.ua_score,v.tiles,v.node_site_cells,v.edge_site_cells,v.workspace_bytes,v.leaf_projection.cells,v.leaf_projection.cursor_initializations,v.leaf_projection.cursor_entries,v.candidate_projection.cells,v.candidate_projection.cursor_initializations,v.candidate_projection.cursor_entries,v.candidate_projection.cursor_workspace_bytes,a.leaf_projection.point_lookups+v.leaf_projection.point_lookups+v.candidate_projection.point_lookups,genome_entries,memory.current(),memory.peak(),memory.scratch_peak(),memory.allocation_count(),memory.tracked_copy_bytes(),a.discovery_ns,a.count_ns,a.emit_ns,a.finalize_ns,a.total_ns,v.semantics_ns,v.policy_ns,v.total_ns};
 if(fprintf(file,"%s",strategy)<0)return false;for(auto n:values)if(fprintf(file,"\t%llu",(unsigned long long)n)<0)return false;
 if(candidate_events&&fprintf(file,"\t%llu",(unsigned long long)v.candidate_projection.event_comparisons)<0)return false;
 if(bulk_leaves){const auto& a_leaf=a.leaf_projection;const auto& v_leaf=v.leaf_projection;
  const uint64_t extra[]{a_leaf.reference_fill_cells,a_leaf.reference_fill_bytes,a_leaf.sparse_overrides,a_leaf.reference_template_bytes,a_leaf.tile_projection_ns,
   v_leaf.reference_fill_cells,v_leaf.reference_fill_bytes,v_leaf.sparse_overrides,v_leaf.reference_template_bytes,v_leaf.tile_projection_ns};
  for(auto n:extra)if(fprintf(file,"\t%llu",(unsigned long long)n)<0)return false;}
 return fputc('\n',file)!=EOF;
}
bool entries(const graph& g,uint64_t& all,uint64_t& leaves){all=leaves=0;
 for(uint64_t i=0;i<g.nodes.size();++i){if(!checked_add(all,g.nodes[i].genome.count,all))return false;
  if(g.nodes[i].kind==node_kind::leaf&&!checked_add(leaves,g.nodes[i].genome.count,leaves))return false;}return true;}
bool projection(const fitch_projection_metrics& p,uint64_t cells,uint64_t count,uint64_t passes,uint64_t actual_entries){
 return p.cells==cells&&!p.point_lookups&&p.cursor_initializations==count*passes&&p.cursor_entries==actual_entries&&
 p.cursor_advances==actual_entries+count*passes&&p.cursor_record_bytes&&p.cursor_capacity>=count&&p.cursor_workspace_bytes==p.cursor_record_bytes*p.cursor_capacity;}
bool reference_work(const fitch_projection_metrics& p,bool bulk,uint64_t cells,uint64_t overrides,uint64_t width,uint64_t phase_ns){
 return p.reference_fill_cells==(bulk?cells:0)&&p.reference_fill_bytes==(bulk?cells:0)&&p.sparse_overrides==(bulk?overrides:0)&&
  p.reference_template_bytes==(bulk?width:0)&&p.tile_projection_ns<=phase_ns;}
void batch_report(const char* strategy,const fitch_batch_metrics& m,const memory_budget& control,uint64_t dispatch){
 char key[128]{};auto field=[&](const char* name,uint64_t n){snprintf(key,sizeof(key),"%s_%s",strategy,name);number(key,n);};
 field("workers_requested",m.workers_requested);field("workers_used",m.workers_used);field("submitted",m.submitted);field("succeeded",m.succeeded);field("failed",m.failed);field("cancelled",m.cancelled);
 field("peak_active_job_lifetimes",m.peak_active_job_lifetimes);field("prepare_ns",m.prepare_ns);field("batch_ns",m.batch_ns);field("dispatch_ns",dispatch);
 field("native_reserved_bytes",m.aggregate_reserved_bytes);field("native_owned_live_bytes",m.owned_live_bytes);field("native_owned_peak_upper_bound_bytes",m.owned_peak_upper_bound_bytes);
 field("native_allocations",m.allocation_count);field("native_tracked_copy_bytes",m.tracked_copy_bytes);field("control_bytes",m.control_bytes);
 field("controller_current_bytes",control.current());field("controller_peak_bytes",control.peak());field("controller_allocations",control.allocation_count());field("controller_tracked_copy_bytes",control.tracked_copy_bytes());
}
int run(const configuration& c){error err{};auto failed=[&]{fprintf(stderr,"fitch_journal: %s (code%u offset%llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
 const bool extended=c.comparison!=comparison_kind::emission,bulk_leaves=c.comparison==comparison_kind::bulk_leaves;
 const char* strategies[2]{bulk_leaves?"stream_events":extended?"stream":"two_pass",bulk_leaves?"stream_bulk":extended?"stream_events":"journal"};
 const auto started=clock_ns();memory_budget source_memory{128*mib},proof_memory{128*mib};
 memory_budget controllers[2]{memory_budget{32*mib},memory_budget{32*mib}};graph source{},reference{};output_owner outputs[2][4]{};
 load_options o{.memory=&source_memory,.storage=c.storage,.workers=1};auto proof_options=o;proof_options.memory=&proof_memory;
 uint64_t input_ns{},proof_ns{},dispatch_ns[2]{};auto stage=clock_ns();
 if(all_limits>aggregate||!read_source(c.input,source,o,err))return failed();
 tree_fitch owner{};o.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
 if(!owner.initialize(source,o,err))return failed();input_ns=clock_ns()-stage;stage=clock_ns();
 if(!read_source(c.input,reference,proof_options,err)||!same_graph(source,reference))return fail(err,errc::invalid_graph,0,"source differs from separate import"),failed();proof_ns+=clock_ns()-stage;
 uint64_t source_entries{},leaf_entries{};if(!entries(source,source_entries,leaf_entries))return fail(err,errc::overflow,0,"source entry sum overflow"),failed();
 const auto source_current=source_memory.current(),source_peak=source_memory.peak(),source_allocations=source_memory.allocation_count(),source_copies=source_memory.tracked_copy_bytes();
 const auto genome_before=source.genome_storage.metrics();const auto index_before=source.genome_storage.index_bytes();
 fitch_job jobs[2][4]{};fitch_batch_metrics batches[2]{};
 for(unsigned mode=0;mode<2;++mode){
  for(unsigned i=0;i<4;++i){auto options=o;options.memory=&outputs[mode][i].memory;
   jobs[mode][i]={.id=i,.owner=&owner,.output=&outputs[mode][i].value,.options=options,
    .algorithm={.tile_sites=16,.max_active_sites=1000000,.max_node_site_work=1000000000,
     .genome_access=bulk_leaves?(mode?fitch_genome_access::stream_bulk:fitch_genome_access::stream_events):extended&&mode?fitch_genome_access::stream_events:fitch_genome_access::stream,
     .emission=extended||mode?fitch_emission::transition_journal:fitch_emission::two_pass,.max_journal_entries=1000000}};}
  fitch_batch_options batch{.memory=&controllers[mode],.workers=c.workers,.aggregate_owned_bytes=aggregate};stage=clock_ns();
  if(!fitch_batch(jobs[mode],4,batch,batches[mode],err))return failed();dispatch_ns[mode]=clock_ns()-stage;
 }
 stage=clock_ns();const auto genome_after=source.genome_storage.metrics();
 if(source_memory.current()!=source_current||source_memory.allocation_count()!=source_allocations||source_memory.tracked_copy_bytes()!=source_copies||
  source.genome_storage.index_bytes()!=index_before||genome_before.updates!=genome_after.updates||genome_before.unchanged_updates!=genome_after.unchanged_updates||
  genome_before.intern_hits!=genome_after.intern_hits||!same_graph(source,reference))
  return fail(err,errc::invalid_graph,0,"Fitch mutated its frozen scientific source/history"),failed();
 char path[8192]{};const auto length=snprintf(path,sizeof(path),"%s.jobs.tsv",c.prefix);
 if(length<0||size_t(length)>=sizeof(path))return fail(err,errc::resource_limit,0,"job path exceeds buffer"),failed();
 FILE* transcript=fopen(path,"wx");if(!transcript)return fail(err,errc::io,0,"cannot exclusively create jobs transcript"),failed();
 struct file_owner{FILE* value;~file_owner(){if(value)fclose(value);}} file{transcript};
 if(fputs("strategy",transcript)==EOF)return failed();for(const auto* column:columns)if(fprintf(transcript,"\t%s",column)<0)return failed();
 if(extended&&fputs("\tcandidate_event_comparisons",transcript)==EOF)return failed();
 if(bulk_leaves)for(const auto* column:bulk_columns)if(fprintf(transcript,"\t%s",column)<0)return failed();if(fputc('\n',transcript)==EOF)return failed();
 uint64_t output_live{},output_peak{},output_allocations{},output_copies{},output_virtual{},candidate_entries[2][4]{};
 for(unsigned mode=0;mode<2;++mode){const auto passes=extended||mode?uint64_t{1}:uint64_t{2};
  for(unsigned i=0;i<4;++i){const auto& j=jobs[mode][i];const auto& a=j.reassignment;const auto& v=j.validation;const auto& b=outputs[mode][i].memory;uint64_t output_leaves{};
   if(!entries(outputs[mode][i].value,candidate_entries[mode][i],output_leaves)||output_leaves!=leaf_entries||j.status!=fitch_job_status::succeeded||
    a.dp_passes!=passes||a.node_site_cells!=source.nodes.size()*a.active_sites*passes||a.edge_site_cells!=source.edges.size()*a.active_sites*passes||
    !projection(a.leaf_projection,a.leaves*a.active_sites*passes,a.leaves,passes,leaf_entries*passes)||
    !projection(v.leaf_projection,a.leaves*a.active_sites,a.leaves,1,leaf_entries)||
    !projection(v.candidate_projection,a.nodes*a.active_sites,a.nodes,1,candidate_entries[mode][i])||
    a.leaf_projection.event_comparisons||v.leaf_projection.event_comparisons||
    v.candidate_projection.event_comparisons!=((bulk_leaves||(extended&&mode))?candidate_entries[mode][i]:0)||
    !reference_work(a.leaf_projection,bulk_leaves&&mode,a.leaves*a.active_sites*passes,leaf_entries*passes,a.active_sites<16?a.active_sites:16,a.count_ns+a.emit_ns)||
    !reference_work(v.leaf_projection,bulk_leaves&&mode,a.leaves*a.active_sites,leaf_entries,a.active_sites<16?a.active_sites:16,v.policy_ns)||
    !reference_work(v.candidate_projection,false,0,0,0,0)||
    (bulk_leaves&&a.payload_copied_bytes!=jobs[0][i].reassignment.payload_copied_bytes)||
    !same_graph(outputs[0][i].value,outputs[mode][i].value)||!same_graph(outputs[0][0].value,outputs[mode][i].value))
    return fail(err,errc::invalid_graph,i,"paired canonical records/genomes or actual one/two-pass work differs"),failed();
   const auto& journal=a.journal;
   if((extended||mode)?(journal.limit!=1000000||journal.capacity!=(a.source_score<journal.limit?a.source_score:journal.limit)||!journal.record_bytes||
       journal.workspace_bytes!=journal.capacity*journal.record_bytes||journal.entries!=a.score||journal.scattered_records!=a.mutations):
      (journal.limit||journal.capacity||journal.record_bytes||journal.workspace_bytes||journal.entries||journal.scattered_records))
    return fail(err,errc::invalid_graph,i,"actual sparse journal capacity/use/scatter differs"),failed();
   if(!write_job(transcript,strategies[mode],j,candidate_entries[mode][i],extended,bulk_leaves))return fail(err,errc::io,i,"job transcript write failed"),failed();
   output_live+=b.current();output_peak+=b.peak();output_allocations+=b.allocation_count();output_copies+=b.tracked_copy_bytes();output_virtual+=outputs[mode][i].value.pool.metrics.virtual_bytes;
  }
  const auto& m=batches[mode];if(controllers[mode].current()||m.workers_requested!=c.workers||m.workers_used!=c.workers||m.submitted!=4||m.succeeded!=4||m.failed||m.cancelled||!m.peak_active_job_lifetimes||m.peak_active_job_lifetimes>c.workers)
   return fail(err,errc::invalid_graph,mode,"actual joined native phase/controller differs"),failed();
 }
 file.value=nullptr;if(fclose(transcript))return fail(err,errc::io,0,"job transcript close failed"),failed();proof_ns+=clock_ns()-stage;
 printf("schema\t%s\nstorage\t%s\n",bulk_leaves?"ogi-phylo-fitch-bulk-leaves-v1":extended?"ogi-phylo-fitch-candidate-events-v1":"ogi-phylo-fitch-journal-v1",c.storage==storage_backend::chain?"chain":"cdra");
 if(extended)printf("comparison\t%s\n",bulk_leaves?"bulk-leaves":"candidate-events");number("workers",c.workers);
 number("source_nodes",source.nodes.size());number("source_edges",source.edges.size());number("source_leaves",jobs[0][0].reassignment.leaves);
 number("source_mutations",source.mutations.size());number("source_alleles",source.alleles.size());number("reference_bytes",source.reference_sequence.size);
 number("source_genome_entries",source_entries);number("source_leaf_genome_entries",leaf_entries);number("aggregate_limit_bytes",aggregate);number("experiment_limit_sum_bytes",all_limits);
 number("source_current_bytes",source_current);number("source_peak_bytes",source_peak);number("source_allocations",source_allocations);number("source_tracked_copy_bytes",source_copies);
 number("proof_current_bytes",proof_memory.current());number("proof_peak_bytes",proof_memory.peak());number("proof_allocations",proof_memory.allocation_count());number("proof_tracked_copy_bytes",proof_memory.tracked_copy_bytes());
 number("outputs_current_bytes",output_live);number("outputs_peak_sum_bytes",output_peak);number("outputs_allocations",output_allocations);number("outputs_tracked_copy_bytes",output_copies);
 number("experiment_owned_live_bytes",source_current+proof_memory.current()+output_live);
 number("experiment_owner_peak_upper_bound_bytes",source_peak+proof_memory.peak()+output_peak+controllers[0].peak()+controllers[1].peak());
 number("retained_output_virtual_bytes",output_virtual);
 batch_report(strategies[0],batches[0],controllers[0],dispatch_ns[0]);batch_report(strategies[1],batches[1],controllers[1],dispatch_ns[1]);
 printf("exact_pair_records_genomes\tpass\nsource_immutable\tpass\nnative_exact_verification\tpass\neight_independent_outputs\tpass\n");
 seconds("input",input_ns);seconds("proof_transcript",proof_ns);stage=clock_ns();
 for(auto& mode:outputs)for(auto& out:mode){out.value.~graph();::new(static_cast<void*>(&out.value))graph{};if(out.memory.current())return fail(err,errc::invalid_graph,0,"output cleanup retained charged data"),failed();}
 source.~graph();::new(static_cast<void*>(&source))graph{};reference.~graph();::new(static_cast<void*>(&reference))graph{};
 const auto cleanup_ns=clock_ns()-stage;if(source_memory.current()||proof_memory.current()||controllers[0].current()||controllers[1].current())return fail(err,errc::invalid_graph,0,"paired cleanup retained charged owners"),failed();
 printf("zero_owned_after_cleanup\tpass\nmeasurement_scope\tone canonical no-choice source repeated4; %s, distinct full-verified live outputs, shared kernels not independent large biology; native phase budgets omit proof/other phase outputs; experiment owner-peak sums are not simultaneous RSS; limits and retained output VA not allocated/RSS; no output serialization or timing gate\n",
  bulk_leaves?"journal stream_events then journal stream_bulk; source projection timers include scalar or bulk tile work; reference fills are synthesized masks not copied user payload/hardware traffic, private template bytes/peaks may differ; logical DP/cursor/candidate-event work unchanged":extended?"journal stream then journal stream_events; candidate cells remain logical N*S, event comparisons count expected nonreference checks excluding EOF guards, old zero means unused; generation/DP/cursor work unchanged":"stream two-pass then stream journal");
 seconds("cleanup",cleanup_ns);seconds("paired_total",clock_ns()-started);return fflush(stdout)==0?0:1;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_fitch_journal --input PB --storage chain|cdra --workers 1|4 --export-prefix PATH [--comparison emission|candidate-events|bulk-leaves]\n");return 2;}return run(c);}
