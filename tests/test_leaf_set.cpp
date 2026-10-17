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

void exhaustive_multiway(storage_backend backend, bool collisions) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    leaf_set_workspace workspace{memory};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err, collisions));
    CHECK(workspace.reserve(4, err));
    leaf_set_handle handles[16]{}; bool members[16][4]{};
    for (uint64_t mask = 0; mask < 16; ++mask) for (uint64_t bit = 0; bit < 4; ++bit) if ((mask >> bit) & 1) {
      bool overlap{}; CHECK(add_rank(store, handles[mask], bit, handles[mask], overlap, err));
      members[mask][bit] = true;
    }
    const auto before = store.stored_nodes(), binary_calls = store.metrics().union_calls;
    for (uint64_t a = 0; a < 16; ++a) for (uint64_t b = 0; b < 16; ++b) for (uint64_t c = 0; c < 16; ++c) {
      const uint64_t indices[6][3]{{a,b,c},{a,c,b},{b,a,c},{b,c,a},{c,a,b},{c,b,a}};
      for (const auto& order : indices) {
        leaf_set_handle inputs[4]{handles[order[0]], {}, handles[order[1]], handles[order[2]]};
        bool overlap{}; leaf_set_handle result{};
        CHECK(store.unite_many(inputs, 4, workspace, result, overlap, err));
        CHECK(result.id == handles[a | b | c].id && result.count == handles[a | b | c].count);
        CHECK(overlap == bool((a & b) | (a & c) | (b & c)));
        CHECK(matches(store, result, members[a | b | c], 4));
      }
    }
    CHECK(store.stored_nodes() == before && store.metrics().multiway_new_branches == 0);
    CHECK(store.metrics().union_calls == binary_calls && store.metrics().multiway_calls == 24576);
    CHECK(store.metrics().multiway_workspace_bytes == workspace.workspace_bytes());
    CHECK(workspace.workspace_bytes() == 4 * 64 * sizeof(uint64_t));
    CHECK(memory.scratch_current() == workspace.workspace_bytes() + 16);
  }
  CHECK(memory.current() == 0);
}

void random_multiway(storage_backend backend, bool collisions) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    leaf_set_workspace workspace{memory};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err, collisions));
    CHECK(workspace.reserve(12, err));
    constexpr size_t sets = 32, ranks = 96;
    leaf_set_handle handles[sets]{}; bool members[sets][ranks]{};
    for (size_t i = 1; i < sets; ++i) for (uint64_t rank = 0; rank < ranks; ++rank) if (random_value() % 7 == 0) {
      bool overlap{}; CHECK(add_rank(store, handles[i], rank, handles[i], overlap, err)); members[i][rank] = true;
    }
    const auto binary_calls = store.metrics().union_calls;
    for (unsigned round = 0; round < 240; ++round) {
      const auto arity = size_t(random_value() % 13);
      leaf_set_handle inputs[12]{}; bool expected[ranks]{}, expected_overlap{};
      for (size_t j = 0; j < arity; ++j) {
        auto index = size_t(random_value() % sets); inputs[j] = handles[index];
        for (size_t rank = 0; rank < ranks; ++rank) {
          expected_overlap |= expected[rank] && members[index][rank];
          expected[rank] |= members[index][rank];
        }
      }
      leaf_set_handle result{}; bool overlap{};
      const auto cursor_visits = store.metrics().cursor_members;
      CHECK(store.unite_many(inputs, arity, workspace, result, overlap, err));
      CHECK(store.metrics().cursor_members == cursor_visits);
      CHECK(overlap == expected_overlap && matches(store, result, expected, ranks));
      const auto nodes = store.stored_nodes();
      for (size_t j = 0; j < arity / 2; ++j) {
        auto swap = inputs[j]; inputs[j] = inputs[arity - 1 - j]; inputs[arity - 1 - j] = swap;
      }
      leaf_set_handle reversed{}; bool reverse_overlap{};
      CHECK(store.unite_many(inputs, arity, workspace, reversed, reverse_overlap, err));
      CHECK(reversed.id == result.id && reverse_overlap == overlap && store.stored_nodes() == nodes);
      // Publish over the first borrowed handle only after consuming all inputs.
      if (arity) {
        CHECK(store.unite_many(inputs, arity, workspace, inputs[0], reverse_overlap, err));
        CHECK(inputs[0].id == result.id && reverse_overlap == overlap);
      }
    }
    CHECK(store.metrics().union_calls == binary_calls);
  }
  CHECK(memory.current() == 0);
}

