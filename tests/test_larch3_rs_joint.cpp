#include "rs_joint_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace uf=rs_union_test;namespace cf=rs_context_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident RS joint:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
bool same(l::rs_fold_handle a,l::rs_fold_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
void write_fixture(const char* path,bool alternate=false){memory_budget memory{32*mib};graph g{};error err{};auto data=jf::observations(jf::scenario::mixed);if(alternate)data.topology.left=data.topology.right=1;
  CHECK(ef::fixture(g,{.memory=&memory},err,data)&&save_native(g,path,memory,err));}
l::workspace_snapshot snapshot(l::workspace& w){l::workspace_snapshot s{};error err{};CHECK(w.list_objects(s,err));return s;}
l::rs_fold_handle load_fold(l::workspace& w,const char* path,const char* name){l::object_handle raw{};l::rs_fold_handle result{};l::resident_rs_fold_report report{};error err{};
  CHECK(w.load("raw",path,raw,err)&&w.create_rs_fold(name,raw,{},result,report,err)&&w.drop_graph(raw,err));return result;}
struct sources {l::rs_fold_handle a{},b{},grammar{};};
sources setup(l::workspace& w,const char* a,const char* b){sources h{};error err{};h.a=load_fold(w,a,"left");h.b=load_fold(w,b,"right");l::resident_rs_union_report merged{};CHECK(w.union_rs_folds("grammar",h.a,h.b,{},h.grammar,merged,err));return h;}
void zero(const l::resident_rs_optimize_report& r){CHECK(!r.published&&!r.optimization.prepared&&!r.optimization.completed&&!r.optimization.optimal&&!r.optimization.verified&&!r.optimization.score&&!r.optimization.ua_score&&
  !r.optimization.verification.completed&&!r.optimization.verification.score&&!r.optimization.verification.ua_score&&!r.output.current_bytes&&!r.query.current_bytes);}
rs_joint_limits direct_limits(){rs_joint_limits out{};out.response_cache_cells=0;out.bound_completion=false;out.candidate_completion=false;out.reduce_dominated=false;return out;}
void complete(const l::resident_rs_optimize_report& r){CHECK(r.attempted&&r.published&&r.optimization.completed&&r.optimization.optimal&&r.optimization.verified&&r.optimization.verification.completed);
  CHECK(r.optimization.score==16&&r.optimization.verification.score==16&&r.optimization.ua_score==r.optimization.verification.ua_score&&r.optimization.selected_derivation==2&&r.optimization.derivations==4&&r.optimization.retained_derivations==4&&r.optimization.branched&&r.optimization.derivations_scored+r.optimization.derivations_pruned==4);
  CHECK(r.optimization.classes==2&&r.optimization.classes_completed==2&&r.optimization.class_derivation_cells==2*r.optimization.derivations_scored&&r.optimization.materialized_nodes==11&&r.output.current_bytes&&!r.query.current_bytes);}
void owned_witness_after_source_retirement(const char* a,const char* b,storage_backend storage,uint32_t workers){memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage,workers);l::workspace w{memory,options};const auto h=setup(w,a,b);error err{};const auto* source=w.rs_fold_view(h.grammar,err);CHECK(source);const auto* observations=&source->observations();
    l::rs_fold_handle winner{};l::resident_rs_optimize_report report{};CHECK(w.create_rs_optimized("winner",h.grammar,direct_limits(),winner,report,err));complete(report);CHECK(w.object_count()==4);
    CHECK(w.drop_rs_fold(h.a,err)&&w.drop_rs_fold(h.b,err)&&w.drop_rs_fold(h.grammar,err));auto inventory=snapshot(w);CHECK(inventory.fold_count==1&&inventory.private_reserved_bytes==2*options.output_bytes);
    const auto* view=w.rs_fold_view(winner,err);CHECK(view&& &view->observations()==observations&&view->metrics().direct_parents==1&&view->metrics().parent_depth==1&&jf::topology(*view,uf::product_trees[2],err));
    l::resident_rs_score_report rescored{};CHECK(w.rs_score(winner,{},rescored,err)&&rescored.scoring.score==16&&rescored.scoring.ua_score==report.optimization.ua_score);
    const auto exact=cf::full_score(uf::product_trees[2],jf::direct_domain(jf::observations(jf::scenario::mixed)));CHECK(exact.total==rescored.scoring.score&&exact.ua==rescored.scoring.ua_score);
    l::resident_rs_envelopes_report bound{};CHECK(w.rs_envelopes(winner,{},bound,err)&&bound.analysis.relaxed_total==16);l::resident_rs_context_report response{};
    CHECK(w.rs_context(winner,view->root(),{},response,err)&&response.preparation.identity_total==16&&response.preparation.baseline_ua==exact.ua);
    const auto other=load_fold(w,b,"fresh_right");l::resident_rs_compat_report compatible{};CHECK(w.compatible_rs_folds(winner,other,{},compatible,err)&&compatible.comparison.completed&&compatible.comparison.compatible);
    l::rs_fold_handle combined{};l::resident_rs_union_report merged{};CHECK(w.union_rs_folds("combined",winner,other,{},combined,merged,err)&&w.rs_envelopes(combined,{},bound,err)&&bound.analysis.relaxed_total<=16);
    CHECK(w.drop_rs_fold(combined,err)&&w.drop_rs_fold(other,err));l::rs_fold_handle second{};l::resident_rs_optimize_report fixed_result{};CHECK(w.create_rs_optimized("second",winner,direct_limits(),second,fixed_result,err)&&fixed_result.published&&fixed_result.optimization.derivations==1&&fixed_result.optimization.score==16);
    CHECK(w.drop_rs_fold(winner,err));inventory=snapshot(w);CHECK(inventory.fold_count==1&&inventory.private_reserved_bytes==2*options.output_bytes);const auto* second_view=w.rs_fold_view(second,err);CHECK(second_view&& &second_view->observations()==observations&&second_view->metrics().parent_depth==1);
    l::rs_fold_handle alias{};l::resident_rs_share_report shared{};CHECK(w.share_rs_fold("survivor",second,alias,shared,err)&&w.drop_rs_fold(second,err));CHECK(!w.rs_score(second,{},rescored,err)&&!rescored.completed);
    CHECK(w.rs_score(alias,{},rescored,err)&&rescored.scoring.score==16&&w.drop_rs_fold(alias,err));inventory=snapshot(w);CHECK(!inventory.fold_count&&!inventory.private_owned_bytes&&!inventory.private_reserved_bytes);
  }CHECK(!memory.current()&&!memory.scratch_current());}
