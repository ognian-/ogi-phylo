#include "rs_site_pattern_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace pf=rs_site_pattern_test;
constexpr uint64_t mib=uint64_t{1}<<20;
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS sparse rows:%d %s stage=%s\n",line,expression,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct event {uint64_t node{},site{};uint8_t mask{};};
struct authored {
  pf::specification shape{};event events[256]{};uint64_t count{};
  void add(uint64_t node,uint64_t site,uint8_t mask){CHECK(count<256);events[count++]={node,site,mask};}
};
pf::specification final_specification(const authored& input){
  auto out=input.shape;
  // Dense source semantics: the last authored incoming mask wins at that site.
  for(uint64_t i=0;i<input.count;++i){const auto& e=input.events[i];CHECK(e.node&&e.node<out.nodes&&e.site&&e.site<=out.sites&&e.mask&&e.mask<16);out.overrides[e.node][e.site-1]=e.mask;}
  return out;
}
authored nested(){
  authored out{};out.shape.nodes=12;out.shape.sites=16;
  const uint64_t parents[]{pf::none,0,1,2,3,4,4,3,2,1,9,9};
  for(unsigned n=0;n<12;++n)out.shape.parent[n]=parents[n];
  for(unsigned site=0;site<16;++site)out.shape.reference[site]=uint8_t(site%4);
  out.shape.names[5]=4;out.shape.names[6]=2;out.shape.names[8]=3;out.shape.names[10]=2;
  // Unsorted insertions make the active slot order differ from site order.
  out.add(2,4,12);out.add(2,1,2);out.add(2,3,10);out.add(2,2,15);
  // Remove a middle slot, update an existing ambiguity, and insert another.
  out.add(3,1,1);out.add(3,5,8);out.add(3,2,6);
  out.add(4,3,4);out.add(4,5,1);out.add(4,6,15);
  out.add(5,1,15);out.add(5,4,8);out.add(5,6,2);
  // Same-edge insert/remove/reinsert, update/remove, and explicit no-op.
  // Leaves5/6 end equal after different mutation histories;10/11 are empty.
  out.add(6,1,2);out.add(6,1,1);out.add(6,1,15);out.add(6,7,15);out.add(6,7,4);
  out.add(6,4,15);out.add(6,4,8);out.add(6,6,2);out.add(6,2,6);
  return out;
}
bool fixture(graph& g,const load_options& options,error& err,const authored& input){
  const auto source=final_specification(input);uint64_t children[pf::max_nodes]{},clades[pf::max_nodes]{};
  for(uint64_t n=1;n<source.nodes;++n)++children[source.parent[n]];
  char names[pf::max_nodes][pf::max_names][64]{};uint64_t lengths[pf::max_nodes][pf::max_names]{};
  uint64_t strings=source.sites,samples{},alleles{};
  for(uint64_t n=1;n<source.nodes;++n)if(!children[n])for(unsigned k=0;k<pf::name_count(source,n);++k){
    const auto size=pf::name(source,n,k,names[n][k]);CHECK(size>0&&size<int(sizeof names[n][k]));lengths[n][k]=uint64_t(size);strings+=uint64_t(size);++samples;
  }
  for(uint64_t i=0;i<input.count;++i)alleles+=pf::population(input.events[i].mask);
  if(!g.initialize({.nodes=source.nodes,.edges=source.nodes-1,.mutations=input.count,.alleles=alleles,.strings=strings,.samples=samples},options,err))return false;
  for(uint64_t site=0;site<source.sites;++site)g.strings[site]=uint8_t("ACGT"[source.reference[site]]);
  g.reference_sequence={0,source.sites};uint64_t mutation{},allele{},sample{},text=source.sites;
  uint8_t dense[pf::max_nodes][pf::max_sites]{};pf::dense_masks(source,dense);
  for(uint64_t node=1;node<source.nodes;++node){const auto parent=source.parent[node];auto& edge=g.edges[node-1];
    edge={.source_id=int64_t(node),.parent=parent,.child=node,.clade=clades[parent]++,.mutation_begin=mutation,.weight=1};
    uint8_t before[pf::max_sites]{};for(uint64_t site=0;site<source.sites;++site)before[site]=dense[parent][site];
    for(uint64_t i=0;i<input.count;++i){const auto& e=input.events[i];if(e.node!=node)continue;
      g.mutations[mutation++]={.position=int32_t(e.site),.parent=int32_t(pf::first(before[e.site-1])),.reference=int32_t(source.reference[e.site-1]),.has_reference=true,.alleles_begin=allele,.allele_count=pf::population(e.mask)};
      for(unsigned state=0;state<4;++state)if(e.mask&(1u<<state))g.alleles[allele++]=int32_t(state);
      before[e.site-1]=e.mask;++edge.mutation_count;
    }
    if(!children[node]){g.nodes[node].samples_begin=sample;g.nodes[node].sample_count=pf::name_count(source,node);
      for(unsigned k=0;k<pf::name_count(source,node);++k){g.samples[sample++]={text,lengths[node][k]};for(uint64_t byte=0;byte<lengths[node][k];++byte)g.strings[text+byte]=uint8_t(names[node][k][byte]);text+=lengths[node][k];}
    }
  }
  CHECK(mutation==input.count&&allele==alleles&&sample==samples&&text==strings);return finalize_graph(g,options,err);
}
struct science {uint64_t total{},ua{};};
science enumerate_endpoints(const pf::specification& source){
  // Enumerate every internal endpoint state on authored dense physical rows.
  // Condensed identical terminals have the same free-star message as one mask.
  uint64_t children[pf::max_nodes]{},internal[pf::max_nodes]{},count{};
  for(uint64_t node=1;node<source.nodes;++node)++children[source.parent[node]];
  for(uint64_t node=1;node<source.nodes;++node)if(children[node])internal[count++]=node;
  CHECK(count<8);uint8_t masks[pf::max_nodes][pf::max_sites]{};pf::dense_masks(source,masks);science out{};
  for(uint64_t site=0;site<source.sites;++site){uint64_t minimum=pf::none;uint8_t roots{};
    if(!children[1]){minimum=0;roots=masks[1][site];}
    else for(uint64_t assignment=0;assignment<(uint64_t{1}<<(2*count));++assignment){uint8_t states[pf::max_nodes]{};uint64_t packed=assignment,cost{};
      for(uint64_t i=0;i<count;++i){states[internal[i]]=uint8_t(packed&3);packed>>=2;}
      for(uint64_t node=2;node<source.nodes;++node){const auto parent=states[source.parent[node]];
        cost+=children[node]?uint64_t(parent!=states[node]):uint64_t(!(masks[node][site]&(1u<<parent)));
      }
      if(cost<minimum){minimum=cost;roots=0;}if(cost==minimum)roots|=uint8_t(1u<<states[1]);
    }
    // Match the documented inside-argmin UA tie policy, before closure.
    const auto ua=uint64_t(!(roots&(1u<<source.reference[site])));out.total+=minimum+ua;out.ua+=ua;
  }
  return out;
}
uint64_t active_visits(const pf::specification& source){
  const auto dense=pf::dense_oracle(source);uint64_t total{};
  for(uint64_t leaf=0;leaf<dense.logical;++leaf)if(!dense.name_index[leaf])for(uint64_t site=0;site<source.sites;++site)total+=dense.masks[dense.physical_node[leaf]][site]!=uint8_t(1u<<source.reference[site]);
  return total;
}
uint64_t maximum_active(const authored& input){
  const auto source=final_specification(input);uint8_t dense[pf::max_nodes][pf::max_sites]{};pf::dense_masks(source,dense);uint64_t maximum{};
  for(uint64_t node=1;node<source.nodes;++node){uint8_t current[pf::max_sites]{};
    for(uint64_t site=0;site<source.sites;++site)current[site]=dense[source.parent[node]][site];
    for(uint64_t e=0;e<input.count;++e)if(input.events[e].node==node){current[input.events[e].site-1]=input.events[e].mask;uint64_t size{};
      for(uint64_t site=0;site<source.sites;++site)size+=current[site]!=uint8_t(1u<<source.reference[site]);if(size>maximum)maximum=size;
    }
  }
  return maximum;
}
void no_preparation(const rs_score_metrics& r){
  CHECK(!r.row_scan_work&&!r.row_prepare_work&&!r.row_active_entries&&!r.row_state_updates&&!r.row_sort_comparisons&&!r.row_peak_active&&!r.row_state_bytes&&!r.row_active_bytes&&!r.row_snapshot_bytes);
  CHECK(!r.pattern_work&&!r.pattern_entries&&!r.pattern_probes&&!r.pattern_comparisons&&!r.pattern_scratch_bytes);
}
void compare(const rs_tree& tree,const authored& input,const rs_score_metrics& report,bool collisions){
  const auto source=final_specification(input);const auto dense=pf::dense_oracle(source);error err{};
  CHECK(tree.usable()&&report.prepared&&!report.completed&&report.status==rs_status::ready);
  CHECK(tree.leaf_count()==dense.logical&&tree.physical_leaf_count()==dense.physical&&tree.payload_count()==dense.payloads&&tree.site_count()==source.sites&&tree.class_count()==dense.classes);
  CHECK(report.observation_entries==dense.entries&&report.pattern_entries==dense.entries);
  CHECK(!report.row_scan_work&&report.row_prepare_work&&report.row_active_entries==active_visits(source)&&report.row_peak_active==maximum_active(input)&&report.row_state_updates==2*input.count);
  CHECK(report.work>=report.row_prepare_work+report.pattern_work&&report.row_state_bytes>=9*source.sites);
  if(!report.row_active_entries)CHECK(!report.row_sort_comparisons&&!report.row_snapshot_bytes);
  if(!report.row_peak_active)CHECK(!report.row_active_bytes);
  for(uint64_t logical=0;logical<dense.logical;++logical){char full[64]{};const auto length=pf::name(source,dense.physical_node[logical],dense.name_index[logical],full);uint64_t actual=pf::none;
    for(uint64_t leaf=0;leaf<tree.leaf_count();++leaf){const auto name=tree.name(leaf);if(name.size==uint64_t(length)&&!memcmp(name.data,full,size_t(length))){CHECK(actual==pf::none);actual=leaf;}}
    CHECK(actual!=pf::none);
    for(uint64_t site=0;site<source.sites;++site){uint8_t mask{};CHECK(tree.mask(actual,site+1,mask,err)&&mask==dense.masks[dense.physical_node[logical]][site]);}
    for(uint64_t other=0;other<logical;++other){char prior[64]{};const auto size=pf::name(source,dense.physical_node[other],dense.name_index[other],prior);uint64_t rank=pf::none;
      for(uint64_t leaf=0;leaf<tree.leaf_count();++leaf){const auto name=tree.name(leaf);if(name.size==uint64_t(size)&&!memcmp(name.data,prior,size_t(size)))rank=leaf;}CHECK(rank!=pf::none);
      bool equal=true;for(uint64_t site=0;site<source.sites;++site)equal=equal&&dense.masks[dense.physical_node[logical]][site]==dense.masks[dense.physical_node[other]][site];
      CHECK((tree.payload_id(actual)==tree.payload_id(rank))==equal);
    }
  }
  for(uint64_t site=0;site<source.sites;++site)CHECK(tree.site_class(site+1)==dense.mapping[site]);
  for(uint64_t id=0;id<dense.classes;++id){const auto* cls=tree.class_info(id);CHECK(cls&&cls->representative_site==dense.representatives[id]&&cls->weight==dense.weights[id]&&cls->reference==source.reference[dense.representatives[id]-1]);if(collisions)CHECK(cls->hash==1);}
}
void evaluate(const authored& input,storage_backend storage,bool collisions,uint32_t workers){
  memory_budget raw{16*mib},owned{16*mib};const auto expected=enumerate_endpoints(final_specification(input));
  {rs_tree tree{};error err{};rs_score_metrics preparation{};
    {graph source{};CHECK(fixture(source,{.memory=&raw,.storage=storage,.workers=workers},err,input)&&tree.initialize(source,{.memory=&owned,.force_hash_collisions=collisions},{},preparation,err));}
    CHECK(!raw.current()&&!owned.scratch_current());compare(tree,input,preparation,collisions);
    CHECK(owned.peak()>=preparation.row_state_bytes+preparation.row_active_bytes+preparation.row_snapshot_bytes);
    rs_score_metrics score{};CHECK(tree.score({},score,err)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua);no_preparation(score);
    CHECK(score.work);rs_score_metrics censored{};CHECK(!tree.score({score.work-1},censored,err)&&!censored.completed&&!censored.score&&!censored.ua_score&&tree.usable());no_preparation(censored);
  }
  CHECK(!raw.current()&&!owned.current()&&!owned.scratch_current());
}
void directed_and_generated_dense_controls(){
  stage="nested duplicate/default/undo rows";const storage_backend storages[]{storage_backend::chain,storage_backend::cdra};const bool modes[]{false,true};const uint32_t workers[]{1,4};
  const auto input=nested();const auto dense=pf::dense_oracle(final_specification(input));CHECK(dense.logical==13&&dense.physical==6&&dense.payloads==4&&dense.entries==10&&active_visits(final_specification(input))==12&&maximum_active(input)==5);
  for(auto storage:storages)for(bool collision:modes)for(auto count:workers){evaluate(input,storage,collision,count);auto reversed=input;reversed.shape.reverse_names=true;evaluate(reversed,storage,collision,count);}
  stage="all allowed masks/reference states";authored all{};all.shape.nodes=2;all.shape.sites=60;all.shape.names[1]=4;
  for(unsigned ref=0;ref<4;++ref)for(unsigned mask=1;mask<16;++mask){const auto site=ref*15+mask;all.shape.reference[site-1]=uint8_t(ref);all.add(1,site,uint8_t(mask));}
  for(bool collision:modes)evaluate(all,storage_backend::cdra,collision,4);
  stage="all-reference empty payloads";authored empty{};empty.shape.sites=16;empty.shape.names[2]=4;empty.shape.names[3]=3;
  for(unsigned site=0;site<16;++site)empty.shape.reference[site]=uint8_t(site%4);
  for(bool collision:modes)evaluate(empty,storage_backend::chain,collision,1);
  stage="deterministic dense undo corpus";uint32_t random=0x2420beef;
  const auto next=[&]() noexcept {random=random*1664525u+1013904223u;return random;};
  for(unsigned trial=0;trial<24;++trial){auto generated=nested();generated.count=0;generated.shape.reverse_names=bool(trial&1);
    for(uint64_t node=1;node<generated.shape.nodes;++node)for(unsigned e=0;e<4;++e){const auto site=uint64_t(next()%16+1);const auto mask=uint8_t(next()%15+1);generated.add(node,site,mask);if(e==2)generated.add(node,site,uint8_t(1u<<generated.shape.reference[site-1]));}
    evaluate(generated,trial&1?storage_backend::cdra:storage_backend::chain,bool(trial&2),trial&1?4:1);
  }
  puts("sparse rows: authored dense masks/classes and exhaustive internal endpoint states cover duplicate writes, nested backmutations, sibling undo, condensed names and collisions");
}
void exact_work_and_byte_fences(){
  stage="exact work/bytes";const auto input=nested();memory_budget raw{16*mib};graph source{};error err{};CHECK(fixture(source,{.memory=&raw},err,input));uint64_t work{},peak{},pattern{};
  {memory_budget memory{16*mib};{rs_tree tree{};rs_score_metrics report{};CHECK(tree.initialize(source,{.memory=&memory,.force_hash_collisions=true},{},report,err));work=report.work;pattern=report.pattern_work;peak=memory.peak();CHECK(work>pattern&&pattern&&peak);}CHECK(!memory.current()&&!memory.scratch_current());}
  {memory_budget memory{peak};{rs_tree tree{};rs_score_metrics report{};CHECK(tree.initialize(source,{.memory=&memory,.force_hash_collisions=true},{work},report,err));compare(tree,input,report,true);CHECK(report.work==work&&memory.peak()==peak);}CHECK(!memory.current()&&!memory.scratch_current());}
  const uint64_t caps[]{0,1,work-pattern-1,work-pattern,work-1};
  for(uint64_t cap:caps){memory_budget memory{16*mib};{rs_tree tree{};rs_score_metrics report{};CHECK(!tree.initialize(source,{.memory=&memory,.force_hash_collisions=true},{cap},report,err));CHECK(err.code==errc::resource_limit&&report.status==rs_status::incomplete&&!report.prepared&&!report.completed&&!tree.usable()&&!report.score&&!report.ua_score&&report.work<=cap);CHECK(!memory.scratch_current());
      rs_score_metrics score{};CHECK(!tree.score({},score,err)&&!score.completed&&!score.score&&!score.ua_score);no_preparation(score);
    }CHECK(!memory.current()&&!memory.scratch_current());}
  {memory_budget memory{peak-1};{rs_tree tree{};rs_score_metrics report{};CHECK(!tree.initialize(source,{.memory=&memory,.force_hash_collisions=true},{},report,err)&&err.code==errc::resource_limit&&!tree.usable()&&!report.prepared&&!report.completed&&!report.score&&!report.ua_score);CHECK(!memory.scratch_current());}CHECK(!memory.current()&&!memory.scratch_current());}
  puts("sparse rows: exact work and owned-byte peak succeed; boundary-1 and phase cuts remain incomplete/unavailable with scratch retired");
}
void physical_leaf_pressure(){
  stage="64physical x8192sites sparse pressure";constexpr uint64_t sites=8192,leaves=64,changed=4096;memory_budget raw{16*mib},owned{16*mib};error err{};
  {rs_tree tree{};rs_score_metrics report{};
    {char names[leaves][48]{};uint64_t lengths[leaves]{},bytes=sites;for(uint64_t leaf=0;leaf<leaves;++leaf){const auto n=snprintf(names[leaf],sizeof names[leaf],"physical-sparse-original-%03llu",static_cast<unsigned long long>(leaf));CHECK(n>0&&n<int(sizeof names[leaf]));lengths[leaf]=uint64_t(n);bytes+=uint64_t(n);}
      graph source{};CHECK(source.initialize({.nodes=leaves+2,.edges=leaves+1,.mutations=1,.alleles=4,.strings=bytes,.samples=leaves},{.memory=&raw,.storage=storage_backend::cdra,.workers=4},err));
      for(uint64_t site=0;site<sites;++site)source.strings[site]=uint8_t("ACGT"[site%4]);source.reference_sequence={0,sites};uint64_t text=sites;
      source.edges[0]={.parent=0,.child=1,.mutation_count=1};source.mutations[0]={.position=int32_t(changed),.parent=3,.reference=3,.has_reference=true,.allele_count=4};for(unsigned state=0;state<4;++state)source.alleles[state]=int32_t(state);
      for(uint64_t leaf=0;leaf<leaves;++leaf){source.edges[leaf+1]={.parent=1,.child=leaf+2,.clade=leaf};source.nodes[leaf+2].samples_begin=leaf;source.nodes[leaf+2].sample_count=1;source.samples[leaf]={text,lengths[leaf]};for(uint64_t byte=0;byte<lengths[leaf];++byte)source.strings[text+byte]=uint8_t(names[leaf][byte]);text+=lengths[leaf];}
      CHECK(finalize_graph(source,{.memory=&raw},err)&&tree.initialize(source,{.memory=&owned,.force_hash_collisions=true},{},report,err));
    }
    CHECK(!raw.current()&&!owned.scratch_current());CHECK(tree.leaf_count()==leaves&&tree.physical_leaf_count()==leaves&&tree.payload_count()==1&&tree.class_count()==5);
    CHECK(!report.row_scan_work&&report.row_prepare_work<8*sites&&report.row_active_entries==leaves&&report.row_peak_active==1&&report.row_state_updates==2&&!report.row_sort_comparisons&&report.observation_entries==1&&report.pattern_entries==1&&report.pattern_work<32*sites);
    for(uint64_t leaf=0;leaf<leaves;++leaf)for(uint64_t site=1;site<=sites;++site){uint8_t mask{};CHECK(tree.mask(leaf,site,mask,err)&&mask==(site==changed?15:uint8_t(1u<<((site-1)%4))));}
    for(uint64_t site=1;site<=sites;++site)CHECK(tree.site_class(site)==(site==changed?4:(site-1)%4));
    for(uint64_t id=0;id<5;++id){const auto* cls=tree.class_info(id);CHECK(cls&&cls->representative_site==(id==4?changed:id+1)&&cls->weight==(id==4?1:sites/4-uint64_t(id==3)));}
    rs_score_metrics score{};CHECK(tree.score({},score,err)&&score.completed&&!score.score&&!score.ua_score);no_preparation(score);
  }
  CHECK(!owned.current()&&!owned.scratch_current());puts("sparse rows:64 physical leaves/8192 sites visit64 active entries before one-payload dedup; no leaf-by-site row scan, without a whole-pipeline complexity claim");
}
void source_retired_downstream(){
  stage="source-retired fold/envelope/joint/checkpoint";const auto input=nested();const auto expected=enumerate_endpoints(final_specification(input));memory_budget raw{16*mib},owner{16*mib},joint_memory{16*mib},query{16*mib},writer{65552},reload_graph{8*mib},reload_fold{8*mib};
  char path[]="/tmp/ogi-rs-sparse-row-checkpoint-XXXXXX";const auto descriptor=mkstemp(path);CHECK(descriptor>=0&&!close(descriptor)&&!unlink(path));
  {rs_fold witness{};error err{};
    {rs_fold carrier{};rs_fold_metrics preparation{};
      {graph source{};CHECK(fixture(source,{.memory=&raw},err,input)&&carrier.initialize(source,{.memory=&owner,.force_hash_collisions=true},{},preparation,err));}
      CHECK(!raw.current());compare(carrier.observations(),input,preparation.observations,true);
      {buffer<rs_envelope_row> rows{};rs_envelope_metrics envelope{};CHECK(carrier.envelopes(query,{},rows,envelope,err)&&envelope.completed&&envelope.relaxed_total==expected.total);}
      CHECK(!query.current());rs_joint_metrics joint{};CHECK(witness.optimize_root_from(carrier,{.memory=&joint_memory},query,{},joint,err)&&joint.completed&&joint.verified&&joint.derivations==1&&joint.derivations_scored==1&&joint.score==expected.total&&joint.ua_score==expected.ua);no_preparation(joint.verification);
    }
    CHECK(!raw.current()&&!query.current());rs_score_metrics score{};CHECK(witness.score({},score,err,&query)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua);no_preparation(score);
    rs_checkpoint_metrics checkpoint{};CHECK(witness.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},checkpoint,err)&&checkpoint.completed&&checkpoint.verified&&checkpoint.published&&checkpoint.source_score.score==expected.total&&checkpoint.reload_score.score==expected.total&&checkpoint.reload_score.ua_score==expected.ua);no_preparation(checkpoint.source_score);no_preparation(checkpoint.reload_score);
    CHECK(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());
  }
  CHECK(!owner.current()&&!joint_memory.current()&&!query.current()&&!unlink(path));puts("sparse rows: source-retired dense-equivalent observations feed fixed folds, envelopes, D1 joint verification and native checkpoint reload");
}
} // namespace
int main(){directed_and_generated_dense_controls();exact_work_and_byte_fences();physical_leaf_pressure();source_retired_downstream();puts("RS sparse physical rows: PASS");}
