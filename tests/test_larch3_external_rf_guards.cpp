#include "rf_sampling_fixture.hpp"
#include "optimizer_source_fixture.hpp"
#include "counted_sampling_guard_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace rf=rf_sampling_test; namespace os=optimizer_source_test; namespace cg=counted_guard_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using objective=rf_sampling_objective; using policy=minimum_sampling_policy;
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"external RF guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& memory){return rf::options(memory);}
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool handle(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool prepare(rf_sampling_plan& plan,const graph& source,const graph& reference,memory_budget& memory,rf_sampling_report& report,error& e,objective which=objective::maximum_sum){return plan.initialize(source,reference,options(memory),which,policy::full_optimal_trees,report,e);}

void native_guards(){memory_budget sm{32*mib},rm{32*mib},pm{32*mib},lowm{32*mib},output{32*mib},scratch{16*mib};error e{};
  {graph source{},reference{};REQUIRE(rf::emit(rf::enriched(),source,options(sm),e)&&rf::emit(os::tree(false),reference,options(rm),e));fitch_test::frozen fs{source},fr{reference};rf_sampling_plan high{};rf_sampling_report prepared{};REQUIRE(prepare(high,source,reference,pm,prepared,e));CHECK(prepared.prepared&&prepared.separate_reference&&!prepared.represented_trees&&prepared.reference_trees==1&&prepared.optimal_trees==2&&prepared.optimal_sum==4&&high.reference_trees()==1&&high.separate_reference()&&high.source()==&source);const auto held=observe(pm);
    for(unsigned variant=0;variant<2;++variant){rf_sampling_report unchanged{};unchanged.optimal_sum=-91;unchanged.reference_trees=23;const auto which=variant?objective::maximum_sum:objective(255);const auto counting=variant?policy(255):policy::full_optimal_trees;CHECK(!high.initialize(source,reference,options(pm),which,counting,unchanged,e)&&e.code==errc::invalid_graph&&unchanged.optimal_sum==-91&&unchanged.reference_trees==23&&same(held,observe(pm))&&high.optimal_sum()==4);}
    rf_sampling_report twice{};CHECK(!prepare(high,source,reference,pm,twice,e)&&e.code==errc::invalid_graph&&!twice.attempted&&same(held,observe(pm))&&high.optimal_sum()==4);
    rf_sampling_plan low{};rf_sampling_report minimum{};REQUIRE(prepare(low,source,reference,lowm,minimum,e,objective::minimum_sum));graph wrong{};rf_trim_report emitted{};REQUIRE(low.trim(wrong,options(output),emitted,e));fitch_test::frozen fw{wrong};rf_trim_validation_report proof{};
    CHECK(!high.verify_trim(wrong,options(scratch),proof,e)&&e.code==errc::invalid_graph&&proof.attempted&&!proof.complete&&proof.objective==objective::maximum_sum&&proof.optimal_rf_sum==4&&!scratch.current()&&fw.unchanged(wrong));const auto out_before=observe(output);
    CHECK(!high.verify_trim(wrong,options(output),proof,e)&&e.code==errc::invalid_graph&&!proof.attempted&&same(out_before,observe(output))&&fw.unchanged(wrong));
    {graph fresh{};rf_trim_report r{};CHECK(!high.trim(fresh,options(pm),r,e)&&e.code==errc::invalid_graph&&!r.attempted&&!fresh.memory&&same(held,observe(pm)));}
    {rf_trim_report r{};CHECK(!high.trim(wrong,options(scratch),r,e)&&e.code==errc::invalid_graph&&!r.attempted&&fw.unchanged(wrong)&&!scratch.current());}
    memory_budget tiny{1};{graph partial{};rf_trim_report r{};CHECK(!high.trim(partial,options(tiny),r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&!tiny.scratch_current());}CHECK(!tiny.current());
    {graph partial{};auto bounded=options(scratch);bounded.max_nodes=1;rf_trim_report r{};CHECK(!high.trim(partial,bounded,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete);}CHECK(!scratch.current());
    {rf_sampling_plan retry{};rf_sampling_report r{};CHECK(!prepare(retry,source,reference,tiny,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.prepared&&!retry.usable()&&!retry.source()&&!retry.memory()&&!tiny.current()&&!tiny.scratch_current());ogi::stop_source stop{};REQUIRE(stop.request_stop());CHECK(!retry.initialize(source,reference,options(scratch),objective::minimum_sum,policy::local_edges,r,e,stop.get_token())&&r.cancelled&&!r.prepared&&!retry.usable()&&!scratch.current());REQUIRE(prepare(retry,source,reference,scratch,r,e));CHECK(r.prepared&&r.optimal_sum==4);}
    CHECK(fs.unchanged(source)&&fr.unchanged(reference)&&same(held,observe(pm)));
  }CHECK(!sm.current()&&!rm.current()&&!pm.current()&&!lowm.current()&&!output.current()&&!scratch.current());}

void names_and_roles(){for(unsigned variant=0;variant<7;++variant){memory_budget sm{32*mib},rm{32*mib},pm{16*mib};error e{};
    {graph source{},reference{};REQUIRE(rf::emit(rf::enriched(),source,options(sm),e)&&rf::emit(os::tree(false),reference,options(rm),e));
      if(variant==0)reference.nodes[4].compat_sample={};
      if(variant==1)reference.nodes[4].compat_sample=reference.nodes[5].compat_sample;
      if(variant==2)reference.strings[reference.nodes[4].compat_sample.offset]='x';
      if(variant==3){reference.nodes[4].compat_sample_present=false;reference.nodes[4].sample_count=0;}
      if(variant==4)source.nodes[7].compat_sample=source.nodes[8].compat_sample;
      if(variant==5)reference.finalized=false;
      if(variant==6)reference.root=reference.nodes.size();
      fitch_test::frozen fs{source},fr{reference};rf_sampling_plan plan{};rf_sampling_report r{};CHECK(!prepare(plan,source,reference,pm,r,e)&&!r.prepared&&!plan.usable()&&!plan.source()&&!plan.memory()&&!pm.current()&&!pm.scratch_current()&&fs.unchanged(source)&&fr.unchanged(reference));CHECK(e.code==(variant<5?errc::unsupported:errc::invalid_graph));
    }CHECK(!sm.current()&&!rm.current());}}

void signed_overflow(){// Tref=2^55, shift=111*Tref fits int64, but -(331*Tref) does not.
  memory_budget sm{64*mib},rm{64*mib},pm{32*mib};error e{};{graph source{},reference{};REQUIRE(cg::emit(55,false,source,options(sm),e)&&cg::emit(55,false,reference,options(rm),e));fitch_test::frozen fs{source},fr{reference};rf_sampling_plan plan{};rf_sampling_report r{};CHECK(!prepare(plan,source,reference,pm,r,e)&&e.code==errc::overflow&&r.attempted&&!r.prepared&&r.separate_reference&&!r.represented_trees&&r.reference_trees==(uint64_t{1}<<55)&&r.shift_sum==int64_t(111*(uint64_t{1}<<55))&&!plan.usable()&&!plan.source()&&!plan.memory()&&!pm.current()&&!pm.scratch_current()&&fs.unchanged(source)&&fr.unchanged(reference));}CHECK(!sm.current()&&!rm.current());}

larch3::workspace_options resident_options(uint64_t output){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;o.controller_bytes=32*mib;o.score_bytes=16*mib;o.output_bytes=output;o.max_nodes=512;o.max_edges=2048;return o;}
template<class Call>void rejected(larch3::workspace& w,memory_budget& main,larch3::object_handle base,larch3::object_handle ref,Call call,errc code,bool cheap){error e{};larch3::workspace_snapshot before{},after{};REQUIRE(w.list_objects(before,e));const auto* a=w.graph_view(base,e);const auto* b=w.graph_view(ref,e);REQUIRE(a&&b);fitch_test::frozen fa{*a},fb{*b};const auto memory=observe(main);CHECK(!call(e)&&e.code==code);CHECK(w.list_objects(after,e)&&before.graph_count==after.graph_count&&before.load_count==after.load_count&&before.reserved_bytes==after.reserved_bytes&&before.private_owned_bytes==after.private_owned_bytes&&main.current()==memory.current&&w.graph_view(base,e)==a&&w.graph_view(ref,e)==b&&payload(fa,*a)&&payload(fb,*b));if(cheap)CHECK(same(memory,observe(main)));}
void resident_guards(const char* path,const char* reference,uint64_t output){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,resident_options(output)},foreign{main,resident_options(output)};larch3::object_handle base{},ref{},collision{};REQUIRE(w.load("base",path,base,e)&&w.load("reference",reference,ref,e)&&w.load("collision_0",path,collision,e));
    const auto sample=[&](const char* prefix,larch3::object_handle source,larch3::object_handle reference,uint64_t start,size_t count,objective which,errc code,bool cheap){rejected(w,main,base,ref,[&](error& err){larch3::object_handle outputs[4]{base,base,base,base};larch3::resident_rf_sample_report r{};const bool ok=w.sample_rf_trees(prefix,source,reference,1979,start,count,which,outputs,r,err);CHECK(!r.common.published&&!r.common.controller.current_bytes);for(unsigned i=0;i<4;++i)CHECK(handle(outputs[i],base)&&!r.common.jobs[i].output.current_bytes);if(r.preparation.prepared)CHECK(r.preparation.separate_reference&&!r.preparation.represented_trees&&r.preparation.reference_trees==1&&r.preparation.optimal_sum==4);return ok;},code,cheap);};
    const auto trim=[&](const char* name,larch3::object_handle source,larch3::object_handle reference,objective which,errc code,bool cheap){rejected(w,main,base,ref,[&](error& err){auto out=base;larch3::resident_rf_trim_report r{};const bool ok=w.trim_rf_graph(name,source,reference,which,out,r,err);CHECK(!r.published&&!r.completed&&!r.controller.current_bytes&&!r.score.current_bytes&&!r.output.current_bytes&&handle(out,base));return ok;},code,cheap);};
    sample("bad",base,ref,0,0,objective::maximum_sum,errc::resource_limit,true);sample("bad",base,ref,__UINT64_MAX__,2,objective::maximum_sum,errc::overflow,true);sample("collision",base,ref,0,1,objective::maximum_sum,errc::invalid_graph,true);trim("base",base,ref,objective::maximum_sum,errc::invalid_graph,true);sample("bad",base,ref,0,1,objective(255),errc::invalid_graph,true);trim("bad",base,ref,objective(255),errc::invalid_graph,true);
    auto stale_source=base;++stale_source.generation;auto stale_reference=ref;++stale_reference.generation;auto foreign_source=base;foreign_source.owner=&foreign;auto foreign_reference=ref;foreign_reference.owner=&foreign;
    sample("bad",stale_source,ref,0,1,objective::maximum_sum,errc::invalid_graph,true);sample("bad",base,stale_reference,0,1,objective::maximum_sum,errc::invalid_graph,true);trim("bad",foreign_source,ref,objective::minimum_sum,errc::invalid_graph,true);trim("bad",base,foreign_reference,objective::minimum_sum,errc::invalid_graph,true);
    if(output==1){sample("quota",base,ref,0,1,objective::maximum_sum,errc::resource_limit,false);trim("quota",base,ref,objective::maximum_sum,errc::resource_limit,false);}
  }CHECK(!main.current()&&!main.scratch_current());}
}
int main(){char directory[]="/tmp/ogi-external-rf-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{},refpath[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);snprintf(refpath,sizeof refpath,"%s/reference.pb",directory);
  {memory_budget sm{32*mib},rm{32*mib},writer{mib};graph source{},reference{};error e{};if(!rf::emit(rf::enriched(),source,options(sm),e)||!rf::emit(os::tree(false),reference,options(rm),e)||!save_native(source,path,writer,e)||!save_native(reference,refpath,writer,e))return 1;}
  native_guards();names_and_roles();signed_overflow();resident_guards(path,refpath,32*mib);resident_guards(path,refpath,1);CHECK(!unlink(path)&&!unlink(refpath)&&!rmdir(directory));if(!failures)puts("separate-reference RF staging, taxon/profile/signed bounds and atomic private output failures preserve owners and drain");return failures?1:0;}
