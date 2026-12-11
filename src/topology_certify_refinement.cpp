#include "topology_certify_refinement.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen::topology_certify_detail {
namespace {

constexpr auto no_node = __SIZE_MAX__;

bool concrete(uint8_t mask) noexcept {
  return mask && mask < 16 && !(mask & (mask - 1));
}

bool valid_basis(topology_bound_input input, error& err) noexcept {
  return (input.leaves && input.leaves <= __SIZE_MAX__ / 2 && (!input.sites || input.columns)) ||
         fail(err, errc::invalid_graph, input.leaves, "invalid named refinement basis");
}

bool valid_column(topology_bound_input input, size_t index, topology_bound_meter& work,
                  error& err) noexcept {
  const auto& column = input.columns[index];
  if (!work.take() || !work.take(column.size)) return false;
  if (!concrete(column.reference_mask) || (column.size && !column.deviations))
    return fail(err, errc::invalid_graph, index + 1, "invalid concrete refinement column");
  for (size_t j = 0; j < column.size; ++j) {
    const auto& leaf = column.deviations[j];
    if (leaf.leaf >= input.leaves || !concrete(leaf.mask) ||
        (j && leaf.leaf <= column.deviations[j - 1].leaf))
      return fail(err, errc::invalid_graph, index + 1, "invalid refinement observation rank or mask");
  }
  return true;
}

struct region {
  const uint64_t* set{};
  size_t taxa{}, parent{no_node}, arity{}, piece_begin{}, appended{}, internal_begin{};
  size_t first_forbidden{no_node};
  uint64_t alternatives{1}, selection{UINT64_MAX}, inside{};
  bool allowed{}, dirty{true};
};

struct piece { size_t id{}; bool subregion{}; };
struct forbidden_piece_set { size_t next{no_node}; uint64_t pieces{}; };

struct fork { size_t left{}, right{}; };
struct local_node {
  fork children{};
  size_t parent{no_node}, output{};
  uint64_t parts{};
};

struct order_context {
  const region* rows{};
  topology_bound_meter& work;
};

bool compare_region(void* opaque, uint64_t first, uint64_t second, int& cmp) noexcept {
  const auto& context = *static_cast<const order_context*>(opaque);
  if (!context.work.take()) return false;
  const auto a = context.rows[first].taxa;
  const auto b = context.rows[second].taxa;
  cmp = a != b ? (a < b ? -1 : 1) : (first < second ? -1 : int(first != second));
  return true;
}

bool charge_swap(void* opaque, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(opaque)->take();
}

class refinement_search {
 public:
  refinement_search(topology_bound_input input, topology_refinement_scope scope, uint64_t target,
                    memory_budget& memory, topology_bound_meter& work,
                    topology_refinement_report& report, error& err) noexcept
      : input_{input}, scope_{scope}, target_{target}, memory_{memory}, work_{work}, report_{report},
        err_{err}, regions_{memory, true}, pieces_{memory, true}, prohibited_{memory, true},
        local_{memory, true}, walk_{memory, true}, tree_{memory, true},
        states_{memory, true}, active_{memory, true}, responses_{memory, true} {}

