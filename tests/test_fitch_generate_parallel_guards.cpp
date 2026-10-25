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
void check(bool value,int line){if(!value){fprintf(stderr,"parallel Fitch generation guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
// Six sites grouped in pairs: source bounds4/4/6, actual optimum journals2/2/0.
// A GLOBAL cap4 permits capacities4/4/4; cap3 completes each lane but rejects SUM4.
bool skew(graph& g,const load_options& o,error& e){constexpr int32_t sites[]{1,2,16,17,31,37};
  if(!g.initialize({.nodes=4,.edges=3,.mutations=14,.alleles=14,.strings=39,.samples=2},o,e))return false;
  for(unsigned p=0;p<37;++p)g.strings[p]='A';g.strings[37]='a';g.strings[38]='b';g.reference_sequence={0,37};g.samples[0]={37,1};g.samples[1]={38,1};
  for(unsigned n=2;n<4;++n){g.nodes[n].samples_begin=n-2;g.nodes[n].sample_count=1;g.nodes[n].compat_sample_present=true;g.nodes[n].compat_sample=g.samples[n-2];}
  const auto value=[](unsigned n,unsigned p){return n==1||(n==2&&p<4)?1:0;};uint64_t at{};
  for(unsigned i=0;i<3;++i){const unsigned parent=i?1:0,child=i+1;auto& edge=g.edges[i];edge={.parent=parent,.child=child,.clade=i==2?1u:0u,.mutation_begin=at,.weight=i?float(i+1):-0.0f};
    for(unsigned p=0;p<6;++p){const auto a=value(parent,p),b=value(child,p);if(a==b)continue;g.mutations[at]={.position=sites[p],.parent=a,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=b;++edge.mutation_count;}}
  return at==14&&finalize_graph(g,o,e);}
struct scratch {memory_budget memory[4]{memory_budget{mib},memory_budget{mib},memory_budget{mib},memory_budget{mib}};
  fitch_generate_lane lanes[4]{};fitch_verify_lane verification[4]{};scratch(){reset();}void reset(){for(unsigned i=0;i<4;++i){lanes[i]={.memory=&memory[i]};verification[i]={.memory=&memory[i]};}}
  void drained(){for(unsigned i=0;i<4;++i)CHECK(lanes[i].status!=fitch_job_status::running&&verification[i].status!=fitch_job_status::running&&!memory[i].current()&&!memory[i].scratch_current());}
};
sampling_batch_options executor_options(memory_budget& controller){sampling_batch_options o{};o.memory=&controller;o.workers=4;o.aggregate_owned_bytes=128*mib;return o;}
fitch_options algorithm(uint64_t cap,fitch_genome_access access){return {.tile_sites=2,.genome_access=access,.emission=fitch_emission::transition_journal,.max_journal_entries=cap};}
void cap_and_reuse(){memory_budget source_memory{room},controller{room};error e{};
  {graph source{};load_options so{.memory=&source_memory};REQUIRE(skew(source,so,e));tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));
    sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(controller),e));fitch_test::frozen saved{source};scratch s{};const auto held=controller.current();
    constexpr fitch_genome_access policies[]{fitch_genome_access::point,fitch_genome_access::stream,fitch_genome_access::stream_events,fitch_genome_access::stream_bulk};constexpr uint64_t caps[]{0,3,4};
    for(auto access:policies)for(auto cap:caps){memory_budget output_memory{room};
      {graph output{};s.reset();sampling_fitch_generation_metrics m{};load_options oo{.memory=&output_memory};
        const bool okay=executor.run_fitch_generation(owner,output,oo,algorithm(cap,access),s.lanes,4,m,e);CHECK(okay==(cap==4)&&m.started&&m.prepared&&m.lanes==4&&m.active_lanes==3&&m.submitted==3);
        CHECK(m.output_limit_bytes==room&&s.lanes[0].first_tile==0&&s.lanes[1].first_tile==1&&s.lanes[2].first_tile==2&&!s.lanes[3].tile_count&&!s.memory[3].allocation_count());
        if(cap){CHECK(m.lanes_completed&&!m.failed&&m.succeeded==3);const uint64_t bounds[]{4,4,6},entries[]{2,2,0};uint64_t capacities{},actual{};
          for(unsigned i=0;i<3;++i){const auto& g=s.lanes[i].generation;const auto capacity=bounds[i]<cap?bounds[i]:cap;
            CHECK(g.source_score==bounds[i]&&g.journal.limit==cap&&g.journal.capacity==capacity&&g.journal.entries==entries[i]&&g.score==entries[i]);capacities+=g.journal.capacity;actual+=g.journal.entries;}
          CHECK(actual==4&&capacities==(cap==4?12u:9u)&&capacities>cap&&capacities<=14);}
        if(cap==4){uint64_t score{},ua{};CHECK(m.completed&&output.finalized&&output.mutations.size()==4&&m.generation.source_score==14&&m.generation.source_ua_score==6&&
            m.generation.score==4&&!m.generation.ua_score&&fitch_test::exact(source,output,score,ua,e)&&score==4&&!ua);}
        else CHECK(!m.completed&&e.code==errc::resource_limit&&!output.memory&&!output.finalized&&!output.nodes.size()&&!output_memory.current()&&!output_memory.allocation_count());
        if(!cap)CHECK(!m.lanes_completed&&m.failed);s.drained();CHECK(saved.unchanged(source)&&controller.current()==held);
      }CHECK(!output_memory.current()&&!output_memory.scratch_current());}
  }CHECK(!source_memory.current()&&!controller.current());}
