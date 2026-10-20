#pragma once

// Tiny independent models and explicit-record comparisons shared by native
// resident-science tests and the bounded campaign driver. No timing, padding,
// pointer identity, allocator handle or fingerprint is scientific equality.
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/larch3.hpp>

namespace larch3_test {
using namespace ogi_phylo;
constexpr uint64_t roots[4]{1, 2, 3, 1}; // Repeated all-eight-leaf root is deliberate.
constexpr uint64_t sample_seed=1979, sample_id=12, search_seed=2718;

inline larch3::workspace_options options(storage_backend backing,uint32_t workers) {
  larch3::workspace_options o{};o.storage=backing;o.workers=workers;
  o.max_nodes=1024;o.max_edges=4096;o.aggregate_bytes=uint64_t{512}<<20;
  o.controller_bytes=uint64_t{64}<<20;o.seed_bytes=uint64_t{8}<<20;
  o.working_bytes=uint64_t{8}<<20;o.score_bytes=uint64_t{8}<<20;
  o.merge_bytes=uint64_t{32}<<20;o.output_bytes=uint64_t{32}<<20;
  o.max_search_nodes=64;o.max_search_leaves=8;o.attempts=1000;o.tile_sites=2;
  return o;
}
inline anchored_retained_session_options session_options(memory_budget& control,
    const larch3::workspace_options& o,uint64_t generation=1) {
  anchored_retained_session_options out{};
  out.graphs={.memory=&control,.storage=o.storage,.workers=o.workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges};
  out.algorithm.tile_sites=o.tile_sites;out.algorithm.max_active_sites=o.max_active_sites;
  out.algorithm.max_node_site_work=o.max_node_site_work;
  out.batch={.memory=&control,.workers=o.workers,.aggregate_owned_bytes=o.aggregate_bytes,.cancellation=o.cancellation};
  out.roots=roots;out.root_count=4;out.width=4;out.waves=2;out.generation=generation;
  out.operation={.trials=4,.seed=search_seed,.attempts=o.attempts};
  out.max_nodes=o.max_search_nodes;out.max_leaves=o.max_search_leaves;
  out.seed_bytes=o.seed_bytes;out.working_bytes=o.working_bytes;out.score_bytes=o.score_bytes;
  out.merge_bytes=o.merge_bytes;out.publication_stride=1;return out;
}

// Two alternative balanced eight-leaf trees share their terminal nodes. The
// UA's one clade chooses a root; every chosen tree has unique primary names,
// no unary internal node, sixteen BFS nodes and fifteen edges. Source IDs are
// deliberately unsuitable as runtime identities.
inline bool fixture(graph& g,const load_options& o,error& err) {
  constexpr uint64_t parent[30]{0,0, 1,1,2,2,3,3,4,4,5,5,6,6,7,7,
    8,8,9,9,10,10,11,11,12,12,13,13,14,14};
  constexpr uint64_t child[30]{1,8, 2,3,4,5,6,7,15,16,17,18,19,20,21,22,
    9,10,11,12,13,14,15,17,16,18,19,21,20,22};
  int32_t states[23][3]{};
  for(unsigned n=1;n<15;++n){states[n][0]=2;states[n][1]=1;states[n][2]=3;}
  for(unsigned i=0;i<8;++i){states[15+i][0]=int32_t(i%2);states[15+i][1]=1;states[15+i][2]=int32_t((i/2)%2);}
  uint64_t changes{};
  for(unsigned e=0;e<30;++e)for(unsigned p=0;p<3;++p)changes+=states[parent[e]][p]!=states[child[e]][p];
  if(!g.initialize({.nodes=23,.edges=30,.mutations=changes,.alleles=changes,
      .strings=128,.samples=8,.annotations=23},o,err))return false;
  for(uint64_t i=0;i<128;++i)g.strings[i]=uint8_t((i*37)%251);
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  g.strings[3]='r';g.strings[4]=0;g.strings[5]='e';g.strings[6]='f';g.reference_id={3,4};
  for(unsigned n=0;n<23;++n){g.strings[16+n*2]='n';g.strings[17+n*2]=uint8_t('A'+n);
    auto& out=g.nodes[n];out.source_id=n%2?-17:991;out.label={16+n*2,2};
    out.annotations_begin=n;out.annotation_count=1;g.annotations[n]={100,5};
    if(n>=15){const auto i=n-15;g.strings[64+i*2]='L';g.strings[65+i*2]=uint8_t('0'+i);
      g.samples[i]={64+i*2,2};out.samples_begin=i;out.sample_count=1;
      out.compat_sample_present=true;out.compat_sample=g.samples[i];}}
  g.newick={110,4};uint64_t at{};
  for(unsigned e=0;e<30;++e){auto& out=g.edges[e];
    out={.source_id=e%2?-99:711,.parent=parent[e],.child=child[e],
      .clade=e<2?uint64_t{0}:uint64_t(e%2),.mutation_begin=at,.weight=e?-float(e+1):-0.0f};
    for(unsigned p=0;p<3;++p)if(states[parent[e]][p]!=states[child[e]][p]){
      g.mutations[at]={.position=int32_t(p+1),.parent=states[parent[e]][p],.reference=0,
        .has_reference=true,.alleles_begin=at,.allele_count=1,.chromosome={120,3}};
      g.alleles[at++]=states[child[e]][p];++out.mutation_count;}}
  return at==changes&&finalize_graph(g,o,err);
}

inline bool same_text(const graph& a,text_ref x,const graph& b,text_ref y) {
  if(x.size!=y.size)return false;
  for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;
  return true;
}
inline bool same_genome(const graph& a,uint64_t x,const graph& b,uint64_t y) {
  auto ac=a.genome_storage.begin(a.nodes[x].genome),bc=b.genome_storage.begin(b.nodes[y].genome);
  for(;;){genome_entry ae{},be{};const auto ah=a.genome_storage.next(ac,ae),bh=b.genome_storage.next(bc,be);
    if(ah!=bh)return false;if(!ah)return true;if(ae.position!=be.position||ae.base!=be.base)return false;}
}
inline uint32_t float_bits(float value){uint32_t result{};memcpy(&result,&value,sizeof(result));return result;}
inline bool same_node_payload(const graph& a,uint64_t x,const graph& b,uint64_t y,bool source_ids=true) {
  const auto& u=a.nodes[x];const auto& v=b.nodes[y];
  if((source_ids&&u.source_id!=v.source_id)||u.kind!=v.kind||u.compat_sample_present!=v.compat_sample_present||
     u.sample_count!=v.sample_count||u.annotation_count!=v.annotation_count||
     !same_text(a,u.label,b,v.label)||!same_text(a,u.compat_sample,b,v.compat_sample)||!same_genome(a,x,b,y))return false;
  for(uint64_t i=0;i<u.sample_count;++i)if(!same_text(a,a.samples[u.samples_begin+i],b,b.samples[v.samples_begin+i]))return false;
  for(uint64_t i=0;i<u.annotation_count;++i)if(!same_text(a,a.annotations[u.annotations_begin+i],b,b.annotations[v.annotations_begin+i]))return false;
  return true;
}
inline bool same_edge_payload(const graph& a,uint64_t x,const graph& b,uint64_t y,bool source_ids=true) {
  const auto& u=a.edges[x];const auto& v=b.edges[y];
  if((source_ids&&u.source_id!=v.source_id)||u.clade!=v.clade||float_bits(u.weight)!=float_bits(v.weight)||u.mutation_count!=v.mutation_count)return false;
  for(uint64_t i=0;i<u.mutation_count;++i){const auto& m=a.mutations[u.mutation_begin+i];const auto& n=b.mutations[v.mutation_begin+i];
    if(m.position!=n.position||m.parent!=n.parent||m.reference!=n.reference||m.has_reference!=n.has_reference||m.allele_count!=n.allele_count||
       !same_text(a,m.chromosome,b,n.chromosome))return false;
    for(uint64_t k=0;k<m.allele_count;++k)if(a.alleles[m.alleles_begin+k]!=b.alleles[n.alleles_begin+k])return false;}
  return true;
}
inline bool same_graph(const graph& a,const graph& b) {
  if(a.finalized!=b.finalized||a.format!=b.format||a.root!=b.root||a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||
     a.mutations.size()!=b.mutations.size()||a.alleles.size()!=b.alleles.size()||a.samples.size()!=b.samples.size()||
     a.annotations.size()!=b.annotations.size()||!same_text(a,a.reference_sequence,b,b.reference_sequence)||
     !same_text(a,a.reference_id,b,b.reference_id)||!same_text(a,a.newick,b,b.newick))return false;
  for(uint64_t n=0;n<a.nodes.size();++n){if(!same_node_payload(a,n,b,n))return false;
    const auto& u=a.nodes[n];const auto& v=b.nodes[n];
    if(u.outgoing_count!=v.outgoing_count||u.incoming_count!=v.incoming_count||a.topological[n]!=b.topological[n])return false;
    for(uint64_t k=0;k<u.outgoing_count;++k)if(a.outgoing[u.outgoing_begin+k]!=b.outgoing[v.outgoing_begin+k])return false;
    for(uint64_t k=0;k<u.incoming_count;++k)if(a.incoming[u.incoming_begin+k]!=b.incoming[v.incoming_begin+k])return false;}
  for(uint64_t e=0;e<a.edges.size();++e)if(a.edges[e].parent!=b.edges[e].parent||a.edges[e].child!=b.edges[e].child||!same_edge_payload(a,e,b,e))return false;
  return true;
}

inline uint64_t avalanche(uint64_t x){x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
// Literal sampler stream/topology and copied payload oracle, bounded to tiny
// fixtures. Unlike sampler.verify it does not call any sampling implementation.
inline bool independent_sample(const graph& source,const graph& out,uint64_t seed,uint64_t id) {
  if(source.nodes.size()>64||out.nodes.size()>64||out.edges.size()>63)return false;
  uint64_t nodes[64]{},edges[63]{},count=1,edge_count{},state=seed^avalanche(id+0x9e3779b97f4a7c15ULL);
  nodes[0]=source.root;
  for(uint64_t head=0;head<count;++head){const auto& n=source.nodes[nodes[head]];
    for(uint64_t begin=0;begin<n.outgoing_count;){uint64_t end=begin+1;
      while(end<n.outgoing_count&&source.edges[source.outgoing[n.outgoing_begin+end]].clade==source.edges[source.outgoing[n.outgoing_begin+begin]].clade)++end;
      const auto bound=end-begin;uint64_t pick{};
      if(bound>1){uint64_t draw{};do{state+=0x9e3779b97f4a7c15ULL;draw=avalanche(state);}while(draw<(uint64_t(0)-bound)%bound);pick=draw%bound;}
      if(count==64||edge_count==63)return false;
      const auto edge_id=source.outgoing[n.outgoing_begin+begin+pick];edges[edge_count++]=edge_id;nodes[count++]=source.edges[edge_id].child;begin=end;}}
  if(count!=out.nodes.size()||edge_count!=out.edges.size()||out.root!=0||
      !same_text(source,source.reference_sequence,out,out.reference_sequence)||!same_text(source,source.reference_id,out,out.reference_id))return false;
  for(uint64_t n=0;n<count;++n)if(out.nodes[n].source_id!=int64_t(nodes[n])||!same_node_payload(source,nodes[n],out,n,false))return false;
  for(uint64_t e=0;e<edge_count;++e){const auto& a=source.edges[edges[e]];const auto& b=out.edges[e];
    if(b.source_id!=int64_t(edges[e])||out.nodes[b.parent].source_id!=int64_t(a.parent)||out.nodes[b.child].source_id!=int64_t(a.child)||!same_edge_payload(source,edges[e],out,e,false))return false;}
  return true;
}

inline bool same_trial(const retained_spr_trial& a,const retained_spr_trial& b) {
#define L3_SAME(f) if(a.f!=b.f)return false
  L3_SAME(state_before);L3_SAME(state_after);L3_SAME(attempts);L3_SAME(invalid_proposals);
  L3_SAME(incumbent_score);L3_SAME(incumbent_ua_score);L3_SAME(candidate_score);L3_SAME(candidate_ua_score);L3_SAME(accepted);
  L3_SAME(node_slots);L3_SAME(edge_slots);L3_SAME(candidate_nodes);L3_SAME(candidate_edges);L3_SAME(retained_nodes);L3_SAME(retained_edges);
  L3_SAME(query.score);L3_SAME(query.ua_score);
  L3_SAME(move.src);L3_SAME(move.dst);L3_SAME(move.old_parent);L3_SAME(move.old_destination_parent);L3_SAME(move.new_parent);
  L3_SAME(move.bridge_child);L3_SAME(move.suppressed);L3_SAME(move.removed_count);L3_SAME(move.new_count);
#undef L3_SAME
  for(unsigned i=0;i<4;++i)if(a.move.removed_edges[i]!=b.move.removed_edges[i]||a.move.new_edges[i]!=b.move.new_edges[i])return false;
  return true;
}
inline bool same_job(const anchored_retained_session_job_record& a,const anchored_retained_session_job_record& b) {
#define L3_SAME(f) if(a.f!=b.f)return false
  L3_SAME(wave);L3_SAME(id);L3_SAME(trajectory_id);L3_SAME(source_node);L3_SAME(source_parent);L3_SAME(source_edge);L3_SAME(generation);
  L3_SAME(group);L3_SAME(trajectory_wave);L3_SAME(physical_slot);L3_SAME(preorder_begin);L3_SAME(preorder_end);L3_SAME(trial_begin);L3_SAME(trial_capacity);
  L3_SAME(status);L3_SAME(search_status);L3_SAME(publication_status);L3_SAME(publication_phase);L3_SAME(problem.code);L3_SAME(problem.offset);
  L3_SAME(publication_requested);L3_SAME(publication_eligible);L3_SAME(committed);L3_SAME(trial_pending);
  L3_SAME(original_score);L3_SAME(original_ua_score);L3_SAME(prior_score);L3_SAME(prior_ua_score);
  L3_SAME(initial_rng_state);L3_SAME(final_rng_state);L3_SAME(initial_node_slots);L3_SAME(initial_edge_slots);
  L3_SAME(final_score);L3_SAME(final_ua_score);L3_SAME(completed_trials);L3_SAME(accepted);L3_SAME(ties);L3_SAME(worse);L3_SAME(query_count);L3_SAME(exhausted);
  L3_SAME(initial.score);L3_SAME(initial.ua_score);
#undef L3_SAME
  return true;
}
inline bool same_session(const anchored_retained_session& a,const anchored_retained_session& b) {
  size_t ac{},bc{};const auto* aj=a.job_journal(ac);const auto* bj=b.job_journal(bc);if(ac!=bc)return false;
  for(size_t i=0;i<ac;++i)if(!same_job(aj[i],bj[i]))return false;
  size_t atc{},btc{};const auto* at=a.trials(atc);const auto* bt=b.trials(btc);if(atc!=btc)return false;
  for(size_t i=0;i<ac;++i)for(uint64_t t=0;t<aj[i].completed_trials;++t){const auto n=aj[i].trial_begin+t;if(n>=atc||!same_trial(at[n],bt[n]))return false;}
  const auto* aw=a.wave_journal(ac);const auto* bw=b.wave_journal(bc);if(ac!=bc)return false;
  for(size_t i=0;i<ac;++i){const auto& x=aw[i];const auto& y=bw[i];
    if(x.wave!=y.wave||x.job_begin!=y.job_begin||x.job_count!=y.job_count||x.merge_graphs_before!=y.merge_graphs_before||
       x.merge_graphs_after!=y.merge_graphs_after||x.committed!=y.committed||x.group!=y.group||x.trajectory_wave!=y.trajectory_wave||
       x.publication_requested!=y.publication_requested||x.completed!=y.completed||x.problem.code!=y.problem.code||x.problem.offset!=y.problem.offset)return false;}
  const auto x=a.metrics(),y=b.metrics();
#define L3_SAME(f) if(x.f!=y.f)return false
  L3_SAME(attempted_waves);L3_SAME(completed_waves);L3_SAME(evaluated_jobs);L3_SAME(succeeded);L3_SAME(failed);L3_SAME(cancelled);
  L3_SAME(completed_trials);L3_SAME(accepted);L3_SAME(ties);L3_SAME(worse);L3_SAME(query_count);L3_SAME(exhausted);
  L3_SAME(publication_eligible);L3_SAME(committed);L3_SAME(published_better);L3_SAME(published_equal);L3_SAME(published_worse);
  L3_SAME(planned_publications);L3_SAME(requested_publications);L3_SAME(skipped_publications);
#undef L3_SAME
  return true;
}

inline int32_t base(const graph& g,uint64_t n,int32_t position) {
  auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry e{};
  while(g.genome_storage.next(cursor,e))if(e.position==position)return e.base;
  const auto value=g.strings[g.reference_sequence.offset+uint64_t(position-1)];
  return value=='C'||value=='c'?1:value=='G'||value=='g'?2:value=='T'||value=='t'?3:0;
}
// Dense tiny independent Sankoff assignment with the fragment's exact fixed
// boundary UA (which need not equal the reference). No production Fitch calls.
inline bool exact_assignment(const graph& in,const graph& out) {
  if(in.nodes.size()>64||in.nodes.size()!=out.nodes.size()||in.edges.size()!=out.edges.size())return false;
  uint64_t score{},ua{};int32_t assigned[64]{};uint64_t costs[64][4]{};uint8_t masks[64]{};
  for(int32_t p=1;uint64_t(p)<=in.reference_sequence.size;++p){
    for(uint64_t k=in.nodes.size();k-- >0;){const auto n=in.topological[k];const auto& node=in.nodes[n];uint64_t minimum=__UINT64_MAX__;uint8_t mask{};
      for(int32_t b=0;b<4;++b){uint64_t c{};
        if(node.kind==node_kind::leaf)c=base(in,n,p)==b?0:1000000;
        else for(uint64_t j=0;j<node.outgoing_count;++j){const auto child=in.edges[in.outgoing[node.outgoing_begin+j]].child;uint64_t best=__UINT64_MAX__;
          for(int32_t d=0;d<4;++d){const auto v=costs[child][d]+uint64_t(b!=d);if(v<best)best=v;}c+=best;}
        costs[n][b]=c;if(c<minimum){minimum=c;mask=uint8_t(1u<<b);}else if(c==minimum)mask|=uint8_t(1u<<b);}
      masks[n]=mask;}
    const auto fixed=base(in,in.root,p);score+=costs[in.root][fixed];
    for(uint64_t k=0;k<in.nodes.size();++k){const auto n=in.topological[k];int32_t chosen=fixed;
      if(n!=in.root){const auto e=in.incoming[in.nodes[n].incoming_begin];chosen=assigned[in.edges[e].parent];
        if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}}
      assigned[n]=chosen;if(base(out,n,p)!=chosen)return false;}
    for(uint64_t e=0;e<in.edges.size();++e)if(in.edges[e].parent==in.root)ua+=assigned[in.root]!=assigned[in.edges[e].child];}
  uint64_t observed{},observed_ua{};for(uint64_t e=0;e<out.edges.size();++e){observed+=out.edges[e].mutation_count;if(out.edges[e].parent==out.root)observed_ua+=out.edges[e].mutation_count;}
  return score==observed&&ua==observed_ua;
}
} // namespace larch3_test
