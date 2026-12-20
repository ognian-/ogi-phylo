#include "topology_family_branch.hpp"

#include "topology_family_commands.hpp"
#include "topology_family_priority.hpp"

namespace matsen::family {
namespace {

using larch3::family_commands::write_mask;
using larch3::family_commands::write_uint;
constexpr size_t none = SIZE_MAX;

struct character {
  size_t site;
  unsigned colors, omitted;
};
struct message {
  uint64_t cost[4];
};
struct box {
  uint64_t residual{}, slack{}, lower{};
};

unsigned population(unsigned x) noexcept { return unsigned(__builtin_popcount(x)); }
unsigned state(unsigned x) noexcept { return unsigned(__builtin_ctz(x)); }
uint64_t smaller(uint64_t a, uint64_t b) noexcept { return a < b ? a : b; }

struct experiment {
  topology_bound_input input;
  uint64_t target, lower, upper;
  const dual_report& evidence;
  const buffer<uint64_t>& prices;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  ogi::io::byte_sink sink;
  error& err;
  const slack_rows* rows;
  const size_t n{size_t(input.leaves)}, words{evidence.words};
  symbolic_result group{memory};
  priority_result priority{};
  buffer<character> active{memory, true};
  buffer<uint8_t> states{memory, true};
  buffer<message> messages{memory, true};
  buffer<size_t> redirect{memory, true}, children{memory, true};
  buffer<uint64_t> masks{memory, true}, floors{memory, true};
  buffer<natural> ways{memory, true};
  buffer<char> digits{memory, true};
  const priority_probe* probes{};

  bool prepare(size_t requested) noexcept {
    const symbolic_masks required{evidence.masks.data(), evidence.clades.size()};
    if (!symbolic(n, &required, 1, {}, math, memory, work, group, err) ||
        !prioritize(group, requested, math, memory, work, priority, err))
      return false;
    size_t widest = 2;
    for (const auto& region : group.regions) {
      if (!work.take()) return false;
      if (region.count > widest) widest = region.count;
    }
    const auto resize = [&](auto& data, size_t count) noexcept {
      return work.take(count) && data.resize(count, err);
    };
    if (!resize(states, n) || !resize(floors, input.sites) ||
        !resize(messages, group.regions.size() + 8) || !resize(redirect, n + group.regions.size()) ||
        !resize(children, widest) || !resize(masks, words * priority.probes) ||
        !resize(ways, widest + 1) || !math.one(ways[2])) return false;
    for (size_t j = 3; j <= widest; ++j) {
      natural factor{};
      if (!math.literal(2 * j - 3, factor) || !math.mul(ways[j - 1], factor, ways[j])) return false;
    }
    // dual() already checked the concrete reference and sorted deviations.
    // If at most one state repeats, every tree attains distinct minus one.
    for (size_t i = 0; i < input.sites; ++i) {
      if (!work.take()) return false;
      const auto& col = input.columns[i];
      if (!col.size) continue;
      if (!work.take(col.size)) return false;
      unsigned colors = col.reference_mask, repeated = col.size == n ? 0 : col.reference_mask;
      for (size_t j = 0; j < col.size; ++j) {
        const auto mask = col.deviations[j].mask;
        repeated |= colors & mask;
        colors |= mask;
      }
      if (population(repeated) < 2) continue;
      if (active.size() == active.capacity() && !work.take(active.size())) return false;
      if (!active.push({i, colors, 0}, err)) return false;
    }
    return true;
  }

  uint64_t block(size_t id, size_t w) const noexcept {
    if (id < n) return id / 64 == w ? uint64_t{1} << (id % 64) : 0;
    return group.masks[(id - n) * words + w];
  }

