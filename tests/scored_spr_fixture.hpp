#pragma once
#include "fitch_fixture.hpp"
#include <ogi_phylo/scored_spr.hpp>

namespace scored_spr_test {
using namespace fitch_test;
constexpr uint64_t none=__UINT64_MAX__;
// Four distinct named leaves: A,C,A,C. The second topology groups C leaves
// and is independently fixed-UA optimal at one change, versus two initially.
inline bool scored_fixture(graph& g,const load_options& o,error& err,bool good=false,bool zero=false){
  constexpr uint64_t bad_parent[]{none,0,1,1,2,2,3,3};
  constexpr uint64_t good_parent[]{none,0,1,1,3,3,5,5};
  constexpr int32_t bad_states[]{0,0,0,0,0,1,0,1};
  constexpr int32_t good_states[]{0,0,0,0,0,1,1,1};
  const auto* parents=good?good_parent:bad_parent;const auto* states=good?good_states:bad_states;
  uint64_t changes{},children[8]{};for(uint64_t n=1;n<8;++n){++children[parents[n]];changes+=!zero&&states[n]!=states[parents[n]];}
  if(!g.initialize({.nodes=8,.edges=7,.mutations=changes,.alleles=changes,.strings=45,.samples=4,.annotations=1},o,err))return false;
  for(uint64_t i=0;i<45;++i)g.strings[i]=uint8_t("Aref\000idpayload\000annotation0123456789ABCDEFGHIJKLM"[i]);
  g.reference_sequence={0,1};g.reference_id={1,6};g.newick={7,7};g.annotations[0]={14,10};
  uint64_t sample{},at{},clades[8]{};
  for(uint64_t n=0;n<8;++n){auto& node=g.nodes[n];node.source_id=n%2?-17:991;node.label={7,7};node.annotation_count=1;
    if(!children[n]){node.samples_begin=sample;node.sample_count=1;node.compat_sample_present=true;
      node.compat_sample={24+sample*4,4};g.samples[sample++]=node.compat_sample;}
    if(!n)continue;auto& e=g.edges[n-1];e={.source_id=n%2?-99:711,.parent=parents[n],.child=n,.clade=clades[parents[n]]++,
      .mutation_begin=at,.weight=n==1?-0.0f:float(n+1)};
    if(!zero&&states[n]!=states[parents[n]]){e.mutation_count=1;g.mutations[at]={.position=1,.parent=states[parents[n]],
      .reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=states[n];}}
  return finalize_graph(g,o,err);
}
inline bool single_leaf(graph& g,const load_options& o,error& err){
  if(!g.initialize({.nodes=2,.edges=1,.strings=2,.samples=1},o,err))return false;
  g.strings[0]='A';g.strings[1]='x';g.reference_sequence={0,1};g.samples[0]={1,1};
  g.nodes[1].sample_count=1;g.nodes[1].compat_sample_present=true;g.nodes[1].compat_sample={1,1};g.edges[0]={.parent=0,.child=1};
  return finalize_graph(g,o,err);
}
inline uint64_t seed(uint64_t campaign,uint64_t id){uint64_t x=campaign+0x9e3779b97f4a7c15ULL*(id+1);
  x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
inline uint64_t draw(uint64_t& state){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;return state*2685821657736338717ULL;}
// Independent parent-only SPR oracle. No working_tree production operations.
inline bool replay(const graph& source,const scored_spr_job& job){
  if(job.status!=scored_spr_status::scored)return false;
  const auto& move=job.metrics.move;const auto n=source.nodes.size();if(n>32||move.new_parent!=n)return false;
  uint64_t parents[33]{},remap[33]{},degrees[33]{};bool active[33]{};int32_t states[33]{};
  for(uint64_t i=0;i<n;++i){active[i]=true;states[i]=base(source,i,1);parents[i]=i==source.root?none:
    source.edges[source.incoming[source.nodes[i].incoming_begin]].parent;degrees[i]=source.nodes[i].outgoing_count;}
  const auto parent=parents[move.src],dp=parents[move.dst];if(parent!=move.old_parent||dp!=move.old_destination_parent||move.suppressed!=(degrees[parent]==2))return false;
  if(move.suppressed){uint64_t sibling=none;for(uint64_t i=0;i<n;++i)if(parents[i]==parent&&i!=move.src)sibling=i;
    if(sibling!=move.bridge_child)return false;parents[sibling]=parents[parent];active[parent]=false;}
  active[n]=true;states[n]=states[dp];parents[n]=dp;parents[move.src]=parents[move.dst]=n;
  uint64_t live{};for(uint64_t i=0;i<=n;++i)remap[i]=active[i]?live++:none;
  const auto& out=*job.snapshot;if(out.nodes.size()!=live||out.edges.size()!=live-1||out.newick.size||
    !same_text(source,source.reference_sequence,out,out.reference_sequence)||!same_text(source,source.reference_id,out,out.reference_id)||
    out.strings.size()!=source.strings.size()||out.samples.size()!=source.samples.size()||out.annotations.size()!=source.annotations.size())return false;
  for(uint64_t i=0;i<source.strings.size();++i)if(source.strings[i]!=out.strings[i])return false;
  for(uint64_t i=0;i<source.samples.size();++i)if(!same_text(source,source.samples[i],out,out.samples[i]))return false;
  for(uint64_t i=0;i<source.annotations.size();++i)if(!same_text(source,source.annotations[i],out,out.annotations[i]))return false;
  for(uint64_t i=0;i<=n;++i)if(active[i]){const auto runtime=remap[i];const auto& node=out.nodes[runtime];
    if(node.source_id!=int64_t(i)||base(out,runtime,1)!=states[i])return false;
    if(i<n){const auto& old=source.nodes[i];if(node.kind!=old.kind||node.sample_count!=old.sample_count||
        node.annotation_count!=old.annotation_count||node.compat_sample_present!=old.compat_sample_present||
        !same_text(source,old.label,out,node.label)||!same_text(source,old.compat_sample,out,node.compat_sample))return false;
      for(uint64_t j=0;j<old.sample_count;++j)if(!same_text(source,source.samples[old.samples_begin+j],out,out.samples[node.samples_begin+j]))return false;
      for(uint64_t j=0;j<old.annotation_count;++j)if(!same_text(source,source.annotations[old.annotations_begin+j],out,out.annotations[node.annotations_begin+j]))return false;
    }else if(node.kind!=node_kind::inner||node.label.size||node.sample_count||node.annotation_count||node.compat_sample_present)return false;
    if(i!=source.root){if(node.incoming_count!=1)return false;const auto& edge=out.edges[out.incoming[node.incoming_begin]];
      if(edge.parent!=remap[parents[i]])return false;uint64_t expected_id{};float weight=1.0f;
      if(i==move.bridge_child)expected_id=source.edges.size();
      else if(i==n)expected_id=source.edges.size()+uint64_t(move.suppressed);
      else if(i==move.dst)expected_id=source.edges.size()+uint64_t(move.suppressed)+1;
      else if(i==move.src)expected_id=source.edges.size()+uint64_t(move.suppressed)+2;
      else{expected_id=source.incoming[source.nodes[i].incoming_begin];weight=source.edges[expected_id].weight;}
      uint32_t expected_bits{},actual_bits{};memcpy(&expected_bits,&weight,4);memcpy(&actual_bits,&edge.weight,4);
      if(edge.source_id!=int64_t(expected_id)||expected_bits!=actual_bits)return false;}
    for(uint64_t j=0;j<node.outgoing_count;++j)if(out.edges[out.outgoing[node.outgoing_begin+j]].clade!=j)return false;
    if(i<n&&source.nodes[i].kind==node_kind::leaf){if(node.kind!=node_kind::leaf||!same_text(source,source.nodes[i].compat_sample,out,node.compat_sample))return false;}}
  return true;
}
struct output_record {
  memory_budget work_memory{uint64_t{16}<<20},output_memory{uint64_t{16}<<20};
  graph snapshot{},output{};
  scored_spr_proposal proposals[64]{};
};
inline scored_spr_job job(output_record& record,const graph& source,uint64_t id,const scored_spr_pair* pairs=nullptr,size_t count=0,
                          storage_backend pool=storage_backend::chain,genome_mode mode=genome_mode::shared,bool collisions=false){
  return {.id=id,.incumbent=&source,.snapshot=&record.snapshot,.output=&record.output,
    .options={.snapshot={.memory=&record.work_memory,.storage=pool,.genomes=mode,.force_hash_collisions=collisions},
      .output={.memory=&record.output_memory,.storage=pool,.genomes=mode,.force_hash_collisions=collisions},
      .seed=seed(1979,id),.prescribed=pairs,.prescribed_count=count},.proposals=record.proposals,.proposal_capacity=64};
}
inline bool exact_output(const graph& source,const scored_spr_job& job,error& err){
  uint64_t score{},ua{};return replay(source,job)&&exact(*job.snapshot,*job.output,score,ua,err)&&
    job.metrics.reassignment.score==score&&job.metrics.validation.score==score&&job.metrics.validation.ua_score==ua;
}
} // namespace scored_spr_test
