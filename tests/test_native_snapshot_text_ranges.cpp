#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/spr.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent U295 public-contract original. ROOT installs only after the
// reviewed all-production source-first barrier. No producer implementation or
// current production diff was read while authoring this body; no author run.
namespace {
using namespace ogi_phylo;
constexpr uint64_t none = spr_no_id;
const char* stage = "setup";
uint64_t raw_loads{}, snapshots{}, intended_denials{};
#define CHECK(x) do { if (!(x)) { \
  fprintf(stderr,"native_snapshot_text_ranges:%d %s stage=%s\n",__LINE__,#x,stage); \
  abort(); } } while (false)

struct encoded {
  uint8_t data[32768]{};
  size_t size{};
  void clear() { size = 0; }
  void put(uint8_t value) { CHECK(size < sizeof(data)); data[size++] = value; }
  void varint(uint64_t value) {
    do { const auto byte = uint8_t(value & 127); value >>= 7;
      put(uint8_t(byte | (value ? 128 : 0))); } while (value);
  }
  void integer(unsigned field, uint64_t value) { varint(uint64_t(field) << 3); varint(value); }
  size_t bytes(unsigned field, const uint8_t* value, size_t length) {
    varint((uint64_t(field) << 3) | 2); varint(length);
    const auto start = size;
    for (size_t i = 0; i < length; ++i) put(value[i]);
    return start;
  }
  size_t message(unsigned field, const encoded& value) { return bytes(field,value.data,value.size); }
  byte_view view(uint64_t offset = 901) const { return {data,size,offset}; }
};

void ref(text_ref actual, uint64_t offset, uint64_t size) {
  CHECK(actual.offset == offset && actual.size == size);
}
void drained(const memory_budget& memory) {
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}
void diagnostic(const error& e, errc code, uint64_t offset, const char* message) {
  CHECK(e.code == code && e.offset == offset && !strcmp(e.message,message));
}
void plan(const graph& g, uint64_t nodes, uint64_t edges, uint64_t mutations,
          uint64_t alleles, uint64_t strings, uint64_t samples, uint64_t annotations) {
  CHECK(g.plan.nodes == nodes && g.nodes.size() == nodes);
  CHECK(g.plan.edges == edges && g.edges.size() == edges);
  CHECK(g.plan.mutations == mutations && g.mutations.size() == mutations);
  CHECK(g.plan.alleles == alleles && g.alleles.size() == alleles);
  CHECK(g.plan.strings == strings && g.strings.size() == strings);
  CHECK(g.plan.samples == samples && g.samples.size() == samples);
  CHECK(g.plan.annotations == annotations && g.annotations.size() == annotations);
}
uint8_t chromosome_byte(uint64_t i) {
  constexpr uint8_t cycle[]{0,255,128,'A',7}; return cycle[i % 5];
}

