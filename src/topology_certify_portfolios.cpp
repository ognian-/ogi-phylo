#include "topology_certify_portfolios.hpp"
#include "topology_certify_bridge.hpp"
#include "topology_certify_counter.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_rotate_growth.hpp"
#include "topology_certify_release.hpp"
#include "topology_certify_meter.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

bool local_limit(const topology_bound_meter& work, const error& err) noexcept {
  if (work.stop != topology_bound_stop::none && work.stop != topology_bound_stop::work_limit) return false;
  if (err.code != errc::none && err.code != errc::resource_limit) return false;
  return work.stop == topology_bound_stop::work_limit || err.code == errc::resource_limit;
}

// A block with a large intrinsic excess already charges many changes
// on a small set of sites. Search for new common-tree obligations in
// blocks whose excess is at most 3/2 per coordinate. Preserve every
// original site and tip ordinal. Only the separator sees this mask.
bool weight_blocks(topology_bound_input input, const topology_structure_bank& structure,
                   const buffer<double>& alternate, buffer<double>& balanced,
                   buffer<topology_bound_column>& columns, hybrid_bank& scratch, topology_bound_meter& work,
                   error& err) noexcept {
  if (!input.columns || alternate.size() < input.sites)
    return fail(err, errc::malformed, input.sites, "missing weighted projection input");
  if (!work.take(input.sites) || !balanced.resize(input.sites, err) ||
      !columns.resize(input.sites, err)) return false;
  scratch.sites = scratch.columns = input.sites;
  if (!work.take(input.sites) || !work.take(structure.blocks.size()) ||
      !scratch.coefficients.reserve(input.sites, err) ||
      !scratch.rows.reserve(structure.blocks.size(), err)) return false;
  for (size_t j = 0; j < input.sites; ++j) {
    columns[j] = {nullptr, 0, input.columns[j].reference_mask};
    balanced[j] = 0;
  }
  for (const auto& group : structure.blocks) {
    const auto& b = group.block;
    if (!b.count || b.count > b.capacity)
      return fail(err, errc::malformed, b.count, "invalid projection block width");
    if (!work.take(1 + 2 * b.count)) return false;
    unsigned floors{}, active{};
    for (size_t j = 0; j < b.count; ++j) {
      const auto site = b.sites[j];
      if (!site || site > input.sites)
        return fail(err, errc::malformed, site, "foreign projection block site");
      const auto& c = input.columns[site - 1];
      if (c.size > input.leaves || (c.size && !c.deviations))
        return fail(err, errc::malformed, site, "invalid projection column");
      if (!work.take(c.size)) return false;
      unsigned states{};
      for (size_t k = 0; k < c.size; ++k) states |= c.deviations[k].mask;
      const auto count = unsigned(__builtin_popcount(states));
      floors += count;
      active += c.size > count;
    }
    const auto extra = group.lower > floors ? group.lower - floors : 0;
    if (!active || extra > 3u * b.count / 2) continue;
    if (extra) {
      if (!work.take(b.count + 1) ||
          !scratch.rows.push({scratch.coefficients.size(), b.count, extra, 1}, err)) return false;
      for (size_t j = 0; j < b.count; ++j)
        if (!scratch.coefficients.push({b.sites[j] - 1, 1}, err)) return false;
    }
    // The LP and integer repair may put an entire block's price on
    // one site. Also probe a partial redistribution of that charge.
    const double average = double(extra) / active;
    for (size_t j = 0; j < b.count; ++j) {
      const auto i = b.sites[j] - 1;
      columns[i] = input.columns[i];
      const auto x = alternate[i];
      balanced[i] = (2 * average + (x > 3 ? 3 : x)) / 3;
    }
  }
  return true;
}

// Primitive ordinals are stable across appends. Cut ordinals move, so
// dereference them only on the current checked slate.
template <class Visit>
bool visit_paid(const wide_recipe& rows, topology_bound_meter& work, error& err, Visit visit) noexcept {
  const auto n = rows.primitives.size();
  for (const auto& k : rows.selection) {
    if (!work.take()) return false;
    if (!k.weight.numerator) continue;
    if (k.row < n) {
      if (!visit(k.row, false)) return false;
      continue;
    }
    if (k.row - n >= rows.cuts.size()) return fail(err, errc::invalid_graph, k.row, "unknown paid cut");
    const auto& c = rows.cuts[k.row - n];
    if (c.first > rows.inputs.size() || c.count > rows.inputs.size() - c.first)
      return fail(err, errc::invalid_graph, k.row, "invalid paid cut");
    if (!work.take(c.count)) return false;
    for (size_t j = 0; j < c.count; ++j) {
      const auto& v = rows.inputs[c.first + j];
      if (v.row >= n) return fail(err, errc::invalid_graph, v.row, "unknown cut operand");
      if (v.multiplier && !visit(v.row, true)) return false;
    }
  }
  return true;
}

bool append_shapes(wide_recipe& dst, const wide_recipe& src, topology_bound_meter& work, error& err) noexcept {
  const auto offset = dst.labels.size();
  if (src.labels.size() > SIZE_MAX - offset) return fail(err, errc::overflow, offset, "shape menu overflow");
  if (!work.take(src.labels.size()) || !work.take(src.primitives.size())) return false;
  for (auto v : src.labels)
    if (!dst.labels.push(v, err)) return false;
  for (auto p : src.primitives) {
    p.first += offset;
    if (!dst.primitives.push(p, err)) return false;
  }
  return true;
}

// Build an integer challenger for pricing when no saved assignment is
// available. Round the current cover, repair occurrence rows first, then
// spend on sites. A final exact scan catches any adverse signed change.
// The result is a search hint only. It never sets an endpoint.
bool integer_prices(const hybrid_bank& bank, const buffer<double>& live, uint64_t pass,
                    memory_budget& memory, topology_bound_meter& work, buffer<double>& out,
                    error& err) noexcept {
  if (!bank.sites || bank.sites > bank.columns || bank.columns > live.size() ||
      bank.columns > UINT32_MAX || bank.coefficients.size() > UINT32_MAX) return true;
  buffer<uint32_t> x{memory, true};
  if (!work.take(bank.columns) || !x.resize(bank.columns, err)) return false;
  for (size_t j = 0; j < bank.columns; ++j) {
    if (!__builtin_isfinite(live[j]) || live[j] >= UINT32_MAX) return true;
    x[j] = live[j] > 0 ? uint32_t(live[j] + .5) : 0;
  }
  for (unsigned phase = 0; phase < 3; ++phase) {
    for (const auto& r : bank.rows) {
      if (r.first > bank.coefficients.size() || r.count > bank.coefficients.size() - r.first)
        return fail(err, errc::invalid_graph, r.first, "invalid integer pricing row");
      if (!work.take(r.count + 1)) return false;
      __int128_t gap = r.rhs;
      bool site{};
      int64_t gain{};
      size_t target{};
      for (size_t a = 0; a < r.count; ++a) {
        const auto c = bank.coefficients[r.first + (a + pass * 37) % r.count];
        if (c.column >= x.size()) return fail(err, errc::invalid_graph, c.column, "unknown pricing column");
        gap -= __int128_t(c.value) * x[c.column];
        site |= c.column < bank.sites;
        if ((c.column < bank.sites) == bool(phase) && c.value > gain) {
          gain = c.value;
          target = c.column;
        }
      }
      if (gap <= 0) continue;
      if (phase == 2) return true;
      if (site != bool(phase)) continue;
      if (!gain || gap > UINT64_MAX) return true;
      const auto increase = 1 + (uint64_t(gap) - 1) / uint64_t(gain);
      if (increase > UINT32_MAX - x[target]) return true;
      x[target] += uint32_t(increase);
    }
  }
  if (!work.take(bank.sites) || !out.resize(bank.sites, err)) return false;
  for (size_t j = 0; j < bank.sites; ++j) out[j] = x[j];
  return true;
}

