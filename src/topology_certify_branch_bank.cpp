#include "topology_certify_branch_bank.hpp"
#include "topology_certify_bank_pin.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {

// Advisory ordering only. Prefer violated rows, then binding rows which
// see a fractional coordinate. Use the strongest such term as the anchor.
struct bid {
  double gap{}, fraction{};
  size_t anchor{};
  unsigned tier{};
};

struct ranking {
  topology_bound_meter& work;
  buffer<bid> bids;
  static bool compare(void* raw, uint64_t i, uint64_t j, int& cmp) noexcept {
    auto& self = *static_cast<ranking*>(raw);
    if (!self.work.take()) return false;
    const auto& a = self.bids[i];
    const auto& b = self.bids[j];
    if (a.tier != b.tier) cmp = a.tier > b.tier ? -1 : 1;
    else if (a.gap != b.gap) cmp = a.gap > b.gap ? -1 : 1;
    else if (a.fraction != b.fraction) cmp = a.fraction > b.fraction ? -1 : 1;
    else cmp = i < j ? -1 : int(i != j);
    return true;
  }
  static bool swap(void* raw, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<ranking*>(raw)->work.take();
  }
};

struct subset {
  const hybrid_bank& full;
  const wide_recipe& recipe;
  size_t weights;
  const hybrid_carry* seed;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  size_t n{recipe.primitives.size()};
  // Zero for an omitted row. Positive marks become 1 + compact ordinal
  // on materialization. Refinement only sets additional positive marks.
  buffer<size_t> map{memory, true};

  bool compatible() const noexcept {
    if (!seed || seed->owner != &full || seed->sites != full.sites || seed->columns != full.columns ||
        seed->rows != full.rows.size() || seed->primitives != n || seed->active.empty() ||
        seed->active.size() > seed->stride || seed->stride > hybrid_carry::max_active ||
        seed->stride > full.columns) return false;
    for (const auto& k : seed->active)
      if (k.column >= full.columns || (k.row >= seed->rows && k.row - seed->rows >= full.columns))
        return false;
    constexpr auto page = hybrid_carry::page_rows;
    for (size_t j = 0; j < seed->active.size(); j += page) {
      const auto left = seed->active.size() - j;
      if (seed->inverse[j / page].size() != (left < page ? left : page) * seed->stride) return false;
    }
    return true;
  }

  bool prepare(const hybrid_repack& fit, size_t extra, uint64_t& neighbors) noexcept {
    const auto total = full.rows.size();
    if (!full.sites || full.sites > full.columns || n > total || recipe.cuts.size() != total - n ||
        total > SIZE_MAX - full.columns || recipe.selection.size() > total)
      return fail(err, errc::malformed, total, "invalid split subset dimensions");
    if (!work.take(total) || !map.resize(total, err) || !work.take(recipe.selection.size())) return false;
    for (const auto& p : recipe.selection) {
      if (p.row >= total || map[p.row] || !p.weight.numerator || !p.weight.denominator)
        return fail(err, errc::malformed, p.row, "invalid split subset selection");
      map[p.row] = 1;
    }
    if (seed && !work.take(2 * seed->active.size())) return false;
    if (!compatible()) seed = nullptr;
    if (seed)
      for (const auto& k : seed->active)
        if (k.row < total) map[k.row] = 1;

    // Interrupted discovery may have restored the checked packing without
    // restoring numerical prices. Use the mandatory support alone then.
    const bool retain_all = extra >= total;
    const bool price = !retain_all && extra && fit.dual.size() == full.columns;
    ranking order{work, buffer<bid>{memory, true}};
    buffer<uint64_t> ids{memory, true};
    if (price && (!work.take(total) || !order.bids.resize(total, err) || !ids.reserve(total, err)))
      return false;
    for (size_t i = 0; i < total; ++i) {
      const auto& r = full.rows[i];
      if (retain_all && !map[i]) {
        map[i] = 1;
        ++neighbors;
      }
      if (!r.divisor || r.first > full.coefficients.size() || r.count > full.coefficients.size() - r.first)
        return fail(err, errc::malformed, i, "invalid split subset coefficients");
      if (!work.take(r.count + 1)) return false;
      double gap = double(r.rhs), scale = 1, signal{};
      size_t anchor{};
      for (size_t j = 0; j < r.count; ++j) {
        const auto a = full.coefficients[r.first + j];
        if (a.column >= full.columns) return fail(err, errc::malformed, i, "invalid split subset column");
        if (!price || map[i]) continue;
        const double x = fit.dual[a.column], weight = __builtin_fabs(double(a.value));
        gap -= double(a.value) * x;
        if (scale < weight) scale = weight;
        const double part = x > 0 && x < 0x1p52 ? x - double(uint64_t(x)) : 0;
        const double strength = (part > .5 ? 1 - part : part) * weight;
        if (!j || strength > signal) {
          anchor = a.column;
          signal = strength;
        }
      }
      if (!price || map[i] || !r.count || !__builtin_isfinite(gap)) continue;
      gap /= scale;
      signal /= scale;
      if (gap < -1e-8 && gap + signal < -1e-8) continue;
      const auto tier = gap > 1e-8 ? 3u : gap >= -1e-8 ? 2u : 1u;
      order.bids[i] = {tier == 2 ? 0.0 : gap, signal, anchor, tier};
      if (!ids.push(i, err)) return false;
    }
    if (ids.empty()) return true;
    buffer<unsigned> seen{memory, true};
    if (!work.take(full.columns) || !seen.resize(full.columns, err) ||
        !ogi::controlled_fallible_sort_u64(ids.data(), ids.size(), ranking::compare, &order,
                                            {&order, ranking::swap})) return false;
    // Give each anchor one vote before any gets a second within its tier.
    size_t first{};
    while (first < ids.size() && neighbors < extra) {
      const auto tier = order.bids[ids[first]].tier;
      size_t end = first;
      for (; end < ids.size() && neighbors < extra; ++end) {
        if (!work.take()) return false;
        const auto i = ids[end];
        const auto& b = order.bids[i];
        if (b.tier != tier) break;
        if (seen[b.anchor] == tier) continue;
        seen[b.anchor] = tier;
        map[i] = 1;
        ++neighbors;
      }
      for (; first < end && neighbors < extra; ++first) {
        if (!work.take()) return false;
        const auto i = ids[first];
        if (map[i]) continue;
        map[i] = 1;
        ++neighbors;
      }
    }
    return true;
  }

