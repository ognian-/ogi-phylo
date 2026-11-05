// Independent App346 resident original: frozen public workspace/session
// contracts and predecessor test fixtures only; no selected producer bodies.
#include "rs_spr_batch_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace l=larch3;namespace oracle=rs_spr_batch_test;namespace cf=rs_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr const char* shape="(((a,b),c),((d,e),f))";
const char* stage="setup";
uint64_t lifecycle_cases{},namespace_cases{},terminal_drops{},fragmented_cases{};
[[noreturn]] void failed(const char* expression,int line) {
  fprintf(stderr,"resident SPR session:%d %s stage=%s\n",line,expression,stage);abort();
}
#define CHECK(x) do {if(!(x))failed(#x,__LINE__);} while(false)
byte_view text(const char* s) {return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool same(l::rs_spr_session_handle a,l::rs_spr_session_handle b) {
  return a.generation==b.generation&&a.owner==b.owner;
}
bool same(l::rs_fold_handle a,l::rs_fold_handle b) {
  return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;
}
cf::domain data() {
  cf::domain d{};d.sites=4;
  const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},
                            {1,1,1,2,1,2},{3,1,1,1,1,1}};
  for(unsigned c=0;c<4;++c) {
    d.reference[c]=uint8_t(c==3);
    for(unsigned leaf=0;leaf<6;++leaf)d.masks[leaf][c]=columns[c][leaf];
  }
  return d;
}
l::workspace_options options(storage_backend storage=storage_backend::chain,uint32_t workers=1) {
  auto out=larch3_test::options(storage,workers);
  out.tile_sites=1;out.max_node_site_work=1000000000;return out;
}
rs_spr_limits limits(uint64_t batch=1) {
  rs_spr_limits out{};out.reuse_inside=true;out.cut_batch=batch;
  out.tile_classes=1;out.work.max_work=1000000000;return out;
}
l::workspace_snapshot snapshot(l::workspace& w) {
  l::workspace_snapshot out{};error err{};CHECK(w.list_objects(out,err));return out;
}
void empty(l::workspace& w) {
  const auto s=snapshot(w);
  CHECK(!w.object_count()&&!s.graph_count&&!s.fold_count&&!s.has_run&&!s.has_merger&&
        !s.has_part_bank&&!s.private_owned_bytes&&!s.private_reserved_bytes&&
        !s.run_owned_bytes&&!s.run_reserved_bytes);
}
struct loaded {l::object_handle raw{};l::rs_fold_handle carrier{};};
loaded load(l::workspace& w,const char* path,bool keep_raw=false) {
  loaded out{};l::resident_rs_fold_report report{};error err{};
  CHECK(w.load("raw",path,out.raw,err)&&
        w.create_rs_fold("carrier",out.raw,rs_normalization::input_order_left_comb,{},
                         out.carrier,report,err));
  if(!keep_raw)CHECK(w.drop_graph(out.raw,err));return out;
}
l::resident_rs_spr_session_report inspect(l::workspace& w,l::rs_spr_session_handle h) {
  l::resident_rs_spr_session_report out{};error err{};
  CHECK(w.inspect_rs_spr_session(h,out,err)&&same(out.session,h)&&!out.published);return out;
}
void progress_same(const l::resident_rs_spr_session_report& a,
                   const l::resident_rs_spr_session_report& b) {
  const auto& x=a.progress;const auto& y=b.progress;
  CHECK(same(a.session,b.session)&&same(a.source,b.source)&&a.source_current==b.source_current&&
        x.phase==y.phase&&x.stop==y.stop&&x.next_source==y.next_source&&
        x.advances==y.advances&&x.completed_batches==y.completed_batches&&
        x.neighborhood_complete==y.neighborhood_complete&&x.retained==y.retained&&
        x.retained_is_seed==y.retained_is_seed&&x.retained_score==y.retained_score&&
        x.retained_ua_score==y.retained_ua_score&&x.sweep.work==y.sweep.work&&
        x.sweep.search_work==y.sweep.search_work&&x.sweep.seed_work==y.sweep.seed_work&&
        x.sweep.prepare_work==y.sweep.prepare_work&&x.sweep.reuse_work==y.sweep.reuse_work&&
        x.sweep.cuts_completed==y.sweep.cuts_completed&&
        x.sweep.moves_scored==y.sweep.moves_scored&&
        a.query.current_bytes==b.query.current_bytes&&
        a.query.allocations==b.query.allocations&&a.reserved_bytes==b.reserved_bytes);
}
void verify(l::workspace& w,l::rs_fold_handle h,const oracle::optimum& truth,
            const cf::domain& d,bool seed=false,bool fresh_native_query=false) {
  error err{};const auto* fold=w.rs_fold_view(h,err);CHECK(fold);
  const auto expected=seed?oracle::authored_tree(shape):truth.tree;
  oracle::same_topology(*fold,expected);
  CHECK(fold->observations().site_count()==d.sites&&fold->observations().leaf_count()==6&&
        fold->observations().class_count()==3);
  for(unsigned leaf=0;leaf<6;++leaf)for(uint64_t site=0;site<d.sites;++site) {
    uint8_t mask{};CHECK(fold->mask(leaf,site+1,mask,err)&&mask==d.masks[leaf][site]);
  }
  const auto exhaustive=oracle::full_assignments(expected,d);
  const auto total=seed?truth.baseline:truth.score,ua=seed?truth.baseline_ua:truth.ua;
  CHECK(exhaustive.total==total&&exhaustive.ua==ua);
  if(fresh_native_query) {
    // A cancelled workspace keeps its stop token. Verify the still-owned
    // artifact under an independent uncancelled native query budget.
    memory_budget query{8*mib};rs_score_metrics scored{};
    CHECK(fold->score({},scored,err,&query)&&scored.completed&&scored.score==total&&
          scored.ua_score==ua&&!query.current());
  } else {
    l::resident_rs_score_report scored{};
    CHECK(w.rs_score(h,{},scored,err)&&scored.completed&&scored.scoring.score==total&&
          scored.scoring.ua_score==ua&&!scored.score.current_bytes);
  }
}
void write_fixture(const char* path,bool science=false) {
  memory_budget memory{32*mib};graph g{};error err{};
  CHECK(science?larch3_test::fixture(g,{.memory=&memory},err):
                cf::fixture(g,{.memory=&memory},err,shape,data()));
  CHECK(save_native(g,path,memory,err));
}

