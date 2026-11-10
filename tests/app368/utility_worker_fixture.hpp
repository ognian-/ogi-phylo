#pragma once
#include "utility_fixture.hpp"

namespace utility368 {
// Separate worker-only world, derived from the permitted frozen App351
// original test_rs_chart_parallel.cpp at f768edb. No runtime result is an
// oracle input. The three-site value/lifetime fixture remains unchanged.
struct worker_data {
 static constexpr unsigned leaves=12,sites=24;
 uint8_t reference[sites]{},mask[leaves][sites]{};
 static constexpr const char* identity="utility368-worker/8-state-pairs/24-sites/v1";
 worker_data(){
  constexpr unsigned pairs[8][2]{{0,1},{0,2},{0,3},{1,0},{1,2},{1,3},{2,0},{2,1}};
  for(unsigned pair=0;pair<8;++pair){
   const auto a=pairs[pair][0],z=pairs[pair][1];
   for(unsigned column=0;column<3;++column){
    const auto site=3*pair+column;reference[site]=uint8_t(a);
    for(unsigned leaf=0;leaf<leaves;++leaf){
     const auto state=column<2?(leaf%3<2?z:a):(leaf%3?z:a);
     mask[leaf][site]=uint8_t(1u<<state);
    }
   }
  }
 }
};
struct worker_objective {uint64_t total{},ua{},closed[worker_data::sites]{};};
inline worker_objective worker_score(const b::tree& t,const worker_data& input){
 worker_objective result{};
 // Reuse the unchanged independently authored four-state recurrence on each
 // literal three-column block, then sum whole TOTAL and fixed-reference UA.
 for(unsigned pair=0;pair<8;++pair){
  c::data triple{};
  for(unsigned column=0;column<3;++column){
   const auto site=3*pair+column;triple.reference[column]=input.reference[site];
   for(unsigned leaf=0;leaf<worker_data::leaves;++leaf)triple.masks[leaf][column]=input.mask[leaf][site];
  }
  const auto value=c::oracle(t,triple);result.total+=value.total;result.ua+=value.ua;
  for(unsigned column=0;column<3;++column){
   uint64_t closed=none;
   for(unsigned state=0;state<4;++state){const auto value0=value.root[column][state]+uint64_t(state!=triple.reference[column]);if(value0<closed)closed=value0;}
   result.closed[3*pair+column]=closed;
  }
 }
 return result;
}
struct worker_truth {b::tree best{};uint64_t total{none},ua{},lower{},rank{};};
inline worker_truth worker_oracle(const worker_data& input){
 worker_truth result{};uint64_t columns[worker_data::sites]{};for(auto& value:columns)value=none;
 for(unsigned rank=0;rank<cardinality(false);++rank){
  const auto tree=literal(false,rank);const auto value=worker_score(tree,input);
  if(value.total<result.total){result.best=tree;result.total=value.total;result.ua=value.ua;result.rank=rank;}
  for(unsigned site=0;site<worker_data::sites;++site)if(value.closed[site]<columns[site])columns[site]=value.closed[site];
 }
 for(auto value:columns){U368(value==4);result.lower+=value;}
 const auto identity=worker_score(literal(false,0),input);
 U368(identity.total==112&&identity.ua==16&&result.total==104&&result.ua==8&&result.rank==15&&result.lower==96&&result.lower<identity.total);
 return result;
}
inline bool worker_graph(graph& g,memory_budget& memory,const b::tree& t,const worker_data& d,error& e){
 uint64_t strings=worker_data::sites+strlen(d.identity),alleles{};char names[worker_data::leaves][32]{};
 for(unsigned leaf=0;leaf<worker_data::leaves;++leaf){b::name(leaf,names[leaf]);strings+=strlen(names[leaf]);for(unsigned site=0;site<worker_data::sites;++site)alleles+=b::population(d.mask[leaf][site]);}
 if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=worker_data::leaves*worker_data::sites,.alleles=alleles,.strings=strings,.samples=worker_data::leaves},output(memory),e))return false;
 for(unsigned site=0;site<worker_data::sites;++site)g.strings[site]=uint8_t("ACGT"[d.reference[site]]);
 g.reference_sequence={0,worker_data::sites};uint64_t text=worker_data::sites;g.reference_id={text,strlen(d.identity)};
 for(size_t i=0;i<strlen(d.identity);++i)g.strings[text++]=uint8_t(d.identity[i]);
 for(unsigned leaf=0;leaf<worker_data::leaves;++leaf){g.samples[leaf]={text,strlen(names[leaf])};for(size_t i=0;i<strlen(names[leaf]);++i)g.strings[text++]=uint8_t(names[leaf][i]);auto& node=g.nodes[leaf+1];node.samples_begin=leaf;node.sample_count=1;node.compat_sample_present=true;node.compat_sample=g.samples[leaf];}
 uint64_t edges{},mutations{},values{};
 const auto edge=[&](uint64_t parent,int child,unsigned side){
  auto& row=g.edges[edges];row={.source_id=int64_t(368100+17*edges),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutations,.weight=1};++edges;
  const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
  for(unsigned site=0;site<worker_data::sites;++site){const auto mask=d.mask[unsigned(leaf)][site];g.mutations[mutations++]={.position=int32_t(site+1),.parent=int32_t(d.reference[site]),.reference=int32_t(d.reference[site]),.has_reference=true,.alleles_begin=values,.allele_count=b::population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[values++]=int32_t(state);++row.mutation_count;}
 };
 edge(0,t.root,0);for(unsigned node=t.leaves;node<t.count;++node){edge(node+1,t.nodes[node].left,0);edge(node+1,t.nodes[node].right,1);}
 U368(edges==t.count&&mutations==worker_data::leaves*worker_data::sites&&values==alleles&&text==strings);
 return finalize_graph(g,output(memory),e);
}
inline void worker_initialize(rs_fold& f,memory_budget& memory,const b::tree& t,const worker_data& input){
 memory_budget raw{cap};error e{};graph g{};rs_fold_metrics r{};
 U368(worker_graph(g,raw,t,input,e)&&f.initialize(g,output(memory),rs_normalization::input_order_left_comb,{work},r,e)&&r.prepared);
}
inline void worker_observations(const rs_fold& f,const worker_data& d){
 U368(f.observations().leaf_count()==worker_data::leaves&&f.observations().site_count()==worker_data::sites);
 const auto identity=f.observations().reference_identity();U368(identity.size==strlen(d.identity)&&!memcmp(identity.data,d.identity,identity.size));
 unsigned representatives[worker_data::sites]{},weights[worker_data::sites]{},mapping[worker_data::sites]{},classes{};error e{};
 for(unsigned site=0;site<worker_data::sites;++site){unsigned group{};for(;group<classes;++group){bool equal=d.reference[site]==d.reference[representatives[group]];for(unsigned leaf=0;leaf<worker_data::leaves;++leaf)equal=equal&&d.mask[leaf][site]==d.mask[leaf][representatives[group]];if(equal)break;}if(group==classes)representatives[classes++]=site;++weights[group];mapping[site]=group;}
 U368(classes==16&&f.observations().class_count()==classes);
 for(unsigned leaf=0;leaf<worker_data::leaves;++leaf){char text[32]{};b::name(leaf,text);const auto name=f.name(leaf);U368(name.size==strlen(text)&&!memcmp(name.data,text,name.size));for(unsigned site=0;site<worker_data::sites;++site){uint8_t mask{};U368(f.mask(leaf,site+1,mask,e)&&mask==d.mask[leaf][site]);}}
 for(unsigned group=0;group<classes;++group){const auto* info=f.observations().class_info(group);U368(info&&info->representative_site==representatives[group]+1&&info->weight==weights[group]&&info->reference==d.reference[representatives[group]]);}
 for(unsigned site=0;site<worker_data::sites;++site)U368(f.observations().site_class(site+1)==mapping[site]);
}
inline void worker_verify(const rs_fold& f,const b::tree& t,const worker_data& input){
 U368(f.usable()&&f.node_count()==t.count);b::topology(f,f.root(),t,t.root);worker_observations(f,input);
 const auto truth=worker_score(t,input);memory_budget q{cap};rs_score_metrics r{};error e{};
 U368(f.score({work},r,e,&q)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua);drained(q);
}
inline rs_part_family_limits worker_family(){auto limits=family();limits.kernel.tile_classes=4;return limits;}
template<class Builder> inline void worker_initialize(Builder& builder,const rs_fold& carrier,const rs_fold& donor,memory_budget& domain,memory_budget& query){
 const rs_fold* donors[]{&donor};error e{};
 if constexpr(ogi::is_same_v<Builder,rs_chart_builder>){rs_chart_builder_update_metrics r{};U368(builder.initialize(carrier,donors,1,{3,3},domain,query,worker_family(),r,e));accounting(r);}else{rs_conditional_port_spec ports[4]{};plan(carrier,ports);rs_conditional_chart_update_metrics r{};U368(builder.initialize(carrier,donors,1,ports,4,{3,3},domain,query,worker_family(),r,e));accounting(r.update);}
 drained(query);
}
template<class Builder,class Session> inline void worker_begin(const Builder& builder,Session& session,session_budgets& own,const worker_truth& truth){
 error e{};auto limits=search_limits();limits.family=worker_family();
 if constexpr(ogi::is_same_v<Builder,rs_chart_builder>){rs_chart_builder_search_metrics r{};U368(builder.begin_search(session,output(own.primary),own.alternate,own.domain,own.query,limits,r,e)&&r.completed&&r.session.search.initial.bounds.derivations==16);}else{rs_conditional_chart_search_metrics r{};U368(builder.begin_search(session,output(own.primary),own.alternate,own.domain,own.query,limits,r,e)&&r.completed&&r.session.active_words_available&&r.session.active_words==16);}
 const auto initial=inspect(session);U368(initial.phase==rs_chart_session_phase::paused&&!initial.search.completed&&initial.search.lower_bound_available&&initial.search.lower_bound==truth.lower&&initial.search.upper_bound==112&&initial.search.verification.ua_score==16);accounting(initial);
}
} // namespace utility368
