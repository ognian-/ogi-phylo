#include "rs_share_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace fx=rs_share_test;
constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident RS sharing:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
bool same(l::rs_fold_handle a,l::rs_fold_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
l::workspace_snapshot snapshot(l::workspace& workspace){l::workspace_snapshot value{};error err{};CHECK(workspace.list_objects(value,err));return value;}
void write(const char* path,const fx::configuration& config){memory_budget memory{16*mib};graph source{};error err{};
  CHECK(fx::fixture(source,{.memory=&memory},err,config)&&save_native(source,path,memory,err));}
l::rs_fold_handle load_fold(l::workspace& workspace,const char* source_name,const char* fold_name,const char* path){
  error err{};l::object_handle source{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};
  CHECK(workspace.load(source_name,path,source,err)&&workspace.create_rs_fold(fold_name,source,{},fold,report,err)&&workspace.drop_graph(source,err));return fold;
}
void unique_quota_and_holder_outlive_all_named_sources(const char* path,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage,workers);options.aggregate_bytes=memory.limit()+options.output_bytes+options.score_bytes;l::workspace workspace{memory,options};error err{};
    l::object_handle source{};CHECK(workspace.load("source",path,source,err));l::rs_fold_handle origin{},aliases[14]{};l::resident_rs_fold_report created{};
    CHECK(workspace.create_rs_fold("fold",source,{},origin,created,err));const auto initial=snapshot(workspace);const auto* first=workspace.rs_fold_view(origin,err);CHECK(first);
    const auto* first_node=first->node(0);const auto retained=initial.private_owned_bytes;CHECK(retained&&initial.private_reserved_bytes==options.output_bytes);
    for(unsigned i=0;i<14;++i){char name[32]{};snprintf(name,sizeof name,"alias_%02u",i);l::resident_rs_share_report report{};
      CHECK(workspace.share_rs_fold(name,i?aliases[i-1]:origin,aliases[i],report,err)&&report.shared&&report.published&&report.backing_references==i+2);
      CHECK(report.backing.current_bytes==created.output.current_bytes&&report.backing.allocations==created.output.allocations&&
        report.backing.tracked_copy_bytes==created.output.tracked_copy_bytes&&report.backing.peak_bytes==created.output.peak_bytes);
      const auto current=snapshot(workspace);CHECK(current.private_owned_bytes==retained&&current.private_reserved_bytes==initial.private_reserved_bytes&&current.reserved_bytes==initial.reserved_bytes);
      CHECK(workspace.rs_fold_view(aliases[i],err)->node(0)==first_node);}
    CHECK(workspace.object_count()==16&&snapshot(workspace).fold_count==15);
    l::rs_fold_handle denied{95,37,nullptr};const auto sentinel=denied;l::resident_rs_share_report rejected{};
    CHECK(!workspace.share_rs_fold("overflow",origin,denied,rejected,err)&&same(denied,sentinel)&&!rejected.published);
    l::object_handle extra{};CHECK(!workspace.load("extra",path,extra,err)&&workspace.object_count()==16);
    {rs_fold borrowed{};CHECK(borrowed.share_from(*first,err)&&borrowed.reference_count()==16);
      CHECK(workspace.drop_rs_fold(origin,err)&&!workspace.rs_fold_view(origin,err));
      for(unsigned i=0;i<14;++i)CHECK(workspace.drop_rs_fold(aliases[i],err));
      const auto slots_gone=snapshot(workspace);CHECK(slots_gone.graph_count==1&&!slots_gone.fold_count&&slots_gone.private_owned_bytes==retained&&slots_gone.private_reserved_bytes==options.output_bytes);
      CHECK(borrowed.reference_count()==1&&borrowed.node(0)==first_node);memory_budget scratch{8*mib};rs_score_metrics score{};
      CHECK(borrowed.score({},score,err,&scratch)&&score.completed&&!scratch.current());
    }
    // Native aliases are workspace-lifetime bounded. Their final release makes
    // the holder empty; the next destructive boundary reclaims that holder.
    CHECK(workspace.drop_graph(source,err));const auto empty=snapshot(workspace);
    CHECK(!empty.graph_count&&!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes&&empty.reserved_bytes==memory.limit());
    l::object_handle replacement{},reused{};CHECK(workspace.load("replacement",path,replacement,err)&&workspace.load("reused",path,reused,err));
    CHECK(reused.slot==origin.slot&&reused.generation!=origin.generation&&!workspace.rs_fold_view(origin,err)&&workspace.graph_view(reused,err));
    CHECK(workspace.drop_graph(replacement,err)&&workspace.drop_graph(reused,err));
  }CHECK(!memory.current()&&!memory.scratch_current());
}
void exact_queries_and_foreign_handles(const char* left_path,const char* right_path,const char* mismatch_path,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib},foreign_memory{64*mib};
  {l::workspace workspace{memory,larch3_test::options(storage,workers)},foreign{foreign_memory,larch3_test::options(storage,workers)};error err{};
    const auto a=load_fold(workspace,"left_source","left",left_path),b=load_fold(workspace,"right_source","right",right_path),c=load_fold(workspace,"mask_source","mask",mismatch_path);
    l::rs_fold_handle alias{};l::resident_rs_share_report share{};CHECK(workspace.share_rs_fold("alias",a,alias,share,err));const auto before=snapshot(workspace);
    l::resident_rs_compat_report compatible{};CHECK(workspace.compatible_rs_folds(a,b,{},compatible,err)&&compatible.completed&&compatible.comparison.completed&&compatible.comparison.compatible&&!compatible.score.current_bytes);
    CHECK(compatible.comparison.names_checked==4&&compatible.comparison.payload_pairs==2);
    l::resident_rs_compat_report mismatch{};CHECK(workspace.compatible_rs_folds(a,c,{},mismatch,err)&&mismatch.completed&&!mismatch.comparison.compatible&&mismatch.comparison.reason==rs_compatibility::masks);
    l::resident_rs_compat_report fast{};CHECK(workspace.compatible_rs_folds(a,alias,{},fast,err)&&fast.completed&&fast.comparison.compatible&&fast.comparison.work==1&&!fast.comparison.names_checked&&!fast.score.allocations);
    l::resident_rs_compat_report limited{};CHECK(!workspace.compatible_rs_folds(a,b,{1},limited,err)&&!limited.completed&&limited.comparison.status==rs_status::incomplete&&!limited.score.current_bytes);
    const auto after=snapshot(workspace);CHECK(after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.graph_count==before.graph_count);
    l::rs_fold_handle denied{96,29,nullptr};const auto sentinel=denied;l::resident_rs_share_report rejected{};
    CHECK(!foreign.share_rs_fold("foreign",a,denied,rejected,err)&&same(denied,sentinel)&&!rejected.published&&!foreign.object_count());
    CHECK(!foreign.compatible_rs_folds(a,b,{},limited,err)&&!limited.completed);
    CHECK(!workspace.share_rs_fold("left",a,denied,rejected,err)&&same(denied,sentinel)&&!rejected.published);
    CHECK(workspace.drop_rs_fold(a,err)&&workspace.rs_fold_view(alias,err));l::resident_rs_score_report score{};
    CHECK(workspace.rs_score(alias,{},score,err)&&score.completed&&!workspace.compatible_rs_folds(a,alias,{},limited,err));
    CHECK(workspace.drop_rs_fold(alias,err)&&workspace.drop_rs_fold(b,err)&&workspace.drop_rs_fold(c,err));
  }CHECK(!memory.current()&&!foreign_memory.current());
}
void cancellation_and_allocation_failures_publish_nothing(const char* path){
  memory_budget memory{4*mib};ogi::stop_source stop{};auto options=larch3_test::options(storage_backend::chain,1);options.cancellation=stop.get_token();
  {l::workspace workspace{memory,options};const auto source=load_fold(workspace,"source","fold",path);error err{};const auto references=workspace.rs_fold_view(source,err)->reference_count();
    // Exhaust only wrapper storage. The already-owned backing remains intact.
    CHECK(memory.limit()>memory.current()+32);const auto remaining=memory.limit()-memory.current()-16;void* padding=memory.allocate(size_t(remaining),err);CHECK(padding);
    l::rs_fold_handle denied{97,31,nullptr};const auto sentinel=denied;l::resident_rs_share_report report{};
    CHECK(!workspace.share_rs_fold("denied",source,denied,report,err)&&same(denied,sentinel)&&!report.published&&workspace.rs_fold_view(source,err)->reference_count()==references);memory.deallocate(padding);
    l::rs_fold_handle alias{};CHECK(workspace.share_rs_fold("alias",source,alias,report,err)&&workspace.drop_rs_fold(alias,err));
    CHECK(stop.request_stop());const auto before=snapshot(workspace);
    CHECK(!workspace.share_rs_fold("cancelled",source,denied,report,err)&&same(denied,sentinel)&&!report.published&&report.cancelled);
    l::resident_rs_compat_report query{};CHECK(!workspace.compatible_rs_folds(source,source,{},query,err)&&!query.completed&&query.cancelled&&query.comparison.status==rs_status::incomplete);
    const auto after=snapshot(workspace);CHECK(after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
    CHECK(workspace.drop_rs_fold(source,err));
  }CHECK(!memory.current());
}
}
int main(){
  char left[]="/tmp/ogi-rs-share-left-XXXXXX",right[]="/tmp/ogi-rs-share-right-XXXXXX",mask[]="/tmp/ogi-rs-share-mask-XXXXXX";
  char* paths[]{left,right,mask};for(char* path:paths){const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));}
  fx::configuration a{},b{},c{};b.shape=fx::topology::crossed;c.masks[0][0]=5;write(left,a);write(right,b);write(mask,c);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t counts[]{1,4};
  for(auto storage:backends)for(auto workers:counts){unique_quota_and_holder_outlive_all_named_sources(left,storage,workers);exact_queries_and_foreign_handles(left,right,mask,storage,workers);}
  cancellation_and_allocation_failures_publish_nothing(left);CHECK(!unlink(left)&&!unlink(right)&&!unlink(mask));
  puts("resident RS sharing: one backing reservation survives slots and borrowers, exact scoped queries, all16 slots, ABA/foreign/cancel/allocation cleanup hold");
}
