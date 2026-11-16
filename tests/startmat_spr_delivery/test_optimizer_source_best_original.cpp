#include "source_best_fixture.hpp"
#include "../../src/working_fitch_internal.hpp"
#include "source_best_regions_original.hpp"
#include "source_best_whole_domain_original.hpp"
namespace t=app388;namespace d=delivery_fixture;namespace f=source_best_fixture;
namespace wf=ogi_phylo::working_fitch_detail;using namespace ogi_phylo;
namespace {
// Public initial MAIN-source bijection; no dense initial ID convention.
t::model initial_work_model(const working_tree& main,const graph& source,const t::model& literal){
 A388(main.source()==&source&&source.plan.nodes==literal.count&&main.node_slots()<=t::max_nodes&&main.root()<main.node_slots());
 t::model out=literal;out.ua=unsigned(main.root());out.count=unsigned(main.node_slots());for(auto& n:out.node)n={};
 uint64_t source_to_work[t::max_nodes]{};for(auto& n:source_to_work)n=t::none;unsigned active{};
 for(uint64_t n=0;n<main.node_slots();++n){const auto& actual=main.node_at(n);if(!actual.active)continue;++active;A388(actual.source_node<source.plan.nodes&&source_to_work[actual.source_node]==t::none);source_to_work[actual.source_node]=n;auto& target=out.node[n];target.active=true;target.leaf=literal.node[actual.source_node].leaf;A388(actual.kind==source.nodes[actual.source_node].kind);if(target.leaf>=0){A388(d::logical_rank(source,source.nodes[actual.source_node],literal)==unsigned(target.leaf));for(unsigned p=0;p<literal.sites;++p)A388(t::base_at(source,source.nodes[actual.source_node].genome,p,literal.reference[p])==literal.leaf(unsigned(target.leaf),p));}}
 A388(active==literal.count&&main.live_node_count()==literal.count&&source_to_work[literal.ua]==main.root());for(unsigned n=0;n<literal.count;++n)A388(source_to_work[n]!=t::none);
 for(uint64_t n=0;n<main.node_slots();++n){const auto& actual=main.node_at(n);if(!actual.active)continue;const auto source_node=unsigned(actual.source_node);auto& target=out.node[n];A388(actual.child_count==literal.node[source_node].degree&&actual.child_count<=t::max_degree);target.degree=unsigned(actual.child_count);bool seen[t::max_degree]{};auto edge=actual.first_child;
  for(unsigned c=0;c<target.degree;++c){A388(edge<main.edge_slots());const auto& link=main.edge_at(edge);A388(link.active&&link.parent==n&&link.child<main.node_slots()&&main.node_at(link.child).active);const auto child_source=main.node_at(link.child).source_node;unsigned slot{};while(slot<literal.node[source_node].degree&&uint64_t(literal.node[source_node].child[slot])!=child_source)++slot;A388(slot<literal.node[source_node].degree&&!seen[slot]&&source_to_work[child_source]==link.child);seen[slot]=true;target.child[c]=int(link.child);out.node[link.child].parent=int(n);edge=link.next;}
  A388(edge==spr_no_id);
 }
 t::same_topology(literal,out);const auto original=t::score(literal),actual=t::score(out);A388(original.total==actual.total&&original.ua==actual.ua);return out;
}
struct counts {uint64_t cases{},sources{},winners{},no_winner{},ties{},ua_tie_no_winner{},prescribed{},ancestor_only{},source_pruned{},pairs_pruned{},nonreference_ua{};};
void search_case(unsigned which,counts& total){
 const auto literal=which==0?f::comb():which==1?f::polytomy():f::masks();memory_budget temporary{64*t::mib},source{64*t::mib},working{64*t::mib},score{64*t::mib},independent{64*t::mib};
 {graph input{};f::build_source(input,source,temporary,literal);d::assigned(input,literal);if(which!=1){A388(input.nodes[input.root].genome.count);++total.nonreference_ua;}
  {working_tree main{};error e{};A388(main.initialize(input,t::work_options(working,input),e));const auto model=initial_work_model(main,input,literal);const auto before=t::score(model);const auto initial_nodes=main.node_slots(),initial_edges=main.edge_slots();
   auto algorithm=t::algorithm(0,2);algorithm.numeric_source_removal=true;algorithm.source_removal_reuse=true;algorithm.direct_sparse_build=true;algorithm.max_node_site_work=1000000000;
   {wf::scan_index index{score};working_fitch_index_metrics preparation{};A388(index.prepare_sparse_events(main,algorithm,working_fitch_leaf_access::stream,preparation,e));A388(preparation.prepared&&index.baseline_score()==before.total&&index.baseline_ua_score()==before.ua);
    {wf::scan_index::query_lane lane{};A388(index.bind_lane(main,score,lane,e));
     for(unsigned ancestors=0;ancestors<2;++ancestors)for(unsigned src=0;src<model.count;++src)if(f::source_valid(model,src)){
      const auto expected=f::oracle(model,src,ancestors!=0);wf::source_search_limits limits{};limits.radius=2;limits.max_pairs=1000000;limits.strict_upper=before.total;limits.include_ancestors=ancestors!=0;
      wf::source_search_result actual{};working_fitch_index_metrics search{};error problem{};A388(lane.search_source(main,src,algorithm,limits,search,actual,problem));
      A388(actual.completed&&!actual.cancelled&&!actual.limit_reached&&actual.found==expected.found&&actual.pairs_considered<=limits.max_pairs);
      ++total.sources;total.source_pruned+=actual.source_pruned;total.pairs_pruned=t::add(total.pairs_pruned,actual.pairs_pruned);
      if(expected.found){A388(actual.src==src&&actual.dst==expected.destination&&actual.total==expected.total);++total.winners;if(expected.ties>1)++total.ties;
       if(ancestors&&!f::oracle(model,src,false).found)++total.ancestor_only;
      }else {++total.no_winner;if(expected.equal_total_different_ua)++total.ua_tie_no_winner;}
      // Prescribed exact queries corroborate ALL eligible pairs against the
      // dense independent oracle, including candidates the best search pruned.
      uint64_t prescribed{};for(unsigned dst=0;dst<model.count;++dst)if(f::allowed(model,src,dst,ancestors!=0)){
       t::model candidate{};A388(t::regraft(model,src,dst,candidate));const auto truth=t::score(candidate);working_fitch_index_metrics measured{};uint64_t value=987654321,ua=987654322;error pair_error{};
       A388(lane.score_virtual_destination(main,src,dst,algorithm,measured,value,ua,pair_error,{},ancestors!=0));A388(value==truth.total&&ua==truth.ua);++prescribed;++total.prescribed;
      }A388(prescribed==expected.valid&&!main.trial_pending()&&main.node_slots()==initial_nodes&&main.edge_slots()==initial_edges);
     }
     lane.retire_binding();
    }index.release();
   }A388(!score.current());
   const auto after=initial_work_model(main,input,literal);t::same_topology(model,after);const auto truth=t::score(after);A388(truth.total==before.total&&truth.ua==before.ua&&!main.trial_pending());working_fitch_metrics full{};A388(score_working_tree(main,independent,t::algorithm(3),full,e)&&full.score==before.total&&full.ua_score==before.ua&&!independent.current());
  }A388(!working.current()&&!score.current()&&!independent.current());d::assigned(input,literal);
 }A388(!source.current()&&!temporary.current());++total.cases;
}
void unary_refusal(){
 t::phase="Source-best Original unary real-node admission refusal";const auto data=f::unary();memory_budget temporary{64*t::mib},source{64*t::mib},working{64*t::mib};
 {graph input{};f::build_source(input,source,temporary,data);{working_tree main{};error e{};A388(!main.initialize(input,t::work_options(working,input),e)&&e.code!=errc::none&&!main.usable()&&!main.trial_pending());}A388(!working.current());d::assigned(input,data);}
 A388(!source.current()&&!temporary.current());
}
} // namespace
int main(){
 t::phase="Source-best Original independently fixed complete radius2 domains";f::literal_proofs();counts total{};for(unsigned which=0;which<3;++which)search_case(which,total);A388(total.cases==3&&total.sources==56&&total.winners&&total.no_winner&&total.ties&&total.ua_tie_no_winner&&total.ancestor_only&&total.prescribed&&total.nonreference_ua==2);unary_refusal();source_best_regions::run();source_best_whole_domain::run();
 ::printf("Source-best Original complete radius2: cases=%llu per_source=%llu winners=%llu no_winner=%llu tied_best=%llu different_UA_tie_no_winner=%llu ancestor_only=%llu prescribed_pair_TOTAL_UA=%llu nonreference_UA=%llu actual_source_pruned=%llu actual_pairs_pruned=%llu\n",(unsigned long long)total.cases,(unsigned long long)total.sources,(unsigned long long)total.winners,(unsigned long long)total.no_winner,(unsigned long long)total.ties,(unsigned long long)total.ua_tie_no_winner,(unsigned long long)total.ancestor_only,(unsigned long long)total.prescribed,(unsigned long long)total.nonreference_ua,(unsigned long long)total.source_pruned,(unsigned long long)total.pairs_pruned);return 0;
}
