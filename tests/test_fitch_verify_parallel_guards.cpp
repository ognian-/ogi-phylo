#include "fitch_fixture.hpp"
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,room=32*mib;
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"parallel Fitch verify guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
// One chain then a C/G fork. Active sites2/17/31 straddle width2 tiles.
// Both ancestors optimally choose C. Leaves and all payload stay identical.
bool fixture(graph& g,const load_options& o,error& e,bool assigned,unsigned fault=0,bool zero=false,bool reference_tie=false,unsigned extra_edge=~0u){
  const auto value=[&](uint64_t n,int32_t p){const bool active=p==2||p==17||p==31;
    if(!zero&&active){if(n==3)return 1;if(n==4)return reference_tie?0:2;if(assigned&&(n==1||n==2)&&!(fault==1&&n==1)&&!(fault==3&&n==2))return 1;}
    if(assigned&&(n==1||n==2)&&((fault==2&&n==1&&(p==1||p==16||p==37))||
        (fault==4&&n==1&&p==37)))return 1;return 0;};
  const uint64_t parents[]{0,1,2,2,1},children[]{1,2,3,4,5};const unsigned nodes=fault==3?6:5,edges=nodes-1;uint64_t changes{};
  for(unsigned i=0;i<edges;++i)for(int32_t p=1;p<=37;++p)changes+=value(parents[i],p)!=value(children[i],p)||(i==extra_edge&&p==2);
  if(!g.initialize({.nodes=nodes,.edges=edges,.mutations=changes,.alleles=changes,.strings=38,.samples=nodes-3},o,e))return false;
  for(unsigned p=0;p<37;++p)g.strings[p]='A';g.strings[37]='x';g.reference_sequence={0,37};for(unsigned i=0;i<nodes-3;++i)g.samples[i]={37,1};
  for(unsigned n=0;n<nodes;++n){g.nodes[n].source_id=100+n;if(n>=3){g.nodes[n].samples_begin=n-3;g.nodes[n].sample_count=1;}}
  uint64_t at{};for(unsigned i=0;i<edges;++i){auto& edge=g.edges[i];edge={.source_id=int64_t(i+70),.parent=parents[i],.child=children[i],.clade=i>=3?1u:0u,.mutation_begin=at,.weight=i?float(i+1):-0.0f};
    for(int32_t p=1;p<=37;++p){const auto a=value(parents[i],p),b=value(children[i],p);if(a==b&&!(i==extra_edge&&p==2))continue;
      g.mutations[at]={.position=p,.parent=a,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=b;++edge.mutation_count;}}
  return finalize_graph(g,o,e);
}
struct lanes {memory_budget memory[4]{memory_budget{mib},memory_budget{mib},memory_budget{mib},memory_budget{mib}};
  fitch_verify_lane row[4]{};lanes(){reset();}void reset(){for(unsigned i=0;i<4;++i)row[i]={.memory=&memory[i]};}
  void drained(){for(unsigned i=0;i<4;++i)CHECK(row[i].status!=fitch_job_status::running&&!memory[i].current()&&!memory[i].scratch_current());}
};
sampling_batch_options executor_options(memory_budget& control){sampling_batch_options o{};o.memory=&control;o.workers=4;o.aggregate_owned_bytes=128*mib;return o;}
bool verify(sampling_executor& executor,memory_budget& control,const tree_fitch& owner,const graph& candidate,lanes& l,size_t count,
            sampling_fitch_verification_metrics& m,error& e,fitch_genome_access access=fitch_genome_access::stream_bulk){
  load_options o{.memory=&control};return executor.run_fitch_verification(owner,candidate,o,{.tile_sites=2,.genome_access=access},l.row,count,m,e);}
void reuse_and_failures(){memory_budget source_memory{room},candidate_memory{room},control{room};error e{};
  {graph source{},candidate{};load_options so{.memory=&source_memory},co{.memory=&candidate_memory};REQUIRE(fixture(source,so,e,false)&&fixture(candidate,co,e,true));
    tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(control),e));
    fitch_test::frozen a{source},b{candidate};lanes l{};sampling_fitch_verification_metrics m{};const auto held=control.current();
    REQUIRE(verify(executor,control,owner,candidate,l,4,m,e));CHECK(m.started&&m.prepared&&m.completed&&m.lanes==4&&m.active_lanes==2&&m.submitted==2&&m.succeeded==2&&
      !m.failed&&!m.cancelled&&m.validation.nodes==5&&m.validation.edges==4&&m.validation.active_sites==3&&m.validation.score==6&&m.validation.ua_score==3&&
      m.validation.node_site_cells==15&&m.validation.edge_site_cells==12);
    CHECK(l.row[0].first_tile==0&&l.row[0].tile_count==1&&l.row[1].first_tile==1&&l.row[1].tile_count==1);
    for(unsigned i=2;i<4;++i)CHECK(!l.row[i].tile_count&&!l.memory[i].allocation_count());l.drained();CHECK(a.unchanged(source)&&b.unchanged(candidate)&&control.current()==held);
    memory_budget tiny{1};l.reset();l.row[1].memory=&tiny;CHECK(!verify(executor,control,owner,candidate,l,4,m,e)&&m.prepared&&!m.completed&&m.failed&&e.code==errc::resource_limit);
    CHECK(m.succeeded+m.failed+m.cancelled_lanes==m.active_lanes&&l.row[0].status==fitch_job_status::succeeded&&!tiny.current()&&!tiny.scratch_current());l.drained();
    l.reset();REQUIRE(verify(executor,control,owner,candidate,l,4,m,e));l.drained();CHECK(a.unchanged(source)&&b.unchanged(candidate)&&control.current()==held);
  }CHECK(!source_memory.current()&&!candidate_memory.current()&&!control.current());}
