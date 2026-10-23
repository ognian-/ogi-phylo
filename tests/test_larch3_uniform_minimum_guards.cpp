#include "counted_sampling_guard_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace cg=counted_guard_test;
namespace {
constexpr uint64_t mib=cg::mib;
using policy=minimum_sampling_policy;
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"counted minimum guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m){return {.memory=&m,.storage=storage_backend::cdra,.workers=1,.max_nodes=1024,.max_edges=4096};}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
void family(size_t choices,bool irrelevant){memory_budget survivor_memory{16*mib},scratch{16*mib};graph survivor{};error e{};
  {memory_budget source_memory{64*mib},plan_memory{16*mib},local_memory{16*mib},view_memory{16*mib};graph source{};
    REQUIRE(cg::emit(choices,irrelevant,source,options(source_memory),e)&&validate_semantics(source,options(scratch),e)&&validate_semantics_dense(source,options(scratch),e));
    fitch_test::frozen frozen{source};minimum_mutation_plan plan{};minimum_mutation_report r{};r.minimum_trees=77;
    unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);const auto before=observe(plan_memory);
    CHECK(!plan.initialize(source,options(plan_memory),static_cast<policy>(255),r,e)&&e.code==errc::invalid_graph&&
      !memcmp(saved,&r,sizeof r)&&!plan.usable()&&same(before,observe(plan_memory))&&frozen.unchanged(source));
    {memory_budget tiny{1};minimum_mutation_plan failed{};
      CHECK(!failed.initialize(source,options(tiny),policy::full_minimum_trees,r,e)&&r.attempted&&!r.prepared&&!failed.usable()&&
        !failed.source()&&!failed.memory()&&!tiny.current()&&frozen.unchanged(source));}
    {minimum_mutation_plan cancelled{};ogi::stop_source stop{};REQUIRE(stop.request_stop());
      CHECK(!cancelled.initialize(source,options(plan_memory),policy::full_minimum_trees,r,e,stop.get_token())&&
        r.attempted&&r.cancelled&&!r.prepared&&!r.dp_nodes&&!r.count_nodes&&!plan_memory.current()&&!cancelled.usable());}
    const bool overflow=choices==64&&!irrelevant;
    const bool okay=plan.initialize(source,options(plan_memory),policy::full_minimum_trees,r,e);
    if(overflow){CHECK(!okay&&e.code==errc::overflow&&r.attempted&&!r.prepared&&!r.minimum_trees&&
        r.dp_nodes==194&&r.dp_edges==257&&r.count_mark_nodes==194&&r.count_mark_edges==514&&
        r.count_payload_bytes>=8*194&&!plan.usable()&&!plan.source()&&!plan.memory()&&!plan_memory.current()&&frozen.unchanged(source));
      // A failed fresh counted plan is retryable; the old local policy has no
      // count table and can sample this mathematically oversized family.
      REQUIRE(plan.initialize(source,options(plan_memory),r,e));CHECK(plan.sampling_policy()==policy::local_edges&&
        !plan.minimum_trees()&&!r.minimum_trees&&!r.count_payload_bytes&&!r.count_nodes);
    }else{REQUIRE(okay);const uint64_t expected=irrelevant?1:uint64_t{1}<<63;
      CHECK(r.prepared&&r.policy==policy::full_minimum_trees&&r.minimum_trees==expected&&plan.minimum_trees()==expected&&
        !r.minimum_mutations&&r.count_payload_bytes>=8*source.nodes.size()&&r.count_payload_bytes==r.payload_bytes&&
        r.budget_current_bytes==plan_memory.current()&&r.budget_current_bytes>=r.payload_bytes+r.count_payload_bytes);
      if(irrelevant)CHECK(r.dp_nodes==195&&r.dp_edges==322&&r.count_mark_nodes==66&&r.count_nodes==66&&
        r.count_mark_edges==132&&r.count_edges==132&&r.count_clades==65);
      else CHECK(r.dp_nodes==191&&r.dp_edges==253&&r.count_mark_nodes==191&&r.count_nodes==191&&
        r.count_mark_edges==506&&r.count_edges==506&&r.count_clades==190);
      const auto live=plan_memory.current();minimum_mutation_report twice{};
      CHECK(!plan.initialize(source,options(plan_memory),twice,e)&&!twice.attempted&&plan.usable()&&
        plan.sampling_policy()==policy::full_minimum_trees&&plan.minimum_trees()==expected&&plan_memory.current()==live);
    }
    tree_sampler sampler{};REQUIRE(sampler.initialize(plan,e));CHECK(sampler.sampling_policy()==plan.sampling_policy());
    sampled_tree_view selected{};sampling_metrics selection{};REQUIRE(sampler.sample_view(1979,12,selected,options(view_memory),selection,e));
    CHECK(selected.sampling_policy()==plan.sampling_policy()&&selection.rng_draws==(irrelevant?0:choices));
    REQUIRE(sampler.verify_view(selected,options(scratch),e)&&sampler.materialize_view(selected,survivor,options(survivor_memory),selection,e));
    CHECK(cg::all_a(survivor,choices,scratch,e)&&frozen.unchanged(source));
    if(!overflow){minimum_mutation_plan local{};minimum_mutation_report old{};tree_sampler other{};
      REQUIRE(local.initialize(source,options(local_memory),old,e)&&other.initialize(local,e));
      CHECK(old.policy==policy::local_edges&&!old.count_payload_bytes&&!old.minimum_trees&&plan_memory.current()>local_memory.current());
      sampled_tree_view local_view{};sampling_metrics m{};REQUIRE(other.sample_view(1979,12,local_view,options(view_memory),m,e));
      sampling_validation_metrics validation{};CHECK(!sampler.verify_view(local_view,options(scratch),e,&validation)&&!validation.nodes&&
        !other.verify_view(selected,options(scratch),e,&validation)&&!validation.nodes);
      graph rejected{};CHECK(!other.materialize_view(selected,rejected,options(survivor_memory),m,e)&&!rejected.memory&&!m.selected_nodes);
    }
  }CHECK(cg::all_a(survivor,choices,scratch,e));
}
void native_admission(bool source_plan){memory_budget source_memory{32*mib},controller{16*mib};graph source{};error e{};
  REQUIRE(cg::emit(3,false,source,options(source_memory),e));minimum_mutation_plan plan{};minimum_mutation_report preparation{};
  REQUIRE(plan.initialize(source,options(source_plan?source_memory:controller),policy::full_minimum_trees,preparation,e));
  CHECK(plan.minimum_trees()==8);tree_sampler sampler{};REQUIRE(sampler.initialize(plan,e));fitch_test::frozen frozen{source};
  memory_budget memories[2]{memory_budget{16*mib},memory_budget{16*mib}};graph outputs[2]{};sampling_job jobs[2]{};
  for(unsigned i=0;i<2;++i){jobs[i].id=12+i;jobs[i].output=&outputs[i];jobs[i].options=options(memories[i]);}
  sampling_batch_options b{.memory=&controller,.workers=source_plan?4u:1u,.aggregate_owned_bytes=128*mib};sampling_executor_plan geometry{};
  REQUIRE(sampling_executor::requirements(2,b,geometry,e));const auto expected=source_memory.current()+controller.current()+32*mib+geometry.owned_bytes;
  b.aggregate_owned_bytes=expected-1;sampling_batch_metrics r{};
  CHECK(!sample_batch(sampler,1979,jobs,2,b,r,e)&&e.code==errc::resource_limit&&!outputs[0].memory&&!outputs[1].memory&&frozen.unchanged(source));
  b.aggregate_owned_bytes=expected;REQUIRE(sample_batch(sampler,1979,jobs,2,b,r,e));
  CHECK(r.succeeded==2&&r.aggregate_reserved_bytes==expected&&frozen.unchanged(source));
  for(unsigned i=0;i<2;++i)CHECK(jobs[i].sampling.rng_draws==3&&outputs[i].nodes.size()==8&&outputs[i].edges.size()==7);
}
larch3::workspace_options resident_options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;
  o.aggregate_bytes=256*mib;o.controller_bytes=o.output_bytes=16*mib;o.max_nodes=1024;o.max_edges=4096;return o;}