encoded raw_fixture(size_t* second_edge_payload = nullptr) {
  encoded root, name, edge, mutation;
  const uint8_t S[]{'s',0,255}, Z[]{'z'}, T[]{'t',128}, R[]{'r',0,255};
  const uint8_t discarded[]{'o','l','d'}, ACGT[]{'A','C','G','T'};
  name.bytes(2,S,sizeof(S)); name.bytes(2,nullptr,0); name.integer(1,20);
  root.message(2,name); root.bytes(3,discarded,sizeof(discarded));
  uint8_t C[4099]; for (size_t i=0;i<sizeof(C);++i) C[i]=chromosome_byte(i);
  mutation.integer(1,1); mutation.integer(2,0); mutation.integer(3,1);
  mutation.bytes(5,discarded,sizeof(discarded)); mutation.bytes(5,C,sizeof(C));
  edge.integer(1,77); edge.integer(2,10); edge.integer(4,20); edge.message(5,mutation);
  root.message(1,edge);
  name.clear(); name.bytes(2,Z,sizeof(Z)); name.integer(1,uint64_t(-7)); root.message(2,name);
  root.bytes(4,discarded,1);
  edge.clear(); mutation.clear();
  mutation.integer(1,2); mutation.integer(2,1); mutation.integer(3,2);
  edge.integer(1,88); edge.integer(2,10); edge.integer(3,1); edge.integer(4,uint64_t(-7));
  edge.message(5,mutation);
  const auto payload = root.message(1,edge);
  if (second_edge_payload) *second_edge_payload = payload;
  name.clear(); name.bytes(2,nullptr,0); name.bytes(2,T,sizeof(T)); name.integer(1,20);
  root.message(2,name); root.bytes(3,R,sizeof(R)); root.bytes(4,ACGT,sizeof(ACGT));
  const uint8_t unknown[]{0,128,255}; root.bytes(100,unknown,sizeof(unknown));
  return root;
}
uint8_t raw_expected_byte(uint64_t i) {
  if (i < 4099) return chromosome_byte(i);
  constexpr uint8_t tail[]{'r',0,255,'A','C','G','T','s',0,255,'z','t',128};
  CHECK(i < 4112); return tail[i-4099];
}
void check_raw(const graph& g) {
  CHECK(!g.finalized && g.format == source_format::native);
  plan(g,3,2,2,2,4112,5,0);
  CHECK(g.nodes[0].source_id == -7 && g.nodes[1].source_id == 10 && g.nodes[2].source_id == 20);
  CHECK(g.edges[0].source_id == 77 && g.edges[0].parent == 1 && g.edges[0].child == 2 && !g.edges[0].clade);
  CHECK(g.edges[1].source_id == 88 && g.edges[1].parent == 1 && g.edges[1].child == 0 && g.edges[1].clade == 1);
  for (uint64_t i=0;i<2;++i) {
    const auto& e=g.edges[i]; const auto& m=g.mutations[i];
    CHECK(e.mutation_begin == i && e.mutation_count == 1 && e.weight == 0);
    CHECK(m.position == int32_t(i+1) && m.parent == int32_t(i));
    CHECK(m.alleles_begin == i && m.allele_count == 1 && !m.has_reference && m.reference == 0);
    CHECK(g.alleles[i] == int32_t(i+1));
  }
  ref(g.mutations[0].chromosome,0,4099); ref(g.mutations[1].chromosome,4099,0);
  ref(g.reference_id,4099,3); ref(g.reference_sequence,4102,4);
  constexpr text_ref samples[]{{4109,1},{4106,3},{4109,0},{4110,0},{4110,2}};
  for (uint64_t i=0;i<5;++i) ref(g.samples[i],samples[i].offset,samples[i].size);
  CHECK(g.nodes[0].samples_begin == 0 && g.nodes[0].sample_count == 1 && g.nodes[0].compat_sample_present);
  CHECK(g.nodes[1].samples_begin == 1 && g.nodes[1].sample_count == 0 && !g.nodes[1].compat_sample_present);
  CHECK(g.nodes[2].samples_begin == 1 && g.nodes[2].sample_count == 4 && g.nodes[2].compat_sample_present);
  ref(g.nodes[0].compat_sample,4109,1); ref(g.nodes[1].compat_sample,0,0); ref(g.nodes[2].compat_sample,4110,0);
  for (uint64_t i=0;i<4112;++i) CHECK(g.strings[i] == raw_expected_byte(i));
  CHECK(g.metrics.copied_bytes == 4112 && g.metrics.source_records == 2);
  CHECK(g.metrics.workers_used == 1 && g.metrics.worker_stack_bytes == 0);
}
void native_binary(storage_backend backend) {
  stage="native literal binary,last-wins,empty fields and retired encoding";
  memory_budget memory{uint64_t{64}<<20}; error e{};
  {
    graph g{};
    {
      auto input=raw_fixture();
      CHECK(load_native(input.view(),{.memory=&memory,.storage=backend},g,e)); ++raw_loads;
      memset(input.data,0x5a,input.size);
    }
    check_raw(g);
  }
  drained(memory);
}

