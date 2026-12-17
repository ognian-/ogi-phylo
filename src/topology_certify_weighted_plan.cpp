#include "topology_certify_weighted_plan.hpp"

#include "topology_certify_attachment.hpp"
#include "topology_certify_network.hpp"
#include "topology_certify_structure.hpp"
#include "topology_certify_surplus.hpp"
#include <ogi/fallible_sort_u64.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen {
namespace {

bool blank(char c) noexcept { return c == ' ' || c == '\t' || c == '\r'; }

ogi::string_view word(ogi::string_view& line) noexcept {
  size_t first{};
  while (first < line.size() && blank(line[first])) ++first;
  auto last = first;
  while (last < line.size() && !blank(line[last]) && line[last] != '#') ++last;
  const auto token = line.substr(first, last - first);
  line = last < line.size() && line[last] == '#' ? ogi::string_view{} : line.substr(last);
  return token;
}

bool ordered_members(ogi::string_view& line, size_t columns, uint64_t count,
                     topology_projected_block& out, bool blocks) noexcept {
  if (!count || count > topology_projected_block::capacity) return false;
  out.count = uint8_t(count);
  for (size_t i = 0; i < count; ++i) {
    auto& site = out.sites[i];
    if (!ogi::parse_decimal_u64(word(line), site) ||
        (blocks ? site >= columns : !site || site > columns) ||
        (i && site <= out.sites[i - 1])) return false;
  }
  return true;
}

bool signed_coefficient(ogi::string_view value, int64_t& out) noexcept {
  const bool negative = !value.empty() && value[0] == '-';
  uint64_t magnitude{};
  if (!ogi::parse_decimal_u64(negative ? value.substr(1) : value, magnitude) || !magnitude ||
      magnitude > uint64_t(INT64_MAX) + uint64_t(negative)) return false;
  out = magnitude > uint64_t(INT64_MAX) ? INT64_MIN : negative ? -int64_t(magnitude) : int64_t(magnitude);
  return true;
}

bool close_to_goal(topology_bound_input input, const topology_projected_block& sites, uint64_t goal,
                   memory_budget& memory, topology_bound_meter& work, uint64_t& result,
                   error& err) noexcept {
  topology_counted_block computed{memory};
  if (!count_topology_block(input, sites.sites, sites.count, memory, work, computed, err)) return false;
  result = computed.lower;
  if (result >= goal) return true;
  uint64_t metric{};
  if (!topology_structure_detail::metric_floor(computed, sites.count, memory, work, metric, err)) return false;
  if (metric > result) result = metric;
  while (result < goal) {
    topology_network_decision decision{};
    topology_network_limits limits{};
    limits.unseen = topology_network_arity;
    limits.vertices = 30000;
    if (!decide_topology_network_floor(computed, sites.count, result, memory, work, decision, err, limits))
      return false;
    if (decision.complete) {
      if (!decision.excluded) break;
      ++result;
      continue;
    }
    topology_network_family family{memory};
    if (!enumerate_topology_networks(computed, sites.count, result, memory, work, family, err, limits)) return false;
    if (!family.complete) {
      // Only a capped replay reaches this independent fallback. A fully
      // enumerated family, or even one known attainment, needs no chart.
      if (family.cases.empty() && computed.components <= 8 && computed.rows.size() <= 512) {
        topology_attachment_result bound{};
        if (!topology_attachment_floor(computed.rows.data(), computed.rows.size(), sites.count,
                                       memory, work, bound, err)) return false;
        if (bound.lower > result) result = bound.lower;
      }
      break;
    }
    if (!family.cases.empty()) break;
    ++result;
  }
  return true;
}

bool missing_structure(const topology_structure_bank& bank, uint64_t index, const char* message,
                       topology_bound_meter& work, error& err) noexcept {
  if (!bank.available || bank.complete)
    return fail(err, errc::invalid_graph, index, message);
  if (work.take(0)) work.stop = topology_bound_stop::work_limit;
  return false;
}

bool validate_block(const topology_structure_bank& bank, uint64_t index,
                    uint64_t floor, topology_bound_meter& work, error& err) noexcept {
  if (index >= bank.blocks.size())
    return fail(err, errc::invalid_graph, index, "weighted proposal references a foreign block");
  return floor <= bank.blocks[size_t(index)].lower ||
         missing_structure(bank, index, "weighted proposal block floor did not replay", work, err);
}

bool charge_sort(void* raw, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(raw)->take();
}

bool component_row(const topology_structure_bank& structure, const topology_weight_term_proposal& proposal,
                   topology_weighted_bank& bank, memory_budget& memory, topology_bound_meter& work,
                   error& err, bool discover = false) noexcept {
  using namespace topology_certify_detail;
  const auto count = size_t(proposal.members.count);
  const auto* blocks = proposal.members.sites;
  uint64_t floors[topology_projected_block::capacity]{};
  const auto local_id = [&](uint64_t block) noexcept {
    for (size_t i = 0; i < count; ++i)
      if (blocks[i] == block) return i;
    return SIZE_MAX;
  };
  buffer<uint64_t> ordered{memory, true};
  uint64_t baseline{}, intrinsic{};
  for (size_t i = 0; i < count; ++i) {
    if (!work.take() || !validate_block(structure, blocks[i], 0, work, err)) return false;
    const auto& original = structure.blocks[size_t(blocks[i])];
    floors[i] = original.lower;
    if (!checked_add(intrinsic, floors[i], intrinsic))
      return fail(err, errc::overflow, i, "weighted component intrinsic floor overflows");
    for (size_t s = 0; s < original.block.count; ++s) {
      if (!work.take()) return false;
      const auto site = original.block.sites[s];
      if (!site || site > bank.singleton.size() || !checked_add(baseline, bank.singleton[size_t(site-1)], baseline))
        return fail(err, errc::invalid_graph, site, "invalid weighted component ownership");
      if (!ordered.push(site, err)) return false;
    }
  }
  buffer<topology_surplus_rank> ranks{memory, true};
  for (const auto& rank : structure.ranks) {
    if (!work.take(count)) return false;
    const auto a = local_id(rank.left), b = local_id(rank.right);
    if (a == SIZE_MAX || b == SIZE_MAX) continue;
    bool known{};
    for (auto& previous : ranks) {
      if (!work.take()) return false;
      if (previous.left != a || previous.right != b) continue;
      if (rank.rank > previous.rank) previous.rank = rank.rank;
      known = true;
      break;
    }
    if (!known && !ranks.push({a, b, rank.rank}, err)) return false;
  }
  buffer<topology_surplus_clause> clauses{memory, true};
  for (const auto& clause : structure.clauses) {
    if (!work.take(count)) return false;
    const auto a = local_id(clause.left), b = local_id(clause.right);
    if (a == SIZE_MAX || b == SIZE_MAX) continue;
    if (!clauses.push({a, clause.left_debit, b, clause.right_debit}, err)) return false;
  }
  topology_surplus_result result{memory};
  if (!solve_topology_surplus({floors, count, ranks.data(), ranks.size(), clauses.data(), clauses.size(), nullptr},
                              {1024, false}, memory, work, result, err)) return false;
  if (discover && (!result.report.available || result.report.lower <= intrinsic)) return true;
  uint64_t wanted{};
  const auto excess = discover ? result.report.lower - baseline : proposal.value;
  if (!checked_add(baseline, excess, wanted))
    return fail(err, errc::overflow, 0, "weighted component target overflows");
  if (!result.report.available || result.report.lower < wanted)
    return missing_structure(structure, blocks[0], "weighted component floor did not replay", work, err);

  const auto by_site = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
    if (!static_cast<topology_bound_meter*>(raw)->take()) return false;
    cmp = a < b ? -1 : int(a != b);
    return true;
  };
  if (!ogi::controlled_fallible_sort_u64(ordered.data(), ordered.size(), by_site, &work, {&work, charge_sort}))
    return false;
  buffer<topology_weight_coordinate> cells{memory, true};
  if (!work.take(ordered.size()) || !cells.resize(ordered.size(), err)) return false;
  for (size_t i = 0; i < ordered.size(); ++i) cells[i] = {ordered[i], {1, 1}};
  const auto first = bank.component_blocks.size();
  for (size_t i = 0; i < count; ++i)
    if (!work.take() || !bank.component_blocks.push(blocks[i], err)) return false;
  return append_topology_weighted(bank, cells.data(), cells.size(), {excess, 1},
                                  topology_weight_kind::component, first, count, 0, work, err);
}