  // The screened panel keeps pairs with half a unit of direct residual
  // price on YES (two shared states) or NO (an exact binary support).
  // This is a shortlist only. Every bound is recomputed below.
  bool screened{};
  bool screen(size_t requested, priority_result& shortlist) noexcept {
    struct tally { uint64_t yes, no; };
    struct histogram { size_t count[4]; };
    buffer<tally> sums{memory, true};
    buffer<histogram> colors{memory, true};
    buffer<uint8_t> admitted{memory, true};
    if (!work.take(priority.candidates) || !sums.resize(priority.candidates, err) ||
        !work.take(redirect.size()) || !colors.resize(redirect.size(), err) ||
        !work.take(priority.candidates) || !admitted.resize(priority.candidates, err)) return false;
    const auto cutoff = evidence.denominator / 2 + evidence.denominator % 2;
    for (const auto& c : active) {
      if (!work.take()) return false;
      const auto price = prices[c.site];
      if (!price) continue;
      const auto& col = input.columns[c.site];
      const auto ref = state(col.reference_mask);
      if (!work.take(n) || !work.take(col.size)) return false;
      for (size_t i = 0; i < n; ++i) states[i] = col.reference_mask;
      for (size_t i = 0; i < col.size; ++i) states[col.deviations[i].leaf] = col.deviations[i].mask;
      histogram total{};
      ++total.count[ref];  // UA lies outside all probe masks.
      for (size_t i = 0; i < n; ++i) {
        colors[i] = {};
        ++colors[i].count[state(states[i])];
        ++total.count[state(states[i])];
      }
      size_t cursor{};
      for (size_t r = 0; r < group.regions.size(); ++r) {
        const auto [begin, count] = group.regions[r];
        if (!work.take(count)) return false;
        auto& current = colors[n + r];
        current = {};
        for (size_t i = 0; i < count; ++i) {
          const auto& a = colors[group.children[begin + i]];
          for (unsigned k = 0; k < 4; ++k) current.count[k] += a.count[k];
          if (count < 3) continue;
          if (!work.take(count - i)) return false;
          for (size_t j = i + 1; j < count; ++j) {
            const auto idx = cursor++;
            if (admitted[idx]) continue;
            const auto& b = colors[group.children[begin + j]];
            unsigned shared{};
            bool exact = population(c.colors) == 2;
            for (unsigned k = 0; k < 4; ++k) {
              const auto inside = a.count[k] + b.count[k];
              shared += inside && inside < total.count[k];
              exact &= inside == (k == ref ? 0 : total.count[k]);
            }
            if (shared < 2 && !exact) continue;
            auto& credit = exact ? sums[idx].no : sums[idx].yes;
            if (price >= cutoff - credit) admitted[idx] = 1;
            else credit += price;
          }
        }
      }
    }
    return prioritize_screened(group, requested, admitted, math, memory, work, shortlist, err);
  }

  bool setup_probes() noexcept {
    for (auto& site : active) {
      if (!work.take()) return false;
      site.omitted = 0;
    }
    for (size_t i = 0; i < priority.probes; ++i) {
      const auto& p = probes[i];
      auto* mask = masks.data() + i * words;
      size_t size{};
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) {
        mask[w] = block(p.left, w) | block(p.right, w);
        size += unsigned(__builtin_popcountll(mask[w]));
      }
      // A NO answer forces excess >= 1 on every copy of a binary
      // character whose non-reference tips are exactly this union.
      for (auto& site : active) {
        if (!work.take()) return false;
        const auto& col = input.columns[site.site];
        if (population(site.colors) != 2 || col.size != size) continue;
        if (!work.take(size)) return false;
        size_t j = 0;
        for (; j < size; ++j) {
          const auto tip = col.deviations[j].leaf;
          if (!(mask[tip / 64] & (uint64_t{1} << (tip % 64)))) break;
        }
        if (j == size) site.omitted |= 1u << i;
      }
    }
    return true;
  }

  // First compute the number satisfying each subset of YES answers.
  // Distinct pairs sharing a block conflict. Every other selected pair
  // contracts two immediate children into one. Möbius inversion then
  // counts the disjoint YES/NO boxes, including any impossible patterns.
  bool sizes(natural* counts, unsigned limit) noexcept {
    unsigned conflicts[8]{};
    for (size_t i = 0; i < priority.probes; ++i) {
      const auto& p = probes[i];
      for (size_t j = 0; j < i; ++j) {
        const auto& q = probes[j];
        if (p.left == q.left || p.left == q.right || p.right == q.left || p.right == q.right)
          conflicts[i] |= 1u << j;
      }
    }
    for (unsigned s = 0; s < limit; ++s) {
      if (!work.take(1 + priority.probes)) return false;
      unsigned bits = s;
      while (bits && !(conflicts[state(bits)] & s)) bits &= bits - 1;
      if (bits) continue;
      if (!math.one(counts[s])) return false;
      for (size_t j = 0; j < group.regions.size(); ++j) {
        if (!work.take(1 + priority.probes)) return false;
        size_t b = group.regions[j].count;
        if (b == 2) continue;
        for (unsigned yes = s; yes; yes &= yes - 1)
          if (probes[state(yes)].region == j) --b;
        if (b < 2 || !math.mul(counts[s], ways[b], counts[s])) return false;
      }
    }
    for (unsigned bit = 1; bit < limit; bit <<= 1)
      for (unsigned s = 0; s < limit; ++s) {
        if (!work.take()) return false;
        if (!(s & bit) && counts[s | bit].count && !math.sub(counts[s], counts[s | bit], counts[s]))
          return false;
      }
    return true;
  }