encoded batch_fixture() {
  encoded root, edge, mutation, name;
  for (uint64_t i=0;i<257;++i) {
    edge.clear(); mutation.clear();
    uint8_t chromosome[33];
    for (uint64_t j=0;j<33;++j) chromosome[j]=chromosome_byte(i+j);
    mutation.integer(1,1); mutation.integer(2,0); mutation.integer(3,0);
    mutation.bytes(5,chromosome,sizeof(chromosome));
    edge.integer(1,1000+i); edge.integer(2,i); edge.integer(4,i+1); edge.message(5,mutation);
    root.message(1,edge);
  }
  const uint8_t R[]{'R'}, A[]{'A'}, N[]{'N'};
  root.bytes(3,R,1); root.bytes(4,A,1); name.bytes(2,N,1); name.integer(1,257); root.message(2,name);
  return root;
}
void check_batch(const graph& g, uint32_t workers) {
  CHECK(!g.finalized && g.format == source_format::native);
  plan(g,258,257,257,257,8484,1,0);
  for (uint64_t i=0;i<258;++i) {
    const auto& n=g.nodes[i]; CHECK(n.source_id == int64_t(i) && n.samples_begin == 0);
    CHECK(n.sample_count == uint64_t(i==257) && n.compat_sample_present == (i==257));
    ref(n.compat_sample,i==257?8483:0,i==257?1:0);
  }
  for (uint64_t i=0;i<257;++i) {
    const auto& x=g.edges[i]; const auto& m=g.mutations[i];
    CHECK(x.source_id == int64_t(1000+i) && x.parent == i && x.child == i+1 && x.clade == 0);
    CHECK(x.mutation_begin == i && x.mutation_count == 1 && x.weight == 0);
    CHECK(m.position == 1 && m.parent == 0 && m.alleles_begin == i && m.allele_count == 1);
    CHECK(!m.has_reference && m.reference == 0 && g.alleles[i] == 0);
    ref(m.chromosome,33*i,33);
    for (uint64_t j=0;j<33;++j) CHECK(g.strings[33*i+j] == chromosome_byte(i+j));
  }
  ref(g.reference_id,8481,1); ref(g.reference_sequence,8482,1); ref(g.samples[0],8483,1);
  CHECK(g.strings[8481] == 'R' && g.strings[8482] == 'A' && g.strings[8483] == 'N');
  CHECK(g.metrics.source_records == 257 && g.metrics.copied_bytes == 8484);
  CHECK(g.metrics.workers_used == workers && g.metrics.worker_stack_bytes == uint64_t(workers-1)*262144);
}
void native_batches(storage_backend backend) {
  stage="native257-edge literal two-batch geometry and exact end";
  memory_budget serial_memory{uint64_t{64}<<20}, parallel_memory{uint64_t{64}<<20}; error e{};
  {
    graph serial{},parallel{};
    {
      auto input=batch_fixture();
      CHECK(load_native(input.view(2003),{.memory=&serial_memory,.storage=backend},serial,e)); ++raw_loads;
      CHECK(load_native(input.view(2003),{.memory=&parallel_memory,.storage=backend,.workers=3},parallel,e)); ++raw_loads;
      memset(input.data,0xa5,input.size);
    }
    // Both must match the external model; their mutual agreement alone is insufficient.
    check_batch(serial,1); check_batch(parallel,2);
    for (uint64_t i=0;i<8484;++i) CHECK(serial.strings[i] == parallel.strings[i]);
  }
  drained(serial_memory); drained(parallel_memory);
}

