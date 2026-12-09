#include "topology_bound_internal.hpp"
#include "topology_certify_conflict.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {
namespace topology_bound_detail {
namespace {
bool intersect(const uint64_t* a, const uint64_t* b, size_t words,
               topology_bound_meter& meter, bool& answer) noexcept {
  for (size_t i = 0; i < words; ++i) {
    if (!meter.take()) return false;
    if (a[i] & b[i]) {
      answer = true;
      return true;
    }
  }
  answer = false;
  return true;
}
}  // namespace

bool incompatible(const partition& a, const partition& b, size_t words,
                  topology_bound_meter& meter, bool& answer) noexcept {
  answer = false;
  if (a.count == 2 && b.count == 2) {
    // The binary cycle is exactly the four-intersection test.
    for (unsigned i = 0; i < 2; ++i) {
      for (unsigned j = 0; j < 2; ++j) {
        bool present{};
        if (!intersect(a.states + i * words, b.states + j * words, words, meter, present))
          return false;
        if (!present) return true;
      }
    }
    answer = true;
    return true;
  }

  // An edge for each observed intersection between state groups. A cycle
  // prevents both columns attaining their own distinct-state floor.
  unsigned parents[]{0, 1, 2, 3, 4, 5, 6, 7};
  const auto root = [&](unsigned i) noexcept {
    while (parents[i] != i) i = parents[i];
    return i;
  };
  for (unsigned i = 0; i < a.count; ++i) {
    for (unsigned j = 0; j < b.count; ++j) {
      bool present{};
      if (!intersect(a.states + i * words, b.states + j * words, words, meter, present))
        return false;
      if (!present) continue;
      const auto x = root(i), y = root(4 + j);
      if (x == y) {
        answer = true;
        return true;
      }
      parents[x] = y;
    }
  }
  return true;
}
}  // namespace topology_bound_detail

