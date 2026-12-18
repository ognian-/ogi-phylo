#include "topology_certify_rotate.hpp"
#include "topology_certify_meter.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_dependencies.hpp"
#include "topology_certify_rotate_growth.hpp"

#include <ogi/io/text_output.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t panel_size = 24, choices = 4;
constexpr size_t width = topology_projected_block::capacity;
constexpr double epsilon = 1e-7;
constexpr uint64_t scale = 1'000'000;
static_assert(panel_size <= 32);

uint64_t mix(uint64_t a) noexcept {
  a ^= a >> 30;
  a *= 0xbf58476d1ce4e5b9ULL;
  a ^= a >> 27;
  a *= 0x94d049bb133111ebULL;
  return a ^ (a >> 31);
}

struct choice {
  size_t lane{};
  double price{}, value{};
};

struct candidate {
  size_t block{}, first{}, count{};
  double paid{}, peak{}, value{};
  choice sites[choices]{};
  bool used{};
};

struct swap_offer {
  size_t a{}, b{}, left{}, right{};
  double split{}, value{};
  uint64_t debit{};
  bool preserves{};
};

struct slot {
  uint64_t word{};
  size_t epoch{};
};

// Site-only inequalities survive transfer in both directions. Use just
// the observations to derive the debit. Neither a bridge nor a historical
// occurrence index from the other partition is a legitimate substitute.
struct connectors {
  topology_bound_input input;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  wide_recipe& out;
  topology_weighted_bank basis{memory};

  bool add(topology_projected_block block) noexcept {
    const auto n = block.count;
    if (n < 2) return true;
    if (!work.take(n * n + n)) return false;
    uint64_t base{};
    for (size_t j = 0; j < n; ++j) {
      const auto s = block.sites[j];
      if (!s || s > input.sites)
        return fail(err, errc::malformed, s, "unknown connector site");
      base += basis.singleton[s - 1];
      auto k = j;
      while (k && block.sites[k - 1] > s) {
        block.sites[k] = block.sites[k - 1];
        --k;
      }
      if (k && block.sites[k - 1] == s)
        return fail(err, errc::malformed, s, "repeated connector site");
      block.sites[k] = s;
    }
    topology_counted_block computed{memory};
    uint64_t metric{};
    if (!count_topology_block(input, block.sites, n, memory, work, computed, err) ||
        !topology_structure_detail::metric_floor(computed, n, memory, work, metric, err))
      return false;
    const auto floor = metric > computed.lower ? metric : computed.lower;
    if (floor <= base) return true;
    if (!work.take(out.primitives.size())) return false;
    for (const auto& p : out.primitives) {
      if (!is_projection(p.kind) || p.count != n || p.index < floor - base) continue;
      if (p.first > out.labels.size() || p.count > out.labels.size() - p.first)
        return fail(err, errc::malformed, p.first, "invalid connector labels");
      if (!work.take(n)) return false;
      size_t j{};
      while (j < n && out.labels[p.first + j].block == block.sites[j] &&
             out.labels[p.first + j].tip == 1) ++j;
      if (j == n) return true;
    }
    const auto first = out.labels.size();
    if (!work.take(n + 1)) return false;
    for (size_t k = 0; k < n; ++k)
      if ((out.labels.size() == out.labels.capacity() && !work.take(out.labels.size())) ||
          !out.labels.push({block.sites[k], 1}, err)) return false;
    return (out.primitives.size() < out.primitives.capacity() || work.take(out.primitives.size())) &&
           out.primitives.push({hybrid_kind::connector, floor - base, first, n}, err);
  }

  bool expand(const topology_projected_block& a, const topology_projected_block& b,
              const size_t* lane, rotation_report* report) noexcept {
    portable_growth growth{input, memory, work, err};
    // Both entering coordinates must occur on every chain. Alternate
    // which block gets priority on a tie. Try a retained pair as a
    // second seed when there is freedom to cross the partition.
    for (size_t t = 0; t < 4; ++t) {
      if (t >= 2 && (a.count < 2 || b.count < 2)) break;
      if (!work.take(a.count + b.count + 4)) return false;
      uint64_t choices[2 * width]{};
      size_t n{};
      topology_projected_block seed{{a.sites[lane[0]], b.sites[lane[1]]}, 2};
      for (size_t i = 0; i < 2; ++i) {
        const auto side = (t + i) % 2;
        const auto& group = side ? b : a;
        const auto from = lane[side];
        if (t >= 2) seed.sites[seed.count++] = group.sites[(from + 1 + (t % 2) * (group.count - 2)) % group.count];
        for (size_t j = 1; j < group.count; ++j)
          choices[n++] = group.sites[(from + j) % group.count];
      }
      const auto offer = [&](const topology_projected_block& p, size_t) noexcept {
        if (p.count != 4 && p.count != 8 && p.count != 12 && p.count != 16 &&
            p.count != 24 && p.count != 32) return true;
        if (report) ++report->portable_tested;
        const auto before = out.primitives.size();
        if (!add(p)) return false;
        if (report && before != out.primitives.size()) {
          ++report->portable_offered;
          if (report->portable_width < p.count) report->portable_width = p.count;
        }
        return true;
      };
      if (!offer(seed, 0) || !growth.grow(seed, choices, n, width,
              [&](size_t id) noexcept { return double(basis.singleton[id - 1]); }, offer)) return false;
    }
    return true;
  }

