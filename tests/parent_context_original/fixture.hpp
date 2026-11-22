#pragma once
#include "../propagated_response_original/chart_expectations.hpp"
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/native_context_witness.hpp>
#include <ogi_phylo/native_enrichment_feedback.hpp>
namespace parent_context_original {
using namespace propagated_response_original;
inline constexpr uint64_t none=UINT64_MAX;
enum child_variant : unsigned {xa_variant=1,xs_variant=2,xc_variant=4,xb_variant=8};
struct coupling_input {
 fixture f{};uint64_t xa{none},xs{none},xc{none},xb{none},joint{none};
 uint64_t parent{2},grandparent{1},other{none},bad{none};
};
inline coupling_input coupling(unsigned variants=7,bool joint=false,bool other=false,bool bad=false){
 PR_CHECK(variants&&!(variants&~15u));coupling_input out{};
 auto& f=out.f;f={"child-parent-sibling-coupling","C",9};add(f,0,1,0);add(f,1,2,0);add(f,1,8,1);add(f,2,7,1);
 const char* names[]{"a","b","c","d","e","f"};
 for(size_t k=0;k<6;++k){f.names[3+k]=names[k];f.states[3+k]=(k==0||k==1||k==4)?"A":"C";}
 size_t cc{},aa{};
 if((variants&(xa_variant|xb_variant))||joint){cc=f.node_count++;add(f,cc,5,0);add(f,cc,6,1);}
 if((variants&(xc_variant|xb_variant))||joint){aa=f.node_count++;add(f,aa,3,0);add(f,aa,4,1);}
 if(variants&xa_variant){out.xa=f.node_count++;add(f,2,out.xa,0);add(f,out.xa,cc,0);add(f,out.xa,3,1);add(f,out.xa,4,2);}
 if(variants&xs_variant){out.xs=f.node_count++;add(f,2,out.xs,0);for(size_t k=0;k<4;++k)add(f,out.xs,3+k,k);}
 if(variants&xc_variant){out.xc=f.node_count++;add(f,2,out.xc,0);add(f,out.xc,aa,0);add(f,out.xc,5,1);add(f,out.xc,6,2);}
 if(variants&xb_variant){out.xb=f.node_count++;add(f,2,out.xb,0);add(f,out.xb,aa,0);add(f,out.xb,cc,1);}
 if(joint){const auto aaa=f.node_count++;out.joint=f.node_count++;add(f,aaa,aa,0);add(f,aaa,7,1);add(f,out.joint,aaa,0);add(f,out.joint,cc,1);add(f,1,out.joint,0);}
 size_t upper=0;
 if(other){const auto first=f.node_count;for(size_t k=0;k<4;++k){const auto n=f.node_count++;const char* labels[]{"h0","h1","h2","h3"};f.names[n]=labels[k];f.states[n]="C";}
  out.other=f.node_count++;for(size_t k=0;k<4;++k)add(f,out.other,first+k,k);
  upper=f.node_count++;f.edges[0].child=uint8_t(upper);add(f,upper,1,0);add(f,upper,out.other,1);}
 if(bad){out.bad=f.node_count++;const auto tail=f.node_count++,alternate=f.node_count++;
  const size_t leaves[]{3,5,7,8};for(size_t k=0;k<4;++k)add(f,out.bad,leaves[k],k);
  add(f,tail,4,0);add(f,tail,6,1);add(f,alternate,out.bad,0);add(f,alternate,tail,1);add(f,upper,alternate,0);}
 PR_CHECK(f.node_count<=32&&f.edge_count<=64);return out;
}
inline coupling_input weighted_coupling(unsigned variants,bool joint=false){
 auto out=coupling(variants,joint);out.f.reference="CAC";
 for(size_t n=0;n<out.f.node_count;++n)if(out.f.leaf(n))out.f.states[n]=out.f.states[n][0]=='A'?"AAA":"CAC";
 return out;
}
inline uint64_t name_bit(const graph& g,text_ref name){
 const char* names[]{"a","b","c","d","e","f","h0","h1","h2","h3"};
 for(size_t k=0;k<10;++k)if(g.text_equal(name,{reinterpret_cast<const uint8_t*>(names[k]),strlen(names[k])}))return uint64_t{1}<<k;
 PR_CHECK(false);return 0;
}
inline uint64_t graph_taxa(const graph& g,uint64_t root){
 PR_CHECK(g.nodes.size()<=64&&root<g.nodes.size());uint64_t taxa[64]{};
 for(uint64_t k=g.topological.size();k;--k){const auto n=g.topological[k-1];
  if(g.nodes[n].kind==node_kind::leaf)taxa[n]=name_bit(g,g.nodes[n].compat_sample);
  else for(uint64_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==n)taxa[n]|=taxa[g.edges[e].child];}
 return taxa[root];
}
inline uint64_t node_for_taxa(const graph& g,uint64_t wanted){uint64_t result=none;
 for(uint64_t n=0;n<g.nodes.size();++n)if(n!=g.root&&g.nodes[n].kind==node_kind::inner&&graph_taxa(g,n)==wanted){PR_CHECK(result==none);result=n;}
 PR_CHECK(result!=none);return result;
}
struct checked_witness {
 coupling_input input;memory_budget raw_memory{64*mib};graph raw;memory_budget memory{64*mib};graph value;
 memory_budget query{64*mib},shared_memory{64*mib},scratch{64*mib};native_context_witness shared;error err{};
 explicit checked_witness(bool other=false):input(coupling(1,false,other)){
  build_fixture(input.f,raw_memory,raw,err);tree_fitch fit;require(fit.initialize(raw,options(query),err),err);fitch_metrics m{};
  require(fit.reassign(value,options(memory),{},m,err),err);require(fit.verify(value,options(query),{},err),err);
  PR_CHECK(m.score==2&&m.ua_score==0);native_chart_test::exact_leaf_observations(input.f,value,err);
  native_context_witness_report r{};require(shared.initialize(value,shared_memory,scratch,{},r,err),err);PR_CHECK(!query.current()&&!scratch.current());
 }
};
inline native_enrichment_response_limits response_limits(){native_enrichment_response_limits p{};p.enabled=true;return p;}
inline native_enrichment_checkpoint_policy checkpoint_policy(){native_enrichment_checkpoint_policy p{};p.response=response_limits();p.chart=chart_limits();
 p.source_snapshot_bytes=64*mib;p.chart_bytes=128*mib;p.role_bytes=64*mib;p.retained_bytes=64*mib;p.aggregate_bytes=1024*mib;p.max_session_calls=8;p.session_max_work=4000000000ULL;p.max_work=2000000000ULL;return p;}
} // namespace parent_context_original