namespace {
using topology_bound_detail::partition;

constexpr bool singleton(unsigned mask) noexcept { return mask && !(mask & (mask - 1)); }

struct states_at_site {
  uint64_t counts[4]{};
  unsigned occupied{};
  uint64_t smallest{};
};

bool measure_column(const topology_bound_column& site, uint64_t leaves, uint64_t coordinate,
                    topology_bound_meter& meter, states_at_site& states,
                    uint64_t& ambiguous, error& err) noexcept {
  if (!meter.take()) return false;
  const unsigned ref = site.reference_mask;
  if (ref > 8 || !singleton(ref) || site.size > leaves || (site.size && !site.deviations))
    return fail(err, errc::invalid_graph, coordinate, "invalid fixed-UA observation column");
  // Absent leaves match the reference, as does the additional synthetic UA.
  states.counts[__builtin_ctz(ref)] = leaves - site.size + 1;
  states.occupied = ref;
  uint64_t previous{};
  for (size_t at = 0; at < site.size; ++at) {
    if (!meter.take()) return false;
    const auto& dev = site.deviations[at];
    if (dev.leaf >= leaves || (at && dev.leaf <= previous) || !dev.mask || dev.mask > 15 ||
        dev.mask == ref)
      return fail(err, errc::invalid_graph, coordinate, "invalid sparse named leaf observation");
    previous = dev.leaf;
    if (singleton(dev.mask)) {
      states.occupied |= dev.mask;
      ++states.counts[__builtin_ctz(unsigned(dev.mask))];
    } else if (!checked_add(ambiguous, 1, ambiguous)) {
      return fail(err, errc::overflow, coordinate, "ambiguous observation count overflows");
    }
  }
  states.smallest = __UINT64_MAX__;
  for (auto count : states.counts)
    if (count && count < states.smallest) states.smallest = count;
  return true;
}

bool census(topology_bound_input input, topology_bound_meter& meter,
            topology_bound_report& report, error& err, const uint8_t* included = nullptr) noexcept {
  if (!input.leaves || input.leaves == __UINT64_MAX__ || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, 0, "topology bound requires a named observation basis");
  uint64_t active{}, base{}, ambiguous{};
  for (size_t i = 0; i < input.sites; ++i) {
    if (included && !included[i]) {
      if (!meter.take()) return false;
      continue;
    }
    states_at_site states{};
    if (!measure_column(input.columns[i], input.leaves, i + 1, meter, states, ambiguous, err))
      return false;
    const auto occupied = uint64_t(__builtin_popcount(states.occupied));
    active += occupied > 1;
    if (!checked_add(base, occupied - 1, base))
      return fail(err, errc::overflow, i + 1, "distinct-state lower bound overflows");
  }
  report.active_sites = active;
  report.ambiguous_cells = ambiguous;
  report.distinct_floor = report.lower_bound = base;
  report.lower_available = true;
  report.state_words = input.leaves / 64 + 1;  // Includes the UA at rank leaves.
  uint64_t groups{}, cells{};
  if (!checked_add(base, active, groups) || !checked_mul(groups, report.state_words, cells) ||
      !checked_mul(cells, sizeof(uint64_t), report.state_set_bytes))
    report.state_set_bytes = __UINT64_MAX__;
  return true;
}

bool prepare_partitions(topology_bound_input input, buffer<uint64_t>& masks,
                        buffer<partition>& active, topology_bound_meter& meter,
                        const topology_bound_report& report, error& err,
                        const uint8_t* included = nullptr) noexcept {
  if (report.state_set_bytes > __SIZE_MAX__ || report.state_set_bytes == __UINT64_MAX__)
    return fail(err, errc::resource_limit, 0, "state-bitset payload exceeds the address space");
  const auto cells = size_t(report.state_set_bytes / sizeof(uint64_t));
  const auto words = size_t(report.state_words);
  if (!meter.take(cells) || !masks.resize(cells, err) ||
      !meter.take(report.active_sites) || !active.resize(size_t(report.active_sites), err))
    return false;
  size_t offset{}, count{};
  uint64_t ignored_ambiguous{};
  for (size_t i = 0; i < input.sites; ++i) {
    if (included && !included[i]) {
      if (!meter.take()) return false;
      continue;
    }
    const auto& site = input.columns[i];
    states_at_site states{};
    if (!measure_column(site, input.leaves, i + 1, meter, states, ignored_ambiguous, err))
      return false;
    const auto width = uint8_t(__builtin_popcount(states.occupied));
    if (width <= 1) continue;
    uint64_t* const first = masks.data() + offset;
    active[count++] = {i + 1, first, states.smallest, width};
    offset += size_t(width) * words;
    uint64_t* rows[4]{};
    auto* row = first;
    for (unsigned state = 0; state < 4; ++state) {
      if (!states.counts[state]) continue;
      rows[state] = row;
      row += words;
    }
    auto* const reference = rows[__builtin_ctz(unsigned(site.reference_mask))];
    if (!meter.take(words)) return false;
    for (size_t word = 0; word < words; ++word) reference[word] = __UINT64_MAX__;
    reference[words - 1] = __UINT64_MAX__ >> (63 - unsigned(input.leaves % 64));
    for (size_t at = 0; at < site.size; ++at) {
      if (!meter.take()) return false;
      const auto& dev = site.deviations[at];
      const auto word = size_t(dev.leaf / 64);
      const auto bit = uint64_t{1} << (dev.leaf % 64);
      reference[word] &= ~bit;
      if (singleton(dev.mask)) rows[__builtin_ctz(unsigned(dev.mask))][word] |= bit;
    }
  }
  return true;
}

struct scarce_order {
  const partition* active;
  topology_bound_meter& meter;
};

bool by_scarcity(void* opaque, uint64_t left, uint64_t right, int& cmp) noexcept {
  auto& order = *static_cast<scarce_order*>(opaque);
  if (!order.meter.take()) return false;
  const auto a = order.active[left].smallest_state, b = order.active[right].smallest_state;
  if (a != b) cmp = a < b ? -1 : 1;
  else cmp = left < right ? -1 : int(left != right);
  return true;
}

bool before_swap(void* opaque, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(opaque)->take();
}

enum class pair_order : uint8_t { forward, backward, scarce };

bool greedy_pairs(const buffer<partition>& active, size_t words, const buffer<uint64_t>& rare,
                  pair_order order, bool binary_only, buffer<uint8_t>& used,
                  buffer<topology_bound_pair>& result, topology_bound_meter& meter,
                  topology_bound_report& report, error& err) noexcept {
  const auto count = active.size();
  if (!meter.take(count)) return false;
  for (auto& bit : used) bit = 0;
  const auto ordered = [&](size_t i) noexcept {
    switch (order) {
      case pair_order::forward: return i;
      case pair_order::backward: return count - i - 1;
      case pair_order::scarce: return size_t(rare[i]);
    }
    return i;
  };
  for (size_t i = 0; i < count; ++i) {
    if (!meter.take()) return false;
    const auto left = ordered(i);
    if (used[left] || (binary_only && active[left].count != 2)) continue;
    for (size_t j = i + 1; j < count; ++j) {
      if (!meter.take()) return false;
      const auto right = ordered(j);
      if (used[right] || (binary_only && active[right].count != 2)) continue;
      bool conflicts{};
      if (!topology_bound_detail::incompatible(active[left], active[right], words, meter, conflicts))
        return false;
      ++report.pair_tests;
      if (!conflicts) continue;
      const auto copied = result.size() == result.capacity() ? result.size() : 0;
      if (!meter.take(copied + 1) || !result.push({active[left].site, active[right].site}, err))
        return false;
      used[left] = used[right] = 1;
      if (report.upper_available && result.size() >= report.upper_bound - report.distinct_floor)
        return true;
      break;
    }
  }
  return true;
}

void preserve_pairs(buffer<topology_bound_pair>& result, topology_bound_certificate& proof) noexcept {
  if (result.size() <= proof.pairs.size()) return;
  auto earlier = static_cast<buffer<topology_bound_pair>&&>(proof.pairs);
  proof.pairs = static_cast<buffer<topology_bound_pair>&&>(result);
  result = static_cast<buffer<topology_bound_pair>&&>(earlier);
}

bool find_pairs(const buffer<partition>& active, size_t words, memory_budget& memory,
                topology_bound_meter& meter, topology_bound_certificate& proof,
                topology_bound_report& report, error& err) noexcept {
  if (active.size() < 2) {
    report.pairs_complete = true;
    return true;
  }
  buffer<uint8_t> used{memory, true};
  buffer<uint64_t> rare{memory, true};
  buffer<topology_bound_pair> result{memory};
  if (!meter.take(active.size()) || !used.resize(active.size(), err)) return false;
  constexpr bool modes[]{true, false};
  constexpr pair_order orders[]{pair_order::forward, pair_order::backward, pair_order::scarce};
  for (bool binary_only : modes) {
    for (auto order : orders) {
      if (order == pair_order::scarce && rare.empty()) {
        if (!meter.take(active.size()) || !rare.resize(active.size(), err)) return false;
        for (size_t i = 0; i < active.size(); ++i) rare[i] = i;
        scarce_order context{active.data(), meter};
        if (!ogi::controlled_fallible_sort_u64(rare.data(), rare.size(), by_scarcity, &context,
                                               {&meter, before_swap, nullptr}))
          return false;
      }
      result.clear();
      const bool complete = greedy_pairs(active, words, rare, order, binary_only, used, result,
                                         meter, report, err);
      preserve_pairs(result, proof);
      report.pair_count = proof.pairs.size();
      if (!checked_add(report.distinct_floor, report.pair_count, report.lower_bound))
        return fail(err, errc::overflow, 0, "incompatible pair lower bound overflows");
      if (!complete) return false;
      if (report.upper_available && report.lower_bound >= report.upper_bound) return true;
    }
  }
  report.pairs_complete = true;
  return true;
}
}  // namespace

