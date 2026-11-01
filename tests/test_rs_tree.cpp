#include "rs_tree_fixture.hpp"
#include <ogi_phylo/rs_tree.hpp>
#include <stdlib.h>

using namespace ogi_phylo;
namespace {
using namespace rs_tree_test;
constexpr uint64_t mib=uint64_t{1}<<20;
uint64_t examples{};
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS observation/objective:%d %s example=%llu\n",line,expression,
  static_cast<unsigned long long>(examples));abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
uint64_t leaf(const rs_tree& tree,uint64_t physical,unsigned name=0){
  char expected[64]{};const auto length=snprintf(expected,sizeof expected,"same-prefix-logical-leaf-%llu-%u",static_cast<unsigned long long>(physical),name);
  for(uint64_t i=0;i<tree.leaf_count();++i){const auto value=tree.name(i);if(value.size==uint64_t(length)&&!memcmp(value.data,expected,size_t(length)))return i;}
  CHECK(false);return none;
}
void mask(const rs_tree& tree,uint64_t physical,uint64_t site,uint8_t expected,unsigned name=0){
  error err{};uint8_t actual=255;CHECK(tree.mask(leaf(tree,physical,name),site,actual,err)&&actual==expected);
}
rs_score_metrics evaluate(const specification& spec,storage_backend storage=storage_backend::chain,uint32_t workers=1){
  ++examples;memory_budget source_memory{32*mib},owned_memory{8*mib};rs_score_metrics completed{};
  {graph source{};load_options source_options{.memory=&source_memory,.storage=storage,.workers=workers};error err{};
    CHECK(fixture(source,source_options,err,spec));rs_tree tree{};rs_score_metrics setup{};
    CHECK(tree.initialize(source,{.memory=&owned_memory}, {},setup,err));
    CHECK(tree.usable()&&setup.prepared&&!setup.completed&&setup.status==rs_status::ready);
    CHECK(tree.score({},completed,err)&&completed.prepared&&completed.completed&&completed.status==rs_status::complete);
    const auto expected=exhaustive(spec);CHECK(expected.total!=none&&completed.score==expected.total&&completed.ua_score==expected.ua);
    CHECK(completed.logical_leaves==expected.logical_leaves&&tree.leaf_count()==expected.logical_leaves&&completed.sites==spec.sites);
    CHECK(completed.resolution==rs_resolution::native_multiway&&completed.classes==tree.class_count());
    uint8_t observations[max_nodes][max_sites]{};masks(spec,observations);uint64_t children[max_nodes]{};
    for(uint64_t n=1;n<spec.nodes;++n)++children[spec.parent[n]];
    for(uint64_t n=1;n<spec.nodes;++n)if(!children[n])for(unsigned j=0;j<(spec.names[n]?spec.names[n]:1);++j)
      for(uint64_t site=0;site<spec.sites;++site)mask(tree,n,site+1,observations[n][site],j);
    CHECK(tree.name(tree.leaf_count()).size==0&&tree.payload_id(tree.leaf_count())==none&&tree.site_class(0)==none&&tree.class_info(tree.class_count())==nullptr);
    uint8_t staged=213;CHECK(!tree.mask(tree.leaf_count(),1,staged,err)&&staged==213);
    CHECK(!tree.mask(0,0,staged,err)&&staged==213);CHECK(!tree.mask(0,spec.sites+1,staged,err)&&staged==213);
  }CHECK(!source_memory.current()&&!owned_memory.current()&&!owned_memory.scratch_current());return completed;
}
void all_two_leaf_mask_and_reference_combinations(){
  // Includes every nonempty ambiguity/missing mask. All free labels, including
  // terminal labels, are independently enumerated by the direct oracle.
  for(unsigned reference=0;reference<4;++reference)for(uint8_t a=1;a<16;++a)for(uint8_t b=1;b<16;++b)
    evaluate(two(a,b,reference));
  const auto cc=evaluate(two(2,2));CHECK(cc.score==1&&cc.ua_score==1); // I(A)=2 but M(A)=1.
  const auto cg=evaluate(two(2,4));CHECK(cg.score==2&&cg.ua_score==1); // UA tie follows INSIDE-optimal root labels.
  const auto missing=evaluate(two(15,15));CHECK(missing.score==0&&missing.ua_score==0);
  for(unsigned reference=0;reference<4;++reference)for(uint8_t observed=1;observed<16;++observed){
    specification one{};one.nodes=2;one.reference[0]=uint8_t(reference);one.overrides[1][0]=observed;evaluate(one);
  }
}
void reference_keys_weights_and_shared_payloads(){
  specification spec{};spec.sites=5;const uint8_t reference[]{0,1,0,0,2},observed[]{1,1,1,2,4};
  for(unsigned site=0;site<5;++site){spec.reference[site]=reference[site];spec.overrides[2][site]=spec.overrides[3][site]=observed[site];}
  memory_budget source_memory{8*mib},owned_memory{8*mib};
  {graph source{};error err{};CHECK(fixture(source,{.memory=&source_memory},err,spec));
    source.nodes[2].compat_sample=source.samples[1]; // Alias must not replace the authoritative full name list.
    rs_tree tree{};rs_score_metrics setup{},score{};
    CHECK(tree.initialize(source,{.memory=&owned_memory,.force_hash_collisions=true},{},setup,err)&&tree.score({},score,err));
    CHECK(score.score==2&&score.ua_score==2&&tree.class_count()==4&&tree.payload_count()==1);
    CHECK(tree.payload_id(leaf(tree,2))==tree.payload_id(leaf(tree,3)));
    const auto repeated=tree.site_class(1),different_reference=tree.site_class(2);CHECK(repeated==tree.site_class(3)&&repeated!=different_reference);
    const auto* a=tree.class_info(repeated);const auto* c=tree.class_info(different_reference);
    CHECK(a&&c&&a->reference==0&&c->reference==1&&a->weight==2&&c->weight==1);
    CHECK(a->representative_site==1&&c->representative_site==2);uint64_t weight{};
    for(uint64_t i=0;i<tree.class_count();++i){const auto* cls=tree.class_info(i);CHECK(cls&&cls->weight);weight+=cls->weight;}CHECK(weight==5);
    const auto direct=exhaustive(spec);CHECK(score.score==direct.total&&score.ua_score==direct.ua);
  }CHECK(!source_memory.current()&&!owned_memory.current());
}
void inherited_raw_masks_and_native_multiway_policy(){
  specification inherited{};inherited.nodes=6;inherited.sites=2;
  const uint64_t parents[]{none,0,1,2,2,1};for(unsigned n=0;n<6;++n)inherited.parent[n]=parents[n];
  inherited.overrides[1][0]=6;inherited.overrides[1][1]=12;inherited.overrides[4][0]=8;inherited.overrides[5][1]=1;
  evaluate(inherited,storage_backend::cdra,4);
  memory_budget source_memory{8*mib},owned_memory{8*mib};
  {graph source{};error err{};CHECK(fixture(source,{.memory=&source_memory},err,inherited));rs_tree tree{};rs_score_metrics metrics{};
    CHECK(tree.initialize(source,{.memory=&owned_memory,.force_hash_collisions=true},{},metrics,err));mask(tree,3,1,6);mask(tree,3,2,12);mask(tree,4,1,8);mask(tree,4,2,12);mask(tree,5,1,6);
    // The stored concrete genome selected C from {C,G}; it cannot recover G.
    bool projected_c{};auto cursor=source.genome_storage.begin(source.nodes[3].genome);genome_entry entry{};
    while(source.genome_storage.next(cursor,entry))if(entry.position==1)projected_c=entry.base==1;CHECK(projected_c);
  }CHECK(!source_memory.current()&&!owned_memory.current());
  specification star{};star.nodes=6;for(unsigned n=2;n<6;++n){star.parent[n]=1;star.overrides[n][0]=n<4?1:2;}
  specification comb{};comb.nodes=8;const uint64_t comb_parents[]{none,0,1,1,3,3,5,5};
  for(unsigned n=0;n<8;++n)comb.parent[n]=comb_parents[n];comb.overrides[2][0]=comb.overrides[4][0]=1;comb.overrides[6][0]=comb.overrides[7][0]=2;
  const auto unresolved=evaluate(star),resolved=evaluate(comb);CHECK(unresolved.score==2&&resolved.score==1);
}
void condensed_names_and_source_retirement(){
  auto spec=two(6,6);spec.names[2]=2;evaluate(spec);
  memory_budget source_memory{8*mib},owned_memory{8*mib};
  {rs_tree tree{};rs_score_metrics setup{};error err{};
    {graph source{};CHECK(fixture(source,{.memory=&source_memory},err,spec));CHECK(tree.initialize(source,{.memory=&owned_memory},{},setup,err));}
    CHECK(!source_memory.current()&&tree.leaf_count()==3&&tree.physical_leaf_count()==2&&tree.payload_count()==1);
    const auto a=leaf(tree,2,0),b=leaf(tree,2,1),c=leaf(tree,3);CHECK(a!=b&&b!=c&&tree.payload_id(a)==tree.payload_id(b)&&tree.payload_id(a)==tree.payload_id(c));
    mask(tree,2,1,6,0);mask(tree,2,1,6,1);mask(tree,3,1,6);rs_score_metrics completed{};
    CHECK(tree.score({},completed,err)&&completed.score==exhaustive(spec).total&&completed.ua_score==exhaustive(spec).ua);
  }CHECK(!owned_memory.current()&&!owned_memory.scratch_current());
}
void honest_work_and_memory_limits(){
  auto spec=two(2,4);memory_budget source_memory{8*mib},owned_memory{8*mib};
  {graph source{};error err{};CHECK(fixture(source,{.memory=&source_memory},err,spec));rs_tree tree{};rs_score_metrics setup{},full{},limited{};
    CHECK(tree.initialize(source,{.memory=&owned_memory},{},setup,err)&&tree.score({},full,err)&&setup.work&&full.work);
    CHECK(!tree.score({0},limited,err)&&err.code==errc::resource_limit&&limited.status==rs_status::incomplete&&!limited.completed&&tree.usable());
    CHECK(!tree.score({full.work-1},limited,err)&&err.code==errc::resource_limit&&limited.status==rs_status::incomplete&&!limited.completed);
    CHECK(tree.score({full.work},limited,err)&&limited.completed&&limited.score==full.score&&limited.ua_score==full.ua_score);
    {memory_budget exact_memory{8*mib};rs_tree exact{};rs_score_metrics metrics{};CHECK(exact.initialize(source,{.memory=&exact_memory},{setup.work},metrics,err)&&metrics.prepared);}
    {memory_budget short_memory{8*mib};rs_tree short_work{};rs_score_metrics metrics{};
      CHECK(!short_work.initialize(source,{.memory=&short_memory},{setup.work-1},metrics,err)&&err.code==errc::resource_limit&&metrics.status==rs_status::incomplete&&!metrics.prepared&&!short_work.usable());}
    {memory_budget small{64};{rs_tree denied{};rs_score_metrics metrics{};CHECK(!denied.initialize(source,{.memory=&small},{},metrics,err)&&err.code==errc::resource_limit&&!denied.usable()&&!metrics.completed);}
      CHECK(!small.current()&&!small.scratch_current());}
  }CHECK(!source_memory.current()&&!owned_memory.current());
  rs_tree unavailable{};rs_score_metrics metrics{};error err{};CHECK(!unavailable.score({},metrics,err)&&!metrics.completed);
}
void a_partial_multiclass_sum_is_not_a_result(){
  auto spec=two(2,4);spec.sites=2;spec.overrides[2][1]=1;spec.overrides[3][1]=2;
  memory_budget source_memory{8*mib},owned_memory{8*mib};
  {graph source{};error err{};CHECK(fixture(source,{.memory=&source_memory},err,spec));rs_tree tree{};rs_score_metrics setup{},full{},limited{},again{};
    CHECK(tree.initialize(source,{.memory=&owned_memory},{},setup,err)&&tree.class_count()==2&&tree.class_info(0)->representative_site==1);
    // The first class alone contributes TOTAL2/UA1. Stopping one work unit
    // short of this two-class pass reaches the second class after that sum.
    CHECK(exhaustive(two(2,4)).total==2&&exhaustive(two(2,4)).ua==1);
    CHECK(tree.score({},full,err)&&full.score==3&&full.ua_score==1&&full.work>1);
    CHECK(!tree.score({full.work-1},limited,err)&&err.code==errc::resource_limit&&limited.status==rs_status::incomplete&&!limited.completed);
    CHECK(limited.score==0&&limited.ua_score==0&&tree.usable());
    CHECK(tree.score({},again,err)&&again.completed&&again.score==full.score&&again.ua_score==full.ua_score&&again.work==full.work);
  }CHECK(!source_memory.current()&&!owned_memory.current()&&!owned_memory.scratch_current());
}
void binary_name_bytes_survive_hash_adoption() {
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  const bool hash_modes[]{false,true};
  for(auto backend:backends)for(bool collisions:hash_modes) {
    memory_budget source_memory{8*mib},owned_memory{8*mib};
    char expected[2][64]{};uint64_t lengths[2]{};
    {
      rs_tree tree{};rs_score_metrics setup{};error err{};
      {
        graph source{};const auto spec=two(2,4);
        CHECK(fixture(source,{.memory=&source_memory,.storage=backend},err,spec));
        CHECK(source.samples.size()==2);
        for(unsigned i=0;i<2;++i) {
          const auto text=source.samples[i];CHECK(text.size>2&&text.size<=64);
          source.strings[text.offset]=0x80;
          source.strings[text.offset+1]=0;
          lengths[i]=text.size;
          for(uint64_t j=0;j<text.size;++j)
            expected[i][j]=char(source.strings[text.offset+j]);
        }
        CHECK(tree.initialize(source,{.memory=&owned_memory,
          .force_hash_collisions=collisions},{},setup,err));
      }
      CHECK(!source_memory.current()&&tree.leaf_count()==2&&tree.payload_count()==2);
      for(unsigned i=0;i<2;++i) {
        uint64_t matches{};
        for(uint64_t leaf=0;leaf<tree.leaf_count();++leaf) {
          const auto actual=tree.name(leaf);
          if(actual.size==lengths[i]&&!memcmp(actual.data,expected[i],size_t(lengths[i])))
            ++matches;
        }
        CHECK(matches==1);
      }
      rs_score_metrics score{};
      CHECK(tree.score({},score,err)&&score.completed&&score.score==2&&score.ua_score==1);
      CHECK(!owned_memory.scratch_current());
    }
    CHECK(!owned_memory.current()&&!source_memory.current());
  }
}
bool alternative_dag(graph& g,load_options o,error& err){
  if(!g.initialize({.nodes=6,.edges=7,.strings=3,.samples=2},o,err))return false;
  g.strings[0]='A';g.strings[1]='x';g.strings[2]='y';g.reference_sequence={0,1};g.samples[0]={1,1};g.samples[1]={2,1};
  for(unsigned n=4;n<6;++n){g.nodes[n].samples_begin=n-4;g.nodes[n].sample_count=1;}
  const uint64_t parents[]{0,1,1,2,2,3,3},children[]{1,2,3,4,5,4,5},slots[]{0,0,0,0,1,0,1};
  for(unsigned i=0;i<7;++i)g.edges[i]={.parent=parents[i],.child=children[i],.clade=slots[i]};return finalize_graph(g,o,err);
}
void invalid_and_unsupported_inputs_are_not_results(){
  for(unsigned variant=0;variant<7;++variant){memory_budget source_memory{8*mib},owned_memory{8*mib};
    {graph source{};error err{};auto spec=two(1,1);if(variant==0)spec.duplicate_names=true;
      CHECK(variant==6?alternative_dag(source,{.memory=&source_memory},err):fixture(source,{.memory=&source_memory},err,spec));
      if(variant==1){source.samples[0].size=0;source.nodes[2].compat_sample.size=0;}
      if(variant==2)source.strings[0]='N';
      if(variant==3)source.mutations[0].allele_count=0; // A->A remains valid under the legacy empty-record projection.
      if(variant==4)source.alleles[0]=4;
      load_options options{.memory=&owned_memory};if(variant==5)options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
      rs_tree tree{};rs_score_metrics metrics{};CHECK(!tree.initialize(source,options,{},metrics,err)&&!tree.usable()&&!metrics.prepared&&!metrics.completed);
      CHECK(metrics.status==rs_status::invalid||metrics.status==rs_status::unsupported);CHECK(err.code==errc::invalid_graph||err.code==errc::unsupported);
    }CHECK(!source_memory.current()&&!owned_memory.current());}
}
}
int main(){
  all_two_leaf_mask_and_reference_combinations();reference_keys_weights_and_shared_payloads();inherited_raw_masks_and_native_multiway_policy();
  condensed_names_and_source_retirement();binary_name_bytes_survive_hash_adoption();honest_work_and_memory_limits();a_partial_multiclass_sum_is_not_a_result();invalid_and_unsupported_inputs_are_not_results();
  printf("RS Stage1: %llu generated fixed-tree cases agree with exhaustive independent endpoint assignments; raw masks, UA, classes, names, ownership, policy and limits hold\n",static_cast<unsigned long long>(examples));
}