  bool make(const topology_structure_bank& original, const topology_structure_bank& fresh,
            size_t& forward, bool portable, size_t& direct, rotation_report* report = nullptr) noexcept {
    if (!original.available || !fresh.available || original.blocks.size() != fresh.blocks.size() ||
        !out.cuts.empty() || !out.inputs.empty() || !out.selection.empty())
      return fail(err, errc::malformed, 0, "rotation connectors require a fresh menu");
    size_t index[2]{}, lane[2]{}, changed{};
    if (!work.take(original.blocks.size())) return false;
    for (size_t i = 0; i < original.blocks.size(); ++i) {
      const auto& a = original.blocks[i].block;
      const auto& b = fresh.blocks[i].block;
      if (!a.count || a.count > width || a.count != b.count)
        return fail(err, errc::malformed, i, "rotation connector width changed");
      if (!work.take(a.count)) return false;
      for (size_t j = 0; j < a.count; ++j) {
        if (a.sites[j] == b.sites[j]) continue;
        if (changed >= 2 || (changed && index[0] == i))
          return fail(err, errc::malformed, i, "rotation is not a single exchange");
        index[changed] = i;
        lane[changed++] = j;
      }
    }
    if (changed != 2 || original.blocks[index[0]].block.sites[lane[0]] !=
                            fresh.blocks[index[1]].block.sites[lane[1]] ||
        original.blocks[index[1]].block.sites[lane[1]] != fresh.blocks[index[0]].block.sites[lane[0]])
      return fail(err, errc::malformed, changed, "missing exchanged connector sites");
    if (!initialize_topology_weighted(input, basis, memory, work, err)) return false;
    for (size_t t = 0; t < 2; ++t) {
      const auto& b = fresh.blocks[index[t]].block;
      if (!add(b) || !work.take(b.count)) return false;
      // Each incoming lane induces pairs and a cyclic sequence of triples
      // with retained lanes. Large blocks also offer four near-full rows.
      const auto entering = b.sites[lane[t]];
      for (size_t j = 1; j < b.count; ++j) {
        const auto k = (lane[t] + j) % b.count;
        if (b.count > 2 && !add({{entering, b.sites[k]}, 2})) return false;
        if (b.count > 3) {
          const auto l = (lane[t] + j % (b.count - 1) + 1) % b.count;
          if (!add({{entering, b.sites[k], b.sites[l]}, 3})) return false;
        }
        if (b.count > 4 && j <= 4) {
          auto drop = b;
          drop.sites[k] = drop.sites[--drop.count];
          if (!add(drop)) return false;
        }
      }
    }
    direct = out.primitives.size();
    if (portable) {
      const auto start = work.used;
      const auto ok = expand(fresh.blocks[index[0]].block, fresh.blocks[index[1]].block, lane, report);
      if (report) report->portable_work += work.used - start;
      if (!ok) return false;
    }
    forward = out.primitives.size();
    // The displaced original floors are available for recovery only.
    return add(original.blocks[index[0]].block) && add(original.blocks[index[1]].block);
  }
};

struct probe {
  uint64_t rows{}, paid{}, n{}, d{}, rescue_n{}, rescue_d{};
  bool gain{}, tie{}, recovered{};
};

bool at_least(uint64_t a, uint64_t b, uint64_t c, uint64_t d) noexcept {
  return __uint128_t(a) * d >= __uint128_t(c) * b;
}

struct search {
  topology_bound_input input;
  const topology_structure_bank& original;
  const hybrid_bank& bank;
  const buffer<double>& prices;
  uint64_t seed;
  memory_budget& memory;
  topology_bound_meter& work;
  rotation_report& report;
  error& err;
  const rotation_costs* costs;
  size_t names{}, epoch{}, count{};
  uint64_t parent_n{};
  candidate panel[panel_size]{};
  buffer<double> site{memory, true};
  buffer<uint64_t> words{memory, true};
  buffer<size_t> occurrence{memory, true}, first{memory, true};
  buffer<slot> seen{memory, true};
  buffer<swap_offer> offers{memory, true};

  double tie(uint64_t key) const noexcept {
    return double(mix(seed ^ mix(key)) >> 32) / 4294967296.0;
  }

  const topology_structure_block& row(size_t i) const noexcept {
    return original.blocks[panel[i].block];
  }

  bool collect() noexcept {
    if (!input.sites || !input.columns || !input.leaves || input.leaves >= SIZE_MAX ||
        input.sites != bank.sites || prices.size() != bank.columns || !original.available ||
        original.blocks.empty() || bank.columns < input.sites)
      return fail(err, errc::malformed, bank.columns, "invalid rotation domain");
    if (!work.take(prices.size())) return false;
    for (double x : prices)
      if (!__builtin_isfinite(x) || x > 1e15 || x < -1e15)
        return fail(err, errc::malformed, 0, "invalid rotation price");
    names = size_t(input.leaves) + 1;
    buffer<uint8_t> taken{memory, true};
    if (!work.take(input.sites) || !site.resize(input.sites, err) ||
        !work.take(input.sites) || !taken.resize(input.sites, err)) return false;
    size_t off = input.sites;
    for (size_t i = 0; i < original.blocks.size(); ++i) {
      const auto& r = original.blocks[i];
      if (!r.block.count || r.block.count > width || !r.distinct || r.distinct > names ||
          r.distinct > bank.columns - off)
        return fail(err, errc::malformed, i, "invalid rotation block");
      candidate item{.block = i, .first = off};
      if (!work.take(1 + r.block.count + r.distinct)) return false;
      for (size_t j = 0; j < r.block.count; ++j) {
        const auto id = r.block.sites[j];
        if (!id || id > input.sites || taken[id - 1])
          return fail(err, errc::malformed, id, "invalid rotation site");
        taken[id - 1] = 1;
        const auto& col = input.columns[id - 1];
        if (col.size > input.leaves || (col.size && !col.deviations))
          return fail(err, errc::malformed, id, "invalid rotation observations");
        unsigned states = col.reference_mask;
        if (!work.take(col.size)) return false;
        for (size_t t = 0; t < col.size; ++t) states |= col.deviations[t].mask;
        const double x = prices[id - 1];
        site[id - 1] = double(__builtin_popcount(states) - 1) + (x > 0 ? x : 0);
        item.paid += site[id - 1];
      }
      double mass{};
      for (size_t j = 0; j < r.distinct; ++j) {
        const auto x = prices[off++];
        if (x > item.peak) item.peak = x;
        if (x > 0) mass += x;
      }
      // The bridge spends the excess above the structural floor on
      // occurrence columns. Prefer concentrated spending or a loose
      // bridge. Keep a seeded fringe even on a degenerate price face.
      const double slack = item.paid - double(r.lower) - mass;
      if (item.peak > epsilon) report.peak_sites += r.block.count;
      if (item.peak > epsilon || slack > epsilon) ++report.disputed;
      item.value = item.peak / (1 + mass) + mass / (4 + mass) +
                   (slack > 0 ? slack / (1 + slack) : 0) +
                   (r.block.count > 1 ? 3.5 : 0) + 0.25 * tie(i);
      if (!work.take(count + 1)) return false;
      size_t at = count;
      while (at && panel[at - 1].value < item.value) --at;
      if (at == panel_size) continue;
      if (count < panel_size) ++count;
      for (size_t k = count - 1; k > at; --k) panel[k] = panel[k - 1];
      panel[at] = item;
    }
    if (off != bank.columns)
      return fail(err, errc::malformed, off, "rotation occurrence count differs");
    if (count < 2 && !costs)
      return fail(err, errc::unsupported, count, "rotation requires two blocks");
    if (names > SIZE_MAX / count || names > (SIZE_MAX - 1) / 2)
      return fail(err, errc::overflow, names, "rotation labels overflow");
    return work.take(names * count) && words.resize(names * count, err) &&
           work.take(names * count) && occurrence.resize(names * count, err) &&
           work.take(2 * names + 1) && seen.resize(2 * names + 1, err) &&
           work.take(names) && first.resize(names, err);
  }