  bool run() noexcept {
    if (!work_.take(0) || !valid_basis(input_, err_)) return false;
    for (size_t site = 0; site < input_.sites; ++site) {
      if (!valid_column(input_, site, work_, err_)) return false;
      if (input_.columns[site].size && !active_.push(site, err_)) return false;
    }
    report_.active_columns = active_.size();
    if (!assemble_scaffold()) return false;
    if (report_.complete || !report_.possible_available) return true;
    if (!make_prohibited_subsets()) return false;
    if (report_.complete) return true;
    const auto tips = size_t(input_.leaves);
    const auto arity = size_t(report_.maximum_arity);
    if (!work_.take(tips * 2 - 1) || !tree_.resize(tips - 1, err_) ||
        !states_.resize(tips * 2 - 1, err_) ||
        !local_.resize(arity * 2 - 1, err_) || !walk_.resize(arity - 1, err_)) return false;
    if (!prepare_responses()) return false;
    uint64_t minimum = __UINT64_MAX__;
    for (uint64_t number = 0; number < report_.possible; ++number) {
      uint64_t rest = number;
      bool allowed = true;
      // Run exterior alternatives first. A required child response then
      // stays available across every tested refinement above that child.
      for (size_t at = regions_.size(); at; --at) {
        const auto index = at - 1;
        auto& cell = regions_[index];
        const auto count = cell.alternatives;
        const auto choice = rest % count;
        if (!work_.take()) return false;
        if (cell.selection != choice) {
          cell.allowed = true;
          if (!make_refinement(index, choice, cell.allowed)) return false;
          cell.selection = choice;
          cell.dirty = true;
        }
        allowed &= cell.allowed;
        if (!allowed) break;
        rest /= count;
      }
      if (allowed) {
        uint64_t score{};
        if (!(responses_.empty() ? score_tree(score) : compose_score(score))) return false;
        if (score < minimum) minimum = score;
        ++report_.feasible;
      }
      ++report_.tested;
    }
    if (!work_.take(0)) return false;
    report_.complete = true;
    report_.minimum_available = report_.feasible != 0;
    if (report_.minimum_available) report_.minimum = minimum;
    report_.target_excluded = !report_.minimum_available || minimum > target_;
    return true;
  }

 private:
  const topology_bound_input input_;
  topology_refinement_scope scope_;
  const uint64_t target_;
  memory_budget& memory_;
  topology_bound_meter& work_;
  topology_refinement_report& report_;
  error& err_;
  buffer<region> regions_;
  buffer<piece> pieces_;
  buffer<forbidden_piece_set> prohibited_;
  buffer<local_node> local_;
  buffer<size_t> walk_;
  buffer<fork> tree_;
  buffer<uint8_t> states_;
  buffer<size_t> active_;
  buffer<uint8_t> responses_;

  bool prepare_responses() noexcept {
    if (regions_.size() < 2 || report_.possible < 2 || active_.empty()) return true;
    uint64_t cells{};
    // Keep an inexpensive complete scoring path for tight allowances.
    // An optional cache must leave work for enumeration and space for its
    // allocation header. Allocate it only after the required scratch.
    if (!checked_mul(regions_.size() - 1, active_.size(), cells) || cells > SIZE_MAX ||
        cells > (work_.limit - work_.used) / 4 ||
        cells > (memory_.limit() - memory_.current()) / 2) return true;
    if (!work_.take(cells)) return false;
    error cache_error{};
    if (responses_.resize(size_t(cells), cache_error) || cache_error.code == errc::resource_limit) return true;
    err_ = cache_error;
    return false;
  }

  bool empty_scope() noexcept {
    if (!work_.take(0)) return false;
    report_.possible = report_.tested = report_.feasible = 0;
    report_.complete = report_.possible_available = report_.target_excluded = true;
    return true;
  }

  bool named_cut(const uint64_t* row, size_t& taxa) noexcept {
    const size_t last = size_t(input_.leaves / 64);
    const unsigned tail = unsigned(input_.leaves % 64);
    const uint64_t used = (uint64_t{1} << tail) - 1;
    if (!work_.take(scope_.words)) return false;
    taxa = 0;
    for (size_t w = 0; w < scope_.words; ++w) {
      if (w == last && (row[w] & ~used))
        return fail(err_, errc::invalid_graph, w, "refinement cut contains the fixed reference or padding");
      taxa += size_t(__builtin_popcountll(row[w]));
    }
    return (taxa >= 2 && taxa < input_.leaves) ||
           fail(err_, errc::invalid_graph, taxa, "refinement cut has a trivial named side");
  }

