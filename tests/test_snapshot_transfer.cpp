#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include "../src/graph_internal.hpp"
#include "../src/genome_transfer.hpp"
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
using namespace ogi_phylo::snapshot_detail;
namespace {
int failures{};
void check(bool okay, int line) {
  if (!okay) { printf("snapshot transfer assertion failed at %d\n",line); ++failures; }
}
#define CHECK(value) check(bool(value),__LINE__)
constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
struct link { uint64_t parent{},child{},clade{}; };
constexpr int32_t positions[]{1,2,3,8};

// Two alternatives at each of three inner clades, sharing reference leaves.
// Both four-entry genomes share their first three entries. No batch-transfer
// logic, fingerprints, or imported handles are used to construct this fixture.
bool fixture(graph& g,const load_options& options,error& err,bool finalized=true,
             bool alternate=false,bool permuted=false) {
  link links[18]{}; size_t used{};
  auto append=[&](uint64_t p,uint64_t c,uint64_t clade) { links[used++]={p,c,clade}; };
  append(0,1,0); append(0,2,0);
  for (uint64_t parent=1;parent<=2;++parent) {
    append(parent,3,0); append(parent,4,0); append(parent,5,1); append(parent,6,1);
  }
  for (uint64_t parent=3;parent<=6;++parent) for (uint64_t side=0;side<2;++side) {
    auto leaf=(parent<5?0:2)+side;
    if (alternate && (leaf==0 || leaf==2)) leaf^=2;
    append(parent,7+leaf,side);
  }
  auto base=[](uint64_t node,size_t site)->int32_t {
    return !node || node>=7?0:site<3?1:int32_t(1+(node-1)%2);
  };
  uint64_t mutations{};
  for (auto e:links) for (size_t site=0;site<4;++site) mutations+=base(e.parent,site)!=base(e.child,site);
  if (!g.initialize({.nodes=11,.edges=18,.mutations=mutations,.alleles=mutations,.strings=14,.samples=4},options,err)) return false;
  for (uint64_t i=0;i<8;++i) g.strings[i]='A'; g.reference_sequence={0,8};
  constexpr uint8_t labels[]{'z','a',0,'a',0xc3,0xa9};
  constexpr text_ref samples[]{{8,1},{9,2},{11,1},{12,2}};
  for (uint64_t i=0;i<6;++i) g.strings[8+i]=labels[i];
  for (uint64_t i=0;i<4;++i) {
    auto& n=g.nodes[7+i]; n.compat_sample_present=true; n.compat_sample=samples[i];
    n.samples_begin=i; n.sample_count=1; g.samples[i]=samples[i];
  }
  for (uint64_t i=0;i<11;++i) g.nodes[i].source_id=int64_t(permuted?900-i*19:100+i*7);
  uint64_t written{};
  for (size_t i=0;i<used;++i) {
    auto source=links[permuted?used-1-i:i]; auto& e=g.edges[i];
    e={.source_id=int64_t(1000+i*31),.parent=source.parent,.child=source.child,
       .clade=permuted && source.parent?1-source.clade:source.clade,.mutation_begin=written,.weight=1.0f};
    for (size_t site=0;site<4;++site) if (base(source.parent,site)!=base(source.child,site)) {
      g.mutations[written]={.position=positions[site],.parent=base(source.parent,site),.alleles_begin=written,.allele_count=1};
      g.alleles[written++]=base(source.child,site); ++e.mutation_count;
    }
  }
  return written==mutations && (!finalized || finalize_graph(g,options,err));
}

bool same_files(FILE* a,FILE* b) {
  if (!a || !b || fseek(a,0,SEEK_SET) || fseek(b,0,SEEK_SET)) return false;
  for (;;) {
    const auto x=fgetc(a),y=fgetc(b);
    if (x!=y) return false;
    if (x==EOF) return !ferror(a)&&!ferror(b);
  }
}
bool same_dump(const graph& a,const graph& b,error& err) {
  FILE* x=tmpfile(); FILE* y=tmpfile();
  const auto equal=x && y && dump_graph(a,fileno(x),err) && dump_graph(b,fileno(y),err) && same_files(x,y);
  if (x) fclose(x); if (y) fclose(y); return equal;
}
bool same_native(const graph& a,const graph& b,error& err) {
  char directory[]="/tmp/ogi-phylo-transfer-bytes-XXXXXX"; if (!mkdtemp(directory)) return false;
  char x[128],y[128]; snprintf(x,sizeof(x),"%s/a.pb",directory); snprintf(y,sizeof(y),"%s/b.pb",directory);
  memory_budget writer{uint64_t{1}<<20};
  bool equal=save_native(a,x,writer,err) && save_native(b,y,writer,err);
  FILE* left=equal?fopen(x,"rb"):nullptr; FILE* right=equal?fopen(y,"rb"):nullptr;
  equal=equal && same_files(left,right);
  if (left) fclose(left); if (right) fclose(right);
  unlink(x); unlink(y); return !rmdir(directory) && equal && !writer.current();
}
bool reconstruct(const graph& original,graph& result,const load_options& options,error& err) {
  char directory[]="/tmp/ogi-phylo-transfer-rebuild-XXXXXX"; if (!mkdtemp(directory)) return false;
  char path[128]; snprintf(path,sizeof(path),"%s/a.pb",directory); memory_budget writer{uint64_t{1}<<20};
  bool okay=save_native(original,path,writer,err);
  if (okay) {
    input_source input{};
    okay=input.open(path,{},*options.memory,err) && load_native(input.view(),options,result,err) && finalize_graph(result,options,err);
  }
  unlink(path); return !rmdir(directory) && okay && !writer.current();
}
void scientific_oracle(const graph& g,memory_budget& memory,error& err) {
  buffer<genome_entry> entries{memory,true};
  for (uint64_t i=0;i<g.nodes.size();++i) {
    CHECK(materialize_genome(g,i,entries,err));
    if (g.nodes[i].kind!=node_kind::inner) CHECK(entries.empty());
    else {
      CHECK(entries.size()==4);
      for (size_t j=0;j<entries.size() && j<4;++j) {
        CHECK(entries[j].position==positions[j]);
        CHECK(j<3?entries[j].base==1:entries[j].base==1 || entries[j].base==2);
      }
    }
  }
  CHECK(validate_semantics(g,{.memory=&memory},err)); CHECK(validate_semantics_dense(g,{.memory=&memory},err));
}
void same_genomes(const graph& a,const graph& b,memory_budget& memory,error& err) {
  CHECK(a.nodes.size()==b.nodes.size()); buffer<genome_entry> x{memory,true},y{memory,true};
  for (uint64_t i=0;i<a.nodes.size() && i<b.nodes.size();++i) {
    CHECK(materialize_genome(a,i,x,err) && materialize_genome(b,i,y,err)); CHECK(x.size()==y.size());
    for (size_t j=0;j<x.size() && j<y.size();++j) CHECK(x[j].position==y[j].position && x[j].base==y[j].base);
  }
}

void lifecycle(storage_backend owner_backend,storage_backend output_backend,genome_mode owner_mode,
               genome_mode output_mode,bool collisions) {
  memory_budget owner_memory{uint64_t{16}<<20},output_memory{uint64_t{32}<<20},oracle{uint64_t{16}<<20}; error err{};
  load_options owner{.memory=&owner_memory,.storage=owner_backend,.genomes=owner_mode,.force_hash_collisions=collisions};
  load_options output{.memory=&output_memory,.storage=output_backend,.genomes=output_mode,.force_hash_collisions=collisions};
  {
    graph saved{};
    {
      merge_dag merged{}; CHECK(merged.initialize(owner,err));
      { graph source{}; CHECK(fixture(source,owner,err)); CHECK(merged.add(source,err)); }
      const auto* node=&merged.node_at(1); const auto* edge=&merged.edge_at(0);
      const auto owned=owner_memory.current(),allocations=owner_memory.allocation_count();
      graph first{},repeated{}; CHECK(merged.snapshot(first,output,err)); scientific_oracle(first,oracle,err);
      const bool seeded=owner_mode==genome_mode::shared && output_mode==genome_mode::shared;
      CHECK(merged.metrics.snapshot_transfer_calls==uint64_t(seeded)); CHECK(merged.metrics.snapshot_transfer_failures==0);
      CHECK(merged.metrics.snapshot_transfer_roots==(seeded?first.nodes.size():0));
      CHECK(merged.metrics.snapshot_output_genome_branches==first.genome_storage.stored_nodes());
      CHECK(merged.metrics.snapshot_output_genome_branch_bytes==first.genome_storage.stored_node_bytes());
      CHECK(merged.metrics.snapshot_output_genome_index_bytes==first.genome_storage.index_bytes());
      if (seeded) {
        CHECK(first.metrics.genome_ns==0 && merged.metrics.snapshot_genome_ns==0);
        CHECK(merged.metrics.snapshot_transfer_branches==merged.metrics.snapshot_transfer_intern_attempts);
        CHECK(merged.metrics.snapshot_transfer_intern_attempts==merged.metrics.snapshot_transfer_intern_hits+merged.metrics.snapshot_transfer_new_branches);
        CHECK(merged.metrics.snapshot_transfer_map_slots==merged.metrics.snapshot_transfer_source_branches);
        CHECK(merged.metrics.snapshot_transfer_map_bytes==8*merged.metrics.snapshot_transfer_map_slots);
        CHECK(merged.metrics.snapshot_transfer_zeroed_bytes==merged.metrics.snapshot_transfer_map_bytes);
        CHECK(merged.metrics.snapshot_transfer_plan_ns<=merged.metrics.snapshot_transfer_ns);
      } else CHECK(merged.metrics.snapshot_transfer_ns==0 && merged.metrics.snapshot_seed_check_ns==0);
      CHECK(merged.snapshot(repeated,output,err)); CHECK(same_dump(first,repeated,err) && same_native(first,repeated,err));
      CHECK(owner_memory.current()==owned && owner_memory.allocation_count()==allocations && output_memory.scratch_current()==0);
      { graph earlier{}; CHECK(fixture(earlier,owner,err,true,true,true)); CHECK(merged.add(earlier,err)); }
      CHECK(merged.snapshot(saved,output,err)); scientific_oracle(saved,oracle,err);
      CHECK(node==&merged.node_at(1) && edge==&merged.edge_at(0)); scientific_oracle(first,oracle,err);
      merge_dag reverse{}; CHECK(reverse.initialize(owner,err));
      { graph a{},b{}; CHECK(fixture(a,owner,err,true,true,true)); CHECK(fixture(b,owner,err)); CHECK(reverse.add(a,err) && reverse.add(b,err)); }
      graph opposite{}; CHECK(reverse.snapshot(opposite,output,err)); CHECK(same_dump(saved,opposite,err) && same_native(saved,opposite,err));
    }
    CHECK(owner_memory.current()==0); scientific_oracle(saved,oracle,err);
    graph normal{}; load_options rebuild{.memory=&oracle,.storage=output_backend,.genomes=output_mode};
    CHECK(reconstruct(saved,normal,rebuild,err)); same_genomes(saved,normal,oracle,err);
    CHECK(same_dump(saved,normal,err) && same_native(saved,normal,err));
  }
  CHECK(owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

void seed_all(const graph& source,graph& target,shared_genome_transfer& session,error& err,uint64_t count=11) {
  CHECK(session.prepare(source.genome_storage,target.genome_storage,err));
  for (uint64_t i=0;i<count;++i) CHECK(session.import(source.nodes[i].genome,target.nodes[i].genome,err));
}
void corrupt_structure(graph& g,unsigned variant) {
  switch (variant) {
    case 0: g.reference_sequence.size=0; break;
    case 1: g.reference_id={__UINT64_MAX__,1}; break;
    case 2: g.nodes[1].compat_sample={__UINT64_MAX__,1}; break;
    case 3: g.nodes[7].samples_begin=__UINT64_MAX__; break;
    case 4: g.nodes[1].annotations_begin=1; break;
    case 5: g.samples[0]={__UINT64_MAX__,1}; break;
    case 6: g.mutations[0].chromosome={__UINT64_MAX__,1}; break;
    case 7: g.mutations[0].alleles_begin=__UINT64_MAX__; break;
    case 8: g.mutations[0].position=0; break;
    case 9: g.mutations[0].parent=4; break;
    case 10: g.mutations[0].has_reference=true; g.mutations[0].reference=4; break;
    case 11: g.alleles[0]=4; break;
    case 12: g.edges[0].parent=g.nodes.size(); break;
    case 13: g.edges[0].parent=g.edges[0].child; break;
    case 14: g.edges[0].mutation_begin=__UINT64_MAX__; break;
    case 15: g.edges[1].parent=3; break; // 2 -> 3 -> 2 cycle.
    case 16: g.edges[1].child=1; break; // Two roots.
    case 17: g.edges[0].clade=g.edges[1].clade=1; break;
    case 18: g.edges[3].child=g.edges[2].child; break;
    case 19: g.nodes[1].sample_count=1; break;
  }
}
void structural_checks(storage_backend backend) {
  memory_budget memory{uint64_t{32}<<20}; error err{}; load_options options{.memory=&memory,.storage=backend,.genomes=genome_mode::shared};
  {
    graph source{}; CHECK(fixture(source,options,err));
    for (unsigned variant=0;variant<20;++variant) {
      graph seeded{},normal{}; CHECK(fixture(seeded,options,err,false) && fixture(normal,options,err,false));
      shared_genome_transfer session{}; seed_all(source,seeded,session,err);
      corrupt_structure(seeded,variant); corrupt_structure(normal,variant);
      CHECK(!finalize_shared_snapshot(seeded,options,session,err)); const auto code=err.code;
      CHECK(!seeded.finalized && !finalize_graph(normal,options,err) && !normal.finalized && err.code==code);
    }
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}

void seed_failures(storage_backend backend) {
  memory_budget memory{uint64_t{32}<<20}; error err{}; load_options options{.memory=&memory,.storage=backend,.genomes=genome_mode::shared};
  {
    graph source{}; CHECK(fixture(source,options,err));
    for (unsigned variant=0;variant<9;++variant) {
      graph target{},other{}; CHECK(fixture(target,options,err,false));
      shared_genome_transfer session{};
      if (variant==1) CHECK(session.prepare(source.genome_storage,target.genome_storage,err));
      else if (variant==2) {
        CHECK(fixture(other,options,err,false)); seed_all(source,other,session,err);
        // Populate different biological entries with coincident numeric root
        // IDs/counts: range validity is not a store-ownership certificate.
        genome_entry entries[]{{1,3},{2,3},{3,3},{8,1}}; genome_handle unrelated{};
        CHECK(target.genome_storage.from_entries(entries,4,unrelated,err));
        entries[3].base=2; CHECK(target.genome_storage.from_entries(entries,4,unrelated,err));
        for (uint64_t i=0;i<target.nodes.size();++i) target.nodes[i].genome=other.nodes[i].genome;
        int compared{}; CHECK(target.genome_storage.compare(target.nodes[1].genome,target.nodes[1].genome,compared,err));
      } else if (variant==8) {
        const auto occupied=memory.limit()-memory.current(); CHECK(memory.charge(occupied,err));
        CHECK(!session.prepare(source.genome_storage,target.genome_storage,err) && err.code==errc::resource_limit);
        memory.uncharge(occupied);
      } else if (variant>=3) {
        seed_all(source,target,session,err,variant==6?10:11);
        if (variant==3) { genome_handle unchanged{71,72}; CHECK(!session.import({0,1},unchanged,err)); CHECK(unchanged.id==71 && unchanged.count==72); }
        if (variant==4) ++target.nodes[1].genome.count;
        if (variant==5) target.nodes[0].genome=target.nodes[1].genome;
        if (variant==7) { genome_handle extra{}; CHECK(session.import({},extra,err)); }
      }
      uint64_t checked=__UINT64_MAX__;
      CHECK(!finalize_shared_snapshot(target,options,session,err,&checked));
      CHECK(err.code==errc::invalid_graph && !target.finalized && checked!=__UINT64_MAX__);
    }
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}

void budget_retry(storage_backend backend) {
  memory_budget owner_memory{uint64_t{16}<<20},generous{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    load_options owner{.memory=&owner_memory,.storage=backend,.genomes=genome_mode::shared};
    graph source{}; CHECK(fixture(source,owner,err)); merge_dag merged{};
    CHECK(merged.initialize(owner,err) && merged.add(source,err));
    const auto owner_bytes=owner_memory.current(),owner_allocations=owner_memory.allocation_count();
    load_options output{.memory=&generous,.storage=backend,.genomes=genome_mode::shared}; graph reference{};
    CHECK(merged.snapshot(reference,output,err)); const auto peak=generous.peak(),allocations=generous.allocation_count();
    CHECK(peak>0); const auto before=merged.metrics;
    memory_budget limited{peak-1};
    {
      load_options bounded{.memory=&limited,.storage=backend,.genomes=genome_mode::shared}; graph partial{};
      CHECK(!merged.snapshot(partial,bounded,err) && err.code==errc::resource_limit && merged.usable());
      CHECK(!partial.finalized && merged.metrics.snapshot_failures==before.snapshot_failures+1);
      CHECK(merged.metrics.snapshot_transfer_calls==before.snapshot_transfer_calls+1);
      CHECK(merged.metrics.snapshot_ns==before.snapshot_ns && merged.metrics.snapshot_genome_ns==before.snapshot_genome_ns &&
        merged.metrics.genome_branch_visits==before.genome_branch_visits && merged.metrics.genome_leaf_visits==before.genome_leaf_visits);
      CHECK(merged.metrics.snapshot_output_genome_branches==before.snapshot_output_genome_branches &&
        merged.metrics.snapshot_output_genome_branch_bytes==before.snapshot_output_genome_branch_bytes &&
        merged.metrics.snapshot_output_genome_index_bytes==before.snapshot_output_genome_index_bytes);
    }
    CHECK(limited.current()==0 && limited.scratch_current()==0);
    memory_budget exact{peak};
    {
      load_options bounded{.memory=&exact,.storage=backend,.genomes=genome_mode::shared}; graph retry{};
      CHECK(merged.snapshot(retry,bounded,err)); CHECK(exact.peak()==peak && exact.allocation_count()==allocations);
      CHECK(exact.scratch_current()==0 && same_dump(reference,retry,err) && same_native(reference,retry,err));
      scientific_oracle(retry,oracle,err);
    }
    CHECK(exact.current()==0 && exact.scratch_current()==0);
    CHECK(owner_memory.current()==owner_bytes && owner_memory.allocation_count()==owner_allocations);
  }
  CHECK(owner_memory.current()==0 && generous.current()==0 && oracle.current()==0);
}

void late_finalization_failure(storage_backend backend) {
  memory_budget source_memory{uint64_t{8}<<20},output_memory{uint64_t{8}<<20}; error err{};
  {
    load_options source_options{.memory=&source_memory,.storage=backend,.genomes=genome_mode::shared};
    load_options output{.memory=&output_memory,.storage=backend,.genomes=genome_mode::shared};
    graph source{}; CHECK(fixture(source,source_options,err));
    {
      graph partial{}; CHECK(fixture(partial,output,err,false)); shared_genome_transfer session{};
      seed_all(source,partial,session,err);
      const auto occupied=output_memory.limit()-output_memory.current(); CHECK(output_memory.charge(occupied,err));
      uint64_t seed_checks=__UINT64_MAX__;
      CHECK(!finalize_shared_snapshot(partial,output,session,err,&seed_checks));
      CHECK(err.code==errc::resource_limit && !partial.finalized && seed_checks==0 && session.metrics().failures==0);
      output_memory.uncharge(occupied);
    }
    CHECK(output_memory.current()==0 && output_memory.scratch_current()==0);
    graph retry{}; CHECK(fixture(retry,output,err,false)); shared_genome_transfer fresh{}; seed_all(source,retry,fresh,err);
    CHECK(finalize_shared_snapshot(retry,output,fresh,err)); fresh.release_workspace();
    CHECK(!fresh.prepared() && output_memory.scratch_current()==0);
    scientific_oracle(retry,source_memory,err);
  }
  CHECK(source_memory.current()==0 && output_memory.current()==0);
}

void matched_finalizer_peaks(storage_backend backend) {
  memory_budget source_memory{uint64_t{8}<<20}; error err{};
  {
    load_options owner{.memory=&source_memory,.storage=backend,.genomes=genome_mode::shared};
    graph source{}; CHECK(fixture(source,owner,err)); uint64_t peaks[2]{};
    for (unsigned seeded=0;seeded<2;++seeded) {
      memory_budget output_memory{uint64_t{8}<<20};
      {
        load_options output{.memory=&output_memory,.storage=backend,.genomes=genome_mode::shared}; graph target{};
        CHECK(fixture(target,output,err,false));
        if (seeded) {
          shared_genome_transfer session{}; seed_all(source,target,session,err);
          CHECK(finalize_shared_snapshot(target,output,session,err));
        } else CHECK(finalize_graph(target,output,err));
        peaks[seeded]=output_memory.peak();
      }
      CHECK(output_memory.current()==0 && output_memory.scratch_current()==0);
    }
    // A matched payload/allocator comparison, not a budget-parity assumption.
    printf("bounded finalizer peaks %s reconstructed=%llu seeded=%llu\n",backend==storage_backend::chain?"chain":"cdra",
      (unsigned long long)peaks[0],(unsigned long long)peaks[1]);
    for (unsigned seeded=0;seeded<2;++seeded) {
      memory_budget legacy_limit{peaks[0]};
      {
        load_options output{.memory=&legacy_limit,.storage=backend,.genomes=genome_mode::shared}; graph target{};
        bool okay=fixture(target,output,err,false); shared_genome_transfer session{};
        if (seeded) {
          okay=okay && session.prepare(source.genome_storage,target.genome_storage,err);
          for (uint64_t i=0;okay && i<target.nodes.size();++i) okay=session.import(source.nodes[i].genome,target.nodes[i].genome,err);
          okay=okay && finalize_shared_snapshot(target,output,session,err);
        } else okay=okay && finalize_graph(target,output,err);
        CHECK(okay==(!seeded || peaks[1]<=peaks[0]));
        if (!okay) CHECK(err.code==errc::resource_limit && !target.finalized);
      }
      CHECK(legacy_limit.current()==0 && legacy_limit.scratch_current()==0);
    }
    memory_budget exact{peaks[1]};
    {
      load_options output{.memory=&exact,.storage=backend,.genomes=genome_mode::shared}; graph target{};
      CHECK(fixture(target,output,err,false)); shared_genome_transfer session{}; seed_all(source,target,session,err);
      CHECK(finalize_shared_snapshot(target,output,session,err)); CHECK(exact.peak()==peaks[1]);
    }
    CHECK(exact.current()==0);
  }
  CHECK(source_memory.current()==0);
}

void alternative_trust(storage_backend backend,genome_mode mode) {
  memory_budget memory{uint64_t{16}<<20}; error err{}; load_options options{.memory=&memory,.storage=backend,.genomes=mode};
  {
    graph invalid{}; CHECK(fixture(invalid,options,err,false));
    // Leaf 7's first incoming edge is from node3. Change only node4's
    // alternative write at site1, leaving every scalar/range valid.
    uint64_t changed{};
    for (uint64_t i=0;i<invalid.edges.size();++i) if (invalid.edges[i].parent==4 && invalid.edges[i].child==7) {
      invalid.alleles[invalid.mutations[invalid.edges[i].mutation_begin].alleles_begin]=2; ++changed;
    }
    CHECK(changed==1 && finalize_graph(invalid,options,err));
    CHECK(!validate_semantics(invalid,options,err) && err.code==errc::invalid_graph);
    merge_dag rejected{}; CHECK(rejected.initialize(options,err)); CHECK(!rejected.add(invalid,err));
    CHECK(err.code==errc::invalid_graph && !rejected.usable());
    graph nonfinite{}; CHECK(fixture(nonfinite,options,err,false));
    uint32_t nan=0x7fc00000U; memcpy(&nonfinite.edges[0].weight,&nan,sizeof(nan));
    CHECK(finalize_graph(nonfinite,options,err));
    merge_dag finite_only{}; CHECK(finite_only.initialize(options,err)); CHECK(!finite_only.add(nonfinite,err));
    CHECK(err.code==errc::invalid_graph);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
}  // namespace

int main() {
  for (auto owner:backends) for (auto output:backends) for (auto owner_mode:modes) for (auto output_mode:modes) {
    lifecycle(owner,output,owner_mode,output_mode,false);
    if (owner_mode==genome_mode::shared && output_mode==genome_mode::shared) lifecycle(owner,output,owner_mode,output_mode,true);
  }
  for (auto backend:backends) {
    structural_checks(backend); seed_failures(backend); budget_retry(backend);
    late_finalization_failure(backend); matched_finalizer_peaks(backend);
    for (auto mode:modes) alternative_trust(backend,mode);
  }
  if (!failures) printf("snapshot transfer tests passed\n");
  return failures?1:0;
}
