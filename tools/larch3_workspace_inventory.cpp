// Campaign37 development control: no product parser, scheduler or file format.
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/sampling.hpp>
#include "larch3_science_fixture.hpp"

using namespace ogi_phylo;
namespace {
constexpr uint64_t none=__UINT64_MAX__, gib=uint64_t{1}<<30;
struct configuration {const char* input{};const char* baseline{};const char* prefix{};storage_backend storage{storage_backend::chain};uint64_t roots[4]{};bool given{};};
bool root_list(const char* s,uint64_t* roots){for(unsigned i=0;i<4;++i){uint64_t n{};bool digit{};while(*s&&*s!=','){if(*s<'0'||*s>'9'||n>(none-uint64_t(*s-'0'))/10)return false;n=n*10+uint64_t(*s++-'0');digit=true;}if(!digit||!n)return false;roots[i]=n;if(i<3){if(*s++!=',')return false;}else if(*s)return false;}return true;}
bool parse(int argc,char** argv,configuration& c){for(int i=1;i<argc;++i){const auto* key=argv[i];if(++i==argc)return false;const auto* v=argv[i];
  if(!strcmp(key,"--input")){if(c.input)return false;c.input=v;}else if(!strcmp(key,"--source-state")){if(c.baseline)return false;c.baseline=v;}
  else if(!strcmp(key,"--export-prefix")){if(c.prefix)return false;c.prefix=v;}else if(!strcmp(key,"--roots")){if(c.given||!root_list(v,c.roots))return false;c.given=true;}
  else if(!strcmp(key,"--storage")){if(!strcmp(v,"chain"))c.storage=storage_backend::chain;else if(!strcmp(v,"cdra"))c.storage=storage_backend::cdra;else return false;}else return false;
}return c.input&&c.baseline&&c.prefix&&c.given;}
void integer(const char* key,uint64_t n){printf("%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t ns){printf("%s_seconds\t%.9f\n",key,double(ns)/1e9);}
void value(const char* key,const char* v){printf("%s\t%s\n",key,v);}
bool path(char* out,size_t size,const configuration& c,const char* suffix,error& err){const auto n=snprintf(out,size,"%s.%s",c.prefix,suffix);return (n>=0&&size_t(n)<size)||fail(err,errc::resource_limit,0,"lifecycle observation path exceeds buffer");}
FILE* open_observation(const configuration& c,const char* suffix,error& err){char name[8192]{};if(!path(name,sizeof(name),c,suffix,err))return nullptr;auto* file=fopen(name,"wx");if(!file)fail(err,errc::io,0,"cannot exclusively create lifecycle observation");return file;}
bool quote(const char* s,char* out,size_t size,error& err){size_t at{};for(;*s;++s){if(*s=='\n'||*s=='\r'||at+3>=size)return fail(err,errc::resource_limit,0,"input command path is unsupported or too long");if(*s=='"'||*s=='\\')out[at++]='\\';out[at++]=*s;}out[at]=0;return true;}
bool command(larch3::command_frontend& f,larch3::workspace& w,const char* s,error& err){larch3::dispatch_result r{};byte_view text{reinterpret_cast<const uint8_t*>(s),strlen(s),0};
  return f.begin(text,err)&&f.refine(4,err)==larch3::parse_status::ready&&f.dispatch(w,nullptr,r,err)&&r.committed_commands==1&&f.dispatch(w,nullptr,r,err)&&r.committed_commands==1;}

// Compare the canonical state selected by the immediate C36 summary, field by field. Never
// write it or walk a historical manifest. Its portable stream excludes padding,
// allocator-private handles, pointers, statistics and timing.
bool unchanged(const graph& g,const char* baseline,error& err){auto* file=fopen(baseline,"rb");if(!file)return fail(err,errc::io,0,"cannot read immediate source state");bool okay=true;
  auto n=[&](uint64_t x){uint8_t bytes[8]{};if(okay){okay=fread(bytes,1,8,file)==8;for(unsigned i=0;okay&&i<8;++i)okay=bytes[i]==uint8_t(x>>(8*i));}};
  auto ref=[&](text_ref r){n(r.offset);n(r.size);};
  n(0x314554415453334cULL);n(g.root);n(uint64_t(g.format));n(g.finalized);ref(g.reference_id);ref(g.reference_sequence);ref(g.newick);
  n(g.nodes.size());n(g.edges.size());n(g.mutations.size());n(g.alleles.size());n(g.strings.size());n(g.samples.size());n(g.annotations.size());
  for(uint64_t i=0;i<g.nodes.size();++i){const auto& x=g.nodes[i];n(uint64_t(x.source_id));n(uint64_t(x.kind));ref(x.label);ref(x.compat_sample);n(x.compat_sample_present);n(x.samples_begin);n(x.sample_count);n(x.annotations_begin);n(x.annotation_count);n(x.outgoing_begin);n(x.outgoing_count);n(x.incoming_begin);n(x.incoming_count);n(x.genome.count);
    auto cursor=g.genome_storage.begin(x.genome);genome_entry e{};uint64_t count{};while(g.genome_storage.next(cursor,e)){n(uint64_t(int64_t(e.position)));n(uint64_t(int64_t(e.base)));++count;}if(count!=x.genome.count)okay=false;}
  for(uint64_t i=0;i<g.edges.size();++i){const auto& x=g.edges[i];n(uint64_t(x.source_id));n(x.parent);n(x.child);n(x.clade);n(x.mutation_begin);n(x.mutation_count);n(larch3_test::float_bits(x.weight));}
  for(uint64_t i=0;i<g.mutations.size();++i){const auto& x=g.mutations[i];n(uint64_t(int64_t(x.position)));n(uint64_t(int64_t(x.parent)));n(uint64_t(int64_t(x.reference)));n(x.has_reference);n(x.alleles_begin);n(x.allele_count);ref(x.chromosome);}
  for(uint64_t i=0;i<g.alleles.size();++i)n(uint64_t(int64_t(g.alleles[i])));for(uint64_t i=0;i<g.strings.size();++i)if(okay)okay=fgetc(file)==g.strings[i];
  for(uint64_t i=0;i<g.samples.size();++i)ref(g.samples[i]);for(uint64_t i=0;i<g.annotations.size();++i)ref(g.annotations[i]);
  n(g.outgoing.size());for(uint64_t i=0;i<g.outgoing.size();++i)n(g.outgoing[i]);n(g.incoming.size());for(uint64_t i=0;i<g.incoming.size();++i)n(g.incoming[i]);n(g.topological.size());for(uint64_t i=0;i<g.topological.size();++i)n(g.topological[i]);
  if(fgetc(file)!=EOF||ferror(file))okay=false;if(fclose(file))okay=false;return okay||fail(err,errc::invalid_graph,0,"complete source field/genome stream differs from immediate baseline");
}
bool same_working(const working_tree& a,const working_tree& b){if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()||b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;
    auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);for(;;){genome_entry ae{},be{};const auto ah=a.source()->genome_storage.next(ac,ae),bh=b.source()->genome_storage.next(bc,be);if(ah!=bh)return false;if(!ah)break;if(ae.position!=be.position||ae.base!=be.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}return true;}
bool boundary(const anchored_retained_session& a,const anchored_retained_session& b,bool published){if(!larch3_test::same_session(a,b))return false;for(unsigned i=0;i<4;++i){if(!same_working(*a.working(i),*b.working(i)))return false;if(published&&(!larch3_test::same_graph(*a.projection(i),*b.projection(i))||!larch3_test::same_graph(*a.output(i),*b.output(i))))return false;}return true;}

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
constexpr const char* counter_names[]{"owned","reserved","main_current","main_allocations","main_copies","loads","inspections","objects",
  "session_allocations","session_copies","trials","queries","publications","accepted","ties","worse","exhausted",
  "private_current","private_allocations","private_copies"};
struct counters {uint64_t values[20]{};};
counters capture(const larch3::workspace& w,const memory_budget& main,const anchored_retained_session* session){
  counters out{{w.owned_bytes(),w.reserved_bytes(),main.current(),main.allocation_count(),main.tracked_copy_bytes(),
    w.load_count(),w.inspection_count(),w.object_count()}};
  if(session){const auto m=session->metrics();const uint64_t rest[]{m.allocation_count,m.tracked_copy_bytes,m.completed_trials,
    m.query_count,m.committed,m.accepted,m.ties,m.worse,m.exhausted};for(unsigned i=0;i<9;++i)out.values[i+8]=rest[i];}
  // Only the fixed source name can own a private result in this finite recipe.
  // Checked metadata lookup is bounded; no graph traversal or inspect effects.
  larch3::object_handle result{};error absent{};
  if(w.lookup("source",result,absent)){const auto* g=w.graph_view(result,absent);if(g&&g->memory!=&main){
    out.values[17]=g->memory->current();out.values[18]=g->memory->allocation_count();out.values[19]=g->memory->tracked_copy_bytes();}}
  return out;
}
bool same_counters(const counters& a,const counters& b){for(unsigned i=0;i<20;++i)if(a.values[i]!=b.values[i])return false;return true;}
bool actual_snapshot(const larch3::workspace_snapshot& s,const larch3::workspace& w,const memory_budget& main,
    const anchored_retained_session* session,error& err){
  if(s.graph_count!=w.object_count()||s.main_owned_bytes!=main.current()||s.main_reserved_bytes!=main.limit()||
      s.load_count!=w.load_count()||s.inspection_count!=w.inspection_count()||s.owned_bytes!=w.owned_bytes()||
      s.reserved_bytes!=w.reserved_bytes()||s.aggregate_limit_bytes!=12*gib||s.has_run!=bool(session))
    return fail(err,errc::invalid_graph,0,"copied workspace summary differs from actual owners");
  uint64_t owned{},reserved{};for(uint64_t i=0;i<s.graph_count;++i){const auto& r=s.graphs[i];larch3::object_handle h{};
    const auto* g=w.graph_view(r.handle,err);
    if(!g||!w.lookup(r.name,h,err)||!same_handle(h,r.handle)||(i&&s.graphs[i-1].handle.slot>=r.handle.slot)||
        r.nodes!=g->nodes.size()||r.edges!=g->edges.size()||r.mutations!=g->mutations.size()||
        r.private_budget!=(g->memory!=&main)||r.private_owned_bytes!=(r.private_budget?g->memory->current():0)||
        r.private_reserved_bytes!=(r.private_budget?g->memory->limit():0))
      return fail(err,errc::invalid_graph,i,"copied graph row differs from actual checked graph");
    owned+=r.private_owned_bytes;reserved+=r.private_reserved_bytes;
  }
  uint64_t run_owned{};if(session){larch3::run_handle handle{};larch3::run_stats run{};
    if(!w.lookup_run(s.run.name,handle,err)||!w.inspect(handle,run,err)||handle.generation!=s.run.handle.generation||
        handle.owner!=s.run.handle.owner||run.phase!=s.run.phase||!same_handle(run.source,s.run.source)||
        w.graph_view(s.run.source,err)!=session->source())return fail(err,errc::invalid_graph,0,"copied run row differs from live run");
    run_owned=session->atlas()->memory()->current()+session->metrics().merge_budget.current;
    for(unsigned slot=0;slot<4;++slot)for(unsigned phase=0;phase<3;++phase)run_owned+=session->graph_budget(slot,phase).current;
  }
  if(s.private_owned_bytes!=owned||s.private_reserved_bytes!=reserved||s.run_owned_bytes!=run_owned||
      s.owned_bytes!=s.main_owned_bytes+owned+run_owned||s.reserved_bytes!=s.main_reserved_bytes+reserved+s.run_reserved_bytes)
    return fail(err,errc::invalid_graph,0,"copied unique owner accounting does not sum");return true;
}
struct observations {
  FILE* trials{};FILE* jobs{};FILE* objects{};FILE* states{};
  ~observations(){if(trials)fclose(trials);if(jobs)fclose(jobs);if(objects)fclose(objects);if(states)fclose(states);}
  bool initialize(const configuration& c,error& err){
    trials=open_observation(c,"trials.tsv",err);jobs=open_observation(c,"jobs.tsv",err);
    objects=open_observation(c,"objects.tsv",err);states=open_observation(c,"states.tsv",err);
    if(!trials||!jobs||!objects||!states)return false;
    if(fprintf(trials,"run\tid\ttrial\tstate_before\tstate_after\tattempts\tinvalid\tincumbent\tincumbent_ua\tcandidate\tcandidate_ua\taccepted\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\tremoved_count\tnew_count\tremoved0\tremoved1\tremoved2\tremoved3\tnew0\tnew1\tnew2\tnew3\tnode_slots\tedge_slots\tcandidate_nodes\tcandidate_edges\tretained_nodes\tretained_edges\n")<0||
      fprintf(jobs,"run\tid\troot\tseed\tinitial_rng\tfinal_rng\toriginal_score\tprior_score\tprior_ua\tinitial_score\tinitial_ua\tfinal_score\tfinal_ua\ttrials\tqueries\taccepted\tties\tworse\texhausted\tpublication_requested\tpublication_phase\tcommitted\n")<0||
      fprintf(objects,"phase\ttype\tname\tslot\tgeneration\tkind\tnodes\tedges\tmutations\tload_number\tprivate_budget\tprivate_owned_bytes\tprivate_reserved_bytes\trun_phase\tsource_slot\tsource_generation\n")<0||
      fprintf(states,"phase\tgraph_count\thas_run\tmain_owned_bytes\tmain_reserved_bytes\tprivate_owned_bytes\tprivate_reserved_bytes\trun_owned_bytes\trun_reserved_bytes\towned_bytes\treserved_bytes\taggregate_limit_bytes\tload_count\tinspection_count")<0)return false;
    const char* prefixes[]{"before","after"};for(const char* prefix:prefixes)for(const char* key:counter_names)if(fprintf(states,"\t%s_%s",prefix,key)<0)return false;
    return fputc('\n',states)!=EOF;
  }
  bool observe(const char* phase,larch3::workspace& w,const memory_budget& main,larch3::command_frontend& frontend,
      const anchored_retained_session* session,larch3::workspace_snapshot& snapshot,uint64_t& command_ns,uint64_t& proof_ns,error& err){
    auto before=clock_ns();const auto first=capture(w,main,session);
    const graph* projections[4]{};const graph* outputs[4]{};const working_tree* working[4]{};
    if(session)for(unsigned i=0;i<4;++i){projections[i]=session->projection(i);outputs[i]=session->output(i);working[i]=session->working(i);}
    if(!w.list_objects(snapshot,err)||!actual_snapshot(snapshot,w,main,session,err))return false;
    proof_ns+=clock_ns()-before;before=clock_ns();
    // Null output still executes the typed observation; replay consumes nothing new.
    if(!command(frontend,w,"objects;",err))return false;command_ns+=clock_ns()-before;before=clock_ns();
    larch3::workspace_snapshot second{};if(!w.list_objects(second,err)||!same_snapshot(snapshot,second))return fail(err,errc::invalid_graph,0,"typed inventory changed copied rows");
    const auto after=capture(w,main,session);if(!same_counters(first,after))return fail(err,errc::invalid_graph,0,"read-only inventory changed owner/science/copy counters");
    if(session)for(unsigned i=0;i<4;++i)if(projections[i]!=session->projection(i)||outputs[i]!=session->output(i)||working[i]!=session->working(i))
      return fail(err,errc::invalid_graph,i,"inventory expired live scientific views");
    for(uint64_t i=0;i<snapshot.graph_count;++i){const auto& r=snapshot.graphs[i];
      if(fprintf(objects,"%s\tgraph\t%s\t%u\t%llu\t%u\t%llu\t%llu\t%llu\t%llu\t%u\t%llu\t%llu\t255\t4294967295\t0\n",
          phase,r.name,r.handle.slot,(unsigned long long)r.handle.generation,unsigned(r.kind),(unsigned long long)r.nodes,
          (unsigned long long)r.edges,(unsigned long long)r.mutations,(unsigned long long)r.load_number,unsigned(r.private_budget),
          (unsigned long long)r.private_owned_bytes,(unsigned long long)r.private_reserved_bytes)<0)return false;
    }
    if(snapshot.has_run){const auto& r=snapshot.run;
      if(fprintf(objects,"%s\trun\t%s\t4294967295\t%llu\t3\t0\t0\t0\t0\t0\t0\t0\t%u\t%u\t%llu\n",
          phase,r.name,(unsigned long long)r.handle.generation,unsigned(r.phase),r.source.slot,(unsigned long long)r.source.generation)<0)return false;
    }
    const uint64_t summary[]{snapshot.graph_count,uint64_t(snapshot.has_run),snapshot.main_owned_bytes,snapshot.main_reserved_bytes,
      snapshot.private_owned_bytes,snapshot.private_reserved_bytes,snapshot.run_owned_bytes,snapshot.run_reserved_bytes,
      snapshot.owned_bytes,snapshot.reserved_bytes,snapshot.aggregate_limit_bytes,snapshot.load_count,snapshot.inspection_count};
    if(fprintf(states,"%s",phase)<0)return false;
    for(auto x:summary)if(fprintf(states,"\t%llu",(unsigned long long)x)<0)return false;
    const counters* observations[]{&first,&after};for(const auto* c:observations)for(auto x:c->values)if(fprintf(states,"\t%llu",(unsigned long long)x)<0)return false;
    if(fputc('\n',states)==EOF)return false;proof_ns+=clock_ns()-before;return true;
  }
  bool search(unsigned run,uint64_t seed,const anchored_retained_session& session,error& err){size_t count{},capacity{};const auto* records=session.job_journal(count);const auto* log=session.trials(capacity);
    for(size_t j=0;j<count;++j){const auto& h=records[j];const uint64_t fields[]{run,h.trajectory_id,h.source_node,seed,h.initial_rng_state,h.final_rng_state,h.original_score,h.prior_score,h.prior_ua_score,h.initial.score,h.initial.ua_score,h.final_score,h.final_ua_score,h.completed_trials,h.query_count,h.accepted,h.ties,h.worse,h.exhausted,uint64_t(h.publication_requested),uint64_t(h.publication_phase),uint64_t(h.committed)};
      for(size_t k=0;k<sizeof(fields)/sizeof(fields[0]);++k)if(fprintf(jobs,k?"\t%llu":"%llu",(unsigned long long)fields[k])<0)return fail(err,errc::io,0,"job observation write failed");if(fputc('\n',jobs)==EOF)return fail(err,errc::io,0,"job observation newline failed");
      for(uint64_t t=0;t<h.completed_trials;++t){const auto& x=log[h.trial_begin+t];const auto& m=x.move;const uint64_t values[]{run,h.trajectory_id,t,x.state_before,x.state_after,x.attempts,x.invalid_proposals,x.incumbent_score,x.incumbent_ua_score,x.candidate_score,x.candidate_ua_score,uint64_t(x.accepted),m.src,m.dst,m.old_parent,m.old_destination_parent,m.new_parent,m.bridge_child,uint64_t(m.suppressed),m.removed_count,m.new_count,m.removed_edges[0],m.removed_edges[1],m.removed_edges[2],m.removed_edges[3],m.new_edges[0],m.new_edges[1],m.new_edges[2],m.new_edges[3],x.node_slots,x.edge_slots,x.candidate_nodes,x.candidate_edges,x.retained_nodes,x.retained_edges};
        for(size_t k=0;k<sizeof(values)/sizeof(values[0]);++k)if(fprintf(trials,k?"\t%llu":"%llu",(unsigned long long)values[k])<0)return fail(err,errc::io,0,"trial observation write failed");if(fputc('\n',trials)==EOF)return fail(err,errc::io,0,"trial observation newline failed");}}
    return true;
  }

  bool close(error& err){bool okay=true;FILE** files[]{&trials,&jobs,&objects,&states};for(auto** p:files){if(*p&&fclose(*p))okay=false;*p=nullptr;}return okay||fail(err,errc::io,0,"inventory observation close failed");}
};
int run(const configuration& c){
  error err{};auto failed=[&]{fprintf(stderr,"larch3_workspace_inventory: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  const auto started=clock_ns();memory_budget memory{4*gib},sample_memory{4*gib},control{uint64_t{128}<<20},output_memory{2*gib},frontend_memory{uint64_t{16}<<20};
  larch3::workspace_options o{.storage=c.storage,.workers=4};larch3::workspace w{memory,o};larch3::command_frontend frontend{frontend_memory};
  observations files{};if(!files.initialize(c,err))return failed();
  uint64_t command_ns{},direct_ns{},proof_ns{},inventory_ns{};larch3::workspace_snapshot current{},loaded{};
  auto observe=[&](const char* phase,const anchored_retained_session* session=nullptr){
    return files.observe(phase,w,memory,frontend,session,current,inventory_ns,proof_ns,err);
  };
  if(!observe("empty"))return failed();char text[16384]{},quoted[8192]{};
  if(!quote(c.input,quoted,sizeof(quoted),err))return failed();snprintf(text,sizeof(text),"load(source, \"%s\");",quoted);
  auto before=clock_ns();if(!command(frontend,w,text,err))return failed();const auto load_ns=clock_ns()-before;command_ns+=load_ns;
  larch3::object_handle source{},tree{},result{};larch3::run_handle handle{};
  if(!w.lookup("source",source,err))return failed();const graph* original=w.graph_view(source,err);if(!original)return failed();
  const auto source_nodes=original->nodes.size(),source_edges=original->edges.size();uint64_t source_leaves{};
  for(uint64_t i=0;i<original->nodes.size();++i)source_leaves+=original->nodes[i].kind==node_kind::leaf;
  before=clock_ns();if(!unchanged(*original,c.baseline,err))return failed();proof_ns+=clock_ns()-before;
  if(!observe("loaded"))return failed();loaded=current;const auto original_row=loaded.graphs[0];
  before=clock_ns();if(!command(frontend,w,"sample(tree, source, 1979, 12);",err))return failed();
  const auto sample_ns=clock_ns()-before;command_ns+=sample_ns;
  if(!w.lookup("tree",tree,err))return failed();const auto* sampled=w.graph_view(tree,err);if(!sampled)return failed();
  graph direct_sample{},direct_result{};load_options sample_options{.memory=&sample_memory,.storage=c.storage,.workers=4};
  // Every source-borrowing sampler/verification owner dies in this scope BEFORE drop.
  before=clock_ns();{
    tree_sampler sampler{};sampling_metrics metrics{};
    if(!sampler.initialize(*original,sample_options,err)||!sampler.sample(1979,12,direct_sample,sample_options,metrics,err)||
        !sampler.verify(direct_sample,sample_options,err))return failed();
  }direct_ns+=clock_ns()-before;
  before=clock_ns();if(!larch3_test::same_graph(*sampled,direct_sample))return fail(err,errc::invalid_graph,0,"sample differs from independent direct owner"),failed();proof_ns+=clock_ns()-before;
  if(!observe("sampled"))return failed();
  snprintf(text,sizeof(text),"begin(search, tree, %llu, %llu, %llu, %llu, 1, 1, 161803);",
    (unsigned long long)c.roots[0],(unsigned long long)c.roots[1],(unsigned long long)c.roots[2],(unsigned long long)c.roots[3]);
  before=clock_ns();if(!command(frontend,w,text,err)||!w.lookup_run("search",handle,err))return failed();
  const auto begin_ns=clock_ns()-before;command_ns+=begin_ns;
  anchored_retained_session direct{};auto options=larch3_test::session_options(control,o,tree.generation);
  options.roots=c.roots;options.waves=1;options.operation={.trials=1,.seed=161803,.attempts=1000};
  before=clock_ns();if(!direct.initialize(direct_sample,options,err))return failed();direct_ns+=clock_ns()-before;
  const auto* resident=w.search_view(handle,err);before=clock_ns();
  if(!resident||!boundary(*resident,direct,false))return fail(err,errc::invalid_graph,0,"ready science differs"),failed();
  proof_ns+=clock_ns()-before;if(!observe("ready",resident))return failed();before=clock_ns();
  if(!boundary(*resident,direct,false))return fail(err,errc::invalid_graph,0,"ready observation changed science"),failed();proof_ns+=clock_ns()-before;
  before=clock_ns();if(!command(frontend,w,"advance(search);",err))return failed();const auto advance_ns=clock_ns()-before;command_ns+=advance_ns;
  before=clock_ns();if(!direct.run_wave(err))return failed();direct_ns+=clock_ns()-before;
  before=clock_ns();resident=w.search_view(handle,err);
  if(!resident||!boundary(*resident,direct,true)||!larch3_test::same_graph(*sampled,direct_sample))return fail(err,errc::invalid_graph,0,"trial/RNG/payload/publication differs from direct owner"),failed();
  const auto m=resident->metrics();if(m.completed_waves!=1||m.completed_trials!=4||m.query_count!=8||m.committed!=4||m.exhausted||resident->merge_observations().graphs_added!=5)
    return fail(err,errc::invalid_graph,m.exhausted,"run did not complete4trials/8queries/4publications/5occurrences"),failed();
  if(!files.search(0,161803,*resident,err)||!unchanged(*original,c.baseline,err))return failed();proof_ns+=clock_ns()-before;
  if(!observe("exhausted",resident))return failed();
  // No source-bound helper or graph observation is used below this line.
  original=nullptr;before=clock_ns();if(!command(frontend,w,"drop(source);",err))return failed();
  const auto drop_ns=clock_ns()-before;command_ns+=drop_ns;error stale{};
  if(w.graph_view(source,stale)||!observe("parent-dropped",resident))return fail(err,errc::invalid_graph,0,"dropped parent remained live or observation failed"),failed();
  before=clock_ns();if(!boundary(*resident,direct,true)||!larch3_test::same_graph(*sampled,direct_sample))return fail(err,errc::invalid_graph,0,"independent tree/run changed after parent drop"),failed();proof_ns+=clock_ns()-before;
  before=clock_ns();if(!command(frontend,w,"finish(source, search);",err))return failed();const auto finish_ns=clock_ns()-before;command_ns+=finish_ns;
  load_options output_options{.memory=&output_memory,.storage=c.storage,.workers=4};
  before=clock_ns();if(!direct.snapshot_merged(direct_result,output_options,err))return failed();direct_ns+=clock_ns()-before;
  if(!w.lookup("source",result,err))return failed();const auto* final=w.graph_view(result,err);
  before=clock_ns();
  if(!final||result.slot!=source.slot||result.generation!=source.generation+1||w.graph_view(source,stale)||
      !same_row(loaded.graphs[0],original_row)||strcmp(loaded.graphs[0].name,"source")||
      loaded.graphs[0].kind!=larch3::object_kind::loaded_dag||!same_handle(loaded.graphs[0].handle,source)||
      !larch3_test::same_graph(*final,direct_result)||!larch3_test::same_graph(*sampled,direct_sample)||!boundary(*resident,direct,true))
    return fail(err,errc::invalid_graph,0,"replacement/stale copied source or exact final payload differs"),failed();
  proof_ns+=clock_ns()-before;if(!observe("finalized",resident))return failed();
  larch3::run_stats stats{};if(!w.inspect(handle,stats,err))return failed();const auto final_metrics=resident->metrics();
  const auto peak=stats.owned_peak_upper_bound_bytes;
  if(final_metrics.tracked_copy_bytes<memory.tracked_copy_bytes()||final_metrics.allocation_count<memory.allocation_count())
    return fail(err,errc::invalid_graph,0,"session counters omit shared source"),failed();
  const auto private_copies=final_metrics.tracked_copy_bytes-memory.tracked_copy_bytes();
  const auto private_allocations=final_metrics.allocation_count-memory.allocation_count();
  before=clock_ns();if(!command(frontend,w,"retire(search);",err))return failed();const auto retire_ns=clock_ns()-before;command_ns+=retire_ns;
  before=clock_ns();direct.~anchored_retained_session();::new(static_cast<void*>(&direct))anchored_retained_session{};direct_ns+=clock_ns()-before;
  before=clock_ns();if(w.search_view(handle,stale)||control.current()||!larch3_test::same_graph(*final,direct_result)||
      !larch3_test::same_graph(*sampled,direct_sample)||!same_row(loaded.graphs[0],original_row)||!same_handle(loaded.graphs[0].handle,source)||loaded.graphs[0].nodes!=source_nodes)
    return fail(err,errc::invalid_graph,0,"retirement changed independent result/tree/copied inventory"),failed();proof_ns+=clock_ns()-before;
  if(!observe("retired"))return failed();
  value("schema","ogi-phylo-larch3-workspace-inventory-v1");value("storage",c.storage==storage_backend::chain?"chain":"cdra");
  integer("workers",4);integer("sample_seed",1979);integer("sample_id",12);integer("search_seed",161803);
  printf("roots\t%llu,%llu,%llu,%llu\n",(unsigned long long)c.roots[0],(unsigned long long)c.roots[1],(unsigned long long)c.roots[2],(unsigned long long)c.roots[3]);
  integer("source_nodes",source_nodes);integer("source_edges",source_edges);integer("source_leaves",source_leaves);
  integer("completed_trials",m.completed_trials);integer("queries",m.query_count);integer("publications",m.committed);integer("exhausted",m.exhausted);
  integer("accepted",m.accepted);integer("ties",m.ties);integer("worse",m.worse);integer("occurrences",5);
  integer("final_nodes",final->nodes.size());integer("final_edges",final->edges.size());integer("load_count",w.load_count());
  integer("workspace_owned_live_bytes",w.owned_bytes());integer("workspace_reserved_bytes",w.reserved_bytes());integer("workspace_peak_upper_bound_bytes",peak);
  integer("main_budget_peak_bytes",memory.peak());integer("frontend_peak_bytes",frontend_memory.peak());
  integer("owned_tracked_copy_bytes",memory.tracked_copy_bytes()+private_copies+final->memory->tracked_copy_bytes());
  integer("owned_allocations",memory.allocation_count()+private_allocations+final->memory->allocation_count());
  integer("active_session_retained_virtual_bytes",final_metrics.retained_virtual_bytes);
  integer("old_source_slot",source.slot);integer("old_source_generation",source.generation);integer("new_result_slot",result.slot);integer("new_result_generation",result.generation);
  integer("copied_source_kind",unsigned(loaded.graphs[0].kind));integer("copied_source_nodes",loaded.graphs[0].nodes);
  value("exact_live_direct_controls","pass");value("source_field_genome_stream","pass");value("copied_inventory_preserved","pass");
  value("read_only_counters_views","pass");value("same_slot_fresh_generation","pass");value("source_helpers_retired_before_drop","pass");
  seconds("resident_load",load_ns);seconds("resident_sample",sample_ns);seconds("resident_begin",begin_ns);seconds("resident_advance",advance_ns);
  seconds("resident_drop",drop_ns);seconds("resident_finish",finish_ns);seconds("resident_retire",retire_ns);
  // Cleanup is separate from the ninth observation, whose read-only command is attributed normally.
  before=clock_ns();w.clear();direct_result.~graph();::new(static_cast<void*>(&direct_result))graph{};
  direct_sample.~graph();::new(static_cast<void*>(&direct_sample))graph{};const auto cleanup_ns=clock_ns()-before;
  if(!observe("cleared")||memory.current()||sample_memory.current()||output_memory.current()||control.current())return fail(err,errc::invalid_graph,0,"clear retained owned graph charges"),failed();
  before=clock_ns();frontend.~command_frontend();::new(static_cast<void*>(&frontend))larch3::command_frontend{frontend_memory};
  const auto frontend_cleanup_ns=clock_ns()-before;
  if(frontend_memory.current()||!files.close(err))return fail(err,errc::invalid_graph,0,"frontend cleanup retained owned charges or observation close failed"),failed();
  value("zero_owned_after_cleanup","pass");
  command_ns+=inventory_ns;seconds("resident_objects",inventory_ns);seconds("resident_command_attribution",command_ns);
  seconds("direct_controls",direct_ns);seconds("proof_export",proof_ns);seconds("cleanup",cleanup_ns+frontend_cleanup_ns);
  value("measurement_scope","command/API attribution inside paired controls; wall/RSS includes direct sample/result, copied metadata, baseline reads and proof; no isolated product latency/RSS or retained-output-byte claim");
  seconds("paired_total",clock_ns()-started);return 0;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_larch3_workspace_inventory --input PB --source-state CANONICAL --roots 13,19,26,40 --storage chain|cdra --export-prefix PATH\n");return 2;}return run(c);}

