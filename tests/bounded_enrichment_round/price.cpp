#include "oracle.hpp"
#include <ogi_phylo/native_grammar_price.hpp>
namespace {
using namespace bounded_round_original;
size_t bucket(uint64_t n){NC_CHECK(n);size_t b{};while(n>>=1)++b;return b;}
struct structural_truth {
  uint64_t groups{},alternative_groups{},alternative_edges{},max_alternatives{},max_groups{},max_outgoing{},leaves{};
  uint64_t direct[max_nodes]{},derivations[max_nodes]{},node_groups[max_nodes]{},outgoing[max_nodes]{},group_hist[64]{};
};
struct direct_enumerator {
  const fixture& f;size_t node;uint64_t masks[max_trees]{};size_t count{},groups{},keys[max_edges]{},choice[max_edges]{};
  void visit(size_t group,uint64_t mask){if(group==groups){NC_CHECK(count<max_trees);masks[count++]=mask;return;}for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==node&&f.edges[e].clade==keys[group])visit(group+1,mask|(uint64_t{1}<<e));}
  uint64_t run(){for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==node){size_t at{};for(;at<groups&&keys[at]!=f.edges[e].clade;++at){}if(at==groups)keys[groups++]=f.edges[e].clade;}visit(0,0);return count;}
};
structural_truth enumerate_structure(const fixture& f){
  structural_truth out{};const auto whole=exhaustive(f);
  for(size_t n=0;n<f.node_count;++n){out.leaves+=f.leaf(n);out.direct[n]=direct_enumerator{f,n}.run();
    uint64_t reached[max_trees]{};size_t reached_count{};
    for(size_t t=0;t<whole.count;++t)if(has(whole.trees[t].nodes,n)){uint64_t edges{},nodes{};project_subtree(f,whole.trees[t],n,edges,nodes);bool duplicate=false;for(size_t k=0;k<reached_count;++k)duplicate|=reached[k]==edges;if(!duplicate)reached[reached_count++]=edges;}
    NC_CHECK(reached_count);out.derivations[n]=reached_count;
    for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==n){++out.outgoing[n];bool first=true;for(size_t p=0;p<e;++p)if(f.edges[p].parent==n&&f.edges[p].clade==f.edges[e].clade)first=false;if(!first)continue;
      uint64_t alternatives{};for(size_t p=e;p<f.edge_count;++p)alternatives+=f.edges[p].parent==n&&f.edges[p].clade==f.edges[e].clade;
      ++out.groups;++out.node_groups[n];++out.group_hist[bucket(alternatives)];out.alternative_groups+=alternatives>1;out.alternative_edges+=alternatives-1;if(alternatives>out.max_alternatives)out.max_alternatives=alternatives;}
    if(out.node_groups[n]>out.max_groups)out.max_groups=out.node_groups[n];if(out.outgoing[n]>out.max_outgoing)out.max_outgoing=out.outgoing[n];
  }return out;
}
void count_is(native_grammar_price_count actual,uint64_t exact,uint64_t cap){NC_CHECK(actual.value==(exact>cap?cap:exact)&&actual.capped==(exact>cap));}
void compare(const fixture& f,const structural_truth& truth,uint64_t cap,const native_grammar_price_report& r){
  NC_CHECK(r.completed&&r.attempted&&r.stop==native_grammar_price_stop::none&&!r.cancelled);
  NC_CHECK(r.nodes==f.node_count&&r.edges==f.edge_count&&r.leaves==truth.leaves&&r.child_groups==truth.groups);
  NC_CHECK(r.alternative_groups==truth.alternative_groups&&r.alternative_edges==truth.alternative_edges&&r.max_group_alternatives==truth.max_alternatives);
  NC_CHECK(r.max_node_child_groups==truth.max_groups&&r.max_node_outgoing==truth.max_outgoing);
  uint64_t direct_sum{},derivation_sum{},direct_capped{},derivation_capped{},direct_hist[64]{};
  for(size_t n=0;n<f.node_count;++n){direct_sum+=truth.direct[n];derivation_sum+=truth.derivations[n];direct_capped+=truth.direct[n]>cap;derivation_capped+=truth.derivations[n]>cap;if(truth.direct[n]<=cap)++direct_hist[bucket(truth.direct[n])];}
  count_is(r.direct_combinations_sum,direct_sum,cap);count_is(r.derivations_sum,derivation_sum,cap);count_is(r.root_derivations,truth.derivations[0],cap);
  NC_CHECK(r.direct_nodes_capped==direct_capped&&r.derivation_nodes_capped==derivation_capped);
  for(size_t b=0;b<64;++b)NC_CHECK(r.group_alternatives_histogram[b]==truth.group_hist[b]&&r.direct_combinations_histogram[b]==direct_hist[b]);
  const auto precedes=[&](size_t a,size_t b){const bool ac=truth.direct[a]>cap,bc=truth.direct[b]>cap;if(ac!=bc)return ac;
    const auto av=ac?cap:truth.direct[a],bv=bc?cap:truth.direct[b];if(av!=bv)return av>bv;if(truth.node_groups[a]!=truth.node_groups[b])return truth.node_groups[a]>truth.node_groups[b];if(truth.outgoing[a]!=truth.outgoing[b])return truth.outgoing[a]>truth.outgoing[b];return a<b;};
  const size_t expected_heavy=f.node_count<native_grammar_price_heavy_capacity?f.node_count:native_grammar_price_heavy_capacity;NC_CHECK(r.heavy_count==expected_heavy);
  for(size_t rank=0;rank<expected_heavy;++rank){size_t found=f.node_count;for(size_t n=0;n<f.node_count;++n){size_t before{};for(size_t k=0;k<f.node_count;++k)before+=precedes(k,n);if(before==rank){NC_CHECK(found==f.node_count);found=n;}}NC_CHECK(found<f.node_count);const auto& heavy=r.heavy[rank];NC_CHECK(heavy.source_node==found&&heavy.child_groups==truth.node_groups[found]&&heavy.outgoing_edges==truth.outgoing[found]);count_is(heavy.direct_combinations,truth.direct[found],cap);count_is(heavy.derivations,truth.derivations[found],cap);}
  NC_CHECK(!r.frontier_width_prediction_available&&!r.whole_peak_prediction_available&&!r.score_bound_available);
}
void exact_and_caps(){stage="independent-price-edge-derivations";fixture cases[]{cross_pattern(),nested_shared(),recombination(),weighted_reference_classes(),unary()};
  for(const auto& f:cases){const auto truth=enumerate_structure(f);error err{};memory_budget source_memory{32*mib},query{32*mib};graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);buffer<uint8_t> retained{query};require(retained.resize(127,err),err);retained[0]=73;const auto entry=query.current();
    const uint64_t caps[]{1,2,4,1000};for(uint64_t cap:caps){native_grammar_price_limits limits{};limits.multiplicity_cap=cap;native_grammar_price_report r{};require(price_native_grammar(source,query,limits,r,err),err);compare(f,truth,cap,r);NC_CHECK(r.work&&r.work<=limits.max_work&&r.query_entry_bytes==entry&&r.query_exit_bytes==entry&&query.current()==entry&&retained[0]==73);NC_CHECK(r.source_provider_current_bytes==source_memory.current()&&r.source_provider_peak_bytes==source_memory.peak()&&r.scratch_owned_bytes>0&&fingerprint(source)==before);}
  }
}
void multiplicity_and_observation_independence(){stage="formal-multiplicity-not-topology-and-exact-cap";error err{};memory_budget source_memory{32*mib},query{32*mib};graph source;parallel_chain(5,2,source_memory,source,err);
  for(uint64_t cap=31;cap<=32;++cap){native_grammar_price_limits p{};p.multiplicity_cap=cap;native_grammar_price_report r{};require(price_native_grammar(source,query,p,r,err),err);count_is(r.root_derivations,32,cap);count_is(r.direct_combinations_sum,21,cap);count_is(r.derivations_sum,125,cap);NC_CHECK(r.derivation_nodes_capped==(cap==31)&&r.direct_nodes_capped==0&&r.child_groups==15&&r.alternative_edges==5&&r.group_alternatives_histogram[1]==5&&r.group_alternatives_histogram[0]==10&&r.direct_combinations_histogram[0]==11&&r.direct_combinations_histogram[1]==5&&!query.current());}
  stage="checked-multiplicity-beyond-uint64";memory_budget large_memory{32*mib};graph large;parallel_chain(65,2,large_memory,large,err);native_grammar_price_limits p{};p.multiplicity_cap=UINT64_MAX-1;native_grammar_price_report r{};require(price_native_grammar(large,query,p,r,err),err);NC_CHECK(r.root_derivations.value==UINT64_MAX-1&&r.root_derivations.capped&&r.derivation_nodes_capped==4&&r.direct_nodes_capped==0&&r.derivations_sum.capped&&r.derivations_sum.value==UINT64_MAX-1);count_is(r.direct_combinations_sum,261,p.multiplicity_cap);NC_CHECK(!query.current());
  stage="structural-work-independent-of-invariant-column-count";memory_budget long_memory{32*mib};graph longer;parallel_chain(5,2,long_memory,longer,err,65536);native_grammar_price_report short_r{},long_r{};p={};require(price_native_grammar(source,query,p,short_r,err),err);require(price_native_grammar(longer,query,p,long_r,err),err);NC_CHECK(short_r.work==long_r.work&&short_r.scratch_payload_bytes==long_r.scratch_payload_bytes&&short_r.scratch_owned_bytes==long_r.scratch_owned_bytes&&short_r.root_derivations.value==long_r.root_derivations.value&&!query.current());
}
void refusals(){stage="structural-price-preflight-and-admitted-refusals";const auto f=nested_shared();error err{};memory_budget source_memory{32*mib},query{32*mib};graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);native_grammar_price_report marker{};marker.work=739;marker.group_alternatives_histogram[7]=31;const auto saved=marker;
  native_grammar_price_limits p{};p.max_work=0;NC_CHECK(!price_native_grammar(source,query,p,marker,err)&&memcmp(&marker,&saved,sizeof marker)==0&&!query.current());p={};p.multiplicity_cap=UINT64_MAX;NC_CHECK(!price_native_grammar(source,query,p,marker,err)&&memcmp(&marker,&saved,sizeof marker)==0);p={};NC_CHECK(!price_native_grammar(source,source_memory,p,marker,err)&&memcmp(&marker,&saved,sizeof marker)==0);
  native_grammar_price_report r{};p.max_nodes=source.nodes.size()-1;NC_CHECK(!price_native_grammar(source,query,p,r,err)&&r.attempted&&!r.completed&&r.stop==native_grammar_price_stop::source_limit&&!query.current());p={};p.max_work=1;NC_CHECK(!price_native_grammar(source,query,p,r,err)&&r.attempted&&!r.completed&&r.stop==native_grammar_price_stop::work_limit&&r.work<=1&&!query.current());
  p={};memory_budget tiny{1};NC_CHECK(!price_native_grammar(source,tiny,p,r,err)&&r.attempted&&!r.completed&&r.stop==native_grammar_price_stop::memory_limit&&!tiny.current());ogi::stop_source stop;NC_CHECK(stop.request_stop());NC_CHECK(!price_native_grammar(source,query,p,r,err,stop.get_token())&&r.attempted&&!r.completed&&r.cancelled&&r.stop==native_grammar_price_stop::cancelled&&!query.current());
  stage="structural-price-invalid-adjacency-and-topology";const auto child=source.edges[0].child;source.edges[0].child=source.nodes.size();NC_CHECK(!price_native_grammar(source,query,p,r,err)&&!r.completed&&r.stop==native_grammar_price_stop::invalid&&!query.current());source.edges[0].child=child;
  NC_CHECK(source.topological.size()>1);const auto order=source.topological[1];source.topological[1]=source.topological[0];NC_CHECK(!price_native_grammar(source,query,p,r,err)&&!r.completed&&r.stop==native_grammar_price_stop::invalid&&!query.current());source.topological[1]=order;NC_CHECK(fingerprint(source)==before);
}
}
int main(){exact_and_caps();multiplicity_and_observation_independence();refusals();puts("bounded round independent structural price passed");return 0;}
