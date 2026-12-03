#include "larch3_plateau_pure.hpp"

#include <ogi/sort.hpp>

namespace ogi_phylo::plateau_detail {
namespace {

constexpr uint8_t bases[]{1, 2, 4, 8};
constexpr uint8_t state_sets[]{1, 2, 4, 8, 3, 5, 6, 9, 10, 12, 7, 11, 13, 14, 15};
constexpr uint16_t bit_for(uint8_t mask) noexcept { return uint16_t(1u << mask); }

struct hitting_table {
  uint16_t hits[16]{};
  constexpr hitting_table() noexcept {
    for (auto states : state_sets)
      for (auto mask : state_sets)
        if (states & mask) hits[states] |= bit_for(mask);
  }
};
constexpr hitting_table supported{};

struct fit { uint16_t covers{}; uint8_t width{}, mask{}; };
struct needs { uint64_t children{}; uint16_t masks{}; };
struct open_site { int32_t site{}; uint64_t potential{}; };
struct request { uint64_t node{}; uint8_t state{}; };
struct group { uint64_t node{}; size_t begin{}, count{}, next{}; };
struct mount { size_t child{}, parent{}; };
constexpr size_t no_group = __SIZE_MAX__;

bool charge(meter& work, uint64_t& operation, uint64_t count) noexcept {
  if (!work.take(count)) return false;
  operation += count;
  return true;
}

class search_state {
  const tree& input_;
  meter& work_;
  pure_report& report_;
  buffer<row_span> rows_;
  buffer<mask_entry> masks_;
  buffer<fit> fit_cache_;
  buffer<group> selected_;
  buffer<uint64_t> selected_members_;
  buffer<size_t> heads_;

  fit fitting(uint16_t required) noexcept {
    auto& answer = fit_cache_[required];
    if (answer.width) return answer;
    for (auto states : state_sets) {
      const auto width = uint8_t(__builtin_popcount(states));
      if (answer.width && width > answer.width) break;
      if (required & ~supported.hits[states]) continue;
      answer.width = width;
      answer.mask |= states;
      answer.covers |= bit_for(states);
    }
    return answer;
  }

  const mask_entry* data(uint64_t node, size_t& count) const noexcept {
    if (!input_.degree(node)) {
      const auto row = input_.leaf_rows[node];
      count = row.count;
      return count ? input_.leaf_masks.data() + row.begin : nullptr;
    }
    const auto row = rows_[node];
    count = row.count;
    return count ? masks_.data() + row.begin : nullptr;
  }

  uint8_t at(uint64_t node, int32_t site, uint8_t ref) const noexcept {
    size_t count{};
    const auto* row = data(node, count);
    if (!count) return ref;
    const auto* found = ogi::lower_bound(row, row + count, site,
        [](mask_entry entry, int32_t key) { return entry.site < key; });
    return found != row + count && found->site == site ? found->mask : ref;
  }

  bool floor(memory_budget& scratch, buffer<open_site>& open) noexcept {
    auto& problem = work_.problem;
    buffer<needs> requirements{scratch, true};
    buffer<uint64_t> costs{scratch, true};
    buffer<int32_t> touched{scratch, true};
    const auto columns = size_t(report_.original_columns);
    if (!requirements.resize(columns, problem) || !costs.resize(columns, problem) ||
        !rows_.resize(input_.order.size(), problem) || !fit_cache_.resize(1u << 16, problem))
      return false;

    // At an original site each child contributes its minimum and one extra
    // change outside its minimizing mask. The best pure connector uses a
    // minimum state set hitting every child mask. Sites choose independently.
    for (size_t i = input_.order.size(); i-- > 1;) {
      const auto node = input_.order[i];
      const auto degree = input_.degree(node);
      if (!degree) continue;
      touched.clear();
      for (uint64_t child = 0; child < degree; ++child) {
        size_t count{};
        const auto* row = data(input_.child(node, child), count);
        if (!charge(work_, report_.child_terms, 1 + count)) return false;
        for (size_t j = 0; j < count; ++j) {
          const auto entry = row[j];
          auto& required = requirements[size_t(entry.site - 1)];
          if (!required.children++ && !touched.push(entry.site, problem)) return false;
          required.masks |= bit_for(entry.mask);
        }
      }
      if (!charge(work_, report_.state_sets, touched.size())) return false;
      if (touched.size() > 1) ogi::sort(touched.begin(), touched.end());
      const auto begin = masks_.size();
      for (const auto site : touched) {
        auto& required = requirements[size_t(site - 1)];
        const auto ref = input_.reference(site);
        const auto present = required.children == degree ? required.masks
            : uint16_t(required.masks | bit_for(ref));
        const auto reply = fitting(present);
        required = {};
        costs[size_t(site - 1)] += reply.width - 1;
        if (reply.mask != ref && !masks_.push({site, reply.mask}, problem)) return false;
      }
      rows_[node] = {begin, masks_.size() - begin};
    }
    size_t count{};
    const auto* root = data(input_.root, count);
    if (!charge(work_, report_.root_terms, count)) return false;
    for (size_t i = 0; i < count; ++i)
      costs[size_t(root[i].site - 1)] += !(root[i].mask & input_.reference(root[i].site));

    size_t original{};
    for (size_t i = 0; i < columns; ++i) {
      const auto site = int32_t(i + 1);
      const auto old = original < input_.original_costs.size() &&
          input_.original_costs[original].site == site ? input_.original_costs[original++].cost : 0;
      if (costs[i] > old)
        return fail(problem, errc::invalid_graph, site,
            "pure floor exceeds the checked input assignment");
      report_.independent_lower += costs[i];
      if (costs[i] < old && !open.push({site, old - costs[i]}, problem)) return false;
    }
    if (open.size() > 1)
      ogi::sort(open.begin(), open.end(), [](open_site a, open_site b) {
        return a.potential == b.potential ? a.site < b.site : a.potential > b.potential;
      });
    report_.open_originals = open.size();
    return work_.take(0);
  }

