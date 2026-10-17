#include "../src/snapshot_order.hpp"
#include <stdio.h>

using namespace ogi_phylo;
using namespace ogi_phylo::snapshot_detail;
namespace {
int failures{};
void check(bool okay, int line) {
  if (!okay) { printf("snapshot-order assertion failed at %d\n", line); ++failures; }
}
#define CHECK(expression) check(bool(expression), __LINE__)

struct flat_key { uint64_t id{}; const char* text{}; size_t size{}; unsigned rank{}; };
struct flat_keys {
  const flat_key* values{}; size_t size{};
  const flat_key* find(uint64_t id) const {
    for (size_t i = 0; i < size; ++i) if (values[i].id == id) return values + i;
    return nullptr;
  }
  bool compare(uint64_t a, uint64_t b, int& result, error& err) const {
    const auto* left = find(a); const auto* right = find(b);
    if (!left || !right) return fail(err, errc::invalid_graph, 0, "unknown flat ordering key");
    const auto count = left->size < right->size ? left->size : right->size;
    for (size_t i = 0; i < count; ++i) {
      const auto x = uint8_t(left->text[i]), y = uint8_t(right->text[i]);
      if (x != y) { result = x < y ? -17 : 29; return true; }
    }
    result = left->size == right->size ? 0 : left->size < right->size ? -17 : 29;
    return true;
  }
};
constexpr flat_key keys[]{
  {41, "", 0, 0}, {7, "\0", 1, 1}, {__UINT64_MAX__, "a", 1, 2},
  {0, "a", 1, 2}, {55, "a\0", 2, 3}, {81, "aa", 2, 4},
  {2, "b", 1, 5}, {15, "\xc3\xa9", 2, 6}, {8, "\xff", 1, 7}, {99, "", 0, 0}
};
constexpr flat_keys key_set{keys, sizeof(keys)/sizeof(keys[0])};

bool numeric_compare(uint64_t a, uint64_t b, int& compared, error&) {
  compared = a == b ? 0 : a < b ? -1 : 1; return true;
}
uint64_t random_state = 0x4731ab67acdef981ULL;
uint64_t random_value() {
  random_state ^= random_state << 13; random_state ^= random_state >> 7; random_state ^= random_state << 17;
  return random_state;
}
uint64_t expected_passes(size_t count) {
  uint64_t passes{};
  if (count > 1) for (auto remaining = count - 1; remaining; remaining >>= 1) ++passes;
  return passes;
}
bool full_metrics(const order_metrics& metrics, size_t count) {
  const auto passes = expected_passes(count);
  const auto copyback = passes % 2 ? uint64_t(count) : 0;
  return metrics.calls == 1 && metrics.passes == passes &&
    metrics.primary_writes == (passes / 2) * count + copyback &&
    metrics.auxiliary_writes == ((passes + 1) / 2) * count &&
    metrics.copyback_writes == copyback &&
    metrics.workspace_bytes == (count > 1 ? uint64_t(count) * sizeof(uint64_t) : 0) &&
    metrics.comparisons <= uint64_t(count) * passes;
}
bool same_multiset(const uint64_t* a, const uint64_t* b, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    size_t x{}, y{};
    for (size_t j = 0; j < count; ++j) { x += a[i] == a[j]; y += a[i] == b[j]; }
    if (x != y) return false;
  }
  return true;
}

