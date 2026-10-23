#pragma once
// Fixed annotated TREE and extraction tables; no atlas/selector/Fitch builds
// the oracle. CAA/GCA/ACA boundaries remain absolute projected genomes.
#include "larch3_science_fixture.hpp"
#include "fitch_fixture.hpp"
namespace extraction_only_test {
using namespace ogi_phylo;constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t parents[8]{0,0,1,2,3,3,2,1};
constexpr int32_t states[8][3]{{0,0,0},{1,0,0},{2,1,0},{0,1,0},{0,0,3},{1,1,0},{2,0,0},{3,0,0}};
constexpr float weights[7]{11,-0.0f,17,19,20,18,-3.5f};
constexpr uint64_t roots[4]{2,3,5,2},sampled_roots[4]{2,4,7,2};
// Singleton b arrived through source clade1; extraction's UA attachment is0.
constexpr uint64_t orders[3][5]{{2,3,4,5,6},{3,4,5},{5}},sizes[3]{5,3,1},changes[3]{7,4,1},boundaries[3]{1,2,1};
inline bool text(const graph& g,text_ref r,const uint8_t* bytes,uint64_t size){if(r.size!=size)return false;
  for(uint64_t i=0;i<size;++i)if(g.strings[r.offset+i]!=bytes[i])return false;return true;}
inline bool emit(graph& g,const load_options& options,error& e){
  if(!g.initialize({.nodes=8,.edges=7,.mutations=9,.alleles=9,.strings=128,.samples=4,.annotations=8},options,e))return false;
  for(unsigned i=0;i<128;++i)g.strings[i]=uint8_t((37*i)%251);g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  const uint8_t ref[]{'r',0,'e','f'};for(unsigned i=0;i<4;++i)g.strings[3+i]=ref[i];g.reference_id={3,4};g.newick={112,4};
  g.strings[104]='c';g.strings[105]=0;g.strings[106]='h';uint64_t mutation{},clades[8]{};
  for(unsigned n=0;n<8;++n){g.strings[16+2*n]='n';g.strings[17+2*n]=uint8_t('A'+n);g.strings[64+3*n]='x';g.strings[65+3*n]=0;g.strings[66+3*n]=uint8_t('A'+n);
    auto& node=g.nodes[n];node.source_id=n%2?-17:991;node.label={16+2*n,2};node.annotations_begin=n;node.annotation_count=1;g.annotations[n]={64+3*n,3};
    if(n>=4){const auto sample=n-4;g.strings[40+2*sample]='l';g.strings[41+2*sample]=uint8_t('a'+sample);g.samples[sample]={40+2*sample,2};
      node.samples_begin=sample;node.sample_count=1;node.compat_sample_present=true;node.compat_sample=g.samples[sample];}
    if(!n)continue;auto& edge=g.edges[n-1];edge={.source_id=n%2?-99:711,.parent=parents[n],.child=n,.clade=clades[parents[n]]++,
      .mutation_begin=mutation,.weight=weights[n-1]};
    for(unsigned p=0;p<3;++p)if(states[parents[n]][p]!=states[n][p]){g.mutations[mutation]={.position=int32_t(p+1),.parent=states[parents[n]][p],
        .reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1,.chromosome={104,3}};g.alleles[mutation++]=states[n][p];++edge.mutation_count;}}
  return mutation==9&&finalize_graph(g,options,e);
}
inline bool genome(const graph& g,uint64_t n,const int32_t* state){auto it=g.genome_storage.begin(g.nodes[n].genome);genome_entry entry{};
  for(int32_t p=1;p<=3;++p)if(state[p-1]){if(!g.genome_storage.next(it,entry)||entry.position!=p||entry.base!=state[p-1])return false;}
  return !g.genome_storage.next(it,entry);}
// sampled=true is specifically the native-wire -> unique-sample control:
// that wire omits labels/annotations/optional reference flags, not genotypes.
inline bool exact(const graph& g,unsigned which,bool sampled){which=which==3?0:which;const auto count=sizes[which];const auto* order=orders[which];
  if(!g.finalized||g.root||g.nodes.size()!=count+1||g.edges.size()!=count||g.mutations.size()!=changes[which]||g.alleles.size()!=changes[which]||
    g.samples.size()!=(which==0?3u:which==1?2u:1u)||g.annotations.size()!=(sampled?0:count)||g.newick.size)return false;
  const uint8_t ref[]{'r',0,'e','f'},sequence[]{'A','A','A'},chrom[]{'c',0,'h'};
  if(!text(g,g.reference_id,ref,4)||!text(g,g.reference_sequence,sequence,3))return false;
  const auto& ua=g.nodes[0];if(ua.kind!=node_kind::ua||ua.source_id!=-1||ua.label.size||ua.sample_count||ua.compat_sample_present||ua.compat_sample.size||ua.annotation_count||ua.incoming_count||ua.outgoing_count!=1)return false;
  if(!genome(g,0,states[parents[order[0]]]))return false;
  uint64_t local_parent[6]{},degree[6]{},next[6]{},queue[6]{0},queued=1;
  for(uint64_t i=0;i<count;++i){const auto old=order[i],local=i+1;const auto& node=g.nodes[local];const bool leaf=old>=4;
    const uint8_t label[]{'n',uint8_t('A'+old)},annotation[]{'x',0,uint8_t('A'+old)},sample[]{'l',uint8_t('a'+old-4)};
    if(node.kind!=(leaf?node_kind::leaf:node_kind::inner)||node.source_id!=(sampled?int64_t(old):(old%2?-17:991))||
      (sampled?node.label.size!=0:!text(g,node.label,label,2))||node.annotation_count!=uint64_t(!sampled)||
      (!sampled&&!text(g,g.annotations[node.annotations_begin],annotation,3))||node.sample_count!=uint64_t(leaf)||node.compat_sample_present!=leaf)return false;
    if(leaf&&(!text(g,g.samples[node.samples_begin],sample,2)||!text(g,node.compat_sample,sample,2)))return false;
    if((!leaf&&node.compat_sample.size)||!genome(g,local,states[old]))return false;
    if(i){uint64_t at{};while(at<count&&order[at]!=parents[old])++at;if(at==count)return false;local_parent[local]=at+1;}
    const auto parent=local_parent[local];const auto& edge=g.edges[i];if(edge.parent!=parent||edge.child!=local||edge.source_id!=(sampled?int64_t(old-1):(old%2?-99:711))||
      edge.clade!=(i?degree[parent]:0)||larch3_test::float_bits(edge.weight)!=larch3_test::float_bits(weights[old-1])||node.incoming_count!=1||g.incoming[node.incoming_begin]!=i)return false;
    ++degree[parent];uint64_t mutation{};for(unsigned p=0;p<3;++p)if(states[parents[old]][p]!=states[old][p]){
      if(mutation==edge.mutation_count)return false;const auto& m=g.mutations[edge.mutation_begin+mutation++];if(m.position!=int32_t(p+1)||m.parent!=states[parents[old]][p]||
        m.has_reference==sampled||m.reference||m.allele_count!=1||g.alleles[m.alleles_begin]!=states[old][p]||!text(g,m.chromosome,chrom,3))return false;}
    if(mutation!=edge.mutation_count)return false;
  }
  for(uint64_t n=0;n<=count;++n)if(g.nodes[n].outgoing_count!=degree[n])return false;
  for(uint64_t child=1;child<=count;++child){const auto p=local_parent[child];if(g.outgoing[g.nodes[p].outgoing_begin+next[p]++]!=child-1)return false;}
  for(uint64_t h=0;h<queued;++h)for(uint64_t child=1;child<=count;++child)if(local_parent[child]==queue[h])queue[queued++]=child;
  if(queued!=count+1)return false;for(uint64_t i=0;i<queued;++i)if(g.topological[i]!=queue[i])return false;return true;
}
inline bool science(const graph& g,unsigned which,bool sampled,memory_budget& scratch,error& e){
  const load_options options{.memory=&scratch,.root_boundary={&g.genome_storage,g.nodes[0].genome}};
  return exact(g,which,sampled)&&validate_semantics(g,options,e)&&validate_semantics_dense(g,options,e);
}
} // namespace extraction_only_test
