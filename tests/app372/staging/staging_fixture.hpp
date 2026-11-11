#pragma once
// ORIGINAL: only public APIs and previously closed independent clients.
#include "app372/attempt/attempt_fixture.hpp"
#include "staging_fault.hpp"
namespace staging372 {
using namespace ogi_phylo;namespace old=app372_bootstrap;namespace previous=attempt372;
constexpr uint64_t work=4000000000ULL,mib=uint64_t{1}<<20,infinity=uint64_t{1}<<50;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* expression,int line){fprintf(stderr,"App372 ORIGINAL staging:%d %s phase=%s\n",line,expression,phase);abort();}
#define S372(x) do{if(!(x))::staging372::fail(#x,__LINE__);}while(false)

// Public outer-v3 compatibility is local to these completed staging originals.
// The old shared v1/v2 inspector and all of its existing checks remain intact.
struct archive_layout {uint64_t version{},epoch_words{},epoch[37]{};};
inline archive_layout read_archive(const archive372::bytes& file,uint64_t committed_moves){
 S372(file.size>=8);archive_layout result{};
 if(memcmp(file.data,"L3LOCA3\0",8)){
  const auto old=archive372::outer(file);result.version=old.version;result.epoch_words=old.epoch_words;
  for(unsigned i=0;i<37;++i)result.epoch[i]=old.epoch[i];
  return result;
 }
 S372(file.size>=8+48*8+24);archive372::integrity(file,"L3LOCA3\0","L3LOCE3\0");
 result.version=3;const auto body=file.size-24;uint64_t header[48]{},sections[6]{};
 for(unsigned i=0;i<48;++i)header[i]=file.u64(8+8*i);
 S372(header[0]==3&&header[1]==1&&header[2]==6);uint64_t at=8+48*8;
 for(unsigned i=0;i<6;++i){const auto bytes=header[31+i];S372(at<=body&&bytes&&bytes<=body-at);sections[i]=at;at+=bytes;}
 S372(at==body&&header[34]>=35*8);const auto epoch_version=file.u64(sections[3]);S372(epoch_version==1||epoch_version==2);
 result.epoch_words=epoch_version==1?35:37;S372(header[34]>=result.epoch_words*8);
 for(unsigned i=0;i<result.epoch_words;++i)result.epoch[i]=file.u64(sections[3]+8*i);
 const auto* epoch=result.epoch;
 S372(epoch[30]<=16&&epoch[31]<=8192&&epoch[32]<=65536&&epoch[33]<=1024&&epoch[34]<=64);
 const auto payload=(epoch[30]*11+epoch[31]+epoch[32]+epoch[33]+epoch[34]*3)*8;
 S372(header[34]==result.epoch_words*8+payload);
 S372(header[35]==37*8&&sections[4]+37*8==sections[5]&&file.u64(sections[4])==1);
 // Acquisition-only regression: no fork/refinement/policy/LAST/identity arrays
 // are claimed. Known actual trials dominate committed rows; their exact
 // count is not inferred from those rows.
 S372(header[36]==101*8&&file.u64(sections[5])==2&&file.u64(sections[5]+8)==1);
 const auto actual_trials=file.u64(sections[5]+16);S372(actual_trials>=committed_moves&&actual_trials<=12672320);
 // Exact empty history includes all17 new v2 cells, not merely a larger extent.
 for(unsigned i=3;i<101;++i)S372(file.u64(sections[5]+8*i)==0);
 return result;
}