void sequential_phase_sharing(unsigned generation_lanes,unsigned verification_lanes,bool serial){memory_budget source_memory{room},controller{room},work_memory{room},output_memory{room};error e{};
  {graph source{},projection{},output{};load_options so{.memory=&source_memory};REQUIRE(skew(source,so,e));working_tree tree{};REQUIRE(tree.initialize(source,{.memory=&work_memory},e));
    sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(controller),e));scratch s{};working_fitch_job job{.id=1979,.input=&tree,.memory=&output_memory,
      .options={.memory=&output_memory},.algorithm=algorithm(4,fitch_genome_access::stream_bulk),.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&output};
    if(serial)job.algorithm.emission=fitch_emission::two_pass;sampling_spr_batch_metrics m{};fitch_test::frozen saved{source};
    REQUIRE(executor.run_working_fitch(&job,1,serial?nullptr:s.lanes,generation_lanes,s.verification,verification_lanes,m,e));
    CHECK(job.status==sampling_job_status::succeeded&&m.succeeded==1&&!m.failed&&job.score==4&&!job.ua_score&&output.finalized&&saved.unchanged(source)&&!tree.trial_pending()&&!tree.metrics.trial_committed);
    if(serial)CHECK(!job.parallel_generation.started);else CHECK(job.parallel_generation.completed&&job.parallel_generation.lanes_completed&&job.parallel_generation.lanes==generation_lanes);
    if(verification_lanes>1)CHECK(job.parallel_verification.completed&&job.parallel_verification.lanes==verification_lanes);else CHECK(!job.parallel_verification.started);
    s.drained();
  }CHECK(!source_memory.current()&&!controller.current()&&!work_memory.current()&&!output_memory.current());}
void exact_task_admission(bool enough){memory_budget source_memory{room},controller{room},output_memory{room};error e{};
  {graph source{},output{};load_options so{.memory=&source_memory},oo{.memory=&output_memory};REQUIRE(skew(source,so,e));tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));
    auto options=executor_options(controller);sampling_executor_plan plan{};REQUIRE(sampling_executor::requirements(4,options,plan,e));
    // Retained6*i32 sites and3*u64 edge counts, each with16B header:80B.
    const auto task=source_memory.current()+plan.owned_bytes+room+4*mib+80;options.aggregate_owned_bytes=task-uint64_t(!enough);
    sampling_executor executor{};REQUIRE(executor.initialize(4,options,e));CHECK(controller.current()==plan.owned_bytes);fitch_test::frozen saved{source};scratch s{};sampling_fitch_generation_metrics m{};
    CHECK(executor.run_fitch_generation(owner,output,oo,algorithm(4,fitch_genome_access::stream_bulk),s.lanes,4,m,e)==enough&&m.started&&m.prepared);
    CHECK(m.aggregate_reserved_bytes==task&&m.controller_current_bytes==plan.owned_bytes+80&&m.output_limit_bytes==room);
    if(enough)CHECK(m.completed);else CHECK(e.code==errc::resource_limit&&!m.submitted&&!output.memory&&!output_memory.current()&&!output_memory.allocation_count());
    s.drained();CHECK(saved.unchanged(source)&&controller.current()==plan.owned_bytes);
  }CHECK(!source_memory.current()&&!controller.current()&&!output_memory.current());}