// This oracle places each occurrence by its explicit semantic rank and original
// position. It neither sorts nor uses the production callback's byte comparator.
bool flat_oracle(const uint64_t* original, const uint64_t* actual, size_t count,
                 flat_keys dictionary = key_set) {
  for (size_t i = 0; i < count; ++i) {
    const auto* value = dictionary.find(original[i]);
    if (!value) return false;
    size_t position{};
    for (size_t j = 0; j < count; ++j) {
      const auto* other = dictionary.find(original[j]);
      if (!other) return false;
      position += other->rank < value->rank || (other->rank == value->rank && j < i);
    }
    if (actual[position] != original[i]) return false;
  }
  return same_multiset(original, actual, count);
}
void flat_case(const uint64_t* original, size_t count, flat_keys dictionary = key_set) {
  constexpr uint64_t guard = 0xda8912731beef012ULL;
  uint64_t primary[130]{}, auxiliary[130]{};
  CHECK(count <= 128); if (count > 128) return;
  primary[0] = primary[count+1] = auxiliary[0] = auxiliary[count+1] = guard;
  for (size_t i = 0; i < count; ++i) primary[i+1] = original[i];
  order_metrics metrics{}; error err{errc::unsupported, 801, "unchanged success error"};
  CHECK(merge_ids(primary+1, count, auxiliary+1, count, metrics,
    [&](uint64_t a, uint64_t b, int& compared, error& problem) { return dictionary.compare(a, b, compared, problem); }, err));
  CHECK(flat_oracle(original, primary+1, count, dictionary));
  CHECK(full_metrics(metrics, count));
  CHECK(primary[0] == guard && primary[count+1] == guard && auxiliary[0] == guard && auxiliary[count+1] == guard);
  CHECK(err.code == errc::unsupported && err.offset == 801);
}

void flat_exhaustive_permutations_and_prefixes() {
  for (uint64_t pattern = 0; pattern < 1024; ++pattern) {
    uint64_t original[5]{}; auto remaining = pattern;
    for (auto& value : original) { value = keys[remaining & 3].id; remaining >>= 2; }
    flat_case(original, 5);
  }
  uint64_t original[6]{}; bool used[6]{};
  auto permutations = [&](auto&& recurse, size_t depth) -> void {
    if (depth == 6) { flat_case(original, 6); return; }
    for (size_t i = 0; i < 6; ++i) if (!used[i]) {
      used[i] = true; original[depth] = keys[i].id; recurse(recurse, depth+1); used[i] = false;
    }
  };
  permutations(permutations, 0);
  for (unsigned round = 0; round < 120; ++round) {
    const auto count = size_t(random_value() % 129); uint64_t input[128]{};
    for (size_t i = 0; i < count; ++i) input[i] = keys[random_value() % 10].id;
    flat_case(input, count);
  }
  char a[1025]{}, b[1026]{}, c[1026]{};
  for (size_t i = 0; i < 1025; ++i) a[i] = b[i] = c[i] = 'x';
  c[1025] = char(0xff);
  const flat_key long_keys[]{{33, a, 1025, 0}, {0, b, 1026, 1}, {91, c, 1026, 2}, {5, a, 1025, 0}};
  const uint64_t input[]{91, 33, 0, 5, 91, 5, 33, 0};
  flat_case(input, 8, {long_keys, 4});
}

void numeric_boundaries() {
  constexpr size_t lengths[]{0,1,2,3,4,5,7,8,9,15,16,17,31,32,33,63,64,65,127,128,129,255,256,257,511,512,513};
  constexpr uint64_t guard = 0x91234567bbcca321ULL;
  uint64_t original[513]{}, primary[515]{}, auxiliary[515]{};
  for (auto count : lengths) for (unsigned mode = 0; mode < 6; ++mode) {
    primary[0] = primary[count+1] = auxiliary[0] = auxiliary[count+1] = guard;
    for (size_t i = 0; i < count; ++i) {
      uint64_t value{};
      switch (mode) {
        case 0: value = i; break;
        case 1: value = count - i; break;
        case 2: value = random_value(); break;
        case 3: value = random_value() % 7; break;
        case 4: value = (i % 2 ? __UINT64_MAX__ : 0); break;
        default: value = (i % 2 ? count / 2 + i / 2 : i / 2); break;
      }
      original[i] = primary[i+1] = value;
    }
    order_metrics metrics{}; error err{};
    CHECK(merge_ids(primary+1, count, auxiliary+1, count, metrics, numeric_compare, err));
    CHECK(full_metrics(metrics, count)); CHECK(same_multiset(original, primary+1, count));
    for (size_t i = 0; i < count; ++i) {
      size_t expected{};
      for (size_t j = 0; j < count; ++j)
        expected += original[j] < original[i] || (original[j] == original[i] && j < i);
      CHECK(primary[expected+1] == original[i]);
    }
    CHECK(primary[0] == guard && primary[count+1] == guard && auxiliary[0] == guard && auxiliary[count+1] == guard);
  }
}

