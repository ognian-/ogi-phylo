#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay, int line) { if (!okay) { printf("native writer assertion failed at %d\n", line); ++failures; } }
#define CHECK(x) check(bool(x), __LINE__)
void roundtrip(storage_backend backend, genome_mode mode) {
  char directory[] = "/tmp/ogi-phylo-writer-XXXXXX";
  CHECK(mkdtemp(directory) != nullptr);
  char path[128]; snprintf(path, sizeof(path), "%s/variant.pb", directory);
  memory_budget memory{uint64_t{64} << 20}; error err{};
  {
    load_options options{.memory=&memory, .storage=backend, .genomes=mode};
    graph original{};
    CHECK(original.initialize({.nodes=3,.edges=2,.mutations=2,.alleles=3,.strings=8,.samples=1}, options, err));
    original.reference_sequence={0,4}; original.reference_id={4,1};
    original.strings[0]='C'; original.strings[1]='A'; original.strings[2]='G'; original.strings[3]='T';
    original.strings[4]='r'; original.strings[5]='a'; original.strings[6]=0; original.strings[7]='x';
    original.samples[0]={5,2}; original.nodes[2].samples_begin=0; original.nodes[2].sample_count=1;
    original.nodes[2].compat_sample_present=true; original.nodes[2].compat_sample={5,2};
    for(uint64_t i=0;i<3;++i)original.nodes[i].source_id=int64_t(999-i*31);
    original.edges[0]={.parent=0,.child=1,.mutation_count=1,.weight=1.25f};
    uint32_t negative_zero=0x80000000U; float weight{}; memcpy(&weight,&negative_zero,sizeof(weight));
    original.edges[1]={.parent=1,.child=2,.mutation_begin=1,.mutation_count=1,.weight=weight};
    original.mutations[0]={.position=1,.parent=1,.allele_count=2,.chromosome={7,1}};
    original.mutations[1]={.position=3,.parent=2,.alleles_begin=2,.allele_count=1};
    original.alleles[0]=0; original.alleles[1]=3; original.alleles[2]=1;
    CHECK(finalize_graph(original,options,err)); CHECK(validate_semantics(original,options,err));
    CHECK(save_native(original,path,memory,err));
    CHECK(!save_native(original,path,memory,err)); CHECK(err.code==errc::io);
    input_source source{}; CHECK(source.open(path,{},memory,err)); graph loaded{};
    uint64_t measured{};
    CHECK(measure_native(original,source.view().size,measured,err));
    CHECK(measured==source.view().size);
    char atomic[128]; snprintf(atomic,sizeof(atomic),"%s/atomic.pb",directory);
    native_save_metrics atomic_metrics{};
    CHECK(!save_native_bounded_atomic(original,atomic,measured-1,memory,err,atomic_metrics));
    CHECK(err.code==errc::resource_limit && access(atomic,F_OK)!=0);
    CHECK(save_native_bounded_atomic(original,atomic,measured,memory,err,atomic_metrics));
    CHECK(atomic_metrics.bytes_written==measured);
    CHECK(!save_native_bounded_atomic(original,atomic,measured,memory,err,atomic_metrics));
    CHECK(err.code==errc::io);
    input_source atomic_source{};
    CHECK(atomic_source.open(atomic,{},memory,err));
    CHECK(atomic_source.view().size==measured && !memcmp(atomic_source.view().data,source.view().data,measured));
    CHECK(unlink(atomic)==0);
    uint64_t refused{};
    CHECK(!measure_native(original,source.view().size-1,refused,err));
    CHECK(err.code==errc::resource_limit && !refused);
    CHECK(load_native(source.view(),options,loaded,err)); CHECK(finalize_graph(loaded,options,err));
    CHECK(validate_semantics(loaded,options,err));
    CHECK(loaded.nodes.size()==3 && loaded.edges.size()==2 && loaded.mutations.size()==2 && loaded.alleles.size()==3);
    CHECK(loaded.nodes[2].compat_sample.size==2 && loaded.strings[loaded.nodes[2].compat_sample.offset+1]==0);
    CHECK(loaded.reference_id.size==1 && loaded.strings[loaded.reference_id.offset]=='r');
    for(uint64_t i=0;i<3;++i) {
      int compared{};
      CHECK(original.genome_storage.compare(original.nodes[i].genome,loaded.genome_storage,loaded.nodes[i].genome,compared,err));
      CHECK(compared==0);
    }
    CHECK(loaded.mutations[0].chromosome.size==1 && loaded.strings[loaded.mutations[0].chromosome.offset]=='x');
    uint32_t bits{}; memcpy(&bits,&loaded.edges[1].weight,sizeof(bits)); CHECK(bits==negative_zero);
    memory_budget tiny{32};
    char other[128]; snprintf(other,sizeof(other),"%s/budget.pb",directory);
    CHECK(!save_native(original,other,tiny,err)); CHECK(err.code==errc::resource_limit);
    CHECK(access(other,F_OK)!=0); CHECK(tiny.current()==0);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
  CHECK(unlink(path)==0); CHECK(rmdir(directory)==0);
}
}
int main() {
#ifdef OGI_PHYLO_CHAIN_ONLY
  constexpr storage_backend backends[]{storage_backend::chain};
#else
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
#endif
  constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for(auto backend:backends)
    for(auto mode:modes) roundtrip(backend,mode);
  return failures?1:0;
}