  // Distinct projected words after dropping one lane or replacing it
  // with an incoming site. A previously expensive occurrence that is
  // split between descendants is counted once, irrespective of tip count.
  bool census(size_t i, size_t lane, uint64_t incoming, size_t& distinct, double& split) noexcept {
    const auto& r = row(i);
    const auto shift = 2 * lane;
    const auto mask = ~(uint64_t{3} << shift);
    const auto* col = incoming ? input.columns + incoming - 1 : nullptr;
    if (!work.take(names) || !work.take(r.distinct)) return false;
    if (!++epoch) return fail(err, errc::overflow, i, "rotation probe overflow");
    for (size_t j = 0; j < r.distinct; ++j) first[j] = 0;
    distinct = 0;
    split = 0;
    size_t pos{};
    for (size_t t = 0; t < names; ++t) {
      const auto k = i * names + t;
      auto word = words[k] & mask;
      if (col) {
        const auto state = pos < col->size && col->deviations[pos].leaf == t
                              ? col->deviations[pos++].mask : col->reference_mask;
        word |= uint64_t(__builtin_ctz(unsigned(state))) << shift;
        const auto id = occurrence[k];
        if (!first[id]) first[id] = state;
        else if (first[id] != state && first[id] != SIZE_MAX) {
          const auto cost = prices[panel[i].first + id];
          if (cost > 0) split += cost;
          first[id] = SIZE_MAX;
        }
      }
      auto h = mix(word) % seen.size();
      while (seen[h].epoch == epoch && seen[h].word != word) {
        if (!work.take()) return false;
        if (++h == seen.size()) h = 0;
      }
      if (seen[h].epoch != epoch) {
        seen[h] = {word, epoch};
        ++distinct;
      }
    }
    return true;
  }

  bool select_sites() noexcept {
    for (size_t i = 0; i < count; ++i) {
      const auto& r = row(i);
      auto& item = panel[i];
      topology_counted_block obs{memory};
      if (!project_topology_components(input, r.block.sites, r.block.count, memory, work, obs, err))
        return false;
      if (obs.rows.size() != r.distinct || obs.names_to_row.size() != names)
        return fail(err, errc::malformed, i, "rotation census differs from original");
      // The hybrid builder numbers occurrences by first named rank, then
      // the reference. The projection routine instead sorts the words.
      if (!work.take(names) || !work.take(r.distinct)) return false;
      for (size_t j = 0; j < r.distinct; ++j) first[j] = 0;
      size_t ids{};
      for (size_t t = 0; t < names; ++t) {
        const auto j = obs.names_to_row[t];
        words[i * names + t] = obs.rows[j];
        if (!first[j]) first[j] = ++ids;
        occurrence[i * names + t] = first[j] - 1;
      }
      for (size_t j = 0; j < r.block.count; ++j) {
        size_t distinct{};
        double ignored{};
        if (!census(i, j, 0, distinct, ignored) || !work.take(choices + 1)) return false;
        const auto id = r.block.sites[j];
        const auto price = site[id - 1];
        const auto value = price - double(r.distinct - distinct) + 0.5 * tie(id);
        size_t k = item.count;
        while (k && item.sites[k - 1].value < value) --k;
        if (k == choices) continue;
        if (item.count < choices) ++item.count;
        for (size_t l = item.count - 1; l > k; --l) item.sites[l] = item.sites[l-1];
        item.sites[k] = {j, price, value};
      }
    }
    return true;
  }

  bool screen() noexcept {
    if (!offers.reserve(count * count * choices * choices / 2, err)) return false;
    for (size_t i = 0; i < count; ++i) {
      for (size_t j = 0; j < i; ++j) {
        if (!work.take()) return false;
        const auto& a = row(i);
        const auto& b = row(j);
        if (a.block.count == 1 && b.block.count == 1) continue;
        for (size_t l = 0; l < panel[i].count; ++l) {
          for (size_t r = 0; r < panel[j].count; ++r) {
            const auto x = panel[i].sites[l], y = panel[j].sites[r];
            const auto u = a.block.sites[x.lane], v = b.block.sites[y.lane];
            size_t na{}, nb{};
            double sa{}, sb{};
            if (!census(i, x.lane, v, na, sa) || !census(j, y.lane, u, nb, sb)) return false;
            ++report.screened;
            const auto da = double(na) - double(a.distinct), db = double(nb) - double(b.distinct);
            const auto change = x.price - y.price;
            const auto ga = double(a.lower) + da - panel[i].paid + change;
            const auto gb = double(b.lower) + db - panel[j].paid - change;
            // Keep the predicted change in total floor and the separate
            // violations at the old LP point. A swap can expose one
            // bottleneck despite conserving total capacity.
            const auto value = da + db + 0.5 * ((ga > 0 ? ga : 0) + (gb > 0 ? gb : 0)) +
                               (sa + sb) / (1 + sa + sb) + 0.35 * tie(mix(u) ^ v);
            if (!offers.push({i, j, x.lane, y.lane, sa + sb, value, 0, da >= 0 && db >= 0}, err))
              return false;
          }
        }
      }
    }
    return true;
  }

