#include "subdags_final_context_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace sf=subdags_test;namespace sd=subdag_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"shared donor guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
load_options native_options(memory_budget& m){return {.memory=&m,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.max_nodes=128;o.max_edges=512;
  o.max_search_nodes=64;o.max_search_leaves=8;o.aggregate_bytes=512*mib;o.merge_bytes=o.output_bytes=32*mib;
  o.controller_bytes=o.merge_preparation_bytes=o.score_bytes=16*mib;return o;}
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool payload(const fitch_test::frozen& saved,const graph& g){bool okay=saved.count==fitch_test::frozen::size(g);
  if(okay)saved.transfer(g,nullptr,okay);return okay&&!memcmp(&saved.metrics,&g.metrics,sizeof g.metrics)&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);}
void corrupt_outside_nonfirst(graph& g){const auto& n=g.nodes[11];REQUIRE(n.incoming_count==2&&g.incoming[n.incoming_begin]==2&&g.incoming[n.incoming_begin+1]==5);
  const auto& edge=g.edges[5];REQUIRE(edge.parent==2&&edge.child==11&&edge.mutation_count);
  g.alleles[g.mutations[edge.mutation_begin].alleles_begin]=2;}
void native_validation(){memory_budget source_memory{16*mib},private_memory{16*mib};error e{};graph good{},bad{};
  REQUIRE(fc::emit(sd::donor(),good,native_options(source_memory),e)&&fc::emit(sd::donor(),bad,native_options(source_memory),e));corrupt_outside_nonfirst(bad);
  fitch_test::frozen original{good},broken{bad};const auto before=observe(source_memory);
  {merge_preparation d{};merge_preparation_report r{};CHECK(!d.initialize_subdag_donor(bad,native_options(private_memory),r,e)&&e.code==errc::invalid_graph&&
    r.attempted&&!r.prepared&&!d.usable()&&!d.donor_ready()&&!d.fresh()&&broken.unchanged(bad)&&same(before,observe(source_memory)));}
  CHECK(!private_memory.current());
  {memory_budget tiny{1};merge_preparation d{};merge_preparation_report r{};CHECK(!d.initialize_subdag_donor(good,native_options(tiny),r,e)&&e.code==errc::resource_limit&&r.attempted&&!d.usable());}
  {ogi::stop_source stop{};REQUIRE(stop.request_stop());merge_preparation d{};merge_preparation_report r{};
    CHECK(!d.initialize_subdag_donor(good,native_options(private_memory),r,e,stop.get_token())&&r.attempted&&r.cancelled&&!r.prepared&&!d.usable());}
  CHECK(!private_memory.current()&&original.unchanged(good)&&broken.unchanged(bad)&&same(before,observe(source_memory)));
}
void native_borrowers(bool controller_donor){memory_budget sources{16*mib},controller{16*mib},donor_memory{16*mib},ordinary_memory{16*mib},destination{32*mib},query{16*mib},output{16*mib},scratch{16*mib};
  memory_budget private_memory[2]{memory_budget{16*mib},memory_budget{16*mib}};error e{};graph survivor{};
  {graph source{},other{},base{};REQUIRE(fc::emit(sd::donor(),source,native_options(sources),e)&&fc::emit(sd::donor(),other,native_options(sources),e)&&fc::emit(sd::base(),base,native_options(sources),e));
    merge_preparation donor{},ordinary{},unready{};merge_preparation_report d{},r{};auto& backing=controller_donor?controller:donor_memory;
    REQUIRE(donor.initialize_subdag_donor(source,native_options(backing),d,e)&&ordinary.initialize(source,native_options(ordinary_memory),r,e));
    CHECK(d.prepared&&d.kind==merge_preparation_kind::subdag_donor&&d.scope==merge_preparation_scope::genomes_only&&d.validation.nodes_checked&&d.payload_bytes&&
      d.projection_work.edges&&!d.structural_nodes&&!d.structural_names&&donor.donor_ready()&&donor.source()==&source);
    const auto source_history=observe(sources),donor_history=observe(backing);fitch_test::frozen frozen{source},other_frozen{other};
    merge_preparation p[2]{};merge_preparation_job jobs[2]{};for(unsigned i=0;i<2;++i)jobs[i]={.id=40+i,.source=&source,.output=p+i,.options=native_options(private_memory[i]),
      .scope=merge_preparation_scope::structural,.kind=merge_preparation_kind::selected_dag,.source_edge=sd::selected_edge(sd::donor(),bool(i)),.borrowed_donor=&donor};
    const auto original=jobs[1];for(unsigned fault=0;fault<13;++fault){jobs[1]=original;
      if(fault==0)jobs[1].borrowed_donor=&unready;if(fault==1)jobs[1].borrowed_donor=&ordinary;if(fault==2)jobs[1].source=&other;
      if(fault==3)jobs[1].borrowed_donor=reinterpret_cast<const merge_preparation*>(jobs);if(fault==4)jobs[1].output=&donor;
      if(fault==5)jobs[1].options.memory=&backing;if(fault==6)jobs[1].kind=merge_preparation_kind::complete;
      if(fault==7)jobs[1].scope=merge_preparation_scope::genomes_only;if(fault==8)jobs[1].source=reinterpret_cast<const graph*>(jobs);
      if(fault==9)jobs[1].options.memory=&sources;if(fault==10)jobs[1].options.memory=&controller;if(fault==11)jobs[1].options.memory=&private_memory[0];
      if(fault==12)jobs[1].borrowed_donor=reinterpret_cast<const merge_preparation*>(&controller);
      unsigned char saved[sizeof jobs]{};memcpy(saved,jobs,sizeof jobs);uint64_t admission{};
      CHECK(!merge_preparation_detail::check_jobs(jobs,2,&controller,128*mib,admission,e)&&e.code==errc::invalid_graph&&!memcmp(saved,jobs,sizeof jobs)&&
        p[0].fresh()&&p[1].fresh()&&!private_memory[0].current()&&!private_memory[1].current()&&same(source_history,observe(sources))&&same(donor_history,observe(backing))&&frozen.unchanged(source)&&other_frozen.unchanged(other));}
    jobs[1]=original;sampling_executor executor{};REQUIRE(executor.initialize(2,{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib},e));
    const auto expected=sources.current()+controller.current()+(controller_donor?0:backing.current())+32*mib;uint64_t admission{};
    CHECK(merge_preparation_detail::check_jobs(jobs,2,&controller,expected,admission,e)&&admission==expected);
    CHECK(!merge_preparation_detail::check_jobs(jobs,2,&controller,expected-1,admission,e)&&e.code==errc::resource_limit&&p[0].fresh()&&p[1].fresh());
    merge_preparation_batch_metrics batch{};REQUIRE(executor.run_merge_preparation(jobs,2,batch,e));CHECK(batch.started&&batch.submitted==2&&batch.succeeded==2&&!batch.failed&&
      batch.aggregate_reserved_bytes==expected&&p[0].usable()&&p[1].usable());
    for(unsigned i=0;i<2;++i){const auto& report=jobs[i].report;CHECK(report.borrowed_donor&&report.borrowed_nodes==source.nodes.size()&&report.borrowed_genome_current_bytes>=d.payload_bytes&&
      !report.validation.nodes_checked&&!report.validation.edges_checked&&!report.projection_work.edges&&!report.alternative_checks&&!report.alternative_scanned_edges&&!report.payload_bytes&&report.structural_nodes);}
    merge_dag owner{};merge_partition_view view{};REQUIRE(owner.initialize(native_options(destination),e)&&owner.add(base,e)&&owner.capture_partition_view(view,e));
    const auto owner_history=observe(destination),private_history=observe(private_memory[0]);const auto backing_history=observe(backing);merge_prepared_partition_novelty_report novelty{};
    const auto reject_query=[&](const merge_preparation& prep,memory_budget& memory,errc code){novelty.unique_inner_labels=77;unsigned char bytes[sizeof novelty]{};memcpy(bytes,&novelty,sizeof novelty);
      const auto before=observe(memory);CHECK(!owner.count_novel_prepared_partitions(view,prep,memory,novelty,e)&&e.code==code&&!memcmp(bytes,&novelty,sizeof novelty)&&same(before,observe(memory))&&owner.usable());};
    reject_query(donor,query,errc::unsupported);reject_query(p[0],backing,errc::invalid_graph);reject_query(p[0],sources,errc::invalid_graph);
    reject_query(p[0],private_memory[0],errc::invalid_graph);reject_query(p[0],destination,errc::invalid_graph);
    REQUIRE(owner.count_novel_prepared_partitions(view,p[0],query,novelty,e));CHECK(novelty.complete&&!query.current()&&same(owner_history,observe(destination))&&same(private_history,observe(private_memory[0])));
    const merge_preparation* one[]{p};prepared_subdag_context_batch_report added{};REQUIRE(owner.add_subdags_prepared_final_contexts(one,1,added,e)&&owner.snapshot(survivor,native_options(output),e));
    CHECK(added.common.complete&&added.common.staged==1&&added.common.attached==1&&same(backing_history,observe(backing))&&same(source_history,observe(sources))&&frozen.unchanged(source));
    {merge_dag reject{};REQUIRE(reject.initialize(native_options(scratch),e)&&reject.add(base,e));merge_prepared_add_report rejected{};
      CHECK(!reject.add_prepared(donor,rejected,e)&&e.code==errc::invalid_graph&&rejected.attempted&&!rejected.added&&!reject.usable());}
  }CHECK(!sources.current()&&!controller.current()&&!donor_memory.current()&&!ordinary_memory.current()&&!destination.current()&&
    !private_memory[0].current()&&!private_memory[1].current()&&sd::science(survivor,sd::expected(),scratch,e));
}
using report_type=larch3::resident_subdag_prepared_final_report;
struct inputs{larch3::object_handle base{},source{};uint64_t edge[2]{};};
uint64_t edge_for(const graph& source,bool second){uint64_t found=__UINT64_MAX__;for(uint64_t i=0;i<source.edges.size();++i){const auto& edge=source.edges[i];
  if(fitch_test::base(source,edge.parent,1)==(second?1:2)&&fitch_test::base(source,edge.parent,2)==(second?1:0)&&
     fitch_test::base(source,edge.child,1)==3&&fitch_test::base(source,edge.child,2)==1){if(found!=__UINT64_MAX__)return __UINT64_MAX__;found=i;}}return found;}