  bool trace(int32_t site, buffer<request>& pending, buffer<group>& recipe,
      buffer<uint64_t>& members, buffer<uint64_t> (&partitions)[4]) noexcept {
    auto& problem = work_.problem;
    const auto ref = input_.reference(site);
    recipe.clear();
    members.clear();
    pending.clear();
    if (!pending.push({input_.root, ref}, problem)) return false;
    while (!pending.empty()) {
      const auto task = pending[pending.size() - 1];
      pending.pop();
      const auto degree = input_.degree(task.node);
      if (!charge(work_, report_.traceback, 1 + degree)) return false;
      if (!degree) continue;
      if (degree <= 2) {
        unsigned best{};
        uint8_t state = bases[0];
        for (auto base : bases) {
          unsigned support = base == task.state;
          for (uint64_t i = 0; i < degree; ++i)
            support += (at(input_.child(task.node, i), site, ref) & base) != 0;
          if (support > best || (support == best && base == task.state)) {
            best = support;
            state = base;
          }
        }
        for (uint64_t i = 0; i < degree; ++i)
          if (!pending.push({input_.child(task.node, i), state}, problem)) return false;
        continue;
      }
      uint16_t needs{};
      for (uint64_t i = 0; i < degree; ++i)
        needs |= bit_for(at(input_.child(task.node, i), site, ref));
      const auto allowed = fitting(needs).covers;
      auto parent_covers = uint16_t(allowed & supported.hits[task.state]);
      const auto cover = uint8_t(__builtin_ctz(unsigned(parent_covers ? parent_covers : allowed)));
      for (auto& part : partitions) part.clear();
      for (uint64_t i = 0; i < degree; ++i) {
        const auto child = input_.child(task.node, i);
        const auto options = uint8_t(at(child, site, ref) & cover);
        const auto state = uint8_t(options & task.state ? task.state :
            options & ref ? ref : 1u << __builtin_ctz(unsigned(options)));
        if (!partitions[__builtin_ctz(unsigned(state))].push(child, problem) ||
            !pending.push({child, state}, problem)) return false;
      }
      for (auto& part : partitions) {
        if (part.size() <= 1 || part.size() == degree) continue;
        ogi::sort(part.begin(), part.end());
        if (!recipe.push({task.node, members.size(), part.size(), no_group}, problem)) return false;
        for (auto child : part)
          if (!members.push(child, problem)) return false;
      }
    }
    return true;
  }

  static size_t intersection(group a, const buffer<uint64_t>& x,
      group b, const buffer<uint64_t>& y) noexcept {
    size_t i{}, j{}, shared{};
    while (i < a.count && j < b.count) {
      const auto p = x[a.begin + i], q = y[b.begin + j];
      i += p <= q;
      j += q <= p;
      shared += p == q;
    }
    return shared;
  }