void multiway_fresh_construction(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    leaf_set_workspace workspace{memory};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
    constexpr size_t size = 4096;
    CHECK(workspace.reserve(size, err));
    leaf_set_handle inputs[size]{};
    for (size_t i = 0; i < size; ++i) CHECK(store.singleton(i, inputs[i], err));
    leaf_set_handle result{}; bool overlap = true;
    const auto copies = memory.tracked_copy_bytes();
    CHECK(store.unite_many(inputs, size, workspace, result, overlap, err));
    CHECK(memory.tracked_copy_bytes() == copies);
    CHECK(!overlap && result.count == size && store.stored_nodes() == size - 1);
    CHECK(store.metrics().multiway_new_branches == size - 1 && store.metrics().cursor_members == 0);
    CHECK(store.metrics().union_calls == 0 && store.metrics().union_node_visits == 0);
    auto cursor = store.begin(result); uint64_t value{};
    for (uint64_t i = 0; i < size; ++i) CHECK(store.next(cursor, value) && value == i);
    CHECK(!store.next(cursor, value));
    for (size_t i = 0; i < size; ++i) {
      auto other = size_t(random_value() % size); auto swap = inputs[i]; inputs[i] = inputs[other]; inputs[other] = swap;
    }
    leaf_set_handle shuffled{};
    CHECK(store.unite_many(inputs, size, workspace, shuffled, overlap, err));
    CHECK(!overlap && shuffled.id == result.id && store.stored_nodes() == size - 1);
    leaf_set_handle repeated[3]{result, {}, result};
    CHECK(store.unite_many(repeated, 3, workspace, shuffled, overlap, err));
    CHECK(overlap && shuffled.id == result.id && store.stored_nodes() == size - 1);
    // The oldest singleton and the previously published complete set survive.
    CHECK(inputs[0].count == 1 && store.compare(result, shuffled) == 0);
  }
  CHECK(memory.current() == 0);
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    leaf_set_workspace workspace{memory};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
    CHECK(workspace.reserve(16, err));
    leaf_set_handle blocks[16]{};
    for (uint64_t block = 0; block < 16; ++block) for (uint64_t i = 0; i < 16; ++i) {
      bool overlap{}; CHECK(add_rank(store, blocks[block], block * 16 + i, blocks[block], overlap, err));
    }
    const auto before = store.stored_nodes(); leaf_set_handle result{}; bool overlap{};
    CHECK(store.unite_many(blocks, 16, workspace, result, overlap, err));
    CHECK(!overlap && result.count == 256 && store.stored_nodes() == before + 15);
    for (auto block : blocks) CHECK(block.count == 16 && store.compare(block, result) != 0);
  }
  CHECK(memory.current() == 0);
}

void multiway_extremes_and_workspace(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    leaf_set_workspace workspace{memory}; error err{};
    {
      storage_pool pool{}; leaf_set_store store{}; leaf_set_handle single{}, result{123, 7}; bool overlap = true;
      CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
      CHECK(store.singleton(9, single, err));
      CHECK(store.unite_many(nullptr, 0, workspace, result, overlap, err)); CHECK(!result.id && !overlap);
      CHECK(store.unite_many(&single, 1, workspace, result, overlap, err));
      CHECK(result.id == single.id && !overlap && workspace.capacity() == 0 && memory.scratch_current() == 0);
    }
    CHECK(workspace.reserve(1, err)); CHECK(workspace.reserve(0, err));
    CHECK(workspace.capacity() == 1 && workspace.workspace_bytes() == 512);
    CHECK(!workspace.reserve(__SIZE_MAX__, err) && err.code == errc::overflow);
    CHECK(workspace.capacity() == 1 && workspace.workspace_bytes() == 512);
    {
      storage_pool pool{}; leaf_set_store store{};
      CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
      leaf_set_handle inputs[64]{}; CHECK(store.singleton(0, inputs[0], err));
      for (unsigned i = 1; i <= 63; ++i) CHECK(store.singleton((uint64_t{1} << i) - 1, inputs[i], err));
      CHECK(inputs[63].id == __UINT64_MAX__);
      leaf_set_handle result{123, 7}; bool overlap = true;
      CHECK(store.unite_many(nullptr, 0, workspace, result, overlap, err)); CHECK(!result.id && !overlap);
      CHECK(store.unite_many(inputs + 63, 1, workspace, result, overlap, err));
      CHECK(result.id == __UINT64_MAX__ && result.count == 1 && !overlap);
      auto old = result; overlap = true;
      CHECK(!store.unite_many(inputs, 64, workspace, result, overlap, err) && err.code == errc::resource_limit);
      CHECK(result.id == old.id && result.count == old.count && overlap && store.stored_nodes() == 0);
      leaf_set_handle invalid[2]{inputs[0], {0, 1}};
      overlap = false;
      CHECK(!store.unite_many(invalid, 2, workspace, result, overlap, err) && err.code == errc::invalid_graph);
      CHECK(result.id == old.id && !overlap);
      CHECK(!store.unite_many(nullptr, 1, workspace, result, overlap, err) && err.code == errc::invalid_graph);
      CHECK(workspace.reserve(64, err));
      CHECK(store.unite_many(inputs, 64, workspace, result, overlap, err));
      CHECK(result.count == 64 && !overlap && store.stored_nodes() == 63);
      const auto nodes = store.stored_nodes();
      leaf_set_handle duplicate[3]{inputs[63], inputs[0], inputs[63]};
      CHECK(store.unite_many(duplicate, 3, workspace, duplicate[2], overlap, err));
      CHECK(overlap && duplicate[2].count == 2 && inputs[63].id == __UINT64_MAX__);
      CHECK(store.stored_nodes() <= nodes + 1);
    }
    CHECK(memory.current() == memory.scratch_current());
    // Reusing scratch after its first store dies must not retain that owner.
    {
      storage_pool pool{}; leaf_set_store store{}; leaf_set_handle result{};
      CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
      {
        leaf_set_handle temporary[3]{}; bool overlap{};
        CHECK(store.singleton(11, temporary[0], err)); CHECK(store.singleton(12, temporary[1], err));
        CHECK(store.unite_many(temporary, 3, workspace, result, overlap, err)); CHECK(!overlap);
      }
      auto cursor = store.begin(result); uint64_t rank{};
      CHECK(store.next(cursor, rank) && rank == 11); CHECK(store.next(cursor, rank) && rank == 12);
      CHECK(!store.next(cursor, rank));
    }
  }
  CHECK(memory.current() == 0);
  { memory_budget small{128}; leaf_set_workspace workspace{small}; error err{};
    CHECK(!workspace.reserve(2, err) && err.code == errc::resource_limit);
    CHECK(!workspace.capacity() && !workspace.workspace_bytes() && small.current() == 0); }
}

