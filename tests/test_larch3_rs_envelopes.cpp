#include "rs_envelope_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace ef=rs_envelope_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident envelopes:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
l::workspace_snapshot snapshot(l::workspace& w){l::workspace_snapshot out{};error err{};CHECK(w.list_objects(out,err));return out;}
void write(const char* path,bool alternate){memory_budget memory{16*mib};graph g{};error err{};ef::configuration c{};c.topology.left=c.topology.right=alternate;
  CHECK(ef::fixture(g,{.memory=&memory},err,c)&&save_native(g,path,memory,err));}
l::rs_fold_handle load(l::workspace& w,const char* name,const char* raw_name,const char* path){l::object_handle raw{};l::rs_fold_handle result{};l::resident_rs_fold_report report{};error err{};
  CHECK(w.load(raw_name,path,raw,err)&&w.create_rs_fold(name,raw,{},result,report,err)&&w.drop_graph(raw,err));return result;}
l::rs_fold_handle grammar(l::workspace& w,const char* a_path,const char* b_path){const auto a=load(w,"left","raw_a",a_path),b=load(w,"right","raw_b",b_path);
  l::rs_fold_handle result{};l::resident_rs_union_report report{};error err{};CHECK(w.union_rs_folds("grammar",a,b,{},result,report,err)&&w.drop_rs_fold(a,err)&&w.drop_rs_fold(b,err));return result;}
void exact_aggregate_tiles_aliases_and_query_cleanup(const char* a_path,const char* b_path,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib},foreign_memory{64*mib};
  {auto options=larch3_test::options(storage,workers);l::workspace w{memory,options},foreign{foreign_memory,options};const auto source=grammar(w,a_path,b_path);error err{};const auto before=snapshot(w);
    CHECK(before.fold_count==1&&before.private_reserved_bytes==3*options.output_bytes);l::resident_rs_envelopes_report full{};
    for(uint64_t tile=1;tile<=3;++tile){rs_envelope_limits limits{};limits.tile_classes=tile;l::resident_rs_envelopes_report report{};
      CHECK(w.rs_envelopes(source,limits,report,err)&&report.completed&&report.analysis.completed&&!report.analysis.rows_retained);
      CHECK(report.analysis.relaxed_total==7&&report.analysis.inside_relaxation==7&&!report.analysis.reference_closure_adjustment&&report.analysis.reachable_forms==21&&report.analysis.node_class_cells==42);
      CHECK(report.analysis.classes==2&&report.analysis.sites==7&&report.analysis.max_tile_classes<=(tile<options.tile_sites?tile:options.tile_sites)&&!report.query.current_bytes);if(tile==2)full=report;}
    for(unsigned v=0;v<3;++v){rs_envelope_limits limits{};if(v==0)limits.work.max_work=full.analysis.work-1;if(v==1)limits.max_classes=1;if(v==2)limits.tile_classes=0;l::resident_rs_envelopes_report report{};
      CHECK(!w.rs_envelopes(source,limits,report,err)&&!report.completed&&!report.analysis.relaxed_total&&!report.analysis.inside_relaxation&&!report.analysis.reference_closure_adjustment&&!report.query.current_bytes);
      if(v==2)CHECK(report.analysis.status==rs_status::invalid);else CHECK(report.analysis.status==rs_status::incomplete);}
    const auto after=snapshot(w);CHECK(after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.fold_count==before.fold_count);
    l::rs_fold_handle alias{};l::resident_rs_share_report shared{};CHECK(w.share_rs_fold("alias",source,alias,shared,err)&&w.drop_rs_fold(source,err));
    CHECK(w.rs_envelopes(alias,{},full,err)&&full.completed&&full.analysis.relaxed_total==7);
    CHECK(!w.rs_envelopes(source,{},full,err)&&!full.completed&&!full.analysis.relaxed_total);
    CHECK(!foreign.rs_envelopes(alias,{},full,err)&&!full.completed&&!full.query.current_bytes);CHECK(w.drop_rs_fold(alias,err));
  }CHECK(!memory.current()&&!foreign_memory.current());
}
void both_stop_tokens_class_cap_and_bytes(const char* a_path,const char* b_path){
  for(unsigned v=0;v<4;++v){memory_budget memory{64*mib};ogi::stop_source workspace_stop{},call_stop{};auto options=larch3_test::options(storage_backend::chain,1);
    if(v==0)options.cancellation=workspace_stop.get_token();if(v==2)options.max_active_sites=1;if(v==3)options.score_bytes=64;
    {l::workspace w{memory,options};const auto source=v==3?load(w,"fixed","raw_a",a_path):grammar(w,a_path,b_path);const auto before=snapshot(w);rs_envelope_limits limits{};error err{};
      if(v==0)CHECK(workspace_stop.request_stop());if(v==1){CHECK(call_stop.request_stop());limits.cancellation=call_stop.get_token();}l::resident_rs_envelopes_report report{};
      CHECK(!w.rs_envelopes(source,limits,report,err)&&!report.completed&&report.analysis.status==rs_status::incomplete&&!report.analysis.relaxed_total&&!report.analysis.inside_relaxation&&!report.analysis.reference_closure_adjustment&&!report.query.current_bytes);
      if(v<2)CHECK(report.cancelled&&report.analysis.cancelled);const auto after=snapshot(w);
      CHECK(after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.fold_count==before.fold_count);
    }CHECK(!memory.current());}
}
}
int main(){char a[]="/tmp/ogi-envelopes-a-XXXXXX",b[]="/tmp/ogi-envelopes-b-XXXXXX";char* paths[]{a,b};
  for(auto path:paths){const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));}write(a,false);write(b,true);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t counts[]{1,4};
  for(auto storage:backends)for(auto workers:counts)exact_aggregate_tiles_aliases_and_query_cleanup(a,b,storage,workers);
  both_stop_tokens_class_cap_and_bytes(a,b);CHECK(!unlink(a)&&!unlink(b));puts("resident envelopes: sourcefree relaxation7, aggregateonly tiledqueries, bothstop tokens and honest bounded failures release allprivate query storage");}
