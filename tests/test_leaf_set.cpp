#include <ogi_phylo/leaf_set.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
constexpr storage_backend backends[]{storage_backend::chain, storage_backend::cdra};
void check(bool value, int line) {
  if (!value) { printf("leaf-set assertion failed at %d\n", line); ++failures; }
}
#define CHECK(expression) check(bool(expression), __LINE__)
uint64_t random_state = 0x47ae123590f1c2b3ULL;
uint64_t random_value() {
  random_state ^= random_state << 13; random_state ^= random_state >> 7; random_state ^= random_state << 17;
  return random_state;
}

bool add_rank(leaf_set_store& store, leaf_set_handle parent, uint64_t rank,
               leaf_set_handle& out, bool& overlap, error& err) {
  leaf_set_handle single{};
  return store.singleton(rank, single, err) && store.unite(parent, single, out, overlap, err);
}
bool matches(leaf_set_store& store, leaf_set_handle handle, const bool* expected, size_t count) {
  auto cursor = store.begin(handle); uint64_t rank{}, total{};
  for (size_t i = 0; i < count; ++i) if (expected[i]) {
    if (!store.next(cursor, rank) || rank != i) return false;
    ++total;
  }
  return !store.next(cursor, rank) && handle.count == total;
}
int oracle_compare(const bool* a, const bool* b, size_t count) {
  size_t ai{}, bi{};
  for (;;) {
    while (ai < count && !a[ai]) ++ai;
    while (bi < count && !b[bi]) ++bi;
    if (ai == count || bi == count) return ai == bi ? 0 : ai == count ? -1 : 1;
    if (ai != bi) return ai < bi ? -1 : 1;
    ++ai; ++bi;
  }
}

void exhaustive(storage_backend backend, bool collisions) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err, collisions));
    CHECK(!store.initialize(memory, pool, err, collisions));
    leaf_set_handle handles[64]{}; bool members[64][6]{};
    for (uint64_t mask = 0; mask < 64; ++mask) {
      for (uint64_t bit = 0; bit < 6; ++bit) if ((mask >> bit) & 1) {
        bool overlap = true; leaf_set_handle next{};
        CHECK(add_rank(store, handles[mask], bit, next, overlap, err)); CHECK(!overlap);
        handles[mask] = next; members[mask][bit] = true;
      }
      leaf_set_handle reversed{};
      for (uint64_t bit = 6; bit-- > 0;) if ((mask >> bit) & 1) {
        bool overlap = true; leaf_set_handle next{};
        CHECK(add_rank(store, reversed, bit, next, overlap, err)); CHECK(!overlap); reversed = next;
      }
      CHECK(store.exact_equal(handles[mask], reversed)); CHECK(handles[mask].id == reversed.id);
      CHECK(matches(store, handles[mask], members[mask], 6));
    }
    for (uint64_t a = 0; a < 64; ++a) for (uint64_t b = 0; b < 64; ++b) {
      leaf_set_handle result{}, reverse{}; bool overlap{}, reverse_overlap{};
      CHECK(store.unite(handles[a], handles[b], result, overlap, err));
      CHECK(store.unite(handles[b], handles[a], reverse, reverse_overlap, err));
      CHECK(result.id == handles[a | b].id && result.count == handles[a | b].count);
      CHECK(overlap == bool(a & b) && overlap == reverse_overlap && reverse.id == result.id);
      auto compared = store.compare(handles[a], handles[b]); auto expected = oracle_compare(members[a], members[b], 6);
      CHECK((compared < 0) == (expected < 0) && (compared > 0) == (expected > 0));
    }
    CHECK(store.metrics().intern_hits > 0 && store.metrics().identity_shortcuts > 0);
    CHECK(store.metrics().disjoint_shortcuts > 0 && store.metrics().comparison_shared_skips > 0);
    CHECK(store.stored_nodes() > 0 && store.index_bytes() > 0);
  }
  CHECK(memory.current() == 0);
}

void random_unions(storage_backend backend, bool collisions) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err, collisions));
    constexpr size_t sets = 96, ranks = 128;
    leaf_set_handle handles[sets]{}; bool members[sets][ranks]{};
    for (size_t i = 1; i < sets; ++i) {
      auto rank = random_value() % ranks; CHECK(store.singleton(rank, handles[i], err)); members[i][rank] = true;
    }
    for (unsigned round = 0; round < 800; ++round) {
      auto a = size_t(random_value() % sets), b = size_t(random_value() % sets), destination = size_t(random_value() % sets);
      bool expected_overlap{}, expected[ranks]{};
      for (size_t i = 0; i < ranks; ++i) {
        expected[i] = members[a][i] || members[b][i]; expected_overlap |= members[a][i] && members[b][i];
      }
      auto compared = store.compare(handles[a], handles[b]); auto order = oracle_compare(members[a], members[b], ranks);
      CHECK((compared < 0) == (order < 0) && (compared > 0) == (order > 0));
      leaf_set_handle merged{}; bool overlap{};
      CHECK(store.unite(handles[a], handles[b], merged, overlap, err)); CHECK(overlap == expected_overlap);
      CHECK(matches(store, merged, expected, ranks));
      handles[destination] = merged;
      for (size_t i = 0; i < ranks; ++i) members[destination][i] = expected[i];
    }
  }
  CHECK(memory.current() == 0);
}

