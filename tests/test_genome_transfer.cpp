#include "../src/genome_transfer.hpp"
#include <stdio.h>

using namespace ogi_phylo;
using namespace ogi_phylo::snapshot_detail;
namespace {
int failures{};
void check(bool okay, int line) {
  if (!okay) { printf("genome-transfer assertion failed at %d\n", line); ++failures; }
}
#define CHECK(expression) check(bool(expression), __LINE__)
constexpr storage_backend backends[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr bool collision_modes[]{false,true};
constexpr uint64_t leaf_tag = uint64_t{1} << 63;
struct fixture {
  memory_budget memory;
  storage_pool pool{};
  genome_store store{};
  error err{};
  explicit fixture(uint64_t cap = uint64_t{64} << 20) : memory{cap} {}
  bool initialize(storage_backend backing, genome_mode mode = genome_mode::shared, bool collisions = false) {
    return pool.initialize(memory, backing, err) && store.initialize(memory, pool, mode, err, collisions);
  }
};
uint64_t random_state = 0xa189765432fd8713ULL;
uint64_t random_value() {
  random_state ^= random_state << 13; random_state ^= random_state >> 7; random_state ^= random_state << 17;
  return random_state;
}
bool equal_entries(const genome_store& store, genome_handle handle,
                    const genome_entry* expected, size_t count) {
  memory_budget oracle_memory{uint64_t{1} << 20}; buffer<genome_entry> actual{oracle_memory}; error err{};
  if (!store.materialize(handle, actual, err) || actual.size() != count) return false;
  auto cursor = store.begin(handle); genome_entry entry{};
  for (size_t i = 0; i < count; ++i) {
    if (actual[i].position != expected[i].position || actual[i].base != expected[i].base ||
        !store.next(cursor, entry) || entry.position != expected[i].position || entry.base != expected[i].base) return false;
  }
  return !store.next(cursor, entry);
}
size_t entries_from_code(uint64_t code, genome_entry* entries) {
  size_t count{};
  for (unsigned i = 0; i < 16; ++i) {
    const auto base = int32_t((code >> (i*2)) & 3);
    if (base) entries[count++] = {int32_t(i+1), base};
  }
  return count;
}
size_t members(uint64_t code) {
  size_t count{};
  for (unsigned i = 0; i < 16; ++i) count += ((code >> (i*2)) & 3) != 0;
  return count;
}
bool from_code(genome_store& store, uint64_t code, genome_handle& out, error& err) {
  genome_entry entries[16]{}; const auto count = entries_from_code(code, entries);
  return store.from_entries(entries, count, out, err);
}
bool equals_code(const genome_store& store, genome_handle handle, uint64_t code) {
  genome_entry entries[16]{}; const auto count = entries_from_code(code, entries);
  return equal_entries(store, handle, entries, count);
}

struct expected_work { uint64_t branches{}, memo_hits{}; };
// Independent flat oracle: for each aligned integer-position range containing
// entries in both halves, record its exact (position,base) member sequence.
// Those sequences are precisely the distinct Patricia branches; no private
// node IDs, production traversal, fingerprints or import code are consulted.
expected_work flat_work(const uint64_t* roots, size_t count) {
  uint64_t signatures[4096]{}; size_t used{}; uint64_t branch_roots{};
  for (size_t r = 0; r < count; ++r) {
    branch_roots += members(roots[r]) > 1;
    for (unsigned bit = 0; bit < 5; ++bit) {
      const auto span = unsigned{2} << bit;
      for (unsigned begin = 0; begin < 32; begin += span) {
        uint64_t value{}; bool left{}, right{};
        for (unsigned p = 1; p <= 16; ++p) {
          const auto base = (roots[r] >> ((p-1)*2)) & 3;
          if (!base || p < begin || p >= begin+span) continue;
          value |= base << ((p-1)*2);
          if ((p >> bit) & 1) right = true; else left = true;
        }
        if (!left || !right) continue;
        bool found{};
        for (size_t i = 0; i < used; ++i) found |= signatures[i] == value;
        if (!found) { CHECK(used < 4096); if (used < 4096) signatures[used++] = value; }
      }
    }
  }
  uint64_t child_branches{};
  for (size_t i = 0; i < used; ++i) {
    unsigned first = 17, last{};
    for (unsigned p = 1; p <= 16; ++p) if ((signatures[i] >> ((p-1)*2)) & 3) {
      if (first == 17) first = p;
      last = p;
    }
    unsigned split{};
    for (auto differing = first ^ last; differing >>= 1;) ++split;
    size_t left{}, right{};
    for (unsigned p = 1; p <= 16; ++p) if ((signatures[i] >> ((p-1)*2)) & 3) {
      if ((p >> split) & 1) ++right; else ++left;
    }
    child_branches += (left > 1) + (right > 1);
  }
  CHECK(branch_roots + child_branches >= used);
  return {uint64_t(used), branch_roots + child_branches - used};
}

void flat_batch(storage_backend source_backing, storage_backend target_backing, bool collisions, bool existing) {
  fixture source, target; CHECK(source.initialize(source_backing, genome_mode::shared, collisions));
  CHECK(target.initialize(target_backing, genome_mode::shared, collisions));
  constexpr size_t count = 48; uint64_t codes[count]{}; genome_handle handles[count]{}, imported[count]{};
  // Historical roots are intentionally not part of the import batch.
  for (unsigned i = 0; i < 24; ++i) {
    genome_handle discarded{};
    CHECK(from_code(source.store, random_value() & 0xffffffffULL, discarded, source.err));
  }
  codes[0] = 0; codes[1] = 1; codes[2] = 0x12345678ULL; codes[3] = 0x1234567cULL;
  codes[4] = 0x00001234ULL; codes[5] = 0x12340000ULL;
  for (size_t i = 6; i < count; ++i) codes[i] = i%3 ? codes[i%6] : random_value() & 0xffffffffULL;
  for (size_t i = 0; i < count; ++i) CHECK(from_code(source.store, codes[i], handles[i], source.err));
  genome_handle old{};
  if (existing) CHECK(from_code(target.store, codes[2], old, target.err));
  const auto source_nodes = source.store.stored_nodes(), old_nodes = target.store.stored_nodes();
  const auto source_current = source.memory.current(), copied = target.memory.tracked_copy_bytes();
  const auto work = flat_work(codes, count);
  CHECK(source_nodes > work.branches);
  {
    shared_genome_transfer transfer; error err{};
    CHECK(transfer.prepare(source.store, target.store, err));
    CHECK(transfer.prepared() && transfer.bound_to(target.store) && !transfer.bound_to(source.store));
    CHECK(transfer.metrics().calls == 1 && transfer.metrics().failures == 0 && transfer.metrics().roots == 0);
    CHECK(transfer.metrics().source_branches == source_nodes && transfer.metrics().map_slots == source_nodes);
    CHECK(transfer.metrics().map_bytes == source_nodes*8 && transfer.metrics().zeroed_bytes == source_nodes*8);
    CHECK(target.memory.scratch_current() == source_nodes*8+16);
    CHECK(source.memory.current() == source_current);
    for (size_t i = 0; i < count; ++i) CHECK(transfer.import(handles[i], imported[i], err));
    const auto& stats = transfer.metrics();
    CHECK(transfer.imported_roots() == count && stats.roots == count && stats.failures == 0);
    CHECK(stats.branches == work.branches && stats.memo_hits == work.memo_hits);
    CHECK(stats.intern_attempts == work.branches && stats.intern_hits + stats.new_branches == work.branches);
    CHECK(stats.new_branches == target.store.stored_nodes()-old_nodes);
    CHECK(target.memory.tracked_copy_bytes() == copied && source.store.stored_nodes() == source_nodes);
    if (existing) CHECK(stats.intern_hits > 0); else CHECK(stats.intern_hits == 0 && stats.new_branches == stats.branches);
    for (size_t i = 0; i < count; ++i) {
      CHECK(transfer.valid_destination(imported[i]) && equals_code(target.store, imported[i], codes[i]));
      CHECK(equals_code(source.store, handles[i], codes[i]));
      for (size_t j = 0; j < i; ++j) if (codes[i] == codes[j]) CHECK(imported[i].id == imported[j].id);
    }
    if (existing) CHECK(equals_code(target.store, old, codes[2]));
    transfer.release_workspace();
    CHECK(!transfer.prepared() && !transfer.bound_to(target.store) && !transfer.valid_destination(imported[0]));
    CHECK(transfer.metrics().branches == work.branches && transfer.metrics().map_bytes == source_nodes*8);
    CHECK(transfer.imported_roots() == count && target.memory.scratch_current() == 0);
    transfer.release_workspace();
    CHECK(transfer.metrics().failures == 0);
  }
  CHECK(target.memory.scratch_current() == 0 && source.memory.current() == source_current);
  for (size_t i = 0; i < count; ++i) CHECK(equals_code(target.store, imported[i], codes[i]));
}

void empty_leaves_and_boundaries(storage_backend backend) {
  fixture source, target; CHECK(source.initialize(backend)); CHECK(target.initialize(backend));
  genome_handle values[9]{}; genome_entry expected[8]{};
  for (unsigned i = 0; i < 8; ++i) {
    expected[i] = {i < 4 ? 1 : __INT32_MAX__, int32_t(i%4)};
    CHECK(source.store.from_entries(expected+i, 1, values[i+1], source.err));
  }
  CHECK(source.store.stored_nodes() == 0);
  const auto allocations = target.memory.allocation_count(), owned = target.memory.current();
  shared_genome_transfer transfer; error err{};
  CHECK(transfer.prepare(source.store, target.store, err));
  for (size_t i = 0; i < 9; ++i) {
    genome_handle out{777,888}; CHECK(transfer.import(values[i],out,err)); CHECK(out.id == values[i].id && out.count == values[i].count);
    CHECK(transfer.valid_destination(out));
    CHECK(i ? equal_entries(target.store,out,expected+i-1,1) : equal_entries(target.store,out,nullptr,0));
  }
  const auto& stats = transfer.metrics();
  CHECK(stats.roots == 9 && transfer.imported_roots() == 9 && stats.branches == 0 && stats.memo_hits == 0);
  CHECK(stats.map_slots == 0 && stats.map_bytes == 0 && stats.zeroed_bytes == 0 && stats.intern_attempts == 0);
  CHECK(target.memory.allocation_count() == allocations && target.memory.current() == owned);
}

void deepest_trie(storage_backend backend) {
  fixture source, target; CHECK(source.initialize(backend)); CHECK(target.initialize(backend));
  genome_entry entries[33]{{1,1},{2,2},{3,3}}; size_t count = 3;
  for (unsigned bit = 2; bit <= 30; ++bit) entries[count++] = {int32_t(uint32_t{1}<<bit), int32_t(1+bit%3)};
  entries[count++] = {__INT32_MAX__,0}; CHECK(count == 33);
  genome_handle original{}, imported{}, repeated{}; CHECK(source.store.from_entries(entries,count,original,source.err));
  shared_genome_transfer transfer; error err{}; CHECK(transfer.prepare(source.store,target.store,err));
  CHECK(transfer.import(original,imported,err)); CHECK(equal_entries(target.store,imported,entries,count));
  CHECK(transfer.metrics().branches == count-1 && transfer.metrics().new_branches == count-1);
  CHECK(transfer.import(original,repeated,err) && imported.id == repeated.id);
  CHECK(transfer.metrics().branches == count-1 && transfer.metrics().memo_hits == 1);
}

void invalid_handles_and_states() {
  fixture source, destination, copied;
  CHECK(source.initialize(storage_backend::chain)); CHECK(destination.initialize(storage_backend::chain));
  CHECK(copied.initialize(storage_backend::chain,genome_mode::copied));
  genome_handle branch{}; CHECK(from_code(source.store,0x1b,branch,source.err));
  const genome_handle invalid[]{
    {0,1}, {branch.id,branch.count+1}, {source.store.stored_nodes()+1,2}, {__UINT64_MAX__,1},
    {leaf_tag,1}, {leaf_tag|4,2}, {leaf_tag|(uint64_t{1}<<33)|4,1}, {1,0}
  };
  for (auto bad : invalid) {
    shared_genome_transfer transfer; error err{}; CHECK(transfer.prepare(source.store,destination.store,err));
    const auto nodes = destination.store.stored_nodes(); genome_handle out{123,456};
    CHECK(!transfer.import(bad,out,err) && err.code == errc::invalid_graph);
    CHECK(out.id == 123 && out.count == 456 && !transfer.prepared() && !transfer.bound_to(destination.store));
    CHECK(!transfer.valid_destination({}) && transfer.imported_roots() == 0);
    CHECK(transfer.metrics().roots == 1 && transfer.metrics().failures == 1 && transfer.metrics().branches == 0);
    CHECK(destination.store.stored_nodes() == nodes);
    CHECK(!transfer.import(branch,out,err) && transfer.metrics().roots == 2 && transfer.metrics().failures == 1);
  }
  genome_store uninitialized;
  for (unsigned mode = 0; mode < 5; ++mode) {
    shared_genome_transfer transfer; error err{};
    bool okay = mode == 0 ? transfer.prepare(uninitialized,destination.store,err) :
                mode == 1 ? transfer.prepare(source.store,uninitialized,err) :
                mode == 2 ? transfer.prepare(source.store,source.store,err) :
                mode == 3 ? transfer.prepare(copied.store,destination.store,err) :
                            transfer.prepare(source.store,copied.store,err);
    CHECK(!okay && !transfer.prepared() && transfer.metrics().calls == 1 && transfer.metrics().failures == 1);
    CHECK(err.code == (mode >= 3 ? errc::unsupported : errc::invalid_graph));
    CHECK(transfer.metrics().map_bytes == 0 && transfer.metrics().roots == 0);
  }
  {
    shared_genome_transfer transfer; error err{}; genome_handle out{22,33};
    CHECK(!transfer.import({},out,err) && out.id == 22 && out.count == 33);
    CHECK(transfer.metrics().calls == 0 && transfer.metrics().roots == 1 && transfer.metrics().failures == 1);
    CHECK(!transfer.prepare(source.store,destination.store,err) && transfer.metrics().calls == 1 && transfer.metrics().failures == 1);
  }
  {
    shared_genome_transfer transfer; error err{};
    CHECK(transfer.prepare(source.store,destination.store,err));
    CHECK(!transfer.prepare(source.store,destination.store,err));
    CHECK(!transfer.prepared() && transfer.metrics().calls == 2 && transfer.metrics().failures == 1);
  }
  {
    shared_genome_transfer transfer; error err{}; CHECK(transfer.prepare(source.store,destination.store,err));
    genome_handle later{}; CHECK(from_code(source.store,0x44444444,later,source.err));
    CHECK(!transfer.prepared()); genome_handle out{77,88};
    CHECK(!transfer.import(branch,out,err) && out.id == 77 && out.count == 88);
    CHECK(transfer.metrics().failures == 1 && transfer.metrics().branches == 0);
  }
  size_t slots = 91; uint64_t bytes = 92; error err{};
  CHECK(!shared_genome_transfer::requirements(__UINT64_MAX__,slots,bytes,err) && err.code == errc::overflow);
  CHECK(slots == 91 && bytes == 92);
  CHECK(!shared_genome_transfer::requirements(__SIZE_MAX__/8+1,slots,bytes,err)); CHECK(slots == 91 && bytes == 92);
  CHECK(shared_genome_transfer::requirements(0,slots,bytes,err) && slots == 0 && bytes == 0);
  CHECK(shared_genome_transfer::requirements(17,slots,bytes,err) && slots == 17 && bytes == 136);
}

uint64_t destination_base(storage_backend backend) {
  fixture target; CHECK(target.initialize(backend)); return target.memory.current();
}
void exact_map_budget(storage_backend backend) {
  fixture source; CHECK(source.initialize(storage_backend::chain)); genome_handle branch{};
  CHECK(from_code(source.store,0x12345678,branch,source.err));
  const auto payload = source.store.stored_nodes()*8, base = destination_base(backend);
  {
    fixture target{base+payload+16-1}; CHECK(target.initialize(backend));
    shared_genome_transfer transfer; error err{};
    CHECK(!transfer.prepare(source.store,target.store,err) && err.code == errc::resource_limit);
    CHECK(!transfer.prepared() && transfer.metrics().source_branches == source.store.stored_nodes());
    CHECK(transfer.metrics().map_slots == 0 && transfer.metrics().map_bytes == 0 && transfer.metrics().zeroed_bytes == 0);
    CHECK(transfer.metrics().failures == 1 && target.memory.current() == base && target.memory.scratch_current() == 0);
  }
  {
    fixture target{base+payload+16}; CHECK(target.initialize(backend));
    {
      shared_genome_transfer transfer; error err{}; CHECK(transfer.prepare(source.store,target.store,err));
      CHECK(target.memory.current() == target.memory.limit() && target.memory.scratch_current() == payload+16);
      genome_handle leaf{leaf_tag|4|3,1}, out{77,88}; CHECK(transfer.import(leaf,out,err) && out.id == leaf.id);
      out = {77,88}; CHECK(!transfer.import(branch,out,err) && err.code == errc::resource_limit);
      CHECK(out.id == 77 && out.count == 88 && !transfer.prepared() && transfer.metrics().failures == 1);
      CHECK(transfer.imported_roots() == 1 && transfer.metrics().roots == 2);
      CHECK(transfer.metrics().intern_attempts == 1 && transfer.metrics().new_branches == 0);
    }
    CHECK(target.memory.current() == base && target.memory.scratch_current() == 0);
    CHECK(target.store.stored_nodes() == 0);
  }
}

void destination_growth_budget(storage_backend backend) {
  fixture source; CHECK(source.initialize(storage_backend::chain));
  constexpr size_t count = 1026; genome_entry entries[count]{};
  for (size_t i = 0; i < count; ++i) entries[i] = {int32_t(i+1),int32_t(i%4)};
  genome_handle original{}; CHECK(source.store.from_entries(entries,count,original,source.err));
  uint64_t required_peak{};
  {
    fixture target; CHECK(target.initialize(backend));
    {
      shared_genome_transfer transfer; error err{}; genome_handle out{};
      CHECK(transfer.prepare(source.store,target.store,err) && transfer.import(original,out,err));
      CHECK(transfer.metrics().branches == count-1 && transfer.metrics().new_branches == count-1);
      required_peak = target.memory.peak(); CHECK(equal_entries(target.store,out,entries,count));
    }
    CHECK(target.memory.scratch_current() == 0);
  }
  for (unsigned exact = 0; exact < 2; ++exact) {
    fixture target{required_peak-1+exact}; CHECK(target.initialize(backend));
    {
      shared_genome_transfer transfer; error err{}; genome_handle out{123,456};
      CHECK(transfer.prepare(source.store,target.store,err));
      const auto okay = transfer.import(original,out,err);
      if (exact) {
        CHECK(okay && transfer.prepared() && target.memory.peak() == required_peak);
        CHECK(equal_entries(target.store,out,entries,count));
      } else {
        CHECK(!okay && err.code == errc::resource_limit && !transfer.prepared());
        CHECK(out.id == 123 && out.count == 456 && transfer.metrics().failures == 1);
        CHECK(transfer.metrics().new_branches > 0 && transfer.metrics().new_branches < count-1);
        CHECK(transfer.metrics().intern_attempts == transfer.metrics().new_branches+transfer.metrics().intern_hits+1);
        CHECK(target.store.stored_nodes() == transfer.metrics().new_branches);
      }
    }
    CHECK(target.memory.scratch_current() == 0);
  }
  CHECK(equal_entries(source.store,original,entries,count));
}

void lifetime_and_fresh_source_binding(storage_backend backend) {
  fixture target; CHECK(target.initialize(backend));
  const uint64_t codes[]{0,1,0x12345678,0x33332222,0x12345678}; genome_handle imported[5]{};
  {
    fixture source; CHECK(source.initialize(backend)); genome_handle handles[5]{};
    for (size_t i = 0; i < 5; ++i) CHECK(from_code(source.store,codes[i],handles[i],source.err));
    shared_genome_transfer transfer; error err{}; CHECK(transfer.prepare(source.store,target.store,err));
    for (size_t i = 0; i < 5; ++i) CHECK(transfer.import(handles[i],imported[i],err));
  }
  for (size_t i = 0; i < 5; ++i) CHECK(equals_code(target.store,imported[i],codes[i]));
  CHECK(imported[2].id == imported[4].id && target.memory.scratch_current() == 0);
  // Two source stores deliberately have equal numeric root IDs/counts but
  // different biological entries. A fresh session must never reuse old mapping.
  genome_handle first{}, second{}; uint64_t first_id{};
  for (unsigned round = 0; round < 2; ++round) {
    fixture source; CHECK(source.initialize(storage_backend::chain)); genome_handle original{};
    CHECK(from_code(source.store,round ? 0xa : 0x5,original,source.err));
    if (!round) first_id = original.id; else CHECK(original.id == first_id);
    shared_genome_transfer transfer; error err{}; CHECK(transfer.prepare(source.store,target.store,err));
    CHECK(transfer.import(original,round ? second : first,err));
  }
  CHECK(first.id != second.id && equals_code(target.store,first,0x5) && equals_code(target.store,second,0xa));
  for (size_t i = 0; i < 5; ++i) CHECK(equals_code(target.store,imported[i],codes[i]));
}

void ordinary_import_controls() {
  const genome_entry entries[]{{1,0},{2,3},{1024,1},{__INT32_MAX__,2}};
  for (auto source_mode : modes) for (auto target_mode : modes) {
    fixture target; CHECK(target.initialize(storage_backend::cdra,target_mode,true)); genome_handle imported{};
    {
      fixture source; CHECK(source.initialize(storage_backend::chain,source_mode,true)); genome_handle original{};
      CHECK(source.store.from_entries(entries,4,original,source.err));
      CHECK(target.store.import_from(source.store,original,imported,target.err));
      genome_handle same{}; CHECK(source.store.import_from(source.store,original,same,source.err));
      CHECK(same.id == original.id && same.count == original.count);
      CHECK(equal_entries(target.store,imported,entries,4));
      genome_handle out{7,8}; CHECK(!target.store.import_from(source.store,{original.id,original.count+1},out,target.err));
      CHECK(out.id == 7 && out.count == 8);
    }
    CHECK(equal_entries(target.store,imported,entries,4));
  }
}
}  // namespace

int main() {
  for (auto source : backends) for (auto target : backends) for (bool collisions : collision_modes) {
    flat_batch(source,target,collisions,false); flat_batch(source,target,collisions,true);
  }
  for (auto backing : backends) {
    empty_leaves_and_boundaries(backing); deepest_trie(backing); exact_map_budget(backing);
    destination_growth_budget(backing); lifetime_and_fresh_source_binding(backing);
  }
  invalid_handles_and_states(); ordinary_import_controls();
  if (!failures) printf("genome-transfer tests passed\n");
  return failures ? 1 : 0;
}
