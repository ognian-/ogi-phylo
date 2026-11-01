#pragma once
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/rs_part_family.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// New literal sources only. No earlier fixture/scorer or production response
// is an input to the expected topology, masks, class table or TOTAL/UA table.
namespace rs_scaffold_test {
using namespace ogi_phylo;
namespace l=larch3;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr unsigned max_ports=65,max_leaves=3*max_ports,max_nodes=2*max_leaves;
[[noreturn]] inline void failure(const char* text,int line){
  fprintf(stderr,"scaffold original:%d %s\n",line,text);abort();
}
#define SCAFFOLD_CHECK(x) do{if(!(x))::rs_scaffold_test::failure(#x,__LINE__);}while(false)
struct node{int left{-1},right{-1},leaf{-1};};
struct tree{node nodes[max_nodes]{};unsigned ports{4},leaves{12},count{12};int root{-1};};
inline int join(tree& t,int a,int b){
  SCAFFOLD_CHECK(a>=0&&b>=0&&t.count<max_nodes);
  const auto id=int(t.count++);t.nodes[unsigned(id)].left=a;t.nodes[unsigned(id)].right=b;return id;
}
inline tree display(uint64_t donor_bits=0,unsigned ports=4,bool reverse_build=false,bool all_donor=false){
  SCAFFOLD_CHECK(ports&&ports<=max_ports);tree t{};t.ports=ports;t.leaves=3*ports;t.count=t.leaves;
  for(unsigned i=0;i<t.leaves;++i)t.nodes[i].leaf=int(i);
  int roots[max_ports]{};
  for(unsigned iteration=0;iteration<ports;++iteration){
    const unsigned p=reverse_build?ports-1-iteration:iteration;const auto a=int(3*p);
    const bool donor=all_donor||(p<64&&bool(donor_bits&(uint64_t{1}<<p)));
    roots[p]=donor?join(t,a,join(t,a+1,a+2)):join(t,join(t,a,a+1),a+2);
  }
  for(unsigned count=ports;count>1;){unsigned next{};
    for(unsigned i=0;i<count;i+=2)roots[next++]=i+1<count?join(t,roots[i],roots[i+1]):roots[i];count=next;
  }
  t.root=roots[0];SCAFFOLD_CHECK(t.count==2*t.leaves-1);return t;
}
inline tree comb(uint64_t bits=0){
  auto t=display(bits);t.count=20;
  t.root=join(t,13,join(t,15,join(t,17,19)));SCAFFOLD_CHECK(t.count==23);return t;
}
inline void name(unsigned leaf,char (&out)[32]){
  const auto n=snprintf(out,sizeof out,"scaffold-leaf-%03u",leaf);SCAFFOLD_CHECK(n>0&&n<int(sizeof out));
}
inline byte_view text(const char* value){return {reinterpret_cast<const uint8_t*>(value),strlen(value)};}
struct data{
  uint8_t reference[3]{},masks[max_leaves][3]{};
  const char* identity{"scaffold-independent-literal-v1"};bool wrong_name{};
};
inline data observations(unsigned ports=4,bool constant=false){
  data d{};constexpr uint8_t values[3][3]{{2,2,1},{2,2,2},{1,1,2}};
  for(unsigned leaf=0;leaf<3*ports;++leaf)for(unsigned site=0;site<3;++site)
    d.masks[leaf][site]=constant?1:values[leaf%3][site];return d;
}
inline unsigned population(uint8_t value){unsigned count{};for(unsigned s=0;s<4;++s)count+=bool(value&(1u<<s));return count;}
inline bool fixture(graph& g,const load_options& options,error& e,const tree& t,const data& d,bool permute=false){
  uint64_t strings=3+strlen(d.identity),alleles{};char names[max_leaves][32]{};
  for(unsigned leaf=0;leaf<t.leaves;++leaf){name(leaf,names[leaf]);if(d.wrong_name&&leaf==0)names[leaf][0]='x';strings+=strlen(names[leaf]);
    for(unsigned site=0;site<3;++site)alleles+=population(d.masks[leaf][site]);}
  if(!g.initialize({.nodes=t.count+1,.edges=t.count,.mutations=3*t.leaves,.alleles=alleles,.strings=strings,.samples=t.leaves},options,e))return false;
  const auto map=[&](uint64_t id){return permute?t.count-id:id;};
  for(unsigned site=0;site<3;++site)g.strings[site]=uint8_t("ACGT"[d.reference[site]]);g.reference_sequence={0,3};
  uint64_t text_at=3;g.reference_id={text_at,strlen(d.identity)};
  for(size_t i=0;i<strlen(d.identity);++i)g.strings[text_at+i]=uint8_t(d.identity[i]);text_at+=strlen(d.identity);
  for(unsigned leaf=0;leaf<t.leaves;++leaf){const auto length=strlen(names[leaf]);g.samples[leaf]={text_at,length};
    for(size_t i=0;i<length;++i)g.strings[text_at+i]=uint8_t(names[leaf][i]);text_at+=length;
    auto& out=g.nodes[map(leaf+1)];out.samples_begin=leaf;out.sample_count=1;out.compat_sample_present=true;out.compat_sample=g.samples[leaf];}
  uint64_t edge_at{},mutation_at{},allele_at{};
  const auto edge=[&](uint64_t parent,int child,unsigned side){
    auto& out=g.edges[permute?t.count-1-edge_at:edge_at];
    out={.source_id=int64_t(7001+17*edge_at),.parent=map(parent),.child=map(uint64_t(child)+1),.clade=side,.mutation_begin=mutation_at,.weight=11};++edge_at;
    const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
    for(unsigned site=0;site<3;++site){const auto mask=d.masks[unsigned(leaf)][site];
      g.mutations[mutation_at++]={.position=int32_t(site+1),.parent=int32_t(d.reference[site]),.reference=int32_t(d.reference[site]),.has_reference=true,.alleles_begin=allele_at,.allele_count=population(mask)};
      for(unsigned s=0;s<4;++s)if(mask&(1u<<s))g.alleles[allele_at++]=int32_t(s);++out.mutation_count;}
  };
  edge(0,t.root,0);for(unsigned id=t.leaves;id<t.count;++id){edge(id+1,t.nodes[id].left,0);edge(id+1,t.nodes[id].right,1);}
  return edge_at==t.count&&mutation_at==3*t.leaves&&allele_at==alleles&&text_at==strings&&finalize_graph(g,options,e);
}
inline void initialize(rs_fold& fold,memory_budget& memory,const tree& t,const data& d,storage_backend storage=storage_backend::chain,bool permute=false,rs_normalization normalization=rs_normalization::input_order_left_comb){
  memory_budget raw{32*mib};graph g{};error e{};rs_fold_metrics report{};
  SCAFFOLD_CHECK(fixture(g,{.memory=&raw,.storage=storage},e,t,d,permute)&&
    fold.initialize(g,{.memory=&memory,.storage=storage,.force_hash_collisions=true},normalization,{},report,e));
}
inline bool exact_members(const rs_fold& fold,uint64_t cut,unsigned first,unsigned count){
  auto cursor=fold.begin_clade(cut);uint64_t leaf{},seen{};
  while(fold.next_clade(cursor,leaf)){if(leaf<first||leaf>=first+count)return false;++seen;}return seen==count;
}
inline uint64_t cut(const rs_fold& fold,unsigned first,unsigned count=3){
  uint64_t result=none;for(uint64_t i=0;i<fold.node_count();++i)if(exact_members(fold,i,first,count)){
    SCAFFOLD_CHECK(result==none);result=i;}SCAFFOLD_CHECK(result!=none);return result;
}
inline void parts(const rs_fold& carrier,rs_scaffold_part* out,unsigned count,uint64_t mask=0,bool swapped=false){
  for(unsigned p=0;p<count;++p)out[p]={cut(carrier,3*p),uint64_t(p<64&&bool(mask&(uint64_t{1}<<p)))^uint64_t(swapped),0,0};
}
inline void topology(const rs_fold& fold,uint64_t id,const tree& want,int expected){
  const auto* actual=fold.node(id);const auto& n=want.nodes[unsigned(expected)];SCAFFOLD_CHECK(actual);
  if(n.leaf>=0){SCAFFOLD_CHECK(actual->logical_leaf==unsigned(n.leaf)&&!actual->partition_count);return;}
  SCAFFOLD_CHECK(actual->logical_leaf==none&&actual->partition_count==1);
  const auto* row=fold.partition(actual->partitions_begin);SCAFFOLD_CHECK(row&&row->slot_count==2);
  for(unsigned side=0;side<2;++side){const auto* slot=fold.slot(row->slots_begin+side);SCAFFOLD_CHECK(slot&&slot->alternative_count==1);
    topology(fold,fold.alternative(slot->alternatives_begin),want,side?n.right:n.left);}
}
inline void original_observations(const rs_fold& fold,const data& d,unsigned ports=4){
  SCAFFOLD_CHECK(fold.observations().leaf_count()==3*ports&&fold.observations().site_count()==3);
  const auto reference=fold.observations().reference_identity();SCAFFOLD_CHECK(reference.size==strlen(d.identity)&&!memcmp(reference.data,d.identity,reference.size));
  error e{};for(unsigned leaf=0;leaf<3*ports;++leaf){char expected[32]{};name(leaf,expected);const auto value=fold.name(leaf);
    SCAFFOLD_CHECK(value.size==strlen(expected)&&!memcmp(value.data,expected,value.size));
    for(unsigned site=0;site<3;++site){uint8_t mask{};SCAFFOLD_CHECK(fold.mask(leaf,site+1,mask,e)&&mask==d.masks[leaf][site]);}}
  // Only three original columns: direct literal byte equality derives their
  // membership/weights independently of the production class index.
  unsigned count{},representative[3]{},weight[3]{},mapping[3]{};
  for(unsigned site=0;site<3;++site){unsigned c{};
    for(;c<count;++c){const auto old=representative[c];bool equal=d.reference[site]==d.reference[old];
      for(unsigned leaf=0;leaf<3*ports;++leaf)equal=equal&&d.masks[leaf][site]==d.masks[leaf][old];if(equal)break;}
    if(c==count)representative[count++]=site;++weight[c];mapping[site]=c;}
  SCAFFOLD_CHECK(fold.observations().class_count()==count);
  for(unsigned c=0;c<count;++c){const auto* row=fold.observations().class_info(c);SCAFFOLD_CHECK(row&&
    row->representative_site==representative[c]+1&&row->weight==weight[c]&&row->reference==d.reference[representative[c]]);}
  for(unsigned site=0;site<3;++site)SCAFFOLD_CHECK(fold.observations().site_class(site+1)==mapping[site]);
}
inline void verified(const rs_fold& fold,const tree& want,const data& d,uint64_t total,uint64_t ua){
  SCAFFOLD_CHECK(fold.usable()&&fold.node_count()==want.count);topology(fold,fold.root(),want,want.root);original_observations(fold,d,want.ports);
  rs_score_metrics score{};error e{};SCAFFOLD_CHECK(fold.score({},score,e)&&score.completed&&score.score==total&&score.ua_score==ua);
}
inline void write(const char* path,const tree& t,const data& d){
  memory_budget memory{32*mib};{graph g{};error e{};SCAFFOLD_CHECK(fixture(g,{.memory=&memory},e,t,d)&&save_native(g,path,memory,e));}SCAFFOLD_CHECK(!memory.current());
}
inline l::workspace_options options(storage_backend backend=storage_backend::chain){
  l::workspace_options out{};out.storage=backend;out.workers=1;out.aggregate_bytes=512*mib;
  out.controller_bytes=32*mib;out.seed_bytes=16*mib;out.working_bytes=16*mib;out.score_bytes=16*mib;
  out.merge_bytes=32*mib;out.output_bytes=16*mib;out.max_nodes=2048;out.max_edges=4096;
  out.max_node_site_work=1000000000;out.tile_sites=1;return out;
}
inline l::rs_fold_handle load(l::workspace& w,const char* label,const char* path){
  error e{};l::object_handle raw{};l::rs_fold_handle result{};l::resident_rs_fold_report report{};
  SCAFFOLD_CHECK(w.load("raw",path,raw,e)&&w.create_rs_fold(label,raw,rs_normalization::input_order_left_comb,{},result,report,e)&&w.drop_graph(raw,e));return result;
}
inline l::rs_part_anchor_selector selector(unsigned first=0,unsigned count=3){
  // The text is immediately consumed; per-thread constant buffers are not
  // needed because native originals are deliberately serial.
  static char buffer[32];name(first,buffer);return {text(buffer),count};
}
inline bool same(l::rs_fold_handle a,l::rs_fold_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
inline void bank_unchanged(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b){
  SCAFFOLD_CHECK(a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.mode==b.mode&&a.version==b.version&&a.anchor_cut==b.anchor_cut&&a.donor_count==b.donor_count&&
    a.family.derivations==b.family.derivations&&a.family.seed_score==b.family.seed_score&&a.family.seed_ua_score==b.family.seed_ua_score&&a.cursor_available==b.cursor_available&&
    a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds&&a.owned_bytes==b.owned_bytes&&a.reserved_bytes==b.reserved_bytes);
}
#undef SCAFFOLD_CHECK
}
