#include "rs_context_joint_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace uf=rs_union_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident context joint:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
rs_joint_limits full_limits(){rs_joint_limits out{};out.context_candidate_completion=false;return out;}
bool same(l::rs_fold_handle a,l::rs_fold_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
uint64_t lower(uint64_t a,uint64_t b){return a<b?a:b;}
void write_fixture(const char* path,bool alternate=false,bool mismatch=false){memory_budget memory{32*mib};graph g{};error err{};auto data=jf::observations();if(alternate)data.topology.left=data.topology.right=1;if(mismatch)data.topology.identity="different-context-domain";CHECK(ef::fixture(g,{.memory=&memory},err,data)&&save_native(g,path,memory,err));}
l::workspace_snapshot snapshot(l::workspace& w){l::workspace_snapshot s{};error err{};CHECK(w.list_objects(s,err));return s;}
l::rs_fold_handle load_fold(l::workspace& w,const char* path,const char* name){l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};error err{};CHECK(w.load("raw",path,raw,err)&&w.create_rs_fold(name,raw,{},fold,report,err)&&w.drop_graph(raw,err));return fold;}
struct sources {l::rs_fold_handle carrier{},grammar{};uint64_t cut{7};};
sources setup(l::workspace& w,const char* a,const char* b){sources h{};h.carrier=load_fold(w,a,"carrier");auto other=load_fold(w,b,"other");l::resident_rs_union_report merged{};error err{};CHECK(w.union_rs_folds("grammar",h.carrier,other,{},h.grammar,merged,err)&&w.drop_rs_fold(other,err));return h;}
void zero(const l::resident_rs_context_optimize_report& r){CHECK(!r.published&&!r.preparation.prepared&&!r.preparation.baseline_total&&!r.preparation.baseline_ua&&!r.preparation.identity_total&&!r.optimization.prepared&&!r.optimization.completed&&!r.optimization.optimal&&!r.optimization.verified&&!r.optimization.baseline_total&&!r.optimization.score&&!r.optimization.ua_score&&!r.optimization.verification.completed&&!r.optimization.verification.score&&!r.optimization.verification.ua_score&&r.optimization.selected_candidate==cf::none&&!r.optimization.selected_identity&&!r.optimization.improved&&!r.context_output.current_bytes&&!r.output.current_bytes&&!r.query.current_bytes);}
void complete(const l::resident_rs_context_optimize_report& r){CHECK(r.published&&r.preparation.prepared&&r.preparation.baseline_total==12&&r.optimization.baseline_total==12&&r.optimization.completed&&r.optimization.optimal&&r.optimization.verified&&r.optimization.improved&&!r.optimization.selected_identity);
  CHECK(r.optimization.score==9&&!r.optimization.ua_score&&r.optimization.selected_candidate==2&&r.optimization.candidates==3&&r.optimization.candidates_scored==3&&r.optimization.classes==2&&r.optimization.class_candidate_cells==4);
  CHECK(r.optimization.verification.completed&&r.optimization.verification.score==9&&!r.optimization.verification.ua_score&&r.work==r.preparation.work+r.optimization.work&&!r.context_output.current_bytes&&r.output.current_bytes&&!r.query.current_bytes);}
