#pragma once
#include "productive_fixture.hpp"
namespace source_best_fixture {namespace t=app388;namespace d=delivery_fixture;using namespace ogi_phylo;
struct assignment {
 uint8_t state[t::max_nodes][16]{};
 void derive(const t::model& m){
  A388(m.sites<=16&&m.node[m.ua].degree==1);
  for(unsigned p=0;p<m.sites;++p){state[m.ua][p]=m.boundary[p];uint64_t costs[t::max_nodes][4]{};bool ready[t::max_nodes]{};t::row(m,m.node[m.ua].child[0],p,costs,ready);
   const auto visit=[&](auto&& self,int at,uint8_t parent)->void{const auto n=unsigned(at);uint64_t minimum=t::infinity;for(unsigned s=0;s<4;++s)if(costs[n][s]<minimum)minimum=costs[n][s];uint8_t chosen=4;for(unsigned s=0;s<4;++s)if(costs[n][s]==minimum){if(chosen==4)chosen=uint8_t(s);if(s==parent)chosen=parent;}A388(chosen<4);state[n][p]=chosen;for(unsigned c=0;c<m.node[n].degree;++c)self(self,m.node[n].child[c],chosen);};visit(visit,m.node[m.ua].child[0],m.boundary[p]);
  }
  t::objective edges{};for(unsigned p=0;p<m.sites;++p){for(unsigned n=0;n<m.count;++n)if(n!=m.ua&&m.node[n].active){A388(m.node[n].parent>=0);edges.total+=state[n][p]!=state[unsigned(m.node[n].parent)][p];if(m.node[n].leaf>=0)A388(state[n][p]==m.leaf(unsigned(m.node[n].leaf),p));}edges.ua+=state[unsigned(m.node[m.ua].child[0])][p]!=m.boundary[p];}const auto optimum=t::score(m);A388(edges.total==optimum.total&&edges.ua==optimum.ua);
 }
};
t::model comb(){
 t::model m{4,5};m.finish(m.pair(m.pair(m.pair(1,2),3),4));
 for(unsigned p=0;p<5;++p)m.reference[p]=m.boundary[p]=p==4?3:0;
 for(unsigned l=0;l<4;++l){m.state[l][0]=m.state[l][1]=(l==0||l==3)?0:1;m.state[l][2]=1;m.state[l][3]=2;m.state[l][4]=3;}m.boundary[3]=2;
 A388(t::score(m).total==5&&t::score(m).ua==1);return m;
}
t::model polytomy(){
 t::model m{5,3};const int children[]{1,2,3,4};m.finish(m.pair(m.join(children,4),5));m.reference[0]=m.boundary[0]=0;m.reference[1]=m.boundary[1]=2;m.reference[2]=m.boundary[2]=3;
 for(unsigned l=0;l<5;++l){m.state[l][0]=(l==0||l==4)?0:1;m.state[l][1]=(l==0||l==4)?2:3;m.state[l][2]=3;}
 A388(t::score(m).total==4&&!t::score(m).ua);return m;
}
t::model masks(){
 const auto seed=t::small(2);t::model m{14,16};int children[12]{};for(unsigned l=0;l<12;++l)children[l]=int(l+1);const auto star=m.join(children,12);A388(star==15);m.finish(m.pair(star,m.pair(13,14)));
 for(unsigned p=0;p<15;++p){m.reference[p]=seed.reference[p];m.boundary[p]=uint8_t((m.reference[p]+1)%4);for(unsigned l=0;l<12;++l)m.state[l][p]=seed.leaf(l,p);m.state[12][p]=m.reference[p];m.state[13][p]=uint8_t((m.reference[p]+2)%4);}
 m.reference[15]=m.boundary[15]=3;for(unsigned l=0;l<14;++l)m.state[l][15]=3;
 t::trace proof{};t::score(m,&proof);for(unsigned mask=1;mask<16;++mask)A388(proof.mask[unsigned(star)][mask-1]==mask);A388(proof.mask[unsigned(star)][15]==8);return m;
}
t::model unary(){auto m=comb();const auto u=m.count++;m.node[u].active=true;m.node[u].degree=1;m.node[u].child[0]=2;t::replace(m,5,2,int(u));m.node[2].parent=int(u);A388(m.node[u].degree==1&&t::score(m).total==5&&t::score(m).ua==1);return m;}
bool source_valid(const t::model& m,unsigned source){return source<m.count&&m.node[source].active&&source!=m.ua&&source!=unsigned(m.node[m.ua].child[0])&&m.node[source].parent>=0&&m.node[unsigned(m.node[source].parent)].degree>=2;}
bool allowed(const t::model& m,unsigned source,unsigned destination,bool ancestors){
 constexpr uint64_t radius=2;if(!source_valid(m,source)||destination>=m.count||!m.node[destination].active||destination==m.ua||destination==unsigned(m.node[m.ua].child[0])||t::descendant(m,int(source),int(destination)))return false;
 const auto parent=unsigned(m.node[source].parent);if(m.node[parent].degree==2&&(destination==parent||m.node[destination].parent==int(parent)))return false;
 if(t::descendant(m,int(destination),int(source))){if(!ancestors)return false;uint64_t distance{};for(int at=int(source);at>=0;at=m.node[unsigned(at)].parent){if(unsigned(at)==destination)return distance>=1&&distance<=radius;++distance;}return false;}
 const auto common=t::lca(m,source,destination);uint64_t distance{};for(int at=int(source);uint64_t(at)!=common;at=m.node[unsigned(at)].parent)++distance;for(int at=int(destination);uint64_t(at)!=common;at=m.node[unsigned(at)].parent)++distance;return distance<=radius+1;
}
struct best {bool found{};uint64_t total{},ua{},destination{t::none},valid{},ties{},equal_total_different_ua{};};
best oracle(const t::model& m,unsigned source,bool ancestors){
 const auto baseline=t::score(m);best out{false,baseline.total,baseline.ua};for(unsigned destination=0;destination<m.count;++destination)if(allowed(m,source,destination,ancestors)){t::model candidate{};A388(t::regraft(m,source,destination,candidate));const auto value=t::score(candidate);++out.valid;if(value.total==baseline.total&&value.ua!=baseline.ua)++out.equal_total_different_ua;
  if(value.total<out.total){out.found=true;out.total=value.total;out.ua=value.ua;out.destination=destination;out.ties=1;}else if(out.found&&value.total==out.total){++out.ties;if(destination<out.destination){out.destination=destination;out.ua=value.ua;}}
 }return out;
}
void literal_proofs(){
 const auto binary=comb();const auto lateral=oracle(binary,1,false),up=oracle(binary,1,true);A388(!lateral.found&&lateral.total==5&&up.found&&up.total==3&&up.ua==1&&up.destination==6);auto reference_seeded=binary;for(unsigned p=0;p<binary.sites;++p)reference_seeded.boundary[p]=binary.reference[p];A388(t::score(reference_seeded).total==6&&t::score(reference_seeded).ua==2);
 A388(!allowed(binary,1,0,true)&&!allowed(binary,1,7,true)&&!allowed(binary,1,5,true)&&!allowed(binary,1,2,true)&&!allowed(binary,5,1,true));
 const auto poly=polytomy();const auto tied=oracle(poly,1,true);A388(tied.found&&tied.total==2&&tied.ties>=2);const auto ua_tie=oracle(poly,5,false);A388(!ua_tie.found&&ua_tie.equal_total_different_ua);
}
// Source genotypes are independently assigned, not taken from a producer score.
void assigned_graph(graph& g,memory_budget& owner,const t::model& m,root_genome_boundary boundary){
 A388(m.ua==0);assignment proof{};proof.derive(m);uint64_t strings=m.sites+sizeof(t::identity)-1,changes{};for(unsigned l=0;l<m.leaves;++l){char name[48]{};t::leaf_name(l,name);strings+=::strlen(name);}for(unsigned n=0;n<m.count;++n)for(unsigned c=0;c<m.node[n].degree;++c)for(unsigned p=0;p<m.sites;++p)changes+=proof.state[n][p]!=proof.state[unsigned(m.node[n].child[c])][p];
 error e{};const load_options loading{.memory=&owner,.root_boundary=boundary};A388(g.initialize({.nodes=m.count,.edges=m.count-1,.mutations=changes,.alleles=changes,.strings=strings,.samples=m.leaves},loading,e));g.root=0;for(unsigned n=0;n<m.count;++n){A388(m.node[n].active);g.nodes[n].source_id=388000+int64_t(n);g.nodes[n].kind=!n?node_kind::ua:m.node[n].leaf>=0?node_kind::leaf:node_kind::inner;}
 uint64_t text{};for(unsigned p=0;p<m.sites;++p)g.strings[text++]=uint8_t("ACGT"[m.reference[p]]);g.reference_sequence={0,m.sites};g.reference_id={text,sizeof(t::identity)-1};for(unsigned n=0;n<sizeof(t::identity)-1;++n)g.strings[text++]=uint8_t(t::identity[n]);
 for(unsigned l=0;l<m.leaves;++l){char name[48]{};t::leaf_name(l,name);const auto size=::strlen(name);g.samples[l]={text,size};for(unsigned n=0;n<size;++n)g.strings[text++]=uint8_t(name[n]);auto& leaf=g.nodes[l+1];leaf.samples_begin=l;leaf.sample_count=1;leaf.compat_sample_present=true;leaf.compat_sample=g.samples[l];}
 uint64_t edge{},mutation{};for(unsigned n=0;n<m.count;++n)for(unsigned c=0;c<m.node[n].degree;++c){const auto child=unsigned(m.node[n].child[c]);auto& link=g.edges[edge];link={.source_id=3880000+int64_t(edge),.parent=n,.child=child,.clade=c,.mutation_begin=mutation,.weight=float(1+edge%7)/8};++edge;for(unsigned p=0;p<m.sites;++p)if(proof.state[n][p]!=proof.state[child][p]){g.mutations[mutation]={.position=int32_t(p+1),.parent=proof.state[n][p],.reference=m.reference[p],.has_reference=true,.alleles_begin=mutation,.allele_count=1};g.alleles[mutation++]=proof.state[child][p];++link.mutation_count;}}
 A388(edge==m.count-1&&mutation==changes&&text==strings&&finalize_graph(g,loading,e));d::assigned(g,m);
}
void build_source(graph& g,memory_budget& owner,memory_budget& temporary,const t::model& m){
 {t::model boundary{1,m.sites};boundary.finish(1);for(unsigned p=0;p<m.sites;++p){boundary.reference[p]=boundary.boundary[p]=m.reference[p];boundary.state[0][p]=m.boundary[p];}graph donor{};t::build_graph(donor,temporary,boundary);assigned_graph(g,owner,m,{&donor.genome_storage,donor.nodes[1].genome});}A388(!temporary.current());
}
} // namespace source_best_fixture