  static void exchange(topology_projected_block& a, topology_projected_block& b,
                       size_t left, size_t right) noexcept {
    const auto old = a.sites[left];
    a.sites[left] = b.sites[right];
    b.sites[right] = old;
  }

  bool price(const topology_projected_block& b, double& value) noexcept {
    topology_counted_block computed{memory};
    uint64_t metric{};
    if (!count_topology_block(input, b.sites, b.count, memory, work, computed, err) ||
        !topology_structure_detail::metric_floor(computed, b.count, memory, work, metric, err))
      return false;
    value = double(metric > computed.lower ? metric : computed.lower);
    return true;
  }

  bool select(size_t requested, buffer<topology_projected_block>& blocks) noexcept {
    for (size_t step = 0; step < requested && step < count / 2; ++step) {
      // Exact pricing can reverse a distinct-word estimate. Compare
      // several exchanges before fixing either of the two participants.
      size_t top[12]{}, used{};
      for (size_t i = 0; i < offers.size(); ++i) {
        if (!work.take(used + 1)) return false;
        const auto& o = offers[i];
        if (panel[o.a].used || panel[o.b].used) continue;
        size_t k = used;
        while (k && offers[top[k - 1]].value < o.value) --k;
        if (k == 12) continue;
        if (used < 12) ++used;
        for (size_t j = used - 1; j > k; --j) top[j] = top[j - 1];
        top[k] = i;
      }
      if (!used) break;
      double best{};
      size_t winner{};
      for (size_t k = 0; k < used; ++k) {
        const auto& o = offers[top[k]];
        const auto& a = row(o.a);
        const auto& b = row(o.b);
        auto x = a.block, y = b.block;
        const auto u = x.sites[o.left], v = y.sites[o.right];
        exchange(x, y, o.left, o.right);
        double na{}, nb{};
        if (!price(x, na) || !price(y, nb)) return false;
        ++report.scored;
        const auto delta = site[u - 1] - site[v - 1];
        const auto ga = na - panel[o.a].paid + delta, gb = nb - panel[o.b].paid - delta;
        const auto value = na + nb - double(a.lower) - double(b.lower) +
                           0.5 * ((ga > 0 ? ga : 0) + (gb > 0 ? gb : 0)) +
                           o.split / (1 + o.split) + 0.35 * tie(mix(u) ^ v);
        if (!k || value > best) {
          winner = top[k];
          best = value;
        }
      }
      const auto& o = offers[winner];
      exchange(blocks[panel[o.a].block], blocks[panel[o.b].block], o.left, o.right);
      panel[o.a].used = panel[o.b].used = true;
      ++report.rotated;
    }
    report.changed = report.rotated * 2;
    return report.rotated || fail(err, errc::unsupported, 0, "no nontrivial site rotations");
  }

  bool rebuild(const buffer<topology_projected_block>& blocks,
               topology_structure_bank& donor) noexcept {
    const auto n = original.blocks.size();
    buffer<uint64_t> goals{memory, true};
    if (!work.take(n) || !goals.resize(n, err) || !work.take(n))
      return false;
    for (size_t i = 0; i < n; ++i) {
      const auto& prior = original.blocks[i];
      if (!work.take(prior.block.count)) return false;
      if (prior.lower > prior.count_floor &&
          !__builtin_memcmp(prior.block.sites, blocks[i].sites, prior.block.count * sizeof(uint64_t)))
        goals[i] = prior.lower;
    }
    topology_structure_proposals proposals{};
    proposals.blocks = blocks.data();
    proposals.block_count = n;
    proposals.floor_goals = goals.data();
    proposals.floor_count = n;
    proposals.automatic = false;
    // The full structural engine recomputes every block and bridge.
    // In particular, never transfer incidence labels or occurrence IDs.
    topology_structure_bank checked{memory};
    if (!build_topology_structure(input, proposals, memory, work, checked, err)) return false;
    if (!checked.available || checked.blocks.size() != n)
      return fail(err, errc::invalid_graph, n, "incomplete rotated partition");
    donor = static_cast<topology_structure_bank&&>(checked);
    return true;
  }

  // For screening only, index mandatory losses of block-dependent
  // primitives. A paid cut inherits the union of ALL its ingredients,
  // even if none is paid by itself. Full transfer below can lose more.
  struct exposure {
    uint32_t mask{};
    uint64_t payment{};
  };