void wrong_owners(){constexpr fitch_genome_access policies[]{fitch_genome_access::point,fitch_genome_access::stream,fitch_genome_access::stream_events,fitch_genome_access::stream_bulk};
  constexpr unsigned counts[]{1,4};for(unsigned variant=0;variant<8;++variant){memory_budget source_memory{room},candidate_memory{room},control{room};error e{};
    {graph source{},candidate{};load_options so{.memory=&source_memory},co{.memory=&candidate_memory};const bool zero=variant==5,tie=variant==6;
      REQUIRE(fixture(source,so,e,false,variant==7?3:0,zero,tie));const unsigned fault=variant==0||variant==4?1:variant==1?2:variant==5?4:variant==7?3:0;
      REQUIRE(fixture(candidate,co,e,true,fault,zero,tie,variant==2?1:variant==4?0:~0u));
      if(variant==3)candidate.nodes[candidate.root].genome=candidate.nodes[1].genome;
      if(variant!=3)REQUIRE(validate_semantics(candidate,co,e));
      if(variant==7){memory_budget oracle{room};buffer<int32_t> values{oracle,true};uint64_t score{},ua{},expected{},actual{};
        REQUIRE(fitch_test::oracle(source,values,score,ua,e));for(uint64_t n=0;n<6;++n){actual+=candidate.nodes[n].genome.count;
          for(unsigned p=0;p<37;++p)expected+=values[size_t(n*37+p)]!=0;}
        CHECK(actual==9&&expected==9&&!candidate.nodes[2].genome.count&&candidate.nodes[1].genome.count==3);}
      tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(control),e));
      fitch_test::frozen a{source},b{candidate};lanes l{};sampling_fitch_verification_metrics m{};
      for(auto access:policies){error first{};for(auto count:counts){l.reset();CHECK(!verify(executor,control,owner,candidate,l,count,m,e,access)&&e.code==errc::invalid_graph&&!m.completed);
          if(count==1)first=e;else CHECK(e.code==first.code&&e.offset==first.offset&&!strcmp(e.message,first.message));
          if(variant==0||variant==2||variant==4||variant==6||variant==7)CHECK(m.prepared);else CHECK(!m.prepared&&!m.submitted);
          if(variant==0||variant==2||variant==4)CHECK(e.offset==1);
          const bool events=access==fitch_genome_access::stream_events||access==fitch_genome_access::stream_bulk;
          if(variant==0||variant==4)CHECK(!strcmp(e.message,events?"Fitch output nonreference event differs from optimum assignment":"Fitch output violates deterministic optimum assignment"));
          if(variant==2)CHECK(!strcmp(e.message,"Fitch output has extra endpoint mutations"));
          if(variant==6)CHECK(e.offset==(events?2u:1u));
          if(variant==6&&events)CHECK(!strcmp(e.message,"Fitch output is missing an endpoint mutation"));
          if(variant==7)CHECK(e.offset==(events?2u:1u));
          l.drained();CHECK(a.unchanged(source)&&b.unchanged(candidate));}}
    }CHECK(!source_memory.current()&&!candidate_memory.current()&&!control.current());}
}
void aggregate(bool enough,bool shared_current){memory_budget source_memory{room},candidate_memory{room},control{room};error e{};
  {graph source{},candidate{};load_options so{.memory=&source_memory},co{.memory=shared_current?&source_memory:&candidate_memory};
    REQUIRE(fixture(source,so,e,false)&&fixture(candidate,co,e,true));tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));
    auto o=executor_options(control);sampling_executor_plan plan{};REQUIRE(sampling_executor::requirements(4,o,plan,e));
    // Three retained int32 sites plus one16-byte allocation header survive global prepare.
    const auto exact=source_memory.current()+(shared_current?0:candidate_memory.current())+plan.owned_bytes+4*mib+28;
    o.aggregate_owned_bytes=exact-uint64_t(!enough);sampling_executor executor{};REQUIRE(executor.initialize(4,o,e));CHECK(control.current()==plan.owned_bytes);
    fitch_test::frozen a{source},b{candidate};lanes l{};sampling_fitch_verification_metrics m{};const auto held=control.current();
    CHECK(verify(executor,control,owner,candidate,l,4,m,e)==enough);
    CHECK(m.aggregate_reserved_bytes==exact&&m.controller_current_bytes==held+28);
    if(enough)CHECK(m.completed&&m.active_lanes==2);else CHECK(e.code==errc::resource_limit&&m.started&&m.prepared&&!m.submitted);
    l.drained();CHECK(control.current()==held&&a.unchanged(source)&&b.unchanged(candidate));
  }CHECK(!source_memory.current()&&!candidate_memory.current()&&!control.current());}