bool setup(larch3::workspace& w,const char* const* paths,inputs& h,error& e){if(!w.load("base",paths[0],h.base,e)||!w.load("source",paths[1],h.source,e))return false;
  const auto* g=w.graph_view(h.source,e);if(!g)return false;h.edge[0]=edge_for(*g,false);h.edge[1]=edge_for(*g,true);return h.edge[0]!=__UINT64_MAX__&&h.edge[1]!=__UINT64_MAX__;}
void released(const report_type& r){CHECK(!r.common.merger.current_bytes&&!r.controller.current_bytes&&!r.novelty.query.current_bytes);
  for(unsigned i=0;i<3;++i)CHECK(!r.preparations[i].memory.current_bytes&&!r.donors[i].memory.current_bytes);}
void no_stage(const report_type& r){CHECK(!r.subdags.common.attempted&&!r.subdags.common.stage_attempted&&!r.subdags.common.staged&&!r.subdags.common.attach_attempted&&!r.common.published);
  for(unsigned i=1;i<4;++i)CHECK(!r.common.inputs[i].attempted&&!r.common.inputs[i].added);}
void resident_limits(const char* const* paths,bool enough,bool shared,bool queries=false){auto o=options();o.merge_donor_bytes=shared?16*mib:0;const uint64_t exact=(shared?160:144)*mib+(queries?16*mib:0);
  o.aggregate_bytes=exact-!enough;memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));const auto* g=w.graph_view(h.source,e);REQUIRE(g);fitch_test::frozen frozen{*g};
    const larch3::resident_subdag_request request[]{{h.source,h.edge[0]},{h.source,h.edge[1]},{h.source,h.edge[0]}};auto out=sentinel;report_type r{};const auto before=observe(main);
    const larch3::subdag_novelty_options diagnostic{queries,16*mib};const bool accepted=queries?w.merge_subdags_final_prepared("out",h.base,request,3,diagnostic,out,r,e):w.merge_subdags_final_prepared("out",h.base,request,3,out,r,e);
    CHECK(accepted==enough&&r.common.reserved_bytes==exact&&r.unique_preparations==2&&r.unique_donors==uint64_t(shared));released(r);CHECK(payload(frozen,*g));
    if(!enough){CHECK(e.code==errc::resource_limit&&equal(out,sentinel)&&!r.common.added&&!r.batch.started&&!r.donor_batch.started&&same(before,observe(main)));no_stage(r);}
    else{CHECK(r.common.published==1&&r.common.added==4&&r.batch.succeeded==2&&r.subdags.common.staged==3&&r.subdags.common.attached==3&&
        r.input_to_preparation[0]==0&&r.input_to_preparation[1]==1&&r.input_to_preparation[2]==0);
      if(shared){CHECK(r.donor_batch.started&&r.donor_batch.succeeded==1&&r.donor_batch.submitted==1&&r.preparation_to_donor[0]==0&&r.preparation_to_donor[1]==0&&
          equal(r.donors[0].source,h.source)&&r.donors[0].preparation.kind==merge_preparation_kind::subdag_donor&&r.donors[0].preparation.validation.nodes_checked&&
          r.donor_current_bytes&&r.batch.aggregate_reserved_bytes==r.source_current_bytes+r.controller_current_bytes+r.donor_current_bytes+32*mib);
        for(unsigned i=0;i<2;++i)CHECK(r.preparations[i].preparation.borrowed_donor&&!r.preparations[i].preparation.validation.nodes_checked&&
          !r.preparations[i].preparation.projection_work.edges&&!r.preparations[i].preparation.payload_bytes);}
      else{CHECK(!r.donor_batch.started&&!r.donor_current_bytes);for(unsigned i=0;i<2;++i)CHECK(!r.preparations[i].preparation.borrowed_donor&&r.preparations[i].preparation.validation.nodes_checked);}
      if(queries)CHECK(r.novelty.complete&&r.novelty.attempted_queries==2&&r.novelty.completed_queries==2&&r.novelty.query.limit_bytes==16*mib);
      REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.source,e));const auto* result=w.graph_view(out,e);REQUIRE(result);CHECK(sd::science(*result,sd::expected(-3.5f),scratch,e));}
  }CHECK(!main.current()&&!scratch.current());}