  bool exposures(buffer<exposure>& paid) noexcept {
    const auto& rows = costs->rows;
    const auto n = rows.primitives.size();
    if (n > bank.rows.size() || rows.cuts.size() != bank.rows.size() - n)
      return fail(err, errc::malformed, n, "rotation recipe and bank differ");
    const auto& picks = rows.selection;
    hybrid_packing checked{memory};
    if (!check_hybrid_packing(bank, {picks.data(), picks.size()}, memory, work, checked, err))
      return false;
    report.lost_d = checked.denominator;
    parent_n = checked.numerator;
    buffer<uint32_t> masks{memory, true};
    if (!work.take(original.blocks.size()) || !masks.resize(original.blocks.size(), err) ||
        !work.take(count) || !work.take(picks.size()) || !paid.resize(picks.size(), err))
      return false;
    for (size_t i = 0; i < count; ++i) masks[panel[i].block] = uint32_t{1} << i;
    for (size_t i = 0; i < picks.size(); ++i) {
      const auto id = picks[i].row;
      auto& x = paid[i];
      // The replay price already incorporates the row divisor.
      if (!checked_mul(bank.rows[id].rhs, checked.prices[bank.columns + i], x.payment))
        return fail(err, errc::overflow, id, "rotation payment overflows");
      const auto mark = [&](uint64_t block) {
        if (block >= masks.size()) return fail(err, errc::malformed, id, "unknown rotation block");
        x.mask |= masks[block];
        return true;
      };
      const auto visit = [&](size_t j) {
        if (j >= n) return fail(err, errc::malformed, id, "unknown rotation ingredient");
        const auto& p = rows.primitives[j];
        if (p.kind == hybrid_kind::bridge) return mark(p.index);
        if (p.kind == hybrid_kind::clause) {
          if (p.index >= original.clauses.size())
            return fail(err, errc::malformed, id, "unknown rotation clause");
          const auto& c = original.clauses[p.index];
          return mark(c.left) && mark(c.right);
        }
        if (p.kind != hybrid_kind::incidence) return true;
        if (p.first > rows.labels.size() || p.count > rows.labels.size() - p.first)
          return fail(err, errc::malformed, id, "invalid rotation incidence");
        if (!work.take(p.count)) return false;
        for (size_t k = 0; k < p.count; ++k)
          if (!mark(rows.labels[p.first + k].block)) return false;
        return true;
      };
      if (id < n) {
        if (!visit(id)) return false;
      } else {
        const auto& cut = rows.cuts[id - n];
        if (cut.first > rows.inputs.size() || cut.count > rows.inputs.size() - cut.first)
          return fail(err, errc::malformed, id, "invalid rotation cut");
        if (!work.take(cut.count)) return false;
        for (size_t j = 0; j < cut.count; ++j)
          if (!visit(rows.inputs[cut.first + j].row)) return false;
      }
    }
    return true;
  }

  // Recreate the rotation PLAN2 weight catalogue, including the bridge
  // crossings checked even without automatic discovery. Ask the mapper which
  // parent rows would actually be available. No pricing or proof credit.
  bool loss(const topology_structure_bank& trial, const buffer<exposure>& paid,
            topology_weighted_bank& target, dependency_transfer& mapped,
            uint64_t& lost, uint64_t& primitives, uint64_t& cuts) noexcept {
    if (!initialize_topology_weighted(input, target, memory, work, err) ||
        !work.take(trial.blocks.size()) || !work.take(trial.ranks.size()) ||
        !work.take(trial.clauses.size())) return false;
    for (size_t i = 0; i < trial.blocks.size(); ++i) {
      const auto& r = trial.blocks[i];
      if (!append_topology_weighted_block(target, r.block.sites, r.block.count, r.lower,
                                          topology_weight_kind::intrinsic, i, work, err))
        return false;
    }
    for (const auto& r : trial.ranks) {
      const auto& a = trial.blocks[r.left];
      const auto& b = trial.blocks[r.right];
      if (!append_topology_weighted_rank(target, a.block, a.lower, b.block, b.lower,
                                        r.rank, r.left, r.right, work, err)) return false;
    }
    for (size_t i = 0; i < trial.clauses.size(); ++i) {
      const auto& c = trial.clauses[i];
      const auto& a = trial.blocks[c.left];
      const auto* b = c.right_debit ? &trial.blocks[c.right] : nullptr;
      if (!append_topology_weighted_threshold(target, a.block, a.lower, c.left_debit,
                                               b ? &b->block : nullptr, b ? b->lower : 0,
                                               c.right_debit, c.left, c.right, work, err, i))
        return false;
    }
    wide_recipe empty{memory};
    const auto& rows = costs->rows;
    if (!transfer_dependencies(input, {trial, target, empty}, {original, costs->weights, rows},
                               nullptr, memory, work, mapped, err) || !work.take(paid.size()))
      return false;
    for (size_t i = 0; i < paid.size(); ++i) {
      const auto id = rows.selection[i].row;
      if (mapped.donor_rows[id] != SIZE_MAX) continue;
      if (!checked_add(lost, paid[i].payment, lost))
        return fail(err, errc::overflow, id, "rotation loss overflows");
      if (id < rows.primitives.size()) ++primitives;
      else ++cuts;
    }
    return true;
  }

  // A local allowance cannot buy an unfinished probe. Release scratch and
  // keep the incumbent on local exhaustion. Propagate global stops and
  // invalid premises, including malformed transfer recipes.
  template<class Operation>
  bool attempt(bool rescue, bool& completed, Operation operation) noexcept {
    const auto cap = rescue ? 2'000'000'000ULL : 1'000'000'000ULL;
    const auto left = (work.limit - work.used) / 8;
    topology_bound_meter meter{left < cap ? left : cap};
    meter.deadline_ns = work.deadline_ns;
    meter.cancellation = work.cancellation;
    error local{};
    completed = operation(meter, local);
    (rescue ? report.rescue_work : report.return_work) += meter.used;
    if (!settle_lease(work, meter)) return false;
    if (completed) return true;
    if (meter.stop == topology_bound_stop::work_limit || local.code == errc::resource_limit) {
      ++(rescue ? report.rescue_limited : report.return_limited);
      return true;
    }
    err = local;
    return false;
  }

  // The return bank is the checked positive support on the original
  // partition, plus novel projected rows. Keep original column ordinals.
  static bool copy_row(hybrid_bank& dst, const hybrid_bank& src, size_t i,
                       topology_bound_meter& meter, error& local) noexcept {
    auto row = src.rows[i];
    if (!meter.take(row.count + 1)) return false;
    const auto first = dst.coefficients.size();
    for (size_t j = 0; j < row.count; ++j)
      if ((dst.coefficients.size() == dst.coefficients.capacity() && !meter.take(dst.coefficients.size())) ||
          !dst.coefficients.push(src.coefficients[row.first + j], local)) return false;
    row.first = first;
    return (dst.rows.size() < dst.rows.capacity() || meter.take(dst.rows.size())) &&
           dst.rows.push(row, local);
  }