  struct violation {
    size_t index{}, rows{}, terms{};
  };

  // Always test every omitted inequality, including signed occurrences.
  // Ranking is advisory and runs only on exact integer violations.
  bool separate(const buffer<uint32_t>& point, uint64_t& added, uint8_t* old_mask = nullptr,
                uint64_t* first_hit = nullptr, admission_policy mode = admission_policy::all,
                buffer<violation>* offers = nullptr) noexcept {
    if (point.size() != full.columns)
      return fail(err, errc::malformed, point.size(), "incomplete split subset point");
    if (!work.take(map.size())) return false;
    uint64_t tested{}, found{};
    for (size_t i = 0; i < map.size(); ++i) {
      if (map[i]) {
        if (old_mask) old_mask[i / 8] |= uint8_t(1u << (i % 8));
        continue;
      }
      ++tested;
      const auto r = full.rows[i];
      if (!work.take(r.count)) return false;
      __int128_t sum{};
      for (size_t j = 0; j < r.count; ++j) {
        const auto a = full.coefficients[r.first + j];
        if (__builtin_add_overflow(sum, __int128_t(a.value) * point[a.column], &sum))
          return fail(err, errc::overflow, i, "split subset evaluation overflow");
      }
      if (sum < r.rhs) {
        if (first_hit && !*first_hit) *first_hit = tested;
        if (mode == admission_policy::all || (mode == admission_policy::first && !found)) map[i] = 1;
        if (offers && !push(*offers, violation{i})) return false;
        ++found;
      }
    }
    added += found;
    return true;
  }

  // Use the same edges to count prerequisites and to build the actual
  // compact bank. A cut can reach a virtual projection via a primitive.
  template<class Mark>
  bool dependencies(size_t i, Mark mark) noexcept {
    if (i >= n) {
      const auto& c = recipe.cuts[i - n];
      if (c.divisor < 2 || !c.count || c.first > recipe.inputs.size() ||
          c.count > recipe.inputs.size() - c.first)
        return fail(err, errc::malformed, i, "invalid split subset cut");
      if (!work.take(c.count)) return false;
      for (size_t j = 0; j < c.count; ++j) {
        const auto term = recipe.inputs[c.first + j];
        if (term.row >= n || !term.multiplier || term.multiplier >= c.divisor)
          return fail(err, errc::malformed, i, "invalid split subset cut operand");
        if (!mark(term.row)) return false;
      }
      return true;
    }
    const auto& p = recipe.primitives[i];
    if (p.kind > hybrid_kind::paths || p.first > recipe.labels.size() ||
        p.count > recipe.labels.size() - p.first)
      return fail(err, errc::malformed, i, "invalid split subset labels");
    if (p.kind != hybrid_kind::cycle && p.kind != hybrid_kind::triple) return true;
    if (!work.take(p.count)) return false;
    for (size_t j = 0; j < p.count; ++j) {
      const auto label = recipe.labels[p.first + j];
      const uint64_t keys[]{label.block, label.tip};
      for (auto k : keys) {
        if (k < weights) continue;
        const auto ref = k - weights;
        if (ref >= i || !is_projection(recipe.primitives[ref].kind))
          return fail(err, errc::malformed, i, "invalid split subset projection");
        if (!mark(ref)) return false;
      }
    }
    return true;
  }

  bool close(uint64_t& added) noexcept {
    const auto mark = [&](size_t i) noexcept {
      if (!map[i]) {
        map[i] = 1;
        ++added;
      }
      return true;
    };
    if (!work.take(map.size())) return false;
    for (size_t end = map.size(); end; --end)
      if (map[end - 1] && !dependencies(end - 1, mark)) return false;
    return true;
  }

