// Campaign41/47/48/49 finite owned batch sampling, not independent large biology.
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling.hpp>
#include "larch3_science_fixture.hpp"
using namespace ogi_phylo;
namespace {
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr const char* literal_request="sample_batch(out,source,1979,12,4);";
constexpr const char* expression_request="sample_batch(out,source,2000-21,3*4,2+2);";
constexpr const char* constant_request="const seed=2000-21; const start=3*4; const count=2+2; sample_batch(out,source,seed,start,count);";
enum class numeric_arguments {literals,expressions,constants,path_constants};
struct configuration {const char* input{};const char* prefix{};storage_backend storage{storage_backend::chain};uint32_t workers{};numeric_arguments mode{};};
bool parse(int argc,char** argv,configuration& c){bool storage{},mode_seen{};
  for(int i=1;i<argc;++i){const auto* key=argv[i];if(++i==argc)return false;const auto* v=argv[i];
    if(!strcmp(key,"--input")){if(c.input)return false;c.input=v;}else if(!strcmp(key,"--export-prefix")){if(c.prefix)return false;c.prefix=v;}
    else if(!strcmp(key,"--workers")){if(c.workers)return false;if(!strcmp(v,"1"))c.workers=1;else if(!strcmp(v,"4"))c.workers=4;else return false;}
    else if(!strcmp(key,"--storage")){if(storage)return false;storage=true;if(!strcmp(v,"chain"))c.storage=storage_backend::chain;else if(!strcmp(v,"cdra"))c.storage=storage_backend::cdra;else return false;}
    else if(!strcmp(key,"--numeric-arguments")){if(mode_seen)return false;mode_seen=true;if(!strcmp(v,"expressions"))c.mode=numeric_arguments::expressions;else if(!strcmp(v,"constants"))c.mode=numeric_arguments::constants;else if(!strcmp(v,"path-constants"))c.mode=numeric_arguments::path_constants;else if(strcmp(v,"literals"))return false;}
    else return false;
  }return c.input&&c.prefix&&c.workers&&storage;
}
void number(const char* key,uint64_t n){printf("%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t n){printf("%s_seconds\t%.9f\n",key,double(n)/1e9);}
void value(const char* key,const char* v){printf("%s\t%s\n",key,v);}
bool same_frontend(const larch3::frontend_metrics& a,const larch3::frontend_metrics& b){return a.source_bytes==b.source_bytes&&a.regions==b.regions&&a.rule_runs==b.rule_runs&&a.live_bytes==b.live_bytes&&a.peak_bytes==b.peak_bytes&&a.reused_regions==b.reused_regions&&a.invalidated_regions==b.invalidated_regions;}
void frontend_observation(const char* phase,const larch3::frontend_metrics& m){
 const char* names[]{"source_bytes","regions","rule_runs","live_bytes","peak_bytes","reused_regions","invalidated_regions"};
 const uint64_t values[]{m.source_bytes,m.regions,m.rule_runs,m.live_bytes,m.peak_bytes,m.reused_regions,m.invalidated_regions};
 for(unsigned i=0;i<7;++i){char key[128]{};snprintf(key,sizeof(key),"batch_frontend_%s_%s",phase,names[i]);number(key,values[i]);}}
bool quote(const char* s,char* out,size_t size,error& err){size_t at{};for(;*s;++s){if(*s=='\n'||*s=='\r'||at+3>=size)return fail(err,errc::resource_limit,0,"unsupported input command path");if(*s=='"'||*s=='\\')out[at++]='\\';out[at++]=*s;}out[at]=0;return true;}
bool command(larch3::command_frontend& f,larch3::workspace& w,const char* s,uint32_t workers,error& err){
  larch3::dispatch_result r{};return f.begin({reinterpret_cast<const uint8_t*>(s),strlen(s),0},err)&&
    f.refine(workers,err)==larch3::parse_status::ready&&f.dispatch(w,nullptr,r,err)&&r.committed_commands==1&&
    f.dispatch(w,nullptr,r,err)&&r.committed_commands==1;
}
FILE* create(const configuration& c,const char* suffix,error& err){char name[8192]{};const auto n=snprintf(name,sizeof(name),"%s.%s",c.prefix,suffix);
  if(n<0||size_t(n)>=sizeof(name)){fail(err,errc::resource_limit,0,"sampling observation path exceeds buffer");return nullptr;}
  auto* f=fopen(name,"wx");if(!f)fail(err,errc::io,0,"cannot exclusively create sampling observation");return f;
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


constexpr const char* summary_fields[]{"seed","start","count","published","reserved_bytes","source_prepared","cancelled","workers_requested","workers_used","submitted","succeeded","failed","cancelled_jobs","native_aggregate_reserved_bytes","native_owned_live_bytes","native_owned_peak_upper_bound_bytes","native_scratch_peak_upper_bound_bytes","native_allocations","native_tracked_copy_bytes","native_planned_bytes","native_reserved_bytes","native_metadata_bytes","native_index_bytes","native_virtual_bytes","source_prepare_ns","batch_prepare_ns","batch_ns","total_ns","controller_limit_bytes","controller_current_bytes","controller_peak_bytes","controller_scratch_peak_bytes","controller_allocations","controller_tracked_copy_bytes"};
constexpr const char* job_fields[]{"status","problem","problem_offset","selected_nodes","selected_edges","selected_mutations","selected_alleles","clades","choice_groups","rng_draws","source_edges_examined","selection_signature","workspace_bytes","payload_copied_bytes","plan_ns","emit_ns","genome_ns","finalize_ns","sampling_ns","validation_nodes","validation_edges","validation_clades","validation_leaves","semantics_ns","embedding_ns","validation_ns","output_limit_bytes","output_current_bytes","output_peak_bytes","output_scratch_peak_bytes","output_allocations","output_tracked_copy_bytes"};

struct job_record {
 uint64_t id{},slot{},generation{},values[sizeof(job_fields)/sizeof(*job_fields)]{};
 uint64_t get(const char* key)const{for(size_t i=0;i<sizeof(job_fields)/sizeof(*job_fields);++i)if(!strcmp(key,job_fields[i]))return values[i];return none;}
};
struct response {
 uint64_t source_slot{},source_generation{},values[sizeof(summary_fields)/sizeof(*summary_fields)]{};job_record jobs[4]{};
 uint64_t get(const char* key)const{for(size_t i=0;i<sizeof(summary_fields)/sizeof(*summary_fields);++i)if(!strcmp(key,summary_fields[i]))return values[i];return none;}
};
bool literal(const char*& p,const char* s){const auto n=strlen(s);if(strncmp(p,s,n))return false;p+=n;return true;}
bool integer(const char*& p,uint64_t& value){value=0;const auto* first=p;while(*p>='0'&&*p<='9'){const auto d=uint64_t(*p++-'0');if(value>(none-d)/10)return false;value=value*10+d;}return p!=first;}
template<size_t N> bool fields(const char*& p,const char* const (&keys)[N],uint64_t (&values)[N]){
 for(size_t i=0;i<N;++i)if(!literal(p," ")||!literal(p,keys[i])||!literal(p,"=")||!integer(p,values[i]))return false;return *p++=='\n'&&!*p;}
bool read_response(FILE* stream,response& out,error& err,const larch3::object_handle* loaded=nullptr){char line[8192]{};
 if(fseek(stream,0,SEEK_SET)||!fgets(line,sizeof(line),stream))return fail(err,errc::io,0,"cannot read committed sampling batch");
 if(loaded){const char* p=line;uint64_t slot{},generation{},loads{};
  if(!literal(p,"loaded source handle=")||!integer(p,slot)||!literal(p,":")||!integer(p,generation)||!literal(p," loads=")||!integer(p,loads)||*p++!='\n'||*p||slot!=loaded->slot||generation!=loaded->generation||loads!=1)
   return fail(err,errc::malformed,0,"combined load differs from fixed response");
  if(!fgets(line,sizeof(line),stream))return fail(err,errc::io,0,"missing combined sampling batch response");}
 const char* p=line;if(!literal(p,"sample_batch out source=")||!integer(p,out.source_slot)||!literal(p,":")||!integer(p,out.source_generation)||!fields(p,summary_fields,out.values))
  return fail(err,errc::malformed,0,"sample batch differs from fixed response");
 for(unsigned i=0;i<4;++i){char prefix[64]{};snprintf(prefix,sizeof(prefix),"sample_job out_%u id=",i);if(!fgets(line,sizeof(line),stream))return fail(err,errc::io,i,"missing sample job");p=line;auto& j=out.jobs[i];
  if(!literal(p,prefix)||!integer(p,j.id)||!literal(p," handle=")||!integer(p,j.slot)||!literal(p,":")||!integer(p,j.generation)||!fields(p,job_fields,j.values))
   return fail(err,errc::malformed,i,"sample job differs from fixed response");}
 return (fgetc(stream)==EOF&&!ferror(stream))||fail(err,errc::malformed,0,"extra sampling response output");}
bool read_reference(const char* path,graph& out,const load_options& o,error& err){input_source input{};
 return input.open(path,{},*o.memory,err)&&load_native(input.view(),o,out,err)&&finalize_graph(out,o,err);}
bool same_budget(const job_record& j,const memory_budget& b){
 return j.get("output_limit_bytes")==b.limit()&&j.get("output_current_bytes")==b.current()&&j.get("output_peak_bytes")==b.peak()&&
 j.get("output_scratch_peak_bytes")==b.scratch_peak()&&j.get("output_allocations")==b.allocation_count()&&j.get("output_tracked_copy_bytes")==b.tracked_copy_bytes();}
bool same_work(const job_record& j,const sampling_metrics& m,const sampling_validation_metrics& v){
 return j.get("selected_nodes")==m.selected_nodes&&j.get("selected_edges")==m.selected_edges&&j.get("selected_mutations")==m.selected_mutations&&j.get("selected_alleles")==m.selected_alleles&&
 j.get("clades")==m.clades&&j.get("choice_groups")==m.choice_groups&&j.get("rng_draws")==m.rng_draws&&j.get("source_edges_examined")==m.source_edges_examined&&
 j.get("selection_signature")==m.selection_signature&&j.get("workspace_bytes")==m.workspace_bytes&&j.get("payload_copied_bytes")==m.payload_copied_bytes&&
 j.get("validation_nodes")==v.nodes&&j.get("validation_edges")==v.edges&&j.get("validation_clades")==v.clades&&j.get("validation_leaves")==v.leaves;}
struct observations {
  FILE* jobs{};FILE* lifecycle{};
  ~observations(){if(jobs)fclose(jobs);if(lifecycle)fclose(lifecycle);}
  bool initialize(const configuration& c,error& err){jobs=create(c,"jobs.tsv",err);lifecycle=create(c,"lifecycle.tsv",err);if(!jobs||!lifecycle)return false;
    if(fprintf(jobs,"id\tslot\tgeneration")<0)return false;
    for(const auto* field:job_fields)if(fprintf(jobs,"\t%s",field)<0)return false;if(fputc('\n',jobs)==EOF)return false;
    if(fprintf(lifecycle,"phase\tobjects\tloads\tinspections\tmain_current\tmain_limit\tmain_peak\tmain_allocations\tmain_copies\tprivate_current\tprivate_reserved\tprivate_peak_sum\tprivate_allocations\tprivate_copies\towned\treserved\taggregate\thas_run")<0)return false;
    const char* names[]{"source","out_0","out_1","out_2","out_3"};
    const char* attrs[]{"slot","generation","kind","nodes","edges","mutations","load","private_current","private_limit","private_allocations","private_copies"};
    for(const auto* n:names)for(const auto* a:attrs)if(fprintf(lifecycle,"\t%s_%s",n,a)<0)return false;return fputc('\n',lifecycle)!=EOF;
  }
  bool phase(const char* name,larch3::workspace& w,const memory_budget& main,larch3::workspace_snapshot& s,error& err){
    if(!w.list_objects(s,err)||s.has_run||s.graph_count!=w.object_count()||s.main_owned_bytes!=main.current()||
        s.main_reserved_bytes!=main.limit()||s.load_count!=w.load_count()||s.inspection_count!=w.inspection_count()||
        s.owned_bytes!=w.owned_bytes()||s.reserved_bytes!=w.reserved_bytes())return fail(err,errc::invalid_graph,0,"sampling inventory/counter summary differs");
    uint64_t current{},limits{},peak{},allocations{},copies{};
    for(uint64_t i=0;i<s.graph_count;++i){const auto& r=s.graphs[i];const auto* g=w.graph_view(r.handle,err);if(!g)return false;
      if(r.private_budget){if(g->memory==&main||r.private_owned_bytes!=g->memory->current()||r.private_reserved_bytes!=g->memory->limit())return fail(err,errc::invalid_graph,i,"sampling private graph charges differ");
        current+=g->memory->current();limits+=g->memory->limit();peak+=g->memory->peak();allocations+=g->memory->allocation_count();copies+=g->memory->tracked_copy_bytes();}
    }
    if(current!=s.private_owned_bytes||limits!=s.private_reserved_bytes||s.owned_bytes!=main.current()+current||s.reserved_bytes!=main.limit()+limits)
      return fail(err,errc::invalid_graph,0,"sampling unique ownership/reservation sum differs");
    if(fprintf(lifecycle,"%s",name)<0)return false;
    const uint64_t counters[]{s.graph_count,s.load_count,s.inspection_count,main.current(),main.limit(),main.peak(),main.allocation_count(),main.tracked_copy_bytes(),
      current,limits,peak,allocations,copies,s.owned_bytes,s.reserved_bytes,s.aggregate_limit_bytes,uint64_t(s.has_run)};
    for(auto n:counters)if(fprintf(lifecycle,"\t%llu",(unsigned long long)n)<0)return false;
    const char* names[]{"source","out_0","out_1","out_2","out_3"};for(const auto* n:names){const larch3::workspace_graph_row* row{};
      for(uint64_t i=0;i<s.graph_count;++i)if(!strcmp(s.graphs[i].name,n))row=&s.graphs[i];
      const graph* g=row?w.graph_view(row->handle,err):nullptr;const auto* budget=g&&row->private_budget?g->memory:nullptr;
      const uint64_t values[]{row?row->handle.slot:uint64_t(__UINT32_MAX__),row?row->handle.generation:0,row?uint64_t(row->kind):255,
        row?row->nodes:0,row?row->edges:0,row?row->mutations:0,row?row->load_number:0,budget?budget->current():0,budget?budget->limit():0,
        budget?budget->allocation_count():0,budget?budget->tracked_copy_bytes():0};
      for(auto x:values)if(fprintf(lifecycle,"\t%llu",(unsigned long long)x)<0)return false;
    }return fputc('\n',lifecycle)!=EOF;
  }
  bool job(const job_record& j,error& err){
    if(fprintf(jobs,"%llu\t%llu\t%llu",(unsigned long long)j.id,(unsigned long long)j.slot,(unsigned long long)j.generation)<0)return false;
    for(auto x:j.values)if(fprintf(jobs,"\t%llu",(unsigned long long)x)<0)return fail(err,errc::io,j.id,"sampling job observation failed");return fputc('\n',jobs)!=EOF;
  }
  bool close(error& err){bool okay=true;if(jobs&&fclose(jobs))okay=false;jobs=nullptr;if(lifecycle&&fclose(lifecycle))okay=false;lifecycle=nullptr;
    return okay||fail(err,errc::io,0,"sampling observation close failed");}
};

int run(const configuration& c){
 error err{};auto failed=[&]{fprintf(stderr,"larch3_sample_batch: %s (code%u offset%llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
 const auto started=clock_ns();memory_budget main{512*mib},frontend_memory{16*mib},reference_memory{128*mib},direct_prepare_memory{32*mib};
 const bool path_constants=c.mode==numeric_arguments::path_constants,constants=c.mode==numeric_arguments::constants,expressions=c.mode==numeric_arguments::expressions;
 const bool observe_frontend=constants||path_constants;
 larch3::workspace_options o{.storage=c.storage,.workers=c.workers,.aggregate_bytes=2048*mib,.controller_bytes=32*mib,.output_bytes=128*mib};
 larch3::workspace w{main,o};larch3::command_frontend frontend{frontend_memory},batch_frontend{frontend_memory};observations files{};
 if(!files.initialize(c,err))return failed();char text[16384]{},quoted[8192]{};if(!quote(c.input,quoted,sizeof(quoted),err))return failed();snprintf(text,sizeof(text),"load(source, \"%s\");",quoted);
 uint64_t command_ns{},direct_ns{},proof_ns{},load_ns{};auto before=clock_ns();
 if(!path_constants){if(!command(frontend,w,text,c.workers,err))return failed();load_ns=clock_ns()-before;command_ns+=load_ns;}
 larch3::object_handle source{},outputs[4]{};const graph* loaded{};
 if(!path_constants){if(!w.lookup("source",source,err))return failed();loaded=w.graph_view(source,err);if(!loaded)return failed();}
 graph reference{};load_options reference_options{.memory=&reference_memory,.storage=c.storage,.workers=1};before=clock_ns();
 if(!read_reference(c.input,reference,reference_options,err))return failed();direct_ns+=clock_ns()-before;before=clock_ns();
 if(!path_constants&&!larch3_test::same_graph(*loaded,reference))return fail(err,errc::invalid_graph,0,"resident source differs from separate reference"),failed();proof_ns+=clock_ns()-before;
 if(path_constants){const auto n=snprintf(text,sizeof(text),"const data=\"%s\"; const input=data; const seed=2000-21; const start=3*4; const count=2+2; load(source,input); sample_batch(out,source,seed,start,count);",quoted);
  if(strlen(c.input)>4095||n<0||size_t(n)>=sizeof(text))return fail(err,errc::resource_limit,0,"combined path-constant source exceeds checked bounds"),failed();}
 const auto* request=path_constants?text:constants?constant_request:expressions?expression_request:literal_request;before=clock_ns();
 if(!batch_frontend.begin({reinterpret_cast<const uint8_t*>(request),strlen(request),0},err)||batch_frontend.refine(c.workers,err)!=larch3::parse_status::ready)return failed();
 const auto refined_metrics=observe_frontend?batch_frontend.metrics():larch3::frontend_metrics{};
 const auto prepare_ns=clock_ns()-before;command_ns+=prepare_ns;FILE* response_file=tmpfile();if(!response_file)return fail(err,errc::io,0,"cannot capture sample batch"),failed();
 struct file_owner{FILE* value;~file_owner(){if(value)fclose(value);}} response_owner{response_file};
 larch3::workspace_snapshot first{},after{},replay{},dropped{},cleared{};before=clock_ns();if(!files.phase(path_constants?"before-submission":"before-batch",w,main,first,err))return failed();proof_ns+=clock_ns()-before;
 const uint64_t committed=path_constants?2:1;larch3::dispatch_result dispatch{};before=clock_ns();if(!batch_frontend.dispatch(w,response_file,dispatch,err)||dispatch.committed_commands!=committed)return failed();
 const auto dispatch_ns=clock_ns()-before;command_ns+=dispatch_ns;before=clock_ns();
 if(path_constants){if(!w.lookup("source",source,err))return failed();loaded=w.graph_view(source,err);
  if(!loaded||!larch3_test::same_graph(*loaded,reference))return fail(err,errc::invalid_graph,0,"post-combined source differs from pre-imported reference"),failed();}
 response observed{};if(!read_response(response_file,observed,err,path_constants?&source:nullptr))return failed();
 if(observed.source_slot!=source.slot||observed.source_generation!=source.generation||observed.get("seed")!=1979||observed.get("start")!=12||observed.get("count")!=4||
  observed.get("published")!=4||observed.get("reserved_bytes")!=1056*mib||observed.get("source_prepared")!=1||observed.get("cancelled")||
  observed.get("workers_requested")!=c.workers||observed.get("workers_used")!=c.workers||observed.get("submitted")!=4||observed.get("succeeded")!=4||
  observed.get("failed")||observed.get("cancelled_jobs")||observed.get("controller_limit_bytes")!=32*mib||observed.get("controller_current_bytes")||
  !observed.get("controller_peak_bytes")||observed.get("controller_peak_bytes")>32*mib||observed.get("total_ns")>dispatch_ns)
  return fail(err,errc::invalid_graph,0,"actual sampling summary differs from frozen plan"),failed();
 const graph* result[4]{};uint64_t private_peak{},private_allocations{},private_copies{};
 for(unsigned i=0;i<4;++i){char name[64]{};snprintf(name,sizeof(name),"out_%u",i);if(!w.lookup(name,outputs[i],err))return failed();result[i]=w.graph_view(outputs[i],err);if(!result[i])return failed();
  const auto& j=observed.jobs[i];if(j.id!=12+i||j.slot!=outputs[i].slot||j.generation!=outputs[i].generation||j.get("status")!=uint64_t(sampling_job_status::succeeded)||
   j.get("problem")||j.get("problem_offset")||j.get("output_limit_bytes")!=128*mib||!same_budget(j,*result[i]->memory)||result[i]->memory==&main||result[i]==loaded)
   return fail(err,errc::invalid_graph,i,"sample output/report owner differs"),failed();
  for(unsigned k=0;k<i;++k)if(result[k]==result[i]||result[k]->memory==result[i]->memory)return fail(err,errc::invalid_graph,i,"sample outputs alias owners"),failed();
  private_peak+=result[i]->memory->peak();private_allocations+=result[i]->memory->allocation_count();private_copies+=result[i]->memory->tracked_copy_bytes();}
 if(!files.phase(path_constants?"after-submission":"after-batch",w,main,after,err))return failed();
 const auto live_before=w.owned_bytes(),retained=w.reserved_bytes(),main_allocations=main.allocation_count(),main_copies=main.tracked_copy_bytes(),main_peak=main.peak();
 const auto envelope=main_peak+private_peak+observed.get("controller_peak_bytes");
 if(observed.get("native_owned_live_bytes")!=live_before||observed.get("native_owned_peak_upper_bound_bytes")!=envelope||
  observed.get("native_allocations")!=main_allocations+private_allocations+observed.get("controller_allocations")||
  observed.get("native_tracked_copy_bytes")!=main_copies+private_copies+observed.get("controller_tracked_copy_bytes"))
  return fail(err,errc::invalid_graph,0,"successful native borrowed-budget accounting differs"),failed();
 const auto response_end=ftell(response_file);if(response_end<0)return fail(err,errc::io,0,"sample response position failed"),failed();proof_ns+=clock_ns()-before;
 before=clock_ns();if(!batch_frontend.dispatch(w,response_file,dispatch,err)||dispatch.committed_commands!=committed)return failed();const auto replay_ns=clock_ns()-before;command_ns+=replay_ns;before=clock_ns();
 const auto replayed_metrics=observe_frontend?batch_frontend.metrics():larch3::frontend_metrics{};
 if(observe_frontend&&(!same_frontend(refined_metrics,replayed_metrics)||refined_metrics.source_bytes!=strlen(request)||refined_metrics.live_bytes>refined_metrics.peak_bytes))
  return fail(err,errc::invalid_graph,0,"constant-prefix frontend changed through consumed replay"),failed();
 if(ftell(response_file)!=response_end||!files.phase("replay",w,main,replay,err)||!same_snapshot(after,replay)||main.allocation_count()!=main_allocations||
  main.tracked_copy_bytes()!=main_copies||main.peak()!=main_peak||!larch3_test::same_graph(*loaded,reference))
  return fail(err,errc::invalid_graph,0,"consumed sampling replay/source preservation differs"),failed();
 const auto source_nodes=loaded->nodes.size(),source_edges=loaded->edges.size(),source_mutations=loaded->mutations.size(),source_alleles=loaded->alleles.size(),reference_bytes=loaded->reference_sequence.size;
 uint64_t leaves{};for(uint64_t i=0;i<loaded->nodes.size();++i)leaves+=loaded->nodes[i].kind==node_kind::leaf;
 // No sampler/helper borrowing this resident source survives API return or this proof.
 loaded=nullptr;proof_ns+=clock_ns()-before;before=clock_ns();if(!w.drop_graph(source,err))return failed();const auto drop_ns=clock_ns()-before;command_ns+=drop_ns;before=clock_ns();
 if(!files.phase("dropped-source",w,main,dropped,err)||w.graph_view(source,err))return fail(err,errc::invalid_graph,0,"resident source did not retire"),failed();err={};
 const auto live_after=w.owned_bytes();if(w.object_count()!=4||w.load_count()!=1||w.inspection_count()||w.reserved_bytes()!=retained||
  main.allocation_count()!=main_allocations||main.tracked_copy_bytes()!=main_copies)return fail(err,errc::invalid_graph,0,"source drop changed publication history"),failed();proof_ns+=clock_ns()-before;
 uint64_t direct_peak{};
 // ONE direct sampler on a separate source, prepared only AFTER the actual
 // resident source is gone. Exactly one direct output is alive at a time.
 {tree_sampler direct{};auto init=reference_options;init.memory=&direct_prepare_memory;init.root_boundary={&reference.genome_storage,reference.nodes[reference.root].genome};
  before=clock_ns();if(!direct.initialize(reference,init,err))return failed();direct_ns+=clock_ns()-before;
  for(unsigned i=0;i<4;++i){memory_budget memory{128*mib};graph candidate{};load_options options{.memory=&memory,.storage=c.storage,.workers=1,
    .root_boundary={&reference.genome_storage,reference.nodes[reference.root].genome}};
   sampling_metrics sampled{};sampling_validation_metrics verified{};before=clock_ns();
   if(!direct.sample(1979,12+i,candidate,options,sampled,err)||!direct.verify(candidate,options,err,&verified))return failed();direct_ns+=clock_ns()-before;before=clock_ns();
   if(!larch3_test::same_graph(*result[i],candidate)||!same_work(observed.jobs[i],sampled,verified)||!same_budget(observed.jobs[i],memory)||
    !same_budget(observed.jobs[i],*result[i]->memory)||!files.job(observed.jobs[i],err))return fail(err,errc::invalid_graph,i,"post-source-drop exact sample/direct work/budget differs"),failed();
   if(memory.peak()>direct_peak)direct_peak=memory.peak();proof_ns+=clock_ns()-before;before=clock_ns();candidate.~graph();::new(static_cast<void*>(&candidate))graph{};direct_ns+=clock_ns()-before;
   if(memory.current())return fail(err,errc::invalid_graph,i,"serial direct candidate leaked charged memory"),failed();}
 }
 if(direct_prepare_memory.current())return fail(err,errc::invalid_graph,0,"direct preparation scratch retained"),failed();
 uint64_t graph_va{},graph_planned{},graph_reserved{},graph_metadata{},graph_index{};
 for(const auto* g:result){graph_va+=g->pool.metrics.virtual_bytes;graph_planned+=g->pool.metrics.planned_bytes;graph_reserved+=g->pool.metrics.reserved_bytes;
  graph_metadata+=g->pool.metrics.metadata_bytes;graph_index+=g->genome_storage.index_bytes();}
 value("schema",path_constants?"ogi-phylo-larch3-sample-batch-path-constants-v1":constants?"ogi-phylo-larch3-sample-batch-constants-v1":expressions?"ogi-phylo-larch3-sample-batch-expressions-v1":"ogi-phylo-larch3-sample-batch-v1");
 if(path_constants||constants||expressions){value("numeric_arguments",path_constants?"path-constants":constants?"constants":"expressions");value("batch_command",request);}
 if(observe_frontend){frontend_observation("after_refine",refined_metrics);frontend_observation("after_replay",replayed_metrics);}
 value("storage",c.storage==storage_backend::chain?"chain":"cdra");number("workers",c.workers);number("load_count",w.load_count());
 number("source_nodes",source_nodes);number("source_edges",source_edges);number("source_mutations",source_mutations);number("source_alleles",source_alleles);number("source_leaves",leaves);number("reference_bytes",reference_bytes);
 for(size_t i=0;i<sizeof(summary_fields)/sizeof(*summary_fields);++i){char key[128]{};snprintf(key,sizeof(key),"sample_%s",summary_fields[i]);number(key,observed.values[i]);}
 number("workspace_owned_before_source_drop_bytes",live_before);number("workspace_owned_after_source_drop_bytes",live_after);number("workspace_reserved_bytes",retained);
 number("workspace_peak_upper_bound_bytes",envelope);number("main_budget_peak_bytes",main_peak);number("cumulative_graph_allocations",main_allocations+private_allocations);
 number("cumulative_graph_tracked_copy_bytes",main_copies+private_copies);number("retained_output_graph_planned_bytes",graph_planned);number("retained_output_graph_reserved_bytes",graph_reserved);
 number("retained_output_graph_metadata_bytes",graph_metadata);number("retained_output_graph_genome_index_bytes",graph_index);number("retained_output_graph_virtual_bytes",graph_va);
 number("frontend_memory_budget_peak_bytes",frontend_memory.peak());number("reference_budget_peak_bytes",reference_memory.peak());number("direct_prepare_budget_peak_bytes",direct_prepare_memory.peak());
 number("one_direct_output_budget_peak_bytes",direct_peak);
 value("four_independent_outputs","pass");value("exact_post_source_drop_direct_samples","pass");value("exact_sample_work_report","pass");value("source_genomes_preserved","pass");
 value("consumed_replay_no_effect","pass");value("stale_source_handle","pass");value("unique_workspace_accounting","pass");value("one_direct_output_at_a_time","pass");
 if(path_constants){seconds("resident_submission_prepare",prepare_ns);seconds("resident_submission_dispatch",dispatch_ns);seconds("resident_submission_replay",replay_ns);}
 else{seconds("resident_load",load_ns);seconds("resident_batch_prepare",prepare_ns);seconds("resident_batch_dispatch",dispatch_ns);seconds("resident_batch_replay",replay_ns);}seconds("resident_drop_source",drop_ns);
 seconds("resident_command_attribution",command_ns);before=clock_ns();w.clear();reference.~graph();::new(static_cast<void*>(&reference))graph{};
 frontend.~command_frontend();::new(static_cast<void*>(&frontend))larch3::command_frontend{frontend_memory};batch_frontend.~command_frontend();::new(static_cast<void*>(&batch_frontend))larch3::command_frontend{frontend_memory};
 response_owner.value=nullptr;if(fclose(response_file))return fail(err,errc::io,0,"sampling response close failed"),failed();const auto cleanup_ns=clock_ns()-before;before=clock_ns();
 if(!files.phase("cleared",w,main,cleared,err)||main.current()||frontend_memory.current()||reference_memory.current()||direct_prepare_memory.current()||!files.close(err))
  return fail(err,errc::invalid_graph,0,"sampling cleanup retained charged owners"),failed();proof_ns+=clock_ns()-before;
 value("zero_owned_after_cleanup","pass");seconds("direct_controls",direct_ns);seconds("proof_tsv",proof_ns);seconds("cleanup",cleanup_ns);
 value("measurement_scope",path_constants?"prepared pool workers not observed overlap/CPU; four owned samples of one no-choice tree; actual combined path-alias load+batch API submission/replay PLUSdirect source-drop API within paired proof/direct context; source fullrecords/genomes match pre-imported reference AFTER combined dispatch/replay, not a pre-sampling resident stamp; no CLIcheck/file-reader invocation or isolatedloadtiming; shared sampling kernels not independent large biology":"prepared pool workers not observed overlap/CPU; four owned samples of one no-choice tree, not four distinct topologies; typed load/batch/replay PLUSdirect source-dropAPI attribution within paired direct/proof context; source dropped before one-at-a-time direct samples; shared sampling kernels not independent large biology");
 seconds("paired_total",clock_ns()-started);return fflush(stdout)==0?0:1;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_larch3_sample_batch --input PB --storage chain|cdra --workers 1|4 --export-prefix PATH [--numeric-arguments literals|expressions|constants|path-constants]\n");return 2;}return run(c);}
