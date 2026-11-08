#pragma once
// Independent C330 U original support. Only completed 04a4047 public APIs and
// fixtures and the frozen U contract were used. No private stage is included.
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace app362stage {
using namespace ogi_phylo;
namespace l3=ogi_phylo::larch3;
constexpr uint64_t mib=uint64_t{1}<<20;
// The held public memory_budget implementation charges its alignas(16)
// {bytes,scratch} header. These are provider charges, not stage sizeof claims.
constexpr uint64_t header_bytes=16;
constexpr uint64_t budget_charge=sizeof(memory_budget)+header_bytes;
constexpr uint64_t graph_charge=sizeof(graph)+header_bytes;
constexpr uint64_t pair_charge=budget_charge+graph_charge;
[[noreturn]] inline void failure(const char* expression,int line) {
  fprintf(stderr,"app362stage:%d: %s\n",line,expression);abort();
}
#define STAGE_CHECK(x) do {if(!(x))::app362stage::failure(#x,__LINE__);} while(false)
inline bool same_handle(l3::object_handle a,l3::object_handle b) {
  return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;
}
inline byte_view text(const char* s) {
  return {reinterpret_cast<const uint8_t*>(s),strlen(s)};
}
inline l3::workspace_options settings(uint64_t output=32*mib,unsigned workers=1,
                                    storage_backend storage=storage_backend::chain) {
  l3::workspace_options o{};o.storage=storage;o.workers=workers;
  o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;
  o.working_bytes=o.score_bytes=8*mib;o.output_bytes=output;
  o.max_nodes=128;o.max_edges=512;o.max_search_nodes=64;o.max_search_leaves=16;
  o.tile_sites=2;o.max_active_sites=8;o.max_node_site_work=1000000;return o;
}
inline load_options output(memory_budget& m) {
  return {.memory=&m,.max_nodes=128,.max_edges=512};
}
struct ledger {
  uint64_t current,allocations,copies;
  explicit ledger(const memory_budget& m):current{m.current()},
    allocations{m.allocation_count()},copies{m.tracked_copy_bytes()}{}
};
inline void wrappers(const memory_budget& m,ledger before,uint64_t acquired,uint64_t retained) {
  STAGE_CHECK(m.allocation_count()==before.allocations+acquired);
  STAGE_CHECK(m.current()==before.current+retained*pair_charge);
  STAGE_CHECK(m.tracked_copy_bytes()==before.copies&&!m.scratch_current());
}
inline void record(const char* operation,const memory_budget& m,ledger before) {
  printf("app362stage %s budget_charge=%llu graph_charge=%llu allocations=%llu retained_charge=%llu peak=%llu\n",
    operation,(unsigned long long)budget_charge,(unsigned long long)graph_charge,
    (unsigned long long)(m.allocation_count()-before.allocations),
    (unsigned long long)(m.current()-before.current),(unsigned long long)m.peak());
}
// A main-provider quota denial needs no allocator interception. A remaining
// BUDGET charge admits its construction and refuses the following GRAPH.
struct ballast {
  memory_budget& memory;void* pointer{};
  ballast(memory_budget& m,uint64_t remaining):memory{m} {
    STAGE_CHECK(m.limit()-m.current()>remaining+header_bytes);error e{};
    pointer=m.allocate(size_t(m.limit()-m.current()-remaining-header_bytes),e);
    STAGE_CHECK(pointer&&m.current()==m.limit()-remaining);
  }
  ~ballast(){memory.deallocate(pointer);}
  ballast(const ballast&)=delete;ballast& operator=(const ballast&)=delete;
};
inline bool unchanged(const fitch_test::frozen& f,const graph& g) {
  bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);
  return same&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&
    !memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);
}
inline void semantic_check(const graph& g) {
  memory_budget scratch{8*mib};error e{};auto o=output(scratch);
  o.root_boundary={&g.genome_storage,g.nodes[g.root].genome};
  STAGE_CHECK(validate_semantics(g,o,e)&&validate_semantics_dense(g,o,e));
  STAGE_CHECK(!scratch.current()&&!scratch.scratch_current());
}
struct files {
  char directory[96]{"/tmp/ogi-app362stage-XXXXXX"};char paths[12][256]{};size_t count{};
  files(){STAGE_CHECK(mkdtemp(directory));}
  const char* path(const char* name) {
    STAGE_CHECK(count<12);char* p=paths[count++];
    STAGE_CHECK(snprintf(p,256,"%s/%s",directory,name)>0);return p;
  }
  const char* write(const char* name,const char* contents) {
    const char* p=path(name);FILE* f=fopen(p,"wb");STAGE_CHECK(f);
    const auto n=strlen(contents);STAGE_CHECK(fwrite(contents,1,n,f)==n&&!fclose(f));return p;
  }
  void retire(const char* p) {
    for(size_t i=0;i<count;++i)if(p==paths[i]){STAGE_CHECK(!unlink(p));paths[i][0]=0;return;}
    STAGE_CHECK(false);
  }
  ~files(){for(size_t i=0;i<count;++i)if(paths[i][0])STAGE_CHECK(!unlink(paths[i]));STAGE_CHECK(!rmdir(directory));}
};
inline bool spr_drained(const l3::resident_spr_checkpoint_report& r) {
  if(r.controller.current_bytes||r.main_working.current_bytes||r.extra_scoring.current_bytes)return false;
  for(unsigned i=0;i<4;++i)if(r.lane_working[i].current_bytes||r.lane_scoring[i].current_bytes)return false;
  return true;
}
inline bool diverse_drained(const l3::resident_diverse_sample_report& r) {
  return !r.extraction.controller.current_bytes&&!r.extraction.working.current_bytes&&
    !r.extraction.score.current_bytes;
}
} // namespace app362stage
