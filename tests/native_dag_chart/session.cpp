#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Source-side controls: this fixture and its scores are literal. This test
// neither imports the independent tiny oracle nor inspects the chart kernel.
namespace {
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
constexpr uint64_t mib=uint64_t{1}<<20;
const char* stage="start";
[[noreturn]] void failed(const char* expression,int line){
  ::fprintf(stderr,"native chart session: %s:%d: %s\n",stage,line,expression);::abort();
}
#define SESSION_CHECK(expression) do {if(!(expression))failed(#expression,__LINE__);} while(false)

workspace_options options(){
  workspace_options out{};
  out.max_nodes=128;out.max_edges=256;out.max_search_nodes=128;out.max_search_leaves=16;
  out.controller_bytes=8*mib;out.seed_bytes=8*mib;out.working_bytes=8*mib;
  out.score_bytes=8*mib;out.output_bytes=8*mib;out.aggregate_bytes=128*mib;
  out.native_chart.limits={.max_work=10000000,.max_combinations=4096,
    .max_states=4096,.max_patterns=16,.max_nodes=128,.max_edges=256};
  return out;
}
load_options load_policy(memory_budget& memory){return {.memory=&memory,.max_nodes=128,.max_edges=256};}
bool same(object_handle a,object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
bool same(native_chart_session_handle a,native_chart_session_handle b){return a.generation==b.generation&&a.owner==b.owner;}

struct fixture_file {
  char path[80]{"/tmp/native-chart-retained-source-XXXXXX"};
  fixture_file(){
    const int fd=::mkstemp(path);SESSION_CHECK(fd>=0);SESSION_CHECK(!::close(fd));SESSION_CHECK(!::unlink(path));
    memory_budget source{8*mib},writer{mib};error e{};graph g{};
    // UA chooses ((a,b),(c,d)) or ((a,c),(b,d)). Reference AA;
    // a=b=AA, c=d=CC. Their exact scores, including UA, are 2 and 4.
    SESSION_CHECK(g.initialize({.nodes=11,.edges=14,.mutations=8,.alleles=8,
      .strings=9,.samples=4},load_policy(source),e));
    const uint8_t text[]{'A','A','r','e','f','a','b','c','d'};
    for(size_t i=0;i<sizeof text;++i)g.strings[i]=text[i];
    g.reference_sequence={0,2};g.reference_id={2,3};
    for(uint64_t n=0;n<11;++n)g.nodes[n].source_id=int64_t(100+n);
    for(uint64_t n=7;n<11;++n){auto& leaf=g.nodes[n];
      leaf.compat_sample_present=true;leaf.compat_sample={n-2,1};
      leaf.samples_begin=n-7;leaf.sample_count=1;g.samples[n-7]=leaf.compat_sample;}
    struct arc {uint64_t parent,child,clade;};
    constexpr arc arcs[]{{0,1,0},{0,2,0},{1,3,0},{1,4,1},{2,5,0},{2,6,1},
      {3,7,0},{3,8,1},{4,9,0},{4,10,1},{5,7,0},{5,9,1},{6,8,0},{6,10,1}};
    uint64_t mutation_index{};
    for(uint64_t i=0;i<14;++i){const auto a=arcs[i];const uint64_t begin=mutation_index;
      if(a.child>=9)for(int32_t site=1;site<=2;++site){
        g.mutations[mutation_index]={.position=site,.parent=0,.reference=0,.has_reference=true,
          .alleles_begin=mutation_index,.allele_count=1};g.alleles[mutation_index++]=1;}
      g.edges[i]={.source_id=int64_t(200+i),.parent=a.parent,.child=a.child,.clade=a.clade,
        .mutation_begin=begin,.mutation_count=mutation_index-begin,.weight=float(i)+0.25f};}
    SESSION_CHECK(mutation_index==8);SESSION_CHECK(finalize_graph(g,load_policy(source),e));
    SESSION_CHECK(validate_semantics(g,load_policy(source),e));SESSION_CHECK(save_native(g,path,writer,e));
  }
  ~fixture_file(){::unlink(path);}
};

uint64_t fingerprint(const graph& g){
  uint64_t h=1469598103934665603ULL;
  const auto bytes=[&](const void* p,size_t n){const auto* b=static_cast<const uint8_t*>(p);
    for(size_t i=0;i<n;++i){h^=b[i];h*=1099511628211ULL;}};
  const auto table_bytes=[&]<class T>(const table<T>& t){for(uint64_t i=0;i<t.size();++i)bytes(&t[i],sizeof(T));};
  table_bytes(g.nodes);table_bytes(g.edges);table_bytes(g.mutations);table_bytes(g.alleles);
  table_bytes(g.strings);table_bytes(g.samples);table_bytes(g.outgoing);table_bytes(g.incoming);table_bytes(g.topological);
  bytes(&g.root,sizeof g.root);return h;
}
void bounds(const resident_native_chart_session_report& r){
  if(r.family_lower_bound_available)SESSION_CHECK(r.family_lower_bound<=2);
  if(r.native_upper_bound_available)SESSION_CHECK(r.native_upper_bound>=2);
  if(r.checked_upper_bound_available)SESSION_CHECK(r.checked_upper_bound>=2);
}
void unchanged_work(const resident_native_chart_session_report& a,const resident_native_chart_session_report& b){
  const auto& x=a.operation.chart;const auto& y=b.operation.chart;
  SESSION_CHECK(x.work==y.work&&x.preparation_work==y.preparation_work&&x.search_work==y.search_work);
  SESSION_CHECK(x.materialization_work==y.materialization_work&&x.events==y.events);
  SESSION_CHECK(x.combinations==y.combinations&&x.states==y.states&&x.deduplicated==y.deduplicated);
  SESSION_CHECK(x.seeded_nodes==y.seeded_nodes&&x.completed_nodes==y.completed_nodes);
  SESSION_CHECK(x.bound_patterns_completed==y.bound_patterns_completed&&x.phase==y.phase);
  SESSION_CHECK(x.owner_current_bytes==y.owner_current_bytes&&x.owner_peak_bytes==y.owner_peak_bytes);
  SESSION_CHECK(a.operation.controller.allocations==b.operation.controller.allocations);
  SESSION_CHECK(a.operation.scratch.allocations==b.operation.scratch.allocations);
}
void exact(workspace& ws,native_chart_session_handle session,resident_native_chart_session_report& r){
  bool paused{};unsigned calls{};
  while(!r.operation.chart.terminal&&calls<4096){
    const auto before=r;error e{};SESSION_CHECK(ws.advance_native_chart_session(session,1,r,e));++calls;
    const auto& a=before.operation.chart;const auto& b=r.operation.chart;
    SESSION_CHECK(b.work>=a.work&&b.combinations>=a.combinations&&b.states>=a.states);
    SESSION_CHECK(b.events>=a.events&&r.events_delta==b.events-a.events);
    SESSION_CHECK(r.combinations_delta==b.combinations-a.combinations);
    SESSION_CHECK(r.bound_patterns_delta==b.bound_patterns_completed-a.bound_patterns_completed);
    SESSION_CHECK(b.events>a.events||b.terminal);paused|=b.paused;
    SESSION_CHECK(b.combinations<=r.operation.policy.limits.max_combinations);
    SESSION_CHECK(b.states<=r.operation.policy.limits.max_states);bounds(r);
  }
  SESSION_CHECK(calls>1&&paused&&r.active&&r.operation.chart.terminal);
  SESSION_CHECK(r.operation.chart.completed&&r.operation.chart.optimal&&r.operation.chart.best_score==2);
  SESSION_CHECK(r.operation.chart.sites==2&&r.operation.chart.patterns==1);
  SESSION_CHECK(r.family_lower_bound_available&&r.family_lower_bound==2);
  SESSION_CHECK(r.native_upper_bound_available&&r.native_upper_bound==2);
}
void checked_tree(workspace& ws,object_handle result,uint64_t expected_score=2){
  error e{};const graph* g=ws.graph_view(result,e);SESSION_CHECK(g&&g->nodes.size()==8&&g->edges.size()==7);
  SESSION_CHECK(g->mutations.size()==expected_score&&g->reference_sequence.size==2);
  memory_budget scratch{8*mib};const auto policy=load_policy(scratch);
  SESSION_CHECK(validate_semantics(*g,policy,e));
  tree_fitch verifier{};SESSION_CHECK(verifier.initialize(*g,policy,e));fitch_validation_metrics verified{};
  SESSION_CHECK(verifier.verify(*g,policy,{},e,&verified));SESSION_CHECK(verified.score==expected_score&&verified.leaves==4);
  bool names[4]{};uint64_t leaves{};
  for(uint64_t n=0;n<g->nodes.size();++n)if(g->nodes[n].kind==node_kind::leaf){
    const auto& leaf=g->nodes[n];SESSION_CHECK(leaf.compat_sample_present&&leaf.compat_sample.size==1);
    const uint8_t name=g->strings[leaf.compat_sample.offset];SESSION_CHECK(name>='a'&&name<='d'&&!names[name-'a']);
    names[name-'a']=true;++leaves;
    for(int32_t site=1;site<=2;++site){bool present{};int32_t base{};
      SESSION_CHECK(g->genome_storage.lookup(leaf.genome,site,present,base,e));
      SESSION_CHECK((present?base:0)==(name<'c'?0:1));}}
  SESSION_CHECK(leaves==4);
}

void lifecycle(const char* path){
  stage="retained lifecycle, source pin, copied pages and checked publication";
  memory_budget memory{16*mib};
  {workspace ws{memory,options()};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    const graph* original=ws.graph_view(source,e);SESSION_CHECK(original);const uint64_t original_hash=fingerprint(*original);
    workspace_snapshot before{};SESSION_CHECK(ws.list_objects(before,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(ws.begin_native_chart_session("retained",source,session,r,e));
    SESSION_CHECK(r.active&&r.begun&&!r.checked_upper_bound_available&&!r.native_upper_bound_available);
    SESSION_CHECK(!r.family_lower_bound_available);bounds(r);
    const auto begun=r;native_chart_session_handle found{};
    SESSION_CHECK(ws.lookup_native_chart_session("retained",found,e)&&same(found,session));
    SESSION_CHECK(!ws.drop_graph(source,e));object_handle ignored{};
    SESSION_CHECK(!ws.load("retained",path,ignored,e));
    native_chart_session_handle conflict{};resident_native_chart_session_report refused{};
    SESSION_CHECK(!ws.begin_native_chart_session("source",source,conflict,refused,e));
    SESSION_CHECK(!ws.begin_native_chart_session("second",source,conflict,refused,e));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e));unchanged_work(begun,r);
    workspace_snapshot live{};SESSION_CHECK(ws.list_objects(live,e));
    SESSION_CHECK(live.has_native_chart&&live.graph_count==1&&live.reserved_bytes>before.reserved_bytes);
    SESSION_CHECK(!::strcmp(live.native_chart.name,"retained")&&same(live.native_chart.handle,session));
    const uint64_t allocations=memory.allocation_count(),inspection_count=ws.inspection_count();
    const auto observed=r;SESSION_CHECK(ws.advance_native_chart_session(session,0,r,e));unchanged_work(observed,r);
    SESSION_CHECK(!r.events_delta&&!r.combinations_delta&&!r.bound_patterns_delta);
    dag_fitch_chart_node_metrics initial{};SESSION_CHECK(ws.inspect_native_chart_node(session,1,initial,e));
    SESSION_CHECK(initial.source_node==1&&!initial.frontier_complete&&!initial.coherent_inside_available);
    native_chart_frontier_page empty{};
    SESSION_CHECK(ws.inspect_native_chart_frontier(session,1,0,1,0,1,empty,e)&&!empty.row_count);
    SESSION_CHECK(memory.allocation_count()==allocations&&ws.inspection_count()==inspection_count);
    const object_handle sentinel{15,123,&ws};object_handle checkpoint=sentinel;
    SESSION_CHECK(!ws.checkpoint_native_chart_session("checked",session,checkpoint,r,e));
    SESSION_CHECK(same(checkpoint,sentinel)&&!r.checkpoint_attempted&&!r.checkpoint_admitted&&!r.finish_attempted);
    exact(ws,session,r);SESSION_CHECK(!r.checked_upper_bound_available);
    dag_fitch_chart_node_metrics equal_pairs{},crossed{};
    SESSION_CHECK(ws.inspect_native_chart_node(session,1,equal_pairs,e));
    SESSION_CHECK(ws.inspect_native_chart_node(session,2,crossed,e));
    SESSION_CHECK(equal_pairs.frontier_complete&&equal_pairs.coherent_inside_available&&equal_pairs.coherent_inside==2);
    SESSION_CHECK(crossed.frontier_complete&&crossed.coherent_inside_available&&crossed.coherent_inside==4);
    SESSION_CHECK(equal_pairs.child_groups==2&&equal_pairs.frontier_rows==1);
    native_chart_frontier_page page{};
    SESSION_CHECK(ws.inspect_native_chart_frontier(session,1,0,1,0,1,page,e));
    SESSION_CHECK(page.row_count==1&&page.next_row==1&&page.profiles[0].profile.source_node==1);
    SESSION_CHECK(page.profiles[0].profile.ordinal==0&&page.profiles[0].profile.baseline==2);
    SESSION_CHECK(page.profiles[0].profile.child_choices==2&&page.profiles[0].cell_count==1);
    const auto& cell=page.profiles[0].cells[0];
    SESSION_CHECK(cell.pattern==0&&cell.representative_site==1&&cell.weight==2&&cell.reference==0&&cell.mask==3);
    const auto copied_page=page;const auto copied_node=equal_pairs;
    SESSION_CHECK(ws.inspect_native_chart_frontier(session,7,0,1,0,1,page,e));
    SESSION_CHECK(page.row_count==1&&page.profiles[0].profile.baseline==0&&page.profiles[0].cells[0].mask==1);
    SESSION_CHECK(ws.inspect_native_chart_frontier(session,9,0,1,0,1,page,e));
    SESSION_CHECK(page.row_count==1&&page.profiles[0].profile.baseline==0&&page.profiles[0].cells[0].mask==2);
    SESSION_CHECK(ws.inspect_native_chart_frontier(session,1,1,1,0,1,page,e)&&!page.row_count);
    SESSION_CHECK(ws.inspect_native_chart_frontier(session,1,0,1,1,1,page,e)&&!page.profiles[0].cell_count);
    SESSION_CHECK(!ws.inspect_native_chart_node(session,11,equal_pairs,e));
    SESSION_CHECK(!ws.inspect_native_chart_frontier(session,11,0,1,0,1,page,e));
    SESSION_CHECK(!ws.inspect_native_chart_frontier(session,1,0,native_chart_page_profiles+1,0,1,page,e));
    const auto solved=r;SESSION_CHECK(ws.advance_native_chart_session(session,0,r,e));unchanged_work(solved,r);
    SESSION_CHECK(!ws.checkpoint_native_chart_session("source",session,checkpoint,refused,e));
    SESSION_CHECK(same(checkpoint,sentinel)&&!refused.checkpoint_attempted);
    SESSION_CHECK(ws.checkpoint_native_chart_session("checked",session,checkpoint,r,e));
    SESSION_CHECK(r.checkpoint_attempted&&r.checkpoint_admitted&&!r.finish_attempted&&!r.finish_admitted);
    SESSION_CHECK(r.checked_witness_current&&r.checked_source_slot==source.slot&&r.checked_source_generation==source.generation);
    SESSION_CHECK(r.checked_upper_bound==2&&r.checked_ua==0&&r.operation.source_verified);
    SESSION_CHECK(r.operation.chart.work>solved.operation.chart.work);
    checked_tree(ws,checkpoint);SESSION_CHECK(ws.drop_graph(checkpoint,e));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e)&&r.checkpoint_attempted&&!r.checked_witness_current);
    const auto checked=r;object_handle another=sentinel;
    SESSION_CHECK(!ws.checkpoint_native_chart_session("again",session,another,r,e));
    SESSION_CHECK(same(another,sentinel)&&!r.checkpoint_admitted);unchanged_work(checked,r);
    object_handle winner{};
    SESSION_CHECK(!ws.finish_native_chart_session("source",session,winner,refused,e));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e)&&!r.finish_attempted);
    SESSION_CHECK(ws.finish_native_chart_session("winner",session,winner,r,e));
    SESSION_CHECK(r.active&&r.finish_attempted&&r.finish_admitted&&r.operation.published&&r.operation.verified);
    SESSION_CHECK(r.operation.source_verified&&r.operation.reassigned&&r.operation.verification.score==2);
    SESSION_CHECK(r.checked_upper_bound_available&&r.checked_upper_bound==2&&r.checked_ua==0&&r.checked_witness_current);
    checked_tree(ws,winner);SESSION_CHECK(fingerprint(*original)==original_hash);
    const auto finished=r;object_handle untouched=sentinel;
    SESSION_CHECK(!ws.finish_native_chart_session("second_winner",session,untouched,r,e));
    SESSION_CHECK(same(untouched,sentinel));SESSION_CHECK(ws.inspect_native_chart_session(session,r,e));unchanged_work(finished,r);
    SESSION_CHECK(r.operation.materialization.work==finished.operation.materialization.work);
    SESSION_CHECK(r.operation.reassignment.node_site_cells==finished.operation.reassignment.node_site_cells);
    SESSION_CHECK(r.operation.verification.node_site_cells==finished.operation.verification.node_site_cells&&ws.object_count()==2);
    SESSION_CHECK(ws.advance_native_chart_session(session,1,r,e)&&r.active&&r.finish_attempted);
    unchanged_work(finished,r);SESSION_CHECK(r.checked_witness_current);
    SESSION_CHECK(ws.drop_graph(winner,e));SESSION_CHECK(ws.inspect_native_chart_session(session,r,e));
    SESSION_CHECK(r.checked_upper_bound_available&&r.checked_upper_bound==2&&!r.checked_witness_current&&r.operation.published);
    SESSION_CHECK(!ws.graph_view(winner,e)&&!ws.drop_graph(source,e));
    SESSION_CHECK(ws.end_native_chart_session(session,r,e)&&r.ended&&!r.active);
    SESSION_CHECK(copied_node.coherent_inside==2&&copied_page.profiles[0].cells[0].mask==3);
    SESSION_CHECK(!ws.inspect_native_chart_session(session,r,e));
    SESSION_CHECK(!ws.advance_native_chart_session(session,1,r,e));
    SESSION_CHECK(!ws.inspect_native_chart_frontier(session,1,0,1,0,1,page,e));
    SESSION_CHECK(!ws.end_native_chart_session(session,r,e));
    workspace_snapshot ended{};SESSION_CHECK(ws.list_objects(ended,e));
    SESSION_CHECK(!ended.has_native_chart&&ended.reserved_bytes==before.reserved_bytes);
    native_chart_session_handle replacement{};
    SESSION_CHECK(ws.begin_native_chart_session("retained",source,replacement,r,e)&&!same(session,replacement));
    SESSION_CHECK(!ws.advance_native_chart_session(session,1,r,e));
    SESSION_CHECK(ws.end_native_chart_session(replacement,r,e));SESSION_CHECK(ws.drop_graph(source,e));}
  SESSION_CHECK(!memory.current());
}

