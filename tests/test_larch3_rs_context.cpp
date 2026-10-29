#include "rs_context_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/rs_context.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace cf=rs_context_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident RS context:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
cf::domain varied(){cf::domain d{};d.sites=4;for(unsigned site=0;site<3;++site)for(unsigned leaf=0;leaf<5;++leaf)d.masks[leaf][site]=site==0&&leaf>=3?1:2;
  d.reference[2]=1;d.reference[3]=3;d.masks[0][3]=3;d.masks[1][3]=15;d.masks[2][3]=4;d.masks[3][3]=2;d.masks[4][3]=6;return d;}
void write(const char* path,const char* shape=cf::ranked_carrier){memory_budget memory{32*mib};graph g{};error err{};CHECK(cf::fixture(g,{.memory=&memory},err,shape,varied())&&save_native(g,path,memory,err));}
l::workspace_snapshot snapshot(l::workspace& w){l::workspace_snapshot result{};error err{};CHECK(w.list_objects(result,err));return result;}
l::rs_fold_handle load(l::workspace& w,const char* path){l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};error err{};
  CHECK(w.load("raw",path,raw,err)&&w.create_rs_fold("carrier",raw,{},fold,report,err)&&w.drop_graph(raw,err));return fold;}
void transient_contexts_and_all16_source_slots(const char* path,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib};
  {auto options=larch3_test::options(storage,workers);l::workspace w{memory,options};error err{};const auto source=load(w,path);const auto* fixed=w.rs_fold_view(source,err);CHECK(fixed);
    const auto part=cf::form_for_clade(*fixed,7),root=fixed->root(),leaf=cf::form_for_clade(*fixed,1);CHECK(part!=cf::none);const uint64_t targets[]{root,part,leaf};const auto before=snapshot(w);
    for(auto cut:targets){l::resident_rs_context_report report{};CHECK(w.rs_context(source,cut,{},report,err)&&report.completed&&report.preparation.prepared);
      CHECK(report.preparation.baseline_total==4&&report.preparation.baseline_ua==2&&report.preparation.identity_total==4&&report.preparation.classes==4&&report.preparation.classes_completed==4);
      CHECK(report.preparation.cut==cut&&report.preparation.root_cut==(cut==root)&&report.preparation.node_class_cells==36&&!report.output.current_bytes&&!report.query.current_bytes);
      const auto after=snapshot(w);CHECK(after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.owned_bytes==before.owned_bytes);}
    l::rs_fold_handle aliases[15]{};for(unsigned i=0;i<15;++i){char name[32]{};snprintf(name,sizeof name,"alias_%u",i);l::resident_rs_share_report shared{};CHECK(w.share_rs_fold(name,source,aliases[i],shared,err));}
    CHECK(w.object_count()==16);const auto full=snapshot(w);l::resident_rs_context_report report{};
    CHECK(w.rs_context(source,part,{},report,err)&&report.completed);for(auto alias:aliases)CHECK(w.rs_context(alias,part,{},report,err)&&report.completed&&report.preparation.identity_total==4);
    const auto after=snapshot(w);CHECK(after.graph_count==16&&after.fold_count==16&&after.private_owned_bytes==full.private_owned_bytes&&after.private_reserved_bytes==full.private_reserved_bytes);
    CHECK(w.drop_rs_fold(source,err)&&!w.rs_context(source,part,{},report,err)&&!report.completed&&!report.preparation.identity_total);
    CHECK(w.rs_context(aliases[0],part,{},report,err)&&report.completed);for(auto alias:aliases)CHECK(w.drop_rs_fold(alias,err));CHECK(!w.object_count());
  }CHECK(!memory.current()&&!memory.scratch_current());
}
void per_call_limits_and_source_kind_fences(const char* path,const char* alternative){
  memory_budget memory{64*mib},foreign_memory{64*mib};
  {auto options=larch3_test::options(storage_backend::chain,1);l::workspace w{memory,options},foreign{foreign_memory,options};error err{};const auto source=load(w,path);const auto* carrier=w.rs_fold_view(source,err);CHECK(carrier);
    const auto cut=cf::form_for_clade(*carrier,7);l::resident_rs_context_report full{};CHECK(w.rs_context(source,cut,{},full,err)&&full.completed);const auto before=snapshot(w);
    for(unsigned v=0;v<3;++v){rs_context_limits limits{};if(v==0)limits.work.max_work=full.preparation.work-1;if(v==1)limits.max_classes=3;if(v==2)limits.tile_classes=0;l::resident_rs_context_report report{};
      CHECK(!w.rs_context(source,cut,limits,report,err)&&!report.completed&&!report.preparation.prepared&&!report.preparation.baseline_total&&!report.preparation.baseline_ua&&!report.preparation.identity_total&&!report.output.current_bytes&&!report.query.current_bytes);
      if(v==2)CHECK(report.preparation.status==rs_status::invalid);else CHECK(report.preparation.status==rs_status::incomplete);}
    l::resident_rs_context_report denied{};CHECK(!w.rs_context(source,carrier->node_count(),{},denied,err)&&!denied.completed&&!denied.preparation.identity_total);
    CHECK(!foreign.rs_context(source,cut,{},denied,err)&&!denied.completed&&!denied.output.current_bytes&&!denied.query.current_bytes);
    const auto after=snapshot(w);CHECK(after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
    l::object_handle raw{};CHECK(w.load("other_raw",alternative,raw,err));const l::rs_fold_handle wrong_type{raw.slot,raw.generation,raw.owner};
    CHECK(!w.rs_context(wrong_type,cut,{},denied,err)&&!denied.completed&&!denied.preparation.identity_total);
    l::rs_fold_handle other{},grammar{};l::resident_rs_fold_report folded{};l::resident_rs_union_report merged{};
    CHECK(w.create_rs_fold("other",raw,{},other,folded,err)&&w.drop_graph(raw,err)&&w.union_rs_folds("grammar",source,other,{},grammar,merged,err));
    CHECK(!w.rs_context(grammar,cut,{},denied,err)&&!denied.completed&&!denied.preparation.prepared&&!denied.preparation.baseline_total&&!denied.preparation.identity_total);
    CHECK(w.drop_rs_fold(grammar,err)&&w.drop_rs_fold(other,err)&&w.drop_rs_fold(source,err));
  }CHECK(!memory.current()&&!foreign_memory.current());
}
void transient_budget_admission_and_both_stop_tokens(const char* path){
  for(unsigned v=0;v<5;++v){memory_budget memory{64*mib};ogi::stop_source workspace_stop{},call_stop{};auto options=larch3_test::options(storage_backend::chain,1);
    if(v==0)options.score_bytes=64;if(v==1)options.aggregate_bytes=memory.limit()+2*options.output_bytes+options.score_bytes-1;
    if(v==2)options.max_active_sites=3;if(v==3)options.cancellation=workspace_stop.get_token();
    {l::workspace w{memory,options};const auto source=load(w,path);error err{};const auto* carrier=w.rs_fold_view(source,err);CHECK(carrier);const auto cut=cf::form_for_clade(*carrier,7);const auto before=snapshot(w);rs_context_limits limits{};
      if(v==3)CHECK(workspace_stop.request_stop());if(v==4){CHECK(call_stop.request_stop());limits.cancellation=call_stop.get_token();}l::resident_rs_context_report report{};
      CHECK(!w.rs_context(source,cut,limits,report,err)&&!report.completed&&!report.preparation.prepared&&!report.preparation.baseline_total&&!report.preparation.baseline_ua&&!report.preparation.identity_total&&!report.output.current_bytes&&!report.query.current_bytes);
      if(v==1)CHECK(!report.attempted);else CHECK(report.preparation.status==rs_status::incomplete);if(v>=3)CHECK(report.cancelled&&report.preparation.cancelled);
      const auto after=snapshot(w);CHECK(after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.owned_bytes==before.owned_bytes);
    }CHECK(!memory.current());}
}
void authored_incremental_numeric_expression(const char* path,storage_backend storage,uint32_t workers){
  memory_budget memory{64*mib},parse{16*mib};
  {l::workspace w{memory,larch3_test::options(storage,workers)};const auto source=load(w,path);error err{};const auto* carrier=w.rs_fold_view(source,err);CHECK(carrier&&cf::form_for_clade(*carrier,7)==6);
    l::command_frontend frontend{parse};const auto text=[](const char* value){return byte_view{reinterpret_cast<const uint8_t*>(value),strlen(value)};};
    CHECK(frontend.begin(text("const part=2*3;rs_context(carrier,part+"),err)&&frontend.refine(workers,err)==l::parse_status::need_input);
    CHECK(frontend.append(text("0);"),err)&&frontend.refine(workers,err)==l::parse_status::ready);CHECK(frontend.refine(workers,err)==l::parse_status::ready&&w.object_count()==1&&!w.inspection_count());
    FILE* output=tmpfile();CHECK(output);l::dispatch_result result{};CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&w.object_count()==1);CHECK(!fflush(output));const auto size=ftell(output);CHECK(size>0);
    CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&ftell(output)==size&&!w.inspection_count());CHECK(!fseek(output,0,SEEK_SET));char bytes[8192]{};CHECK(fread(bytes,1,sizeof bytes-1,output));
    CHECK(strstr(bytes,"rs_context carrier status=complete scope=fixed_carrier_context cut_domain=local_fold_node")&&strstr(bytes," identity_total=4 ")&&strstr(bytes," baseline_ua=2 "));fclose(output);
  }CHECK(!memory.current()&&!parse.current());
}
}
int main(){char path[]="/tmp/ogi-resident-context-XXXXXX",other[]="/tmp/ogi-resident-context-other-XXXXXX";char* paths[]{path,other};for(auto file:paths){const auto fd=mkstemp(file);CHECK(fd>=0&&!close(fd)&&!unlink(file));}
  write(path);write(other,cf::ranked_candidate);constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  for(auto storage:backends)for(auto count:workers){transient_contexts_and_all16_source_slots(path,storage,count);authored_incremental_numeric_expression(path,storage,count);}
  per_call_limits_and_source_kind_fences(path,other);transient_budget_admission_and_both_stop_tokens(path);for(auto file:paths)CHECK(!unlink(file));
  puts("resident RS context: transient identityTOTAL/UA, numericgrammar, all16typedsource slots, no persistentkind and atomicbudget/cancel/type failures hold");}