  uint64_t incoming(size_t child, unsigned k) const noexcept {
    if (child < n) return states[child] != (1u << k);
    return messages[child - n].cost[k];
  }

  // A positive probe makes its two blocks siblings. Include the incoming
  // edge when passing their exact four-state costs to the parent region.
  void pair(size_t i) noexcept {
    const auto& p = probes[i];
    auto& out = messages[group.regions.size() + i];
    uint64_t best = n;
    for (unsigned k = 0; k < 4; ++k) {
      out.cost[k] = incoming(p.left, k) + incoming(p.right, k);
      best = smaller(best, out.cost[k]);
    }
    for (auto& cost : out.cost) cost = smaller(cost, best + 1);
  }

  // For any actual resolution, its connecting skeleton contains the
  // direct tips, the incoming state and every child attachment state.
  // A connected skeleton spanning palette P costs at least |P|-1.
  // Child stems are disjoint from that charge. Allowing a different
  // palette and resolution per site gives a lower bound. Unobserved
  // states can all map to the UA state without increasing the cost.
  bool excess(const character& site, unsigned yes, uint64_t& value) noexcept {
    const auto& col = input.columns[site.site];
    if (!work.take(n) || !work.take(col.size)) return false;
    for (auto& x : states) x = col.reference_mask;
    for (size_t i = 0; i < col.size; ++i) states[col.deviations[i].leaf] = col.deviations[i].mask;
    for (size_t i = 0; i < group.regions.size(); ++i) {
      const auto [begin, count] = group.regions[i];
      if (!work.take(count)) return false;
      size_t used = 0;
      unsigned must = i + 1 == group.regions.size() ? col.reference_mask : 0;
      for (size_t j = 0; j < count; ++j) {
        const auto v = group.children[begin + j];
        if (redirect[v] == none) continue;
        if (redirect[v]) {
          const auto probe = redirect[v] - 1;
          pair(probe);
          children[used++] = group.regions.size() + probe;
        } else if (v < n) {
          must |= states[v];
        } else {
          children[used++] = v - n;
        }
      }
      auto& node = messages[i];
      // The state of the incoming edge can also be the state throughout
      // the subtree, paying at most one unit per tip.
      for (auto& cost : node.cost) cost = n;
      for (unsigned p = site.colors; p; p = (p - 1) & site.colors) {
        if (!work.take()) return false;
        if ((must & p) != must) continue;
        uint64_t sum = population(p) - 1;
        if (used && !work.take(used * population(p))) return false;
        for (size_t j = 0; j < used; ++j) {
          const auto& child = messages[children[j]];
          uint64_t best = n;
          for (unsigned bits = p; bits; bits &= bits - 1) best = smaller(best, child.cost[state(bits)]);
          sum += best;
        }
        for (unsigned bits = p; bits; bits &= bits - 1) {
          auto& cost = node.cost[state(bits)];
          cost = smaller(cost, sum);
        }
      }
    }
    const auto bound = messages[group.regions.size() - 1].cost[state(col.reference_mask)];
    const auto base = population(site.colors) - 1;
    value = bound > base ? bound - base : 0;
    if ((site.omitted & ~yes) && !value) value = 1;
    return true;
  }

  bool certify(unsigned yes, box& result) noexcept {
    if (!work.take(redirect.size())) return false;
    for (auto& v : redirect) v = 0;
    for (unsigned bits = yes; bits; bits &= bits - 1) {
      const auto i = state(bits);
      redirect[probes[i].left] = i + 1;
      redirect[probes[i].right] = none;
    }
    for (const auto& c : active) {
      auto& floor = floors[c.site];
      uint64_t credit{};
      if (!excess(c, yes, floor)) return false;
      if (!checked_mul(floor, prices[c.site], credit) || !checked_add(result.residual, credit, result.residual))
        return fail(err, errc::overflow, c.site, "branch residual price overflows");
    }
    if (rows && rows->ready &&
        !slack_bound(*rows, floors.data(), floors.size(), work, result.slack, err)) return false;
    // The raw dual excludes any separate residue correction. Combine
    // disjoint credits there, round once and maximize with the receipt.
    const auto num = __uint128_t(evidence.numerator) + result.residual + result.slack;
    const auto bound = (num + evidence.denominator - 1) / evidence.denominator;
    if (bound > UINT64_MAX) return fail(err, errc::overflow, yes, "conditional branch floor overflows");
    result.lower = bound > lower ? uint64_t(bound) : lower;
    return true;
  }