void witness_retirement_and_three_budgets(const char* a,const char* b,storage_backend storage,uint32_t workers){memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage,workers);l::workspace w{memory,options};auto h=setup(w,a,b);error err{};const auto* carrier=w.rs_fold_view(h.carrier,err);CHECK(carrier);const auto* observations=&carrier->observations();const auto before=snapshot(w);
    l::rs_fold_handle winner{};l::resident_rs_context_optimize_report r{};CHECK(w.create_rs_context_optimized("winner",h.carrier,h.cut,h.grammar,0,0,full_limits(),winner,r,err));complete(r);
    CHECK(r.reserved_bytes==before.reserved_bytes+2*options.output_bytes+options.score_bytes&&r.context_output.limit_bytes==options.output_bytes&&r.output.limit_bytes==options.output_bytes&&r.query.limit_bytes==options.score_bytes);
    auto after=snapshot(w);CHECK(after.private_reserved_bytes==before.private_reserved_bytes+options.output_bytes&&w.object_count()==3);
    CHECK(w.drop_rs_fold(h.carrier,err)&&w.drop_rs_fold(h.grammar,err));after=snapshot(w);CHECK(after.fold_count==1&&after.private_reserved_bytes==2*options.output_bytes);const auto* view=w.rs_fold_view(winner,err);CHECK(view&& &view->observations()==observations&&view->metrics().parent_depth==1&&jf::topology(*view,uf::product_trees[2],err));
    l::resident_rs_score_report score{};CHECK(w.rs_score(winner,{},score,err)&&score.scoring.score==9&&!score.scoring.ua_score);l::resident_rs_envelopes_report bound{};CHECK(w.rs_envelopes(winner,{},bound,err)&&bound.analysis.relaxed_total==9);
    l::resident_rs_context_report context{};CHECK(w.rs_context(winner,view->root(),{},context,err)&&context.preparation.identity_total==9);auto other=load_fold(w,b,"fresh");l::resident_rs_compat_report compatible{};CHECK(w.compatible_rs_folds(winner,other,{},compatible,err)&&compatible.comparison.compatible);
    l::rs_fold_handle combined{};l::resident_rs_union_report merged{};CHECK(w.union_rs_folds("combined",winner,other,{},combined,merged,err)&&w.rs_envelopes(combined,{},bound,err));CHECK(w.drop_rs_fold(combined,err));
    l::rs_fold_handle second{};l::resident_rs_context_optimize_report identity{};CHECK(w.create_rs_context_optimized("second",winner,7,other,0,0,full_limits(),second,identity,err)&&identity.published&&identity.optimization.selected_identity&&!identity.optimization.improved&&identity.optimization.score==9&&identity.output.current_bytes);
    CHECK(w.drop_rs_fold(other,err)&&w.drop_rs_fold(winner,err));after=snapshot(w);CHECK(after.fold_count==1&&after.private_reserved_bytes==2*options.output_bytes);view=w.rs_fold_view(second,err);CHECK(view&& &view->observations()==observations&&view->metrics().direct_parents==1&&view->metrics().parent_depth==1);
    l::rs_fold_handle alias{};l::resident_rs_share_report shared{};CHECK(w.share_rs_fold("alias",second,alias,shared,err)&&w.drop_rs_fold(second,err)&&w.rs_score(alias,{},score,err)&&score.scoring.score==9&&w.drop_rs_fold(alias,err));after=snapshot(w);CHECK(!after.fold_count&&!after.private_owned_bytes&&!after.private_reserved_bytes);
  }CHECK(!memory.current()&&!memory.scratch_current());}