bool support_slot(buffer<portfolio_search::support>& table, const wide_recipe& rows, const hybrid_primitive& p,
                  portfolio_search::support*& slot, topology_bound_meter& work, error& err,
                  bool hint = false) noexcept {
  slot = nullptr;
  if (table.empty() || p.kind != hybrid_kind::shape) return true;
  if (p.index > p.count || p.first > rows.labels.size() || p.count > rows.labels.size() - p.first)
    return fail(err, errc::invalid_graph, p.first, "invalid projection support");
  const auto n = p.count - p.index;
  if (n != 2 && n != 3) return true;
  const auto* v = rows.labels.data() + p.first + p.index;
  portfolio_search::support key{v[0].block, v[1].block, n == 3 ? v[2].block : 0};
  for (size_t j = 0; j < n; ++j) {
    if (!v[j].block || (j && v[j - 1].block >= v[j].block) ||
        (v[j].tip != 1 && (v[j].tip != 2 || key.doubled)))
      return fail(err, errc::invalid_graph, p.first, "invalid projection factor");
    if (v[j].tip == 2) key.doubled = v[j].block;
  }
  auto k = (((key.a * 1000003 + key.b) * 1000033 + key.c) * 1000037 + key.doubled) % table.size();
  for (size_t j = 0; j < table.size(); ++j) {
    if (!work.take()) return false;
    auto& t = table[k];
    if (!t.a || (t.a == key.a && t.b == key.b && t.c == key.c && t.doubled == key.doubled)) {
      if (!t.a) {
        t = key;
        // Ordinary nominations precede the extra sweep, so a shared
        // vector keeps the ordinary attribution.
        t.hint = hint;
      }
      slot = &t;
      return true;
    }
    k = (k + 1) % table.size();
  }
  return fail(err, errc::invalid_graph, table.size(), "projection table full");
}

// Rational covers are advice for this finite bank only. All occurrence
// coordinates remain private to the bank. Every accepted vector passes a
// full margin check at the same exact charge as the repaired opening.
struct complement_menu {
  using wide = __int128_t;
  static constexpr uint64_t scale = 100'000'000'000;
  static constexpr size_t width = 8;
  const hybrid_bank& bank;
  memory_budget& memory;
  topology_bound_meter& work;
  portfolio_report& stats;
  error& err;
  struct link { size_t row{}, next{}; };
  buffer<link> links{memory, true};
  buffer<size_t> heads{memory, true};
  buffer<wide> slack{memory, true};
  buffer<uint64_t> prices{memory, true}, samples{memory, true};
  buffer<uint8_t> touched{memory, true};
  size_t count{};
  uint64_t charge{};

  bool margin(size_t i) noexcept {
    const auto& row = bank.rows[i];
    if (!work.take(row.count + 1)) return false;
    wide value = -wide(row.rhs) * scale;
    for (size_t j = row.first; j < row.first + row.count; ++j) {
      auto [column, coefficient] = bank.coefficients[j];
      if (__builtin_add_overflow(value, wide(coefficient) * prices[column], &value)) return false;
    }
    slack[i] = value;
    return true;
  }

  bool check() noexcept {
    for (size_t i = 0; i < bank.rows.size(); ++i)
      if (!margin(i) || slack[i] < 0) return false;
    if (!work.take(bank.sites)) return false;
    wide amount = wide(bank.base) * scale;
    for (size_t i = 0; i < bank.sites; ++i) amount += prices[i];
    if (amount > INT64_MAX || (count && amount != charge)) return false;
    charge = uint64_t(amount);
    return true;
  }

  bool prepare(const buffer<double>& live) noexcept {
    if (!bank.sites || bank.sites > bank.columns || bank.columns > live.size() ||
        bank.sites > SIZE_MAX / width || bank.rows.empty()) return false;
    if (!work.take(bank.columns) || !prices.resize(bank.columns, err) ||
        !work.take(bank.sites * width) || !samples.resize(bank.sites * width, err) ||
        !work.take(bank.sites * 2) || !heads.resize(bank.sites, err) || !touched.resize(bank.sites, err) ||
        !work.take(bank.rows.size()) || !slack.resize(bank.rows.size(), err) ||
        !work.take(bank.coefficients.size()) || !links.resize(bank.coefficients.size(), err)) return false;
    for (size_t i = 0; i < bank.columns; ++i) {
      if (!__builtin_isfinite(live[i]) || live[i] < -1e-5 || live[i] >= 1e6) return false;
      prices[i] = live[i] > 0 ? uint64_t(live[i] * scale + .5) : 0;
    }
    // Repair occurrence-only rows first. Increasing a positive site
    // coefficient in the second pass cannot invalidate an earlier row.
    for (int pass = 0; pass < 2; ++pass) {
      for (size_t i = 0; i < bank.rows.size(); ++i) {
        const auto& row = bank.rows[i];
        if (row.first > bank.coefficients.size() || row.count > bank.coefficients.size() - row.first ||
            !work.take(row.count + 1)) return false;
        int64_t best{};
        size_t target{};
        bool has_site{};
        for (size_t j = row.first; j < row.first + row.count; ++j) {
          auto [column, coefficient] = bank.coefficients[j];
          if (column >= bank.columns) return false;
          if (column < bank.sites) {
            has_site = true;
            if (coefficient <= 0) return false;
            if (!pass) {
              if (links[j].row || (heads[column] && links[heads[column] - 1].row == i + 1)) return false;
              links[j] = {i + 1, heads[column]};
              heads[column] = j + 1;
            }
          }
          if ((column < bank.sites) == bool(pass) && coefficient > best) {
            best = coefficient;
            target = column;
          }
        }
        if (has_site != bool(pass)) continue;
        if (!margin(i)) return false;
        if (slack[i] >= 0) continue;
        if (!best || slack[i] < -wide(INT64_MAX) * best) return false;
        const wide gap = -slack[i];
        const wide z = prices[target] + gap / best + (gap % best != 0);
        if (z > INT64_MAX) return false;
        prices[target] = uint64_t(z);
        ++stats.mixed_repairs;
      }
    }
    return check();
  }

  bool adjust(size_t site, wide amount) noexcept {
    for (auto k = heads[site]; k; k = links[k - 1].next) {
      if (!work.take()) return false;
      auto& v = slack[links[k - 1].row - 1];
      if (__builtin_add_overflow(v, amount * bank.coefficients[k - 1].value, &v)) return false;
    }
    return true;
  }