void invalid_spans_and_trivial_inputs() {
  uint64_t data[]{9, 8, 7, 6, 5, 4, 3, 2}, scratch[]{71, 72, 73, 74, 75, 76, 77, 78};
  order_metrics metrics{}; error err{}; uint64_t calls{};
  auto compare = [&](uint64_t a, uint64_t b, int& compared, error& failure) {
    ++calls; return numeric_compare(a, b, compared, failure);
  };
  CHECK(merge_ids(nullptr, 0, nullptr, 0, metrics, compare, err)); CHECK(full_metrics(metrics, 0));
  CHECK(merge_ids(data, 1, data, 0, metrics, compare, err)); CHECK(full_metrics(metrics, 1));
  CHECK(data[0] == 9 && calls == 0);
  auto rejected = [&](uint64_t* ids, size_t count, uint64_t* work, size_t capacity, errc expected) {
    metrics = {99, 99, 99, 99, 99, 99, 99}; err = {};
    CHECK(!merge_ids(ids, count, work, capacity, metrics, compare, err));
    CHECK(err.code == expected && metrics.calls == 1 && metrics.passes == 0 && metrics.comparisons == 0);
    CHECK(metrics.primary_writes == 0 && metrics.auxiliary_writes == 0 && metrics.copyback_writes == 0 && metrics.workspace_bytes == 0);
    CHECK(calls == 0);
    for (size_t i = 0; i < 8; ++i) CHECK(data[i] == 9-i && scratch[i] == 71+i);
  };
  rejected(nullptr, 1, scratch, 8, errc::invalid_graph);
  rejected(data, 2, nullptr, 8, errc::invalid_graph);
  rejected(data, 2, scratch, 1, errc::invalid_graph);
  rejected(data, 4, data, 4, errc::invalid_graph);
  rejected(data, 4, data+1, 4, errc::invalid_graph);
  rejected(data+1, 4, data, 4, errc::invalid_graph);
  alignas(uint64_t) uint8_t unaligned[40]{};
  rejected(reinterpret_cast<uint64_t*>(unaligned+1), 2, scratch, 8, errc::invalid_graph);
  rejected(data, 2, reinterpret_cast<uint64_t*>(unaligned+1), 8, errc::invalid_graph);
  const auto high = __UINTPTR_MAX__ & ~(uintptr_t(alignof(uint64_t))-1);
  rejected(reinterpret_cast<uint64_t*>(high), 1, nullptr, 0, errc::overflow);
  rejected(data, 2, reinterpret_cast<uint64_t*>(high), 2, errc::overflow);
  rejected(nullptr, __SIZE_MAX__ / sizeof(uint64_t) + 1, nullptr, 0, errc::overflow);
  rejected(reinterpret_cast<uint64_t*>(uintptr_t(8)), __SIZE_MAX__ / sizeof(uint64_t), scratch, __SIZE_MAX__, errc::overflow);

  // Adjacent ranges, in either address order, are disjoint. Excess capacity is
  // ignored; only the required count-element prefix is a scratch range.
  uint64_t adjacent[]{8, 2, 6, 0, 0, 0, 91, 92};
  CHECK(merge_ids(adjacent, 3, adjacent+3, __SIZE_MAX__, metrics, compare, err));
  CHECK(adjacent[0] == 2 && adjacent[1] == 6 && adjacent[2] == 8 && adjacent[6] == 91 && adjacent[7] == 92);
  CHECK(full_metrics(metrics, 3));
  uint64_t preceding[]{0, 0, 0, 9, 1, 7, 91};
  CHECK(merge_ids(preceding+3, 3, preceding, 3, metrics, compare, err));
  CHECK(preceding[3] == 1 && preceding[4] == 7 && preceding[5] == 9 && preceding[6] == 91);
  CHECK(full_metrics(metrics, 3));
}