void extreme_ranks_and_depth(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
    leaf_set_handle all{}, old{}, single{}; bool overlap{};
    CHECK(store.singleton(0, all, err)); old = all;
    for (unsigned bit = 1; bit <= 63; ++bit) {
      auto rank = (uint64_t{1} << bit) - 1; leaf_set_handle next{};
      CHECK(add_rank(store, all, rank, next, overlap, err)); CHECK(!overlap); all = next;
    }
    CHECK(all.count == 64); CHECK(old.count == 1 && store.compare(old, all) < 0);
    auto cursor = store.begin(all); uint64_t rank{};
    CHECK(store.next(cursor, rank) && rank == 0);
    for (unsigned bit = 1; bit <= 63; ++bit) CHECK(store.next(cursor, rank) && rank == (uint64_t{1} << bit) - 1);
    CHECK(!store.next(cursor, rank));
    CHECK(store.singleton(uint64_t(__INT64_MAX__), single, err)); CHECK(single.id == __UINT64_MAX__);
    auto unchanged = single;
    CHECK(!store.singleton(uint64_t{1} << 63, single, err)); CHECK(single.id == unchanged.id && single.count == unchanged.count);
    CHECK(store.unite(all, all, single, overlap, err)); CHECK(overlap && single.id == all.id);
    auto visits = store.metrics().comparison_node_visits;
    CHECK(store.compare(all, all) == 0); CHECK(store.metrics().comparison_node_visits == visits + 1);
    leaf_set_handle invalid{1, __UINT64_MAX__}, out = old; overlap = true;
    CHECK(!store.unite(invalid, all, out, overlap, err)); CHECK(out.id == old.id && overlap);
    CHECK(!store.exact_equal(invalid, invalid));
  }
  CHECK(memory.current() == 0);
}

void caterpillar_growth(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
    leaf_set_handle root{}, saved[4]{}; uint64_t nodes[4]{}; bool overlap{};
    for (uint64_t rank = 0; rank < 8192; ++rank) {
      leaf_set_handle next{}; CHECK(add_rank(store, root, rank, next, overlap, err)); CHECK(!overlap); root = next;
      if (rank + 1 == 1024) { saved[0] = root; nodes[0] = store.stored_nodes(); }
      if (rank + 1 == 2048) { saved[1] = root; nodes[1] = store.stored_nodes(); }
      if (rank + 1 == 4096) { saved[2] = root; nodes[2] = store.stored_nodes(); }
      if (rank + 1 == 8192) { saved[3] = root; nodes[3] = store.stored_nodes(); }
    }
    for (size_t stage = 0; stage < 4; ++stage) {
      uint64_t members = uint64_t{1024} << stage;
      CHECK(saved[stage].count == members && nodes[stage] < members * 14);
      CHECK(nodes[stage] * 8 < members * (members + 1) / 2);
      if (stage) CHECK(nodes[stage] < nodes[stage - 1] * 3);
      auto cursor = store.begin(saved[stage]); uint64_t value{};
      for (uint64_t rank = 0; rank < members; ++rank) CHECK(store.next(cursor, value) && value == rank);
      CHECK(!store.next(cursor, value));
      if (stage) CHECK(store.compare(saved[stage - 1], saved[stage]) < 0);
    }
    printf("leaf-set caterpillar backend=%s nodes=%llu/%llu/%llu/%llu\n",
      backend == storage_backend::chain ? "chain" : "cdra",
      (unsigned long long)nodes[0], (unsigned long long)nodes[1], (unsigned long long)nodes[2], (unsigned long long)nodes[3]);
  }
  CHECK(memory.current() == 0);
}

void budget_exhaustion(storage_backend backend) {
  memory_budget memory{uint64_t{1} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
    leaf_set_handle root{}; bool failed = false;
    for (uint64_t rank = 0; rank < 100000; ++rank) {
      auto output = root; bool overlap = true;
      if (!add_rank(store, root, rank, output, overlap, err)) {
        CHECK(err.code == errc::resource_limit); CHECK(output.id == root.id && output.count == root.count && overlap);
        auto cursor = store.begin(root); uint64_t value{};
        for (uint64_t i = 0; i < root.count; ++i) CHECK(store.next(cursor, value) && value == i);
        CHECK(!store.next(cursor, value));
        failed = true; break;
      }
      CHECK(!overlap); root = output;
    }
    CHECK(failed);
  }
  CHECK(memory.current() == 0);
}
}  // namespace

int main() {
  { leaf_set_store uninitialized{}; error err{}; leaf_set_handle out{123, 7}; bool overlap = true;
    CHECK(!uninitialized.singleton(0, out, err)); CHECK(out.id == 123 && out.count == 7);
    CHECK(!uninitialized.unite({}, {}, out, overlap, err)); CHECK(out.id == 123 && overlap); }
  for (auto backend : backends) {
    exhaustive(backend, false); exhaustive(backend, true);
    random_unions(backend, false); random_unions(backend, true);
    extreme_ranks_and_depth(backend); caterpillar_growth(backend); budget_exhaustion(backend);
  }
  if (!failures) printf("leaf-set tests passed\n");
  return failures ? 1 : 0;
}
