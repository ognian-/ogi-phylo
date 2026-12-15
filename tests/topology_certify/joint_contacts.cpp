#include "../../src/larch3_joint_contacts.hpp"
#include "../native_dag_chart/fixture_graph.hpp"

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;
constexpr unsigned columns[]{3, 3, 3, 12, 12, 5, 10, 7, 80, 160, 23, 85, 101, 53, 34, 247};

// Balanced eight-tip founder with ab and cd cherries. A second tree
// contributes actual ac and bd productions, each using two named tips.
void make_tree(bool donor, memory_budget& memory, graph& g, error& err) {
  fixture f{"contacts", "AAAAAAAAAAAAAAAA", 16};
  const char* names[]{"a","b","c","d","e","f","g","h"};
  char states[16][17]{};
  add(f, 0, 1, 0);
  for (size_t u = 1; u < 8; ++u) {
    add(f, u, 2 * u, 0);
    add(f, u, 2 * u + 1, 1);
  }
  for (size_t u = 1; u < 16; ++u) {
    f.states[u] = states[u];
    if (u >= 8) f.names[u] = names[donor && (u == 9 || u == 10) ? 19 - u - 8 : u - 8];
  }
  for (size_t j = 0; j < 16; ++j) {
    unsigned masks[16]{};
    for (size_t u = 8; u < 16; ++u) masks[u] = (columns[j] >> (*f.names[u] - 'a') & 1) + 1;
    for (size_t u = 7; u; --u) {
      masks[u] = masks[2*u] & masks[2*u+1];
      if (!masks[u]) masks[u] = masks[2*u] | masks[2*u+1];
    }
    for (size_t u = 1; u < 16; ++u) {
      const auto parent = states[u/2][j] == 'C' ? 2u : 1u;
      states[u][j] = ((masks[u] & parent) ? parent : masks[u]) == 1 ? 'A' : 'C';
    }
  }
  build_fixture(f, memory, g, err);
}

unsigned collect(const graph& g, uint64_t u, bool* seen) {
  const auto& n = g.nodes[u];
  unsigned result{};
  if (!n.outgoing_count) result = 1u << (g.strings[n.compat_sample.offset] - 'a');
  for (size_t j = 0; j < n.outgoing_count; ++j) {
    const auto child = g.edges[g.outgoing[n.outgoing_begin + j]].child;
    auto group = collect(g, child, seen);
    NC_CHECK(!(result & group));
    result |= group;
  }
  seen[result] = true;
  return result;
}

struct context {
  memory_budget memory{16 * mib};
  error err{};
  graph literal{}, source{};
  plateau_detail::tree initial{memory};
  buffer<uint64_t> names{memory}, source_names{memory}, ranks{memory};
  buffer<joint_span> tree{memory}, old{memory};
  buffer<joint_pattern> patterns{memory};
  topology_bound_meter work{100'000'000};
  joint_bundle_options policy{.contacts = 4, .trials = 128};
  unsigned required{}, forbidden{}, seen{}, first[4]{}, total{};
  uint64_t hash{}, stop_at{};
  bool nested{}, donor{}, restored{}, expanded{}, shared_charge{}, check_shape{};
  uint64_t last[5]{};
  bool amplified{};

  joint_span key(unsigned mask) {
    const auto start = ranks.size();
    for (unsigned i = 0; i < 8; ++i) if ((mask >> i) & 1) NC_CHECK(ranks.push(i, err));
    return {start, ranks.size() - start};
  }
  unsigned read(joint_span g) {
    unsigned bits{};
    for (size_t j = 0; j < g.count; ++j) bits |= 1u << ranks[g.begin + j];
    return bits;
  }
  void index(const graph& g, buffer<uint64_t>& leaves, buffer<joint_span>& covers) {
    NC_CHECK(leaves.resize(8, err) && covers.resize(16, err));
    for (size_t i = 0; i < 16; ++i) {
      bool sets[256]{};
      const auto mask = collect(g, i, sets);
      covers[i] = key(mask);
      if (i >= 8) leaves[__builtin_ctz(mask)] = i;
    }
  }
  void setup() {
    make_tree(false, memory, literal, err);
    make_tree(true, memory, source, err);
    plateau_detail::meter meter{1'000'000, 0, 0, 0, nullptr, err};
    NC_CHECK(initial.initialize(literal, meter));
    index(literal, names, tree);
    index(source, source_names, old);
    NC_CHECK(initial.original_costs.size() == 16);
    for (size_t i = 0; i < 16; ++i) {
      size_t k{};
      while (k < patterns.size() && read(patterns[k].key) != columns[i]) ++k;
      if (k == patterns.size()) NC_CHECK(patterns.push({key(columns[i]), 0, i + 1}, err));
      ++patterns[k].weight;
      patterns[k].excess += initial.original_costs[i].cost - 1;
    }
  }

  // Independent count of surviving attachment edges below a removed node.
  uint64_t frontier(uint64_t u, const bool* removed) {
    if (!removed[u]) return 1;
    uint64_t exits{};
    for (size_t j = 0; j < initial.degree(u); ++j) exits += frontier(initial.child(u, j), removed);
    return exits;
  }

