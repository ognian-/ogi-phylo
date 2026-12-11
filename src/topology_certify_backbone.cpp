#include "topology_certify_conflict.hpp"
#include "topology_certify_reprice.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::topology_certify_detail {
namespace {

constexpr uint64_t no_group = __UINT64_MAX__;

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

struct required_clade {
  size_t group{};
  size_t taxa{};
  const uint64_t* named_side{};
};

const uint64_t* clade_side(const conflict_basis& basis, size_t group) noexcept {
  const auto* states = basis.groups[group].states;
  const auto ua = uint64_t{1} << (basis.leaves % 64);
  return states[basis.leaves / 64] & ua ? states + basis.state_words : states;
}

const uint64_t* clade_side(const conflict_basis& basis, const required_clade& clade) noexcept {
  return clade.named_side ? clade.named_side : clade_side(basis, clade.group);
}

bool clade_size(const conflict_basis& basis, size_t group, size_t& count,
                topology_bound_meter& work) noexcept {
  if (!work.take(basis.state_words)) return false;
  count = 0;
  const auto* side = clade_side(basis, group);
  for (size_t w = 0; w < basis.state_words; ++w)
    count += size_t(__builtin_popcountll(side[w]));
  return true;
}

// Every side excludes the common fixed UA. Two such clades are compatible
// exactly when they are nested or disjoint.
bool clades_compatible(const conflict_basis& basis, size_t left, size_t right,
                       bool& compatible, topology_bound_meter& work) noexcept {
  const auto* a = clade_side(basis, left);
  const auto* b = clade_side(basis, right);
  bool common = false, left_only = false, right_only = false;
  for (size_t w = 0; w < basis.state_words; ++w) {
    if (!work.take()) return false;
    common |= (a[w] & b[w]) != 0;
    left_only |= (a[w] & ~b[w]) != 0;
    right_only |= (b[w] & ~a[w]) != 0;
    if (common && left_only && right_only) {
      compatible = false;
      return true;
    }
  }
  compatible = true;
  return true;
}

bool is_subset(const uint64_t* subset, const uint64_t* superset, size_t words,
               bool& contains, topology_bound_meter& work) noexcept {
  for (size_t w = 0; w < words; ++w) {
    if (!work.take()) return false;
    if (subset[w] & ~superset[w]) {
      contains = false;
      return true;
    }
  }
  contains = true;
  return true;
}

struct scaffold_node {
  size_t child = __SIZE_MAX__;
  size_t sibling = __SIZE_MAX__;
};

struct palette_costs { uint64_t at[4]{}; };

struct clade_order {
  const required_clade* clades{};
  topology_bound_meter* work{};
};

bool compare_clades(void* context, uint64_t a, uint64_t b, int& cmp) noexcept {
  const auto& order = *static_cast<const clade_order*>(context);
  if (!order.work->take()) return false;
  const auto& x = order.clades[a];
  const auto& y = order.clades[b];
  if (x.taxa != y.taxa) cmp = x.taxa < y.taxa ? -1 : 1;
  else cmp = x.group < y.group ? -1 : int(x.group != y.group);
  return true;
}

class backbone_scaffold {
  const conflict_basis& basis_;
  memory_budget& memory_;
  buffer<scaffold_node> nodes_;
  buffer<uint64_t> direct_tips_;
  buffer<palette_costs> costs_;

 public:
  backbone_scaffold(const conflict_basis& basis, memory_budget& memory) noexcept
      : basis_{basis}, memory_{memory}, nodes_{memory, true}, direct_tips_{memory, true},
        costs_{memory, true} {}

