#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("sample SPR boundary assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)

bool source_tree(graph& source, const load_options& options, error& err) {
  if (!source.initialize({.nodes=5,.edges=4,.mutations=2,.alleles=2,.strings=4,.samples=3},
                         options, err)) return false;
  for (uint64_t i=0;i<4;++i) source.strings[i]=uint8_t("Aabc"[i]);
  source.reference_sequence={0,1};
  for (uint64_t i=0;i<3;++i) {
    source.samples[i]={1+i,1};
    source.nodes[2+i].samples_begin=i; source.nodes[2+i].sample_count=1;
  }
  source.edges[0]={.parent=0,.child=1};
  source.edges[1]={.parent=1,.child=2,.clade=0};
  source.edges[2]={.parent=1,.child=3,.clade=1,.mutation_begin=0,.mutation_count=1};
  source.edges[3]={.parent=1,.child=4,.clade=2,.mutation_begin=1,.mutation_count=1};
  for (uint64_t i=0;i<2;++i) {
    source.mutations[i]={.position=1,.parent=1,.alleles_begin=i,.allele_count=1};
    source.alleles[i]=int32_t(2+i);
  }
  return finalize_graph(source,options,err);
}
void crossing(storage_backend backend, genome_mode mode, uint64_t moves) {
  memory_budget seed_memory{uint64_t{16}<<20}, source_memory{uint64_t{32}<<20},
    private_memory{uint64_t{64}<<20};
  {
    error err{}; storage_pool seed_pool{}; genome_store seed_store{};
    CHECK(seed_pool.initialize(seed_memory,backend,err));
    CHECK(seed_store.initialize(seed_memory,seed_pool,mode,err));
    const genome_entry c_at_one{1,1}; genome_handle seed{};
    CHECK(seed_store.from_entries(&c_at_one,1,seed,err));
    load_options source_options{.memory=&source_memory,.storage=backend,.genomes=mode,
      .root_boundary={&seed_store,seed}};
    graph source{}; CHECK(source_tree(source,source_options,err));
    if (!source.finalized) return;
    CHECK(source.nodes[source.root].genome.count==1);
    tree_sampler sampler{}; CHECK(sampler.initialize(source,source_options,err));
    const auto source_live=source_memory.current(), source_allocations=source_memory.allocation_count(),
      source_copies=source_memory.tracked_copy_bytes();
    const auto source_genomes=source.genome_storage.metrics();
    load_options sample_options{.memory=&private_memory,.storage=backend,.genomes=mode};
    CHECK(!sample_options.root_boundary.storage);
    sampled_tree_view view{}; sampling_metrics selected{};
    CHECK(sampler.sample_view(1979,17,view,sample_options,selected,err));
    CHECK(sampler.verify_view(view,sample_options,err));
    sampling_job sample{.id=17,.options=sample_options,.sampling=selected,
      .status=sampling_job_status::succeeded,.view=&view,.mode=sampling_output_mode::source_view};
    graph snapshot{}; spr_result transcript[4]{};
    sampling_spr_job job{.sample=&sample,.snapshot=&snapshot,.moves=transcript,.move_capacity=4};
    CHECK(run_sample_spr({.moves=moves,.seed=2718,.attempts=1000},job));
    CHECK(job.status==sampling_job_status::succeeded&&job.problem.code==errc::none);
    CHECK(job.completed_moves==moves&&job.spr.accepted==moves);
    CHECK(snapshot.finalized&&snapshot.nodes[snapshot.root].genome.count==1);
    CHECK(job.consumer.nodes==snapshot.nodes.size()&&job.consumer.leaves==3);
    CHECK(!private_memory.scratch_current());
    // The reference-only validator must reject this valid non-reference UA;
    // an explicit independently borrowed boundary establishes its semantics.
    CHECK(!validate_semantics(snapshot,sample_options,err));
    auto verification=sample_options;
    verification.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    CHECK(validate_semantics(snapshot,verification,err));
    CHECK(validate_semantics_dense(snapshot,verification,err));
    bool leaves[3]{};
    for (uint64_t i=0;i<snapshot.nodes.size();++i) {
      const auto& node=snapshot.nodes[i];
      if (node.kind!=node_kind::leaf) continue;
      CHECK(node.sample_count==1);
      const auto name=snapshot.samples[node.samples_begin]; CHECK(name.size==1);
      const auto sample_id=uint64_t(snapshot.strings[name.offset]-'a'); CHECK(sample_id<3);
      if (sample_id>=3) continue;
      CHECK(!leaves[sample_id]); leaves[sample_id]=true;
      genome_entry entry{}; auto cursor=snapshot.genome_storage.begin(node.genome);
      CHECK(snapshot.genome_storage.next(cursor,entry));
      CHECK(entry.position==1&&entry.base==int32_t(sample_id+1));
      CHECK(!snapshot.genome_storage.next(cursor,entry));
    }
    CHECK(leaves[0]&&leaves[1]&&leaves[2]);
    CHECK(source_memory.current()==source_live&&source_memory.allocation_count()==source_allocations&&
      source_memory.tracked_copy_bytes()==source_copies);
    CHECK(!memcmp(&source_genomes,&source.genome_storage.metrics(),sizeof(source_genomes)));
  }
  CHECK(!seed_memory.current()&&!source_memory.current()&&!private_memory.current());
  CHECK(!private_memory.scratch_current());
}
}
int main() {
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  constexpr uint64_t move_counts[]{0,4};
  for (auto backend:backends) for (auto mode:modes) for (auto moves:move_counts) crossing(backend,mode,moves);
  return failures?1:0;
}