// Exactly seven lower caps; no producer formula or runtime-authored cap list.
constexpr unsigned fractions[]{1,2,3,4,5,6,7};
inline uint64_t lower_cap(uint64_t initial,uint64_t actual_call_work,unsigned eighths){S372(eighths>=1&&eighths<=7&&actual_call_work<=work);return previous::add(initial,(actual_call_work*eighths)/8);}
struct data {
 bool all_a{};
 unsigned columns()const{return all_a?1u:4u;}
 uint64_t weight(unsigned p)const{constexpr uint64_t w[]{2,3,5,7};S372(p<columns());return w[p];}
 uint64_t sites()const{return all_a?2u:17u;}
 unsigned column(uint64_t site)const{for(unsigned p=0;p<columns();++p){if(site<weight(p))return p;site-=weight(p);}fail("literal site",__LINE__);}
 uint8_t mask(unsigned leaf,unsigned p)const{S372(leaf<103&&p<columns());if(p==0)return 1;if(p==1)return 2;if(p==2)return 15;constexpr uint8_t acac[]{1,2,1,2};return leaf>=101?1:leaf<4?acac[leaf]:15;}
};
inline void graph_for(graph& g,memory_budget& memory,const old::tree& t,const data& d){
 constexpr char identity[]="App372/ORIGINAL-staging/explicit-four-state/v1";uint64_t strings=d.sites()+sizeof(identity)-1,alleles{};
 for(unsigned leaf=0;leaf<103;++leaf){strings=previous::add(strings,old::name(leaf).size());for(unsigned p=0;p<d.columns();++p)alleles=previous::add(alleles,uint64_t(old::population(d.mask(leaf,p)))*d.weight(p));}
 const load_options options{.memory=&memory};error e{};S372(g.initialize({.nodes=t.nodes.size()+1,.edges=t.nodes.size(),.mutations=103*d.sites(),.alleles=alleles,.strings=strings,.samples=103},options,e));
 for(uint64_t s=0;s<d.sites();++s)g.strings[s]='A';g.reference_sequence={0,d.sites()};uint64_t at=d.sites();g.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)g.strings[at++]=uint8_t(identity[i]);
 for(unsigned leaf=0;leaf<103;++leaf){const auto name=old::name(leaf);g.samples[leaf]={at,name.size()};for(auto c:name)g.strings[at++]=uint8_t(c);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
 uint64_t edge{},mutation{},allele{};const auto emit=[&](uint64_t parent,int child,unsigned side){auto& link=g.edges[edge];link={.source_id=int64_t(3728000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation};++edge;const int leaf=t.nodes[size_t(child)].leaf;if(leaf<0)return;
  for(uint64_t s=0;s<d.sites();++s){const auto mask=d.mask(unsigned(leaf),d.column(s));g.mutations[mutation++]={.position=int32_t(s+1),.parent=0,.reference=0,.has_reference=true,.alleles_begin=allele,.allele_count=old::population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))g.alleles[allele++]=int32_t(state);++link.mutation_count;}};
 emit(0,t.root,0);for(size_t n=t.leaves;n<t.nodes.size();++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}S372(at==strings&&edge==t.nodes.size()&&mutation==103*d.sites()&&allele==alleles&&finalize_graph(g,options,e));
}
inline void initialize(rs_fold& f,memory_budget& backing,const old::tree& t,const data& d){memory_budget raw{64*mib};{graph g{};graph_for(g,raw,t,d);error e{};rs_fold_metrics m{};S372(f.initialize(g,{.memory=&backing},rs_normalization::input_order_left_comb,{work},m,e)&&m.prepared);}S372(!raw.current());}
inline void payload(const rs_fold& f,const data& d){
 S372(f.usable()&&f.observations().leaf_count()==103&&f.observations().site_count()==d.sites()&&f.observations().class_count()==d.columns());error e{};uint64_t position{};
 constexpr char identity[]="App372/ORIGINAL-staging/explicit-four-state/v1";const auto actual_identity=f.observations().reference_identity();S372(actual_identity.size==sizeof(identity)-1&&!memcmp(actual_identity.data,identity,sizeof(identity)-1));
 for(unsigned p=0;p<d.columns();++p){const auto cls=f.observations().site_class(position+1);const auto* c=f.observations().class_info(cls);S372(c&&c->reference==0&&c->weight==d.weight(p));for(uint64_t s=0;s<d.weight(p);++s){S372(f.observations().site_class(position+s+1)==cls);for(unsigned leaf=0;leaf<103;++leaf){uint8_t mask{};S372(f.mask(leaf,position+s+1,mask,e)&&mask==d.mask(leaf,p));}}position+=d.weight(p);}
 for(unsigned leaf=0;leaf<103;++leaf){const auto name=old::name(leaf);const auto actual=f.name(leaf);S372(actual.size==name.size()&&!memcmp(actual.data,name.data(),actual.size));}
}
struct four {uint64_t values[4]{};uint64_t& operator[](unsigned i){return values[i];}uint64_t operator[](unsigned i)const{return values[i];}};
inline uint64_t minimum(uint64_t a,uint64_t b){return a<b?a:b;}
inline four states(const rs_fold& f,uint64_t node,const data& d,unsigned column){
 const auto* n=f.node(node);S372(n);four out{};if(n->logical_leaf!=__UINT64_MAX__){S372(n->logical_leaf<103);const auto mask=d.mask(unsigned(n->logical_leaf),column);for(unsigned s=0;s<4;++s)out[s]=(mask&(1u<<s))?0:infinity;return out;}
 const auto children=old::children(f,node);const auto left=states(f,children[0],d,column),right=states(f,children[1],d,column);
 for(unsigned a=0;a<4;++a){uint64_t l=infinity,r=infinity;for(unsigned b=0;b<4;++b){l=minimum(l,left[b]+uint64_t(a!=b));r=minimum(r,right[b]+uint64_t(a!=b));}out[a]=l+r;}return out;
}
struct objective {uint64_t total{},ua{};};
inline objective direct(const rs_fold& f,const data& d){objective out{};for(unsigned p=0;p<d.columns();++p){const auto row=states(f,f.root(),d,p);uint64_t free=row[0],closed=infinity;for(unsigned s=0;s<4;++s){free=minimum(free,row[s]);closed=minimum(closed,row[s]+uint64_t(s!=0));}const uint64_t ua=row[0]!=free;S372(closed==free+ua);out.total+=closed*d.weight(p);out.ua+=ua*d.weight(p);}return out;}
struct topology {uint64_t words[615]{};unsigned count{};};
inline topology shape(const rs_fold& f){topology out{};bool seen[103]{};unsigned leaves{};const auto visit=[&](auto&& self,uint64_t node)->void{const auto* n=f.node(node);S372(n&&out.count<615);out.words[out.count++]=n->logical_leaf==__UINT64_MAX__?0:n->logical_leaf+1;if(n->logical_leaf==__UINT64_MAX__){const auto pair=old::children(f,node);self(self,pair[0]);self(self,pair[1]);}else{S372(n->logical_leaf<103&&!seen[n->logical_leaf]);seen[n->logical_leaf]=true;++leaves;}};visit(visit,f.root());S372(out.count==205&&leaves==103);return out;}
inline uint64_t geometry(const rs_fold& f){unsigned eligible{};uint64_t primary=__UINT64_MAX__;const auto count=[&](auto&& self,uint64_t node)->uint64_t{const auto* n=f.node(node);S372(n);if(n->logical_leaf!=__UINT64_MAX__)return 1;const auto pair=old::children(f,node);const auto left=self(self,pair[0]);const auto right=self(self,pair[1]);const auto leaves=left+right;if(node!=f.root()&&leaves>=101&&leaves<=300){S372(leaves==101);++eligible;primary=node;}return leaves;};S372(count(count,f.root())==103&&eligible==1);const auto members=old::members(f,primary);S372(members.size()==101);for(uint64_t i=0;i<101;++i)S372(members[i]==i);return primary;}
inline void whole(const rs_fold& f,const data& d,uint64_t total,uint64_t ua){payload(f,d);shape(f);geometry(f);const auto want=direct(f,d);S372(want.total==total&&want.ua==ua);memory_budget scratch{64*mib};rs_score_metrics m{};error e{};S372(f.score({work},m,e,&scratch)&&m.completed&&m.score==want.total&&m.ua_score==want.ua&&!scratch.current());if(d.all_a)S372(!total&&!ua);else S372(ua==3);}
inline void same_shape(const topology& a,const rs_fold& f){const auto b=shape(f);S372(a.count==b.count&&!memcmp(a.words,b.words,a.count*sizeof(uint64_t)));}
struct resources {old::roles roles{};memory_budget source{128*mib};bool empty()const{return roles.empty()&&!source.current();}};
struct native_owner {
 resources& memory;data input;old::tree literal{old::make_tree(101,2)};rs_local_domain owner{};rs_local_domain_metrics initial{};
 native_owner(resources& r,data d={},uint64_t cap=work):memory{r},input{d}{
  rs_fold source{};initialize(source,memory.source,literal,input);const auto primary=geometry(source);S372(primary==old::cut(source,old::members(literal,literal.primary)));const rs_conditional_port_spec plan[]{{primary,rs_conditional_port_role::mandatory}};error e{};
  const bool ok=owner.initialize_experiment(source,plan,1,{101,300},primary,nullptr,0,19,old::policy(1),{cap,113,work,227},memory.roles.budgets(),memory.roles.output(),initial,e);
  if(!ok)fprintf(stderr,"App372 staging initialize err=%u offset=%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"");S372(ok&&initial.ready&&initial.retained);previous::empty(initial.attempt);
  // source wrapper retires here; its provider stays alive in resources.
 }
};
inline rs_local_domain_metrics inspect(const rs_local_domain& owner){return previous::inspect(owner);}
inline void policy(const rs_local_domain& owner){rs_locus_trajectory_limits p{};rs_local_experiment_geometry geometry{};error e{};S372(owner.inspect_policy(p,geometry,e));S372(p.experiment==rs_locus_experiment_kind::moderate&&p.domain==rs_locus_search_domain::whole_locus&&p.endpoint_storage==rs_locus_endpoint_storage::owned_local&&p.max_loci==1&&p.whole.min_leaves==101&&p.whole.max_leaves==300&&p.search.starts==10&&p.search.max_sweeps==3&&p.search.perturbations==16&&p.search.local.cut_batch==8);}
inline bool useful(const rs_local_domain_metrics& before,const rs_local_domain_metrics& after,const rs_local_locus_metrics& row){return (row.new_contexts||row.changed_parts)&&after.logical_local_entries>before.logical_local_entries;}
inline bool partial(const rs_local_locus_metrics& row){return row.committed&&row.search.retained&&row.search.outcome==rs_local_spr_outcome::retained_incomplete&&row.search.starts_finished&&row.search.local_endpoints&&row.search.selected_endpoints;}
inline void row(const rs_local_domain_metrics& before,const rs_local_domain_metrics& out,const rs_local_locus_metrics& r,const data& d){
 const auto& t=out.attempt;S372(out.published&&t.committed&&t.phase==rs_local_attempt_phase::committed&&t.failure_code==errc::none&&r.committed&&out.loci==before.loci+1&&t.locus_ordinal==before.loci&&t.input_revision==before.revision);
 S372(t.selected&&t.member_count==101&&r.member_count==101&&r.selection.part_leaves==101&&t.local_nodes==201&&t.context_complete&&t.preparation_complete&&t.profile_complete&&t.search_returned&&t.search_retained);
 S372(t.classes==d.columns()&&t.active_classes==(d.all_a?0u:1u)&&t.invariant_classes==(d.all_a?1u:3u)&&t.preparation_work&&t.search_work);
 S372(t.search_outcome==r.search.outcome&&t.search_stop==r.search.stop&&t.search_error==r.search.stop_error.code&&t.starts_attempted==r.search.starts_attempted&&t.starts_finished==r.search.starts_finished&&t.moves_scored==r.search.moves_scored&&t.local_endpoints==r.search.local_endpoints&&t.selected_endpoints==r.search.selected_endpoints);
 S372(r.search.start_duplicates<=r.search.starts_finished&&r.search.starts_finished<=r.search.starts_attempted&&r.search.starts_attempted<=10&&t.start_duplicates==r.search.start_duplicates&&out.moves-before.moves==r.moves&&out.starts-before.starts==r.starts&&r.moves==r.search.moves_scored&&r.starts==r.search.starts_finished-r.search.start_duplicates&&out.next_rng==r.next_rng);
 S372(out.new_contexts>=before.new_contexts&&out.changed_parts>=before.changed_parts&&out.new_contexts-before.new_contexts==r.new_contexts&&out.changed_parts-before.changed_parts==r.changed_parts);if(r.search.outcome==rs_local_spr_outcome::complete)S372(r.search.completed);else S372(r.search.outcome==rs_local_spr_outcome::retained_incomplete&&!r.search.completed);
}
inline void rollback(native_owner& n,const rs_local_domain_metrics& before,const rs_local_domain_metrics& out,const topology& original){previous::canonical(before,out,false);S372(!out.attempt.committed&&!out.published);error e{};rs_local_locus_metrics missing{};S372(!n.owner.inspect_locus(before.loci,missing,e));const auto* f=n.owner.carrier_view(e);S372(f);same_shape(original,*f);whole(*f,n.input,before.score,before.ua);}
inline void restored(const rs_local_domain_metrics& saved,const rs_local_domain_metrics& got){previous::empty(got.attempt);S372(got.revision==saved.revision&&got.loci==saved.loci&&got.moves==saved.moves&&got.starts==saved.starts&&got.adoptions==saved.adoptions&&got.next_rng==saved.next_rng&&got.score==saved.score&&got.ua==saved.ua&&got.ports==saved.ports&&got.partitions==saved.partitions&&got.contexts==saved.contexts&&got.logical_local_entries==saved.logical_local_entries&&got.allowances.work_spent==saved.allowances.work_spent&&got.allowances.work_limit==saved.allowances.work_limit&&got.allowances.persistence_limit==saved.allowances.persistence_limit&&got.allowances.persistence_spent>=saved.allowances.persistence_spent);}
}
