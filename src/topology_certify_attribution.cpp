#include "topology_certify_attribution.hpp"
#include "topology_certify_active.hpp"
#include "topology_certify_block_count.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t families = size_t(attribution_generator::count);
constexpr size_t width = topology_block_sites_max;
static_assert(families <= 64);

struct support {
  size_t sites[width]{};
  size_t count{};
  uint64_t hash{}, debit{};
};

struct group {
  size_t sample{}, selected{}, prior{SIZE_MAX};
  uint64_t old{}, debit{}, tags{};
};

struct member {
  size_t group_id{};
  uint64_t tags{}, debit{};
};

// Each fitted branch consumes its copy of the active-set inverse. Preserve
// the production inverse even on allocation failure, timeout or bad advice.
bool clone(const hybrid_carry& source, hybrid_carry& dest, memory_budget& memory,
           topology_bound_meter& work, error& err) noexcept {
  if (!source.owner || source.active.empty()) return true;
  dest.owner = source.owner;
  dest.sites = source.sites;
  dest.columns = source.columns;
  dest.rows = source.rows;
  dest.primitives = source.primitives;
  dest.stride = source.stride;
  if (!work.take(source.active.size()) || !dest.active.reserve(source.active.size(), err)) return false;
  for (const auto& k : source.active)
    if (!dest.active.push(k, err)) return false;
  for (size_t j = 0; j < source.active.size(); j += hybrid_carry::page_rows) {
    const auto i = j / hybrid_carry::page_rows;
    const auto& from = source.inverse[i];
    auto& to = dest.inverse[i];
    to = buffer<double>{memory, true};
    const auto room = source.stride - j;
    const auto lines = room < hybrid_carry::page_rows ? room : hybrid_carry::page_rows;
    if (!work.take(2 * from.size()) || !to.reserve(lines * source.stride, err) ||
        !to.resize(from.size(), err)) return false;
    if (!from.empty()) __builtin_memcpy(to.data(), from.data(), from.size() * sizeof(double));
  }
  return true;
}

struct comparison {
  const hybrid_bank& bank;
  size_t n, old, cuts;
  const hybrid_repack& frozen;
  topology_weight_slate_view warm;
  const hybrid_carry& carry;
  const buffer<uint8_t>& keep;
  size_t pivots;
  uint64_t cap;
  attribution_report& out;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<uint8_t> base{memory, true};
  buffer<member> members{memory, true};
  buffer<group> groups{memory, true};
  buffer<size_t> table{memory, true};

  bool previous(size_t i) const noexcept {
    return i < old || (i >= n && i - n < cuts);
  }

  bool prepare(const attribution_range* ranges, size_t count) noexcept {
    if (!bank.sites || bank.sites > bank.columns || n > bank.rows.size() || old > n ||
        cuts > bank.rows.size() - n || !old || frozen.dual.size() != bank.columns ||
        (keep.size() && keep.size() != old + cuts) || !pivots || !cap || (count && !ranges) ||
        (warm.size && !warm.data) || warm.size > old + cuts || n - old > (SIZE_MAX - 1) / 2)
      return fail(err, errc::malformed, n, "invalid projection attribution inputs");
    if (!work.take(bank.rows.size()) || !base.resize(bank.rows.size(), err) ||
        !work.take(old + cuts) || !work.take(warm.size)) return false;
    for (size_t j = 0; j < old + cuts; ++j) {
      if (!keep.empty() && keep[j] > 1)
        return fail(err, errc::malformed, j, "invalid original active mask");
      base[j < old ? j : j + n - old] = keep.empty() || keep[j];
    }
    for (size_t j = 0; j < warm.size; ++j) {
      const auto i = warm.data[j].row;
      if (!previous(i)) return fail(err, errc::malformed, i, "attribution warm row is not original");
      base[i] = 1;
    }
    if (carry.owner && !carry.active.empty()) {
      if (carry.owner != &bank || carry.rows != old + cuts || carry.primitives != old ||
          carry.columns != bank.columns || carry.sites != bank.sites ||
          carry.active.size() > carry.stride || carry.stride > hybrid_carry::max_active)
        return fail(err, errc::malformed, old, "unrelated attribution basis");
      if (!work.take(carry.active.size())) return false;
      for (const auto& k : carry.active)
        if (k.row < carry.rows) base[k.row < old ? k.row : k.row + n - old] = 1;
    }
    if (!work.take(n - old) || !members.resize(n - old, err)) return false;
    for (size_t k = 0; k < count; ++k) {
      if (!work.take()) return false;
      const auto r = ranges[k];
      const auto f = size_t(r.family);
      if (f >= families || r.first < old || r.end < r.first || r.end > n)
        return fail(err, errc::malformed, k, "invalid attribution range");
      const auto tag = uint64_t{1} << f;
      out.families |= tag;
      if (!work.take(r.end - r.first)) return false;
      for (auto i = r.first; i < r.end; ++i) {
        auto& m = members[i - old];
        if (!(m.tags & tag)) ++out.family[f].offered;
        m.tags |= tag;
      }
    }
    return true;
  }

