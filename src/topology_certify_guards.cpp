#include "topology_certify_guards.hpp"
#include "topology_certify_growth.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t max_guards = 256, max_states = 64;
constexpr double epsilon = 1e-8;

struct core_site {
  size_t site{};
  unsigned floor{};
  bool solo{};
};

// The open component contains the current vertex. Each closed component
// contributes its number of observed core words minus one. A component
// with no observations has contribution -1.
struct entry {
  unsigned mask{}, cuts{};
  int closed{};
  uint64_t selected[max_guards / 64]{};
};
struct node {
  size_t site{}, parent{}, size{};
};
struct search {
  topology_bound_input input;
  const double* prices;
  uint64_t pass, limit;
  memory_budget& memory;
  topology_bound_meter& work;
  wide_recipe& out;
  guard_report& report;
  error& err;
  buffer<size_t> owner{memory, true};
  buffer<node> nodes{memory, true};
  buffer<core_site> cores{memory, true};
  buffer<uint8_t> profile{memory, true};
  buffer<entry> dp{memory, true}, scratch{memory, true};

  double price(size_t s) const noexcept { return prices[s] > 0 ? prices[s] : 0; }

  template<class T>
  bool append(buffer<T>& dst, const T& value) noexcept {
    return (dst.size() != dst.capacity() || work.take(dst.size())) && dst.push(value, err);
  }

  bool emit(size_t* sites, size_t n, unsigned debit) noexcept {
    if (!work.take(n * n + n + 1)) return false;
    double cost{};
    for (size_t i = 0; i < n; ++i) {
      auto id = sites[i], j = i;
      cost += price(id);
      while (j && sites[j - 1] > id) {
        sites[j] = sites[j - 1];
        --j;
      }
      sites[j] = id;
    }
    if (cost + epsilon >= debit) return true;
    ++report.hits;
    const auto first = out.labels.size();
    for (size_t j = 0; j < n; ++j)
      if (!append(out.labels, {sites[j] + 1, 1})) return false;
    // Publish only after every label is present. If a buffer copy hits
    // the work limit, the caller can still keep the preceding rows.
    if (!append(out.primitives, {hybrid_kind::diversity, debit, first, n})) return false;
    ++report.offered;
    return true;
  }

