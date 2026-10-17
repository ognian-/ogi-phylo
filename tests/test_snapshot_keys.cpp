#include "../src/snapshot_keys.hpp"
#include <stdio.h>

using namespace ogi_phylo;
using namespace ogi_phylo::snapshot_detail;
namespace {
int failures{};
void check(bool okay, int line) {
  if (!okay) { printf("snapshot-key assertion failed at %d\n", line); ++failures; }
}
#define CHECK(expression) check(bool(expression), __LINE__)

struct flat_key { uint64_t id{}; const char* text{}; size_t size{}; };
struct flat_order {
  const flat_key* keys{}; size_t count{};
  const flat_key* find(uint64_t id) const {
    for (size_t i = 0; i < count; ++i) if (keys[i].id == id) return keys + i;
    return nullptr;
  }
  bool compare(uint64_t a, uint64_t b, int& result, error& err) const {
    const auto* left = find(a); const auto* right = find(b);
    if (!left || !right) return fail(err, errc::invalid_graph, 0, "unknown flat oracle key");
    auto count = left->size < right->size ? left->size : right->size;
    for (size_t i = 0; i < count; ++i) {
      auto x = uint8_t(left->text[i]), y = uint8_t(right->text[i]);
      if (x != y) { result = x < y ? -1 : 1; return true; }
    }
    result = left->size == right->size ? 0 : left->size < right->size ? -1 : 1;
    return true;
  }
};
constexpr flat_key small_keys[]{
  {91, "", 0}, {6, "a", 1}, {__UINT64_MAX__, "a\0", 2}, {0, "a", 1},
  {75, "aa", 2}, {1001, "b", 1}, {3, "\xc3\xa9", 2}, {88, "\xff", 1},
  {42, "\0", 1}, {17, "", 0}
};
constexpr flat_order small_order{small_keys, sizeof(small_keys)/sizeof(small_keys[0])};

bool chosen(const uint64_t* references, const uint8_t* eligible, size_t count, size_t position) {
  if (eligible && !eligible[position]) return false;
  size_t same{};
  for (size_t i = 0; i < count; ++i)
    same += (!eligible || eligible[i]) && references[i] == references[position];
  return same >= 2;
}
bool oracle_matches(const uint64_t* references, const uint8_t* eligible, size_t count,
                    const buffer<uint64_t>& ranks, const rank_metrics& metrics,
                    flat_order order = small_order) {
  uint64_t selected_keys{}, selected_references{}, eligible_references{};
  bool selected[64]{};
  if (count > 64) return false;
  for (size_t i = 0; i < count; ++i) {
    eligible_references += !eligible || eligible[i];
    selected[i] = chosen(references, eligible, count, i);
    if (!selected[i]) continue;
    ++selected_references; bool earlier{};
    for (size_t j = 0; j < i; ++j) earlier |= (!eligible || eligible[j]) && references[j] == references[i];
    selected_keys += !earlier;
  }
  if (metrics.references != count || metrics.eligible_references != eligible_references ||
      metrics.selected_keys != selected_keys || metrics.selected_references != selected_references ||
      metrics.candidate_keys != selected_keys || metrics.candidate_references != selected_references ||
      metrics.coverage_rejections != 0) return false;
  if (!selected_keys) return ranks.empty();
  if (ranks.size() != count) return false;
  error err{};
  for (size_t i = 0; i < count; ++i) {
    if (!selected[i]) { if (ranks[i] != unranked) return false; continue; }
    uint64_t expected{};
    // Count distinct selected SEMANTIC values before this value. This flat
    // cubic oracle does not sort IDs or reuse the implementation's grouping.
    for (size_t j = 0; j < count; ++j) if (selected[j]) {
      int compared{};
      if (!order.compare(references[j], references[i], compared, err)) return false;
      if (compared >= 0) continue;
      bool earlier_equal{};
      for (size_t k = 0; k < j; ++k) if (selected[k]) {
        if (!order.compare(references[j], references[k], compared, err)) return false;
        earlier_equal |= compared == 0;
      }
      expected += !earlier_equal;
    }
    if (ranks[i] != expected) return false;
  }
  return true;
}
bool build(const uint64_t* refs, const uint8_t* eligible, size_t count,
           memory_budget& memory, buffer<uint64_t>& ranks, rank_metrics& metrics,
           error& err, flat_order order = small_order, bool complete = false) {
  return rank_reused(refs, eligible, count, memory, ranks, metrics,
    [&](uint64_t a, uint64_t b, int& compared, error& problem) { return order.compare(a, b, compared, problem); }, err, complete);
}

void exhaustive_and_empty() {
  memory_budget memory{uint64_t{1} << 20};
  {
    buffer<uint64_t> ranks{memory}; rank_metrics metrics{}; error err{};
    CHECK(ranks.resize(3, err)); ranks[0] = 77;
    auto allocations = memory.allocation_count();
    CHECK(build(nullptr, nullptr, 0, memory, ranks, metrics, err));
    CHECK(ranks.empty() && metrics.references == 0 && metrics.payload_bytes == 0);
    CHECK(memory.current() == 0 && memory.allocation_count() == allocations);
    uint64_t single = __UINT64_MAX__; uint8_t eligible{};
    CHECK(build(&single, nullptr, 1, memory, ranks, metrics, err));
    CHECK(ranks.empty() && metrics.eligible_references == 1 && metrics.payload_bytes == 0);
    CHECK(build(&single, &eligible, 1, memory, ranks, metrics, err));
    CHECK(ranks.empty() && metrics.eligible_references == 0 && memory.current() == 0);
    CHECK(!build(nullptr, nullptr, 1, memory, ranks, metrics, err)); CHECK(err.code == errc::invalid_graph);
    for (uint64_t combination = 0; combination < 1024; ++combination) {
      uint64_t refs[5]{}; auto pattern = combination;
      for (auto& ref : refs) { ref = small_keys[pattern & 3].id; pattern >>= 2; }
      for (unsigned mode = 0; mode < 3; ++mode) {
        uint8_t allowed[5]{};
        for (size_t i = 0; i < 5; ++i) allowed[i] = mode == 0 ? 0 : uint8_t((i + mode) % 2);
        const auto* mask = mode == 2 ? nullptr : allowed;
        CHECK(build(refs, mask, 5, memory, ranks, metrics, err));
        CHECK(oracle_matches(refs, mask, 5, ranks, metrics));
      }
    }
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void eligibility_equal_keys_and_payload() {
  memory_budget memory{uint64_t{1} << 20};
  {
    buffer<uint64_t> ranks{memory}; rank_metrics metrics{}; error err{};
    const uint64_t equal_keys[]{6, 91, 0, 6, 0, 91};
    CHECK(build(equal_keys, nullptr, 6, memory, ranks, metrics, err));
    CHECK(oracle_matches(equal_keys, nullptr, 6, ranks, metrics));
    CHECK(metrics.selected_keys == 3 && ranks[0] == ranks[2] && ranks[1] < ranks[0]);
    CHECK(metrics.payload_bytes == 192 && memory.scratch_current() == 6 * sizeof(uint64_t) + 16);
    CHECK(memory.scratch_peak() == 192 + 3 * 16);
    const uint64_t partial[]{6, 6, 6, 75, 75, __UINT64_MAX__, __UINT64_MAX__, __UINT64_MAX__};
    const uint8_t allowed[]{1, 0, 1, 1, 0, 1, 1, 0};
    CHECK(build(partial, allowed, 8, memory, ranks, metrics, err));
    CHECK(oracle_matches(partial, allowed, 8, ranks, metrics));
    CHECK(metrics.selected_keys == 2 && metrics.selected_references == 4 && metrics.eligible_references == 5);
    CHECK(ranks[1] == unranked && ranks[3] == unranked && ranks[7] == unranked);
    CHECK(ranks[0] < ranks[5]);
    // Mixed cached/direct comparisons must recover the independent total order.
    for (size_t i = 0; i < 8; ++i) for (size_t j = 0; j < 8; ++j) {
      int expected{}, actual{}; CHECK(small_order.compare(partial[i], partial[j], expected, err));
      if (ranks[i] != unranked && ranks[j] != unranked)
        actual = ranks[i] == ranks[j] ? 0 : ranks[i] < ranks[j] ? -1 : 1;
      else CHECK(small_order.compare(partial[i], partial[j], actual, err));
      CHECK(actual == expected);
    }
    const uint64_t unique[]{91, 6, __UINT64_MAX__, 0, 75, 1001};
    CHECK(build(unique, nullptr, 6, memory, ranks, metrics, err));
    CHECK(ranks.empty() && metrics.selected_keys == 0 && metrics.key_comparisons == 0);
    CHECK(metrics.payload_bytes == 6 * 16 && memory.current() == 0);
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

uint64_t random_state = 0x987615432abcfedULL;
uint64_t random_value() {
  random_state ^= random_state << 13; random_state ^= random_state >> 7; random_state ^= random_state << 17;
  return random_state;
}
void random_permutations_and_long_prefix() {
  memory_budget memory{uint64_t{1} << 20};
  {
    buffer<uint64_t> ranks{memory}; rank_metrics metrics{}; error err{};
    for (unsigned round = 0; round < 240; ++round) {
      const auto size = size_t(random_value() % 25); uint64_t refs[24]{}; uint8_t eligible[24]{};
      for (size_t i = 0; i < size; ++i) { refs[i] = small_keys[random_value() % 10].id; eligible[i] = random_value() % 3 != 0; }
      CHECK(build(refs, eligible, size, memory, ranks, metrics, err));
      CHECK(oracle_matches(refs, eligible, size, ranks, metrics));
      for (size_t i = 0; i < size / 2; ++i) {
        auto id = refs[i]; refs[i] = refs[size - i - 1]; refs[size - i - 1] = id;
        auto mask = eligible[i]; eligible[i] = eligible[size - i - 1]; eligible[size - i - 1] = mask;
      }
      CHECK(build(refs, eligible, size, memory, ranks, metrics, err));
      CHECK(oracle_matches(refs, eligible, size, ranks, metrics));
    }
    char a[1025]{}, b[1026]{}, c[1026]{};
    for (size_t i = 0; i < 1025; ++i) a[i] = b[i] = c[i] = 'x';
    b[1025] = 0; c[1025] = char(0xff);
    const flat_key keys[]{{900, a, 1025}, {1, b, 1026}, {77, c, 1026}, {3, a, 1025}};
    const flat_order order{keys, 4}; const uint64_t refs[]{77, 900, 1, 3, 77, 3, 900, 1};
    CHECK(build(refs, nullptr, 8, memory, ranks, metrics, err, order));
    CHECK(oracle_matches(refs, nullptr, 8, ranks, metrics, order));
    CHECK(ranks[1] == ranks[3] && ranks[1] < ranks[2] && ranks[2] < ranks[0]);
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void callbacks_fail_transactionally() {
  memory_budget memory{uint64_t{1} << 20};
  {
    const uint64_t refs[]{91, 6, __UINT64_MAX__, 0, 75, 1001, 91, 6, __UINT64_MAX__, 0, 75, 1001};
    buffer<uint64_t> ranks{memory}; rank_metrics metrics{}; error err{};
    CHECK(build(refs, nullptr, 12, memory, ranks, metrics, err));
    const auto comparisons = metrics.key_comparisons; CHECK(comparisons > 5);
    for (uint64_t failure = 0; failure < comparisons; ++failure) {
      CHECK(ranks.resize(3, err)); ranks[0] = 777; ranks[1] = 888; ranks[2] = 999;
      auto* pointer = ranks.data(); const auto capacity = ranks.capacity(), current = memory.current();
      uint64_t calls{};
      CHECK(!rank_reused(refs, nullptr, 12, memory, ranks, metrics,
        [&](uint64_t a, uint64_t b, int& compared, error& problem) {
          if (calls++ == failure) return fail(problem, errc::io, failure, "intentional oracle failure");
          return small_order.compare(a, b, compared, problem);
        }, err));
      CHECK(err.code == errc::io && err.offset == failure && metrics.key_comparisons == failure + 1);
      CHECK(ranks.data() == pointer && ranks.capacity() == capacity && ranks.size() == 3);
      CHECK(ranks[0] == 777 && ranks[1] == 888 && ranks[2] == 999 && memory.current() == current);
    }
    CHECK(build(refs, nullptr, 12, memory, ranks, metrics, err));
    CHECK(oracle_matches(refs, nullptr, 12, ranks, metrics));
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void budgets_overflow_aliasing_and_lifetimes() {
  bool exhausted{}, succeeded{};
  const uint64_t refs[]{91, 6, 75, 91, 6, 75};
  for (uint64_t cap = 0; cap <= 320; ++cap) {
    memory_budget source{4096}, output{cap};
    {
      buffer<uint64_t> ranks{source}; rank_metrics metrics{}; error err{};
      CHECK(ranks.resize(3, err)); ranks[0] = 777; ranks[1] = 888; ranks[2] = 999;
      const auto before = source.current(); auto* pointer = ranks.data();
      if (build(refs, nullptr, 6, output, ranks, metrics, err)) {
        succeeded = true; CHECK(oracle_matches(refs, nullptr, 6, ranks, metrics));
        CHECK(source.current() == 0 && output.current() == 6 * sizeof(uint64_t) + 16);
      } else {
        exhausted = true; CHECK(err.code == errc::resource_limit);
        CHECK(source.current() == before && output.current() == 0 && output.scratch_current() == 0);
        CHECK(ranks.data() == pointer && ranks.size() == 3 && ranks[0] == 777 && ranks[1] == 888 && ranks[2] == 999);
      }
    }
    CHECK(source.current() == 0 && output.current() == 0);
  }
  CHECK(exhausted && succeeded);
  memory_budget memory{uint64_t{1} << 20};
  {
    buffer<uint64_t> ranks{memory}; rank_metrics metrics{}; error err{};
    CHECK(ranks.resize(6, err));
    for (size_t i = 0; i < 6; ++i) ranks[i] = refs[i];
    auto* aliased = ranks.data(); const auto aliased_current = memory.current();
    CHECK(!rank_reused(ranks.data(), nullptr, ranks.size(), memory, ranks, metrics,
      [](uint64_t, uint64_t, int&, error& problem) { return fail(problem, errc::io, 0, "aliased callback failure"); }, err));
    CHECK(ranks.data() == aliased && memory.current() == aliased_current);
    for (size_t i = 0; i < 6; ++i) CHECK(ranks[i] == refs[i]);
    CHECK(build(ranks.data(), nullptr, ranks.size(), memory, ranks, metrics, err));
    CHECK(oracle_matches(refs, nullptr, 6, ranks, metrics));
    CHECK(ranks.resize(6, err)); auto* eligibility = reinterpret_cast<uint8_t*>(ranks.data());
    const uint8_t allowed[]{1, 1, 0, 1, 1, 0};
    for (size_t i = 0; i < 6; ++i) eligibility[i] = allowed[i];
    CHECK(build(refs, eligibility, 6, memory, ranks, metrics, err));
    CHECK(oracle_matches(refs, allowed, 6, ranks, metrics));
    auto* pointer = ranks.data(); const auto size = ranks.size(), current = memory.current(), allocations = memory.allocation_count();
    uint64_t saved[6]{}; for (size_t i = 0; i < 6; ++i) saved[i] = ranks[i];
    const uint64_t one = 91; const uint8_t flag = 1;
    CHECK(!build(&one, &flag, __SIZE_MAX__ / 32 + 1, memory, ranks, metrics, err));
    CHECK(err.code == errc::overflow && metrics.eligible_references == 0 && metrics.payload_bytes == 0);
    CHECK(ranks.data() == pointer && ranks.size() == size && memory.current() == current && memory.allocation_count() == allocations);
    for (size_t i = 0; i < 6; ++i) CHECK(saved[i] == ranks[i]);
    // Both borrowed input arrays and the comparator's dictionary die here.
    {
      const char first[]{'q', 0}, second[]{'q', 0, 'x'};
      const flat_key temporary_keys[]{{9, second, 3}, {8, first, 2}};
      const uint64_t temporary_refs[]{9, 8, 9, 8}; const uint8_t temporary_eligibility[]{1,1,1,1};
      CHECK(build(temporary_refs, temporary_eligibility, 4, memory, ranks, metrics, err, {temporary_keys, 2}));
    }
    CHECK(ranks.size() == 4 && ranks[0] == 1 && ranks[1] == 0 && ranks[2] == 1 && ranks[3] == 0);
    CHECK(memory.current() == memory.scratch_current());
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}

void complete_eligible_coverage() {
  constexpr uint64_t sparse[]{91, 6, 91, 75, 6};
  constexpr uint64_t covered[]{6, 91, 0, 6, 0, 91, __UINT64_MAX__};
  constexpr uint8_t eligible[]{1, 1, 1, 1, 1, 1, 0};
  memory_budget memory{uint64_t{1} << 20};
  {
    buffer<uint64_t> ranks{memory}; rank_metrics metrics{}; error err{}; uint64_t calls{};
    auto forbidden = [&](uint64_t, uint64_t, int&, error& problem) {
      ++calls; return fail(problem, errc::io, 0, "coverage bypass must not compare keys");
    };
    CHECK(ranks.resize(3, err)); ranks[0] = 777;
    CHECK(rank_reused(sparse, nullptr, 5, memory, ranks, metrics, forbidden, err, true));
    CHECK(ranks.empty() && calls == 0 && metrics.key_comparisons == 0);
    CHECK(metrics.references == 5 && metrics.eligible_references == 5);
    CHECK(metrics.candidate_keys == 2 && metrics.candidate_references == 4 && metrics.coverage_rejections == 1);
    CHECK(metrics.selected_keys == 0 && metrics.selected_references == 0 && metrics.payload_bytes == 5 * 16);
    CHECK(memory.current() == 0 && memory.scratch_current() == 0);
    // Omitting the optional gate preserves the original partial-rank contract.
    CHECK(build(sparse, nullptr, 5, memory, ranks, metrics, err));
    CHECK(oracle_matches(sparse, nullptr, 5, ranks, metrics) && ranks[3] == unranked);
    // The unique maximum ID is INELIGIBLE. Both distinct IDs for semantic "a"
    // still receive the same ordinal once every eligible ID is reused.
    CHECK(build(covered, eligible, 7, memory, ranks, metrics, err, small_order, true));
    CHECK(oracle_matches(covered, eligible, 7, ranks, metrics));
    CHECK(metrics.candidate_keys == 3 && metrics.candidate_references == 6 && metrics.eligible_references == 6);
    CHECK(ranks.size() == 7 && ranks[0] == ranks[2] && ranks[6] == unranked && ranks[1] < ranks[0]);
    auto* pointer = ranks.data(); const auto current = memory.current();
    CHECK(!rank_reused(covered, eligible, 7, memory, ranks, metrics, forbidden, err, true));
    CHECK(err.code == errc::io && ranks.data() == pointer && memory.current() == current);
    CHECK(ranks.size() == 7 && ranks[0] == 1 && ranks[1] == 0 && ranks[6] == unranked);
    calls = 0;
    const uint64_t unique[]{91, 6, __UINT64_MAX__};
    CHECK(rank_reused(unique, nullptr, 3, memory, ranks, metrics, forbidden, err, true));
    CHECK(ranks.empty() && calls == 0 && metrics.coverage_rejections == 0 && metrics.candidate_keys == 0);
    CHECK(rank_reused(nullptr, nullptr, 0, memory, ranks, metrics, forbidden, err, true));
    CHECK(ranks.empty() && metrics.payload_bytes == 0 && metrics.coverage_rejections == 0);
    CHECK(rank_reused(unique, nullptr, 1, memory, ranks, metrics, forbidden, err, true));
    CHECK(ranks.empty() && metrics.payload_bytes == 0 && calls == 0);
    // Successful strict bypass may publish over the entire borrowed ID array.
    CHECK(ranks.resize(5, err)); for (size_t i = 0; i < 5; ++i) ranks[i] = sparse[i];
    CHECK(rank_reused(ranks.data(), nullptr, ranks.size(), memory, ranks, metrics, forbidden, err, true));
    CHECK(ranks.empty() && calls == 0 && metrics.coverage_rejections == 1);
    // Eligibility can also borrow output storage, for accepted and rejected
    // plans. All input reads finish before the old output is released.
    CHECK(ranks.resize(7, err)); auto* mask = reinterpret_cast<uint8_t*>(ranks.data());
    for (size_t i = 0; i < 7; ++i) mask[i] = eligible[i];
    CHECK(build(covered, mask, 7, memory, ranks, metrics, err, small_order, true));
    CHECK(oracle_matches(covered, eligible, 7, ranks, metrics));
    mask = reinterpret_cast<uint8_t*>(ranks.data()); for (size_t i = 0; i < 7; ++i) mask[i] = 1;
    CHECK(rank_reused(covered, mask, 7, memory, ranks, metrics, forbidden, err, true));
    CHECK(ranks.empty() && calls == 0 && metrics.coverage_rejections == 1 && metrics.candidate_references == 6);
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
  bool failed{}, bypassed{};
  for (uint64_t cap = 0; cap <= 128; ++cap) {
    memory_budget source{4096}, limited{cap};
    {
      buffer<uint64_t> ranks{source}; rank_metrics metrics{}; error err{};
      CHECK(ranks.resize(3, err)); ranks[0] = 777; ranks[1] = 888; ranks[2] = 999;
      auto* pointer = ranks.data(); const auto before = source.current();
      if (build(sparse, nullptr, 5, limited, ranks, metrics, err, small_order, true)) {
        bypassed = true; CHECK(ranks.empty() && source.current() == 0 && metrics.coverage_rejections == 1);
        CHECK(metrics.payload_bytes == 80 && metrics.key_comparisons == 0);
      } else {
        failed = true; CHECK(err.code == errc::resource_limit && ranks.data() == pointer && source.current() == before);
        CHECK(ranks.size() == 3 && ranks[0] == 777 && ranks[1] == 888 && ranks[2] == 999);
      }
      CHECK(limited.current() == 0 && limited.scratch_current() == 0);
    }
    CHECK(source.current() == 0 && limited.current() == 0);
  }
  CHECK(failed && bypassed);
  memory_budget source{4096}, insufficient{95}, retry{4096};
  {
    buffer<uint64_t> ranks{source}; rank_metrics metrics{}; error err{};
    CHECK(ranks.resize(3, err)); ranks[0] = 777;
    auto* pointer = ranks.data();
    CHECK(!build(sparse, nullptr, 5, insufficient, ranks, metrics, err, small_order, true));
    CHECK(err.code == errc::resource_limit && ranks.data() == pointer && ranks[0] == 777);
    CHECK(build(sparse, nullptr, 5, retry, ranks, metrics, err, small_order, true));
    CHECK(ranks.empty() && source.current() == 0 && metrics.coverage_rejections == 1);
    CHECK(build(covered, eligible, 7, retry, ranks, metrics, err, small_order, true));
    CHECK(oracle_matches(covered, eligible, 7, ranks, metrics));
  }
  CHECK(source.current() == 0 && insufficient.current() == 0 && retry.current() == 0 && retry.scratch_current() == 0);
}
}  // namespace

int main() {
  exhaustive_and_empty(); eligibility_equal_keys_and_payload(); random_permutations_and_long_prefix();
  callbacks_fail_transactionally(); budgets_overflow_aliasing_and_lifetimes(); complete_eligible_coverage();
  if (!failures) printf("snapshot-local key rank tests passed\n");
  return failures ? 1 : 0;
}