void whole_caps_domain_and_full_slots(const char* a,const char* b,const char* mismatch){memory_budget memory{64*mib},foreign_mem{64*mib};
  {auto options=larch3_test::options(storage_backend::chain,1);l::workspace w{memory,options},foreign{foreign_mem,options};const auto h=setup(w,a,b);error err{};l::rs_fold_handle result{};l::resident_rs_context_optimize_report full{};
    CHECK(w.create_rs_context_optimized("baseline",h.carrier,h.cut,h.grammar,0,0,full_limits(),result,full,err));complete(full);CHECK(w.drop_rs_fold(result,err));const auto before=snapshot(w);const l::rs_fold_handle sentinel{83,96,nullptr};result=sentinel;
    for(unsigned v=0;v<7;++v){rs_joint_limits limits=full_limits();if(!v)limits.work.max_work=full.work-1;if(v==1)limits.work.max_work=full.preparation.work;if(v==2)limits.max_classes=1;if(v==3)limits.tile_classes=0;if(v==4)limits.max_derivations=2;l::resident_rs_context_optimize_report r{};
      CHECK(!w.create_rs_context_optimized(v==6?"carrier":"denied",h.carrier,h.cut,h.grammar,v==5?99:0,0,limits,result,r,err)&&same(result,sentinel));zero(r);if(v<2)CHECK(r.work<=limits.work.max_work&&r.work==r.preparation.work+r.optimization.work);
      const auto after=snapshot(w);CHECK(after.fold_count==before.fold_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);}
    l::resident_rs_context_optimize_report r{};CHECK(!foreign.create_rs_context_optimized("foreign",h.carrier,h.cut,h.grammar,0,0,full_limits(),result,r,err)&&same(result,sentinel)&&!foreign.object_count());zero(r);
    CHECK(!w.create_rs_context_optimized("wrong_clade",h.carrier,h.cut,h.grammar,0,1,full_limits(),result,r,err)&&same(result,sentinel));zero(r);
    CHECK(!w.create_rs_context_optimized("union_carrier",h.grammar,h.cut,h.grammar,0,0,full_limits(),result,r,err)&&same(result,sentinel));zero(r);
    auto changed=load_fold(w,mismatch,"changed");CHECK(!w.create_rs_context_optimized("mismatch",h.carrier,h.cut,changed,0,0,full_limits(),result,r,err)&&same(result,sentinel));zero(r);CHECK(r.optimization.compatibility.completed&&!r.optimization.compatibility.compatible&&w.drop_rs_fold(changed,err));
    l::object_handle raw{};CHECK(w.load("raw",a,raw,err));const l::rs_fold_handle wrong{raw.slot,raw.generation,raw.owner};CHECK(!w.create_rs_context_optimized("raw_kind",h.carrier,h.cut,wrong,0,0,full_limits(),result,r,err)&&same(result,sentinel));zero(r);CHECK(w.drop_graph(raw,err));
    l::rs_fold_handle aliases[13]{};for(unsigned i=0;i<13;++i){char name[24]{};snprintf(name,sizeof name,"carrier_alias_%u",i);l::resident_rs_share_report shared{};CHECK(w.share_rs_fold(name,h.carrier,aliases[i],shared,err));}
    CHECK(w.object_count()==15&&w.create_rs_context_optimized("sixteenth",h.carrier,h.cut,h.grammar,0,0,full_limits(),result,r,err)&&w.object_count()==16);complete(r);const auto old=result;result=sentinel;
    CHECK(!w.create_rs_context_optimized("overflow",h.carrier,h.cut,h.grammar,0,0,full_limits(),result,r,err)&&same(result,sentinel)&&w.object_count()==16);zero(r);CHECK(w.drop_rs_fold(old,err));
    CHECK(w.create_rs_context_optimized("reused",aliases[0],h.cut,h.grammar,0,0,full_limits(),result,r,err)&&result.slot==old.slot&&result.generation!=old.generation);complete(r);const auto latest=result;result=sentinel;CHECK(w.drop_rs_fold(aliases[12],err));
    CHECK(!w.create_rs_context_optimized("stale",old,h.cut,h.grammar,0,0,full_limits(),result,r,err)&&same(result,sentinel));zero(r);
    CHECK(w.drop_rs_fold(h.carrier,err)&&w.drop_rs_fold(h.grammar,err));for(unsigned i=0;i<12;++i)CHECK(w.drop_rs_fold(aliases[i],err));l::resident_rs_score_report score{};CHECK(w.rs_score(latest,{},score,err)&&score.scoring.score==9&&w.drop_rs_fold(latest,err));
  }CHECK(!memory.current()&&!foreign_mem.current());}
