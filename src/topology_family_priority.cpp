#include "topology_family_priority.hpp"

namespace matsen::family {
namespace {

struct distribution {
  natural squares{};
  size_t patterns{};
};

struct experiment {
  const symbolic_result& group;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  priority_result& result;
  error& err;
  const buffer<uint8_t>* admitted{};
  buffer<size_t> first{memory, true};
  buffer<natural> ways{memory, true};
  buffer<distribution> current{memory, true};

  bool prepare() noexcept {
    const auto& member = group.members[0];
    if (group.families != 1 || !group.total.count || group.tips < 2 || group.tips > SIZE_MAX / 2 ||
        !member.regions || member.begin || member.regions != group.regions.size() ||
        member.regions >= group.tips)
      return fail(err, errc::invalid_graph, 0, "probe experiment requires one nonempty refinement hierarchy");
    const size_t n = group.tips + member.regions;
    if (!work.take(n) || !first.resize(n, err) || !work.take(member.regions) ||
        !current.resize(member.regions, err))
      return false;
    for (size_t i = 0; i < group.tips; ++i) first[i] = i;
    size_t largest = 2;
    for (size_t i = 0; i < member.regions; ++i) {
      const auto [begin, b] = group.regions[i];
      if (b < 2 || b > group.tips || begin > group.children.size() || b > group.children.size() - begin)
        return fail(err, errc::invalid_graph, i, "invalid refinement child range");
      if (!work.take(b)) return false;
      for (size_t j = 0; j < b; ++j) {
        const auto child = group.children[begin + j];
        if (child >= group.tips + i || (j && first[child] <= first[group.children[begin + j - 1]]))
          return fail(err, errc::invalid_graph, i, "expected ordered immediate refinement children");
      }
      first[group.tips + i] = first[group.children[begin]];
      if (b == 2) continue;
      if (b > largest) largest = b;
      const auto left = b % 2 ? b : b / 2, right = b % 2 ? (b - 1) / 2 : b - 1;
      if (left > (SIZE_MAX - result.candidates) / right)
        return fail(err, errc::overflow, i, "probe candidate count overflow");
      result.candidates += left * right;
    }

    if (admitted) {
      if (admitted->size() != result.candidates)
        return fail(err, errc::invalid_graph, admitted->size(), "incorrect pair shortlist extent");
      if (!work.take(admitted->size())) return false;
      result.candidates = 0;
      for (auto keep : *admitted) result.candidates += keep != 0;
    }

    // F(b) = (2b-3)!! is the number of resolutions on b immediate blocks.
    if (!work.take(largest + 1) || !ways.resize(largest + 1, err) || !math.one(ways[2])) return false;
    for (size_t b = 3; b <= largest; ++b) {
      natural factor{};
      if (!math.literal(2 * b - 3, factor) || !math.mul(ways[b - 1], factor, ways[b])) return false;
    }
    return math.mul(group.total, group.total, result.denominator);
  }

  static bool overlap(const priority_probe& a, const priority_probe& b) noexcept {
    return a.left == b.left || a.left == b.right || a.right == b.left || a.right == b.right;
  }

  // Local outcomes suffice. In distinct regions, choices of resolutions are
  // independent even if one of the regions is nested in another.
  bool local(const priority_probe* prefix, size_t depth, const priority_probe& trial,
             distribution& answer) noexcept {
    const size_t b = group.regions[trial.region].count;
    const priority_probe* probes[8]{};
    unsigned count{};
    for (size_t i = 0; i < depth; ++i)
      if (prefix[i].region == trial.region) probes[count++] = prefix + i;
    probes[count++] = &trial;
    unsigned conflicts[8]{};
    for (unsigned i = 0; i < count; ++i)
      for (unsigned j = 0; j < i; ++j)
        if (overlap(*probes[i], *probes[j])) conflicts[i] |= 1u << j;

    // A selected pair contracts two blocks to one. Distinct pairs sharing
    // an endpoint cannot both be clades. Invert the positive intersections
    // to obtain the size of each exact yes/no answer pattern.
    const unsigned limit = 1u << count;
    if (!work.take(limit)) return false;
    natural bins[256]{};
    for (unsigned s = 0; s < limit; ++s) {
      unsigned bits = s;
      while (bits && !(conflicts[__builtin_ctz(bits)] & s)) {
        if (!work.take()) return false;
        bits &= bits - 1;
      }
      if (!bits) bins[s] = ways[b - size_t(__builtin_popcount(s))];
    }
    for (unsigned bit = 1; bit < limit; bit <<= 1)
      for (unsigned s = 0; s < limit; ++s) {
        if (!work.take()) return false;
        if (!(s & bit) && bins[s | bit].count && !math.sub(bins[s], bins[s | bit], bins[s])) return false;
      }
    answer = {};
    for (unsigned s = 0; s < limit; ++s) {
      if (!work.take()) return false;
      if (!bins[s].count) continue;
      natural square{};
      if (!math.mul(bins[s], bins[s], square) || !math.add(answer.squares, square, answer.squares))
        return false;
      ++answer.patterns;
    }
    return true;
  }