void multiway_failure_retry(storage_backend backend) {
  memory_budget memory{uint64_t{64} << 20};
  {
    storage_pool pool{}; leaf_set_store store{}; error err{};
    leaf_set_workspace workspace{memory};
    CHECK(pool.initialize(memory, backend, err)); CHECK(store.initialize(memory, pool, err));
    constexpr size_t size = 2048;
    CHECK(workspace.reserve(size, err));
    leaf_set_handle inputs[size]{}, old{}; bool overlap{};
    for (size_t i = 0; i < size; ++i) CHECK(store.singleton(i, inputs[i], err));
    CHECK(store.unite(inputs[0], inputs[1], old, overlap, err));
    auto* blocker = memory.allocate(size_t(memory.limit() - memory.current() - 16384), err);
    CHECK(blocker != nullptr);
    auto output = old; overlap = true; const auto before = store.stored_nodes();
    CHECK(!store.unite_many(inputs, size, workspace, output, overlap, err));
    CHECK(err.code == errc::resource_limit && output.id == old.id && output.count == old.count && overlap);
    CHECK(store.stored_nodes() > before && store.metrics().multiway_new_branches > 0);
    auto cursor = store.begin(old); uint64_t rank{};
    CHECK(store.next(cursor, rank) && rank == 0); CHECK(store.next(cursor, rank) && rank == 1);
    CHECK(!store.next(cursor, rank));
    memory.deallocate(blocker);
    CHECK(store.unite_many(inputs, size, workspace, output, overlap, err));
    CHECK(output.count == size && !overlap && store.stored_nodes() == size - 1);
    CHECK(store.metrics().multiway_new_branches == size - 2);
    cursor = store.begin(output);
    for (uint64_t i = 0; i < size; ++i) CHECK(store.next(cursor, rank) && rank == i);
    CHECK(!store.next(cursor, rank));
  }
  CHECK(memory.current() == 0);
}
}  // namespace

int main() {
  { leaf_set_store uninitialized{}; error err{}; leaf_set_handle out{123, 7}; bool overlap = true;
    memory_budget memory{4096}; leaf_set_workspace workspace{memory};
    CHECK(!uninitialized.singleton(0, out, err)); CHECK(out.id == 123 && out.count == 7);
    CHECK(!uninitialized.unite({}, {}, out, overlap, err)); CHECK(out.id == 123 && overlap);
    CHECK(!uninitialized.unite_many(nullptr, 0, workspace, out, overlap, err)); CHECK(out.id == 123 && overlap); }
  for (auto backend : backends) {
    exhaustive(backend, false); exhaustive(backend, true);
    random_unions(backend, false); random_unions(backend, true);
    extreme_ranks_and_depth(backend); caterpillar_growth(backend); budget_exhaustion(backend);
    exhaustive_multiway(backend, false); exhaustive_multiway(backend, true);
    random_multiway(backend, false); random_multiway(backend, true);
    multiway_fresh_construction(backend); multiway_extremes_and_workspace(backend); multiway_failure_retry(backend);
  }
  if (!failures) printf("leaf-set tests passed\n");
  return failures ? 1 : 0;
}