  // Compare incremental closures relative to the same pre-repair map.
  // Stamp each reachable row once per offer, including shared operands.
  bool choose(buffer<violation>& offers, bool diverse, uint64_t& admitted) noexcept {
    buffer<size_t> seen{memory, true}, pending{memory, true}, columns{memory, true};
    if (!work.take(map.size()) || !seen.resize(map.size(), err)) return false;
    const auto cheaper = [](const violation& a, const violation& b) noexcept {
      if (a.rows != b.rows) return a.rows < b.rows;
      if (a.terms != b.terms) return a.terms < b.terms;
      return a.index < b.index;
    };
    auto* best = &offers[0];
    for (auto& offer : offers) {
      pending.clear();
      const auto mark = [&](size_t i) noexcept {
        if (map[i] || seen[i] == offer.index + 1) return true;
        seen[i] = offer.index + 1;
        return push(pending, i);
      };
      if (!mark(offer.index)) return false;
      for (size_t j = 0; j < pending.size(); ++j) {
        const auto i = pending[j];
        if (!work.take() || !dependencies(i, mark)) return false;
        if (__builtin_add_overflow(offer.terms, full.rows[i].count, &offer.terms))
          return fail(err, errc::overflow, i, "compact admission cost overflow");
      }
      offer.rows = pending.size();
      if (cheaper(offer, *best)) best = &offer;
    }
    // The lightest hit is mandatory. Up to three additional rows can
    // cover new coordinates per unit of sparse closure size. Cost is
    // measured against the original mask throughout this batch.
    size_t chosen[4]{best->index};
    admitted = 1;
    if (diverse && offers.size() > 1) {
      if (!work.take(full.columns) || !columns.resize(full.columns, err)) return false;
      size_t stamp{};
      while (admitted < 4 && admitted < offers.size()) {
        const auto& covered = full.rows[chosen[admitted - 1]];
        if (!work.take(covered.count)) return false;
        for (size_t j = 0; j < covered.count; ++j)
          columns[full.coefficients[covered.first + j].column] = SIZE_MAX;
        size_t most{}, cost{};
        for (auto& offer : offers) {
          const auto& row = full.rows[offer.index];
          if (!work.take(1 + row.count)) return false;
          ++stamp;
          size_t fresh{};
          for (size_t j = 0; j < row.count; ++j) {
            auto& tag = columns[full.coefficients[row.first + j].column];
            if (tag != SIZE_MAX && tag != stamp) {
              tag = stamp;
              ++fresh;
            }
          }
          if (!fresh) continue;
          size_t size{};
          if (__builtin_add_overflow(offer.rows, offer.terms, &size))
            return fail(err, errc::overflow, offer.index, "compact admission cost overflow");
          const auto a = __uint128_t(fresh) * cost, b = __uint128_t(most) * size;
          if (!most || a > b || (a == b && cheaper(offer, *best))) {
            most = fresh;
            cost = size;
            best = &offer;
          }
        }
        if (!most) break;
        chosen[admitted++] = best->index;
      }
    }
    for (size_t i = 0; i < admitted; ++i) map[chosen[i]] = 1;
    return true;
  }

  template<class T>
  bool push(buffer<T>& dst, const T& value) noexcept {
    return (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(value, err);
  }

  bool project(branch_bank& out) noexcept {
    if (!close(out.dependencies) || !work.take(map.size())) return false;
    auto& bank = out.bank;
    auto& rows = out.rows;
    bank.base = full.base;
    bank.sites = full.sites;
    bank.columns = full.columns;
    for (size_t i = 0; i < map.size(); ++i) {
      if (!map[i]) continue;
      map[i] = bank.rows.size() + 1;
      auto r = full.rows[i];
      const auto first = r.first;
      r.first = bank.coefficients.size();
      if (!work.take(r.count) || !push(bank.rows, r)) return false;
      for (size_t j = 0; j < r.count; ++j)
        if (!push(bank.coefficients, full.coefficients[first + j])) return false;
      if (i >= n) {
        auto cut = recipe.cuts[i - n];
        const auto old = cut.first;
        cut.first = rows.inputs.size();
        if (!work.take(cut.count) || !push(rows.cuts, cut)) return false;
        for (size_t j = 0; j < cut.count; ++j) {
          auto t = recipe.inputs[old + j];
          t.row = map[t.row] - 1;
          if (!push(rows.inputs, t)) return false;
        }
      } else {
        auto p = recipe.primitives[i];
        const auto old = p.first;
        p.first = rows.labels.size();
        if (!work.take(p.count) || !push(rows.primitives, p)) return false;
        for (size_t j = 0; j < p.count; ++j) {
          auto label = recipe.labels[old + j];
          if (p.kind == hybrid_kind::cycle || p.kind == hybrid_kind::triple) {
            if (label.block >= weights) label.block = weights + (map[label.block - weights] - 1);
            if (label.tip >= weights) label.tip = weights + (map[label.tip - weights] - 1);
          }
          if (!push(rows.labels, label)) return false;
        }
      }
    }
    if (!work.take(recipe.selection.size()) || !rows.selection.reserve(recipe.selection.size(), err))
      return false;
    for (const auto& pick : recipe.selection)
      if (!rows.selection.push({map[pick.row] - 1, pick.weight}, err)) return false;
    if (!rows.selection.empty()) {
      hybrid_packing checked{memory};
      if (!check_hybrid_packing(bank, {rows.selection.data(), rows.selection.size()}, memory, work,
                                checked, err)) return false;
    }
    return transfer(out);
  }

  // Never attach this address to the full live basis, even temporarily.
  // A failed copy can safely fall back to the checked packing alone.
  bool transfer(branch_bank& out) noexcept {
    if (!seed) return true;
    auto& c = out.carry;
    error ignored{};
    if (!work.take(seed->active.size())) return false;
    if (!c.active.reserve(seed->active.size(), ignored)) return true;
    for (auto key : seed->active) {
      key.row = key.row < map.size() ? map[key.row] - 1 : out.bank.rows.size() + (key.row - map.size());
      if (!c.active.push(key, ignored)) return true;
    }
    constexpr auto page = hybrid_carry::page_rows;
    for (size_t j = 0; j < seed->active.size(); j += page) {
      const auto& from = seed->inverse[j / page];
      auto& to = c.inverse[j / page];
      if (!work.take(from.size())) return false;
      to = buffer<double>{memory, true};
      if (!to.resize(from.size(), ignored)) return true;
      __builtin_memcpy(to.data(), from.data(), from.size() * sizeof(double));
    }
    c.sites = full.sites;
    c.columns = full.columns;
    c.rows = out.bank.rows.size();
    c.primitives = out.rows.primitives.size();
    c.stride = seed->stride;
    c.owner = &out.bank;
    return true;
  }
};

// The original full ordinals in this private hint are translated to
// the current bank by inserting new primitives ahead of saved cuts.
struct row_mask {
  const uint8_t* bits{};
  size_t total{}, primitives{};

