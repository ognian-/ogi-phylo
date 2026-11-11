#pragma once
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independently authored literal transport. No selected implementation,
// implementation review, emitted artifact or runtime result supplied truth.
// Only public headers and completed App368/369/371 fixture conventions were read.
namespace app372_bootstrap {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20,work=4000000000ULL;
inline const char* phase="setup";
[[noreturn]] inline void failed(const char* what,int line){
  ::fprintf(stderr,"App372-bootstrap:%d %s phase=%s\n",line,what,phase);::abort();
}
#define CHECK372(x) do{if(!(x))::app372_bootstrap::failed(#x,__LINE__);}while(false)
inline uint64_t plus(uint64_t a,uint64_t b){CHECK372(b<=none-a);return a+b;}
inline uint64_t times(uint64_t a,uint64_t b){CHECK372(!a||b<=none/a);return a*b;}
inline unsigned population(unsigned x){unsigned n{};for(;x;x>>=1)n+=x&1;return n;}
inline uint64_t minimum(uint64_t a,uint64_t b){return a<b?a:b;}
struct node{int left{-1},right{-1},leaf{-1};};
// Plain bounded host-test storage covers the exact original maximum:
// 300 primary names plus four outside names, hence 607 binary nodes.
struct node_list{
  node values[607]{};size_t count{};
  size_t size()const{return count;}
  void resize(size_t n){CHECK372(n<=607);for(size_t i=count;i<n;++i)values[i]=node{};count=n;}
  void push_back(node value){CHECK372(count<607);values[count++]=value;}
  node& at(size_t i){CHECK372(i<count);return values[i];}
  const node& at(size_t i)const{CHECK372(i<count);return values[i];}
  node& operator[](size_t i){return at(i);}
  const node& operator[](size_t i)const{return at(i);}
};
struct member_list{
  uint64_t values[304]{};size_t count{};
  size_t size()const{return count;}
  uint64_t* data(){return values;}const uint64_t* data()const{return values;}
  uint64_t* begin(){return values;}const uint64_t* begin()const{return values;}
  uint64_t* end(){return values+count;}const uint64_t* end()const{return values+count;}
  void push_back(uint64_t value){CHECK372(count<304);values[count++]=value;}
  uint64_t& operator[](size_t i){CHECK372(i<count);return values[i];}
  const uint64_t& operator[](size_t i)const{CHECK372(i<count);return values[i];}
  friend bool operator==(const member_list& a,const member_list& b){if(a.count!=b.count)return false;for(size_t i=0;i<a.count;++i)if(a.values[i]!=b.values[i])return false;return true;}
};
inline bool strictly_increasing(const member_list& values){for(size_t i=1;i<values.size();++i)if(values[i-1]>=values[i])return false;return true;}
struct name_text{
  char values[48]{};size_t count{};
  size_t size()const{return count;}const char* data()const{return values;}
  const char* begin()const{return values;}const char* end()const{return values+count;}
};
struct child_pair{
  uint64_t values[2]{};
  uint64_t& operator[](size_t i){CHECK372(i<2);return values[i];}
  const uint64_t& operator[](size_t i)const{CHECK372(i<2);return values[i];}
  const uint64_t* begin()const{return values;}const uint64_t* end()const{return values+2;}
};
struct row{
  uint64_t values[4]{};
  uint64_t& operator[](size_t i){CHECK372(i<4);return values[i];}
  const uint64_t& operator[](size_t i)const{CHECK372(i<4);return values[i];}
};
struct tree{node_list nodes{};unsigned leaves{};int root{-1},primary{-1};};
inline int join(tree& t,int a,int b){CHECK372(a>=0&&b>=0&&a!=b);const auto id=int(t.nodes.size());t.nodes.push_back({a,b,-1});return id;}
inline int balanced(tree& t,unsigned first,unsigned count){
  CHECK372(count);if(count==1)return int(first);const auto left=count/2;
  const auto a=balanced(t,first,left),b=balanced(t,first+left,count-left);return join(t,a,b);
}
inline tree make_tree(unsigned primary_leaves=101,unsigned outside_leaves=2){
  CHECK372(primary_leaves>=2&&primary_leaves<=300&&outside_leaves>=1&&outside_leaves<=4);
  tree t{};t.leaves=primary_leaves+outside_leaves;t.nodes.resize(t.leaves);
  for(unsigned i=0;i<t.leaves;++i)t.nodes[i].leaf=int(i);
  t.primary=balanced(t,0,primary_leaves);const auto outside=balanced(t,primary_leaves,outside_leaves);
  t.root=join(t,t.primary,outside);CHECK372(t.nodes.size()==2*t.leaves-1);return t;
}
inline member_list members(const tree& t,int id){
  const auto& n=t.nodes.at(size_t(id));if(n.leaf>=0){member_list out{};out.push_back(uint64_t(n.leaf));return out;}
  const auto a=members(t,n.left),b=members(t,n.right);member_list out{};size_t left{},right{};
  while(left<a.size()||right<b.size()){
    if(right==b.size()||(left<a.size()&&a[left]<b[right]))out.push_back(a[left++]);
    else out.push_back(b[right++]);
  }
  CHECK372(strictly_increasing(out));return out;
}
inline name_text name(unsigned leaf){name_text out{};const auto n=::snprintf(out.values,sizeof out.values,"App372-original-leaf-%03u",leaf);CHECK372(n>0&&size_t(n)<sizeof out.values);out.count=size_t(n);return out;}
struct data{
  static constexpr unsigned patterns=4;
  uint64_t weights[patterns]{2,3,1,5};
  uint64_t sites()const{uint64_t n{};for(auto w:weights)n=plus(n,w);return n;}
  unsigned pattern(uint64_t site)const{for(unsigned p=0;p<patterns;++p){if(site<weights[p])return p;site-=weights[p];}failed("site in original",__LINE__);}
  uint8_t reference(unsigned p)const{constexpr uint8_t r[]{0,1,2,3};CHECK372(p<patterns);return r[p];}
  uint8_t mask(unsigned leaf,unsigned p)const{
    CHECK372(p<patterns);if(p==0)return 2; // Every leaf C against reference A: UA=2.
    if(p==1)return 15;                    // Explicit missing observations.
    if(p==2)return uint8_t(1u<<((leaf/7)%4));
    return leaf%3==0?uint8_t(9):leaf%3==1?uint8_t(12):uint8_t(8);
  }
};
inline bool graph_for(graph& out,memory_budget& memory,const tree& t,const data& d,error& e){
  constexpr char identity[]="App372/bootstrap-original/four-mask-columns/v1";
  const auto sites=d.sites();uint64_t strings=plus(sites,sizeof(identity)-1),alleles{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){strings=plus(strings,name(leaf).size());for(unsigned p=0;p<data::patterns;++p)alleles=plus(alleles,times(population(d.mask(leaf,p)),d.weights[p]));}
  const load_options options{.memory=&memory};
  if(!out.initialize({.nodes=t.nodes.size()+1,.edges=t.nodes.size(),.mutations=times(t.leaves,sites),.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
  for(uint64_t s=0;s<sites;++s)out.strings[s]=uint8_t("ACGT"[d.reference(d.pattern(s))]);out.reference_sequence={0,sites};
  uint64_t at=sites;out.reference_id={at,sizeof(identity)-1};for(unsigned i=0;i<sizeof(identity)-1;++i)out.strings[at++]=uint8_t(identity[i]);
  for(unsigned leaf=0;leaf<t.leaves;++leaf){const auto text=name(leaf);out.samples[leaf]={at,text.size()};for(auto c:text)out.strings[at++]=uint8_t(c);auto& n=out.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[leaf];}
  uint64_t edge{},mutation{},allele{};
  const auto emit=[&](uint64_t parent,int child,unsigned side){
    auto& link=out.edges[edge];link={.source_id=int64_t(372000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutation,.weight=9};++edge;
    const auto leaf=t.nodes[size_t(child)].leaf;if(leaf<0)return;
    for(uint64_t s=0;s<sites;++s){const auto p=d.pattern(s);const auto mask=d.mask(unsigned(leaf),p);out.mutations[mutation++]={.position=int32_t(s+1),.parent=int32_t(d.reference(p)),.reference=int32_t(d.reference(p)),.has_reference=true,.alleles_begin=allele,.allele_count=population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))out.alleles[allele++]=int32_t(state);++link.mutation_count;}
  };
  emit(0,t.root,0);for(size_t n=t.leaves;n<t.nodes.size();++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}
  CHECK372(at==strings&&edge==t.nodes.size()&&mutation==times(t.leaves,sites)&&allele==alleles);return finalize_graph(out,options,e);
}
inline void initialize(rs_fold& out,memory_budget& backing,const tree& t,const data& d){
  memory_budget raw{64*mib};{graph g{};error e{};rs_fold_metrics m{};CHECK372(graph_for(g,raw,t,d,e)&&out.initialize(g,{.memory=&backing},rs_normalization::input_order_left_comb,{work},m,e)&&m.prepared);}CHECK372(!raw.current());
}
inline void write_native(const char* path,const tree& t,const data& d){memory_budget memory{64*mib};{graph g{};error e{};CHECK372(graph_for(g,memory,t,d,e)&&save_native(g,path,memory,e));}CHECK372(!memory.current());}
inline void retire(rs_fold& f){f.~rs_fold();::new(static_cast<void*>(&f))rs_fold{};}
inline member_list members(const rs_fold& f,uint64_t id){member_list out{};auto cursor=f.begin_clade(id);uint64_t leaf{};while(f.next_clade(cursor,leaf))out.push_back(leaf);CHECK372(strictly_increasing(out));return out;}
inline uint64_t cut(const rs_fold& f,const member_list& wanted){uint64_t result=none;for(uint64_t id=0;id<f.node_count();++id)if(members(f,id)==wanted){CHECK372(result==none);result=id;}CHECK372(result!=none);return result;}
inline child_pair children(const rs_fold& f,uint64_t id){const auto* n=f.node(id);CHECK372(n&&n->logical_leaf==none&&n->partition_count==1);const auto* p=f.partition(n->partitions_begin);CHECK372(p&&p->slot_count==2);child_pair out{};for(unsigned side=0;side<2;++side){const auto* s=f.slot(p->slots_begin+side);CHECK372(s&&s->alternative_count==1);out[side]=f.alternative(s->alternatives_begin);}return out;}
inline uint64_t preorder(const rs_fold& f,uint64_t wanted){uint64_t next{},result=none;const auto walk=[&](auto&& self,uint64_t id)->void{if(id==wanted)result=next;++next;const auto* n=f.node(id);CHECK372(n);if(n->logical_leaf==none)for(auto child:children(f,id))self(self,child);};walk(walk,f.root());CHECK372(result!=none);return result;}
constexpr uint64_t infinity=uint64_t{1}<<50;
inline row states(const tree& t,const data& d,unsigned p,int id){const auto& n=t.nodes.at(size_t(id));row out{};if(n.leaf>=0){for(unsigned s=0;s<4;++s)out[s]=(d.mask(unsigned(n.leaf),p)&(1u<<s))?0:infinity;return out;}const auto left=states(t,d,p,n.left),right=states(t,d,p,n.right);for(unsigned a=0;a<4;++a){uint64_t l=infinity,r=infinity;for(unsigned b=0;b<4;++b){l=minimum(l,left[b]+uint64_t(a!=b));r=minimum(r,right[b]+uint64_t(a!=b));}out[a]=plus(l,r);}return out;}
struct objective{uint64_t total{},ua{};};
inline objective score(const tree& t,const data& d){objective out{};for(unsigned p=0;p<data::patterns;++p){const auto r=states(t,d,p,t.root);auto free=r[0];for(unsigned a=1;a<4;++a)free=minimum(free,r[a]);uint64_t closed=infinity;for(unsigned a=0;a<4;++a)closed=minimum(closed,r[a]+uint64_t(a!=d.reference(p)));const auto ua=uint64_t(r[d.reference(p)]!=free);CHECK372(closed==free+ua);out.total=plus(out.total,times(closed,d.weights[p]));out.ua=plus(out.ua,times(ua,d.weights[p]));}CHECK372(out.ua>=2);return out;}
inline void verify(const rs_fold& f,const tree& t,const data& d){
  CHECK372(f.usable()&&f.node_count()==t.nodes.size()&&f.observations().leaf_count()==t.leaves&&f.observations().site_count()==d.sites());error e{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){const auto text=name(leaf);const auto actual=f.name(leaf);CHECK372(actual.size==text.size()&&!::memcmp(actual.data,text.data(),actual.size));for(uint64_t s=0;s<d.sites();++s){uint8_t mask{};CHECK372(f.mask(leaf,s+1,mask,e)&&mask==d.mask(leaf,d.pattern(s)));}}
  const auto compare=[&](auto&& self,uint64_t id,int original)->void{const auto* n=f.node(id);CHECK372(n);const auto& want=t.nodes.at(size_t(original));if(want.leaf>=0){CHECK372(n->logical_leaf==uint64_t(want.leaf));return;}CHECK372(n->logical_leaf==none);const auto pair=children(f,id);self(self,pair[0],want.left);self(self,pair[1],want.right);};compare(compare,f.root(),t.root);
  const auto expected=score(t,d);memory_budget scratch{64*mib};rs_score_metrics m{};CHECK372(f.score({work},m,e,&scratch)&&m.completed&&m.score==expected.total&&m.ua_score==expected.ua&&!scratch.current());
}
struct checkpoint_coordinates{
  uint64_t root{},primary{},primary_preorder{},file_bytes{},file_fnv{};
  member_list primary_members{};
};
// Byte binding for this controlled fixture, not a cryptographic identity.
inline uint64_t fnv1a64(byte_view input){uint64_t hash=14695981039346656037ULL;for(size_t i=0;i<input.size;++i){hash^=input.data[i];hash*=1099511628211ULL;}return hash;}
// Coordinates belong to the exact PB's public checkpoint reconstruction.
// No input-order normalizer, raw source-ID map or preorder substitutes an ID.
inline checkpoint_coordinates public_checkpoint_coordinates(const char* path,const tree& literal,const data& original){
  memory_budget raw{64*mib},backing{128*mib};checkpoint_coordinates out{};
  {
    input_source input{};graph loaded{};rs_fold fold{};error e{};rs_fold_metrics m{};
    const load_options source_options{.memory=&raw,.max_nodes=100000,.max_edges=400000};
    CHECK372(input.open(path,{},raw,e)&&!input.metrics().compressed);const auto bytes=input.view();out.file_bytes=bytes.size;out.file_fnv=fnv1a64(bytes);
    CHECK372(load_native(bytes,source_options,loaded,e)&&finalize_graph(loaded,source_options,e));
    CHECK372(fold.initialize_checkpoint(loaded,{.memory=&backing,.max_nodes=100000,.max_edges=400000},rs_normalization::explicit_binary,{work},m,e)&&m.prepared&&m.normalization==rs_normalization::explicit_binary);
    verify(fold,literal,original);
    constexpr char identity[]="App372/bootstrap-original/four-mask-columns/v1";const auto actual_identity=fold.observations().reference_identity();
    CHECK372(actual_identity.size==sizeof(identity)-1&&!::memcmp(actual_identity.data,identity,sizeof(identity)-1));
    for(uint64_t site=1;site<=original.sites();++site){const auto* info=fold.observations().class_info(fold.observations().site_class(site));CHECK372(info&&info->reference==original.reference(original.pattern(site-1)));}
    out.root=fold.root();out.primary_members=members(literal,literal.primary);out.primary=cut(fold,out.primary_members);out.primary_preorder=preorder(fold,out.primary);
    CHECK372(out.root!=out.primary&&out.primary_preorder==1&&members(fold,out.root)==members(literal,literal.root)&&members(fold,out.primary)==out.primary_members);
    CHECK372(out.primary_members.size()==101);for(size_t i=0;i<out.primary_members.size();++i)CHECK372(out.primary_members[i]==i);
  }
  CHECK372(!raw.current()&&!backing.current());return out;
}
inline void json_text(FILE* file,const char* text,size_t count){
  constexpr char hex[]="0123456789abcdef";CHECK372(::fputc('"',file)!=EOF);
  for(size_t i=0;i<count;++i){const auto byte=static_cast<unsigned char>(text[i]);
    if(byte=='"'||byte=='\\'){CHECK372(::fputc('\\',file)!=EOF&&::fputc(byte,file)!=EOF);}
    else if(byte<32){const char escaped[]{'\\','u','0','0',hex[byte>>4],hex[byte&15]};CHECK372(::fwrite(escaped,1,sizeof escaped,file)==sizeof escaped);}
    else CHECK372(::fputc(byte,file)!=EOF);
  }
  CHECK372(::fputc('"',file)!=EOF);
}
inline void write_coordinate_metadata(const char* metadata_path,const char* pb_path,const checkpoint_coordinates& coordinates){
  FILE* file=::fopen(metadata_path,"wx");CHECK372(file);
  CHECK372(::fputs("{\n  \"version\":1,\n  \"path\":",file)>=0);json_text(file,pb_path,::strlen(pb_path));
  CHECK372(::fprintf(file,",\n  \"file_bytes\":%llu,\n  \"file_fnv1a64\":%llu,\n  \"root_node\":%llu,\n  \"primary_node\":%llu,\n  \"primary_preorder\":%llu,\n  \"primary_members\":[",(unsigned long long)coordinates.file_bytes,(unsigned long long)coordinates.file_fnv,(unsigned long long)coordinates.root,(unsigned long long)coordinates.primary,(unsigned long long)coordinates.primary_preorder)>=0);
  for(size_t i=0;i<coordinates.primary_members.size();++i)CHECK372(::fprintf(file,"%s%llu",i?",":"",(unsigned long long)coordinates.primary_members[i])>=0);
  CHECK372(::fputs("]\n}\n",file)>=0&&::fclose(file)==0);
}
inline rs_context_limits calls(){return {.work={work},.max_classes=64,.tile_classes=4};}
inline rs_part_family_limits family(){rs_part_family_limits out{};out.kernel=calls();return out;}
struct roles{
  memory_budget control{64*mib},domain{64*mib},observations{64*mib},context{64*mib},local{64*mib},scratch{64*mib},primary{64*mib},alternate{64*mib};
  rs_local_domain_budgets budgets(){return {&control,&domain,&observations,&context,&local,&scratch,&primary,&alternate};}
  load_options output(){return {.memory=&primary,.max_nodes=100000,.max_edges=400000};}
  bool empty()const{return !control.current()&&!domain.current()&&!observations.current()&&!context.current()&&!local.current()&&!scratch.current()&&!primary.current()&&!alternate.current();}
};
inline rs_local_domain_allowances allowance(uint64_t w=113,uint64_t p=227){return {work,w,work,p};}
inline rs_local_domain_metrics inspect(const rs_local_domain& d){rs_local_domain_metrics out{};error e{};CHECK372(d.inspect(out,e));return out;}
inline rs_locus_trajectory_limits policy(uint64_t loci=2){rs_locus_trajectory_limits out{};error e{};CHECK372(rs_moderate_locus_policy(loci,calls(),out,e));return out;}
inline void same_boundary(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b){CHECK372(a.revision==b.revision&&a.loci==b.loci&&a.moves==b.moves&&a.starts==b.starts&&a.adoptions==b.adoptions&&a.next_rng==b.next_rng&&a.score==b.score&&a.ua==b.ua&&a.ports==b.ports&&a.contexts==b.contexts&&a.allowances.work_limit==b.allowances.work_limit&&a.allowances.work_spent==b.allowances.work_spent&&a.allowances.persistence_limit==b.allowances.persistence_limit&&a.allowances.persistence_spent==b.allowances.persistence_spent);}
inline larch3::workspace_options workspace_options(){larch3::workspace_options out{};out.aggregate_bytes=uint64_t{2}<<30;out.controller_bytes=out.seed_bytes=out.working_bytes=out.score_bytes=out.merge_bytes=out.output_bytes=64*mib;out.max_nodes=100000;out.max_edges=400000;out.max_node_site_work=work;out.tile_sites=4;return out;}
} // namespace app372_bootstrap
