#include "rs_fold_fixture.hpp"
#include <stdlib.h>

using namespace ogi_phylo;
namespace {
namespace ft=rs_fold_test;namespace tt=rs_tree_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
uint64_t cases{};
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS fold:%d %s case=%llu\n",line,expression,static_cast<unsigned long long>(cases));abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void structure(const rs_fold& fold){
  CHECK(fold.usable()&&fold.node_count()&&fold.root()<fold.node_count());const auto leaves=fold.metrics().logical_leaves;
  CHECK(leaves&&leaves<16&&ft::members(fold,fold.root())==((uint64_t{1}<<leaves)-1));uint64_t parents[32]{},leaf_bits{};
  for(uint64_t leaf=1;leaf<leaves;++leaf)CHECK(ft::lexical(fold.name(leaf-1),fold.name(leaf))<0);
  for(uint64_t id=0;id<fold.node_count();++id){const auto* node=fold.node(id);CHECK(node);const auto parent=ft::members(fold,id);CHECK(parent&&parent!=none);
    if(node->logical_leaf!=none){CHECK(node->logical_leaf<leaves&&!node->partition_count&&parent==(uint64_t{1}<<node->logical_leaf));
      CHECK(!(leaf_bits&parent));leaf_bits|=parent;continue;}
    CHECK(node->partition_count==1);const auto* partition=fold.partition(node->partitions_begin);CHECK(partition&&partition->slot_count==2);uint64_t union_bits{};
    for(uint64_t k=0;k<partition->slot_count;++k){const auto* slot=fold.slot(partition->slots_begin+k);CHECK(slot&&slot->alternative_count==1);
      const auto child=fold.alternative(slot->alternatives_begin);CHECK(child<fold.node_count()&&++parents[child]==1);const auto bits=ft::members(fold,child);
      CHECK(bits&&!(union_bits&bits));union_bits|=bits;
      if(k){const auto* prior=fold.slot(partition->slots_begin+k-1);const auto a=ft::members(fold,fold.alternative(prior->alternatives_begin));
        CHECK((a&(~a+1))<(bits&(~bits+1)));}}
    CHECK(union_bits==parent);}
  CHECK(leaf_bits==((uint64_t{1}<<leaves)-1)&&!parents[fold.root()]);for(uint64_t id=0;id<fold.node_count();++id)if(id!=fold.root())CHECK(parents[id]==1);
  CHECK(!fold.node(fold.node_count())&&!fold.partition(fold.partition_count())&&!fold.slot(fold.slot_count())&&fold.alternative(fold.alternative_count())==none);
}
void prefix(const rs_fold& fold,uint64_t parent,uint64_t left,uint64_t right){
  const auto* node=fold.node(parent);CHECK(node&&node->partition_count==1);const auto* part=fold.partition(node->partitions_begin);CHECK(part&&part->slot_count==2);
  CHECK(ft::members(fold,fold.alternative(fold.slot(part->slots_begin)->alternatives_begin))==left);
  CHECK(ft::members(fold,fold.alternative(fold.slot(part->slots_begin+1)->alternatives_begin))==right);
}
rs_score_metrics evaluate(const tt::specification& spec){
  ++cases;memory_budget source_memory{16*mib},fold_memory{32*mib};rs_score_metrics score{};
  {graph source{};error err{};CHECK(tt::fixture(source,{.memory=&source_memory},err,spec));rs_fold fold{};rs_fold_metrics built{};
    CHECK(fold.initialize(source,{.memory=&fold_memory},{},built,err)&&built.prepared&&built.status==rs_status::ready);structure(fold);
    CHECK(fold.score({},score,err)&&score.completed&&score.status==rs_status::complete&&score.resolution==rs_resolution::canonical_left_comb);
    const auto exact=ft::exhaustive(fold);CHECK(exact.total!=none&&score.score==exact.total&&score.ua_score==exact.ua);
    CHECK(score.logical_leaves==built.logical_leaves&&score.classes==built.classes);
  }CHECK(!source_memory.current()&&!fold_memory.current()&&!fold_memory.scratch_current());return score;
}
void generated_normalized_objectives(){
  constexpr uint8_t masks[]{1,2,4,8,6,15};
  for(unsigned ref=0;ref<4;++ref)for(auto a:masks)for(auto b:masks)for(auto c:masks){tt::specification spec{};spec.nodes=5;spec.parent[4]=1;spec.reference[0]=uint8_t(ref);
    spec.overrides[2][0]=a;spec.overrides[3][0]=b;spec.overrides[4][0]=c;evaluate(spec);}
}
void native_control_and_left_comb_are_distinct(){
  tt::specification star{};star.nodes=6;for(unsigned n=2;n<6;++n){star.parent[n]=1;star.overrides[n][0]=n<4?2:1;}
  const auto native=tt::exhaustive(star);CHECK(native.total==2&&native.ua==0);const auto comb=evaluate(star);CHECK(comb.score==1&&comb.ua_score==0);
  for(unsigned n=2;n<6;++n)star.overrides[n][0]=n<4?1:2;const auto other=evaluate(star);CHECK(other.score==2&&other.ua_score==1);
}
void ordering_unaries_and_true_normalization_fixed_point(){
  memory_budget source_memory{16*mib},variant_memory{32*mib},a_memory{32*mib},b_memory{32*mib},normalized_memory{32*mib},c_memory{32*mib};
  {tt::specification spec{};spec.nodes=6;spec.sites=2;for(unsigned n=2;n<6;++n){spec.parent[n]=1;spec.overrides[n][0]=n<4?2:1;spec.overrides[n][1]=n==5?15:6;}spec.reference[1]=3;
    graph source{},variant{},normalized{};error err{};CHECK(tt::fixture(source,{.memory=&source_memory},err,spec));constexpr uint64_t permutation[]{4,2,5,0,3,1};
    CHECK(ft::copied_variant(source,variant,{.memory=&variant_memory,.storage=storage_backend::cdra,.workers=4},err,permutation,true,2));
    rs_fold a{},b{},c{};rs_fold_metrics am{},bm{},cm{};
    CHECK(a.initialize(source,{.memory=&a_memory,.force_hash_collisions=true},{},am,err));
    CHECK(b.initialize(variant,{.memory=&b_memory,.force_hash_collisions=true},{},bm,err));structure(a);structure(b);CHECK(ft::same(a,b));
    CHECK(bm.contracted_unaries==am.contracted_unaries+2&&am.auxiliary_nodes==2&&bm.auxiliary_nodes==2);
    prefix(a,a.root(),7,8);const auto* root=a.partition(a.node(a.root())->partitions_begin);const auto abc=a.alternative(a.slot(root->slots_begin)->alternatives_begin);prefix(a,abc,3,4);
    CHECK(ft::normalized_graph(a,normalized,{.memory=&normalized_memory},err));CHECK(c.initialize(normalized,{.memory=&c_memory},{},cm,err));structure(c);CHECK(ft::same(a,c)&&cm.auxiliary_nodes==0&&!cm.contracted_unaries);
    rs_score_metrics as{},bs{},cs{};CHECK(a.score({},as,err)&&b.score({},bs,err)&&c.score({},cs,err));
    CHECK(as.score==bs.score&&as.ua_score==bs.ua_score&&as.score==cs.score&&as.ua_score==cs.ua_score&&as.score==ft::exhaustive(a).total);
  }CHECK(!source_memory.current()&&!variant_memory.current()&&!a_memory.current()&&!b_memory.current()&&!normalized_memory.current()&&!c_memory.current());
}
void condensed_identity_classes_and_source_retirement(){
  memory_budget source_memory{16*mib},fold_memory{32*mib};
  {rs_fold fold{};rs_fold_metrics built{};error err{};
    {auto spec=tt::two(6,3);spec.names[2]=spec.names[3]=2;spec.sites=3;spec.reference[1]=1;spec.overrides[2][1]=spec.overrides[3][1]=3;
      spec.overrides[2][2]=spec.overrides[3][2]=15;graph source{};CHECK(tt::fixture(source,{.memory=&source_memory},err,spec));
      CHECK(fold.initialize(source,{.memory=&fold_memory},{},built,err));}
    CHECK(!source_memory.current()&&built.logical_leaves==4&&built.condensed_stars==2&&fold.observations().leaf_count()==4);structure(fold);
    CHECK(ft::members(fold,fold.root())==15);prefix(fold,fold.root(),3,12);error local{};
    uint8_t mask{};CHECK(fold.mask(0,1,mask,local)&&mask==6&&fold.mask(1,1,mask,local)&&mask==6&&fold.mask(2,1,mask,local)&&mask==3);
    CHECK(fold.observations().class_count()==3);rs_score_metrics score{};CHECK(fold.score({},score,err));const auto direct=ft::exhaustive(fold);CHECK(score.score==direct.total&&score.ua_score==direct.ua);
  }CHECK(!fold_memory.current()&&!fold_memory.scratch_current());
}
void limits_and_partial_score_censor(){
  memory_budget source_memory{16*mib},fold_memory{32*mib};
  {auto spec=tt::two(2,4);spec.sites=2;spec.overrides[2][1]=1;spec.overrides[3][1]=2;graph source{};error err{};
    CHECK(tt::fixture(source,{.memory=&source_memory},err,spec));rs_fold fold{};rs_fold_metrics built{};CHECK(fold.initialize(source,{.memory=&fold_memory},{},built,err));
    rs_score_metrics full{},limited{},again{};CHECK(fold.score({},full,err)&&full.score==3&&full.ua_score==1&&full.work);
    CHECK(!fold.score({full.work-1},limited,err)&&limited.status==rs_status::incomplete&&!limited.completed&&!limited.score&&!limited.ua_score&&fold.usable());
    CHECK(fold.score({full.work},again,err)&&again.completed&&again.score==full.score&&again.ua_score==full.ua_score);
    for(unsigned v=0;v<2;++v){memory_budget small{v?64:32*mib};{rs_fold denied{};rs_fold_metrics m{};CHECK(!denied.initialize(source,{.memory=&small},v?rs_limits{}:rs_limits{0},m,err)&&!denied.usable()&&!m.prepared&&m.status==rs_status::incomplete);}
      CHECK(!small.current()&&!small.scratch_current());}
  }CHECK(!source_memory.current()&&!fold_memory.current());
}
}
int main(){generated_normalized_objectives();native_control_and_left_comb_are_distinct();ordering_unaries_and_true_normalization_fixed_point();
  condensed_identity_classes_and_source_retirement();limits_and_partial_score_censor();
  printf("RS fold: %llu generated normalized displays match direct state assignments; canonical clades, reordered wires, unary contraction, reingested fixed point, observations, ownership and limits hold\n",static_cast<unsigned long long>(cases));}