  bool build(const buffer<required_clade>& clades, topology_bound_meter& work,
             error& problem) noexcept {
    if (clades.empty()) return true;
    const auto words = basis_.state_words;
    const auto count = clades.size();
    uint64_t cells{};
    if (count == __SIZE_MAX__ || !checked_mul(count + 1, words, cells) || cells > __SIZE_MAX__)
      return fail(problem, errc::overflow, count, "topology scaffold size overflow");
    buffer<uint64_t> order{memory_, true};
    if (!work.take(cells) || !work.take(count + 1) || !nodes_.resize(count + 1, problem) ||
        !direct_tips_.resize(size_t(cells), problem) || !costs_.resize(count + 1, problem) ||
        !order.resize(count, problem)) return false;
    for (size_t i = 0; i < count; ++i) order[i] = i;
    clade_order context{clades.data(), &work};
    if (!ogi::controlled_fallible_sort_u64(order.data(), count, compare_clades, &context,
                                         {&work, charge_swap}))
      return false;

    for (size_t i = 0; i < count; ++i) {
      if (!work.take(words)) return false;
      const auto* side = clade_side(basis_, clades[order[i]]);
      for (size_t w = 0; w < words; ++w) direct_tips_[i * words + w] = side[w];
    }
    if (!work.take(words)) return false;
    auto* all = direct_tips_.data() + count * words;
    for (size_t w = 0; w < words; ++w) all[w] = __UINT64_MAX__;
    const size_t last_bits = basis_.leaves % 64 + 1;
    if (last_bits < 64) all[words - 1] = (uint64_t{1} << last_bits) - 1;

    for (size_t i = 0; i < count; ++i) {
      const auto* side = clade_side(basis_, clades[order[i]]);
      size_t parent = i + 1;
      for (; parent < count; ++parent) {
        const auto* up = clade_side(basis_, clades[order[parent]]);
        bool contains{};
        if (!is_subset(side, up, words, contains, work)) return false;
        if (contains) break;
      }
      nodes_[i].sibling = nodes_[parent].child;
      nodes_[parent].child = i;
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) direct_tips_[parent * words + w] &= ~side[w];
    }
    return true;
  }

  bool floor(size_t group, uint64_t& bound, topology_bound_meter& work,
             error& problem) noexcept {
    if (!work.take()) return false;
    const auto& partition = basis_.groups[group];
    if (nodes_.empty()) {
      bound = partition.count - 1;
      return true;
    }
    const auto words = basis_.state_words;
    const unsigned colors = partition.count;
    const unsigned palette_limit = 1u << colors;
    for (size_t node = 0; node < nodes_.size(); ++node) {
      unsigned required = 0;
      for (unsigned state = 0; state < colors; ++state) {
        const auto* tips = direct_tips_.data() + node * words;
        const auto* observed = partition.states + state * words;
        for (size_t w = 0; w < words; ++w) {
          if (!work.take()) return false;
          if (tips[w] & observed[w]) {
            required |= 1u << state;
            break;
          }
        }
        costs_[node].at[state] = __UINT64_MAX__;
      }
      // Among the refinements of a connector, any actual set of states
      // contains its direct tip states and pays at least |palette| - 1.
      // Child connectors may each select their best entry state in that set.
      for (unsigned palette = 1; palette < palette_limit; ++palette) {
        if (!work.take()) return false;
        if ((palette & required) != required) continue;
        uint64_t score = unsigned(__builtin_popcount(palette)) - 1;
        for (size_t child = nodes_[node].child; child != __SIZE_MAX__; child = nodes_[child].sibling) {
          if (!work.take(colors)) return false;
          uint64_t best = __UINT64_MAX__;
          for (unsigned state = 0; state < colors; ++state)
            if ((palette & (1u << state)) && costs_[child].at[state] < best)
              best = costs_[child].at[state];
          if (best == __UINT64_MAX__ || !checked_add(score, best, score))
            return fail(problem, errc::overflow, partition.site, "topology scaffold score overflow");
        }
        for (unsigned state = 0; state < colors; ++state)
          if ((palette & (1u << state)) && score < costs_[node].at[state])
            costs_[node].at[state] = score;
      }
    }
    bound = costs_[nodes_.size() - 1].at[0];
    for (unsigned state = 1; state < colors; ++state) {
      const auto candidate = costs_[nodes_.size() - 1].at[state];
      if (candidate < bound) bound = candidate;
    }
    return true;
  }
};