void caps_kind_and_destination_are_atomic(const char* a,const char* b){memory_budget memory{64*mib},foreign_memory{64*mib};
  {auto options=larch3_test::options(storage_backend::chain,1);l::workspace w{memory,options},foreign{foreign_memory,options};const auto h=setup(w,a,b);error err{};l::rs_fold_handle result{};l::resident_rs_optimize_report full{};
    CHECK(w.create_rs_optimized("baseline",h.grammar,direct_limits(),result,full,err));complete(full);CHECK(w.drop_rs_fold(result,err));const auto before=snapshot(w);const l::rs_fold_handle sentinel{90,67,nullptr};result=sentinel;
    for(unsigned v=0;v<5;++v){rs_joint_limits limits=direct_limits();if(v==0)limits.work.max_work=full.optimization.work-1;if(v==1)limits.max_classes=1;if(v==2)limits.tile_classes=0;if(v==3)limits.max_derivations=3;l::resident_rs_optimize_report report{};
      CHECK(!w.create_rs_optimized(v==4?"left":"denied",h.grammar,limits,result,report,err)&&same(result,sentinel));zero(report);if(v==0)CHECK(report.optimization.work<=limits.work.max_work);
      const auto after=snapshot(w);CHECK(after.fold_count==before.fold_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);}
    l::resident_rs_optimize_report report{};CHECK(!foreign.create_rs_optimized("foreign",h.grammar,direct_limits(),result,report,err)&&same(result,sentinel)&&!foreign.object_count());zero(report);
    l::object_handle raw{};CHECK(w.load("raw",a,raw,err));const l::rs_fold_handle wrong{raw.slot,raw.generation,raw.owner};CHECK(!w.create_rs_optimized("wrong",wrong,direct_limits(),result,report,err)&&same(result,sentinel));zero(report);CHECK(w.drop_graph(raw,err));
    CHECK(w.drop_rs_fold(h.a,err)&&w.drop_rs_fold(h.b,err));l::rs_fold_handle aliases[14]{};for(unsigned i=0;i<14;++i){char name[24]{};snprintf(name,sizeof name,"grammar_alias_%u",i);l::resident_rs_share_report shared{};CHECK(w.share_rs_fold(name,h.grammar,aliases[i],shared,err));}
    CHECK(w.object_count()==15&&w.create_rs_optimized("sixteenth",h.grammar,direct_limits(),result,report,err)&&w.object_count()==16);complete(report);const auto last=result;result=sentinel;
    CHECK(!w.create_rs_optimized("overflow",h.grammar,direct_limits(),result,report,err)&&same(result,sentinel)&&w.object_count()==16);zero(report);
    CHECK(w.drop_rs_fold(h.grammar,err));for(auto alias:aliases)CHECK(w.drop_rs_fold(alias,err));l::resident_rs_score_report score{};CHECK(w.rs_score(last,{},score,err)&&score.scoring.score==16&&w.drop_rs_fold(last,err));
  }CHECK(!memory.current()&&!foreign_memory.current());}