bool priced_row(topology_bound_input input, const topology_structure_bank& structure,
                const topology_weight_term_proposal& proposal, topology_weighted_bank& bank,
                memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  const auto kind = proposal.kind;
  const auto& members = proposal.members;
  const auto a = proposal.blocks[0], b = proposal.blocks[1];
  if (kind == topology_weight_kind::component)
    return component_row(structure, proposal, bank, memory, work, err);
  if (kind == topology_weight_kind::integral_triangle) {
    const uint64_t sites[]{members.sites[0], members.sites[1], members.sites[2]};
    return price_topology_weighted_triangle(input, sites, bank, work, err);
  }
  if (kind == topology_weight_kind::projection) {
    uint64_t lower{};
    if (!close_to_goal(input, members, proposal.value, memory, work, lower, err)) return false;
    if (lower < proposal.value)
      return fail(err, errc::invalid_graph, members.sites[0], "weighted projection goal did not replay");
    return append_topology_weighted_block(bank, members.sites, members.count, proposal.value,
                                         kind, 0, work, err);
  }
  if (!validate_block(structure, a, proposal.floors[0], work, err)) return false;
  const auto& left = structure.blocks[size_t(a)].block;
  if (kind == topology_weight_kind::intrinsic)
    return append_topology_weighted_block(bank, left.sites, left.count, proposal.floors[0],
                                         kind, a, work, err);
  if (kind == topology_weight_kind::markers) {
    if (!price_topology_weighted_markers(input, left, proposal.floors[0], members.sites, members.count,
                                         a, bank, memory, work, err, proposal.value)) return false;
    auto& row = bank.rows[bank.rows.size() - 1];
    uint64_t baseline{};
    for (size_t i = 0; i < row.count; ++i) {
      if (!work.take()) return false;
      const auto site = bank.coordinates[row.first + i].site;
      if (!checked_add(baseline, bank.singleton[size_t(site - 1)], baseline))
        return fail(err, errc::overflow, site, "weighted marker baseline overflows");
    }
    const auto goal = proposal.value > baseline ? proposal.value - baseline : 0;
    if (row.excess.denominator != 1 || row.excess.numerator < goal)
      return fail(err, errc::invalid_graph, a, "weighted marker floor did not replay");
    row.excess = {goal, 1};
    return true;
  }
  if (!validate_block(structure, b, proposal.floors[1], work, err)) return false;
  const auto& right = structure.blocks[size_t(b)].block;
  if (kind == topology_weight_kind::incidence) {
    for (const auto& rank : structure.ranks) {
      if (!work.take()) return false;
      if (rank.left != a || rank.right != b) continue;
      if (rank.rank < proposal.value)
        return fail(err, errc::invalid_graph, a, "weighted incidence row exceeds its checked rank");
      return append_topology_weighted_rank(bank, left, proposal.floors[0], right, proposal.floors[1],
                                          proposal.value, a, b, work, err);
    }
    return missing_structure(structure, a, "weighted incidence row did not replay", work, err);
  }
  uint64_t wanted_a{}, wanted_b{};
  if (!checked_add(proposal.floors[0], proposal.thresholds[0], wanted_a) ||
      !checked_add(proposal.floors[1], proposal.thresholds[1], wanted_b))
    return fail(err, errc::overflow, a, "weighted clause target overflows");
  for (size_t i = 0; i < structure.clauses.size(); ++i) {
    if (!work.take()) return false;
    const auto& clause = structure.clauses[i];
    const bool direct = clause.left == a && clause.right == b;
    if (!direct && (clause.left != b || clause.right != a)) continue;
    const auto debit_a = direct ? clause.left_debit : clause.right_debit;
    const auto debit_b = direct ? clause.right_debit : clause.left_debit;
    uint64_t possible_a{}, possible_b{};
    if (!checked_add(structure.blocks[size_t(a)].lower, debit_a, possible_a) ||
        !checked_add(structure.blocks[size_t(b)].lower, debit_b, possible_b))
      return fail(err, errc::overflow, a, "verified weighted clause overflows");
    if (possible_a < wanted_a || possible_b < wanted_b) continue;
    return append_topology_weighted_threshold(bank, left, proposal.floors[0], proposal.thresholds[0],
        &right, proposal.floors[1], proposal.thresholds[1], a, b, work, err, i);
  }
  return missing_structure(structure, a, "weighted clause did not replay", work, err);
}

} // namespace