  bool include(const buffer<group>& recipe, const buffer<uint64_t>& members,
      bool& compatible) noexcept {
    auto& problem = work_.problem;
    compatible = false;
    for (const auto& candidate : recipe) {
      if (!work_.take(0)) return false;
      for (auto i = heads_[candidate.node]; i != no_group; i = selected_[i].next) {
        const auto old = selected_[i];
        const auto shared = intersection(candidate, members, old, selected_members_);
        if (shared && shared < candidate.count && shared < old.count) return true;
      }
    }
    for (const auto& candidate : recipe) {
      bool duplicate = false;
      for (auto i = heads_[candidate.node]; i != no_group; i = selected_[i].next) {
        const auto old = selected_[i];
        if (old.count == candidate.count &&
            intersection(candidate, members, old, selected_members_) == candidate.count) {
          duplicate = true;
          break;
        }
      }
      if (duplicate) continue;
      if (!selected_.push({candidate.node, selected_members_.size(), candidate.count,
            heads_[candidate.node]}, problem)) return false;
      heads_[candidate.node] = selected_.size() - 1;
      for (size_t i = 0; i < candidate.count; ++i)
        if (!selected_members_.push(members[candidate.begin + i], problem)) return false;
    }
    compatible = true;
    return true;
  }

  bool flatten(memory_budget& scratch, buffer<layout_node>& nodes, buffer<uint64_t>& children,
      buffer<connector>& connectors) noexcept {
    auto& problem = work_.problem;
    buffer<size_t> groups{scratch, true};
    buffer<mount> links{scratch, true};
    for (uint64_t carrier = 0; carrier < heads_.size(); ++carrier) {
      if (heads_[carrier] == no_group) continue;
      if (!work_.take(0)) return false;
      groups.clear();
      links.clear();
      for (auto i = heads_[carrier]; i != no_group; i = selected_[i].next)
        if (!groups.push(i, problem)) return false;
      if (groups.size() > 1)
        ogi::sort(groups.begin(), groups.end(), [&](size_t i, size_t j) {
          const auto a = selected_[i], b = selected_[j];
          if (a.count != b.count) return a.count < b.count;
          for (size_t k = 0; k < a.count; ++k)
            if (selected_members_[a.begin + k] != selected_members_[b.begin + k])
              return selected_members_[a.begin + k] < selected_members_[b.begin + k];
          return false;
        });
      const auto first = nodes.size(), root = first + groups.size();
      for (size_t i = 0; i <= groups.size(); ++i)
        if (!nodes.push({}, problem)) return false;
      if (!connectors.push({carrier, root}, problem)) return false;
      for (size_t i = 0; i < groups.size(); ++i) {
        if (!work_.take(0)) return false;
        auto parent = root;
        const auto a = selected_[groups[i]];
        for (size_t j = i + 1; j < groups.size(); ++j) {
          const auto b = selected_[groups[j]];
          if (a.count < b.count && intersection(a, selected_members_, b, selected_members_) == a.count) {
            parent = first + j;
            break;
          }
        }
        if (!links.push({first + i, parent}, problem)) return false;
        ++nodes[parent].count;
      }
      for (uint64_t i = 0; i < input_.degree(carrier); ++i) {
        if (i % 256 == 0 && !work_.take(0)) return false;
        const auto child = input_.child(carrier, i);
        auto parent = root;
        for (size_t j = 0; j < groups.size(); ++j) {
          const auto g = selected_[groups[j]];
          const auto* begin = selected_members_.data() + g.begin;
          const auto* found = ogi::lower_bound(begin, begin + g.count, child);
          if (found != begin + g.count && *found == child) {
            parent = first + j;
            break;
          }
        }
        if (!links.push({nodes.size(), parent}, problem) || !nodes.push({child}, problem)) return false;
        ++nodes[parent].count;
      }
      for (size_t i = first; i <= root; ++i) {
        auto& node = nodes[i];
        if (node.count < 2)
          return fail(problem, errc::invalid_graph, carrier, "pure connector has fewer than two branches");
        node.first = children.size();
        for (size_t j = 0; j < node.count; ++j)
          if (!children.push(0, problem)) return false;
        node.count = 0;
      }
      for (const auto link : links) {
        auto& parent = nodes[link.parent];
        children[parent.first + parent.count++] = link.child;
      }
    }
    return work_.take(0);
  }

public:
  search_state(const tree& input, meter& work, pure_report& report, memory_budget& scratch) noexcept
      : input_{input}, work_{work}, report_{report}, rows_{scratch, true}, masks_{scratch, true},
        fit_cache_{scratch, true}, selected_{scratch, true}, selected_members_{scratch, true},
        heads_{scratch, true} {}

