#pragma once
// Shared tiny TEST setup only. Scientific payload oracles remain independent
// in the extraction science tests; no historical test runner is included.
#include "larch3_science_fixture.hpp"
#include "fitch_fixture.hpp"
namespace extraction_guard_test {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
struct charge{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
inline charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
inline bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
inline load_options load(memory_budget& m){return {.memory=&m,.storage=storage_backend::cdra,.workers=1,.max_nodes=1024,.max_edges=4096};}
inline bool tree(graph& raw,graph& out,memory_budget& source,memory_budget& output,error& e){tree_sampler sampler{};sampling_metrics sampling{};
  return larch3_test::fixture(raw,load(source),e)&&sampler.initialize(raw,load(source),e)&&
    sampler.sample(1979,12,out,load(output),sampling,e)&&sampler.verify(out,load(output),e)&&out.nodes.size()==16&&out.edges.size()==15;}
// Sources can share MAIN with resident descriptors; its global history is not
// source immutability. Preserve all table bytes and per-graph/store metrics.
inline bool payload(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);
  if(same)frozen.transfer(g,nullptr,same);return same&&!memcmp(&frozen.metrics,&g.metrics,sizeof g.metrics)&&
    !memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
inline bool fresh(const graph& g){return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size();}
inline bool semantic(const graph& g,memory_budget& scratch,error& e){auto o=load(scratch);
  o.root_boundary={&g.genome_storage,g.nodes[g.root].genome};
  return validate_semantics(g,o,e)&&validate_semantics_dense(g,o,e);}
inline larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::cdra,4);
  o.controller_bytes=16*mib;o.output_bytes=16*mib;o.score_bytes=8*mib;return o;}
inline bool handles_equal(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
inline larch3::object_handle sentinel(unsigned i){return {uint32_t(90+i),700+i,nullptr};}
inline void reset(larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)out[i]=sentinel(i);}
inline bool untouched(const larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)if(!handles_equal(out[i],sentinel(i)))return false;return true;}
inline bool parents(larch3::workspace& w,const char* path,larch3::object_handle& raw,larch3::object_handle& sampled,error& e){
  return w.load("raw",path,raw,e)&&w.sample("parent",raw,1979,12,sampled,e);}
} // namespace extraction_guard_test