  bool returning(const hybrid_bank& portable, size_t forward, size_t direct, probe& p,
                 topology_bound_meter& meter, error& local) noexcept {
    hybrid_bank compact{memory};
    compact.columns = bank.columns;
    compact.sites = bank.sites;
    compact.base = bank.base;
    buffer<size_t> seen{memory, true};
    buffer<uint8_t> tight{memory, true};
    size_t frontier{};
    if (!meter.take(bank.sites) || !seen.resize(bank.sites, local) ||
        !meter.take(forward) || !tight.reserve(forward, local)) return false;
    for (size_t i = 0; i < forward; ++i) {
      const auto& r = portable.rows[i];
      if (!meter.take(r.count) || !meter.take(bank.rows.size())) return false;
      double gap = double(r.rhs);
      for (size_t j = 0; j < r.count; ++j) {
        const auto col = portable.coefficients[r.first + j].column;
        seen[col] = i + 1;
        gap -= prices[col] > 0 ? prices[col] : 0;
      }
      bool known{};
      // Include multiples, differing row divisors and permuted supports.
      for (const auto& old : bank.rows) {
        if (old.count != r.count) continue;
        const auto v = bank.coefficients[old.first].value;
        if (v <= 0 || __uint128_t(v) * r.rhs > old.rhs) continue;
        if (!meter.take(old.count)) return false;
        size_t j{};
        for (; j < old.count; ++j) {
          const auto& c = bank.coefficients[old.first + j];
          if (c.column >= seen.size() || c.value != v || seen[c.column] != i + 1) break;
        }
        if (j == old.count) { known = true; break; }
      }
      if (known) continue;
      if (i < direct) ++frontier;
      else report.portable_violations += gap > epsilon * r.count;
      if (!copy_row(compact, portable, i, meter, local) ||
          !tight.push(__builtin_fabs(gap) <= epsilon * r.count, local)) return false;
    }
    report.return_rows += tight.size();
    if (tight.empty()) return true;
    for (const auto& k : costs->rows.selection)
      if (!copy_row(compact, bank, k.row, meter, local)) return false;
    // Cold start with novel rows first. A warm incumbent would suppress
    // a distinct solution on the exact same face. Repack verifies every
    // selected rational mass before publishing an available result.
    hybrid_repack out{memory};
    const auto ok = repack_hybrid(compact, memory, meter, out, local, {}, 2048, nullptr,
                                  false, nullptr, nullptr, 0, true);
    report.return_pivots += out.pivots;
    if (!ok || !out.available) return ok;
    if (!meter.take(out.selected.size())) return false;
    bool paid_tight{};
    for (const auto& k : out.selected) {
      if (k.row >= tight.size()) continue;
      ++p.paid;
      report.portable_paid += k.row >= frontier;
      paid_tight |= tight[k.row] != 0;
    }
    p.n = out.packing.numerator;
    p.d = out.packing.denominator;
    p.gain = p.paid && !at_least(parent_n, report.lost_d, p.n, p.d);
    p.tie = !p.gain && paid_tight && at_least(p.n, p.d, parent_n, report.lost_d);
    report.return_hits += p.gain;
    report.return_ties += p.tie;
    return true;
  }

  // Reconstruct only retained paid rows and their integer-cut ingredients
  // in the new occurrence domain. Omit cycle/triple recipes which may
  // depend on a wider transient prefix. A failed search is inconclusive.
  bool recover(const topology_structure_bank& trial, const topology_weighted_bank& target,
               const dependency_transfer& mapped, const hybrid_bank& portable, probe& p,
               topology_bound_meter& meter, error& local) noexcept {
    const auto& rows = mapped.rows;
    const auto n = rows.primitives.size();
    buffer<size_t> ids{memory, true};
    buffer<hybrid_primitive> terms{memory, true};
    if (!meter.take(n) || !ids.resize(n, local) || !terms.reserve(n + 2, local)) return false;
    const auto add = [&](size_t i) {
      if (ids[i]) return true;
      const auto& term = rows.primitives[i];
      if (term.kind == hybrid_kind::cycle || term.kind == hybrid_kind::triple) return true;
      if (!terms.push(term, local)) return false;
      ids[i] = terms.size();
      return true;
    };
    if (!meter.take(costs->rows.selection.size())) return false;
    for (const auto& k : costs->rows.selection) {
      const auto i = mapped.donor_rows[k.row];
      if (i == SIZE_MAX) continue;
      if (i < n) {
        if (!add(i)) return false;
      } else {
        const auto& cut = rows.cuts[i - n];
        if (!meter.take(cut.count)) return false;
        for (size_t j = 0; j < cut.count; ++j)
          if (!add(rows.inputs[cut.first + j].row)) return false;
      }
    }
    if (!meter.take(mapped.blocks.size())) return false;
    for (size_t i = 0; i < mapped.blocks.size(); ++i)
      if (mapped.blocks[i] == SIZE_MAX && !terms.push({hybrid_kind::bridge, i}, local)) return false;
    hybrid_bank compact{memory};
    if (!build_hybrid_rows(input, trial, target, terms.data(), terms.size(), rows.labels.data(),
                           rows.labels.size(), memory, meter, compact, local)) return false;
    buffer<hybrid_multiplier> inputs{memory, true};
    if (!meter.take(costs->rows.selection.size())) return false;
    for (const auto& k : costs->rows.selection) {
      const auto i = mapped.donor_rows[k.row];
      if (i == SIZE_MAX || i < n) continue;
      const auto& cut = rows.cuts[i - n];
      inputs.clear();
      if (!meter.take(cut.count) || !inputs.reserve(cut.count, local)) return false;
      for (size_t j = 0; j < cut.count; ++j) {
        auto term = rows.inputs[cut.first + j];
        if (!ids[term.row]) break;
        term.row = ids[term.row] - 1;
        if (!inputs.push(term, local)) return false;
      }
      if (inputs.size() == cut.count &&
          !append_hybrid_cut(compact, inputs.data(), inputs.size(), cut.divisor, memory, meter, local))
        return false;
    }
    // Only the site-only projections can be copied without remapping.
    for (size_t i = 0; i < portable.rows.size(); ++i)
      if (!copy_row(compact, portable, i, meter, local)) return false;
    hybrid_repack out{memory};
    if (!repack_hybrid(compact, memory, meter, out, local, {}, 2048, nullptr,
                       false, nullptr, nullptr, 0, true)) return false;
    if (!out.available) return true;
    p.rescue_n = out.packing.numerator;
    p.rescue_d = out.packing.denominator;
    p.recovered = at_least(p.rescue_n, p.rescue_d, parent_n, report.lost_d);
    report.rescue_hits += p.recovered;
    return true;
  }