void callback_failures_and_partial_metrics() {
  const uint64_t original[]{5, 4, 3, 2, 1};
  constexpr uint64_t expected_pass[]{1, 1, 2, 2, 3};
  constexpr uint64_t expected_primary[]{0, 0, 0, 1, 5};
  constexpr uint64_t expected_auxiliary[]{0, 2, 5, 5, 5};
  for (uint64_t failure = 0; failure < 5; ++failure) {
    uint64_t ids[7]{91, 0, 0, 0, 0, 0, 92}, scratch[7]{93, 0, 0, 0, 0, 0, 94};
    for (size_t i = 0; i < 5; ++i) ids[i+1] = original[i];
    order_metrics metrics{}; error err{}; uint64_t calls{};
    CHECK(!merge_ids(ids+1, 5, scratch+1, 5, metrics,
      [&](uint64_t a, uint64_t b, int& compared, error& problem) {
        if (calls++ == failure) return fail(problem, errc::io, failure, "deliberate ordering failure");
        return numeric_compare(a, b, compared, problem);
      }, err));
    CHECK(calls == failure+1 && metrics.comparisons == failure+1 && err.code == errc::io && err.offset == failure);
    CHECK(metrics.calls == 1 && metrics.passes == expected_pass[failure]);
    CHECK(metrics.primary_writes == expected_primary[failure] && metrics.auxiliary_writes == expected_auxiliary[failure]);
    CHECK(metrics.copyback_writes == 0 && metrics.workspace_bytes == 5*sizeof(uint64_t));
    CHECK(ids[0] == 91 && ids[6] == 92 && scratch[0] == 93 && scratch[6] == 94);
    for (size_t i = 0; i < 5; ++i) ids[i+1] = original[i];
    CHECK(merge_ids(ids+1, 5, scratch+1, 5, metrics, numeric_compare, err));
    CHECK(full_metrics(metrics, 5) && metrics.comparisons == 5);
    for (size_t i = 0; i < 5; ++i) CHECK(ids[i+1] == i+1);
  }

  // Every comparison position of a less regular, multi-pass input must stop
  // immediately, with no subsequent callbacks, copyback or hidden retry.
  constexpr size_t count = 17; uint64_t input[count]{}, ids[count]{}, scratch[count]{};
  for (size_t i = 0; i < count; ++i) input[i] = ids[i] = random_value() % 23;
  order_metrics success{}; error err{};
  CHECK(merge_ids(ids, count, scratch, count, success, numeric_compare, err));
  for (uint64_t failure = 0; failure < success.comparisons; ++failure) {
    for (size_t i = 0; i < count; ++i) ids[i] = input[i];
    order_metrics metrics{}; uint64_t calls{};
    CHECK(!merge_ids(ids, count, scratch, count, metrics,
      [&](uint64_t a, uint64_t b, int& compared, error& problem) {
        if (calls++ == failure) return fail(problem, errc::unsupported, failure, "bounded ordering failure");
        return numeric_compare(a, b, compared, problem);
      }, err));
    CHECK(calls == failure+1 && metrics.comparisons == failure+1 && err.code == errc::unsupported && err.offset == failure);
    CHECK(metrics.calls == 1 && metrics.passes >= 1 && metrics.passes <= success.passes && metrics.copyback_writes == 0);
    CHECK(metrics.primary_writes + metrics.auxiliary_writes < metrics.passes * count);
  }
}

