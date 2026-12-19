#include "topology_certify_growth.hpp"
#include "topology_certify_paid.hpp"
#include "topology_certify_attachment.hpp"
#include "topology_certify_counter.hpp"
#include "topology_certify_wide.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_edit_count.hpp"
#include "topology_certify_network_catalog.hpp"
#include "topology_certify_tighten.hpp"
#include <ogi/fallible_sort_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {
namespace {
constexpr size_t max_width = topology_projected_block::capacity;

// SplitMix64. Draws for a start never depend on which other starts ran.
uint64_t mix(uint64_t x) noexcept {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct pattern {
  uint64_t hash{};
  size_t site{};
  double excess{};
  unsigned states{1};
  uint8_t canonical[9]{};
};

struct cell {
  size_t size{}, generation{}, deviations{};
  unsigned alleles{};
  size_t next[4]{};
};

bool literal(unsigned allele) noexcept { return allele && allele <= 8 && !(allele & (allele - 1)); }

struct grow {
  topology_bound_input input;
  const double* prices;
  topology_bound_meter& work;
  wide_recipe& out;
  error& err;
  buffer<pattern> patterns;
  buffer<size_t> dictionary, membership;
  buffer<uint8_t> states;
  buffer<cell> cells;
  size_t count{}, generation{};

  bool same(const pattern& a, const pattern& b, bool& match) noexcept {
    const auto& left = input.columns[a.site];
    const auto& right = input.columns[b.site];
    match = false;
    if (a.hash != b.hash || left.size != right.size) return true;
    if (!work.take(left.size)) return false;
    for (size_t j = 0; j < left.size; ++j) {
      const auto [x, v] = left.deviations[j];
      const auto [y, w] = right.deviations[j];
      if (x != y || a.canonical[v] != b.canonical[w]) return true;
    }
    match = true;
    return true;
  }

  bool insert(const pattern& candidate, size_t* classes) noexcept {
    size_t i = candidate.hash % dictionary.size();
    while (dictionary[i]) {
      if (!work.take()) return false;
      auto& prior = patterns[dictionary[i] - 1];
      bool match{};
      if (!same(prior, candidate, match)) return false;
      if (match) {
        if (classes) classes[candidate.site] = dictionary[i];
        if (candidate.excess < prior.excess) prior = candidate;
        return true;
      }
      if (++i == dictionary.size()) i = 0;
    }
    if ((patterns.size() == patterns.capacity() && !work.take(patterns.size())) ||
        !patterns.push(candidate, err))
      return false;
    dictionary[i] = patterns.size();
    if (classes) classes[candidate.site] = dictionary[i];
    return true;
  }

  bool collect(bool all = false, size_t* classes = nullptr) noexcept {
    if (!work.take(input.sites * 2) || !dictionary.resize(input.sites * 2, err)) return false;
    for (size_t i = 0; i < input.sites; ++i) {
      if (!work.take()) return false;
      const auto& c = input.columns[i];
      if (!literal(c.reference_mask) || c.size > input.leaves || (c.size && !c.deviations) ||
          (prices && !__builtin_isfinite(prices[i])))
        return fail(err, errc::malformed, i, "invalid all-terminal column");
      pattern p{.site = i, .excess = prices && prices[i] > 0 ? prices[i] : 0};
      // Canonical state zero is always the reference. The other IDs are
      // assigned on first use in the original (named terminal) order.
      size_t frequency[4]{size_t(input.leaves) + 1 - c.size};
      for (size_t j = 0; j < c.size; ++j) {
        if (!work.take()) return false;
        const auto [tip, allele] = c.deviations[j];
        if (!literal(allele) || allele == c.reference_mask || tip >= input.leaves ||
            (j && tip <= c.deviations[j - 1].leaf))
          return fail(err, errc::malformed, i, "invalid all-terminal observation");
        if (!p.canonical[allele]) p.canonical[allele] = uint8_t(p.states++);
        const auto label = p.canonical[allele];
        ++frequency[label];
        p.hash = mix((p.hash ^ mix(tip + 1)) + label);
      }
      size_t largest{};
      for (auto v : frequency)
        if (v > largest) largest = v;
      // Within a partition, each extra class needs a tip outside the
      // largest allele. A gain at most the singleton cost cannot pay.
      if (all ? p.states == 1 : input.leaves + 1 - largest <= p.states - 1) continue;
      if (!insert(p, classes)) return false;
    }
    return true;
  }

  // Count refinements from deviations only. In each touched cell, add each
  // distinct non-reference allele once, then subtract one if no reference
  // remains. This includes the UA in its own current cell throughout.
  bool gain(const pattern& p, size_t& increase) noexcept {
    const auto& c = input.columns[p.site];
    if (!work.take(1 + c.size)) return false;
    if (!++generation) return fail(err, errc::overflow, 0, "growth counter overflow");
    increase = 0;
    for (size_t j = 0; j < c.size; ++j) {
      const auto [tip, allele] = c.deviations[j];
      auto& x = cells[membership[tip]];
      if (x.generation != generation) {
        x.generation = generation;
        x.deviations = 0;
        x.alleles = 0;
      }
      increase += !(x.alleles & allele);
      x.alleles |= allele;
      if (++x.deviations == x.size) --increase;
    }
    return true;
  }

  bool split(const pattern& p) noexcept {
    const auto& c = input.columns[p.site];
    if (!work.take(count) || !work.take(c.size) || !work.take(membership.size())) return false;
    for (size_t i = 0; i < count; ++i)
      for (auto& v : cells[i].next) v = 0;
    for (size_t i = 0; i < c.size; ++i) {
      const auto [tip, allele] = c.deviations[i];
      states[tip] = p.canonical[allele];
    }
    size_t total{};
    for (size_t i = 0; i < membership.size(); ++i) {
      auto& index = cells[membership[i]].next[states[i]];
      if (!index) {
        cells[total].size = 0;
        index = ++total;
      }
      membership[i] = index - 1;
      ++cells[index - 1].size;
      states[i] = 0;
    }
    count = total;
    return true;
  }

  bool issue(const uint64_t* path, size_t n, size_t debit,
             hybrid_kind kind = hybrid_kind::diversity) noexcept {
    if (!work.take(n * n + n + 1)) return false;
    uint64_t sites[max_width]{};
    for (size_t i = 0; i < n; ++i) {
      auto j = i;
      while (j && sites[j - 1] > path[i]) {
        sites[j] = sites[j - 1];
        --j;
      }
      sites[j] = path[i];
    }
    const auto first = out.labels.size();
    for (size_t i = 0; i < n; ++i)
      if ((out.labels.size() == out.labels.capacity() && !work.take(out.labels.size())) ||
          !out.labels.push({sites[i], 1}, err))
        return false;
    return (out.primitives.size() != out.primitives.capacity() || work.take(out.primitives.size())) &&
           out.primitives.push({kind, debit, first, n}, err);
  }

  bool path(size_t anchor, size_t width, uint64_t stream, bool several, bool rolling) noexcept {
    if (!work.take(membership.size())) return false;
    for (auto& i : membership) i = 0;
    count = 1;
    cells[0].size = membership.size();
    uint64_t sites[max_width]{};
    size_t winner{}, sent{}, floor{}, debit{};
    double best = 1e-8, price{};
    for (size_t step = 0; step < width; ++step) {
      size_t pick = anchor;
      if (step) {
        pick = patterns.size();
        double maximum = -1.05;
        for (size_t j = 0; j < patterns.size(); ++j) {
          size_t more{};
          const auto& p = patterns[j];
          if (!gain(p, more)) return false;
          if (!more) continue;
          stream += 0x9e3779b97f4a7c15ULL;
          const double noise = double(mix(stream) >> 32) / 4294967296.0;
          const double merit = double(more) - double(p.states - 1) - p.excess + 0.21 * noise;
          if (merit > maximum) {
            pick = j;
            maximum = merit;
          }
        }
        if (pick == patterns.size()) break;
      }
      const auto& p = patterns[pick];
      if (!split(p)) return false;
      sites[step] = p.site + 1;
      floor += p.states - 1;
      price += p.excess;
      const double margin = double(count - 1) - double(floor) - price;
      if (count - 1 > floor && margin > best) {
        winner = step + 1;
        best = margin;
        debit = count - 1 - floor;
      }
      // Keep disjoint ranges. A long word with the largest violation can
      // consume much more capacity than a smaller compatible prefix.
      if (rolling && (step == 3 || step == 5 || step == 8 || step == 12 || step == 15)) {
        if (winner && !issue(sites, winner, debit)) return false;
        winner = 0;
        best = 1e-8;
      } else if (!rolling && several && winner > sent && (step == 2 || step == 5)) {
        if (!issue(sites, winner, debit)) return false;
        sent = winner;
      }
      if (count == membership.size() || (step > 6 && margin < -1.5)) break;
    }
    return winner == sent || issue(sites, winner, debit);
  }

  bool run(uint64_t pass, size_t width, uint64_t starts, uint64_t seed, growth_report& report,
           bool rolling) noexcept {
    if (!collect()) return false;
    report.patterns = patterns.size();
    if (patterns.size() < 2) return true;
    const auto tips = size_t(input.leaves) + 1;
    if (!work.take(tips) || !membership.resize(tips, err) || !work.take(tips) || !states.resize(tips, err) ||
        !work.take(tips) || !cells.resize(tips, err))
      return false;
    const auto salt = mix(seed + pass * 0x9e3779b97f4a7c15ULL);
    report.starts = starts < patterns.size() ? starts : patterns.size();
    // collect() preserves the order of first appearance when a cheaper
    // representative wins. Changing the price vector or seed must not
    // repeatedly send the same leading batch as anchors.
    const auto offset = rolling ? size_t(__uint128_t(pass) * report.starts % patterns.size())
                                : (seed ? salt % patterns.size() : 0);
    for (size_t j = 0; j < report.starts; ++j) {
      const auto i = (offset + j) % patterns.size();
      if (!path(i, width, mix(salt ^ mix(i + 1)), seed != 0, rolling)) return false;
    }
    return true;
  }
};

// Price the connectivity effect of every possible insertion into the
// same partial projection. Each old class splits into a connected clique
// along the new coordinate. Two old Hamming-one neighbors remain adjacent
// after contracting those cliques iff some allele occurs on both sides.
// The component count is exact, its contribution to the ranking is only
// advice. A full contact/metric/attachment check still prices each offer.
struct insertion_graph {
  using mask = __uint128_t;
  static constexpr size_t capacity = 128;
  mask neighbors[capacity], all;
  unsigned components{};

  unsigned count(const mask* states = nullptr) const noexcept {
    auto unseen = all;
    unsigned total{};
    while (unseen) {
      ++total;
      mask queue = unseen & -unseen;
      unseen ^= queue;
      while (queue) {
        const auto v = queue & -queue;
        const auto index = uint64_t(v) ? __builtin_ctzll(uint64_t(v)) :
                                         64 + __builtin_ctzll(uint64_t(v >> 64));
        auto next = neighbors[index] & unseen;
        if (next && states) {
          mask shared{};
          for (size_t j = 0; j < 4; ++j)
            if (states[j] & v) shared |= states[j];
          next &= shared;
        }
        queue = (queue ^ v) | next;
        unseen ^= next;
      }
    }
    return total;
  }

  bool prepare(grow& g, const uint64_t* sites, size_t width) noexcept {
    const auto n = g.count;
    if (!g.work.take(n * n + 4 * n + width)) return false;
    all = ~mask{0} >> (capacity - n);
    uint64_t words[capacity];
    for (size_t i = 0; i < n; ++i) {
      neighbors[i] = 0;
      words[i] = 0;
    }
    for (size_t i = 0; i < width; ++i) {
      const auto& c = g.input.columns[sites[i] - 1];
      if (!g.work.take(c.size)) return false;
      for (size_t j = 0; j < c.size; ++j) {
        const auto [tip, allele] = c.deviations[j];
        const auto state = __builtin_ctz(unsigned(allele)) ^ __builtin_ctz(unsigned(c.reference_mask));
        words[g.membership[tip]] |= uint64_t(state) << (2 * i);
      }
    }
    for (size_t i = 1; i < n; ++i)
      for (size_t j = 0; j < i; ++j) {
        const auto diff = words[i] ^ words[j];
        const auto changed = (diff | (diff >> 1)) & 0x5555555555555555ULL;
        if (!changed || (changed & (changed - 1))) continue;
        neighbors[i] |= mask{1} << j;
        neighbors[j] |= mask{1} << i;
      }
    components = count();
    return true;
  }

  // gain() has already counted non-reference observations in each
  // touched class for the current candidate.
  bool score(grow& g, const pattern& p, double& value) const noexcept {
    const auto& c = g.input.columns[p.site];
    if (!g.work.take(1 + c.size + 2 * g.count)) return false;
    mask states[4]{};
    auto& reference = states[__builtin_ctz(unsigned(c.reference_mask))];
    reference = all;
    for (size_t j = 0; j < c.size; ++j) {
      const auto [tip, allele] = c.deviations[j];
      const auto i = g.membership[tip];
      const auto bit = mask{1} << i;
      states[__builtin_ctz(unsigned(allele))] |= bit;
      if (g.cells[i].deviations == g.cells[i].size) reference &= ~bit;
    }
    const auto after = count(states);
    if (after > components)
      value = (components == 1 ? 0.6 : 0.0) + 0.4 * double(after - components);
    return true;
  }
};
} // namespace

bool discover_growth(topology_bound_input input, const double* prices, size_t columns, uint64_t pass,
                     uint64_t width, uint64_t starts, uint64_t seed, memory_budget& memory,
                     topology_bound_meter& work, wide_recipe& out, growth_report& report,
                     error& err, bool rolling) noexcept {
  report = {};
  if (!input.columns || !input.leaves || input.leaves >= SIZE_MAX || input.sites > SIZE_MAX / 2 || !prices ||
      columns < input.sites || width < 2 || width > max_width || !starts)
    return fail(err, errc::malformed, columns, "invalid all-terminal growth parameters");
  const auto before = out.primitives.size();
  grow g{input,
         prices,
         work,
         out,
         err,
         buffer<pattern>{memory, true},
         buffer<size_t>{memory, true},
         buffer<size_t>{memory, true},
         buffer<uint8_t>{memory, true},
         buffer<cell>{memory, true}};
  if (!g.run(pass, size_t(width), starts, seed, report, rolling)) return false;
  report.offered = out.primitives.size() - before;
  return true;
}

bool projection_anchor(const topology_weighted_bank& bank, size_t row, uint64_t* sites, size_t& n,
                       uint64_t& debit, topology_bound_meter& work, error& err) noexcept {
  n = debit = 0;
  if (!work.take()) return false;
  if (!sites || !bank.initialized || row >= bank.rows.size())
    return fail(err, errc::malformed, row, "invalid projection anchor");
  const auto& w = bank.rows[row];
  if (w.kind != topology_weight_kind::projection || w.count < 2 || w.count > max_width) return true;
  if (!w.excess.denominator || w.first > bank.coordinates.size() ||
      w.count > bank.coordinates.size() - w.first)
    return fail(err, errc::malformed, row, "invalid projection anchor extent");
  if (!w.excess.numerator || w.excess.numerator % w.excess.denominator) return true;
  if (!work.take(w.count)) return false;
  for (size_t i = 0; i < w.count; ++i) {
    const auto& cell = bank.coordinates[w.first + i];
    if (!cell.site || cell.site > bank.basis.sites || (i && cell.site <= sites[i - 1]) ||
        !cell.factor.denominator || !cell.factor.numerator)
      return fail(err, errc::malformed, row, "invalid projection anchor site");
    if (cell.factor.numerator != cell.factor.denominator) return true;
    sites[i] = cell.site;
  }
  n = w.count;
  debit = w.excess.numerator / w.excess.denominator;
  return true;
}

bool canonical_projection_classes(topology_bound_input input, memory_budget& memory,
                                  topology_bound_meter& work, buffer<size_t>& classes,
                                  error& err) noexcept {
  classes.clear();
  if (!input.sites || input.sites > SIZE_MAX / 2 || !input.columns || !input.leaves ||
      input.leaves >= SIZE_MAX)
    return fail(err, errc::invalid_graph, input.sites, "invalid projection classes");
  buffer<size_t> result{memory, true};
  if (!work.take(input.sites) || !result.resize(input.sites, err)) return false;
  wide_recipe empty{memory};
  grow g{input, nullptr, work, empty, err, buffer<pattern>{memory, true},
         buffer<size_t>{memory, true}, buffer<size_t>{memory, true},
         buffer<uint8_t>{memory, true}, buffer<cell>{memory, true}};
  if (!g.collect(true, result.data())) return false;
  classes = static_cast<buffer<size_t>&&>(result);
  return true;
}

void operand_history::observe(size_t n) noexcept {
  // An interrupted search can discard an uncommitted suffix.
  while (count && end[count - 1] > n) --count;
  if (!n || (count && end[count - 1] == n)) return;
  if (count == capacity) {
    for (size_t i = 1; i < count; ++i) end[i - 1] = end[i];
    --count;
  }
  end[count++] = n;
}

double operand_priority(double slack, unsigned degree, unsigned cohorts, bool historical) noexcept {
  if (!historical) return slack;
  // Discount a frequent partner within one price unit. A batch of many
  // variants carries less evidence than participation in successive fits.
  return slack - 0.25 * degree / (degree + 1.0) - 0.75 * cohorts / (cohorts + 1.0);
}

uint64_t mutation_pass(uint64_t pass, const width_report* w) noexcept {
  if (!w || w->cursor == UINT64_MAX) return pass;
  return w->cursor + (w->period ? w->calls % w->period : w->calls);
}

bool mutate_operands(topology_bound_input input, const double* prices, const uint32_t* target,
                     const wide_recipe& parents, uint64_t pass, size_t limit, memory_budget& memory,
                     topology_bound_meter& work, wide_recipe& candidates, uint64_t& mutations,
                     error& err, width_report* widths, size_t partner_pairs) noexcept {
  if (!input.columns || !input.sites || input.sites > SIZE_MAX / 2 || !input.leaves ||
      input.leaves >= SIZE_MAX || !prices || &parents == &candidates)
    return fail(err, errc::malformed, input.sites, "invalid mutation domain");
  if (partner_pairs > parents.primitives.size() / 2 || (partner_pairs && !widths))
    return fail(err, errc::malformed, partner_pairs, "invalid mutation partners");
  if (!limit || parents.primitives.empty()) return true;
  // Advance only the mutation draw. Dual prices, the panel ranking,
  // challenger order and all other separators follow the real pass.
  pass = mutation_pass(pass, widths);
  const auto tips = size_t(input.leaves) + 1;
  buffer<size_t> classes{memory, true};
  grow g{input, prices, work, candidates, err, buffer<pattern>{memory, true},
         buffer<size_t>{memory, true}, buffer<size_t>{memory, true},
         buffer<uint8_t>{memory, true}, buffer<cell>{memory, true}};
  if (!work.take(input.sites) || !classes.resize(input.sites, err) ||
      !g.collect(true, classes.data()) || !work.take(tips) || !g.membership.resize(tips, err) ||
      !work.take(tips) || !g.states.resize(tips, err) || !work.take(tips) ||
      !g.cells.resize(tips, err)) return false;
  // Maintain the partition induced by the union with the other endpoint.
  // Its additional distinct words predict extra edges of the incidence
  // graph. Only the exact cycle rank on both final supports earns credit.
  grow joint{input, prices, work, candidates, err, buffer<pattern>{memory, true},
             buffer<size_t>{memory, true}, buffer<size_t>{memory, true},
             buffer<uint8_t>{memory, true}, buffer<cell>{memory, true}};
  if (partner_pairs && (!work.take(tips) || !joint.membership.resize(tips, err) ||
      !work.take(tips) || !joint.states.resize(tips, err) || !work.take(tips) ||
      !joint.cells.resize(tips, err))) return false;

  // Every alternative has to earn its own integer debit before it can
  // be paired. Joint split counts only rank the finite candidate menu.
  const bool wide = widths && widths->wide_edits;
  const auto probe = [&](const uint64_t* sites, size_t width, size_t floor, double price,
                         double challenge, bool paired) noexcept {
    if (wide) ++widths->wide_probes;
    topology_counted_block computed{memory};
    uint64_t metric{};
    const auto price_block = wide ? count_topology_edit : count_topology_block;
    if (!price_block(input, sites, width, memory, work, computed, err) ||
        !topology_structure_detail::metric_floor(computed, width, memory, work, metric, err))
      return false;
    if (widths) {
      ++widths->checked_all;
      if (width >= 27) ++widths->checked[width - 27];
    }
    const auto common = metric > computed.lower ? metric : computed.lower;
    auto lower = common;
    if (paired && width >= 27 && width <= 30) ++widths->partner_prefixes;
    if ((paired || wide) && computed.components >= 3 && computed.components <= 8 && computed.rows.size() <= 512) {
      topology_attachment_result bound{};
      if (!topology_attachment_floor(computed.rows.data(), computed.rows.size(), width,
                                     memory, work, bound, err)) return false;
      ++widths->partner_charts;
      if (bound.lower > common) {
        ++widths->partner_raises;
        lower = bound.lower;
      }
    }
    if (lower <= floor) return true;
    const auto debit = lower - floor;
    if (price > double(debit) + (paired ? 3.01 : 1.01) && (!target || challenge > double(debit))) return true;
    const auto kind = lower > common ? hybrid_kind::network :
                      lower > computed.rows.size() - 1 ? hybrid_kind::connector : hybrid_kind::diversity;
    if (!g.issue(sites, width, debit, kind)) return false;
    if (widths) {
      ++widths->offered_all;
      if (wide) ++widths->wide_offers;
      if (width >= 27) ++widths->offered[width - 27];
    }
    return true;
  };

  // Spread the wide offers across sweeps so early insertions cannot take
  // every slot. Interleave local changes with a longer regrowth on half
  // of the last sweep, rotating the retained core between passes.
  // A full sweep of parents precedes each new deletion position.
  for (size_t trial = 0; trial < 4; ++trial) {
    const auto ceiling = wide ? limit - (limit / 4) * (3 - trial) : limit;
    size_t ordinal{};
    for (const auto& parent : parents.primitives) {
      if (!work.take()) return false;
      if (!is_projection(parent.kind) || parent.count < 2 || parent.count > max_width ||
          parent.first > parents.labels.size() || parent.count > parents.labels.size() - parent.first)
        return fail(err, errc::malformed, parent.first, "invalid mutation parent");
      if (candidates.primitives.size() >= ceiling) break;
      const auto salt = mix(++ordinal ^ mix(pass));
      const bool paired = ordinal <= 2 * partner_pairs;
      if ((!wide && !paired && !trial && parent.count == max_width) || trial > parent.count) continue;
      const auto drop = trial || parent.count == max_width
                      ? (salt % parent.count + trial + parent.count - 1) % parent.count : parent.count;
      // One sweep truncates long parents to a rotating prefix of at most
      // 26 sites. The other sweeps retain insertions and substitutions.
      const auto remove = paired && trial == 1 && parent.count > 26 ? parent.count - 26 :
                          wide && trial >= 2 && parent.count > trial + 1 ? trial : size_t{1};
      const bool regrow = wide && trial == 3 && parent.count >= 16 && !((ordinal + pass) % 2);
      bool erase[max_width]{};
      if (regrow) {
        size_t remaining = parent.count * (10 + mix(salt) % 39) / 100;
        if (!work.take(parent.count)) return false;
        for (size_t j = 0; remaining && j < parent.count; ++j) {
          erase[j] = mix(salt ^ mix(j + 1)) % (parent.count - j) < remaining;
          remaining -= erase[j];
        }
      }
      if (paired) {
        const auto& other = parents.primitives[(ordinal - 1) ^ 1];
        if (!is_projection(other.kind) || other.count < 2 || other.count > max_width ||
            other.first > parents.labels.size() || other.count > parents.labels.size() - other.first)
          return fail(err, errc::malformed, other.first, "invalid paired mutation parent");
        if (!work.take(tips) || !work.take(other.count)) return false;
        for (auto& i : joint.membership) i = 0;
        joint.count = 1;
        joint.cells[0].size = tips;
        for (size_t j = 0; j < other.count; ++j) {
          const auto label = parents.labels[other.first + j];
          if (!label.block || label.block > input.sites || label.tip != 1 ||
              (j && label.block <= parents.labels[other.first + j - 1].block))
            return fail(err, errc::malformed, label.block, "invalid paired mutation site");
          const auto id = classes[label.block - 1];
          if (id && !joint.split(g.patterns[id - 1])) return false;
        }
      }
      const bool guided = target && ((ordinal + trial + pass) % 2);
      if (!work.take(tips) || !work.take(parent.count)) return false;
      for (auto& i : g.membership) i = 0;
      g.count = 1;
      g.cells[0].size = tips;
      uint64_t sites[max_width]{}, omitted{};
      size_t width{}, floor{};
      double price{}, challenge{};
      for (size_t i = 0; i < parent.count; ++i) {
        const auto label = parents.labels[parent.first + i];
        const auto j = label.block;
        if (!j || j > input.sites || label.tip != 1 ||
            (i && j <= parents.labels[parent.first + i - 1].block))
          return fail(err, errc::malformed, j, "invalid mutation site");
        if (regrow ? erase[i] : drop < parent.count && (i + parent.count - drop) % parent.count < remove) {
          omitted = j;
          continue;
        }
        // A representative has the same partition on the reference and
        // every named tip. Keep the actual physical cost and site label.
        if (const auto id = classes[j - 1]) {
          const auto& p = g.patterns[id - 1];
          if (!g.split(p) || (paired && !joint.split(p))) return false;
          floor += p.states - 1;
        }
        sites[width++] = j;
        if (prices[j - 1] > 0) price += prices[j - 1];
        if (target) challenge += target[j - 1];
      }

      const auto start = width;
      while (width < max_width && candidates.primitives.size() < ceiling) {
        // Price several substitutions on the same core before following
        // the best insertion. Use the full representative catalogue on
        // every step, preserving the original physical site capacities.
        const bool fork = wide && (width == start || width + 1 == max_width);
        const bool connect = wide && g.count <= insertion_graph::capacity;
        if (!connect && g.count == tips) break;
        insertion_graph graph;
        if (connect && !graph.prepare(g, sites, width)) return false;
        const size_t breadth = fork ? 4 : 1;
        const pattern* shortlist[4]{};
        double scores[4]{};
        for (const auto& p : g.patterns) {
          size_t more{};
          if (!g.gain(p, more)) return false;
          ++mutations;
          if (width == start && p.site + 1 == omitted) continue;
          double fragmentation{};
          if (connect && !graph.score(g, p, fragmentation)) return false;
          if (!more) {
            if (!fragmentation) continue;
            if (!work.take(width)) return false;
            bool duplicate{};
            for (size_t j = 0; j < width; ++j) duplicate |= sites[j] == p.site + 1;
            if (duplicate) continue;
          }
          const auto cost = guided ? 0.75 * target[p.site] + 0.25 * p.excess : p.excess;
          const auto draw = mix(salt ^ mix(trial * max_width + width) ^ mix(p.site));
          size_t edges{};
          if (paired && !joint.gain(p, edges)) return false;
          const auto benefit = paired ? 0.25 * double(more) + 0.75 * double(edges) : double(more);
          const auto value = benefit + fragmentation - (p.states - 1) - cost + double(draw >> 32) / 8589934592.0;
          if (fork && !work.take(breadth)) return false;
          size_t pos{};
          while (pos < breadth && shortlist[pos] && scores[pos] >= value) ++pos;
          if (pos == breadth) continue;
          for (size_t j = breadth - 1; j > pos; --j) {
            shortlist[j] = shortlist[j-1];
            scores[j] = scores[j-1];
          }
          shortlist[pos] = &p;
          scores[pos] = value;
        }
        const auto* winner = shortlist[0];
        if (!winner) break;
        for (size_t j = 1; j < breadth && shortlist[j] && candidates.primitives.size() + 1 < ceiling; ++j) {
          const auto& next = *shortlist[j];
          uint64_t variant[max_width]{};
          if (!work.take(width + 1)) return false;
          size_t pos{};
          while (pos < width && sites[pos] < next.site + 1) {
            variant[pos] = sites[pos];
            ++pos;
          }
          variant[pos] = next.site + 1;
          for (size_t k = pos; k < width; ++k) variant[k+1] = sites[k];
          if (!probe(variant, width + 1, floor + next.states - 1, price + next.excess,
                     challenge + (target ? target[next.site] : 0), paired)) return false;
        }
        if (!g.split(*winner) || (paired && !joint.split(*winner)) || !work.take(width + 1)) return false;
        const auto next = winner->site + 1;
        size_t pos = width++;
        while (pos && sites[pos - 1] > next) {
          sites[pos] = sites[pos - 1];
          --pos;
        }
        sites[pos] = next;
        price += winner->excess;
        if (target) challenge += target[winner->site];
        floor += winner->states - 1;

        // Do not stop on a losing edit. Recompute the full contact and
        // metric debit at the edit and at progressively longer supports.
        const bool prefix = paired && width >= 27 && width <= 30;
        if (!prefix && g.count < tips && width < g.patterns.size() &&
            !mutation_probe(width, start, ordinal - 1, trial, pass, widths && widths->staggered)) continue;
        if (!probe(sites, width, floor, price, challenge, paired)) return false;
        if (candidates.primitives.size() >= limit) return true;
      }
    }
  }
  return true;
}

namespace {
// A compact v5 receipt encodes paid all-terminal projections as kind=w.
// Build a temporary search view so that reopening the receipt can propose
// their neighbours. Never change the paid weights, labels or cut ordinals
// in the evidence. Every generated neighbour gets its own fresh census.
bool exchange_view(topology_bound_input input, const wide_recipe& rows, const topology_weighted_bank& weights,
                   memory_budget& memory, topology_bound_meter& work, wide_recipe& view, growth_report& report,
                   error& err) noexcept {
  buffer<uint8_t> paid{memory, true};
  if (!work.take(rows.primitives.size()) || !paid.resize(rows.primitives.size(), err) ||
      !work.take(rows.selection.size())) return false;
  for (const auto& pick : rows.selection) {
    if (!pick.weight.numerator || pick.row >= paid.size()) continue;
    paid[pick.row] = 1;
  }
  const auto append = [&]<class T>(buffer<T>& destination, const T& value) noexcept {
    if (destination.size() == destination.capacity() && !work.take(destination.size())) return false;
    return destination.push(value, err);
  };
  if (!work.take(rows.primitives.size())) return false;
  for (size_t i = 0; i < rows.primitives.size(); ++i) {
    auto p = rows.primitives[i];
    if (p.kind == hybrid_kind::weight && paid[i]) {
      if (weights.basis.sites != input.sites || weights.basis.leaves != input.leaves)
        return fail(err, errc::malformed, i, "unrelated projection anchor domain");
      uint64_t sites[max_width]{}, debit{};
      size_t n{};
      if (!projection_anchor(weights, p.index, sites, n, debit, work, err)) return false;
      if (!n) continue;
      if (!work.take(n)) return false;
      p = {hybrid_kind::diversity, debit, view.labels.size(), n};
      for (size_t j = 0; j < n; ++j)
        if (!append(view.labels, hybrid_label{sites[j], 1})) return false;
      ++report.recovered;
    } else if (is_projection(p.kind)) {
      // Include unpaid native projections in the duplicate index too.
      if (!p.index || p.count < 2 || p.count > max_width || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(err, errc::malformed, i, "invalid projection exchange extent");
      const auto first = p.first;
      p.first = view.labels.size();
      if (!work.take(p.count)) return false;
      for (size_t j = 0; j < p.count; ++j)
        if (!append(view.labels, rows.labels[first + j])) return false;
    } else {
      continue;
    }
    // The local selection represents participation only, never a packing.
    if (paid[i] && !append(view.selection, topology_weight_selection{view.primitives.size(), {1, 1}}))
      return false;
    if (!append(view.primitives, p)) return false;
  }
  return true;
}

// The slot points to an existing recipe, never to an address that can be
// invalidated by a push. An omitted index of max_width means a complete
// recipe. Partial supports use debit zero, disjoint from all complete rows.
struct support_slot {
  size_t ordinal{}, omit{};
};

// Ordinary addition and exchange require a strict violation from the
// occupied words alone. Instead look for supports on which an extra site
// breaks connections between those words. These are speculative until
// the bounded network search and subsequent independent bank replay.
struct network_growth {
  static constexpr size_t width = 16, cells = 128;
  using bits = __uint128_t;
  struct offer {
    uint64_t sites[width]{};
    size_t n{};
    double score{};
  };
  grow& g;
  const wide_recipe& rows;
  growth_report& report;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<offer> queue{memory, true};
  bits adjacency[cells]{};
  size_t frequency[cells]{};

  bool prepare(const topology_counted_block& core) noexcept {
    const auto n = core.rows.size();
    if (!work.take(core.names_to_row.size()) || !work.take(n)) return false;
    for (size_t i = 0; i < n; ++i) {
      adjacency[i] = 0;
      frequency[i] = 0;
    }
    for (const auto i : core.names_to_row) ++frequency[i];
    for (size_t i = 0; i < n; ++i) {
      if (!work.take(i)) return false;
      for (size_t j = 0; j < i; ++j) {
        if (topology_network_detail::hamming(core.rows[i], core.rows[j]) != 1) continue;
        adjacency[i] |= bits{1} << j;
        adjacency[j] |= bits{1} << i;
      }
    }
    return true;
  }

  // All refinements of a single old word form a clique. Between distinct
  // cliques, an old unit edge remains iff the allele sets intersect. Thus
  // components of this contracted graph give the new count exactly.
  bool score(const topology_counted_block& core, const pattern& site, double paid,
             const uint64_t* support, size_t n, bool focused = false) noexcept {
    const auto count = core.rows.size();
    const auto& c = g.input.columns[site.site];
    if (!work.take(4 * count + 16) || !work.take(c.size)) return false;
    ++report.network_checked;
    size_t changed[cells]{};
    unsigned labels[cells]{};
    for (size_t j = 0; j < c.size; ++j) {
      const auto [v, mask] = c.deviations[j];
      const auto i = core.names_to_row[v];
      ++changed[i];
      labels[i] |= mask;
    }
    bits carriers[16]{};
    size_t words{};
    for (size_t i = 0; i < count; ++i) {
      if (changed[i] < frequency[i]) labels[i] |= c.reference_mask;
      words += unsigned(__builtin_popcount(labels[i]));
      for (auto mask = labels[i]; mask; mask &= mask - 1)
        carriers[mask & -mask] |= bits{1} << i;
    }
    const auto gap = paid + site.states - 1 + site.excess - double(words - 1);
    // At most five words are already handled by the small metric chart.
    // One unseen contact covering every component attains its floor.
    // Intersected prefixes can also separate by an ordinary two-contact
    // floor. Reserve some priority for the deeper network decisions.
    const double minimum = focused ? 1.0 : 2.0;
    if (words <= 5 || !(gap >= minimum - 1e-6 && gap < topology_network_arity + 1.0 - 1e-6))
      return true;
    for (unsigned k = 1; k < 16; ++k)
      carriers[k] = carriers[k & -k] | carriers[k & (k - 1)];
    bits unseen = (~bits{0}) >> (cells - count);
    size_t components{};
    while (unseen) {
      if (++components > topology_network_limits{}.components) return true;
      bits frontier = unseen & -unseen;
      unseen ^= frontier;
      while (frontier) {
        const auto i = uint64_t(frontier) ? __builtin_ctzll(uint64_t(frontier))
                                          : 64 + __builtin_ctzll(uint64_t(frontier >> 64));
        const auto more = adjacency[i] & carriers[labels[i]] & unseen;
        frontier = (frontier & (frontier - 1)) | more;
        unseen ^= more;
      }
    }
    if (components < 3) return true;
    // Prefer a new disconnected boundary, a low unseen budget and a
    // substantial improvement if the next integer price is certified.
    const auto needed = size_t(gap + 1e-6) + 1;
    const auto breaks = components - core.components;
    const auto priority = double(needed) - gap + 0.15 * double(breaks) - 0.125 * double(needed)
                          - (focused && needed == 2 ? 0.5 : 0.0);
    if (queue.size() == queue.capacity() && queue[queue.size() - 1].score >= priority) return true;
    if (!work.take(n + 1)) return false;
    offer candidate{};
    candidate.n = n + 1;
    candidate.score = priority;
    size_t k{};
    while (k < n && support[k] < site.site + 1) {
      candidate.sites[k] = support[k];
      ++k;
    }
    candidate.sites[k] = site.site + 1;
    for (; k < n; ++k) candidate.sites[k + 1] = support[k];
    if (!work.take((n + 1) * queue.size())) return false;
    for (const auto& other : queue)
      if (other.n == candidate.n && !__builtin_memcmp(other.sites, candidate.sites, candidate.n * sizeof(uint64_t)))
        return true;
    if (queue.size() < queue.capacity() && !queue.push({}, err)) return false;
    k = queue.size() - 1;
    while (k && queue[k - 1].score < priority) {
      queue[k] = queue[k - 1];
      --k;
    }
    queue[k] = candidate;
    return true;
  }

  bool sample(const hybrid_primitive& p, uint64_t salt, uint64_t checks) noexcept {
    if (p.count < 3 || p.count > width || g.patterns.empty()) return true;
    const auto skip = p.count == width || (p.count > 3 && (salt & 1)) ? mix(salt) % p.count : p.count;
    uint64_t support[width]{};
    size_t n{};
    double paid{};
    for (size_t i = 0; i < p.count; ++i) {
      if (i == skip) continue;
      const auto site = rows.labels[p.first + i].block;
      const auto& c = g.input.columns[site - 1];
      if (!work.take(c.size + 1)) return false;
      unsigned states = c.reference_mask;
      for (size_t j = 0; j < c.size; ++j) states |= c.deviations[j].mask;
      const auto price = g.prices[site - 1];
      paid += __builtin_popcount(states) - 1 + (price > 0 ? price : 0);
      support[n++] = site;
    }
    topology_counted_block core{memory};
    if (!project_topology_components(g.input, support, n, memory, work, core, err)) return false;
    if (core.rows.size() > cells || core.components > topology_network_limits{}.components) return true;
    if (!prepare(core)) return false;
    const auto start = mix(salt + 1) % g.patterns.size();
    const auto before = report.network_checked;
    for (size_t j = 0; j < g.patterns.size() && report.network_checked < checks &&
                       report.network_checked - before < 24; ++j) {
      const auto& candidate = g.patterns[(start + j) % g.patterns.size()];
      if (!work.take(n + 1)) return false;
      size_t k{};
      while (k < n && support[k] < candidate.site + 1) ++k;
      if (k < n && support[k] == candidate.site + 1) continue;
      if (!score(core, candidate, paid, support, n)) return false;
    }
    return true;
  }

  // Follow the incidence graph of *paid* supports. One substitution in
  // a fixed row cannot combine two or more of its neighbours. Instead
  // keep one or two paid sites, then refine the same partition along that
  // neighbourhood. At three prefixes test the effect of every sampled
  // extension on connectivity, including extensions with zero word gain.
  struct contact {
    size_t ordinal{}, next{};
  };
  bool focus(size_t start, uint64_t salt, uint64_t checks, uint64_t cutoff, bool two_hops) noexcept {
    grow walk{g.input, g.prices, work, g.out, err, buffer<pattern>{memory, true},
              buffer<size_t>{memory, true}, buffer<size_t>{memory, true},
              buffer<uint8_t>{memory, true}, buffer<cell>{memory, true}};
    buffer<size_t> classes{memory, true}, head{memory, true}, marked{memory, true};
    buffer<contact> links{memory, true};
    const auto tips = g.input.leaves + 1;
    if (!work.take(g.input.sites) || !classes.resize(g.input.sites, err) ||
        !walk.collect(true, classes.data()) || !work.take(2 * walk.patterns.size()) ||
        !head.resize(walk.patterns.size(), err) || !marked.resize(walk.patterns.size(), err) ||
        !work.take(tips) || !walk.membership.resize(tips, err) ||
        !work.take(tips) || !walk.states.resize(tips, err) ||
        !work.take(tips) || !walk.cells.resize(tips, err)) return false;
    // Index full-column equivalence classes. An overlapping donor may
    // use a different physical copy and a different width than the seed.
    for (size_t i = 0; i < rows.selection.size(); ++i) {
      if (!work.take()) return false;
      const auto& s = rows.selection[(start + i) % rows.selection.size()];
      if (!s.weight.numerator || s.row >= rows.primitives.size()) continue;
      const auto& p = rows.primitives[s.row];
      if (!is_projection(p.kind)) continue;
      if (!work.take(p.count)) return false;
      for (size_t j = 0; j < p.count; ++j) {
        const auto cls = classes[rows.labels[p.first + j].block - 1];
        if (!cls) continue;
        auto& next = head[cls - 1];
        if (!topology_network_detail::push(links, contact{s.row, next}, work, err)) return false;
        next = links.size();
      }
    }
    for (size_t turn = 0; turn < rows.selection.size() && report.network_checked < checks &&
                          work.used < cutoff; ++turn) {
      if (!work.take()) return false;
      const auto& s = rows.selection[(start + turn) % rows.selection.size()];
      if (!s.weight.numerator || s.row >= rows.primitives.size()) continue;
      const auto& p = rows.primitives[s.row];
      if (!is_projection(p.kind)) continue;
      const auto key = mix(salt ^ mix(s.row + 1));
      constexpr size_t capacity = 40;
      size_t pool[capacity]{}, count{};
      // Cycle independently through one/two forced sites and one/two
      // incidence hops. The neighbourhood never exceeds the same cap.
      const auto phase = turn + (salt >> 1);
      const size_t retain = 1 + (phase & 1);
      const bool farther = two_hops && !(phase & 2);
      auto include = [&](const hybrid_primitive& donor, size_t stop) {
        if (!work.take(donor.count)) return false;
        const auto offset = key % donor.count;
        for (size_t k = 0; k < donor.count && count < stop; ++k) {
          const auto site = rows.labels[donor.first + (offset + k) % donor.count].block;
          const auto cls = classes[site - 1];
          if (!cls || marked[cls - 1] == turn + 1) continue;
          marked[cls - 1] = turn + 1;
          pool[count++] = cls - 1;
        }
        return true;
      };
      if (!include(p, farther ? 16 : capacity)) return false;
      const auto seed_size = count;
      auto extend = [&](size_t first, size_t end, size_t stop) {
        for (size_t j = first; j < end && count < stop; ++j) {
          auto k = head[pool[j]];
          for (size_t seen = 0; k && seen < 6 && count < stop; ++seen) {
            if (!work.take()) return false;
            const auto link = links[k - 1];
            if (link.ordinal != s.row && !include(rows.primitives[link.ordinal], stop)) return false;
            k = link.next;
          }
        }
        return true;
      };
      if (!extend(0, seed_size, farther ? 24 : capacity) ||
          (farther && !extend(seed_size, count, capacity))) return false;
      if (count < 4 || seed_size < retain) continue;
      if (!work.take(tips)) return false;
      for (auto& i : walk.membership) i = 0;
      walk.count = 1;
      walk.cells[0].size = tips;
      uint64_t support[8]{};
      double paid{};
      for (size_t n = 0; n < count && n <= 8 && report.network_checked < checks &&
                         work.used < cutoff; ++n) {
        if ((n == 3 || n == 5 || n == 8) && walk.count <= cells) {
          topology_counted_block core{memory};
          if (!project_topology_components(g.input, support, n, memory, work, core, err)) return false;
          if (core.components <= topology_network_limits{}.components) {
            if (!prepare(core)) return false;
            const auto offset = mix(key + n) % (count - n);
            for (size_t j = 0; j < count - n && j < 12 && report.network_checked < checks; ++j) {
              const auto id = pool[n + (offset + j) % (count - n)];
              if (!score(core, walk.patterns[id], paid, support, n, true)) return false;
            }
          }
        }
        if (n == 8 || n + 1 == count || report.network_checked >= checks) break;
        // A rotating seed keeps the search local. Thereafter favour
        // distinct-word gain net of the candidate's actual LP price.
        size_t pick = n;
        if (n >= retain) {
          double best{};
          for (size_t k = n; k < count; ++k) {
            const auto& a = walk.patterns[pool[k]];
            size_t more{};
            if (!walk.gain(a, more)) return false;
            const auto gain = double(more) - (a.states - 1) - a.excess;
            if (k == n || gain > best) {
              pick = k;
              best = gain;
            }
          }
        }
        const auto id = pool[pick];
        pool[pick] = pool[n];
        const auto& a = walk.patterns[id];
        if (!walk.split(a) || !work.take(n + 1)) return false;
        paid += a.states - 1 + a.excess;
        size_t j = n;
        while (j && support[j - 1] > a.site + 1) {
          support[j] = support[j - 1];
          --j;
        }
        support[j] = a.site + 1;
      }
    }
    return true;
  }

  bool run(uint64_t pass, const regrowth_options& options, size_t limit, wide_recipe& added,
           bool focused) noexcept {
    const auto probes = size_t(options.network_probes);
    const auto screens = probes >= 24 ? 96 : probes * 4;
    if (!queue.reserve(screens, err)) return false;
    const auto start = mix(options.seed + pass) % rows.selection.size();
    const auto allowance = (work.limit - work.used) / 3;
    const auto cutoff = work.used + allowance;
    if (focused && !focus(start, options.seed + pass, options.network_checks, cutoff,
                          options.focus_two_hops)) return false;
    for (size_t j = 0; !focused && j < rows.selection.size() && report.network_checked < options.network_checks &&
                       work.used < cutoff; ++j) {
      if (!work.take()) return false;
      const auto& s = rows.selection[(start + j) % rows.selection.size()];
      if (!s.weight.numerator || s.row >= rows.primitives.size()) continue;
      const auto& p = rows.primitives[s.row];
      if (is_projection(p.kind) && !sample(p, mix(options.seed ^ mix(s.row + pass)), options.network_checks))
        return false;
    }
    if (queue.empty()) return true;
    wide_recipe offers{memory};
    if (!offers.primitives.reserve(queue.size(), err) ||
        !offers.labels.reserve(queue.size() * width, err)) return false;
    for (const auto& trial : queue) {
      if (!work.take(trial.n + 1) ||
          !offers.primitives.push({hybrid_kind::diversity, 0, offers.labels.size(), trial.n}, err))
        return false;
      for (size_t j = 0; j < trial.n; ++j)
        if (!offers.labels.push({trial.sites[j], 1}, err)) return false;
    }
    topology_weighted_bank empty{memory};
    counter_points points{memory};
    hybrid_repack fit{memory};
    if (!work.take(g.input.sites) || !fit.dual.resize(g.input.sites, err)) return false;
    for (size_t j = 0; j < g.input.sites; ++j) fit.dual[j] = g.prices[j];
    network_report result{};
    // Divide the remaining credit between the probes, leaving a share
    // for the cheaper screens and final reconstruction of the slate.
    const auto quota = probes < queue.size() ? probes : queue.size();
    const auto credit = (work.limit - work.used) / (quota + 1);
    if (!credit) return true;
    const auto probe_work = credit < 2'000'000 ? credit : 2'000'000;
    const bool ok = reprice_networks(g.input, empty, fit, points, added, pass,
                                     {width, screens, probes, limit, probe_work},
                                     result, memory, work, err, &offers);
    report.network_probed = result.probes;
    return ok;
  }
};

struct exchanges {
  grow& g;
  const wide_recipe& rows;
  growth_report& report;
  size_t limit{};
  buffer<support_slot> seen;
  buffer<uint64_t> words;
  buffer<size_t> dictionary;
  memory_budget& memory;
  size_t probe_limit{};
  bool support_keys{};

  bool networks(uint64_t pass, regrowth_options options, bool focused) noexcept {
    if (focused) {
      options.network_checks = options.focus_checks;
      options.network_probes = options.focus_probes;
      options.network_work = options.focus_work;
    }
    const auto allowance = g.work.limit - g.work.used;
    if (!options.network_checks || !options.network_probes || !options.network_work ||
        report.offered >= limit || allowance < 4) return true;
    auto local = g.work;
    local.limit = local.used + (options.network_work < allowance / 4 ? options.network_work : allowance / 4);
    error reason{};
    wide_recipe added{memory};
    growth_report slate{};
    const bool success = network_growth{g, rows, slate, memory, local, reason}.run(
        pass, options, limit - report.offered, added, focused);
    if (focused) {
      report.focus_checked = slate.network_checked;
      report.focus_probed = slate.network_probed;
      report.focus_work = local.used - g.work.used;
    } else {
      report.network_checked = slate.network_checked;
      report.network_probed = slate.network_probed;
      report.network_work = local.used - g.work.used;
    }
    g.work.used = local.used;
    g.work.next_clock_check = local.next_clock_check;
    if (!success) {
      // Discard the whole speculative slate on local exhaustion. A global
      // cancellation or deadline must still interrupt this exchange pass.
      if (local.stop == topology_bound_stop::work_limit && reason.code == errc::none) return g.work.take(0);
      g.work.stop = local.stop;
      g.err = reason;
      return false;
    }
    if (!g.work.take(0)) return false;
    for (const auto& p : added.primitives) {
      if (report.offered >= limit) break;
      if (!is_projection(p.kind) || !p.index || p.count < 2 || p.count > max_width ||
          p.first > added.labels.size() || p.count > added.labels.size() - p.first)
        return fail(g.err, errc::invalid_graph, p.index, "invalid priced network offering");
      uint64_t sites[max_width]{};
      if (!g.work.take(p.count)) return false;
      for (size_t j = 0; j < p.count; ++j) sites[j] = added.labels[p.first + j].block;
      bool fresh{};
      const auto next = rows.primitives.size() + g.out.primitives.size();
      if (!insert(sites, p.count, p.index, next, max_width, fresh)) return false;
      if (!fresh) continue;
      if (!g.issue(sites, p.count, p.index, p.kind)) return false;
      ++report.offered;
      if (focused) ++report.focus_offered;
      else ++report.network_offered;
    }
    return true;
  }

  bool insert(const uint64_t* sites, size_t n, size_t debit, size_t id, size_t omit, bool& fresh) noexcept {
    fresh = false;
    if (!g.work.take(n + 1)) return false;
    auto h = mix(support_keys && debit ? 1 : debit);
    for (size_t j = 0; j < n; ++j) h = mix(h ^ sites[j]);
    size_t i = h % seen.size();
    while (seen[i].ordinal) {
      if (!g.work.take(n + 1)) return false;
      const auto k = seen[i].ordinal - 1;
      const auto& owner = k < rows.primitives.size() ? rows : g.out;
      const auto& p = owner.primitives[k < rows.primitives.size() ? k : k - rows.primitives.size()];
      const auto drop = seen[i].omit;
      const auto known = drop == max_width ? p.index : 0;
      if ((known == debit || (support_keys && known && debit)) && n + size_t(drop < p.count) == p.count) {
        size_t j{};
        while (j < n && owner.labels[p.first + j + size_t(j >= drop)].block == sites[j]) ++j;
        if (j == n) {
          // A projection on the same support can have a strictly stronger
          // connector or network debit. Index the strongest one, leaving
          // earlier rows intact for any cuts that refer to them.
          if (debit > known) {
            seen[i] = {id + 1, omit};
            fresh = true;
          }
          return true;
        }
      }
      if (++i == seen.size()) i = 0;
    }
    seen[i] = {id + 1, omit};
    fresh = true;
    return true;
  }

  // The cheap distinct-word score can be zero even on a separating
  // support. Test deletions and pure additions before filtering on it.
  bool probe(const uint64_t* sites, size_t n, size_t floor, double price, double* margin = nullptr) noexcept {
    if (margin) ++report.regrow_checks;
    else {
      if (n < 2 || report.offered >= limit || report.connector_probes >= probe_limit) return true;
      ++report.connector_probes;
    }
    topology_counted_block computed{memory};
    uint64_t metric{};
    if (!count_topology_block(g.input, sites, n, memory, g.work, computed, g.err) ||
        !topology_structure_detail::metric_floor(computed, n, memory, g.work, metric, g.err)) return false;
    const auto lower = metric > computed.lower ? metric : computed.lower;
    if (margin) *margin = double(lower) - double(floor) - price;
    if (lower <= floor || double(lower - floor) <= price + 1e-6) return true;
    const auto debit = lower - floor;
    bool fresh{};
    const auto next = rows.primitives.size() + g.out.primitives.size();
    if (!insert(sites, n, debit, next, max_width, fresh)) return false;
    if (!fresh) return true;
    const auto kind = lower > computed.rows.size() - 1 ? hybrid_kind::connector : hybrid_kind::diversity;
    if (!g.issue(sites, n, debit, kind)) return false;
    ++report.offered;
    return true;
  }

  bool neighbors(const hybrid_primitive& p) noexcept {
    if (!g.work.take(p.count)) return false;
    uint64_t base[max_width]{}, candidate[max_width]{};
    unsigned floors[max_width]{};
    size_t floor{};
    double price{};
    for (size_t j = 0; j < p.count; ++j) {
      base[j] = rows.labels[p.first + j].block;
      const auto& c = g.input.columns[base[j] - 1];
      if (!g.work.take(c.size + 1)) return false;
      unsigned states = c.reference_mask;
      for (size_t k = 0; k < c.size; ++k) states |= c.deviations[k].mask;
      floors[j] = unsigned(__builtin_popcount(states) - 1);
      floor += floors[j];
      const auto x = g.prices[base[j] - 1];
      if (x > 0) price += x;
    }
    if (p.count > 2) {
      for (size_t drop = 0; drop < p.count; ++drop) {
        if (report.connector_probes == probe_limit || report.offered == limit) return true;
        if (!g.work.take(p.count)) return false;
        for (size_t j = 0; j + 1 < p.count; ++j) candidate[j] = base[j + size_t(j >= drop)];
        const auto x = g.prices[base[drop] - 1];
        if (!probe(candidate, p.count - 1, floor - floors[drop], price - (x > 0 ? x : 0))) return false;
      }
    }
    if (p.count == max_width) return true;
    for (const auto& pattern : g.patterns) {
      if (report.connector_probes == probe_limit || report.offered == limit) break;
      if (!g.work.take(p.count + 1)) return false;
      const auto site = pattern.site + 1;
      size_t pos{};
      while (pos < p.count && base[pos] < site) {
        candidate[pos] = base[pos];
        ++pos;
      }
      if (pos < p.count && base[pos] == site) continue;
      candidate[pos] = site;
      for (size_t j = pos; j < p.count; ++j) candidate[j + 1] = base[j];
      if (!probe(candidate, p.count + 1, floor + pattern.states - 1, price + pattern.excess)) return false;
    }
    return true;
  }

  // A full word needs exactly 64 bits at width 32. Clearing a pair of
  // bits gives the partition for a deletion without packing all sites again.
  bool partition(uint64_t mask) noexcept {
    if (!g.work.take(dictionary.size()) || !g.work.take(words.size())) return false;
    for (auto& index : dictionary) index = 0;
    g.count = 0;
    for (size_t t = 0; t < words.size(); ++t) {
      const auto word = words[t] & mask;
      size_t i = mix(word) % dictionary.size();
      while (dictionary[i] && (words[dictionary[i] - 1] & mask) != word) {
        if (!g.work.take()) return false;
        if (++i == dictionary.size()) i = 0;
      }
      if (!dictionary[i]) {
        dictionary[i] = t + 1;
        g.cells[g.count].size = 0;
        g.membership[t] = g.count++;
      } else {
        g.membership[t] = g.membership[dictionary[i] - 1];
      }
      ++g.cells[g.membership[t]].size;
    }
    return true;
  }

  bool extend(const uint64_t* retained, size_t n, size_t floor, double price) noexcept {
    for (const auto& pattern : g.patterns) {
      size_t increase{};
      if (!g.gain(pattern, increase)) return false;
      ++report.patterns;
      const auto cost = floor + pattern.states - 1;
      const auto changes = g.count + increase - 1;
      if (changes <= cost || double(changes - cost) <= price + pattern.excess + 1e-6) continue;
      const size_t debit = changes - cost;
      if (!g.work.take(n + 1)) return false;
      uint64_t candidate[max_width]{};
      size_t pos{};
      const auto site = pattern.site + 1;
      while (pos < n && retained[pos] < site) {
        candidate[pos] = retained[pos];
        ++pos;
      }
      if (pos < n && retained[pos] == site) continue;
      candidate[pos] = site;
      for (size_t j = pos; j < n; ++j) candidate[j + 1] = retained[j];
      bool fresh{};
      const auto next = rows.primitives.size() + g.out.primitives.size();
      if (!insert(candidate, n + 1, debit, next, max_width, fresh)) return false;
      if (!fresh) continue;
      if (!g.issue(candidate, n + 1, debit)) return false;
      if (++report.offered == limit) break;
    }
    return true;
  }

  bool anchor(size_t id) noexcept {
    const auto& p = rows.primitives[id];
    if (!g.work.take(words.size())) return false;
    for (auto& w : words) w = 0;
    const auto* labels = rows.labels.data() + p.first;
    unsigned floors[max_width]{};
    for (size_t j = 0; j < p.count; ++j) {
      const auto& c = g.input.columns[labels[j].block - 1];
      if (!g.work.take(c.size + 1)) return false;
      unsigned states = c.reference_mask;
      for (size_t k = 0; k < c.size; ++k) {
        const auto [tip, allele] = c.deviations[k];
        states |= allele;
        // The reference maps to zero. collect() checked literal alleles.
        const auto v = __builtin_ctz(unsigned(allele)) ^ __builtin_ctz(unsigned(c.reference_mask));
        words[tip] |= uint64_t(v) << (2 * j);
      }
      floors[j] = unsigned(__builtin_popcount(states) - 1);
    }
    ++report.starts;
    for (size_t omit = 0; omit <= p.count && report.offered < limit; ++omit) {
      // A width-32 base permits every replacement, but no pure addition.
      if (omit == max_width) break;
      if (!g.work.take(p.count)) return false;
      uint64_t kept[max_width]{};
      size_t n{}, floor{};
      double price{};
      for (size_t j = 0; j < p.count; ++j) {
        if (j == omit) continue;
        kept[n++] = labels[j].block;
        floor += floors[j];
        const auto x = g.prices[labels[j].block - 1];
        if (x > 0) price += x;
      }
      bool fresh{};
      if (!insert(kept, n, 0, id, omit, fresh)) return false;
      if (!fresh) continue;
      const uint64_t mask = omit < p.count ? ~(uint64_t{3} << (2 * omit)) : UINT64_MAX;
      if (!partition(mask) || !extend(kept, n, floor, price)) return false;
    }
    return true;
  }

  // Splitting Hamming-one components can raise the connector floor even
  // when the new site creates no additional occupied word. Use a cheap
  // census on a rotating sample to select the next extension. Its bonus
  // is a ranking feature only. probe() recomputes the actual lower bound.
  bool component_step(uint64_t* core, size_t& n, size_t& floor, double& price, uint64_t stream,
                      uint64_t budget, bool& advanced) noexcept {
    advanced = false;
    if (g.patterns.empty()) return true;
    const auto offset = mix(stream) % g.patterns.size();
    const pattern* winner{};
    double best{};
    size_t position{}, screened{};
    for (size_t j = 0; j < g.patterns.size() && screened < 12; ++j) {
      // Reserve one check for rebuilding the selected projection.
      if (report.component_checks + report.regrow_checks + 1 >= budget) break;
      if (!g.work.take(n + 1)) return false;
      const auto& a = g.patterns[(offset + j) % g.patterns.size()];
      uint64_t trial[max_width]{};
      const auto site = a.site + 1;
      size_t k{};
      while (k < n && core[k] < site) {
        trial[k] = core[k];
        ++k;
      }
      if (k < n && core[k] == site) continue;
      trial[k] = site;
      for (size_t i = k; i < n; ++i) trial[i + 1] = core[i];
      topology_counted_block census{memory};
      if (!project_topology_components(g.input, trial, n + 1, memory, g.work, census, g.err)) return false;
      ++report.component_checks;
      ++screened;
      // One extra connector is unavoidable when disconnected. Further
      // fragmentation is a weaker predictor since contacts can be shared.
      double merit = double(census.rows.size()) - double(a.states) - a.excess;
      if (census.components > 1)
        merit += 1.0 + 0.25 * double(63 - __builtin_clzll(census.components));
      if (!winner || merit > best) {
        winner = &a;
        best = merit;
        position = k;
      }
    }
    if (!winner) return true;
    if (!g.work.take(n + 1)) return false;
    for (size_t j = n; j > position; --j) core[j] = core[j - 1];
    core[position] = winner->site + 1;
    ++n;
    floor += winner->states - 1;
    price += winner->excess;
    const auto before = report.offered;
    double margin{};
    if (!probe(core, n, floor, price, &margin)) return false;
    report.component_offered += report.offered - before;
    advanced = true;
    return true;
  }

  // Thin a paid support, then keep growing even across a nonviolated
  // prefix. Every violated extension is eligible for the current batch.
  bool regrow(const hybrid_primitive& p, uint64_t pass, uint64_t stream,
              const regrowth_options& options) noexcept {
    if (!g.work.take(p.count + 1)) return false;
    ++report.regrow_starts;
    constexpr size_t fractions[]{5, 7, 9};
    constexpr double jitter[]{0.25, 0.50, 1.05};
    auto left = p.count * fractions[pass % 3] / 10;
    auto random = [&]() noexcept { return mix(stream += 0x9e3779b97f4a7c15ULL); };
    uint64_t core[max_width]{}, candidate[max_width]{};
    size_t n{}, floor{};
    double price{};
    for (size_t j = 0; j < p.count && left; ++j) {
      if (random() % (p.count - j) >= left) continue;
      --left;
      const auto site = rows.labels[p.first + j].block;
      core[n++] = site;
      const auto& c = g.input.columns[site - 1];
      if (!g.work.take(c.size + 1)) return false;
      unsigned states = c.reference_mask;
      for (size_t k = 0; k < c.size; ++k) states |= c.deviations[k].mask;
      floor += unsigned(__builtin_popcount(states) - 1);
      const auto x = g.prices[site - 1];
      if (x > 0) price += x;
    }
    const auto budget = options.checks;
    if (options.components) {
      // Use multiple anchors even on a small allowance. A single terminal
      // extension can be neutral, so allow up to three consecutive steps.
      for (unsigned step = 0; step < 3 && n < max_width && report.offered < limit; ++step) {
        bool advanced{};
        if (!component_step(core, n, floor, price, random(), budget, advanced)) return false;
        if (!advanced) break;
      }
      return true;
    }
    while (n < max_width && report.offered < limit && report.regrow_checks < budget) {
      const pattern* winner{};
      double best{};
      size_t pos{};
      for (const auto& a : g.patterns) {
        if (report.regrow_checks >= budget || report.offered >= limit) break;
        if (!g.work.take(n + 1)) return false;
        size_t k{};
        const auto site = a.site + 1;
        while (k < n && core[k] < site) {
          candidate[k] = core[k];
          ++k;
        }
        if (k < n && core[k] == site) continue;
        candidate[k] = site;
        for (size_t j = k; j < n; ++j) candidate[j + 1] = core[j];
        double margin{};
        if (!probe(candidate, n + 1, floor + a.states - 1, price + a.excess, &margin)) return false;
        const auto merit = margin + jitter[pass % 3] * (double(random() >> 32) / 4294967296.0);
        if (!winner || merit > best) {
          winner = &a;
          pos = k;
          best = merit;
        }
      }
      if (!winner) break;
      if (!g.work.take(n + 1)) return false;
      for (size_t j = n; j > pos; --j) core[j] = core[j - 1];
      core[pos] = winner->site + 1;
      ++n;
      floor += winner->states - 1;
      price += winner->excess;
    }
    return true;
  }

  bool run(uint64_t pass, regrowth_options options) noexcept {
    // At most one context per deletion and one per addition. Size the
    // table from paid rows only, plus the old complete supports and cap.
    size_t contexts{};
    if (!g.work.take(rows.selection.size())) return false;
    for (const auto& s : rows.selection) {
      if (!s.weight.numerator || s.row >= rows.primitives.size()) continue;
      const auto& p = rows.primitives[s.row];
      if (!is_projection(p.kind)) continue;
      if (p.count > max_width || contexts > SIZE_MAX - p.count - 1)
        return fail(g.err, errc::overflow, s.row, "growth exchange contexts overflow");
      contexts += p.count + 1;
    }
    if (!contexts) return true;
    support_keys = probe_limit || options.checks || options.weights || options.network_work || options.focus_work;
    if (contexts > SIZE_MAX / 2 - limit || rows.primitives.size() > SIZE_MAX / 2 - limit - contexts ||
        g.input.leaves >= SIZE_MAX / 2)
      return fail(g.err, errc::overflow, contexts, "growth exchange index overflows");
    const auto count = 2 * (rows.primitives.size() + limit + contexts);
    if (!g.work.take(count) || !seen.resize(count, g.err)) return false;
    for (size_t next = 0; next < rows.primitives.size();) {
      if (!g.work.take()) return false;
      const auto i = next++;
      const auto& p = rows.primitives[i];
      if (!is_projection(p.kind)) continue;
      if (!support_keys && p.kind != hybrid_kind::diversity) {
        // A stronger debit on the same sites must still suppress a
        // duplicate. Reindex once, and only for a mixed catalog. Keep
        // the historical hash and work trace on diversity-only inputs.
        support_keys = true;
        if (!g.work.take(count)) return false;
        for (auto& slot : seen) slot = {};
        next = 0;
        continue;
      }
      if (!p.index || p.count < 2 || p.count > max_width || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(g.err, errc::malformed, i, "invalid growth exchange row");
      if (!g.work.take(p.count)) return false;
      uint64_t sites[max_width]{};
      for (size_t j = 0; j < p.count; ++j) {
        const auto label = rows.labels[p.first + j];
        if (!label.block || label.block > g.input.sites || label.tip != 1 ||
            (j && label.block <= sites[j - 1]))
          return fail(g.err, errc::malformed, i, "invalid growth exchange site");
        sites[j] = label.block;
      }
      bool fresh{};
      if (!insert(sites, p.count, p.index, i, max_width, fresh)) return false;
    }
    if (options.focus_only) {
      limit -= options.reserve;
      return networks(pass, options, true);
    }
    const auto tips = size_t(g.input.leaves) + 1;
    if (!g.collect(probe_limit || options.checks) || !g.work.take(tips) || !words.resize(tips, g.err) || !g.work.take(2 * tips) ||
        !dictionary.resize(2 * tips, g.err) || !g.work.take(tips) || !g.membership.resize(tips, g.err) ||
        !g.work.take(tips) || !g.cells.resize(tips, g.err))
      return false;
    // Rotate the scan for a capped pass without changing per-context order.
    const auto offset = options.weights ? mix(pass + options.seed) % rows.selection.size()
                                        : pass % rows.selection.size();
    size_t j = offset;
    limit -= options.reserve;
    if (!networks(pass, options, false) || !networks(pass, options, true)) return false;
    if (options.checks) {
      auto index = mix(options.seed ^ mix(pass)) % rows.selection.size();
      for (size_t i = 0; i < rows.selection.size() && report.offered < limit &&
                         report.regrow_checks + report.component_checks + options.components < options.checks; ++i) {
        if (!g.work.take()) return false;
        const auto& s = rows.selection[index];
        if (s.weight.numerator && s.row < rows.primitives.size() &&
            is_projection(rows.primitives[s.row].kind) &&
            !regrow(rows.primitives[s.row], pass, mix(s.row ^ mix(pass) ^ options.seed), options))
          return false;
        if (++index == rows.selection.size()) index = 0;
      }
      report.regrow_offered = report.offered - report.network_offered - report.focus_offered;
    }
    if (probe_limit) {
      for (size_t i = 0; i < rows.selection.size() && report.offered < limit &&
                         report.connector_probes < probe_limit; ++i) {
        if (!g.work.take()) return false;
        const auto& s = rows.selection[j];
        if (s.weight.numerator && s.row < rows.primitives.size() &&
            is_projection(rows.primitives[s.row].kind) && !neighbors(rows.primitives[s.row])) return false;
        if (++j == rows.selection.size()) j = 0;
      }
      j = offset;
    }
    limit += options.reserve;
    for (size_t i = 0; i < rows.selection.size() && report.offered < limit; ++i) {
      if (!g.work.take()) return false;
      const auto& s = rows.selection[j];
      if (s.weight.numerator && s.row < rows.primitives.size() &&
          is_projection(rows.primitives[s.row].kind) && !anchor(s.row))
        return false;
      if (++j == rows.selection.size()) j = 0;
    }
    return true;
  }
};
} // namespace

namespace {
struct equiv_order {
  topology_bound_meter& work;
  const size_t* classes;
  const uint32_t* point;
  static bool compare(void* ptr, uint64_t i, uint64_t j, int& cmp) noexcept {
    auto& x = *static_cast<equiv_order*>(ptr);
    if (!x.work.take()) return false;
    const auto a = x.classes[i], b = x.classes[j];
    const auto p = x.point[i], q = x.point[j];
    cmp = a != b ? (a < b ? -1 : 1) : p != q ? (p < q ? -1 : 1) : (i < j ? -1 : int(i != j));
    return true;
  }
  static bool swap(void* ptr, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<equiv_order*>(ptr)->work.take();
  }
};
} // namespace

bool substitute_equivalent(topology_bound_input input, const wide_recipe& rows, const counter_points& points,
                           wide_job& job, memory_budget& memory, topology_bound_meter& work,
                           wide_recipe& out, error& err) noexcept {
  if (!points.full) return fail(err, errc::malformed, 0, "equivalent substitution needs POINTS2");
  if (!points.viable) return true;
  const auto n = input.sites;
  if (!input.columns || !n || n > SIZE_MAX / 2 || !input.leaves || input.leaves >= SIZE_MAX ||
      points.sites != n || points.stride < n || &out == &rows)
    return fail(err, errc::invalid_graph, n, "invalid substitution parameters");
  buffer<size_t> classes{memory, true}, first{memory, true}, used{memory, true};
  buffer<uint64_t> order{memory, true};
  if (!work.take(n) || !classes.resize(n, err) || !work.take(n) || !order.resize(n, err)) return false;
  {
    grow g{input, nullptr, work, out, err, buffer<pattern>{memory, true},
           buffer<size_t>{memory, true}, buffer<size_t>{memory, true},
           buffer<uint8_t>{memory, true}, buffer<cell>{memory, true}};
    if (!g.collect(true, classes.data())) return false;
    job.equiv_patterns = g.patterns.size();
  }
  // Constant columns have class zero. A repeated class takes as many
  // distinct representatives as the original support charged.
  const auto slots = job.equiv_patterns + 1;
  if (!work.take(slots) || !first.resize(slots, err) || !work.take(slots) || !used.resize(slots, err))
    return false;
  for (auto mask = points.viable; mask; mask &= mask - 1) {
    const auto* x = points.coordinates.data() + __builtin_ctzll(mask) * points.stride;
    equiv_order sorter{work, classes.data(), x};
    if (!work.take(n)) return false;
    for (size_t i = 0; i < n; ++i) order[i] = i;
    if (!ogi::controlled_fallible_sort_u64(order.data(), n, equiv_order::compare, &sorter,
                                          {&sorter, equiv_order::swap}) || !work.take(n)) return false;
    for (size_t i = n; i; --i) first[classes[order[i - 1]]] = i - 1;
    for (const auto& p : rows.primitives) {
      if (!work.take()) return false;
      if (!is_projection(p.kind)) continue;
      if (!p.count || p.count > max_width || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(err, errc::invalid_graph, p.first, "invalid substitution support");
      ++job.equiv_scans;
      uint64_t sites[max_width]{}, sum{};
      if (!work.take(p.count * 2)) return false;
      for (size_t j = 0; j < p.count; ++j) {
        const auto label = rows.labels[p.first + j];
        if (!label.block || label.block > n || label.tip != 1)
          return fail(err, errc::invalid_graph, j, "invalid substitution coordinate");
        const auto k = classes[label.block - 1];
        const auto at = first[k] + used[k]++;
        if (at >= n || classes[order[at]] != k)
          return fail(err, errc::invalid_graph, j, "missing disjoint representative");
        sum += x[order[at]];
        sites[j] = order[at] + 1;
      }
      for (size_t j = 0; j < p.count; ++j) used[classes[sites[j] - 1]] = 0;
      if (sum >= p.index) continue;
      if (!work.take(p.count * p.count) || !work.take(p.count)) return false;
      for (size_t j = 1; j < p.count; ++j) {
        const auto v = sites[j];
        size_t k = j;
        while (k && sites[k - 1] > v) {
          sites[k] = sites[k - 1];
          --k;
        }
        sites[k] = v;
      }
      if (!out.primitives.push({p.kind, p.index, out.labels.size(), p.count}, err)) return false;
      for (size_t j = 0; j < p.count; ++j)
        if (!out.labels.push({sites[j], 1}, err)) return false;
      if (++job.equiv_offered == job.equiv_limit) return true;
    }
  }
  return true;
}

bool exchange_growth(topology_bound_input input, const double* prices, size_t columns,
                     const wide_recipe& rows, uint64_t pass, uint64_t limit, memory_budget& memory,
                     topology_bound_meter& work, wide_recipe& out, growth_report& report,
                     error& err, size_t probe_limit, regrowth_options options) noexcept {
  report = {};
  if (!input.columns || !input.leaves || input.leaves >= SIZE_MAX || input.sites > SIZE_MAX / 2 || !prices ||
      columns < input.sites || !limit || limit > 65536 || options.reserve >= limit ||
      options.checks > 1000000 || options.network_checks > 1000000 || options.network_probes > 65536 ||
      options.focus_checks > 1000000 || options.focus_probes > 65536 ||
      !out.primitives.empty() || &out == &rows)
    return fail(err, errc::malformed, columns, "invalid all-terminal exchange parameters");
  grow g{input,
         prices,
         work,
         out,
         err,
         buffer<pattern>{memory, true},
         buffer<size_t>{memory, true},
         buffer<size_t>{memory, true},
         buffer<uint8_t>{memory, true},
         buffer<cell>{memory, true}};
  wide_recipe anchors{memory};
  if (options.weights && !exchange_view(input, rows, *options.weights, memory, work, anchors, report, err))
    return false;
  exchanges search{g,
                   options.weights ? anchors : rows,
                   report,
                   size_t(limit),
                   buffer<support_slot>{memory, true},
                   buffer<uint64_t>{memory, true},
                   buffer<size_t>{memory, true},
                   memory,
                   probe_limit};
  return search.run(pass, options);
}
} // namespace matsen::larch3::topology_receipt_detail
