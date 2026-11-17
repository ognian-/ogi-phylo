#include "productive_fixture.hpp"
#include <ogi_phylo/radius_spr_optimizer.hpp>

namespace wide_original {
namespace t=app388;
using namespace ogi_phylo;
constexpr unsigned node_cap=512,leaf_cap=32,degree_cap=32,site_cap=16;
static_assert(leaf_cap<64);
constexpr uint64_t infinity=1000000000,none=UINT64_MAX;
struct vertex {int parent{-1},leaf{-1};unsigned degree{};int child[degree_cap]{};bool active{};};
struct model {
  vertex node[node_cap]{};
  unsigned count{},leaves{},sites{},ua{};
  uint8_t reference[site_cap]{},boundary[site_cap]{},observation[leaf_cap][site_cap]{};
  model(unsigned n=0,unsigned p=0):count{n+1},leaves{n},sites{p}{
    A388(n<=leaf_cap&&p<=site_cap);node[0].active=true;
    for(unsigned l=0;l<n;++l){node[l+1].active=true;node[l+1].leaf=int(l);}
  }
  int join(const int* children,unsigned n){
    A388(count<node_cap&&n>=2&&n<=degree_cap);const auto out=int(count++);
    node[unsigned(out)].active=true;node[unsigned(out)].degree=n;
    for(unsigned c=0;c<n;++c){A388(children[c]>=0&&unsigned(children[c])<unsigned(out));
      node[unsigned(out)].child[c]=children[c];node[unsigned(children[c])].parent=out;}
    return out;
  }
  int pair(int a,int b){const int children[]{a,b};return join(children,2);}
  void finish(int root){A388(root>=0&&unsigned(root)<count);node[ua].degree=1;
    node[ua].child[0]=root;node[unsigned(root)].parent=int(ua);}
};
struct objective {uint64_t total{},ua{};};
// Dense Sankoff rows derive only from concrete literal terminal observations.
void inside(const model& m,unsigned n,unsigned p,uint64_t (&cost)[node_cap][4],bool (&ready)[node_cap]){
  A388(n<m.count&&m.node[n].active);if(ready[n])return;const auto& v=m.node[n];
  if(v.leaf>=0){A388(unsigned(v.leaf)<m.leaves&&m.observation[unsigned(v.leaf)][p]<4);
    for(unsigned s=0;s<4;++s)cost[n][s]=s==m.observation[unsigned(v.leaf)][p]?0:infinity;
  }else{
    A388(v.degree>=2&&v.degree<=degree_cap);
    for(unsigned c=0;c<v.degree;++c)inside(m,unsigned(v.child[c]),p,cost,ready);
    for(unsigned s=0;s<4;++s){uint64_t sum{};
      for(unsigned c=0;c<v.degree;++c){uint64_t best=infinity;
        for(unsigned q=0;q<4;++q){const auto value=cost[unsigned(v.child[c])][q]+uint64_t(s!=q);if(value<best)best=value;}
        sum=t::add(sum,best);}cost[n][s]=sum;}
  }ready[n]=true;
}
uint8_t inside_mask(const model& m,unsigned n,unsigned p){
  uint64_t cost[node_cap][4]{};bool ready[node_cap]{};inside(m,n,p,cost,ready);
  uint64_t minimum=infinity;uint8_t mask{};
  for(unsigned s=0;s<4;++s)if(cost[n][s]<minimum)minimum=cost[n][s];
  for(unsigned s=0;s<4;++s)if(cost[n][s]==minimum)mask|=uint8_t(1u<<s);
  A388(mask);return mask;
}
objective score(const model& m){
  A388(m.ua<m.count&&m.node[m.ua].active&&m.node[m.ua].degree==1);objective out{};
  for(unsigned p=0;p<m.sites;++p){uint64_t cost[node_cap][4]{};bool ready[node_cap]{};
    const auto root=unsigned(m.node[m.ua].child[0]);inside(m,root,p,cost,ready);
    uint64_t minimum=infinity;uint8_t mask{};
    for(unsigned s=0;s<4;++s)if(cost[root][s]<minimum)minimum=cost[root][s];
    for(unsigned s=0;s<4;++s)if(cost[root][s]==minimum)mask|=uint8_t(1u<<s);
    A388(mask&&minimum<infinity&&m.boundary[p]<4);
    const auto fixed=uint64_t(!(mask&(1u<<m.boundary[p])));
    out.total=t::add(out.total,minimum+fixed);out.ua+=fixed;
  }return out;
}
struct assignment {
  uint8_t base[node_cap][site_cap]{};
  void derive(const model& m){
    for(unsigned p=0;p<m.sites;++p){base[m.ua][p]=m.boundary[p];
      uint64_t cost[node_cap][4]{};bool ready[node_cap]{};
      inside(m,unsigned(m.node[m.ua].child[0]),p,cost,ready);
      const auto visit=[&](auto&& self,unsigned n,uint8_t parent)->void{
        uint64_t minimum=infinity;
        for(unsigned s=0;s<4;++s)if(cost[n][s]<minimum)minimum=cost[n][s];
        uint8_t chosen=4;for(unsigned s=0;s<4;++s)if(cost[n][s]==minimum){
          if(chosen==4)chosen=uint8_t(s);if(s==parent)chosen=parent;}
        A388(chosen<4);base[n][p]=chosen;
        if(m.node[n].leaf>=0)A388(chosen==m.observation[unsigned(m.node[n].leaf)][p]);
        for(unsigned c=0;c<m.node[n].degree;++c)self(self,unsigned(m.node[n].child[c]),chosen);
      };visit(visit,unsigned(m.node[m.ua].child[0]),m.boundary[p]);
    }
    objective edges{};for(unsigned p=0;p<m.sites;++p){
      for(unsigned n=0;n<m.count;++n)if(n!=m.ua&&m.node[n].active){
        A388(m.node[n].parent>=0);edges.total+=base[n][p]!=base[unsigned(m.node[n].parent)][p];}
      edges.ua+=base[unsigned(m.node[m.ua].child[0])][p]!=m.boundary[p];}
    const auto optimum=score(m);A388(edges.total==optimum.total&&edges.ua==optimum.ua);
  }
};
bool descendant(const model& m,unsigned ancestor,unsigned at){
  for(int n=int(at);n>=0;n=m.node[unsigned(n)].parent)if(unsigned(n)==ancestor)return true;
  return false;
}
uint64_t distance(const model& m,unsigned a,unsigned b){
  bool seen[node_cap]{};for(int n=int(a);n>=0;n=m.node[unsigned(n)].parent)seen[unsigned(n)]=true;
  int common=int(b);while(common>=0&&!seen[unsigned(common)])common=m.node[unsigned(common)].parent;
  A388(common>=0);uint64_t out{};
  for(int n=int(a);n!=common;n=m.node[unsigned(n)].parent)++out;
  for(int n=int(b);n!=common;n=m.node[unsigned(n)].parent)++out;return out;
}
bool proper(const model& m,unsigned n){
  return n<m.count&&m.node[n].active&&n!=m.ua&&n!=unsigned(m.node[m.ua].child[0])&&m.node[n].parent>=0;
}
bool allowed(const model& m,unsigned source,unsigned destination,uint64_t radius){
  if(!proper(m,source)||!proper(m,destination)||descendant(m,source,destination)||
     descendant(m,destination,source))return false;
  const auto parent=unsigned(m.node[source].parent);A388(m.node[parent].degree>=2);
  if(m.node[parent].degree==2&&(destination==parent||m.node[destination].parent==int(parent)))return false;
  return distance(m,source,destination)<=radius+1;
}
void replace(model& m,unsigned parent,unsigned old,unsigned next){
  bool found{};for(unsigned c=0;c<m.node[parent].degree;++c)if(m.node[parent].child[c]==int(old)){
    m.node[parent].child[c]=int(next);found=true;}
  A388(found);m.node[next].parent=int(parent);
}
bool edit(const model& original,unsigned source,unsigned destination,model& out){
  if(!proper(original,source)||!proper(original,destination)||descendant(original,source,destination))return false;
  const auto parent=unsigned(original.node[source].parent);
  const bool suppress=original.node[parent].degree==2;
  if(suppress&&(destination==parent||original.node[destination].parent==int(parent)))return false;
  out=original;auto& p=out.node[parent];unsigned position{};
  while(position<p.degree&&p.child[position]!=int(source))++position;A388(position<p.degree);
  for(unsigned c=position+1;c<p.degree;++c)p.child[c-1]=p.child[c];--p.degree;
  if(suppress){A388(p.degree==1&&p.parent>=0);replace(out,unsigned(p.parent),parent,unsigned(p.child[0]));p.active=false;}
  const auto target_parent=out.node[destination].parent;A388(target_parent>=0);
  const auto graft=out.pair(int(source),int(destination));
  replace(out,unsigned(target_parent),destination,unsigned(graft));return true;
}
struct exhaustive_result {uint64_t total{},ua{},legal{},binary{},surviving{};bool improving{};};
exhaustive_result exhaustive(const model& m,uint64_t radius){
  const auto baseline=score(m);exhaustive_result out{baseline.total,baseline.ua};
  for(unsigned source=0;source<m.count;++source)for(unsigned destination=0;destination<m.count;++destination)
    if(allowed(m,source,destination,radius)){
      model candidate{};A388(edit(m,source,destination,candidate));const auto value=score(candidate);++out.legal;
      if(m.node[unsigned(m.node[source].parent)].degree==2)++out.binary;else ++out.surviving;
      if(value.total<out.total){out.improving=true;out.total=value.total;out.ua=value.ua;}
    }return out;
}
uint64_t members(const model& m,unsigned n){
  if(m.node[n].leaf>=0){A388(unsigned(m.node[n].leaf)<leaf_cap);return uint64_t{1}<<unsigned(m.node[n].leaf);}
  uint64_t out{};for(unsigned c=0;c<m.node[n].degree;++c)out|=members(m,unsigned(m.node[n].child[c]));return out;
}
void same_topology(const model& a,const model& b){
  A388(a.leaves==b.leaves);unsigned ac{},bc{};
  for(unsigned n=0;n<a.count;++n)if(n!=a.ua&&a.node[n].active){++ac;bool found{};
    for(unsigned q=0;q<b.count;++q)if(q!=b.ua&&b.node[q].active&&a.node[n].degree==b.node[q].degree&&members(a,n)==members(b,q))found=true;
    A388(found);}
  for(unsigned n=0;n<b.count;++n)if(n!=b.ua)bc+=b.node[n].active;A388(ac==bc);
}
model deep_case(bool nonreference=false){
  model m{24,5};int block[6]{};
  for(unsigned b=0;b<6;++b)block[b]=m.pair(m.pair(int(4*b+1),int(4*b+2)),m.pair(int(4*b+3),int(4*b+4)));
  m.finish(m.pair(m.pair(m.pair(block[0],block[1]),block[2]),m.pair(m.pair(block[3],block[4]),block[5])));
  for(unsigned l=0;l<m.leaves;++l){const auto profile=l/4;
    m.observation[l][0]=m.observation[l][1]=(profile==0||profile==2)?1:0;
    m.observation[l][2]=(profile==3||profile==5)?1:0;
    m.observation[l][3]=2;m.observation[l][4]=1;}
  if(nonreference)m.boundary[3]=m.boundary[4]=2;
  const auto value=score(m);A388(value.total==(nonreference?7u:8u)&&value.ua==(nonreference?1u:2u));return m;
}
model mask_case(){
  model m{30,16};int children[24]{};for(unsigned n=0;n<24;++n)children[n]=int(n+1);
  int root=m.join(children,24);for(unsigned l=24;l<m.leaves;++l)root=m.pair(root,int(l+1));m.finish(root);
  for(unsigned mask=1;mask<16;++mask){const auto p=mask-1;m.reference[p]=m.boundary[p]=uint8_t(mask%4);
    unsigned symbols[4]{},count{};for(unsigned s=0;s<4;++s)if(mask&(1u<<s))symbols[count++]=s;
    for(unsigned l=0;l<24;++l)m.observation[l][p]=uint8_t(symbols[l%count]);
    for(unsigned l=24;l<m.leaves;++l)m.observation[l][p]=m.reference[p];
    A388(inside_mask(m,31,p)==mask);}
  m.reference[15]=m.boundary[15]=3;for(unsigned l=0;l<m.leaves;++l)m.observation[l][15]=3;
  A388(inside_mask(m,31,15)==8&&m.node[31].degree==24);return m;
}
unsigned rank(const graph& g,const node& leaf,unsigned leaves){
  A388(leaf.kind==node_kind::leaf);text_ref name{};
  if(leaf.sample_count){A388(leaf.sample_count==1&&leaf.samples_begin<g.plan.samples);name=g.samples[leaf.samples_begin];}
  else{A388(leaf.compat_sample_present);name=leaf.compat_sample;}
  unsigned n{};while(n<leaves&&!delivery_fixture::name_equal(g,name,n))++n;A388(n<leaves);return n;
}
model from_graph(const graph& g,const model& literal){
  A388(g.finalized&&g.plan.nodes<=node_cap&&g.root<g.plan.nodes);
  model out=literal;out.count=unsigned(g.plan.nodes);out.ua=unsigned(g.root);for(auto& n:out.node)n={};
  for(unsigned n=0;n<out.count;++n){auto& v=out.node[n];v.active=true;
    if(g.nodes[n].kind==node_kind::leaf)v.leaf=int(rank(g,g.nodes[n],literal.leaves));
    A388(g.nodes[n].outgoing_begin<=g.outgoing.size()&&
      g.nodes[n].outgoing_count<=g.outgoing.size()-g.nodes[n].outgoing_begin&&g.nodes[n].outgoing_count<=degree_cap);
    v.degree=unsigned(g.nodes[n].outgoing_count);
    for(unsigned c=0;c<v.degree;++c){const auto eid=g.outgoing[g.nodes[n].outgoing_begin+c];A388(eid<g.edges.size());
      const auto& e=g.edges[eid];A388(e.parent==n&&e.child<out.count);
      v.child[c]=int(e.child);out.node[e.child].parent=int(n);}
  }return out;
}
void assigned(const graph& g,const model& literal){
  A388(g.finalized&&g.root<g.nodes.size()&&g.nodes[g.root].kind==node_kind::ua);
  A388(g.reference_sequence.size==literal.sites&&g.reference_sequence.offset<=g.plan.strings&&
       g.reference_sequence.size<=g.plan.strings-g.reference_sequence.offset);
  A388(g.reference_id.size==sizeof(t::identity)-1&&g.reference_id.offset<=g.plan.strings&&
       g.reference_id.size<=g.plan.strings-g.reference_id.offset);
  for(unsigned p=0;p<literal.sites;++p)A388(g.strings[g.reference_sequence.offset+p]==uint8_t("ACGT"[literal.reference[p]]));
  for(unsigned c=0;c<sizeof(t::identity)-1;++c)A388(g.strings[g.reference_id.offset+c]==uint8_t(t::identity[c]));
  bool seen[leaf_cap]{};unsigned leaves{};
  for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){
    const auto l=rank(g,g.nodes[n],literal.leaves);A388(!seen[l]);seen[l]=true;++leaves;}
  A388(leaves==literal.leaves);const auto tree=from_graph(g,literal);assignment proof{};proof.derive(tree);
  for(unsigned n=0;n<tree.count;++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry entry{};uint64_t count{};
    for(unsigned p=0;p<literal.sites;++p)if(proof.base[n][p]!=literal.reference[p]){
      A388(g.genome_storage.next(cursor,entry)&&entry.position==int32_t(p+1)&&entry.base==proof.base[n][p]);++count;}
    A388(!g.genome_storage.next(cursor,entry)&&count==g.nodes[n].genome.count);
  }
  for(uint64_t i=0;i<g.edges.size();++i){const auto& e=g.edges[i];A388(e.parent<tree.count&&e.child<tree.count);
    A388(e.mutation_begin<=g.mutations.size()&&e.mutation_count<=g.mutations.size()-e.mutation_begin);
    uint8_t composed[site_cap]{};for(unsigned p=0;p<literal.sites;++p)composed[p]=proof.base[e.parent][p];
    for(uint64_t k=0;k<e.mutation_count;++k){const auto& change=g.mutations[e.mutation_begin+k];
      A388(change.position>=1&&uint64_t(change.position)<=literal.sites&&change.allele_count==1&&change.alleles_begin<g.alleles.size());
      const auto p=unsigned(change.position-1);
      A388(change.parent==proof.base[e.parent][p]&&g.alleles[change.alleles_begin]==proof.base[e.child][p]);
      if(change.has_reference)A388(change.reference==literal.reference[p]);
      composed[p]=uint8_t(g.alleles[change.alleles_begin]);}
    for(unsigned p=0;p<literal.sites;++p)A388(composed[p]==proof.base[e.child][p]);
  }
}
void build(graph& g,memory_budget& owner,memory_budget& temporary,const model& data){
  assignment proof{};proof.derive(data);uint64_t strings=data.sites+sizeof(t::identity)-1,changes{};
  for(unsigned l=0;l<data.leaves;++l){char name[48]{};t::leaf_name(l,name);strings+=::strlen(name);}
  for(unsigned n=0;n<data.count;++n)for(unsigned c=0;c<data.node[n].degree;++c)for(unsigned p=0;p<data.sites;++p)
    changes+=proof.base[n][p]!=proof.base[unsigned(data.node[n].child[c])][p];
  {
    t::model seed{1,data.sites};seed.finish(1);
    for(unsigned p=0;p<data.sites;++p){seed.reference[p]=seed.boundary[p]=data.reference[p];seed.state[0][p]=data.boundary[p];}
    graph donor{};t::build_graph(donor,temporary,seed);error e{};
    load_options options{.memory=&owner,.root_boundary={&donor.genome_storage,donor.nodes[1].genome}};
    A388(g.initialize({.nodes=data.count,.edges=data.count-1,.mutations=changes,.alleles=changes,.strings=strings,.samples=data.leaves},options,e));
    g.root=0;for(unsigned n=0;n<data.count;++n){A388(data.node[n].active);g.nodes[n].source_id=487000+int64_t(n);
      g.nodes[n].kind=!n?node_kind::ua:data.node[n].leaf>=0?node_kind::leaf:node_kind::inner;}
    uint64_t text{};for(unsigned p=0;p<data.sites;++p)g.strings[text++]=uint8_t("ACGT"[data.reference[p]]);
    g.reference_sequence={0,data.sites};g.reference_id={text,sizeof(t::identity)-1};
    for(unsigned c=0;c<sizeof(t::identity)-1;++c)g.strings[text++]=uint8_t(t::identity[c]);
    for(unsigned l=0;l<data.leaves;++l){char name[48]{};t::leaf_name(l,name);const auto length=::strlen(name);
      g.samples[l]={text,length};for(size_t c=0;c<length;++c)g.strings[text++]=uint8_t(name[c]);
      g.nodes[l+1].samples_begin=l;g.nodes[l+1].sample_count=1;g.nodes[l+1].compat_sample_present=true;g.nodes[l+1].compat_sample=g.samples[l];}
    uint64_t edge{},mutation{};
    for(unsigned n=0;n<data.count;++n)for(unsigned c=0;c<data.node[n].degree;++c){const auto child=unsigned(data.node[n].child[c]);auto& link=g.edges[edge];
      link={.source_id=4870000+int64_t(edge),.parent=n,.child=child,.clade=c,.mutation_begin=mutation,.weight=float(1+edge%7)/8};++edge;
      for(unsigned p=0;p<data.sites;++p)if(proof.base[n][p]!=proof.base[child][p]){
        g.mutations[mutation]={.position=int32_t(p+1),.parent=proof.base[n][p],.reference=data.reference[p],.has_reference=true,.alleles_begin=mutation,.allele_count=1};
        g.alleles[mutation++]=proof.base[child][p];++link.mutation_count;}}
    A388(edge==data.count-1&&mutation==changes&&text==strings&&finalize_graph(g,options,e));
  }
  A388(!temporary.current());assigned(g,data);
}
model from_work(const working_tree& main,const graph& source,const model& literal,bool initial){
  A388(main.usable()&&!main.trial_pending()&&main.node_slots()<=node_cap&&main.root()<main.node_slots()&&main.source()==&source);
  model out=literal;out.count=unsigned(main.node_slots());out.ua=unsigned(main.root());for(auto& n:out.node)n={};
  uint64_t mapping[node_cap]{};for(auto& n:mapping)n=none;unsigned active{};
  for(unsigned n=0;n<out.count;++n){const auto& actual=main.node_at(n);if(!actual.active)continue;++active;
    auto& target=out.node[n];target.active=true;
    A388(actual.source_node<source.plan.nodes||actual.kind==node_kind::inner);
    if(actual.kind==node_kind::leaf)target.leaf=int(rank(source,source.nodes[actual.source_node],literal.leaves));
    if(initial){A388(actual.source_node<literal.count&&mapping[actual.source_node]==none);mapping[actual.source_node]=n;
      A388(target.leaf==literal.node[actual.source_node].leaf&&actual.kind==source.nodes[actual.source_node].kind);}
    A388(actual.child_count<=degree_cap);target.degree=unsigned(actual.child_count);auto edge=actual.first_child;
    for(unsigned c=0;c<target.degree;++c){A388(edge<main.edge_slots());const auto& link=main.edge_at(edge);
      A388(link.active&&link.parent==n&&link.child<out.count&&main.node_at(link.child).active);
      target.child[c]=int(link.child);out.node[link.child].parent=int(n);edge=link.next;}
    A388(edge==spr_no_id);
  }
  A388(active==main.live_node_count());
  if(initial){A388(active==literal.count&&mapping[literal.ua]==out.ua);
    for(unsigned n=0;n<literal.count;++n){A388(mapping[n]!=none);const auto& current=out.node[mapping[n]];const auto& expected=literal.node[n];
      A388(current.degree==expected.degree);
      for(unsigned c=0;c<expected.degree;++c){bool found{};
        for(unsigned q=0;q<current.degree;++q)found|=current.child[q]==int(mapping[unsigned(expected.child[c])]);A388(found);}}
    same_topology(out,literal);}
  return out;
}
struct audit {
  model current{};uint64_t radius{},count{},suppressed{},surviving{},elapsed{};
  static void accepted(void* pointer,const radius_spr_optimizer_accepted_event& event)noexcept{
    auto& a=*static_cast<audit*>(pointer);
    A388(event.ordinal==a.count+1&&event.elapsed_ns>=a.elapsed&&!event.neutral&&!event.pulse);
    A388(event.move.src<a.current.count&&event.move.dst<a.current.count&&
      allowed(a.current,unsigned(event.move.src),unsigned(event.move.dst),a.radius));
    const auto before=score(a.current);
    A388(event.before_score==before.total&&event.before_ua_score==before.ua);
    // The first FULL batch contains every proper source in these bounded trees.
    // Its joined winner must attain the independently exhaustive initial minimum.
    if(!a.count){const auto best=exhaustive(a.current,a.radius);A388(best.improving&&event.score==best.total);}
    const auto parent=unsigned(a.current.node[event.move.src].parent);
    A388(event.move.old_parent==parent&&
      event.move.old_destination_parent==uint64_t(a.current.node[event.move.dst].parent));
    const bool suppressed=a.current.node[parent].degree==2;A388(event.move.suppressed==suppressed);
    model next{};A388(edit(a.current,unsigned(event.move.src),unsigned(event.move.dst),next));
    const auto local=a.current.count;A388(event.move.new_parent>=local&&event.move.new_parent<node_cap);
    if(event.move.new_parent!=local){const auto fresh=next.node[local];next.node[local]={};
      next.node[event.move.new_parent]=fresh;next.count=unsigned(event.move.new_parent+1);
      for(unsigned n=0;n<next.count;++n)if(next.node[n].active){
        if(next.node[n].parent==int(local))next.node[n].parent=int(event.move.new_parent);
        for(unsigned c=0;c<next.node[n].degree;++c)
          if(next.node[n].child[c]==int(local))next.node[n].child[c]=int(event.move.new_parent);}}
    const auto after=score(next);
    A388(after.total<before.total&&after.total==event.score&&after.ua==event.ua_score);
    a.current=next;a.elapsed=event.elapsed_ns;++a.count;if(suppressed)++a.suppressed;else ++a.surviving;
  }
};
struct run_result {
  model final{};objective value{};radius_spr_optimizer_report report{};
  uint64_t accepts{},suppressed{},surviving{};
};
run_result run(const graph& source,const model& literal,uint64_t radius,
               graph& output,memory_budget& output_owner,bool capped=false,bool wide=false){
  memory_budget controller{32*t::mib},working{128*t::mib};
  memory_budget score0{64*t::mib},score1{64*t::mib},score2{64*t::mib},score3{64*t::mib},independent{64*t::mib};
  run_result result{};
  {
    sampling_executor executor{};error e{};
    sampling_batch_options batch{.memory=&controller,.workers=4,.aggregate_owned_bytes=uint64_t{1}<<30};
    A388(executor.initialize(64,batch,e));working_tree main{};auto loading=t::work_options(working,source);
    const uint64_t commits=capped?1:256;uint64_t measured_initial_slots{};
    if(capped){
      {working_tree measured{};A388(measured.initialize(source,t::work_options(working,source),e,{commits}));
        measured_initial_slots=measured.node_slots();}
      A388(!working.current());loading.max_nodes=t::add(measured_initial_slots,commits);
    }
    A388(main.initialize(source,loading,e,{commits}));
    if(capped)A388(main.node_slots()==measured_initial_slots);
    audit observed{};observed.current=from_work(main,source,literal,true);observed.radius=radius;
    radius_spr_optimizer_lane lanes[]{{&score0},{&score1},{&score2},{&score3}};
    radius_spr_optimizer_job job{};job.working=&main;job.algorithm=t::algorithm(0,2);
    job.algorithm.numeric_source_removal=true;job.algorithm.max_node_site_work=100000000000;
    job.operation.radius=radius;job.operation.max_radius=0;
    job.operation.max_passes=256;job.operation.max_commits=commits;job.operation.source_batch=64;
    job.operation.max_source_visits=1000000;job.operation.max_pairs=50000000;
    job.operation.max_publication_work=1000000000;job.operation.max_scan_ns=0;
    job.operation.new_graft_tail=false;job.operation.include_ancestors=false;
    job.operation.normalize_zero_edges=false;job.operation.neutral_pulses=0;
    job.operation.wide_regions=wide;
    job.lanes=lanes;job.lane_count=4;job.output=&output;
    job.output_options={.memory=&output_owner,.root_boundary=main.boundary()};
    job.accepted=audit::accepted;job.accepted_context=&observed;
    uint64_t initial_sources{};for(unsigned n=0;n<observed.current.count;++n)initial_sources+=proper(observed.current,n);
    A388(initial_sources<job.operation.source_batch);
    A388(executor.run_radius_spr_optimizer(job,e)&&job.status==sampling_job_status::succeeded);
    result.report=job.report;
    A388(job.report.score_known&&job.report.published&&!main.trial_pending()&&
      job.report.accepted_moves==observed.count&&job.report.promotions>=observed.count&&
      !job.report.neutral_commits&&job.report.strict_improvements==observed.count);
    A388(job.report.sources_visited<=job.operation.max_source_visits&&
      job.report.pairs_considered<=job.operation.max_pairs&&job.report.accepted_moves<=commits&&
      job.report.passes_started<=job.operation.max_passes&&
      t::add(job.report.normalization_work,job.report.materialization_work)<=job.operation.max_publication_work);
    A388(!job.report.normalization_contractions&&!job.report.graft_tail_sources&&
      !job.report.ancestor_accepted_moves&&!job.report.radius_growths);
    result.final=from_work(main,source,literal,false);
    same_topology(result.final,observed.current);result.value=score(result.final);
    const auto initial=score(literal);
    A388(job.report.initial_score==initial.total&&job.report.initial_ua_score==initial.ua&&
      job.report.score==result.value.total&&job.report.ua_score==result.value.ua);
    working_fitch_metrics dense{};
    A388(score_working_tree(main,independent,t::algorithm(3),dense,e)&&
      dense.score==result.value.total&&dense.ua_score==result.value.ua&&!independent.current());
    result.accepts=observed.count;result.suppressed=observed.suppressed;result.surviving=observed.surviving;
    if(capped)A388(observed.count==1&&job.report.stop==radius_spr_optimizer_stop::commit_limit&&
      !job.report.completed&&!job.report.converged&&main.node_slots()<=loading.max_nodes);
    else{
      A388(job.report.stop==radius_spr_optimizer_stop::full_plateau&&
        job.report.completed&&job.report.converged&&job.report.full_passes);
      const auto complete=exhaustive(result.final,radius);
      A388(!complete.improving&&complete.total==result.value.total);
    }
    executor.stop();
  }
  A388(!controller.current()&&!working.current()&&!score0.current()&&!score1.current()&&
    !score2.current()&&!score3.current()&&!independent.current());
  A388(output.memory==&output_owner&&output_owner.current());
  assigned(output,literal);same_topology(from_graph(output,literal),result.final);
  ::printf("Wide Original wide=%u radius=%llu capped=%u initial=%llu final=%llu UA=%llu accepts=%llu suppressed=%llu surviving=%llu regions=%llu skipped=%llu\n",
    unsigned(wide),(unsigned long long)radius,unsigned(capped),(unsigned long long)score(literal).total,
    (unsigned long long)result.value.total,(unsigned long long)result.value.ua,
    (unsigned long long)result.accepts,(unsigned long long)result.suppressed,
    (unsigned long long)result.surviving,(unsigned long long)result.report.regions_pruned,
    (unsigned long long)result.report.pairs_region_skipped);
  return result;
}
struct identity_row {uint64_t clade{};unsigned degree{};};
unsigned identity(const model& m,identity_row (&rows)[node_cap]){
  unsigned count{};for(unsigned n=0;n<m.count;++n)if(n!=m.ua&&m.node[n].active)
    rows[count++]={members(m,n),m.node[n].degree};
  for(unsigned n=0;n<count;++n){unsigned best=n;
    for(unsigned q=n+1;q<count;++q)if(rows[q].clade<rows[best].clade||
      (rows[q].clade==rows[best].clade&&rows[q].degree<rows[best].degree))best=q;
    const auto old=rows[n];rows[n]=rows[best];rows[best]=old;}
  return count;
}
void file_path(char (&out)[1024],const char* directory,unsigned which,uint64_t radius,bool wide,const char* suffix){
  const auto n=::snprintf(out,sizeof out,"%s/wide-%u-r%llu-w%u.%s",directory,which,(unsigned long long)radius,unsigned(wide),suffix);
  A388(n>0&&size_t(n)<sizeof out);
}
void load_owned(const char* path,memory_budget& owner,graph& loaded){
  static uint8_t bytes[uint64_t{1}<<20];FILE* f=::fopen(path,"rb");A388(f);
  const auto count=::fread(bytes,1,sizeof bytes,f);
  A388(count<sizeof bytes&&::feof(f)&&!::ferror(f)&&!::fclose(f));
  error e{};const load_options loading{.memory=&owner};
  A388(load_native({bytes,count,0},loading,loaded,e)&&finalize_graph(loaded,loading,e));
}
void check_geometry(){
  const auto deep=deep_case();
  const auto r4=exhaustive(deep,4),r8=exhaustive(deep,8),all=exhaustive(deep,64);
  A388(r4.legal<r8.legal&&r8.legal<all.legal&&r4.improving&&r8.improving&&all.improving&&all.total>5);
  const auto poly=mask_case();const auto p=exhaustive(poly,4);
  A388(p.improving&&p.binary&&p.surviving);
}
void complete_and_save(const char* directory,unsigned which,uint64_t radius,bool wide){
  t::phase="Wide Original CURRENT edits/full legal final neighborhood/owned normal save";
  const auto literal=which?mask_case():deep_case();
  memory_budget source{64*t::mib},temporary{64*t::mib},owner{64*t::mib},writer{2*t::mib};
  run_result expected{};char path[1024]{},receipt[1024]{};
  file_path(path,directory,which,radius,wide,"pb");file_path(receipt,directory,which,radius,wide,"identity");
  {
    graph whole{};
    {
      graph input{};build(input,source,temporary,literal);expected=run(input,literal,radius,whole,owner,false,wide);
      A388(expected.accepts&&expected.value.total<score(literal).total);
      if(!which)A388(expected.accepts>=2&&expected.suppressed>=2&&expected.value.total==5&&expected.value.ua==2);
      else A388(expected.surviving);
      assigned(input,literal);
    }
    A388(!source.current()&&!temporary.current());
    assigned(whole,literal);same_topology(from_graph(whole,literal),expected.final);
    error e{};native_save_metrics saved{};
    A388(save_native(whole,path,writer,e,saved)&&saved.bytes_written&&
      saved.bytes_written==saved.encoded_bytes&&!writer.current());
    identity_row rows[node_cap]{};const auto count=identity(expected.final,rows);
    FILE* f=::fopen(receipt,"wx");
    A388(f&&::fprintf(f,"WideOrdinary2 %u %llu %u %llu %llu %u\n",which,(unsigned long long)radius,unsigned(wide),
      (unsigned long long)expected.value.total,(unsigned long long)expected.value.ua,count)>0);
    for(unsigned n=0;n<count;++n)A388(::fprintf(f,"%llu %u\n",(unsigned long long)rows[n].clade,rows[n].degree)>0);
    A388(!::fclose(f));
  }
  A388(!owner.current()&&!writer.current());
  {
    graph loaded{};load_owned(path,owner,loaded);assigned(loaded,literal);
    const auto actual=from_graph(loaded,literal);same_topology(actual,expected.final);
    const auto value=score(actual);A388(value.total==expected.value.total&&value.ua==expected.value.ua);
  }
  A388(!owner.current());
}
void nonreference_and_cap(bool wide){
  t::phase="Wide Original meaningful nonreference fixed UA and truthful one-edit stop";
  const auto nonreference=deep_case(true);auto wrong=nonreference;
  for(unsigned p=0;p<wrong.sites;++p)wrong.boundary[p]=wrong.reference[p];
  A388(score(nonreference).total==7&&score(nonreference).ua==1&&score(wrong).total==8&&score(wrong).ua==2);
  memory_budget source{64*t::mib},temporary{64*t::mib},owner{64*t::mib};
  {
    graph whole{};
    {
      graph input{};build(input,source,temporary,nonreference);A388(input.nodes[input.root].genome.count==2);
      const auto r=run(input,nonreference,8,whole,owner,false,wide);A388(r.accepts>=2&&r.value.total==4&&r.value.ua==1);
    }
    A388(!source.current()&&!temporary.current());assigned(whole,nonreference);
    A388(whole.nodes[whole.root].genome.count==2);
  }
  A388(!owner.current());const auto ordinary=deep_case();
  {
    graph input{},whole{};build(input,source,temporary,ordinary);
    const auto r=run(input,ordinary,64,whole,owner,true,wide);
    A388(r.accepts==1&&r.suppressed==1&&r.value.total>5);assigned(input,ordinary);
  }
  A388(!source.current()&&!temporary.current()&&!owner.current());
}
void fresh(const char* directory,unsigned which,uint64_t radius,bool wide){
  t::phase="Wide Original fresh normal reload/exact identity and full legal closure";
  const auto literal=which?mask_case():deep_case();char path[1024]{},receipt[1024]{};
  file_path(path,directory,which,radius,wide,"pb");file_path(receipt,directory,which,radius,wide,"identity");
  FILE* f=::fopen(receipt,"r");A388(f);char tag[32]{};unsigned kind{},mode{},count{};
  unsigned long long r{},total{},ua{};
  A388(::fscanf(f,"%31s %u %llu %u %llu %llu %u",tag,&kind,&r,&mode,&total,&ua,&count)==7&&
    !::strcmp(tag,"WideOrdinary2")&&kind==which&&r==radius&&mode==unsigned(wide)&&count&&count<node_cap);
  identity_row expected[node_cap]{};
  for(unsigned n=0;n<count;++n){unsigned long long clade{};
    A388(::fscanf(f,"%llu %u",&clade,&expected[n].degree)==2&&clade&&
      clade<(uint64_t{1}<<literal.leaves)&&expected[n].degree<=degree_cap);expected[n].clade=clade;}
  char extra{};A388(::fscanf(f," %c",&extra)==EOF&&!::ferror(f)&&!::fclose(f));
  memory_budget owner{64*t::mib};
  {
    graph loaded{};load_owned(path,owner,loaded);assigned(loaded,literal);
    const auto actual=from_graph(loaded,literal);const auto value=score(actual);
    A388(value.total==total&&value.ua==ua&&value.total<score(literal).total);
    if(!which)A388(value.total==5&&value.ua==2);
    identity_row rows[node_cap]{};A388(identity(actual,rows)==count);
    for(unsigned n=0;n<count;++n)A388(rows[n].clade==expected[n].clade&&rows[n].degree==expected[n].degree);
    A388(!exhaustive(actual,radius).improving);
  }
  A388(!owner.current());
}
} // namespace wide_original
int main(int argc,char** argv){
  A388(argc==2||(argc==3&&!::strcmp(argv[2],"fresh")));const uint64_t radii[]{4,8,64};
  if(argc==3){for(unsigned wide=0;wide<2;++wide)for(unsigned which=0;which<2;++which)
    for(auto r:radii)wide_original::fresh(argv[1],which,r,wide!=0);}
  else{
    wide_original::check_geometry();
    for(unsigned wide=0;wide<2;++wide){
      for(unsigned which=0;which<2;++which)for(auto r:radii)wide_original::complete_and_save(argv[1],which,r,wide!=0);
      wide_original::nonreference_and_cap(wide!=0);
    }
  }
  return 0;
}