  bool decimal(natural x) noexcept {
    digits.clear();
    return math.decimal(x, digits) && sink.write({digits.data(), digits.size()});
  }

  bool line(size_t mode, bool summary, unsigned answer, natural trees, const box& bound,
            natural closed, uint64_t spent) noexcept {
    const char* labels[]{"lexical", "marginal", "conditional"};
    if (!sink.write(summary ? "summary\t" : "box\t") || (screened && !sink.write("screened-")) || !sink.write(labels[mode]) ||
        !sink.write("\t") || !write_uint(sink, priority.probes) || !sink.write("\t"))
      return false;
    for (size_t j = 0; j < priority.probes; ++j)
      if (!work.take(words) || (j && !sink.write(",")) ||
          !write_mask(sink, masks.data() + j * words, words)) return false;
    return sink.write("\t") && write_uint(sink, answer) && sink.write("\t") && decimal(trees) &&
           sink.write("\t") && write_uint(sink, bound.lower) && sink.write("\t") &&
           write_uint(sink, target) && sink.write("\t") && decimal(closed) && sink.write("\t") &&
           write_uint(sink, bound.residual) && sink.write("\t") && write_uint(sink, bound.slack) &&
           sink.write("\t") && write_uint(sink, spent) && sink.write("\t") && write_uint(sink, priority.candidates) && sink.write("\n");
  }

  bool run(size_t mode) noexcept {
    const auto mark = math.checkpoint();
    probes = priority.runs[mode];
    const unsigned limit = 1u << priority.probes;
    natural counts[256]{}, total{}, closed{};
    if (!setup_probes() || !sizes(counts, limit)) return false;
    unsigned boxes{};
    uint64_t spent{};
    box weakest{0, 0, UINT64_MAX};
    for (unsigned s = 0; s < limit; ++s) {
      if (!counts[s].count) continue;
      ++boxes;
      box b{};
      const auto start = work.used;
      if (!certify(s, b)) return false;
      const auto cost = work.used - start;
      spent += cost;
      if (b.lower < weakest.lower) weakest = b;
      const auto removed = b.lower > target ? counts[s] : natural{};
      if (!math.add(total, counts[s], total) || !math.add(closed, removed, closed) ||
          !line(mode, false, s, counts[s], b, removed, cost)) return false;
    }
    int order{};
    if (!math.compare(total, group.total, order)) return false;
    if (order || !boxes || (priority.probes && boxes != probes[priority.probes - 1].patterns))
      return fail(err, errc::invalid_graph, mode, "branch boxes disagree with exact topology counts");
    if (weakest.lower > upper)
      return fail(err, errc::invalid_graph, mode, "all branches exceed the verified score");
    return line(mode, true, boxes, total, weakest, closed, spent) && math.rewind(mark);
  }
};

}  // namespace

bool branch(topology_bound_input input, uint64_t upper, uint64_t certificate_lower,
            const dual_report& evidence, const buffer<uint64_t>& prices, size_t probes,
            family_math& math, memory_budget& memory, topology_bound_meter& work,
            ogi::io::byte_sink sink, error& err, const slack_rows* rows) noexcept {
  if (input.leaves < 2 || input.leaves > SIZE_MAX / 8 || certificate_lower > upper ||
      !evidence.denominator || !sink || prices.size() != input.sites || (input.sites && !input.columns) ||
      evidence.words != (input.leaves + 63) / 64 || evidence.masks.size() % evidence.words ||
      evidence.masks.size() / evidence.words != evidence.clades.size())
    return fail(err, errc::invalid_graph, 0, "missing or incompatible branch premises");
  const auto target = certificate_lower < upper ? upper - 1 : upper;
  experiment trial{input, target, certificate_lower, upper, evidence, prices, math, memory, work, sink, err, rows};
  priority_result shortlist{};
  if (!trial.prepare(probes) || !trial.screen(probes, shortlist) ||
      !sink.write("record\tpolicy\tdepth\tprobes\tanswers_or_boxes\ttrees\tlower\ttarget\tclosed_trees"
                  "\tresidual_credit\trow_credit\tcertify_work\tcandidates\n")) return false;
  const auto limit = work.limit;
  const auto lease = (limit - work.used) / 6;
  for (size_t mode = 0; mode < 6; ++mode) {
    if (mode == 3) { trial.screened = true; trial.priority = shortlist; }
    work.limit = work.used + lease;
    const bool ok = trial.run(mode % 3);
    work.limit = limit;
    if (!ok) return false;
  }
  return work.take(0) && sink.flush();
}

}  // namespace matsen::family
