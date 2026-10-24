#include "retained_subdag_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace sd=subdag_test;namespace sf=subdags_test;namespace rt=retained_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using report_type=larch3::resident_merger_trimmed_publish_report;
constexpr larch3::object_handle sentinel{99,777,nullptr};
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"trimmed publication guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
struct frozen_owner{using value_type=fitch_test::frozen;alignas(value_type) unsigned char bytes[sizeof(value_type)]{};value_type* value{};
  ~frozen_owner(){if(value)value->~value_type();}void capture(const graph& g){value=::new(bytes)value_type{g};}};
bool same_native(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.retained.intent_count==b.retained.intent_count&&a.retained.matched_intents==b.retained.matched_intents&&
  a.retained.reconciled_prefix_nodes==b.retained.reconciled_prefix_nodes&&a.retained.dirty==b.retained.dirty&&
  !memcmp(&a.merger,&b.merger,sizeof a.merger)&&a.problem==b.problem&&a.problem_offset==b.problem_offset;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.max_nodes=128;o.max_edges=512;
  o.aggregate_bytes=512*mib;o.merge_bytes=o.output_bytes=32*mib;o.controller_bytes=o.score_bytes=16*mib;return o;}
struct inputs{larch3::object_handle base{},a{},b{};larch3::merger_handle merger{};};
bool setup(larch3::workspace& w,const char* const* paths,inputs& h,error& e,bool donors=false){larch3::resident_merger_begin_report r{};
  return w.load("base",paths[0],h.base,e)&&(!donors||(w.load("a",paths[1],h.a,e)&&w.load("b",paths[2],h.b,e)))&&w.begin_merger("builder",h.base,h.merger,r,e);}
uint64_t selected(larch3::workspace& w,larch3::object_handle h,bool first,error& e){const auto* g=w.graph_view(h,e);if(!g)return sd::none;
  for(uint64_t i=0;i<g->edges.size();++i){const auto n=g->edges[i].child;
    if(first?fitch_test::base(*g,n,1)==0&&fitch_test::base(*g,n,2)==0&&fitch_test::base(*g,n,3)==3:
      fitch_test::base(*g,n,1)==0&&fitch_test::base(*g,n,2)==1&&fitch_test::base(*g,n,3)==0)return i;}return sd::none;}
sd::model trimmed_base(){const auto original=sd::base();sd::model m{};m.nodes=10;const auto map=[](uint64_t n){return n>1?n-1:n;};
  for(uint64_t n=0;n<original.nodes;++n)if(n!=1){m.name[map(n)]=original.name[n];for(unsigned p=0;p<3;++p)m.state[map(n)][p]=original.state[n][p];}
  for(uint64_t i=0;i<original.edges;++i){const auto& a=original.arcs[i];if(a.parent!=1&&a.child!=1)sd::add(m,map(a.parent),map(a.child),a.clade,a.weight);}return m;}
void released(const report_type& r,bool published=false){CHECK(!r.source.current_bytes&&!r.controller.current_bytes&&!r.score.current_bytes&&
  (published||!r.output.current_bytes));}
void no_graph_work(const report_type& r){CHECK(!r.snapshot.attempted&&!r.preparation.attempted&&!r.trim.attempted&&!r.verification.attempted&&
  !r.source.allocations&&!r.controller.allocations&&!r.score.allocations&&!r.output.allocations);released(r);}
