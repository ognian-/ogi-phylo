#include "rs_context_envelope_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace ef=rs_envelope_test;namespace cf=rs_context_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"resident context envelopes:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void write_fixture(const char* path,bool alternate=false,bool mismatch=false){memory_budget memory{32*mib};graph g{};error err{};ef::configuration data{};if(alternate)data.topology.left=data.topology.right=1;
  if(mismatch)data.topology.identity="mismatched-context-domain";CHECK(ef::fixture(g,{.memory=&memory},err,data)&&save_native(g,path,memory,err));}
l::workspace_snapshot snapshot(l::workspace& w){l::workspace_snapshot result{};error err{};CHECK(w.list_objects(result,err));return result;}
l::rs_fold_handle load_fold(l::workspace& w,const char* path,const char* name){l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};error err{};
  CHECK(w.load("raw",path,raw,err)&&w.create_rs_fold(name,raw,{},fold,report,err)&&w.drop_graph(raw,err));return fold;}
struct handles {l::rs_fold_handle carrier{},grammar{};uint64_t cut{};};
handles setup(l::workspace& w,const char* a,const char* b){handles h{};error err{};h.carrier=load_fold(w,a,"carrier");auto other=load_fold(w,b,"other");l::resident_rs_union_report united{};
  const auto* fixed=w.rs_fold_view(h.carrier,err);CHECK(fixed);h.cut=cf::form_for_clade(*fixed,7);CHECK(h.cut==7&&w.union_rs_folds("grammar",h.carrier,other,{},h.grammar,united,err)&&w.drop_rs_fold(other,err));return h;}
void zero(const l::resident_rs_context_envelopes_report& r){CHECK(!r.completed&&!r.preparation.prepared&&!r.preparation.baseline_total&&!r.preparation.baseline_ua&&!r.preparation.identity_total&&
  !r.analysis.completed&&!r.analysis.contextual_relaxation&&!r.analysis.inside_relaxation&&!r.analysis.context_adjustment&&!r.output.current_bytes&&!r.query.current_bytes);}
void complete(const l::resident_rs_context_envelopes_report& r){CHECK(r.completed&&r.preparation.prepared&&r.analysis.completed&&!r.analysis.rows_retained&&r.analysis.compatibility.completed&&r.analysis.compatibility.compatible);
  CHECK(r.preparation.baseline_total==12&&r.preparation.identity_total==12&&r.analysis.contextual_relaxation==7&&r.analysis.inside_relaxation==7&&!r.analysis.context_adjustment);
  CHECK(r.analysis.classes==2&&r.analysis.classes_completed==2&&r.analysis.sites==7&&r.analysis.logical_leaves==6&&r.analysis.reachable_forms==10&&r.analysis.node_class_cells==20&&r.analysis.listed_alternatives==2);
  CHECK(r.work==r.preparation.work+r.analysis.work&&!r.output.current_bytes&&!r.query.current_bytes);}
void transient_all_slots(const char* a,const char* b,storage_backend storage,uint32_t workers){memory_budget memory{64*mib};
  {l::workspace w{memory,larch3_test::options(storage,workers)};const auto h=setup(w,a,b);error err{};const auto before=snapshot(w);l::resident_rs_context_envelopes_report report{};
    CHECK(w.rs_context_envelopes(h.carrier,h.cut,h.grammar,0,0,{},report,err));complete(report);auto after=snapshot(w);
    CHECK(after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.owned_bytes==before.owned_bytes);
    l::rs_fold_handle aliases[14]{};for(unsigned i=0;i<14;++i){char name[24]{};snprintf(name,sizeof name,"carrier_alias_%u",i);l::resident_rs_share_report shared{};CHECK(w.share_rs_fold(name,h.carrier,aliases[i],shared,err));}
    CHECK(w.object_count()==16);const auto full=snapshot(w);for(auto alias:aliases){CHECK(w.rs_context_envelopes(alias,h.cut,h.grammar,0,0,{},report,err));complete(report);}
    after=snapshot(w);CHECK(after.graph_count==16&&after.fold_count==16&&after.private_owned_bytes==full.private_owned_bytes&&after.private_reserved_bytes==full.private_reserved_bytes);
    CHECK(w.drop_rs_fold(h.carrier,err)&&!w.rs_context_envelopes(h.carrier,h.cut,h.grammar,0,0,{},report,err));zero(report);
    CHECK(w.rs_context_envelopes(aliases[0],h.cut,h.grammar,0,0,{},report,err));complete(report);for(auto alias:aliases)CHECK(w.drop_rs_fold(alias,err));CHECK(w.drop_rs_fold(h.grammar,err)&&!w.object_count());
    after=snapshot(w);CHECK(!after.private_owned_bytes&&!after.private_reserved_bytes);
  }CHECK(!memory.current()&&!memory.scratch_current());}
