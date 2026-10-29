#include "rs_union_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace fx=rs_union_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident RS union:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
bool same(l::rs_fold_handle a,l::rs_fold_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
l::workspace_snapshot snapshot(l::workspace& w){l::workspace_snapshot out{};error err{};CHECK(w.list_objects(out,err));return out;}
void write(const char* path,fx::configuration c){memory_budget memory{16*mib};graph source{};error err{};CHECK(fx::fixture(source,{.memory=&memory},err,c)&&save_native(source,path,memory,err));}
l::rs_fold_handle load(l::workspace& w,const char* name,const char* source_name,const char* path){error err{};l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};
  CHECK(w.load(source_name,path,raw,err)&&w.create_rs_fold(name,raw,{},fold,report,err)&&w.drop_graph(raw,err));return fold;}
void language(l::workspace& w,l::rs_fold_handle handle,bool crossing=false){error err{};const auto* fold=w.rs_fold_view(handle,err);CHECK(fold);fx::language actual{};
  CHECK(fx::enumerate(*fold,fold->root_form(),actual,err)&&actual.count==(crossing?5:4));for(const auto* tree:fx::product_trees)CHECK(actual.has(tree));if(crossing)CHECK(actual.has(fx::crossing_tree));}
void retained_parents_and_unique_budget_holders(const char* a_path,const char* b_path,const char* c_path,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage,workers);l::workspace w{memory,options};error err{};
    const auto a=load(w,"left","left_raw",a_path),b=load(w,"right","right_raw",b_path),c=load(w,"cross","cross_raw",c_path);
    l::rs_fold_handle u{},v{},alias{};l::resident_rs_union_report first{},second{};
    CHECK(w.union_rs_folds("products",a,b,{},u,first,err)&&first.published&&first.preparation.root_partitions==1&&first.preparation.root_alternatives==4&&!first.query.current_bytes);language(w,u);
    CHECK(w.union_rs_folds("combined",u,c,{},v,second,err)&&second.published&&second.preparation.root_partitions==2);language(w,v,true);
    const auto retained=snapshot(w);CHECK(retained.fold_count==5&&retained.private_reserved_bytes==5*options.output_bytes);
    CHECK(w.drop_rs_fold(a,err)&&w.drop_rs_fold(b,err)&&w.drop_rs_fold(c,err)&&w.drop_rs_fold(u,err));
    const auto sources_gone=snapshot(w);CHECK(sources_gone.fold_count==1&&sources_gone.private_reserved_bytes==retained.private_reserved_bytes&&sources_gone.private_owned_bytes==retained.private_owned_bytes);language(w,v,true);
    l::resident_rs_share_report shared{};CHECK(w.share_rs_fold("survivor",v,alias,shared,err)&&w.drop_rs_fold(v,err));language(w,alias,true);
    l::resident_rs_score_report denied{};CHECK(!w.rs_score(alias,{},denied,err)&&err.code==errc::unsupported&&!denied.completed&&!denied.scoring.score&&!denied.scoring.ua_score);
    CHECK(w.drop_rs_fold(alias,err));const auto empty=snapshot(w);CHECK(!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
  }CHECK(!memory.current());
}
void identity_union_needs_no_new_quota(const char* path){
  memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage_backend::chain,1);options.aggregate_bytes=memory.limit()+options.output_bytes;l::workspace w{memory,options};error err{};
    const auto a=load(w,"left","raw",path);l::rs_fold_handle alias{},result{};l::resident_rs_share_report share{};CHECK(w.share_rs_fold("alias",a,alias,share,err));const auto before=snapshot(w);
    l::resident_rs_union_report report{};CHECK(w.union_rs_folds("identity",a,alias,{},result,report,err)&&report.published&&report.preparation.shared_fast_path&&!report.output.limit_bytes&&!report.query.limit_bytes);
    const auto after=snapshot(w);CHECK(after.private_reserved_bytes==before.private_reserved_bytes&&after.private_owned_bytes==before.private_owned_bytes&&after.reserved_bytes==before.reserved_bytes);
    CHECK(w.drop_rs_fold(a,err)&&w.drop_rs_fold(alias,err));l::resident_rs_score_report score{};CHECK(w.rs_fold_view(result,err));
    // Workspace score admission also needs query quota; native read verifies
    // the fixed identity while this workspace deliberately has no spare quota.
    memory_budget scratch{8*mib};CHECK(w.rs_fold_view(result,err)->score({},score.scoring,err,&scratch)&&score.scoring.completed);CHECK(w.drop_rs_fold(result,err));
  }CHECK(!memory.current());
}
void failure_is_atomic_and_capacity_counts_all_tags(const char* a_path,const char* b_path,const char* bad_path){
  memory_budget memory{64*mib},foreign_memory{64*mib};
  {auto options=larch3_test::options(storage_backend::chain,1);options.aggregate_bytes=uint64_t{2}<<30;l::workspace w{memory,options},foreign{foreign_memory,options};error err{};
    const auto a=load(w,"left","a_raw",a_path),b=load(w,"right","b_raw",b_path),bad=load(w,"bad","bad_raw",bad_path);
    const auto before=snapshot(w);l::rs_fold_handle out{98,47,nullptr};const auto sentinel=out;l::resident_rs_union_report report{};
    for(unsigned v=0;v<4;++v){rs_union_limits limits{};if(v==1)limits.work.max_work=0;if(v==2)limits.max_depth=0;
      CHECK(!w.union_rs_folds(v==3?"left":"denied",a,v?b:bad,limits,out,report,err)&&same(out,sentinel)&&!report.published&&!report.output.current_bytes&&!report.query.current_bytes);
      if(v==0)CHECK(report.preparation.compatibility.completed&&!report.preparation.compatibility.compatible&&report.preparation.compatibility.reason==rs_compatibility::masks);
      if(v==1||v==2)CHECK(report.preparation.status==rs_status::incomplete);
      const auto after=snapshot(w);CHECK(after.fold_count==before.fold_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);}
    CHECK(!foreign.union_rs_folds("foreign",a,b,{},out,report,err)&&same(out,sentinel)&&!report.published&&!foreign.object_count());
    CHECK(w.drop_rs_fold(bad,err));l::rs_fold_handle aliases[13]{};
    for(unsigned i=0;i<13;++i){char name[32]{};snprintf(name,sizeof name,"alias_%u",i);l::resident_rs_share_report shared{};CHECK(w.share_rs_fold(name,a,aliases[i],shared,err));}
    CHECK(w.object_count()==15);l::rs_fold_handle last{};CHECK(w.union_rs_folds("sixteenth",a,b,{},last,report,err)&&w.object_count()==16);language(w,last);
    CHECK(!w.union_rs_folds("overflow",a,b,{},out,report,err)&&same(out,sentinel)&&!report.published&&w.object_count()==16);
    CHECK(w.drop_rs_fold(a,err)&&w.drop_rs_fold(b,err));for(auto alias:aliases)CHECK(w.drop_rs_fold(alias,err));language(w,last);CHECK(w.drop_rs_fold(last,err));
  }CHECK(!memory.current()&&!foreign_memory.current());
}
void cancellation_and_query_bytes(const char* a_path,const char* b_path){
  for(unsigned v=0;v<2;++v){memory_budget memory{64*mib};ogi::stop_source stop{};auto options=larch3_test::options(storage_backend::chain,1);
    if(v)options.cancellation=stop.get_token();else options.score_bytes=64;
    {l::workspace w{memory,options};const auto a=load(w,"left","a_raw",a_path),b=load(w,"right","b_raw",b_path);error err{};if(v)CHECK(stop.request_stop());
      const auto before=snapshot(w);l::rs_fold_handle result{93,71,nullptr};const auto sentinel=result;l::resident_rs_union_report report{};
      CHECK(!w.union_rs_folds("denied",a,b,{},result,report,err)&&same(result,sentinel)&&!report.published&&!report.output.current_bytes&&!report.query.current_bytes);
      CHECK(report.preparation.status==rs_status::incomplete);if(v)CHECK(report.cancelled);
      const auto after=snapshot(w);CHECK(after.fold_count==before.fold_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
    }CHECK(!memory.current());}
}
}
int main(){
  char a[]="/tmp/ogi-rs-union-a-XXXXXX",b[]="/tmp/ogi-rs-union-b-XXXXXX",c[]="/tmp/ogi-rs-union-c-XXXXXX",bad[]="/tmp/ogi-rs-union-bad-XXXXXX";char* paths[]{a,b,c,bad};
  for(auto path:paths){const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));}write(a,{});write(b,{1,1});fx::configuration cross{};cross.crossing=true;write(c,cross);fx::configuration wrong{};wrong.different_mask=true;write(bad,wrong);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t counts[]{1,4};
  for(auto storage:backends)for(auto workers:counts)retained_parents_and_unique_budget_holders(a,b,c,storage,workers);
  identity_union_needs_no_new_quota(a);failure_is_atomic_and_capacity_counts_all_tags(a,b,bad);cancellation_and_query_bytes(a,b);for(auto path:paths)CHECK(!unlink(path));
  puts("resident RS union: retained parent quotas, root languages, identityfastpath, full16slots and atomic mismatch/limit/cancel cleanup hold");
}