bool replay_topology_weighted_term(topology_bound_input input, const topology_structure_bank& structure,
                                   const topology_weight_term_proposal& proposal, topology_weighted_bank& bank,
                                   memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  return priced_row(input,structure,proposal,bank,memory,work,err);
}

bool read_topology_weighted_plan_line(ogi::string_view directive, ogi::string_view line, size_t sites,
                                     topology_weighted_plan& plan, topology_bound_meter& work,
                                     error& err) noexcept {
  if (!work.take()) return false;
  const auto number = [&](uint64_t& target) noexcept { return ogi::parse_decimal_u64(word(line), target); };
  const auto done = [&]() noexcept { return word(line).empty(); };
  if (directive == "weight_term") {
    topology_weight_term_proposal term{};
    const auto kind = word(line);
    uint64_t count{};
    bool good{};
    if (kind == "block") {
      term.kind = topology_weight_kind::intrinsic;
      good = number(term.blocks[0]) && number(term.floors[0]);
    } else if (kind == "rank") {
      term.kind = topology_weight_kind::incidence;
      good = number(term.blocks[0]) && number(term.blocks[1]) && term.blocks[0] < term.blocks[1] &&
             number(term.value) && term.value && number(term.floors[0]) && number(term.floors[1]);
    } else if (kind == "clause") {
      term.kind = topology_weight_kind::threshold;
      good = number(term.blocks[0]) && number(term.floors[0]) && number(term.thresholds[0]) && term.thresholds[0] &&
             number(term.blocks[1]) && term.blocks[0] != term.blocks[1] && number(term.floors[1]) &&
             number(term.thresholds[1]) && term.thresholds[1];
    } else if (kind == "projection") {
      term.kind = topology_weight_kind::projection;
      good = number(term.value) && number(count) && count >= 2 && ordered_members(line, sites, count, term.members, false);
    } else if (kind == "markers") {
      term.kind = topology_weight_kind::markers;
      good = number(term.blocks[0]) && number(term.floors[0]) && number(term.value) &&
             number(count) && ordered_members(line, sites, count, term.members, false);
    } else if (kind == "triangle") {
      term.kind = topology_weight_kind::integral_triangle;
      good = ordered_members(line, sites, 3, term.members, false);
    } else if (kind == "component") {
      term.kind = topology_weight_kind::component;
      good = number(term.value) && number(count) && ordered_members(line, sites, count, term.members, true);
    }
    if (!good || !done()) return fail(err, errc::malformed, 0, "invalid weighted proof term");
    return plan.terms.push(term, err);
  }
  if (directive == "weight_pick") {
    uint64_t slate{}, row{};
    topology_weight_fraction weight{};
    if (!number(slate) || slate > SIZE_MAX || !number(row) || row > SIZE_MAX || !number(weight.numerator) ||
        !weight.numerator || !number(weight.denominator) || !weight.denominator || !done())
      return fail(err, errc::malformed, 0, "invalid weighted proof allocation");
    const auto count = plan.picks.size();
    if ((!count && slate) || (count && (slate < plan.picks[count - 1].slate ||
        slate - plan.picks[count - 1].slate > 1 ||
        (slate == plan.picks[count - 1].slate && row <= plan.picks[count - 1].pick.row))))
      return fail(err, errc::malformed, row, "weighted slates or term indices are not ordered");
    return plan.picks.push({size_t(slate), {size_t(row), weight}}, err);
  }
  if (directive == "weight_dual") {
    uint64_t site{};
    topology_weight_fraction price{};
    if (!number(site) || !site || site > sites || !number(price.numerator) || !price.numerator ||
        !number(price.denominator) || !price.denominator || !done() ||
        (!plan.dual.empty() && site <= plan.dual[plan.dual.size() - 1].site))
      return fail(err, errc::malformed, site, "invalid weighted dual proposal");
    return plan.dual.push({size_t(site), price}, err);
  }
  if (directive == "weight_parity") {
    uint64_t modulus{}, row{};
    int64_t coefficient{};
    if (!number(modulus) || modulus < 2 || (plan.modulus && plan.modulus != modulus) ||
        !number(row) || row > SIZE_MAX || !signed_coefficient(word(line), coefficient) || !done() ||
        (!plan.equations.empty() && row <= plan.equations[plan.equations.size() - 1].row))
      return fail(err, errc::malformed, row, "invalid weighted parity proposal");
    plan.modulus = modulus;
    return plan.equations.push({size_t(row), coefficient}, err);
  }
  return fail(err, errc::malformed, 0, "unknown weighted proof directive");
}

