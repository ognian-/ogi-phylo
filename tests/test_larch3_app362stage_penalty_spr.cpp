#include "app362stage_fixture.hpp"
#include "edge_penalty_fixture.hpp"
#include "spr_min_collect_fixture.hpp"
#include "radius_spr_fixture.hpp"
using namespace app362stage;
namespace ep=edge_penalty_test;namespace ct=collect_test;namespace rt=radius_test;
namespace {
const char* save_penalty(files& p) {
  const char* path=p.path("penalty.pb");memory_budget own{32*mib},writer{mib};error e{};
  {graph g{};STAGE_CHECK(ep::emit(g,output(own),e)&&save_native(g,path,writer,e));}
  STAGE_CHECK(!own.current()&&!writer.current());return path;
}
const char* save_spr(files& p) {
  const char* path=p.path("spr.pb");memory_budget own{32*mib},writer{mib};error e{};
  {graph g{};STAGE_CHECK(ct::selected_tree(g,output(own),e)&&save_native(g,path,writer,e));}
  STAGE_CHECK(!own.current()&&!writer.current());return path;
}
struct rows {uint64_t called{},accepted{};l3::resident_edge_penalty_row values[3]{};};
bool refuse_row(void* context,const l3::resident_edge_penalty_row& row,error& e) noexcept {
  auto& state=*static_cast<rows*>(context);++state.called;
  if(state.accepted==3)return fail(e,errc::io,73,"app362stage retained row error");
  state.values[state.accepted++]=row;return true;
}
void penalty_values(const graph& g) {
  STAGE_CHECK(g.finalized&&g.nodes.size()==8&&g.edges.size()==10&&g.mutations.size()==15);
  for(unsigned i=0;i<10;++i)STAGE_CHECK(g.edges[i].weight==float(ep::penalties[0][i]));
  for(uint64_t n=0;n<8;++n) {
    STAGE_CHECK(fitch_test::base(g,n,1)==0&&fitch_test::base(g,n,2)==(n==g.root?0:2)&&fitch_test::base(g,n,3)==0);
  }
}
void penalty_owned(const char* path) {
  memory_budget main{64*mib};error e{};
  {
    l3::workspace w{main,settings()};l3::object_handle source{};STAGE_CHECK(w.load("source",path,source,e));
    const auto* g=w.graph_view(source,e);STAGE_CHECK(g);fitch_test::frozen original{*g};
    const ledger before{main};rows accepted{};auto out=source;l3::resident_edge_penalty_report r{};
    STAGE_CHECK(!w.penalty_graph("published",source,out,{refuse_row,&accepted},r,e));
    STAGE_CHECK(e.code==errc::io&&e.offset==73&&!strcmp(e.message,"app362stage retained row error"));
    STAGE_CHECK(r.attempted&&r.analyzed&&r.published&&!r.completed&&!r.cancelled&&r.projection.complete);
    STAGE_CHECK(r.rows_emitted==3&&accepted.accepted==3&&accepted.called==4&&same_handle(out,r.result));
    STAGE_CHECK(!r.controller.current_bytes&&!r.score.current_bytes&&r.output.current_bytes);
    STAGE_CHECK(r.analysis.global_minimum==4&&r.analysis.zero_penalties==5&&r.analysis.nonzero_penalties==5);
    const auto* owned=w.graph_view(out,e);STAGE_CHECK(owned&&owned->memory!=&main&&r.output.current_bytes==owned->memory->current());
    STAGE_CHECK(r.output.peak_bytes>=r.output.current_bytes&&r.output.allocations==owned->memory->allocation_count());
    STAGE_CHECK(r.output.tracked_copy_bytes==owned->memory->tracked_copy_bytes()&&r.projection.copied_payload_bytes);
    ep::oracle expected{};STAGE_CHECK(expected.initialize(*g,false));
    STAGE_CHECK(ep::same_except_weights(*g,*owned,expected.rows)&&unchanged(original,*g));penalty_values(*owned);semantic_check(*owned);
    for(unsigned i=0;i<3;++i)STAGE_CHECK(accepted.values[i].edge_id==i&&accepted.values[i].source_id==g->edges[i].source_id&&
      accepted.values[i].score.constrained_min==ep::conditioned[0][i]&&accepted.values[i].score.penalty==ep::penalties[0][i]);
    wrappers(main,before,2,1);record("penalty-published-row-error",main,before);
    fitch_test::frozen retained{*owned};STAGE_CHECK(w.drop_graph(source,e));
    STAGE_CHECK(main.current()==pair_charge&&unchanged(retained,*owned));penalty_values(*owned);
    semantic_check(*owned);l3::object_handle lookup{};STAGE_CHECK(w.lookup("published",lookup,e)&&same_handle(lookup,out));
    STAGE_CHECK(w.drop_graph(out,e)&&!w.object_count()&&!main.current());
  }
  STAGE_CHECK(!main.current());
}
void penalty_refusals(const char* path) {
  for(unsigned refusal=0;refusal<3;++refusal) {
    memory_budget main{64*mib};error e{};
    {
      l3::workspace w{main,settings(refusal==2?1:32*mib)};l3::object_handle source{};
      STAGE_CHECK(w.load("source",path,source,e));const auto* g=w.graph_view(source,e);STAGE_CHECK(g);
      fitch_test::frozen original{*g};const auto run=[&]() {
        const ledger before{main};auto out=source;rows consumer{};l3::resident_edge_penalty_report r{};
        STAGE_CHECK(!w.penalty_graph("failed",source,out,{refuse_row,&consumer},r,e));
        STAGE_CHECK(e.code==errc::resource_limit&&e.offset==0&&!strcmp(e.message,"owned-memory budget exceeded"));
        STAGE_CHECK(!r.published&&!r.completed&&!r.rows_emitted&&!consumer.called&&!r.output.current_bytes);
        STAGE_CHECK(!r.controller.current_bytes&&!r.score.current_bytes&&same_handle(out,source)&&unchanged(original,*g));
        STAGE_CHECK(r.output.peak_bytes>=r.output.scratch_peak_bytes);
        if(refusal)STAGE_CHECK(r.output.limit_bytes==(refusal==2?1:32*mib));
        if(refusal==2)STAGE_CHECK(r.projection.attempted&&r.projection.analysis.complete);
        wrappers(main,before,refusal==2?2:refusal,0);record("penalty-refused",main,before);
      };
      if(refusal<2){ballast fill{main,refusal?budget_charge:budget_charge-1};run();}else run();
      STAGE_CHECK(w.object_count()==1&&w.drop_graph(source,e)&&!main.current());
    }
    STAGE_CHECK(!main.current());
  }
}
void checkpoint_owned(const char* path,unsigned workers) {
  memory_budget main{64*mib};error e{};
  {
    l3::workspace w{main,settings(32*mib,workers,storage_backend::cdra)};l3::object_handle source{},result{};
    STAGE_CHECK(w.load("source",path,source,e));const auto* g=w.graph_view(source,e);STAGE_CHECK(g);
    fitch_test::frozen source_before{*g};rt::model oracle{};STAGE_CHECK(oracle.initialize(*g));
    const auto move=oracle.apply(4,9);STAGE_CHECK(move.src==4&&move.dst==9);uint64_t score{},ua{};int32_t assigned[rt::capacity][3]{};
    STAGE_CHECK(oracle.score(score,ua,assigned)&&score==2&&!ua);const ledger before{main};
    l3::resident_spr_checkpoint_report r{};STAGE_CHECK(w.spr_checkpoint("strict",source,{3,28,5,4},result,r,e));
    STAGE_CHECK(r.attempted&&r.scanned&&r.verified&&r.published&&r.improved&&!r.cancelled&&spr_drained(r));
    STAGE_CHECK(r.baseline_score==4&&!r.baseline_ua_score&&r.score==2&&!r.ua_score);
    STAGE_CHECK(r.assignment.score==2&&r.verification.score==2&&r.checkpoint.available&&r.checkpoint.completed_packets==4);
    STAGE_CHECK(r.checkpoint.best.candidate_index==10&&r.checkpoint.best.src==4&&r.checkpoint.best.dst==9&&r.checkpoint.best.lca==3);
    STAGE_CHECK(r.packets.last_begin==15&&r.checkpoint.best.candidate_index<r.packets.last_begin);
    const auto* owned=w.graph_view(result,e);STAGE_CHECK(owned&&rt::exact_output(*g,oracle,*owned)&&unchanged(source_before,*g));
    STAGE_CHECK(owned->nodes.size()==10&&owned->edges.size()==9&&owned->mutations.size()==2);
    STAGE_CHECK(r.output.current_bytes==owned->memory->current()&&r.output.current_bytes&&r.output.allocations);
    STAGE_CHECK(r.output.peak_bytes>=r.output.current_bytes&&r.output.scratch_peak_bytes<=r.output.peak_bytes);
    wrappers(main,before,2,1);record("spr-verified-published",main,before);semantic_check(*owned);
    fitch_test::frozen retained{*owned};STAGE_CHECK(w.drop_graph(source,e));
    STAGE_CHECK(main.current()==pair_charge&&unchanged(retained,*owned));semantic_check(*owned);
    memory_budget verifier{8*mib};
    {tree_fitch check{};fitch_validation_metrics verified{};auto o=output(verifier);
      o.root_boundary={&owned->genome_storage,owned->nodes[owned->root].genome};
      STAGE_CHECK(check.initialize(*owned,o,e)&&check.verify(*owned,o,{},e,&verified));
      STAGE_CHECK(verified.score==2&&!verified.ua_score);}
    STAGE_CHECK(!verifier.current()&&w.drop_graph(result,e)&&!main.current());
  }
  STAGE_CHECK(!main.current());
}
void checkpoint_failures(const char* path) {
  for(unsigned kind=0;kind<5;++kind) {
    memory_budget main{64*mib};error e{};ogi::stop_source stop{};
    auto options=settings(kind==2?1:32*mib,4);options.cancellation=stop.get_token();
    {
      l3::workspace w{main,options};l3::object_handle source{};STAGE_CHECK(w.load("source",path,source,e));
      const auto* g=w.graph_view(source,e);STAGE_CHECK(g);fitch_test::frozen original{*g};
      if(kind==4)STAGE_CHECK(stop.request_stop());
      const auto run=[&]() {
        const ledger before{main};auto out=source;l3::resident_spr_checkpoint_report r{};
        const l3::spr_checkpoint_options operation{3,kind==3?27u:28u,5,4};
        STAGE_CHECK(!w.spr_checkpoint("failed",source,operation,out,r,e));
        STAGE_CHECK(e.code==(kind==4?errc::unsupported:errc::resource_limit));
        STAGE_CHECK(!r.verified&&!r.published&&!r.output.current_bytes&&spr_drained(r)&&same_handle(out,source));
        STAGE_CHECK(w.object_count()==1&&unchanged(original,*g)&&main.current()==before.current);
        if(kind<3) {
          STAGE_CHECK(e.offset==0&&!strcmp(e.message,"owned-memory budget exceeded"));
          STAGE_CHECK(r.scanned&&r.checkpoint.available&&r.checkpoint.best.score==2);
          wrappers(main,before,kind==2?2:kind,0);
        }
        if(kind==3)STAGE_CHECK(!r.checkpoint.available&&r.scan.scan.baseline_scored);
        if(kind==4)STAGE_CHECK(r.cancelled&&!r.checkpoint.available);
        record("spr-refused-or-cancelled",main,before);
      };
      if(kind<2){ballast fill{main,kind?budget_charge:budget_charge-1};run();}else run();
      STAGE_CHECK(w.drop_graph(source,e)&&!main.current());
    }
    STAGE_CHECK(!main.current());
  }
}
}
int main() {
  files p;const char* penalty=save_penalty(p),*spr=save_spr(p);
  penalty_owned(penalty);penalty_refusals(penalty);checkpoint_owned(spr,1);checkpoint_owned(spr,4);checkpoint_failures(spr);
  puts("app362stage retained penalty publication and independently verified strict SPR owners, errors and drain pass");
}
