#pragma once
// Test-only source/reference WORLD listing. Proper trees use rooted clade-set
// symmetric difference. As in the established RF profile, all non-UA clade
// occurrences (including leaf/full/unary occurrences) participate; repeated
// unary clades can make the occurrence-pair algebra negative.
#include "rf_sampling_fixture.hpp"
#include "optimizer_source_fixture.hpp"
#include "minimum_sampling_fixture.hpp"
#include "final_context_fixture.hpp"
#include "fitch_fixture.hpp"
namespace reference_rf_test {
using namespace ogi_phylo;
namespace rf=rf_sampling_test;namespace mt=minimum_test;namespace fc=final_context_test;
inline fc::model source(bool boundary=false){auto m=rf::enriched();m.state[0][0]=boundary?1:0;return m;}
inline fc::model reference(bool dag,bool boundary=false){auto m=dag?rf::enriched():optimizer_source_test::tree(false);
  // Deliberately disagree with the source's fixed leaf sequences: only named
  // taxa and topology determine RF, not genomes, weights or runtime leaf IDs.
  for(uint64_t n=1;n<m.nodes;++n){m.state[n][0]=2;m.state[n][1]=3;m.state[n][2]=1;}m.state[0][0]=boundary?2:0;return m;}
inline bool distance(const graph& source,const mt::tree& a,const graph& reference,const mt::tree& b,int64_t& result){uint8_t left[mt::node_cap]{},right[mt::node_cap]{};
  if(!rf::masks(source,a,left)||!rf::masks(reference,b,right))return false;result=int64_t(a.node_count+b.node_count-2);
  for(uint64_t i=1;i<a.node_count;++i)for(uint64_t j=1;j<b.node_count;++j)if(left[a.nodes[i]]==right[b.nodes[j]])result-=2;return true;}
struct oracle {
  rf::oracle selection{};mt::worlds references{};
  bool initialize(const graph& source,const graph& reference,rf_sampling_objective objective){*this={};auto& o=selection;
    if(!o.full.enumerate(source)||!references.enumerate(reference)||!o.full.count||!references.count)return false;
    for(uint64_t r=0;r<references.count;++r)o.shift+=int64_t(references.values[r].node_count-1);
    for(uint64_t i=0;i<o.full.count;++i){for(uint64_t r=0;r<references.count;++r){int64_t value{};if(!distance(source,o.full.values[i],reference,references.values[r],value))return false;o.sums[i]+=value;}
      if(!i||(objective==rf_sampling_objective::minimum_sum?o.sums[i]<o.optimal:o.sums[i]>o.optimal))o.optimal=o.sums[i];}
    for(uint64_t i=0;i<o.full.count;++i)if(o.sums[i]==o.optimal){++o.count;for(uint64_t e=0;e<o.full.values[i].edge_count;++e)o.eligible[o.full.values[i].edges[e]]=true;}
    for(uint64_t n=0;n<source.nodes.size();++n){mt::worlds sub{};mt::tree first{};first.nodes[first.node_count++]=n;if(!sub.expand(source,first,0,0))return false;
      for(uint64_t i=0;i<sub.count;++i){bool good=true;for(uint64_t e=0;e<sub.values[i].edge_count;++e)good&=o.eligible[sub.values[i].edges[e]];o.completions[n]+=good;}}
    return o.completions[source.root]==o.count;}
  bool choose(const graph& source,uint64_t id,bool counted,mt::tree& output)const{return rf::choose(source,selection,id,counted,output);}
  bool united(const graph& source,mt::tree& output)const{bool nodes[mt::node_cap]{};output={};output.nodes[output.node_count++]=source.root;nodes[source.root]=true;
    for(uint64_t head=0;head<output.node_count;++head){const auto& parent=source.nodes[output.nodes[head]];for(uint64_t k=0;k<parent.outgoing_count;++k){const auto e=source.outgoing[parent.outgoing_begin+k];if(!selection.eligible[e])continue;
        if(output.edge_count==mt::edge_cap)return false;output.edges[output.edge_count++]=e;output.cost+=source.edges[e].mutation_count;const auto child=source.edges[e].child;
        if(!nodes[child]){if(output.node_count==mt::node_cap)return false;nodes[child]=true;output.nodes[output.node_count++]=child;}}}return true;}
  bool trim_worlds(const graph& source,const graph& trimmed)const{mt::worlds retained{};if(!retained.enumerate(trimmed)||retained.count!=selection.count)return false;bool matched[mt::world_cap]{};
    for(uint64_t i=0;i<retained.count;++i){const auto& world=retained.values[i];uint64_t found=mt::none;
      for(uint64_t j=0;j<selection.full.count;++j){const auto& original=selection.full.values[j];if(matched[j]||selection.sums[j]!=selection.optimal||world.edge_count!=original.edge_count)continue;bool same=true;
        for(uint64_t k=0;k<world.edge_count;++k)same&=trimmed.edges[world.edges[k]].source_id==int64_t(original.edges[k]);if(same){found=j;break;}}
      if(found==mt::none)return false;matched[found]=true;}return true;}
};
inline bool literal_owned(const graph& output,const fc::model& model,const mt::tree& expected){if(!output.finalized||output.root||output.nodes.size()!=expected.node_count||output.edges.size()!=expected.edge_count||output.mutations.size()!=expected.cost||output.alleles.size()!=expected.cost||output.reference_sequence.size!=3||output.newick.size)return false;
  for(unsigned p=0;p<3;++p)if(output.strings[output.reference_sequence.offset+p]!='A')return false;
  for(uint64_t i=0;i<expected.node_count;++i){const auto id=expected.nodes[i];const auto& n=output.nodes[i];if(n.source_id!=int64_t(id)||n.kind!=(id==0?node_kind::ua:model.name[id]?node_kind::leaf:node_kind::inner)||fc::name(output,i)!=model.name[id]||n.label.size||n.annotation_count||n.sample_count!=uint64_t(bool(model.name[id])))return false;
    for(int32_t p=1;p<=3;++p)if(fitch_test::base(output,i,p)!=model.state[id][p-1])return false;}
  for(uint64_t i=0;i<expected.edge_count;++i){const auto id=expected.edges[i];const auto& a=model.arcs[id];const auto& b=output.edges[i];if(b.source_id!=int64_t(id)||output.nodes[b.parent].source_id!=int64_t(a.parent)||output.nodes[b.child].source_id!=int64_t(a.child)||b.clade!=a.clade||fc::bits(b.weight)!=fc::bits(a.weight))return false;
    uint64_t at{};for(int32_t p=1;p<=3;++p){const auto from=model.state[a.parent][p-1],to=model.state[a.child][p-1];if(from==to)continue;if(at>=b.mutation_count)return false;const auto& v=output.mutations[b.mutation_begin+at++];if(v.position!=p||v.parent!=from||!v.has_reference||v.reference||v.allele_count!=1||output.alleles[v.alleles_begin]!=to||v.chromosome.size)return false;}if(at!=b.mutation_count)return false;}return true;}
} // namespace reference_rf_test
