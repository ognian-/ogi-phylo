#include "topology_certify_wedge.hpp"
#include "topology_certify_growth.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t buckets = 32;

uint64_t mix(uint64_t x) noexcept {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct triple {
  uint64_t site[3]{};
};

void order(uint64_t& a, uint64_t& b) noexcept {
  if (a > b) {
    auto t = a;
    a = b;
    b = t;
  }
}

struct bid {
  triple key{};
  uint64_t debit{};
  double margin{};
};

struct hub {
  uint64_t cheapest{};
  size_t adjacent[buckets]{};
  bid best{};
};

struct catalogue {
  buffer<triple> keys;
  topology_bound_meter& work;
  // Empty slots have first site zero. Compare exact original coordinates,
  // since paying one copy need not cover any other in a fractional packing.
  bool lookup(const triple& t, bool insert, bool& found) noexcept {
    size_t i = mix(mix(t.site[0]) ^ mix(t.site[1]) ^ mix(t.site[2])) % keys.size();
    while (keys[i].site[0]) {
      if (!work.take()) return false;
      const auto& s = keys[i].site;
      if (s[0] == t.site[0] && s[1] == t.site[1] && s[2] == t.site[2]) {
        found = true;
        return true;
      }
      if (++i == keys.size()) i = 0;
    }
    found = false;
    if (insert) keys[i] = t;
    return true;
  }
};

// Merge the three sparse lists. Unlisted tips have the reference word,
// already present at the UA. Four states fit in two bits per coordinate.
bool score(topology_bound_input input, const double* prices, triple key, bid& best,
           topology_bound_meter& work) noexcept {
  size_t pos[3]{};
  unsigned masks[3]{};
  const topology_bound_column* c[3]{};
  double cost{};
  unsigned reference{};
  for (unsigned j = 0; j < 3; ++j) {
    const auto i = key.site[j] - 1;
    c[j] = input.columns + i;
    if (!work.take(c[j]->size)) return false;
    masks[j] = c[j]->reference_mask;
    reference |= unsigned(__builtin_ctz(masks[j])) << (2 * j);
    if (prices[i] > 0) cost += prices[i];
  }
  uint64_t words = uint64_t{1} << reference;
  for (;;) {
    auto tip = input.leaves;
    for (unsigned j = 0; j < 3; ++j)
      if (pos[j] < c[j]->size && c[j]->deviations[pos[j]].leaf < tip)
        tip = c[j]->deviations[pos[j]].leaf;
    if (tip == input.leaves) break;
    unsigned word{};
    for (unsigned j = 0; j < 3; ++j) {
      unsigned allele = c[j]->reference_mask;
      if (pos[j] < c[j]->size && c[j]->deviations[pos[j]].leaf == tip) {
        const auto [ignored, value] = c[j]->deviations[pos[j]++];
        allele = value;
        masks[j] |= allele;
      }
      word |= unsigned(__builtin_ctz(allele)) << (2 * j);
    }
    words |= uint64_t{1} << word;
  }
  int debit = __builtin_popcountll(words) - 1;
  for (const auto mask : masks) debit -= __builtin_popcount(mask) - 1;
  if (debit > 0 && debit - cost > best.margin + 1e-8)
    best = {key, uint64_t(debit), debit - cost};
  return true;
}
} // namespace