bool topology_certify_detail::prepare_conflict_partitions(topology_bound_input input,
    const uint8_t* included, buffer<partition>& active, buffer<uint64_t>& masks,
    topology_bound_report& report, topology_bound_meter& meter, error& err) noexcept {
  if (!census(input, meter, report, err, included)) return false;
  if (report.ambiguous_cells)
    return fail(err, errc::unsupported, 0, "conflict certification requires concrete observations");
  return prepare_partitions(input, masks, active, meter, report, err, included);
}

bool prove_topology_bound(topology_bound_input input, memory_budget& memory, topology_bound_meter& meter,
                         topology_bound_certificate& proof, topology_bound_report& report,
                         error& err) noexcept {
  const auto seed = report;
  report = {};
  report.upper_available = seed.upper_available;
  report.upper_bound = seed.upper_bound;
  report.actual_ua = seed.actual_ua;
  report.identity_available = seed.identity_available;
  report.observations_sha256 = seed.observations_sha256;
  report.reference_sha256 = seed.reference_sha256;
  report.sites = input.sites;
  report.leaves = input.leaves;
  report.work_limit = meter.limit;
  report.bytes_limit = memory.limit();
  proof.pairs.clear();
  proof.groups.clear();
  err = {};

  const auto reached_target = [&]() noexcept {
    return report.upper_available && report.lower_available && report.lower_bound >= report.upper_bound;
  };
  const auto run = [&]() noexcept {
    report.phase = topology_bound_phase::floor;
    if (meter.used > meter.limit ||
        (report.upper_available && report.actual_ua > report.upper_bound))
      return fail(err, errc::invalid_graph, 0, "invalid topology-bound budget or checked witness");
    if (!meter.take(0) || !census(input, meter, report, err)) return false;
    if (reached_target()) return true;

    report.phase = topology_bound_phase::pairs;
    buffer<partition> active{memory, true};
    buffer<uint64_t> masks{memory, true};
    if ((report.active_sites && !prepare_partitions(input, masks, active, meter, report, err)) ||
        !find_pairs(active, size_t(report.state_words), memory, meter, proof, report, err))
      return false;
    if (reached_target() || report.ambiguous_cells) return true;
    return topology_bound_detail::cover(active.data(), active.size(), size_t(report.state_words),
                                        memory, meter, proof, report, err);
  };
  bool completed = run();
  if (report.lower_available) {
    const auto extra = report.cover_floor > report.pair_count ? report.cover_floor : report.pair_count;
    if (!checked_add(report.distinct_floor, extra, report.lower_bound))
      completed = fail(err, errc::overflow, 0, "topology lower bound overflows");
    if (report.upper_available && report.lower_bound > report.upper_bound)
      completed = fail(err, errc::invalid_graph, report.lower_bound,
                       "topology lower bound exceeds the verified witness");
  }
  report.work = meter.used;
  report.peak_bytes = memory.peak();
  if (!completed && err.code == errc::resource_limit) {
    if (meter.stop == topology_bound_stop::none) meter.stop = topology_bound_stop::memory_limit;
    err = {};
  }
  report.stop = meter.stop;
  if (!completed && err.code != errc::none) {
    report.lower_available = report.upper_available = false;
    proof.pairs.clear();
    proof.groups.clear();
    return false;
  }
  if (reached_target()) {
    report.globally_optimal = true;
    report.stop = meter.stop = topology_bound_stop::optimum;
    report.phase = topology_bound_phase::complete;
  } else if (completed) {
    report.phase = topology_bound_phase::complete;
  }
  if (!completed && report.stop == topology_bound_stop::none) {
    report.lower_available = report.upper_available = false;
    proof.pairs.clear();
    proof.groups.clear();
    return fail(err, errc::invalid_graph, 0, "topology-bound phase stopped without a classified reason");
  }
  return true;
}
}  // namespace matsen