  bool lexical(const priority_probe& a, const priority_probe& b) const noexcept {
    return first[a.left] != first[b.left] ? first[a.left] < first[b.left] : first[a.right] < first[b.right];
  }

  bool select(size_t mode, const priority_probe* prefix, size_t depth, priority_probe& best) noexcept {
    const auto mark = math.checkpoint();
    bool found{};
    distribution best_local{};
    size_t cursor{};
    for (size_t region = 0; region < group.regions.size(); ++region) {
      if (!work.take()) return false;
      const auto [begin, b] = group.regions[region];
      if (b == 2) continue;
      // In one region two trials clashing with the same earlier probes
      // have identical histograms. Keep the lexical first for each case.
      bool seen[128]{};
      for (size_t i = 0; i < b; ++i) {
        for (size_t j = i + 1; j < b; ++j) {
          if (!work.take(1 + depth)) return false;
          if (admitted && !(*admitted)[cursor++]) continue;
          const priority_probe trial{region, group.children[begin + i], group.children[begin + j]};
          bool selected{};
          unsigned clashes{};
          for (size_t k = 0; k < depth; ++k) {
            if (prefix[k].region != region) continue;
            if (prefix[k].left == trial.left && prefix[k].right == trial.right) selected = true;
            if (overlap(prefix[k], trial)) clashes |= 1u << k;
          }
          if (selected || seen[clashes]) continue;
          seen[clashes] = true;
          int order{};
          distribution candidate{};
          if (mode == 2) {
            if (!local(prefix, depth, trial, candidate)) return false;
            if (found && best.region == region) {
              if (!math.compare(candidate.squares, best_local.squares, order)) return false;
            } else if (found) {
              // Compare the ratios of new to old local sums of squares.
              // All other factors cancel against the common current score.
              natural left{}, right{};
              if (!math.mul(candidate.squares, current[best.region].squares, left) ||
                  !math.mul(best_local.squares, current[region].squares, right) ||
                  !math.compare(left, right, order))
                return false;
            }
          } else if (mode == 1 && found) {
            // A particular pair has marginal support 1/(2b-3).
            const auto prior = group.regions[best.region].count;
            order = b < prior ? -1 : int(b != prior);
          }
          if (!found || order < 0 || (!order && lexical(trial, best))) {
            best = trial;
            best_local = candidate;
            found = true;
          }
        }
      }
    }
    if (!found) return fail(err, errc::invalid_graph, depth, "missing refinement probe");
    return math.rewind(mark);
  }

  bool run(size_t mode) noexcept {
    for (size_t i = 0; i < group.regions.size(); ++i) {
      const auto resolution = ways[group.regions[i].count];
      if (!math.mul(resolution, resolution, current[i].squares)) return false;
      current[i].patterns = 1;
    }
    auto* prefix = result.runs[mode];
    for (size_t depth = 0; depth < result.probes; ++depth) {
      auto& probe = prefix[depth];
      if (!select(mode, prefix, depth, probe) || !local(prefix, depth, probe, current[probe.region]) ||
          !math.one(probe.numerator))
        return false;
      probe.patterns = 1;
      for (const auto& region : current) {
        if (!math.mul(probe.numerator, region.squares, probe.numerator)) return false;
        probe.patterns *= region.patterns;
      }
    }
    return true;
  }
};

bool rank_probes(const symbolic_result& group, size_t requested, family_math& math, memory_budget& memory,
                 topology_bound_meter& work, priority_result& out, error& err,
                 const buffer<uint8_t>* admitted) noexcept {
  if (!requested || requested > 8)
    return fail(err, errc::unsupported, requested, "probe count must be between 1 and 8");
  priority_result result{};
  experiment trial{group, math, memory, work, result, err, admitted};
  if (!trial.prepare()) return false;
  result.probes = requested < result.candidates ? requested : result.candidates;
  if (result.probes)
    for (size_t i = 0; i < 3; ++i)
      if (!trial.run(i)) return false;
  out = result;
  return true;
}

}  // namespace

bool prioritize(const symbolic_result& group, size_t requested, family_math& math, memory_budget& memory,
                topology_bound_meter& work, priority_result& out, error& err) noexcept {
  return rank_probes(group, requested, math, memory, work, out, err, nullptr);
}

bool prioritize_screened(const symbolic_result& group, size_t requested, const buffer<uint8_t>& admitted,
                         family_math& math, memory_budget& memory, topology_bound_meter& work,
                         priority_result& out, error& err) noexcept {
  return rank_probes(group, requested, math, memory, work, out, err, &admitted);
}

}  // namespace matsen::family