bool valid_split_requests(topology_bound_input input, const uint8_t* included,
                          const topology_certify_proposals& proposals,
                          topology_bound_meter& work, error& problem) noexcept {
  if ((proposals.split_count && !proposals.splits) ||
      (proposals.block_count && !proposals.blocks) ||
      (!proposals.supplied && (proposals.split_count || proposals.block_count)))
    return fail(problem, errc::invalid_graph, 0, "invalid topology proof proposals");
  uint64_t round = 0;
  for (size_t i = 0; i < proposals.split_count; ++i) {
    if (!work.take()) return false;
    const auto& split = proposals.splits[i];
    if (!split.site || split.site > input.sites || (included && !included[split.site - 1]) ||
        !split.round || split.round < round || split.round - round > 1)
      return fail(problem, errc::invalid_graph, split.site,
                  "topology split proposals need included original coordinates and contiguous rounds");
    round = split.round;
  }
  return true;
}

bool stage_stopped(const topology_bound_meter& work, const error& problem) noexcept {
  return problem.code == errc::resource_limit ||
         (problem.code == errc::none && work.stop != topology_bound_stop::none);
}

class backbone_proof {
  const conflict_basis& basis_;
  const buffer<uint64_t>& residual_;
  const bool targeted_;
  const uint64_t limit_;
  memory_budget& memory_;
  topology_bound_meter& work_;
  topology_mixed_certificate& certificate_;
  topology_mixed_report& report_;
  error& problem_;
  buffer<required_clade> required_;
  buffer<uint64_t> floors_, weights_;
  uint64_t before_cover_{};

  bool already_required(size_t group, bool& found) noexcept {
    for (const auto& clade : required_) {
      if (!work_.take()) return false;
      if (clade.group == group) {
        found = true;
        return true;
      }
    }
    found = false;
    return true;
  }

  bool compatible_with_scaffold(size_t group, bool& compatible) noexcept {
    compatible = true;
    for (const auto& previous : required_) {
      if (!clades_compatible(basis_, group, previous.group, compatible, work_)) return false;
      if (!compatible) break;
    }
    return true;
  }

  bool round_floors(uint64_t& residual_floor, uint64_t& block_floor) noexcept {
    const auto groups = basis_.groups.size();
    backbone_scaffold scaffold{basis_, memory_};
    if (!scaffold.build(required_, work_, problem_) || !work_.take(groups) ||
        !floors_.resize(groups, problem_) || !weights_.resize(groups, problem_)) return false;
    for (size_t group = 0; group < groups; ++group) {
      const auto base = uint64_t(basis_.groups[group].count - 1);
      uint64_t site_floor{}, scaled{};
      if (!scaffold.floor(group, site_floor, work_, problem_)) return false;
      if (site_floor < base) site_floor = base;
      if (!checked_mul(site_floor, residual_[group], scaled) ||
          !checked_add(residual_floor, scaled, residual_floor))
        return fail(problem_, errc::overflow, basis_.groups[group].site,
                    "topology residual scaffold total overflow");
      floors_[group] = site_floor;
      weights_[group] = site_floor == base ? residual_[group] : 0;
    }
    for (const auto& block : certificate_.blocks) {
      uint64_t sum = 0;
      for (size_t i = 0; i < block.block.count; ++i) {
        if (!work_.take()) return false;
        const auto group = basis_.site_group[block.block.sites[i] - 1];
        if (group != no_group && !checked_add(sum, floors_[group], sum))
          return fail(problem_, errc::overflow, block.block.sites[i], "topology block floor overflow");
      }
      if (!checked_add(block_floor, sum > block.floor ? sum : block.floor, block_floor))
        return fail(problem_, errc::overflow, 0, "topology block total overflow");
    }
    return true;
  }