  bool at(size_t i) const noexcept { return bits[i / 8] & (1u << (i % 8)); }

  size_t current(const subset& s, size_t i) const noexcept {
    return i < primitives ? i : s.n + (i - primitives);
  }

  bool recall(subset& s, uint64_t& count) const noexcept {
    if (!bits) return true;
    if (!s.work.take(total)) return false;
    for (size_t i = 0; i < total; ++i) {
      if (!at(i)) continue;
      auto& slot = s.map[current(s, i)];
      if (!slot) {
        slot = 1;
        ++count;
      }
    }
    return true;
  }

  // branch_hybrid verifies the old matrix in this proposed order
  // and rechecks every integer exclusion before using a leaf.
  bool translate(const subset& s, size_t rows, buffer<size_t>& indices, branch_report& next) const noexcept {
    if (!bits || !rows || rows > total) return true;
    if (!s.work.take(total) || !s.work.take(rows)) return false;
    error ignored{};
    if (!indices.reserve(rows, ignored)) return true;
    for (size_t i = 0; i < total; ++i) {
      if (!at(i)) continue;
      const auto slot = s.map[current(s, i)];
      if (!slot || indices.size() >= rows || !indices.push(slot - 1, ignored)) return true;
    }
    if (indices.size() == rows) {
      next.revalidation_rows = indices.data();
      next.revalidation_count = rows;
    }
    return true;
  }
};

// L3BOX002/003 with a controller suffix. The last two little endian words
// count the old full rows and primitives. Bit 4 marks the retained mask.
// Bit 8 adds an earlier mask immediately before it when a lease ended
// between adding violations and solving the next bank. Both bitmaps use
// the old full ordinal space, low-order bit first.
struct compact_hint {
  static constexpr size_t header = 89, limit = branch_report::large_limit;
  static constexpr uint8_t compact = 2, mask = 4, prior_mask = 8;
  row_mask retained{}, matrix{};
  uint64_t prior_rows{};
  size_t payload{};

  static uint64_t read(const uint8_t* p) noexcept {
    uint64_t x{};
    for (unsigned i = 0; i < 8; ++i) x |= uint64_t(p[i]) << (8 * i);
    return x;
  }

  static void put(uint8_t* p, uint64_t x) noexcept {
    for (unsigned i = 0; i < 8; ++i) p[i] = uint8_t(x >> (8 * i));
  }

  static size_t bytes(size_t total) noexcept {
    return total / 8 + size_t(total % 8 != 0);
  }

  static size_t extent(size_t total, bool paired) noexcept {
    return (paired ? 2 : 1) * bytes(total) + 16;
  }