  bool assess(const topology_structure_bank& trial, const topology_weighted_bank& target,
              const dependency_transfer& mapped, bool veto, probe& p) noexcept {
    hybrid_bank portable{memory};
    bool done{};
    if (!attempt(false, done, [&](topology_bound_meter& meter, error& local) {
          wide_recipe list{memory};
          size_t forward{}, direct{};
          if (!connectors{input, memory, meter, local, list}.make(original, trial, forward,
                                                                  costs->portable, direct, &report))
            return false;
          p.rows = list.primitives.size();
          if (!p.rows) return true;
          if (!build_hybrid_rows(input, original, costs->weights, list.primitives.data(), p.rows,
                                 list.labels.data(), list.labels.size(), memory, meter, portable, local))
            return false;
          return returning(portable, forward, direct, p, meter, local);
        })) return false;
    if (costs->portable && !done) ++report.portable_limited;
    if (!done || !veto || report.rescue_attempts >= (costs->portable ? 4u : 2u)) return true;
    // Reserve one exploratory rescue even if no returning improvement
    // was found. Protect the other slot for an actual paid return.
    if (!costs->portable && report.rescue_attempts && !p.gain && !p.tie) return true;
    ++report.rescue_attempts;
    return attempt(true, done, [&](topology_bound_meter& meter, error& local) {
      return recover(trial, target, mapped, portable, p, meter, local);
    });
  }

  // Rank floor-preserving candidates first, breaking ties by input order.
  template<size_t N>
  struct shortlist {
    size_t top[N]{}, used{};
    bool insert(const buffer<swap_offer>& list, size_t rank, topology_bound_meter& meter) noexcept {
      if (!meter.take(used + 1)) return false;
      const auto& o = list[rank];
      size_t k = used;
      while (k) {
        const auto& prev = list[top[k - 1]];
        if (prev.preserves != o.preserves ? prev.preserves : prev.value >= o.value) break;
        --k;
      }
      if (k == N) return true;
      if (used < N) ++used;
      for (size_t j = used - 1; j > k; --j) top[j] = top[j - 1];
      top[k] = rank;
      return true;
    }
  };

  bool choose(buffer<topology_projected_block>& blocks, topology_structure_bank& donor) noexcept {
    report.before = report.after = original.intrinsic;
    buffer<exposure> paid{memory, true};
    if (!exposures(paid)) return false;
    shortlist<48> local{};
    for (size_t i = 0; i < offers.size(); ++i) {
      auto& o = offers[i];
      const auto touched = (uint32_t{1} << o.a) | (uint32_t{1} << o.b);
      if (!work.take(paid.size())) return false;
      // A subset of the nonnegative total already checked by packing.
      for (const auto& x : paid) if (x.mask & touched) o.debit += x.payment;
      if (!costs->directional) o.value -= double(o.debit) / double(report.lost_d);
      if (!local.insert(offers, i, work)) return false;
    }
    shortlist<4> full{};
    for (size_t k = 0; k < local.used; ++k) {
      auto& o = offers[local.top[k]];
      const auto& a = row(o.a);
      const auto& b = row(o.b);
      auto x = a.block, y = b.block;
      exchange(x, y, o.left, o.right);
      double na{}, nb{};
      if (!price(x, na) || !price(y, nb)) return false;
      ++report.scored;
      o.preserves = na >= double(a.lower) && nb >= double(b.lower);
      o.value = na + nb - double(a.lower) - double(b.lower) +
                o.split / (1 + o.split) - double(o.debit) / double(report.lost_d);
      if (costs->directional) {
        const auto delta = site[a.block.sites[o.left] - 1] - site[b.block.sites[o.right] - 1];
        const auto ga = na - panel[o.a].paid + delta, gb = nb - panel[o.b].paid - delta;
        // Evaluate the proposed site-only floors at the PARENT point.
        // Large outgoing exposure no longer vetoes a promising return.
        o.value = (ga > gb ? ga : gb) + o.split / (1 + o.split);
      }
      if (!o.preserves) ++report.rejected_floor;
      if (!full.insert(offers, local.top[k], work)) return false;
    }

    // Keep the zero-change option. If every screen lost a floor, still
    // fully measure one exchange to give a comparable rejection record.
    topology_structure_bank winner{memory};
    __int128_t best{};
    bool best_preserves{};
    unsigned best_class{};
    for (size_t k = 0; k < full.used; ++k) {
      const auto& o = offers[full.top[k]];
      if (k && !o.preserves) break;
      auto& a = blocks[panel[o.a].block];
      auto& b = blocks[panel[o.b].block];
      exchange(a, b, o.left, o.right);
      topology_structure_bank trial{memory};
      if (!rebuild(blocks, trial)) return false;
      exchange(a, b, o.left, o.right);
      uint64_t lost{}, primitives{}, cuts{};
      topology_weighted_bank target{memory};
      dependency_transfer mapped{memory};
      if (!loss(trial, paid, target, mapped, lost, primitives, cuts) || !work.take(blocks.size()))
        return false;
      bool preserves = true;
      for (size_t i = 0; i < blocks.size(); ++i)
        if (trial.blocks[i].lower < original.blocks[i].lower) preserves = false;
      if (!o.preserves) --report.rejected_floor;
      const auto ppm = uint64_t(double(scale) * (o.split / (1 + o.split)));
      const auto change = __int128_t(trial.intrinsic) - __int128_t(report.before);
      // Score * D * scale. Quantize only the capped split signal.
      __int128_t score{};
      if (__builtin_mul_overflow(change, scale, &score) ||
          __builtin_add_overflow(score, ppm, &score) ||
          __builtin_mul_overflow(score, report.lost_d, &score) ||
          __builtin_sub_overflow(score, __int128_t(lost) * scale, &score))
        return fail(err, errc::overflow, k, "rotation comparison overflows");
      ++report.evaluated;
      probe p{};
      if (costs->directional && preserves && !assess(trial, target, mapped, score <= 0, p))
        return false;
      const bool contributes = !costs->directional || p.gain || p.tie;
      const bool qualifies = preserves && contributes && (score > 0 || p.recovered);
      if (!preserves) ++report.rejected_floor;
      else if (!contributes) ++report.rejected_return;
      else if (!qualifies) ++report.rejected_loss;
      // Prioritize accepted strict gains, then accepted tight substitutes.
      // Keep the most informative rejection for a no-change outcome.
      const unsigned category = (qualifies ? 4u : 0u) + (p.gain ? 2u : p.tie ? 1u : 0u);
      if (k) {
        if (preserves != best_preserves) { if (best_preserves) continue; }
        else if (category != best_class) { if (category < best_class) continue; }
        else if (p.gain && __uint128_t(p.n) * report.return_d != __uint128_t(report.return_n) * p.d) {
          if (!at_least(p.n, p.d, report.return_n, report.return_d)) continue;
        } else if (score <= best) continue;
      }
      best = score;
      best_preserves = preserves;
      best_class = category;
      report.left = a.sites[o.left];
      report.right = b.sites[o.right];
      report.split_ppm = ppm;
      report.lost_rows = primitives;
      report.lost_cuts = cuts;
      report.lost_n = lost;
      report.directional_rows = p.rows;
      report.return_paid = p.paid;
      report.return_n = p.n;
      report.return_d = p.d;
      report.rescue_n = p.rescue_n;
      report.rescue_d = p.rescue_d;
      if (qualifies) winner = static_cast<topology_structure_bank&&>(trial);
    }
    if (winner.available) {
      report.rotated = 1;
      report.changed = 2;
      report.after = winner.intrinsic;
      donor = static_cast<topology_structure_bank&&>(winner);
    }
    return true;
  }

