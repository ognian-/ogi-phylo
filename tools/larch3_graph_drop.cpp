// Campaign36 development control: no product parser, scheduler or file format.
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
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

// Compare the canonical state selected by the immediate C35 summary, field by field. Never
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
bool same_row(const larch3::clade_row& a,const larch3::clade_row& b){return a.node==b.node&&a.parent==b.parent&&a.edge==b.edge&&a.source_id==b.source_id&&a.preorder_begin==b.preorder_begin&&a.preorder_end==b.preorder_end&&a.subtree_nodes==b.subtree_nodes&&a.subtree_leaves==b.subtree_leaves&&a.fragment_nodes==b.fragment_nodes;}
struct topology {uint64_t parent{none},edge{none},begin{},end{},leaves{};bool seen{};};
struct frame {uint64_t node{},next{};};
// Independent iterative DFS from actual graph adjacency, not anchored_source.
bool independent_inventory(const graph& g,const larch3::clade_row* actual,const uint64_t* expected,memory_budget& memory,uint64_t& covered,error& err){
  buffer<topology> nodes{memory,true};buffer<frame> stack{memory,true};if(!nodes.resize(g.nodes.size(),err)||!stack.reserve(g.nodes.size(),err))return false;
  uint64_t rank=1;nodes[g.root].seen=true;nodes[g.root].begin=0;nodes[g.root].leaves=g.nodes[g.root].outgoing_count?0:1;if(!stack.push({g.root,0},err))return false;
  while(!stack.empty()){auto& top=stack[stack.size()-1];const auto n=top.node;const auto& node=g.nodes[n];
    if(top.next<node.outgoing_count){const auto e=g.outgoing[node.outgoing_begin+top.next++];const auto child=g.edges[e].child;if(child>=g.nodes.size()||nodes[child].seen)return fail(err,errc::invalid_graph,child,"independent inventory found repeated/invalid tree node");
      auto& out=nodes[child];out.parent=n;out.edge=e;out.begin=rank++;out.seen=true;out.leaves=g.nodes[child].outgoing_count?0:1;if(!stack.push({child,0},err))return false;
    }else{nodes[n].end=rank;const auto leaves=nodes[n].leaves;stack.pop();if(!stack.empty())nodes[stack[stack.size()-1].node].leaves+=leaves;}}
  if(rank!=g.nodes.size())return fail(err,errc::invalid_graph,rank,"independent inventory did not reach every sampled node");size_t found{};
  for(uint64_t n=0;n<g.nodes.size()&&found<4;++n){const auto& x=nodes[n];if(n==g.root||!g.nodes[n].outgoing_count||x.leaves<32||x.leaves>2048||x.end-x.begin+1>4096)continue;
    const larch3::clade_row row{.node=n,.parent=x.parent,.edge=x.edge,.source_id=g.nodes[n].source_id,.preorder_begin=x.begin,.preorder_end=x.end,.subtree_nodes=x.end-x.begin,.subtree_leaves=x.leaves,.fragment_nodes=x.end-x.begin+1};
    if(n!=expected[found]||!same_row(row,actual[found]))return fail(err,errc::invalid_graph,n,"inventory differs from frozen sampled roots/independent topology");++found;}
  if(found!=4)return fail(err,errc::invalid_graph,found,"independent inventory lacks four frozen eligible roots");covered=0;
  for(uint64_t n=0;n<g.nodes.size();++n)if(!g.nodes[n].outgoing_count){bool inside{};for(unsigned i=0;i<4;++i)inside=inside||(nodes[n].begin>=actual[i].preorder_begin&&nodes[n].begin<actual[i].preorder_end);covered+=inside;}return true;
}
bool same_working(const working_tree& a,const working_tree& b){if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()||b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;
    auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);for(;;){genome_entry ae{},be{};const auto ah=a.source()->genome_storage.next(ac,ae),bh=b.source()->genome_storage.next(bc,be);if(ah!=bh)return false;if(!ah)break;if(ae.position!=be.position||ae.base!=be.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}return true;}