void partial_witness(const char* path){
  stage="finish an incomplete witness, then resume the same owner to exact";
  memory_budget memory{16*mib};
  {workspace ws{memory,options()};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(ws.begin_native_chart_session("partial",source,session,r,e));
    for(unsigned n=0;n<1024&&!r.native_upper_bound_available&&!r.operation.chart.terminal;++n)
      SESSION_CHECK(ws.advance_native_chart_session(session,1,r,e));
    SESSION_CHECK(r.active&&r.native_upper_bound_available&&!r.operation.chart.optimal&&!r.operation.chart.terminal);
    SESSION_CHECK(!r.checked_upper_bound_available);bounds(r);
    object_handle winner{};SESSION_CHECK(ws.finish_native_chart_session("partial_winner",session,winner,r,e));
    SESSION_CHECK(r.active&&!r.operation.chart.optimal&&r.operation.published&&r.operation.verified);
    SESSION_CHECK(r.checked_upper_bound_available&&r.checked_witness_current);
    const uint64_t checked=r.checked_upper_bound;
    SESSION_CHECK(checked==2||checked==4);checked_tree(ws,winner,checked);
    const uint64_t paid=r.operation.chart.work;exact(ws,session,r);
    SESSION_CHECK(r.operation.chart.work>paid&&r.finish_attempted&&r.checked_witness_current);
    SESSION_CHECK(r.checked_upper_bound_available&&r.checked_upper_bound==checked);
    const auto complete=r;object_handle ignored{};
    SESSION_CHECK(!ws.finish_native_chart_session("no_second_partial",session,ignored,r,e));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e));unchanged_work(complete,r);
    SESSION_CHECK(ws.end_native_chart_session(session,r,e));SESSION_CHECK(ws.drop_graph(source,e));
    checked_tree(ws,winner,checked);SESSION_CHECK(ws.drop_graph(winner,e));}
  SESSION_CHECK(!memory.current());
}