void budgets_and_cancellation(const char* a,const char* b){for(unsigned v=0;v<5;++v){memory_budget memory{64*mib};ogi::stop_source workspace_stop{},call_stop{};auto options=larch3_test::options(storage_backend::chain,1);
    if(!v)options.score_bytes=64;if(v==1)options.aggregate_bytes=memory.limit()+5*options.output_bytes+options.score_bytes-1;if(v==2)options.max_active_sites=1;if(v==3)options.cancellation=workspace_stop.get_token();
    {l::workspace w{memory,options};sources h{};if(!v){h.carrier=load_fold(w,a,"carrier");h.grammar=h.carrier;}else h=setup(w,a,b);const auto before=snapshot(w);rs_joint_limits limits=full_limits();
      if(v==3)CHECK(workspace_stop.request_stop());if(v==4){CHECK(call_stop.request_stop());limits.cancellation=call_stop.get_token();}error err{};l::resident_rs_context_optimize_report r{};const l::rs_fold_handle sentinel{48,79,nullptr};auto result=sentinel;
      CHECK(!w.create_rs_context_optimized("denied",h.carrier,h.cut,h.grammar,0,0,limits,result,r,err)&&same(result,sentinel));zero(r);if(v>=3)CHECK(r.cancelled);if(v==1)CHECK(!r.attempted);
      CHECK(r.max_work==lower(limits.work.max_work,options.max_node_site_work)&&r.max_classes==lower(limits.max_classes,options.max_active_sites)&&r.tile_classes==lower(limits.tile_classes,options.tile_sites)&&r.max_derivations==limits.max_derivations);
      const auto after=snapshot(w);CHECK(after.fold_count==before.fold_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.owned_bytes==before.owned_bytes);
    }CHECK(!memory.current());}}
void authored_incremental_constants_once(const char* a,const char* b,storage_backend storage,uint32_t workers){memory_budget memory{64*mib},parse{16*mib};
  {l::workspace w{memory,larch3_test::options(storage,workers)};setup(w,a,b);l::command_frontend frontend{parse};error err{};const auto text=[](const char* x){return byte_view{reinterpret_cast<const uint8_t*>(x),strlen(x)};};
    CHECK(frontend.begin(text("const cut=1+6;const part=0;const slot=0;rs_context_optimize(winner,carrier,cut+"),err)&&frontend.refine(workers,err)==l::parse_status::need_input);
    CHECK(frontend.append(text("0,grammar,part+0,slot*1);"),err)&&frontend.refine(workers,err)==l::parse_status::ready&&frontend.refine(workers,err)==l::parse_status::ready&&w.object_count()==2&&!w.inspection_count());
    FILE* output=tmpfile();CHECK(output);l::dispatch_result result{};CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&w.object_count()==3);CHECK(!fflush(output));const auto bytes=ftell(output);CHECK(bytes>0);
    CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&ftell(output)==bytes&&w.object_count()==3&&!w.inspection_count());CHECK(!fseek(output,0,SEEK_SET));char content[16384]{};CHECK(fread(content,1,sizeof content-1,output));
    CHECK(strstr(content,"rs_context_optimize winner status=complete scope=fixed_context_candidate_list_exact domain=identity_plus_listed_fixed_alternatives")&&strstr(content," baseline_total=12 ")&&strstr(content," total=9 ")&&strstr(content," selected_candidate=2 "));fclose(output);
  }CHECK(!memory.current()&&!parse.current());}
}
int main(){char a[]="/tmp/ogi-context-joint-a-XXXXXX",b[]="/tmp/ogi-context-joint-b-XXXXXX",different[]="/tmp/ogi-context-joint-other-XXXXXX";char* paths[]{a,b,different};for(auto path:paths){const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));}write_fixture(a);write_fixture(b,true);write_fixture(different,false,true);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};const uint32_t workers[]{1,4};for(auto storage:backends)for(auto count:workers){witness_retirement_and_three_budgets(a,b,storage,count);authored_incremental_constants_once(a,b,storage,count);}
  whole_caps_domain_and_full_slots(a,b,different);budgets_and_cancellation(a,b);for(auto path:paths)CHECK(!unlink(path));
  puts("resident contextual joint: three budgets, exact identity/listed domain, complete whole-rescored witnesses, flattened carrier observations, ABA/fullslots/caps/stops and authored constants hold");}
