#pragma once
// New App367 originals. The copied closed fixtures supply topology transport
// and legal SPR geometry only; all new objective answers use raw masks below.
#include "closed/app366/app366_fixture.hpp"
#include "closed/app364/app364_oracle.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/rs_local_spr_session.hpp>
#include <sys/stat.h>

namespace app367 {
using namespace ogi_phylo;
namespace c=app366; namespace old=local357; namespace b=descent358;
namespace p=protected360; namespace l=ogi_phylo::larch3;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20,work=1000000000,inf=uint64_t{1}<<48;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* s,int line){fprintf(stderr,"app367:%d %s phase=%s\n",line,s,phase);abort();}
#define CHECK367(x) do{if(!(x))::app367::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t z){CHECK367(z<=none-a);return a+z;}
inline uint64_t multiply(uint64_t a,uint64_t z){CHECK367(!a||z<=none/a);return a*z;}
struct row {uint64_t state[4]{};};
inline uint64_t minimum(const row& r){uint64_t v=inf;for(auto x:r.state)if(x<v)v=x;return v;}
struct objective {uint64_t total{},ua{};};

// 24 declared patterns, with all four reference states in each group. Group3
// deliberately repeats group0 under distinct weights. Groups1/4 have ambiguous
// root minimizers; group4 always excludes the reference. Groups2/5 exercise
// local invariant intersections against a different complete outside carrier.
struct data {
 static constexpr unsigned patterns=24; bool all_invariant{};
 uint64_t weights[patterns]{};
 explicit data(bool invariant=false):all_invariant{invariant}{for(unsigned k=0;k<patterns;++k)weights[k]=1+(k*11)%17;weights[0]=131;}
 uint64_t sites()const{uint64_t n{};for(auto w:weights)n=add(n,w);return n;}
 unsigned pattern(uint64_t site)const{for(unsigned k=0;k<patterns;++k){if(site<weights[k])return k;site-=weights[k];}fail("site outside authored raw data",__LINE__);}
 uint8_t reference(unsigned k)const{return uint8_t(k%4);}
 uint8_t mask(unsigned leaf,unsigned k)const{
  const unsigned ref=k%4,g=k/4;const uint8_t x=uint8_t(1u<<((ref+1)%4)),z=uint8_t(1u<<((ref+2)%4));
  if(all_invariant)return uint8_t(x|((leaf&1)?z:0));
  if(g==0||g==3){const uint8_t a=uint8_t(1u<<ref),v=uint8_t(1u<<((ref+1)%4));return leaf<4?(leaf&1?v:a):uint8_t(a|v);}
  if(g==1)return uint8_t((1u<<ref)|x);
  if(g==2)return leaf<4?uint8_t(x|((leaf&1)?z:0)):z;
  if(g==4)return uint8_t(x|z);
  CHECK367(g==5);return leaf<4?uint8_t(x|((leaf%3)?z:0)):uint8_t(1u<<ref);
 }
};
template<class D> inline row raw_states(const old::tree& t,const D& d,unsigned pattern,int id){
 row out{};const auto& n=t.nodes[unsigned(id)];CHECK367(n.live);
 if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.state[s]=(d.mask(unsigned(n.leaf),pattern)&(1u<<s))?0:inf;return out;}
 const auto a=raw_states(t,d,pattern,n.left),z=raw_states(t,d,pattern,n.right);
 for(unsigned s=0;s<4;++s){uint64_t x=inf,y=inf;for(unsigned k=0;k<4;++k){const auto av=a.state[k]+uint64_t(k!=s),zv=z.state[k]+uint64_t(k!=s);if(av<x)x=av;if(zv<y)y=zv;}out.state[s]=x+y;}return out;
}
template<class D> inline objective score(const old::tree& t,const D& d,unsigned patterns){
 objective out{};for(unsigned k=0;k<patterns;++k){const auto r=raw_states(t,d,k,t.root);const auto free=minimum(r);uint64_t closed=inf;
  for(unsigned s=0;s<4;++s){const auto x=r.state[s]+uint64_t(s!=d.reference(k));if(x<closed)closed=x;}
  const auto ua=uint64_t(r.state[d.reference(k)]!=free);CHECK367(closed==free+ua);out.total=add(out.total,multiply(closed,d.weights[k]));out.ua=add(out.ua,multiply(ua,d.weights[k]));}return out;
}
// A second algorithm enumerates every internal state assignment. It is only
// used on six-leaf worlds. No producer context, F/G row or cached score enters.
template<class D> inline row brute(const old::tree& t,const D& d,unsigned pattern){
 int ids[old::max_nodes]{},index[old::max_nodes]{};for(auto& x:index)x=-1;unsigned n{};
 for(unsigned id=0;id<t.count;++id)if(t.nodes[id].live&&t.nodes[id].leaf<0){CHECK367(n<5);index[id]=int(n);ids[n++]=int(id);}
 CHECK367(n&&index[unsigned(t.root)]>=0);uint64_t count=1;for(unsigned i=0;i<n;++i)count*=4;row out{};for(auto& x:out.state)x=inf;
 for(uint64_t assignment=0;assignment<count;++assignment){unsigned states[5]{};auto bits=assignment;for(unsigned i=0;i<n;++i){states[i]=unsigned(bits&3);bits>>=2;}uint64_t cost{};
  for(unsigned i=0;i<n;++i){const auto& node=t.nodes[unsigned(ids[i])];const int children[]{node.left,node.right};for(int child:children){const auto& cnode=t.nodes[unsigned(child)];if(cnode.leaf>=0)cost+=!(d.mask(unsigned(cnode.leaf),pattern)&(1u<<states[i]));else{CHECK367(index[unsigned(child)]>=0);cost+=states[i]!=states[unsigned(index[unsigned(child)])];}}}
  const auto root=states[unsigned(index[unsigned(t.root)])];if(cost<out.state[root])out.state[root]=cost;
 }return out;
}
inline void name(unsigned leaf,char (&text)[40]){CHECK367(snprintf(text,sizeof text,"app367-leaf-%03u",leaf)>0);}
inline bool graph_for(graph& g,memory_budget& memory,const old::tree& t,const data& d,error& e){
 constexpr char identity[]="App367/raw-mask/all4refs/repeated-weight/v1";const auto sites=d.sites();uint64_t strings=sites+sizeof(identity)-1,alleles{};char names[old::max_leaves][40]{};
 for(unsigned leaf=0;leaf<t.leaves;++leaf){name(leaf,names[leaf]);strings+=strlen(names[leaf]);for(unsigned k=0;k<data::patterns;++k)alleles+=old::population(d.mask(leaf,k))*d.weights[k];}
 const load_options options{.memory=&memory};if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=t.leaves*sites,.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
 for(uint64_t s=0;s<sites;++s)g.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);g.reference_sequence={0,sites};uint64_t text=sites;g.reference_id={text,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[text++]=uint8_t(identity[i]);
 for(unsigned leaf=0;leaf<t.leaves;++leaf){g.samples[leaf]={text,strlen(names[leaf])};for(size_t i=0;i<strlen(names[leaf]);++i)g.strings[text++]=uint8_t(names[leaf][i]);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
 uint64_t edge{},mutation{},allele{};const auto emit=[&](uint64_t parent,int child,unsigned side){auto& r=g.edges[edge];r={.source_id=int64_t(367000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=3};++edge;
  const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;for(uint64_t s=0;s<sites;++s){const auto k=d.pattern(s);const auto mask=d.mask(unsigned(leaf),k);g.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(d.reference(k)),.reference=int32_t(d.reference(k)),.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);++r.mutation_count;}};
 emit(0,t.root,0);for(unsigned id=t.leaves;id<t.count;++id){emit(id+1,t.nodes[id].left,0);emit(id+1,t.nodes[id].right,1);}CHECK367(text==strings&&edge==t.count&&mutation==t.leaves*sites&&allele==alleles);return finalize_graph(g,options,e);
}
inline void write(const char* file,const old::tree& t,const data& d){memory_budget m{64*mib};{graph g{};error e{};CHECK367(graph_for(g,m,t,d,e)&&save_native(g,file,m,e));}CHECK367(!m.current());}
inline void observations(const rs_fold& f,const old::tree& t,const data& d){
 CHECK367(f.observations().leaf_count()==t.leaves&&f.observations().site_count()==d.sites());constexpr char identity[]="App367/raw-mask/all4refs/repeated-weight/v1";const auto id=f.observations().reference_identity();CHECK367(id.size==sizeof(identity)-1&&!memcmp(id.data,identity,id.size));error e{};
 for(unsigned leaf=0;leaf<t.leaves;++leaf){char text[40]{};name(leaf,text);const auto actual=f.name(leaf);CHECK367(actual.size==strlen(text)&&!memcmp(actual.data,text,actual.size));for(uint64_t s=0;s<d.sites();++s){uint8_t mask{};CHECK367(f.mask(leaf,s+1,mask,e)&&mask==d.mask(leaf,d.pattern(s)));}}
 unsigned rep[data::patterns]{},which[data::patterns]{},classes{};uint64_t weights[data::patterns]{},positions[data::patterns]{},at{};
 for(unsigned k=0;k<data::patterns;++k){positions[k]=at;at+=d.weights[k];unsigned c{};for(;c<classes;++c){bool same=d.reference(k)==d.reference(rep[c]);for(unsigned leaf=0;leaf<t.leaves;++leaf)same=same&&d.mask(leaf,k)==d.mask(leaf,rep[c]);if(same)break;}if(c==classes)rep[classes++]=k;which[k]=c;weights[c]+=d.weights[k];}
 CHECK367(f.observations().class_count()==classes);uint64_t ids[data::patterns]{};for(unsigned c=0;c<classes;++c){ids[c]=f.observations().site_class(positions[rep[c]]+1);const auto* info=f.observations().class_info(ids[c]);CHECK367(info&&info->weight==weights[c]&&info->reference==d.reference(rep[c]));for(unsigned prior=0;prior<c;++prior)CHECK367(ids[c]!=ids[prior]);}
 for(unsigned k=0;k<data::patterns;++k)for(uint64_t s=0;s<d.weights[k];++s)CHECK367(f.observations().site_class(positions[k]+s+1)==ids[which[k]]);
}
template<class D> inline void native_score(const rs_fold& f,const old::tree& t,const D& d,unsigned patterns){const auto truth=score(t,d,patterns);memory_budget q{32*mib};error e{};rs_score_metrics r{};CHECK367(f.score({work},r,e,&q)&&r.completed&&r.score==truth.total&&r.ua_score==truth.ua&&!q.current());}
inline void verify(const rs_fold& f,const old::tree& t,const data& d){const auto got=old::read_tree(f);CHECK367(b::same_ordered(got,got.root,t,t.root));observations(f,t,d);native_score(f,t,d,data::patterns);}

struct model_start {old::tree endpoint{};objective value{};uint64_t donor{none},duplicate{none},initial{},attempted{},next{},draws{},perturbations{},sweeps{},moves{},steps{};bool start_duplicate{},endpoint_duplicate{},completed{},plateau{};};
struct model {model_start starts[16]{};old::tree donors[16]{},best{};objective seed{},optimum{};uint64_t donor_count{},rng{},draws{},moves{},sweeps{},steps{},keys{},start_duplicates{},endpoint_duplicates{};bool complete{true};};
template<class D> inline model predict(const old::tree& original,const D& d,unsigned patterns,const p::binding& marks,uint64_t seed,b::model_limits limits){
 model out{};out.best=original;out.seed=out.optimum=score(original,d,patterns);b::random rng{seed};b::key keys[2048]{};uint64_t start_key[16]{};
 const auto remember=[&](const old::tree& t){const auto key=b::topology_key(t);for(uint64_t k=0;k<out.keys;++k)if(b::equal(keys[k],key))return k;CHECK367(out.keys<2048);keys[out.keys]=key;return out.keys++;};
 for(unsigned start=0;start<limits.starts;++start){auto& row=out.starts[start];auto current=original;row.initial=rng.state;const auto before=rng.draws;
  if(start)for(unsigned j=0;j<limits.perturbations;++j){const auto legal=p::enumerate(current,marks);if(!legal.count)break;current=p::apply(current,legal.rows[rng.ordinal(legal.count)]);++row.perturbations;}
  row.attempted=rng.state;row.draws=rng.draws-before;start_key[start]=remember(current);for(unsigned prior=0;prior<start;++prior)if(start_key[prior]==start_key[start]){row.duplicate=prior;break;}
  if(row.duplicate!=none){const auto& prior=out.starts[row.duplicate];row.start_duplicate=row.endpoint_duplicate=true;row.endpoint=prior.endpoint;row.value=prior.value;row.completed=prior.completed;row.plateau=prior.plateau;row.donor=prior.donor;++out.start_duplicates;++out.endpoint_duplicates;}
  else{for(unsigned sweep=0;sweep<limits.sweeps;++sweep){const auto legal=p::enumerate(current,marks);auto best=score(current,d,patterns);auto next=current;
    for(unsigned n=0;n<legal.count;++n){const auto candidate=p::apply(current,legal.rows[n]);const auto value=score(candidate,d,patterns);if(value.total<best.total){best=value;next=candidate;}}
    ++row.sweeps;++out.sweeps;row.moves+=legal.count;out.moves+=legal.count;if(best.total==score(current,d,patterns).total){row.completed=true;row.plateau=legal.count!=0;break;}current=next;++row.steps;++out.steps;remember(current);}
   row.endpoint=current;row.value=score(current,d,patterns);const auto key=b::topology_key(current);if(b::equal(key,b::topology_key(original)))row.endpoint_duplicate=true;else for(uint64_t j=0;j<out.donor_count;++j)if(b::equal(key,b::topology_key(out.donors[j]))){row.endpoint_duplicate=true;row.donor=j;break;}
   if(row.endpoint_duplicate)++out.endpoint_duplicates;else{CHECK367(out.donor_count<16);row.donor=out.donor_count;out.donors[out.donor_count++]=current;}}
  row.next=rng.state;if(!row.completed)out.complete=false;if(row.value.total<out.optimum.total){out.optimum=row.value;out.best=row.endpoint;}
 }out.rng=rng.state;out.draws=rng.draws;return out;
}
template<class D> inline unsigned select(const model& m,const D& d,unsigned patterns,unsigned (&chosen)[16]){for(unsigned i=0;i<m.donor_count;++i)chosen[i]=i;for(unsigned i=0;i<m.donor_count;++i)for(unsigned j=i+1;j<m.donor_count;++j){const auto a=score(m.donors[chosen[i]],d,patterns),z=score(m.donors[chosen[j]],d,patterns);if(z.total<a.total||(z.total==a.total&&chosen[j]<chosen[i])){const auto tmp=chosen[i];chosen[i]=chosen[j];chosen[j]=tmp;}}return m.donor_count<2?unsigned(m.donor_count):2;}
inline rs_locus_trajectory_limits limits(bool compact=true,unsigned loci=1,unsigned starts=10,unsigned low=4,unsigned high=4){auto x=c::limits(loci,starts,low,high);x.endpoint_storage=compact?rs_locus_endpoint_storage::owned_local:rs_locus_endpoint_storage::eager_whole;return x;}
inline l::workspace_options options(uint64_t working=32*mib){auto o=app362::options();o.working_bytes=working;return o;}
struct state {l::rs_fold_handle source{},alias{};l::rs_part_bank_handle bank{};l::rs_conditional_chart_builder_handle builder{};};
inline state begin(l::workspace& w,const char* file,const old::tree& t,const data& d,uint64_t cap=64,l::rs_part_bank_mode mode=l::rs_part_bank_mode::partitioned){state out{};error e{};out.source=preparation356::load(w,"carrier",file);const auto* f=w.rs_fold_view(out.source,e);CHECK367(f);verify(*f,t,d);rs_part_family_limits lim{};lim.max_sources=cap;lim.kernel.work.max_work=work;l::resident_rs_part_bank_report report{};char leaf[40]{};name(4,leaf);
 CHECK367(w.begin_rs_part_bank("bank",out.source,{preparation356::text(leaf),2},lim,mode,out.bank,report,e));const rs_conditional_port_spec port{c::cut(*f,48),rs_conditional_port_role::mandatory};l::resident_rs_conditional_builder_report builder{};CHECK367(w.begin_rs_conditional_chart_builder("builder",out.bank,&port,1,{2,6},lim,out.builder,builder,e));l::resident_rs_bank_carrier_report alias{};CHECK367(w.share_rs_part_bank_carrier("held",out.bank,out.alias,alias,e));return out;}
inline void retire(l::workspace& w,const state& s,l::rs_fold_handle result,const old::tree& before,const old::tree& after,const data& d){error e{};CHECK367(w.drop_rs_fold(s.source,e)&&w.drop_rs_conditional_chart_builder(s.builder,e)&&w.retire_rs_part_bank(s.bank,e));const auto* old_view=w.rs_fold_view(s.alias,e);CHECK367(old_view);verify(*old_view,before,d);if(result.generation){const auto* held=w.rs_fold_view(result,e);CHECK367(held);verify(*held,after,d);CHECK367(w.drop_rs_fold(result,e));}CHECK367(w.drop_rs_fold(s.alias,e));app362::empty(w);}
inline void same_file(const char* a,const char* z){app362::same_file(a,z);}
inline void path(char (&out)[1024],const char* dir,const char* stem){CHECK367(snprintf(out,sizeof out,"%s/%s",dir,stem)>0);}
inline uint64_t score_quota(const rs_fold& f){return multiply(f.observations().class_count(),add(f.observations().leaf_count(),add(multiply(4,f.node_count()-1),1)));}
// Literal finish preflight from the frozen English accounting contract. Bsource
// is measured by the original topology's complete child-member inventory.
inline uint64_t finish_bound(const old::tree& t,uint64_t classes,uint64_t members,uint64_t retained){
 const uint64_t N=t.count,E=N-1,L=t.leaves,n=2*members-1;uint64_t source_members{};
 for(unsigned id=0;id<t.count;++id){const auto& node=t.nodes[id];if(node.live&&node.leaf<0){source_members=add(source_members,c::population(old::members(t,node.left)));source_members=add(source_members,c::population(old::members(t,node.right)));}}
 const auto B=add(source_members,multiply(members,members+1)/2-1);uint64_t ceil_log{},power=1;const auto bound=members<2?2:members;while(power<bound){power=multiply(power,2);++ceil_log;}
 const auto D=add(add(multiply(16,n),multiply(8,n-1)),add(multiply(members,ceil_log+4),32));const auto emitter=add(add(multiply(4,N)-1,multiply(3,E)),add(multiply(2,L),B));const auto quota=multiply(classes,add(L,add(multiply(4,E),1)));
 return add(1024,multiply(retained,add(add(D,add(N,E)),add(emitter,quota))));
}
}