void failures(const char* path){
  stage="invalid bounds do not reserve a session or publish";
  {memory_budget memory{16*mib};auto policy=options();policy.native_chart.limits.max_work=0;
    workspace ws{memory,policy};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(!ws.begin_native_chart_session("bad",source,session,r,e));
    SESSION_CHECK(!ws.lookup_native_chart_session("bad",session,e)&&ws.object_count()==1);
    workspace_snapshot snapshot{};SESSION_CHECK(ws.list_objects(snapshot,e)&&!snapshot.has_native_chart);
    SESSION_CHECK(ws.drop_graph(source,e));}
  stage="aggregate admission failure leaves no reservation or source pin";
  {memory_budget memory{16*mib};auto policy=options();
    policy.aggregate_bytes=memory.limit()+policy.controller_bytes+policy.score_bytes-1;
    workspace ws{memory,policy};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    const uint64_t reserved=ws.reserved_bytes();native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(!ws.begin_native_chart_session("unadmitted",source,session,r,e)&&e.code==errc::resource_limit);
    SESSION_CHECK(ws.reserved_bytes()==reserved&&ws.object_count()==1);
    SESSION_CHECK(!ws.lookup_native_chart_session("unadmitted",session,e));SESSION_CHECK(ws.drop_graph(source,e));}
  stage="captured cumulative combination cap and failed finish cannot refill";
  {memory_budget memory{16*mib};auto policy=options();policy.native_chart.limits.max_combinations=1;
    workspace ws{memory,policy};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(ws.begin_native_chart_session("capped",source,session,r,e));
    for(unsigned n=0;n<32&&!r.operation.chart.terminal;++n)SESSION_CHECK(ws.advance_native_chart_session(session,1,r,e));
    SESSION_CHECK(r.operation.chart.terminal&&!r.operation.chart.optimal&&!r.operation.chart.witness_available);
    SESSION_CHECK(r.operation.chart.stop==dag_fitch_chart_stop::combination_limit);
    SESSION_CHECK(r.operation.chart.combinations==1&&!r.native_upper_bound_available&&!r.checked_upper_bound_available);
    const auto capped=r;
    for(unsigned n=0;n<3;++n){SESSION_CHECK(ws.advance_native_chart_session(session,100000,r,e));unchanged_work(capped,r);}
    const object_handle sentinel{15,42,&ws};object_handle result=sentinel;
    SESSION_CHECK(!ws.finish_native_chart_session("no_witness",session,result,r,e)&&same(result,sentinel));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e)&&r.finish_attempted&&!r.checked_upper_bound_available);
    const auto failed_finish=r;
    SESSION_CHECK(!ws.finish_native_chart_session("no_refill",session,result,r,e)&&same(result,sentinel));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e));unchanged_work(failed_finish,r);
    SESSION_CHECK(ws.object_count()==1);SESSION_CHECK(ws.end_native_chart_session(session,r,e));SESSION_CHECK(ws.drop_graph(source,e));}
  stage="output memory failure preserves exact native value without a checked witness";
  {memory_budget memory{16*mib};auto policy=options();policy.output_bytes=1;
    workspace ws{memory,policy};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(ws.begin_native_chart_session("output_capped",source,session,r,e));exact(ws,session,r);
    const object_handle sentinel{15,43,&ws};object_handle result=sentinel;
    SESSION_CHECK(!ws.finish_native_chart_session("no_output",session,result,r,e)&&same(result,sentinel));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e)&&r.active&&r.finish_attempted);
    SESSION_CHECK(r.operation.chart.optimal&&r.operation.chart.best_score==2&&!r.operation.published);
    SESSION_CHECK(!r.checked_upper_bound_available&&!r.checked_witness_current&&ws.object_count()==1);
    const auto exhausted=r;SESSION_CHECK(!ws.finish_native_chart_session("no_output_refill",session,result,r,e));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e));unchanged_work(exhausted,r);
    SESSION_CHECK(ws.end_native_chart_session(session,r,e));SESSION_CHECK(ws.drop_graph(source,e));}
  stage="score-only session has exact value and cannot publish";
  {memory_budget memory{16*mib};auto policy=options();policy.native_chart.max_outputs=0;
    workspace ws{memory,policy};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(ws.begin_native_chart_session("value",source,session,r,e));exact(ws,session,r);
    object_handle result{};SESSION_CHECK(!ws.finish_native_chart_session("forbidden",session,result,r,e));
    SESSION_CHECK(ws.object_count()==1);SESSION_CHECK(ws.end_native_chart_session(session,r,e));}
  stage="cancellation leaves no checked witness and cleanup remains available";
  {memory_budget memory{16*mib};ogi::stop_source stop{};auto policy=options();policy.cancellation=stop.get_token();
    workspace ws{memory,policy};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(ws.begin_native_chart_session("cancelled",source,session,r,e));SESSION_CHECK(stop.request_stop());
    SESSION_CHECK(!ws.advance_native_chart_session(session,1,r,e));
    SESSION_CHECK(ws.inspect_native_chart_session(session,r,e)&&r.operation.chart.cancelled&&!r.checked_upper_bound_available);
    object_handle result{};SESSION_CHECK(!ws.finish_native_chart_session("cancelled_result",session,result,r,e));
    SESSION_CHECK(ws.object_count()==1);SESSION_CHECK(ws.end_native_chart_session(session,r,e));SESSION_CHECK(ws.drop_graph(source,e));}
  stage="a cancelled materialization preserves the prior checked checkpoint";
  {memory_budget memory{16*mib};ogi::stop_source stop{};auto policy=options();policy.cancellation=stop.get_token();
    workspace ws{memory,policy};error e{};object_handle source{},checkpoint{},winner{};SESSION_CHECK(ws.load("source",path,source,e));
    native_chart_session_handle session{};resident_native_chart_session_report r{};
    SESSION_CHECK(ws.begin_native_chart_session("retained",source,session,r,e));exact(ws,session,r);
    SESSION_CHECK(ws.checkpoint_native_chart_session("checked",session,checkpoint,r,e));SESSION_CHECK(stop.request_stop());
    SESSION_CHECK(!ws.finish_native_chart_session("cancelled_result",session,winner,r,e));
    SESSION_CHECK(r.finish_attempted&&r.finish_admitted&&r.operation.cancelled&&!r.operation.published);
    SESSION_CHECK(r.checked_witness_current&&r.checked_upper_bound_available&&r.checked_upper_bound==2);
    SESSION_CHECK(r.checked_output_slot==checkpoint.slot&&r.checked_output_generation==checkpoint.generation);
    SESSION_CHECK(ws.graph_view(checkpoint,e)&&ws.end_native_chart_session(session,r,e));}
  stage="workspace clear retires a live source-pinning session before graphs";
  {memory_budget memory{16*mib};
    {workspace ws{memory,options()};error e{};object_handle source{};SESSION_CHECK(ws.load("source",path,source,e));
      native_chart_session_handle session{};resident_native_chart_session_report r{};
      SESSION_CHECK(ws.begin_native_chart_session("live",source,session,r,e));
      SESSION_CHECK(ws.advance_native_chart_session(session,1,r,e));ws.clear();
      SESSION_CHECK(!ws.object_count()&&!ws.graph_view(source,e)&&!ws.inspect_native_chart_session(session,r,e));
      workspace_snapshot snapshot{};SESSION_CHECK(ws.list_objects(snapshot,e)&&!snapshot.has_native_chart);}
    SESSION_CHECK(!memory.current());}
}