void whole_command_work_and_kind_domain_fences(const char* a,const char* b,const char* different){memory_budget memory{64*mib},foreign_memory{64*mib};
  {auto options=larch3_test::options(storage_backend::chain,1);l::workspace w{memory,options},foreign{foreign_memory,options};const auto h=setup(w,a,b);error err{};
    l::resident_rs_context_envelopes_report full{};CHECK(w.rs_context_envelopes(h.carrier,h.cut,h.grammar,0,0,{},full,err));complete(full);const auto before=snapshot(w);
    for(unsigned v=0;v<5;++v){rs_envelope_limits limits{};if(v==0)limits.work.max_work=full.work-1;if(v==1)limits.work.max_work=full.preparation.work;if(v==2)limits.max_classes=1;if(v==3)limits.tile_classes=0;
      l::resident_rs_context_envelopes_report denied{};CHECK(!w.rs_context_envelopes(h.carrier,h.cut,h.grammar,v==4?99:0,0,limits,denied,err));zero(denied);
      if(v<2)CHECK(denied.work<=limits.work.max_work&&denied.work==denied.preparation.work+denied.analysis.work);if(v==1)CHECK(denied.preparation.classes_completed==2);}
    l::resident_rs_context_envelopes_report denied{};CHECK(!w.rs_context_envelopes(h.carrier,h.cut,h.grammar,0,1,{},denied,err));zero(denied);
    CHECK(!w.rs_context_envelopes(h.grammar,h.cut,h.grammar,0,0,{},denied,err));zero(denied);
    CHECK(!foreign.rs_context_envelopes(h.carrier,h.cut,h.grammar,0,0,{},denied,err));zero(denied);
    auto changed=load_fold(w,different,"changed");CHECK(!w.rs_context_envelopes(h.carrier,h.cut,changed,0,0,{},denied,err));zero(denied);CHECK(denied.analysis.compatibility.completed&&!denied.analysis.compatibility.compatible);CHECK(w.drop_rs_fold(changed,err));
    l::object_handle raw{};CHECK(w.load("raw",a,raw,err));const l::rs_fold_handle wrong{raw.slot,raw.generation,raw.owner};
    CHECK(!w.rs_context_envelopes(wrong,h.cut,h.grammar,0,0,{},denied,err));zero(denied);CHECK(!w.rs_context_envelopes(h.carrier,h.cut,wrong,0,0,{},denied,err));zero(denied);CHECK(w.drop_graph(raw,err));
    const auto after=snapshot(w);CHECK(after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
    CHECK(w.rs_context_envelopes(h.carrier,h.cut,h.grammar,0,0,{},full,err));complete(full);
  }CHECK(!memory.current()&&!foreign_memory.current());}
void budgets_and_both_cancellation_sources(const char* a,const char* b){
  for(unsigned v=0;v<5;++v){memory_budget memory{64*mib};ogi::stop_source workspace_stop{},call_stop{};auto options=larch3_test::options(storage_backend::chain,1);
    if(v==0)options.score_bytes=64;if(v==1)options.aggregate_bytes=memory.limit()+4*options.output_bytes+options.score_bytes-1;if(v==2)options.max_active_sites=1;if(v==3)options.cancellation=workspace_stop.get_token();
    {l::workspace w{memory,options};handles h{};if(v==0){h.carrier=load_fold(w,a,"carrier");h.grammar=h.carrier;h.cut=7;}else h=setup(w,a,b);const auto before=snapshot(w);rs_envelope_limits limits{};
      if(v==3)CHECK(workspace_stop.request_stop());if(v==4){CHECK(call_stop.request_stop());limits.cancellation=call_stop.get_token();}error err{};l::resident_rs_context_envelopes_report report{};
      CHECK(!w.rs_context_envelopes(h.carrier,h.cut,h.grammar,0,0,limits,report,err));zero(report);if(v>=3)CHECK(report.cancelled&&report.preparation.cancelled);if(v==1)CHECK(!report.attempted);
      const auto after=snapshot(w);CHECK(after.graph_count==before.graph_count&&after.private_owned_bytes==before.private_owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes&&after.owned_bytes==before.owned_bytes);
    }CHECK(!memory.current());}
}
void authored_incremental_noncontiguous_numbers(const char* a,const char* b,storage_backend storage,uint32_t workers){memory_budget memory{64*mib},parse{16*mib};
  {l::workspace w{memory,larch3_test::options(storage,workers)};setup(w,a,b);l::command_frontend frontend{parse};error err{};const auto text=[](const char* value){return byte_view{reinterpret_cast<const uint8_t*>(value),strlen(value)};};
    CHECK(frontend.begin(text("const cut=1+6;const part=0;const slot=0;rs_context_envelopes(carrier,cut+"),err)&&frontend.refine(workers,err)==l::parse_status::need_input);
    CHECK(frontend.append(text("0,grammar,part+0,slot*1);"),err)&&frontend.refine(workers,err)==l::parse_status::ready);CHECK(frontend.refine(workers,err)==l::parse_status::ready&&w.object_count()==2&&!w.inspection_count());
    FILE* output=tmpfile();CHECK(output);l::dispatch_result result{};CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&w.object_count()==2);CHECK(!fflush(output));const auto bytes=ftell(output);CHECK(bytes>0);
    CHECK(frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&ftell(output)==bytes&&!w.inspection_count());CHECK(!fseek(output,0,SEEK_SET));char content[16384]{};CHECK(fread(content,1,sizeof content-1,output));
    CHECK(strstr(content,"rs_context_envelopes carrier grammar status=complete scope=context_per_class_relaxation domain=selected_root_slot")&&strstr(content," contextual_relaxation=7 ")&&strstr(content," rows_retained=0 "));fclose(output);
  }CHECK(!memory.current()&&!parse.current());}
}
int main(){char a[]="/tmp/ogi-context-envelope-a-XXXXXX",b[]="/tmp/ogi-context-envelope-b-XXXXXX",different[]="/tmp/ogi-context-envelope-other-XXXXXX";char* paths[]{a,b,different};
  for(auto path:paths){const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));}write_fixture(a);write_fixture(b,true);write_fixture(different,false,true);
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};const uint32_t workers[]{1,4};for(auto storage:backends)for(auto count:workers){transient_all_slots(a,b,storage,count);authored_incremental_noncontiguous_numbers(a,b,storage,count);}
  whole_command_work_and_kind_domain_fences(a,b,different);budgets_and_both_cancellation_sources(a,b);for(auto path:paths)CHECK(!unlink(path));
  puts("resident context envelopes: selected typed slot, one whole-command work budget, transient ownership, all16 slots and staged noncontiguous numeric grammar hold");}