  bool seal_round(uint64_t round, uint64_t residual, uint64_t blocks, const cover_result& cover) noexcept {
    uint64_t conditional{};
    if (!checked_add(before_cover_, cover.lower, conditional))
      return fail(problem_, errc::overflow, 0, "topology conditional floor overflow");
    if (!certificate_.rounds.push({round, required_.size(), residual, blocks, cover.lower, conditional},
                                 problem_)) return false;
    report_.residual_floor = residual;
    report_.block_floor = blocks;
    report_.cover_floor = cover.lower;
    report_.cover_complete = cover.complete;
    report_.conditional_lower = conditional;
    report_.cover_branches += cover.branches;
    if (round == 0) report_.initial_lower = conditional;
    // Implications from exclusions at T cover trees whose score is <= T.
    // The remaining universe is covered at T+1, regardless of its splits.
    const uint64_t global = !required_.empty() && targeted_ && conditional > limit_
      ? limit_ + 1 : conditional;
    if (!report_.available || global > report_.lower) report_.lower = global;
    report_.available = true;
    report_.target_excluded = targeted_ && conditional > limit_;
    return true;
  }

  bool price_cover(uint64_t base, bool replay, cover_result& cover) noexcept {
    // The base alone can close this cutoff, without completing the cover.
    if (targeted_ && base > limit_) return true;
    const uint64_t sufficient = targeted_ && !replay ? limit_ + 1 - base : 0;
    return weighted_cover(basis_, weights_.data(), memory_, work_, cover, problem_, sufficient);
  }

  bool evaluate_round(uint64_t round, bool replay) noexcept {
    uint64_t residual_floor{}, block_floor{};
    if (!work_.take() || !certificate_.rounds.reserve(certificate_.rounds.size() + 1, problem_) ||
        !round_floors(residual_floor, block_floor)) return false;
    if (!checked_add(residual_floor, block_floor, before_cover_))
      return fail(problem_, errc::overflow, 0, "topology scaffold base overflow");
    cover_result cover{};
    const bool finished = price_cover(before_cover_, replay, cover);
    if (!finished && !stage_stopped(work_, problem_)) return false;
    if (!seal_round(round, residual_floor, block_floor, cover)) return false;
    return finished;
  }

  bool try_split(uint64_t site, uint64_t round, bool replay, bool& added,
                 topology_split_case* best_case = nullptr) noexcept {
    added = false;
    const auto group = basis_.site_group[site - 1];
    size_t count = 0;
    bool duplicate = false;
    if (group != no_group && basis_.groups[group].count == 2 && weights_[group]) {
      if (!clade_size(basis_, group, count, work_) || !already_required(group, duplicate)) return false;
    }
    if (duplicate || count < 2 || count >= basis_.leaves) {
      return !replay || fail(problem_, errc::invalid_graph, site,
                            "topology split is trivial, repeated, or has no unpaid binary group");
    }
    if (!work_.take() || !certificate_.splits.reserve(certificate_.splits.size() + 1, problem_) ||
        !required_.reserve(required_.size() + 1, problem_)) return false;
    ++report_.force_tests;
    const auto weight = weights_[group];
    uint64_t omission{};
    if (!checked_add(before_cover_, weight, omission))
      return fail(problem_, errc::overflow, site, "topology split debit overflow");
    if (omission <= limit_ || replay) {
      cover_result residual{};
      weights_[group] = 0;
      const uint64_t sufficient = replay ? 0 : limit_ + 1 - omission;
      const bool finished = weighted_cover(basis_, weights_.data(), memory_, work_, residual,
                                           problem_, sufficient);
      weights_[group] = weight;
      report_.cover_branches += residual.branches;
      if (!finished) return false;
      if (!checked_add(omission, residual.lower, omission))
        return fail(problem_, errc::overflow, site, "topology omission floor overflow");
    }
    if (omission <= limit_) {
      if (best_case && omission > best_case->omission_floor)
        *best_case = {site, required_.size(), limit_, omission, 0, 0};
      return !replay || fail(problem_, errc::invalid_graph, site,
                            "claimed split is not forced by its certified omission floor");
    }
    bool compatible{};
    if (!compatible_with_scaffold(group, compatible)) return false;
    if (!certificate_.splits.push({site, round, weight, omission, limit_}, problem_) ||
        !required_.push({size_t(group), count}, problem_)) return false;
    added = true;
    if (!compatible) {
      report_.target_excluded = true;
      report_.conditional_lower = limit_ + 1;
      if (report_.lower < limit_ + 1) report_.lower = limit_ + 1;
    }
    return true;
  }