void capture(FILE* stream,char* out,size_t capacity){
  SESSION_CHECK(!::fflush(stream)&&!::fseek(stream,0,SEEK_SET));
  const size_t n=::fread(out,1,capacity-1,stream);SESSION_CHECK(!::ferror(stream)&&n<capacity-1);out[n]='\0';
}
void capture_machine(FILE* stream,char* out,size_t capacity){
  SESSION_CHECK(!::fflush(stream)&&!::fseek(stream,0,SEEK_SET));
  char header[256]{};SESSION_CHECK(::fgets(header,sizeof header,stream));
  SESSION_CHECK(!::strncmp(header,"session protocol=1 ",19));size_t used{};
  for(;;){SESSION_CHECK(::fgets(header,sizeof header,stream));
    if(!::strncmp(header,"data ",5)){unsigned long long id{},bytes{};
      SESSION_CHECK(::sscanf(header,"data %llu %llu",&id,&bytes)==2&&id==7&&bytes&&bytes<=4096);
      SESSION_CHECK(bytes<capacity-used&&::fread(out+used,1,size_t(bytes),stream)==size_t(bytes));used+=size_t(bytes);
    }else{unsigned long long id{},committed{},offset{};unsigned ok{},fatal{},code{},quit{};char phase[32]{};
      SESSION_CHECK(::sscanf(header,"done id=%llu ok=%u fatal=%u committed_commands=%llu code=%u offset=%llu quit=%u phase=%31s",
        &id,&ok,&fatal,&committed,&code,&offset,&quit,phase)==8);
      SESSION_CHECK(id==7&&ok==1&&!fatal&&committed==10&&!code&&!offset&&!quit&&!::strcmp(phase,"complete"));break;}}
  SESSION_CHECK(::fgetc(stream)==EOF&&!::ferror(stream));out[used]='\0';
}
void authored(const char* path,bool machine){
  stage=machine?"same authored retained commands through framed machine":"authored retained commands through script stream";
  char source[2048]{};
  const int length=::snprintf(source,sizeof source,
    "load(source,\"%s\");chart_begin(retained,source);chart_advance(retained,100000+1-1);"
    "chart_status(retained);chart_frontier(retained,1,0,1,0,1);chart_checkpoint(checkpoint,retained);"
    "drop(checkpoint);chart_finish(winner,retained);"
    "chart_status(retained);chart_end(retained);\n",path);
  SESSION_CHECK(length>0&&size_t(length)<sizeof source);
  memory_budget memory{16*mib},frontend_memory{32*mib};workspace ws{memory,options()};
  command_frontend front{frontend_memory};error e{};
  FILE* input=::tmpfile();FILE* output=::tmpfile();FILE* diagnostics=::tmpfile();SESSION_CHECK(input&&output&&diagnostics);
  if(machine)SESSION_CHECK(::fprintf(input,"request 7 %d\n",length)>0);
  SESSION_CHECK(::fwrite(source,1,size_t(length),input)==size_t(length));SESSION_CHECK(!::fflush(input)&&!::fseek(input,0,SEEK_SET));
  const bool ran=machine?run_machine_session(input,output,diagnostics,ws,front,1,e):
    run_stream(input,output,diagnostics,false,ws,front,1,e);
  if(!ran){char diagnostic[4096]{};capture(diagnostics,diagnostic,sizeof diagnostic);
    ::fprintf(stderr,"frontend failure code=%u offset=%llu: %s\n%s",unsigned(e.code),(unsigned long long)e.offset,e.message,diagnostic);}
  SESSION_CHECK(ran);
  char text[65536]{};
  if(machine)capture_machine(output,text,sizeof text);else capture(output,text,sizeof text);
  SESSION_CHECK(::strstr(text,"chart_checkpoint checkpoint ")&&::strstr(text,"checkpoint_admitted=1"));
  object_handle winner{},source_handle{};SESSION_CHECK(ws.lookup("winner",winner,e)&&ws.lookup("source",source_handle,e));
  checked_tree(ws,winner);native_chart_session_handle retired{};
  SESSION_CHECK(!ws.lookup_native_chart_session("retained",retired,e));
  SESSION_CHECK(ws.drop_graph(source_handle,e));checked_tree(ws,winner);
  SESSION_CHECK(!::fclose(input)&&!::fclose(output)&&!::fclose(diagnostics));
}
} // namespace

int main(){
  fixture_file fixture{};lifecycle(fixture.path);partial_witness(fixture.path);failures(fixture.path);
  authored(fixture.path,false);authored(fixture.path,true);
  ::puts("native chart retained-session source controls passed");
}
