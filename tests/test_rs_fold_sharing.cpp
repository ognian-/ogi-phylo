#include "rs_share_fixture.hpp"
#include <stdlib.h>

using namespace ogi_phylo;
namespace {
namespace fx=rs_share_test;namespace ft=rs_fold_test;
constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS shared domain:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void initialize(rs_fold& fold,memory_budget& budget,const fx::configuration& config){
  memory_budget source_memory{16*mib};graph source{};error err{};CHECK(fx::fixture(source,{.memory=&source_memory},err,config));rs_fold_metrics metrics{};
  CHECK(fold.initialize(source,{.memory=&budget,.force_hash_collisions=true},{},metrics,err)&&fold.usable());
}
void constant_time_aliases_survive_all_origin_owners(){
  memory_budget backing_memory{32*mib},scratch{8*mib};uint64_t retained{};
  {rs_fold first{},second{};error err{};
    {rs_fold origin{};initialize(origin,backing_memory,{});retained=backing_memory.current();const auto allocations=backing_memory.allocation_count(),copies=backing_memory.tracked_copy_bytes(),peak=backing_memory.peak();
      CHECK(origin.reference_count()==1&&first.share_from(origin,err)&&first.reference_count()==2&&origin.reference_count()==2);
      CHECK(first.shares_backing(origin)&&first.node(0)==origin.node(0)&& &first.observations()==&origin.observations());
      CHECK(second.share_from(first,err)&&second.reference_count()==3&&second.shares_backing(origin));
      CHECK(backing_memory.current()==retained&&backing_memory.allocation_count()==allocations&&backing_memory.tracked_copy_bytes()==copies&&backing_memory.peak()==peak);
      CHECK(!second.share_from(origin,err)&&!origin.share_from(origin,err)&&origin.reference_count()==3);
      {rs_fold inner{};CHECK(inner.share_from(second,err)&&inner.reference_count()==4);}CHECK(origin.reference_count()==3);
    }
    CHECK(first.reference_count()==2&&second.reference_count()==2&&backing_memory.current()==retained&&ft::same(first,second));
    const auto identity=first.observations().reference_identity();CHECK(identity.size==strlen("reference-one")&&!memcmp(identity.data,"reference-one",identity.size));
    rs_score_metrics score{};CHECK(first.score({},score,err,&scratch));const auto direct=ft::exhaustive(first);CHECK(score.score==direct.total&&score.ua_score==direct.ua);
    CHECK(backing_memory.current()==retained&&!scratch.current());
    memory_budget zero_scratch{0};rs_compat_metrics same{};CHECK(first.compatible_with(second,zero_scratch,{},same,err)&&same.completed&&same.compatible&&same.status==rs_status::complete);
    CHECK(!zero_scratch.current()&&!zero_scratch.allocation_count()&&!same.names_checked&&!same.payload_pairs&&!same.entries_checked);
  }CHECK(retained&&!backing_memory.current()&&!backing_memory.scratch_current()&&!scratch.current());
}
rs_compat_metrics compare(const fx::configuration& a,const fx::configuration& b,bool compatible,rs_compatibility reason){
  memory_budget a_memory{32*mib},b_memory{32*mib},query{8*mib};rs_compat_metrics result{};
  {rs_fold left{},right{};initialize(left,a_memory,a);initialize(right,b_memory,b);const auto a_current=a_memory.current(),b_current=b_memory.current();
    const auto a_copies=a_memory.tracked_copy_bytes(),b_copies=b_memory.tracked_copy_bytes();error err{};
    CHECK(!left.shares_backing(right)&&left.compatible_with(right,query,{},result,err)&&result.completed&&result.status==rs_status::complete);
    CHECK(result.compatible==compatible&&result.reason==reason&&!query.current()&&!query.scratch_current());
    CHECK(a_memory.current()==a_current&&b_memory.current()==b_current&&a_memory.tracked_copy_bytes()==a_copies&&b_memory.tracked_copy_bytes()==b_copies);
    rs_compat_metrics reverse{};CHECK(right.compatible_with(left,query,{},reverse,err)&&reverse.completed&&reverse.compatible==compatible&&reverse.reason==reason);
    if(compatible){rs_compat_metrics limited{};CHECK(result.work&&!left.compatible_with(right,query,{result.work-1},limited,err));
      CHECK(err.code==errc::resource_limit&&limited.status==rs_status::incomplete&&!limited.completed&&!limited.compatible&&limited.reason==rs_compatibility::unknown);
      CHECK(!query.current());rs_compat_metrics again{};CHECK(left.compatible_with(right,query,{result.work},again,err)&&again.completed&&again.compatible&&again.work==result.work);}
  }CHECK(!a_memory.current()&&!b_memory.current()&&!query.current());return result;
}
void compatibility_is_observation_domain_equality_not_topology(){
  fx::configuration a{},b{};b.shape=fx::topology::crossed;const auto different_topology=compare(a,b,true,rs_compatibility::compatible);
  CHECK(different_topology.names_checked==4&&different_topology.payload_pairs==2&&different_topology.reference_sites==a.sites&&different_topology.entries_checked);
  b.shape=fx::topology::condensed;compare(a,b,true,rs_compatibility::compatible);b=a;b.lowercase_reference=true;compare(a,b,true,rs_compatibility::compatible);
  b=a;b.masks[0][0]=5; // {A,C} versus {A,G}: legacy first allele remains A.
  compare(a,b,false,rs_compatibility::masks);
  b=a;b.different_last_name=true;compare(a,b,false,rs_compatibility::leaf_names);
  b=a;b.reference_id="reference-two";compare(a,b,false,rs_compatibility::reference_identity);
  b=a;b.reference_id="";compare(a,b,false,rs_compatibility::reference_identity);
  a.reference_id="";compare(a,b,true,rs_compatibility::compatible);a=fx::configuration{};
  b=a;b.reference[6]=uint8_t((b.reference[6]+1)%4);compare(a,b,false,rs_compatibility::reference_states);
  b=a;b.sites=7;compare(a,b,false,rs_compatibility::reference_states);
  // Concrete A,A,C,C has different fixed scores in the two displays; a domain
  // match deliberately does not imply equal scientific objective values.
  a.sites=b.sites=1;a.shape=fx::topology::star;b.shape=fx::topology::balanced;
  for(unsigned leaf=0;leaf<4;++leaf)a.masks[leaf][0]=b.masks[leaf][0]=leaf<2?1:2;
  compare(a,b,true,rs_compatibility::compatible);
  memory_budget am{32*mib},bm{32*mib};{rs_fold af{},bf{};initialize(af,am,a);initialize(bf,bm,b);rs_score_metrics as{},bs{};error err{};
    CHECK(af.score({},as,err)&&bf.score({},bs,err)&&as.score==2&&as.ua_score==1&&bs.score==1&&bs.ua_score==0&&!ft::same(af,bf));}
  CHECK(!am.current()&&!bm.current());
}
void unavailable_and_byte_limited_queries_are_not_mismatches(){
  memory_budget a_memory{32*mib},b_memory{32*mib},query{8*mib};
  {rs_fold left{},right{},empty{},destination{};initialize(left,a_memory,{});initialize(right,b_memory,{});error err{};rs_compat_metrics result{};
    CHECK(!destination.share_from(empty,err)&&!destination.usable()&&!empty.reference_count()&&!empty.shares_backing(destination));
    CHECK(!left.compatible_with(empty,query,{},result,err)&&!result.completed&&!result.compatible&&result.status==rs_status::invalid);
    CHECK(!empty.compatible_with(left,query,{},result,err)&&!result.completed&&result.status==rs_status::invalid);
    rs_score_metrics score{};CHECK(!empty.score({},score,err)&&!score.completed);
    memory_budget small{64};CHECK(!left.compatible_with(right,small,{},result,err)&&err.code==errc::resource_limit&&result.status==rs_status::incomplete&&!result.completed&&!result.compatible);
    CHECK(!small.current()&&!small.scratch_current());CHECK(left.compatible_with(right,query,{},result,err)&&result.completed&&result.compatible);
  }CHECK(!a_memory.current()&&!b_memory.current()&&!query.current());
}
}
int main(){constant_time_aliases_survive_all_origin_owners();compatibility_is_observation_domain_equality_not_topology();unavailable_and_byte_limited_queries_are_not_mismatches();
  puts("RS sharing: O1 aliases retain one backing, exact sparse observation domains ignore topology, mismatches and incomplete queries stay distinct, and all owners release");}