bool replay_topology_weighted_plan(topology_bound_input input, const topology_structure_bank& structure,
                                   const topology_weighted_plan& plan, memory_budget& memory,
                                   topology_bound_meter& work, topology_weighted_certificate& out,
                                   topology_weighted_report& report, error& err) noexcept {
  topology_weighted_certificate trial{memory};
  if (!initialize_topology_weighted(input, trial.bank, memory, work, err)) return false;
  for (const auto& term : plan.terms)
    if (!priced_row(input, structure, term, trial.bank, memory, work, err)) return false;
  if (plan.picks.empty()) {
    if (!plan.dual.empty() || !plan.equations.empty())
      return fail(err, errc::malformed, 0, "weighted proof is missing its allocation");
    topology_weighted_report selected{};
    if (!select_topology_weighted(trial, selected, memory, work, err)) return false;
    out = static_cast<topology_weighted_certificate&&>(trial);
    report = selected;
    return true;
  }

  if (!plan.dual.empty()) {
    if (!work.take(input.sites) || !trial.dual_prices.resize(input.sites, err)) return false;
    for (const auto& term : plan.dual) {
      if (!work.take()) return false;
      trial.dual_prices[term.site - 1] = term.price;
    }
  }
  if (!work.take(plan.picks.size()) || !trial.parity_picks.reserve(plan.picks.size(), err)) return false;
  size_t start{};
  for (size_t i = 0; i < plan.picks.size(); ++i) {
    if (!work.take()) return false;
    if (!trial.parity_picks.push(plan.picks[i].pick, err)) return false;
    if (i + 1 == plan.picks.size() || plan.picks[i+1].slate != plan.picks[i].slate) {
      if (!trial.parity_slates.push({start, i + 1 - start}, err)) return false;
      start = i + 1;
    }
  }
  topology_weighted_report best{};
  topology_weight_slate_view winner{};
  buffer<topology_weight_slate_view> views{memory, true};
  for (const auto slate : trial.parity_slates) {
    const topology_weight_slate_view view{trial.parity_picks.data() + slate.first, slate.size};
    topology_weighted_report checked{};
    if (!check_topology_weighted(trial.bank, view, trial.dual_prices.data(), memory, work, checked, err) ||
        !views.push(view, err)) return false;
    if (!best.available || static_cast<unsigned __int128>(checked.rational.numerator) * best.rational.denominator >
                           static_cast<unsigned __int128>(best.rational.numerator) * checked.rational.denominator) {
      best = checked;
      winner = view;
    }
  }

  if (!plan.equations.empty()) {
    if (!check_topology_weighted_parity(trial.bank, views.data(), views.size(), plan.equations.data(),
                                        plan.equations.size(), plan.modulus, memory, work,
                                        trial.parity_target, err)) return false;
    if (!checked_add(trial.parity_target, 1, best.lower))
      return fail(err, errc::overflow, trial.parity_target, "weighted parity lower overflows");
    trial.parity_modulus = plan.modulus;
    if (!work.take(plan.equations.size()) || !trial.parity_equations.reserve(plan.equations.size(), err))
      return false;
    for (const auto& equation : plan.equations)
      if (!trial.parity_equations.push(equation, err)) return false;
    best.parities = 1;
  } else {
    // Auxiliary slates only enter the receipt when jointly used by parity.
    trial.parity_slates.clear();
  }
  if (!work.take(winner.size) || !trial.selected.reserve(winner.size, err)) return false;
  for (size_t i = 0; i < winner.size; ++i)
    if (!trial.selected.push(winner.data[i], err)) return false;
  if (!trial.parity_modulus) trial.parity_picks.clear();
  best.complete = true;
  best.trials = views.size();
  out = static_cast<topology_weighted_certificate&&>(trial);
  report = best;
  return true;
}