void owned_lifecycle(const char* path,const char* checkpoint,storage_backend storage,uint32_t workers) {
  stage="owner pins, source slot ABA, operation-local publication and stale handles";
  const auto d=data();const auto truth=oracle::independent(oracle::authored_tree(shape),d);
  memory_budget memory{64*mib},foreign_memory{64*mib};
  {l::workspace w{memory,options(storage,workers)},foreign{foreign_memory,options()};
    error err{};const auto source=load(w,path,true);l::rs_spr_session_handle h{};
    l::resident_rs_spr_session_report begun{};
    CHECK(w.begin_rs_spr_session("search",source.carrier,limits(),h,begun,err)&&
          same(h,begun.session)&&begun.source_current&&!begun.published&&
          begun.progress.phase==rs_spr_session_phase::paused&&begun.progress.sweep.seed_verified&&
          begun.progress.sweep.seed_score==truth.baseline&&begun.progress.sweep.seed_ua_score==truth.baseline_ua);
    l::rs_spr_session_handle found{};
    CHECK(w.lookup_rs_spr_session("search",found,err)&&same(found,h));
    const auto initial=inspect(w,h);l::resident_rs_spr_session_report zero{};
    CHECK(w.advance_rs_spr_session(h,0,zero,err)&&!zero.published);progress_same(initial,zero);
    const auto external_before=snapshot(foreign);
    l::resident_rs_spr_session_report rejected{};l::rs_fold_handle held{91,73,nullptr};
    const auto held_before=held;
    CHECK(!foreign.inspect_rs_spr_session(h,rejected,err)&&
          !foreign.advance_rs_spr_session(h,1,rejected,err)&&
          !foreign.finish_rs_spr_session("no",h,held,rejected,err)&&same(held,held_before)&&
          !foreign.drop_rs_spr_session(h,err));
    const auto external_after=snapshot(foreign);
    CHECK(external_before.owned_bytes==external_after.owned_bytes&&
          external_before.reserved_bytes==external_after.reserved_bytes);
    progress_same(initial,inspect(w,h));
    CHECK(w.drop_rs_fold(source.carrier,err));
    // Slot0 remains occupied by raw, so replacement must reuse the source slot
    // with a different generation and kind, not silently rebind the session.
    l::object_handle replacement{};CHECK(w.load("replacement",path,replacement,err)&&
        replacement.slot==source.carrier.slot&&replacement.generation!=source.carrier.generation&&
        !w.rs_fold_view(source.carrier,err)&&w.graph_view(replacement,err));
    CHECK(w.drop_graph(source.raw,err));
    const auto retired=inspect(w,h);
    CHECK(!retired.source_current&&same(retired.source,source.carrier)&&retired.query.current_bytes&&
          snapshot(w).private_owned_bytes);
    const char* conflicting[]{"replacement","search"};
    for(const auto* name:conflicting) {
      const auto before=inspect(w,h);held=held_before;
      CHECK(!w.finish_rs_spr_session(name,h,held,rejected,err)&&same(held,held_before)&&!rejected.published);
      progress_same(before,inspect(w,h));
    }
    l::resident_rs_spr_session_report step{};
    CHECK(w.advance_rs_spr_session(h,1,step,err)&&step.progress.phase==rs_spr_session_phase::paused&&
          step.progress.completed_batches==1&&!step.source_current&&!step.published);
    CHECK(w.advance_rs_spr_session(h,none,step,err)&&
          step.progress.phase==rs_spr_session_phase::scanned&&step.progress.neighborhood_complete&&
          !step.progress.retained&&!step.progress.sweep.verified&&!step.published);
    const auto scanned=inspect(w,h);
    CHECK(w.advance_rs_spr_session(h,none,zero,err));progress_same(scanned,zero);
    l::rs_fold_handle winner{};l::resident_rs_spr_session_report finished{};
    CHECK(w.finish_rs_spr_session("winner",h,winner,finished,err)&&finished.published&&
          same(winner,finished.result)&&same(finished.session,h)&&
          finished.progress.phase==rs_spr_session_phase::finished&&finished.progress.retained&&
          finished.progress.retained_score==truth.score&&finished.progress.retained_ua_score==truth.ua);
    const auto observed=inspect(w,h);CHECK(!observed.published&&observed.progress.retained);
    CHECK(w.advance_rs_spr_session(h,0,zero,err));progress_same(observed,zero);
    CHECK(!w.advance_rs_spr_session(h,1,rejected,err));progress_same(observed,inspect(w,h));
    l::rs_spr_session_handle denied{999,nullptr};const auto denied_before=denied;
    CHECK(!w.begin_rs_spr_session("second",winner,limits(),denied,rejected,err)&&same(denied,denied_before));
    CHECK(w.drop_rs_spr_session(h,err)&&!w.lookup_rs_spr_session("search",found,err)&&
          !w.inspect_rs_spr_session(h,rejected,err)&&!w.drop_rs_spr_session(h,err));
    verify(w,winner,truth,d);CHECK(w.drop_graph(replacement,err));
    l::resident_rs_checkpoint_report saved{};
    CHECK(w.rs_checkpoint(winner,checkpoint,{},saved,err)&&saved.completed&&
          saved.checkpoint.verified&&saved.checkpoint.published&&
          saved.checkpoint.source_score.score==truth.score&&
          saved.checkpoint.reload_score.score==truth.score);
    CHECK(!unlink(checkpoint));
    l::rs_spr_session_handle fresh{};
    CHECK(w.begin_rs_spr_session("search",winner,limits(),fresh,begun,err)&&fresh.generation!=h.generation);
    CHECK(!w.advance_rs_spr_session(h,1,rejected,err)&&w.drop_rs_spr_session(fresh,err));
    verify(w,winner,truth,d);CHECK(w.drop_rs_fold(winner,err));empty(w);++lifecycle_cases;
  }CHECK(!memory.current()&&!foreign_memory.current());
}

