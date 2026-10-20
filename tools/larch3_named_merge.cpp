// Campaign40 finite named-merge controls; shared kernels, not a biology oracle.
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling.hpp>
#include "larch3_science_fixture.hpp"
using namespace ogi_phylo;
namespace {
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
struct configuration {const char* input{};const char* prefix{};storage_backend storage{storage_backend::chain};uint32_t workers{4};};
bool parse(int argc,char** argv,configuration& c){bool storage{};
 for(int i=1;i<argc;++i){const auto* key=argv[i];if(++i==argc)return false;const auto* v=argv[i];
  if(!strcmp(key,"--input")){if(c.input)return false;c.input=v;}
  else if(!strcmp(key,"--export-prefix")){if(c.prefix)return false;c.prefix=v;}
  else if(!strcmp(key,"--storage")){if(storage)return false;storage=true;if(!strcmp(v,"chain"))c.storage=storage_backend::chain;else if(!strcmp(v,"cdra"))c.storage=storage_backend::cdra;else return false;}
  else return false;}return c.input&&c.prefix&&storage;}
void number(const char* key,uint64_t n){printf("%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t n){printf("%s_seconds\t%.9f\n",key,double(n)/1e9);}
void value(const char* key,const char* v){printf("%s\t%s\n",key,v);}
bool quote(const char* s,char* out,size_t size,error& err){size_t at{};for(;*s;++s){if(*s=='\n'||*s=='\r'||at+3>=size)return fail(err,errc::resource_limit,0,"unsupported input command path");if(*s=='"'||*s=='\\')out[at++]='\\';out[at++]=*s;}out[at]=0;return true;}
bool command(larch3::command_frontend& f,larch3::workspace& w,const char* s,uint32_t workers,error& err){
  larch3::dispatch_result r{};return f.begin({reinterpret_cast<const uint8_t*>(s),strlen(s),0},err)&&
    f.refine(workers,err)==larch3::parse_status::ready&&f.dispatch(w,nullptr,r,err)&&r.committed_commands==1&&
    f.dispatch(w,nullptr,r,err)&&r.committed_commands==1;
}
FILE* create(const configuration& c,const char* suffix,error& err){char name[8192]{};const auto n=snprintf(name,sizeof(name),"%s.%s",c.prefix,suffix);
  if(n<0||size_t(n)>=sizeof(name)){fail(err,errc::resource_limit,0,"merge observation path exceeds buffer");return nullptr;}
  auto* f=fopen(name,"wx");if(!f)fail(err,errc::io,0,"cannot exclusively create merge observation");return f;
}
bool same_handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
bool same_row(const larch3::workspace_graph_row& a,const larch3::workspace_graph_row& b){
  return !strcmp(a.name,b.name)&&same_handle(a.handle,b.handle)&&a.kind==b.kind&&a.nodes==b.nodes&&a.edges==b.edges&&
    a.mutations==b.mutations&&a.load_number==b.load_number&&a.private_budget==b.private_budget&&
    a.private_owned_bytes==b.private_owned_bytes&&a.private_reserved_bytes==b.private_reserved_bytes;
}
bool same_snapshot(const larch3::workspace_snapshot& a,const larch3::workspace_snapshot& b){
  if(a.graph_count!=b.graph_count||a.has_run!=b.has_run)return false;
  for(uint64_t i=0;i<a.graph_count;++i)if(!same_row(a.graphs[i],b.graphs[i]))return false;
  if(a.has_run&&(strcmp(a.run.name,b.run.name)||a.run.handle.generation!=b.run.handle.generation||
      a.run.handle.owner!=b.run.handle.owner||a.run.phase!=b.run.phase||!same_handle(a.run.source,b.run.source)))return false;
  return a.main_owned_bytes==b.main_owned_bytes&&a.main_reserved_bytes==b.main_reserved_bytes&&
    a.private_owned_bytes==b.private_owned_bytes&&a.private_reserved_bytes==b.private_reserved_bytes&&
    a.run_owned_bytes==b.run_owned_bytes&&a.run_reserved_bytes==b.run_reserved_bytes&&a.owned_bytes==b.owned_bytes&&
    a.reserved_bytes==b.reserved_bytes&&a.aggregate_limit_bytes==b.aggregate_limit_bytes&&
    a.load_count==b.load_count&&a.inspection_count==b.inspection_count;
}


constexpr const char* summary_fields[]{"count","added","published","output_nodes","output_edges","output_mutations","output_alleles","reserved_bytes","workers_requested","workers_used","snapshot_attempted","snapshot_complete","validated","cancelled","graphs_added","source_nodes","source_edges","duplicate_nodes","duplicate_edges","add_calls","add_successes","add_failures","projection_edges","projection_mutations","projection_alleles","projection_shared_updates","alternative_scanned_edges","alternative_checks","snapshot_clade_assignments","validated_nodes","validated_edges","initialize_ns","add_attempt_ns","snapshot_ns","validation_ns","total_ns","merger_limit_bytes","merger_current_bytes","merger_peak_bytes","merger_scratch_peak_bytes","merger_allocations","merger_tracked_copy_bytes","output_limit_bytes","output_current_bytes","output_peak_bytes","output_scratch_peak_bytes","output_allocations","output_tracked_copy_bytes"};
constexpr const char* input_fields[]{"attempted","added","problem","problem_offset","add_ns"};
struct input_record {uint64_t index{},slot{},generation{},values[5]{};};
struct response {
 uint64_t slot{},generation{},values[sizeof(summary_fields)/sizeof(*summary_fields)]{};input_record inputs[3]{};
 uint64_t get(const char* name)const{for(size_t i=0;i<sizeof(summary_fields)/sizeof(*summary_fields);++i)if(!strcmp(name,summary_fields[i]))return values[i];return none;}
};
bool literal(const char*& p,const char* s){const auto n=strlen(s);if(strncmp(p,s,n))return false;p+=n;return true;}
bool integer(const char*& p,uint64_t& value){value=0;const auto* begin=p;while(*p>='0'&&*p<='9'){const auto digit=uint64_t(*p++-'0');if(value>(none-digit)/10)return false;value=value*10+digit;}return p!=begin;}
template<size_t N> bool fields(const char*& p,const char* const (&names)[N],uint64_t (&values)[N]){
 for(size_t i=0;i<N;++i)if(!literal(p," ")||!literal(p,names[i])||!literal(p,"=")||!integer(p,values[i]))return false;return *p++=='\n'&&!*p;}
bool read_response(FILE* stream,response& out,error& err){char line[8192]{};
 if(fseek(stream,0,SEEK_SET)||!fgets(line,sizeof(line),stream))return fail(err,errc::io,0,"cannot read committed merge summary");
 const char* p=line;if(!literal(p,"merged joined handle=")||!integer(p,out.slot)||!literal(p,":")||!integer(p,out.generation)||!fields(p,summary_fields,out.values))
  return fail(err,errc::malformed,0,"merge summary differs from fixed response");
 for(auto& input:out.inputs){if(!fgets(line,sizeof(line),stream))return fail(err,errc::io,0,"missing committed merge input");p=line;
  if(!literal(p,"merge_input joined index=")||!integer(p,input.index)||!literal(p," source=")||!integer(p,input.slot)||!literal(p,":")||!integer(p,input.generation)||!fields(p,input_fields,input.values))
   return fail(err,errc::malformed,0,"merge input differs from fixed response");}
 return (fgetc(stream)==EOF&&!ferror(stream))||fail(err,errc::malformed,0,"merge response has extra output");}
bool read_reference(const char* path,graph& out,const load_options& options,error& err){input_source input{};
 return input.open(path,{},*options.memory,err)&&load_native(input.view(),options,out,err)&&finalize_graph(out,options,err);}
bool same_work(const response& r,const merge_metrics& m,const validation_metrics& v){
 return r.get("graphs_added")==m.graphs_added&&r.get("source_nodes")==m.source_nodes&&r.get("source_edges")==m.source_edges&&
 r.get("duplicate_nodes")==m.duplicate_nodes&&r.get("duplicate_edges")==m.duplicate_edges&&r.get("add_calls")==m.add_calls&&
 r.get("add_successes")==m.add_successes&&r.get("add_failures")==m.add_failures&&r.get("projection_edges")==m.add_projection_work.edges&&
 r.get("projection_mutations")==m.add_projection_work.mutation_records&&r.get("projection_alleles")==m.add_projection_work.allele_values&&
 r.get("projection_shared_updates")==m.add_projection_work.shared_updates&&r.get("alternative_scanned_edges")==m.add_alternative_scanned_edges&&
 r.get("alternative_checks")==m.add_alternative_checks&&r.get("snapshot_clade_assignments")==m.snapshot_clade_assignments&&
 r.get("validated_nodes")==v.nodes_checked&&r.get("validated_edges")==v.edges_checked;}
bool same_budget(const response& r,const char* prefix,const memory_budget& b){
 const uint64_t expected[]{b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
 const char* fields[]{"limit_bytes","current_bytes","peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes"};
 for(unsigned i=0;i<6;++i){char key[128]{};snprintf(key,sizeof(key),"%s_%s",prefix,fields[i]);if(r.get(key)!=expected[i])return false;}return true;}
struct observations {
 FILE* inputs{};FILE* lifecycle{};
 ~observations(){if(inputs)fclose(inputs);if(lifecycle)fclose(lifecycle);}
 bool initialize(const configuration& c,error& err){inputs=create(c,"merge.tsv",err);lifecycle=create(c,"lifecycle.tsv",err);if(!inputs||!lifecycle)return false;
  if(fprintf(inputs,"index\tsource_slot\tsource_generation\tattempted\tadded\tproblem\tproblem_offset\tadd_ns\tnodes\tedges\tkind\n")<0)return false;
  if(fprintf(lifecycle,"phase\tobjects\tloads\tinspections\tmain_current\tmain_limit\tmain_peak\tmain_allocations\tmain_copies\tprivate_current\tprivate_reserved\tprivate_peak_sum\tprivate_allocations\tprivate_copies\towned\treserved\taggregate\thas_run")<0)return false;
  const char* names[]{"source","tree","joined"};const char* attrs[]{"slot","generation","kind","nodes","edges","mutations","load","private_current","private_limit","private_allocations","private_copies"};
  for(const auto* name:names)for(const auto* attr:attrs)if(fprintf(lifecycle,"\t%s_%s",name,attr)<0)return false;return fputc('\n',lifecycle)!=EOF;}
 bool phase(const char* name,larch3::workspace& w,const memory_budget& main,larch3::workspace_snapshot& s,error& err){
  if(!w.list_objects(s,err)||s.has_run||s.graph_count!=w.object_count()||s.main_owned_bytes!=main.current()||s.main_reserved_bytes!=main.limit()||
   s.load_count!=w.load_count()||s.inspection_count!=w.inspection_count()||s.owned_bytes!=w.owned_bytes()||s.reserved_bytes!=w.reserved_bytes())
   return fail(err,errc::invalid_graph,0,"merge copied inventory counters differ");
  uint64_t current{},limits{},peak{},allocations{},copies{};
  for(uint64_t i=0;i<s.graph_count;++i){const auto& row=s.graphs[i];const auto* g=w.graph_view(row.handle,err);if(!g)return false;
   if(row.private_budget){const auto& b=*g->memory;if(g->memory==&main||row.private_owned_bytes!=b.current()||row.private_reserved_bytes!=b.limit())
    return fail(err,errc::invalid_graph,i,"merge private graph owner differs");current+=b.current();limits+=b.limit();peak+=b.peak();allocations+=b.allocation_count();copies+=b.tracked_copy_bytes();}}
  if(current!=s.private_owned_bytes||limits!=s.private_reserved_bytes||s.owned_bytes!=main.current()+current||s.reserved_bytes!=main.limit()+limits)
   return fail(err,errc::invalid_graph,0,"merge unique owner/reservation sum differs");
  if(fprintf(lifecycle,"%s",name)<0)return false;const uint64_t counters[]{s.graph_count,s.load_count,s.inspection_count,main.current(),main.limit(),main.peak(),
   main.allocation_count(),main.tracked_copy_bytes(),current,limits,peak,allocations,copies,s.owned_bytes,s.reserved_bytes,s.aggregate_limit_bytes,uint64_t(s.has_run)};
  for(auto x:counters)if(fprintf(lifecycle,"\t%llu",(unsigned long long)x)<0)return false;
  const char* names[]{"source","tree","joined"};for(const auto* n:names){const larch3::workspace_graph_row* row{};
   for(uint64_t i=0;i<s.graph_count;++i)if(!strcmp(n,s.graphs[i].name))row=&s.graphs[i];
   const auto* g=row?w.graph_view(row->handle,err):nullptr;const auto* b=g&&row->private_budget?g->memory:nullptr;
   const uint64_t values[]{row?row->handle.slot:uint64_t(__UINT32_MAX__),row?row->handle.generation:0,row?uint64_t(row->kind):255,
    row?row->nodes:0,row?row->edges:0,row?row->mutations:0,row?row->load_number:0,b?b->current():0,b?b->limit():0,b?b->allocation_count():0,b?b->tracked_copy_bytes():0};
   for(auto x:values)if(fprintf(lifecycle,"\t%llu",(unsigned long long)x)<0)return false;}return fputc('\n',lifecycle)!=EOF;}
 bool input(const input_record& r,const graph& g,uint64_t kind){return fprintf(inputs,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",
  (unsigned long long)r.index,(unsigned long long)r.slot,(unsigned long long)r.generation,(unsigned long long)r.values[0],(unsigned long long)r.values[1],
  (unsigned long long)r.values[2],(unsigned long long)r.values[3],(unsigned long long)r.values[4],(unsigned long long)g.nodes.size(),(unsigned long long)g.edges.size(),(unsigned long long)kind)>=0;}
 bool close(error& err){bool okay=true;if(inputs&&fclose(inputs))okay=false;inputs=nullptr;if(lifecycle&&fclose(lifecycle))okay=false;lifecycle=nullptr;return okay||fail(err,errc::io,0,"merge evidence close failed");}
};
int run(const configuration& c){
 error err{};auto failed=[&]{fprintf(stderr,"larch3_named_merge: %s (code%u offset%llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
 const auto started=clock_ns();memory_budget main{512*mib},frontend_memory{16*mib},reference_memory{128*mib},sample_memory{128*mib},direct_memory{256*mib},output_memory{128*mib};
 larch3::workspace_options options{.storage=c.storage,.workers=4,.aggregate_bytes=2048*mib,.merge_bytes=256*mib,.output_bytes=128*mib};
 larch3::workspace w{main,options};larch3::command_frontend frontend{frontend_memory},merge_frontend{frontend_memory};observations files{};
 if(!files.initialize(c,err))return failed();char quoted[8192]{},text[16384]{};if(!quote(c.input,quoted,sizeof(quoted),err))return failed();
 uint64_t command_ns{},proof_ns{},direct_ns{};snprintf(text,sizeof(text),"load(source, \"%s\");",quoted);auto before=clock_ns();
 if(!command(frontend,w,text,4,err))return failed();const auto load_ns=clock_ns()-before;command_ns+=load_ns;
 before=clock_ns();if(!command(frontend,w,"sample(tree, source, 1979, 12);",4,err))return failed();const auto sample_ns=clock_ns()-before;command_ns+=sample_ns;
 larch3::object_handle source{},tree{},joined{};if(!w.lookup("source",source,err)||!w.lookup("tree",tree,err))return failed();
 const graph* loaded=w.graph_view(source,err);const graph* sampled=w.graph_view(tree,err);if(!loaded||!sampled)return failed();
 graph reference{},direct_sample{},direct_output{};load_options reference_options{.memory=&reference_memory,.storage=c.storage,.workers=1};
 load_options sample_options{.memory=&sample_memory,.storage=c.storage,.workers=1};before=clock_ns();
 if(!read_reference(c.input,reference,reference_options,err))return failed();
 {tree_sampler sampler{};sampling_metrics work{};if(!sampler.initialize(reference,reference_options,err)||!sampler.sample(1979,12,direct_sample,sample_options,work,err)||!sampler.verify(direct_sample,sample_options,err))return failed();}
 direct_ns+=clock_ns()-before;before=clock_ns();
 if(!larch3_test::same_graph(*loaded,reference)||!larch3_test::same_graph(*sampled,direct_sample))
  return fail(err,errc::invalid_graph,0,"merge source/sample reference differs"),failed();proof_ns+=clock_ns()-before;
 const char request[]="merge(joined,source,tree,tree);";before=clock_ns();
 if(!merge_frontend.begin({reinterpret_cast<const uint8_t*>(request),sizeof(request)-1,0},err)||merge_frontend.refine(4,err)!=larch3::parse_status::ready)return failed();
 const auto prepare_ns=clock_ns()-before;command_ns+=prepare_ns;FILE* response_file=tmpfile();if(!response_file)return fail(err,errc::io,0,"cannot capture actual merge response"),failed();
 struct file_owner{FILE* value;~file_owner(){if(value)fclose(value);}} response_owner{response_file};
 larch3::workspace_snapshot first{},after{},replay{},dropped{},cleared{};before=clock_ns();if(!files.phase("before-merge",w,main,first,err))return failed();proof_ns+=clock_ns()-before;
 larch3::dispatch_result dispatch{};before=clock_ns();if(!merge_frontend.dispatch(w,response_file,dispatch,err)||dispatch.committed_commands!=1)return failed();
 const auto dispatch_ns=clock_ns()-before;command_ns+=dispatch_ns;before=clock_ns();response observed{};
 if(!read_response(response_file,observed,err)||!w.lookup("joined",joined,err))return failed();const auto* result=w.graph_view(joined,err);if(!result)return failed();
 if(observed.slot!=joined.slot||observed.generation!=joined.generation||observed.get("count")!=3||observed.get("added")!=3||observed.get("published")!=1||
  observed.get("reserved_bytes")!=896*mib||observed.get("workers_requested")!=4||observed.get("workers_used")!=1||observed.get("snapshot_attempted")!=1||
  observed.get("snapshot_complete")!=1||observed.get("validated")!=1||observed.get("cancelled")||observed.get("total_ns")>dispatch_ns||
  observed.get("output_nodes")!=result->nodes.size()||observed.get("output_edges")!=result->edges.size()||observed.get("output_mutations")!=result->mutations.size()||
  observed.get("output_alleles")!=result->alleles.size()||!same_budget(observed,"output",*result->memory)||result->memory==&main||result==loaded||result==sampled)
  return fail(err,errc::invalid_graph,0,"actual named merge summary/output owner differs"),failed();
 for(unsigned i=0;i<3;++i){const auto& r=observed.inputs[i];const auto expected=i?tree:source;
  if(r.index!=i||r.slot!=expected.slot||r.generation!=expected.generation||r.values[0]!=1||r.values[1]!=1||r.values[2]||r.values[3]||
   !files.input(r,i?*sampled:*loaded,i?1:0))return fail(err,errc::invalid_graph,i,"actual ordered merge input differs"),failed();}
 if(!files.phase("after-merge",w,main,after,err))return failed();
 const auto live_before=w.owned_bytes(),retained=w.reserved_bytes(),main_allocations=main.allocation_count(),main_copies=main.tracked_copy_bytes(),main_peak=main.peak();
 const auto output_peak=result->memory->peak(),output_allocations=result->memory->allocation_count(),output_copies=result->memory->tracked_copy_bytes();
 const auto end=ftell(response_file);if(end<0)return fail(err,errc::io,0,"merge response position failed"),failed();proof_ns+=clock_ns()-before;
 before=clock_ns();if(!merge_frontend.dispatch(w,response_file,dispatch,err)||dispatch.committed_commands!=1)return failed();const auto replay_ns=clock_ns()-before;command_ns+=replay_ns;before=clock_ns();
 if(ftell(response_file)!=end||!files.phase("replay",w,main,replay,err)||!same_snapshot(after,replay)||main.allocation_count()!=main_allocations||
  main.tracked_copy_bytes()!=main_copies||main.peak()!=main_peak)return fail(err,errc::invalid_graph,0,"consumed merge replay changed owners/output"),failed();proof_ns+=clock_ns()-before;
 merge_metrics direct_work{};validation_metrics direct_validation{};before=clock_ns();
 {merge_dag direct{};load_options merge_options{.memory=&direct_memory,.storage=c.storage,.workers=1};load_options out_options{.memory=&output_memory,.storage=c.storage,.workers=1};
  if(!direct.initialize(merge_options,err)||!direct.add(reference,err)||!direct.add(direct_sample,err)||!direct.add(direct_sample,err)||
   !direct.snapshot(direct_output,out_options,err)||!validate_semantics(direct_output,out_options,err,&direct_validation))return failed();direct_work=direct.metrics;}
 direct_ns+=clock_ns()-before;before=clock_ns();
 if(!same_work(observed,direct_work,direct_validation)||!same_budget(observed,"merger",direct_memory)||!same_budget(observed,"output",output_memory)||
  !larch3_test::same_graph(*result,direct_output)||!larch3_test::same_graph(*loaded,reference)||!larch3_test::same_graph(*sampled,direct_sample)||direct_memory.current())
  return fail(err,errc::invalid_graph,0,"ordered direct merge/work/payload/source proof differs"),failed();
 // Last source-dependent proof precedes dropping independent resident inputs.
 const auto source_nodes=loaded->nodes.size(),source_edges=loaded->edges.size(),source_mutations=loaded->mutations.size(),reference_bytes=loaded->reference_sequence.size;
 loaded=nullptr;sampled=nullptr;proof_ns+=clock_ns()-before;before=clock_ns();
 if(!w.drop_graph(source,err)||!w.drop_graph(tree,err))return failed();const auto drop_ns=clock_ns()-before;command_ns+=drop_ns;before=clock_ns();
 if(!files.phase("dropped-inputs",w,main,dropped,err)||!larch3_test::same_graph(*result,direct_output)||w.graph_view(source,err)||w.graph_view(tree,err))
  return fail(err,errc::invalid_graph,0,"merged output depends on dropped input owners"),failed();err={};
 const auto live_after=w.owned_bytes();if(w.object_count()!=1||w.load_count()!=1||w.inspection_count()||w.reserved_bytes()!=retained||
  result->memory->peak()!=output_peak||result->memory->allocation_count()!=output_allocations||result->memory->tracked_copy_bytes()!=output_copies||
  main.allocation_count()!=main_allocations||main.tracked_copy_bytes()!=main_copies)
  return fail(err,errc::invalid_graph,0,"input drop changed independently owned merge result"),failed();
 uint64_t leaves{},choices{};for(uint64_t i=0;i<result->nodes.size();++i){const auto& n=result->nodes[i];leaves+=n.kind==node_kind::leaf;
  for(uint64_t j=0;j<n.outgoing_count;){uint64_t k=j+1;const auto clade=result->edges[result->outgoing[n.outgoing_begin+j]].clade;
   while(k<n.outgoing_count&&result->edges[result->outgoing[n.outgoing_begin+k]].clade==clade)++k;choices+=k-j>1;j=k;}}
 proof_ns+=clock_ns()-before;
 value("schema","ogi-phylo-larch3-named-merge-v1");value("storage",c.storage==storage_backend::chain?"chain":"cdra");number("workers",4);number("sample_seed",1979);number("sample_id",12);
 number("load_count",w.load_count());number("source_nodes",source_nodes);number("source_edges",source_edges);number("source_mutations",source_mutations);number("reference_bytes",reference_bytes);
 for(size_t i=0;i<sizeof(summary_fields)/sizeof(*summary_fields);++i){char key[128]{};snprintf(key,sizeof(key),"merge_%s",summary_fields[i]);number(key,observed.values[i]);}
 number("direct_nodes",direct_output.nodes.size());number("direct_edges",direct_output.edges.size());number("direct_mutations",direct_output.mutations.size());number("direct_alleles",direct_output.alleles.size());
 number("direct_leaves",leaves);number("result_choice_groups",choices);number("workspace_owned_before_input_drop_bytes",live_before);number("workspace_owned_after_input_drop_bytes",live_after);
 number("workspace_reserved_bytes",retained);number("workspace_peak_upper_bound_bytes",main.peak()+output_peak+observed.get("merger_peak_bytes"));
 number("main_budget_peak_bytes",main.peak());number("cumulative_graph_allocations",main_allocations+output_allocations);number("cumulative_graph_tracked_copy_bytes",main_copies+output_copies);
 number("result_graph_planned_bytes",result->pool.metrics.planned_bytes);number("result_graph_reserved_bytes",result->pool.metrics.reserved_bytes);number("result_graph_metadata_bytes",result->pool.metrics.metadata_bytes);
 number("result_graph_genome_index_bytes",result->genome_storage.index_bytes());number("result_graph_retained_virtual_bytes",result->pool.metrics.virtual_bytes);
 number("frontend_memory_budget_peak_bytes",frontend_memory.peak());number("reference_budget_peak_bytes",reference_memory.peak());number("direct_sample_budget_peak_bytes",sample_memory.peak());
 number("direct_output_budget_peak_bytes",output_memory.peak());
 value("exact_live_direct_merge","pass");value("exact_native_work_report","pass");value("source_sample_genomes_preserved","pass");value("consumed_replay_no_effect","pass");
 value("independent_output_after_input_drop","pass");value("unique_workspace_accounting","pass");value("stale_input_handles","pass");
 seconds("resident_load",load_ns);seconds("resident_sample",sample_ns);seconds("resident_merge_prepare",prepare_ns);seconds("resident_merge_dispatch",dispatch_ns);seconds("resident_merge_replay",replay_ns);
 seconds("resident_drop_inputs",drop_ns);seconds("resident_command_attribution",command_ns);
 before=clock_ns();w.clear();direct_output.~graph();::new(static_cast<void*>(&direct_output))graph{};direct_sample.~graph();::new(static_cast<void*>(&direct_sample))graph{};
 reference.~graph();::new(static_cast<void*>(&reference))graph{};frontend.~command_frontend();::new(static_cast<void*>(&frontend))larch3::command_frontend{frontend_memory};
 merge_frontend.~command_frontend();::new(static_cast<void*>(&merge_frontend))larch3::command_frontend{frontend_memory};response_owner.value=nullptr;
 if(fclose(response_file))return fail(err,errc::io,0,"merge response close failed"),failed();const auto cleanup_ns=clock_ns()-before;before=clock_ns();
 if(!files.phase("cleared",w,main,cleared,err)||main.current()||frontend_memory.current()||reference_memory.current()||sample_memory.current()||output_memory.current()||direct_memory.current()||!files.close(err))
  return fail(err,errc::invalid_graph,0,"named merge cleanup retained charged owners"),failed();proof_ns+=clock_ns()-before;
 value("zero_owned_after_cleanup","pass");seconds("direct_controls",direct_ns);seconds("proof_tsv",proof_ns);seconds("cleanup",cleanup_ns);
 value("measurement_scope","three identical input topologies/ordered occurrences; workspaceP4 native serial workers1; command attribution inside paired direct/proof context, not isolated product latency/RSS; direct kernels shared, no retained output serialization");
 seconds("paired_total",clock_ns()-started);return fflush(stdout)==0?0:1;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_larch3_named_merge --input PB --storage chain|cdra --export-prefix PATH\n");return 2;}return run(c);}