  static bool verify(void* payload, const joint_contact_trial& trial, bool& stop) noexcept {
    auto& c = *static_cast<context*>(payload);
    NC_CHECK(trial.count && trial.count <= 4 && trial.connectors.size() == 1);
    NC_CHECK(trial.carrier == trial.connectors[0].carrier);
    NC_CHECK(c.literal.edges[trial.exterior_edge].child == trial.carrier);
    NC_CHECK(trial.displaced == trial.displaced_nodes.size());
    memory_budget scratch{4 * mib}, staging{4 * mib}, destination{4 * mib};
    plateau_detail::meter work{1'000'000, 0, 0, 0, nullptr, c.err};
    graph actual;
    uint64_t score{}, ua{};
    NC_CHECK(plateau_detail::publish(c.initial, trial.layout, trial.links, trial.connectors,
              actual, options(destination), scratch, staging, {}, work, score, ua));
    bool sets[256]{};
    NC_CHECK(collect(actual, actual.root, sets) == 255);
    if (c.required) NC_CHECK(sets[c.required]);
    if (c.forbidden) NC_CHECK(!sets[c.forbidden]);
    if (c.check_shape) {
      bool shape{};
      for (unsigned i = 0; i < 256; ++i) shape |= sets[i] && (i & 7) == 5;
      NC_CHECK(shape);
    }
    uint64_t debit{};
    for (const auto& g : c.patterns) if (!g.excess && !sets[c.read(g.key)]) debit += g.weight;
    NC_CHECK(trial.debit == debit);
    bool removed[16]{};
    for (auto v : trial.displaced_nodes) removed[v] = true;
    if (c.policy.order == joint_bundle_order::exposure) {
      uint64_t mass{}, replicated{};
      for (auto v : trial.displaced_nodes) {
        const auto p = c.initial.parents[v];
        genome_difference_cursor cursor{};
        genome_difference change{};
        const auto& g = c.literal;
        NC_CHECK(g.genome_storage.begin_difference(g.nodes[p].genome, g.nodes[v].genome, cursor, c.err));
        const auto copies = c.frontier(v, removed) - 1;
        while (g.genome_storage.next_difference(cursor, change)) { ++mass; replicated += copies; }
      }
      NC_CHECK(mass == trial.exposure && replicated == trial.fanout);
      NC_CHECK(score <= c.initial.total + replicated);
      NC_CHECK(c.last[trial.count] <= replicated);
      c.last[trial.count] = replicated;
      c.amplified |= replicated > mass;
    } else NC_CHECK(!trial.exposure && !trial.fanout);
    bool ac{}, bd{};
    uint64_t restored{};
    for (size_t i = 0; i < trial.count; ++i) {
      const auto& x = trial.contacts[i];
      const auto mask = c.read(x.key);
      NC_CHECK(sets[mask]);
      ac |= mask == 5; bd |= mask == 10;
      if (x.support_node != UINT64_MAX) { NC_CHECK(removed[x.support_node]); ++restored; }
      if (x.donor != UINT64_MAX) {
        NC_CHECK(c.read(c.old[x.donor]) == mask && !trial.donor_edges.empty());
        c.donor = true;
      }
      for (size_t j = 0; j < trial.count; ++j) {
        if (!((x.prerequisites >> j) & 1)) continue;
        const auto child = c.read(trial.contacts[j].key);
        NC_CHECK(child != mask && (child & mask) == child && trial.nested);
      }
      c.hash = (c.hash ^ mask) * 1099511628211ULL;
    }
    NC_CHECK(restored == trial.restored);
    if (ac && bd) {
      NC_CHECK(debit == 5);
      c.shared_charge = true;
    }
    for (auto v : trial.displaced_nodes) NC_CHECK(!sets[c.read(c.tree[v])]);
    for (auto e : trial.donor_edges) NC_CHECK(e < c.source.edges.size());
    if (c.total < 4) c.first[c.total] = unsigned(trial.count);
    ++c.total;
    c.seen |= 1u << trial.count;
    c.expanded |= trial.opening != 0;
    c.restored |= trial.restored != 0;
    c.nested |= trial.nested;
    stop = c.total == c.stop_at;
    return true;
  }

  bool run(unsigned request, unsigned primary, bool include) {
    seen = total = 0;
    hash = 0;
    required = include ? request : 0;
    forbidden = include ? 0 : request;
    const joint_contact_input input{initial, source, names, source_names, ranks, old,
        tree, patterns, key(request), key(primary), include, policy, memory, work, err};
    return generate_joint_contacts(input, this, verify);
  }
};
} // namespace

int main() {
  context c;
  c.setup();
  stage = "all-orders";
  NC_CHECK(c.run(5, 5, true));
  NC_CHECK(c.seen == 30 && c.total >= 4);
  for (unsigned i = 0; i < 4; ++i) NC_CHECK(c.first[i] == i + 1);
  NC_CHECK(c.nested && c.restored && c.expanded && c.donor && c.shared_charge);
  stage = "absent";
  c.policy.order = joint_bundle_order::direct;
  NC_CHECK(c.run(3, 5, false) && c.seen == 30);
  stage = "satisfied";
  NC_CHECK(c.run(3, 3, true) && c.seen == 30);
  stage = "incoming-mass";
  c.policy.order = joint_bundle_order::exposure;
  NC_CHECK(c.run(3, 5, false) && c.seen == 30 && c.amplified);
  stage = "triple";
  c.check_shape = c.policy.triple = true;
  c.policy.a = 0; c.policy.b = 2; c.policy.c = 1;
  c.policy.order = joint_bundle_order::random;
  c.stop_at = 8;
  NC_CHECK(c.run(0, 0, true) && c.total == 8 && c.seen == 30);
  const auto digest = c.hash;
  NC_CHECK(c.run(0, 0, true) && c.hash == digest);
  ++c.policy.seed;
  NC_CHECK(c.run(0, 0, true) && c.hash != digest);
  stage = "limits";
  c.work = {1};
  NC_CHECK(!c.run(0, 0, true) && !c.total && c.work.stop == topology_bound_stop::work_limit);
  c.work = {100'000};
  c.policy.c = 2;
  NC_CHECK(!c.run(0, 0, true) && !c.total && c.err.code == errc::invalid_graph);
  puts("joint contact controls passed");
}