enum class named_kind {graph,fold,run,merger,bank};
struct named_owner {
  l::object_handle graph{};l::rs_fold_handle fold{};l::run_handle run{};
  l::merger_handle merger{};l::rs_part_bank_handle bank{};
};
bool create_named(l::workspace& w,named_kind kind,const char* name,const char* path,
                  loaded source,l::object_handle tree,named_owner& out,error& err) {
  switch(kind) {
    case named_kind::graph:return w.load(name,path,out.graph,err);
    case named_kind::fold: {
      l::resident_rs_fold_report r{};
      return w.create_rs_fold(name,source.raw,rs_normalization::input_order_left_comb,{},out.fold,r,err);
    }
    case named_kind::run: {
      const uint64_t roots[]{1};return w.begin_run(name,tree,roots,1,1,1,2718,out.run,err);
    }
    case named_kind::merger: {
      l::resident_merger_begin_report r{};return w.begin_merger(name,tree,out.merger,r,err);
    }
    case named_kind::bank: {
      l::resident_rs_part_bank_report r{};
      l::rs_part_anchor_selector anchor{text("a-full-context-leaf"),3};
      return w.begin_rs_part_bank(name,source.carrier,anchor,{},out.bank,r,err);
    }
  }
  return false;
}
void remove_named(l::workspace& w,named_kind kind,named_owner owner) {
  error err{};
  switch(kind) {
    case named_kind::graph:CHECK(w.drop_graph(owner.graph,err));break;
    case named_kind::fold:CHECK(w.drop_rs_fold(owner.fold,err));break;
    case named_kind::run:CHECK(w.retire_run(owner.run,err));break;
    case named_kind::merger: {
      l::resident_merger_retire_report r{};CHECK(w.retire_merger(owner.merger,r,err));break;
    }
    case named_kind::bank:CHECK(w.retire_rs_part_bank(owner.bank,err));break;
  }
}
void shared_namespace(const char* path,const char* science) {
  stage="shared namespace: every owner kind in both creation orders";
  constexpr named_kind kinds[]{named_kind::graph,named_kind::fold,named_kind::run,
                               named_kind::merger,named_kind::bank};
  for(auto kind:kinds)for(unsigned order=0;order<2;++order) {
    memory_budget memory{64*mib};
    {l::workspace w{memory,options()};error err{};const auto source=load(w,path,true);
      l::object_handle loaded_science{},tree{};
      CHECK(w.load("science",science,loaded_science,err)&&
            w.sample("tree",loaded_science,1979,12,tree,err)&&w.drop_graph(loaded_science,err));
      named_owner named{};l::rs_spr_session_handle session{};l::resident_rs_spr_session_report report{};
      if(order==0) {
        const auto created=create_named(w,kind,"shared",path,source,tree,named,err);
        if(!created)fprintf(stderr,"SPR namespace initial create kind=%u order=%u err=%u offset=%llu message=%s\n",
            unsigned(kind),order,unsigned(err.code),static_cast<unsigned long long>(err.offset),
            err.message?err.message:"");
        CHECK(created);
        const auto before=snapshot(w);l::rs_spr_session_handle held{991,nullptr};const auto old=held;
        CHECK(!w.begin_rs_spr_session("shared",source.carrier,limits(),held,report,err)&&same(held,old));
        const auto after=snapshot(w);
        CHECK(after.owned_bytes==before.owned_bytes&&after.reserved_bytes==before.reserved_bytes);
        remove_named(w,kind,named);
        CHECK(w.begin_rs_spr_session("shared",source.carrier,limits(),session,report,err)&&
              w.drop_rs_spr_session(session,err));
      } else {
        CHECK(w.begin_rs_spr_session("shared",source.carrier,limits(),session,report,err));
        const auto before=inspect(w,session);
        CHECK(!create_named(w,kind,"shared",path,source,tree,named,err));
        progress_same(before,inspect(w,session));
        CHECK(w.drop_rs_spr_session(session,err));
        const auto created=create_named(w,kind,"shared",path,source,tree,named,err);
        if(!created)fprintf(stderr,"SPR namespace after-drop create kind=%u order=%u err=%u offset=%llu message=%s\n",
            unsigned(kind),order,unsigned(err.code),static_cast<unsigned long long>(err.offset),
            err.message?err.message:"");
        CHECK(created);
        remove_named(w,kind,named);
      }
      w.clear();empty(w);++namespace_cases;
    }CHECK(!memory.current());
  }
}
void independent_slot_capacity(const char* path) {
  stage="standalone session with all16 graph/fold slots occupied";
  memory_budget memory{64*mib};
  {l::workspace w{memory,options()};error err{};const auto source=load(w,path,true);
    l::rs_fold_handle aliases[14]{};l::resident_rs_share_report shared{};
    for(unsigned i=0;i<14;++i) {
      char name[32]{};snprintf(name,sizeof name,"alias_%u",i);
      CHECK(w.share_rs_fold(name,source.carrier,aliases[i],shared,err));
    }
    CHECK(w.object_count()==16);l::rs_spr_session_handle h{};
    l::resident_rs_spr_session_report report{};
    CHECK(w.begin_rs_spr_session("search",source.carrier,limits(),h,report,err)&&w.object_count()==16);
    const auto before=inspect(w,h);l::rs_fold_handle held{993,43,nullptr},old=held;
    CHECK(!w.finish_rs_spr_session("winner",h,held,report,err)&&same(held,old)&&!report.published);
    progress_same(before,inspect(w,h));
    CHECK(w.drop_rs_fold(aliases[0],err)&&w.advance_rs_spr_session(h,none,report,err));
    l::rs_fold_handle result{};
    CHECK(w.finish_rs_spr_session("winner",h,result,report,err)&&report.published&&w.object_count()==16&&
          w.drop_rs_spr_session(h,err));
    const auto d=data();const auto truth=oracle::independent(oracle::authored_tree(shape),d);
    verify(w,result,truth,d);w.clear();empty(w);
    CHECK(!w.inspect_rs_spr_session(h,report,err)&&!w.rs_fold_view(result,err));
  }CHECK(!memory.current());
}
void resource_and_cancellation(const char* path) {
  stage="workspace admission failures, cancellation and all retirement phases";
  const auto d=data();const auto truth=oracle::independent(oracle::authored_tree(shape),d);
  for(unsigned mode=0;mode<3;++mode) {
    memory_budget memory{64*mib};auto o=options();
    if(mode==0)o.score_bytes=1;
    if(mode==1)o.aggregate_bytes=memory.limit()+o.output_bytes+o.score_bytes-1;
    {l::workspace w{memory,o};error err{};const auto source=load(w,path);
      const auto before=snapshot(w);l::rs_spr_session_handle held{991,nullptr},old=held;
      l::resident_rs_spr_session_report report{};auto bounded=limits();if(mode==2)bounded.work.max_work=0;
      CHECK(!w.begin_rs_spr_session("denied",source.carrier,bounded,held,report,err)&&same(held,old));
      l::rs_spr_session_handle missing{};CHECK(!w.lookup_rs_spr_session("denied",missing,err));
      const auto after=snapshot(w);
      CHECK(after.owned_bytes==before.owned_bytes&&after.private_reserved_bytes==before.private_reserved_bytes);
      CHECK(w.drop_rs_fold(source.carrier,err));empty(w);
    }CHECK(!memory.current());
  }
  for(unsigned mode=0;mode<5;++mode) {
    memory_budget memory{64*mib};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
    {l::workspace w{memory,o};error err{};const auto source=load(w,path);
      l::rs_spr_session_handle h{};l::resident_rs_spr_session_report report{};
      CHECK(w.begin_rs_spr_session("search",source.carrier,limits(),h,report,err));
      if(mode==1)CHECK(w.advance_rs_spr_session(h,1,report,err));
      if(mode==2||mode==3)CHECK(w.advance_rs_spr_session(h,none,report,err));
      l::rs_fold_handle result{};
      if(mode==3)CHECK(w.finish_rs_spr_session("winner",h,result,report,err)&&report.published);
      if(mode==4) {
        CHECK(stop.request_stop());const auto before=inspect(w,h);l::resident_rs_spr_session_report zero{};
        CHECK(w.advance_rs_spr_session(h,0,zero,err));progress_same(before,zero);
        CHECK(w.advance_rs_spr_session(h,1,report,err)&&
              report.progress.phase==rs_spr_session_phase::stopped&&
              report.progress.stop==rs_spr_session_stop::cancelled);
        CHECK(w.finish_rs_spr_session("winner",h,result,report,err)&&report.published&&
              report.progress.retained_is_seed);
      }
      const auto before=snapshot(w);const auto live_query=inspect(w,h).query.current_bytes;
      CHECK(w.drop_rs_spr_session(h,err));const auto after=snapshot(w);
      CHECK(before.reserved_bytes>=after.reserved_bytes);
      if(live_query)CHECK(before.owned_bytes>after.owned_bytes);
      if(mode>=3) {verify(w,result,truth,d,mode==4,mode==4);CHECK(w.drop_rs_fold(result,err));}
      CHECK(w.drop_rs_fold(source.carrier,err));empty(w);++terminal_drops;
    }CHECK(!memory.current());
  }
}