  bool prepare() noexcept {
    buffer<size_t> classes{memory, true}, best{memory, true};
    buffer<uint64_t> binary{memory, true};
    if (!canonical_projection_classes(input, memory, work, classes, err) ||
        !work.take(input.sites) || !best.resize(input.sites, err)) return false;
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      if (!__builtin_isfinite(prices[s])) return fail(err, errc::malformed, s, "nonfinite guard price");
      if (!classes[s]) continue;
      auto& id = best[classes[s] - 1];
      if (!id || price(s) < price(id - 1)) id = s + 1;
    }
    if (!work.take(best.size())) return false;
    for (auto id : best) {
      if (!id) continue;
      const auto s = id - 1;
      const auto& col = input.columns[s];
      unsigned states = col.reference_mask;
      if (!work.take(col.size)) return false;
      for (size_t i = 0; i < col.size; ++i) states |= col.deviations[i].mask;
      const auto floor = unsigned(__builtin_popcount(states) - 1);
      if (col.size <= floor) continue;
      if (floor == 1) {
        if (input.leaves == col.size) continue;
        if (price(s) <= epsilon) {
          if (!append(binary, uint64_t(s))) return false;
          continue;
        }
      }
      if (!append(cores, {s, floor})) return false;
    }
    const auto compare = [](void* raw, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& s = *static_cast<search*>(raw);
      if (!s.work.take()) return false;
      const auto a = s.input.columns[i].size, b = s.input.columns[j].size;
      cmp = a != b ? (a > b ? -1 : 1) : i < j ? -1 : int(i != j);
      return true;
    };
    const auto charge = [](void* raw, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(raw)->take();
    };
    if (binary.size() > 1 && !ogi::controlled_fallible_sort_u64(binary.data(), binary.size(), compare,
                                                                this, {&work, charge})) return false;
    // Orient every split away from UA. In descending cardinality order,
    // a compatible new split lies wholly in one current open cell.
    if (!work.take(input.leaves) || !owner.resize(input.leaves, err) || !append(nodes, {})) return false;
    for (const auto s : binary) {
      if (report.offered == limit || report.guards == max_guards) {
        ++report.truncated;
        break;
      }
      const auto& c = input.columns[s];
      if (!work.take(c.size)) return false;
      const auto parent = owner[c.deviations[0].leaf];
      size_t other = parent;
      for (size_t j = 1; j < c.size && other == parent; ++j) other = owner[c.deviations[j].leaf];
      if (other != parent) {
        // The deeper owner separates two tips of this split. Its set is
        // at least as large, hence also has a tip outside it. UA supplies
        // the fourth cell, so these two sites already earn one unit.
        size_t pair[]{s, nodes[other > parent ? other : parent].site};
        if (!emit(pair, 2, 1)) return false;
        continue;
      }
      if (!work.take(c.size) || !append(nodes, {s, parent})) return false;
      for (size_t j = 0; j < c.size; ++j) owner[c.deviations[j].leaf] = nodes.size() - 1;
      ++report.guards;
    }
    return true;
  }

  static int close(const entry& x) noexcept { return x.closed + __builtin_popcount(x.mask) - 1; }
  static bool wins(int a, int b, unsigned ca, unsigned cb) noexcept {
    return a > b || (a == b && ca < cb);
  }

  bool merge(size_t child) noexcept {
    auto& p = nodes[nodes[child].parent];
    auto* a = dp.data() + nodes[child].parent * max_states;
    const auto* b = dp.data() + child * max_states;
    const auto count = nodes[child].size;
    if (!work.take(count)) return false;
    // Closing a child exposes no labels to its parent, so only its
    // best closed choice matters.
    size_t best{};
    for (size_t i = 1; i < count; ++i)
      if (wins(close(b[i]), close(b[best]), b[i].cuts, b[best].cuts)) best = i;
    size_t used{};
    for (size_t i = 0; i < p.size; ++i) {
      for (size_t j = 0; j <= count; ++j) {
        const bool cut = j == count;
        const auto& x = a[i];
        const auto& y = b[cut ? best : j];
        const auto mask = cut ? x.mask : x.mask | y.mask;
        const auto value = x.closed + (cut ? close(y) : y.closed);
        const auto cuts = x.cuts + y.cuts + unsigned(cut);
        if (!work.take(used + 1)) return false;
        ++report.states;
        size_t k{};
        while (k < used && scratch[k].mask != mask) ++k;
        if (k == max_states) {
          ++report.truncated;
          continue;
        }
        auto& dst = scratch[k];
        if (k < used && !wins(value, dst.closed, cuts, dst.cuts)) continue;
        if (k == used) ++used;
        dst.mask = mask;
        dst.closed = value;
        dst.cuts = cuts;
        for (size_t t = 0; t < max_guards / 64; ++t)
          dst.selected[t] = x.selected[t] | y.selected[t];
        if (cut) dst.selected[(child - 1) / 64] |= uint64_t{1} << ((child - 1) % 64);
      }
    }
    if (!work.take(used)) return false;
    __builtin_memcpy(a, scratch.data(), used * sizeof(entry));
    p.size = used;
    return true;
  }

  // Recover the selected components from the original observations.
  // Dropping a guard joins adjacent cells A and B, changing their total
  // contribution by 1 - |A intersect B|. Contract the least costly edge
  // at each step. This is a bounded heuristic for selecting the support.
  // Recount the exact tuple debit for the retained cells, including UA.
  bool narrow(const entry& x, size_t* sites, size_t count, unsigned floor, unsigned ref) noexcept {
    if (!work.take(4 * nodes.size()) || !work.take(owner.size())) return false;
    unsigned masks[max_guards + 1], cell[max_guards + 1];
    bool keep[max_guards + 1];
    masks[0] = 1U << ref;
    cell[0] = 0;
    for (size_t i = 1; i < nodes.size(); ++i) {
      masks[i] = 0;
      keep[i] = (x.selected[(i - 1) / 64] >> ((i - 1) % 64)) & 1;
    }
    for (size_t t = 0; t < owner.size(); ++t) masks[owner[t]] |= 1U << (ref ^ profile[t]);
    for (size_t i = nodes.size() - 1; i; --i)
      if (!keep[i]) masks[nodes[i].parent] |= masks[i];
    for (auto cuts = x.cuts; cuts + count > topology_projected_block::capacity; --cuts) {
      if (!work.take(nodes.size())) return false;
      unsigned least = 17;
      size_t drop{};
      // Parents always precede their children.
      for (size_t i = 1; i < nodes.size(); ++i) {
        const auto parent = cell[nodes[i].parent];
        cell[i] = keep[i] ? unsigned(i) : parent;
        if (!keep[i]) continue;
        const auto overlap = unsigned(__builtin_popcount(masks[i] & masks[parent]));
        if (overlap < least) {
          least = overlap;
          drop = i;
        }
      }
      masks[cell[nodes[drop].parent]] |= masks[drop];
      keep[drop] = false;
    }
    int debit = __builtin_popcount(masks[0]) - 1 - int(floor);
    for (size_t i = 1; i < nodes.size(); ++i) {
      if (!keep[i]) continue;
      debit += __builtin_popcount(masks[i]) - 1;
      sites[count++] = nodes[i].site;
    }
    return debit <= 0 || emit(sites, count, unsigned(debit));
  }

  bool price_core(size_t i, size_t j = SIZE_MAX) noexcept {
    const size_t count = j == SIZE_MAX ? 1 : 2;
    const size_t indices[]{i, j};
    size_t sites[topology_projected_block::capacity]{};
    unsigned floor{}, ref{};
    ++report.cores;
    if (!work.take(input.leaves)) return false;
    for (auto& code : profile) code = 0;
    for (size_t k = 0; k < count; ++k) {
      const auto& x = cores[indices[k]];
      const auto& c = input.columns[x.site];
      sites[k] = x.site;
      floor += x.floor;
      const auto reference = unsigned(__builtin_ctz(unsigned(c.reference_mask)));
      ref |= reference << (2 * k);
      if (!work.take(c.size)) return false;
      for (size_t t = 0; t < c.size; ++t) {
        const auto [tip, mask] = c.deviations[t];
        profile[tip] |= uint8_t((reference ^ unsigned(__builtin_ctz(unsigned(mask)))) << (2 * k));
      }
    }
    if (!work.take(nodes.size()) || !work.take(input.leaves)) return false;
    for (size_t v = 0; v < nodes.size(); ++v) {
      dp[v * max_states] = {};
      nodes[v].size = 1;
    }
    dp[0].mask = 1U << ref;
    for (size_t t = 0; t < owner.size(); ++t) dp[owner[t] * max_states].mask |= 1U << (ref ^ profile[t]);
    for (size_t t = nodes.size() - 1; t; --t)
      if (!merge(t)) return false;
    size_t best{};
    if (!work.take(nodes[0].size)) return false;
    for (size_t t = 1; t < nodes[0].size; ++t)
      if (wins(close(dp[t]), close(dp[best]), dp[t].cuts, dp[best].cuts)) best = t;
    const auto& x = dp[best];
    const auto debit = close(x) - int(floor);
    if (debit <= 0 || count + x.cuts < 2) return true;
    if (count + x.cuts > topology_projected_block::capacity) {
      ++report.truncated;
      return narrow(x, sites, count, floor, ref);
    }
    if (!work.take(x.cuts)) return false;
    size_t n = count;
    for (size_t k = 0; k < max_guards / 64; ++k)
      for (auto bits = x.selected[k]; bits; bits &= bits - 1)
        sites[n++] = nodes[1 + 64 * k + unsigned(__builtin_ctzll(bits))].site;
    return emit(sites, n, unsigned(debit));
  }

  bool run(const uint64_t* mutation_counts) noexcept {
    if (!limit) return true;
    if (!prepare()) return false;
    const auto n = cores.size();
    if (!n || !report.guards || report.offered >= limit) return true;
    if (!work.take(nodes.size() * max_states + max_states) || !dp.resize(nodes.size() * max_states, err) ||
        !scratch.resize(max_states, err) || !work.take(input.leaves) || !profile.resize(input.leaves, err))
      return false;
    const auto first = size_t(pass % n);
    for (size_t i = 0; i < n && report.offered < limit; ++i) {
      const auto site = (first + i) % n, before = report.offered;
      if (!price_core(site)) return false;
      cores[site].solo = report.offered != before;
    }
    // A violated inequality must touch a site where an incumbent's
    // charge exceeds the candidate's price, if the counts are accurate.
    // Probe every partner of the largest such gaps. Arbitrary hints
    // only change search order. price_core recomputes every candidate.
    constexpr size_t width = 8;
    size_t anchors[width]{}, used{};
    double gap[width]{};
    if (mutation_counts && n > 1 && report.offered < limit) {
      for (size_t t = 0; t < n; ++t) {
        if (!work.take(1 + used)) return false;
        const auto i = (first + t) % n;
        const auto& c = cores[i];
        const auto delta = double(mutation_counts[c.site]) - double(c.floor) - price(c.site);
        if (delta <= epsilon || (used == width && delta <= gap[width - 1])) continue;
        size_t k = used == width ? width - 1 : used++;
        while (k && delta > gap[k - 1]) {
          gap[k] = gap[k - 1];
          anchors[k] = anchors[k - 1];
          --k;
        }
        gap[k] = delta;
        anchors[k] = i;
      }
    }
    report.anchors = used;
    const auto anchored = [&](size_t i, size_t end) {
      for (size_t k = 0; k < end; ++k)
        if (anchors[k] == i) return true;
      return false;
    };
    const auto before = report.offered;
    // A profitable single can afford many redundant extensions. Give
    // pairs of unresolved cores first access to the bounded offer list.
    for (unsigned phase = 0; phase < 2; ++phase)
      for (size_t k = 0; k < used && report.offered < limit; ++k)
        for (size_t j = 0; j < n && report.offered < limit; ++j) {
          if (!work.take(k + 1)) return false;
          if (anchors[k] == j || anchored(j, k)) continue;
          if (unsigned(cores[anchors[k]].solo || cores[j].solo) != phase) continue;
          ++report.priority_pairs;
          if (!price_core(anchors[k], j)) return false;
        }
    if (report.offered > before) return true;
    // Cover rotated partners without repeating the entire quadratic sweep.
    const auto offset = n > 1 ? 1 + (pass * 5) % (n - 1) : 1;
    for (size_t d = 0; d < 4 && d < n / 2 && report.offered < limit; ++d) {
      const auto step = 1 + (offset - 1 + d) % (n / 2);
      for (size_t i = 0; i < n && report.offered < limit; ++i) {
        if (step * 2 == n && i >= n / 2) break;
        const auto j = (i + step) % n;
        if (used && !work.take(2 * used)) return false;
        if (!anchored(i, used) && !anchored(j, used) && !price_core(i, j)) return false;
      }
    }
    return true;
  }
};
} // namespace

bool discover_guards(topology_bound_input input, const double* prices, size_t columns, uint64_t pass,
                     uint64_t limit, memory_budget& memory, topology_bound_meter& work,
                     wide_recipe& batch, guard_report& report, error& err,
                     const uint64_t* mutation_counts, bool preserve_completed) noexcept {
  batch = wide_recipe{memory};
  report = {};
  if (!prices || columns < input.sites)
    return fail(err, errc::malformed, columns, "short guard price vector");
  wide_recipe result{memory};
  guard_report stats{};
  search s{input, prices, pass, limit, memory, work, result, stats, err};
  if (!s.run(mutation_counts) || !work.take(0)) {
    if (!preserve_completed || work.stop != topology_bound_stop::work_limit || !stats.offered) return false;
    const auto& last = result.primitives[stats.offered - 1];
    if (!result.labels.resize(last.first + last.count, err)) return false;
    ++stats.truncated;
  }
  batch = static_cast<wide_recipe&&>(result);
  report = stats;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