  bool expand_split_case(topology_split_case trial) noexcept {
    const auto group = basis_.site_group[trial.site - 1];
    bool compatible{};
    if (!work_.take() || !certificate_.cases.reserve(certificate_.cases.size() + 1, problem_) ||
        !compatible_with_scaffold(group, compatible)) return false;
    if (!compatible) {
      trial.presence_floor = limit_ + 1;
    } else {
      size_t count{};
      if (!clade_size(basis_, group, count, work_) ||
          !required_.push({size_t(group), count}, problem_)) return false;
      uint64_t residual{}, blocks{}, base{};
      cover_result cover{};
      const auto score_case = [&]() noexcept {
        if (!round_floors(residual, blocks)) return false;
        if (!checked_add(residual, blocks, base))
          return fail(problem_, errc::overflow, trial.site, "topology split case base overflow");
        return price_cover(base, false, cover);
      };
      const bool complete = score_case();
      required_.pop();
      report_.cover_branches += cover.branches;
      if (!complete) return false;
      if (!checked_add(base, cover.lower, trial.presence_floor))
        return fail(problem_, errc::overflow, trial.site, "topology split case floor overflow");
    }
    // At the target, presence and omission exhaust the parent case. A cap
    // earlier in the expansion committed neither side and leaves its floor.
    trial.lower = trial.presence_floor < trial.omission_floor ? trial.presence_floor : trial.omission_floor;
    if (!certificate_.cases.push(trial, problem_)) return false;
    if (trial.lower > report_.lower) report_.lower = trial.lower;
    return true;
  }

  bool replay_rounds(const topology_certify_proposals& proposals) noexcept {
    size_t at = 0;
    while (at < proposals.split_count) {
      const auto round = proposals.splits[at].round;
      // Do not change any paid weights while checking a round. Every split
      // in it needs an omission proof using just the preceding assumptions.
      while (at < proposals.split_count && proposals.splits[at].round == round) {
        bool installed{};
        if (!try_split(proposals.splits[at++].site, round, true, installed)) return false;
        if (report_.target_excluded) return true;
      }
      if (!evaluate_round(round, true)) return false;
      if (report_.target_excluded) return true;
    }
    return true;
  }

  bool discover_rounds() noexcept {
    buffer<uint64_t> candidates{memory_, true};
    const auto group_count = basis_.groups.size();
    for (uint64_t round = 1; round <= group_count; ++round) {
      candidates.clear();
      for (size_t group = 0; group < group_count; ++group) {
        if (!work_.take()) return false;
        if (weights_[group] && basis_.groups[group].count == 2 &&
            !candidates.push(group, problem_)) return false;
      }
      struct weight_order {
        const conflict_basis& basis;
        const buffer<uint64_t>& weights;
        topology_bound_meter& work;
      } order{basis_, weights_, work_};
      const auto by_weight = [](void* opaque, uint64_t a, uint64_t b, int& cmp) noexcept {
        const auto& ctx = *static_cast<const weight_order*>(opaque);
        if (!ctx.work.take()) return false;
        if (ctx.weights[a] != ctx.weights[b]) cmp = ctx.weights[a] > ctx.weights[b] ? -1 : 1;
        else {
          const auto x = ctx.basis.groups[a].site, y = ctx.basis.groups[b].site;
          cmp = x < y ? -1 : int(x != y);
        }
        return true;
      };
      if (!ogi::controlled_fallible_sort_u64(candidates.data(), candidates.size(), by_weight,
                                            &order, {&work_, charge_swap})) return false;
      bool changed = false;
      topology_split_case best_case{};
      best_case.omission_floor = report_.conditional_lower;
      for (const auto group : candidates) {
        bool added = false;
        if (!try_split(basis_.groups[group].site, round, false, added, &best_case)) return false;
        if (report_.target_excluded) return true;
        changed |= added;
      }
      if (!changed) return !best_case.site || expand_split_case(best_case);
      if (!evaluate_round(round, false)) return false;
      if (report_.target_excluded) return true;
    }
    return true;
  }