void resident_private_failure(const char* const* paths,unsigned fault){auto o=options();o.merge_donor_bytes=fault==1?1:16*mib;if(fault==2)o.merge_preparation_bytes=1;
  ogi::stop_source stop{};o.cancellation=stop.get_token();memory_budget main{32*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));if(fault==0)REQUIRE(stop.request_stop());
    if(fault==3){auto* g=const_cast<graph*>(w.graph_view(h.source,e));REQUIRE(g);corrupt_outside_nonfirst(*g);}
    const auto* g=w.graph_view(h.source,e);REQUIRE(g);fitch_test::frozen frozen{*g};const auto before=observe(main);const auto objects=w.object_count();
    const larch3::resident_subdag_request request[]{{h.source,h.edge[0]},{h.source,h.edge[1]},{h.source,h.edge[0]}};auto out=sentinel;report_type r{};
    const larch3::subdag_novelty_options diagnostic{true,1};const bool accepted=fault==4?w.merge_subdags_final_prepared("out",h.base,request,3,diagnostic,out,r,e):w.merge_subdags_final_prepared("out",h.base,request,3,out,r,e);
    CHECK(!accepted&&equal(out,sentinel)&&!r.common.snapshot_attempted&&!r.common.published&&
      main.current()==before.current&&objects==w.object_count()&&payload(frozen,*g));released(r);no_stage(r);
    if(!fault)CHECK(r.common.cancelled&&!r.common.added&&!r.donor_batch.started&&!r.batch.started&&same(before,observe(main)));
    else{CHECK(e.code==(fault==3?errc::invalid_graph:errc::resource_limit)&&r.common.added==1&&r.common.inputs[0].added&&r.common.merge.graphs_added==1&&r.common.merge.add_calls==1&&r.donor_batch.started&&r.donor_batch.submitted==1);
      if(fault==2)CHECK(r.donor_batch.succeeded==1&&!r.donor_batch.failed&&r.batch.started&&r.batch.submitted==2&&r.batch.failed==2);
      else if(fault==4)CHECK(r.donor_batch.succeeded==1&&r.batch.succeeded==2&&r.novelty.attempted&&r.novelty.captured&&!r.novelty.complete&&r.novelty.attempted_queries==1&&!r.novelty.completed_queries);
      else CHECK(r.donor_batch.failed==1&&!r.donor_batch.succeeded&&!r.batch.started&&r.preparations[0].status==merge_preparation_status::pending&&r.preparations[1].status==merge_preparation_status::pending);}
  }CHECK(!main.current());}