void budgets_and_both_cancellation_sources(const char* a,const char* b){
  for(unsigned v=0;v<5;++v){memory_budget memory{64*mib};ogi::stop_source workspace_stop{},call_stop{};auto options=larch3_test::options(storage_backend::chain,1);
    if(v==0)options.score_bytes=64;if(v==1)options.aggregate_bytes=memory.limit()+4*options.output_bytes+options.score_bytes-1;if(v==2)options.max_active_sites=1;if(v==3)options.cancellation=workspace_stop.get_token();
    {l::workspace w{memory,options};l::rs_fold_handle grammar{};if(v==0)grammar=load_fold(w,a,"fixed");else grammar=setup(w,a,b).grammar;const auto before=snapshot(w);rs_joint_limits limits=direct_limits();
      if(v==3)CHECK(workspace_stop.request_stop());if(v==4){CHECK(call_stop.request_stop());limits.cancellation=call_stop.get_token();}error err{};l::resident_rs_optimize_report report{};const l::rs_fold_handle sentinel{57,83,nullptr};auto result=sentinel;
      CHECK(!w.create_rs_optimized("denied",grammar,limits,result,report,err)&&same(result,sentinel));zero(report);if(v>=3)CHECK(report.cancelled&&report.optimization.cancelled);if(v==1)CHECK(!report.attempted);
      CHECK(report.max_work==(limits.work.max_work<options.max_node_site_work?limits.work.max_work:options.max_node_site_work)&&
        report.max_classes==(limits.max_classes<options.max_active_sites?limits.max_classes:options.max_active_sites)&&
        report.tile_classes==(limits.tile_classes<options.tile_sites?limits.tile_classes:options.tile_sites)&&report.max_derivations==limits.max_derivations);
      const auto after=snapshot(w);CHECK(after.fold_count==before.fold_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.owned_bytes==before.owned_bytes);
    }CHECK(!memory.current());}
}
void incremental_authored_once(const char* a,const char* b,storage_backend storage,uint32_t workers){memory_budget memory{64*mib},parse{16*mib};
  {l::workspace w{memory,larch3_test::options(storage,workers)};setup(w,a,b);l::command_frontend frontend{parse};error err{};const auto text=[](const char* value){return byte_view{reinterpret_cast<const uint8_t*>(value),strlen(value)};};
    CHECK(frontend.begin(text("rs_optimize(winner,"),err)&&frontend.refine(workers,err)==l::parse_status::need_input);
    CHECK(frontend.append(text("grammar);"),err)&&frontend.refine(workers,err)==l::parse_status::ready&&frontend.refine(workers,err)==l::parse_status::ready&&w.object_count()==3&&!w.inspection_count());
    FILE* output=tmpfile();CHECK(output);l::dispatch_result result{};CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&w.object_count()==4);CHECK(!fflush(output));const auto bytes=ftell(output);CHECK(bytes>0);
    CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&ftell(output)==bytes&&w.object_count()==4&&!w.inspection_count());CHECK(!fseek(output,0,SEEK_SET));char content[16384]{};CHECK(fread(content,1,sizeof content-1,output));
    CHECK(strstr(content,"rs_optimize winner status=complete scope=current_root_product_exact domain=derivations")&&strstr(content," total=16 ")&&strstr(content," scoped_optimal=1 ")&&strstr(content," verified=1 "));fclose(output);
  }CHECK(!memory.current()&&!parse.current());}
}
int main(){char a[]="/tmp/ogi-joint-a-XXXXXX",b[]="/tmp/ogi-joint-b-XXXXXX";char* paths[]{a,b};for(auto path:paths){const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));}write_fixture(a);write_fixture(b,true);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};const uint32_t workers[]{1,4};for(auto storage:backends)for(auto count:workers){owned_witness_after_source_retirement(a,b,storage,count);incremental_authored_once(a,b,storage,count);}
  caps_kind_and_destination_are_atomic(a,b);budgets_and_both_cancellation_sources(a,b);for(auto path:paths)CHECK(!unlink(path));
  puts("resident RS joint: independently rescored sourcefree fixed witnesses, flattened quotas, full16slots, atomic bounded failure and once-only authored grammar hold");}
