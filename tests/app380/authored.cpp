// App380 ORIGINAL authored-command parent. Text-only independent authoring.
// CLOSED App378 supplies the actual 303-tip literal, full original masks,
// four-state/Fitch oracle, public-view decoding and provider-role fixtures.
// CLOSED App372 bootstrap frontend/CLI and conditional-chart CLI supply only
// public PLAN spelling (M/O colon preorder, comma separators) and source-local
// typed-constant/literal-role examples. New commands and laws below are App380.
// No App380 producer, implementation body, Source packet or peer was read.
#include "app378/fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
#include <ogi_phylo/save_native.hpp>

namespace c380 {
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
namespace closed=app378;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t allowance=1200000000000ULL;
constexpr uint64_t paid_w=600000000011ULL,paid_p=600000000029ULL;
inline const char* phase="setup";
[[noreturn]] void fail(const char* what,int line){::fprintf(stderr,"App380 ORIGINAL authored:%d %s phase=%s\n",line,what,phase);::abort();}
#define C380(x) do{if(!(x))::c380::fail(#x,__LINE__);}while(false)
void path(char (&out)[1024],const char* directory,const char* leaf){const int n=::snprintf(out,sizeof out,"%s/%s",directory,leaf);C380(n>0&&size_t(n)<sizeof out&&::access(out,F_OK)!=0);}
workspace_options options(){workspace_options o{};o.aggregate_bytes=uint64_t{4}<<30;o.controller_bytes=o.seed_bytes=32*mib;o.working_bytes=o.score_bytes=o.output_bytes=64*mib;o.merge_bytes=64*mib;o.max_nodes=o.max_search_nodes=100000;o.max_edges=400000;o.max_search_leaves=2048;o.tile_sites=2;return o;}
struct capture {
 char* data{};size_t count{};
 ~capture(){::free(data);}
 void read(FILE* stream){C380(::fflush(stream)==0&&::fseeko(stream,0,SEEK_END)==0);const auto n=::ftello(stream);C380(n>=0&&uint64_t(n)<mib&&::fseeko(stream,0,SEEK_SET)==0);count=size_t(n);data=static_cast<char*>(::malloc(count+1));C380(data&&::fread(data,1,count,stream)==count);data[count]=0;}
};
// V4 parent-authored repeat-effect receipt. A dispatch count may describe its
// accepted submission's prefix; the public contract instead requires that
// replay performs no second operation. Observe exact owned state and bytes.
void same_domain(const rs_local_domain_metrics&,const rs_local_domain_metrics&);
void same_histories(const rs_local_query_summary&,const rs_local_query_summary&,const rs_local_prepared_metrics&,const rs_local_prepared_metrics&);
void verify(workspace&,rs_fold_handle);
struct structural_key {uint64_t words[1210]{};size_t count{};};
uint64_t minimum_leaf(const rs_fold& f,uint64_t id){const auto* n=f.node(id);C380(n);if(n->logical_leaf!=UINT64_MAX)return n->logical_leaf;const auto c=closed::b::children(f,id);const auto a=minimum_leaf(f,c[0]),z=minimum_leaf(f,c[1]);return a<z?a:z;}
structural_key exact_key(const rs_fold& f){structural_key out{};const auto visit=[&](auto&& self,uint64_t id)->void{const auto* n=f.node(id);C380(n&&out.count+2<=1210);const bool leaf=n->logical_leaf!=UINT64_MAX;out.words[out.count++]=leaf?0:1;out.words[out.count++]=leaf?n->logical_leaf:0;if(!leaf){const auto c=closed::b::children(f,id);const bool swap=minimum_leaf(f,c[1])<minimum_leaf(f,c[0]);self(self,c[swap?1:0]);self(self,c[swap?0:1]);}};visit(visit,f.root());C380(out.count==1210);return out;}
struct fold_receipt {rs_fold_handle handle{};uint64_t references{};structural_key topology{};};
struct effect_receipt {workspace_snapshot world{};fold_receipt folds[16]{};size_t count{};rs_local_query_summary query{};rs_local_prepared_metrics prepared{};};
void observe(workspace& ws,effect_receipt& out){error e{};C380(ws.list_objects(out.world,e)&&out.world.graph_count<=16);for(uint64_t i=0;i<out.world.graph_count;++i){const auto& row=out.world.graphs[i];if(row.kind!=object_kind::rs_fold)continue;C380(out.count<16);auto& saved=out.folds[out.count++];C380(ws.lookup_rs_fold(row.name,saved.handle,e));const auto* f=ws.rs_fold_view(saved.handle,e);C380(f);saved.references=f->reference_count();saved.topology=exact_key(*f);verify(ws,saved.handle);}if(out.world.has_local_domain){const auto h=out.world.local_domain.handle;resident_rs_local_prepared_report p{};C380(ws.inspect_rs_local_query(h,out.query,e)&&ws.inspect_rs_local_prepared_refinement(h,p,e));out.prepared=p.prepared;}}
void unchanged(const effect_receipt& a,const effect_receipt& z){const auto& x=a.world;const auto& y=z.world;C380(x.graph_count==y.graph_count&&x.fold_count==y.fold_count&&x.has_local_domain==y.has_local_domain&&!x.has_run&&!y.has_run&&!x.has_merger&&!y.has_merger&&!x.has_part_bank&&!y.has_part_bank);C380(x.main_owned_bytes==y.main_owned_bytes&&x.main_reserved_bytes==y.main_reserved_bytes&&x.private_owned_bytes==y.private_owned_bytes&&x.private_reserved_bytes==y.private_reserved_bytes&&x.run_owned_bytes==y.run_owned_bytes&&x.run_reserved_bytes==y.run_reserved_bytes&&x.owned_bytes==y.owned_bytes&&x.reserved_bytes==y.reserved_bytes&&x.aggregate_limit_bytes==y.aggregate_limit_bytes&&x.load_count==y.load_count&&x.inspection_count==y.inspection_count);for(uint64_t i=0;i<x.graph_count;++i){const auto& p=x.graphs[i];const auto& q=y.graphs[i];C380(!::strcmp(p.name,q.name)&&p.handle.slot==q.handle.slot&&p.handle.generation==q.handle.generation&&p.handle.owner==q.handle.owner&&p.kind==q.kind&&p.nodes==q.nodes&&p.edges==q.edges&&p.mutations==q.mutations&&p.load_number==q.load_number&&p.private_budget==q.private_budget&&p.private_owned_bytes==q.private_owned_bytes&&p.private_reserved_bytes==q.private_reserved_bytes);}C380(a.count==z.count);for(size_t i=0;i<a.count;++i){const auto& p=a.folds[i];const auto& q=z.folds[i];C380(p.handle.slot==q.handle.slot&&p.handle.generation==q.handle.generation&&p.handle.owner==q.handle.owner&&p.references==q.references&&p.topology.count==q.topology.count&&!::memcmp(p.topology.words,q.topology.words,p.topology.count*sizeof(uint64_t)));}if(x.has_local_domain){C380(!::strcmp(x.local_domain.name,y.local_domain.name)&&x.local_domain.handle.generation==y.local_domain.handle.generation&&x.local_domain.handle.owner==y.local_domain.handle.owner);same_domain(x.local_domain.domain,y.local_domain.domain);const auto& p=x.local_domain.domain;const auto& q=y.local_domain.domain;C380(p.work==q.work&&p.copy_bytes==q.copy_bytes&&p.domain_current_bytes==q.domain_current_bytes&&p.domain_peak_bytes==q.domain_peak_bytes&&p.controller_current_bytes==q.controller_current_bytes);same_histories(a.query,z.query,a.prepared,z.prepared);}}
bool script(workspace& ws,const char* source,uint64_t expected_commits,capture* text=nullptr){
 memory_budget parse{32*mib};bool ok{};{
  command_frontend frontend{parse};error e{};C380(frontend.begin({reinterpret_cast<const uint8_t*>(source),::strlen(source)},e));
  const auto parsed=frontend.refine(1,e);
  if(parsed==parse_status::ready){FILE* stream=::tmpfile();C380(stream);dispatch_result d{};ok=frontend.dispatch(ws,stream,d,e);
   if(d.committed_commands!=expected_commits)::fprintf(stderr,"App380 authored commits=%llu expected=%llu error=%u:%s source=%s\n",(unsigned long long)d.committed_commands,(unsigned long long)expected_commits,unsigned(e.code),e.message?e.message:"",source);
   C380(d.committed_commands==expected_commits);if(text)text->read(stream);
   // Public once-effect law: prove no second owned effect or output write.
   // The replay result's prefix count has no per-call-zero requirement.
   if(ok){effect_receipt before{},after{};capture before_output{},after_output{};observe(ws,before);before_output.read(stream);C380(::fseeko(stream,0,SEEK_END)==0);dispatch_result again{};C380(frontend.dispatch(ws,stream,again,e));observe(ws,after);after_output.read(stream);unchanged(before,after);C380(before_output.count==after_output.count&&!::memcmp(before_output.data,after_output.data,before_output.count));}C380(::fclose(stream)==0);
  }else C380(parsed==parse_status::invalid&&!expected_commits);
 }C380(!parse.current());return ok;
}
rs_local_domain_metrics inspect(workspace& ws,rs_local_domain_handle h){resident_rs_local_domain_report r{};error e{};C380(ws.inspect_rs_local_domain(h,r,e));return r.domain;}
rs_local_prepared_metrics prepared(workspace& ws,rs_local_domain_handle h){resident_rs_local_prepared_report r{};error e{};C380(ws.inspect_rs_local_prepared_refinement(h,r,e));return r.prepared;}
rs_local_query_summary query_history(workspace& ws,rs_local_domain_handle h){rs_local_query_summary q{};error e{};C380(ws.inspect_rs_local_query(h,q,e));return q;}
void same_domain(const rs_local_domain_metrics& a,const rs_local_domain_metrics& z){
 C380(a.ready==z.ready&&a.revision==z.revision&&a.leaves==z.leaves&&a.sites==z.sites&&a.classes==z.classes&&a.ports==z.ports&&a.partitions==z.partitions&&a.contexts==z.contexts&&a.logical_local_entries==z.logical_local_entries&&a.legacy_donors==z.legacy_donors&&a.loci==z.loci&&a.moves==z.moves&&a.starts==z.starts&&a.adoptions==z.adoptions&&a.next_rng==z.next_rng&&a.score==z.score&&a.ua==z.ua&&a.changed_parts==z.changed_parts&&a.new_contexts==z.new_contexts&&a.no_change==z.no_change&&a.outside_projections==z.outside_projections&&a.retired_ports==z.retired_ports&&a.retired_contexts==z.retired_contexts);
 C380(a.allowances.work_limit==z.allowances.work_limit&&a.allowances.work_spent==z.allowances.work_spent&&a.allowances.persistence_limit==z.allowances.persistence_limit&&a.allowances.persistence_spent==z.allowances.persistence_spent);
}
void same_histories(const rs_local_query_summary& a,const rs_local_query_summary& z,const rs_local_prepared_metrics& p,const rs_local_prepared_metrics& q){
 C380(a.attempts==z.attempts&&a.finished==z.finished&&a.failures==z.failures&&a.adoptions==z.adoptions&&a.work==z.work&&a.last.ordinal==z.last.ordinal&&a.last.input_revision==z.last.input_revision&&a.last.result_revision==z.last.result_revision&&a.last.after_work==z.last.after_work&&a.last.after_total==z.last.after_total&&a.last.after_ua==z.last.after_ua&&a.last.verified==z.last.verified);
 C380(p.open==q.open&&p.work==q.work&&p.starts==q.starts&&p.node_class_cells==q.node_class_cells&&p.edge_class_cells==q.edge_class_cells&&p.terminal_count==q.terminal_count&&p.terminal_attempt==q.terminal_attempt&&p.summary.attempts==q.summary.attempts&&p.summary.finished==q.summary.finished&&p.summary.failures==q.summary.failures&&p.summary.discards==q.summary.discards&&p.summary.adoptions==q.summary.adoptions&&p.summary.work==q.summary.work&&p.summary.candidates_scored==q.summary.candidates_scored&&p.summary.seed_evaluations==q.summary.seed_evaluations&&p.summary.last.ordinal==q.summary.last.ordinal&&p.summary.last.discarded==q.summary.last.discarded);
}
void cold(workspace& ws,rs_local_domain_handle h,uint64_t seed,uint64_t carried_p){const auto m=inspect(ws,h);const auto p=prepared(ws,h);const auto q=query_history(ws,h);
 C380(m.ready&&m.leaves==303&&m.sites==15&&m.classes==3&&m.ports==2&&m.score==17&&m.ua==3&&m.next_rng==seed&&!m.loci&&!m.moves&&!m.starts&&!m.adoptions&&!m.changed_parts&&!m.new_contexts&&!m.outside_projections);
 C380(m.allowances.work_limit==allowance&&m.allowances.persistence_limit==allowance&&m.allowances.work_spent>paid_w&&m.allowances.work_spent<=allowance&&m.allowances.persistence_spent==carried_p);
 C380(!p.open&&!p.work&&!p.starts&&!p.candidates_scored&&!p.seed_evaluations&&!p.node_class_cells&&!p.edge_class_cells&&!p.terminal_count&&!p.terminal_attempt&&!p.summary.attempts&&!p.summary.work&&!q.attempts&&!q.work);
 rs_locus_trajectory_limits policy{};rs_local_experiment_geometry g{};error e{};C380(ws.inspect_rs_local_domain_policy(h,policy,g,e)&&policy.experiment==rs_locus_experiment_kind::large&&policy.whole.min_leaves==301&&policy.whole.max_leaves==1300&&policy.max_loci==1&&policy.search.local.max_nodes>=2599&&g.local_nodes==2599);
}
// Compute preorder independently from fixed public binary records. PRIMARY is
// deliberately kept as the actual node ID; it is never replaced by this rank.
uint64_t preorder(const rs_fold& f,uint64_t target){uint64_t next{},answer=UINT64_MAX;
 const auto walk=[&](auto&& self,uint64_t id)->void{const auto ordinal=next++;if(id==target){C380(answer==UINT64_MAX);answer=ordinal;}const auto* node=f.node(id);C380(node);if(node->logical_leaf==UINT64_MAX){const auto child=closed::b::children(f,id);self(self,child[0]);self(self,child[1]);}};
 walk(walk,f.root());C380(next==605&&answer!=UINT64_MAX);return answer;
}
void verify(workspace& ws,rs_fold_handle h){error e{};const auto* f=ws.rs_fold_view(h,e);C380(f);const auto truth=closed::verify_fold(*f);const auto set=closed::fitch_score(closed::snapshot(*f));C380(truth.total==17&&truth.ua==3&&truth.total==set.total&&truth.ua==set.ua);}
void make_pb(const char* file){memory_budget graph_memory{64*mib},writer{mib};{graph raw{};closed::graph_for(raw,graph_memory,closed::literal(),closed::data{});error e{};native_save_metrics m{};C380(save_native(raw,file,writer,e,m)&&m.bytes_written&&m.write_calls&&!writer.current());}C380(!graph_memory.current());}
// Restore only through public APIs, using limits captured from the public
// checkpoint report. This independently binds PLAN membership and does not
// assume that a native node ID, preorder rank and PLAN ordinal coincide.
uint64_t language(workspace& ws,rs_local_domain_handle h,const char* file,const closed::members& wanted,const closed::members& absent){
 resident_rs_local_persistence_report saved{};error e{};C380(ws.checkpoint_rs_local_domain(h,file,closed::persistence(),saved,e)&&saved.persistence.published);
 struct receiving {
  memory_budget controller,domain,observations,context,local,scratch,primary,alternate,writer,reload_graph,reload_fold,io;
  explicit receiving(const resident_rs_local_persistence_report& r):controller{r.common.budgets[0].limit_bytes},domain{r.common.budgets[1].limit_bytes},observations{r.common.budgets[2].limit_bytes},context{r.common.budgets[3].limit_bytes},local{r.common.budgets[4].limit_bytes},scratch{r.common.budgets[5].limit_bytes},primary{r.common.budgets[6].limit_bytes},alternate{r.common.budgets[7].limit_bytes},writer{r.temporary[0].limit_bytes},reload_graph{r.temporary[1].limit_bytes},reload_fold{r.temporary[2].limit_bytes},io{r.temporary[4].limit_bytes}{C380(r.temporary[3].limit_bytes==r.common.budgets[5].limit_bytes);}
  rs_local_domain_budgets budgets(){return {&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};}
  bool empty()const{return !controller.current()&&!domain.current()&&!observations.current()&&!context.current()&&!local.current()&&!scratch.current()&&!primary.current()&&!alternate.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!io.current();}
 } r{saved};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics restored{};
 C380(d.restore(file,r.budgets(),{.memory=&r.primary,.max_nodes=100000,.max_edges=400000},{&r.writer,&r.reload_graph,&r.reload_fold,&r.scratch},r.io,closed::persistence(),extra,restored,e)&&restored.restored&&extra==restored.work);
 const auto* f=d.carrier_view(e);C380(f&&closed::verify_fold(*f).total==17&&closed::fitch_score(closed::snapshot(*f)).total==17);
 const auto* chart=d.language_view(e);C380(chart);rs_conditional_chart_metrics cm{};C380(chart->inspect(cm,e)&&cm.owner.ports==2&&cm.mandatory_ports==2&&!cm.optional_ports);
 uint64_t found=UINT64_MAX,primary=UINT64_MAX;
 for(uint64_t i=0;i<cm.owner.ports;++i){rs_conditional_port_metrics p{};C380(chart->inspect_port(i,p,e)&&p.role==rs_conditional_port_role::mandatory);closed::members set{};for(uint64_t n=0;n<p.leaves;++n){uint64_t member{};C380(chart->inspect_member(i,n,member,e));set.push_back(member);}C380(!(set==absent));if(set==wanted){C380(found==UINT64_MAX);found=i;}if(set==closed::interval(0,301)){C380(primary==UINT64_MAX);primary=i;}}
 C380(found!=UINT64_MAX&&primary!=UINT64_MAX&&primary!=found);d.reset();C380(r.empty()&&::unlink(file)==0);return found;
}
// The two row strings below use only the public PLAN preorder language.
// They are filled from the CURRENT named fixed fold immediately before use.
void plan(char (&out)[256],uint64_t primary,uint64_t nested){
 const int n=::snprintf(out,sizeof out,"M:%llu,M:%llu",(unsigned long long)primary,(unsigned long long)nested);C380(n>0&&size_t(n)<sizeof out);
}
void command(char (&out)[4096],const char* name,const char* source,const char* declaration,uint64_t primary,const char* seed="97",const char* loci="1",const char* wlimit="1200000000000",const char* plimit="1200000000000",const char* wspent="600000000011",const char* pspent="600000000029"){
 const int n=::snprintf(out,sizeof out,"rs_local_domain_large_experiment_from_fold(%s,%s,\"%s\",%llu,%s,%s,%s,%s,%s,%s);",name,source,declaration,(unsigned long long)primary,seed,loci,wlimit,plimit,wspent,pspent);C380(n>0&&size_t(n)<sizeof out);
}
// V7 positive singleton PRIMARY control, isolated from the refusal matrix.
// All global observations and the explicit 301+200 PLAN remain in scope.
void singleton_primary(const char* directory){char pb[1024]{},binding[1024]{};path(pb,directory,"App380-authored-singleton-source.pb");path(binding,directory,"App380-authored-singleton-language.bin");make_pb(pb);memory_budget memory{256*mib};{
 workspace ws{memory,options()};error e{};object_handle raw{};rs_fold_handle basis{};resident_rs_fold_report folded{};C380(ws.load("singleraw380",pb,raw,e)&&ws.create_rs_fold("singlebasis380",raw,rs_normalization::input_order_left_comb,{closed::work},basis,folded,e)&&folded.published);verify(ws,basis);const auto* initial=ws.rs_fold_view(basis,e);C380(initial);const auto primary=closed::b::cut(*initial,closed::interval(0,301)),nested=closed::b::cut(*initial,closed::interval(0,101));char declaration[256]{},source[4096]{};plan(declaration,preorder(*initial,primary),preorder(*initial,nested));command(source,"singleold380","singlebasis380",declaration,primary,"83");C380(script(ws,source,1));rs_local_domain_handle old{};C380(ws.lookup_rs_local_domain("singleold380",old,e));cold(ws,old,83,paid_p);const auto port=language(ws,old,binding,closed::interval(0,101),closed::interval(101,200));const auto before_query=inspect(ws,old);resident_rs_local_query_report old_query{};C380(ws.query_rs_local_domain(old,before_query.revision,closed::query_limits(),old_query,e)!=rs_scaffold_outcome::unavailable&&old_query.query.finished&&old_query.query.summary.last.verified&&!old_query.query.adopted);const auto revision=inspect(ws,old).revision;const auto n=::snprintf(source,sizeof source,"rs_local_prepare(singleold380,%llu,%llu,\"current\",1,0,1,4000000000);rs_local_refine_discard(singleold380);",(unsigned long long)revision,(unsigned long long)port);C380(n>0&&size_t(n)<sizeof source&&script(ws,source,2));C380(query_history(ws,old).attempts==1&&prepared(ws,old).summary.discards==1);
 rs_fold_handle finished{};resident_rs_local_domain_report done{};C380(ws.finish_rs_local_domain("singlefinished380",old,finished,done,e));const auto* current=ws.rs_fold_view(finished,e);C380(current);const auto whole_key=exact_key(*current);const auto current_primary=closed::b::cut(*current,closed::interval(0,301)),changed=closed::b::cut(*current,closed::interval(101,200)),leaf=closed::b::cut(*current,closed::interval(0,1));const auto* node=current->node(leaf);C380(node&&node->logical_leaf==0&&leaf!=current->root());plan(declaration,preorder(*current,current_primary),preorder(*current,changed));const auto carried_p=inspect(ws,old).allowances.persistence_spent;char decimal_p[32]{};const auto digits=::snprintf(decimal_p,sizeof decimal_p,"%llu",(unsigned long long)carried_p);C380(digits>0&&size_t(digits)<sizeof decimal_p);const auto before= [&]{workspace_snapshot s{};C380(ws.list_objects(s,e));return s;}();command(source,"singlefresh380","singlefinished380",declaration,leaf,"97","1","1200000000000","1200000000000","600000000011",decimal_p);C380(script(ws,source,1));rs_local_domain_handle fresh{},absent{};C380(ws.lookup_rs_local_domain("singlefresh380",fresh,e)&&fresh.generation!=old.generation&&!ws.lookup_rs_local_domain("singleold380",absent,e));resident_rs_local_domain_report stale{};C380(!ws.inspect_rs_local_domain(old,stale,e));cold(ws,fresh,97,carried_p);workspace_snapshot after{};C380(ws.list_objects(after,e)&&after.graph_count==before.graph_count&&after.fold_count==before.fold_count&&after.load_count==before.load_count&&after.inspection_count==before.inspection_count);const auto* retained=ws.rs_fold_view(finished,e);C380(retained);const auto retained_key=exact_key(*retained);C380(whole_key.count==retained_key.count&&!::memcmp(whole_key.words,retained_key.words,whole_key.count*sizeof(uint64_t)));verify(ws,finished);C380(language(ws,fresh,binding,closed::interval(101,200),closed::interval(0,101))<2);
 C380(ws.drop_rs_fold(finished,e)&&ws.drop_rs_fold(basis,e)&&ws.drop_graph(raw,e));const auto current_domain=inspect(ws,fresh);resident_rs_local_query_report query{};C380(ws.query_rs_local_domain(fresh,current_domain.revision,closed::query_limits(),query,e)!=rs_scaffold_outcome::unavailable&&query.query.finished&&query.query.summary.attempts==1&&query.query.summary.last.verified&&!query.query.adopted&&query.common.domain.score==17&&query.common.domain.ua==3&&query.common.domain.next_rng==97&&query.common.domain.allowances.work_spent==current_domain.allowances.work_spent+query.query.work&&query.common.domain.allowances.persistence_spent==current_domain.allowances.persistence_spent);rs_fold_handle output{};resident_rs_local_domain_report final{};C380(ws.finish_rs_local_domain("singlewhole380",fresh,output,final,e)&&ws.drop_rs_local_domain(fresh,e));verify(ws,output);const auto* whole=ws.rs_fold_view(output,e);C380(whole);const auto final_key=exact_key(*whole);C380(whole_key.count==final_key.count&&!::memcmp(whole_key.words,final_key.words,whole_key.count*sizeof(uint64_t))&&ws.drop_rs_fold(output,e));workspace_snapshot empty{};C380(ws.list_objects(empty,e)&&!empty.has_local_domain&&!empty.graph_count&&!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
 }C380(!memory.current()&&::unlink(pb)==0);}
void run(const char* directory){char pb[1024]{},binding[1024]{},checkpoint[1024]{};path(pb,directory,"App380-authored-source.pb");path(binding,directory,"App380-authored-language.bin");path(checkpoint,directory,"App380-authored-ordinary-restore.bin");make_pb(pb);
 memory_budget memory{256*mib};{
  workspace ws{memory,options()};error e{};object_handle raw{};rs_fold_handle basis{};resident_rs_fold_report folded{};
  C380(ws.load("raw380",pb,raw,e)&&ws.create_rs_fold("basis380",raw,rs_normalization::input_order_left_comb,{closed::work},basis,folded,e)&&folded.published);verify(ws,basis);
  const auto* view=ws.rs_fold_view(basis,e);C380(view);const auto primary=closed::b::cut(*view,closed::interval(0,301)),nested=closed::b::cut(*view,closed::interval(0,101)),changed=closed::b::cut(*view,closed::interval(101,200));
  const auto primary_rank=preorder(*view,primary),nested_rank=preorder(*view,nested),changed_rank=preorder(*view,changed);C380(primary!=view->root());
  char old_plan[256]{},new_plan[256]{},source[4096]{};plan(old_plan,primary_rank,nested_rank);plan(new_plan,primary_rank,changed_rank);
  workspace_snapshot loaded{};C380(ws.list_objects(loaded,e));
  phase="authored-real-source-bootstrap";command(source,"old380","basis380",old_plan,primary,"83");capture created{};C380(script(ws,source,1,&created)&&created.count);rs_local_domain_handle old{};C380(ws.lookup_rs_local_domain("old380",old,e));cold(ws,old,83,paid_p);
  workspace_snapshot bootstrapped{};C380(ws.list_objects(bootstrapped,e)&&bootstrapped.load_count==loaded.load_count&&bootstrapped.graph_count==loaded.graph_count&&bootstrapped.fold_count==loaded.fold_count);
  const auto port=language(ws,old,binding,closed::interval(0,101),closed::interval(101,200));
  // Give the old owner real query and prepared-discard history. The new
  // experiment is required to start with fresh histories despite the carrier.
  auto before_query=inspect(ws,old);resident_rs_local_query_report q{};C380(ws.query_rs_local_domain(old,before_query.revision,closed::query_limits(),q,e)!=rs_scaffold_outcome::unavailable&&q.query.finished&&q.query.summary.last.verified&&!q.query.adopted&&q.common.domain.score==17&&q.common.domain.ua==3);
  const auto revision=inspect(ws,old).revision;const int n=::snprintf(source,sizeof source,"rs_local_prepare(old380,%llu,%llu,\"current\",1,0,1,4000000000);rs_local_refine_discard(old380);",(unsigned long long)revision,(unsigned long long)port);C380(n>0&&size_t(n)<sizeof source&&script(ws,source,2));
  const auto preserved=inspect(ws,old);const auto query=query_history(ws,old);const auto prep=prepared(ws,old);C380(query.attempts==1&&query.finished==1&&prep.summary.attempts==1&&prep.summary.discards==1&&!prep.open);
  // Every malformed/runtime-refused new experiment preserves the old owner's
  // name, handle, full histories and paid allowances exactly.
  phase="authored-refusal-and-old-owner-rollback";
  const auto check_old=[&]{same_domain(preserved,inspect(ws,old));same_histories(query,query_history(ws,old),prep,prepared(ws,old));rs_local_domain_handle found{};C380(ws.lookup_rs_local_domain("old380",found,e)&&found.owner==old.owner&&found.generation==old.generation);verify(ws,basis);};
  const auto refuse=[&](const char* name,const char* source_name,const char* declaration,uint64_t root,const char* seed="97",const char* loci="1",const char* wlimit="1200000000000",const char* plimit="1200000000000",const char* wspent="600000000011",const char* pspent="600000000029"){command(source,name,source_name,declaration,root,seed,loci,wlimit,plimit,wspent,pspent);C380(!script(ws,source,0));check_old();};
  refuse("bad380","missing380",new_plan,primary);refuse("bad380","raw380",new_plan,primary);refuse("bad380","old380",new_plan,primary);
  refuse("old380","basis380",new_plan,primary);refuse("basis380","basis380",new_plan,primary);refuse("raw380","basis380",new_plan,primary);
  refuse("bad380","basis380",new_plan,view->root());refuse("bad380","basis380",new_plan,UINT64_MAX);
  refuse("bad380","basis380",new_plan,primary,"97","1","2000000000001");refuse("bad380","basis380",new_plan,primary,"97","1","1200000000000","2000000000001");
  refuse("bad380","basis380",new_plan,primary,"97","1","600000000010");refuse("bad380","basis380",new_plan,primary,"97","1","1200000000000","600000000028");
  refuse("bad380","basis380",new_plan,primary,"18446744073709551616");refuse("bad380","basis380",new_plan,primary,"0-1");
  refuse("bad380","basis380",new_plan,primary,"97","0");refuse("bad380","basis380",new_plan,primary,"97","17");
  const char* invalid_plan[]{"","M","M:-1","M:18446744073709551616","invalid:1","M:18446744073709551615","O:1","M:1;M:2"};for(const char* p:invalid_plan)refuse("bad380","basis380",p,primary);
  char duplicate[256]{};plan(duplicate,primary_rank,primary_rank);refuse("bad380","basis380",duplicate,primary);
  char leaf_plan[256]{};plan(leaf_plan,primary_rank,preorder(*view,closed::b::cut(*view,closed::interval(0,1))));refuse("bad380","basis380",leaf_plan,primary);
  // Positional representation remains ten roles, including the new literal
  // SOURCE object role. These are full dispatch attempts, with no publication.
  const char* malformed[]{
   "rs_local_domain_large_experiment_from_fold(bad380,\"basis380\",\"M:1\",1,97,1,1200000000000,1200000000000,11,29);",
   "rs_local_domain_large_experiment_from_fold(bad380,basis380,17,1,97,1,1200000000000,1200000000000,11,29);",
   "rs_local_domain_large_experiment_from_fold(bad380,basis380,\"M:1\",1,97,1,1200000000000,1200000000000,11,\"29\");",
   "rs_local_domain_large_experiment_from_fold(bad380,basis380,\"M:1\",1,97,1,1200000000000,1200000000000,11);",
   "rs_local_domain_large_experiment_from_fold(bad380,basis380,\"M:1\",1,97,1,1200000000000,1200000000000,11,29,0);"
  };for(const char* bad:malformed){C380(!script(ws,bad,0));check_old();}
  // This is a runtime failure after a committed status prefix; later commands
  // do not run. A fresh submission can then perform the replacement normally.
  const int prefix_n=::snprintf(source,sizeof source,"rs_local_refine_prepared_status(old380);rs_local_domain_large_experiment_from_fold(unpublished380,missing380,\"%s\",%llu,97,1,1200000000000,1200000000000,600000000011,600000000029);objects;",new_plan,(unsigned long long)primary);C380(prefix_n>0&&size_t(prefix_n)<sizeof source&&!script(ws,source,1));check_old();
  rs_local_domain_handle absent{};C380(!ws.lookup_rs_local_domain("unpublished380",absent,e));
  // Finish produces a genuine owning fixed carrier backed by the old owner.
  // Replacing old380 must pin that transitive provider graph before retiring it.
  rs_fold_handle finished_source{};resident_rs_local_domain_report finished{};C380(ws.finish_rs_local_domain("finished380",old,finished_source,finished,e));verify(ws,finished_source);
  const auto* current=ws.rs_fold_view(finished_source,e);C380(current);const auto current_primary=closed::b::cut(*current,closed::interval(0,301)),current_changed=closed::b::cut(*current,closed::interval(101,200));plan(new_plan,preorder(*current,current_primary),preorder(*current,current_changed));
  const auto actual_paid_p=inspect(ws,old).allowances.persistence_spent;
  // Source/destination names remain literal object roles even when numeric
  // constants have those same spellings. Numeric arguments use the immutable
  // expression environment and checked arithmetic.
  phase="authored-replacement-fresh-history-literal-role-ownership";
  const int replace_n=::snprintf(source,sizeof source,"const finished380=18446744073709551615;const fresh380=5;const root=%llu;const seed=100-(2+1);const count=1*1;const w=1200000000000;const p=1200000000000;const wp=600000000011;const pp=%llu;rs_local_domain_large_experiment_from_fold(fresh380,finished380,\"%s\",root+0,seed,count,w,p,wp,pp);",(unsigned long long)current_primary,(unsigned long long)actual_paid_p,new_plan);C380(replace_n>0&&size_t(replace_n)<sizeof source&&script(ws,source,1));
  rs_local_domain_handle fresh{};C380(ws.lookup_rs_local_domain("fresh380",fresh,e)&&fresh.generation!=old.generation&&!ws.lookup_rs_local_domain("old380",absent,e));resident_rs_local_domain_report stale{};C380(!ws.inspect_rs_local_domain(old,stale,e));cold(ws,fresh,97,actual_paid_p);
  const auto changed_port=language(ws,fresh,binding,closed::interval(101,200),closed::interval(0,101));C380(changed_port<2);verify(ws,finished_source);
  // Each named source retires independently. A current query, checkpoint,
  // normal restore and final whole output must still own every observation.
  phase="authored-transitive-source-retirement-query-checkpoint-normal-restore";
  C380(ws.drop_rs_fold(finished_source,e)&&ws.drop_rs_fold(basis,e)&&ws.drop_graph(raw,e));workspace_snapshot retired{};C380(ws.list_objects(retired,e)&&retired.has_local_domain&&!retired.graph_count&&!retired.fold_count);
  const auto before=inspect(ws,fresh);resident_rs_local_query_report fresh_q{};C380(ws.query_rs_local_domain(fresh,before.revision,closed::query_limits(),fresh_q,e)!=rs_scaffold_outcome::unavailable&&fresh_q.query.finished&&fresh_q.query.summary.attempts==1&&fresh_q.query.summary.last.verified&&fresh_q.query.summary.last.input_revision==before.revision&&fresh_q.query.summary.last.result_revision==fresh_q.common.domain.revision&&!fresh_q.query.adopted&&fresh_q.common.domain.score==17&&fresh_q.common.domain.ua==3&&fresh_q.common.domain.next_rng==97&&fresh_q.common.domain.allowances.persistence_spent==before.allowances.persistence_spent);
  resident_rs_local_persistence_report saved{};C380(ws.checkpoint_rs_local_domain(fresh,checkpoint,closed::persistence(),saved,e)&&saved.persistence.published);const auto saved_domain=inspect(ws,fresh);C380(ws.drop_rs_local_domain(fresh,e));
  rs_local_domain_handle restored{};resident_rs_local_persistence_report imported{};uint64_t extra{};C380(ws.restore_rs_local_domain("normal380",checkpoint,closed::persistence(),extra,restored,imported,e)&&imported.persistence.restored&&extra==imported.persistence.work);auto expected=saved_domain;expected.allowances.persistence_spent+=extra;same_domain(expected,inspect(ws,restored));
  rs_fold_handle output{};resident_rs_local_domain_report final{};C380(ws.finish_rs_local_domain("authoredWhole380",restored,output,final,e)&&ws.drop_rs_local_domain(restored,e));verify(ws,output);C380(ws.drop_rs_fold(output,e));workspace_snapshot empty{};C380(ws.list_objects(empty,e)&&!empty.has_local_domain&&!empty.graph_count&&!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
 }C380(!memory.current()&&::unlink(pb)==0&&::unlink(checkpoint)==0);
}
} // namespace c380
int main(int argc,char** argv){C380(argc==2);c380::phase="authored-proper-current-singleton-PRIMARY-positive";c380::singleton_primary(argv[1]);c380::run(argv[1]);::puts("App380 ORIGINAL authored PASS actual303_full_masks_15sites_3patterns command_bootstrap_and_changed_PLAN cold_histories literal_roles_checked_expressions old_owner_rollback source_retirement_current_query_normal_restore_provider_drain");}
