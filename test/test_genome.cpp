#include <ogi_phylo/genome.hpp>

extern "C" int printf(const char*, ...);

using namespace ogi_phylo;
namespace {
int failures = 0;
void check(bool okay, int line) {
  if (!okay) { printf("genome assertion failed at line %d\n", line); ++failures; }
}
#define CHECK(value) check((value), __LINE__)

struct fixture {
  memory_budget memory{uint64_t{64} << 20};
  storage_pool pool{};
  genome_store store{};
  error err{};
  bool initialize(storage_backend backend, genome_mode mode, bool collisions = false) {
    return pool.initialize(memory, backend, err) && store.initialize(memory, pool, mode, err, collisions);
  }
};
bool equal_entries(genome_store& store, genome_handle handle, const genome_entry* expected, size_t count,
                   memory_budget& memory, error& err) {
  buffer<genome_entry> values{memory};
  if (!store.materialize(handle, values, err) || values.size() != count) return false;
  for (size_t i = 0; i < count; ++i)
    if (values[i].position != expected[i].position || values[i].base != expected[i].base) return false;
  auto cursor = store.begin(handle); genome_entry value{};
  for (size_t i = 0; i < count; ++i)
    if (!store.next(cursor, value) || value.position != expected[i].position || value.base != expected[i].base) return false;
  return !store.next(cursor, value);
}

void basic_versions(storage_backend backend, genome_mode mode, bool collisions) {
  fixture f;
  CHECK(f.initialize(backend, mode, collisions));
  const genome_entry initial[] = {{1, 1}, {2, 2}, {127, 3}, {128, 1}, {65536, 2}, {__INT32_MAX__, 3}};
  genome_handle a{}, same{}, b{}, c{}, rebuilt{};
  CHECK(f.store.from_entries(initial, 6, a, f.err));
  CHECK(equal_entries(f.store, a, initial, 6, f.memory, f.err));
  CHECK(f.store.from_entries(initial, 6, same, f.err));
  CHECK(f.store.exact_equal(a, same));
  if (mode == genome_mode::shared) CHECK(a.id == same.id);
  const auto node_count = f.store.stored_nodes();
  CHECK(f.store.update(a, 128, 1, 0, same, f.err));
  CHECK(same.id == a.id && f.store.stored_nodes() == node_count);
  CHECK(f.store.update(a, 777, 0, 0, same, f.err));
  CHECK(same.id == a.id && f.store.stored_nodes() == node_count);
  CHECK(f.store.update(a, 2, 0, 0, b, f.err));
  CHECK(f.store.update(b, 128, 3, 0, c, f.err));
  CHECK(!f.store.exact_equal(a, b));
  const genome_entry changed[] = {{1, 1}, {127, 3}, {128, 3}, {65536, 2}, {__INT32_MAX__, 3}};
  CHECK(equal_entries(f.store, c, changed, 5, f.memory, f.err));
  CHECK(equal_entries(f.store, a, initial, 6, f.memory, f.err)); // Ancestors do not change.
  CHECK(f.store.from_entries(changed, 5, rebuilt, f.err));
  CHECK(f.store.exact_equal(c, rebuilt));
  CHECK(f.store.fingerprint(c) == f.store.fingerprint(rebuilt));
  genome_handle reverse{};
  for (size_t i = 6; i-- > 0;)
    CHECK(f.store.update(reverse, initial[i].position, initial[i].base, 0, reverse, f.err));
  CHECK(f.store.exact_equal(a, reverse));
  for (const auto& entry : initial)
    CHECK(f.store.update(reverse, entry.position, 0, 0, reverse, f.err));
  CHECK(reverse.id == 0 && reverse.count == 0);
  CHECK(f.store.exact_equal({}, reverse));
  CHECK(f.store.sharing_hits() >= 2);
  if (mode == genome_mode::shared) {
    CHECK(f.store.stored_entries() == 0);
    CHECK(f.store.stored_node_bytes() > 0 && f.store.index_bytes() > 0);
  }
}

struct version { genome_handle handle{}; int8_t bases[129]{}; };
uint64_t random_step(uint64_t& state) {
  state ^= state >> 12; state ^= state << 25; state ^= state >> 27;
  return state * 2685821657736338717ULL;
}
void branching_oracle(storage_backend backend, genome_mode mode, bool collisions) {
  fixture f;
  CHECK(f.initialize(backend, mode, collisions));
  buffer<version> versions{f.memory};
  version empty{};
  CHECK(versions.push(empty, f.err));
  uint64_t random = 0xabc123fed907ULL;
  for (size_t trial = 0; trial < 768; ++trial) {
    auto current = versions[size_t(random_step(random) % versions.size())];
    const auto position = int32_t(1 + random_step(random) % 128);
    const auto base = int32_t(random_step(random) % 4);
    CHECK(f.store.update(current.handle, position, base, 0, current.handle, f.err));
    current.bases[position] = int8_t(base);
    genome_entry expected[128]{}; size_t count = 0;
    for (int32_t p = 1; p <= 128; ++p)
      if (current.bases[p]) expected[count++] = {p, current.bases[p]};
    CHECK(equal_entries(f.store, current.handle, expected, count, f.memory, f.err));
    genome_handle canonical{};
    CHECK(f.store.from_entries(expected, count, canonical, f.err));
    CHECK(f.store.exact_equal(current.handle, canonical));
    CHECK(versions.push(current, f.err));
  }
  // Versions from before chunk and index growth still contain the same data.
  for (size_t i = 0; i < versions.size(); i += 17) {
    genome_entry expected[128]{}; size_t count = 0;
    for (int32_t p = 1; p <= 128; ++p)
      if (versions[i].bases[p]) expected[count++] = {p, versions[i].bases[p]};
    CHECK(equal_entries(f.store, versions[i].handle, expected, count, f.memory, f.err));
  }
}

void cross_store_import() {
  fixture destination;
  CHECK(destination.initialize(storage_backend::cdra, genome_mode::shared, true));
  genome_handle imported{}, second{}, copied_import{};
  const genome_entry expected[] = {{4, 3}, {30, 1}, {1000, 2}, {__INT32_MAX__, 1}};
  uint64_t source_hash = 0;
  {
    fixture source;
    CHECK(source.initialize(storage_backend::chain, genome_mode::shared));
    genome_handle original{};
    CHECK(source.store.from_entries(expected, 4, original, source.err));
    source_hash = source.store.fingerprint(original);
    CHECK(destination.store.import_from(source.store, original, imported, destination.err));
    CHECK(destination.store.import_from(source.store, original, second, destination.err));
    CHECK(imported.id == second.id);
    fixture copied;
    CHECK(copied.initialize(storage_backend::chain, genome_mode::copied));
    CHECK(copied.store.import_from(source.store, original, copied_import, copied.err));
    CHECK(equal_entries(copied.store, copied_import, expected, 4, copied.memory, copied.err));
    CHECK(copied.store.fingerprint(copied_import) == source_hash);
    genome_handle return_import{};
    CHECK(destination.store.import_from(copied.store, copied_import, return_import, destination.err));
    CHECK(return_import.id == imported.id);
  }
  CHECK(equal_entries(destination.store, imported, expected, 4, destination.memory, destination.err));
  CHECK(destination.store.fingerprint(imported) == source_hash);
}

void maximum_trie_depth() {
  fixture f;
  CHECK(f.initialize(storage_backend::chain, genome_mode::shared));
  genome_entry values[32]{};
  for (uint32_t bit = 0; bit < 31; ++bit) values[bit] = {int32_t(uint32_t{1} << bit), int32_t(1 + bit % 3)};
  values[31] = {__INT32_MAX__, 2};
  genome_handle root{};
  CHECK(f.store.from_entries(values, 32, root, f.err));
  CHECK(equal_entries(f.store, root, values, 32, f.memory, f.err));
  genome_handle changed{};
  CHECK(f.store.update(root, 1, 3, 0, changed, f.err));
  values[0].base = 3;
  CHECK(equal_entries(f.store, changed, values, 32, f.memory, f.err));
  CHECK(root.count == 32 && !f.store.exact_equal(root, changed));
}

void invalid_inputs() {
  fixture f;
  CHECK(f.initialize(storage_backend::chain, genome_mode::shared));
  const genome_entry invalid[][2] = {{{0, 1}, {2, 3}}, {{3, 1}, {2, 1}}, {{1, 1}, {1, 2}}, {{1, -1}, {2, 0}}, {{1, 4}, {2, 1}}};
  for (const auto& values : invalid) {
    genome_handle out{777, 999};
    CHECK(!f.store.from_entries(values, 2, out, f.err));
    CHECK(out.id == 777 && out.count == 999);
  }
  genome_handle out{777, 999};
  CHECK(!f.store.from_entries(nullptr, 1, out, f.err));
  CHECK(!f.store.update({}, -1, 1, 0, out, f.err));
  CHECK(!f.store.update({}, 1, 4, 0, out, f.err));
  CHECK(!f.store.update({}, 1, 1, -1, out, f.err));
  CHECK(!f.store.update({__UINT64_MAX__, 1}, 1, 1, 0, out, f.err));
  CHECK(!f.store.exact_equal({0, 1}, {}));
  buffer<genome_entry> scratch{f.memory};
  CHECK(!f.store.materialize({555, 2}, scratch, f.err));
  CHECK(out.id == 777 && out.count == 999);
}

void budgets_and_cleanup() {
  const genome_mode modes[] = {genome_mode::copied, genome_mode::shared};
  for (auto mode : modes) {
    memory_budget memory{4096};
    {
      storage_pool pool;
      genome_store store;
      error err{};
      CHECK(pool.initialize(memory, storage_backend::chain, err));
      CHECK(store.initialize(memory, pool, mode, err));
      const genome_entry values[] = {{1, 1}, {2, 2}};
      genome_handle out{777, 999};
      CHECK(!store.from_entries(values, 2, out, err));
      CHECK(err.code == errc::resource_limit);
      CHECK(out.id == 777 && out.count == 999);
    }
    CHECK(memory.current() == 0);
  }
  const storage_backend backends[] = {storage_backend::chain, storage_backend::cdra};
  for (auto backend : backends) {
    memory_budget memory{8 * 1024 * 1024};
    {
      storage_pool pool;
      genome_store store;
      error err{};
      CHECK(pool.initialize(memory, backend, err));
      CHECK(store.initialize(memory, pool, genome_mode::shared, err));
      genome_handle current{};
      for (int32_t p = 1; p < 3000; ++p) CHECK(store.update(current, p, 1, 0, current, err));
      const auto nodes = store.stored_nodes();
      for (int32_t repeat = 0; repeat < 100; ++repeat)
        CHECK(store.update(current, 2500, 1, 0, current, err));
      CHECK(store.stored_nodes() == nodes);
      CHECK(current.count == 2999);
      CHECK(store.stored_nodes() < 2999 * 16); // No whole inherited-genome copies.
    }
    CHECK(memory.current() == 0);
  }
  // Exhaust the budget after publishing multiple persistent versions. The
  // failed update must not invalidate the last committed handle or overwrite
  // its caller-supplied output. Unpublished path nodes may remain store-owned.
  memory_budget bounded{256 * 1024};
  {
    storage_pool pool;
    genome_store store;
    error err{};
    CHECK(pool.initialize(bounded, storage_backend::chain, err));
    CHECK(store.initialize(bounded, pool, genome_mode::shared, err));
    genome_handle current{};
    bool exhausted = false;
    for (int32_t position = 1; position < 10000; ++position) {
      genome_handle candidate{777, 999};
      if (!store.update(current, position, 1, 0, candidate, err)) {
        CHECK(err.code == errc::resource_limit);
        CHECK(candidate.id == 777 && candidate.count == 999);
        CHECK(current.count == uint64_t(position - 1));
        auto cursor = store.begin(current); genome_entry entry{};
        int32_t expected = 1;
        while (store.next(cursor, entry)) {
          CHECK(entry.position == expected++ && entry.base == 1);
        }
        CHECK(expected == position);
        exhausted = true;
        break;
      }
      current = candidate;
    }
    CHECK(exhausted);
  }
  CHECK(bounded.current() == 0);
}

void append_alignment() {
  const storage_backend backends[] = {storage_backend::chain, storage_backend::cdra};
  for (auto backend : backends) {
    memory_budget memory{uint64_t{4} << 20};
    {
      storage_pool pool; error err{};
      CHECK(pool.initialize(memory, backend, err));
      append_table<genome_entry> entries;
      CHECK(entries.initialize(pool, memory, err));
      uint64_t id{};
      CHECK(entries.push({1, 2}, id, err));
      CHECK(pool.metrics.planned_bytes == 1024 * sizeof(genome_entry));
      CHECK(pool.metrics.reserved_bytes == 1024 * sizeof(genome_entry));
      CHECK(reinterpret_cast<uintptr_t>(&entries[0]) % alignof(genome_entry) == 0);
      struct alignas(64) wide { uint64_t value{}; };
      append_table<wide, 2> aligned;
      CHECK(aligned.initialize(pool, memory, err));
      CHECK(aligned.push({17}, id, err));
      CHECK(aligned.push({23}, id, err));
      CHECK(reinterpret_cast<uintptr_t>(&aligned[0]) % 64 == 0);
      CHECK(aligned[0].value == 17 && aligned[1].value == 23);
    }
    CHECK(memory.current() == 0);
  }
}
}

int main() {
  const storage_backend backends[] = {storage_backend::chain, storage_backend::cdra};
  const genome_mode modes[] = {genome_mode::copied, genome_mode::shared};
  for (auto backend : backends) for (auto mode : modes) {
    basic_versions(backend, mode, false);
    basic_versions(backend, mode, true);
    branching_oracle(backend, mode, false);
    branching_oracle(backend, mode, true);
  }
  cross_store_import(); maximum_trie_depth(); invalid_inputs(); budgets_and_cleanup(); append_alignment();
  if (!failures) printf("persistent genome tests passed\n");
  return failures ? 1 : 0;
}
