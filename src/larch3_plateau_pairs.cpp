#include <ogi/string_view.hpp>
#include <ogi/magic/cstddef.hpp>
#include "larch3_plateau_pairs.hpp"
#include <larch3/native_witness.hpp>
#include <ogi/sort.hpp>

namespace matsen::plateau_detail {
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
  if (frontier && amount > frontier - spent) {
    frontier = 0;
    if (!release(checkpoint, *this)) return false;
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
    node = item.synthetic ? matsen::node{} : witness.nodes[item.id];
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
  // The verifier runs once. A transition journal scatters the counted
  // records without a second assignment DP. Keep charging observed cells.
  const auto passes = algorithm.emission == fitch_emission::transition_journal ? 2u : 3u;
  const auto fit_cap = (work.limit - work.spent) / passes;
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
  uint64_t extra[4]{none, none, none, none};
  bool released(uint64_t node) const noexcept {
    if (node == first || node == second) return true;
    for (auto v : extra) {
      if (v == none) break;
      if (node == v) return true;
    }
    return false;
  }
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
    if (choice.released(node)) {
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
    if (!choice.released(node)) return next++;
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
struct charge { size_t rank{}; int32_t site{}; };
struct winner;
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
  bool fold(profile& output, buffer<charge>* charges = nullptr, size_t rank = 0) noexcept {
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
      // Positive inside charge = no state can match every child at this
      // original. Record the endpoint once, even when it pays several units.
      if (charges && best < terms_.size() && (!work_.take() || !charges->push({rank, site}, err))) return false;
      if (mask != reference && !masks_.push({site, mask}, err)) return false;
    }
    output = {value, {begin, masks_.size() - begin}, true};
    return true;
  }
 public:
  profiles(const tree& t, meter& m) noexcept
      : tree_{t}, work_{m}, inside_{t.memory, true}, outside_{t.memory, true}, terms_{t.memory, true}, masks_{t.memory, true},
        pending_{t.memory, true}, support_{t.memory, true}, sites_{t.memory, true} {}
  bool initialize(buffer<charge>* charges = nullptr) noexcept {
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
      if (!fold(inside_[id], charges, i - 1)) return false;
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
  bool joint_price(const buffer<winner>& selected, uint64_t& total) noexcept;
  row_span inside(uint64_t id) const noexcept { return inside_[id].row; }
  const mask_entry& at(size_t index) const noexcept { return masks_[index]; }
  uint8_t mask_at(row_span row, int32_t site) const noexcept {
    auto lo = row.begin, hi = lo + row.count;
    while (lo < hi) {
      const auto mid = lo + (hi - lo) / 2;
      if (masks_[mid].site < site) lo = mid + 1;
      else hi = mid;
    }
    if (lo < row.begin + row.count && masks_[lo].site == site) return masks_[lo].mask;
    return tree_.reference(site);
  }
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
  bool quote(const connector_shape& layout, int64_t& delta, uint64_t* loss = nullptr) noexcept {
    delta = 0;
    for (const auto& row : rows) {
      if (!work_.take(layout.atoms)) return false;
      const auto change = int64_t(exact_cost(layout, row)) - row.old;
      delta += change;
      if (loss && change > 0) *loss += uint64_t(change);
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

// Two endpoints in different branches can pay for the same original. Also
// consider the path from an endpoint to a host paying on its exterior edge.
// In either case reducing this original to one change could be profitable.
// These paths are just nominations. The exact all-original quote still pays
// for every split lost when the whole path is opened.
constexpr size_t min_path = 3, max_path = 6;
struct path_end {
  uint64_t host{}, branch{};
  size_t rank{};
  int32_t site{};
  uint8_t distance{}, width{};
};
struct path_hint {
  // Preorder ranks. Rank zero (the UA) denotes a first endpoint at the
  // host itself. This also merges the exterior nomination of the same path.
  size_t first{}, second{};
  int32_t site{};
  uint8_t length{}, second_length{};
};
struct path_priority { uint32_t value{}; int32_t site{}; };

bool charge_sort(meter& work, size_t n) noexcept {
  for (auto k = n; k > 1; k = (k + 1) / 2) if (!work.take(n)) return false;
  return true;
}

bool path_seeds(profiles& profiles, meter& work, const region& space, uint64_t host,
                const path_hint* hints, size_t count, bool& feasible) noexcept {
  row_span exterior{};
  if (!profiles.exterior(host, exterior)) return false;
  for (size_t j = 0; j < count; ++j) {
    const auto site = hints[j].site;
    if (j && hints[j - 1].site == site) continue;
    if (!work.take(1 + space.width)) return false;
    original_row row{.site = site, .exterior = profiles.mask_at(exterior, site)};
    for (size_t i = 0; i < space.width; ++i)
      row.masks[i] = profiles.mask_at(profiles.inside(space.atoms[i]), site);
    if (hitting_floor(row, space.width) == 1) {
      feasible = true;
      return true;
    }
  }
  return true;
}

template <class Visit>
bool for_paths(const tree& tree, profiles& profiles, const buffer<charge>& charges,
               meter& work, pair_report& report, site_guidance guide, Visit&& visit) noexcept {
  auto& err = work.problem;
  buffer<path_end> ends{tree.memory, true};
  buffer<path_hint> hints{tree.memory, true};
  for (const auto& charge : charges) {
    auto host = tree.order[charge.rank];
    uint64_t branch = none, width = tree.degree(host);
    for (uint8_t depth = 0; depth <= max_path && host != tree.ua && width <= max_atoms; ++depth) {
      // Unary interiors are outside the connector language.
      if (tree.degree(host) < 2) break;
      if (!work.take() || !ends.push({host, branch, charge.rank, charge.site, depth, uint8_t(width)}, err)) return false;
      if (depth >= min_path) {
        row_span exterior{};
        if (!profiles.exterior(host, exterior)) return false;
        if (!(profiles.mask_at(profiles.inside(host), charge.site) & profiles.mask_at(exterior, charge.site)) &&
            !hints.push({0, charge.rank, charge.site, depth, depth}, err)) return false;
      }
      branch = host;
      host = tree.parents[host];
      width += tree.degree(host) - 1;
    }
  }
  // Use sorted runs rather than a matrix of all node pairs. Charge for
  // sorting first. Joins within any popular run are separately bounded.
  if (!charge_sort(work, ends.size())) return false;
  if (ends.size() > 1)
    ogi::sort(ends.begin(), ends.end(), [](const path_end& a, const path_end& b) noexcept {
      if (a.host != b.host) return a.host < b.host;
      if (a.site != b.site) return a.site < b.site;
      return a.rank < b.rank;
    });
  for (size_t i = 0, begin = 0; i < ends.size(); ++i) {
    if (!work.take()) return false;
    const auto& b = ends[i];
    if (ends[begin].host != b.host || ends[begin].site != b.site) begin = i;
    for (size_t j = begin; j < i; ++j) {
      if (!work.take()) return false;
      ++report.path_joins;
      const auto& a = ends[j];
      if (a.branch == b.branch) continue; // This is not their lowest common ancestor.
      const auto length = size_t(a.distance) + b.distance;
      if (length < min_path || length > max_path || size_t(a.width) + b.width > max_atoms + tree.degree(a.host)) continue;
      if (!hints.push({a.distance ? a.rank : 0, b.rank, b.site, uint8_t(length), b.distance}, err)) return false;
    }
  }

  // All originals nominating an identical aperture share one preparation
  // and repair. Visit short paths first, then in endpoint discovery order.
  if (!charge_sort(work, hints.size())) return false;
  const auto before = [](const path_hint& a, const path_hint& b, bool by_site) noexcept {
    if (a.length != b.length) return a.length < b.length;
    if (a.second != b.second) return a.second < b.second;
    if (a.second_length != b.second_length) return a.second_length < b.second_length;
    if (by_site && a.site != b.site) return a.site < b.site;
    if (a.first != b.first) return a.first < b.first;
    return a.site < b.site;
  };
  if (hints.size() > 1)
    ogi::sort(hints.begin(), hints.end(), [&](const path_hint& a, const path_hint& b) noexcept { return before(a, b, false); });
  buffer<row_span> order{tree.memory, true};
  for (size_t i = 0, next = 0; i < hints.size(); i = next) {
    const auto& a = hints[i];
    for (next = i + 1; next < hints.size(); ++next) {
      const auto& b = hints[next];
      if (a.length != b.length || a.second != b.second || a.second_length != b.second_length || a.first != b.first) break;
    }
    if (!work.take(next - i) || !order.push({i, next - i}, err)) return false;
  }
  report.path_nominated = order.size();
  // Only rank completed groups. An original can nominate the same path
  // through both an endpoint and an exterior mismatch. Use the maximum,
  // so repeating such a nomination gives it no additional weight.
  buffer<path_priority> ranks{tree.memory, true};
  if (guide.active()) {
    if (!work.take(hints.size()) || !ranks.resize(hints.size(), err)) return false;
    for (const auto group : order) {
      if (!work.take(group.count)) return false;
      auto& rank = ranks[group.begin];
      for (size_t j = group.begin; j < group.begin + group.count; ++j) {
        const auto site = hints[j].site;
        const auto value = guide.priority(site);
        if (value > rank.value) rank = {value, site};
      }
    }
  }
  if (!charge_sort(work, order.size())) return false;
  if (order.size() > 1)
    ogi::sort(order.begin(), order.end(), [&](row_span a, row_span b) noexcept {
      if (guide.active() && ranks[a.begin].value != ranks[b.begin].value)
        return ranks[a.begin].value > ranks[b.begin].value;
      return before(hints[a.begin], hints[b.begin], true);
    });
  for (auto group : order) {
    const auto& key = hints[group.begin];
    if (!work.take(key.length)) return false;
    uint64_t released[max_path]{};
    auto host = tree.order[key.second];
    for (size_t i = 0; i < key.second_length; ++i) {
      released[i] = host;
      host = tree.parents[host];
    }
    auto other = tree.order[key.first];
    for (size_t i = key.second_length; i < key.length; ++i) {
      released[i] = other;
      other = tree.parents[other];
    }
    if (key.first && other != host) return fail(err, errc::invalid_graph, host, "inconsistent indexed path");
    aperture location{host, released[0], released[1]};
    for (size_t i = 2; i < key.length; ++i) location.extra[i - 2] = released[i];
    const auto rank = guide.active() ? ranks[group.begin] : path_priority{};
    if (!visit(location, &key, group.count, rank)) return false;
  }
  return work.take(0);
}

struct winner {
  aperture location{};
  region space{};
  connector_shape shape{};
  int64_t delta{};
  size_t active{};
  uint64_t debit{}, rung{};
  int32_t first_original{}, second_original{};
  const char* method{};
  uint64_t loss{}, ordinal{};
};

// Final operation on the profiles. Strict local deltas share a frozen
// outside context and need not add, even on disjoint subtrees. Rebuild
// affected inside replies through the UA before selecting a joint witness.
bool profiles::joint_price(const buffer<winner>& selected, uint64_t& total) noexcept {
  auto& err = work_.problem;
  buffer<uint64_t> dirty{tree_.memory, true};
  if (!work_.take(tree_.order.size()) || !dirty.resize(tree_.order.size(), err)) return false;
  for (size_t j = 0; j < selected.size(); ++j) {
    auto carrier = selected[j].location.carrier;
    dirty[carrier] = j + 1;
    for (auto v = tree_.parents[carrier]; v != tree_.ua && !dirty[v]; v = tree_.parents[v])
      dirty[v] = none;
  }
  for (size_t i = tree_.order.size(); i > 1; --i) {
    const auto id = tree_.order[i - 1];
    if (!dirty[id]) continue;
    if (dirty[id] == none) {
      terms_.clear();
      for (size_t j = 0; j < tree_.degree(id); ++j)
        if (!terms_.push(inside_[tree_.child(id, j)], err)) return false;
      if (!fold(inside_[id])) return false;
      continue;
    }
    const auto& edit = selected[dirty[id] - 1];
    const auto& shape = edit.shape;
    profile local[2 * max_atoms - 1]{};
    for (size_t j = 0; j < shape.atoms; ++j) local[j] = inside_[edit.space.atoms[j]];
    for (size_t j = shape.atoms; j < shape.nodes; ++j) {
      terms_.clear();
      for (size_t k = 0; k < shape.count[j]; ++k)
        if (!terms_.push(local[shape.children[shape.first[j] + k]], err)) return false;
      if (!fold(local[j])) return false;
    }
    inside_[id] = local[shape.root];
  }
  const auto& root = inside_[tree_.root];
  total = root.value;
  if (!work_.take(root.row.count)) return false;
  for (size_t i = 0; i < root.row.count; ++i) {
    const auto cell = masks_[root.row.begin + i];
    total += !(cell.mask & tree_.reference(cell.site));
  }
  return true;
}

bool combine(const tree& tree, profiles& contexts, buffer<winner>& offers, buffer<winner>& chosen,
             meter& work, pair_report& report, winner& best) noexcept {
  if (offers.size() < 2) return true;
  auto& err = work.problem;
  buffer<row_span> ranges{tree.memory, true};
  if (!work.take(2 * tree.order.size() + offers.size()) || !ranges.resize(tree.order.size(), err)) return false;
  for (size_t i = 0; i < tree.order.size(); ++i) ranges[tree.order[i]] = {i, 1};
  for (size_t i = tree.order.size(); i > 1; --i) {
    const auto id = tree.order[i - 1];
    ranges[tree.parents[id]].count += ranges[id].count;
  }
  ogi::sort(offers.begin(), offers.end(), [](const winner& a, const winner& b) noexcept {
    if (a.delta != b.delta) return a.delta < b.delta;
    if (a.loss != b.loss) return a.loss < b.loss;
    return a.ordinal < b.ordinal;
  });
  for (const auto& item : offers) {
    if (!work.take(1 + chosen.size())) return false;
    const auto x = ranges[item.location.carrier];
    bool overlaps{};
    for (const auto& prior : chosen) {
      const auto y = ranges[prior.location.carrier];
      overlaps |= x.begin < y.begin + y.count && y.begin < x.begin + x.count;
    }
    if (!overlaps && !chosen.push(item, err)) return false;
    if (chosen.size() == 8) break;
  }
  if (chosen.size() < 2) return true;
  uint64_t total{};
  if (!contexts.joint_price(chosen, total)) return false;
  if (total >= tree.total || tree.total - total <= uint64_t(-best.delta)) return true;
  if (tree.total - total > uint64_t(__INT64_MAX__))
    return fail(err, errc::overflow, total, "replacement portfolio delta overflows");
  report.portfolio_members = chosen.size();
  report.portfolio_delta = -int64_t(tree.total - total);
  best = chosen[0];
  best.method = "replacement_portfolio";
  best.delta = report.portfolio_delta;
  return true;
}

// A clade is a subset of the intact atoms of ONE aperture. Atom numbers
// uniquely identify named covers only while this aperture remains fixed.
static_assert(max_atoms < 64);
using clade = uint64_t;
unsigned population(clade c) noexcept { return unsigned(__builtin_popcountll(c)); }
bool laminar(clade a, clade b) noexcept { return !(a & b) || !(a & ~b) || !(b & ~a); }

struct hierarchy {
  // Singletons are implicit. At most width-1 nontrivial clades can coexist.
  clade groups[max_atoms - 1]{};
  size_t count{};
  bool contains(clade c) const noexcept {
    for (size_t i = 0; i < count; ++i) if (groups[i] == c) return true;
    return false;
  }
  bool compatible(clade c) const noexcept {
    for (size_t i = 0; i < count; ++i) if (!laminar(groups[i], c)) return false;
    return true;
  }
  bool add(clade c, error& err) noexcept {
    if (population(c) < 2 || contains(c)) return true;
    if (count == max_atoms - 1 || !compatible(c))
      return fail(err, errc::invalid_graph, c, "replacement produced incompatible atom covers");
    groups[count++] = c;
    return true;
  }

  // Collect the children of each required clade bottom-up. For a concrete
  // completion, repeatedly combine the two smallest children, breaking ties
  // by atom bitset. Keep multifurcations for the free-refinement calculation.
  bool build(size_t width, bool balance, connector_shape& shape, meter& work) noexcept {
    if (!work.take(width * (count + 1))) return false;
    const auto smaller = [](clade a, clade b) noexcept {
      return population(a) != population(b) ? population(a) < population(b) : a < b;
    };
    ogi::sort(groups, groups + count, smaller);
    shape = {};
    shape.initialize(width);
    uint8_t forest[max_atoms]{};
    clade covers[2 * max_atoms - 1]{};
    for (size_t i = 0; i < width; ++i) {
      forest[i] = uint8_t(i);
      covers[i] = clade{1} << i;
    }
    size_t live = width;
    for (size_t i = 0; i < count; ++i) {
      const auto parent = groups[i];
      uint8_t children[max_atoms]{};
      size_t n{}, kept{};
      for (size_t j = 0; j < live; ++j) {
        const auto id = forest[j];
        if (!(covers[id] & ~parent)) children[n++] = id;
        else forest[kept++] = id;
      }
      if (n < 2) return fail(work.problem, errc::invalid_graph, parent, "invalid replacement skeleton");
      if (balance) {
        if (!work.take(n * n)) return false;
        while (n > 1) {
          for (size_t k = 0; k < 2; ++k)
            for (size_t j = k + 1; j < n; ++j)
              if (smaller(covers[children[j]], covers[children[k]])) ogi::swap(children[j], children[k]);
          if (covers[children[0]] > covers[children[1]]) ogi::swap(children[0], children[1]);
          const auto id = shape.join(children, 2);
          covers[id] = covers[children[0]] | covers[children[1]];
          children[0] = id;
          children[1] = children[--n];
        }
        forest[kept] = children[0];
      } else {
        forest[kept] = shape.join(children, n);
        covers[forest[kept]] = parent;
      }
      live = kept + 1;
    }
    shape.root = forest[0];
    return live == 1 || fail(work.problem, errc::invalid_graph, live, "incomplete replacement skeleton");
  }
};

void atom_covers(const connector_shape& shape, clade* covers) noexcept {
  for (size_t i = 0; i < shape.atoms; ++i) covers[i] = clade{1} << i;
  for (size_t i = shape.atoms; i < shape.nodes; ++i)
    for (size_t j = 0; j < shape.count[i]; ++j)
      covers[i] |= covers[shape.children[shape.first[i] + j]];
}

// Given a mandatory multifurcation, a minimum hitting set of child masks
// costs |set|-1 changes after free refinement. Every member can be the root.
// Retain the union for the parent and recover one realizing set on descent.
struct refinement {
  uint8_t masks[2 * max_atoms - 1]{};
  unsigned cost{};

  uint8_t hits(const connector_shape& shape, size_t i, uint8_t required, uint8_t& possible) const noexcept {
    uint8_t best{};
    possible = 0;
    for (uint8_t states = 1; states <= 15; ++states) {
      if (!(states & required) || (best && bits(states) > bits(best))) continue;
      size_t j{};
      while (j < shape.count[i] && (masks[shape.children[shape.first[i] + j]] & states)) ++j;
      if (j != shape.count[i]) continue;
      if (!best || bits(states) < bits(best)) {
        best = states;
        possible = 0;
      }
      possible |= states;
    }
    return best;
  }

  void price(const connector_shape& skeleton, const original_row& row) noexcept {
    for (size_t i = 0; i < skeleton.atoms; ++i) masks[i] = row.masks[i];
    for (size_t i = skeleton.atoms; i < skeleton.nodes; ++i)
      cost += bits(hits(skeleton, i, 15, masks[i])) - 1;
    cost += !(masks[skeleton.root] & row.exterior);
  }

  bool realize(const connector_shape& shape, uint8_t exterior, hierarchy& keep, error& err) const noexcept {
    clade covers[2 * max_atoms - 1]{};
    atom_covers(shape, covers);
    uint8_t desired[2 * max_atoms - 1]{};
    desired[shape.root] = exterior;
    for (size_t i = shape.nodes; i-- > shape.atoms;) {
      const auto match = masks[i] & desired[i];
      const uint8_t root = uint8_t(1u << first_bit(match ? match : masks[i]));
      uint8_t ignored{};
      const auto states = hits(shape, i, root, ignored);
      clade groups[4]{};
      for (size_t j = 0; j < shape.count[i]; ++j) {
        const auto child = shape.children[shape.first[i] + j];
        const unsigned allowed = masks[child] & states;
        if (!allowed) return fail(err, errc::invalid_graph, i, "replacement lost a refining state");
        if (allowed & root) desired[child] = root;
        else {
          const auto b = first_bit(allowed);
          desired[child] = bases[b];
          groups[b] |= covers[child];
        }
      }
      for (auto c : groups) if (!keep.add(c, err)) return false;
    }
    return true;
  }
};

class replacements {
  struct seed { clade mask{}; int32_t site{}; uint32_t priority{}; };
  // Multiplicity cannot exceed the number of original reference sites.
  struct term { const original_row* row{}; uint32_t weight{}, priority{}; };
  struct request { row_span options{}; uint64_t weight{}; };
  struct substitute { clade mask{}; unsigned distance{}; };
  meter& work_;
  pair_report& report_;
  region_pricer& price_;
  winner& best_;
  buffer<winner>* offers_;
  uint64_t loss_rows_;
  site_guidance guide_;
  buffer<seed> seeds_;
  buffer<clade> choices_;
  buffer<term> terms_;
  buffer<request> demands_;
  buffer<substitute> alternatives_;
  buffer<request> requests_;
  buffer<connector_shape> seen_;
  hierarchy old_{};
  const region* space_{};
  aperture location_{};
  uint64_t rung_{};

  // With the exterior on the anchor side, all atoms lacking that state
  // must be on the away side. Every atom there must accept the away state.
  bool intervals(const original_row& row, uint64_t weight, uint32_t priority) noexcept {
    auto& err = work_.problem;
    const auto width = space_->width;
    if (!work_.take(4 * width + 12)) return false;
    clade accepts[4]{};
    for (size_t i = 0; i < width; ++i)
      for (size_t b = 0; b < 4; ++b)
        if (row.masks[i] & bases[b]) accepts[b] |= clade{1} << i;
    const auto full = (clade{1} << width) - 1;
    const auto begin = choices_.size();
    struct interval { clade low{}, high{}; };
    interval emitted[12]{};
    size_t count{};
    for (size_t a = 0; a < 4; ++a) {
      if (!(row.exterior & bases[a])) continue;
      const auto required = full ^ accepts[a];
      for (size_t b = 0; b < 4; ++b) {
        if (a == b || (required & ~accepts[b])) continue;
        bool duplicate{};
        for (size_t j = 0; j < count; ++j)
          duplicate |= emitted[j].low == required && emitted[j].high == accepts[b];
        if (duplicate) continue;
        emitted[count++] = {required, accepts[b]};
        const auto free = accepts[b] & ~required;
        // Bound each row even in the presence of many ambiguous atom masks.
        // An interrupted expansion cannot certify a completed menu.
        const auto n = clade{1} << population(free);
        if (n > 4096 - (choices_.size() - begin)) {
          work_.stop = "repair_interval_cap";
          return fail(err, errc::resource_limit, row.site, "replacement interval expansion cap");
        }
        if (!work_.take(n)) return false;
        for (auto q = free;; q = (q - 1) & free) {
          if (!choices_.push(required | q, err)) return false;
          if (!q) break;
        }
      }
    }
    if (begin == choices_.size()) return true;
    ogi::sort(choices_.begin() + begin, choices_.end());
    size_t end = begin;
    for (size_t j = begin; j < choices_.size(); ++j)
      if (end == begin || choices_[j] != choices_[end - 1]) choices_[end++] = choices_[j];
    while (choices_.size() > end) choices_.pop();
    if (row.old == 1) return demands_.push({{begin, end - begin}, weight}, err);
    for (size_t j = begin; j < end; ++j) {
      const auto mask = choices_[j];
      if (!work_.take(seeds_.size() + 1)) return false;
      bool known{};
      for (auto& candidate : seeds_) {
        if (candidate.mask != mask) continue;
        if (priority > candidate.priority) candidate = {mask, row.site, priority};
        known = true;
        break;
      }
      if (!known && !seeds_.push({mask, row.site, priority}, err)) return false;
    }
    while (choices_.size() > begin) choices_.pop();
    return true;
  }

  // Only sites losing their last one-change witness request restoration.
  // Most constrained first, then higher multiplicity. For a given row
  // prefer the clade closest to an old witness, rechecking after each edit.
  bool restore(hierarchy& keep) noexcept {
    requests_.clear();
    alternatives_.clear();
    for (const auto& demand : demands_) {
      const auto options = demand.options;
      if (!work_.take(options.count * (keep.count + old_.count))) return false;
      hierarchy witnesses{};
      bool satisfied{};
      for (size_t j = options.begin; j < options.begin + options.count; ++j) {
        const auto c = choices_[j];
        if (keep.contains(c)) { satisfied = true; break; }
        if (old_.contains(c) && !witnesses.add(c, work_.problem)) return false;
      }
      if (satisfied) continue;
      if (!witnesses.count)
        return fail(work_.problem, errc::invalid_graph, options.begin, "missing old one-change witness");
      const auto begin = alternatives_.size();
      for (size_t j = options.begin; j < options.begin + options.count; ++j) {
        const auto c = choices_[j];
        if (!keep.compatible(c)) continue;
        unsigned distance = max_atoms + 1;
        for (size_t k = 0; k < witnesses.count; ++k) {
          const auto edits = population(c ^ witnesses.groups[k]);
          if (edits < distance) distance = edits;
        }
        if (!alternatives_.push({c, distance}, work_.problem)) return false;
      }
      const auto count = alternatives_.size() - begin;
      if (!count) continue;
      ogi::sort(alternatives_.begin() + begin, alternatives_.end(), [](substitute a, substitute b) noexcept {
        return a.distance != b.distance ? a.distance < b.distance : a.mask < b.mask;
      });
      if (!requests_.push({{begin, count}, demand.weight}, work_.problem)) return false;
    }
    if (requests_.size() > 1)
      ogi::sort(requests_.begin(), requests_.end(), [&](request a, request b) noexcept {
        if (a.options.count != b.options.count) return a.options.count < b.options.count;
        if (a.weight != b.weight) return a.weight > b.weight;
        for (size_t j = 0; j < a.options.count; ++j) {
          const auto x = alternatives_[a.options.begin + j].mask;
          const auto y = alternatives_[b.options.begin + j].mask;
          if (x != y) return x < y;
        }
        return false;
      });
    for (const auto& item : requests_) {
      const auto options = item.options;
      if (!work_.take(options.count * keep.count)) return false;
      clade selected{};
      for (size_t j = options.begin; j < options.begin + options.count; ++j) {
        const auto c = alternatives_[j].mask;
        if (keep.contains(c)) { selected = 0; break; }
        if (!selected && keep.compatible(c)) selected = c;
      }
      if (selected) {
        if (!keep.add(selected, work_.problem)) return false;
        ++report_.repair_restored;
      }
    }
    return true;
  }

  bool grade(const connector_shape& shape, seed a, seed b, const char* method) noexcept {
    const auto canonical = shape.ordered();
    for (const auto& prior : seen_) {
      if (!work_.take()) return false;
      if (!ogi::magic::memcmp(&canonical, &prior, sizeof(prior))) {
        ++report_.repair_duplicates;
        return true;
      }
    }
    if (!seen_.push(canonical, work_.problem)) return false;
    int64_t delta{};
    uint64_t loss{};
    if (!price_.quote(canonical, delta, &loss)) return false;
    ++report_.repair_quotes;
    if (delta < 0) {
      ++report_.repair_strict;
      const winner item{location_, *space_, canonical, delta, price_.rows.size(), price_.debit, rung_,
                        a.site, b.site, method, loss, report_.repair_quotes};
      if (delta < best_.delta) best_ = item;
      if (offers_ && !offers_->push(item, work_.problem)) return false;
    }
    return true;
  }

  bool attempt(seed a, seed b) noexcept {
    auto& err = work_.problem;
    hierarchy keep{};
    if (!keep.add(a.mask, err) || !keep.add(b.mask, err)) return false;
    for (size_t i = 0; i < old_.count; ++i)
      if (keep.compatible(old_.groups[i]) && !keep.add(old_.groups[i], err)) return false;
    connector_shape balanced{};
    if (!keep.build(space_->width, true, balanced, work_) || !grade(balanced, a, b, "replacement_direct")) return false;
    const auto before = keep.count;
    if (!restore(keep)) return false;
    if (keep.count != before && (!keep.build(space_->width, true, balanced, work_) ||
                                !grade(balanced, a, b, "replacement_restore"))) return false;

    connector_shape skeleton{};
    if (!keep.build(space_->width, false, skeleton, work_)) return false;
    int64_t lower{};
    struct loss { const original_row* row{}; uint64_t value{}; refinement reply{}; uint32_t priority{}; };
    loss ranked[3]{};
    for (const auto& term : terms_) {
      const auto& row = *term.row;
      if (!work_.take(15 * skeleton.arcs + space_->width)) return false;
      refinement reply{};
      reply.price(skeleton, row);
      const auto cost = exact_cost(balanced, row);
      if (cost < reply.cost) return fail(err, errc::invalid_graph, row.site, "replacement refinement floor contradicted");
      lower += int64_t(term.weight) * (int64_t(reply.cost) - row.old);
      const auto weighted = uint64_t(term.weight) * (cost - reply.cost);
      for (size_t j = 0; j < loss_rows_; ++j) {
        if (weighted <= ranked[j].value) continue;
        for (size_t k = loss_rows_ - 1; k > j; --k) ranked[k] = ranked[k - 1];
        ranked[j] = {&row, weighted, reply, term.priority};
        break;
      }
    }
    if (lower >= 0) return true;
    // Keep exactly the top weighted losses admitted by the original
    // policy. Guidance only changes the order of those backtraces.
    if (guide_.active()) {
      for (size_t j = 1; j < loss_rows_ && ranked[j].row; ++j) {
        if (!work_.take(j)) return false;
        for (size_t k = j; k && ranked[k].priority > ranked[k - 1].priority; --k)
          ogi::swap(ranked[k], ranked[k - 1]);
      }
    }
    for (const auto& chosen : ranked) {
      if (!chosen.row) break;
      ++report_.repair_resolved;
      auto resolved = keep;
      if (!work_.take(15 * skeleton.arcs + space_->width) ||
          !chosen.reply.realize(skeleton, chosen.row->exterior, resolved, err) ||
          !resolved.build(space_->width, true, balanced, work_)) return false;
      if (exact_cost(balanced, *chosen.row) != chosen.reply.cost)
        return fail(err, errc::invalid_graph, chosen.row->site, "replacement failed to realize a refining price");
      if (!grade(balanced, a, b, "replacement_resolve")) return false;
    }
    return true;
  }

 public:
  replacements(memory_budget& scratch, meter& work, pair_report& report, region_pricer& price, winner& best,
               buffer<winner>* offers, uint64_t loss_rows, site_guidance guide) noexcept
      : work_{work}, report_{report}, price_{price}, best_{best}, offers_{offers}, loss_rows_{loss_rows},
        guide_{guide},
        seeds_{scratch, true}, choices_{scratch, true},
        terms_{scratch, true}, demands_{scratch, true}, alternatives_{scratch, true}, requests_{scratch, true},
        seen_{scratch, true} {}

  bool run(const region& space, aperture location, uint64_t rung) noexcept {
    ++report_.repair_scopes;
    old_ = {};
    space_ = &space;
    location_ = location;
    rung_ = rung;
    seeds_.clear();
    terms_.clear();
    demands_.clear();
    choices_.clear();
    seen_.clear();
    clade covers[2 * max_atoms - 1]{};
    atom_covers(space.old, covers);
    for (size_t i = space.width; i < space.old.nodes; ++i)
      if (!old_.add(covers[i], work_.problem)) return false;
    if (!work_.take(space.width + price_.rows.size())) return false;
    // Discovery uses weighted, identical mask words. Final grading visits
    // every original exactly once, including rows constant on refinements.
    for (const auto& row : price_.rows) {
      if (row.flat == row.floor) continue;
      if (!work_.take(space.width + terms_.size() + guide_.active())) return false;
      const auto priority = guide_.active() ? guide_.priority(row.site) : 0;
      bool known{};
      for (auto& term : terms_) {
        if (term.row->exterior == row.exterior &&
            !ogi::magic::memcmp(term.row->masks, row.masks, space.width)) {
          ++term.weight;
          // Identical mask words can have different original-coordinate
          // priorities. Retain all multiplicities and the strongest hint.
          if (priority > term.priority) {
            term.priority = priority;
            term.row = &row;
          }
          known = true;
          break;
        }
      }
      if (!known && !terms_.push({&row, 1, priority}, work_.problem)) return false;
    }
    for (const auto& term : terms_)
      if (term.row->floor == 1 && !intervals(*term.row, term.weight, term.priority)) return false;
    report_.repair_seeds += seeds_.size();
    if (guide_.active() && !seeds_.empty()) {
      if (!work_.take(seeds_.size())) return false;
      for (const auto& item : seeds_) report_.guided_seeds += item.priority != 0;
      if (!charge_sort(work_, seeds_.size())) return false;
    }
    if (seeds_.size() > 1)
      ogi::sort(seeds_.begin(), seeds_.end(), [](seed a, seed b) noexcept {
        return a.priority == b.priority ? a.mask < b.mask : a.priority > b.priority;
      });
    for (auto a : seeds_) if (!attempt(a, {})) return false;
    for (size_t i = 0; i < seeds_.size(); ++i)
      for (size_t j = i + 1; j < seeds_.size(); ++j) {
        if (!work_.take()) return false;
        if (!laminar(seeds_[i].mask, seeds_[j].mask)) continue;
        ++report_.repair_seed_pairs;
        if (!attempt(seeds_[i], seeds_[j])) return false;
      }
    return true;
  }
};

struct row_pair { uint32_t first{}, second{}; };

bool search(const tree& tree, const pair_policy& policy, meter& work, pair_report& report, winner& best,
            buffer<winner>& chosen) noexcept {
  profiles contexts{tree, work};
  buffer<charge> charges{tree.memory, true};
  if (!contexts.initialize(policy.paths ? &charges : nullptr)) return false;
  region_pricer price{tree, contexts, work};
  buffer<winner> offers{tree.memory, true};
  replacements repairs{tree.memory, work, report, price, best, policy.portfolio ? &offers : nullptr,
                       policy.loss_rows, policy.guide};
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
    auto rule = rungs[index];
    if (policy.wide) rule.debit = 20;
    if (policy.paths) rule = {max_atoms, 40, 0, max_path};
    const bool joint = rule.opened == 2;
    auto& level = report.depths[report.depth_count++];
    level.index = index + 1;
    level.width = rule.width;
    level.debit = rule.debit;
    level.opened_edges = rule.opened;
    level.allow_zero_debit = index >= 2;
    level.unbounded_pair_prefix = rule.quota == __SIZE_MAX__;
    level.pairs_per_region = level.unbounded_pair_prefix ? 0 : rule.quota;
    const auto inspect = [&](aperture location, const path_hint* hints = nullptr, size_t count = 0,
                             path_priority rank = {}) noexcept {
      if (!work.take()) return false;
      ++level.inspected;
      if (hints) {
        if (!report.first_path_site) report.first_path_site = rank.value ? rank.site : hints->site;
        if (rank.value) ++report.guided_paths;
      }
      if (policy.chains && tree.parents[location.second] != location.first) return true;
      region space{};
      if (!open(tree, location, space, err)) return false;
      if (hints) {
        bool feasible{};
        if (!path_seeds(contexts, work, space, location.carrier, hints, count, feasible)) return false;
        if (!feasible) return true;
        ++report.path_seed_rows;
      }
      if (!price.prepare(space, location, rule.debit)) return false;
      if (!price.eligible || (!price.debit && !level.allow_zero_debit)) return true;
      if (policy.wide && price.debit <= rungs[index].debit) return true;
      if (policy.chains) {
        if (!work.take(price.rows.size())) return false;
        size_t active{};
        for (const auto& row : price.rows) active += row.flat > row.floor;
        if (active > 4) return true;
      }
      ++level.eligible_scopes;
      if (joint && space.width <= joint_atoms) {
        const auto needed = joint_work(space.width, price.rows.size());
        if (policy.skip_tiny && needed <= joint_scope_work) {
          ++level.tiny_skipped;
          return true;
        }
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
      if (policy.replacement) {
        // Nest the compiler allowance inside the job budget. A local
        // repair cap leaves ordinary paid pairs available on this aperture.
        const auto began = work.spent, saved = work.limit;
        const auto remaining = policy.repair_limit - report.repair_work;
        if (remaining < saved - began) work.limit = began + remaining;
        const bool complete = repairs.run(space, location, index + 1);
        work.limit = saved;
        report.repair_work += work.spent - began;
        if (!complete) {
          const auto reason = work.stop ? ogi::string_view{work.stop} : ogi::string_view{};
          const bool local_cap = remaining < saved - began && reason == "work_cap";
          if (!local_cap && reason != "repair_interval_cap") return false;
          ++report.repair_open;
          report.repair_stop = local_cap ? "repair_work_cap" : "repair_interval_cap";
          work.stop = nullptr;
          err = {};
        }
        if (policy.repair_only) return true;
      }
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
    const bool scanned = policy.paths ? for_paths(tree, contexts, charges, work, report, policy.guide, inspect) :
        ((!joint || policy.wide || policy.skip_tiny || for_apertures(tree, joint_atoms, 1, inspect)) &&
          for_apertures(tree, rule.width, rule.opened, inspect));
    if (!scanned || !work.take(0)) {
      level.status = work.stop ? work.stop : err.code == errc::resource_limit ? "search_memory_cap" : "producer_failure";
      return false;
    }
    if (best.delta < 0) {
      if (policy.portfolio) {
        const auto began = work.spent;
        const bool ok = combine(tree, contexts, offers, chosen, work, report, best);
        report.portfolio_work = work.spent - began;
        if (!ok) return false;
      }
      report.stop = "found_strict_local_quote";
      return true;
    }
    if (joint && level.all_original_scopes_deferred) {
      report.stop = level.status = "joint_work_cap";
      return true;
    }
  }
  if (report.repair_open) {
    report.stop = report.repair_stop;
    return true;
  }
  report.stop = "completed_declared_menu";
  report.completed_menu = true;
  return true;
}

bool encode(const winner& best, buffer<layout_node>& layouts, buffer<uint64_t>& children,
            buffer<connector>& connectors, error& err) noexcept {
  const auto& shape = best.shape;
  const auto base = layouts.size();
  for (size_t i = 0; i < shape.atoms; ++i) if (!layouts.push({.atom = best.space.atoms[i]}, err)) return false;
  for (size_t i = shape.atoms; i < shape.nodes; ++i) {
    const auto first = children.size();
    for (size_t j = 0; j < shape.count[i]; ++j)
      if (!children.push(base + shape.children[shape.first[i] + j], err)) return false;
    if (!layouts.push({.first = first, .count = shape.count[i]}, err)) return false;
  }
  return connectors.push({best.location.carrier, base + shape.root}, err);
}
// A step is a suspension of the existing index traversal. A quote never
// reaches disk without the same independent reconstruction as the final job.
// The graph is retired before resuming, so no search reference borrows it.
struct path_checkpoint {
  const tree& basis;
  const winner& best;
  const load_options& options;
  memory_budget& staging;
  fitch_options algorithm;
  const pair_policy& policy;
  pair_report& report;

  static bool release(void* context, meter& search) noexcept {
    auto& p = *static_cast<path_checkpoint*>(context);
    auto& r = p.report;
    r.step_work = search.spent;
    if (p.best.delta < 0) {
      auto& scratch = p.basis.memory;
      auto& err = search.problem;
      buffer<layout_node> layouts{scratch,true};
      buffer<uint64_t> children{scratch,true};
      buffer<connector> connectors{scratch,true};
      graph checked;
      meter pub{.limit=p.policy.publication_work, .deadline=p.policy.deadline_ns,
                .started=search.started, .problem=err, .cancellation=search.cancellation};
      const bool ok = encode(p.best,layouts,children,connectors,err) &&
          publish(p.basis,layouts,children,connectors,checked,p.options,scratch,p.staging,
                  p.algorithm,pub,r.step_total,r.step_ua);
      r.step_publication = r.publication_work = pub.spent;
      if (!ok) { search.stop = "step_verification_limit"; return false; }
      r.step_gain = uint64_t(-p.best.delta);
      if (r.step_total > p.basis.total || p.basis.total - r.step_total != r.step_gain)
        return fail(err,errc::invalid_graph,r.step_total,"path checkpoint disagrees with quote");
      if (!p.policy.save_step(p.policy.sink,checked,r.step_total,r.step_ua,err)) return false;
      r.step_saved = true;
      if (r.step_gain >= 2 || pub.spent == pub.limit) {
        search.stop = "step_harvest";
        return fail(err,errc::resource_limit,search.spent,"checked path prefix selected");
      }
    }
    r.step_resumed = true;
    return true;
  }
};
} // namespace

bool produce_pairs(const graph& witness, graph& output, const load_options& options, memory_budget& scratch,
    memory_budget& staging, fitch_options algorithm, const pair_policy& policy, pair_report& report, error& err,
    ogi::stop_token cancellation) noexcept {
  report = pair_report{};
  err = {};
  if ((policy.path_step && (!policy.paths || !policy.save_step)) ||
      !policy.search_work || policy.search_work == none || !policy.publication_work || policy.publication_work == none ||
      (policy.portfolio && !policy.replacement) || (policy.replacement && (!policy.repair_limit || policy.repair_limit == none)) ||
      !policy.loss_rows || policy.loss_rows > 3 || (policy.skip_tiny && !policy.repair_only) ||
      (policy.paths && (policy.rung != 3 || policy.wide || !policy.repair_only)) ||
      (policy.wide && policy.rung != 3) || (policy.chains && !policy.wide) || (policy.repair_only && !policy.replacement) ||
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
  path_checkpoint checkpoint{basis,best,options,staging,algorithm,policy,report};
  if (policy.path_step && policy.path_step < policy.search_work) {
    work.frontier = policy.path_step;
    work.checkpoint = &checkpoint;
    work.release = path_checkpoint::release;
  }
  const bool initial = basis.initialize(witness, work);
  if (initial) {
    report.incumbent = basis.total;
    report.original_columns = witness.reference_sequence.size;
    report.named_observations = basis.named_observations;
  }
  buffer<winner> chosen{scratch, true};
  const bool searched = initial && search(basis, policy, work, report, best, chosen);
  report.work = work.spent;
  if (!searched) {
    report.stop = work.stop ? work.stop : err.code == errc::resource_limit ? "search_memory_cap" : "producer_failure";
    if (work.stop && ogi::string_view{work.stop} == "step_verification_limit") return false;
    if (best.delta >= 0 || err.code != errc::resource_limit || cancellation.stop_requested()) return false;
    err = {};
  }
  if (best.delta >= 0) return true;
  report.carrier = best.location.carrier;
  report.first_original = best.first_original;
  report.second_original = best.second_original;
  report.method = best.method ? best.method : best.first_original ? "original_column_pair" : "all_active_originals";
  report.delta = best.delta;
  report.depth = best.rung;
  report.debit = best.debit;
  report.active_originals = best.active;
  if (report.step_saved && uint64_t(-best.delta) == report.step_gain) {
    report.total = report.step_total;
    report.ua = report.step_ua;
    report.step_reused = report.verified = true;
    return true;
  }
  buffer<layout_node> layouts{scratch, true};
  buffer<uint64_t> children{scratch, true};
  buffer<connector> connectors{scratch, true};
  meter publication{.limit = policy.publication_work - report.step_publication, .deadline = policy.deadline_ns, .started = start,
                    .problem = err, .cancellation = cancellation};
  const auto encode_selection = [&]() noexcept {
    if (!report.portfolio_members) return encode(best, layouts, children, connectors, err);
    for (const auto& edit : chosen)
      if (!encode(edit, layouts, children, connectors, err)) return false;
    return true;
  };
  if (!publication.take(0) || !encode_selection() ||
      !publish(basis, layouts, children, connectors, output, options, scratch, staging, algorithm, publication, report.total, report.ua)) {
    report.publication_work = report.step_publication + publication.spent;
    report.stop = publication.stop && ogi::string_view{publication.stop} == "search_time_cap" ? "verification_time_cap" :
        err.code == errc::resource_limit ? "verification_resource_cap" : "verification_failure";
    return false;
  }
  report.publication_work = report.step_publication + publication.spent;
  if (uint64_t(-best.delta) > basis.total || report.total != basis.total - uint64_t(-best.delta)) {
    report.stop = "verification_failure";
    return fail(err, errc::invalid_graph, report.total, "verified pair witness differs from its exact original-column quote");
  }
  report.verified = true;
  return true;
}

} // namespace matsen::plateau_detail
