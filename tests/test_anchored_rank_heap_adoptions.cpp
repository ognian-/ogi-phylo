#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include "../src/snapshot_keys.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Four independent consumer controls. No selected producer body was read.
using namespace ogi_phylo;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
const char* stage = "setup";
unsigned controls{};
#define REQUIRE(x) do { if (!(x)) { ::fprintf(stderr,"heap consumers:%d %s stage=%s\n",__LINE__,#x,stage); ::abort(); } } while (false)
struct ledger {
  uint64_t current{}, peak{}, allocations{}, copies{}, scratch{}, scratch_peak{};
  friend bool operator==(ledger, ledger) = default;
};
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
void drained(const memory_budget& m) { REQUIRE(!m.current() && !m.scratch_current()); }

void primary_names() {
  memory_budget source_memory{16*mib}, atlas_memory{16*mib}, validation_memory{16*mib};
  {
    graph source{}; error err{}; load_options so{.memory=&source_memory};
    REQUIRE(source.initialize({.nodes=8,.edges=7,.strings=4,.samples=4},so,err));
    // Unary UA0 plus a seven-node full binary tree, as in the held atlas tests.
    const uint64_t parents[]{0,0,1,1,2,2,3,3};
    uint64_t clades[8]{};
    source.strings[0]='A'; source.strings[1]=source.strings[2]=source.strings[3]='a';
    source.reference_sequence={0,1};
    for (uint64_t id=0;id<8;++id) {
      source.nodes[id].source_id=991; // Deliberately not a runtime leaf ID.
      if (id) source.edges[id-1]={.source_id=-17,.parent=parents[id],.child=id,.clade=clades[parents[id]]++};
      if (id<4) continue;
      auto& leaf=source.nodes[id]; leaf.label={1,1}; leaf.samples_begin=id-4; leaf.sample_count=1;
      source.samples[id-4]={1,1};
      leaf.compat_sample={2,2}; leaf.compat_sample_present=(id==4 || id==6);
    }
    REQUIRE(finalize_graph(source,so,err));
    REQUIRE(validate_semantics(source,{.memory=&validation_memory},err));
    drained(validation_memory);
    REQUIRE(source.root==0 && source.nodes[0].outgoing_count==1 && source.nodes[1].outgoing_count==2);
    for (uint64_t id=4;id<8;++id) REQUIRE(source.nodes[id].kind==node_kind::leaf && !source.nodes[id].genome.count);

    stage="A1 valid aa/a primary prefixes select runtime duplicate7";
    {
      const fitch_test::frozen before{source}; const auto budget=observe(source_memory);
      anchored_source atlas{}; err={};
      // Leaf order4..7 has names[aa,a,aa,a]. The existing four-key mixed
      // heap identity is[1,3,2,0], hence[5,7,6,4],first duplicate at7.
      REQUIRE(!atlas.initialize(source,17,{.memory=&atlas_memory},err));
      REQUIRE(err.code==errc::unsupported && err.offset==7);
      REQUIRE(!::strcmp(err.message,"anchored source repeats a sample name"));
      REQUIRE(before.unchanged(source) && observe(source_memory)==budget);
      drained(atlas_memory); ++controls;
    }
    stage="A2 equal primaries select runtime duplicate6";
    source.nodes[4].compat_sample=source.nodes[6].compat_sample={1,1};
    {
      const fitch_test::frozen before{source}; const auto budget=observe(source_memory);
      anchored_source atlas{}; err={};
      // Four equal names give[5,6,7,4],so the second name belongs to6.
      REQUIRE(!atlas.initialize(source,18,{.memory=&atlas_memory},err));
      REQUIRE(err.code==errc::unsupported && err.offset==6);
      REQUIRE(!::strcmp(err.message,"anchored source repeats a sample name"));
      REQUIRE(before.unchanged(source) && observe(source_memory)==budget);
      drained(atlas_memory); ++controls;
    }
  }
  drained(source_memory); drained(atlas_memory); drained(validation_memory);
}

void semantic_prefix_and_publication() {
  using namespace ogi_phylo::snapshot_detail;
  constexpr uint64_t maximum=__UINT64_MAX__;
  constexpr uint64_t references[]{maximum,4,9,maximum,4,9};
  memory_budget old_owner{4096}, new_owner{4096};
  {
    buffer<uint64_t> ranks{old_owner}; error err{}; rank_metrics metrics{};
    REQUIRE(ranks.resize(6,err));
    for (size_t i=0;i<6;++i) ranks[i]=references[i];
    auto* const old_pointer=ranks.data(); const auto old_capacity=ranks.capacity();
    const auto old_budget=observe(old_owner);
    stage="R1 named semantic failure suppresses later callbacks and holds aliased ranks";
    unsigned calls{};
    REQUIRE(!rank_reused(ranks.data(),nullptr,ranks.size(),new_owner,ranks,metrics,
      [&](uint64_t a,uint64_t b,int&,error& problem) {
        ++calls; REQUIRE(calls==1 && a==9 && b==maximum);
        return fail(problem,errc::io,304,"rank-prefix rejection");
      },err));
    REQUIRE(calls==1 && metrics.key_comparisons==1);
    REQUIRE(err.code==errc::io && err.offset==304 && !::strcmp(err.message,"rank-prefix rejection"));
    REQUIRE(ranks.data()==old_pointer && ranks.size()==6 && ranks.capacity()==old_capacity);
    for (size_t i=0;i<6;++i) REQUIRE(ranks[i]==references[i]);
    REQUIRE(observe(old_owner)==old_budget); drained(new_owner); ++controls;

    stage="R2 semantic ties retry and publish an independently owned ordinal array";
    err={}; unsigned successful_calls{};
    {
      // Immutable dictionary:4="a",9="a",MAX="aa". Its two semantic
      // classes are a<aa,independent of the helper's ID grouping or heap.
      REQUIRE(rank_reused(ranks.data(),nullptr,ranks.size(),new_owner,ranks,metrics,
        [&](uint64_t a,uint64_t b,int& compared,error&) {
          REQUIRE((a==4 || a==9 || a==maximum) && (b==4 || b==9 || b==maximum));
          ++successful_calls; compared=int(a==maximum)-int(b==maximum); return true;
        },err));
    }
    constexpr uint64_t expected[]{1,0,0,1,0,0};
    REQUIRE(ranks.size()==6 && successful_calls && metrics.key_comparisons==successful_calls);
    for (size_t i=0;i<6;++i) REQUIRE(ranks[i]==expected[i]);
    REQUIRE(!old_owner.current() && !old_owner.scratch_current());
    // Existing exact allocation:6u64 payload +16-byte allocation header.
    REQUIRE(new_owner.current()==64 && new_owner.scratch_current()==64);
    ++controls;
    // No old aliased input is read after successful owner replacement.
  }
  drained(old_owner); drained(new_owner);
}
}

int main() {
  primary_names(); semantic_prefix_and_publication(); REQUIRE(controls==4);
  ::puts("anchored/rank heap consumers:4 controls;duplicate runtimeIDs7/6,named9/MAX failure,tied ordinals and owner publication: PASS");
}