uint64_t occurrences(FILE* f,const char* prefix) {
  CHECK(!fflush(f)&&!fseek(f,0,SEEK_SET));char line[8192]{};uint64_t n{};
  while(fgets(line,sizeof line,f))n+=!strncmp(line,prefix,strlen(prefix));
  CHECK(!ferror(f));return n;
}
void fragmented_dispatch(const char* path,storage_backend storage,uint32_t workers) {
  stage="fragmented authored submission dispatches each lifecycle operation once";
  memory_budget memory{64*mib},arena{16*mib};
  {l::workspace w{memory,options(storage,workers)};error err{};const auto source=load(w,path);
    l::command_frontend frontend{arena};FILE* output=tmpfile();CHECK(output);l::dispatch_result dispatched{};
    CHECK(frontend.begin(text("rs_spr_begin(search,"),err)&&frontend.refine(workers,err)==l::parse_status::need_input);
    CHECK(frontend.append(text("carrier,1+0);rs_spr_advance(search,"),err)&&
          frontend.refine(workers,err)==l::parse_status::need_input);
    CHECK(!frontend.dispatch(w,output,dispatched,err)&&!dispatched.committed_commands);
    l::rs_spr_session_handle absent{};CHECK(!w.lookup_rs_spr_session("search",absent,err));
    const auto appended=frontend.append(text("1);rs_spr_status(search);"),err);
    if(!appended)fprintf(stderr,"SPR session fragment append parse_status=not_called workers=%u storage=%u err=%u offset=%llu committed=%llu message=%s\n",
        workers,unsigned(storage),unsigned(err.code),static_cast<unsigned long long>(err.offset),
        static_cast<unsigned long long>(dispatched.committed_commands),err.message?err.message:"");
    CHECK(appended);
    const auto parsed=frontend.refine(workers,err);
    if(parsed!=l::parse_status::ready)fprintf(stderr,"SPR session fragment refine parse_status=%u expected=%u workers=%u storage=%u err=%u offset=%llu committed=%llu message=%s\n",
        unsigned(parsed),unsigned(l::parse_status::ready),workers,unsigned(storage),unsigned(err.code),
        static_cast<unsigned long long>(err.offset),static_cast<unsigned long long>(dispatched.committed_commands),
        err.message?err.message:"");
    CHECK(parsed==l::parse_status::ready);
    const auto dispatched_ok=frontend.dispatch(w,output,dispatched,err);
    if(!dispatched_ok)fprintf(stderr,"SPR session fragment dispatch parse_status=%u workers=%u storage=%u err=%u offset=%llu committed=%llu message=%s\n",
        unsigned(parsed),workers,unsigned(storage),unsigned(err.code),static_cast<unsigned long long>(err.offset),
        static_cast<unsigned long long>(dispatched.committed_commands),err.message?err.message:"");
    CHECK(dispatched_ok);
    if(dispatched.committed_commands!=3)fprintf(stderr,"SPR session fragment count parse_status=%u workers=%u storage=%u err=%u offset=%llu committed=%llu expected=3 message=%s\n",
        unsigned(parsed),workers,unsigned(storage),unsigned(err.code),static_cast<unsigned long long>(err.offset),
        static_cast<unsigned long long>(dispatched.committed_commands),err.message?err.message:"");
    CHECK(dispatched.committed_commands==3);
    l::rs_spr_session_handle h{};CHECK(w.lookup_rs_spr_session("search",h,err));
    const auto first=inspect(w,h);CHECK(first.progress.completed_batches==1);
    CHECK(!fflush(output));const auto first_bytes=ftell(output);CHECK(first_bytes>0);
    CHECK(frontend.refine(workers,err)==l::parse_status::ready&&
          frontend.dispatch(w,output,dispatched,err)&&dispatched.committed_commands==3&&
          !fflush(output)&&ftell(output)==first_bytes);progress_same(first,inspect(w,h));
    CHECK(frontend.begin(text("rs_spr_advance(search,0);rs_spr_advance(search,1000);"
                             "rs_spr_status(search);rs_spr_finish(winner,search);rs_spr_status(search);"),err)&&
          frontend.refine(workers,err)==l::parse_status::ready&&
          frontend.dispatch(w,output,dispatched,err)&&dispatched.committed_commands==5);
    const auto done=inspect(w,h);CHECK(done.progress.phase==rs_spr_session_phase::finished&&!done.published);
    CHECK(!fflush(output));const auto done_bytes=ftell(output);
    CHECK(frontend.dispatch(w,output,dispatched,err)&&dispatched.committed_commands==5&&
          !fflush(output)&&ftell(output)==done_bytes);progress_same(done,inspect(w,h));
    l::rs_fold_handle result{};CHECK(w.lookup_rs_fold("winner",result,err));
    const auto d=data();const auto truth=oracle::independent(oracle::authored_tree(shape),d);
    verify(w,result,truth,d);
    CHECK(occurrences(output,"rs_spr_begin ")==1&&occurrences(output,"rs_spr_advance ")==3&&
          occurrences(output,"rs_spr_status ")==3&&occurrences(output,"rs_spr_finish ")==1);
    CHECK(frontend.begin(text("rs_spr_drop(search);rs_score(winner);rs_drop(winner);"),err)&&
          frontend.refine(workers,err)==l::parse_status::ready&&
          frontend.dispatch(w,output,dispatched,err)&&dispatched.committed_commands==3);
    CHECK(w.drop_rs_fold(source.carrier,err));empty(w);CHECK(!fclose(output));++fragmented_cases;
  }CHECK(!memory.current()&&!arena.current());
}
}
int main() {
  char path[]="/tmp/ogi-resident-spr-session-XXXXXX",science[]="/tmp/ogi-session-science-XXXXXX";
  char checkpoint[]="/tmp/ogi-session-resident-checkpoint-XXXXXX";
  char* paths[]{path,science,checkpoint};
  for(auto* p:paths) {const auto fd=mkstemp(p);CHECK(fd>=0&&!close(fd)&&!unlink(p));}
  write_fixture(path);write_fixture(science,true);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  constexpr uint32_t workers[]{1,4};
  for(auto backing:backends)for(auto count:workers) {
    owned_lifecycle(path,checkpoint,backing,count);fragmented_dispatch(path,backing,count);
  }
  shared_namespace(path,science);independent_slot_capacity(path);resource_and_cancellation(path);
  CHECK(!unlink(path)&&!unlink(science)&&access(checkpoint,F_OK));
  printf("resident SPR session lifecycles=%llu namespace_orders=%llu terminal_drops=%llu fragmented=%llu\n",
      static_cast<unsigned long long>(lifecycle_cases),static_cast<unsigned long long>(namespace_cases),
      static_cast<unsigned long long>(terminal_drops),static_cast<unsigned long long>(fragmented_cases));
}