void preflight(){memory_budget source_memory{room},candidate_memory{room},control{room},other{room},huge{__UINT64_MAX__};error e{};
  {graph source{},candidate{};load_options so{.memory=&source_memory},co{.memory=&candidate_memory};REQUIRE(fixture(source,so,e,false)&&fixture(candidate,co,e,true));
    tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(control),e));
    fitch_test::frozen a{source},b{candidate};for(unsigned variant=0;variant<14;++variant){lanes l{};auto* rows=l.row;size_t count=4;load_options requested{.memory=&control};
      if(variant==0)count=0;if(variant==1)count=65;if(variant==2)rows=nullptr;if(variant==3)l.row[0].memory=nullptr;
      if(variant==4)l.row[0].memory=&source_memory;if(variant==5)l.row[0].memory=&candidate_memory;if(variant==6)l.row[0].memory=&control;
      if(variant==7)l.row[1].memory=l.row[0].memory;if(variant==8)l.row[0].status=fitch_job_status::running;
      if(variant==9)requested.memory=&other;if(variant==10)l.row[3].memory=&huge;
      sampling_fitch_verification_metrics m{};m.lanes=99;uint8_t saved[sizeof(l.row)]{},report[sizeof(m)]{};memcpy(saved,l.row,sizeof(saved));memcpy(report,&m,sizeof(m));
      const auto before=observe(control);error outside{errc::io,91,"sentinel"};error* output=&outside;if(variant==11)output=&l.row[0].problem;if(variant==12)output=reinterpret_cast<error*>(&m);
      if(variant==13)output=reinterpret_cast<error*>(&source_memory);
      CHECK(!executor.run_fitch_verification(owner,candidate,requested,{.tile_sites=2},rows,count,m,*output));
      CHECK(!memcmp(saved,l.row,sizeof(saved))&&!memcmp(report,&m,sizeof(m))&&same(before,observe(control))&&a.unchanged(source)&&b.unchanged(candidate));
      if(variant<8)CHECK(outside.code==errc::io&&outside.offset==91&&!strcmp(outside.message,"sentinel"));
      if(variant>=8&&variant<=10)CHECK(outside.code==(variant==10?errc::overflow:errc::invalid_graph));
      for(auto& memory:l.memory)CHECK(!memory.current()&&!memory.allocation_count());}
  }CHECK(!source_memory.current()&&!candidate_memory.current()&&!control.current());}
void cancellation(){memory_budget source_memory{room},candidate_memory{room},control{room};error e{};ogi::stop_source stop{};
  {graph source{},candidate{};load_options so{.memory=&source_memory},co{.memory=&candidate_memory};REQUIRE(fixture(source,so,e,false)&&fixture(candidate,co,e,true));
    tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));auto o=executor_options(control);o.cancellation=stop.get_token();sampling_executor executor{};
    REQUIRE(executor.initialize(4,o,e));fitch_test::frozen a{source},b{candidate};lanes l{};sampling_fitch_verification_metrics m{};const auto held=control.current();
    REQUIRE(stop.request_stop());CHECK(!verify(executor,control,owner,candidate,l,4,m,e)&&e.code==errc::unsupported&&!m.completed&&m.cancelled&&!m.started&&!m.prepared&&!m.submitted);
    l.drained();CHECK(a.unchanged(source)&&b.unchanged(candidate)&&control.current()==held);
  }CHECK(!source_memory.current()&&!candidate_memory.current()&&!control.current());}