void native_denials() {
  stage="native exact guard order,wire offsets and owned-budget denial";
  error e{};
  {
    graph g{};
    CHECK(!load_native({nullptr,1,901},{.workers=0},g,e)); ++intended_denials;
    diagnostic(e,errc::resource_limit,901,"native importer needs a memory budget");
  }
  memory_budget memory{uint64_t{64}<<20};
  constexpr uint32_t worker_denials[]{0,65};
  for (auto workers:worker_denials) {
    e={};
    graph g{}; CHECK(!load_native({nullptr,1,901},{.memory=&memory,.workers=workers},g,e)); ++intended_denials;
    diagnostic(e,errc::resource_limit,901,"native worker budget must be 1..64"); CHECK(g.memory == nullptr);
  }
  {
    graph g{}; CHECK(!load_native({nullptr,1,901},{.memory=&memory},g,e)); ++intended_denials;
    diagnostic(e,errc::malformed,901,"null native input"); CHECK(g.memory == nullptr);
  }
  CHECK(memory.allocation_count() == 0);
  {
    graph g{}; CHECK(!load_native({nullptr,0,901},{.memory=&memory},g,e)); ++intended_denials;
    diagnostic(e,errc::resource_limit,0,"node or edge limit exceeded"); CHECK(g.memory == nullptr);
  }
  {
    const uint8_t truncated[]{0x1a,2,'A'}; graph g{};
    CHECK(!load_native({truncated,sizeof(truncated),901},{.memory=&memory},g,e)); ++intended_denials;
    diagnostic(e,errc::malformed,903,"truncated protobuf field"); CHECK(g.memory == nullptr);
  }
  size_t edge_payload{}; const auto input=raw_fixture(&edge_payload);
  for (unsigned denial=0;denial<3;++denial) {
    graph g{}; load_options options{.memory=&memory};
    if (denial==0) options.max_record_bytes=1;
    if (denial==1) options.max_nodes=2;
    if (denial==2) options.max_edges=1;
    CHECK(!load_native(input.view(),options,g,e)); ++intended_denials;
    if (denial==0) diagnostic(e,errc::resource_limit,903,"protobuf record exceeds max_record_bytes");
    if (denial==1) diagnostic(e,errc::resource_limit,901,"native node limit exceeded");
    if (denial==2) diagnostic(e,errc::resource_limit,901+edge_payload,"native edge limit exceeded");
  }
  drained(memory);
  memory_budget tiny{64};
  {
    graph g{}; CHECK(!load_native(input.view(),{.memory=&tiny},g,e)); ++intended_denials;
    diagnostic(e,errc::resource_limit,0,"owned-memory budget exceeded");
  }
  drained(tiny);
}

constexpr uint64_t source_parent[]{none,0,1,1,2,2};
constexpr int32_t state[7][4]{{0,1,2,3},{1,1,2,3},{1,2,2,3},{1,1,3,3},
                             {3,2,2,3},{1,2,2,0},{1,1,2,3}};