void cheap(larch3::workspace& w,memory_budget& main,const char* name,larch3::object_handle base,const larch3::resident_subdag_request* requests,size_t count){auto out=sentinel;report_type r{};error e{};
  const auto before=observe(main);const auto objects=w.object_count(),reserved=w.reserved_bytes();
  CHECK(!w.merge_subdags_final_prepared(name,base,requests,count,out,r,e)&&equal(out,sentinel)&&!r.common.added&&!r.common.published&&!r.batch.started&&!r.donor_batch.started&&
    same(before,observe(main))&&objects==w.object_count()&&reserved==w.reserved_bytes());released(r);no_stage(r);}
void resident_aliases(const char* const* paths,bool overflow){auto o=options();o.merge_donor_bytes=overflow?__UINT64_MAX__:16*mib;memory_budget main{32*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));larch3::resident_subdag_request request[]{{h.source,h.edge[0]},{h.source,h.edge[1]},{h.source,h.edge[0]}};
    if(overflow){cheap(w,main,"out",h.base,request,3);return;}
    cheap(w,main,"out",h.base,request,0);cheap(w,main,"out",h.base,request,4);cheap(w,main,"out",h.base,nullptr,1);
    cheap(w,main,"bad-name",h.base,request,3);cheap(w,main,"base",h.base,request,3);
    const larch3::resident_subdag_request wrong[]{{{},h.edge[0]}};cheap(w,main,"out",h.base,wrong,1);
    larch3::object_handle tree{},fragment{};larch3::resident_extraction_report extraction{};
    REQUIRE(w.sample("tree",h.base,1979,12,tree,e)&&w.extract_clade("fragment",tree,1,fragment,extraction,e));
    const larch3::resident_subdag_request anchored[]{{fragment,0}};cheap(w,main,"out",h.base,anchored,1);REQUIRE(w.drop_graph(fragment,e)&&w.drop_graph(tree,e));
    report_type r{};r.donors[2].source=h.source;unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);const auto before=observe(main);
    CHECK(!w.merge_subdags_final_prepared("overlap",h.base,reinterpret_cast<const larch3::resident_subdag_request*>(uintptr_t{1}),1,r.donors[2].source,r,e)&&
      e.code==errc::invalid_graph&&!memcmp(saved,&r,sizeof r)&&same(before,observe(main)));
    r.preparations[0].request=request[0];auto* name=reinterpret_cast<char*>(&r.donors[1].preparation);memcpy(name,"aliased",8);auto out=sentinel;
    REQUIRE(w.merge_subdags_final_prepared(name,h.base,&r.preparations[0].request,1,out,r,e));CHECK(r.unique_donors==1&&r.unique_preparations==1&&equal(r.donors[0].source,h.source));released(r);REQUIRE(w.drop_graph(out,e));
    REQUIRE(w.merge_subdags_final_prepared("captured",h.base,request,3,request[0].donor,r,e));CHECK(r.unique_donors==1&&r.unique_preparations==2&&!equal(request[0].donor,h.source));released(r);REQUIRE(w.drop_graph(request[0].donor,e));request[0].donor=h.source;
    while(w.object_count()<16){char held_name[24]{};snprintf(held_name,sizeof held_name,"held%llu",(unsigned long long)w.object_count());larch3::object_handle held{};REQUIRE(w.load(held_name,paths[0],held,e));}
    cheap(w,main,"full",h.base,request,3);
  }CHECK(!main.current());}
