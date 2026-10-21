#include "minimum_sampling_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace mt=minimum_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"resident minimum sampling assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool equal(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
void sentinels(larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)out[i]={uint32_t(90+i),700+i,nullptr};}
bool untouched(const larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)if(!equal(out[i],{uint32_t(90+i),700+i,nullptr}))return false;return true;}
struct charge{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(larch3::resident_merge_budget a,larch3::resident_merge_budget b){return a.limit_bytes==b.limit_bytes&&a.current_bytes==b.current_bytes&&a.peak_bytes==b.peak_bytes&&a.scratch_peak_bytes==b.scratch_peak_bytes&&a.allocations==b.allocations&&a.tracked_copy_bytes==b.tracked_copy_bytes;}
bool payload(const graph& source,const fitch_test::frozen& before){bool equal=fitch_test::frozen::size(source)==before.count;if(equal)before.transfer(source,nullptr,equal);return equal&&!memcmp(&source.metrics,&before.metrics,sizeof(source.metrics))&&!memcmp(&source.genome_storage.metrics(),&before.genomes,sizeof(before.genomes));}
bool read(const char* path,graph& source,memory_budget& memory,error& err){input_source input{};const load_options options{.memory=&memory};return input.open(path,{},memory,err)&&load_native(input.view(),options,source,err)&&finalize_graph(source,options,err);}
void success(larch3::workspace& w,const larch3::object_handle (&out)[4],const larch3::resident_minimum_sample_report& r,uint32_t workers,uint64_t nodes,uint64_t edges,uint64_t clades,uint64_t cost){
  error err{};const auto& c=r.common;const auto& p=r.preparation;CHECK(c.published==c.count&&c.source_prepared&&!c.cancelled&&!c.controller.current_bytes&&c.batch.submitted==c.count&&c.batch.succeeded==c.count&&!c.batch.failed&&!c.batch.cancelled&&c.batch.workers_requested==workers&&c.batch.workers_used==workers);
  CHECK(p.attempted&&p.prepared&&!p.cancelled&&p.problem==errc::none&&p.source_nodes==nodes&&p.source_edges==edges&&p.dp_nodes==nodes&&p.dp_edges==edges&&p.dp_clades==clades&&p.minimum_mutations==cost&&
    p.payload_bytes==nodes*sizeof(uint64_t)&&p.budget_current_bytes>=p.payload_bytes&&p.budget_peak_bytes>=p.budget_current_bytes&&p.validation_ns<=p.total_ns&&p.dp_ns<=p.total_ns-p.validation_ns&&p.total_ns<=c.source_prepare_ns&&c.source_prepare_ns<=c.total_ns&&
    r.native_controller_current_bytes==p.budget_current_bytes&&r.native_source_current_bytes>0);
  uint64_t outputs{};larch3::workspace_snapshot all{};REQUIRE(w.list_objects(all,err));
  for(unsigned i=0;i<c.count;++i){const auto* tree=w.graph_view(out[i],err);REQUIRE(tree);const auto& job=c.jobs[i];CHECK(job.id==c.start+i&&job.status==sampling_job_status::succeeded&&job.problem==errc::none&&job.output.current_bytes==tree->memory->current()&&job.sampling.selected_mutations==cost&&job.validation.nodes==tree->nodes.size()&&job.validation.edges==tree->edges.size());outputs+=job.output.current_bytes;
    bool found{};for(uint64_t j=0;j<all.graph_count;++j)if(equal(out[i],all.graphs[j].handle)){found=true;CHECK(all.graphs[j].kind==larch3::object_kind::sampled_tree&&all.graphs[j].private_budget&&!all.graphs[j].load_number);}CHECK(found);
    for(unsigned j=0;j<i;++j)CHECK(tree->memory!=w.graph_view(out[j],err)->memory);}
  // Native accounting includes the live DP table ONCE, not preparation peak,
  // node payload twice, or an unreported third budget; it retires after join.
  CHECK(c.batch.owned_live_bytes==r.native_source_current_bytes+r.native_controller_current_bytes+outputs&&c.batch.owned_peak_upper_bound_bytes>=c.batch.owned_live_bytes);
}
void science(const char* path,storage_backend pool,uint32_t workers,unsigned variant){auto options=larch3_test::options(pool,workers);memory_budget main{64*mt::mib},reference_memory{32*mt::mib};error err{};graph reference{};REQUIRE(read(path,reference,reference_memory,err));mt::worlds all{};REQUIRE(all.enumerate(reference));CHECK(all.count==3&&all.minimum()==(variant==0?2u:variant==1?4u:0u));
  mt::tree expected[4]{};for(unsigned i=0;i<4;++i)REQUIRE(mt::oracle(reference,all,1979,12+i,expected[i]));
  {larch3::workspace w{main,options};larch3::object_handle source{},out[4]{};REQUIRE(w.load("source",path,source,err));const auto* original=w.graph_view(source,err);REQUIRE(original);fitch_test::frozen frozen{*original};larch3::resident_minimum_sample_report r{};
    REQUIRE(w.sample_min_trees("out",source,1979,12,4,out,r,err));success(w,out,r,workers,variant==2?9:8,variant==2?12:11,variant==2?10:9,all.minimum());
    CHECK(payload(*original,frozen)&&r.native_source_current_bytes==main.current()&&r.common.reserved_bytes==main.limit()+options.controller_bytes+4*options.output_bytes&&w.reserved_bytes()==main.limit()+4*options.output_bytes);
    for(unsigned i=0;i<4;++i){CHECK(mt::exact(reference,*w.graph_view(out[i],err),expected[i])&&mt::observations(r.common.jobs[i].sampling,expected[i]));if(variant==1)CHECK(w.graph_view(out[i],err)->mutations.size()==4&&w.graph_view(out[i],err)->alleles.size()==r.common.jobs[i].sampling.selected_alleles);}
    // Explicit old policy remains a separate stream, not a silent fallback.
    larch3::object_handle ordinary{};REQUIRE(w.sample("uniform",source,1979,12,ordinary,err));mt::tree uniform{};REQUIRE(mt::oracle(reference,all,1979,12,uniform,false));CHECK(mt::exact(reference,*w.graph_view(ordinary,err),uniform));REQUIRE(w.drop_graph(ordinary,err));
    REQUIRE(w.drop_graph(source,err));for(unsigned i=0;i<4;++i)CHECK(mt::exact(reference,*w.graph_view(out[i],err),expected[i]));
    // Fill the earlier source hole before proving the output slot's ABA reuse.
    larch3::object_handle source_replacement{};REQUIRE(w.load("replacement_source",path,source_replacement,err));CHECK(source_replacement.slot==source.slot&&source_replacement.generation>source.generation);
    const auto old=out[0];REQUIRE(w.drop_graph(old,err));larch3::object_handle stale{};CHECK(!w.graph_view(old,err));REQUIRE(w.load("replacement",path,stale,err));CHECK(stale.slot==old.slot&&stale.generation>old.generation);w.clear();
  }CHECK(!main.current());
}
errc rejected(larch3::workspace& w,memory_budget& main,const char* prefix,larch3::object_handle source,uint64_t start,size_t count,bool cancelled=false){const auto before=observe(main);const auto owned=w.owned_bytes(),reserved=w.reserved_bytes(),objects=w.object_count();larch3::object_handle out[4]{};sentinels(out);larch3::resident_minimum_sample_report r{};r.preparation.attempted=true;r.common.published=99;error err{};
  CHECK(!w.sample_min_trees(prefix,source,1979,start,count,out,r,err)&&untouched(out)&&!r.preparation.attempted&&!r.common.source_prepared&&!r.common.published&&!r.common.batch.submitted&&r.common.cancelled==cancelled&&
    same(before,observe(main))&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&w.object_count()==objects);return err.code;}
void guards(const char* path){auto options=larch3_test::options(storage_backend::chain,1);ogi::stop_source stop{};options.cancellation=stop.get_token();memory_budget main{64*mt::mib};error err{};
  {larch3::workspace w{main,options};larch3::object_handle source{},tree{},fragment{},stale{};REQUIRE(w.load("source",path,source,err));CHECK(rejected(w,main,"bad",source,12,0)==errc::resource_limit&&rejected(w,main,"bad",source,12,5)==errc::resource_limit&&rejected(w,main,"bad",source,__UINT64_MAX__,2)==errc::overflow);rejected(w,main,"bad-name",source,12,1);rejected(w,main,"bad",{},12,1);
    REQUIRE(w.sample("tree",source,1979,12,tree,err));larch3::resident_extraction_report extraction{};REQUIRE(w.extract_clade("fragment",tree,2,fragment,extraction,err));CHECK(rejected(w,main,"anchored",fragment,12,1)==errc::unsupported);
    REQUIRE(w.drop_graph(fragment,err)&&w.drop_graph(tree,err)&&w.load("stale",path,stale,err)&&w.drop_graph(stale,err));rejected(w,main,"stale",stale,12,1);
    larch3::object_handle out[4]{};larch3::resident_minimum_sample_report first{};REQUIRE(w.sample_min_trees("reuse",source,1979,12,1,out,first,err));const auto old=out[0];rejected(w,main,"reuse",source,12,1);REQUIRE(w.drop_graph(old,err));larch3::resident_minimum_sample_report retry{};REQUIRE(w.sample_min_trees("reuse",source,1979,12,1,out,retry,err));CHECK(out[0].slot==old.slot&&out[0].generation>old.generation&&retry.preparation.prepared);REQUIRE(w.drop_graph(out[0],err));
    larch3::object_handle filler{};while(w.object_count()<16){char name[32]{};snprintf(name,sizeof name,"fill_%llu",(unsigned long long)w.object_count());REQUIRE(w.load(name,path,filler,err));}CHECK(rejected(w,main,"full",source,12,1)==errc::resource_limit);REQUIRE(w.drop_graph(filler,err)&&stop.request_stop());rejected(w,main,"stop",source,12,1,true);w.clear();
  }CHECK(!main.current());
}
void failures_and_exact_quota(const char* path,unsigned kind){auto options=larch3_test::options(storage_backend::cdra,4);if(kind==0)options.controller_bytes=1;if(kind==1)options.output_bytes=1;if(kind>=2)options.aggregate_bytes=192*mt::mib-(kind==2);memory_budget main{64*mt::mib};error err{};
  {larch3::workspace w{main,options};larch3::object_handle source{},out[4]{};REQUIRE(w.load("source",path,source,err));sentinels(out);const auto current=main.current(),reserved=w.reserved_bytes();larch3::resident_minimum_sample_report r{};const bool okay=w.sample_min_trees("trial",source,1979,12,2,out,r,err);
    if(kind==3){REQUIRE(okay);success(w,out,r,4,8,11,9,2);CHECK(r.common.reserved_bytes==192*mt::mib&&w.reserved_bytes()==128*mt::mib);}
    else{CHECK(!okay&&err.code==errc::resource_limit&&untouched(out)&&!r.common.published&&!r.common.controller.current_bytes&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==1);
      if(kind==0)CHECK(r.preparation.attempted&&!r.preparation.prepared&&!r.common.source_prepared&&r.preparation.problem==errc::resource_limit&&!r.preparation.budget_current_bytes);
      if(kind==1){CHECK(r.preparation.prepared&&r.common.source_prepared&&r.common.batch.failed==2);for(unsigned i=0;i<2;++i)CHECK(r.common.jobs[i].status==sampling_job_status::failed&&!r.common.jobs[i].output.current_bytes);}
      if(kind==2)CHECK(!r.preparation.attempted&&!r.common.source_prepared&&r.common.reserved_bytes==192*mt::mib);
      larch3::object_handle absent{};CHECK(!w.lookup("trial_0",absent,err)&&!w.lookup("trial_1",absent,err));
      // Old uniform sampling still works after a failed new-policy transaction.
      REQUIRE(w.sample("usable",source,1979,12,absent,err));}
    w.clear();
  }CHECK(!main.current());
}
void held_owners(const char* path){auto options=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*mt::mib};error err{};
  {larch3::workspace w{main,options};larch3::object_handle source{},tree{};REQUIRE(w.load("source",path,source,err)&&w.sample("tree",source,1979,12,tree,err));constexpr uint64_t roots[]{1,1,1,1};larch3::run_handle run{};REQUIRE(w.begin_run("run",tree,roots,4,2,1,2718,run,err));larch3::merger_handle merger{};larch3::resident_merger_begin_report opened{};REQUIRE(w.begin_merger("builder",source,merger,opened,err));
    const auto* view=w.search_view(run,err);REQUIRE(view&&view->atlas());larch3::run_stats before{},after{};larch3::merger_stats mb{},ma{};REQUIRE(w.inspect(run,before,err)&&w.inspect_merger(merger,mb,err));charge history[14]{};const graph* projections[4]{},*outputs[4]{};history[0]=observe(*view->atlas()->memory());history[1]=observe(view->metrics().merge_budget);
    for(unsigned i=0;i<4;++i){projections[i]=view->projection(i);outputs[i]=view->output(i);for(unsigned p=0;p<3;++p)history[2+i*3+p]=observe(view->graph_budget(i,p));}
    const auto current=main.current(),reserved=w.reserved_bytes();larch3::object_handle out[4]{};larch3::resident_minimum_sample_report r{};REQUIRE(w.sample_min_trees("min",source,1979,12,2,out,r,err));success(w,out,r,4,8,11,9,2);
    REQUIRE(w.inspect(run,after,err)&&w.inspect_merger(merger,ma,err));CHECK(r.common.reserved_bytes==reserved+options.controller_bytes+2*options.output_bytes&&after.reserved_bytes==before.reserved_bytes+2*options.output_bytes&&
      after.owned_bytes==before.owned_bytes+(main.current()-current)+r.common.jobs[0].output.current_bytes+r.common.jobs[1].output.current_bytes&&before.phase==after.phase&&before.completed_waves==after.completed_waves&&before.completed_trials==after.completed_trials&&before.query_count==after.query_count&&
      ma.phase==mb.phase&&ma.nodes==mb.nodes&&ma.edges==mb.edges&&same(ma.merger,mb.merger)&&w.search_view(run,err)==view);
    CHECK(same(history[0],observe(*view->atlas()->memory()))&&same(history[1],observe(view->metrics().merge_budget)));for(unsigned i=0;i<4;++i){CHECK(projections[i]==view->projection(i)&&outputs[i]==view->output(i));for(unsigned p=0;p<3;++p)CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p))));}w.clear();
  }CHECK(!main.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-min-many-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char names[3][512]{};const char* paths[3]{};
  for(unsigned i=0;i<3;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];memory_budget memory{32*mt::mib};graph source{};error err{};if(!mt::emit(i==2?mt::tied():mt::trap(),source,{.memory=&memory},err,i==1)||!save_native(source,paths[i],memory,err))return 1;}
  for(unsigned variant=0;variant<3;++variant){science(paths[variant],storage_backend::chain,1,variant);science(paths[variant],storage_backend::cdra,4,variant);}guards(paths[0]);for(unsigned kind=0;kind<4;++kind)failures_and_exact_quota(paths[0],kind);held_owners(paths[0]);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("resident minimum sampling exhaustive science/once-preparation/lifetime/admission tests passed");return failures?1:0;
}
