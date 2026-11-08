#include "app362stage_fixture.hpp"
#include "diverse_sampling_fixture.hpp"
using namespace app362stage;
namespace dt=diverse_test;
namespace {
const char* save_source(files& p,unsigned leaf_mask=0) {
  const char* path=p.path(leaf_mask?"active.pb":"diverse.pb");memory_budget own{32*mib},writer{mib};error e{};
  {graph g{};STAGE_CHECK(dt::emit(dt::fixture(leaf_mask),g,output(own),e)&&save_native(g,path,writer,e));}
  STAGE_CHECK(!own.current()&&!writer.current());return path;
}
void no_outputs(const l3::resident_diverse_sample_report& r) {
  STAGE_CHECK(!r.published&&!r.completed&&diverse_drained(r));
  for(const auto& j:r.jobs)STAGE_CHECK(!j.output.current_bytes&&j.output.peak_bytes>=j.output.scratch_peak_bytes);
}
void selected_and_unselected(const char* path,unsigned workers) {
  memory_budget main{64*mib};error e{};
  {
    l3::workspace w{main,settings(32*mib,workers,storage_backend::cdra)};
    l3::object_handle source{};STAGE_CHECK(w.load("source",path,source,e));
    const auto* g=w.graph_view(source,e);STAGE_CHECK(g);fitch_test::frozen original{*g};const ledger before{main};
    l3::object_handle out[4]{source,source,source,source};l3::resident_diverse_sample_report r{};
    // The four physical draws at19..22 are families4,5,5,0. Families5 and0
    // have the same topology, so only two of four prepared slots can publish.
    STAGE_CHECK(w.sample_diverse_trees("chosen",source,1979,19,4,4,4,out,r,e));
    STAGE_CHECK(r.attempted&&r.completed&&!r.cancelled&&r.count==4&&r.published==2&&diverse_drained(r));
    const auto& x=r.extraction;
    STAGE_CHECK(x.sampled==4&&x.unique_topologies==2&&x.duplicates==2&&x.retained==2&&x.selected==2);
    STAGE_CHECK(x.completed_outputs==2&&x.shortfall==2&&x.fitch_evaluations==2&&x.fitch_completed==2&&x.regenerations==2);
    STAGE_CHECK(x.preparation.minimum_mutations==9&&!x.cutoff_score&&x.controller.peak_bytes&&x.working.peak_bytes&&x.score.peak_bytes);
    STAGE_CHECK(r.jobs[0].logical_id==19&&r.jobs[0].pool_index==0&&r.jobs[1].logical_id==20&&r.jobs[1].pool_index==1);
    const graph* graphs[2]{};
    for(unsigned i=0;i<2;++i) {
      const auto& job=r.jobs[i];graphs[i]=w.graph_view(out[i],e);STAGE_CHECK(graphs[i]);
      STAGE_CHECK(job.complete&&!job.fitch_score&&job.total_rf==4&&job.minimum_rf_to_selected==(i?4u:0u)&&job.sum_rf_to_selected==(i?4u:0u));
      STAGE_CHECK(job.output.current_bytes==graphs[i]->memory->current()&&job.output.current_bytes&&job.output.allocations);
      STAGE_CHECK(job.reassignment.score==0&&job.validation.score==0&&job.output.peak_bytes>=job.output.current_bytes);
      STAGE_CHECK(dt::content(*graphs[i],dt::fixture(),i?5:4));semantic_check(*graphs[i]);
    }
    for(unsigned i=2;i<4;++i)STAGE_CHECK(!r.jobs[i].complete&&!r.jobs[i].output.current_bytes&&same_handle(out[i],source));
    STAGE_CHECK(graphs[0]->memory!=graphs[1]->memory&&graphs[0]->memory!=&main&&unchanged(original,*g));
    // All FOUR private pairs were acquired; exactly TWO remain after the
    // unselected graphs and budgets retire. There is no owner/control block.
    wrappers(main,before,8,2);record("diverse-four-prepared-two-published",main,before);
    STAGE_CHECK(w.object_count()==3);l3::object_handle absent{};
    STAGE_CHECK(!w.lookup("chosen_2",absent,e));STAGE_CHECK(w.drop_graph(source,e));
    STAGE_CHECK(main.current()==2*pair_charge);
    for(unsigned i=0;i<2;++i) {
      STAGE_CHECK(dt::content(*graphs[i],dt::fixture(),i?5:4));semantic_check(*graphs[i]);
      STAGE_CHECK(w.drop_graph(out[i],e));
      STAGE_CHECK(main.current()==(1-i)*pair_charge);
    }
    STAGE_CHECK(!w.object_count()&&!main.current());
  }
  STAGE_CHECK(!main.current());
}
void partial_creation(const char* path) {
  // Exercise first/second request refusal in every ascending slot, including
  // complete earlier pairs and a sole constructed budget in the failing slot.
  for(unsigned slot=0;slot<4;++slot)for(unsigned second=0;second<2;++second) {
    memory_budget main{64*mib};error e{};
    {
      l3::workspace w{main,settings(32*mib,4)};l3::object_handle source{};
      STAGE_CHECK(w.load("source",path,source,e));const auto* g=w.graph_view(source,e);STAGE_CHECK(g);
      fitch_test::frozen original{*g};
      {
        ballast fill{main,slot*pair_charge+(second?budget_charge:budget_charge-1)};const ledger before{main};
        l3::object_handle out[4]{source,source,source,source};l3::resident_diverse_sample_report r{};
        STAGE_CHECK(!w.sample_diverse_trees("denied",source,1979,19,4,4,4,out,r,e));
        STAGE_CHECK(e.code==errc::resource_limit&&e.offset==0&&!strcmp(e.message,"owned-memory budget exceeded"));
        no_outputs(r);STAGE_CHECK(!r.extraction.sampled&&!r.extraction.completed_outputs);
        for(auto h:out)STAGE_CHECK(same_handle(h,source));
        STAGE_CHECK(w.object_count()==1&&unchanged(original,*g));
        wrappers(main,before,2*slot+second,0);record("diverse-partial-four-slot-refusal",main,before);
      }
      STAGE_CHECK(w.drop_graph(source,e)&&!main.current());
    }
    STAGE_CHECK(!main.current());
  }
}
void private_algorithm_and_cancel(const char* path,const char* active_path) {
  for(unsigned kind=0;kind<3;++kind) {
    memory_budget main{64*mib};error e{};ogi::stop_source stop{};
    auto o=settings(kind==0?1:32*mib,4);o.cancellation=stop.get_token();
    if(kind==1)o.max_node_site_work=1;
    {
      l3::workspace w{main,o};l3::object_handle source{};STAGE_CHECK(w.load("source",kind==1?active_path:path,source,e));
      const auto* g=w.graph_view(source,e);STAGE_CHECK(g);fitch_test::frozen original{*g};
      if(kind==2)STAGE_CHECK(stop.request_stop());const ledger before{main};
      l3::object_handle out[4]{source,source,source,source};l3::resident_diverse_sample_report r{};
      STAGE_CHECK(!w.sample_diverse_trees("failed",source,1979,19,4,4,4,out,r,e));
      STAGE_CHECK(e.code==(kind==2?errc::unsupported:errc::resource_limit));no_outputs(r);
      STAGE_CHECK(w.object_count()==1&&unchanged(original,*g)&&main.current()==before.current);
      for(auto h:out)STAGE_CHECK(same_handle(h,source));
      if(kind==0) {
        STAGE_CHECK(r.extraction.selected==2&&!r.extraction.completed_outputs&&r.extraction.regenerations==1);
        wrappers(main,before,8,0);
      }
      if(kind==1)STAGE_CHECK(r.extraction.attempted&&!r.extraction.completed&&!r.extraction.completed_outputs);
      if(kind==2)STAGE_CHECK(r.cancelled||r.extraction.cancelled);
      record("diverse-private-algorithm-cancel",main,before);
      STAGE_CHECK(w.drop_graph(source,e)&&!main.current());
    }
    STAGE_CHECK(!main.current());
  }
}
}
int main() {
  files p;const char* path=save_source(p),*active=save_source(p,3);selected_and_unselected(path,1);selected_and_unselected(path,4);
  partial_creation(path);private_algorithm_and_cancel(path,active);
  puts("app362stage four-slot diverse selected/unselected ownership, partial creation, algorithm/cancel and drain pass");
}
