#include "topology_bound_internal.hpp"
#include "topology_certify_conflict.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/fnv1a.hpp>
#include <ogi/magic/bit.hpp>

namespace matsen::topology_bound_detail {
namespace {

struct partition_key {
  uint64_t hash{};
  uint8_t order[4]{};
};

struct vertex {
  const partition* representative{};
  uint64_t weight{};
  uint64_t unused{};
};

struct key_order {
  const partition* sites;
  const partition_key* keys;
  size_t words;
  topology_bound_meter& work;

  bool compare(size_t a, size_t b, int& result) const noexcept {
    if (!work.take()) return false;
    const auto& left = keys[a];
    const auto& right = keys[b];
    const auto& x = sites[a];
    const auto& y = sites[b];
    if (left.hash != right.hash) {
      result = left.hash < right.hash ? -1 : 1;
      return true;
    }
    if (x.count != y.count) {
      result = x.count < y.count ? -1 : 1;
      return true;
    }
    for (unsigned state = 0; state < x.count; ++state) {
      const auto* p = x.states + size_t(left.order[state]) * words;
      const auto* q = y.states + size_t(right.order[state]) * words;
      for (size_t w = 0; w < words; ++w) {
        if (!work.take()) return false;
        if (p[w] != q[w]) {
          result = p[w] < q[w] ? -1 : 1;
          return true;
        }
      }
    }
    result = 0;
    return true;
  }
};

bool take_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

bool collect_vertices(const partition* sites, size_t count, size_t words, memory_budget& memory,
                      topology_bound_meter& work, buffer<vertex>& groups,
                      buffer<uint64_t>& order, error& err, uint64_t* site_group = nullptr) noexcept {
  buffer<partition_key> keys{memory, true};
  if (!work.take(count) || !keys.resize(count, err) || !order.resize(count, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    const auto& site = sites[i];
    if (site.count < 2 || site.count > 4 || !site.states)
      return fail(err, errc::invalid_graph, site.site, "invalid active topology partition");
    auto& key = keys[i];
    size_t first_word[4]{};
    unsigned first_bit[4]{};
    for (unsigned s = 0; s < site.count; ++s) {
      const auto* states = site.states + size_t(s) * words;
      size_t w = 0;
      for (; w < words; ++w) {
        if (!work.take()) return false;
        if (states[w]) break;
      }
      if (w == words) return fail(err, errc::invalid_graph, site.site, "empty topology partition state");
      first_word[s] = w;
      first_bit[s] = unsigned(ogi::magic::countr_zero(static_cast<unsigned long long>(states[w])));
      // Disjoint state sets have distinct first observations. Ordering on
      // those observations gives a key that ignores the state names.
      unsigned slot = s;
      while (slot) {
        const auto previous = key.order[slot - 1];
        if (first_word[previous] < w || (first_word[previous] == w && first_bit[previous] < first_bit[s])) break;
        key.order[slot--] = previous;
      }
      key.order[slot] = uint8_t(s);
    }
    auto hash = ogi::fnv1a_fold(ogi::fnv1a_init(), site.count);
    for (unsigned s = 0; s < site.count; ++s) {
      if (!work.take(words)) return false;
      const auto* states = site.states + size_t(key.order[s]) * words;
      for (size_t w = 0; w < words; ++w) hash = ogi::fnv1a_word_fold(hash, states[w]);
    }
    key.hash = hash;
    order[i] = i;
  }
  key_order keys_by_content{sites, keys.data(), words, work};
  const auto by_key = [](void* context, uint64_t a, uint64_t b, int& result) noexcept {
    const auto& ordered = *static_cast<const key_order*>(context);
    if (!ordered.compare(a, b, result)) return false;
    if (result == 0) {
      const auto left = ordered.sites[a].site;
      const auto right = ordered.sites[b].site;
      result = left < right ? -1 : left > right ? 1 : 0;
    }
    return true;
  };
  if (!ogi::controlled_fallible_sort_u64(order.data(), count, by_key, &keys_by_content, {&work, take_swap}))
    return false;
  for (size_t first = 0; first < count;) {
    const auto representative = order[first];
    size_t next = first + 1;
    for (; next < count; ++next) {
      int comparison{};
      if (!keys_by_content.compare(representative, order[next], comparison)) return false;
      if (comparison != 0) break;
    }
    const auto weight = uint64_t(next - first);
    if (!work.take() || !groups.push({sites + representative, weight, weight}, err)) return false;
    if (site_group) {
      if (!work.take(weight)) return false;
      for (size_t i = first; i < next; ++i) site_group[sites[order[i]].site - 1] = groups.size() - 1;
    }
    first = next;
  }
  return true;
}

bool priority_order(const buffer<vertex>& groups, buffer<uint64_t>& order,
                    topology_bound_meter& work, error& err) noexcept {
  if (!work.take(groups.size()) || !order.resize(groups.size(), err)) return false;
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  struct weight_order {
    const buffer<vertex>& groups;
    topology_bound_meter& work;
  } context{groups, work};
  const auto by_weight = [](void* raw, uint64_t a, uint64_t b, int& result) noexcept {
    const auto& sorted = *static_cast<const weight_order*>(raw);
    if (!sorted.work.take()) return false;
    const auto& left = sorted.groups[a];
    const auto& right = sorted.groups[b];
    if (left.weight != right.weight) result = left.weight > right.weight ? -1 : 1;
    else {
      const auto x = left.representative->site;
      const auto y = right.representative->site;
      result = x < y ? -1 : x > y ? 1 : 0;
    }
    return true;
  };
  return ogi::controlled_fallible_sort_u64(order.data(), order.size(), by_weight, &context, {&work, take_swap});
}

bool order_vertices(const buffer<vertex>& groups, buffer<uint64_t>& order, topology_bound_meter& work,
                    topology_bound_certificate& certificate, error& err) noexcept {
  if (!priority_order(groups, order, work, err)) return false;
  if (!work.take(order.size()) || !certificate.groups.resize(order.size(), err)) return false;
  for (size_t i = 0; i < order.size(); ++i) {
    const auto& group = groups[order[i]];
    certificate.groups[i] = {group.representative->site, group.weight};
  }
  return true;
}

uint64_t bit(size_t vertex_id) noexcept { return uint64_t{1} << (vertex_id % 64); }

bool reaches_witness(const topology_bound_report& report, uint64_t debit) noexcept {
  return report.upper_available && report.upper_bound >= report.distinct_floor &&
         debit >= report.upper_bound - report.distinct_floor;
}

struct choice {
  uint64_t vertex{};
  uint64_t prefix_upper{};
};

struct frame {
  uint64_t* available{};
  choice* choices{};
  size_t remaining{};
  uint64_t selected{}, ceiling{}, ancestors_upper{};

  uint64_t prefix_upper(size_t count) const noexcept {
    if (!count) return 0;
    const auto score = selected + choices[count - 1].prefix_upper;
    return score < ceiling ? score : ceiling;
  }
};

// Covering unresolved siblings with a cumulative upper bound keeps status
// sound even when the budget stops partway through coloring a new frame.
class clique_search {
  const topology_bound_group* groups_;
  const uint64_t* weights_;
  const uint64_t* active_;
  size_t count_;
  const uint64_t* conflicts_;
  size_t words_;
  uint64_t total_, best_{};
  memory_budget& memory_;
  topology_bound_meter& work_;
  topology_bound_report& report_;
  error& err_;
  buffer<frame> stack_;
  buffer<uint64_t> uncolored_, color_;
  bool started_{};

  uint64_t weight(size_t id) const noexcept { return weights_ ? weights_[id] : groups_[id].weight; }

  bool prepare(frame& next, const frame* parent, size_t chosen) noexcept {
    size_t count = 0;
    if (!work_.take(words_)) return false;
    for (size_t w = 0; w < words_; ++w) {
      const auto left = count_ - w * 64;
      auto candidates = active_ ? active_[w] : left < 64 ? (uint64_t{1} << left) - 1 : UINT64_MAX;
      if (parent) {
        candidates = parent->available[w] & ~conflicts_[chosen * words_ + w];
        if (w == chosen / 64) candidates &= ~bit(chosen);
      }
      uncolored_[w] = candidates;
      count += size_t(ogi::magic::popcount(static_cast<unsigned long long>(candidates)));
    }
    if (!count) return true;
    uint64_t bytes{}, order_bytes{};
    const auto row_bytes = words_ * sizeof(uint64_t);
    if (!checked_mul(count, sizeof(choice), order_bytes) || !checked_add(row_bytes, order_bytes, bytes) || bytes > SIZE_MAX)
      return fail(err_, errc::overflow, count, "topology cover branch extent overflows");
    if (!work_.take(words_)) return false;
    next.available = static_cast<uint64_t*>(memory_.allocate(size_t(bytes), err_, true));
    if (!next.available) return false;
    static_assert(alignof(choice) <= alignof(uint64_t));
    next.choices = reinterpret_cast<choice*>(reinterpret_cast<unsigned char*>(next.available) + row_bytes);
    for (size_t w = 0; w < words_; ++w) ::new (static_cast<void*>(next.available + w)) uint64_t(uncolored_[w]);

    uint64_t earlier_colors = 0;
    while (next.remaining < count) {
      if (!work_.take(words_)) return false;
      for (size_t w = 0; w < words_; ++w) color_[w] = uncolored_[w];
      uint64_t largest = 0;
      for (size_t w = 0; w < words_; ++w) {
        if (!work_.take()) return false;
        while (color_[w]) {
          // A color is an independent set in the compatibility graph.
          // A clique can use at most its largest weight.
          if (!work_.take(words_ - w)) return false;
          const auto offset = unsigned(ogi::magic::countr_zero(static_cast<unsigned long long>(color_[w])));
          const auto id = w * 64 + offset;
          const auto flag = bit(id);
          uncolored_[w] &= ~flag;
          color_[w] &= ~flag;
          const auto* neighbors = conflicts_ + id * words_;
          for (size_t j = w; j < words_; ++j) color_[j] &= neighbors[j];
          const auto value = weight(id);
          if (value > largest) largest = value;
          ::new (static_cast<void*>(next.choices + next.remaining++)) choice{id, earlier_colors + largest};
        }
      }
      earlier_colors += largest;
    }
    return true;
  }

  void pop() noexcept {
    memory_.deallocate(stack_[stack_.size() - 1].available);
    stack_.pop();
  }

 public:
  clique_search(const topology_bound_certificate& certificate, const uint64_t* conflicts, size_t words,
                uint64_t total, memory_budget& memory, topology_bound_meter& work,
                topology_bound_report& report, error& err) noexcept
      : clique_search{certificate.groups.data(), nullptr, nullptr, certificate.groups.size(), conflicts,
                      words, total, memory, work, report, err} {}

  clique_search(const topology_bound_group* groups, const uint64_t* weights, const uint64_t* active,
                size_t count, const uint64_t* conflicts, size_t words, uint64_t total,
                memory_budget& memory, topology_bound_meter& work, topology_bound_report& report,
                error& err) noexcept
      : groups_{groups}, weights_{weights}, active_{active}, count_{count}, conflicts_{conflicts},
        words_{words}, total_{total},
        memory_{memory}, work_{work}, report_{report}, err_{err},
        stack_{memory, true}, uncolored_{memory, true}, color_{memory, true} {}

  ~clique_search() { while (!stack_.empty()) pop(); }

  uint64_t upper() const noexcept {
    if (!started_) return total_;
    if (stack_.empty()) return best_;
    const auto& active = stack_[stack_.size() - 1];
    auto value = active.prefix_upper(active.remaining);
    if (active.ancestors_upper > value) value = active.ancestors_upper;
    return best_ > value ? best_ : value;
  }

  bool complete() const noexcept { return started_ && upper() == best_; }

  bool run() noexcept {
    if (!work_.take(uint64_t(words_) * 2) || !uncolored_.resize(words_, err_) ||
        !color_.resize(words_, err_) || !stack_.reserve(count_, err_)) return false;
    struct pending_frame {
      memory_budget& memory;
      frame value{};
      ~pending_frame() { memory.deallocate(value.available); }
    } root{memory_, {nullptr, nullptr, 0, 0, total_, 0}};
    if (!prepare(root.value, nullptr, 0) || !stack_.push(root.value, err_)) return false;
    root.value.available = nullptr;
    started_ = true;
    while (!stack_.empty()) {
      if (reaches_witness(report_, total_ - upper())) return true;
      auto& parent = stack_[stack_.size() - 1];
      const auto parent_upper = parent.prefix_upper(parent.remaining);
      if (parent_upper <= best_) {
        pop();
        continue;
      }
      if (!work_.take()) return false;
      ++report_.cover_branches;
      const auto chosen = size_t(parent.choices[parent.remaining - 1].vertex);
      const auto selected = parent.selected + weight(chosen);
      if (selected > best_) best_ = selected;
      if (parent_upper > best_) {
        auto ancestors_upper = parent.prefix_upper(parent.remaining - 1);
        if (parent.ancestors_upper > ancestors_upper) ancestors_upper = parent.ancestors_upper;
        pending_frame child{memory_, {nullptr, nullptr, 0, selected, parent_upper, ancestors_upper}};
        if (!prepare(child.value, &parent, chosen)) return false;
        if (child.value.prefix_upper(child.value.remaining) > best_) {
          if (!stack_.push(child.value, err_)) return false;
          child.value.available = nullptr;
        }
      }
      // The parent remains unchanged until its child is proved or installed.
      // stack_ reserved all possible depths, so a push cannot move parent.
      parent.available[chosen / 64] &= ~bit(chosen);
      --parent.remaining;
    }
    return true;
  }
};

uint64_t product_or_max(uint64_t a, uint64_t b) noexcept {
  uint64_t value{};
  return checked_mul(a, b, value) ? value : UINT64_MAX;
}

uint64_t sum_or_max(uint64_t a, uint64_t b) noexcept {
  uint64_t value{};
  return checked_add(a, b, value) ? value : UINT64_MAX;
}

uint64_t pairs_of(uint64_t count) noexcept {
  if (!count) return 0;
  if (count % 2) return product_or_max(count, (count - 1) / 2);
  return product_or_max(count / 2, count - 1);
}

} // namespace

bool cover(const partition* sites, size_t count, size_t words, memory_budget& memory, topology_bound_meter& work,
           topology_bound_certificate& certificate, topology_bound_report& report, error& err) noexcept {
  report.phase = topology_bound_phase::grouping;
  if (count && (!sites || !words || words > SIZE_MAX / 4))
    return fail(err, errc::invalid_graph, count, "invalid topology partition storage extent");
  buffer<vertex> groups{memory, true};
  buffer<uint64_t> order{memory, true};
  if (!collect_vertices(sites, count, words, memory, work, groups, order, err) ||
      !order_vertices(groups, order, work, certificate, err)) return false;
  report.grouping_complete = true;
  const auto size = groups.size();
  report.partition_count = size;
  report.conflict_pairs = pairs_of(size);
  report.cover_upper_available = true;
  report.compatible_weight_upper = count;
  if (size < 2) {
    report.conflicts_complete = report.cover_complete = true;
    return true;
  }

  report.phase = topology_bound_phase::conflicts;
  const auto graph_words = size / 64 + size_t(size % 64 != 0);
  const auto cells = product_or_max(size, graph_words);
  const auto row_bytes = uint64_t(graph_words) * sizeof(uint64_t);
  report.graph_bytes = product_or_max(size, row_bytes);
  const auto frame_bytes = product_or_max(size, sum_or_max(row_bytes, sizeof(frame) + 32));
  const auto choice_bytes = product_or_max(sum_or_max(report.conflict_pairs, size), sizeof(choice));
  const auto working_bytes = sum_or_max(sum_or_max(frame_bytes, choice_bytes), 2 * row_bytes + 64);
  report.cover_peak_estimate = sum_or_max(memory.current(), sum_or_max(report.graph_bytes, working_bytes));

  // Keep the conflict debit usable even if dense graph storage is refused.
  // An edge consumes some multiplicity at both endpoints. Any cover pays
  // each such debit, and its capacity is never charged twice.
  buffer<uint64_t> graph{memory, true};
  error graph_error{};
  const bool graph_fits_work = work.used <= work.limit && cells <= work.limit - work.used;
  if (graph_fits_work && cells <= SIZE_MAX / sizeof(uint64_t) && report.graph_bytes <= memory.limit() - memory.current()) {
    if (!work.take(cells)) return false;
    if (!graph.resize(size_t(cells), graph_error) && graph_error.code != errc::resource_limit) {
      err = graph_error;
      return false;
    }
  }
  const bool retained = !graph.empty();
  for (size_t i = 0; i < size; ++i) {
    auto& left = groups[order[i]];
    for (size_t j = i + 1; j < size; ++j) {
      if (!work.take()) return false;
      auto& right = groups[order[j]];
      bool conflict{};
      if (!incompatible(*left.representative, *right.representative, words, work, conflict)) return false;
      ++report.conflict_tests;
      if (!conflict) continue;
      ++report.conflict_edges;
      if (retained) {
        graph[i * graph_words + j / 64] |= bit(j);
        graph[j * graph_words + i / 64] |= bit(i);
      }
      const auto debit = left.unused < right.unused ? left.unused : right.unused;
      left.unused -= debit;
      right.unused -= debit;
      report.cover_floor += debit;
      report.compatible_weight_upper = count - report.cover_floor;
      if (reaches_witness(report, report.cover_floor)) {
        report.conflicts_complete = report.conflict_tests == report.conflict_pairs;
        return true;
      }
    }
  }
  report.conflicts_complete = true;
  if (!report.conflict_edges) {
    report.cover_complete = true;
    return true;
  }
  if (!retained) {
    if (!graph_fits_work) {
      work.stop = topology_bound_stop::work_limit;
      return false;
    }
    return fail(err, errc::resource_limit, size, "topology conflict graph exceeds owned memory");
  }

  report.phase = topology_bound_phase::cover;
  groups = buffer<vertex>{};
  order = buffer<uint64_t>{};
  clique_search solve{certificate, graph.data(), graph_words, count, memory, work, report, err};
  const bool finished = solve.run();
  const auto upper = solve.upper();
  if (upper < report.compatible_weight_upper) report.compatible_weight_upper = upper;
  report.cover_floor = count - report.compatible_weight_upper;
  report.cover_complete = solve.complete();
  return finished;
}

} // namespace matsen::topology_bound_detail

namespace matsen::topology_certify_detail {

namespace {

bool witnessed_debits(const conflict_basis& basis, const uint64_t* weights, uint64_t total,
                       uint64_t sufficient, memory_budget& memory, topology_bound_meter& work,
                       cover_result& result, error& err) noexcept {
  const auto count = basis.groups.size();
  buffer<uint64_t> remaining{memory, true};
  if (!work.take(count) || !remaining.resize(count, err)) return false;
  for (size_t i = 0; i < count; ++i) remaining[i] = weights[i];
  const auto words = basis.graph_words;
  for (size_t a = 0; a < count; ++a) {
    if (!work.take()) return false;
    const auto* row = basis.conflicts.data() + a * words;
    for (size_t w = a / 64; w < words && remaining[a]; ++w) {
      if (!work.take()) return false;
      auto edges = row[w];
      if (w == a / 64) edges &= ~(topology_bound_detail::bit(a) | (topology_bound_detail::bit(a) - 1));
      while (edges && remaining[a]) {
        if (!work.take()) return false;
        const auto b = w * 64 + size_t(__builtin_ctzll(edges));
        edges &= edges - 1;
        // Any cover pays one endpoint of each witnessed edge. A distinct
        // capacity debit at both endpoints keeps these charges additive.
        const auto amount = remaining[a] < remaining[b] ? remaining[a] : remaining[b];
        remaining[a] -= amount;
        remaining[b] -= amount;
        result.lower += amount;
        result.compatible_weight_upper = total - result.lower;
        if (sufficient && result.lower >= sufficient) return true;
      }
    }
  }
  return true;
}

} // namespace

bool group_conflict_partitions(const topology_bound_detail::partition* sites, size_t count,
                               conflict_basis& basis, memory_budget& memory,
                               topology_bound_meter& work, error& err) noexcept {
  buffer<topology_bound_detail::vertex> collected{memory, true};
  buffer<uint64_t> order{memory, true}, rank{memory, true};
  if (!topology_bound_detail::collect_vertices(sites, count, basis.state_words, memory, work,
                                               collected, order, err, basis.site_group.data()) ||
      !topology_bound_detail::priority_order(collected, order, work, err) ||
      !work.take(collected.size()) || !rank.resize(collected.size(), err) ||
      !basis.groups.resize(collected.size(), err) || !basis.capacities.resize(collected.size(), err))
    return false;
  for (size_t i = 0; i < order.size(); ++i) {
    const auto index = order[i];
    const auto& group = collected[index];
    rank[index] = i;
    basis.groups[i] = *group.representative;
    basis.capacities[i] = group.weight;
  }
  if (!work.take(basis.site_group.size())) return false;
  for (auto& index : basis.site_group) if (index != UINT64_MAX) index = rank[index];
  return true;
}

bool weighted_cover(const conflict_basis& basis, const uint64_t* weights, memory_budget& memory,
                     topology_bound_meter& work, cover_result& result, error& err,
                     uint64_t sufficient) noexcept {
  result = {};
  const auto count = basis.groups.size();
  if (!basis.groups_complete || (count && !weights))
    return fail(err, errc::invalid_graph, 0, "residual cover needs complete topology group weights");
  uint64_t total{};
  size_t positives{};
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if (weights[i] > basis.capacities[i] || !checked_add(total, weights[i], total))
      return fail(err, errc::invalid_graph, i, "invalid residual topology cover weight");
    positives += weights[i] != 0;
  }
  result.compatible_weight_upper = total;
  if (positives < 2 || !basis.conflict_edges) {
    result.complete = positives < 2 || basis.graph_complete;
    return true;
  }
  if (!witnessed_debits(basis, weights, total, sufficient, memory, work, result, err)) return false;
  if (sufficient && result.lower >= sufficient) return true;

  const auto words = basis.graph_words;
  buffer<uint64_t> active{memory, true};
  if (!work.take(words) || !active.resize(words, err) || !work.take(count)) return false;
  for (size_t i = 0; i < count; ++i)
    if (weights[i]) active[i / 64] |= topology_bound_detail::bit(i);
  topology_bound_report report{};
  report.upper_available = sufficient != 0;
  report.upper_bound = sufficient;
  topology_bound_detail::clique_search search{nullptr, weights, active.data(), count,
    basis.conflicts.data(), words, total, memory, work, report, err};
  const bool okay = search.run();
  if (search.upper() < result.compatible_weight_upper) result.compatible_weight_upper = search.upper();
  result.lower = total - result.compatible_weight_upper;
  result.branches = report.cover_branches;
  result.complete = search.complete() && basis.graph_complete;
  return okay;
}

} // namespace matsen::topology_certify_detail
