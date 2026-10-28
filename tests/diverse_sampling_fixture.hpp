#pragma once
// Six physical families, five proper five-taxon topologies. All source edges
// contain ONE record, including no-ops: stored-record optimum9 is deliberately
// distinct from fresh Fitch. Family5 duplicates topology0 with other genomes
// and weights. Everything below is a tiny independent test-only oracle.
#include "fitch_fixture.hpp"
#include <ogi_phylo/graph.hpp>
namespace diverse_test {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,seed=1979,start=19,pool_size=12;
constexpr unsigned families=6,nodes=30,edges=54,tree_nodes=10,tree_edges=9;
constexpr uint8_t clades[5][3]{{3,7,15},{3,7,23},{3,7,24},{3,11,15},{5,10,15}};
constexpr unsigned family_type[6]{0,1,2,3,4,0},physical_draws[12]{4,5,5,0,5,1,1,4,2,3,5,2};
constexpr uint64_t first_ids[5]{20,24,27,28,19};
constexpr unsigned first_families[5]{5,1,2,3,4};
constexpr uint64_t distances[5][5]{{0,2,2,2,4},{2,0,2,4,6},{2,2,0,4,6},{2,4,4,0,4},{4,6,6,4,0}};
struct arc{uint64_t parent{},child{},clade{};float weight{};};
struct model{arc values[edges]{};uint8_t states[nodes]{};unsigned leaf_mask{};};
inline unsigned bits(unsigned v){unsigned n{};for(;v;v>>=1)n+=v&1;return n;}
inline model fixture(unsigned leaf_mask=0){model m{};m.leaf_mask=leaf_mask;
  for(unsigned i=0;i<5;++i)m.states[25+i]=uint8_t(bool(leaf_mask&(1u<<i)));
  for(unsigned f=0;f<families;++f){const auto root=uint64_t(1+4*f);for(unsigned k=0;k<4;++k)m.states[root+k]=f==5?1:0;
    m.values[f]={0,root,0,f?float(f*100):-0.0f};uint8_t masks[4]{31,clades[family_type[f]][0],clades[family_type[f]][1],clades[family_type[f]][2]};unsigned at{};
    for(unsigned p=0;p<4;++p){unsigned ordinal{};for(unsigned mask=1;mask<32;++mask){uint64_t child=none;
        for(unsigned k=1;k<4;++k)if(masks[k]==mask)child=root+k;for(unsigned k=0;k<5;++k)if((1u<<k)==mask)child=25+k;if(child==none)continue;
        unsigned best=4;for(unsigned k=0;k<4;++k)if(masks[k]!=mask&&(masks[k]&mask)==mask&&(best==4||bits(masks[k])<bits(masks[best])))best=k;
        if(best!=p)continue;m.values[6+8*f+at]={root+p,child,ordinal++,float(f*100+at+1)};++at;}}
  }return m;}
inline load_options options(memory_budget& memory,storage_backend storage=storage_backend::chain,const graph* source=nullptr){load_options o{.memory=&memory,.storage=storage,.workers=1,.max_nodes=1024,.max_edges=4096};if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
inline bool emit(const model& m,graph& g,const load_options& o,error& e){if(!g.initialize({.nodes=nodes,.edges=edges,.mutations=edges,.alleles=edges,.strings=8,.samples=5},o,e))return false;
  for(unsigned p=0;p<3;++p)g.strings[p]='A';g.reference_sequence={0,3};for(unsigned i=0;i<5;++i){g.strings[3+i]=uint8_t('a'+i);g.samples[i]={3+i,1};}
  for(unsigned n=0;n<nodes;++n){auto& out=g.nodes[n];out.source_id=int64_t(9000+n*31);if(n>=25){out.compat_sample_present=true;out.compat_sample=g.samples[n-25];out.samples_begin=n-25;out.sample_count=1;}}
  for(unsigned i=0;i<edges;++i){const auto& a=m.values[i];g.edges[i]={.source_id=int64_t(70000+i*17),.parent=a.parent,.child=a.child,.clade=a.clade,.mutation_begin=i,.mutation_count=1,.weight=a.weight};g.mutations[i]={.position=1,.parent=m.states[a.parent],.reference=0,.has_reference=true,.alleles_begin=i,.allele_count=1};g.alleles[i]=m.states[a.child];}
  return finalize_graph(g,o,e);}
inline uint64_t mix(uint64_t v){v=(v^(v>>30))*0xbf58476d1ce4e5b9ULL;v=(v^(v>>27))*0x94d049bb133111ebULL;return v^(v>>31);}
inline unsigned draw(uint64_t id,uint64_t& calls){constexpr uint64_t step=0x9e3779b97f4a7c15ULL;auto state=seed^mix(id+step);uint64_t value{};do{state+=step;value=mix(state);++calls;}while(value<(uint64_t{0}-families)%families);return unsigned(value%families);}
struct tree{uint64_t source_nodes[tree_nodes]{},source_edges[tree_edges]{};uint8_t assigned[tree_nodes]{};uint64_t score{},ua{};};
inline bool assigned(const model& m,unsigned family,tree& out){out={};out.source_nodes[0]=0;out.source_nodes[1]=1+4*family;out.source_edges[0]=family;unsigned count=2,edge_count=1;
  for(unsigned head=1;head<count;++head)for(unsigned e=6+8*family;e<14+8*family;++e)if(m.values[e].parent==out.source_nodes[head]){if(count==tree_nodes||edge_count==tree_edges)return false;out.source_nodes[count++]=m.values[e].child;out.source_edges[edge_count++]=e;}
  if(count!=tree_nodes||edge_count!=tree_edges)return false;uint64_t cost[tree_nodes][4]{};uint8_t masks[tree_nodes]{};
  for(unsigned j=tree_nodes;j-- >0;){const auto id=out.source_nodes[j];uint64_t best=none;for(unsigned b=0;b<4;++b){uint64_t value=id>=25?uint64_t(b==m.states[id]?0:1000000):0;
      if(id<25)for(unsigned k=1;k<tree_nodes;++k){const auto& edge=m.values[out.source_edges[k-1]];if(edge.parent!=id)continue;uint64_t child_best=none;for(unsigned d=0;d<4;++d){const auto candidate=cost[k][d]+uint64_t(b!=d);if(candidate<child_best)child_best=candidate;}value+=child_best;}
      cost[j][b]=value;if(value<best){best=value;masks[j]=uint8_t(1u<<b);}else if(value==best)masks[j]|=uint8_t(1u<<b);}}
  out.score=cost[0][0];for(unsigned n=1;n<tree_nodes;++n){const auto& edge=m.values[out.source_edges[n-1]];unsigned parent{};while(out.source_nodes[parent]!=edge.parent)++parent;auto base=out.assigned[parent];if(!(masks[n]&(1u<<base))){base=0;while(!(masks[n]&(1u<<base)))++base;}out.assigned[n]=base;if(!edge.parent)out.ua+=base!=0;}return true;}
inline uint64_t rf(unsigned a,unsigned b){uint64_t common{};for(auto x:clades[a])for(auto y:clades[b])common+=x==y;return 6-2*common;}
struct selection{unsigned types[5]{};uint64_t total[5]{},minimum[5]{},sum[5]{},count{},retained{},cutoff{};bool included[5]{};};
inline bool choose(const model& m,uint64_t requested,uint64_t keep,selection& out){out={};uint64_t scores[5]{};for(unsigned t=0;t<5;++t){tree expected{};if(!assigned(m,first_families[t],expected))return false;scores[t]=expected.score;}
  unsigned order[5]{0,1,2,3,4};for(unsigned i=0;i<5;++i)for(unsigned j=i+1;j<5;++j)if(scores[order[j]]<scores[order[i]]||(scores[order[j]]==scores[order[i]]&&first_ids[order[j]]<first_ids[order[i]])){const auto tmp=order[i];order[i]=order[j];order[j]=tmp;}
  if(!keep)keep=requested>10?2*requested:20;if(keep>5)keep=5;out.cutoff=scores[order[keep-1]];bool used[5]{};for(unsigned t=0;t<5;++t)out.retained+=out.included[t]=scores[t]<=out.cutoff;
  for(unsigned step=0;step<requested&&step<out.retained;++step){unsigned best=5;uint64_t best_total{},best_min{},best_sum{};for(unsigned t=0;t<5;++t)if(out.included[t]&&!used[t]){uint64_t total{},minimum=none,sum{};for(unsigned j=0;j<5;++j)if(out.included[j])total+=rf(t,j);for(unsigned j=0;j<step;++j){const auto d=rf(t,out.types[j]);if(d<minimum)minimum=d;sum+=d;}if(!step)minimum=0;
      const bool better=best==5||(!step?(total>best_total||(total==best_total&&first_ids[t]<first_ids[best])):(minimum>best_min||(minimum==best_min&&(sum>best_sum||(sum==best_sum&&first_ids[t]<first_ids[best])))));
      if(better){best=t;best_total=total;best_min=minimum;best_sum=sum;}}
    if(best==5)return false;used[best]=true;out.types[step]=best;out.total[step]=best_total;out.minimum[step]=best_min;out.sum[step]=best_sum;++out.count;}return true;}
inline bool content(const graph& g,const model& m,unsigned family,bool native=false){tree expected{};if(!assigned(m,family,expected)||!g.finalized||g.root||g.nodes.size()!=tree_nodes||g.edges.size()!=tree_edges||g.mutations.size()!=expected.score||g.alleles.size()!=expected.score||g.reference_sequence.size!=3||g.newick.size)return false;
  for(unsigned p=0;p<3;++p)if(g.strings[g.reference_sequence.offset+p]!='A')return false;
  for(unsigned n=0;n<tree_nodes;++n){const auto original=expected.source_nodes[n];const auto& node=g.nodes[n];if((!native&&node.source_id!=int64_t(original))||node.kind!=(n==0?node_kind::ua:original>=25?node_kind::leaf:node_kind::inner)||node.label.size||node.annotation_count||node.sample_count!=uint64_t(original>=25))return false;
    if(original>=25){if(!node.compat_sample_present||node.compat_sample.size!=1||g.strings[node.compat_sample.offset]!=uint8_t('a'+original-25))return false;const auto name=g.samples[node.samples_begin];if(name.size!=1||g.strings[name.offset]!=uint8_t('a'+original-25))return false;}
    for(int32_t p=1;p<=3;++p)if(fitch_test::base(g,n,p)!=(p==1?expected.assigned[n]:0))return false;}
  for(unsigned i=0;i<tree_edges;++i){const auto& actual=g.edges[i];const auto& wanted=m.values[expected.source_edges[i]];uint32_t a{},b{};memcpy(&a,&actual.weight,4);memcpy(&b,&wanted.weight,4);if((!native&&actual.source_id!=int64_t(expected.source_edges[i]))||expected.source_nodes[actual.parent]!=wanted.parent||expected.source_nodes[actual.child]!=wanted.child||actual.clade!=wanted.clade||a!=b)return false;
    const auto from=expected.assigned[actual.parent],to=expected.assigned[actual.child];if(actual.mutation_count!=uint64_t(from!=to))return false;if(from!=to){const auto& mutation=g.mutations[actual.mutation_begin];if(mutation.position!=1||mutation.parent!=from||mutation.allele_count!=1||g.alleles[mutation.alleles_begin]!=to||mutation.chromosome.size||(native?mutation.has_reference:(!mutation.has_reference||mutation.reference)))return false;}}
  return true;}
} // namespace diverse_test