void cheap_roles(){memory_budget source_memory{room},controller{room},output_memory{room},huge{__UINT64_MAX__};error e{};
  {graph source{};load_options so{.memory=&source_memory};REQUIRE(skew(source,so,e));tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));
    sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(controller),e));fitch_test::frozen saved{source};
    for(unsigned variant=0;variant<17;++variant){graph output{};scratch s{};auto* rows=s.lanes;size_t count=4;load_options oo{.memory=&output_memory};auto a=algorithm(4,fitch_genome_access::stream_bulk);const tree_fitch* selected=&owner;
      if(variant==0)count=0;if(variant==1)count=65;if(variant==2)rows=nullptr;if(variant==3)s.lanes[0].memory=nullptr;
      if(variant==4)s.lanes[0].memory=&source_memory;if(variant==5)s.lanes[0].memory=&controller;if(variant==6)s.lanes[0].memory=&output_memory;
      if(variant==7)s.lanes[1].memory=s.lanes[0].memory;if(variant==8)s.lanes[0].status=fitch_job_status::running;
      if(variant==9)a.emission=fitch_emission::two_pass;if(variant==10)s.lanes[3].memory=&huge;
      if(variant==13)oo.memory=&source_memory;if(variant==14)oo.memory=&controller;if(variant==15)oo.memory=s.lanes[0].memory;
      if(variant==16)selected=reinterpret_cast<const tree_fitch*>(&output);
      sampling_fitch_generation_metrics m{};m.lanes=91;uint8_t lanes_before[sizeof s.lanes]{},before[sizeof m]{},graph_before[sizeof output]{};
      memcpy(lanes_before,s.lanes,sizeof s.lanes);memcpy(before,&m,sizeof m);memcpy(graph_before,&output,sizeof output);const auto held=observe(controller);
      error external{errc::io,73,"sentinel"};error* err=&external;if(variant==11)err=&s.lanes[0].problem;if(variant==12)err=reinterpret_cast<error*>(&m);
      CHECK(!executor.run_fitch_generation(*selected,output,oo,a,rows,count,m,*err)&&!memcmp(lanes_before,s.lanes,sizeof s.lanes)&&!memcmp(before,&m,sizeof m)&&
        !memcmp(graph_before,&output,sizeof output)&&same(held,observe(controller))&&saved.unchanged(source)&&!output_memory.current()&&!output_memory.allocation_count());
    }
  }CHECK(!source_memory.current()&&!controller.current());}
void quota_siblings_and_reuse(){memory_budget source_memory{room},controller{room},output_memory{room},tiny{1};error e{};
  {graph source{};load_options so{.memory=&source_memory};REQUIRE(skew(source,so,e));tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));sampling_executor executor{};
    REQUIRE(executor.initialize(4,executor_options(controller),e));fitch_test::frozen saved{source};scratch s{};sampling_fitch_generation_metrics m{};const auto held=controller.current();
    {graph output{};s.lanes[1].memory=&tiny;CHECK(!executor.run_fitch_generation(owner,output,{.memory=&output_memory},algorithm(4,fitch_genome_access::stream_bulk),s.lanes,4,m,e)&&m.failed&&
        m.succeeded+m.failed+m.cancelled_lanes==m.active_lanes&&s.lanes[0].status==fitch_job_status::succeeded&&!output.memory&&!output_memory.allocation_count());
      CHECK(!tiny.current()&&!tiny.scratch_current());s.drained();}
    {graph output{};s.reset();CHECK(!executor.run_fitch_generation(owner,output,{.memory=&tiny},algorithm(4,fitch_genome_access::stream_bulk),s.lanes,4,m,e)&&
        m.lanes_completed&&!m.completed&&e.code==errc::resource_limit&&!output.finalized);s.drained();}
    {graph output{};s.reset();REQUIRE(executor.run_fitch_generation(owner,output,{.memory=&output_memory},algorithm(4,fitch_genome_access::stream_bulk),s.lanes,4,m,e));s.drained();}
    CHECK(saved.unchanged(source)&&controller.current()==held);
  }CHECK(!source_memory.current()&&!controller.current()&&!output_memory.current()&&!tiny.current());}