  bool run(size_t requested, topology_structure_bank& donor) noexcept {
    if (!collect() || !select_sites() || !screen()) return false;
    const auto n = original.blocks.size();
    buffer<topology_projected_block> blocks{memory, true};
    if (!work.take(n) || !blocks.reserve(n, err)) return false;
    for (const auto& r : original.blocks)
      if (!blocks.push(r.block, err)) return false;
    if (costs) return choose(blocks, donor);
    if (!select(requested, blocks) || !rebuild(blocks, donor)) return false;
    report.before = original.intrinsic;
    report.after = donor.intrinsic;
    return true;
  }
};
} // namespace

bool append_rotation_connectors(topology_bound_input input, const topology_structure_bank& original,
                                const topology_structure_bank& fresh, wide_recipe& out,
                                memory_budget& memory, topology_bound_meter& work, error& err,
                                bool portable) noexcept {
  const auto n = out.primitives.size(), l = out.labels.size();
  size_t forward{}, direct{};
  if (connectors{input, memory, work, err, out}.make(original, fresh, forward, portable, direct))
    return true;
  error ignored{};
  out.primitives.resize(n, ignored);
  out.labels.resize(l, ignored);
  return false;
}

bool rotate_structure(topology_bound_input input, const topology_structure_bank& original,
                      const hybrid_bank& bank, const buffer<double>& prices, size_t rotations,
                      uint64_t seed, memory_budget& memory, topology_bound_meter& work,
                      topology_structure_bank& donor, rotation_report& report, error& err,
                      const rotation_costs* costs) noexcept {
  report = {};
  if (!rotations || &donor == &original || (costs && (rotations != 1 ||
      (costs->portable && !costs->directional))))
    return fail(err, errc::malformed, rotations, "invalid rotation request");
  donor = topology_structure_bank{memory};
  return search{input, original, bank, prices, seed, memory, work, report, err, costs}
      .run(rotations, donor);
}

bool write_rotation_plan(ogi::io::byte_sink sink, const topology_structure_bank& donor,
                         topology_bound_meter& work, error& err) noexcept {
  if (!sink || !donor.available || donor.blocks.empty())
    return fail(err, errc::malformed, 0, "missing rotated partition or sink");
  const auto failed = [&] { return fail(err, errc::io, 0, "cannot emit rotation plan"); };
  const auto text = [&](ogi::string_view x) {
    return work.take(x.size()) && (sink.write(x) || failed());
  };
  const auto number = [&](uint64_t x) {
    return work.take(20) && (ogi::io::decimal_u64(sink, x) || failed());
  };
  if (!text("topology_certify_plan 2\n")) return false;
  size_t i{};
  for (const auto& r : donor.blocks) {
    if (!r.block.count || r.block.count > width)
      return fail(err, errc::malformed, i, "invalid rotated block width");
    if (!text("count_block ") || !number(r.block.count)) return false;
    for (size_t j = 0; j < r.block.count; ++j)
      if (!text(" ") || !number(r.block.sites[j])) return false;
    if (!text("\n")) return false;
    if (r.lower > r.count_floor &&
        (!text("floor ") || !number(i) || !text(" ") || !number(r.lower) || !text("\n")))
      return false;
    ++i;
  }
  return work.take(0);
}

} // namespace matsen::larch3::topology_receipt_detail