 public:
  backbone_proof(const conflict_basis& basis, const buffer<uint64_t>& residual,
                 bool targeted, uint64_t limit, memory_budget& memory, topology_bound_meter& work,
                 topology_mixed_certificate& certificate, topology_mixed_report& report, error& problem) noexcept
      : basis_{basis}, residual_{residual}, targeted_{targeted}, limit_{limit}, memory_{memory}, work_{work},
        certificate_{certificate}, report_{report}, problem_{problem}, required_{memory, true},
        floors_{memory, true}, weights_{memory, true} {}

  bool run(const topology_certify_proposals& proposals) noexcept {
    if (!evaluate_round(0, proposals.supplied)) return false;
    if (!targeted_ || report_.target_excluded) return true;
    return proposals.supplied ? replay_rounds(proposals) : discover_rounds();
  }
};

} // namespace

bool price_topology_cutoff_palettes(const conflict_basis& basis, const topology_reprice_scope& scope,
                                    buffer<uint64_t>& prices, memory_budget& memory,
                                    topology_bound_meter& work, error& err) noexcept {
  if (!scope.required_count) return true;
  const auto words = basis.state_words;
  if (!words || !scope.required || scope.required_count > SIZE_MAX / words ||
      prices.size() != basis.groups.size())
    return fail(err, errc::invalid_graph, scope.required_count, "invalid named cutoff palette shape");
  buffer<required_clade> clades{memory, true};
  if (!work.take(scope.required_count) || !clades.reserve(scope.required_count, err)) return false;
  for (size_t i = 0; i < scope.required_count; ++i) {
    const auto* named = scope.required + i * words;
    if (!work.take(words)) return false;
    size_t count{};
    for (size_t w = 0; w < words; ++w) count += unsigned(__builtin_popcountll(named[w]));
    if (!clades.push({i, count, named}, err)) return false;
  }
  backbone_scaffold scaffold{basis, memory};
  if (!scaffold.build(clades, work, err)) return false;
  for (size_t i = 0; i < basis.groups.size(); ++i) {
    uint64_t lower{};
    if (!scaffold.floor(i, lower, work, err)) return false;
    if (lower > prices[i]) prices[i] = lower;
  }
  return true;
}

} // namespace matsen::topology_certify_detail

namespace matsen {

bool prove_topology_mixed(topology_bound_input input, const uint8_t* included,
                         const topology_certify_proposals& proposals, bool target_available,
                         uint64_t target, memory_budget& memory, topology_bound_meter& work,
                         topology_mixed_certificate& certificate, topology_mixed_report& report,
                         error& problem) noexcept {
  using namespace topology_certify_detail;
  report = {};
  problem = {};
  certificate.blocks.clear();
  certificate.splits.clear();
  certificate.rounds.clear();
  certificate.cases.clear();
  if (target_available && target == __UINT64_MAX__)
    return fail(problem, errc::invalid_graph, target, "topology proof target cannot be incremented");
  if (!valid_split_requests(input, included, proposals, work, problem)) return false;
  conflict_basis basis{memory};
  const bool built = build_conflicts(input, included, basis, memory, work, problem);
  report.partitions = basis.groups.size();
  report.conflicts = basis.conflict_edges;
  report.conflicts_complete = basis.graph_complete;
  if (!built) return false;
  buffer<uint64_t> remaining{memory, true};
  if (!certify_blocks(basis, proposals, memory, work, certificate.blocks, remaining, problem)) {
    certificate.blocks.clear();
    return false;
  }
  backbone_proof proof{basis, remaining, target_available, target, memory, work, certificate, report, problem};
  const bool finished = proof.run(proposals);
  report.completed = finished && work.stop == topology_bound_stop::none && problem.code == errc::none;
  if (!report.available) certificate.blocks.clear();
  return finished;
}

} // namespace matsen
