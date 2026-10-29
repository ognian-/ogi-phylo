#include "rs_fold_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace ft=rs_fold_test;namespace tt=rs_tree_test;
constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident RS fold:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
bool same(l::rs_fold_handle a,l::rs_fold_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
bool same(l::object_handle a,l::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
l::object_handle graph_disguise(l::rs_fold_handle fold){return {fold.slot,fold.generation,fold.owner};}
void fixture(const char* path){
  memory_budget memory{16*mib};graph source{};error err{};tt::specification spec{};spec.nodes=6;
  for(unsigned n=2;n<6;++n){spec.parent[n]=1;spec.overrides[n][0]=n<4?2:1;}
  CHECK(tt::fixture(source,{.memory=&memory},err,spec)&&save_native(source,path,memory,err));
}
void graph_apis_reject_tagged_fold(l::workspace& workspace,l::rs_fold_handle fold,const char* forbidden){
  const auto fake=graph_disguise(fold);const auto owned=workspace.owned_bytes(),count=workspace.object_count();error err{};l::object_stats stats{};
  CHECK(!workspace.graph_view(fake,err)&&!workspace.inspect(fake,stats,err));l::object_handle out{91,73,nullptr};const auto sentinel=out;
  CHECK(!workspace.lookup("fold",out,err)&&same(out,sentinel));
  CHECK(!workspace.sample("forbidden",fake,1979,0,out,err)&&same(out,sentinel));
  {l::resident_validation_report report{};CHECK(!workspace.validate_graphs(&fake,1,report,err));}
  {l::resident_sample_report report{};l::object_handle outputs[4]{};CHECK(!workspace.sample_trees("forbidden",fake,1979,0,1,outputs,report,err));}
  {l::resident_merge_report report{};CHECK(!workspace.merge_graphs("forbidden",&fake,1,out,report,err)&&same(out,sentinel));}
  {l::resident_merger_begin_report report{};l::merger_handle merger{};CHECK(!workspace.begin_merger("forbidden",fake,merger,report,err));}
  {l::resident_edge_penalty_report report{};CHECK(!workspace.edge_penalties(fake,{},report,err));}
  {l::resident_record_histogram_report report{};CHECK(!workspace.score_histogram(fake,{},{},report,err));}
  {l::resident_rs_score_report report{};CHECK(!workspace.rs_score(fake,{},report,err)&&!report.completed);}
  {l::resident_rs_fold_report report{};l::rs_fold_handle destination{};CHECK(!workspace.create_rs_fold("forbidden",fake,{},destination,report,err)&&!report.published);}
  {memory_budget writer{128*1024};native_save_metrics report{};CHECK(!workspace.save_graph(fake,forbidden,writer,err,report)&&!writer.current()&&access(forbidden,F_OK));}
  CHECK(!workspace.drop_graph(fake,err)&&workspace.rs_fold_view(fold,err));
  CHECK(workspace.owned_bytes()==owned&&workspace.object_count()==count);
}
void independent_owner_and_kind_fences(const char* path,const char* forbidden,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage,workers);l::workspace workspace{memory,options};error err{};l::object_handle source{};
    CHECK(workspace.load("source",path,source,err));l::rs_fold_handle fold{};l::resident_rs_fold_report report{};
    CHECK(workspace.create_rs_fold("fold",source,{},fold,report,err)&&report.published&&report.preparation.prepared&&report.output.current_bytes);
    const auto* view=workspace.rs_fold_view(fold,err);CHECK(view&&view->metrics().logical_leaves==4&&view->node_count()==7);
    l::rs_fold_handle found{};CHECK(workspace.lookup_rs_fold("fold",found,err)&&same(found,fold));rs_fold_metrics stats{};
    CHECK(workspace.inspect_rs_fold(fold,stats,err)&&stats.logical_leaves==4&&stats.auxiliary_nodes==2);
    l::workspace_snapshot inventory{};CHECK(workspace.list_objects(inventory,err)&&inventory.graph_count==2);unsigned folds{};
    for(uint64_t i=0;i<inventory.graph_count;++i)if(inventory.graphs[i].kind==l::object_kind::rs_fold){++folds;CHECK(inventory.graphs[i].private_budget&&inventory.graphs[i].private_owned_bytes);}
    CHECK(folds==1);graph_apis_reject_tagged_fold(workspace,fold,forbidden);
    l::rs_fold_handle untouched{97,43,nullptr};const auto sentinel=untouched;l::resident_rs_fold_report conflict{};
    CHECK(!workspace.create_rs_fold("source",source,{},untouched,conflict,err)&&same(untouched,sentinel)&&!conflict.published);
    l::object_handle collision{93,41,nullptr};const auto old=collision;CHECK(!workspace.load("fold",path,collision,err)&&same(collision,old));
    CHECK(workspace.drop_graph(source,err)&&workspace.object_count()==1&&workspace.rs_fold_view(fold,err)==view);
    l::resident_rs_score_report score{};CHECK(workspace.rs_score(fold,{},score,err)&&score.completed&&score.scoring.score==1&&score.scoring.ua_score==0);
    const auto oracle=ft::exhaustive(*view);CHECK(score.scoring.score==oracle.total&&score.scoring.ua_score==oracle.ua&&!score.score.current_bytes);
    CHECK(workspace.drop_rs_fold(fold,err)&&!workspace.rs_fold_view(fold,err)&&!workspace.drop_rs_fold(fold,err)&&!workspace.object_count());
    CHECK(!workspace.rs_score(fold,{},score,err)&&!score.completed);
  }CHECK(!memory.current()&&!memory.scratch_current());
}
void every_named_slot_is_occupied_by_fold_or_graph(const char* path){
  memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage_backend::chain,1);options.aggregate_bytes=uint64_t{2}<<30;l::workspace workspace{memory,options};error err{};l::object_handle source{};
    CHECK(workspace.load("source",path,source,err));l::rs_fold_handle folds[15]{};
    for(unsigned i=0;i<15;++i){char name[32]{};snprintf(name,sizeof name,"fold_%02u",i);l::resident_rs_fold_report report{};CHECK(workspace.create_rs_fold(name,source,{},folds[i],report,err));}
    CHECK(workspace.object_count()==16);l::workspace_snapshot full{};CHECK(workspace.list_objects(full,err)&&full.graph_count==16);
    l::rs_fold_handle denied{90,23,nullptr};const auto sentinel=denied;l::resident_rs_fold_report report{};
    CHECK(!workspace.create_rs_fold("one_too_many",source,{},denied,report,err)&&same(denied,sentinel)&&!report.published);
    l::object_handle extra{92,25,nullptr};const auto graph_sentinel=extra;CHECK(!workspace.load("extra",path,extra,err)&&same(extra,graph_sentinel));
    CHECK(workspace.object_count()==16&&workspace.load_count()==1);
    for(unsigned i=0;i<15;++i){char name[32]{};snprintf(name,sizeof name,"fold_%02u",i);l::rs_fold_handle found{};CHECK(workspace.lookup_rs_fold(name,found,err)&&same(found,folds[i]));}
    const auto stale=folds[0];CHECK(workspace.drop_rs_fold(stale,err)&&workspace.load("replacement",path,extra,err)&&extra.slot==stale.slot&&extra.generation!=stale.generation);
    CHECK(!workspace.rs_fold_view(stale,err)&&workspace.graph_view(extra,err)&&workspace.object_count()==16);
    for(unsigned i=1;i<15;++i)CHECK(workspace.drop_rs_fold(folds[i],err));CHECK(workspace.drop_graph(extra,err)&&workspace.drop_graph(source,err)&&!workspace.object_count());
  }CHECK(!memory.current());
}
void bounded_creation_is_atomic(const char* path){
  for(unsigned variant=0;variant<4;++variant){memory_budget memory{64*mib};ogi::stop_source stop{};auto options=larch3_test::options(storage_backend::chain,1);
    if(variant==0)options.output_bytes=64;if(variant==1)options.aggregate_bytes=memory.limit()+options.output_bytes-1;if(variant==2)options.cancellation=stop.get_token();
    {l::workspace workspace{memory,options};error err{};l::object_handle source{};CHECK(workspace.load("source",path,source,err));if(variant==2)CHECK(stop.request_stop());
      l::rs_fold_handle output{94,55,nullptr};const auto sentinel=output;l::resident_rs_fold_report report{};
      CHECK(!workspace.create_rs_fold("denied",source,variant==3?rs_limits{0}:rs_limits{},output,report,err)&&same(output,sentinel)&&!report.published&&!report.output.current_bytes);
      CHECK(workspace.object_count()==1&&workspace.graph_view(source,err));l::rs_fold_handle missing{};CHECK(!workspace.lookup_rs_fold("denied",missing,err));
      if(variant==2)CHECK(report.cancelled);
    }CHECK(!memory.current()&&!memory.scratch_current());}
}
void incremental_authored_lifecycle(const char* path,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib},parse{16*mib};
  {l::workspace workspace{memory,larch3_test::options(storage,workers)};error err{};l::object_handle source{};CHECK(workspace.load("source",path,source,err));
    l::command_frontend frontend{parse};const auto text=[](const char* value){return byte_view{reinterpret_cast<const uint8_t*>(value),strlen(value)};};
    CHECK(frontend.begin(text("rs_fold(fold,"),err)&&frontend.refine(workers,err)==l::parse_status::need_input&&workspace.object_count()==1);
    CHECK(frontend.append(text("source);rs_fold_stats(fold);"),err)&&frontend.refine(workers,err)==l::parse_status::ready&&workspace.object_count()==1);
    CHECK(frontend.refine(workers,err)==l::parse_status::ready&&workspace.object_count()==1);FILE* output=tmpfile();CHECK(output);l::dispatch_result dispatched{};
    CHECK(frontend.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&workspace.object_count()==2);
    CHECK(!fflush(output));const auto offset=ftell(output);CHECK(offset>0);
    CHECK(frontend.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&ftell(output)==offset&&workspace.object_count()==2);
    CHECK(frontend.begin(text("rs_score(fold);rs_drop(fold);"),err)&&frontend.refine(workers,err)==l::parse_status::ready&&workspace.object_count()==2);
    CHECK(frontend.dispatch(workspace,output,dispatched,err)&&dispatched.committed_commands==2&&workspace.object_count()==1);
    CHECK(!fflush(output)&&!fseek(output,0,SEEK_SET));char bytes[8192]{};const auto size=fread(bytes,1,sizeof bytes-1,output);
    CHECK(size&&strstr(bytes,"rs_fold fold ")&&strstr(bytes,"rs_fold_stats fold ")&&strstr(bytes,"rs_score fold policy=canonical_left_comb")&&strstr(bytes,"rs_drop fold "));
    fclose(output);CHECK(workspace.drop_graph(source,err));
  }CHECK(!memory.current()&&!parse.current());
}
}
int main(){
  char path[]="/tmp/ogi-resident-rs-fold-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));fixture(path);
  char forbidden[256]{};snprintf(forbidden,sizeof forbidden,"%s.forbidden",path);constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t counts[]{1,4};
  for(auto storage:backends)for(auto workers:counts){independent_owner_and_kind_fences(path,forbidden,storage,workers);incremental_authored_lifecycle(path,storage,workers);}
  every_named_slot_is_occupied_by_fold_or_graph(path);bounded_creation_is_atomic(path);CHECK(!unlink(path)&&access(forbidden,F_OK));
  puts("resident RS fold: independent ownership, typed graph fences, all16 slot occupancy, collisions, stale generations and atomic bounded creation hold");
}