  // Every transfer preserves the objective. A binding row containing
  // the source site must also contain the destination. Enumerate up to
  // four alternatives from a shortest binding row and clip the transfer
  // by every affected inequality. Touch a site only once per sweep.
  bool exchange(size_t i, size_t turn) noexcept {
    constexpr uint64_t minimum = scale / 4096;
    if (prices[i] < minimum || touched[i]) return true;
    const hybrid_inequality* anchor{};
    for (auto k = heads[i]; k; k = links[k - 1].next) {
      if (!work.take()) return false;
      const auto r = links[k - 1].row - 1;
      if (slack[r] < wide(minimum) * bank.coefficients[k - 1].value &&
          (!anchor || bank.rows[r].count < anchor->count)) anchor = &bank.rows[r];
    }
    if (!anchor) return true;
    unsigned tried{};
    for (size_t t = 0; t < anchor->count && tried < 4; ++t) {
      if (!work.take()) return false;
      const auto j = bank.coefficients[anchor->first + (t + turn * 37 + i) % anchor->count].column;
      if (j == i || j >= bank.sites || touched[j]) continue;
      ++tried;
      wide amount = prices[i];
      for (auto k = heads[i]; k && amount >= minimum; k = links[k - 1].next) {
        const auto r = links[k - 1].row - 1;
        const auto& row = bank.rows[r];
        auto loss = bank.coefficients[k - 1].value;
        if (!work.take(row.count + 1)) return false;
        if (amount * loss <= slack[r]) continue;
        for (size_t a = row.first; a < row.first + row.count; ++a)
          if (bank.coefficients[a].column == j) loss -= bank.coefficients[a].value;
        if (loss > 0 && amount * loss > slack[r]) amount = slack[r] / loss;
      }
      if (amount < minimum) continue;
      if (!adjust(i, -amount) || !adjust(j, amount)) return false;
      prices[i] -= uint64_t(amount);
      prices[j] += uint64_t(amount);
      touched[i] = touched[j] = 1;
      ++stats.mixed_moves;
      break;
    }
    return true;
  }

  bool sample(const buffer<double>& live) noexcept {
    if (!prepare(live)) return false;
    const auto n = bank.sites;
    stats.mixed_cover_n = charge;
    stats.mixed_cover_d = scale;
    for (size_t turn = 0; turn < width; ++turn) {
      if (!work.take(3 * n)) return false;
      if (turn) {
        for (size_t i = 0; i < n; ++i) {
          prices[i] = samples[i];
          touched[i] = 0;
        }
        if (!check()) return false;
        for (size_t t = 0; t < n; ++t) {
          const auto i = (t + turn * 1009) % n;
          if (!exchange(turn % 2 ? i : n - i - 1, turn)) return false;
        }
        if (!check()) return false;
      }
      bool unique = true;
      for (size_t k = 0; k < count && unique; ++k) {
        if (!work.take(n)) return false;
        unique = false;
        for (size_t i = 0; i < n; ++i)
          if (samples[k * n + i] != prices[i]) { unique = true; break; }
      }
      if (!unique) continue;
      for (size_t i = 0; i < n; ++i) samples[count * n + i] = prices[i];
      ++count;
      ++stats.mixed_vectors;
    }
    return true;
  }

  // Equal-weight, signed bundle deficit over the same checked covers.
  // Keep the first half in the original order. Grow the rest by maximizing
  // the weakest accumulated margin, with mean margin as a tie break.
  bool rank(topology_bound_input input, const topology_structure_bank& structure,
            const wide_recipe& pool, size_t slots, buffer<size_t>& order) noexcept {
    const auto n = pool.primitives.size();
    if (count < 2 || n <= slots || !slots) return true;
    topology_weighted_bank empty{memory};
    hybrid_bank rows{memory};
    if (!build_hybrid_rows(input, structure, empty, pool.primitives.data(), n,
                           pool.labels.data(), pool.labels.size(), memory, work, rows, err)) return false;
    buffer<wide> gaps{memory, true};
    buffer<uint8_t> seen{memory, true};
    if (!work.take(n * (count + 1)) || !gaps.resize(n * count, err) || !seen.resize(n, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& r = rows.rows[i];
      if (r.count != 3 || r.divisor != 1 || !work.take(3 * count)) return false;
      for (size_t k = 0; k < count; ++k) {
        wide gap = wide(r.rhs) * scale;
        for (size_t j = r.first; j < r.first + 3; ++j) {
          const auto c = rows.coefficients[j];
          if (c.column >= bank.sites || (c.value != 1 && c.value != 2)) return false;
          gap -= wide(c.value) * samples[k * bank.sites + c.column];
        }
        gaps[i * count + k] = gap;
      }
    }
    wide total[width]{};
    for (size_t a = 0; a < slots; ++a) {
      size_t pick = a;
      if (a >= slots / 2) {
        if (!work.take(n * (count + 1))) return false;
        wide best{}, sum{};
        pick = SIZE_MAX;
        for (size_t i = slots / 2; i < n; ++i) {
          if (seen[i]) continue;
          wide low{}, value{};
          for (size_t k = 0; k < count; ++k) {
            const auto v = total[k] + gaps[i * count + k];
            if (!k || v < low) low = v;
            value += v;
          }
          if (pick == SIZE_MAX || low > best || (low == best && value > sum)) {
            pick = i;
            best = low;
            sum = value;
          }
        }
      }
      seen[pick] = 1;
      order[a] = pick;
      for (size_t k = 0; k < count; ++k) total[k] += gaps[pick * count + k];
    }
    return true;
  }
};


// An exploratory quota of 32 disjoint pairs, independent of the existing
// pair and triple allowances. Seed one piece with three contacted sites.
// Complete it with improving refinements drawn from the surrounding
// structure blocks, then offer the unused coordinates as its partner.
// Both halves are repriced from the original observations.
struct portable_menu {
  using wide = complement_menu::wide;
  static constexpr auto scale = complement_menu::scale;
  static constexpr size_t quota = 32;
  topology_bound_input input;
  const topology_structure_bank& structure;
  const wide_recipe& menu;
  complement_menu& covers;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  struct piece {
    topology_projected_block block{};
    uint64_t excess{};
    wide gap[complement_menu::width]{};
  };
  struct partition { piece a{}, b{}; wide score{}, total{}; };
  topology_weighted_bank basis{memory};
  buffer<size_t> owner{memory, true}, seeds{memory, true};
  buffer<partition> best{memory, true};
  portable_growth growth{input, memory, work, err};
  uint64_t tested{}, offered{}, widest{}, violated{};

