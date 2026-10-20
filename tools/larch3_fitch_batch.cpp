// Campaign39 finite adapter controls, not a product parser or biology oracle.
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling.hpp>
#include "larch3_science_fixture.hpp"

using namespace ogi_phylo;
namespace {
constexpr uint64_t none=__UINT64_MAX__, mib=uint64_t{1}<<20;
struct configuration {const char* input{};const char* prefix{};storage_backend storage{storage_backend::chain};uint32_t workers{};};
bool parse(int argc,char** argv,configuration& c){bool storage{};
  for(int i=1;i<argc;++i){const auto* key=argv[i];if(++i==argc)return false;const auto* v=argv[i];
    if(!strcmp(key,"--input")){if(c.input)return false;c.input=v;}else if(!strcmp(key,"--export-prefix")){if(c.prefix)return false;c.prefix=v;}
    else if(!strcmp(key,"--workers")){if(c.workers)return false;if(!strcmp(v,"1"))c.workers=1;else if(!strcmp(v,"4"))c.workers=4;else return false;}
    else if(!strcmp(key,"--storage")){if(storage)return false;storage=true;if(!strcmp(v,"chain"))c.storage=storage_backend::chain;else if(!strcmp(v,"cdra"))c.storage=storage_backend::cdra;else return false;}
    else return false;
  }return c.input&&c.prefix&&c.workers&&storage;
}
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
  if(n<0||size_t(n)>=sizeof(name)){fail(err,errc::resource_limit,0,"Fitch observation path exceeds buffer");return nullptr;}
  auto* f=fopen(name,"wx");if(!f)fail(err,errc::io,0,"cannot exclusively create Fitch observation");return f;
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

constexpr const char* summary_fields[]{"count","initialized_sources","published","reserved_bytes","submitted","succeeded","failed","cancelled",
  "workers_requested","workers_used","peak_active_job_lifetimes","initialization_ns","batch_ns","controller_limit_bytes",
  "controller_current_bytes","controller_peak_bytes","controller_scratch_peak_bytes","controller_allocations","controller_tracked_copy_bytes"};
constexpr const char* job_fields[]{"status","nodes","edges","leaves","active_sites","source_score","source_ua_score","score","ua_score","mutations",
  "alleles","tiles","dp_passes","node_site_cells","edge_site_cells","leaf_lookups","workspace_bytes","payload_copied_bytes","reassignment_ns",
  "validation_score","validation_ua_score","validation_node_site_cells","validation_edge_site_cells","validation_ns",
  "output_limit_bytes","output_current_bytes","output_peak_bytes","output_scratch_peak_bytes","output_allocations","output_tracked_copy_bytes"};
struct job_record {uint64_t source_slot{},source_generation{},slot{},generation{},values[30]{};};
struct response {uint64_t values[19]{};job_record jobs[4]{};};
bool literal(const char*& p,const char* s){const auto n=strlen(s);if(strncmp(p,s,n))return false;p+=n;return true;}
bool integer(const char*& p,uint64_t& value){value=0;const auto* first=p;while(*p>='0'&&*p<='9'){const auto digit=uint64_t(*p++-'0');if(value>(none-digit)/10)return false;value=value*10+digit;}return p!=first;}
template<size_t N> bool fields(const char*& p,const char* const (&names)[N],uint64_t (&values)[N]){
  for(size_t i=0;i<N;++i)if(!literal(p," ")||!literal(p,names[i])||!literal(p,"=")||!integer(p,values[i]))return false;
  return *p++=='\n'&&!*p;
}
bool read_response(FILE* out,response& r,error& err){char line[4096]{};
  if(fseek(out,0,SEEK_SET)||!fgets(line,sizeof(line),out))return fail(err,errc::io,0,"cannot read committed Fitch summary");
  const char* p=line;if(!literal(p,"fitch out")||!fields(p,summary_fields,r.values))return fail(err,errc::malformed,0,"Fitch summary differs from fixed response");
  for(unsigned i=0;i<4;++i){if(!fgets(line,sizeof(line),out))return fail(err,errc::io,i,"missing committed Fitch job response");
    char prefix[64]{};snprintf(prefix,sizeof(prefix),"fitch_job out_%u source=",i);p=line;auto& j=r.jobs[i];
    if(!literal(p,prefix)||!integer(p,j.source_slot)||!literal(p,":")||!integer(p,j.source_generation)||!literal(p," handle=")||
        !integer(p,j.slot)||!literal(p,":")||!integer(p,j.generation)||!fields(p,job_fields,j.values))
      return fail(err,errc::malformed,i,"Fitch job differs from fixed response");
  }
  return (fgetc(out)==EOF&&!ferror(out))||fail(err,errc::malformed,0,"Fitch response contains extra output");
}
bool read_reference(const char* path,graph& out,const load_options& o,error& err){input_source source{};
  return source.open(path,{},*o.memory,err)&&load_native(source.view(),o,out,err)&&finalize_graph(out,o,err);
}
bool scientific_job(const job_record& job,const fitch_metrics& m,const fitch_validation_metrics& v){
  const uint64_t expected[]{uint64_t(fitch_job_status::succeeded),m.nodes,m.edges,m.leaves,m.active_sites,m.source_score,m.source_ua_score,m.score,m.ua_score,
    m.mutations,m.alleles,m.tiles,m.dp_passes,m.node_site_cells,m.edge_site_cells,m.leaf_lookups,m.workspace_bytes,m.payload_copied_bytes};
  for(unsigned i=0;i<18;++i)if(job.values[i]!=expected[i])return false;
  return job.values[19]==v.score&&job.values[20]==v.ua_score&&job.values[21]==v.node_site_cells&&job.values[22]==v.edge_site_cells;
}
struct observations {
  FILE* jobs{};FILE* lifecycle{};
  ~observations(){if(jobs)fclose(jobs);if(lifecycle)fclose(lifecycle);}
  bool initialize(const configuration& c,error& err){jobs=create(c,"jobs.tsv",err);lifecycle=create(c,"lifecycle.tsv",err);if(!jobs||!lifecycle)return false;
    if(fprintf(jobs,"id\tsource_slot\tsource_generation\tslot\tgeneration")<0)return false;
    for(const auto* field:job_fields)if(fprintf(jobs,"\t%s",field)<0)return false;if(fputc('\n',jobs)==EOF)return false;
    if(fprintf(lifecycle,"phase\tobjects\tloads\tinspections\tmain_current\tmain_limit\tmain_peak\tmain_allocations\tmain_copies\tprivate_current\tprivate_reserved\tprivate_peak_sum\tprivate_allocations\tprivate_copies\towned\treserved\taggregate\thas_run")<0)return false;
    const char* names[]{"source","tree","out_0","out_1","out_2","out_3"};
    const char* attrs[]{"slot","generation","kind","nodes","edges","mutations","load","private_current","private_limit","private_allocations","private_copies"};
    for(const auto* n:names)for(const auto* a:attrs)if(fprintf(lifecycle,"\t%s_%s",n,a)<0)return false;return fputc('\n',lifecycle)!=EOF;
  }
  bool phase(const char* name,larch3::workspace& w,const memory_budget& main,larch3::workspace_snapshot& s,error& err){
    if(!w.list_objects(s,err)||s.has_run||s.graph_count!=w.object_count()||s.main_owned_bytes!=main.current()||
        s.main_reserved_bytes!=main.limit()||s.load_count!=w.load_count()||s.inspection_count!=w.inspection_count()||
        s.owned_bytes!=w.owned_bytes()||s.reserved_bytes!=w.reserved_bytes())return fail(err,errc::invalid_graph,0,"Fitch inventory/counter summary differs");
    uint64_t current{},limits{},peak{},allocations{},copies{};
    for(uint64_t i=0;i<s.graph_count;++i){const auto& r=s.graphs[i];const auto* g=w.graph_view(r.handle,err);if(!g)return false;
      if(r.private_budget){if(g->memory==&main||r.private_owned_bytes!=g->memory->current()||r.private_reserved_bytes!=g->memory->limit())return fail(err,errc::invalid_graph,i,"Fitch private graph charges differ");
        current+=g->memory->current();limits+=g->memory->limit();peak+=g->memory->peak();allocations+=g->memory->allocation_count();copies+=g->memory->tracked_copy_bytes();}
    }
    if(current!=s.private_owned_bytes||limits!=s.private_reserved_bytes||s.owned_bytes!=main.current()+current||s.reserved_bytes!=main.limit()+limits)
      return fail(err,errc::invalid_graph,0,"Fitch unique ownership/reservation sum differs");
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
  bool job(unsigned id,const job_record& j,error& err){
    if(fprintf(jobs,"%u\t%llu\t%llu\t%llu\t%llu",id,(unsigned long long)j.source_slot,(unsigned long long)j.source_generation,(unsigned long long)j.slot,(unsigned long long)j.generation)<0)return false;
    for(auto x:j.values)if(fprintf(jobs,"\t%llu",(unsigned long long)x)<0)return fail(err,errc::io,id,"Fitch job observation failed");return fputc('\n',jobs)!=EOF;
  }
  bool close(error& err){bool okay=true;if(jobs&&fclose(jobs))okay=false;jobs=nullptr;if(lifecycle&&fclose(lifecycle))okay=false;lifecycle=nullptr;
    return okay||fail(err,errc::io,0,"Fitch observation close failed");}
};
int run(const configuration& c){
  error err{};auto failed=[&]{fprintf(stderr,"larch3_fitch_batch: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  const auto started=clock_ns();memory_budget main{512*mib},frontend_memory{16*mib},reference_memory{128*mib},sample_memory{128*mib},output_memory{128*mib},initialization_memory{32*mib};
  larch3::workspace_options o{.storage=c.storage,.workers=c.workers,.aggregate_bytes=2048*mib,.controller_bytes=32*mib,.output_bytes=128*mib};
  larch3::workspace w{main,o};larch3::command_frontend frontend{frontend_memory},fitch_frontend{frontend_memory};observations files{};
  if(!files.initialize(c,err))return failed();char text[16384]{},quoted[8192]{};uint64_t command_ns{},direct_ns{},proof_ns{};
  if(!quote(c.input,quoted,sizeof(quoted),err))return failed();snprintf(text,sizeof(text),"load(source, \"%s\");",quoted);
  auto before=clock_ns();if(!command(frontend,w,text,c.workers,err))return failed();const auto load_ns=clock_ns()-before;command_ns+=load_ns;
  larch3::object_handle source{},tree{},outputs[4]{};if(!w.lookup("source",source,err))return failed();const auto* loaded=w.graph_view(source,err);if(!loaded)return failed();
  before=clock_ns();if(!command(frontend,w,"sample(tree, source, 1979, 12);",c.workers,err))return failed();const auto sample_ns=clock_ns()-before;command_ns+=sample_ns;
  if(!w.lookup("tree",tree,err))return failed();const auto* sampled=w.graph_view(tree,err);if(!sampled)return failed();
  graph reference{},direct_sample{},direct_output{};
  load_options reference_options{.memory=&reference_memory,.storage=c.storage,.workers=1};
  load_options sample_options{.memory=&sample_memory,.storage=c.storage,.workers=1};
  // Additional import/sample are reference work, NOT extra resident loads.
  before=clock_ns();if(!read_reference(c.input,reference,reference_options,err))return failed();
  {tree_sampler sampler{};sampling_metrics sampled_work{};
    if(!sampler.initialize(reference,reference_options,err)||!sampler.sample(1979,12,direct_sample,sample_options,sampled_work,err)||
        !sampler.verify(direct_sample,sample_options,err))return failed();}
  direct_ns+=clock_ns()-before;before=clock_ns();
  if(!larch3_test::same_graph(*loaded,reference)||!larch3_test::same_graph(*sampled,direct_sample))
    return fail(err,errc::invalid_graph,0,"resident source/sample differs from separately owned reference"),failed();proof_ns+=clock_ns()-before;
  const char request[]="fitch(out,tree,tree,tree,tree);";before=clock_ns();
  if(!fitch_frontend.begin({reinterpret_cast<const uint8_t*>(request),sizeof(request)-1,0},err)||fitch_frontend.refine(c.workers,err)!=larch3::parse_status::ready)return failed();
  const auto prepare_ns=clock_ns()-before;command_ns+=prepare_ns;
  FILE* response_file=tmpfile();if(!response_file)return fail(err,errc::io,0,"cannot capture actual Fitch response"),failed();
  struct file_owner{FILE* value;~file_owner(){if(value)fclose(value);}} response_owner{response_file};
  larch3::workspace_snapshot first{},after{},replayed{},cleared{};before=clock_ns();
  if(!files.phase("before-fitch",w,main,first,err))return failed();proof_ns+=clock_ns()-before;
  larch3::dispatch_result dispatch{};before=clock_ns();
  if(!fitch_frontend.dispatch(w,response_file,dispatch,err)||dispatch.committed_commands!=1)return failed();
  const auto dispatch_ns=clock_ns()-before;command_ns+=dispatch_ns;
  response observed{};before=clock_ns();if(!read_response(response_file,observed,err))return failed();
  if(observed.values[0]!=4||observed.values[1]!=1||observed.values[2]!=4||observed.values[3]!=1056*mib||
      observed.values[4]!=4||observed.values[5]!=4||observed.values[6]||observed.values[7]||
      observed.values[8]!=c.workers||observed.values[9]!=c.workers||!observed.values[10]||observed.values[10]>c.workers||
      observed.values[13]!=32*mib||observed.values[14]||!observed.values[15]||observed.values[15]>32*mib||
      observed.values[11]+observed.values[12]>dispatch_ns)
    return fail(err,errc::invalid_graph,0,"actual Fitch summary differs from frozen four-job plan"),failed();
  const graph* result[4]{};uint64_t private_peak{},private_allocations{},private_copies{};
  for(unsigned i=0;i<4;++i){char name[64]{};snprintf(name,sizeof(name),"out_%u",i);if(!w.lookup(name,outputs[i],err))return failed();result[i]=w.graph_view(outputs[i],err);if(!result[i])return failed();
    const auto& j=observed.jobs[i];const auto* b=result[i]->memory;
    if(j.source_slot!=tree.slot||j.source_generation!=tree.generation||j.slot!=outputs[i].slot||j.generation!=outputs[i].generation||
        j.values[0]!=uint64_t(fitch_job_status::succeeded)||j.values[24]!=128*mib||j.values[25]!=b->current()||
        j.values[26]!=b->peak()||j.values[27]!=b->scratch_peak()||j.values[28]!=b->allocation_count()||j.values[29]!=b->tracked_copy_bytes()||
        b==&main||result[i]==sampled||result[i]==loaded)return fail(err,errc::invalid_graph,i,"actual Fitch job/private output report differs"),failed();
    for(unsigned previous=0;previous<i;++previous)if(result[i]==result[previous]||b==result[previous]->memory)
      return fail(err,errc::invalid_graph,i,"Fitch outputs alias an owner or private budget"),failed();
    private_peak+=b->peak();private_allocations+=b->allocation_count();private_copies+=b->tracked_copy_bytes();
  }
  if(!files.phase("after-fitch",w,main,after,err)||w.load_count()!=1||w.object_count()!=6)return failed();
  const auto retained_owned=w.owned_bytes(),retained_reserved=w.reserved_bytes(),main_allocations=main.allocation_count(),main_copies=main.tracked_copy_bytes(),main_peak=main.peak();
  const long response_end=ftell(response_file);if(response_end<0)return fail(err,errc::io,0,"Fitch response position failed"),failed();proof_ns+=clock_ns()-before;
  before=clock_ns();if(!fitch_frontend.dispatch(w,response_file,dispatch,err)||dispatch.committed_commands!=1)return failed();
  const auto replay_ns=clock_ns()-before;command_ns+=replay_ns;before=clock_ns();
  if(ftell(response_file)!=response_end||!files.phase("replay",w,main,replayed,err)||!same_snapshot(after,replayed)||
      w.owned_bytes()!=retained_owned||w.reserved_bytes()!=retained_reserved||main.allocation_count()!=main_allocations||
      main.tracked_copy_bytes()!=main_copies||main.peak()!=main_peak||!larch3_test::same_graph(*loaded,reference)||!larch3_test::same_graph(*sampled,direct_sample))
    return fail(err,errc::invalid_graph,0,"consumed Fitch replay changed graph/response/accounting"),failed();proof_ns+=clock_ns()-before;
  // One separate serial direct output is enough for four identical source jobs.
  before=clock_ns();tree_fitch direct{};auto init_options=sample_options;init_options.memory=&initialization_memory;
  init_options.root_boundary={&direct_sample.genome_storage,direct_sample.nodes[direct_sample.root].genome};
  fitch_metrics direct_work{};fitch_validation_metrics direct_validation{};
  load_options output_options{.memory=&output_memory,.storage=c.storage,.workers=1};fitch_options algorithm{};
  if(!direct.initialize(direct_sample,init_options,err)||!direct.reassign(direct_output,output_options,algorithm,direct_work,err)||
      !direct.verify(direct_output,output_options,algorithm,err,&direct_validation))return failed();direct_ns+=clock_ns()-before;
  before=clock_ns();for(unsigned i=0;i<4;++i){if(!larch3_test::same_graph(*result[i],direct_output)||!scientific_job(observed.jobs[i],direct_work,direct_validation)||!files.job(i,observed.jobs[i],err))
      return fail(err,errc::invalid_graph,i,"actual Fitch output/genome/score/work differs from serial direct reference"),failed();}
  if(!larch3_test::same_graph(*loaded,reference)||!larch3_test::same_graph(*sampled,direct_sample)||initialization_memory.current())
    return fail(err,errc::invalid_graph,0,"source/sample preservation or serial scratch cleanup failed"),failed();proof_ns+=clock_ns()-before;
  uint64_t graph_va{},graph_planned{},graph_reserved{},graph_metadata{},graph_index{};
  for(uint64_t i=0;i<after.graph_count;++i){const auto* g=w.graph_view(after.graphs[i].handle,err);if(!g)return failed();
    graph_va+=g->pool.metrics.virtual_bytes;graph_planned+=g->pool.metrics.planned_bytes;graph_reserved+=g->pool.metrics.reserved_bytes;
    graph_metadata+=g->pool.metrics.metadata_bytes;graph_index+=g->genome_storage.index_bytes();}
  value("schema","ogi-phylo-larch3-fitch-batch-v1");value("storage",c.storage==storage_backend::chain?"chain":"cdra");
  number("workers",c.workers);number("sample_seed",1979);number("sample_id",12);number("load_count",w.load_count());number("source_nodes",loaded->nodes.size());
  number("source_edges",loaded->edges.size());number("source_mutations",loaded->mutations.size());number("reference_bytes",loaded->reference_sequence.size);
  for(unsigned i=0;i<19;++i){char key[128]{};snprintf(key,sizeof(key),"fitch_%s",summary_fields[i]);number(key,observed.values[i]);}
  number("direct_nodes",direct_work.nodes);number("direct_edges",direct_work.edges);number("direct_leaves",direct_work.leaves);number("direct_active_sites",direct_work.active_sites);
  number("direct_source_score",direct_work.source_score);number("direct_source_ua_score",direct_work.source_ua_score);number("direct_score",direct_work.score);number("direct_ua_score",direct_work.ua_score);
  number("direct_mutations",direct_work.mutations);number("direct_alleles",direct_work.alleles);number("direct_dp_passes",direct_work.dp_passes);
  number("workspace_owned_live_bytes",retained_owned);number("workspace_reserved_bytes",retained_reserved);
  number("workspace_peak_upper_bound_bytes",main.peak()+private_peak+observed.values[15]);
  number("main_budget_peak_bytes",main.peak());number("cumulative_graph_allocations",main_allocations+private_allocations);number("cumulative_graph_tracked_copy_bytes",main_copies+private_copies);
  number("graph_planned_bytes",graph_planned);number("graph_reserved_bytes",graph_reserved);number("graph_metadata_bytes",graph_metadata);
  number("graph_genome_index_bytes",graph_index);number("graph_retained_virtual_bytes",graph_va);number("frontend_memory_budget_peak_bytes",frontend_memory.peak());
  number("reference_budget_peak_bytes",reference_memory.peak());number("direct_sample_budget_peak_bytes",sample_memory.peak());number("direct_output_budget_peak_bytes",output_memory.peak());
  value("four_independent_outputs","pass");value("repeated_source_handle","pass");value("exact_live_direct_fitch","pass");value("exact_scientific_work_report","pass");
  value("source_sample_genomes_preserved","pass");value("consumed_replay_no_effect","pass");value("unique_workspace_accounting","pass");
  seconds("resident_load",load_ns);seconds("resident_sample",sample_ns);seconds("resident_fitch_prepare",prepare_ns);seconds("resident_fitch_dispatch",dispatch_ns);
  seconds("resident_fitch_replay",replay_ns);seconds("resident_command_attribution",command_ns);
  before=clock_ns();w.clear();direct_output.~graph();::new(static_cast<void*>(&direct_output))graph{};
  direct_sample.~graph();::new(static_cast<void*>(&direct_sample))graph{};reference.~graph();::new(static_cast<void*>(&reference))graph{};
  frontend.~command_frontend();::new(static_cast<void*>(&frontend))larch3::command_frontend{frontend_memory};
  fitch_frontend.~command_frontend();::new(static_cast<void*>(&fitch_frontend))larch3::command_frontend{frontend_memory};
  response_owner.value=nullptr;if(fclose(response_file))return fail(err,errc::io,0,"Fitch response close failed"),failed();
  const auto cleanup_ns=clock_ns()-before;before=clock_ns();
  if(!files.phase("cleared",w,main,cleared,err)||main.current()||reference_memory.current()||sample_memory.current()||output_memory.current()||initialization_memory.current()||frontend_memory.current()||!files.close(err))
    return fail(err,errc::invalid_graph,0,"Fitch cleanup retained charged owners"),failed();proof_ns+=clock_ns()-before;
  value("zero_owned_after_cleanup","pass");seconds("direct_controls",direct_ns);seconds("proof_tsv",proof_ns);seconds("cleanup",cleanup_ns);
  value("measurement_scope","four repeated-input independent jobs; command/API phase attribution inside paired controls, not isolated product latency/RSS; direct reference import/sample/serialFitch and proof included in child; job-lifetime overlap not simultaneous CPU or within-tree parallelism");
  seconds("paired_total",clock_ns()-started);return fflush(stdout)==0?0:1;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_larch3_fitch_batch --input PB --storage chain|cdra --workers 1|4 --export-prefix PATH\n");return 2;}return run(c);}

