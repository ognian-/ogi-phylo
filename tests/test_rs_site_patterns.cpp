#include "rs_site_pattern_fixture.hpp"
#include "rs_joint_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/rs_context.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace pf=rs_site_pattern_test;namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace uf=rs_union_test;
constexpr uint64_t mib=uint64_t{1}<<20;
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS sparse patterns:%d %s stage=%s\n",line,expression,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void no_preparation(const rs_score_metrics& r){CHECK(!r.row_scan_work&&!r.row_prepare_work&&!r.row_active_entries&&!r.row_state_updates&&!r.row_sort_comparisons&&!r.row_peak_active&&!r.row_state_bytes&&!r.row_active_bytes&&!r.row_snapshot_bytes&&!r.pattern_work&&!r.pattern_entries&&!r.pattern_probes&&!r.pattern_comparisons&&!r.pattern_scratch_bytes);}
void compare(const rs_tree& tree,const pf::specification& source,const rs_score_metrics& setup,bool collisions){
  const auto expected=pf::dense_oracle(source);error err{};
  CHECK(tree.usable()&&setup.prepared&&!setup.completed&&setup.status==rs_status::ready);
  CHECK(tree.class_count()==expected.classes&&tree.leaf_count()==expected.logical&&tree.physical_leaf_count()==expected.physical&&tree.payload_count()==expected.payloads);
  CHECK(setup.classes==expected.classes&&setup.observation_entries==expected.entries&&setup.pattern_entries==expected.entries);
  CHECK(!setup.row_scan_work&&setup.row_prepare_work&&setup.pattern_work&&setup.pattern_probes>=source.sites&&setup.pattern_scratch_bytes);
  CHECK(setup.work>=setup.row_prepare_work+setup.pattern_work);uint64_t weights{};
  for(uint64_t id=0;id<expected.classes;++id){const auto* actual=tree.class_info(id);CHECK(actual);
    CHECK(actual->representative_site==expected.representatives[id]&&actual->weight==expected.weights[id]&&actual->reference==source.reference[expected.representatives[id]-1]);
    if(collisions)CHECK(actual->hash==1);
    weights+=actual->weight;
  }
  CHECK(weights==source.sites);
  for(uint64_t site=0;site<source.sites;++site)CHECK(tree.site_class(site+1)==expected.mapping[site]);
  for(uint64_t logical=0;logical<expected.logical;++logical){char full[64]{};const auto length=pf::name(source,expected.physical_node[logical],expected.name_index[logical],full);uint64_t selected=pf::none;
    for(uint64_t leaf=0;leaf<tree.leaf_count();++leaf){const auto actual=tree.name(leaf);if(actual.size==uint64_t(length)&&!memcmp(actual.data,full,size_t(length))){CHECK(selected==pf::none);selected=leaf;}}
    CHECK(length>0&&selected!=pf::none);
    for(uint64_t site=0;site<source.sites;++site){uint8_t mask{};CHECK(tree.mask(selected,site+1,mask,err)&&mask==expected.masks[expected.physical_node[logical]][site]);}
  }
}
void evaluate(const pf::specification& source,storage_backend storage,bool collisions,uint32_t workers){
  memory_budget raw{16*mib},owned{16*mib};
  {rs_tree tree{};rs_score_metrics setup{};error err{};
    {graph input{};CHECK(pf::fixture(input,{.memory=&raw,.storage=storage,.workers=workers},err,source));CHECK(tree.initialize(input,{.memory=&owned,.force_hash_collisions=collisions},{},setup,err));}
    CHECK(!raw.current());compare(tree,source,setup,collisions);CHECK(!owned.scratch_current()&&setup.pattern_scratch_bytes<=owned.scratch_peak());
    rs_score_metrics score{};CHECK(tree.score({},score,err)&&score.completed&&score.classes==setup.classes);no_preparation(score);
    rs_score_metrics censored{};CHECK(score.work&&!tree.score({score.work-1},censored,err)&&!censored.completed&&!censored.score&&!censored.ua_score&&tree.usable());no_preparation(censored);
  }
  CHECK(!raw.current()&&!owned.current()&&!owned.scratch_current());
}
void exact_reference_columns_not_histograms(){
  stage="reference/payload-identity/collision";const auto directed=pf::discriminators();const auto expected=pf::dense_oracle(directed);const uint64_t mapping[]{0,1,2,3,4,4,5,6};CHECK(expected.classes==7);
  for(unsigned site=0;site<8;++site)CHECK(expected.mapping[site]==mapping[site]);
  const storage_backend storages[]{storage_backend::chain,storage_backend::cdra};const bool hash_modes[]{false,true};const uint32_t workers[]{1,4};
  for(auto storage:storages)for(bool collisions:hash_modes)for(auto count:workers){
    evaluate(directed,storage,collisions,count);auto reordered=directed;reordered.reverse_names=true;reordered.name_owner[2]=3;reordered.name_owner[3]=2;
    for(unsigned site=0;site<8;++site){const auto mask=reordered.overrides[2][site];reordered.overrides[2][site]=reordered.overrides[3][site];reordered.overrides[3][site]=mask;}
    evaluate(reordered,storage,collisions,count);
  }
  puts("sparse classes: swapped payload masks/histograms, reference keys, all-reference repeats and reordered physical rows preserve dense-column class IDs");
}
void all_masks_reference_states_and_condensed_payloads(){
  stage="all60mask/reference columns";pf::specification all{};all.nodes=2;all.sites=60;all.names[1]=4;
  for(unsigned reference=0;reference<4;++reference)for(unsigned mask=1;mask<16;++mask){const auto site=reference*15+mask-1;all.reference[site]=uint8_t(reference);all.overrides[1][site]=uint8_t(mask);}
  const auto expected=pf::dense_oracle(all);CHECK(expected.classes==60&&expected.logical==4&&expected.physical==1&&expected.payloads==1&&expected.entries==56);
  const bool hash_modes[]{false,true};for(bool collisions:hash_modes)evaluate(all,storage_backend::chain,collisions,1);
  all.reverse_names=true;for(bool collisions:hash_modes)evaluate(all,storage_backend::cdra,collisions,4);
  stage="inheritance/duplicate payloads";pf::specification inherited{};inherited.nodes=6;inherited.sites=8;
  const uint64_t parents[]{pf::none,0,1,2,2,1};for(unsigned node=0;node<6;++node)inherited.parent[node]=parents[node];
  inherited.names[3]=3;inherited.names[4]=2;inherited.names[5]=4;
  const uint8_t refs[]{0,1,2,3,0,1,2,3},root[]{6,15,12,3,6,15,12,3};
  for(unsigned site=0;site<8;++site){inherited.reference[site]=refs[site];inherited.overrides[1][site]=root[site];}
  inherited.overrides[5][1]=2;inherited.overrides[5][6]=15;
  const auto dense=pf::dense_oracle(inherited);CHECK(dense.logical==9&&dense.physical==3&&dense.payloads==2);
  const storage_backend storages[]{storage_backend::chain,storage_backend::cdra};for(auto storage:storages)for(bool collisions:hash_modes)evaluate(inherited,storage,collisions,4);
  inherited.reverse_names=true;evaluate(inherited,storage_backend::cdra,true,4);
  puts("sparse classes: all60 mask/reference pairs and inherited ambiguous/missing condensed rows match a dense logical-name oracle without multiplying class weights");
}
void exact_work_and_byte_limits_keep_unavailable_state(){
  stage="exact work/bytes";memory_budget raw{16*mib};graph input{};error err{};const auto spec=pf::discriminators();CHECK(pf::fixture(input,{.memory=&raw},err,spec));
  uint64_t work{},peak{};
  {memory_budget memory{16*mib};{rs_tree tree{};rs_score_metrics setup{};CHECK(tree.initialize(input,{.memory=&memory,.force_hash_collisions=true},{},setup,err));work=setup.work;peak=memory.peak();CHECK(work&&peak);}
    CHECK(!memory.current()&&!memory.scratch_current());}
  {memory_budget memory{peak};{rs_tree tree{};rs_score_metrics setup{};CHECK(tree.initialize(input,{.memory=&memory,.force_hash_collisions=true},{work},setup,err));compare(tree,spec,setup,true);CHECK(memory.peak()==peak);}
    CHECK(!memory.current()&&!memory.scratch_current());}
  const uint64_t limits[]{0,work-1};
  for(uint64_t limit:limits){memory_budget memory{16*mib};{rs_tree tree{};rs_score_metrics setup{};
      CHECK(!tree.initialize(input,{.memory=&memory,.force_hash_collisions=true},{limit},setup,err)&&err.code==errc::resource_limit&&setup.status==rs_status::incomplete&&!setup.prepared&&!setup.completed&&!tree.usable()&&!setup.score&&!setup.ua_score&&setup.work<=limit);
      rs_score_metrics score{};CHECK(!tree.score({},score,err)&&!score.completed&&!score.score&&!score.ua_score);no_preparation(score);
    }CHECK(!memory.current()&&!memory.scratch_current());}
  {memory_budget memory{peak-1};{rs_tree tree{};rs_score_metrics setup{};CHECK(!tree.initialize(input,{.memory=&memory,.force_hash_collisions=true},{},setup,err)&&err.code==errc::resource_limit&&!tree.usable()&&!setup.prepared&&!setup.completed&&!setup.score&&!setup.ua_score);}
    CHECK(!memory.current()&&!memory.scratch_current());}
  puts("sparse classes: exact work and owned-byte fences preserve unavailable/no-score state and retire partial scratch");
}
void sparse_pressure_counts_payload_events_not_logical_site_cells(){
  stage="sparse96x8192";constexpr uint64_t sites=8192,leaves=96,changed=4096;memory_budget raw{16*mib},owned{16*mib};
  {rs_tree tree{};rs_score_metrics setup{};error err{};
    {char names[leaves][48]{};uint64_t lengths[leaves]{},strings=sites;
      for(uint64_t leaf=0;leaf<leaves;++leaf){const auto n=snprintf(names[leaf],sizeof names[leaf],"sparse-condensed-original-%03llu",static_cast<unsigned long long>(leaf));CHECK(n>0&&n<int(sizeof names[leaf]));lengths[leaf]=uint64_t(n);strings+=uint64_t(n);}
      graph g{};CHECK(g.initialize({.nodes=2,.edges=1,.mutations=1,.alleles=4,.strings=strings,.samples=leaves},{.memory=&raw},err));
      for(uint64_t site=0;site<sites;++site)g.strings[site]=uint8_t("ACGT"[site%4]);
      g.reference_sequence={0,sites};uint64_t text=sites;
      for(uint64_t leaf=0;leaf<leaves;++leaf){g.samples[leaf]={text,lengths[leaf]};for(uint64_t byte=0;byte<lengths[leaf];++byte)g.strings[text+byte]=uint8_t(names[leaf][byte]);text+=lengths[leaf];}
      g.nodes[1].sample_count=leaves;g.edges[0]={.parent=0,.child=1,.mutation_count=1};g.mutations[0]={.position=int32_t(changed),.parent=3,.reference=3,.has_reference=true,.allele_count=4};
      for(unsigned state=0;state<4;++state)g.alleles[state]=int32_t(state);
      CHECK(finalize_graph(g,{.memory=&raw},err)&&tree.initialize(g,{.memory=&owned},{},setup,err));
    }
    CHECK(!raw.current()&&tree.leaf_count()==leaves&&tree.physical_leaf_count()==1&&tree.payload_count()==1&&tree.class_count()==5);
    CHECK(!setup.row_scan_work&&setup.row_prepare_work&&setup.row_prepare_work<4*sites&&setup.pattern_entries==1&&setup.observation_entries==1&&setup.pattern_work<32*sites&&setup.pattern_scratch_bytes<leaves*sites);
    for(uint64_t site=1;site<=sites;++site)CHECK(tree.site_class(site)==(site==changed?4:(site-1)%4));
    for(uint64_t id=0;id<5;++id){const auto* cls=tree.class_info(id);CHECK(cls&&cls->representative_site==(id==4?changed:id+1)&&cls->reference==(id==4?3:id)&&cls->weight==(id==4?1:sites/4-uint64_t(id==3)));}
    uint8_t mask{};CHECK(tree.mask(leaves-1,changed,mask,err)&&mask==15);CHECK(tree.mask(leaves-1,changed-1,mask,err)&&mask==4);
    rs_score_metrics score{};CHECK(tree.score({},score,err)&&score.completed&&!score.score&&!score.ua_score);no_preparation(score);
  }
  CHECK(!owned.current()&&!owned.scratch_current());
  puts("sparse classes:96 logical names/8192 sites use one deviation event; sparse row and class preparation report separate work");
}
void source_retired_patterns_feed_envelopes_context_joint_and_checkpoint(){
  stage="downstream source retirement";memory_budget raw{32*mib},a_memory{16*mib},b_memory{16*mib},u_memory{8*mib},joint_memory{8*mib},winner_memory{8*mib},context_memory{8*mib},query{32*mib};
  memory_budget writer{65552},reload_graph{8*mib},reload_fold{8*mib};char path[]="/tmp/ogi-rs-pattern-checkpoint-XXXXXX";const auto descriptor=mkstemp(path);CHECK(descriptor>=0);CHECK(!close(descriptor)&&!unlink(path));
  {rs_fold joint{},winner{};const auto data=jf::observations(jf::scenario::gap);const auto expected=cf::full_score(uf::product_trees[2],jf::direct_domain(data));CHECK(expected.total==9);
    {rs_fold a{},b{},grammar{};error err{};rs_fold_metrics setup{};auto other=data;other.topology.left=other.topology.right=1;
      {graph source{};CHECK(ef::fixture(source,{.memory=&raw},err,data)&&a.initialize(source,{.memory=&a_memory,.force_hash_collisions=true},{},setup,err));}
      {graph source{};CHECK(ef::fixture(source,{.memory=&raw},err,other)&&b.initialize(source,{.memory=&b_memory,.force_hash_collisions=true},{},setup,err));}
      CHECK(!raw.current());rs_union_metrics united{};CHECK(grammar.union_from(a,b,{.memory=&u_memory},query,{},united,err));
      buffer<rs_envelope_row> rows{};rs_envelope_metrics envelope{};CHECK(grammar.envelopes(query,{},rows,envelope,err)&&envelope.completed&&envelope.relaxed_total==7);
      rs_joint_metrics optimized{};CHECK(joint.optimize_root_from(grammar,{.memory=&joint_memory},query,{},optimized,err)&&optimized.verified&&optimized.score==expected.total&&optimized.ua_score==expected.ua);
      rs_context context{};rs_context_metrics preparation{};CHECK(context.initialize(a,cf::form_for_clade(a,7),context_memory,query,{},preparation,err));
      rs_context_joint_metrics contextual{};CHECK(context.optimize_candidate_slot(grammar,0,0,winner,{.memory=&winner_memory},query,{},contextual,err)&&contextual.verified&&contextual.score==expected.total&&contextual.ua_score==expected.ua);
    }
    CHECK(!raw.current()&&!b_memory.current()&&!u_memory.current()&&!context_memory.current());error err{};rs_score_metrics score{};
    CHECK(joint.score({},score,err,&query)&&score.score==expected.total&&score.ua_score==expected.ua);no_preparation(score);
    CHECK(winner.score({},score,err,&query)&&score.score==expected.total&&score.ua_score==expected.ua);no_preparation(score);
    rs_checkpoint_metrics checkpoint{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},checkpoint,err)&&checkpoint.completed&&checkpoint.verified&&checkpoint.published&&checkpoint.reload_score.score==expected.total&&checkpoint.reload_score.ua_score==expected.ua);
    CHECK(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());
  }
  CHECK(!a_memory.current()&&!joint_memory.current()&&!winner_memory.current()&&!query.current());CHECK(!unlink(path));
  puts("sparse classes: independent joint9 versus relaxation7 survives envelope/context/root-joint use, source retirement and mask-preserving checkpoint reload");
}
} // namespace
int main(){exact_reference_columns_not_histograms();all_masks_reference_states_and_condensed_payloads();exact_work_and_byte_limits_keep_unavailable_state();sparse_pressure_counts_payload_events_not_logical_site_cells();source_retired_patterns_feed_envelopes_context_joint_and_checkpoint();puts("RS sparse site patterns: PASS");}
