#include "rs_union_fixture.hpp"
#include <stdlib.h>
using namespace ogi_phylo;
namespace {
namespace fx=rs_union_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS root union:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void initialize(rs_fold& fold,memory_budget& memory,fx::configuration config={}){
  memory_budget source_memory{16*mib};graph source{};error err{};CHECK(fx::fixture(source,{.memory=&source_memory},err,config));rs_fold_metrics metrics{};
  CHECK(fold.initialize(source,{.memory=&memory,.force_hash_collisions=true},{},metrics,err));
}
fx::language language(const rs_fold& fold){fx::language out{};error err{};CHECK(fx::enumerate(fold,fold.root_form(),out,err));return out;}
void products(const rs_fold& fold,bool crossing=false){const auto actual=language(fold);CHECK(actual.count==(crossing?5:4));
  for(const auto* tree:fx::product_trees)CHECK(actual.has(tree));if(crossing)CHECK(actual.has(fx::crossing_tree));}
void direct_fixed_score_controls(){
  for(unsigned left=0;left<2;++left)for(unsigned right=0;right<2;++right){memory_budget memory{32*mib};
    {rs_fold fold{};initialize(fold,memory,{left,right});const auto literal=fx::product_trees[left*2+right];const auto actual=language(fold);CHECK(actual.count==1&&actual.has(literal));
      error err{};rs_score_metrics score{};CHECK(fold.score({},score,err));const auto oracle=fx::exhaustive(literal);CHECK(oracle.total!=fx::none&&score.score==oracle.total&&score.ua_score==oracle.ua);}
    CHECK(!memory.current());}
}
void slot_products_and_retained_crossing_partitions(){
  memory_budget am{32*mib},bm{32*mib},cm{32*mib},um{mib},vm{mib},wm{mib},query{8*mib};
  {rs_fold combined{},crossed{},reunited{},shared{};rs_form_ref saved{};
    {rs_fold a{},b{},c{},alias{};initialize(a,am);initialize(b,bm,{1,1});fx::configuration crossing{};crossing.crossing=true;initialize(c,cm,crossing);error err{};
      const auto a_current=am.current(),b_current=bm.current(),a_copies=am.tracked_copy_bytes(),b_copies=bm.tracked_copy_bytes();rs_union_metrics first{};
      CHECK(combined.union_from(a,b,{.memory=&um,.force_hash_collisions=true},query,{},first,err)&&first.prepared&&!first.shared_fast_path);
      CHECK(first.local_nodes==1&&first.local_partitions==1&&first.local_slots==2&&first.local_alternatives==4&&first.root_partitions==1&&first.direct_parents==2&&first.parent_depth==1);
      CHECK(am.current()==a_current&&bm.current()==b_current&&am.tracked_copy_bytes()==a_copies&&bm.tracked_copy_bytes()==b_copies);products(combined);
      CHECK(language(a).count==1&&language(a).has(fx::product_trees[0])&&language(b).count==1&&language(b).has(fx::product_trees[3]));
      rs_form_view root{};CHECK(combined.form_view(combined.root_form(),root,err)&&root.partition_count==1&&fx::members(combined,root.clade,err)==63);
      rs_partition_ref partition{};CHECK(combined.partition_at(combined.root_form(),0,partition,err));
      for(unsigned s=0;s<2;++s){rs_slot_ref slot{};rs_slot_view row{};CHECK(combined.slot_at(partition,s,slot,err)&&combined.slot_view(slot,row,err)&&row.alternative_count==2);
        const auto expected=s?56u:7u;CHECK(fx::members(combined,row.clade,err)==expected);
        for(unsigned alt=0;alt<2;++alt){rs_form_ref child{};rs_form_view view{};CHECK(combined.alternative_at(slot,alt,child,err)&&combined.form_view(child,view,err)&&fx::members(combined,view.clade,err)==expected);}}
      rs_union_metrics second{};CHECK(crossed.union_from(combined,c,{.memory=&vm},query,{},second,err)&&second.root_partitions==2&&second.root_slots==4&&second.root_alternatives==6);products(crossed,true);
      CHECK(alias.share_from(a,err));rs_union_metrics again{};CHECK(reunited.union_from(combined,alias,{.memory=&wm},query,{},again,err));products(reunited);
      CHECK(shared.share_from(combined,err));saved=a.root_form();
      rs_score_metrics denied{};CHECK(!combined.score({},denied,err)&&err.code==errc::unsupported&&!denied.completed&&!denied.score&&!denied.ua_score);
      CHECK(!combined.node_count()&&!combined.partition_count()&&!combined.slot_count()&&!combined.alternative_count()&&!combined.node(0));
    }
    CHECK(am.current()&&bm.current()&&cm.current());products(combined);products(crossed,true);products(reunited);products(shared);
    error err{};rs_form_view original{};CHECK(combined.form_view(saved,original,err)&&fx::members(combined,original.clade,err)==63);
    for(uint64_t leaf=0;leaf<6;++leaf){uint8_t mask{};CHECK(combined.mask(leaf,1,mask,err)&&mask==fx::observation(unsigned(leaf),{}));}
    rs_form_view invalid{};CHECK(!combined.form_view({},invalid,err));rs_partition_ref p{};CHECK(!combined.partition_at(combined.root_form(),99,p,err));
    rs_compat_metrics domain{};CHECK(combined.compatible_with(crossed,query,{},domain,err)&&domain.completed&&domain.compatible&&!query.current());
  }CHECK(!am.current()&&!bm.current()&&!cm.current()&&!um.current()&&!vm.current()&&!wm.current()&&!query.current());
}
void same_backing_and_singleton_fast_paths(){
  memory_budget memory{32*mib},query{8*mib};
  {rs_fold a{},alias{},same{};initialize(a,memory);error err{};CHECK(alias.share_from(a,err));const auto allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes(),current=memory.current();rs_union_metrics metrics{};
    CHECK(same.union_from(a,alias,{},query,{},metrics,err)&&metrics.prepared&&metrics.shared_fast_path&&same.shares_backing(a));
    CHECK(memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies&&memory.current()==current&&language(same).count==1);}
  CHECK(!memory.current());memory_budget am{mib},bm{mib};
  {rs_fold a{},b{},joined{};error err{};const auto singleton=[&](rs_fold& fold,memory_budget& backing){memory_budget source_memory{8*mib};graph source{};rs_tree_test::specification spec{};spec.nodes=2;spec.overrides[1][0]=3;
      rs_fold_metrics m{};CHECK(rs_tree_test::fixture(source,{.memory=&source_memory},err,spec)&&fold.initialize(source,{.memory=&backing},{},m,err));};
    singleton(a,am);singleton(b,bm);rs_union_metrics metrics{};CHECK(joined.union_from(a,b,{},query,{},metrics,err)&&metrics.shared_fast_path&&joined.shares_backing(a));
    rs_score_metrics score{};CHECK(joined.score({},score,err)&&!score.score&&!score.ua_score);
  }CHECK(!am.current()&&!bm.current()&&!query.current());
}
void mismatch_work_bytes_and_depth_censor_preserve_sources(){
  memory_budget am{32*mib},bm{32*mib},badm{32*mib},query{8*mib};
  {rs_fold a{},b{},bad{};initialize(a,am);initialize(b,bm,{1,1});fx::configuration wrong{};wrong.different_mask=true;initialize(bad,badm,wrong);error err{};
    for(unsigned v=0;v<4;++v){memory_budget output{v==2?64:mib};
      {rs_fold denied{};rs_union_metrics metrics{};rs_union_limits limits{};if(v==1)limits.work.max_work=0;if(v==3)limits.max_depth=0;
        CHECK(!denied.union_from(a,v?b:bad,{.memory=&output},query,limits,metrics,err)&&!denied.usable()&&!metrics.prepared);
        if(v==0)CHECK(metrics.compatibility.completed&&!metrics.compatibility.compatible&&metrics.compatibility.reason==rs_compatibility::masks);
        else CHECK(metrics.status==rs_status::incomplete&&err.code==errc::resource_limit);}
      CHECK(!output.current()&&!query.current());CHECK(language(a).count==1&&language(b).count==1);}
    struct layer {memory_budget memory{mib};rs_fold fold{};};layer chain[65]{};
    for(unsigned i=0;i<64;++i){rs_union_metrics metrics{};CHECK(chain[i].fold.union_from(i?chain[i-1].fold:a,b,{.memory=&chain[i].memory},query,{},metrics,err)&&metrics.parent_depth==i+1);}
    rs_union_metrics censored{};CHECK(!chain[64].fold.union_from(chain[63].fold,b,{.memory=&chain[64].memory},query,{},censored,err));
    CHECK(censored.status==rs_status::incomplete&&err.code==errc::resource_limit&&!censored.prepared&&!chain[64].fold.usable());products(chain[63].fold);
  }CHECK(!am.current()&&!bm.current()&&!badm.current()&&!query.current());
}
}
int main(){direct_fixed_score_controls();slot_products_and_retained_crossing_partitions();same_backing_and_singleton_fast_paths();mismatch_work_bytes_and_depth_censor_preserve_sources();
  puts("RS root union: exact4 slot products and crossing OR language, retained qualified parents, independent fixed scores, fast paths and bounded depth64 cleanup hold");}
