// Independent App348 original: public contracts/addenda and closed fixtures.
// No selected native/repair/weighted/grammar producer body or diff was read.
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/rs_fold.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/sampling.hpp>
#include "fitch_fixture.hpp"
#include <ogi/coro/stop_token.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
const char* stage="setup";uint64_t imported{},denied{},owned{};
[[noreturn]] void fail(const char* x,int line){fprintf(stderr,"MAT repair:%d %s stage=%s\n",line,x,stage);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
// Bounded authored protobuf fixture encoder, following the old native fixture.
struct wire{
  uint8_t data[16384]{};size_t size{};
  void put(uint8_t v){CHECK(size<sizeof data);data[size++]=v;}
  void var(uint64_t v){do{const auto b=uint8_t(v&127);v>>=7;put(uint8_t(b|(v?128:0)));}while(v);}
  void integer(unsigned f,uint64_t v){var(uint64_t(f)<<3);var(v);}
  void bytes(unsigned f,const void* p,size_t n){var((uint64_t(f)<<3)|2);var(n);for(size_t i=0;i<n;++i)put(static_cast<const uint8_t*>(p)[i]);}
  void message(unsigned f,const wire& w){bytes(f,w.data,w.size);}
  void weight(float v){uint32_t bits{};memcpy(&bits,&v,4);var((uint64_t{6}<<3)|5);for(unsigned i=0;i<4;++i)put(uint8_t(bits>>(8*i)));}
  byte_view view()const{return {data,size,401};}
};
struct link{uint64_t parent,child,clade;unsigned state;};
struct fixture{wire bytes{};link edges[24]{};uint64_t expected[24]{};unsigned count{},logical{},groups{},reassigned{},total{},ua{},name_mask{};bool valid{},aliases{},shared_alias{};};
void add(fixture& f,uint64_t parent,uint64_t child,uint64_t clade,unsigned state,uint64_t final){CHECK(f.count<24);f.edges[f.count]={parent,child,clade,state};f.expected[f.count++]=final;}
void encode(fixture& f,const char* labels,const bool* alias=nullptr){
  static constexpr uint8_t reference[]{'A','A','A','C'},identity[]{'r',0,'m','a','t'};
  f.bytes.bytes(4,reference,sizeof reference);f.bytes.bytes(3,identity,sizeof identity);
  for(unsigned i=0;i<f.count;++i){wire edge;const auto x=f.edges[i];edge.integer(1,100+i);edge.integer(2,x.parent);edge.integer(3,x.clade);edge.integer(4,x.child);edge.weight(i?float(i+1):-0.0f);
    if(x.state)for(unsigned site=1;site<=2;++site){wire m;m.integer(1,site);m.integer(2,0);m.integer(3,x.state);edge.message(5,m);}f.bytes.message(1,edge);}
  for(unsigned node=0;node<16;++node)if(labels[node]){f.name_mask|=1u<<unsigned(labels[node]-'a');wire name;name.integer(1,node);char full[64]{};const auto n=snprintf(full,sizeof full,"%c-original-complete-leaf-name",labels[node]);CHECK(n>0);name.bytes(2,full,size_t(n));if(alias&&alias[node]){uint8_t a[64]{};const auto k=snprintf(reinterpret_cast<char*>(a),sizeof a,"%c-condensed-complete-alias",f.shared_alias?'x':labels[node]);CHECK(k>0);a[k]=0;a[k+1]='X';name.bytes(2,a,size_t(k+2));}f.bytes.message(2,name);}
}
// Cases0/1 expose parent-wide allocation across two bad groups. Duplicate
// A,A alternatives are exact SET classes, not extra repaired clades.
fixture make(unsigned kind,bool aliases=false,bool overflow=false){
  fixture f{};f.aliases=aliases;char labels[16]{};bool alias[16]{};add(f,0,1,0,0,0);
  if(kind==0){for(unsigned i=0;i<4;++i){labels[2+i]=char('a'+i);alias[2+i]=aliases;add(f,1,2+i,i<2?4:9,(i+1)%4,i==0?0:i==1?2:i==2?1:3);}f.logical=aliases?8:4;f.groups=2;f.reassigned=4;f.total=6;f.valid=true;}
  if(kind==1){const uint64_t dense[]{0,0,2,1,1,3};for(unsigned i=0;i<6;++i)add(f,1,2+i,i<3?4:9,i==2?2:0,dense[i]);labels[4]='b';labels[7]='d';labels[8]='a';labels[9]='c';add(f,2,8,0,1,0);add(f,3,8,0,1,0);add(f,5,9,0,3,0);add(f,6,9,0,3,0);f.logical=4;f.groups=2;f.reassigned=6;f.total=6;f.valid=true;}
  if(kind==2||kind==7){const uint64_t clade=kind==7?4:0;labels[4]='a';add(f,1,2,clade,0,clade);add(f,1,3,clade,0,clade);add(f,2,4,0,1,0);add(f,3,4,0,1,0);f.logical=1;f.total=2;f.ua=2;f.valid=true;}
  if(kind==3){labels[4]='b';labels[5]='a';add(f,1,2,4,0,0);add(f,1,3,4,0,0);add(f,1,4,4,2,1);add(f,2,5,0,1,0);add(f,3,5,0,1,0);f.logical=2;f.groups=1;f.reassigned=3;f.total=4;f.ua=2;f.valid=true;}
  if(kind==4||kind==5){
    // Same raw group A={a,b}, B={a,c}, optionally A,A,B: partial
    // DISTINCT-class overlap must remain untouched until explicit validate.
    f.count=0;const unsigned alternatives=kind==5?3:2;for(unsigned i=0;i<alternatives;++i)add(f,0,1+i,0,0,0);
    const unsigned leaf=alternatives+1;labels[leaf]='a';labels[leaf+1]='b';labels[leaf+2]='c';
    for(unsigned i=0;i<alternatives;++i){add(f,1+i,leaf,0,1,0);add(f,1+i,leaf+(i+1==alternatives?2:1),1,i+1==alternatives?3:2,1);}f.logical=3;
  }
  if(kind==6){f.shared_alias=true;labels[2]='a';labels[3]='b';alias[2]=alias[3]=true;add(f,1,2,0,1,0);add(f,1,3,0,1,0);f.logical=3;}
  if(overflow){CHECK(kind==3);for(unsigned i=1;i<=3;++i)f.edges[i].clade=__UINT64_MAX__;}
  encode(f,labels,aliases||f.shared_alias?alias:nullptr);return f;
}
void unchanged(const fixture& f,const wire& before){CHECK(f.bytes.size==before.size&&!memcmp(f.bytes.data,before.data,before.size));}
void edge_science(const graph& g,const fixture& f,bool remapped){
  CHECK(g.edges.size()==f.count);for(unsigned i=0;i<f.count;++i){const auto& actual=g.edges[i];const auto& expected=f.edges[i];CHECK(actual.source_id==int64_t(100+i)&&g.nodes[actual.parent].source_id==int64_t(expected.parent)&&g.nodes[actual.child].source_id==int64_t(expected.child)&&actual.clade==(remapped?f.expected[i]:expected.clade));uint32_t bits{},want{};const auto weight=i?float(i+1):-0.0f;memcpy(&bits,&actual.weight,4);memcpy(&want,&weight,4);CHECK(bits==want);CHECK(actual.mutation_count==(expected.state?2u:0u));for(uint64_t j=0;j<actual.mutation_count;++j){const auto& m=g.mutations[actual.mutation_begin+j];CHECK(m.position==int32_t(j+1)&&m.parent==0&&m.allele_count==1&&g.alleles[m.alleles_begin]==int32_t(expected.state));}}
}
void fold_tree_science(const graph& g,const fixture& f){
  memory_budget memory{16*mib},query{8*mib};error e{};
  static constexpr uint8_t reference[]{'A','A','A','C'},identity[]{'r',0,'m','a','t'};CHECK(g.reference_sequence.size==sizeof reference&&g.reference_id.size==sizeof identity);for(size_t i=0;i<sizeof reference;++i)CHECK(g.strings[g.reference_sequence.offset+i]==reference[i]);for(size_t i=0;i<sizeof identity;++i)CHECK(g.strings[g.reference_id.offset+i]==identity[i]);
  {rs_fold fold{};rs_fold_metrics built{};CHECK(fold.initialize(g,{.memory=&memory},rs_normalization::input_order_left_comb,{},built,e));CHECK(fold.observations().leaf_count()==f.logical&&fold.observations().site_count()==4&&fold.observations().class_count()==3);uint64_t weight{};for(uint64_t c=0;c<3;++c){const auto* info=fold.observations().class_info(c);CHECK(info&&info->weight>0&&info->weight<=2);weight+=info->weight;}CHECK(weight==4&&fold.observations().site_class(1)==fold.observations().site_class(2)&&fold.observations().class_info(fold.observations().site_class(1))->weight==2&&fold.observations().class_info(fold.observations().site_class(3))->weight==1&&fold.observations().class_info(fold.observations().site_class(4))->weight==1);
    unsigned full_seen{},alias_seen{};for(uint64_t leaf=0;leaf<f.logical;++leaf){const auto n=fold.name(leaf);CHECK(n.size>=2&&n.data[0]>='a'&&n.data[0]<='d');const auto bit=1u<<unsigned(n.data[0]-'a');char full[64]{};const auto length=snprintf(full,sizeof full,"%c-original-complete-leaf-name",n.data[0]);if(n.size==unsigned(length)&&!memcmp(n.data,full,size_t(length))){CHECK(!(full_seen&bit));full_seen|=bit;}else{uint8_t alias[64]{};const auto k=snprintf(reinterpret_cast<char*>(alias),sizeof alias,"%c-condensed-complete-alias",n.data[0]);alias[k]=0;alias[k+1]='X';CHECK(f.aliases&&n.size==unsigned(k+2)&&!memcmp(n.data,alias,size_t(k+2))&&!(alias_seen&bit));alias_seen|=bit;}const auto state=unsigned(n.data[0]-'a'+1)%4;for(unsigned site=1;site<=4;++site){uint8_t mask{};CHECK(fold.mask(leaf,site,mask,e));CHECK(mask==(site<=2?1u<<state:site==3?1u:2u));}}CHECK(full_seen==f.name_mask&&alias_seen==(f.aliases?f.name_mask:0u));
    rs_score_metrics score{};CHECK(fold.score({},score,e,&query)&&score.completed&&score.score==f.total&&score.ua_score==f.ua&&!query.current());
  }CHECK(!memory.current());
}
void full_science(const graph& source,const fixture& f){
  // Observe the ENTIRE repaired DAG first; sampling must not replace these
  // all-leaf observations with the states of only one chosen display.
  static constexpr uint8_t reference[]{'A','A','A','C'},identity[]{'r',0,'m','a','t'};CHECK(source.reference_sequence.size==sizeof reference&&source.reference_id.size==sizeof identity);for(size_t i=0;i<sizeof reference;++i)CHECK(source.strings[source.reference_sequence.offset+i]==reference[i]);for(size_t i=0;i<sizeof identity;++i)CHECK(source.strings[source.reference_id.offset+i]==identity[i]);
  unsigned full_seen{},alias_seen{};
  for(uint64_t node=0;node<source.nodes.size();++node)if(source.nodes[node].kind==node_kind::leaf){const auto& leaf=source.nodes[node];CHECK(leaf.sample_count);
    for(uint64_t i=0;i<leaf.sample_count;++i){const auto name=source.samples[leaf.samples_begin+i];CHECK(name.size>=2);const auto matches=[&](const uint8_t* expected,size_t length){if(name.size!=length)return false;for(size_t k=0;k<length;++k)if(source.strings[name.offset+k]!=expected[k])return false;return true;};const auto letter=source.strings[name.offset];CHECK(letter>='a'&&letter<='d');const auto bit=1u<<unsigned(letter-'a');char original[64]{};const auto n=snprintf(original,sizeof original,"%c-original-complete-leaf-name",letter);if(matches(reinterpret_cast<const uint8_t*>(original),size_t(n))){CHECK(!(full_seen&bit));full_seen|=bit;}else{uint8_t alias[64]{};const auto k=snprintf(reinterpret_cast<char*>(alias),sizeof alias,"%c-condensed-complete-alias",letter);alias[k]=0;alias[k+1]='X';CHECK(f.aliases&&matches(alias,size_t(k+2))&&!(alias_seen&bit));alias_seen|=bit;}
      for(unsigned site=1;site<=4;++site){const auto expected=site<=2?unsigned(letter-'a'+1)%4:site==3?0u:1u;CHECK(fitch_test::base(source,node,int32_t(site))==int32_t(expected));}}
  }CHECK(full_seen==f.name_mask&&alias_seen==(f.aliases?f.name_mask:0u));
  memory_budget tree_memory{16*mib},validation_memory{8*mib};
  {tree_sampler sampler{};graph tree{};sampling_metrics sampled{};error e{};
    CHECK(sampler.initialize(source,{.memory=&validation_memory},e)&&sampler.sample(1979,12,tree,{.memory=&tree_memory},sampled,e)&&sampler.verify(tree,{.memory=&validation_memory},e));
    for(uint64_t node=0;node<tree.nodes.size();++node)CHECK(tree.nodes[node].incoming_count==uint64_t(node!=tree.root));
    // The closed fixtures have equal observations in every alternative. Their
    // literal normalized TREE TOTAL/UA witnesses therefore remain unchanged.
    fold_tree_science(tree,f);
  }CHECK(!tree_memory.current()&&!validation_memory.current());
}
void star_weights(const graph& g){CHECK(g.edges.size()==5);unsigned leaves{},root_edges{};for(uint64_t i=0;i<g.edges.size();++i){const auto& edge=g.edges[i];float expected=-0.0f;if(g.nodes[edge.child].kind==node_kind::leaf){const auto& node=g.nodes[edge.child];CHECK(node.sample_count&&g.samples[node.samples_begin].size);const auto letter=g.strings[g.samples[node.samples_begin].offset];CHECK(letter>='a'&&letter<='d');expected=float(letter-'a'+2);++leaves;}else{CHECK(edge.parent==g.root);++root_edges;}uint32_t actual{},want{};memcpy(&actual,&edge.weight,4);memcpy(&want,&expected,4);CHECK(actual==want);}CHECK(leaves==4&&root_edges==1);}
void positive(unsigned kind,bool aliases,storage_backend storage,uint32_t workers){
  stage="raw MAT repair exact set classes, aliases, source bytes, dense order and full science";const auto f=make(kind,aliases);const auto before=f.bytes;memory_budget memory{32*mib};
  {graph g{};error e{};const load_options options{.memory=&memory,.storage=storage,.workers=workers};CHECK(load_native(f.bytes.view(),options,g,e));unchanged(f,before);CHECK(!g.finalized&&g.metrics.native_clade_groups_repaired==f.groups&&g.metrics.native_clade_edges_reassigned==f.reassigned);edge_science(g,f,f.groups!=0);CHECK(finalize_graph(g,options,e));
    if(f.valid){CHECK(validate_semantics(g,options,e)&&validate_semantics_dense(g,options,e));full_science(g,f);}
    else{CHECK(!validate_semantics(g,options,e)&&e.code==errc::invalid_graph);CHECK(!validate_semantics_dense(g,options,e));}
    CHECK(!memory.scratch_current());++imported;
  }CHECK(!memory.current());
}
void limits(){
  stage="separate repair work, cancellation, overflow and actual load budgets";const auto f=make(1);uint64_t work{};
  {memory_budget memory{32*mib};graph g{};error e{};CHECK(load_native(f.bytes.view(),{.memory=&memory},g,e));work=g.metrics.native_clade_repair_work;CHECK(work>0);}
  for(unsigned mode=0;mode<5;++mode){memory_budget memory{mode==3?1u:32*mib};graph g{};error e{};ogi::stop_source stop{};load_options options{.memory=&memory};if(mode==0)options.max_native_clade_work=0;if(mode==1)options.max_native_clade_work=work-1;if(mode==2){CHECK(stop.request_stop());options.native_clade_cancellation=stop.get_token();}const auto input=mode==4?make(3,false,true):f;const auto before=input.bytes;CHECK(!load_native(input.bytes.view(),options,g,e));CHECK(e.code==(mode==4?errc::overflow:errc::resource_limit));unchanged(input,before);CHECK(!g.finalized&&!memory.scratch_current());if(mode!=3){edge_science(g,input,false);CHECK(!g.metrics.native_clade_groups_repaired&&!g.metrics.native_clade_edges_reassigned);}++denied;}
  {memory_budget memory{32*mib};graph g{};error e{};load_options options{.memory=&memory};options.max_native_clade_work=work;CHECK(load_native(f.bytes.view(),options,g,e)&&g.metrics.native_clade_repair_work==work&&g.metrics.native_clade_groups_repaired==2);}
}
void raw_gap(){
  // Equal alternatives are deliberately NOT renumbered by MAT repair. A raw
  // gap therefore imports unchanged, then fails the old finalization boundary.
  stage="equal-only raw gap remains an explicit finalizer rejection";
  const auto f=make(7);const auto before=f.bytes;memory_budget memory{32*mib};
  {graph g{};error e{};const load_options options{.memory=&memory};
    CHECK(load_native(f.bytes.view(),options,g,e)&&!g.finalized);
    CHECK(!g.metrics.native_clade_groups_repaired&&!g.metrics.native_clade_edges_reassigned);
    edge_science(g,f,false);unchanged(f,before);
    CHECK(!finalize_graph(g,options,e)&&e.code==errc::invalid_graph);++denied;
  }CHECK(!memory.current());
}
void owned_reload(){
  stage="owned native save/reload after repaired source retirement";char path[]="/tmp/ogi-mat-repaired-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));const auto f=make(0,true);memory_budget source{32*mib},writer{8*mib};
  {graph g{};error e{};const load_options options{.memory=&source};CHECK(load_native(f.bytes.view(),options,g,e)&&finalize_graph(g,options,e)&&validate_semantics(g,options,e));full_science(g,f);star_weights(g);CHECK(save_native(g,path,writer,e));}
  CHECK(!source.current()&&!writer.current());memory_budget memory{32*mib};
  {input_source input{};graph g{};error e{};const load_options options{.memory=&memory};CHECK(input.open(path,{},memory,e)&&load_native(input.view(),options,g,e)&&g.metrics.native_clade_groups_repaired==0&&g.metrics.native_clade_edges_reassigned==0&&finalize_graph(g,options,e)&&validate_semantics(g,options,e));full_science(g,f);star_weights(g);++owned;}
  CHECK(!memory.current()&&!unlink(path));
}
}
int main(){constexpr storage_backend stores[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};for(auto storage:stores)for(auto n:workers)for(unsigned kind=0;kind<7;++kind)positive(kind,false,storage,n);positive(0,true,storage_backend::chain,1);limits();raw_gap();owned_reload();printf("MAT repair imports=%llu denials=%llu owned_reloads=%llu\n",(unsigned long long)imported,(unsigned long long)denied,(unsigned long long)owned);}