void resident_native_prefixes(const char* const* paths){auto o=options();o.merge_donor_bytes=16*mib;memory_budget main{32*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};inputs h{};REQUIRE(setup(w,paths,h,e));const larch3::resident_subdag_request good[]{{h.source,h.edge[0]},{h.source,h.edge[1]},{h.source,h.edge[0]}};
    larch3::object_handle prior{},changed{},missing{};report_type r{};REQUIRE(w.merge_subdags_final_prepared("prior",h.base,good,3,prior,r,e)&&w.load("changed",paths[2],changed,e)&&w.load("missing",paths[3],missing,e));
    const auto* owned=w.graph_view(prior,e);const auto* changed_graph=w.graph_view(changed,e);const auto* missing_graph=w.graph_view(missing,e);const auto* donor=w.graph_view(h.source,e);REQUIRE(owned&&changed_graph&&missing_graph&&donor);
    fitch_test::frozen survivor{*owned},changed_before{*changed_graph},missing_before{*missing_graph},donor_before{*donor};
    const auto changed_edge=edge_for(*changed_graph,false),missing_edge=edge_for(*missing_graph,false);REQUIRE(changed_edge!=__UINT64_MAX__&&missing_edge!=__UINT64_MAX__);
    for(unsigned attach=0;attach<2;++attach){const larch3::resident_subdag_request request[]{{h.source,h.edge[0]},{attach?missing:changed,attach?missing_edge:changed_edge},{h.source,h.edge[0]}};
      const auto current=main.current(),objects=w.object_count(),reserved=w.reserved_bytes();auto out=sentinel;
      CHECK(!w.merge_subdags_final_prepared("rejected",h.base,request,3,out,r,e)&&equal(out,sentinel)&&r.unique_donors==2&&r.unique_preparations==2&&
        r.donor_batch.succeeded==2&&r.batch.succeeded==2&&!r.common.published&&!r.common.snapshot_attempted&&!r.common.output.current_bytes&&
        main.current()==current&&w.object_count()==objects&&w.reserved_bytes()==reserved&&survivor.unchanged(*owned)&&payload(changed_before,*changed_graph)&&payload(missing_before,*missing_graph)&&payload(donor_before,*donor));released(r);
      const auto& phase=r.subdags.common;CHECK(phase.attempted&&!phase.complete&&phase.problem==e.code&&phase.problem!=errc::none);
      if(attach)CHECK(phase.staged==3&&phase.stage_attempted==3&&phase.final_prefix_nodes&&phase.attach_attempted==2&&phase.attached==1&&r.common.added==2);
      else CHECK(phase.stage_attempted==2&&phase.staged==1&&!phase.attach_attempted&&!phase.attached&&!phase.final_prefix_nodes&&r.common.added==1);
    }
    REQUIRE(w.drop_graph(h.base,e)&&w.drop_graph(h.source,e)&&w.drop_graph(changed,e)&&w.drop_graph(missing,e));
    CHECK(survivor.unchanged(*owned)&&sd::science(*owned,sd::expected(-3.5f),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){char directory[]="/tmp/ogi-shared-donor-guards-XXXXXX";if(!mkdtemp(directory))return 1;char names[4][512]{};const char* paths[4]{};
  for(unsigned i=0;i<4;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];memory_budget source{32*mib},writer{mib};graph g{};error e{};
    const auto literal=i==0?sd::base():sd::donor(i==2?1:i==3?8:0);if(!fc::emit(literal,g,native_options(source),e)||!save_native(g,paths[i],writer,e))return 1;}
  native_validation();native_borrowers(false);native_borrowers(true);resident_limits(paths,false,true);resident_limits(paths,true,true);resident_limits(paths,true,false);
  resident_limits(paths,false,true,true);resident_limits(paths,true,true,true);for(unsigned i=0;i<5;++i)resident_private_failure(paths,i);resident_aliases(paths,false);resident_aliases(paths,true);resident_native_prefixes(paths);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("shared donor guards pass: ALL-source validation/borrowed owners/QUERY/preflight CURRENT,160/-1 versus144,aliases/full16/stop/private barrier and honest native prefixes/source-free output");return failures?1:0;}