  bool run(memory_budget& scratch, uint64_t check_work, buffer<layout_node>& nodes,
      buffer<uint64_t>& children, buffer<connector>& connectors) noexcept {
    buffer<open_site> open{scratch, true};
    if (!floor(scratch, open)) return false;
    if (open.empty()) return true;
    auto& problem = work_.problem;
    if (!heads_.resize(input_.order.size(), problem)) return false;
    for (auto& head : heads_) head = no_group;
    buffer<request> pending{scratch, true};
    buffer<group> recipe{scratch, true};
    buffer<uint64_t> members{scratch, true};
    buffer<uint64_t> partitions[]{buffer<uint64_t>{scratch, true}, buffer<uint64_t>{scratch, true},
        buffer<uint64_t>{scratch, true}, buffer<uint64_t>{scratch, true}};
    const auto duration = work_.deadline > work_.started ? work_.deadline - work_.started : 0;
    const auto trace_cutoff = work_.deadline
        ? work_.started + duration / 100 * 65 + duration % 100 * 65 / 100 : __UINT64_MAX__;
    uint64_t reserve{};
    if (!checked_add(input_.order.size(), check_work, reserve) || !checked_mul(2, reserve, reserve))
      reserve = __UINT64_MAX__;
    for (const auto site : open) {
      if (!selected_.empty() &&
          (work_.limit - work_.spent < reserve || clock_ns() > trace_cutoff)) break;
      if (!trace(site.site, pending, recipe, members, partitions)) return false;
      ++report_.traced_originals;
      if (recipe.empty()) continue;
      bool compatible{};
      if (!include(recipe, members, compatible)) return false;
      if (compatible && !report_.chosen_originals.push(site.site, problem)) return false;
    }
    report_.groups = selected_.size();
    return flatten(scratch, nodes, children, connectors);
  }
};

bool stopped(meter& work, pure_report& report) noexcept {
  if (work.stop || work.problem.code == errc::resource_limit) {
    report.status = pure_status::incomplete;
    report.stop = work.stop ? work.stop : "search_memory_cap";
    return true;
  }
  report.status = pure_status::refused;
  report.stop = "input_or_memory";
  return false;
}

} // namespace

bool produce_pure(const graph& witness, memory_budget& scratch, memory_budget& staging,
    const load_options& output_options, fitch_options algorithm, meter& search, meter& publication,
    graph& verified, pure_report& report) noexcept {
  report = {};
  report.chosen_originals = buffer<int32_t>{scratch, true};
  report.work_limit = search.limit;
  const auto began = clock_ns();
  struct receipt {
    pure_report& report;
    const meter& search;
    const meter& publication;
    uint64_t began;
    ~receipt() {
      report.work = search.spent;
      report.verification_work = publication.spent;
      report.elapsed_ns = clock_ns() - began;
    }
  } finish{report, search, publication, began};

  tree input{scratch};
  const auto before = search.spent;
  const bool initialized = input.initialize(witness, search);
  report.tree_events = input.tree_events;
  report.tip_cells = input.tip_cells;
  if (!initialized) return stopped(search, report);
  report.total = input.total;
  report.actual_ua = input.actual_ua;
  report.original_columns = witness.reference_sequence.size;
  report.named_observations = input.named_observations;
  for (const auto node : input.order) report.polytomies += input.degree(node) > 2;
  buffer<layout_node> nodes{scratch, true};
  buffer<uint64_t> children{scratch, true};
  buffer<connector> connectors{scratch, true};
  {
    search_state refinements{input, search, report, scratch};
    if (!refinements.run(scratch, search.spent - before, nodes, children, connectors))
      return stopped(search, report);
  }
  if (connectors.empty()) {
    if (report.open_originals) {
      report.stop = "open_floor_without_constructed_refinement";
    } else {
      report.status = pure_status::flat;
      report.stop = "pure_floor_closed";
    }
    return true;
  }
  report.verification_attempted = true;
  if (!publish(input, nodes, children, connectors, verified, output_options, scratch, staging,
        algorithm, publication, report.candidate_total, report.candidate_actual_ua)) {
    if (publication.problem.code == errc::resource_limit) {
      report.stop = publication.stop ? publication.stop : "verification_incomplete";
      return true;
    }
    report.status = pure_status::refused;
    report.stop = "verification_refused";
    return false;
  }
  report.verification_complete = true;
  if (report.candidate_total < report.independent_lower) {
    fail(search.problem, errc::invalid_graph, report.candidate_total,
        "verified pure refinement is below the independent original-column floor");
    return stopped(search, report);
  }
  if (report.candidate_total >= input.total) {
    report.stop = "candidate_did_not_realize_pure_gain";
    return true;
  }
  tree checked{scratch};
  const bool checked_input = checked.initialize(verified, search);
  report.tree_events += checked.tree_events;
  report.tip_cells += checked.tip_cells;
  if (!checked_input) return stopped(search, report);
  if (checked.total != report.candidate_total || checked.actual_ua != report.candidate_actual_ua ||
      checked.named_observations != input.named_observations) {
    fail(search.problem, errc::invalid_graph, report.candidate_total,
        "verified pure refinement changed its named input or score");
    return stopped(search, report);
  }
  report.status = pure_status::offer;
  report.stop = "verified_strict_refinement";
  return true;
}

} // namespace ogi_phylo::plateau_detail