bool discover_wedges(topology_bound_input input, const double* prices, size_t columns,
                     const wide_recipe& rows, const topology_weighted_bank& weights, uint64_t pass,
                     uint64_t checks, uint64_t limit, memory_budget& memory, topology_bound_meter& work,
                     wide_recipe& out, wedge_report& report, error& err) noexcept {
  report = {};
  if (!checks || !limit) return true;
  if (!prices || columns < input.sites || &rows == &out)
    return fail(err, errc::malformed, columns, "invalid wedge inputs");
  buffer<size_t> classes{memory, true};
  if (!canonical_projection_classes(input, memory, work, classes, err) ||
      !work.take(classes.size())) return false;
  size_t count{};
  for (const auto id : classes)
    if (id > count) count = id;
  if (count < 3) return true;
  buffer<hub> hubs{memory, true};
  if (!work.take(count + 1) || !hubs.resize(count + 1, err) || !work.take(classes.size()))
    return false;
  for (size_t j = 0; j < classes.size(); ++j) {
    if (!__builtin_isfinite(prices[j]))
      return fail(err, errc::malformed, j, "invalid wedge price");
    if (!classes[j]) continue;
    auto& site = hubs[classes[j]].cheapest;
    if (!site || prices[j] < prices[site - 1]) site = j + 1;
  }
  catalogue bank{buffer<triple>{memory, true}, work};
  // At most one original triple per primitive and one insertion per hub.
  if (rows.primitives.size() >= SIZE_MAX / 2 - count)
    return fail(err, errc::overflow, 0, "wedge index overflow");
  const auto capacity = 2 * (rows.primitives.size() + count) + 1;
  if (!work.take(capacity) || !bank.keys.resize(capacity, err)) return false;
  for (const auto& p : rows.primitives) {
    if (!work.take()) return false;
    uint64_t sites[topology_projected_block::capacity]{};
    size_t n{};
    if (p.kind == hybrid_kind::weight) {
      uint64_t debit{};
      if (!projection_anchor(weights, p.index, sites, n, debit, work, err)) return false;
    } else if (is_projection(p.kind) || p.kind == hybrid_kind::shape) {
      const auto skip = p.kind == hybrid_kind::shape ? p.index : 0;
      if (p.first > rows.labels.size() || p.count > rows.labels.size() - p.first || skip > p.count)
        return fail(err, errc::malformed, p.first, "invalid wedge support");
      n = p.count - skip;
      if (n > topology_projected_block::capacity) continue;
      if (!work.take(n)) return false;
      for (size_t j = 0; j < n; ++j) sites[j] = rows.labels[p.first + skip + j].block;
    } else continue;
    if (n < 2) continue;
    if (!work.take(n * n)) return false;
    for (size_t j = 0; j < n; ++j)
      if (!sites[j] || sites[j] > input.sites || (j && sites[j] <= sites[j - 1]))
        return fail(err, errc::malformed, sites[j], "invalid wedge site");
    if (n == 3 && p.kind != hybrid_kind::shape) {
      bool duplicate{};
      if (!bank.lookup({{sites[0], sites[1], sites[2]}}, true, duplicate)) return false;
    }
    // One representative per rotating hash bucket, independent of bank
    // order and multiplicity. Neighbours may come from different rows.
    for (size_t j = 0; j < n; ++j) {
      const auto id = classes[sites[j] - 1];
      if (!id) continue;
      for (size_t k = 0; k < n; ++k) {
        const auto other = classes[sites[k] - 1];
        if (!other || id == other) continue;
        const auto salt = mix(pass + id);
        auto& winner = hubs[id].adjacent[mix(other ^ salt) % buckets];
        if (!winner || mix(other ^ salt) < mix(winner ^ salt)) winner = other;
      }
    }
  }

  const size_t start = mix(pass) % count;
  const auto per_hub = 1 + (checks - 1) / count;
  for (size_t round = 0; round < count && report.checked < checks; ++round) {
    if (!work.take(buckets)) return false;
    auto& h = hubs[1 + (start + round) % count];
    size_t n{};
    for (auto id : h.adjacent)
      if (id) h.adjacent[n++] = id;
    if (n < 2) continue;
    ++report.hubs;
    uint64_t used{};
    for (size_t j = 1; j < n && used < per_hub && report.checked < checks; ++j) {
      for (size_t k = 0; k < j && used < per_hub && report.checked < checks; ++k) {
        if (!work.take()) return false;
        triple t{{h.cheapest, hubs[h.adjacent[j]].cheapest, hubs[h.adjacent[k]].cheapest}};
        order(t.site[0], t.site[1]);
        order(t.site[1], t.site[2]);
        order(t.site[0], t.site[1]);
        bool duplicate{};
        if (!bank.lookup(t, false, duplicate)) return false;
        if (duplicate) continue;
        ++report.checked;
        ++used;
        if (!score(input, prices, t, h.best, work)) return false;
      }
    }
  }
  // At most one winner per hub. Avoid a sort when the output cap is low.
  while (report.offered < limit) {
    if (!work.take(count)) return false;
    size_t top{};
    for (size_t i = 1; i <= count; ++i)
      if (hubs[i].best.margin > hubs[top].best.margin) top = i;
    if (!top) break;
    const auto win = hubs[top].best;
    hubs[top].best = {};
    bool duplicate{};
    if (!bank.lookup(win.key, true, duplicate)) return false;
    if (duplicate) continue;
    const auto first = out.labels.size();
    for (const auto site : win.key.site)
      if ((out.labels.size() == out.labels.capacity() && !work.take(out.labels.size())) ||
          !out.labels.push({site, 1}, err)) return false;
    if ((out.primitives.size() == out.primitives.capacity() && !work.take(out.primitives.size())) ||
        !out.primitives.push({hybrid_kind::diversity, win.debit, first, 3}, err)) return false;
    ++report.offered;
  }
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
