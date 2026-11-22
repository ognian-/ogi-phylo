#include "fixture.hpp"
#include <ogi_phylo/native_chart_part.hpp>
#include <ogi_phylo/native_context_selection.hpp>

namespace {
using namespace parent_context_original;
using eligibility=native_chart_part_parent_eligibility;
using origin=native_context_selection_origin;
using part_kind=native_chart_part_kind;

native_chart_part_selection_limits rank_limits(uint64_t count=64){
  native_chart_part_selection_limits p{};
  p.min_leaves=p.max_leaves=4;p.max_parts=count;
  p.max_source_nodes=64;p.max_source_edges=128;p.max_work=1000000;p.multiplicity_cap=1000;
  return p;
}
native_context_selection_limits select_limits(){
  native_context_selection_limits p{};p.candidates=rank_limits();
  p.extraction.max_source_nodes=64;p.extraction.max_source_edges=128;
  p.extraction.max_part_nodes=64;p.extraction.max_part_edges=128;
  p.extraction.max_part_leaves=5;p.extraction.max_work=1000000;
  p.max_selected=2;p.max_attempts=64;p.seed=7;p.max_matching_work=1000000;p.max_work=10000000;
  return p;
}
native_chart_part_parent_request request(const coupling_input& input){
  return {input.xa,input.parent,0,17};
}
bool displayed(const graph& g,uint64_t taxa){
  for(uint64_t n=0;n<g.nodes.size();++n)
    if(n!=g.root&&graph_taxa(g,n)==taxa)return true;
  return false;
}
void swap_parent_sibling_and_far(coupling_input& input){
  size_t sibling=input.f.edge_count,far=input.f.edge_count;
  for(size_t e=0;e<input.f.edge_count;++e){
    const auto a=input.f.edges[e];
    if(a.parent==input.parent&&a.clade==1)sibling=e;
    if(a.parent==input.grandparent&&a.clade==1)far=e;
  }
  PR_CHECK(sibling<input.f.edge_count&&far<input.f.edge_count&&
           input.f.leaf(input.f.edges[sibling].child)&&input.f.leaf(input.f.edges[far].child));
  const auto temporary=input.f.edges[sibling].child;
  input.f.edges[sibling].child=input.f.edges[far].child;input.f.edges[far].child=temporary;
}
struct prepared {
  coupling_input input,w_input;
  memory_budget source_memory{64*mib};graph source;
  memory_budget raw_memory{64*mib};graph raw;
  memory_budget witness_memory{64*mib};graph witness;
  memory_budget query{64*mib},part{64*mib},shared_memory{64*mib},scratch{64*mib};
  native_context_witness original;error err{};
  explicit prepared(coupling_input supplied,bool other=false,bool undisplayed_parent=false):
      input{supplied},w_input{coupling(1,false,other,false)}{
    if(undisplayed_parent)swap_parent_sibling_and_far(w_input);
    build_fixture(input.f,source_memory,source,err);build_fixture(w_input.f,raw_memory,raw,err);
    tree_fitch fit;require(fit.initialize(raw,options(query),err),err);fitch_metrics m{};
    require(fit.reassign(witness,options(witness_memory),{},m,err),err);
    require(fit.verify(witness,options(query),{},err),err);
    native_chart_test::exact_leaf_observations(input.f,witness,err);
    native_context_witness_report w{};require(original.initialize(witness,shared_memory,scratch,{},w,err),err);
    PR_CHECK(original.usable()&&original.is_for(witness)&&!query.current()&&!scratch.current());
    PR_CHECK(graph_taxa(source,input.xa)==15&&graph_taxa(source,input.parent)==31&&
             graph_taxa(source,input.grandparent)==63);
    if(other)PR_CHECK(graph_taxa(source,input.other)==960);
    if(undisplayed_parent)PR_CHECK(!displayed(witness,31)&&displayed(witness,15));
  }
  native_chart_part_parent_requests parents(){
    native_chart_part_parent_requests p{};p.source=&source;p.count=1;p.max_leaves=5;
    p.requests[0]=request(input);return p;
  }
  native_context_selection_limits focused(){
    auto p=select_limits();p.preferences.source=&source;p.preferences.parent_count=1;
    p.preferences.parents[0]=request(input);p.preferences.max_parent_leaves=5;
    p.preferences.exploration_slots=1;return p;
  }
  bool rank(native_chart_part_selection_limits limits,const native_chart_part_parent_requests* parents,
            native_chart_part_ranked_prefix_report& r,ogi::stop_token token={}){
    const auto before=fingerprint(source);
    const bool ok=rank_native_chart_part_candidates(source,query,limits,r,err,token,parents);
    PR_CHECK(fingerprint(source)==before&&!query.current()&&!part.current()&&!scratch.current());return ok;
  }
  bool select(native_context_selection_limits p,native_context_selection_report& r,ogi::stop_token token={}){
    const auto a=fingerprint(source),b=fingerprint(witness);
    const bool ok=select_native_context_carriers(source,original,query,part,p,r,err,token);
    PR_CHECK(fingerprint(source)==a&&fingerprint(witness)==b&&
             !query.current()&&!part.current()&&!scratch.current());return ok;
  }
  uint64_t choice_taxa(const native_context_selection_choice& choice) const{
    PR_CHECK(choice.source_root<source.nodes.size()&&choice.original_w_carrier<witness.nodes.size());
    const auto a=graph_taxa(source,choice.source_root),b=graph_taxa(witness,choice.original_w_carrier);
    PR_CHECK(a==b&&choice.source_root==choice.structural.source_root);return a;
  }
  void disjoint(const native_context_selection_report& r) const{
    uint64_t taken{};
    for(uint64_t i=0;i<r.count;++i){const auto taxa=choice_taxa(r.selected[i]);PR_CHECK(!(taken&taxa));taken|=taxa;}
  }
};
bool has_root(const native_chart_part_ranked_prefix_report& r,uint64_t root,part_kind kind){
  size_t count{};
  for(uint64_t i=0;i<r.count;++i)count+=r.selected[i].source_root==root&&r.selected[i].kind==kind;
  PR_CHECK(count<=1);return count==1;
}
void provenance(const native_chart_part_choice& row,const coupling_input& input){
  PR_CHECK(row.source_root==input.parent&&row.kind==part_kind::parent_context&&
           row.leaves==5&&row.child_groups==2&&row.trigger_child==input.xa&&
           row.trigger_clade==0&&row.trigger_slot==17);
}
void rank_parent_and_prefix(){
  stage="parent-five-independent-of-ordinary-four-band";
  prepared p{coupling(15,false,true),true};auto parents=p.parents();
  native_chart_part_ranked_prefix_report r{};
  require(p.rank(rank_limits(),&parents,r),p.err);
  PR_CHECK(r.completed&&r.parent_source_bound&&r.parent_requested==1&&r.parent_eligible==1&&
           r.parent_in_prefix==1&&r.ordinary_count>=1&&r.count<=64&&
           r.parent[0].eligible&&r.parent[0].in_prefix&&r.parent[0].child_band_bypassed);
  PR_CHECK(r.parent[0].eligibility==eligibility::eligible);
  size_t found=r.count;
  for(size_t i=0;i<r.count;++i)if(r.selected[i].kind==part_kind::parent_context){PR_CHECK(found==r.count);found=i;}
  PR_CHECK(found<r.count);provenance(r.selected[found],p.input);

  stage="one-shared-ranked-prefix-does-not-expand";
  native_chart_part_ranked_prefix_report ordinary{},narrow{};
  require(p.rank(rank_limits(1),nullptr,ordinary),p.err);
  require(p.rank(rank_limits(1),&parents,narrow),p.err);
  PR_CHECK(narrow.completed&&narrow.count==1&&ordinary.count==1&&!narrow.parent_in_prefix&&
           narrow.selected[0].kind==part_kind::ordinary&&
           narrow.selected[0].source_root==ordinary.selected[0].source_root);

  stage="protected-ordinary-rows-prevent-parent-eviction";
  native_chart_part_ranked_prefix_report initial{},blocked{};
  require(p.rank(rank_limits(2),nullptr,initial),p.err);PR_CHECK(initial.count==2);
  uint64_t protected_roots[]{initial.selected[0].source_root,initial.selected[1].source_root};
  parents.protected_roots=protected_roots;parents.protected_count=2;
  require(p.rank(rank_limits(2),&parents,blocked),p.err);
  PR_CHECK(blocked.completed&&blocked.count==2&&!blocked.parent_in_prefix&&blocked.parent_prefix_caps==1);
  for(auto root:protected_roots)PR_CHECK(has_root(blocked,root,part_kind::ordinary));

  stage="parent-evicts-only-unprotected-ordinary-row";
  native_chart_part_ranked_prefix_report admitted{};
  require(p.rank(rank_limits(3),&parents,admitted),p.err);
  PR_CHECK(admitted.completed&&admitted.count==3&&admitted.parent_in_prefix==1&&
           admitted.parent_prefix_evictions==1&&has_root(admitted,p.input.parent,part_kind::parent_context));
  for(auto root:protected_roots)PR_CHECK(has_root(admitted,root,part_kind::ordinary));

  stage="parent-focus-does-not-invent-an-ordinary-prefix";
  auto none_limits=rank_limits();none_limits.min_leaves=none_limits.max_leaves=64;
  native_chart_part_ranked_prefix_report empty{};parents.protected_count=0;parents.protected_roots=nullptr;
  require(p.rank(none_limits,&parents,empty),p.err);
  PR_CHECK(empty.completed&&!empty.count&&!empty.ordinary_count&&!empty.parent_in_prefix);
}
void eligibility_and_source_binding(){
  stage="isolated-parent-request-eligibility";
  prepared p{coupling(15)};const auto original_request=request(p.input);
  for(size_t mode=0;mode<5;++mode){
    auto parents=p.parents();auto& q=parents.requests[0];
    if(mode==0)q.child=none;
    if(mode==1)q.clade=1;
    if(mode==2)q={p.input.grandparent,0,0,17};
    if(mode==3)q={p.input.parent,p.input.grandparent,0,17};
    if(mode==4)parents.max_leaves=4;
    native_chart_part_ranked_prefix_report r{};require(p.rank(rank_limits(),&parents,r),p.err);
    PR_CHECK(r.completed&&!r.parent[0].eligible&&!r.parent[0].in_prefix&&!r.parent_in_prefix);
    if(mode==0)PR_CHECK(r.parent[0].eligibility==eligibility::invalid_coordinate);
    if(mode==1)PR_CHECK(r.parent[0].eligibility==eligibility::not_edge);
    if(mode==4)PR_CHECK(r.parent[0].eligibility==eligibility::leaf_cap&&r.parent_leaf_caps==1);
  }
  stage="duplicate-parent-request-does-not-double-admit";
  auto duplicates=p.parents();duplicates.count=2;duplicates.requests[1]=original_request;
  duplicates.requests[1].trigger_slot=19;
  native_chart_part_ranked_prefix_report duplicate{};require(p.rank(rank_limits(),&duplicates,duplicate),p.err);
  PR_CHECK(duplicate.completed&&duplicate.parent_in_prefix==1&&
           duplicate.parent[0].eligible&&duplicate.parent[1].eligible&&
           duplicate.parent_eligible==uint64_t(duplicate.parent[0].eligible)+uint64_t(duplicate.parent[1].eligible)&&
           duplicate.parent[1].eligibility==eligibility::duplicate_parent&&
           has_root(duplicate,p.input.parent,part_kind::parent_context));

  stage="unary-parent-is-not-coupled-context";
  auto unary=coupling(1);const auto u=unary.f.node_count++;
  PR_CHECK(unary.f.node_count<=32);size_t changed{};
  for(size_t e=0;e<unary.f.edge_count;++e)if(unary.f.edges[e].parent==unary.parent&&unary.f.edges[e].child==unary.xa){
    unary.f.edges[e].child=uint8_t(u);++changed;
  }
  PR_CHECK(changed==1);add(unary.f,u,unary.xa,0);
  prepared unary_case{unary};auto one=unary_case.parents();one.requests[0]={unary.xa,u,0,17};
  native_chart_part_ranked_prefix_report rejected{};require(unary_case.rank(rank_limits(),&one,rejected),unary_case.err);
  PR_CHECK(rejected.completed&&!rejected.parent[0].eligible&&!rejected.parent[0].in_prefix);

  stage="identical-source-clone-does-not-bind-parent-loan";
  memory_budget clone_memory{64*mib};graph clone;build_fixture(p.input.f,clone_memory,clone,p.err);
  auto stale=p.parents();stale.source=&clone;
  native_chart_part_ranked_prefix_report rank_sentinel{};rank_sentinel.count=71;rank_sentinel.parent_requested=73;
  PR_CHECK(!p.rank(rank_limits(),&stale,rank_sentinel)&&rank_sentinel.count==71&&rank_sentinel.parent_requested==73);
  auto selection=p.focused();selection.preferences.source=&clone;
  native_context_selection_report select_sentinel{};select_sentinel.count=71;select_sentinel.requested=73;
  PR_CHECK(!p.select(selection,select_sentinel)&&select_sentinel.count==71&&select_sentinel.requested==73);
}
void selection_parent_and_exploration(){
  stage="matched-parent-plus-disjoint-ordinary-exploration";
  prepared p{coupling(15,false,true),true};native_context_selection_report r{};
  require(p.select(p.focused(),r),p.err);
  PR_CHECK(r.completed&&r.count==2&&!r.unfilled&&r.parent_source_bound&&r.parent_focus_active&&
           r.parent_selected==1&&r.parent_attempted==1&&r.exploration_selected==1);
  PR_CHECK(r.selected[0].origin==origin::parent_context&&p.choice_taxa(r.selected[0])==31);
  provenance(r.selected[0].structural,p.input);
  PR_CHECK(r.selected[1].origin==origin::exploration&&
           r.selected[1].structural.kind==part_kind::ordinary&&p.choice_taxa(r.selected[1])==960);
  p.disjoint(r);

  stage="parent-leaf-cap-is-narrowed-by-captured-extraction-cap";
  auto narrowed=p.focused();narrowed.extraction.max_part_leaves=4;
  native_context_selection_report capped{};require(p.select(narrowed,capped),p.err);
  PR_CHECK(capped.completed&&!capped.parent_selected&&capped.ranking.parent_leaf_caps>=1);
  for(size_t i=0;i<capped.ranking.count;++i)PR_CHECK(capped.ranking.selected[i].kind==part_kind::ordinary);
  p.disjoint(capped);
}
void same_plan(const native_context_selection_report& a,const native_context_selection_report& b){
  PR_CHECK(a.completed&&b.completed&&a.count==b.count&&a.candidate_count==b.candidate_count&&
           a.attempted_candidates==b.attempted_candidates);
  for(size_t i=0;i<a.count;++i){
    const auto& x=a.selected[i];const auto& y=b.selected[i];
    PR_CHECK(x.source_root==y.source_root&&x.original_w_carrier==y.original_w_carrier&&x.origin==y.origin&&
             x.structural.kind==y.structural.kind&&x.candidate_rank==y.candidate_rank&&x.attempt==y.attempt);
  }
  for(size_t i=0;i<a.attempted_candidates;++i){
    const auto& x=a.attempts[i];const auto& y=b.attempts[i];
    PR_CHECK(x.source_root==y.source_root&&x.original_w_carrier==y.original_w_carrier&&x.origin==y.origin&&
             x.kind==y.kind&&x.rejection==y.rejection&&x.selected==y.selected&&x.matched==y.matched);
  }
}
void explore_first_bypass(){
  stage="explore-first-bypasses-parent-prefix-augmentation";
  prepared p{coupling(15,false,true),true};auto ordinary=select_limits();ordinary.explore_first=true;
  native_context_selection_report a{},b{};require(p.select(ordinary,a),p.err);
  auto focus=p.focused();focus.explore_first=true;require(p.select(focus,b),p.err);same_plan(a,b);
  PR_CHECK(b.parent_focus_bypassed&&!b.parent_focus_active&&!b.parent_attempted&&!b.parent_selected);
  for(size_t i=0;i<b.ranking.count;++i)PR_CHECK(b.ranking.selected[i].kind==part_kind::ordinary);
  for(size_t i=0;i<b.count;++i)PR_CHECK(b.selected[i].origin==origin::exploration);
  p.disjoint(b);
}
void unmatched_and_nested(){
  stage="undisplayed-five-taxon-parent-remains-unmatched";
  prepared p{coupling(15,false,true),true,true};native_context_selection_report r{};
  require(p.select(p.focused(),r),p.err);
  PR_CHECK(r.completed&&r.parent_attempted==1&&!r.parent_selected&&r.parent_unmatched==1);
  bool saw_unmatched{};
  for(size_t i=0;i<r.attempted_candidates;++i)if(r.attempts[i].kind==part_kind::parent_context){
    PR_CHECK(r.attempts[i].source_root==p.input.parent&&!r.attempts[i].matched&&
             !r.attempts[i].selected&&r.attempts[i].rejection==native_context_selection_rejection::unmatched);
    saw_unmatched=true;
  }PR_CHECK(saw_unmatched);p.disjoint(r);
  for(size_t i=0;i<r.count;++i)PR_CHECK(r.selected[i].origin!=origin::parent_context&&p.choice_taxa(r.selected[i])!=31);

  stage="nested-parent-child-overlap-underfills-without-double-selection";
  prepared nested{coupling(15)};native_context_selection_report overlap{};
  require(nested.select(nested.focused(),overlap),nested.err);
  PR_CHECK(overlap.completed&&overlap.count==1&&overlap.unfilled==1&&overlap.parent_selected==1&&
           nested.choice_taxa(overlap.selected[0])==31);
  bool saw_overlap{};
  for(size_t i=0;i<overlap.attempted_candidates;++i)if(overlap.attempts[i].origin==origin::exploration){
    PR_CHECK(overlap.attempts[i].kind==part_kind::ordinary&&!overlap.attempts[i].selected);
    saw_overlap|=overlap.attempts[i].rejection==native_context_selection_rejection::overlap;
  }
  PR_CHECK(saw_overlap);nested.disjoint(overlap);
}
void reserved_ordinary_attempt(){
  prepared ordinary{coupling(15,false,true),true};
  for(size_t guard=0;guard<3;++guard){
    stage=guard==0?"one-attempt-disables-parent-focus":guard==1?
        "one-selected-slot-disables-parent-focus":"one-prefix-slot-disables-parent-focus";
    auto single=ordinary.focused();
    if(guard==0)single.max_attempts=1;
    if(guard==1){single.max_selected=1;single.preferences.exploration_slots=0;}
    if(guard==2)single.candidates.max_parts=1;
    native_context_selection_report one{};require(ordinary.select(single,one),ordinary.err);
    PR_CHECK(one.completed&&one.parent_focus_inactive&&!one.parent_focus_active&&
             !one.parent_attempted&&!one.parent_selected&&one.attempted_candidates==1);
    for(size_t i=0;i<one.ranking.count;++i)PR_CHECK(one.ranking.selected[i].kind==part_kind::ordinary);
    for(size_t i=0;i<one.count;++i)PR_CHECK(one.selected[i].origin!=origin::parent_context);
  }

  stage="failed-semantic-hint-cannot-consume-final-seeded-ordinary-attempt";
  prepared bounded{coupling(15,false,false,true)};
  PR_CHECK(bounded.input.bad!=none&&graph_taxa(bounded.source,bounded.input.bad)==53&&
           !displayed(bounded.witness,53));
  auto two=bounded.focused();two.max_attempts=2;
  two.preferences.count=1;two.preferences.roots[0]=bounded.input.bad;
  native_context_selection_report report{};require(bounded.select(two,report),bounded.err);
  PR_CHECK(report.completed&&report.parent_focus_active&&report.attempt_limited&&
           report.attempted_candidates==2&&report.semantic_attempted==1&&!report.semantic_selected&&
           !report.parent_attempted&&!report.parent_selected&&report.count<=1);
  const auto& first=report.attempts[0];const auto& last=report.attempts[1];
  PR_CHECK(first.source_root==bounded.input.bad&&first.origin==origin::semantic&&
           first.kind==part_kind::ordinary&&!first.matched&&!first.selected&&
           first.rejection==native_context_selection_rejection::unmatched);
  PR_CHECK(last.origin==origin::exploration&&last.kind==part_kind::ordinary&&last.source_root!=bounded.input.parent);
  bounded.disjoint(report);
}
void finite_work_and_cancellation(){
  stage="parent-rank-and-selection-work-refusal-retire-query";
  prepared p{coupling(15,false,true),true};auto parents=p.parents();auto rl=rank_limits();rl.max_work=1;
  native_chart_part_ranked_prefix_report rank{};
  PR_CHECK(!p.rank(rl,&parents,rank)&&!rank.completed&&rank.work<=1);
  auto sl=p.focused();sl.max_work=1;native_context_selection_report selection{};
  PR_CHECK(!p.select(sl,selection)&&!selection.completed&&selection.work<=1);

  stage="pre-cancelled-parent-focus-is-not-authoritative";
  ogi::stop_source stop;PR_CHECK(stop.request_stop());
  native_chart_part_ranked_prefix_report cancelled_rank{};
  PR_CHECK(!p.rank(rank_limits(),&parents,cancelled_rank,stop.get_token())&&
           !cancelled_rank.completed&&cancelled_rank.cancelled);
  native_context_selection_report cancelled_selection{};
  PR_CHECK(!p.select(p.focused(),cancelled_selection,stop.get_token())&&
           !cancelled_selection.completed&&cancelled_selection.cancelled);
}
}
int main(){
  rank_parent_and_prefix();eligibility_and_source_binding();selection_parent_and_exploration();
  explore_first_bypass();unmatched_and_nested();reserved_ordinary_attempt();finite_work_and_cancellation();
  puts("independent checked parent-context ranking and bounded selection passed");
}