  bool assess(piece& p) noexcept {
    auto& b = p.block;
    ++tested;
    if (!work.take(b.count * (b.count + covers.count + 1))) return false;
    uint64_t base{};
    for (size_t j = 0; j < b.count; ++j) {
      const auto s = b.sites[j];
      base += basis.singleton[s - 1];
      size_t k = j;
      while (k && b.sites[k - 1] > s) {
        b.sites[k] = b.sites[k - 1];
        --k;
      }
      b.sites[k] = s;
    }
    topology_counted_block computed{memory};
    uint64_t metric{};
    if (!count_topology_block(input, b.sites, b.count, memory, work, computed, err) ||
        !topology_structure_detail::metric_floor(computed, b.count, memory, work, metric, err))
      return false;
    const auto floor = metric > computed.lower ? metric : computed.lower;
    p.excess = floor > base ? floor - base : 0;
    for (size_t k = 0; k < covers.count; ++k) {
      auto gap = wide(p.excess) * scale;
      for (size_t j = 0; j < b.count; ++j)
        gap -= covers.samples[k * input.sites + b.sites[j] - 1];
      p.gap[k] = gap;
    }
    return true;
  }

  bool propose(size_t pos) noexcept {
    uint64_t pool[32]{};
    size_t n{};
    const auto add = [&](uint64_t id) noexcept {
      for (size_t j = 0; j < n; ++j) if (pool[j] == id) return;
      if (n < 32) pool[n++] = id;
    };
    const auto triple = [&](size_t i) noexcept {
      const auto& p = menu.primitives[seeds[i]];
      for (size_t k = 0; k < 3; ++k) add(menu.labels[p.first + p.index + k].block);
    };
    if (!work.take(3 * 32)) return false;
    triple(pos);
    if (n != 3) return fail(err, errc::invalid_graph, pos, "invalid contact anchor");
    for (size_t k = 0; k < 3; ++k) {
      const auto b = owner[pool[k] - 1];
      if (!b) continue;
      const auto& group = structure.blocks[b - 1].block;
      if (!work.take(32 * group.count)) return false;
      for (size_t j = 0; j < group.count; ++j) add(group.sites[j]);
    }
    // Unassigned sites cannot supply an owner. Include other contact
    // triples until both sides of the partition can have width four.
    for (size_t k = 1; n < 12 && k < seeds.size() && k <= 8; ++k) {
      if (!work.take(3 * 32)) return false;
      triple((pos + k) % seeds.size());
    }
    if (n < 8) return true;
    partition p{};
    wide high{};
    const auto cost = [&](size_t id) noexcept {
      return double(basis.singleton[id - 1]) + double(covers.samples[id - 1]) / scale;
    };
    const auto visit = [&](const topology_projected_block& b, size_t classes) noexcept {
      if (!work.take(b.count * (1 + covers.count))) return false;
      wide low{};
      for (size_t k = 0; k < covers.count; ++k) {
        wide gap = wide(classes - 1) * scale;
        for (size_t j = 0; j < b.count; ++j) {
          const auto id = b.sites[j] - 1;
          gap -= wide(basis.singleton[id]) * scale + covers.samples[k * input.sites + id];
        }
        if (!k || gap < low) low = gap;
      }
      if (!p.a.block.count || low > high) { high = low; p.a.block = b; }
      return true;
    };
    if (!growth.grow({{pool[0], pool[1], pool[2]}, 3}, pool, n, n - 4, cost, visit) ||
        !work.take(n * (p.a.block.count + 1))) return false;
    for (size_t j = 0; j < n; ++j) {
      bool used{};
      for (size_t i = 0; i < p.a.block.count; ++i) used |= p.a.block.sites[i] == pool[j];
      if (!used) p.b.block.sites[p.b.block.count++] = pool[j];
    }
    if (!assess(p.a) || !assess(p.b)) return false;
    if (!p.a.excess && !p.b.excess) return true;
    if (!work.take(covers.count + (best.size() + 1) * 32)) return false;
    for (size_t k = 0; k < covers.count; ++k) {
      const auto gap = p.a.gap[k] + p.b.gap[k];
      if (!k || gap < p.score) p.score = gap;
      p.total += gap;
    }
    size_t j = best.size();
    while (j && (best[j - 1].score < p.score ||
                 (best[j - 1].score == p.score && best[j - 1].total < p.total))) --j;
    if (j == quota) return true;
    if (best.size() < quota && !best.push({}, err)) return false;
    for (size_t i = best.size() - 1; i > j; --i) best[i] = best[i - 1];
    best[j] = p;
    return true;
  }

  bool run(wide_recipe& out) noexcept {
    if (!initialize_topology_weighted(input, basis, memory, work, err) ||
        !work.take(input.sites) || !owner.resize(input.sites, err) ||
        !work.take(structure.blocks.size()) || !work.take(menu.primitives.size()) ||
        !seeds.reserve(menu.primitives.size(), err) || !best.reserve(quota, err)) return false;
    for (size_t i = 0; i < structure.blocks.size(); ++i) {
      const auto& b = structure.blocks[i].block;
      if (b.count > topology_projected_block::capacity)
        return fail(err, errc::invalid_graph, i, "invalid contact block width");
      if (!work.take(b.count)) return false;
      for (size_t j = 0; j < b.count; ++j) {
        const auto id = b.sites[j];
        if (!id || id > input.sites || owner[id - 1])
          return fail(err, errc::invalid_graph, id, "invalid contact block owner");
        owner[id - 1] = i + 1;
      }
    }
    for (size_t i = 0; i < menu.primitives.size(); ++i) {
      const auto& p = menu.primitives[i];
      if (p.kind == hybrid_kind::shape && p.count == p.index + 3 && !seeds.push(i, err)) return false;
    }
    const size_t count = seeds.size() < 128 ? seeds.size() : 128;
    for (size_t i = 0; i < count; ++i)
      if (!propose(i * seeds.size() / count)) return false;
    if (!work.take(2 * quota * 33) || !out.primitives.reserve(2 * quota, err) ||
        !out.labels.reserve(2 * quota * 32, err)) return false;
    for (const auto& pair : best) {
      const piece* parts[]{&pair.a, &pair.b};
      for (auto p : parts) {
        if (!p->excess) continue;
        const auto& b = p->block;
        const auto first = out.labels.size();
        if (!out.primitives.push({hybrid_kind::connector, p->excess, first, b.count}, err)) return false;
        for (size_t j = 0; j < b.count; ++j)
          if (!out.labels.push({b.sites[j], 1}, err)) return false;
        ++offered;
        if (widest < b.count) widest = b.count;
        bool all = true;
        for (size_t k = 0; k < covers.count; ++k) all &= p->gap[k] > 0;
        violated += all;
      }
    }
    return true;
  }
};
bool append_panel(const wide_recipe& src, size_t i, wide_recipe& dst, topology_bound_meter& work, error& err) noexcept {
  auto p = src.primitives[i];
  const auto from = p.first;
  p.first = dst.labels.size();
  if (!work.take(p.count + 1)) return false;
  for (size_t j = 0; j < p.count; ++j)
    if (!dst.labels.push(src.labels[from + j], err)) return false;
  return dst.primitives.push(p, err);
}

bool mix_panels(topology_bound_input input, const topology_structure_bank& structure, const hybrid_bank& bank,
                const buffer<double>& live, const buffer<double>& forecast, size_t cap, uint64_t turn,
                bool complements, wide_recipe& menu, bridge_report& report, bridge_report& contacts,
                portfolio_report& stats, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  // Keep the entire earlier pair slate, including its order. Replace only
  // triple slots, with the historical projection allowance as a ceiling.
  wide_recipe selected{memory}, pool{memory};
  for (size_t i = 0; i < menu.primitives.size(); ++i) {
    if (!work.take()) return false;
    const auto& p = menu.primitives[i];
    if (p.count == p.index + 2 && !append_panel(menu, i, selected, work, err)) return false;
  }
  const auto pairs = selected.primitives.size();
  const auto slots = cap - pairs < 688 ? cap - pairs : 688;
  const auto before = work.used;
  const bool scanned = discover_bridge(input, forecast.data(), input.sites, complements && slots ? cap : slots,
                                       turn, memory, work, pool, contacts, err, true, &bank, true, &live);
  stats.contact_work += work.used - before;
  if (!scanned) return false;
  const auto n = pool.primitives.size();
  const auto take = n < slots ? n : slots;
  buffer<size_t> order{memory, true};
  if (!work.take(take) || !order.resize(take, err)) return false;
  bool reranked{};
  if (complements && take && n > take && bank.sites == input.sites) {
    // A speculative numerical action cannot consume the merge reserve.
    // If the opening cannot be repaired, prefer the direct prefix.
    topology_bound_meter meter{(work.limit - work.used) / 8 * 7};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    error local{};
    complement_menu search{bank, memory, meter, stats, local};
    const bool success = search.sample(live) && search.count >= 2 &&
                         search.rank(input, structure, pool, take, order);
    if (!settle_lease(work, meter)) return false;
    if (success) {
      reranked = true;
    } else if (local_limit(meter, local)) {
      report.truncated = true;
    } else if (meter.stop != topology_bound_stop::none || local.code != errc::none) {
      work.stop = meter.stop;
      err = local;
      return false;
    }
  }
  report.triples = take;
  report.weighted = 0;
  uint64_t changed{};
  for (size_t i = 0; i < take; ++i) {
    const auto j = reranked ? order[i] : i;
    if (!append_panel(pool, j, selected, work, err)) return false;
    const auto& p = pool.primitives[j];
    for (size_t k = p.index; k < p.count; ++k)
      report.weighted += pool.labels[p.first + k].tip == 2;
    changed += j >= take;
  }
  stats.mixed_changed += changed;
  if (reranked) stats.mixed_selected += take - take / 2;
  stats.mixed_pair_slots += pairs;
  stats.mixed_triple_slots += slots;
  stats.mixed_pool += n;
  report.truncated |= contacts.truncated;
  report.contrasts += contacts.contrasts;
  menu = static_cast<wide_recipe&&>(selected);
  return true;
}
} // namespace