constexpr text_ref sample_refs[]{{7,3},{10,2},{12,1},{16403,0},{7,3}};
constexpr text_ref annotation_refs[]{{16,4},{16,4},{16403,0},{4,3}};
uint8_t snapshot_byte(uint64_t i) {
  constexpr uint8_t prefix[]{'A','C','G','T','R',0,255,'a',0,128,'b',255,'c','L',0,254,'N',0,255,7};
  constexpr uint8_t cycle[]{255,0,128,7,42};
  CHECK(i < 16403); return i < sizeof(prefix) ? prefix[i] : cycle[(i-sizeof(prefix))%5];
}
int32_t base_at(uint64_t id, uint64_t site, bool empty) { return empty ? int32_t(site) : state[id][site]; }
void make_tree(graph& g, const load_options& options, error& e, bool annotations, bool empty) {
  CHECK(g.initialize({.nodes=6,.edges=5,.mutations=empty?0ULL:5ULL,.alleles=empty?0ULL:5ULL,
    .strings=16403,.samples=5,.annotations=annotations?4ULL:0ULL},options,e));
  g.format=source_format::fasta_newick; g.reference_sequence={0,4}; g.reference_id={4,3};
  for (uint64_t i=0;i<16403;++i) g.strings[i]=snapshot_byte(i);
  for (uint64_t i=0;i<5;++i) g.samples[i]=sample_refs[i];
  if (annotations) {
    for (uint64_t i=0;i<4;++i) g.annotations[i]=annotation_refs[i];
    g.nodes[1].annotations_begin=0; g.nodes[1].annotation_count=2;
  }
  g.nodes[3].label={13,3};
  for (uint64_t id=0;id<6;++id) {
    auto& n=g.nodes[id]; n.source_id=int64_t(100+id*17);
    if (id>=3) {
      n.samples_begin=id-3; n.sample_count=1; n.compat_sample=sample_refs[id-3];
      n.compat_sample_present=id!=4;
    }
  }
  uint64_t cursor{};
  for (uint64_t child=1;child<6;++child) {
    auto& x=g.edges[child-1];
    x={.source_id=int64_t(800+child),.parent=source_parent[child],.child=child,
      .clade=child==3 || child==5?1ULL:0ULL,.mutation_begin=cursor,.weight=float(child+1)};
    for (uint64_t site=0;site<4;++site) {
      const auto parent=base_at(source_parent[child],site,empty), value=base_at(child,site,empty);
      if (parent==value) continue;
      g.mutations[cursor]={.position=int32_t(site+1),.parent=parent,.alleles_begin=cursor,.allele_count=1};
      g.alleles[cursor++]=value; ++x.mutation_count;
    }
  }
  CHECK(cursor == (empty?0:5)); CHECK(finalize_graph(g,options,e)); CHECK(validate_semantics(g,options,e));
}
struct ledger {
  uint64_t current,peak,allocations,copies,scratch,scratch_peak;
  friend bool operator==(const ledger&,const ledger&) = default;
};
ledger observe(const memory_budget& m) {
  return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};
}
void check_metadata(const graph& g, bool annotations) {
  CHECK(g.format == source_format::fasta_newick);
  CHECK(g.strings.size() == 16403 && g.samples.size() == 5 && g.annotations.size() == (annotations?4:0));
  for (uint64_t i=0;i<16403;++i) CHECK(g.strings[i] == snapshot_byte(i));
  for (uint64_t i=0;i<5;++i) ref(g.samples[i],sample_refs[i].offset,sample_refs[i].size);
  if (annotations) for (uint64_t i=0;i<4;++i) ref(g.annotations[i],annotation_refs[i].offset,annotation_refs[i].size);
  ref(g.reference_sequence,0,4); ref(g.reference_id,4,3);
}
void check_snapshot(const graph& g, bool annotations, bool empty, memory_budget& oracle) {
  error e{}; CHECK(g.finalized && g.root == 0);
  plan(g,6,5,empty?0:6,empty?0:6,16403,5,annotations?4:0); check_metadata(g,annotations);
  constexpr uint64_t ids[]{0,1,3,4,5,6};
  constexpr uint64_t parents[]{none,0,6,6,1,1};
  constexpr uint64_t children[]{1,2,0,0,0,2};
  bool seen_mutation[6]{};
  buffer<genome_entry> entries{oracle,true};
  for (uint64_t row=0;row<6;++row) {
    const auto id=ids[row]; const auto& n=g.nodes[row];
    CHECK(n.source_id == int64_t(id) && n.outgoing_count == children[row]);
    CHECK(n.incoming_count == uint64_t(row!=0));
    CHECK(n.kind == (row==0?node_kind::ua:children[row]?node_kind::inner:node_kind::leaf));
    if (row) {
      const auto& x=g.edges[g.incoming[n.incoming_begin]];
      CHECK(x.child == row && x.parent < 6 && g.nodes[x.parent].source_id == int64_t(parents[row]));
      CHECK(x.weight == (id==1?2.0f:1.0f));
      uint64_t changes{};
      for (uint64_t site=0;site<4;++site) {
        const auto parent=base_at(parents[row],site,empty), value=base_at(id,site,empty);
        if (parent==value) continue;
        CHECK(changes < x.mutation_count);
        const auto at=x.mutation_begin+changes; CHECK(at < g.mutations.size() && !seen_mutation[at]);
        seen_mutation[at]=true; const auto& m=g.mutations[at];
        CHECK(m.position == int32_t(site+1) && m.parent == parent && !m.has_reference && m.reference == 0);
        CHECK(m.alleles_begin == at && m.allele_count == 1 && g.alleles[at] == value);
        ref(m.chromosome,0,0); ++changes;
      }
      CHECK(x.mutation_count == changes);
    }
    CHECK(n.sample_count == uint64_t(id>=3 && id<=5));
    if (id>=3 && id<=5) {
      CHECK(n.samples_begin == id-3 && n.compat_sample_present == (id!=4));
      ref(n.compat_sample,sample_refs[id-3].offset,sample_refs[id-3].size);
    }
    if (id==3) ref(n.label,13,3); else ref(n.label,0,0);
    CHECK(n.annotation_count == uint64_t(annotations && id==1)*2);
    if (annotations && id==1) CHECK(n.annotations_begin == 0);
    CHECK(materialize_genome(g,row,entries,e)); uint64_t count{};
    for (uint64_t site=0;site<4;++site) if (base_at(id,site,empty)!=int32_t(site)) {
      CHECK(count < entries.size());
      CHECK(entries[count].position == int32_t(site+1) && entries[count].base == base_at(id,site,empty)); ++count;
    }
    CHECK(entries.size() == count);
  }
  for (uint64_t i=0;i<g.mutations.size();++i) CHECK(seen_mutation[i]);
  CHECK(validate_semantics(g,{.memory=&oracle},e));
}
void success_metrics_held(const spr_metrics& a, const spr_metrics& b) {
  CHECK(a.snapshot_ns == b.snapshot_ns && a.snapshot_genome_ns == b.snapshot_genome_ns && a.snapshot_structure_ns == b.snapshot_structure_ns);
  CHECK(a.snapshot_mutation_count_edges == b.snapshot_mutation_count_edges && a.snapshot_mutation_write_edges == b.snapshot_mutation_write_edges);
  CHECK(a.snapshot_mutation_count == b.snapshot_mutation_count && a.snapshot_mutation_write == b.snapshot_mutation_write);
  CHECK(a.snapshot_transfer_calls == b.snapshot_transfer_calls && a.snapshot_transfer_failures == b.snapshot_transfer_failures);
  CHECK(a.snapshot_output_genome_branches == b.snapshot_output_genome_branches && a.snapshot_plan_bytes == b.snapshot_plan_bytes);
  CHECK(a.accepted == b.accepted && a.attempted == b.attempted);
}
void snapshot_case(storage_backend base_backend, storage_backend output_backend,
                   genome_mode base_mode, genome_mode output_mode, bool annotations, bool empty) {
  constexpr uint64_t finalizer_adjacency_growth_copy = 16;
  stage="owned moved snapshot full binary tables,aliases and source retirement";
  memory_budget base_memory{uint64_t{64}<<20}, work_memory{uint64_t{64}<<20},
    output_memory{uint64_t{64}<<20}, oracle{uint64_t{16}<<20};
  {
    graph saved{}; error e{};
    const load_options output{.memory=&output_memory,.storage=output_backend,.genomes=output_mode};
    {
      graph base{};
      make_tree(base,{.memory=&base_memory,.storage=base_backend,.genomes=base_mode},e,annotations,empty);
      working_tree tree{};
      CHECK(tree.initialize(base,{.memory=&work_memory,.storage=base_backend,.genomes=base_mode},e,{.additional_node_slots=1}));
      spr_result move{}; CHECK(tree.apply(4,3,move,e));
      CHECK(move.src == 4 && move.dst == 3 && move.old_parent == 2 && move.old_destination_parent == 1);
      CHECK(move.suppressed && move.bridge_child == 5 && move.new_parent == 6);
      CHECK(!tree.node_at(2).active && tree.node_slots() == 7 && tree.live_node_count() == 6);
      const auto frozen_base=observe(base_memory), frozen_work=observe(work_memory);
      const auto before=tree.metrics;
      const auto copied=output_memory.tracked_copy_bytes();
      CHECK(tree.snapshot(saved,output,e)); ++snapshots;
      CHECK(observe(base_memory) == frozen_base && observe(work_memory) == frozen_work);
      CHECK(tree.metrics.snapshot_calls == before.snapshot_calls+1 && tree.metrics.snapshot_failures == before.snapshot_failures);
      CHECK(tree.metrics.snapshot_mutation_count_edges-before.snapshot_mutation_count_edges == 5);
      CHECK(tree.metrics.snapshot_mutation_write_edges-before.snapshot_mutation_write_edges == 5);
      CHECK(tree.metrics.snapshot_mutation_count-before.snapshot_mutation_count == (empty?0:6));
      CHECK(tree.metrics.snapshot_mutation_write-before.snapshot_mutation_write == (empty?0:6));
      // Empty genomes eliminate genome copies, but finalization still resizes
      // adjacency scratch through outgoing counts {1,2,0,0,0,2}. Growth 1->2
      // copies one live {uint64_t clade,edge} item:16 bytes. This held structural
      // component is added to the independently frozen complete metadata copy.
      if (empty) CHECK(output_memory.tracked_copy_bytes()-copied == (annotations?16547:16483)+finalizer_adjacency_growth_copy);
      check_snapshot(saved,annotations,empty,oracle);
      {
        graph repeated{}; const auto prior_copy=output_memory.tracked_copy_bytes();
        CHECK(tree.snapshot(repeated,output,e)); ++snapshots;
        if (empty) CHECK(output_memory.tracked_copy_bytes()-prior_copy == (annotations?16547:16483)+finalizer_adjacency_growth_copy);
        check_snapshot(repeated,annotations,empty,oracle);
      }
      const auto held=observe(output_memory);
      const auto guard_before=tree.metrics;
      CHECK(!tree.snapshot(saved,output,e)); ++intended_denials;
      diagnostic(e,errc::invalid_graph,0,"SPR snapshot needs a fresh graph and usable owner");
      CHECK(observe(output_memory) == held);
      CHECK(tree.metrics.snapshot_calls == guard_before.snapshot_calls+1 && tree.metrics.snapshot_failures == guard_before.snapshot_failures+1);
      success_metrics_held(tree.metrics,guard_before); check_snapshot(saved,annotations,empty,oracle);
      memory_budget tiny{1};
      {
        graph failed{}; auto requested=output; requested.memory=&tiny; const auto failed_before=tree.metrics;
        CHECK(!tree.snapshot(failed,requested,e)); ++intended_denials;
        diagnostic(e,errc::resource_limit,0,"owned-memory budget exceeded");
        CHECK(!failed.memory && !failed.nodes.size() && !failed.finalized && tree.usable());
        CHECK(tree.metrics.snapshot_calls == failed_before.snapshot_calls+1 && tree.metrics.snapshot_failures == failed_before.snapshot_failures+1);
        success_metrics_held(tree.metrics,failed_before);
      }
      drained(tiny);
      {
        graph retry{}; CHECK(tree.snapshot(retry,output,e)); ++snapshots;
        check_snapshot(retry,annotations,empty,oracle);
      }
      CHECK(observe(base_memory) == frozen_base && observe(work_memory) == frozen_work);
    }
    drained(base_memory); drained(work_memory);
    check_snapshot(saved,annotations,empty,oracle); CHECK(output_memory.scratch_current() == 0);
  }
  drained(base_memory); drained(work_memory); drained(output_memory); drained(oracle);
}
void empty_owner_denial() {
  stage="snapshot unusable owner guard";
  memory_budget memory; error e{};
  {
    working_tree tree{}; graph output{};
    CHECK(!tree.snapshot(output,{.memory=&memory},e)); ++intended_denials;
    diagnostic(e,errc::invalid_graph,0,"SPR snapshot needs a fresh graph and usable owner");
    CHECK(tree.metrics.snapshot_calls == 1 && tree.metrics.snapshot_failures == 1 && !output.memory);
    CHECK(memory.allocation_count() == 0 && memory.tracked_copy_bytes() == 0);
  }
  drained(memory);
}
} // namespace