void cheap(larch3::workspace& w,memory_budget& main,larch3::merger_handle actual,larch3::merger_handle requested,const char* name,uint64_t source_bytes){
  error e{};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(actual,before,e));const auto history=observe(main);
  const auto reserved=w.reserved_bytes(),owned=w.owned_bytes(),objects=w.object_count();auto out=sentinel;report_type r{};
  CHECK(!w.publish_merger_trimmed(name,requested,source_bytes,out,r,e)&&equal(out,sentinel)&&!r.published&&!r.reconciliation.attempted&&
    same(history,observe(main))&&reserved==w.reserved_bytes()&&owned==w.owned_bytes()&&objects==w.object_count());no_graph_work(r);
  REQUIRE(w.inspect_merger(actual,after,e));CHECK(same_native(before,after));
}
void exact_limits(const char* const* paths,bool enough){auto o=options();constexpr uint64_t exact=144*mib;o.aggregate_bytes=exact-!enough;
  memory_budget main{32*mib},scratch{16*mib};error e{};{larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));CHECK(w.reserved_bytes()==64*mib);
    larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h.merger,before,e));const auto history=observe(main);auto out=sentinel;report_type r{};
    CHECK(w.publish_merger_trimmed("out",h.merger,16*mib,out,r,e)==enough&&r.reserved_bytes==exact&&r.source.limit_bytes==16*mib&&
      r.controller.limit_bytes==o.controller_bytes&&r.score.limit_bytes==o.score_bytes&&r.output.limit_bytes==o.output_bytes);
    if(!enough){CHECK(e.code==errc::resource_limit&&equal(out,sentinel)&&!r.reconciliation.attempted&&!r.published&&same(history,observe(main)));
      no_graph_work(r);REQUIRE(w.inspect_merger(h.merger,after,e));CHECK(same_native(before,after));}
    else{REQUIRE(r.published&&r.reconciliation.ready&&r.snapshot.complete&&r.snapshot.validated&&r.preparation.prepared&&r.trim.complete&&r.verification.complete);
      CHECK(r.preparation.policy==minimum_sampling_policy::local_edges&&!r.preparation.count_payload_bytes&&!r.preparation.minimum_trees&&
        r.snapshot.nodes==11&&r.snapshot.edges==12&&r.snapshot.mutations==9&&r.preparation.minimum_mutations==3&&
        r.output_nodes==10&&r.output_edges==9&&r.output_mutations==3&&r.output_alleles==3&&
        r.trim.projection.selected_nodes==10&&r.trim.projection.selected_edges==9&&r.trim.projection.selected_mutations==3&&
        !r.trim.projection.rng_draws&&!r.trim.projection.selection_signature&&r.source.allocations&&r.controller.allocations&&r.score.allocations&&
        r.output.current_bytes&&r.reserved_bytes==64*mib+16*mib+o.controller_bytes+o.score_bytes+o.output_bytes);released(r,true);
      REQUIRE(w.drop_graph(h.base,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));CHECK(!retired.released.current_bytes);
      const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(sd::science(*g,trimmed_base(),scratch,e)&&r.output.current_bytes==g->memory->current());
      larch3::resident_validation_report validation{};CHECK(w.validate_graphs(&out,1,validation,e));}
  }CHECK(!main.current()&&!scratch.current());
}
void preflight_aliases(const char* const* paths){memory_budget main{32*mib};error e{};auto o=options();ogi::stop_source stop{};o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));cheap(w,main,h.merger,h.merger,"out",0);cheap(w,main,h.merger,h.merger,"out",__UINT64_MAX__);
    cheap(w,main,h.merger,h.merger,"bad-name",16*mib);cheap(w,main,h.merger,h.merger,"base",16*mib);cheap(w,main,h.merger,{},"out",16*mib);
    const larch3::merger_handle wrong{777,nullptr};cheap(w,main,h.merger,wrong,"out",16*mib);
    report_type r{};r.status.handle=h.merger;r.source.limit_bytes=16*mib;auto* name=reinterpret_cast<char*>(&r.merge);memcpy(name,"alias",6);auto out=sentinel;
    REQUIRE(w.publish_merger_trimmed(name,r.status.handle,r.source.limit_bytes,out,r,e));CHECK(r.published&&equal(r.result,out)&&r.source.limit_bytes==16*mib);released(r,true);
    REQUIRE(w.drop_graph(out,e));unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);const auto before=observe(main);
    CHECK(!w.publish_merger_trimmed("overlap",h.merger,16*mib,r.result,r,e)&&e.code==errc::invalid_graph&&!memcmp(saved,&r,sizeof r)&&same(before,observe(main)));
    REQUIRE(stop.request_stop());cheap(w,main,h.merger,h.merger,"stopped",16*mib);
  }CHECK(!main.current());
  memory_budget full_memory{32*mib};{larch3::workspace w{full_memory,options()};inputs h{};REQUIRE(setup(w,paths,h,e,true));
    larch3::resident_merger_stage_report stage{};const auto edge=selected(w,h.a,true,e);REQUIRE(edge!=sd::none&&w.stage_merger(h.merger,h.a,edge,stage,e));
    while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%llu",(unsigned long long)w.object_count());larch3::object_handle held{};REQUIRE(w.load(name,paths[0],held,e));}
    cheap(w,full_memory,h.merger,h.merger,"full",16*mib);
  }CHECK(!full_memory.current());
  for(unsigned role=0;role<3;++role){auto invalid=options();if(role==0)invalid.controller_bytes=0;if(role==1)invalid.score_bytes=0;if(role==2)invalid.output_bytes=0;
    memory_budget memory{32*mib};{larch3::workspace w{memory,invalid};inputs h{};REQUIRE(setup(w,paths,h,e));cheap(w,memory,h.merger,h.merger,"zero",16*mib);}CHECK(!memory.current());}
}
void quota_failures(const char* const* paths,unsigned role){auto o=options();if(role==1)o.controller_bytes=1;if(role==2)o.score_bytes=1;if(role==3)o.output_bytes=1;
  const uint64_t source_bytes=role==0?1:16*mib;memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));larch3::object_handle prior{};larch3::resident_merger_publish_report publication{};
    if(role!=3)REQUIRE(w.publish_merger("prior",h.merger,prior,publication,e));
    const graph* old=role==3?nullptr:w.graph_view(prior,e);if(role!=3)REQUIRE(old);
    // The optional prior OUTPUT owns an independent budget. RAW MAIN may gain
    // and retire legitimate unpublished wrappers during the failing call.
    frozen_owner frozen{};if(old)frozen.capture(*old);
    const auto current=main.current(),reserved=w.reserved_bytes(),objects=w.object_count();auto out=sentinel;report_type r{};
    CHECK(!w.publish_merger_trimmed("fail",h.merger,source_bytes,out,r,e)&&e.code==errc::resource_limit&&r.problem==errc::resource_limit&&
      equal(out,sentinel)&&!r.published&&r.reconciliation.ready&&r.status.phase==larch3::merger_phase::ready&&r.status.problem==errc::none&&
      !r.status.retained.dirty&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects&&
      r.source.limit_bytes==source_bytes&&r.controller.limit_bytes==o.controller_bytes&&r.score.limit_bytes==o.score_bytes&&r.output.limit_bytes==o.output_bytes);
    released(r);CHECK(r.snapshot.attempted);
    if(role==0)CHECK(!r.snapshot.complete&&!r.preparation.attempted&&!r.trim.attempted&&!r.verification.attempted);
    if(role==1)CHECK(r.snapshot.complete&&r.snapshot.validated&&r.preparation.attempted&&!r.preparation.prepared&&!r.trim.attempted&&!r.verification.attempted);
    if(role==2)CHECK(r.snapshot.complete&&r.preparation.prepared&&r.trim.complete&&r.verification.attempted&&!r.verification.complete&&r.output_nodes==10&&r.output_edges==9);
    if(role==3)CHECK(r.snapshot.complete&&r.preparation.prepared&&r.trim.attempted&&!r.trim.complete&&!r.verification.attempted);
    larch3::object_handle absent{};CHECK(!w.lookup("fail",absent,e));larch3::merger_stats status{};REQUIRE(w.inspect_merger(h.merger,status,e));CHECK(status.phase==larch3::merger_phase::ready&&status.problem==errc::none);
    REQUIRE(w.drop_graph(h.base,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));CHECK(!retired.released.current_bytes);
    if(old)CHECK(frozen.value->unchanged(*w.graph_view(prior,e))&&sd::science(*w.graph_view(prior,e),sd::base(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void waiting_and_reconcile(const char* const* paths){memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};inputs h{};REQUIRE(setup(w,paths,h,e,true));larch3::object_handle prior{};larch3::resident_merger_publish_report original{};
    REQUIRE(w.publish_merger("prior",h.merger,prior,original,e));const auto* old=w.graph_view(prior,e);REQUIRE(old);fitch_test::frozen saved{*old};
    larch3::resident_merger_stage_report stage{};const auto a=selected(w,h.a,true,e),b=selected(w,h.b,false,e);REQUIRE(a!=sd::none&&b!=sd::none&&w.stage_merger(h.merger,h.a,a,stage,e));
    const auto history=observe(main);const auto reserved=w.reserved_bytes(),objects=w.object_count();auto out=sentinel;report_type r{};
    REQUIRE(w.publish_merger_trimmed("waiting",h.merger,1,out,r,e));CHECK(equal(out,sentinel)&&!r.published&&r.reconciliation.waiting&&!r.reconciliation.ready&&
      r.status.phase==larch3::merger_phase::waiting&&same(history,observe(main))&&w.reserved_bytes()==reserved&&w.object_count()==objects&&saved.unchanged(*old));no_graph_work(r);
    REQUIRE(w.stage_merger(h.merger,h.b,b,stage,e));const auto current=main.current();
    CHECK(!w.publish_merger_trimmed("fail",h.merger,1,out,r,e)&&e.code==errc::resource_limit&&equal(out,sentinel)&&!r.published&&
      r.reconciliation.ready&&r.reconciliation.work.context_attachments==2&&r.status.phase==larch3::merger_phase::ready&&!r.status.retained.dirty&&
      r.status.nodes==15&&r.status.edges==23&&r.snapshot.attempted&&!r.snapshot.complete&&!r.preparation.attempted&&main.current()==current&&
      w.reserved_bytes()==reserved&&w.object_count()==objects&&saved.unchanged(*old));released(r);
    // READY backfill is real retained work despite failure of a later private
    // SOURCE snapshot. Ordinary publication can use it without restaging.
    larch3::object_handle untrimmed{};larch3::resident_merger_publish_report normal{};
    REQUIRE(w.publish_merger("untrimmed",h.merger,untrimmed,normal,e));CHECK(normal.published&&normal.reconciliation.ready&&!normal.reconciliation.work.context_attachments&&
      normal.output_nodes==15&&normal.output_edges==23&&sd::science(*w.graph_view(untrimmed,e),rt::ab(),scratch,e)&&saved.unchanged(*old));
    REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.a,e)&&w.drop_graph(h.b,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h.merger,retired,e));
    CHECK(saved.unchanged(*w.graph_view(prior,e))&&sd::science(*w.graph_view(prior,e),sd::base(),scratch,e)&&sd::science(*w.graph_view(untrimmed,e),rt::ab(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-trimmed-publication-guards-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}
  char names[3][512]{};const char* paths[3]{};for(unsigned i=0;i<3;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];
    const auto model=i==0?sd::base():i==1?sf::first():sf::second();memory_budget source{32*mib},writer{mib};graph g{};error e{};
    if(!fc::emit(model,g,{.memory=&source},e)||!save_native(g,paths[i],writer,e)){fprintf(stderr,"fixture: %s\n",e.message);return 1;}}
  exact_limits(paths,false);exact_limits(paths,true);preflight_aliases(paths);for(unsigned role=0;role<4;++role)quota_failures(paths,role);waiting_and_reconcile(paths);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)printf("trimmed retained publication guards pass: configured144MiB/−1, heldMERGEonce, aliases/full16/stop, four private quotas, WAITING/READY persistence and immutable outputs; caller=%zu\n",sizeof(report_type));
  return failures?1:0;}