  // An old positive scalar multiple can dominate a new unit inequality
  // too. Every old active inequality still enters every fit.
  bool read(size_t i, support& s) noexcept {
    const auto& r = bank.rows[i];
    const bool earlier = previous(i);
    if (!r.count || r.count > width || !r.rhs || !r.divisor || (!earlier && r.divisor != 1))
      return true;
    if (r.first > bank.coefficients.size() || r.count > bank.coefficients.size() - r.first)
      return fail(err, errc::malformed, i, "attribution coefficient extent");
    if (!work.take(2 * r.count)) return false;
    const auto scale = earlier ? bank.coefficients[r.first].value : 1;
    if (scale <= 0) return true;
    for (size_t j = 0; j < r.count; ++j) {
      const auto c = bank.coefficients[r.first + j];
      if (c.value != scale || c.column >= bank.sites) return true;
      auto k = j;
      while (k && s.sites[k - 1] > c.column) {
        if (!work.take()) return false;
        s.sites[k] = s.sites[k - 1];
        --k;
      }
      if (k && s.sites[k - 1] == c.column) return true;
      s.sites[k] = c.column;
    }
    s.count = r.count;
    // Incoming debits are integers. d > rhs/scale iff d > floor(rhs/scale).
    s.debit = r.rhs / uint64_t(scale);
    s.hash = r.count;
    for (size_t j = 0; j < r.count; ++j)
      s.hash = (s.hash ^ s.sites[j]) * 1099511628211ULL;
    return true;
  }

  bool index(size_t i, bool earlier) noexcept {
    support a{};
    if (!read(i, a)) return false;
    if (!a.count)
      return earlier || fail(err, errc::malformed, i, "tagged row is not a unit projection");
    auto slot = a.hash % table.size();
    while (table[slot]) {
      if (!work.take()) return false;
      const auto j = groups[table[slot] - 1].sample;
      if (bank.rows[j].count == a.count) {
        support b{};
        if (!read(j, b) || !work.take(a.count)) return false;
        if (!__builtin_memcmp(a.sites, b.sites, a.count * sizeof(size_t))) break;
      }
      if (++slot == table.size()) slot = 0;
    }
    if (!table[slot]) {
      if (earlier) return true;
      if (!groups.push({i}, err)) return false;
      table[slot] = groups.size();
    }
    const auto id = table[slot] - 1;
    auto& g = groups[id];
    if (earlier) {
      // Selecting the row to restore requires the full rational debit.
      // Two old rows can have the same floor and differ on an LP vertex.
      if (g.prior != SIZE_MAX) {
        if (!work.take()) return false;
        const auto& r = bank.rows[i];
        const auto& prior = bank.rows[g.prior];
        const auto lhs = __uint128_t(r.rhs) * uint64_t(bank.coefficients[prior.first].value);
        const auto rhs = __uint128_t(prior.rhs) * uint64_t(bank.coefficients[r.first].value);
        if (lhs < rhs || (lhs == rhs && base[i] <= base[g.prior])) return true;
      }
      g.prior = i;
      g.old = a.debit;
    } else {
      auto& m = members[i - old];
      m.group_id = id;
      m.debit = a.debit;
    }
    return true;
  }

  bool collect() noexcept {
    const auto size = 2 * members.size() + 1;
    if (!work.take(size) || !table.resize(size, err) || !groups.reserve(members.size(), err) ||
        !work.take(members.size())) return false;
    for (size_t j = 0; j < members.size(); ++j)
      if (members[j].tags && !index(old + j, false)) return false;
    if (groups.empty()) return true;
    for (size_t i = 0; i < old + cuts; ++i) {
      if (!work.take() || !index(i < old ? i : n + (i - old), true)) return false;
    }
    // Reactivate before any omission. Otherwise one arm could gain solely
    // by exposing an old projection that its control did not get to use.
    if (!work.take(groups.size())) return false;
    for (const auto& g : groups) {
      if (g.prior == SIZE_MAX || base[g.prior]) continue;
      base[g.prior] = 1;
      ++out.reactivated;
    }
    return true;
  }

  // Select afresh on every omission. Removing the unique strongest
  // generator can expose a weaker nomination from a different family.
  bool choose(uint64_t enabled, buffer<uint8_t>& mask, topology_bound_meter& local, error& reason) noexcept {
    if (!local.take(base.size()) || !mask.reserve(base.size(), reason)) return false;
    for (const auto bit : base)
      if (!mask.push(bit, reason)) return false;
    if (!local.take(groups.size() * 2) || !local.take(2 * members.size())) return false;
    for (auto& g : groups) {
      g.debit = g.old;
      g.tags = 0;
    }
    for (size_t j = 0; j < members.size(); ++j) {
      const auto m = members[j];
      if (!(m.tags & enabled)) continue;
      auto& g = groups[m.group_id];
      if (m.debit > g.debit) {
        g.tags = m.tags & enabled;
        g.debit = m.debit;
        g.selected = old + j;
      } else if (m.debit == g.debit && g.tags) {
        g.tags |= m.tags & enabled;
      }
    }
    // Preserve row ordering when an omitted generator has a co-author.
    // Use the first representative of the surviving mathematical row.
    for (size_t j = 0; j < members.size(); ++j) {
      const auto m = members[j];
      if (!m.tags) continue;
      auto& g = groups[m.group_id];
      if (g.tags && m.debit == g.debit && old + j < g.selected) g.selected = old + j;
    }
    for (const auto& g : groups)
      if (g.tags) mask[g.selected] = 1;
    return true;
  }