  static bool contains_rank(const uint64_t* row, size_t rank) noexcept {
    return (row[rank / 64] >> (rank % 64)) & 1;
  }

  // Classify the first mask relative to the second.
  bool compare(const uint64_t* a, const uint64_t* b, bool& intersects, bool& outside) noexcept {
    if (!work_.take(scope_.words)) return false;
    intersects = outside = false;
    for (size_t w = 0; w < scope_.words; ++w) {
      intersects |= (a[w] & b[w]) != 0;
      outside |= (a[w] & ~b[w]) != 0;
    }
    return true;
  }

  bool assemble_scaffold() noexcept {
    const size_t full = size_t(input_.leaves / 64);
    const size_t smallest = full + (input_.leaves % 64 != 0);
    if (!scope_.words && !scope_.required_count && !scope_.forbidden_count) scope_.words = smallest;
    if (scope_.words < smallest || scope_.words > full + 1 ||
        (scope_.required_count && !scope_.required) || (scope_.forbidden_count && !scope_.forbidden) ||
        scope_.required_count > __SIZE_MAX__ / scope_.words ||
        scope_.forbidden_count > __SIZE_MAX__ / scope_.words)
      return fail(err_, errc::invalid_graph, scope_.words, "invalid refinement scope extent");
    buffer<region> proposed{memory_, true};
    buffer<uint64_t> order{memory_, true};
    if (!work_.take(scope_.required_count) || !proposed.resize(scope_.required_count, err_) ||
        !order.resize(scope_.required_count, err_)) return false;
    for (size_t i = 0; i < scope_.required_count; ++i) {
      auto& row = proposed[i];
      row.set = scope_.required + i * scope_.words;
      if (!named_cut(row.set, row.taxa)) return false;
      order[i] = i;
    }
    for (size_t i = 0; i < scope_.forbidden_count; ++i) {
      size_t taxa{};
      if (!named_cut(scope_.forbidden + i * scope_.words, taxa)) return false;
    }
    order_context context{proposed.data(), work_};
    if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare_region,
                                         &context, {&work_, charge_swap})) return false;
    for (const auto i : order) {
      if (!work_.take()) return false;
      const auto& trial = proposed[i];
      bool duplicate = false;
      for (size_t j = regions_.size(); j && regions_[j - 1].taxa == trial.taxa; --j) {
        bool common{}, outside{};
        if (!compare(trial.set, regions_[j - 1].set, common, outside)) return false;
        if (!outside) { duplicate = true; break; }
      }
      if (!duplicate && !regions_.push(trial, err_)) return false;
    }
    const size_t root = regions_.size();
    if (!regions_.push({nullptr, size_t(input_.leaves)}, err_)) return false;
    for (size_t i = 0; i < root; ++i) {
      auto& cell = regions_[i];
      cell.parent = root;
      for (size_t j = i + 1; j < root; ++j) {
        bool common{}, outside{};
        if (!compare(cell.set, regions_[j].set, common, outside)) return false;
        if (!common) continue;
        if (outside) return empty_scope();
        if (cell.parent == root) cell.parent = j;
      }
      ++regions_[cell.parent].arity;
    }
    for (size_t i = 0; i < scope_.forbidden_count; ++i) {
      const auto* banned = scope_.forbidden + i * scope_.words;
      for (size_t r = 0; r < root; ++r) {
        bool common{}, missing{}, excess{};
        if (!compare(banned, regions_[r].set, common, excess)) return false;
        if (excess) continue;
        if (!compare(regions_[r].set, banned, common, missing)) return false;
        if (!missing) return empty_scope();
      }
    }
    const size_t tips = size_t(input_.leaves);
    buffer<size_t> owners{memory_, true};
    if (!work_.take(tips) || !owners.resize(tips, err_)) return false;
    for (size_t rank = 0; rank < tips; ++rank) {
      if (!work_.take()) return false;
      size_t owner = 0;
      for (; owner < root; ++owner) {
        if (!work_.take()) return false;
        if (contains_rank(regions_[owner].set, rank)) break;
      }
      owners[rank] = owner;
      ++regions_[owner].arity;
    }
    size_t pieces = 0;
    size_t internals = tips;
    uint64_t possible = 1;
    bool count_available = true;
    for (auto& cell : regions_) {
      if (!work_.take()) return false;
      if (cell.arity < (tips == 1 ? 1 : 2) ||
          pieces > __SIZE_MAX__ - cell.arity || internals > __SIZE_MAX__ - (cell.arity - 1))
        return fail(err_, errc::invalid_graph, cell.arity, "inconsistent refinement scaffold arity");
      cell.piece_begin = pieces;
      cell.internal_begin = internals;
      pieces += cell.arity;
      internals += cell.arity - 1;
      if (cell.arity > report_.maximum_arity) report_.maximum_arity = cell.arity;
      if (!count_available) continue;
      // Inserting the next child on any existing edge or the stem gives
      // 2k-1 choices when the current local tree has k children.
      for (size_t k = 1; k < cell.arity; ++k) {
        if (!work_.take()) return false;
        if (!checked_mul(cell.alternatives, 2 * k - 1, cell.alternatives)) {
          count_available = false;
          break;
        }
      }
      if (count_available && !checked_mul(possible, cell.alternatives, possible))
        count_available = false;
    }
    if (internals != 2 * tips - 1)
      return fail(err_, errc::invalid_graph, internals, "refinement scaffold is not a rooted hierarchy");
    // A representable product of binary-refinement counts bounds the
    // arity below 64. Local unions can therefore use one mask word.
    if (!count_available) return true;
    if (!work_.take(pieces) || !pieces_.resize(pieces, err_)) return false;
    const auto append = [&](size_t owner, piece item) noexcept {
      auto& region = regions_[owner];
      pieces_[region.piece_begin + region.appended++] = item;
    };
    for (size_t i = 0; i < root; ++i) append(regions_[i].parent, {i, true});
    for (size_t i = 0; i < tips; ++i) append(owners[i], {i, false});
    report_.possible_available = true;
    report_.possible = possible;
    return true;
  }

  bool make_prohibited_subsets() noexcept {
    for (size_t i = 0; i < scope_.forbidden_count; ++i) {
      const auto* row = scope_.forbidden + i * scope_.words;
      // The first ancestor covers the cut because regions are sorted by size.
      size_t owner = 0;
      for (; owner + 1 < regions_.size(); ++owner) {
        bool common{}, outside{};
        if (!compare(row, regions_[owner].set, common, outside)) return false;
        if (!outside) break;
      }
      auto& cell = regions_[owner];
      uint64_t mask = 0;
      bool possible = true;
      for (size_t j = 0; j < cell.arity; ++j) {
        if (!work_.take()) return false;
        const auto& child = pieces_[cell.piece_begin + j];
        bool common{}, outside{};
        if (child.subregion) {
          if (!compare(regions_[child.id].set, row, common, outside)) return false;
        } else {
          common = contains_rank(row, child.id);
        }
        // A cut crossing a compulsory child already cannot occur.
        if (common && outside) { possible = false; break; }
        if (common) mask |= uint64_t{1} << j;
      }
      if (possible) {
        if (!prohibited_.push({cell.first_forbidden, mask}, err_)) return false;
        cell.first_forbidden = prohibited_.size() - 1;
      }
    }
    return true;
  }

  size_t piece_node(piece item) const noexcept {
    if (!item.subregion) return item.id;
    const auto& cell = regions_[item.id];
    return cell.internal_begin + cell.arity - 2;
  }

  bool make_refinement(size_t index, uint64_t number, bool& allowed) noexcept {
    const auto& cell = regions_[index];
    const size_t count = cell.arity;
    if (!work_.take(count * 8)) return false;
    if (count == 1) return true;
    size_t root = 0;
    local_[0].parent = no_node;
    for (size_t added = 1; added < count; ++added) {
      const size_t choices = 2 * added - 1;
      const auto digit = size_t(number % choices);
      number /= choices;
      const auto chosen = digit < added ? digit : count + digit - added;
      const auto joint = count + added - 1;
      const auto parent = local_[chosen].parent;
      local_[joint] = {{chosen, added}, parent, 0, 0};
      local_[chosen].parent = joint;
      local_[added].parent = joint;
      if (parent == no_node) root = joint;
      else if (local_[parent].children.left == chosen) local_[parent].children.left = joint;
      else local_[parent].children.right = joint;
    }
    walk_[0] = root;
    size_t used = 1;
    for (size_t at = 0; at < used; ++at) {
      const auto children = local_[walk_[at]].children;
      if (children.left >= count) walk_[used++] = children.left;
      if (children.right >= count) walk_[used++] = children.right;
    }
    for (size_t at = 0; at < count; ++at) {
      local_[at].output = piece_node(pieces_[cell.piece_begin + at]);
      local_[at].parts = uint64_t{1} << at;
    }
    size_t next = cell.internal_begin;
    while (used) {
      auto& entry = local_[walk_[--used]];
      const auto& left = local_[entry.children.left];
      const auto& right = local_[entry.children.right];
      entry.parts = left.parts | right.parts;
      for (auto banned = cell.first_forbidden; banned != no_node; banned = prohibited_[banned].next) {
        if (!work_.take()) return false;
        if (prohibited_[banned].pieces == entry.parts) {
          allowed = false;
          return true;
        }
      }
      entry.output = next++;
      tree_[entry.output - size_t(input_.leaves)] = {left.output, right.output};
    }
    return true;
  }

  bool leaf_state(const topology_bound_column& column, size_t rank, uint8_t& state) noexcept {
    size_t first = 0, last = column.size;
    while (first < last) {
      if (!work_.take()) return false;
      const auto mid = first + (last - first) / 2;
      if (column.deviations[mid].leaf < rank) first = mid + 1;
      else last = mid;
    }
    state = first < column.size && column.deviations[first].leaf == rank ?
        column.deviations[first].mask : column.reference_mask;
    return true;
  }

  uint64_t score_forks(size_t first, size_t end) noexcept {
    const size_t tips = size_t(input_.leaves);
    uint64_t cost = 0;
    for (size_t output = first; output < end; ++output) {
      const auto& joint = tree_[output - tips];
      const auto left = states_[joint.left];
      const auto right = states_[joint.right];
      const auto common = uint8_t(left & right);
      states_[output] = common ? common : uint8_t(left | right);
      cost += !common;
    }
    return cost;
  }

  bool score_region(size_t index) noexcept {
    auto& cell = regions_[index];
    const auto columns = active_.size();
    const auto* children = pieces_.data() + cell.piece_begin;
    const auto output = cell.internal_begin + cell.arity - 2;
    uint64_t inside = 0;
    if (!work_.take(cell.arity)) return false;
    for (size_t at = 0; at < cell.arity; ++at) {
      const auto child = children[at];
      if (child.subregion && !checked_add(inside, regions_[child.id].inside, inside))
        return fail(err_, errc::overflow, index, "refinement inside score overflow");
    }
    for (size_t i = 0; i < columns; ++i) {
      if (!work_.take(2 * cell.arity)) return false;
      const auto& column = input_.columns[active_[i]];
      for (size_t at = 0; at < cell.arity; ++at) {
        const auto child = children[at];
        auto& state = states_[piece_node(child)];
        if (child.subregion) state = responses_[child.id * columns + i];
        else if (!leaf_state(column, child.id, state)) return false;
      }
      auto cost = score_forks(cell.internal_begin, output + 1);
      if (cell.parent == no_node) cost += !(states_[output] & column.reference_mask);
      else responses_[index * columns + i] = states_[output];
      if (!checked_add(inside, cost, inside))
        return fail(err_, errc::overflow, active_[i] + 1, "refinement inside score overflow");
    }
    cell.inside = inside;
    cell.dirty = false;
    if (cell.parent != no_node) regions_[cell.parent].dirty = true;
    return true;
  }

  bool compose_score(uint64_t& total) noexcept {
    if (!work_.take(regions_.size())) return false;
    // Every region has one chosen refinement across the entire column set.
    // Region inside costs add and the per-column masks price new edges.
    for (size_t i = 0; i < regions_.size(); ++i)
      if (regions_[i].dirty && !score_region(i)) return false;
    total = regions_[regions_.size() - 1].inside;
    return true;
  }

  bool score_tree(uint64_t& total) noexcept {
    if (!work_.take()) return false;
    const size_t tips = size_t(input_.leaves);
    for (const auto site : active_) {
      const auto& column = input_.columns[site];
      if (!work_.take(states_.size()) || !work_.take(column.size)) return false;
      for (size_t leaf = 0; leaf < tips; ++leaf) states_[leaf] = column.reference_mask;
      for (size_t i = 0; i < column.size; ++i) {
        const auto& entry = column.deviations[i];
        states_[entry.leaf] = entry.mask;
      }
      auto cost = score_forks(tips, states_.size());
      // For a rooted binary tree, each exact Fitch set is the complete
      // minimizing state set. Connecting it to the fixed UA costs one
      // change precisely when the reference is absent from that set.
      cost += !(states_[states_.size() - 1] & column.reference_mask);
      if (!checked_add(total, cost, total))
        return fail(err_, errc::overflow, site + 1, "refinement score overflow");
    }
    return true;
  }
};

} // namespace

