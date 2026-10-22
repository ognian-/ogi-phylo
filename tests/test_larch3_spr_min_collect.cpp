#include "larch3_science_fixture.hpp"
#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace ct=collect_test;
namespace ft=feedback_test;
namespace rt=radius_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"resident collect assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool same(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
struct charge{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool payload(const graph& g,const fitch_test::frozen& before){bool equal=fitch_test::frozen::size(g)==before.count;if(equal)before.transfer(g,nullptr,equal);return equal&&!memcmp(&g.metrics,&before.metrics,sizeof(g.metrics))&&!memcmp(&g.genome_storage.metrics(),&before.genomes,sizeof(before.genomes));}
void released(const larch3::resident_minimum_collect_report& r){CHECK(!r.controller.current_bytes&&!r.merger.current_bytes);for(unsigned i=0;i<r.count&&i<4;++i)CHECK(!r.working[i].current_bytes&&!r.assigned[i].current_bytes);}
void snapshot(const larch3::resident_feedback_snapshot& s,uint64_t nodes,uint64_t edges,uint64_t changes){CHECK(s.attempted&&s.complete&&s.validated&&s.nodes==nodes&&s.edges==edges&&s.mutations==changes&&s.alleles==changes&&s.validation.nodes_checked==nodes&&s.validation.edges_checked==edges&&s.plan.attempted&&s.plan.valid);}
struct expected_scan{uint64_t baseline{},ua{},pairs{},invalid{},scored{},profitable{},ties{},worse{},ranked{};rt::pair picks[4]{};uint64_t indices[4]{};};
// This independent ordered-parent/Sankoff model neither calls the native scan
// nor commits a best move. Every scored candidate restores the ONE baseline.
bool scan(rt::model& model,unsigned radius,unsigned requested,expected_scan& e){
  e={};int32_t assigned[rt::capacity][3]{};if(!model.score(e.baseline,e.ua,assigned))return false;
  rt::pair pairs[rt::pair_capacity]{};size_t size{};if(!model.enumerate(radius,pairs,size))return false;e.pairs=size;
  for(uint64_t i=0;i<size;++i){const auto p=pairs[i];if(!p.valid){++e.invalid;continue;}++e.scored;
    const auto before=model;model.apply(p.src,p.dst);const auto nodes=model.slots,edges=model.edge_slots;model=before;model.slots=nodes;model.edge_slots=edges;
    if(p.score<e.baseline){++e.profitable;unsigned at{};while(at<e.ranked&&(e.picks[at].score<p.score||(e.picks[at].score==p.score&&(e.picks[at].src<p.src||(e.picks[at].src==p.src&&e.picks[at].dst<p.dst)))))++at;
      if(at<requested){const unsigned end=e.ranked<requested?unsigned(e.ranked++):requested-1;for(unsigned j=end;j>at;--j){e.picks[j]=e.picks[j-1];e.indices[j]=e.indices[j-1];}e.picks[at]=p;e.indices[at]=i;}}
    else if(p.score==e.baseline)++e.ties;else ++e.worse;
  }return true;
}
void phase(const larch3::resident_collect_round_report& r,unsigned round,size_t count,uint32_t workers,unsigned radius,unsigned requested,graph& literal){
  rt::model model{};REQUIRE(model.initialize(literal));if(!round&&radius==3)CHECK(ct::literal_scan(model));expected_scan expected{};REQUIRE(scan(model,radius,requested,expected));
  CHECK(expected.baseline==(round?2u:4u)&&!expected.ua&&r.attempted&&r.completed&&r.round==round&&r.generation==round&&r.baseline_added==count&&r.alternatives_added==count*expected.ranked);
  if(!round&&radius==3){CHECK(expected.pairs==28&&expected.invalid==8&&expected.scored==20&&expected.profitable==6&&expected.ties==14&&!expected.worse&&expected.ranked==requested);
    for(unsigned k=0;k<requested;++k)CHECK(expected.picks[k].score==ct::ranked[k].score&&expected.picks[k].src==ct::ranked[k].src&&expected.picks[k].dst==ct::ranked[k].dst&&expected.indices[k]==ct::ranked[k].index&&expected.picks[k].lca==ct::ranked[k].lca);}
  if(!round&&radius==2)CHECK(expected.ranked==2&&expected.profitable==2&&expected.picks[0].src==4&&expected.picks[0].dst==7&&expected.indices[0]==6&&expected.picks[1].src==7&&expected.picks[1].dst==4&&expected.indices[1]==15&&expected.picks[0].lca==3&&expected.picks[1].lca==3&&expected.picks[0].score==3&&expected.picks[1].score==3&&!expected.picks[0].ua&&!expected.picks[1].ua);
  if(radius==1)CHECK(!expected.scored&&!expected.ranked);if(round)CHECK(!expected.profitable&&!expected.ranked);
  const auto& p=r.phase;CHECK(p.count==count&&p.start==round*count&&p.sample_seed==1979&&p.radius==radius&&p.pair_cap==28&&p.max_moves==requested&&!p.published&&!p.cancelled&&p.preparation.prepared&&p.preparation.minimum_mutations==(round?2u:5u)&&p.sampling.succeeded==count&&p.search.succeeded==count&&p.search.workers_used==(workers<count?workers:count)&&r.baseline_batch.succeeded==count);
  CHECK(p.native_source_current_bytes&&p.native_source_current_bytes==p.search_source_current_bytes&&p.native_source_current_bytes==r.baseline_source_current_bytes&&p.native_controller_current_bytes&&p.search_controller_current_bytes);
  if(expected.ranked)CHECK(p.publication.succeeded==count&&p.publication_source_current_bytes==p.search_source_current_bytes);else CHECK(!p.publication.started&&!p.publication_source_current_bytes&&!p.publication_controller_current_bytes);
  for(unsigned i=0;i<count;++i){const auto& j=p.jobs[i];const auto& s=j.search;const auto& b=r.baseline[i];CHECK(j.id==round*count+i&&!j.source.owner&&j.initialized&&j.search_status==sampling_job_status::succeeded&&s.attempted&&s.baseline_scored&&s.complete&&!s.incomplete&&!s.cancelled&&s.baseline_score==expected.baseline&&s.baseline_ua_score==expected.ua&&s.pairs==expected.pairs&&s.invalid_pairs==expected.invalid&&s.scored_pairs==expected.scored&&s.profitable_pairs==expected.profitable&&s.ties==expected.ties&&s.worse==expected.worse&&s.query_count==expected.scored+1&&s.ranked_moves==expected.ranked&&s.live_nodes==10&&s.live_edges==9&&s.node_slots==model.slots&&s.edge_slots==model.edge_slots);
    CHECK(b.attempted&&b.verified&&b.add_attempted&&b.added&&b.score==expected.baseline&&!b.ua_score&&b.compact_mutations==(round?2u:5u)&&b.nodes==10&&b.edges==9&&b.mutations==expected.baseline&&b.alleles==expected.baseline&&j.working.trial_committed==0&&j.working.trial_rolled_back==expected.scored+expected.ranked&&p.views[i].selection.selected_mutations==(round?2u:5u));}
  for(unsigned k=0;k<4;++k){const auto& rank=r.rank[k];if(k>=expected.ranked){CHECK(!rank.eligible&&!rank.added&&!rank.batch.started);for(unsigned i=0;i<count;++i)CHECK(!rank.jobs[i].eligible&&!rank.jobs[i].begun&&!rank.jobs[i].assignment.attempted);continue;}
    const auto before=model;const auto& chosen=expected.picks[k];model.apply(chosen.src,chosen.dst);const auto compact=model.endpoint();const auto nodes=model.slots,edges=model.edge_slots;model=before;model.slots=nodes;model.edge_slots=edges;
    CHECK(rank.rank==k&&rank.eligible==count&&rank.added==count&&rank.batch.succeeded==count&&rank.batch.workers_used==(workers<count?workers:count)&&rank.source_current_bytes==p.search_source_current_bytes&&rank.controller_current_bytes);
    for(unsigned i=0;i<count;++i){const auto& j=rank.jobs[i];const auto& a=j.assignment;CHECK(j.eligible&&j.begun&&j.rolled_back&&j.problem==errc::none&&j.selected.candidate_index==expected.indices[k]&&j.selected.src==chosen.src&&j.selected.dst==chosen.dst&&j.selected.lca==chosen.lca&&j.selected.score==chosen.score&&j.selected.ua_score==chosen.ua&&a.attempted&&a.verified&&a.add_attempted&&a.added&&a.score==chosen.score&&a.ua_score==chosen.ua&&a.compact_mutations==compact&&a.nodes==10&&a.edges==9&&a.mutations==chosen.score&&a.alleles==chosen.score);}}
}
void scientific(const char* path,storage_backend backing,uint32_t workers,size_t count,unsigned radius,unsigned requested,unsigned rounds){
  auto o=larch3_test::options(backing,workers);memory_budget main{64*ct::mib},oracle{32*ct::mib};error err{};
  {larch3::workspace w{main,o};larch3::object_handle source{},out{};REQUIRE(w.load("source",path,source,err));const auto* input=w.graph_view(source,err);REQUIRE(input);fitch_test::frozen before{*input};const auto held=w.reserved_bytes();larch3::resident_minimum_collect_report r{};
    REQUIRE(w.spr_min_collect("out",source,1979,count,radius,28,requested,rounds,out,r,err));CHECK(r.published&&!r.cancelled&&r.problem==errc::none&&same(r.source,source)&&same(r.result,out)&&r.initialized&&r.base_added&&r.completed_rounds==rounds&&r.attempted_rounds==rounds&&r.reserved_bytes==held+o.merge_bytes+o.output_bytes+o.controller_bytes+count*(o.working_bytes+o.output_bytes)&&w.object_count()==2&&w.reserved_bytes()==held+o.output_bytes);released(r);snapshot(r.initial,11,12,11);
    // This pure selected tree supplies only topology/genotypes for Sankoff and
    // stored-mutation counts; the NEW ct::science oracle pins direct weight6.
    const auto expected=ct::expected(radius,requested);for(unsigned round=0;round<rounds;++round){graph literal{};REQUIRE(ft::selected_tree(literal,{.memory=&oracle},err,bool(round)));phase(r.round[round],round,count,workers,radius,requested,literal);snapshot(r.round[round].snapshot,expected.nodes,expected.count,expected.mutations);}
    const uint64_t ranked=radius==1?0:radius==2?2:requested;const uint64_t inputs=1+count*(rounds+ranked);CHECK(r.merge.graphs_added==inputs&&r.merge.add_calls==inputs&&r.merge.add_successes==inputs&&!r.merge.add_failures&&r.merge.snapshot_calls==rounds+1);
    // Source counts include each UA, but the preseeded canonical UA never
    // enters node interning/duplicate accounting: subtract inputs-1 roots.
    if(radius==3&&requested==2)CHECK(r.merge.source_nodes==11+10*(inputs-1)&&r.merge.source_edges==12+9*(inputs-1)&&r.merge.duplicate_nodes==9*(inputs-1)-8&&r.merge.duplicate_edges==12+9*(inputs-1)-31);
    const auto* result=w.graph_view(out,err);REQUIRE(result);CHECK(result->memory!=input->memory&&r.output.current_bytes==result->memory->current()&&payload(*input,before)); // Observe source ledger BEFORE the dense oracle.
    CHECK(ct::science(*result,radius,requested));fitch_test::frozen immutable{*result};const auto old_source=source;REQUIRE(w.drop_graph(source,err));larch3::resident_validation_report v{};REQUIRE(w.validate_graphs(&out,1,v,err));CHECK(v.batch.succeeded==1&&immutable.unchanged(*result)&&ct::science(*result,radius,requested));
    REQUIRE(w.load("replacement",path,source,err));CHECK(source.slot==old_source.slot&&source.generation>old_source.generation&&!w.graph_view(old_source,err)&&immutable.unchanged(*result));w.clear();}
  CHECK(!main.current()&&!oracle.current());
}
errc cheap(larch3::workspace& w,memory_budget& memory,const char* dest,larch3::object_handle source,size_t count,uint64_t radius,uint64_t cap,uint64_t moves,uint64_t rounds,bool stop=false){
  const auto before=observe(memory);const auto owned=w.owned_bytes(),reserved=w.reserved_bytes();const auto objects=w.object_count();auto out=sentinel;error err{};larch3::resident_minimum_collect_report r{};r.published=true;r.initialized=true;
  CHECK(!w.spr_min_collect(dest,source,1979,count,radius,cap,moves,rounds,out,r,err)&&same(out,sentinel)&&same(r.source,source)&&!r.published&&!r.initialized&&!r.initial.attempted&&r.cancelled==stop&&same(before,observe(memory))&&owned==w.owned_bytes()&&reserved==w.reserved_bytes()&&objects==w.object_count());return err.code;
}
void guards_slots_and_aba(const char* path){
  auto o=larch3_test::options(storage_backend::chain,1);ogi::stop_source stop{};o.cancellation=stop.get_token();memory_budget main{64*ct::mib},foreign_memory{64*ct::mib};error err{};
  {larch3::workspace w{main,o},foreign{foreign_memory,o};larch3::object_handle source{},other{},tree{},fragment{},fill{},out{},missing{};REQUIRE(w.load("source",path,source,err)&&foreign.load("other",path,other,err));
    CHECK(cheap(w,main,"bad-name",source,1,3,28,2,1)==errc::malformed);for(unsigned n=0;n<8;++n)CHECK(cheap(w,main,"out",source,n==0?0:n==1?5:1,n==2?0:3,n==3?0:28,n==4?0:n==5?5:2,n==6?0:n==7?3:1)==errc::resource_limit);
    CHECK(cheap(w,main,"overflow",source,1,3,__UINT64_MAX__,2,1)==errc::overflow);cheap(w,main,"out",{},1,3,28,2,1);cheap(w,main,"out",other,1,3,28,2,1);
    REQUIRE(w.sample("tree",source,1979,0,tree,err));larch3::resident_extraction_report x{};REQUIRE(w.extract_clade("fragment",tree,2,fragment,x,err));cheap(w,main,"out",fragment,1,3,28,2,1);REQUIRE(w.drop_graph(fragment,err)&&w.drop_graph(tree,err));
    while(w.object_count()<15){char name[32]{};snprintf(name,sizeof name,"fill_%llu",(unsigned long long)w.object_count());REQUIRE(w.load(name,path,fill,err));}
    larch3::resident_minimum_collect_report r{};REQUIRE(w.spr_min_collect("one",source,1979,4,3,28,1,1,out,r,err));CHECK(w.object_count()==16&&r.published);cheap(w,main,"full",source,1,3,28,2,1);
    const auto old=out;REQUIRE(w.drop_graph(old,err)&&w.spr_min_collect("one",source,1979,1,3,28,2,1,out,r,err));CHECK(out.slot==old.slot&&out.generation>old.generation&&!w.graph_view(old,err));cheap(w,main,"one",source,1,3,28,2,1);
    REQUIRE(w.drop_graph(fill,err)&&stop.request_stop());cheap(w,main,"stop",source,1,3,28,2,1,true);CHECK(!w.lookup("full",missing,err));w.clear();foreign.clear();}
  CHECK(!main.current()&&!foreign_memory.current());
}
void failure(const char* path,unsigned kind){
  auto o=larch3_test::options(storage_backend::chain,1);if(kind==2)o.max_nodes=18;if(kind==3)o.max_nodes=13;if(kind==4)o.controller_bytes=1;if(kind==5)o.working_bytes=1;if(kind==6)o.output_bytes=1;
  memory_budget main{64*ct::mib};error err{};{larch3::workspace w{main,o};larch3::object_handle source{},out=sentinel,missing{};REQUIRE(w.load("source",path,source,err));const auto* input=w.graph_view(source,err);REQUIRE(input);fitch_test::frozen before{*input};const auto owned=w.owned_bytes(),reserved=w.reserved_bytes();larch3::resident_minimum_collect_report r{};
    CHECK(!w.spr_min_collect("retry",source,1979,2,3,kind==0?11:kind==1?27:28,2,1,out,r,err)&&same(out,sentinel)&&!r.published&&r.problem!=errc::none&&w.object_count()==1&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&!w.lookup("retry",missing,err)&&payload(*input,before));released(r);CHECK(!r.output.current_bytes);
    const auto& rr=r.round[0];if(kind<2){CHECK(rr.baseline_added==2&&rr.phase.search.failed==2&&!rr.rank[0].eligible&&!rr.rank[0].batch.started&&!rr.snapshot.attempted&&r.merge.graphs_added==3);for(unsigned i=0;i<2;++i){const auto& s=rr.phase.jobs[i].search;CHECK(s.attempted&&s.baseline_scored&&!s.complete&&s.incomplete&&s.baseline_score==4&&s.pairs==(kind?27u:11u)&&s.profitable_pairs==(kind?5u:3u)&&!s.ranked_moves&&s.live_nodes==10&&s.live_edges==9);}
      REQUIRE(w.spr_min_collect("retry",source,1979,2,3,28,2,1,out,r,err));CHECK(r.published&&ct::science(*w.graph_view(out,err)));}
    if(kind==2){CHECK(rr.baseline_added==2&&rr.phase.search.succeeded==2&&rr.rank[0].added==2&&rr.rank[1].eligible==2&&!rr.rank[1].added&&rr.rank[1].jobs[0].assignment.verified&&rr.rank[1].jobs[1].assignment.verified&&rr.rank[1].jobs[0].rolled_back&&rr.rank[1].jobs[1].rolled_back&&rr.rank[1].jobs[0].assignment.add_attempted&&!rr.rank[1].jobs[0].assignment.added&&!rr.rank[1].jobs[1].assignment.add_attempted&&!rr.snapshot.attempted&&r.merge.graphs_added==5&&r.merge.add_calls==6&&r.merge.add_failures==1);}
    if(kind==3)CHECK(!rr.baseline_added&&!rr.phase.search.started&&rr.baseline[0].add_attempted&&!rr.baseline[0].added&&!rr.baseline[1].add_attempted&&r.merge.graphs_added==1);w.clear();}CHECK(!main.current());
}
void quota(const char* path,bool short_by_one){auto o=larch3_test::options(storage_backend::chain,1);o.aggregate_bytes=272*ct::mib-uint64_t(short_by_one);memory_budget main{64*ct::mib};error err{};
  {larch3::workspace w{main,o};larch3::object_handle source{},out=sentinel;REQUIRE(w.load("source",path,source,err));const auto before=observe(main);larch3::resident_minimum_collect_report r{};const bool good=w.spr_min_collect("out",source,1979,2,3,28,4,2,out,r,err);CHECK(r.reserved_bytes==272*ct::mib);if(short_by_one)CHECK(!good&&same(out,sentinel)&&!r.initialized&&same(before,observe(main)));else CHECK(good&&r.published&&w.object_count()==2);w.clear();}CHECK(!main.current());}
void held_owners(const char* path){
  auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=1024*ct::mib;memory_budget main{64*ct::mib};error err{};
  {larch3::workspace w{main,o};larch3::object_handle source{},tree{},out{},again{};REQUIRE(w.load("source",path,source,err)&&w.sample("tree",source,1979,0,tree,err));constexpr uint64_t roots[]{1,1,1,1};larch3::run_handle run{};REQUIRE(w.begin_run("held",tree,roots,4,2,1,2718,run,err));larch3::merger_handle merger{};larch3::resident_merger_begin_report opened{};REQUIRE(w.begin_merger("builder",source,merger,opened,err));const auto* view=w.search_view(run,err);REQUIRE(view&&view->atlas());larch3::run_stats before{},after{};larch3::merger_stats mb{},ma{};REQUIRE(w.inspect(run,before,err)&&w.inspect_merger(merger,mb,err));charge budgets[14]{};budgets[0]=observe(*view->atlas()->memory());budgets[1]=observe(view->metrics().merge_budget);const graph* graphs[8]{};
    for(unsigned i=0;i<4;++i){graphs[i]=view->projection(i);graphs[i+4]=view->output(i);for(unsigned p=0;p<3;++p)budgets[2+3*i+p]=observe(view->graph_budget(i,p));}const auto reserved=w.reserved_bytes();larch3::resident_minimum_collect_report r{};REQUIRE(w.spr_min_collect("out",source,1979,2,3,28,2,1,out,r,err));REQUIRE(w.inspect(run,after,err)&&w.inspect_merger(merger,ma,err));CHECK(r.reserved_bytes==reserved+o.merge_bytes+o.output_bytes+o.controller_bytes+2*(o.working_bytes+o.output_bytes)&&before.phase==after.phase&&before.completed_trials==after.completed_trials&&before.query_count==after.query_count&&mb.phase==ma.phase&&mb.nodes==ma.nodes&&mb.edges==ma.edges&&mb.merger.current_bytes==ma.merger.current_bytes&&mb.merger.allocations==ma.merger.allocations&&w.search_view(run,err)==view&&same(budgets[0],observe(*view->atlas()->memory()))&&same(budgets[1],observe(view->metrics().merge_budget)));
    for(unsigned i=0;i<4;++i){CHECK(graphs[i]==view->projection(i)&&graphs[i+4]==view->output(i));for(unsigned p=0;p<3;++p)CHECK(same(budgets[2+3*i+p],observe(view->graph_budget(i,p))));}
    const auto* previous=w.graph_view(out,err);REQUIRE(previous);fitch_test::frozen immutable{*previous};REQUIRE(w.spr_min_collect("again",out,1979,1,3,28,2,1,again,r,err));CHECK(payload(*previous,immutable)&&ct::science(*previous)&&ct::science(*w.graph_view(again,err)));w.clear();}CHECK(!main.current());
}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
void commands(const char* path){auto o=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*ct::mib},parse{16*ct::mib};error err{};
  {larch3::workspace w{main,o};larch3::object_handle source{},out{};REQUIRE(w.load("source",path,source,err));larch3::command_frontend front{parse};larch3::dispatch_result r{};REQUIRE(front.begin(text("spr_min_collect(out,source,1979,2,3,"),err));CHECK(front.refine(4,err)==larch3::parse_status::need_input);REQUIRE(front.append(text("28,2,1);"),err));CHECK(front.refine(4,err)==larch3::parse_status::ready);REQUIRE(front.dispatch(w,nullptr,r,err)&&w.lookup("out",out,err));CHECK(r.committed_commands==1&&ct::science(*w.graph_view(out,err)));const auto once=observe(main);REQUIRE(front.dispatch(w,nullptr,r,err));CHECK(r.committed_commands==1&&same(once,observe(main)));
    REQUIRE(front.begin(text("spr_min_collect(failed,source,1979,2,3,11,2,1);drop(source);"),err));CHECK(front.refine(4,err)==larch3::parse_status::ready&&!front.dispatch(w,nullptr,r,err)&&!r.committed_commands&&w.graph_view(source,err)&&!w.lookup("failed",out,err));const auto failed=observe(main);CHECK(!front.dispatch(w,nullptr,r,err)&&same(failed,observe(main)));
    REQUIRE(front.begin(text("spr_min_collect(written,source,1979,1,3,28,2,1);drop(source);"),err));CHECK(front.refine(4,err)==larch3::parse_status::ready);auto* file=fopen("/dev/full","w");REQUIRE(file);CHECK(!setvbuf(file,nullptr,_IONBF,0));CHECK(!front.dispatch(w,file,r,err)&&r.committed_commands==1&&err.code==errc::io&&w.graph_view(source,err));fclose(file);REQUIRE(w.lookup("written",out,err));const auto written=observe(main);CHECK(!front.dispatch(w,nullptr,r,err)&&r.committed_commands==1&&same(written,observe(main)));w.clear();}CHECK(!main.current()&&!parse.current());}
}
int main(){char directory[]="/tmp/ogi-min-collect-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget m{32*ct::mib};graph g{};error err{};if(!ct::emit(g,{.memory=&m},err)||!save_native(g,path,m,err))return 1;}
  scientific(path,storage_backend::chain,1,1,3,1,1);scientific(path,storage_backend::chain,4,3,3,2,1);scientific(path,storage_backend::cdra,1,4,3,3,1);scientific(path,storage_backend::cdra,4,4,3,4,2);scientific(path,storage_backend::chain,1,2,1,4,1);scientific(path,storage_backend::cdra,4,2,2,4,1);
  guards_slots_and_aba(path);for(unsigned kind=0;kind<7;++kind)failure(path,kind);quota(path,false);quota(path,true);held_owners(path);commands(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("resident complete ranked fixed-baseline collect/merge science and lifetime tests passed");return failures?1:0;}