void cancellation(){memory_budget source_memory{room},controller{room},output_memory{room};error e{};ogi::stop_source stop{};
  {graph source{},output{};load_options so{.memory=&source_memory};REQUIRE(skew(source,so,e));tree_fitch owner{};REQUIRE(owner.initialize(source,so,e));auto o=executor_options(controller);o.cancellation=stop.get_token();
    sampling_executor executor{};REQUIRE(executor.initialize(4,o,e));fitch_test::frozen saved{source};scratch s{};sampling_fitch_generation_metrics m{};const auto held=controller.current();
    REQUIRE(stop.request_stop());CHECK(!executor.run_fitch_generation(owner,output,{.memory=&output_memory},algorithm(4,fitch_genome_access::stream_bulk),s.lanes,4,m,e)&&
      m.cancelled&&!m.started&&!m.prepared&&!m.submitted&&e.code==errc::unsupported&&!output.memory&&!output_memory.allocation_count());
    s.drained();CHECK(saved.unchanged(source)&&controller.current()==held);
  }CHECK(!source_memory.current()&&!controller.current()&&!output_memory.current());}
void working_role_rejections(){memory_budget source_memory{room},controller{room},work_memory{room},output_memory{room};error e{};
  {graph source{},projection{},output{};load_options so{.memory=&source_memory};REQUIRE(skew(source,so,e));working_tree tree{};REQUIRE(tree.initialize(source,{.memory=&work_memory},e));
    sampling_executor executor{};REQUIRE(executor.initialize(4,executor_options(controller),e));fitch_test::frozen saved{source};
    for(unsigned variant=0;variant<8;++variant){scratch s{};auto* v=s.verification;working_fitch_job job{.id=1979,.input=&tree,.memory=&output_memory,.options={.memory=&output_memory},
        .algorithm=algorithm(4,fitch_genome_access::stream_bulk),.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&output};
      if(variant==0)job.input=reinterpret_cast<const working_tree*>(&job);if(variant==1)job.output=reinterpret_cast<graph*>(&tree);
      if(variant==2)v=reinterpret_cast<fitch_verify_lane*>(s.lanes);if(variant==3)s.lanes[1].memory=s.lanes[0].memory;
      if(variant==4)s.verification[1].memory=s.verification[0].memory;if(variant==5){job.memory=s.lanes[0].memory;job.options.memory=job.memory;}
      sampling_spr_batch_metrics m{};m.submitted=91;uint8_t jb[sizeof job]{},gb[sizeof s.lanes]{},vb[sizeof s.verification]{},mb[sizeof m]{},tb[sizeof tree]{};
      memcpy(jb,&job,sizeof job);memcpy(gb,s.lanes,sizeof s.lanes);memcpy(vb,s.verification,sizeof s.verification);memcpy(mb,&m,sizeof m);memcpy(tb,&tree,sizeof tree);const auto held=observe(controller);
      error external{};error* err=&external;if(variant==6)err=&s.lanes[0].problem;if(variant==7)err=&s.verification[0].problem;
      CHECK(!executor.run_working_fitch(&job,1,s.lanes,4,v,4,m,*err)&&!memcmp(jb,&job,sizeof job)&&!memcmp(gb,s.lanes,sizeof s.lanes)&&!memcmp(vb,s.verification,sizeof s.verification)&&
        !memcmp(mb,&m,sizeof m)&&!memcmp(tb,&tree,sizeof tree)&&same(held,observe(controller))&&saved.unchanged(source)&&!output.memory&&!projection.memory&&!output_memory.allocation_count());}
  }CHECK(!source_memory.current()&&!controller.current()&&!work_memory.current()&&!output_memory.current());}
} // namespace
int main(){cap_and_reuse();exact_task_admission(false);exact_task_admission(true);cheap_roles();quota_siblings_and_reuse();cancellation();working_role_rejections();
  sequential_phase_sharing(4,2,false);sequential_phase_sharing(2,4,false);sequential_phase_sharing(1,4,true);sequential_phase_sharing(1,1,true);
  if(!failures)puts("parallel Fitch generation guards passed: actual global journal cap/skew before OUTPUT, owner proof, postprepare all-lane admission, quota/cancel/fulljoin/reuse and sequential G/V budget aliasing only");return failures?1:0;}
