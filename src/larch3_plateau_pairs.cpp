#include <ogi/string_view.hpp>
#include <ogi/magic/cstddef.hpp>
#include "larch3_plateau_pairs.hpp"
#include <ogi_phylo/native_witness.hpp>
#include <ogi/sort.hpp>

namespace ogi_phylo::plateau_detail {
namespace {
constexpr uint8_t bases[]{1, 2, 4, 8};
constexpr uint64_t max_reference = __INT32_MAX__;

bool valid_text(const graph& g, text_ref text) noexcept {
  return text.offset <= g.strings.size() && text.size <= g.strings.size() - text.offset;
}
int compare_text(const graph& g, text_ref a, text_ref b) noexcept {
  const auto common = a.size < b.size ? a.size : b.size;
  for (uint64_t i = 0; i < common; ++i) {
    const auto x = g.strings[a.offset + i], y = g.strings[b.offset + i];
    if (x != y) return x < y ? -1 : 1;
  }
  return a.size == b.size ? 0 : a.size < b.size ? -1 : 1;
}
}

bool meter::take(uint64_t amount) noexcept {
  if (amount > limit - spent) {
    stop = "work_cap";
    return fail(problem, errc::resource_limit, spent, "plateau producer work exhausted");
  }
  if (!amount || spent >= next_check || amount >= next_check - spent) {
    if (cancellation.stop_requested()) {
      stop = "cancelled";
      return fail(problem, errc::resource_limit, spent, "plateau producer cancelled");
    }
    if (deadline && clock_ns() >= deadline) {
      stop = "search_time_cap";
      return fail(problem, errc::resource_limit, spent, "plateau producer deadline reached");
    }
    next_check = spent + (spent <= none - 256 ? 256 : none - spent);
  }
  spent += amount;
  return true;
}

uint8_t tree::reference(int32_t site) const noexcept {
  switch (input->strings[input->reference_sequence.offset + uint64_t(site - 1)]) {
    case 'A': case 'a': return 1;
    case 'C': case 'c': return 2;
    case 'G': case 'g': return 4;
    case 'T': case 't': return 8;
    default: return 0;
  }
}
uint64_t tree::degree(uint64_t id) const noexcept { return input->nodes[id].outgoing_count; }
uint64_t tree::child(uint64_t id, size_t index) const noexcept {
  return input->edges[input->outgoing[input->nodes[id].outgoing_begin + index]].child;
}

bool tree::initialize(const graph& g, meter& work) noexcept {
  auto& err = work.problem;
  if (input || !g.finalized || !g.memory || g.root >= g.nodes.size() ||
      g.nodes[g.root].kind != node_kind::ua || g.nodes[g.root].outgoing_count != 1 ||
      g.nodes[g.root].genome.id || g.nodes[g.root].genome.count || g.edges.size() != g.nodes.size() - 1 ||
      !valid_text(g, g.reference_id) || !valid_text(g, g.reference_sequence) ||
      !g.reference_sequence.size || g.reference_sequence.size > max_reference)
    return fail(err, errc::invalid_graph, 0, "plateau producer requires a checked ordinary reference TREE");
  input = &g;
  ua = g.root;
  root = child(ua, 0);
  if (!work.take(0) || !parents.resize(g.nodes.size(), err) || !leaf_rows.resize(g.nodes.size(), err)) return false;
  for (auto& parent : parents) parent = none;
  parents[ua] = ua;
  buffer<uint64_t> pending{memory, true}, costs{memory, true};
  buffer<text_ref> names{memory, true};
  if (!costs.resize(size_t(g.reference_sequence.size), err) || !pending.push(ua, err)) return false;
  for (uint64_t site = 1; site <= g.reference_sequence.size; ++site)
    if (!reference(int32_t(site))) return fail(err, errc::unsupported, site, "plateau producer requires a concrete reference");
  while (!pending.empty()) {
    const auto id = pending[pending.size() - 1];
    pending.pop();
    if (!work.take() || !order.push(id, err)) return false;
    const auto& n = g.nodes[id];
    ++tree_events;
    if (id != ua) {
      if (n.incoming_count != 1) return fail(err, errc::invalid_graph, id, "plateau witness repeats a child");
      const auto& e = g.edges[g.incoming[n.incoming_begin]];
      if (e.parent != parents[id]) return fail(err, errc::invalid_graph, id, "plateau witness parent differs");
      // Score concrete endpoint differences. A checked chart materialization
      // can retain observation records on terminal edges alongside transitions.
      genome_difference_cursor cursor{};
      if (!g.genome_storage.begin_difference(g.nodes[e.parent].genome, n.genome, cursor, err)) return false;
      genome_difference difference{};
      uint64_t changes{};
      while (g.genome_storage.next_difference(cursor, difference)) {
        if (!work.take()) return false;
        if (difference.position <= 0 || uint64_t(difference.position) > g.reference_sequence.size)
          return fail(err, errc::invalid_graph, id, "plateau witness has an out-of-range original endpoint difference");
        ++costs[size_t(difference.position - 1)];
        ++changes;
        ++tree_events;
      }
      if (!checked_add(total, changes, total)) return fail(err, errc::overflow, id, "plateau witness score overflows");
      if (id == root) actual_ua = changes;
    }
    for (size_t j = size_t(degree(id)); j; --j) {
      const auto edge = g.outgoing[n.outgoing_begin + j - 1];
      if (g.edges[edge].clade != j - 1)
        return fail(err, errc::invalid_graph, id, "plateau witness contains alternative clade edges");
      const auto c = child(id, j - 1);
      if (c >= parents.size() || parents[c] != none)
        return fail(err, errc::invalid_graph, c, "plateau witness is cyclic or has multiple parents");
      parents[c] = id;
      if (!pending.push(c, err)) return false;
    }
    if (n.kind != node_kind::leaf) continue;
    if (!n.sample_count && !n.compat_sample_present)
      return fail(err, errc::invalid_graph, id, "plateau witness needs named terminal observations");
    const auto add_name = [&](text_ref name) noexcept {
      if (!name.size || !valid_text(g, name)) return fail(err, errc::invalid_graph, id, "plateau witness has invalid terminal name");
      return names.push(name, err);
    };
    if (!n.sample_count && !add_name(n.compat_sample)) return false;
    for (uint64_t j = 0; j < n.sample_count; ++j) if (!add_name(g.samples[n.samples_begin + j])) return false;
    if (!work.take(n.genome.count)) return false;
    const auto first = leaf_masks.size();
    auto cursor = g.genome_storage.begin(n.genome);
    genome_entry entry{};
    while (g.genome_storage.next(cursor, entry)) {
      if (entry.position <= 0 || uint64_t(entry.position) > g.reference_sequence.size || entry.base < 0 || entry.base > 3)
        return fail(err, errc::invalid_graph, id, "plateau witness has an invalid original terminal observation");
      if (!leaf_masks.push({entry.position, bases[entry.base]}, err)) return false;
    }
    if (leaf_masks.size() - first != n.genome.count)
      return fail(err, errc::invalid_graph, id, "plateau witness terminal extent differs");
    leaf_rows[id] = {first, size_t(n.genome.count)};
    tip_cells += n.genome.count;
  }
  if (order.size() != g.nodes.size()) return fail(err, errc::invalid_graph, 0, "plateau witness is disconnected");
  if (names.size() > 1) ogi::sort(names.begin(), names.end(), [&](text_ref a, text_ref b) { return compare_text(g, a, b) < 0; });
  for (size_t i = 1; i < names.size(); ++i)
    if (!compare_text(g, names[i - 1], names[i])) return fail(err, errc::invalid_graph, i, "plateau witness repeats an original terminal name");
  named_observations = names.size();
  for (size_t i = 0; i < costs.size(); ++i)
    if (costs[i] && !original_costs.push({int32_t(i + 1), costs[i]}, err)) return false;
  return work.take(0);
}

bool publish(const tree& source, const buffer<layout_node>& layouts, const buffer<uint64_t>& children,
    const buffer<connector>& connectors, graph& output, const load_options& options, memory_budget& scratch,
    memory_budget& staging, fitch_options algorithm, meter& work, uint64_t& total, uint64_t& ua) noexcept {
  auto& err = work.problem;
  if (!source.input || !options.memory || source.input->memory == options.memory || &scratch == options.memory ||
      &staging == options.memory || &scratch == &staging || &scratch == source.input->memory ||
      &staging == source.input->memory || output.memory || output.finalized || connectors.empty() ||
      options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count)
    return fail(err, errc::invalid_graph, 0, "plateau publication requires fresh distinct ordinary TREE ownership");
  const auto& witness = *source.input;
  buffer<uint64_t> replacements{scratch, true}, begin{scratch, true}, end{scratch, true};
  buffer<uint8_t> seen{scratch, true}, layout_seen{scratch, true};
  struct item { uint64_t id{}, parent{}, clade{}, carrier{none}; bool synthetic{}; };
  buffer<item> order{scratch, true};
  const auto nodes = witness.nodes.size();
  if (!replacements.resize(nodes, err) || !begin.resize(nodes, err) || !end.resize(nodes, err) ||
      !seen.resize(nodes, err) || !layout_seen.resize(layouts.size(), err)) return false;
  for (auto& rep : replacements) rep = none;
  for (size_t i = 0; i < source.order.size(); ++i) {
    if (!work.take()) return false;
    const auto id = source.order[i];
    begin[id] = i;
    end[id] = i + 1;
  }
  for (size_t i = source.order.size(); i > 1; --i) {
    const auto id = source.order[i - 1], p = source.parents[id];
    if (end[id] > end[p]) end[p] = end[id];
  }
  for (const auto& entry : connectors) {
    if (!work.take()) return false;
    if (entry.carrier >= nodes || entry.carrier == source.ua || source.degree(entry.carrier) < 2 ||
        replacements[entry.carrier] != none || entry.root >= layouts.size() ||
        layouts[entry.root].atom != none || layouts[entry.root].count < 2)
      return fail(err, errc::invalid_graph, entry.carrier, "plateau publication has an invalid replacement connector");
    replacements[entry.carrier] = entry.root;
  }
  if (!order.push({source.ua, none, 0}, err)) return false;
  uint64_t observations{}, replaced{};
  const auto add = [&](item next) noexcept {
    if (order.size() >= options.max_nodes || order.size() > options.max_edges)
      return fail(err, errc::resource_limit, order.size(), "plateau publication topology exceeds its node or edge cap");
    return order.push(next, err);
  };
  const auto append_layout = [&](uint64_t id, uint64_t at, uint64_t carrier) noexcept {
    if (id >= layouts.size() || layout_seen[id])
      return fail(err, errc::invalid_graph, id, "plateau connector repeats an invalid layout node");
    layout_seen[id] = 1;
    const auto& group = layouts[id];
    if (group.atom != none || group.count < 2 || group.first > children.size() || group.count > children.size() - group.first)
      return fail(err, errc::invalid_graph, id, "plateau connector does not have a valid branching layout");
    for (size_t j = 0; j < group.count; ++j) {
      if (!work.take()) return false;
      const auto child = children[group.first + j];
      if (child >= layouts.size()) return fail(err, errc::invalid_graph, child, "plateau connector child is absent");
      const auto& branch = layouts[child];
      if (branch.atom == none) {
        if (!add({child, at, j, carrier, true})) return false;
      } else {
        if (layout_seen[child] || branch.count || branch.atom >= nodes || begin[branch.atom] <= begin[carrier] || begin[branch.atom] >= end[carrier])
          return fail(err, errc::invalid_graph, child, "plateau connector crosses the original carrier boundary");
        layout_seen[child] = 1;
        if (!add({branch.atom, at, j})) return false;
      }
    }
    return true;
  };
  for (size_t at = 0; at < order.size(); ++at) {
    if (!work.take()) return false;
    const auto item = order[at];
    if (item.synthetic) {
      if (!append_layout(item.id, at, item.carrier)) return false;
      continue;
    }
    const auto id = item.id;
    if (seen[id]) return fail(err, errc::invalid_graph, id, "plateau connector repeats a whole TREE node");
    seen[id] = 1;
    if (witness.nodes[id].kind == node_kind::leaf) {
      if (!checked_add(observations, source.leaf_rows[id].count, observations))
        return fail(err, errc::overflow, id, "plateau publication observation count overflows");
    }
    if (replacements[id] != none) {
      ++replaced;
      if (!append_layout(replacements[id], at, id)) return false;
      continue;
    }
    for (size_t j = 0; j < source.degree(id); ++j)
      if (!work.take() || !add({source.child(id, j), at, j})) return false;
  }
  if (replaced != connectors.size()) return fail(err, errc::invalid_graph, replaced, "plateau connector drops another replacement");
  for (uint64_t id = 0; id < nodes; ++id)
    if (witness.nodes[id].kind == node_kind::leaf && !seen[id])
      return fail(err, errc::invalid_graph, id, "plateau connector drops an original terminal");
  if (order.size() > uint64_t(__INT64_MAX__)) return fail(err, errc::overflow, order.size(), "plateau publication node IDs overflow");
  const graph_plan plan{order.size(), order.size() - 1, observations, observations, witness.strings.size(),
                        witness.samples.size(), witness.annotations.size()};
  auto raw_options = options;
  raw_options.memory = &staging;
  graph raw;
  if (!work.take(0) || !raw.initialize(plan, raw_options, err)) return false;
  raw.root = 0;
  raw.format = witness.format;
  raw.reference_id = witness.reference_id;
  raw.reference_sequence = witness.reference_sequence;
  for (size_t i = 0; i < raw.strings.size(); ++i) raw.strings[i] = witness.strings[i];
  for (size_t i = 0; i < raw.samples.size(); ++i) raw.samples[i] = witness.samples[i];
  for (size_t i = 0; i < raw.annotations.size(); ++i) raw.annotations[i] = witness.annotations[i];
  uint64_t mutations = 0;
  for (size_t i = 0; i < order.size(); ++i) {
    if (!work.take()) return false;
    const auto item = order[i];
    auto& node = raw.nodes[i];
    node = item.synthetic ? ogi_phylo::node{} : witness.nodes[item.id];
    node.source_id = int64_t(i);
    node.genome = {};
    node.outgoing_begin = node.outgoing_count = node.incoming_begin = node.incoming_count = 0;
    if (!i) continue;
    auto& edge = raw.edges[i - 1];
    edge = {.source_id = int64_t(i - 1), .parent = item.parent, .child = i, .clade = item.clade,
            .mutation_begin = mutations, .weight = 1};
    if (node.kind != node_kind::leaf) continue;
    const auto row = source.leaf_rows[item.id];
    if (!work.take(row.count)) return false;
    for (size_t j = 0; j < row.count; ++j) {
      const auto entry = source.leaf_masks[row.begin + j];
      const int32_t ref = __builtin_ctz(unsigned(source.reference(entry.site)));
      raw.mutations[mutations] = {.position = entry.site, .parent = ref, .reference = ref, .has_reference = true,
                                  .alleles_begin = mutations, .allele_count = 1};
      raw.alleles[mutations++] = __builtin_ctz(unsigned(entry.mask));
      ++edge.mutation_count;
    }
  }
  if (mutations != observations) return fail(err, errc::invalid_graph, mutations, "plateau publication observation plan changed");
  if (!work.take(0) || !finalize_graph(raw, raw_options, err)) return false;
  auto query = options;
  query.memory = &scratch;
  tree_fitch independent;
  if (!independent.initialize(raw, query, err) || !work.take(0)) return false;
  const auto fit_cap = (work.limit - work.spent) / 3;
  if (algorithm.max_node_site_work > fit_cap) algorithm.max_node_site_work = fit_cap;
  fitch_metrics assignment{};
  fitch_validation_metrics verified{};
  const bool assigned = independent.reassign(output, options, algorithm, assignment, err);
  if (!work.take(assignment.node_site_cells) || !assigned || !work.take(0)) return false;
  const bool valid = independent.verify(output, query, algorithm, err, &verified);
  if (!work.take(verified.node_site_cells) || !valid || !work.take(0)) return false;
  if (!native_tree_records(output, total, ua, err) || !check_native_observations(witness, output, scratch, err)) return false;
  if (total != assignment.score || ua != assignment.ua_score || total != verified.score || ua != verified.ua_score)
    return fail(err, errc::invalid_graph, total, "plateau candidate assignment, verifier and literal TOTAL/UA disagree");
  return work.take(0);
}

namespace {
constexpr size_t max_atoms = 48;
constexpr size_t joint_atoms = 6;
constexpr uint64_t joint_scope_work = 140'000;

struct rung { size_t width{}, debit{}, quota{}, opened{}; };
constexpr rung rungs[]{{24, 3, 8, 1}, {32, 5, 24, 1}, {48, 8, __SIZE_MAX__, 1}, {36, 8, 24, 2}};

unsigned bits(unsigned value) noexcept { return unsigned(__builtin_popcount(value)); }
unsigned first_bit(unsigned value) noexcept { return unsigned(__builtin_ctz(value)); }

struct connector_shape {
  // Atom IDs occupy [0, atoms); other IDs own ordered branches. At most
  // 2*atoms-1 nodes and 2*atoms-2 arcs exist because connectors cannot be unary.
  uint8_t atoms{}, nodes{}, arcs{}, root{};
  uint8_t first[2 * max_atoms - 1]{}, count[2 * max_atoms - 1]{}, children[2 * max_atoms - 2]{};
  void initialize(size_t width) noexcept { atoms = nodes = uint8_t(width); }
  uint8_t join(const uint8_t* branches, size_t count) noexcept {
    const auto id = nodes++;
    first[id] = arcs;
    this->count[id] = uint8_t(count);
    for (size_t j = 0; j < count; ++j) children[arcs++] = branches[j];
    return id;
  }
  connector_shape ordered() const noexcept {
    connector_shape output{};
    output.initialize(atoms);
    const auto copy = [&](auto&& recurse, uint8_t id) noexcept -> uint8_t {
      if (id < atoms) return id;
      uint8_t branches[max_atoms]{};
      for (size_t j = 0; j < count[id]; ++j)
        branches[j] = recurse(recurse, children[first[id] + j]);
      return output.join(branches, count[id]);
    };
    output.root = copy(copy, root);
    return output;
  }
};

struct aperture {
  uint64_t carrier{}, first{none}, second{none};
};
struct region {
  uint64_t atoms[max_atoms]{};
  size_t width{};
  connector_shape old{};
};

bool open(const tree& t, aperture choice, region& out, error& err) noexcept {
  const auto count = size_t(t.degree(choice.carrier));
  if (count < 2 || count > max_atoms)
    return fail(err, errc::invalid_graph, choice.carrier, "paid carrier width exceeds its connector layout");
  const auto collect = [&](auto&& recurse, uint64_t node) noexcept -> bool {
    if (node == choice.first || node == choice.second) {
      const auto degree = t.degree(node);
      if (degree < 2 || degree > max_atoms)
        return fail(err, errc::invalid_graph, node, "paid released branch exceeds its connector layout");
      for (size_t j = 0; j < degree; ++j) if (!recurse(recurse, t.child(node, j))) return false;
    } else {
      if (out.width == max_atoms) return fail(err, errc::invalid_graph, node, "paid connector has too many atoms");
      out.atoms[out.width++] = node;
    }
    return true;
  };
  for (size_t j = 0; j < count; ++j) if (!collect(collect, t.child(choice.carrier, j))) return false;
  out.old.initialize(out.width);
  uint8_t next{};
  const auto build = [&](auto&& recurse, uint64_t node) noexcept -> uint8_t {
    if (node != choice.first && node != choice.second) return next++;
    uint8_t children[max_atoms]{};
    const auto count = size_t(t.degree(node));
    for (size_t j = 0; j < count; ++j) children[j] = recurse(recurse, t.child(node, j));
    return out.old.join(children, count);
  };
  uint8_t branches[max_atoms]{};
  for (size_t j = 0; j < count; ++j) branches[j] = build(build, t.child(choice.carrier, j));
  out.old.root = out.old.join(branches, count);
  return true;
}

// A child profile contributes its exact subtree minimum plus one for a
// parent state outside the minimizing mask. Missing original sites carry
// the singleton reference; propagating sparse masks preserves the exact
// recurrence across arbitrary polytomies and exterior paths.
struct profile { uint64_t value{}; row_span row{}; bool done{}; };
class profiles {
  const tree& tree_;
  meter& work_;
  buffer<profile> inside_, outside_, terms_;
  buffer<mask_entry> masks_;
  buffer<uint64_t> pending_;
  struct support { uint64_t stamp{}, occurrences{}, modes[4]{}; };
  buffer<support> support_;
  buffer<int32_t> sites_;
  uint64_t stamp_{};
  bool fold(profile& output) noexcept {
    auto& err = work_.problem;
    if (terms_.size() == 1) { output = terms_[0]; return true; }
    ++stamp_;
    sites_.clear();
    uint64_t value{};
    for (const auto& term : terms_) {
      if (!work_.take(1 + term.row.count)) return false;
      if (!checked_add(value, term.value, value)) return fail(err, errc::overflow, 0, "plateau profile score overflows");
      for (size_t j = 0; j < term.row.count; ++j) {
        const auto entry = masks_[term.row.begin + j];
        auto& counts = support_[size_t(entry.site - 1)];
        if (counts.stamp != stamp_) {
          counts = {.stamp = stamp_};
          if (!sites_.push(entry.site, err)) return false;
        }
        ++counts.occurrences;
        for (size_t b = 0; b < 4; ++b) counts.modes[b] += bool(entry.mask & bases[b]);
      }
    }
    if (sites_.size() > 1) ogi::sort(sites_.begin(), sites_.end());
    const auto begin = masks_.size();
    for (const auto site : sites_) {
      auto& counts = support_[size_t(site - 1)];
      const auto reference = tree_.reference(site);
      counts.modes[first_bit(reference)] += terms_.size() - counts.occurrences;
      uint64_t best{};
      uint8_t mask{};
      for (size_t b = 0; b < 4; ++b) {
        if (counts.modes[b] > best) { mask = 0; best = counts.modes[b]; }
        if (counts.modes[b] == best) mask |= bases[b];
      }
      if (!checked_add(value, terms_.size() - best, value)) return fail(err, errc::overflow, site, "plateau profile site score overflows");
      if (mask != reference && !masks_.push({site, mask}, err)) return false;
    }
    output = {value, {begin, masks_.size() - begin}, true};
    return true;
  }
 public:
  profiles(const tree& t, meter& m) noexcept
      : tree_{t}, work_{m}, inside_{t.memory, true}, outside_{t.memory, true}, terms_{t.memory, true}, masks_{t.memory, true},
        pending_{t.memory, true}, support_{t.memory, true}, sites_{t.memory, true} {}
  bool initialize() noexcept {
    auto& err = work_.problem;
    const auto n = tree_.order.size();
    if (!inside_.resize(n, err) || !outside_.resize(n, err) || !masks_.resize(tree_.leaf_masks.size(), err) ||
        !support_.resize(size_t(tree_.input->reference_sequence.size), err)) return false;
    for (size_t i = 0; i < masks_.size(); ++i) masks_[i] = tree_.leaf_masks[i];
    outside_[tree_.root].done = true;
    for (size_t i = n; i > 1; --i) {
      const auto id = tree_.order[i - 1];
      const auto degree = tree_.degree(id);
      if (!degree) {
        inside_[id] = {0, tree_.leaf_rows[id], true};
        continue;
      }
      terms_.clear();
      for (size_t j = 0; j < degree; ++j) if (!terms_.push(inside_[tree_.child(id, j)], err)) return false;
      if (!fold(inside_[id])) return false;
    }
    const auto complete = inside_[tree_.root];
    uint64_t total = complete.value;
    for (size_t j = 0; j < complete.row.count; ++j) {
      const auto entry = masks_[complete.row.begin + j];
      total += !(entry.mask & tree_.reference(entry.site));
    }
    if (total != tree_.total) return fail(err, errc::invalid_graph, total, "exact sparse recurrence disagrees with checked TREE TOTAL");
    return work_.take(0);
  }
  row_span inside(uint64_t id) const noexcept { return inside_[id].row; }
  const mask_entry& at(size_t index) const noexcept { return masks_[index]; }
  bool exterior(uint64_t id, row_span& output) noexcept {
    auto& err = work_.problem;
    pending_.clear();
    for (auto node = id; !outside_[node].done; node = tree_.parents[node])
      if (!pending_.push(node, err)) return false;
    for (size_t i = pending_.size(); i; --i) {
      const auto node = pending_[i - 1];
      const auto host = tree_.parents[node];
      terms_.clear();
      if (!terms_.push(outside_[host], err)) return false;
      for (size_t j = 0; j < tree_.degree(host); ++j) {
        const auto sibling = tree_.child(host, j);
        if (sibling != node && !terms_.push(inside_[sibling], err)) return false;
      }
      if (!fold(outside_[node])) return false;
    }
    output = outside_[id].row;
    return true;
  }
};

struct original_row {
  int32_t site{};
  uint8_t masks[max_atoms]{}, exterior{}, old{}, flat{}, floor{};
};
unsigned exact_cost(const connector_shape& shape, const original_row& row) noexcept {
  uint8_t replies[2 * max_atoms - 1]{};
  for (size_t i = 0; i < shape.atoms; ++i) replies[i] = row.masks[i];
  unsigned total{};
  for (size_t id = shape.atoms; id < shape.nodes; ++id) {
    uint8_t support[4]{};
    const auto branches = shape.count[id];
    for (size_t j = 0; j < branches; ++j) {
      const auto mask = replies[shape.children[shape.first[id] + j]];
      for (size_t b = 0; b < 4; ++b) support[b] += bool(mask & bases[b]);
    }
    unsigned best{};
    uint8_t mask{};
    for (size_t b = 0; b < 4; ++b) {
      if (support[b] > best) { best = support[b]; mask = 0; }
      if (support[b] == best) mask |= bases[b];
    }
    total += branches - best;
    replies[id] = mask;
  }
  return total + !(replies[shape.root] & row.exterior);
}
unsigned hitting_floor(const original_row& row, size_t width) noexcept {
  for (unsigned count = 1; count <= 4; ++count) {
    for (unsigned subset = 1; subset <= 15; ++subset) {
      if (bits(subset) != count || !(subset & row.exterior)) continue;
      size_t hit{};
      while (hit < width && (subset & row.masks[hit])) ++hit;
      if (hit == width) return count - 1;
    }
  }
  return 4;
}

class region_pricer {
  const tree& tree_;
  profiles& profiles_;
  meter& work_;
  buffer<int32_t> sites_;
  buffer<uint64_t> marks_;
  uint64_t mark_{};
 public:
  buffer<original_row> rows;
  uint64_t debit{};
  int64_t floor_delta{};
  bool eligible{};
  region_pricer(const tree& t, profiles& p, meter& w) noexcept
      : tree_{t}, profiles_{p}, work_{w}, sites_{t.memory, true}, marks_{t.memory, true}, rows{t.memory, true} {}
  bool prepare(const region& r, aperture a, uint64_t debit_cap) noexcept {
    auto& err = work_.problem;
    const auto width = r.width;
    if (width < 2 || width > max_atoms)
      return fail(err, errc::invalid_graph, a.carrier, "paid original-column row has invalid connector width");
    rows.clear();
    sites_.clear();
    debit = 0;
    floor_delta = 0;
    eligible = false;
    if (marks_.empty() && !marks_.resize(size_t(tree_.input->reference_sequence.size), err)) return false;
    ++mark_;
    row_span spans[max_atoms]{};
    size_t positions[max_atoms]{};
    for (size_t j = 0; j < width; ++j) {
      spans[j] = profiles_.inside(r.atoms[j]);
      const auto span = spans[j];
      if (!work_.take(1 + span.count)) return false;
      for (size_t i = 0; i < span.count; ++i) {
        const auto site = profiles_.at(span.begin + i).site;
        if (marks_[size_t(site - 1)] == mark_) continue;
        marks_[size_t(site - 1)] = mark_;
        if (!sites_.push(site, err)) return false;
      }
    }
    if (sites_.size() > 1) ogi::sort(sites_.begin(), sites_.end());
    connector_shape flat{};
    flat.initialize(width);
    uint8_t atoms[max_atoms]{};
    for (size_t i = 0; i < width; ++i) atoms[i] = uint8_t(i);
    flat.root = flat.join(atoms, width);
    row_span exterior{};
    size_t exterior_at{};
    bool loaded_outside{};
    for (const auto site : sites_) {
      if (!work_.take(width)) return false;
      original_row row{.site = site};
      const auto reference = tree_.reference(site);
      uint8_t common = 15;
      for (size_t j = 0; j < width; ++j) {
        const auto span = spans[j];
        auto& at = positions[j];
        while (at < span.count && profiles_.at(span.begin + at).site < site) ++at;
        row.masks[j] = at < span.count && profiles_.at(span.begin + at).site == site ? profiles_.at(span.begin + at).mask : reference;
        common &= row.masks[j];
      }
      // A shared inside state gives every connector the same attachment
      // price (zero if it meets the exterior, one otherwise).
      if (common) continue;
      if (!loaded_outside) {
        if (!profiles_.exterior(a.carrier, exterior)) return false;
        loaded_outside = true;
      }
      while (exterior_at < exterior.count && profiles_.at(exterior.begin + exterior_at).site < site) ++exterior_at;
      row.exterior = exterior_at < exterior.count && profiles_.at(exterior.begin + exterior_at).site == site ?
          profiles_.at(exterior.begin + exterior_at).mask : reference;
      if (!work_.take(2 * width)) return false;
      row.old = uint8_t(exact_cost(r.old, row));
      row.flat = uint8_t(exact_cost(flat, row));
      row.floor = uint8_t(hitting_floor(row, width));
      if (row.floor > row.old || row.old > row.flat)
        return fail(err, errc::invalid_graph, site, "original-column price conflicts with its connector bound");
      debit += row.flat - row.old;
      if (debit > debit_cap) return true;
      floor_delta += int64_t(row.floor) - row.old;
      if (!rows.push(row, err)) return false;
    }
    eligible = floor_delta < 0;
    return true;
  }
  bool quote(const connector_shape& layout, int64_t& delta) noexcept {
    delta = 0;
    for (const auto& row : rows) {
      if (!work_.take(layout.atoms)) return false;
      delta += int64_t(exact_cost(layout, row)) - row.old;
    }
    return true;
  }
};

class product_supports {
 public:
  struct code { uint16_t zero{}, one{}; };
 private:
  meter& work_;
  buffer<uint16_t> layers_;
  row_span layer_rows_[17]{};
  uint16_t neighbors_[16]{};
  code codes_[16][16]{};
  size_t ready_{};
  bool layer(size_t width) noexcept {
    if (ready_ >= width) return true;
    auto& err = work_.problem;
    const auto start = layers_.size();
    if (width == 1) {
      for (unsigned i = 0; i < 16; ++i) if (!layers_.push(uint16_t(1u << i), err)) return false;
    } else {
      uint8_t seen[65536 / 8]{};
      const auto prior = layer_rows_[width - 1];
      for (size_t j = 0; j < prior.count; ++j) {
        const auto subset = layers_[prior.begin + j];
        if (!work_.take(bits(subset))) return false;
        unsigned adjacent{};
        for (unsigned left = subset; left; left &= left - 1) adjacent |= neighbors_[first_bit(left)];
        for (unsigned extension = adjacent & ~subset; extension; extension &= extension - 1) {
          const auto next = unsigned(subset) | (extension & (0u - extension));
          const auto bit = uint8_t(1u << (next % 8));
          if (seen[next / 8] & bit) continue;
          seen[next / 8] |= bit;
          if (!layers_.push(uint16_t(next), err)) return false;
        }
      }
      if (layers_.size() - start > 1) ogi::sort(layers_.data() + start, layers_.end());
    }
    layer_rows_[width] = {start, layers_.size() - start};
    ready_ = width;
    return true;
  }
  connector_shape backtrace(uint16_t subset, unsigned root, const code* labels, size_t count) const noexcept {
    uint8_t assignment[max_atoms]{};
    for (size_t i = 0; i < count; ++i) {
      unsigned supported = subset & labels[i].zero;
      if (!supported) supported = subset & labels[i].one;
      if (!supported) supported = subset;
      assignment[i] = uint8_t((supported & (1u << root)) ? root : first_bit(supported));
    }
    uint8_t order[16]{uint8_t(root)};
    uint16_t children[16]{};
    unsigned unvisited = subset & ~(1u << root);
    size_t count_states = 1;
    for (size_t i = 0; i < count_states; ++i) {
      const auto state = order[i];
      const unsigned adjacent = neighbors_[state] & unvisited;
      unvisited ^= adjacent;
      children[state] = uint16_t(adjacent);
      for (unsigned rest = adjacent; rest; rest &= rest - 1) order[count_states++] = uint8_t(first_bit(rest));
    }
    connector_shape shape{};
    shape.initialize(count);
    constexpr uint8_t empty = 255;
    uint8_t built[16]{};
    for (size_t i = count_states; i; --i) {
      const auto state = order[i - 1];
      uint8_t branches[max_atoms]{};
      size_t size{};
      for (size_t j = 0; j < count; ++j) if (assignment[j] == state) branches[size++] = uint8_t(j);
      for (unsigned rest = children[state]; rest; rest &= rest - 1) {
        const auto branch = built[first_bit(rest)];
        if (branch != empty) branches[size++] = branch;
      }
      built[state] = size >= 2 ? shape.join(branches, size) : size ? branches[0] : empty;
    }
    shape.root = built[root];
    return shape.ordered();
  }
 public:
  product_supports(memory_budget& m, meter& w) noexcept : work_{w}, layers_{m, true} {
    for (unsigned i = 0; i < 16; ++i) {
      for (unsigned j = 0; j < 16; ++j) {
        if (unsigned(i / 4 != j / 4) + unsigned(i % 4 != j % 4) == 1)
          neighbors_[i] |= uint16_t(1u << j);
      }
    }
    for (unsigned first = 1; first < 16; ++first) {
      for (unsigned second = 1; second < 16; ++second) {
        auto& term = codes_[first][second];
        for (unsigned j = 0; j < 16; ++j) {
          const bool a = first & (1u << (j / 4)), b = second & (1u << (j % 4));
          if (a && b) term.zero |= uint16_t(1u << j);
          if (a || b) term.one |= uint16_t(1u << j);
        }
      }
    }
  }
  bool propose(const original_row& a, const original_row& b, size_t width, size_t backtraces,
               connector_shape (&result)[3], size_t& count) noexcept {
    if (width < 2 || width > max_atoms || !backtraces || backtraces > 3)
      return fail(work_.problem, errc::invalid_graph, width, "paid product support has invalid bounds");
    code labels[max_atoms]{};
    struct weighted { code value{}; unsigned weight{}; };
    weighted rows[max_atoms]{};
    uint8_t code_index[256]{};
    size_t row_count{};
    for (size_t i = 0; i < width; ++i) {
      const auto key = unsigned(a.masks[i]) * 16 + b.masks[i];
      labels[i] = codes_[a.masks[i]][b.masks[i]];
      if (!code_index[key]) {
        code_index[key] = uint8_t(++row_count);
        rows[row_count - 1].value = labels[i];
      }
      ++rows[code_index[key] - 1].weight;
    }
    const auto exterior = codes_[a.exterior][b.exterior].zero;
    uint16_t minima[3]{};
    size_t best = 2 * width + 1;
    count = 0;
    for (size_t states = 1; states <= 16 && states - 1 <= best; ++states) {
      if (!layer(states)) return false;
      const auto row = layer_rows_[states];
      for (size_t j = 0; j < row.count; ++j) {
        if (!work_.take()) return false;
        const auto subset = layers_[row.begin + j];
        if (!(subset & exterior)) continue;
        if (!work_.take(row_count)) return false;
        size_t price = states - 1;
        for (size_t i = 0; i < row_count; ++i)
          price += rows[i].weight * (unsigned(!(subset & rows[i].value.zero)) + unsigned(!(subset & rows[i].value.one)));
        if (price < best) { best = price; count = 0; }
        if (price == best && count < backtraces) minima[count++] = subset;
      }
      if (states - 1 == best) break;
    }
    for (size_t i = 0; i < count; ++i)
      result[i] = backtrace(minima[i], first_bit(minima[i] & exterior), labels, width);
    return true;
  }
};

// Enumerate unordered rooted binary topologies in the same split order as
// the pair reference. Every split keeps the least atom on its left.
class binary_layouts {
  struct recipe { size_t left{}, right{}; };
  meter& work_;
  buffer<recipe> recipes_;
  row_span partitions_[1u << joint_atoms]{};
  bool prepare(unsigned leaves) noexcept {
    if (partitions_[leaves].count) return true;
    auto& err = work_.problem;
    for (unsigned left = 1; left < leaves; ++left) {
      if (!(left & (leaves & (0u - leaves))) || (left & ~leaves)) continue;
      const auto right = leaves ^ left;
      if (!prepare(left) || !prepare(right)) return false;
    }
    const auto start = recipes_.size();
    for (unsigned left = 1; left < leaves; ++left) {
      if (!(left & (leaves & (0u - leaves))) || (left & ~leaves)) continue;
      if (!work_.take()) return false;
      const auto a = partitions_[left], b = partitions_[leaves ^ left];
      for (size_t i = 0; i < a.count; ++i) {
        for (size_t j = 0; j < b.count; ++j) {
          if (!work_.take() || !recipes_.push({a.begin + i, b.begin + j}, err)) return false;
        }
      }
    }
    partitions_[leaves] = {start, recipes_.size() - start};
    return true;
  }
  uint8_t materialize(size_t index, connector_shape& shape) const noexcept {
    if (index < joint_atoms) return uint8_t(index);
    const auto joined = recipes_[index];
    uint8_t kids[] = {materialize(joined.left, shape), materialize(joined.right, shape)};
    return shape.join(kids, 2);
  }
 public:
  binary_layouts(memory_budget& m, meter& w) noexcept : work_{w}, recipes_{m, true} {}
  bool list(size_t width, row_span& output) noexcept {
    if (width < 2 || width > joint_atoms)
      return fail(work_.problem, errc::invalid_graph, width, "paid binary layout width is outside its declared scope");
    if (recipes_.empty()) {
      if (!recipes_.resize(joint_atoms, work_.problem)) return false;
      for (size_t i = 0; i < joint_atoms; ++i) partitions_[1u << i] = {i, 1};
    }
    const auto leaves = (1u << width) - 1;
    if (!prepare(leaves)) return false;
    output = partitions_[leaves];
    return true;
  }
  connector_shape shape(size_t recipe, size_t width) const noexcept {
    connector_shape shape{};
    shape.initialize(width);
    shape.root = materialize(recipe, shape);
    return shape;
  }
};

uint64_t joint_work(size_t width, size_t originals) noexcept {
  uint64_t topologies = 1;
  for (size_t count = 3; count <= width; ++count) topologies *= 2 * count - 3;
  return topologies * (1 + width * originals);
}

template <class Visit>
bool for_apertures(const tree& tree, size_t width, size_t opened, Visit&& visit) noexcept {
  for (const auto host : tree.order) {
    const auto count = tree.degree(host);
    if (host == tree.ua || count < 2 || count >= width) continue;
    if (opened == 1) {
      for (size_t j = 0; j < count; ++j) {
        const auto first = tree.child(host, j);
        const auto degree = tree.degree(first);
        if (degree >= 2 && degree - 1 <= width - count && !visit(aperture{host, first})) return false;
      }
      continue;
    }
    for (size_t j = 0; j < count; ++j) {
      const auto first = tree.child(host, j);
      const auto degree = tree.degree(first);
      if (degree < 2 || degree > width - count) continue;
      for (size_t k = j + 1; k < count; ++k) {
        const auto second = tree.child(host, k);
        const auto branch = tree.degree(second);
        if (branch >= 2 && branch - 1 <= width - count - (degree - 1) && !visit(aperture{host, first, second})) return false;
      }
    }
    for (size_t j = 0; j < count; ++j) {
      const auto first = tree.child(host, j);
      const auto degree = tree.degree(first);
      if (degree < 2 || degree > width - count) continue;
      for (size_t k = 0; k < degree; ++k) {
        const auto second = tree.child(first, k);
        const auto branch = tree.degree(second);
        if (branch >= 2 && branch - 1 <= width - count - (degree - 1) && !visit(aperture{host, first, second})) return false;
      }
    }
  }
  return true;
}

struct winner {
  aperture location{};
  region space{};
  connector_shape shape{};
  int64_t delta{};
  size_t active{};
  uint64_t debit{}, rung{};
  int32_t first_original{}, second_original{};
};
struct row_pair { uint32_t first{}, second{}; };

bool search(const tree& tree, const pair_policy& policy, meter& work, pair_report& report, winner& best) noexcept {
  profiles contexts{tree, work};
  if (!contexts.initialize()) return false;
  region_pricer price{tree, contexts, work};
  product_supports products{tree.memory, work};
  binary_layouts binary{tree.memory, work};
  buffer<row_pair> pairs{tree.memory, true};
  buffer<uint32_t> potential{tree.memory, true};
  buffer<size_t> prefix{tree.memory, true};
  buffer<connector_shape> tested{tree.memory, true};
  auto& err = work.problem;
  if (policy.rung < 0 && !prefix.resize(tree.order.size(), err)) return false;
  const size_t levels = policy.deep ? 4 : 1;
  for (size_t index = 0; index < levels; ++index) {
    if (policy.rung >= 0 && size_t(policy.rung) != index) continue;
    const auto rule = rungs[index];
    const bool joint = rule.opened == 2;
    auto& level = report.depths[report.depth_count++];
    level.index = index + 1;
    level.width = rule.width;
    level.debit = rule.debit;
    level.opened_edges = rule.opened;
    level.allow_zero_debit = index >= 2;
    level.unbounded_pair_prefix = rule.quota == __SIZE_MAX__;
    level.pairs_per_region = level.unbounded_pair_prefix ? 0 : rule.quota;
    const auto inspect = [&](aperture location) noexcept {
      if (!work.take()) return false;
      ++level.inspected;
      region space{};
      if (!open(tree, location, space, err)) return false;
      if (!price.prepare(space, location, rule.debit)) return false;
      if (!price.eligible || (!price.debit && !level.allow_zero_debit)) return true;
      if (joint && space.width <= joint_atoms) {
        const auto needed = joint_work(space.width, price.rows.size());
        const auto left = work.limit - work.spent;
        if (needed <= joint_scope_work && left >= 2048 && needed <= left - 2048) {
          ++level.all_original_scopes_started;
          row_span layouts{};
          if (!binary.list(space.width, layouts)) return false;
          for (size_t i = 0; i < layouts.count; ++i) {
            if (!work.take()) return false;
            const auto shape = binary.shape(layouts.begin + i, space.width);
            int64_t delta{};
            if (!price.quote(shape, delta)) return false;
            ++level.all_original_shapes;
            if (delta < best.delta) {
              ++level.strict;
              best = {location, space, shape, delta, price.rows.size(), price.debit, index + 1, 0, 0};
            }
            // Equality with the per-site hitting-set relaxation certifies
            // that every remaining common binary layout is no better.
            if (delta == price.floor_delta) { ++level.all_original_bound_closed; break; }
          }
          ++level.all_original_scopes_completed;
          return true;
        }
        if (needed <= joint_scope_work) ++level.all_original_scopes_deferred;
        else ++level.all_original_scopes_over_policy;
      }
      if (joint && location.second == none) return true;
      pairs.clear();
      potential.clear();
      for (size_t i = 0; i < price.rows.size(); ++i) {
        const auto& row = price.rows[i];
        if (row.flat > row.floor && !potential.push(uint32_t(i), err)) return false;
      }
      for (size_t i = 0; i < potential.size(); ++i) {
        const auto& a = price.rows[potential[i]];
        for (size_t j = i + 1; j < potential.size(); ++j) {
          const auto& b = price.rows[potential[j]];
          if (!work.take()) return false;
          if ((a.old > a.floor || b.old > b.floor) && !pairs.push({potential[i], potential[j]}, err)) return false;
        }
      }
      if (pairs.size() > 1) ogi::sort(pairs.begin(), pairs.end(), [&](row_pair a, row_pair b) {
        const auto& aa = price.rows[a.first]; const auto& ab = price.rows[a.second];
        const auto& ba = price.rows[b.first]; const auto& bb = price.rows[b.second];
        const int room_a = aa.old - aa.floor + ab.old - ab.floor, room_b = ba.old - ba.floor + bb.old - bb.floor;
        if (room_a != room_b) return room_a > room_b;
        const int debit_a = aa.flat - aa.old + ab.flat - ab.old, debit_b = ba.flat - ba.old + bb.flat - bb.old;
        if (debit_a != debit_b) return debit_a > debit_b;
        return a.first == b.first ? a.second < b.second : a.first < b.first;
      });
      const auto start = joint || prefix.empty() ? 0 : prefix[location.first];
      const auto end = rule.quota < pairs.size() ? rule.quota : pairs.size();
      if (start >= end) return true;
      ++level.eligible;
      tested.clear();
      for (size_t i = start; i < end; ++i) {
        const auto& a = price.rows[pairs[i].first];
        const auto& b = price.rows[pairs[i].second];
        connector_shape candidates[3]{};
        size_t count{};
        if (!products.propose(a, b, space.width, index ? 3 : 1, candidates, count)) return false;
        ++level.pair_quotes;
        for (size_t j = 0; j < count; ++j) {
          const auto& shape = candidates[j];
          if (shape.root < shape.atoms) continue;
          bool duplicate = false;
          for (const auto& seen : tested) {
            if (!work.take()) return false;
            if (!ogi::magic::memcmp(&seen, &shape, sizeof(shape))) { duplicate = true; break; }
          }
          if (duplicate) continue;
          if (!tested.push(shape, err)) return false;
          int64_t delta{};
          if (!price.quote(shape, delta)) return false;
          ++level.candidate_quotes;
          if (delta < 0) {
            ++level.strict;
            if (delta < best.delta) best = {location, space, shape, delta, price.rows.size(), price.debit, index + 1, a.site, b.site};
          }
        }
        if (!joint && !prefix.empty()) prefix[location.first] = i + 1;
      }
      return true;
    };
    if ((joint && !for_apertures(tree, joint_atoms, 1, inspect)) ||
        !for_apertures(tree, rule.width, rule.opened, inspect) || !work.take(0)) {
      level.status = work.stop ? work.stop : err.code == errc::resource_limit ? "search_memory_cap" : "producer_failure";
      return false;
    }
    if (best.delta < 0) { report.stop = "found_strict_local_quote"; return true; }
    if (joint && level.all_original_scopes_deferred) {
      report.stop = level.status = "joint_work_cap";
      return true;
    }
  }
  report.stop = "completed_declared_menu";
  report.completed_menu = true;
  return true;
}

bool encode(const winner& best, buffer<layout_node>& layouts, buffer<uint64_t>& children,
            buffer<connector>& connectors, error& err) noexcept {
  const auto& shape = best.shape;
  for (size_t i = 0; i < shape.atoms; ++i) if (!layouts.push({.atom = best.space.atoms[i]}, err)) return false;
  for (size_t i = shape.atoms; i < shape.nodes; ++i) {
    const auto first = children.size();
    for (size_t j = 0; j < shape.count[i]; ++j)
      if (!children.push(shape.children[shape.first[i] + j], err)) return false;
    if (!layouts.push({.first = first, .count = shape.count[i]}, err)) return false;
  }
  return connectors.push({best.location.carrier, shape.root}, err);
}
} // namespace

bool produce_pairs(const graph& witness, graph& output, const load_options& options, memory_budget& scratch,
    memory_budget& staging, fitch_options algorithm, const pair_policy& policy, pair_report& report, error& err,
    ogi::stop_token cancellation) noexcept {
  report = pair_report{};
  err = {};
  if (!policy.search_work || policy.search_work == none || !policy.publication_work || policy.publication_work == none ||
      policy.rung < -1 || policy.rung >= (policy.deep ? 4 : 1) || !options.memory ||
      &scratch == &staging || &scratch == witness.memory || &staging == witness.memory || &scratch == options.memory ||
      &staging == options.memory || witness.memory == options.memory || output.memory || output.finalized)
    return fail(err, errc::invalid_graph, 0, "paid plateau search requires finite work, a valid rung and distinct providers");
  const auto start = clock_ns();
  const auto deadline = !policy.deadline_ns ? 0 : policy.deadline_ns <= start ? policy.deadline_ns :
      start + (policy.deadline_ns - start) / 100 * 64;
  meter work{.limit = policy.search_work, .deadline = deadline, .started = start, .problem = err, .cancellation = cancellation};
  tree basis{scratch};
  winner best{};
  const bool initial = basis.initialize(witness, work);
  if (initial) {
    report.incumbent = basis.total;
    report.original_columns = witness.reference_sequence.size;
    report.named_observations = basis.named_observations;
  }
  const bool searched = initial && search(basis, policy, work, report, best);
  report.work = work.spent;
  if (!searched) {
    report.stop = work.stop ? work.stop : err.code == errc::resource_limit ? "search_memory_cap" : "producer_failure";
    if (best.delta >= 0 || err.code != errc::resource_limit || cancellation.stop_requested()) return false;
    err = {};
  }
  if (best.delta >= 0) return true;
  report.carrier = best.location.carrier;
  report.first_original = best.first_original;
  report.second_original = best.second_original;
  report.method = best.first_original ? "original_column_pair" : "all_active_originals";
  report.delta = best.delta;
  report.depth = best.rung;
  report.debit = best.debit;
  report.active_originals = best.active;
  buffer<layout_node> layouts{scratch, true};
  buffer<uint64_t> children{scratch, true};
  buffer<connector> connectors{scratch, true};
  meter publication{.limit = policy.publication_work, .deadline = policy.deadline_ns, .started = start,
                    .problem = err, .cancellation = cancellation};
  if (!publication.take(0) || !encode(best, layouts, children, connectors, err) ||
      !publish(basis, layouts, children, connectors, output, options, scratch, staging, algorithm, publication, report.total, report.ua)) {
    report.publication_work = publication.spent;
    report.stop = publication.stop && ogi::string_view{publication.stop} == "search_time_cap" ? "verification_time_cap" :
        err.code == errc::resource_limit ? "verification_resource_cap" : "verification_failure";
    return false;
  }
  report.publication_work = publication.spent;
  if (uint64_t(-best.delta) > basis.total || report.total != basis.total - uint64_t(-best.delta)) {
    report.stop = "verification_failure";
    return fail(err, errc::invalid_graph, report.total, "verified pair witness differs from its exact original-column quote");
  }
  report.verified = true;
  return true;
}

} // namespace ogi_phylo::plateau_detail