int main() {
  static_assert(sizeof(text_ref) == 16);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for (auto backend:backends) { native_binary(backend); native_batches(backend); }
  native_denials(); empty_owner_denial();
  for (unsigned annotations=0;annotations<2;++annotations) {
    snapshot_case(storage_backend::chain,storage_backend::cdra,genome_mode::shared,genome_mode::copied,annotations!=0,false);
    snapshot_case(storage_backend::cdra,storage_backend::chain,genome_mode::copied,genome_mode::shared,annotations!=0,false);
    snapshot_case(storage_backend::chain,storage_backend::chain,genome_mode::shared,genome_mode::shared,annotations!=0,false);
    snapshot_case(storage_backend::chain,storage_backend::chain,genome_mode::copied,genome_mode::copied,annotations!=0,true);
  }
  CHECK(raw_loads == 6 && snapshots == 24 && intended_denials == 27);
  printf("native_snapshot_text_ranges raw_loads=%llu snapshots=%llu intended_denials=%llu literal_strings=4112/8484/16403 metadata_copies=16547/16483 finalizer_growth_copy=16 whole_copies=16563/16499 owners_current=0 scratch_current=0 PASS; physical pieces and timing unmeasured\n",
    static_cast<unsigned long long>(raw_loads),static_cast<unsigned long long>(snapshots),static_cast<unsigned long long>(intended_denials));
}