  bool credit(bool selected, const group& g) noexcept {
    const bool shared = (g.tags & (g.tags - 1)) != 0;
    bool violated{};
    if (!selected) {
      const auto& r = bank.rows[g.selected];
      if (!work.take(r.count)) return false;
      double gap = double(r.rhs);
      for (size_t j = 0; j < r.count; ++j) {
        const auto col = bank.coefficients[r.first + j].column;
        if (!__builtin_isfinite(frozen.dual[col]))
          return fail(err, errc::malformed, col, "nonfinite attribution price");
        gap -= frozen.dual[col];
      }
      violated = gap > 1.e-7;
      ++out.unique;
      out.shared += shared;
    }
    // Payment accounting is charged before publishing the local fit.
    if (!selected && !work.take(families)) return false;
    for (size_t k = 0; k < families; ++k) {
      if (!(g.tags & (uint64_t{1} << k))) continue;
      auto& f = out.family[k];
      if (selected) {
        ++(shared ? f.paid_shared : f.paid);
      } else {
        ++(shared ? f.shared : f.unique);
        f.violated += violated;
      }
    }
    return true;
  }

  bool run_arm(uint64_t enabled, attribution_fit& score, bool all) noexcept {
    topology_bound_meter local{cap};
    local.deadline_ns = work.deadline_ns;
    local.cancellation = work.cancellation;
    error reason{};
    buffer<uint8_t> mask{memory, true};
    hybrid_repack fit{memory};
    hybrid_carry seed{memory};
    bool ok = choose(enabled, mask, local, reason) && clone(carry, seed, memory, local, reason) &&
              repack_active(bank, memory, local, fit, reason, warm, pivots, true, nullptr,
                            &seed, n, true, mask);
    if (ok && fit.available)
      ok = local.take(fit.selected.size()) && (!all || local.take(fit.selected.size() * families));
    score.work = local.used;
    work.used += local.used;
    if (!work.take(0)) return false;
    if (!ok) {
      score.limited = true;
      if (local.stop == topology_bound_stop::work_limit || reason.code == errc::resource_limit) {
        out.complete = false;
        return true;
      }
      err = reason;
      return false;
    }
    score.pivots = fit.pivots;
    score.converged = fit.converged;
    score.limited = !fit.converged;
    score.restored = seed.restores != 0;
    score.available = fit.available;
    if (!fit.available) return true;
    score.numerator = fit.packing.numerator;
    score.denominator = fit.packing.denominator;
    score.lower = fit.packing.lower;
    for (const auto& k : fit.selected) {
      if (!k.weight.numerator || k.row < old || k.row >= n) continue;
      ++score.paid;
      if (all && !credit(true, groups[members[k.row - old].group_id])) return false;
    }
    if (all) out.paid = score.paid;
    return true;
  }

  bool run(const attribution_range* ranges, size_t count) noexcept {
    if (!prepare(ranges, count) || !collect()) return false;
    // Record violations even when the solve allowance is exhausted.
    {
      buffer<uint8_t> mask{memory, true};
      if (!choose(out.families, mask, work, err)) return false;
      for (const auto& g : groups)
        if (!work.take() || (g.tags && !credit(false, g))) return false;
    }
    const auto arms = size_t(2 + __builtin_popcountll(out.families));
    const auto remaining = (work.limit - work.used) / arms;
    if (cap > remaining) cap = remaining;
    out.complete = true;
    if (!run_arm(0, out.base, false) || !run_arm(out.families, out.all, true)) return false;
    for (size_t i = 0; i < families; ++i) {
      const auto bit = uint64_t{1} << i;
      if ((out.families & bit) && !run_arm(out.families ^ bit, out.family[i].without, false))
        return false;
    }
    return true;
  }
};

} // namespace

bool attribute_projections(const hybrid_bank& bank, size_t primitives, size_t old_primitives, size_t old_cuts,
                           const hybrid_repack& frozen, topology_weight_slate_view warm,
                           const hybrid_carry& carry, const buffer<uint8_t>& keep,
                           const attribution_range* ranges, size_t count, size_t pivots, uint64_t arm_work,
                           attribution_report& out, memory_budget& memory, topology_bound_meter& work,
                           error& err) noexcept {
  out = {};
  const auto start = work.used;
  comparison task{bank, primitives, old_primitives, old_cuts, frozen, warm, carry, keep,
                  pivots, arm_work, out, memory, work, err};
  const auto ok = task.run(ranges, count) && work.take(0);
  out.work = work.used - start;
  if (!ok) out.complete = false;
  return ok;
}

} // namespace matsen::larch3::topology_receipt_detail
