#include "fixture.hpp"
#include <ogi_phylo/native_context_selection.hpp>
#include <ogi_phylo/native_context_witness.hpp>
#include <ogi_phylo/fitch.hpp>

namespace {
using namespace propagated_response_original;
struct literal_input {
  fixture f{};
  size_t left{},right{};
};
literal_input carriers(bool alternatives){
  literal_input out{};out.f={"two-disjoint-AACC-carriers","A",10};
  auto& f=out.f;add(f,0,1,0);
  const char* names[]{"a0","a1","a2","a3","b0","b1","b2","b3"};
  for(size_t i=0;i<8;++i){
    f.names[2+i]=names[i];f.states[2+i]=(i%4<2)?"A":"C";
  }
  for(size_t side=0;side<2;++side){
    const size_t first=2+4*side,cc=f.node_count++;
    add(f,cc,first+2,0);add(f,cc,first+3,1);
    size_t aa{};
    if(alternatives){aa=f.node_count++;add(f,aa,first,0);add(f,aa,first+1,1);}
    const size_t primary=f.node_count++;
    add(f,1,primary,side);add(f,primary,cc,0);
    add(f,primary,first,1);add(f,primary,first+1,2);
    if(!side)out.left=primary;else out.right=primary;
    if(alternatives){
      const size_t expensive=f.node_count++;
      add(f,1,expensive,side);
      for(size_t k=0;k<4;++k)add(f,expensive,first+k,k);
      const size_t cheap=f.node_count++;
      add(f,1,cheap,side);add(f,cheap,aa,0);add(f,cheap,cc,1);
    }
  }
  PR_CHECK(f.node_count<=native_chart_test::max_nodes&&f.edge_count<=native_chart_test::max_edges);
  return out;
}
uint64_t literal_taxa(const fixture& f,size_t n){
  PR_CHECK(n<f.node_count);
  if(f.leaf(n)){
    PR_CHECK(n>=2&&n<10&&f.names[n]);
    return uint64_t{1}<<(n-2);
  }
  uint64_t taxa{};
  for(size_t e=0;e<f.edge_count;++e)
    if(f.edges[e].parent==n)taxa|=literal_taxa(f,f.edges[e].child);
  return taxa;
}
uint64_t witness_taxa(const graph& witness,uint64_t root){
  PR_CHECK(root<witness.nodes.size()&&witness.nodes.size()<=64&&
           witness.topological.size()==witness.nodes.size());
  const char* names[]{"a0","a1","a2","a3","b0","b1","b2","b3"};
  uint64_t taxa[64]{};
  for(uint64_t k=witness.topological.size();k;--k){
    const auto n=witness.topological[k-1];PR_CHECK(n<witness.nodes.size());
    const auto& node=witness.nodes[n];
    if(node.kind==node_kind::leaf){
      PR_CHECK(node.sample_count==1&&node.compat_sample_present);size_t found=8;
      for(size_t i=0;i<8;++i)if(witness.text_equal(node.compat_sample,
          {reinterpret_cast<const uint8_t*>(names[i]),strlen(names[i])})){
        PR_CHECK(found==8);found=i;
      }
      PR_CHECK(found<8);taxa[n]=uint64_t{1}<<found;
    }else{
      for(uint64_t e=0;e<witness.edges.size();++e)if(witness.edges[e].parent==n){
        PR_CHECK(witness.edges[e].child<witness.nodes.size());
        taxa[n]|=taxa[witness.edges[e].child];
      }
      PR_CHECK(taxa[n]);
    }
  }
  return taxa[root];
}
native_context_selection_limits selection_policy(){
  native_context_selection_limits p{};
  p.candidates.min_leaves=4;p.candidates.max_leaves=4;p.candidates.max_parts=64;
  p.candidates.max_source_nodes=64;p.candidates.max_source_edges=128;
  p.candidates.max_work=1000000;p.candidates.multiplicity_cap=1000;
  p.extraction.max_source_nodes=64;p.extraction.max_source_edges=128;
  p.extraction.max_part_nodes=64;p.extraction.max_part_edges=128;
  p.extraction.max_part_leaves=4;p.extraction.max_work=1000000;
  p.max_selected=2;p.max_attempts=64;p.seed=7;
  p.max_matching_work=1000000;p.max_work=10000000;
  return p;
}
struct prepared {
  literal_input source_input{carriers(true)},witness_input{carriers(false)};
  memory_budget source_memory{64*mib};graph source;
  memory_budget raw_memory{64*mib};graph raw;
  memory_budget witness_memory{64*mib};graph witness;
  memory_budget query{64*mib},part{64*mib},shared_memory{64*mib},scratch{64*mib};
  native_context_witness original;error err{};
  prepared(){
    build_fixture(source_input.f,source_memory,source,err);
    build_fixture(witness_input.f,raw_memory,raw,err);
    tree_fitch assignment;require(assignment.initialize(raw,options(query),err),err);
    fitch_metrics metrics{};
    require(assignment.reassign(witness,options(witness_memory),{},metrics,err),err);
    require(assignment.verify(witness,options(query),{},err),err);
    native_chart_test::exact_leaf_observations(witness_input.f,witness,err);
    native_context_witness_report r{};
    require(original.initialize(witness,shared_memory,scratch,{},r,err),err);
    PR_CHECK(original.usable()&&original.is_for(witness)&&!query.current()&&!scratch.current());
  }
  native_context_selection_limits prefer_right(){
    auto p=selection_policy();p.preferences.source=&source;
    p.preferences.roots[0]=source_input.right;p.preferences.count=1;
    p.preferences.exploration_slots=1;return p;
  }
  bool run(native_context_selection_limits p,native_context_selection_report& report){
    const auto source_before=fingerprint(source),witness_before=fingerprint(witness);
    const bool ok=select_native_context_carriers(source,original,query,part,p,report,err);
    PR_CHECK(!query.current()&&!part.current()&&!scratch.current()&&
             fingerprint(source)==source_before&&fingerprint(witness)==witness_before);
    return ok;
  }
  uint64_t check_choice(const native_context_selection_choice& c) const {
    PR_CHECK(c.source_root<source_input.f.node_count&&
             c.original_w_carrier<witness.nodes.size()&&c.source_root==c.structural.source_root);
    const auto wanted=literal_taxa(source_input.f,size_t(c.source_root));
    const auto actual=witness_taxa(witness,c.original_w_carrier);
    PR_CHECK((wanted==15||wanted==240)&&wanted==actual);
    // Known leaf IDs/names, rather than Source IDs, counts or scientific scores,
    // establish the original four-taxon carrier and disjointness.
    const char* names[]{"a0","a1","a2","a3","b0","b1","b2","b3"};
    for(size_t i=0;i<8;++i)if(wanted&(uint64_t{1}<<i)){
      PR_CHECK(strcmp(source_input.f.names[i+2],names[i])==0&&
               strcmp(witness_input.f.names[i+2],names[i])==0);
    }
    return wanted;
  }
  void check_pair(const native_context_selection_report& r) const {
    PR_CHECK(r.completed&&r.count==2&&r.requested==2&&!r.unfilled&&
             r.source_observations_verified&&r.candidate_count==6);
    const auto a=check_choice(r.selected[0]),b=check_choice(r.selected[1]);
    PR_CHECK(!(a&b)&&(a|b)==255);
  }
};
void preferred_plus_exploration(){
  stage="semantic-right-and-ordinary-disjoint-exploration";
  prepared p;native_context_selection_report r{};
  require(p.run(p.prefer_right(),r),p.err);p.check_pair(r);
  PR_CHECK(r.preferences_source_bound&&r.semantic_requested==1&&r.semantic_in_prefix==1&&
           !r.semantic_outside_prefix&&r.semantic_attempted==1&&r.semantic_selected==1&&
           !r.coverage_selected&&r.exploration_selected==1);
  PR_CHECK(r.selected[0].source_root==p.source_input.right&&
           r.selected[0].origin==native_context_selection_origin::semantic&&
           p.check_choice(r.selected[0])==240&&p.check_choice(r.selected[1])==15&&
           r.selected[1].origin==native_context_selection_origin::exploration);
}
void same_plan(const native_context_selection_report& a,const native_context_selection_report& b){
  PR_CHECK(a.completed&&b.completed&&a.count==b.count&&a.attempted_candidates==b.attempted_candidates&&
           a.candidate_count==b.candidate_count);
  for(size_t i=0;i<a.count;++i){
    const auto& x=a.selected[i];const auto& y=b.selected[i];
    PR_CHECK(x.source_root==y.source_root&&x.original_w_carrier==y.original_w_carrier&&
             x.origin==y.origin&&x.candidate_rank==y.candidate_rank&&x.attempt==y.attempt);
  }
  for(size_t i=0;i<a.attempted_candidates;++i){
    const auto& x=a.attempts[i];const auto& y=b.attempts[i];
    PR_CHECK(x.source_root==y.source_root&&x.candidate_rank==y.candidate_rank&&
             x.original_w_carrier==y.original_w_carrier&&x.origin==y.origin&&
             x.rejection==y.rejection&&x.matched==y.matched&&x.selected==y.selected&&
             x.problem.code==y.problem.code&&x.problem.offset==y.problem.offset);
  }
}
void explore_first_bypasses_preferences(){
  stage="explore-first-bypasses-applicable-preference";
  prepared p;auto ordinary=selection_policy();ordinary.explore_first=true;
  native_context_selection_report a{},b{};
  require(p.run(ordinary,a),p.err);p.check_pair(a);
  // Choose a real in-prefix hint different from the observed seeded first root.
  // This makes bypass nonvacuous without copying the seeded permutation or
  // assuming that finitely many seeds must produce different outputs.
  auto hinted=p.prefer_right();hinted.explore_first=true;
  const auto hint=a.selected[0].source_root==p.source_input.right?p.source_input.left:p.source_input.right;
  PR_CHECK(hint!=a.selected[0].source_root);hinted.preferences.roots[0]=hint;
  require(p.run(hinted,b),p.err);p.check_pair(b);same_plan(a,b);
  PR_CHECK(!b.semantic_attempted&&!b.semantic_selected&&!b.coverage_selected&&b.exploration_selected==2);
  for(size_t i=0;i<b.count;++i)PR_CHECK(b.selected[i].origin==native_context_selection_origin::exploration);
}
void captured_prefix_and_attempt_budget(){
  stage="out-of-prefix-preference-never-expands-ranked-prefix";
  prepared p;auto policy=p.prefer_right();policy.candidates.max_parts=1;
  native_context_selection_report prefix{};require(p.run(policy,prefix),p.err);
  PR_CHECK(prefix.completed&&prefix.ranking.count==1&&prefix.candidate_count==1&&
           prefix.ranking.selected[0].source_root==p.source_input.left&&
           prefix.count==1&&prefix.unfilled==1&&prefix.attempted_candidates==1&&
           prefix.semantic_requested==1&&!prefix.semantic_in_prefix&&
           prefix.semantic_outside_prefix==1&&!prefix.semantic_attempted&&!prefix.semantic_selected);
  PR_CHECK(prefix.selected[0].source_root==p.source_input.left&&
           prefix.selected[0].origin==native_context_selection_origin::coverage&&
           p.check_choice(prefix.selected[0])==15);
  PR_CHECK(prefix.attempts[0].source_root==p.source_input.left);

  stage="one-attempt-budget-honestly-underfills-reserved-exploration";
  policy=p.prefer_right();policy.max_attempts=1;
  native_context_selection_report limited{};require(p.run(policy,limited),p.err);
  PR_CHECK(limited.completed&&limited.attempt_limited&&limited.count==1&&limited.unfilled==1&&
           limited.attempted_candidates==1&&limited.semantic_selected==1&&!limited.exploration_selected&&
           limited.selected[0].source_root==p.source_input.right&&
           limited.selected[0].origin==native_context_selection_origin::semantic&&
           p.check_choice(limited.selected[0])==240);
}
void exact_source_loan(){
  stage="identical-clone-does-not-bind-source-preference-loan";
  prepared p;memory_budget clone_memory{64*mib};graph clone;
  build_fixture(p.source_input.f,clone_memory,clone,p.err);
  auto policy=p.prefer_right();policy.preferences.source=&clone;
  native_context_selection_report report{};report.requested=73;report.count=71;
  report.selected[0].source_root=69;
  PR_CHECK(!p.run(policy,report)&&report.requested==73&&report.count==71&&
           report.selected[0].source_root==69&&!p.query.current()&&!p.part.current());
}
}
int main(){
  preferred_plus_exploration();explore_first_bypasses_preferences();
  captured_prefix_and_attempt_budget();exact_source_loan();
  puts("independent bounded semantic selection and topology exploration passed");
}
