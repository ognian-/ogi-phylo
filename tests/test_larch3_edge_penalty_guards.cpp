#include "minimum_sampling_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace mt=minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"edge penalty guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
load_options options(memory_budget& memory){return {.memory=&memory,.max_nodes=512,.max_edges=2048};}
bool handle(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool fresh(const buffer<record_edge_score>& table){return !table.size()&&!table.capacity();}
bool fresh(const graph& g){return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size();}
void float_rejections(){constexpr uint64_t values[]{(uint64_t{1}<<24)+1,__UINT64_MAX__};for(const auto value:values){float result=-0.0f;uint32_t before{},after{};memcpy(&before,&result,4);error e{};CHECK(!exact_edge_penalty_weight(value,result,e)&&e.code==errc::unsupported);memcpy(&after,&result,4);CHECK(before==after);}}

void native_guards(){memory_budget sm{32*mib},pm{16*mib},maxm{16*mib},query{16*mib},output{32*mib};error e{};
  {graph source{};REQUIRE(mt::emit(mt::trap(),source,options(sm),e,true));fitch_test::frozen fs{source};minimum_mutation_plan minimum{},maximum{},unready{};minimum_mutation_report prepared{};
    REQUIRE(minimum.initialize(source,options(pm),prepared,e)&&maximum.initialize(source,options(maxm),mutation_record_objective::maximum,mutation_record_root_policy::include_ua,minimum_sampling_policy::local_edges,tree_count_scope::none,prepared,e));const auto plan_memory=observe(pm),max_memory=observe(maxm);
    const auto reject=[&](const minimum_mutation_plan& plan,const load_options& o){buffer<record_edge_score> table{};global_edge_penalty_report r{};r.global_minimum=91;r.maximum_penalty=23;const saved before{r};const auto held=observe(query);CHECK(!plan.global_edge_penalties(table,o,r,e)&&e.code==errc::invalid_graph&&before.matches(r)&&fresh(table)&&same(held,observe(query))&&fs.unchanged(source));};
    reject(maximum,options(query));reject(unready,options(query));reject(minimum,options(pm));reject(minimum,options(sm));auto invalid=options(query);invalid.workers=0;reject(minimum,invalid);
    {buffer<record_edge_score> occupied{query};REQUIRE(occupied.resize(1,e));occupied[0]={91,23};for(unsigned cleared=0;cleared<2;++cleared){if(cleared)occupied.clear();global_edge_penalty_report r{};r.global_minimum=57;const saved before{r};const auto held=observe(query);CHECK(!minimum.global_edge_penalties(occupied,options(query),r,e)&&e.code==errc::invalid_graph&&before.matches(r)&&same(held,observe(query))&&occupied.capacity()==1&&occupied.size()==(cleared?0u:1u)&&occupied.data()[0].constrained_min==91&&occupied.data()[0].penalty==23);}}
    CHECK(!query.current());
    {buffer<record_edge_score> table{};global_edge_penalty_report r{};ogi::stop_source stop{};REQUIRE(stop.request_stop());CHECK(!minimum.global_edge_penalties(table,options(query),r,e,stop.get_token())&&r.attempted&&r.cancelled&&!r.complete&&fresh(table)&&!query.current());}
    {memory_budget tiny{1};buffer<record_edge_score> table{};global_edge_penalty_report r{};CHECK(!minimum.global_edge_penalties(table,options(tiny),r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&fresh(table)&&!tiny.current()&&!tiny.scratch_current());}
    // A default/prebound-empty table is rebound to QUERY on success. Its
    // persistent charge ends with the table, rather than with transient DP.
    {buffer<record_edge_score> table{output};global_edge_penalty_report r{};REQUIRE(minimum.global_edge_penalties(table,options(query),r,e));CHECK(r.complete&&table.size()==source.edges.size()&&r.global_minimum==4&&query.current()>0&&!output.current()&&!query.scratch_current());}CHECK(!query.current());
    const auto projection_reject=[&](const minimum_mutation_plan& plan,load_options o,memory_budget& q){graph result{};buffer<record_edge_score> table{};penalty_graph_report r{};r.weights_checked=91;const saved before{r};const auto held=observe(output);CHECK(!plan.penalty_graph(result,o,q,table,r,e)&&e.code==errc::invalid_graph&&before.matches(r)&&fresh(result)&&fresh(table)&&same(held,observe(output))&&fs.unchanged(source));};
    projection_reject(maximum,options(output),query);projection_reject(unready,options(output),query);projection_reject(minimum,options(sm),query);projection_reject(minimum,options(pm),query);projection_reject(minimum,options(query),query);projection_reject(minimum,options(output),pm);
    {buffer<record_edge_score> table{};penalty_graph_report r{};CHECK(!minimum.penalty_graph(source,options(output),query,table,r,e)&&e.code==errc::invalid_graph&&fresh(table)&&fs.unchanged(source));}
    {graph result{};buffer<record_edge_score> table{query};REQUIRE(table.reserve(1,e));penalty_graph_report r{};r.weights_checked=39;const saved before{r};const auto held=observe(query);CHECK(!minimum.penalty_graph(result,options(output),query,table,r,e)&&e.code==errc::invalid_graph&&before.matches(r)&&fresh(result)&&!table.size()&&table.capacity()==1&&same(held,observe(query)));}CHECK(!query.current());
    {memory_budget tiny{1};{graph result{};buffer<record_edge_score> table{};penalty_graph_report r{};CHECK(!minimum.penalty_graph(result,options(tiny),query,table,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&r.analysis.complete&&r.weights_checked==source.edges.size()&&fresh(table)&&!query.current());}CHECK(!tiny.current());}
    {memory_budget tiny{1};graph result{};buffer<record_edge_score> table{};penalty_graph_report r{};const auto held=observe(output);CHECK(!minimum.penalty_graph(result,options(output),tiny,table,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&fresh(table)&&fresh(result)&&!tiny.current()&&same(held,observe(output)));}
    CHECK(fs.unchanged(source)&&same(plan_memory,observe(pm))&&same(max_memory,observe(maxm)));
  }CHECK(!sm.current()&&!pm.current()&&!maxm.current()&&!query.current()&&!output.current());}

struct consumer_state{uint64_t calls{},accepted{};larch3::resident_edge_penalty_row rows[2]{};};
bool stop_consumer(void* opaque,const larch3::resident_edge_penalty_row& row,error& e)noexcept{auto& state=*static_cast<consumer_state*>(opaque);++state.calls;if(state.accepted==2)return fail(e,errc::io,row.edge_id,"test row consumer stopped");state.rows[state.accepted++]=row;return true;}
larch3::workspace_options resident_options(uint64_t output){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;o.score_bytes=16*mib;o.output_bytes=output;o.max_nodes=512;o.max_edges=2048;return o;}
template<class Call>void rejected(larch3::workspace& w,memory_budget& main,larch3::object_handle base,Call call,errc code,bool cheap){error e{};larch3::workspace_snapshot before{},after{};REQUIRE(w.list_objects(before,e));const auto* source=w.graph_view(base,e);REQUIRE(source);fitch_test::frozen fs{*source};const auto memory=observe(main);CHECK(!call(e)&&e.code==code);CHECK(w.list_objects(after,e)&&before.graph_count==after.graph_count&&before.load_count==after.load_count&&before.reserved_bytes==after.reserved_bytes&&before.private_owned_bytes==after.private_owned_bytes&&main.current()==memory.current&&w.graph_view(base,e)==source&&payload(fs,*source));if(cheap)CHECK(same(memory,observe(main)));}
void resident_guards(const char* path,uint64_t output){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,resident_options(output)},foreign{main,resident_options(output)};larch3::object_handle base{},collision{};REQUIRE(w.load("base",path,base,e)&&w.load("collision",path,collision,e));
    const auto analyze=[&](larch3::object_handle source,errc code){rejected(w,main,base,[&](error& err){consumer_state state{};larch3::resident_edge_penalty_report r{};const auto okay=w.edge_penalties(source,{stop_consumer,&state},r,err);CHECK(!r.analyzed&&!r.published&&!r.rows_emitted&&!state.calls&&!r.controller.current_bytes&&!r.score.current_bytes);return okay;},code,true);};
    const auto project=[&](const char* name,larch3::object_handle source,errc code,bool cheap){rejected(w,main,base,[&](error& err){consumer_state state{};larch3::resident_edge_penalty_report r{};auto out=base;const auto okay=w.penalty_graph(name,source,out,{stop_consumer,&state},r,err);CHECK(!r.published&&!r.completed&&!r.rows_emitted&&!state.calls&&!r.controller.current_bytes&&!r.score.current_bytes&&!r.output.current_bytes&&handle(out,base));return okay;},code,cheap);};
    auto stale=base;++stale.generation;auto other=base;other.owner=&foreign;analyze(stale,errc::invalid_graph);analyze(other,errc::invalid_graph);project("bad",stale,errc::invalid_graph,true);project("bad",other,errc::invalid_graph,true);project("collision",base,errc::invalid_graph,true);
    // A real consumer refusal preserves two accepted rows. Scientific
    // analysis is complete; row delivery and graph publication are distinct.
    {consumer_state state{};larch3::resident_edge_penalty_report r{};REQUIRE(!w.edge_penalties(base,{stop_consumer,&state},r,e)&&e.code==errc::io);CHECK(r.analyzed&&!r.completed&&!r.published&&r.rows_emitted==2&&state.calls==3&&state.accepted==2&&!r.controller.current_bytes&&!r.score.current_bytes);const auto* source=w.graph_view(base,e);REQUIRE(source);for(unsigned i=0;i<2;++i)CHECK(state.rows[i].edge_id==i&&state.rows[i].source_id==source->edges[i].source_id&&state.rows[i].score.constrained_min==r.analysis.global_minimum+state.rows[i].score.penalty);}
    if(output==1)project("quota",base,errc::resource_limit,false);
    else{const auto* source=w.graph_view(base,e);REQUIRE(source);fitch_test::frozen fs{*source};consumer_state state{};larch3::resident_edge_penalty_report r{};auto out=base;REQUIRE(!w.penalty_graph("io_result",base,out,{stop_consumer,&state},r,e)&&e.code==errc::io);CHECK(r.analyzed&&r.published&&!r.completed&&r.projection.complete&&r.rows_emitted==2&&state.calls==3&&state.accepted==2&&handle(out,r.result)&&!handle(out,base)&&r.output.current_bytes&&!r.controller.current_bytes&&!r.score.current_bytes&&payload(fs,*source));larch3::object_handle retained{};REQUIRE(w.lookup("io_result",retained,e)&&handle(retained,out));const auto* graph=w.graph_view(out,e);REQUIRE(graph&&graph->finalized);{memory_budget verify{8*mib};REQUIRE(validate_semantics(*graph,options(verify),e));}REQUIRE(w.drop_graph(out,e));CHECK(w.object_count()==2);
      for(unsigned i=0;i<14;++i){char name[32]{};snprintf(name,sizeof name,"held_%u",i);larch3::object_handle held{};REQUIRE(w.load(name,path,held,e));}CHECK(w.object_count()==16);project("no_slots",base,errc::resource_limit,true);larch3::resident_edge_penalty_report complete{};REQUIRE(w.edge_penalties(base,{},complete,e));CHECK(complete.analyzed&&complete.completed&&!complete.published&&!complete.rows_emitted&&!complete.controller.current_bytes&&!complete.score.current_bytes&&w.object_count()==16);
    }
  }CHECK(!main.current()&&!main.scratch_current());}
}
int main(){char directory[]="/tmp/ogi-edge-penalty-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{32*mib},writer{mib};graph source{};error e{};if(!mt::emit(mt::trap(),source,options(memory),e,true)||!save_native(source,path,writer,e))return 1;}
  float_rejections();native_guards();resident_guards(path,32*mib);resident_guards(path,1);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("global edge penalties preserve staged owners, reject inexact weights and report honest consumer/publication prefixes with drained scratch");return failures?1:0;}