void explicit_budget_and_lifetime() {
  constexpr size_t count = 65;
  // Exactly two caller buffers fit. Sorting cannot demand a third allocation.
  memory_budget memory{2 * (count * sizeof(uint64_t) + 16)};
  {
    buffer<uint64_t> ids{memory, true}, scratch{memory, true}; error err{};
    CHECK(ids.resize(count, err) && scratch.resize(count, err));
    const auto owned = memory.current(), peak = memory.peak(), allocations = memory.allocation_count();
    const auto scratch_owned = memory.scratch_current(), copied = memory.tracked_copy_bytes();
    CHECK(owned == memory.limit());
    for (unsigned round = 0; round < 4; ++round) {
      for (size_t i = 0; i < count; ++i) ids[i] = count-i;
      order_metrics metrics{};
      CHECK(merge_ids(ids.data(), count, scratch.data(), scratch.size(), metrics, numeric_compare, err));
      CHECK(full_metrics(metrics, count));
      for (size_t i = 0; i < count; ++i) CHECK(ids[i] == i+1);
      CHECK(memory.current() == owned && memory.peak() == peak && memory.allocation_count() == allocations);
      CHECK(memory.scratch_current() == scratch_owned && memory.tracked_copy_bytes() == copied);
    }
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
  // No retained state or dependency on the earlier owner/workspace lifetime.
  uint64_t ids[]{__UINT64_MAX__, 0}, scratch[2]{}; order_metrics metrics{}; error err{};
  CHECK(merge_ids(ids, 2, scratch, 2, metrics, numeric_compare, err));
  CHECK(ids[0] == 0 && ids[1] == __UINT64_MAX__ && full_metrics(metrics, 2));
}

struct heap_metrics { uint64_t comparisons{}, writes{}; };
// Test-only transcription of f132482's heap ordering, not a production mode.
// Count two array writes per swap; local temporary assignments do not count.
void frozen_heap(uint64_t* data, size_t count, heap_metrics& metrics) {
  metrics = {};
  auto less = [&](uint64_t a, uint64_t b) { ++metrics.comparisons; return a < b; };
  auto swap = [&](size_t a, size_t b) {
    auto temporary = data[a]; data[a] = data[b]; data[b] = temporary; metrics.writes += 2;
  };
  auto sift = [&](size_t begin, size_t end) {
    while (begin < end / 2) {
      size_t child = begin * 2 + 1;
      if (child + 1 < end && less(data[child], data[child + 1])) ++child;
      if (!less(data[begin], data[child])) break;
      swap(begin, child); begin = child;
    }
  };
  for (size_t i = count / 2; i-- > 0;) sift(i, count);
  for (size_t end = count; end > 1; --end) { swap(0, end-1); sift(0, end-1); }
}
void matched_frozen_heap_model() {
  for (size_t count = 0; count <= 65; ++count) for (unsigned mode = 0; mode < 4; ++mode) {
    uint64_t original[65]{}, merge[65]{}, heap[65]{}, scratch[65]{};
    for (size_t i = 0; i < count; ++i) {
      const auto value = mode == 0 ? i : mode == 1 ? count-i : mode == 2 ? random_value() : random_value() % 3;
      original[i] = merge[i] = heap[i] = value;
    }
    order_metrics metrics{}; heap_metrics prior{}; error err{};
    CHECK(merge_ids(merge, count, scratch, count, metrics, numeric_compare, err));
    frozen_heap(heap, count, prior);
    for (size_t i = 0; i < count; ++i) CHECK(merge[i] == heap[i]);
    CHECK(same_multiset(original, merge, count) && full_metrics(metrics, count));
    CHECK(prior.writes % 2 == 0);
    if (count < 2) CHECK(prior.comparisons == 0 && prior.writes == 0);
    if (count == 8 && mode == 0) {
      CHECK(prior.comparisons == 27 && prior.writes == 44);
      CHECK(metrics.comparisons == 12 && metrics.primary_writes + metrics.auxiliary_writes == 32);
    }
    if (count == 2) {
      CHECK(prior.comparisons == 1 && metrics.comparisons == 1);
      CHECK((prior.writes == 2 || prior.writes == 4) && metrics.primary_writes + metrics.auxiliary_writes == 4);
      // A deliberate small-input movement counterexample, not a universal win.
      if (mode == 1) CHECK(prior.writes == 2);
    }
  }
}
}  // namespace

int main() {
  flat_exhaustive_permutations_and_prefixes();
  numeric_boundaries();
  invalid_spans_and_trivial_inputs();
  callback_failures_and_partial_metrics();
  explicit_budget_and_lifetime();
  matched_frozen_heap_model();
  if (!failures) printf("snapshot-order tests passed\n");
  return failures ? 1 : 0;
}