void unpublished(const larch3::resident_minimum_sample_report& r){CHECK(!r.common.published&&!r.common.controller.current_bytes);
  for(const auto& j:r.common.jobs)CHECK(!j.output.current_bytes);}
void resident_failure(const char* path,unsigned kind){auto o=resident_options();ogi::stop_source stop{};
  if(kind==1)o.aggregate_bytes=112*mib-1;if(kind==2)o.output_bytes=1;if(kind==3)o.cancellation=stop.get_token();
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::object_handle h{},out[4]{};REQUIRE(w.load("source",path,h,e));
    for(auto& v:out)v=h;unsigned char old_outputs[sizeof out]{};memcpy(old_outputs,out,sizeof out);
    const auto before=observe(main);larch3::resident_minimum_sample_report r{};
    if(kind==3)REQUIRE(stop.request_stop());
    CHECK(!w.sample_min_trees("result",h,1979,12,2,policy::full_minimum_trees,out,r,e)&&
      !memcmp(old_outputs,out,sizeof out)&&w.object_count()==1);unpublished(r);
    if(kind==0)CHECK(e.code==errc::overflow&&r.preparation.attempted&&!r.preparation.prepared&&
      r.preparation.count_payload_bytes&&!r.common.source_prepared&&!r.common.batch.submitted);
    if(kind==1)CHECK(e.code==errc::resource_limit&&r.common.reserved_bytes==112*mib&&!r.preparation.attempted&&same(before,observe(main)));
    if(kind==2)CHECK(e.code==errc::resource_limit&&r.preparation.prepared&&r.preparation.minimum_trees==1&&
      r.common.source_prepared&&r.common.batch.failed==2);
    if(kind==3)CHECK(r.common.cancelled&&!r.preparation.attempted&&!r.common.controller.allocations&&same(before,observe(main)));
  }CHECK(!main.current());
}
void resident_success(const char* path){auto o=resident_options();o.aggregate_bytes=112*mib;memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::object_handle h{},out[4]{};REQUIRE(w.load("source",path,h,e));out[0]=h;
    larch3::resident_minimum_sample_report r{};r.common.source=h;r.common.seed=1979;r.common.start=12;r.common.count=2;r.preparation.policy=policy::full_minimum_trees;
    // All by-value inputs can come from the report, and the source handle
    // can also be a slot in the output array that commits only on success.
    REQUIRE(w.sample_min_trees("owned",out[0],r.common.seed,r.common.start,size_t(r.common.count),r.preparation.policy,out,r,e));
    CHECK(r.common.published==2&&r.common.reserved_bytes==112*mib&&r.preparation.minimum_trees==1&&
      r.preparation.count_payload_bytes==r.preparation.payload_bytes&&!r.common.controller.current_bytes);
    const auto native_base=r.native_source_current_bytes+r.native_controller_current_bytes+32*mib;
    CHECK(r.common.batch.aggregate_reserved_bytes>native_base); // Runtime roots are also admitted ONCE.
    REQUIRE(w.drop_graph(h,e));for(unsigned i=0;i<2;++i){const auto* g=w.graph_view(out[i],e);REQUIRE(g);CHECK(cg::all_a(*g,64,scratch,e));}
  }CHECK(!main.current()&&!scratch.current());
}
void resident_cheap(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,resident_options()};larch3::object_handle h{},out[4]{};REQUIRE(w.load("source",path,h,e));
    larch3::resident_minimum_sample_report r{};r.preparation.minimum_trees=77;unsigned char bytes[sizeof r]{};memcpy(bytes,&r,sizeof r);
    const auto before=observe(main);CHECK(!w.sample_min_trees("x",h,1979,12,2,static_cast<policy>(255),out,r,e)&&
      e.code==errc::invalid_graph&&!memcmp(bytes,&r,sizeof r)&&same(before,observe(main)));
    larch3::object_handle held[15]{};for(unsigned i=0;i<15;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto full=observe(main);CHECK(!w.sample_min_trees("x",h,1979,12,2,policy::full_minimum_trees,out,r,e)&&
      !r.preparation.attempted&&!r.common.published&&w.object_count()==16&&same(full,observe(main)));
  }CHECK(!main.current());
}
} // namespace
int main(){family(63,false);family(64,false);family(64,true);native_admission(false);native_admission(true);
  char directory[]="/tmp/ogi-counted-minimum-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{64*mib},writer{8*mib};graph g{};error e{};
    if(!cg::emit(64,bool(i),g,options(source),e)||!save_native(g,paths[i],writer,e))return 1;}
  resident_failure(paths[0],0);resident_failure(paths[1],1);resident_failure(paths[1],2);resident_failure(paths[1],3);
  resident_success(paths[1]);resident_cheap(paths[1]);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("exact64 minimum guards pass: real2^63/2^64, irrelevant nonoptimal overflow, quotas/policy/reinit/views/CURRENT/admission/aliases/stops/ALLNONE/source-free");return failures?1:0;
}