  bool decode(const uint8_t* prior, size_t size, const subset& s, uint64_t target, bool revalidate) noexcept {
    payload = size;
    if (!prior || size <= header || size > limit) return true;
    if (!s.work.take(header)) return false;
    if ((__builtin_memcmp(prior, "L3BOX002", 8) && __builtin_memcmp(prior, "L3BOX003", 8)) ||
        !(prior[88] & compact)) return true;
    prior_rows = read(prior + 40);
    const auto full = s.full.rows.size();
    if (prior_rows > full) prior_rows = 0;
    if (!(prior[88] & mask)) return true;
    payload = 0;
    if (prior[88] > 15 || !prior_rows || size < header + 2 + 16 ||
        read(prior + 8) != s.full.base || target < s.full.base ||
        read(prior + 16) != target - s.full.base || read(prior + 24) != s.full.sites ||
        read(prior + 32) != s.full.columns) return true;
    const auto total = read(prior + size - 16), n = read(prior + size - 8);
    if (total > full || n > total || n > s.n || total - n > full - s.n ||
        (!revalidate && (total != full || n != s.n))) return true;
    const bool paired = prior[88] & prior_mask;
    const auto tail = extent(total, paired);
    if (tail > size - header - 2) return true;
    if (!s.work.take(tail)) return false;
    const auto* old = prior + size - tail;
    const auto* data = paired ? old + bytes(total) : old;
    if (total % 8 && (data[total / 8] >> (total % 8))) return true;
    size_t count{};
    for (size_t j = 0; j < bytes(total); ++j) {
      if (old[j] & ~data[j]) return true;
      count += __builtin_popcount(old[j]);
    }
    // Older single-mask checkpoints may also include newly added rows.
    // In that case the order of the pre-repair compact subset is unknown.
    if (count < prior_rows || (paired && count != prior_rows)) return true;
    if (count == prior_rows) matrix = {old, size_t(total), size_t(n)};
    retained = {data, size_t(total), size_t(n)};
    payload = size - tail;
    return true;
  }
  // The mask scan and trailer writes were charged before dispatch. If
  // space for the suffix cannot be obtained keep the ordinary prefix.
  static bool append(branch_report& report, subset& s, const uint8_t* previous) noexcept {
    auto& out = report.checkpoint;
    const auto offset = out.size(), tail = extent(s.map.size(), previous != nullptr);
    if (!offset) return true;
    if (tail > limit || offset > limit - tail || offset <= header || !(out[88] & compact) || (out[88] & mask))
      return true;
    if (offset + tail > out.capacity()) {
      if (s.work.stop != topology_bound_stop::none || offset > s.work.limit - s.work.used) return true;
      if (!s.work.take(offset)) return false;
    }
    error ignored{};
    if (!out.resize(offset + tail, ignored)) return true;
    auto* dst = out.data() + offset;
    const auto width = bytes(s.map.size());
    if (previous) {
      __builtin_memcpy(dst, previous, width);
      dst += width;
      out[88] |= prior_mask;
    }
    __builtin_memset(dst, 0, width);
    for (size_t j = 0; j < s.map.size(); ++j)
      if (s.map[j]) dst[j / 8] |= uint8_t(1U << (j % 8));
    put(dst + width, s.map.size());
    put(dst + width + 8, s.n);
    out[88] |= mask;
    report.checkpoint_bytes = out.size();
    return true;
  }
};

} // namespace

bool compact_branch_bank(const hybrid_bank& full, const wide_recipe& rows, size_t weights,
                         const hybrid_repack& fit, const hybrid_carry* seed, size_t extra,
                         const buffer<uint32_t>* survivor, memory_budget& memory, topology_bound_meter& work,
                         branch_bank& out, error& err) noexcept {
  if (&out.bank == &full || &out.rows == &rows || seed == &out.carry)
    return fail(err, errc::malformed, 0, "aliased split subset");
  out.bank = hybrid_bank{memory};
  out.rows = wide_recipe{memory};
  out.carry = hybrid_carry{memory};
  out.neighbors = out.dependencies = out.violated = 0;
  subset s{full, rows, weights, seed, memory, work, err};
  return s.prepare(fit, extra, out.neighbors) &&
         (!survivor || s.separate(*survivor, out.violated)) && s.project(out);
}

