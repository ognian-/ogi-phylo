#pragma once
// Test-only Native21a1450d support plus authorized local full-list identity mapping.
#include "fixture.hpp"
namespace delivery_fixture { namespace t=app388;using namespace ogi_phylo;
t::model progress_case(){
 t::model m{6,3};m.finish(m.pair(m.pair(m.pair(1,2),3),m.pair(m.pair(4,5),6)));
 for(unsigned p=0;p<3;++p){m.reference[p]=m.boundary[p]=0;for(unsigned l=0;l<6;++l)m.state[l][p]=0;}
 m.state[0][0]=m.state[2][0]=m.state[0][1]=m.state[2][1]=1;m.state[3][2]=m.state[5][2]=1;
 const auto value=t::score(m);A388(value.total==6&&!value.ua);return m;
}
bool name_equal(const graph& g,text_ref text,unsigned rank){char expected[48]{};t::leaf_name(rank,expected);const auto count=::strlen(expected);if(text.size!=count||text.offset>g.plan.strings||text.size>g.plan.strings-text.offset)return false;for(unsigned n=0;n<count;++n)if(g.strings[text.offset+n]!=uint8_t(expected[n]))return false;return true;}
unsigned logical_rank(const graph& g,const node& leaf,const t::model& data){
 A388(leaf.kind==node_kind::leaf);text_ref name{};if(leaf.sample_count){A388(leaf.samples_begin<g.plan.samples&&leaf.sample_count<=g.plan.samples-leaf.samples_begin);name=g.samples[leaf.samples_begin];}else {A388(leaf.compat_sample_present);name=leaf.compat_sample;}
 unsigned rank{};while(rank<data.leaves&&!name_equal(g,name,rank))++rank;A388(rank<data.leaves);return rank;
}
t::model logical_model(const graph& g,const t::model& data){
 A388(g.plan.nodes<=t::max_nodes&&g.root<g.plan.nodes);t::model out=data;out.ua=unsigned(g.root);out.count=unsigned(g.plan.nodes);for(auto& n:out.node)n={};
 for(unsigned n=0;n<out.count;++n){auto& v=out.node[n];v.active=true;if(g.nodes[n].kind==node_kind::leaf)v.leaf=int(logical_rank(g,g.nodes[n],data));A388(g.nodes[n].outgoing_count<=t::max_degree);v.degree=unsigned(g.nodes[n].outgoing_count);for(unsigned c=0;c<v.degree;++c){const auto& edge=g.edges[g.outgoing[g.nodes[n].outgoing_begin+c]];A388(edge.parent==n&&edge.child<out.count);v.child[c]=int(edge.child);out.node[unsigned(edge.child)].parent=int(n);}}
 return out;
}
void aliases(const graph& g,const t::model& data){bool seen[t::max_leaves]{};uint64_t names{};
 for(uint64_t n=0;n<g.plan.nodes;++n){const auto& leaf=g.nodes[n];if(leaf.kind!=node_kind::leaf)continue;const auto count=leaf.sample_count?leaf.sample_count:uint64_t(leaf.compat_sample_present);A388(count&&names<=data.leaves&&count<=data.leaves-names);if(leaf.sample_count)A388(leaf.samples_begin<=g.plan.samples&&count<=g.plan.samples-leaf.samples_begin);
  for(uint64_t a=0;a<count;++a){const auto name=leaf.sample_count?g.samples[leaf.samples_begin+a]:leaf.compat_sample;unsigned rank{};while(rank<data.leaves&&!name_equal(g,name,rank))++rank;A388(rank<data.leaves&&!seen[rank]);for(unsigned p=0;p<data.sites;++p)A388(t::base_at(g,leaf.genome,p,data.reference[p])==data.leaf(rank,p));seen[rank]=true;++names;}
 }A388(names==data.leaves);for(unsigned n=0;n<data.leaves;++n)A388(seen[n]);
}
void logical_observations(const graph& g,const t::model& data){
 A388(g.finalized&&g.root<g.plan.nodes&&g.reference_sequence.size==data.sites&&g.reference_sequence.offset<=g.plan.strings&&g.reference_sequence.size<=g.plan.strings-g.reference_sequence.offset);
 A388(g.reference_id.size==sizeof(t::identity)-1&&g.reference_id.offset<=g.plan.strings&&g.reference_id.size<=g.plan.strings-g.reference_id.offset);
 for(unsigned n=0;n<sizeof(t::identity)-1;++n)A388(g.strings[g.reference_id.offset+n]==uint8_t(t::identity[n]));
 for(unsigned site=0;site<data.sites;++site){A388(g.strings[g.reference_sequence.offset+site]==uint8_t("ACGT"[data.reference[site]]));A388(t::base_at(g,g.nodes[g.root].genome,site,data.reference[site])==data.boundary[site]);}
 aliases(g,data);unsigned leaves{};for(uint64_t n=0;n<g.plan.nodes;++n)leaves+=g.nodes[n].kind==node_kind::leaf;A388(leaves==data.leaves);
}
void assigned(const graph& g,const t::model& data){
 logical_observations(g,data);const auto model=logical_model(g,data);A388(data.sites<=16);uint8_t expected[t::max_nodes][16]{};
 for(unsigned p=0;p<data.sites;++p){expected[model.ua][p]=data.boundary[p];uint64_t costs[t::max_nodes][4]{};bool ready[t::max_nodes]{};t::row(model,model.node[model.ua].child[0],p,costs,ready);
  const auto visit=[&](auto&& self,int at,uint8_t parent)->void{const auto& node=model.node[unsigned(at)];uint64_t minimum=t::infinity;for(unsigned s=0;s<4;++s)if(costs[unsigned(at)][s]<minimum)minimum=costs[unsigned(at)][s];uint8_t chosen=4;for(unsigned s=0;s<4;++s)if(costs[unsigned(at)][s]==minimum){if(chosen==4)chosen=uint8_t(s);if(s==parent)chosen=parent;}A388(chosen<4);expected[unsigned(at)][p]=chosen;for(unsigned c=0;c<node.degree;++c)self(self,node.child[c],chosen);};
  visit(visit,model.node[model.ua].child[0],data.boundary[p]);
 }
 for(unsigned n=0;n<model.count;++n){const auto genome=g.nodes[n].genome;auto cursor=g.genome_storage.begin(genome);genome_entry entry{};uint64_t count{};
  for(unsigned p=0;p<data.sites;++p)if(expected[n][p]!=data.reference[p]){A388(g.genome_storage.next(cursor,entry)&&entry.position==int32_t(p+1)&&entry.base==expected[n][p]);++count;}
  A388(!g.genome_storage.next(cursor,entry)&&genome.count==count);
 }
 for(uint64_t n=0;n<g.plan.edges;++n){const auto& edge=g.edges[n];uint8_t composed[16]{};for(unsigned p=0;p<data.sites;++p)composed[p]=expected[edge.parent][p];
  for(uint64_t r=0;r<edge.mutation_count;++r){const auto& event=g.mutations[edge.mutation_begin+r];A388(event.position>0&&uint64_t(event.position)<=data.sites&&event.allele_count);const auto p=unsigned(event.position-1);A388(event.parent==expected[edge.parent][p]);if(event.has_reference)A388(event.reference==data.reference[p]);for(uint64_t a=0;a<event.allele_count;++a)A388(g.alleles[event.alleles_begin+a]==expected[edge.child][p]);composed[p]=uint8_t(g.alleles[event.alleles_begin]);}
  for(unsigned p=0;p<data.sites;++p)A388(composed[p]==expected[edge.child][p]);
 }
}
struct terminal_record {uint64_t leaf{};int32_t position{},parent{},reference{};bool has_reference{};uint64_t alleles{};int32_t allele[4]{};};
struct terminal_payload {terminal_record rows[128]{};unsigned count{};};
terminal_payload terminal_observations(const graph& g,const t::model& data){
 terminal_payload out{};
 for(uint64_t n=0;n<g.plan.nodes;++n)if(g.nodes[n].kind==node_kind::leaf){const auto rank=logical_rank(g,g.nodes[n],data);
  for(uint64_t a=0;a<g.nodes[n].incoming_count;++a){const auto& edge=g.edges[g.incoming[g.nodes[n].incoming_begin+a]];
   for(uint64_t m=0;m<edge.mutation_count;++m){const auto& event=g.mutations[edge.mutation_begin+m];A388(out.count<128&&event.allele_count<=4&&!event.chromosome.size);auto& row=out.rows[out.count++];row.leaf=rank;row.position=event.position;row.parent=event.parent;row.reference=event.reference;row.has_reference=event.has_reference;row.alleles=event.allele_count;for(uint64_t k=0;k<event.allele_count;++k)row.allele[k]=g.alleles[event.alleles_begin+k];}
  }
 }return out;
}
bool same_record(const terminal_record& a,const terminal_record& b){if(a.leaf!=b.leaf||a.position!=b.position||a.reference!=b.reference||a.has_reference!=b.has_reference||a.alleles!=b.alleles)return false;for(uint64_t k=0;k<a.alleles;++k)if(a.allele[k]!=b.allele[k])return false;return true;}
void included(const terminal_payload& original,const graph& whole,const t::model& data){
 const auto actual=terminal_observations(whole,data);
 for(unsigned leaf=0;leaf<data.leaves;++leaf){unsigned expected[128]{},observed[128]{},ec{},oc{};for(unsigned n=0;n<original.count;++n)if(original.rows[n].leaf==leaf)expected[ec++]=n;for(unsigned n=0;n<actual.count;++n)if(actual.rows[n].leaf==leaf)observed[oc++]=n;A388(oc>=ec);for(unsigned n=0;n<ec;++n)A388(same_record(original.rows[expected[n]],actual.rows[observed[oc-ec+n]]));}
}
bool same_wire_record(const terminal_record& before,const terminal_record& after,const t::model& data){
 if(same_record(before,after))return true;
 if(before.position<=0||uint64_t(before.position)>data.sites)return false;
 if(before.has_reference&&!after.has_reference&&after.reference==0&&before.reference==data.reference[unsigned(before.position-1)]){auto projected=before;projected.has_reference=false;projected.reference=0;return same_record(projected,after);}
 return false;
}
void wire_included(const terminal_payload& original,const graph& whole,const t::model& data){
 const auto actual=terminal_observations(whole,data);
 for(unsigned leaf=0;leaf<data.leaves;++leaf){unsigned expected[128]{},observed[128]{},ec{},oc{};for(unsigned n=0;n<original.count;++n)if(original.rows[n].leaf==leaf)expected[ec++]=n;for(unsigned n=0;n<actual.count;++n)if(actual.rows[n].leaf==leaf)observed[oc++]=n;A388(oc>=ec);for(unsigned n=0;n<ec;++n)A388(same_wire_record(original.rows[expected[n]],actual.rows[observed[oc-ec+n]],data));}
}
void load_owned(const char* path,memory_budget& owner,graph& output){
 static uint8_t bytes[uint64_t{1}<<20];FILE* f=::fopen(path,"rb");A388(f);const auto size=::fread(bytes,1,sizeof bytes,f);A388(size<sizeof bytes&&::feof(f)&&!::ferror(f)&&!::fclose(f));error e{};const load_options options{.memory=&owner};A388(load_native({bytes,size,0},options,output,e)&&finalize_graph(output,options,e));
}
struct clade_row {uint64_t mask{};unsigned degree{};};
unsigned identity(const t::model& model,clade_row (&rows)[t::max_nodes]){unsigned count{};for(unsigned n=0;n<model.count;++n)if(n!=model.ua&&model.node[n].active)rows[count++]={t::members(model,int(n)),model.node[n].degree};for(unsigned n=0;n<count;++n){unsigned best=n;for(unsigned q=n+1;q<count;++q)if(rows[q].mask<rows[best].mask||(rows[q].mask==rows[best].mask&&rows[q].degree<rows[best].degree))best=q;const auto old=rows[n];rows[n]=rows[best];rows[best]=old;}return count;}
void raw_input(graph& g,memory_budget& budget,const t::model& m,bool ambiguous){
 uint64_t strings=m.sites+sizeof(t::identity)-1,changes{};for(unsigned l=0;l<m.leaves;++l){char name[48]{};t::leaf_name(l,name);strings+=::strlen(name);for(unsigned p=0;p<m.sites;++p)changes+=m.leaf(l,p)!=m.reference[p];}
 error e{};load_options options{.memory=&budget};A388(g.initialize({.nodes=m.count,.edges=m.count-1,.mutations=changes+2,.alleles=changes+2+uint64_t(ambiguous),.strings=strings,.samples=m.leaves},options,e));g.root=0;
 for(unsigned n=0;n<m.count;++n){g.nodes[n].source_id=388000+int64_t(n);g.nodes[n].kind=!n?node_kind::ua:m.node[n].leaf>=0?node_kind::leaf:node_kind::inner;}
 uint64_t text{};for(unsigned p=0;p<m.sites;++p)g.strings[text++]=uint8_t("ACGT"[m.reference[p]]);g.reference_sequence={0,m.sites};g.reference_id={text,sizeof(t::identity)-1};for(unsigned c=0;c<sizeof(t::identity)-1;++c)g.strings[text++]=uint8_t(t::identity[c]);
 for(unsigned l=0;l<m.leaves;++l){char name[48]{};t::leaf_name(l,name);const auto size=::strlen(name);g.samples[l]={text,size};for(unsigned c=0;c<size;++c)g.strings[text++]=uint8_t(name[c]);auto& leaf=g.nodes[l+1];leaf.samples_begin=l;leaf.sample_count=1;leaf.compat_sample_present=true;leaf.compat_sample=g.samples[l];}
 uint64_t edge{},mutation{},allele{};
 for(unsigned n=0;n<m.count;++n)for(unsigned c=0;c<m.node[n].degree;++c){const auto child=unsigned(m.node[n].child[c]);auto& link=g.edges[edge];link={.source_id=3880000+int64_t(edge),.parent=n,.child=child,.clade=c,.mutation_begin=mutation,.weight=float(1+edge%7)/8};++edge;
  const auto append=[&](unsigned p,uint8_t parent,uint8_t state,bool extra){g.mutations[mutation++]={.position=int32_t(p+1),.parent=parent,.reference=m.reference[p],.has_reference=true,.alleles_begin=allele,.allele_count=1+uint64_t(extra)};g.alleles[allele++]=state;if(extra)g.alleles[allele++]=m.reference[p];++link.mutation_count;};
  if(m.node[child].leaf>=0){const auto l=unsigned(m.node[child].leaf);for(unsigned p=0;p<m.sites;++p)if(m.leaf(l,p)!=m.reference[p])append(p,m.reference[p],m.leaf(l,p),false);
   if(!l){append(0,m.reference[0],m.leaf(l,0),ambiguous);append(2,m.reference[2],m.reference[2],false);}
  }
 }
 A388(edge==m.count-1&&mutation==changes+2&&allele==changes+2+uint64_t(ambiguous)&&text==strings&&finalize_graph(g,options,e));
}
} // namespace delivery_fixture
