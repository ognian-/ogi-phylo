#include "locus_selection_index_fixture.hpp"
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>

using namespace ogi_phylo;
namespace {
namespace q=locus_selection_index_test;
namespace t=rs_sampled_round_test;
#define CHECK(x) INDEX_CHECK(x)
uint64_t builds{},selections{},scanned{},failed{},seed_controls{},index_work{},scan_work{},initialization_work{};
struct costs {uint64_t work{},peak{},copies{},live{};};
bool select(rs_locus_selection_index const& index,uint64_t& state,rs_context_limits limits,rs_locus_selection_metrics& r,error& e){++selections;
  const auto ok=index.select(state,limits,r,e);if(!ok)++failed;return ok;}
bool build(rs_locus_selection_index& index,rs_fold const& source,uint64_t low,uint64_t high,rs_context_limits limits,rs_locus_selection_index_metrics& r,error& e){
  ++builds;const auto ok=index.initialize(source,low,high,limits,r,e);CHECK(!r.completed||r.status==rs_status::complete);return ok;}
costs matrix(rs_fold const& source,q::roster const& domain,uint64_t low,uint64_t high,unsigned repeats=3,bool warm_controls=true){
  memory_budget query{64*q::mib};costs out{};{
    const auto allocations=query.allocation_count();rs_locus_selection_index index{query};CHECK(!query.current()&&query.allocation_count()==allocations);
    error e{};rs_locus_selection_metrics absent{};uint64_t untouched=41;
    CHECK(!select(index,untouched,{},absent,e)&&untouched==41&&absent.status==rs_status::invalid&&!absent.completed&&!absent.rng_draws);
    rs_locus_selection_index_metrics ir{};CHECK(build(index,source,low,high,{},ir,e)&&ir.completed&&ir.pinned&&
      ir.nodes==source.node_count()&&ir.eligible_loci==domain.count&&ir.work>0&&ir.copy_bytes>0&&query.current()>0&&query.peak()>=query.current());
    initialization_work+=ir.work;out={ir.work,query.peak(),ir.copy_bytes,query.current()};
    printf("INDEX_DOMAIN low=%llu high=%llu eligible=%llu init_work=%llu copy_bytes=%llu query_tracked_copy_bytes=%llu query_live=%llu query_peak=%llu query_allocations=%llu\n",
      (unsigned long long)low,(unsigned long long)high,(unsigned long long)domain.count,(unsigned long long)ir.work,
      (unsigned long long)ir.copy_bytes,(unsigned long long)query.tracked_copy_bytes(),(unsigned long long)query.current(),
      (unsigned long long)query.peak(),(unsigned long long)query.allocation_count());
    const auto owned=query.current(),allocs=query.allocation_count(),copies=query.tracked_copy_bytes();
    const uint64_t seeds[]{0,1,7,1979,__UINT64_MAX__,q::rejection_seed,q::increment,23};
    for(auto seed:seeds){uint64_t indexed_state=seed,scanned_state=seed;
      for(unsigned i=0;i<repeats;++i){const auto before=indexed_state;rs_locus_selection_metrics r{},old{};e={};
        CHECK(select(index,indexed_state,{},r,e));++scanned;CHECK(source.select_spr_locus(low,high,scanned_state,{},old,e));
        q::expected(r,domain,low,high,before);q::equivalent(r,old);CHECK(indexed_state==scanned_state&&indexed_state==r.final_rng_state);
        CHECK(!r.scan_work&&r.work>=r.draw_work+r.select_work&&r.classes==source.observations().class_count()&&
          r.sites==source.observations().site_count()&&r.logical_leaves==source.observations().leaf_count());
        CHECK(query.current()==owned&&query.allocation_count()==allocs&&query.tracked_copy_bytes()==copies);
        index_work+=r.work;scan_work+=old.work;++seed_controls;
        if(domain.count==3&&before==q::rejection_seed)CHECK(r.rng_draws==2&&r.selected_ordinal==1&&indexed_state==q::increment);
      }
    }
    if(warm_controls)for(unsigned why=0;why<3;++why){rs_context_limits limits{};ogi::stop_source stop{};
      if(why==0)limits.work.max_work=0;if(why==1)limits.max_classes=source.observations().class_count()-1;
      if(why==2){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
      uint64_t state=23;rs_locus_selection_metrics denied{};
      CHECK(!select(index,state,limits,denied,e)&&denied.prepared&&!denied.completed&&!denied.selected&&!denied.no_eligible&&
        !denied.rng_draws&&state==23&&query.current()==owned&&query.allocation_count()==allocs&&query.tracked_copy_bytes()==copies);
      if(why==2)CHECK(denied.cancelled);
    }
    rs_locus_selection_index_metrics twice{};CHECK(!build(index,source,1,1,{},twice,e)&&twice.status==rs_status::invalid&&!twice.completed);
    CHECK(query.current()==owned&&query.allocation_count()==allocs&&query.tracked_copy_bytes()==copies);
    uint64_t state=1979;rs_locus_selection_metrics usable{};CHECK(select(index,state,{},usable,e));q::expected(usable,domain,low,high,1979);
  }CHECK(!query.current()&&!query.scratch_current());return out;
}
void tiny(storage_backend storage){memory_budget owners{64*q::mib};{
  rs_fold many{},one{},none{};q::initialize(many,owners,q::several(),storage);q::initialize(one,owners,q::singleton(),storage);q::initialize(none,owners,q::empty(),storage);
  const uint64_t all[]{0xfc,0x3f00,0x3ffc},sixes[]{0xfc,0x3f00},twelve[]{0x3ffc},six[]{0xfc};
  auto run=[&](rs_fold const& source,uint64_t low,uint64_t high,uint64_t const* masks,unsigned count){const auto domain=q::enumerate(source,low,high);
    q::manual(domain,source,masks,count);return matrix(source,domain,low,high);};
  run(many,6,12,all,3);run(many,6,6,sixes,2);run(many,12,12,twelve,1);run(many,7,11,nullptr,0);
  run(many,1,14,all,3);run(one,6,6,six,1);run(none,1,14,nullptr,0);
}CHECK(!owners.current());}
void failures(){memory_budget owners{64*q::mib};{
  rs_fold source{};q::initialize(source,owners,q::several());const auto domain=q::enumerate(source,6,12);const auto full=matrix(source,domain,6,12,1);
  CHECK(full.work>1&&full.peak>1&&full.live>0&&domain.count==3);
  for(unsigned why=0;why<10;++why){memory_budget query{why==0?0:why==1?full.peak-1:64*q::mib};{
    rs_locus_selection_index index{query};rs_context_limits limits{};ogi::stop_source stop{};uint64_t low=6,high=12;rs_fold absent{};const rs_fold* input=&source;
    if(why==2)limits.work.max_work=0;if(why==3)limits.work.max_work=full.work/2;if(why==4)limits.work.max_work=full.work-1;
    if(why==5)limits.max_classes=source.observations().class_count()-1;
    if(why==6){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
    if(why==7)low=0;if(why==8)low=high+1;if(why==9)input=&absent;
    error e{};rs_locus_selection_index_metrics ir{};CHECK(!build(index,*input,low,high,limits,ir,e)&&!ir.completed);
    if(why==6)CHECK(ir.cancelled);uint64_t state=23;rs_locus_selection_metrics r{};
    CHECK(!select(index,state,{},r,e)&&state==23&&r.status==rs_status::invalid&&!r.completed&&!r.selected&&!r.no_eligible&&!r.rng_draws);
    rs_locus_selection_index_metrics retry{};CHECK(!build(index,source,6,12,{},retry,e)&&!retry.completed&&retry.status==rs_status::invalid);
  }CHECK(!query.current()&&!query.scratch_current());}
  // An exact observed peak is sufficient; one fewer byte above was denied.
  {memory_budget query{full.peak};{rs_locus_selection_index index{query};rs_locus_selection_index_metrics ir{};error e{};
    CHECK(build(index,source,6,12,{},ir,e)&&ir.completed);}CHECK(!query.current());}
  // A private query owner must differ from the source's pinned backing owner.
  const auto owned=owners.current();{rs_locus_selection_index index{owners};rs_locus_selection_index_metrics ir{};error e{};
    CHECK(!build(index,source,6,12,{},ir,e)&&!ir.completed);uint64_t state=7;rs_locus_selection_metrics r{};
    CHECK(!select(index,state,{},r,e)&&state==7);}CHECK(owners.current()==owned);
  memory_budget query{64*q::mib};{rs_locus_selection_index index{query};rs_locus_selection_index_metrics ir{};error e{};
    CHECK(build(index,source,6,12,{},ir,e));uint64_t state=q::rejection_seed;rs_locus_selection_metrics full_select{};
    CHECK(select(index,state,{},full_select,e)&&full_select.rng_draws==2&&full_select.work>1);
    const auto baseline=query.current(),allocations=query.allocation_count(),copies=query.tracked_copy_bytes();
    for(unsigned why=0;why<4;++why){rs_context_limits limits{};ogi::stop_source stop{};
      if(why==0)limits.work.max_work=0;if(why==1)limits.work.max_work=full_select.work-1;
      if(why==2)limits.max_classes=source.observations().class_count()-1;
      if(why==3){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
      state=q::rejection_seed;rs_locus_selection_metrics r{};CHECK(!select(index,state,limits,r,e)&&r.prepared&&!r.completed&&!r.selected&&!r.no_eligible&&!r.scan_work);
      CHECK(state==q::rejection_seed+q::increment*r.rng_draws&&state==r.final_rng_state);
      if(why==1)CHECK(r.rng_draws>0);else CHECK(!r.rng_draws&&state==q::rejection_seed);
      if(why==3)CHECK(r.cancelled);
      CHECK(query.current()==baseline&&query.allocation_count()==allocations&&query.tracked_copy_bytes()==copies);
      state=23;rs_locus_selection_metrics restored{};CHECK(select(index,state,{},restored,e));q::expected(restored,domain,6,12,23);
    }
  }CHECK(!query.current());
}CHECK(!owners.current());}
void pinning(){memory_budget owners{64*q::mib},query{64*q::mib};{
  rs_locus_selection_index index{query};q::roster domain{};{
    rs_fold source{},alias{};q::initialize(source,owners,q::several());error e{};CHECK(alias.share_from(source,e));domain=q::enumerate(source,6,12);
    rs_locus_selection_index_metrics ir{};CHECK(build(index,alias,6,12,{},ir,e)&&ir.pinned);
  }CHECK(owners.current()>0);uint64_t state=q::rejection_seed;error e{};rs_locus_selection_metrics r{};
  CHECK(select(index,state,{},r,e));q::expected(r,domain,6,12,q::rejection_seed);
}CHECK(!owners.current()&&!query.current());}
void full_input(char const* path){
  // Optional ROOT-reserved acquisition only. Keep this scientific core test
  // independent of the optional Larch3 workspace/runtime target.
  const int descriptor=open(path,O_RDONLY);struct stat file_status{};
  CHECK(descriptor>=0&&!fstat(descriptor,&file_status)&&file_status.st_size>0&&
    uint64_t(file_status.st_size)<=__SIZE_MAX__);
  const auto size=size_t(file_status.st_size);
  void* mapped=mmap(nullptr,size,PROT_READ,MAP_PRIVATE,descriptor,0);
  CHECK(mapped!=MAP_FAILED&&!close(descriptor));
  memory_budget raw_memory{uint64_t{2}<<30},fold_memory{uint64_t{2}<<30};{
    rs_fold source{};{
      graph raw{};error e{};
      load_options input{.memory=&raw_memory,.max_nodes=50000000,.max_edges=200000000};
      CHECK(load_native({static_cast<uint8_t const*>(mapped),size},input,raw,e)&&
        finalize_graph(raw,input,e));
      rs_limits limits{};limits.max_work=1000000000000ULL;
      rs_fold_metrics prepared{};
      CHECK(source.initialize(raw,{.memory=&fold_memory},rs_normalization::input_order_left_comb,
        limits,prepared,e)&&prepared.prepared);
    }
    // The public adapter owns the normalized topology/observations. Both the
    // raw graph and its input mapping retire before any index measurement.
    CHECK(!raw_memory.current()&&!munmap(mapped,size));
    CHECK(source.observations().leaf_count()==597&&source.observations().site_count()==29903&&source.observations().class_count()==1110);
    const auto domain=q::enumerate(source,6,597);CHECK(domain.count>1);
    const auto old_index=index_work,old_scan=scan_work;const auto result=matrix(source,domain,6,597,8,false);
    printf("FULL metadata_only=1 leaves=597 sites=29903 patterns=1110 eligible=%llu paired_selections=64 extra_index_controls=2 init_work=%llu indexed_selection_work=%llu scanned_selection_work=%llu query_peak=%llu query_live=%llu index_copy_bytes=%llu\n",
      (unsigned long long)domain.count,(unsigned long long)result.work,(unsigned long long)(index_work-old_index),
      (unsigned long long)(scan_work-old_scan),(unsigned long long)result.peak,(unsigned long long)result.live,(unsigned long long)result.copies);
  }CHECK(!raw_memory.current()&&!fold_memory.current());
}
}
int main(int argc,char** argv){
  if(argc==3&&!strcmp(argv[1],"--full-input")){full_input(argv[2]);return 0;}
  CHECK(argc==1);tiny(storage_backend::chain);tiny(storage_backend::cdra);failures();pinning();
  CHECK(seed_controls==344&&scanned==seed_controls&&failed>0);
  printf("PASS locus selection index init=%llu select=%llu scanned=%llu denied=%llu seed_controls=%llu init_work=%llu indexed_work=%llu scanned_work=%llu\n",
    (unsigned long long)builds,(unsigned long long)selections,(unsigned long long)scanned,(unsigned long long)failed,
    (unsigned long long)seed_controls,(unsigned long long)initialization_work,(unsigned long long)index_work,(unsigned long long)scan_work);
}