bool extend_topology_weighted_components(const topology_structure_bank& structure, topology_weighted_bank& bank,
                                        memory_budget& memory, topology_bound_meter& work,
                                        topology_weighted_report& report, error& err) noexcept {
  struct link { size_t left, right; uint64_t strength; };
  buffer<link> edges{memory, true};
  buffer<uint64_t> order{memory, true};
  buffer<uint8_t> taken{memory, true};
  const auto blocks = structure.blocks.size();
  uint64_t total{};
  if (!checked_add(structure.ranks.size(), structure.clauses.size(), total) || total > SIZE_MAX)
    return fail(err, errc::resource_limit, blocks, "weighted component candidates exceed their extent");
  if (!work.take(total) || !edges.reserve(size_t(total), err) ||
      !work.take(blocks) || !taken.resize(blocks, err)) return false;
  for (const auto& rank : structure.ranks)
    if (!edges.push({rank.left, rank.right, rank.rank}, err)) return false;
  for (const auto& clause : structure.clauses) {
    if (!clause.right_debit) continue;
    const auto debit = clause.left_debit < clause.right_debit ? clause.left_debit : clause.right_debit;
    if (!edges.push({clause.left, clause.right, debit}, err)) return false;
  }
  if (edges.size() < 2) return true;
  if (!work.take(edges.size()) || !order.resize(edges.size(), err)) return false;
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  struct ranking { const buffer<link>& edges; topology_bound_meter& work; } by_strength{edges, work};
  const auto compare = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
    const auto& state = *static_cast<const ranking*>(raw);
    if (!state.work.take()) return false;
    const auto x = state.edges[a], y = state.edges[b];
    cmp = x.strength > y.strength ? -1 : x.strength < y.strength ? 1 :
          x.left < y.left ? -1 : x.left > y.left ? 1 :
          x.right < y.right ? -1 : int(x.right != y.right);
    return true;
  };
  if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, &by_strength,
                                         {&work, charge_sort})) return false;
  size_t produced{};
  for (const auto at : order) {
    if (!work.take()) return false;
    const auto first = edges[at];
    if (taken[first.left] || taken[first.right]) continue;
    topology_weight_term_proposal group{};
    auto& members = group.members;
    const auto admit = [&](size_t block) noexcept {
      taken[block] = 1;
      auto i = size_t(members.count++);
      while (i && members.sites[i - 1] > block) {
        members.sites[i] = members.sites[i - 1];
        --i;
      }
      members.sites[i] = block;
    };
    const auto contains = [&](size_t block) noexcept {
      for (size_t i = 0; i < members.count; ++i)
        if (members.sites[i] == block) return true;
      return false;
    };
    admit(first.left);
    admit(first.right);
    // These disjoint pockets can retain an integer joint contribution
    // while leaving other original columns available for crossing rows.
    while (members.count < 8) {
      bool added{};
      for (const auto candidate : order) {
        if (!work.take(members.count)) return false;
        const auto next = edges[candidate];
        if (taken[next.left] == taken[next.right]) continue;
        const auto known = taken[next.left] ? next.left : next.right;
        if (!contains(known)) continue;
        admit(known == next.left ? next.right : next.left);
        added = true;
        break;
      }
      if (!added) break;
    }
    if (members.count < 3) continue;
    const auto before = bank.rows.size();
    if (!component_row(structure, group, bank, memory, work, err, true)) return false;
    if (bank.rows.size() > before) ++report.projected_groups;
    if (++produced >= 48) break;
  }
  return true;
}

} // namespace matsen