bool prove_topology_refinements(topology_bound_input input, topology_refinement_scope scope,
                               uint64_t target, memory_budget& memory, topology_bound_meter& work,
                               topology_refinement_report& report, error& err) noexcept {
  report = {};
  refinement_search search{input, scope, target, memory, work, report, err};
  return search.run();
}

bool topology_refinement_site_masks(topology_bound_input input, const uint64_t* sites, size_t count,
                                    memory_budget& memory, topology_bound_meter& work,
                                    buffer<uint64_t>& result, error& err) noexcept {
  result.clear();
  if (!work.take(0) || !valid_basis(input, err)) return false;
  const size_t words = size_t(input.leaves / 64) + 1;
  uint64_t cells{};
  if ((count && !sites) || !checked_mul(count, words, cells) || cells > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, count, "invalid refinement site list");
  buffer<uint64_t> rows{memory, true};
  if (!work.take(cells) || !rows.resize(size_t(cells), err)) return false;
  for (size_t i = 0; i < count; ++i) {
    const auto site = sites[i];
    if (!site || site > input.sites)
      return fail(err, errc::invalid_graph, site, "refinement cut site is out of range");
    if (!valid_column(input, size_t(site - 1), work, err)) return false;
    const auto& column = input.columns[site - 1];
    uint8_t states = column.reference_mask;
    size_t non_reference = 0;
    for (size_t j = 0; j < column.size; ++j) {
      const auto& entry = column.deviations[j];
      if (entry.mask == column.reference_mask) continue;
      states |= entry.mask;
      ++non_reference;
      rows[i * words + size_t(entry.leaf / 64)] |= uint64_t{1} << (entry.leaf % 64);
    }
    if (__builtin_popcount(unsigned(states)) != 2 || non_reference < 2 || non_reference >= input.leaves)
      return fail(err, errc::invalid_graph, site, "refinement cut site is not a nontrivial binary split");
  }
  result = static_cast<buffer<uint64_t>&&>(rows);
  return true;
}

} // namespace matsen::topology_certify_detail