bool extend_portfolio(wide_recipe& dst, const wide_recipe& batch, memory_budget& memory,
                      topology_bound_meter& work, error& err) noexcept {
  const auto n = dst.primitives.size(), count = batch.primitives.size();
  if (&dst == &batch || !batch.cuts.empty() || !batch.inputs.empty() || !batch.selection.empty())
    return fail(err, errc::invalid_graph, n, "invalid portfolio extension");
  if (!count) return true;
  if (n > SIZE_MAX / 2 || count > SIZE_MAX / 2 - n || dst.cuts.size() > SIZE_MAX - n - count)
    return fail(err, errc::overflow, n, "portfolio index overflow");
  struct rollback {
    wide_recipe& dst;
    size_t rows{dst.primitives.size()}, labels{dst.labels.size()};
    bool done{};
    ~rollback() {
      if (done) return;
      error unused{};
      dst.primitives.resize(rows, unused);
      dst.labels.resize(labels, unused);
    }
  } restore{dst};

  // Match wide.cpp's ordered-label comparison. Shape and incidence rows
  // can share an index and extent, so include the primitive kind too.
  const size_t slots = 2 * (n + count);
  buffer<size_t> seen{memory, true};
  if (!work.take(slots) || !seen.resize(slots, err)) return false;
  for (size_t i = 0; i < n + count; ++i) {
    if (!work.take()) return false;
    const auto& src = i < n ? dst : batch;
    auto p = src.primitives[i < n ? i : i - n];
    if (p.kind != hybrid_kind::incidence && p.kind != hybrid_kind::shape &&
        p.kind != hybrid_kind::connector) {
      if (i < n) continue;
      return fail(err, errc::invalid_graph, i, "unsupported portfolio primitive");
    }
    if (!p.count || p.first > src.labels.size() || p.count > src.labels.size() - p.first)
      return fail(err, errc::invalid_graph, i, "invalid portfolio extent");
    if (!work.take(p.count)) return false;
    const auto* labels = src.labels.data() + p.first;
    auto hash = p.index ^ uint64_t(p.kind);
    for (size_t j = 0; j < p.count; ++j)
      hash = ((hash * 1000003 + labels[j].block) * 1000033) ^ labels[j].tip;
    size_t k = hash % slots;
    while (seen[k]) {
      if (!work.take()) return false;
      const auto& prev = dst.primitives[seen[k] - 1];
      if (p.kind == prev.kind && p.index == prev.index && p.count == prev.count) {
        if (!work.take(p.count)) return false;
        size_t j{};
        for (; j < p.count; ++j) {
          const auto& v = dst.labels[prev.first + j];
          if (v.block != labels[j].block || v.tip != labels[j].tip) break;
        }
        if (j == p.count) break;
      }
      k = (k + 1) % slots;
    }
    if (seen[k]) continue;
    if (i < n) {
      seen[k] = i + 1;
      continue;
    }
    if (!work.take(p.count)) return false;
    p.first = dst.labels.size();
    for (size_t j = 0; j < p.count; ++j)
      if (!dst.labels.push(labels[j], err)) return false;
    if (!dst.primitives.push(p, err)) return false;
    seen[k] = dst.primitives.size();
  }
  if (!work.take(dst.selection.size()) || !work.take(dst.selection.size())) return false;
  for (const auto& k : dst.selection)
    if (k.row >= n + dst.cuts.size())
      return fail(err, errc::invalid_graph, k.row, "invalid portfolio selection");
  const auto delta = dst.primitives.size() - n;
  for (auto& k : dst.selection)
    if (k.row >= n) k.row += delta;
  restore.done = true;
  return true;
}