void candidate_controller(){memory_budget source_memory{room},control{room};error e{};
  {graph source{},candidate{};load_options so{.memory=&source_memory},co{.memory=&control};REQUIRE(fixture(source,so,e,false)&&fixture(candidate,co,e,true));
    tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(control),e));
    fitch_test::frozen a{source},b{candidate};lanes l{};sampling_fitch_verification_metrics m{};const auto held=control.current();
    REQUIRE(verify(executor,control,owner,candidate,l,4,m,e));bool bytes=fitch_test::frozen::size(candidate)==b.count;if(bytes)b.transfer(candidate,nullptr,bytes);
    CHECK(bytes&&!memcmp(&b.metrics,&candidate.metrics,sizeof(b.metrics))&&!memcmp(&b.genomes,&candidate.genome_storage.metrics(),sizeof(b.genomes))&&
      a.unchanged(source)&&control.current()==held&&m.aggregate_reserved_bytes==source_memory.current()+held+4*mib+28);l.drained();
  }CHECK(!source_memory.current()&&!control.current());}
} // namespace
void working_roles(){memory_budget source_memory{room},control{room},work[2]{memory_budget{room},memory_budget{room}},score[2]{memory_budget{room},memory_budget{room}};error e{};
  {graph source{};load_options so{.memory=&source_memory};REQUIRE(fitch_test::fixture(source,so,e));working_tree trees[2]{};graph projected[2]{},output[2]{};
    // Fitch permits duplicate names; make only the duplicated WORK identity distinct.
    source.samples[1]={17,3};source.nodes[3].compat_sample=source.samples[1];
    for(unsigned i=0;i<2;++i)REQUIRE(trees[i].initialize(source,{.memory=&work[i]},e));sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(control),e));
    fitch_test::frozen source_before{source};for(unsigned variant=0;variant<5;++variant){working_fitch_job jobs[2]{};for(unsigned i=0;i<2;++i)
        jobs[i]={.id=91+i,.input=&trees[i],.memory=&score[i],.options={.memory=&score[i]},.mode=working_fitch_mode::compact_snapshot,.projection=&projected[i],.output=&output[i]};
      if(variant<2)jobs[0].input=reinterpret_cast<const working_tree*>(&jobs[variant]);
      if(variant==2)jobs[0].output=reinterpret_cast<graph*>(&trees[0]);if(variant==3)jobs[0].projection=jobs[1].output;
      if(variant==4)jobs[0].memory=reinterpret_cast<memory_budget*>(&jobs[1]);
      lanes l{};sampling_spr_batch_metrics m{};m.submitted=99;uint8_t job_bytes[sizeof jobs]{},lane_bytes[sizeof l.row]{},metrics[sizeof m]{},tree_bytes[sizeof trees]{};
      memcpy(job_bytes,jobs,sizeof jobs);memcpy(lane_bytes,l.row,sizeof l.row);memcpy(metrics,&m,sizeof m);memcpy(tree_bytes,trees,sizeof trees);const auto held=observe(control);
      CHECK(!executor.run_working_fitch(jobs,2,l.row,4,m,e)&&!memcmp(job_bytes,jobs,sizeof jobs)&&!memcmp(lane_bytes,l.row,sizeof l.row)&&
        !memcmp(metrics,&m,sizeof m)&&!memcmp(tree_bytes,trees,sizeof trees)&&same(held,observe(control))&&source_before.unchanged(source));
      for(unsigned i=0;i<2;++i)CHECK(!score[i].current()&&!output[i].finalized&&!projected[i].finalized);}
  }CHECK(!source_memory.current()&&!control.current()&&!work[0].current()&&!work[1].current()&&!score[0].current()&&!score[1].current());}
int main(){reuse_and_failures();wrong_owners();aggregate(false,false);aggregate(true,false);aggregate(false,true);aggregate(true,true);preflight();cancellation();candidate_controller();working_roles();
  if(!failures)puts("parallel Fitch verifier guards passed: per-owner missing/extra/UA/zero-count/no-op, deterministic tile-before-EOF, equal-global-count wrong owners, exact/all-lane/deduplicated admission, aliases, quota siblings joined, reuse and immutable owners");
  return failures?1:0;}