bool boundary(const anchored_retained_session& a,const anchored_retained_session& b,bool published){if(!larch3_test::same_session(a,b))return false;for(unsigned i=0;i<4;++i){if(!same_working(*a.working(i),*b.working(i)))return false;if(published&&(!larch3_test::same_graph(*a.projection(i),*b.projection(i))||!larch3_test::same_graph(*a.output(i),*b.output(i))))return false;}return true;}
struct observations {
  FILE* trials{};FILE* jobs{};FILE* inventory{};FILE* lifecycle{};
  ~observations(){if(trials)fclose(trials);if(jobs)fclose(jobs);if(inventory)fclose(inventory);if(lifecycle)fclose(lifecycle);}
  bool initialize(const configuration& c,error& err){trials=open_observation(c,"trials.tsv",err);jobs=open_observation(c,"jobs.tsv",err);inventory=open_observation(c,"inventory.tsv",err);lifecycle=open_observation(c,"lifecycle.tsv",err);if(!trials||!jobs||!inventory||!lifecycle)return false;
    return fprintf(trials,"run\tid\ttrial\tstate_before\tstate_after\tattempts\tinvalid\tincumbent\tincumbent_ua\tcandidate\tcandidate_ua\taccepted\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\tremoved_count\tnew_count\tremoved0\tremoved1\tremoved2\tremoved3\tnew0\tnew1\tnew2\tnew3\tnode_slots\tedge_slots\tcandidate_nodes\tcandidate_edges\tretained_nodes\tretained_edges\n")>=0&&
      fprintf(jobs,"run\tid\troot\tseed\tinitial_rng\tfinal_rng\toriginal_score\tprior_score\tprior_ua\tinitial_score\tinitial_ua\tfinal_score\tfinal_ua\ttrials\tqueries\taccepted\tties\tworse\texhausted\tpublication_requested\tpublication_phase\tcommitted\n")>=0&&
      fprintf(inventory,"page\tnode\tparent\tedge\tsource_id\tpreorder_begin\tpreorder_end\tsubtree_nodes\tsubtree_leaves\tfragment_nodes\n")>=0&&
      fprintf(lifecycle,"phase\treserved_bytes\towned_bytes\tmain_current\tmain_allocations\tmain_copies\tobjects\tloads\trun_generation\ta_slot\ta_generation\tb_slot\tb_generation\n")>=0;
  }
  bool page(unsigned id,const larch3::clade_row* rows,error& err){for(unsigned i=0;i<4;++i){const auto& r=rows[i];if(fprintf(inventory,"%u\t%llu\t%llu\t%llu\t%lld\t%llu\t%llu\t%llu\t%llu\t%llu\n",id,(unsigned long long)r.node,(unsigned long long)r.parent,(unsigned long long)r.edge,(long long)r.source_id,(unsigned long long)r.preorder_begin,(unsigned long long)r.preorder_end,(unsigned long long)r.subtree_nodes,(unsigned long long)r.subtree_leaves,(unsigned long long)r.fragment_nodes)<0)return fail(err,errc::io,0,"inventory observation write failed");}return true;}
  bool phase(const char* name,const larch3::workspace& w,const memory_budget& main,uint64_t generation,uint64_t quota,error& err){
    if(w.reserved_bytes()!=quota)return fail(err,errc::invalid_graph,w.reserved_bytes(),"graph-drop reservation differs from frozen owner plan");
    larch3::object_handle a{},b{};error absent{};w.lookup("result_a",a,absent);w.lookup("result_b",b,absent);
    return fprintf(lifecycle,"%s\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\t%llu\t%u\t%llu\n",name,
      (unsigned long long)w.reserved_bytes(),(unsigned long long)w.owned_bytes(),(unsigned long long)main.current(),
      (unsigned long long)main.allocation_count(),(unsigned long long)main.tracked_copy_bytes(),(unsigned long long)w.object_count(),
      (unsigned long long)w.load_count(),(unsigned long long)generation,a.slot,(unsigned long long)a.generation,b.slot,(unsigned long long)b.generation)>=0||
      fail(err,errc::io,0,"graph-drop lifecycle observation write failed");
  }
  bool search(unsigned run,uint64_t seed,const anchored_retained_session& session,error& err){size_t count{},capacity{};const auto* records=session.job_journal(count);const auto* log=session.trials(capacity);
    for(size_t j=0;j<count;++j){const auto& h=records[j];const uint64_t fields[]{run,h.trajectory_id,h.source_node,seed,h.initial_rng_state,h.final_rng_state,h.original_score,h.prior_score,h.prior_ua_score,h.initial.score,h.initial.ua_score,h.final_score,h.final_ua_score,h.completed_trials,h.query_count,h.accepted,h.ties,h.worse,h.exhausted,uint64_t(h.publication_requested),uint64_t(h.publication_phase),uint64_t(h.committed)};
      for(size_t k=0;k<sizeof(fields)/sizeof(fields[0]);++k)if(fprintf(jobs,k?"\t%llu":"%llu",(unsigned long long)fields[k])<0)return fail(err,errc::io,0,"job observation write failed");if(fputc('\n',jobs)==EOF)return fail(err,errc::io,0,"job observation newline failed");
      for(uint64_t t=0;t<h.completed_trials;++t){const auto& x=log[h.trial_begin+t];const auto& m=x.move;const uint64_t values[]{run,h.trajectory_id,t,x.state_before,x.state_after,x.attempts,x.invalid_proposals,x.incumbent_score,x.incumbent_ua_score,x.candidate_score,x.candidate_ua_score,uint64_t(x.accepted),m.src,m.dst,m.old_parent,m.old_destination_parent,m.new_parent,m.bridge_child,uint64_t(m.suppressed),m.removed_count,m.new_count,m.removed_edges[0],m.removed_edges[1],m.removed_edges[2],m.removed_edges[3],m.new_edges[0],m.new_edges[1],m.new_edges[2],m.new_edges[3],x.node_slots,x.edge_slots,x.candidate_nodes,x.candidate_edges,x.retained_nodes,x.retained_edges};
        for(size_t k=0;k<sizeof(values)/sizeof(values[0]);++k)if(fprintf(trials,k?"\t%llu":"%llu",(unsigned long long)values[k])<0)return fail(err,errc::io,0,"trial observation write failed");if(fputc('\n',trials)==EOF)return fail(err,errc::io,0,"trial observation newline failed");}}
    return true;
  }
  bool close(error& err){bool okay=true;FILE** files[]{&trials,&jobs,&inventory,&lifecycle};for(auto** p:files){if(*p&&fclose(*p))okay=false;*p=nullptr;}return okay||fail(err,errc::io,0,"lifecycle observation close failed");}
};
int run(const configuration& c){
  error err{};auto failed=[&]{fprintf(stderr,"larch3_graph_drop: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  const auto started=clock_ns();memory_budget memory{4*gib},sample_memory{4*gib},control{uint64_t{128}<<20};
  memory_budget output_a{2*gib},output_b{2*gib},output_c{2*gib},proof{uint64_t{256}<<20};
  larch3::workspace_options o{.storage=c.storage,.workers=4};larch3::workspace w{memory,o};
  larch3::command_frontend frontend{memory},drop_frontend{memory};observations files{};
  if(!files.initialize(c,err))return failed();char source[16384]{},quoted[8192]{};
  uint64_t resident_ns{},direct_ns{},proof_ns{};auto before=clock_ns();
  if(!quote(c.input,quoted,sizeof(quoted),err))return failed();snprintf(source,sizeof(source),"load(source, \"%s\");",quoted);
  if(!command(frontend,w,source,err))return failed();const auto load_ns=clock_ns()-before;resident_ns+=load_ns;
  larch3::object_handle source_handle{},sample_handle{},results[3]{},old_a{};
  if(!w.lookup("source",source_handle,err))return failed();const auto* original=w.graph_view(source_handle,err);if(!original)return failed();
  before=clock_ns();if(!unchanged(*original,c.baseline,err))return failed();proof_ns+=clock_ns()-before;
  before=clock_ns();if(!command(frontend,w,"sample(tree, source, 1979, 12);",err))return failed();
  const auto sample_ns=clock_ns()-before;resident_ns+=sample_ns;
  if(!w.lookup("tree",sample_handle,err))return failed();const auto* sampled=w.graph_view(sample_handle,err);
  if(!sampled||!files.phase("sampled",w,memory,0,4*gib,err))return failed();
  graph direct_sample{},direct_results[3]{};tree_sampler sampler{};sampling_metrics sample_work{};
  load_options sample_options{.memory=&sample_memory,.storage=c.storage,.workers=4};
  before=clock_ns();if(!sampler.initialize(*original,sample_options,err)||
      !sampler.sample(1979,12,direct_sample,sample_options,sample_work,err)||!sampler.verify(direct_sample,sample_options,err))return failed();
  direct_ns+=clock_ns()-before;before=clock_ns();
  if(!larch3_test::same_graph(*sampled,direct_sample))return fail(err,errc::invalid_graph,0,"resident sample differs from direct sample"),failed();
  proof_ns+=clock_ns()-before;
  const larch3::clade_query query{.cursor=0,.min_leaves=32,.max_leaves=2048,.scan_nodes=4096,.limit=4};
  larch3::clade_row rows[4]{};larch3::clade_page page{};
  before=clock_ns();if(!w.inventory(sample_handle,query,rows,4,page,err))return failed();
  const auto inventory_ns=clock_ns()-before;resident_ns+=inventory_ns;
  if(page.row_count!=4||page.reused_atlas||page.prepared_nodes!=sampled->nodes.size()||
      page.prepared_edges!=sampled->edges.size()||page.examined!=c.roots[3]+1||page.next_cursor!=c.roots[3]+1)
    return fail(err,errc::invalid_graph,0,"cold inventory contract differs"),failed();
  uint64_t covered{};before=clock_ns();
  if(!independent_inventory(*sampled,rows,c.roots,proof,covered,err)||!files.page(0,rows,err))return failed();
  proof_ns+=clock_ns()-before;
  uint64_t accepted{},ties{},worse{},queries{},trials{},publications{},source_leaves{};
  for(uint64_t n=0;n<original->nodes.size();++n)source_leaves+=original->nodes[n].kind==node_kind::leaf;
  uint64_t workspace_peak{},private_copies{},private_allocations{},session_virtual{},result_copies{},result_allocations{};
  uint64_t drop_private_bytes{},drop_main_bytes{},drop_owned_bytes{};
  anchored_retained_session direct{};
  for(unsigned index=0;index<3;++index){
    const uint64_t seed=index==0?2718:index==1?31415:161803;const char* name=index==0?"a":index==1?"b":"c";
    const char* result_name=index==1?"result_b":"result_a";
    snprintf(source,sizeof(source),"begin(%s, tree, %llu, %llu, %llu, %llu, 1, 2, %llu);",name,
      (unsigned long long)c.roots[0],(unsigned long long)c.roots[1],(unsigned long long)c.roots[2],(unsigned long long)c.roots[3],(unsigned long long)seed);
    if(index==2){
      // Parse first; application admission counters exclude pure source/refinement work.
      before=clock_ns();const byte_view text{reinterpret_cast<const uint8_t*>(source),strlen(source),0};
      if(!frontend.begin(text,err)||frontend.refine(4,err)!=larch3::parse_status::ready)return failed();
      const auto prepare_ns=clock_ns()-before;resident_ns+=prepare_ns;seconds("resident_rejected_begin_prepare",prepare_ns);
      if(!files.phase("run-c-reject-before",w,memory,0,8*gib,err))return failed();
      const auto owned=w.owned_bytes(),reserved=w.reserved_bytes(),main=memory.current();
      const auto allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes();
      larch3::dispatch_result rejected{};before=clock_ns();
      if(frontend.dispatch(w,nullptr,rejected,err)||err.code!=errc::resource_limit||rejected.committed_commands||
          frontend.dispatch(w,nullptr,rejected,err)||err.code!=errc::resource_limit||rejected.committed_commands)
        return fail(err,errc::invalid_graph,0,"third-run admission did not fail with sticky zero command prefix"),failed();
      const auto rejection_ns=clock_ns()-before;resident_ns+=rejection_ns;seconds("resident_rejected_begin_dispatch",rejection_ns);
      larch3::run_handle absent{};error no_run{};
      if(w.lookup_run("c",absent,no_run)||owned!=w.owned_bytes()||reserved!=w.reserved_bytes()||main!=memory.current()||
          allocations!=memory.allocation_count()||copies!=memory.tracked_copy_bytes()||w.object_count()!=4||w.load_count()!=1)
        return fail(err,errc::invalid_graph,0,"rejected admission mutated counters/owners or published a run"),failed();
      if(!files.phase("run-c-reject-after",w,memory,0,8*gib,err))return failed();
      before=clock_ns();
      if(!larch3_test::same_graph(*w.graph_view(results[0],err),direct_results[0])||
          !larch3_test::same_graph(*w.graph_view(results[1],err),direct_results[1])||!larch3_test::same_graph(*sampled,direct_sample))
        return fail(err,errc::invalid_graph,0,"rejected admission changed persistent actual graph payload"),failed();
      proof_ns+=clock_ns()-before;
      // Keep this successful submission alive through later name reuse so its
      // replay cannot accidentally drop C. This is not a new drop submission.
      const char drop_source[]="drop(result_a);";before=clock_ns();
      if(!drop_frontend.begin({reinterpret_cast<const uint8_t*>(drop_source),sizeof(drop_source)-1,0},err)||
          drop_frontend.refine(4,err)!=larch3::parse_status::ready)return failed();
      const auto drop_prepare_ns=clock_ns()-before;resident_ns+=drop_prepare_ns;seconds("resident_drop_prepare",drop_prepare_ns);
      old_a=results[0];const auto* retired=w.graph_view(old_a,err);if(!retired)return failed();drop_private_bytes=retired->memory->current();
      if(!files.phase("drop-a-before",w,memory,0,8*gib,err))return failed();
      const auto before_owned=w.owned_bytes(),before_main=memory.current();larch3::dispatch_result dropped{};before=clock_ns();
      if(!drop_frontend.dispatch(w,nullptr,dropped,err)||dropped.committed_commands!=1)return failed();
      const auto drop_ns=clock_ns()-before;resident_ns+=drop_ns;seconds("resident_drop_dispatch",drop_ns);
      drop_main_bytes=before_main-memory.current();drop_owned_bytes=before_owned-w.owned_bytes();
      if(!drop_private_bytes||!drop_main_bytes||drop_owned_bytes!=drop_private_bytes+drop_main_bytes||
          w.object_count()!=3||w.reserved_bytes()!=6*gib||w.load_count()!=1)
        return fail(err,errc::invalid_graph,0,"drop did not release exact graph/private-budget charges and quota"),failed();
      if(!files.phase("drop-a-after",w,memory,0,6*gib,err))return failed();error stale{};
      if(w.graph_view(old_a,stale)||w.lookup("result_a",results[0],stale))return fail(err,errc::invalid_graph,0,"dropped graph handle/name remained usable"),failed();
      // Do not keep an unnecessary full-size direct A owner after deletion.
      before=clock_ns();direct_results[0].~graph();::new(static_cast<void*>(&direct_results[0]))graph{};direct_ns+=clock_ns()-before;
      if(output_a.current())return fail(err,errc::invalid_graph,0,"independent control A retained charges after deliberate release"),failed();
    }
    before=clock_ns();if(!command(frontend,w,source,err))return failed();
    const auto begin_ns=clock_ns()-before;resident_ns+=begin_ns;larch3::run_handle handle{};
    if(!w.lookup_run(name,handle,err))return failed();char phase_name[96]{};
    snprintf(phase_name,sizeof(phase_name),"run-%s-begin",name);
    const uint64_t reservation=(index?uint64_t{93}:uint64_t{77})*(gib/8);
    if(!files.phase(phase_name,w,memory,handle.generation,reservation,err))return failed();
    auto options=larch3_test::session_options(control,o,sample_handle.generation);
    options.roots=c.roots;options.waves=1;options.operation={.trials=2,.seed=seed,.attempts=1000};
    before=clock_ns();if(!direct.initialize(direct_sample,options,err))return failed();direct_ns+=clock_ns()-before;
    const auto* resident=w.search_view(handle,err);before=clock_ns();
    if(!resident||!boundary(*resident,direct,false))return fail(err,errc::invalid_graph,index,"begin differs from independent direct owner"),failed();
    proof_ns+=clock_ns()-before;snprintf(source,sizeof(source),"advance(%s);",name);
    before=clock_ns();if(!command(frontend,w,source,err))return failed();const auto advance_ns=clock_ns()-before;resident_ns+=advance_ns;
    before=clock_ns();if(!direct.run_wave(err))return failed();direct_ns+=clock_ns()-before;
    before=clock_ns();resident=w.search_view(handle,err);
    if(!resident||!boundary(*resident,direct,true))return fail(err,errc::invalid_graph,index,"trial/RNG/payload/publication differs from direct owner"),failed();
    const auto m=resident->metrics();
    if(m.completed_waves!=1||m.completed_trials!=8||m.query_count!=12||m.committed!=4||m.exhausted||resident->merge_observations().graphs_added!=5)
      return fail(err,errc::invalid_graph,m.exhausted,"run did not complete8trials/12queries/4publications/5occurrences"),failed();
    if(!files.search(index,seed,*resident,err))return failed();proof_ns+=clock_ns()-before;
    if(!index){
      const auto* projection=resident->projection(0);const auto* assigned=resident->output(0);
      larch3::clade_row reused[4]{};larch3::clade_page reused_page{};
      before=clock_ns();if(!w.inventory(sample_handle,query,reused,4,reused_page,err))return failed();
      const auto reuse_ns=clock_ns()-before;resident_ns+=reuse_ns;seconds("resident_inventory_reuse",reuse_ns);
      before=clock_ns();
      if(!reused_page.reused_atlas||reused_page.prepared_nodes||reused_page.prepared_edges||reused_page.prepare_ns||
          reused_page.row_count!=4||resident->projection(0)!=projection||resident->output(0)!=assigned||!boundary(*resident,direct,true))
        return fail(err,errc::invalid_graph,0,"reused inventory changed live wave views"),failed();
      for(unsigned i=0;i<4;++i)if(!same_row(rows[i],reused[i]))return fail(err,errc::invalid_graph,i,"reused inventory rows changed"),failed();
      if(!files.page(1,reused,err))return failed();proof_ns+=clock_ns()-before;
    }
    snprintf(source,sizeof(source),"finish(%s, %s);",result_name,name);
    before=clock_ns();if(!command(frontend,w,source,err))return failed();const auto finish_ns=clock_ns()-before;resident_ns+=finish_ns;
    load_options output_options{.memory=index==0?&output_a:index==1?&output_b:&output_c,.storage=c.storage,.workers=4};
    before=clock_ns();if(!direct.snapshot_merged(direct_results[index],output_options,err))return failed();direct_ns+=clock_ns()-before;
    if(!w.lookup(result_name,results[index],err))return failed();const auto* result=w.graph_view(results[index],err);if(!result)return failed();
    before=clock_ns();
    if(!larch3_test::same_graph(*result,direct_results[index])||!larch3_test::same_graph(*sampled,direct_sample)||
        (index==1&&!larch3_test::same_graph(*w.graph_view(results[0],err),direct_results[0]))||
        (index==2&&!larch3_test::same_graph(*w.graph_view(results[1],err),direct_results[1])))
      return fail(err,errc::invalid_graph,index,"finished/current/retained result payload or genomes changed"),failed();
    if(index==2){
      if(results[2].slot!=old_a.slot||results[2].generation<=old_a.generation)
        return fail(err,errc::invalid_graph,0,"new C did not reuse dropped A slot/name with a fresh generation"),failed();
      char filename[8192]{};
      if(!path(filename,sizeof(filename),c,"result-c.pb",err)||!save_native(*result,filename,proof,err))return failed();
    }
    proof_ns+=clock_ns()-before;snprintf(phase_name,sizeof(phase_name),"run-%s-finish",name);
    if(!files.phase(phase_name,w,memory,handle.generation,reservation,err))return failed();
    const auto after_snapshot=resident->metrics();larch3::run_stats current{};if(!w.inspect(handle,current,err))return failed();
    if(current.owned_peak_upper_bound_bytes>workspace_peak)workspace_peak=current.owned_peak_upper_bound_bytes;
    if(after_snapshot.tracked_copy_bytes<memory.tracked_copy_bytes()||after_snapshot.allocation_count<memory.allocation_count())
      return fail(err,errc::invalid_graph,index,"session common-source counters are incomplete"),failed();
    private_copies+=after_snapshot.tracked_copy_bytes-memory.tracked_copy_bytes();
    private_allocations+=after_snapshot.allocation_count-memory.allocation_count();
    result_copies+=result->memory->tracked_copy_bytes();result_allocations+=result->memory->allocation_count();
    if(after_snapshot.retained_virtual_bytes>session_virtual)session_virtual=after_snapshot.retained_virtual_bytes;
    accepted+=m.accepted;ties+=m.ties;worse+=m.worse;queries+=m.query_count;trials+=m.completed_trials;publications+=m.committed;
    snprintf(source,sizeof(source),"retire(%s);",name);before=clock_ns();
    if(!command(frontend,w,source,err))return failed();const auto retire_ns=clock_ns()-before;resident_ns+=retire_ns;
    before=clock_ns();direct.~anchored_retained_session();::new(static_cast<void*>(&direct))anchored_retained_session{};direct_ns+=clock_ns()-before;
    before=clock_ns();error stale{};
    if(w.search_view(handle,stale)||w.lookup_run(name,handle,stale)||control.current())
      return fail(err,errc::invalid_graph,index,"joined run retirement did not release/invalidate owner"),failed();
    snprintf(phase_name,sizeof(phase_name),"run-%s-retire",name);
    if(!files.phase(phase_name,w,memory,handle.generation,(index?8:6)*gib,err))return failed();
    const uint64_t expected_owned=memory.current()+w.graph_view(results[index],err)->memory->current()+
      (index==1?w.graph_view(results[0],err)->memory->current():index==2?w.graph_view(results[1],err)->memory->current():0);
    if(w.owned_bytes()!=expected_owned||w.load_count()!=1||w.graph_view(source_handle,err)!=original||
        w.graph_view(sample_handle,err)!=sampled||!larch3_test::same_graph(*sampled,direct_sample)||
        !larch3_test::same_graph(*result,direct_results[index])||
        (index==1&&!larch3_test::same_graph(*w.graph_view(results[0],err),direct_results[0]))||
        (index==2&&!larch3_test::same_graph(*w.graph_view(results[1],err),direct_results[1])))
      return fail(err,errc::invalid_graph,index,"retirement changed persistent graph owners/unique charges"),failed();
    proof_ns+=clock_ns()-before;
    char key[96]{};snprintf(key,sizeof(key),"run_%s_begin",name);seconds(key,begin_ns);
    snprintf(key,sizeof(key),"run_%s_advance",name);seconds(key,advance_ns);
    snprintf(key,sizeof(key),"run_%s_finish",name);seconds(key,finish_ns);
    snprintf(key,sizeof(key),"run_%s_retire",name);seconds(key,retire_ns);
    snprintf(key,sizeof(key),"run_%s_final_nodes",name);integer(key,result->nodes.size());
    snprintf(key,sizeof(key),"run_%s_final_edges",name);integer(key,result->edges.size());
    snprintf(key,sizeof(key),"run_%s_occurrences",name);integer(key,5);
  }
  // Exercise both checked stale handles and replay of the OLD successful drop.
  // Neither is an explicit new request targeting the current result_a name.
  before=clock_ns();if(!files.phase("old-a-stale-replay-before",w,memory,0,8*gib,err))return failed();
  const auto stale_owned=w.owned_bytes(),stale_allocations=memory.allocation_count(),stale_copies=memory.tracked_copy_bytes();
  error stale{};larch3::dispatch_result replayed{};
  if(w.drop_graph(old_a,stale)||stale.code!=errc::invalid_graph||w.graph_view(old_a,stale)||
      !drop_frontend.dispatch(w,nullptr,replayed,err)||replayed.committed_commands!=1||
      stale_owned!=w.owned_bytes()||stale_allocations!=memory.allocation_count()||stale_copies!=memory.tracked_copy_bytes()||
      !larch3_test::same_graph(*w.graph_view(results[2],err),direct_results[2])||
      !larch3_test::same_graph(*w.graph_view(results[1],err),direct_results[1]))
    return fail(err,errc::invalid_graph,0,"stale A or old drop replay affected replacement C/held B"),failed();
  if(!files.phase("old-a-stale-replay-after",w,memory,0,8*gib,err)||!unchanged(*original,c.baseline,err))return failed();
  proof_ns+=clock_ns()-before;
  value("schema","ogi-phylo-larch3-graph-drop-v1");value("storage",c.storage==storage_backend::chain?"chain":"cdra");
  integer("workers",4);integer("sample_seed",1979);integer("sample_id",12);integer("seed_a",2718);integer("seed_b",31415);integer("seed_c",161803);
  printf("roots\t%llu,%llu,%llu,%llu\n",(unsigned long long)c.roots[0],(unsigned long long)c.roots[1],(unsigned long long)c.roots[2],(unsigned long long)c.roots[3]);
  integer("source_nodes",original->nodes.size());integer("source_edges",original->edges.size());integer("source_leaves",source_leaves);
  integer("unique_covered_leaves",covered);integer("inventory_examined",page.examined);integer("inventory_next_cursor",page.next_cursor);
  integer("inventory_index_bytes",page.index_bytes);seconds("inventory_prepare",page.prepare_ns);seconds("inventory_scan",page.scan_ns);
  integer("load_count",w.load_count());integer("completed_trials",trials);integer("queries",queries);integer("publications",publications);
  integer("exhausted",0);integer("accepted",accepted);integer("ties",ties);integer("worse",worse);
  integer("rejected_begin_requested_bytes",109*(gib/8));integer("aggregate_limit_bytes",12*gib);
  integer("drop_private_released_bytes",drop_private_bytes);integer("drop_main_released_bytes",drop_main_bytes);integer("drop_owned_released_bytes",drop_owned_bytes);
  integer("old_a_slot",old_a.slot);integer("old_a_generation",old_a.generation);integer("new_c_slot",results[2].slot);integer("new_c_generation",results[2].generation);
  integer("workspace_owned_live_bytes",w.owned_bytes());integer("workspace_reserved_bytes",w.reserved_bytes());
  integer("main_budget_peak_bytes",memory.peak());integer("main_tracked_copy_bytes",memory.tracked_copy_bytes());
  integer("workspace_peak_upper_bound_bytes",workspace_peak);integer("retired_session_private_tracked_copy_bytes",private_copies);
  integer("retired_session_private_allocations",private_allocations);integer("owned_tracked_copy_bytes",memory.tracked_copy_bytes()+private_copies+result_copies);
  integer("owned_allocations",memory.allocation_count()+private_allocations+result_allocations);
  integer("active_session_retained_virtual_peak_bytes",session_virtual);integer("proof_peak_bytes",proof.peak());
  integer("direct_released_a_bytes",output_a.current());integer("direct_held_result_b_bytes",output_b.current());integer("direct_held_result_c_bytes",output_c.current());
  value("independent_inventory","pass");value("exact_live_direct_controls","pass");value("source_sample_held_b_preserved","pass");
  value("source_field_genome_stream","pass");value("rejected_admission_no_work","pass");value("exact_drop_release","pass");
  value("same_slot_fresh_generation","pass");value("stale_handle_old_drop_replay","pass");value("inventory_atlas_reuse_views","pass");
  seconds("resident_load",load_ns);seconds("resident_sample",sample_ns);seconds("resident_inventory",inventory_ns);
  seconds("resident_command_attribution",resident_ns);seconds("direct_controls",direct_ns);seconds("proof_export",proof_ns);
  value("measurement_scope","mixed command/API phase attribution inside paired controls; process wall/RSS includes direct sample and retained B+C controls, proof buffers, baseline reads and C export; not isolated product latency/RSS");
  before=clock_ns();
  for(auto& result:direct_results){result.~graph();::new(static_cast<void*>(&result))graph{};}
  direct_sample.~graph();::new(static_cast<void*>(&direct_sample))graph{};
  frontend.~command_frontend();::new(static_cast<void*>(&frontend))larch3::command_frontend{memory};
  drop_frontend.~command_frontend();::new(static_cast<void*>(&drop_frontend))larch3::command_frontend{memory};w.clear();
  if(memory.current()||sample_memory.current()||control.current()||output_a.current()||output_b.current()||output_c.current()||proof.current())
    return fail(err,errc::invalid_graph,0,"graph-drop cleanup retained owned charges"),failed();
  if(!files.close(err))return failed();value("zero_owned_after_cleanup","pass");
  seconds("cleanup",clock_ns()-before);seconds("paired_total",clock_ns()-started);return 0;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){fprintf(stderr,"usage: ogi_phylo_larch3_graph_drop --input NATIVE.pb --source-state CANONICAL.state --roots13,19,26,40 --storage chain|cdra --export-prefix PATH\n");return 2;}return run(c);}