bool direct_incidence(const hybrid_bank& bank, const buffer<double>& prices, const hybrid_bank& proposals,
                      buffer<uint8_t>& keep, memory_budget& memory, topology_bound_meter& work,
                      error& err, bool violations_only) noexcept {
  if (bank.columns != proposals.columns || bank.sites != proposals.sites)
    return fail(err, errc::invalid_graph, proposals.columns, "incidence price layout changed");
  portfolio_report audit{};
  complement_menu advice{bank, memory, work, audit, err};
  if (!advice.prepare(prices)) {
    if (err.code != errc::none || work.stop != topology_bound_stop::none) return false;
    return fail(err, errc::invalid_graph, 0, "could not check incidence nomination prices");
  }
  const auto n = proposals.rows.size();
  if (!work.take(n) || !keep.resize(n, err)) return false;
  using wide = complement_menu::wide;
  struct score { wide deficit; size_t index; };
  score top[64]{};
  size_t used{};
  for (size_t i = 0; i < n; ++i) {
    keep[i] = 0;
    const auto& row = proposals.rows[i];
    if (!row.count || row.divisor != 1 || row.first > proposals.coefficients.size() ||
        row.count > proposals.coefficients.size() - row.first)
      return fail(err, errc::invalid_graph, i, "invalid incidence nomination");
    if (!work.take(row.count) || !work.take(used + 1)) return false;
    wide gap = wide(row.rhs) * complement_menu::scale;
    for (size_t j = 0; j < row.count; ++j) {
      const auto [column, coefficient] = proposals.coefficients[row.first + j];
      if (column < bank.sites || column >= bank.columns || coefficient != 1)
        return fail(err, errc::invalid_graph, i, "invalid incidence nomination cell");
      gap -= advice.prices[column];
    }
    if (violations_only) {
      keep[i] = gap > 0;
      continue;
    }
    if (used == 64 && gap <= top[63].deficit) continue;
    size_t pos = used == 64 ? 63 : used++;
    while (pos && gap > top[pos - 1].deficit) {
      top[pos] = top[pos - 1];
      --pos;
    }
    top[pos] = {gap, i};
  }
  if (!work.take(used)) return false;
  for (size_t i = 0; i < used; ++i) keep[top[i].index] = 1;
  return true;
}

bool portfolio_search::release_due(const hybrid_packing& p) noexcept {
  if (!p.denominator) return false;
  const auto left = __uint128_t(p.numerator) * release_d;
  const auto right = __uint128_t(release_n) * p.denominator;
  // The caller has already elected to change producers. Try immediately,
  // then wait for two fits with no new ceiling and at most 1/16 gain.
  const bool first = !release_d;
  if (!first && p.lower <= release_lower &&
      (left <= right || left - right <= __uint128_t(p.denominator) * release_d / 16))
    ++release_quiet;
  else release_quiet = 0;
  release_n = p.numerator;
  release_d = p.denominator;
  release_lower = p.lower;
  if (!first && release_quiet < 2) return false;
  release_quiet = 0;
  return true;
}

bool portfolio_search::release(topology_bound_input input, const hybrid_bank& bank, wide_recipe& rows,
                               const buffer<double>& prices, portfolio_report& stats,
                               topology_bound_meter& work, error& err) noexcept {
  ++stats.release_calls;
  const auto start = work.used, room = (work.limit - work.used) / 8;
  topology_bound_meter meter{room < 500'000'000 ? room : 500'000'000};
  meter.cancellation = work.cancellation;
  meter.deadline_ns = work.deadline_ns;
  wide_recipe menu{memory};
  buffer<topology_weight_selection> slate{memory, true};
  error local{};
  const bool ok = release_search{input, bank, rows, prices, stats, memory, meter, local}.run(menu, slate);
  stats.release_work += meter.used;
  if (!settle_lease(work, meter)) return false;
  if (!ok) {
    if (local_limit(meter, local)) {
      ++stats.release_limited;
      return true;
    }
    err = local;
    return false;
  }
  if (menu.primitives.empty()) return true;
  const auto first = rows.primitives.size();
  if (!extend_portfolio(rows, menu, memory, work, err)) return false;
  if (first < rows.primitives.size()) {
    rows.selection = static_cast<buffer<topology_weight_selection>&&>(slate);
    nominees.clear();
    if (!admitted(rows, first, stats, work, err)) return false;
    ++stats.release_added;
  }
  stats.release_work += work.used - start - meter.used;
  return true;
}