bool compact_branch_hybrid(const frame& proof, const claim& old, const wide_recipe& rows,
                           const hybrid_bank& full, size_t weights, const hybrid_repack& fit,
                           uint64_t target, size_t extra, memory_budget& memory, topology_bound_meter& work,
                           branch_report& report, branch_bank_report& stats, error& err) noexcept {
  auto* fixed = stats.fixed;
  stats = {};
  stats.fixed = fixed;
  const auto start = work.used;
  const auto nodes = report.nodes_limit, pivots = report.pivot_limit, cap = report.work_limit;
  const auto deadline = report.deadline_ns;
  const auto bytes = report.checkpoint_limit;
  const auto dictionary = report.prefix_compact, paired = report.paired_basis;
  const bool strong = report.strong;
  const auto propagate = report.propagate;
  const auto* fixing_input = report.fixing_input;
  const auto admission = report.admission;
  if (admission > admission_policy::diverse)
    return fail(err, errc::malformed, 0, "invalid split admission policy");
  const bool rank = admission == admission_policy::light || admission == admission_policy::diverse;
  const auto trial_limit = report.trial_limit;
  const bool root_only = report.root_only, resolve = report.resolve_children;
  const auto save = report.save_checkpoint;
  const auto cache_leaves = report.cache_leaves;
  const auto revalidate = report.revalidate || cache_leaves;
  const auto sibling = report.reuse_basis, growth = report.reuse_growth;
  const auto profile = report.profile_basis || sibling || growth || paired;
  branch_basis basis{memory};
  buffer<uint8_t> growth_mask{memory, true};
  // The full bank is immutable for this call. Reuse checked exclusions
  // only as its compact subset grows. A checkpoint supplied by the caller
  // always starts with an empty cache.
  branch_leaf_cache live{memory, true};
  auto local = work;
  if (cap < local.limit - start) local.limit = start + cap;
  if (deadline && (!local.deadline_ns || deadline < local.deadline_ns)) local.deadline_ns = deadline;
  const auto prior = report.prior;
  const auto size = report.prior_size;
  const auto seed = report.seed;
  auto previous = static_cast<buffer<uint8_t>&&>(report.checkpoint);
  report = branch_report{memory};
  report.compact = true;
  if (prior && prior == previous.data() && size > previous.size()) report.ignored_history = 1;
  error reason{};
  subset s{full, rows, weights, seed, memory, local, reason};
  const auto byte_limit = bytes < compact_hint::limit ? bytes : compact_hint::limit;
  const auto tail = compact_hint::extent(full.rows.size(), revalidate);
  bool prepaid{};
  buffer<uint8_t> last_prefix{memory, true}, last_mask{memory, true};
  // These describe the encoded prefix, which can outlive the solve
  // that produced it if a repair runs out of nodes or work.
  struct prefix_counts {
    uint64_t nodes{}, leaves{}, advanced{}, repeats{}, savings{};
    bool saturated{}, truncated{};
  } last_counts;
  size_t last_rows{};
  const auto run = [&]() noexcept {
    if (!local.take(0)) return false;
    if (!cap || !nodes || !pivots) {
      report.limited = true;
      return true;
    }
    compact_hint hint{};
    if (!report.ignored_history && !hint.decode(prior, size, s, target, revalidate)) return false;
    bool pending = hint.payload != 0;
    if (size && !pending) report.ignored_history = 1;
    // Keep a recovered compact matrix stable when a different optimal
    // dual would reorder optional neighbors. Paid and basis rows remain
    // mandatory, even if the mask omits them.
    const auto allowance = hint.retained.bits && extra < full.rows.size() ? 0 : extra;
    if (!s.prepare(fit, allowance, stats.neighbors) || !hint.retained.recall(s, stats.recalled)) return false;
    if (save && byte_limit >= tail + compact_hint::header + 2 &&
        tail + s.map.size() < (local.limit - local.used) / 4) {
      if (!local.take(tail + s.map.size())) return false;
      report.checkpoint_write_work += tail + s.map.size();
      prepaid = true;
    }
    for (;;) {
      if (report.nodes >= nodes || report.pivots >= pivots || local.used >= local.limit) {
        report.limited = true;
        return true;
      }
      branch_bank slim{memory};
      if (!s.project(slim)) return false;
      if (fixed && !fixed->started) {
        const auto began = local.used;
        const bool ok = bank_pin(slim.bank, fixed->initial, local, reason);
        fixed->pin_work += local.used - began;
        if (!ok) return false;
        fixed->initial_rows = slim.bank.rows.size();
        fixed->started = true;
      }
      stats.rows = slim.bank.rows.size();
      stats.dependencies += slim.dependencies;
      branch_report next{memory};
      next.nodes_limit = nodes - report.nodes;
      next.pivot_limit = pivots - report.pivots;
      next.deadline_ns = deadline;
      next.save_checkpoint = save || revalidate;
      next.revalidate = revalidate;
      next.profile_basis = profile;
      next.reuse_basis = sibling;
      next.paired_basis = paired;
      next.strong = strong;
      next.propagate = propagate;
      next.fixing_input = fixing_input;
      if (trial_limit != UINT64_MAX) {
        if (report.experiments.trial_work > trial_limit)
          return fail(reason, errc::invalid_graph, 0, "compact trial allowance exceeded");
        next.trial_limit = trial_limit - report.experiments.trial_work;
      }
      next.root_only = root_only;
      next.resolve_children = resolve;
      next.prefix_compact = dictionary;
      next.reuse_growth = growth;
      next.basis = growth ? &basis : nullptr;
      next.cache_leaves = cache_leaves;
      next.leaf_cache = cache_leaves ? &live : nullptr;
      next.checkpoint_limit = prepaid ? byte_limit - tail : byte_limit;
      // Reserving only the payload can strand its row mask if the solve
      // finishes with less work left than copying the entire prefix.
      next.checkpoint_tail = prepaid ? tail : 0;
      next.compact = true;
      next.seed = slim.carry.owner ? &slim.carry : nullptr;
      buffer<size_t> translated{memory, true};
      const bool repair = revalidate && !last_prefix.empty() && !last_mask.empty();
      if (repair) {
        // This was an ordinary in-memory compact prefix. Retain the old
        // physical ordinals even when the new rows interleave with them.
        const row_mask previous_rows{last_mask.data(), s.map.size(), s.n};
        const auto began = local.used;
        const bool ok = previous_rows.translate(s, last_rows, translated, next);
        if (fixed) fixed->repairs.mapping_work += local.used - began;
        if (!ok) return false;
        next.prior = last_prefix.data();
        next.prior_size = last_prefix.size();
        stats.repair_leaves += last_counts.leaves;
      } else if (pending && hint.prior_rows <= stats.rows) {
        pending = false;
        if (revalidate && !hint.matrix.translate(s, hint.prior_rows, translated, next)) return false;
        next.prior = prior;
        next.prior_size = hint.payload;
      }
      if (growth && !basis.carry.active.empty()) {
        // Share the private prefix's physical map when both refer to
        // the immediately preceding LP. Never adopt a caller's map or
        // the map of a stale prefix after a truncated repair.
        if (!next.prior && !growth_mask.empty()) {
          const auto before = local.used;
          const row_mask previous_rows{growth_mask.data(), s.map.size(), s.n};
          const auto ok = s.map.size() >= (local.limit - local.used) / 8 ||
                          previous_rows.translate(s, basis.carry.primitives, translated, next);
          report.growth_work += local.used - before;
          if (!ok) return false;
        } else if (!repair || !growth_mask.empty() || basis.carry.primitives != last_rows) {
          basis = branch_basis{memory};
          ++report.growth_fallbacks;
        }
      }
      growth_mask = buffer<uint8_t>{memory, true};
      const bool external = !repair && next.prior_size;
      // Mapping rows above is charged to the same lease. Preserve the
      // copy allowance for a prior prefix returned without a new writer.
      next.work_limit = local.limit - local.used;
      if (prepaid && next.work_limit > 16 * byte_limit) next.work_limit -= byte_limit;
      const auto ok = branch_hybrid(proof, old, slim.rows, slim.bank, target, memory, local, next, reason);
      if (external) {
        stats.initial_splits = next.reused_splits;
        stats.initial_leaves = next.reused_leaves;
      }
      stats.distinct_leaves += next.leaves;
      if (repair) {
        stats.duplicate_leaves += next.reused_leaves;
        stats.duplicate_work += next.replayed_leaf_work;
      } else {
        stats.distinct_leaves += next.reused_leaves;
      }
      next.nodes += report.nodes;
      next.pivots += report.pivots;
      next.leaves += report.leaves;
      next.restored += report.restored;
      next.seeded |= report.seeded;
      next.ignored_history |= report.ignored_history;
      next.reused_splits += report.reused_splits;
      next.reused_leaves += report.reused_leaves;
      next.revalidated_leaves += report.revalidated_leaves;
      next.discarded_leaves += report.discarded_leaves;
      next.leaf_checks += report.leaf_checks;
      next.leaf_check_work += report.leaf_check_work;
      next.replayed_leaf_work += report.replayed_leaf_work;
      next.cached_leaves += report.cached_leaves;
      next.cached_work += report.cached_work;
      next.skipped_work += report.skipped_work;
      next.checkpoint_write_work += report.checkpoint_write_work;
      next.repeated_leaves += report.repeated_leaves;
      next.merge_profiles(report);
      next.experiments.add(report.experiments);
      if (trial_limit != UINT64_MAX && next.experiments.trial_work > trial_limit)
        return fail(reason, errc::invalid_graph, 0, "compact trial allowance exceeded");
      if (report.depth > next.depth) next.depth = report.depth;
      report = static_cast<branch_report&&>(next);
      if (!ok || !report.survived) return ok;
      // branch_hybrid checked all retained rows. Recheck every omitted
      // row before exposing a point to the full-bank pricing machinery.
      report.survived = false;
      buffer<uint8_t> matrix{memory, true};
      const bool prefix_mask = revalidate && !report.checkpoint.empty();
      const bool project_basis = growth && !basis.carry.active.empty();
      if (prefix_mask || project_basis) {
        // Reuse the full integer check's membership scan to record the
        // old basis of row IDs, before any omitted violations are added.
        const auto width = compact_hint::bytes(s.map.size());
        error ignored{};
        if (prefix_mask || width < (local.limit - local.used) / 8) {
          if (!local.take(width)) return false;
          if (fixed && prefix_mask) fixed->repairs.mapping_work += width;
          if (!prefix_mask) report.growth_work += width;
          else report.checkpoint_write_work += width;
          if (!matrix.resize(width, ignored)) matrix.clear();
        }
      }
      const auto began = local.used;
      buffer<subset::violation> offers{memory, true};
      uint64_t first_hit{}, violations{};
      const bool complete = s.separate(report.survivor, violations,
                                       matrix.empty() ? nullptr : matrix.data(), &first_hit,
                                       admission, rank ? &offers : nullptr);
      if (fixed) fixed->separation_work += local.used - began;
      if (!complete) return false;
      if (!violations) {
        if (fixed) ++fixed->separated;
        report.survived = true;
        return true;
      }
      uint64_t admitted = admission == admission_policy::first ? 1 : violations;
      if (rank) {
        const auto begin = local.used;
        const bool ok = s.choose(offers, admission == admission_policy::diverse, admitted);
        if (fixed) fixed->repairs.selection_work += local.used - begin;
        if (!ok) return false;
      }
      // Permanently admit at least one exact violation, so every retry
      // tightens the relaxation. All LP/node leases are shared.
      // Reusing a prior exclusion requires the same box and premises.
      stats.violated += violations;
      ++stats.repairs;
      if (fixed) {
        ++fixed->separated;
        // This call starts with no prefix and only adds constraints. A
        // rejected assignment violates a row that every later candidate
        // must satisfy. Hence each completed rejection is distinct, even
        // after the optional cross-arm identity sample fills up.
        const auto slot = fixed->excluded++;
        auto& trace = fixed->repairs;
        trace.admitted += admitted;
        trace.active_sum += stats.rows;
        trace.first_sum += first_hit;
        if (trace.recorded < trace.capacity)
          trace.events[trace.recorded++] = {stats.rows, first_hit, violations,
              local.used - start, report.experiments.trial_work, report.leaves, report.reused_leaves,
              admitted};
        if (slot < fixed->sample_limit) {
          const auto bytes = report.survivor.size() * sizeof(uint32_t);
          if (!local.take(bytes)) return false;
          fixed->pin_work += bytes;
          if (!ogi::sha256({reinterpret_cast<const uint8_t*>(report.survivor.data()), bytes},
                           fixed->sample[slot]))
            return fail(reason, errc::overflow, bytes, "invalid split survivor size");
          ++fixed->sampled;
        }
      }
      report.survivor.clear();
      if (project_basis && !prefix_mask)
        growth_mask = static_cast<buffer<uint8_t>&&>(matrix);
      if ((prepaid || revalidate) && !report.checkpoint.empty()) {
        last_prefix = static_cast<buffer<uint8_t>&&>(report.checkpoint);
        last_counts = {report.checkpoint_nodes, report.checkpoint_leaves, report.checkpoint_advanced,
                       report.checkpoint_repeats, report.checkpoint_savings,
                       report.checkpoint_saturated, report.checkpoint_truncated};
        last_mask = static_cast<buffer<uint8_t>&&>(matrix);
        last_rows = slim.bank.rows.size();
      } else {
        report.checkpoint.clear();
      }
      report.checkpoint_nodes = report.checkpoint_leaves = report.checkpoint_bytes = 0;
      report.checkpoint_advanced = 0;
      report.checkpoint_repeats = report.checkpoint_savings = 0;
      report.checkpoint_saturated = report.checkpoint_truncated = false;
    }
  };
  bool ok = run();
  if (prepaid && !report.proved) {
    const uint8_t* old_mask{};
    if (report.checkpoint.empty() && !last_prefix.empty()) {
      report.checkpoint = static_cast<buffer<uint8_t>&&>(last_prefix);
      report.checkpoint_nodes = last_counts.nodes;
      report.checkpoint_leaves = last_counts.leaves;
      report.checkpoint_advanced = last_counts.advanced;
      report.checkpoint_repeats = last_counts.repeats;
      report.checkpoint_savings = last_counts.savings;
      report.checkpoint_saturated = last_counts.saturated;
      report.checkpoint_truncated = last_counts.truncated;
      report.checkpoint_bytes = report.checkpoint.size();
      if (!last_mask.empty()) old_mask = last_mask.data();
    }
    const auto before_append = local.used;
    if (!compact_hint::append(report, s, old_mask)) ok = false;
    report.checkpoint_write_work += local.used - before_append;
  }
  if (!save && revalidate) {
    // The local codec runs even when external resumability is disabled.
    report.checkpoint = buffer<uint8_t>{memory, true};
    report.checkpoint_nodes = report.checkpoint_leaves = report.checkpoint_bytes = 0;
    report.checkpoint_advanced = 0;
    report.checkpoint_repeats = report.checkpoint_savings = 0;
    report.checkpoint_saturated = report.checkpoint_truncated = false;
  }
  report.revalidate = revalidate;
  report.profile_basis = profile;
  report.reuse_basis = sibling;
  report.paired_basis = paired;
  report.strong = strong;
  report.propagate = propagate;
  report.fixing_input = nullptr;
  report.admission = admission;
  report.trial_limit = trial_limit;
  report.root_only = root_only;
  report.resolve_children = resolve;
  report.prefix_compact = dictionary;
  report.reuse_growth = growth;
  report.basis = nullptr;
  report.cache_leaves = cache_leaves;
  report.leaf_cache = nullptr;
  report.revalidation_rows = nullptr;
  report.revalidation_count = 0;
  report.seed = nullptr;
  report.prior = nullptr;
  report.prior_size = 0;
  report.nodes_limit = nodes;
  report.pivot_limit = pivots;
  report.work_limit = cap;
  report.deadline_ns = deadline;
  report.save_checkpoint = save;
  report.checkpoint_limit = bytes;
  report.checkpoint_tail = 0;
  report.work = stats.work = local.used - start;
  work.used = local.used;
  work.next_clock_check = local.next_clock_check;
  if (!ok) {
    report.proved = report.survived = false;
    report.lower = 0;
    report.survivor.clear();
    report.candidate.clear();
    report.limited = true;
  }
  if (report.limited && save && !report.ignored_history && report.checkpoint.empty() &&
      prior && prior == previous.data() && size == previous.size())
    report.checkpoint = static_cast<buffer<uint8_t>&&>(previous);
  if (!ok) {
    if (local.stop == topology_bound_stop::deadline && local.deadline_ns != work.deadline_ns)
      report.timed_out = true;
    else if (local.stop == topology_bound_stop::work_limit && local.limit < work.limit) {
      // Only the private allowance stopped.
    } else if (local.stop != topology_bound_stop::none ||
               (reason.code != errc::resource_limit && reason.code != errc::overflow)) {
      work.stop = local.stop;
      err = reason;
      return false;
    }
  }
  return work.take(0);
}
} // namespace matsen::larch3::topology_receipt_detail