bool portfolio_search::generate(topology_bound_input input, const topology_structure_bank& structure,
                                const hybrid_bank& bank, const wide_recipe& rows, const buffer<double>& prices,
                                const buffer<double>& point, uint64_t pass, widen_limits limits,
                                wide_recipe& out, portfolio_report& stats, topology_bound_meter& work,
                                error& err, bool bootstrap, const counter_points* hints, bool contacts,
                                bool mixed, bool complements, bool incidence_only) noexcept {
  out = wide_recipe{memory};
  nominees.clear();
  if (((contacts || mixed) && !hints) || (contacts && mixed) || (complements && !mixed) ||
      ((dual_shapes || star_shapes || compact || repeated || weighted) &&
       (contacts || mixed || incidence_only || portable)) ||
      (dual_shapes && (star_shapes || compact || repeated || weighted)) ||
      (portable && (!complements || incidence_only)))
    return fail(err, errc::malformed, pass, "invalid projection policy");
  if (prices.size() < input.sites || (!point.empty() && point.size() < input.sites) ||
      (!previous.empty() && previous.size() != input.sites))
    return fail(err, errc::malformed, prices.size(), "missing portfolio prices");
  ++stats.rounds;
  const auto start = work.used;
  buffer<hybrid_primitive> active{memory, true};
  if (!visit_paid(rows, work, err, [&](size_t i, bool ingredient) noexcept {
        const auto& p = rows.primitives[i];
        if (p.kind != hybrid_kind::incidence) return true;
        stats.ingredients += ingredient;
        return active.push(p, err);
      })) return false;

  // Lease the generators independently. A large rank graph must not
  // consume the LP refit or either of the projection searches.
  const auto room = work.limit - work.used;
  const auto grant = [](uint64_t left, uint64_t maximum) { return left < maximum ? left : maximum; };
  const auto settle = [&](bool ok, const topology_bound_meter& meter, const error& local) noexcept {
    if (!settle_lease(work, meter)) return false;
    if (ok) return true;
    if (local_limit(meter, local)) {
      ++stats.limited;
      return true;
    }
    err = local;
    return false;
  };
  if ((compact || (!star_shapes && !repeated && !weighted)) && room >= 100'000) {
    topology_bound_meter meter{grant(room / 8, 900'000'000)};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    error local{};
    widen_batch batch{memory};
    frontier.bootstrap = bootstrap;
    limits.pass = pass;
    limits.compact = limits.compact || compact;
    limits.stratified = limits.broad = true;
    const auto ok = discover_widen(input, structure, prices.data(), prices.size(), active.data(), active.size(),
                                   rows.labels.data(), rows.labels.size(), limits, memory, meter, batch,
                                   local, &frontier);
    if (!settle(ok, meter, local)) return false;
    stats.limited += batch.truncated;
    stats.parents = frontier.parents.size();
    stats.groups += batch.groups;
    stats.compact_groups += batch.compact_groups;
    stats.compact_added += batch.compact_added;
    stats.wide_groups += batch.wide_groups;
    stats.productive_groups += batch.productive_groups;
    stats.extensions += batch.extensions;
    stats.glues += batch.glues;
    stats.doubles += batch.doubles;
    stats.circuits += batch.circuits;
    stats.incidence_offered += batch.rows.size();
    out.primitives = static_cast<buffer<hybrid_primitive>&&>(batch.rows);
    out.labels = static_cast<buffer<hybrid_label>&&>(batch.labels);
  }
  const auto after = work.used;
  stats.incidence_work += after - start;
  if (incidence_only || (compact && !repeated && !weighted && !star_shapes)) return true;

  // One independent menu uses the live LP. The second follows a checked
  // integer challenger when available, otherwise the previous fit. This
  // lets a new price vector expose a row missed on the preceding sweep.
  // Both are compared to the same bank before any new row enters the LP.
  buffer<topology_bound_column> eligible{memory, true};
  const auto scan = [&](const buffer<double>& cover, uint64_t turn, uint64_t budget, uint64_t cap,
                        bool challenger, bridge_menu mode = bridge_menu::standard,
                        hybrid_bank* scratch = nullptr) noexcept {
    if (budget < 65'536 || cover.empty()) return true;
    topology_bound_meter meter{budget};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    wide_recipe menu{memory};
    bridge_report report{};
    error local{};
    auto view = input;
    if (!eligible.empty()) view.columns = eligible.data();
    buffer<topology_bound_column> small{memory, true};
    if (mode == bridge_menu::repeated) {
      // Small structural blocks can leave shared contrasts spanning
      // several groups. Mask the rest without renumbering sites or tips.
      if (!input.columns) return fail(err, errc::malformed, pass, "missing projection columns");
      if (!meter.take(input.sites) || !small.resize(input.sites, local)) return settle(false, meter, local);
      for (size_t j = 0; j < input.sites; ++j) small[j] = {nullptr, 0, input.columns[j].reference_mask};
      for (const auto& group : structure.blocks) {
        const auto& b = group.block;
        if (!meter.take(1 + b.count)) return settle(false, meter, local);
        if (b.count > 4) continue;
        for (size_t j = 0; j < b.count; ++j) {
          const auto site = b.sites[j];
          if (!site || site > input.sites)
            return fail(err, errc::malformed, site, "foreign projection block site");
          const auto& c = input.columns[site - 1];
          if (c.size <= 8) small[site - 1] = c;
        }
      }
      view.columns = small.data();
    }
    const auto ok = discover_bridge(view, cover.data(), cover.size(), cap, turn, memory, meter, menu,
                                    report, local, true, &bank, false, nullptr, mode, scratch);
    if (!settle(ok, meter, local)) return false;
    if (!ok) return true;
    if (mode != bridge_menu::standard) {
      ++stats.dual_scans;
      stats.dual_candidates += report.candidates;
      if (mode == bridge_menu::extensions) stats.dual_guards += report.candidates;
    }
    if (challenger) ++stats.challenger_scans;
    else ++stats.fractional_scans;
    stats.limited += report.truncated;
    stats.contrasts += report.contrasts;
    stats.shape_offered += menu.primitives.size();
    stats.triples += report.triples;
    stats.weighted += report.weighted;
    stats.four += report.four;
    stats.five += report.five;
    stats.six += report.six;
    stats.near += report.near;
    return append_shapes(out, menu, work, err);
  };
  const auto cap = room >= 4'000'000'000 ? 512u : room >= 500'000'000 ? 160u : 48u;
  if (star_shapes) {
    if (!scan(prices, pass, grant(room / 8, 700'000'000), 2 * cap, false, bridge_menu::stars)) return false;
  }
  if (repeated && !scan(prices, pass, grant((work.limit - work.used) / 8, 300'000'000),
                        3 * cap, false, bridge_menu::repeated)) return false;
  if (dual_shapes || weighted) {
    // Both branches see the same bank. Alternate the cheap guard
    // neighborhood between live and integer prices across refits.
    buffer<double> alternate{memory, true};
    if (point.empty()) {
      if (hints && hints->count) {
        const auto n = input.sites;
        if (hints->count > 64 || hints->sites != n || hints->stride < n ||
            hints->stride > SIZE_MAX / hints->count || hints->coordinates.size() != hints->stride * hints->count)
          return fail(err, errc::invalid_graph, hints->count, "invalid dual projection hints");
        if (!work.take(n) || !alternate.resize(n, err)) return false;
        const auto start = pass % hints->count * hints->stride;
        for (size_t j = 0; j < n; ++j) alternate[j] = hints->coordinates[start + j];
      } else if (bank.sites == input.sites &&
                 !integer_prices(bank, prices, pass, memory, work, alternate, err)) return false;
    }
    const bool integer = !point.empty() || !alternate.empty();
    const auto& other = !point.empty() ? point : !alternate.empty() ? alternate :
                        previous.empty() ? prices : previous;
    stats.hint_vectors += integer;
    buffer<double> balanced{memory, true};
    hybrid_bank scratch{memory};
    if (weighted && !weight_blocks(input, structure, other, balanced, eligible, scratch, work, err)) return false;
    const auto& second = weighted ? balanced : other;
    const auto budget = grant((work.limit - work.used) / 12, 700'000'000);
    const auto policy = weighted ? bridge_menu::weighted : bridge_menu::contrasts;
    const auto main = weighted ? grant((work.limit - work.used) / 6, 6'000'000'000) : budget;
    if (!scan(prices, pass, main, weighted ? 6 * cap : cap, false, policy, weighted ? &scratch : nullptr) ||
        !scan(second, pass + 43, budget, weighted ? cap / 2 : cap, integer, policy) ||
        !scan(pass % 2 ? prices : second, pass + 79, budget / 2, weighted ? cap / 2 : cap / 4,
              !(pass % 2) && integer, bridge_menu::extensions)) return false;
  } else if (!star_shapes && !repeated &&
             (!scan(prices, pass, grant(room / 10, 800'000'000), cap, false) ||
              !scan(point.empty() ? previous : point, pass + 43, grant(room / 16, 500'000'000),
                    cap / 2, !point.empty()))) return false;
  if (hints && !dual_shapes && !star_shapes && !repeated && !weighted) {
    const auto began = work.used;
    // Occurrence coordinates belong to the old partition. Retain only
    // site prices and never treat these vectors as surviving assignments.
    const auto n = input.sites;
    if (!inherited_count && hints->count) {
      if (hints->count > 64 || hints->sites != n || hints->stride < n ||
          hints->stride > SIZE_MAX / hints->count || hints->coordinates.size() != hints->stride * hints->count)
        return fail(err, errc::invalid_graph, hints->count, "invalid projection hints");
      if (!work.take(n * hints->count) || !inherited.resize(n * hints->count, err)) return false;
      for (size_t i = 0; i < hints->count; ++i)
        for (size_t j = 0; j < n; ++j) inherited[i * n + j] = hints->coordinates[i * hints->stride + j];
      stats.hint_vectors = inherited_count = hints->count;
    }
    if (inherited_count && n != inherited.size() / inherited_count)
      return fail(err, errc::invalid_graph, n, "projection site count changed");
    buffer<double> forecast{memory, true};
    if (!work.take(n) || !forecast.resize(n, err) || !work.take(inherited.size())) return false;
    const auto turn = stats.rounds - 1;
    for (size_t j = 0; j < n; ++j) {
      if (!inherited_count) {
        forecast[j] = previous.empty() ? prices[j] : (previous[j] + prices[j]) / 2;
        continue;
      }
      double sum{};
      for (size_t i = 0; i < inherited_count; ++i) sum += inherited[i * n + j];
      const auto mean = sum / inherited_count;
      // Start with a consensus. On later passes give one rotating
      // individual extra weight without discarding the other hints.
      forecast[j] = !turn ? mean : (mean + inherited[(turn - 1) % inherited_count * n + j]) / 2;
    }
    const auto budget = grant((work.limit - work.used) / 8, 1'600'000'000);
    topology_bound_meter meter{budget};
    meter.cancellation = work.cancellation;
    meter.deadline_ns = work.deadline_ns;
    wide_recipe menu{memory};
    bridge_report report{};
    error local{};
    auto ok = discover_bridge(input, forecast.data(), n, 4 * cap, pass + 79, memory, meter, menu,
                              report, local, true, &bank, true, contacts ? &prices : nullptr);
    bridge_report extra{};
    if (mixed && ok) {
      const auto before = meter.used;
      const auto original = report;
      ok = mix_panels(input, structure, bank, prices, forecast, 4 * cap, pass + 79, complements,
                      menu, report, extra, stats, memory, meter, local);
      stats.mixed_work += meter.used - before;
      // The mixed sweep stages its replacements separately. A local
      // exhaustion can safely fall back to the entire original menu.
      if (!ok && local_limit(meter, local)) {
        report = original;
        report.truncated = true;
        stats.mixed_pair_slots += original.pairs;
        ok = true;
      }
    }
    if (!settle(ok, meter, local)) return false;
    if (contacts || mixed) {
      const auto& scan = contacts ? report : extra;
      if (contacts) stats.contact_work += meter.used;
      stats.contact_edges += scan.edges;
      stats.contact_rare += scan.rare;
      stats.contact_anchors += scan.anchors;
      stats.contact_wedges += scan.wedges;
      stats.contact_facets += scan.facets;
      stats.contact_alternate += scan.alternate;
      stats.contact_consensus += scan.consensus;
      stats.contact_finalists += scan.finalists;
      stats.contact_emitted += scan.triples;
    }
    stats.hint_limited += !ok || report.truncated;
    if (ok) {
      ++stats.hint_scans;
      stats.hint_offered += menu.primitives.size();
      stats.hint_triples += report.triples;
      stats.hint_weighted += report.weighted;
      stats.hint_pairs += report.pairs;
      stats.contrasts += report.contrasts;
      stats.shape_offered += menu.primitives.size();
      stats.triples += report.triples;
      stats.weighted += report.weighted;
      stats.limited += report.truncated;
      if (out.primitives.size() > SIZE_MAX / 2 || menu.primitives.size() > SIZE_MAX / 2 - out.primitives.size())
        return fail(err, errc::overflow, out.primitives.size(), "projection table overflow");
      const auto slots = 2 * (out.primitives.size() + menu.primitives.size());
      if (!work.take(slots) || !nominees.resize(slots, err)) return false;
      support* slot{};
      for (const auto& p : out.primitives)
        if (!work.take() || !support_slot(nominees, out, p, slot, work, err)) return false;
      for (const auto& p : menu.primitives)
        if (!work.take() || !support_slot(nominees, menu, p, slot, work, err, true)) return false;
      if (!work.take(slots)) return false;
      for (const auto& k : nominees) stats.hint_novel += k.hint;
      if (!append_shapes(out, menu, work, err)) return false;
      if (portable && report.triples && bank.sites == input.sites) {
        // Keep the entire mixed menu on a resource miss. A separately
        // metered panel avoids consuming its scan allowance.
        topology_bound_meter lease{grant((work.limit - work.used) / 8, 1'600'000'000)};
        lease.cancellation = work.cancellation;
        lease.deadline_ns = work.deadline_ns;
        portfolio_report scratch{};
        error failure{};
        complement_menu covers{bank, memory, lease, scratch, failure};
        portable_menu proposal{input, structure, menu, covers, memory, lease, failure};
        wide_recipe batch{memory};
        const auto ready = covers.sample(prices) && covers.count && proposal.run(batch);
        stats.portable_work += lease.used;
        stats.portable_tested += proposal.tested;
        stats.portable_limited += !ready;
        if (!settle(ready || (lease.stop == topology_bound_stop::none && failure.code == errc::none),
                    lease, failure)) return false;
        if (ready) {
          if (!append_shapes(out, batch, work, err)) return false;
          stats.portable_offered += proposal.offered;
          stats.portable_violations += proposal.violated;
          if (stats.portable_width < proposal.widest) stats.portable_width = proposal.widest;
        }
      }
    }
    stats.hint_work += work.used - began;
  }
  if (!work.take(input.sites) || !previous.resize(input.sites, err)) return false;
  for (size_t i = 0; i < input.sites; ++i) previous[i] = prices[i];
  stats.shape_work += work.used - after;
  return true;
}

bool portfolio_search::admitted(const wide_recipe& rows, size_t first, portfolio_report& stats,
                                topology_bound_meter& work, error& err) noexcept {
  const auto n = rows.primitives.size();
  if (first > n) return fail(err, errc::invalid_graph, first, "invalid portfolio admission");
  if (!work.take(n) || !history.resize(n, err)) return false;
  for (size_t i = first; i < n; ++i) {
    const auto& p = rows.primitives[i];
    auto& a = history[i];
    a = {stats.refits + 1};
    if (portable && p.kind == hybrid_kind::connector) continue;
    if (p.kind == hybrid_kind::shape) {
      support* slot{};
      if (!support_slot(nominees, rows, p, slot, work, err)) return false;
      a.hint = slot && slot->hint;
      ++stats.shape_added;
      continue;
    }
    // Generated incidence labels are ordered by block, then genotype.
    if (p.kind != hybrid_kind::incidence || p.first > rows.labels.size() ||
        p.count > rows.labels.size() - p.first)
      return fail(err, errc::invalid_graph, i, "unknown portfolio admission");
    if (!work.take(p.count)) return false;
    size_t width{};
    for (size_t j = 0; j < p.count; ++j)
      width += !j || rows.labels[p.first + j].block != rows.labels[p.first + j - 1].block;
    ++stats.incidence_added;
    a.wide = width >= 8;
    stats.wide_added += a.wide;
  }
  return true;
}

bool portfolio_search::observe(const wide_recipe& rows, portfolio_report& stats,
                               topology_bound_meter& work, error& err) noexcept {
  if (history.size() != rows.primitives.size())
    return fail(err, errc::invalid_graph, history.size(), "lost portfolio admission");
  ++stats.refits;
  return visit_paid(rows, work, err, [&](size_t i, bool) noexcept {
    auto& a = history[i];
    if (a.first && !a.paid) {
      stats.wide_paid += a.wide;
      stats.shape_paid += rows.primitives[i].kind == hybrid_kind::shape;
      stats.portable_paid += portable && rows.primitives[i].kind == hybrid_kind::connector;
      stats.hint_paid += a.hint;
      stats.late_paid += a.first < stats.refits;
      a.paid = true;
    }
    return true;
  });
}

} // namespace matsen::larch3::topology_receipt_detail
