#include "larch3_joint_request.hpp"
#include "larch3_joint_contacts.hpp"
#include "larch3_joint_pricing.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_plateau_pairs.hpp"
#include "topology_certify_intake.hpp"
#include "topology_certify_block_witness.hpp"

#include <larch3/save_native.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3 {
namespace {
using namespace topology_intake;
using plateau_detail::none;
using plateau_detail::layout_node;
using io_writer = ogi::io::json_writer;
constexpr size_t site_cap = 48, request_cap = 64;
constexpr uint64_t max_file = uint64_t{512} << 20;
constexpr uint64_t quote_cells = 2'000'000, quote_products = 4096;

using span = joint_span;
struct proposal {
  span names{};
  uint64_t weight{}, first{}, conflicts{}, present{}, absent{};
  uint64_t owner{none}, literal{none};
  uint64_t outside_crossings{}, competitor{}, second_competitor{};
};
struct attachment {
  uint64_t from{}, to{}, pattern{}, carrier{}, priority{};
};
struct trial_price {
  const char* method{};
  uint64_t total{}, ua{}, work{}, opening{}, restored{}, displaced{}, credit{}, debit{}, exposure{}, fanout{};
  uint64_t contacts{}, ids[4]{none, none, none, none};
  uint64_t key_hashes[4]{}, pilot_total{none}, mode_rank{none};
  bool nested{}, triple{};
  attachment move{};
};
struct quote {
  uint64_t with{none}, without{none}, with_index{}, without_index{}, products{};
  bool complete{};
};

uint64_t arc(const graph& g, uint64_t node, size_t i) noexcept {
  return g.outgoing[g.nodes[node].outgoing_begin + i];
}

struct engine {
  memory_budget& memory;
  topology_bound_meter& work;
  joint_request_report& report;
  error& err;
  uint64_t generation, cutoff;
  const joint_bundle_options* bundles{};
  graph source{}, literal{};
  buffer<uint64_t> old_names{memory, true}, names{memory, true}, ranks{memory, true};
  buffer<span> old{memory, true}, tree{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> deviations{memory, true};
  topology_bound_report basis{};
  ogi::sha256_digest source_pin{}, input_pin{}, output_pin{};
  buffer<proposal> requests{memory, true};
  buffer<joint_pattern> patterns{memory, true};
  buffer<uint8_t> membership{memory, true};
  buffer<uint64_t> chosen{memory, true}, costs{memory, true};
  buffer<layout_node> layout{memory, true};
  buffer<uint64_t> links{memory, true}, donor_edges{memory, true};
  buffer<plateau_detail::connector> connectors{memory, true};
  quote restricted{};
  uint64_t incumbent{}, original_ua{}, selected{none}, carrier{none}, donor{none}, enclosing{none};
  bool include{}, sampled{}, reused{}, old_parse{};
  span requested{}, remainder{};
  uint64_t companion{}, opened{}, requested_owner{none};
  buffer<trial_price> prices{memory, true};
  buffer<uint64_t> displaced_nodes{memory, true};
  buffer<uint8_t> triple_tree{memory, true}, triple_layout{memory, true};
  joint_contact contacts[4]{};
  joint_pilot_report pilot{};
  uint64_t winner{none}, exterior_edge{none}, menu_work{};
  bool bundled{}, work_capped{}, preserve{}, attachment_cap{};

  bool invalid(const char* explanation) noexcept {
    return fail(err, errc::invalid_graph, 0, explanation);
  }

  // Every alternative of one physical slot has the same terminal set by
  // validate_semantics. Use just its first edge to build a sorted key.
  bool covers(const graph& g, const buffer<uint64_t>& leaves, buffer<span>& result) noexcept {
    if (!work.take(g.nodes.size()) || !result.resize(g.nodes.size(), err)) return false;
    for (size_t i = 0; i < leaves.size(); ++i) {
      result[leaves[i]] = {ranks.size(), 1};
      if (!ranks.push(i, err)) return false;
    }
    for (size_t p = g.topological.size(); p; --p) {
      const auto u = g.topological[p - 1];
      const auto& n = g.nodes[u];
      if (!n.outgoing_count) continue;
      if (!work.take(n.outgoing_count)) return false;
      const auto begin = ranks.size();
      uint64_t next{};
      for (size_t i = 0; i < n.outgoing_count; ++i) {
        const auto& e = g.edges[arc(g, u, i)];
        if (e.clade < next) continue;
        if (e.clade != next++) return invalid("joint request found noncontiguous child slots");
        const auto row = result[e.child];
        if (!work.take(row.count * 32)) return false;
        for (size_t j = 0; j < row.count; ++j)
          if (!ranks.push(ranks[row.begin + j], err)) return false;
      }
      result[u] = {begin, ranks.size() - begin};
      if (u == g.root && (next != 1 || result[u].count != leaves.size()))
        return invalid("joint request requires one UA slot covering all names");
      ogi::sort(ranks.data() + begin, ranks.end(), [](auto a, auto b) { return a < b; });
    }
    return true;
  }

  bool equal(span a, span b) const noexcept {
    if (a.count != b.count) return false;
    for (size_t i = 0; i < a.count; ++i)
      if (ranks[a.begin + i] != ranks[b.begin + i]) return false;
    return true;
  }

  size_t common(span a, span b) const noexcept {
    size_t i{}, j{}, count{};
    while (i < a.count && j < b.count) {
      const auto x = ranks[a.begin + i], y = ranks[b.begin + j];
      count += x == y;
      i += x <= y;
      j += y <= x;
    }
    return count;
  }

  bool find(const buffer<span>& table, span key, uint64_t& index) noexcept {
    index = none;
    for (size_t i = 0; i < table.size(); ++i) {
      if (!work.take(1 + (table[i].count == key.count ? key.count : 0))) return false;
      if (equal(key, table[i])) { index = i; break; }
    }
    return true;
  }

  bool read(const char* snapshot, const char* path, bool seal = true) noexcept {
    uint64_t cells{};
    return load_joint_graph(snapshot, source, memory, work, err) &&
           collect_leaves(source, false, old_names, work, err) &&
           check_routes(source, memory, work, nullptr, nullptr, err) &&
           load_joint_graph(path, literal, memory, work, err) &&
           collect_leaves(literal, true, names, work, err) &&
           check_routes(literal, memory, work, &incumbent, &original_ua, err) &&
           same_observations(source, old_names, literal, names, work, err) &&
           score_topology_block_literal(literal, incumbent, memory, work, costs, err) &&
           census(literal, names, columns, cells, memory, work, basis, err) &&
           gather_columns(literal, names, columns, cells, memory, deviations, work, err) &&
           (!seal || (pin_literal(source, old_names, memory, work, source_pin, err) &&
                      pin_literal(literal, names, memory, work, input_pin, err))) &&
           covers(source, old_names, old) && covers(literal, names, tree);
  }

  // An original with exactly one non-reference state costs one only
  // when its deviations form a clade, also on a multifurcating tree.
  // Distinct coordinates sharing this carrier pay separately.
  bool nominate() noexcept {
    buffer<uint64_t> head{memory, true}, id{memory, true}, order{memory, true};
    if (!work.take(columns.size()) || !membership.resize(columns.size(), err) ||
        !head.resize(columns.size(), err) || !id.resize(columns.size(), err)) return false;
    for (size_t i = 0; i < columns.size(); ++i) {
      const auto& col = columns[i];
      if (!work.take(1 + col.size)) return false;
      if (col.size < 2 || col.size >= names.size()) continue;
      const span key{ranks.size(), col.size};
      uint64_t hash = 14695981039346656037ULL;
      for (size_t j = 0; j < col.size; ++j) {
        if (col.deviations[j].mask != col.deviations[0].mask) break;
        hash = (hash ^ col.deviations[j].leaf) * 1099511628211ULL;
        if (!ranks.push(col.deviations[j].leaf, err)) return false;
      }
      if (ranks.size() == key.begin + key.count) {
        if (!costs[i]) return invalid("variable joint request coordinate has zero literal cost");
        auto& bucket = head[hash % head.size()];
        uint64_t k = bucket;
        for (; k; k = patterns[k - 1].next) {
          if (!work.take(1 + key.count)) return false;
          if (equal(patterns[k - 1].key, key)) break;
        }
        if (!k) {
          if (!patterns.push({key, bucket, i + 1, 1, costs[i] - 1}, err) ||
              !order.push(patterns.size() - 1, err)) return false;
          id[i] = bucket = patterns.size();
          continue;
        }
        id[i] = k;
        ++patterns[k - 1].weight;
        patterns[k - 1].excess += costs[i] - 1;
      }
      if (!ranks.resize(key.begin, err)) return false;
    }
    // Preserve coordinate order on small panels. When crowded, prioritize
    // repeated obligations, then the current literal's excess above one.
    if (order.size() > site_cap) {
      sampled = true;
      if (!work.take(order.size() * 64)) return false;
      ogi::sort(order.begin(), order.end(), [&](uint64_t x, uint64_t y) {
        const auto& a = patterns[x]; const auto& b = patterns[y];
        if (a.weight != b.weight) return a.weight > b.weight;
        if (a.excess != b.excess) return a.excess > b.excess;
        return x < y;
      });
    }
    for (size_t i = 0; i < order.size() && i < site_cap; ++i) {
      const auto& g = patterns[order[i]];
      if (!requests.push({g.key, g.weight, g.first}, err)) return false;
      if (!work.take(id.size())) return false;
      for (size_t j = 0; j < id.size(); ++j)
        if (id[j] == order[i] + 1) membership[j] = uint8_t(i + 1);
    }
    // A represented cut may force several independent losses even
    // without an original that singles out the cut itself.
    for (auto key : old) {
      if (key.count < 2 || key.count >= names.size()) continue;
      if (requests.size() == request_cap) { sampled = true; break; }
      bool seen{};
      for (const auto& r : requests) {
        if (!work.take(1 + (key.count == r.names.count ? key.count : 0))) return false;
        if (equal(r.names, key)) { seen = true; break; }
      }
      if (!seen && !requests.push({key}, err)) return false;
    }
    if (!sampled) return true;
    // Even when only a few cuts are nominated, inspect every eligible
    // original for a crossing. Columns outside the retained conflict graph
    // are never used again by its matching. A grammar nomination may pick
    // up its own original positions here.
    buffer<uint64_t> incidence{memory, true};
    if (!work.take(names.size()) || !incidence.resize(names.size(), err)) return false;
    for (size_t i = 0; i < requests.size(); ++i) {
      const auto key = requests[i].names;
      if (!work.take(key.count)) return false;
      for (size_t j = 0; j < key.count; ++j)
        incidence[ranks[key.begin + j]] |= uint64_t{1} << i;
    }
    for (size_t s = 0; s < id.size(); ++s) {
      if (!work.take()) return false;
      if (!id[s] || membership[s]) continue;
      const auto& c = columns[s];
      size_t hits[request_cap]{};
      if (!work.take(requests.size() + c.size)) return false;
      for (size_t j = 0; j < c.size; ++j) {
        auto mask = incidence[c.deviations[j].leaf];
        if (!work.take(__builtin_popcountll(mask))) return false;
        while (mask) { ++hits[__builtin_ctzll(mask)]; mask &= mask - 1; }
      }
      for (size_t i = 0; i < requests.size(); ++i) {
        if (hits[i] != c.size || hits[i] != requests[i].names.count) continue;
        membership[s] = uint8_t(i + 1);
        auto& r = requests[i];
        if (!r.first) r.first = s + 1;
        ++r.weight;
        break;
      }
      if (membership[s]) continue;
      for (size_t i = 0; i < requests.size(); ++i) {
        auto& r = requests[i];
        if (!hits[i] || hits[i] == c.size || hits[i] == r.names.count) continue;
        if (!r.competitor) r.competitor = s + 1;
        else if (!r.second_competitor) r.second_competitor = s + 1;
        ++r.outside_crossings;
      }
    }
    return true;
  }

  bool collect() noexcept {
    if (!nominate()) return false;
    for (size_t i = 0; i < requests.size(); ++i) {
      auto& a = requests[i];
      if (!find(old, a.names, a.owner) || !find(tree, a.names, a.literal)) return false;
      for (size_t j = 0; j < i; ++j) {
        auto& b = requests[j];
        if (!work.take(a.names.count + b.names.count)) return false;
        const auto size = common(a.names, b.names);
        if (size && size < a.names.count && size < b.names.count) {
          a.conflicts |= uint64_t{1} << j;
          b.conflicts |= uint64_t{1} << i;
        }
      }
    }
    return true;
  }

  // Relative to distinct-state floors, each omitted carrier pays
  // one per original. On remaining originals match crossing pairs
  // greedily. Each unit is used at most once in each branch.
  uint64_t price(uint64_t omitted) const noexcept {
    uint64_t value = basis.distinct_floor, left[request_cap]{};
    for (size_t i = 0; i < requests.size(); ++i) {
      if ((omitted >> i) & 1) value += requests[i].weight;
      else left[i] = requests[i].weight;
    }
    for (size_t i = 0; i < requests.size(); ++i) {
      for (size_t j = i + 1; left[i] && j < requests.size(); ++j) {
        if (!((requests[i].conflicts >> j) & 1)) continue;
        const auto take = left[i] < left[j] ? left[i] : left[j];
        value += take;
        left[i] -= take;
        left[j] -= take;
      }
    }
    return value;
  }

  bool select() noexcept {
    uint64_t priority{}, margin{}, weight{};
    for (size_t i = 0; i < requests.size(); ++i) {
      auto& r = requests[i];
      if (!work.take(2 * requests.size() * (requests.size() + 1))) return false;
      r.present = price(r.conflicts) + r.outside_crossings;
      r.absent = price(uint64_t{1} << i);
      if ((r.literal == none ? r.absent : r.present) > incumbent)
        return invalid("joint request branch floor exceeds its incumbent");
      ++report.scanned;
      if (!r.weight && !r.outside_crossings && r.present == r.absent) continue;
      const bool want = r.present <= r.absent;
      const auto low = want ? r.present : r.absent, high = want ? r.absent : r.present;
      const bool change = want != (r.literal != none);
      const uint64_t rank = 16 * (low <= cutoff && high > cutoff) + 8 * change +
                            4 * (high != low) + 2 * want + (r.owner == none);
      if (selected != none && (rank < priority ||
          (rank == priority && (high - low < margin ||
            (high - low == margin && r.weight <= weight))))) continue;
      selected = i;
      include = want;
      priority = rank;
      margin = high - low;
      weight = r.weight;
    }
    if (selected == none) { report.status = "no_request"; return true; }
    const auto& r = requests[selected];
    report.present = r.present;
    report.absent = r.absent;
    report.required = r.absent > cutoff && r.present <= cutoff;
    report.forbidden = r.present > cutoff && r.absent <= cutoff;
    report.represented = r.owner != none;
    report.positions = r.weight;
    report.site = r.first;
    for (size_t i = 0; i < requests.size(); ++i) {
      if (!((r.conflicts >> i) & 1) || !requests[i].weight) continue;
      if (!report.site) report.site = requests[i].first;
      else { report.other_site = requests[i].first; break; }
    }
    if (r.competitor && !report.other_site) {
      if (report.site) report.other_site = r.competitor;
      else { report.site = r.competitor; report.other_site = r.second_competitor; }
    }
    // Locate the nearest source cover. In a missing request one of its
    // slots crosses the request or several slots must be grouped anew.
    for (size_t i = 0; i < old.size(); ++i) {
      if (!work.take()) return false;
      if (i == source.root || old[i].count < r.names.count ||
          (enclosing != none && old[i].count >= old[enclosing].count)) continue;
      if (!work.take(old[i].count + r.names.count)) return false;
      if (common(old[i], r.names) == r.names.count) enclosing = i;
    }
    if (enclosing == none) return invalid("no enclosing grammar cover");
    if (names.size() <= 64)
      for (size_t j = 0; j < r.names.count; ++j) report.cut |= uint64_t{1} << ranks[r.names.begin + j];
    report.status = "quoted";
    return true;
  }

  // One common choice per physical child slot across all sites. Choices
  // below bypassed nodes may duplicate a parse but never change its score.
  // Leave both restricted minima unknown above the bounded product scope.
  bool pick(uint64_t index) noexcept {
    if (!work.take(source.edges.size() + source.nodes.size())) return false;
    for (size_t u = 0; u < source.nodes.size(); ++u) {
      const auto& n = source.nodes[u];
      for (size_t i = 0; i < n.outgoing_count;) {
        const auto group = source.edges[arc(source, u, i)].clade;
        size_t end = i + 1;
        while (end < n.outgoing_count && source.edges[arc(source, u, end)].clade == group) ++end;
        chosen[n.outgoing_begin + group] = arc(source, u, i + index % (end - i));
        index /= end - i;
        i = end;
      }
    }
    return true;
  }

  size_t degree(uint64_t u) const noexcept {
    const auto n = source.nodes[u].outgoing_count;
    return n ? source.edges[arc(source, u, n - 1)].clade + 1 : 0;
  }

  bool quote_source() noexcept {
    const auto nodes = source.nodes.size();
    if (!work.take(source.edges.size() + nodes) || !chosen.resize(source.edges.size(), err)) return false;
    if (nodes > quote_cells / columns.size()) return pick(0);
    uint64_t products = 1;
    for (size_t u = 0; u < nodes; ++u) {
      const auto count = source.nodes[u].outgoing_count;
      for (size_t i = 0; i < count;) {
        const auto group = source.edges[arc(source, u, i)].clade;
        size_t end = i + 1;
        while (end < count && source.edges[arc(source, u, end)].clade == group) ++end;
        if (products > quote_products / (end - i)) return pick(0);
        products *= end - i;
        i = end;
      }
    }
    if (products > quote_cells / columns.size() / nodes) return pick(0);
    buffer<uint64_t> cost{memory, true};
    buffer<uint8_t> masks{memory, true}, has{memory, true};
    if (!cost.resize(nodes, err) || !has.resize(nodes, err) ||
        !masks.resize(nodes * columns.size(), err)) return false;
    for (size_t s = 0; s < columns.size(); ++s) {
      const auto& c = columns[s];
      if (!work.take(1 + old_names.size() + c.size)) return false;
      for (auto v : old_names) masks[s * nodes + v] = c.reference_mask;
      for (size_t i = 0; i < c.size; ++i) {
        const auto d = c.deviations[i];
        masks[s * nodes + old_names[d.leaf]] = d.mask;
      }
    }
    const auto key = requests[selected].names;
    for (uint64_t t = 0; t < products; ++t) {
      if (!pick(t)) return false;
      for (size_t p = nodes; p; --p) {
        const auto u = source.topological[p - 1], d = degree(u);
        if (!work.take(1 + d + (old[u].count == key.count ? key.count : 0))) return false;
        has[u] = equal(key, old[u]);
        if (!d) continue;
        const auto children = chosen.data() + source.nodes[u].outgoing_begin;
        cost[u] = 0;
        for (size_t i = 0; i < d; ++i) {
          const auto v = source.edges[children[i]].child;
          has[u] |= has[v];
          cost[u] += cost[v];
        }
        for (size_t s = 0; s < columns.size(); ++s) {
          if (!work.take(4 * d + 1)) return false;
          auto* row = masks.data() + s * nodes;
          if (u == source.root) {
            cost[u] += !(columns[s].reference_mask & row[source.edges[children[0]].child]);
            continue;
          }
          size_t votes[4]{}, best{};
          for (size_t i = 0; i < d; ++i) {
            const auto m = row[source.edges[children[i]].child];
            for (size_t b = 0; b < 4; ++b) votes[b] += (m >> b) & 1;
          }
          uint8_t mask{};
          for (size_t b = 0; b < 4; ++b) {
            if (votes[b] > best) { best = votes[b]; mask = 0; }
            if (votes[b] == best) mask |= uint8_t(1u << b);
          }
          cost[u] += d - best;
          row[u] = mask;
        }
      }
      const bool found = has[source.root];
      auto& best = found ? restricted.with : restricted.without;
      auto& index = found ? restricted.with_index : restricted.without_index;
      if (cost[source.root] < best) { best = cost[source.root]; index = t; }
    }
    restricted.products = products;
    restricted.complete = true;
    if ((restricted.with != none) != report.represented ||
        restricted.with < report.present || restricted.without < report.absent)
      return invalid("joint request grammar price contradicts structure or branch floors");
    return pick(include ? restricted.with_index : restricted.without_index);
  }

  bool atom(uint64_t u, uint64_t& index) noexcept {
    index = layout.size();
    return layout.push({u}, err);
  }

  bool join(size_t first, uint64_t& index) noexcept {
    const auto n = links.size() - first;
    if (!n) return invalid("empty joint request fragment");
    if (n == 1) { index = links[first]; links.pop(); return true; }
    index = layout.size();
    return layout.push({none, first, n}, err);
  }

  // Read one physical parse under a named donor root. Rebind every
  // terminal through the exact shared observation ranking, never by ID.
  bool fragment(uint64_t root, uint64_t& index) noexcept {
    buffer<uint64_t> queue{memory, true}, mapped{memory, true};
    if (!work.take(source.nodes.size()) || !mapped.resize(source.nodes.size(), err) ||
        !queue.push(root, err)) return false;
    for (size_t i = 0; i < queue.size(); ++i) {
      const auto u = queue[i];
      if (!work.take(1 + degree(u))) return false;
      for (size_t j = 0; j < degree(u); ++j) {
        const auto e = chosen[source.nodes[u].outgoing_begin + j];
        if (!queue.push(source.edges[e].child, err) || !donor_edges.push(e, err)) return false;
      }
    }
    for (size_t i = queue.size(); i; --i) {
      const auto u = queue[i - 1], first = links.size();
      if (!work.take(1 + degree(u))) return false;
      if (!degree(u)) {
        if (!atom(names[ranks[old[u].begin]], mapped[u])) return false;
        continue;
      }
      for (size_t j = 0; j < degree(u); ++j) {
        const auto e = chosen[source.nodes[u].outgoing_begin + j];
        if (!links.push(mapped[source.edges[e].child], err)) return false;
      }
      if (!join(first, mapped[u])) return false;
    }
    index = mapped[root];
    return true;
  }

  // Keep maximal intact subtrees, suppress empty or unary restrictions
  // and glue the two induced sides back inside their least common carrier.
  bool project(span side, uint64_t& index) noexcept {
    buffer<uint64_t> mapped{memory, true}, queue{memory, true};
    if (!work.take(tree.size()) || !mapped.resize(tree.size(), err) || !queue.push(carrier, err)) return false;
    for (size_t i = 0; i < queue.size(); ++i) {
      const auto u = queue[i], n = literal.nodes[u].outgoing_count;
      if (!work.take(1 + tree[u].count + side.count)) return false;
      const auto count = common(tree[u], side);
      if (!count) { mapped[u] = none; continue; }
      if (count == tree[u].count) {
        if (!atom(u, mapped[u])) return false;
        continue;
      }
      mapped[u] = none - 1;
      if (!work.take(n)) return false;
      for (size_t j = 0; j < n; ++j)
        if (!queue.push(literal.edges[arc(literal, u, j)].child, err)) return false;
    }
    for (size_t i = queue.size(); i; --i) {
      const auto u = queue[i - 1];
      if (mapped[u] != none - 1) continue;
      const auto first = links.size(), n = literal.nodes[u].outgoing_count;
      if (!work.take(1 + n)) return false;
      for (size_t j = 0; j < n; ++j) {
        const auto v = literal.edges[arc(literal, u, j)].child;
        if (mapped[v] != none && !links.push(mapped[v], err)) return false;
      }
      if (!join(first, mapped[u])) return false;
    }
    index = mapped[carrier];
    return true;
  }

  // Dissolving an old clade alone cannot improve its optimal score.
  // Instead require one incompatible original's carrier. This guarantees
  // absence and replaces the exposed part by a constructive refinement.
  // Rank up to 32 high-support candidates by multiplicity per displaced
  // incumbent clade. This is a steering heuristic, not a branch price.
  bool crossing_partner() noexcept {
    const auto key = requests[selected].names;
    buffer<uint8_t> in_cut{memory, true};
    buffer<uint64_t> candidates{memory, true}, hits{memory, true};
    if (!work.take(names.size() + key.count) || !in_cut.resize(names.size(), err)) return false;
    for (size_t j = 0; j < key.count; ++j) in_cut[ranks[key.begin + j]] = 1;
    for (size_t i = 0; i < patterns.size(); ++i) {
      const auto other = patterns[i].key;
      if (!work.take(1 + other.count)) return false;
      uint64_t shared{};
      for (size_t j = 0; j < other.count; ++j) shared += in_cut[ranks[other.begin + j]];
      if (shared && shared < key.count && shared < other.count && !candidates.push(i, err)) return false;
    }
    if (candidates.empty()) return invalid("no original crosses the proposed exclusion");
    if (!work.take(candidates.size() * 64) || !hits.resize(tree.size(), err)) return false;
    ogi::sort(candidates.begin(), candidates.end(), [&](uint64_t x, uint64_t y) {
      const auto& a = patterns[x]; const auto& b = patterns[y];
      if (a.weight != b.weight) return a.weight > b.weight;
      if (a.key.count != b.key.count) return a.key.count < b.key.count;
      return x < y;
    });
    uint64_t best{};
    for (size_t i = 0; i < candidates.size() && i < 32; ++i) {
      const auto& g = patterns[candidates[i]];
      if (!work.take(tree.size() + g.key.count)) return false;
      for (auto& h : hits) h = 0;
      for (size_t j = 0; j < g.key.count; ++j) hits[names[ranks[g.key.begin + j]]] = 1;
      uint64_t displaced{};
      for (size_t p = literal.topological.size(); p; --p) {
        const auto u = literal.topological[p - 1], n = literal.nodes[u].outgoing_count;
        if (!work.take(1 + n)) return false;
        for (size_t j = 0; j < n; ++j) hits[u] += hits[literal.edges[arc(literal, u, j)].child];
        displaced += hits[u] && hits[u] < tree[u].count && hits[u] < g.key.count;
      }
      if (!displaced) return invalid("crossing partner displaces no incumbent clade");
      if (best && g.weight * opened <= best * displaced) continue;
      best = g.weight;
      companion = g.first;
      requested = g.key;
      opened = displaced;
    }
    report.site = requests[selected].first;
    if (report.site) report.other_site = companion;
    else {
      report.site = companion;
      report.other_site = 0;
      for (const auto i : candidates) {
        if (patterns[i].first == companion) continue;
        report.other_site = patterns[i].first;
        break;
      }
    }
    return true;
  }

  bool construct(uint64_t& root) noexcept {
    const auto slot = literal.nodes[literal.root].outgoing_begin;
    const auto top = literal.edges[literal.outgoing[slot]].child;
    if (restricted.complete && (include ? restricted.with : restricted.without) != none) {
      // A represented direction has a coherent conditioned source parse.
      old_parse = true;
      carrier = top;
      while (literal.nodes[carrier].outgoing_count == 1) {
        if (!work.take()) return false;
        carrier = literal.edges[arc(literal, carrier, 0)].child;
      }
      const auto e = chosen[source.nodes[source.root].outgoing_begin];
      donor = source.edges[e].child;
      return donor_edges.push(e, err) && fragment(donor, root);
    }
    requested = requests[selected].names;
    if (!include && !crossing_partner()) return false;
    if (!find(old, requested, requested_owner)) return false;
    for (size_t p = literal.topological.size(); p; --p) {
      const auto u = literal.topological[p - 1];
      if (!work.take()) return false;
      if (tree[u].count < requested.count) continue;
      if (!work.take(tree[u].count + requested.count)) return false;
      if (common(tree[u], requested) == requested.count) { carrier = u; break; }
    }
    if (carrier == none || carrier == literal.root) return invalid("joint request has no carrier");
    const auto whole = tree[carrier];
    remainder = {ranks.size(), whole.count - requested.count};
    if (!work.take(whole.count)) return false;
    size_t pos{};
    for (size_t i = 0; i < whole.count; ++i) {
      const auto rank = ranks[whole.begin + i];
      if (pos < requested.count && rank == ranks[requested.begin + pos]) ++pos;
      else if (!ranks.push(rank, err)) return false;
    }
    uint64_t a{}, b{};
    if (!project(requested, a) || !find(old, remainder, donor)) return false;
    reused = donor != none && remainder.count > 1;
    if (reused ? !fragment(donor, b) : !project(remainder, b)) return false;
    const auto first = links.size();
    return links.push(a, err) && links.push(b, err) && join(first, root);
  }

  // Preserve the induced shape outside an opening. Low bits are membership
  // of a,b,c. The fourth bit records a displayed (a,b)|c below this node.
  static uint8_t mark(uint8_t mask) noexcept {
    return (mask & 7) == 3 ? uint8_t(mask | 8) : mask;
  }

  bool prepare_triple() noexcept {
    if (!bundles->triple) return true;
    if (!work.take(literal.nodes.size() + literal.edges.size()) ||
        !triple_tree.resize(literal.nodes.size(), err)) return false;
    triple_tree[names[bundles->a]] = 1;
    triple_tree[names[bundles->b]] = 2;
    triple_tree[names[bundles->c]] = 4;
    for (size_t p = literal.topological.size(); p; --p) {
      const auto u = literal.topological[p - 1];
      for (size_t j = 0; j < literal.nodes[u].outgoing_count; ++j)
        triple_tree[u] |= triple_tree[literal.edges[arc(literal, u, j)].child];
      triple_tree[u] = mark(triple_tree[u]);
    }
    return true;
  }

  bool shape(const buffer<layout_node>& nodes, const buffer<uint64_t>& children,
             const plateau_detail::connector& opening, topology_bound_meter& meter,
             bool& realized) noexcept {
    if (!bundles->triple) return true;
    if (!meter.take(nodes.size() + children.size()) || !triple_layout.resize(nodes.size(), err))
      return false;
    // A replacement can change this triple only if it spans all three tips.
    const auto prior = triple_tree[opening.carrier];
    realized = (triple_tree[literal.root] & 8) != 0;
    if ((prior & 7) != 7) return true;
    for (size_t i = 0; i < nodes.size(); ++i) {
      const auto& n = nodes[i];
      if (n.atom != none) {
        if (n.atom >= triple_tree.size()) return invalid("unknown atom in contact layout");
        triple_layout[i] = triple_tree[n.atom];
        continue;
      }
      if (n.first > children.size() || n.count > children.size() - n.first)
        return invalid("invalid contact layout child span");
      uint8_t mask{};
      for (size_t j = 0; j < n.count; ++j) {
        const auto v = children[n.first + j];
        if (v >= i) return invalid("contact layout requires bottom-up links");
        mask |= triple_layout[v];
      }
      triple_layout[i] = mark(mask);
    }
    realized = (triple_layout[opening.root] & 8) != 0;
    return true;
  }

  template<class T> bool copy(buffer<T>& output, const buffer<T>& input) noexcept {
    if (!output.resize(input.size(), err)) return false;
    for (size_t i = 0; i < input.size(); ++i) output[i] = input[i];
    return true;
  }

  // The original one-contact answer is trial zero when it exists. Each
  // additional proposal is one complete simultaneous replacement. Never
  // substitute the sum of single-contact gains for a joint price.
  bool price_trial(joint_pricer& pricer, topology_bound_meter& meter,
                   const joint_contact_trial* t, const attachment* move = nullptr) noexcept {
    const auto start = meter.used;
    const auto& nodes = t ? t->layout : layout;
    const auto& children = t ? t->links : links;
    const auto& scope = t ? t->connectors : connectors;
    if (scope.size() != 1 || (t && (!t->count || t->count > bundles->contacts ||
        t->carrier != scope[0].carrier || !t->method)))
      return invalid("invalid contact proposal scope");
    trial_price q{};
    if (!meter.take(1) || !pricer.price(nodes, children, scope, q.total) ||
        !shape(nodes, children, scope[0], meter, q.triple)) return false;
    q.ua = pricer.ua;
    if (selected != none && q.total < (include || preserve ? report.present : report.absent))
      return invalid("priced contact proposal contradicts its branch floor");
    if (move) q.move = *move;
    q.contacts = t ? t->count : 1;
    q.method = t ? t->method : old_parse ? "conditioned_parse" : include ? "partition" : "crossing_partition";
    if (t) {
      q.opening = t->opening;
      q.displaced = t->displaced;
      q.restored = t->restored;
      q.credit = t->credit;
      q.debit = t->debit;
      q.exposure = t->exposure;
      q.fanout = t->fanout;
      q.nested = t->nested;
      q.pilot_total = t->pilot_total;
      q.mode_rank = t->mode_rank;
      for (size_t j = 0; j < t->count; ++j) {
        const auto key = t->contacts[j].key;
        if (!key.count || key.begin > ranks.size() || key.count > ranks.size() - key.begin)
          return invalid("invalid contact ranks");
        q.ids[j] = t->contacts[j].id;
        q.key_hashes[j] = t->contacts[j].key_hash;
      }
    }
    const bool better = (selected != none || q.triple) &&
        (winner == none || q.total < prices[winner].total ||
         (q.total == prices[winner].total && q.triple && !prices[winner].triple));
    if (better && t) {
      // Copy the complete winning replacement while its views are live.
      // Charge the entire copy first so a trial work stop keeps the old best.
      if (!meter.take(nodes.size() + children.size() + scope.size() +
                      t->displaced_nodes.size() + t->donor_edges.size() + t->count) ||
          !copy(layout, nodes) || !copy(links, children) || !copy(connectors, scope) ||
          !copy(displaced_nodes, t->displaced_nodes) || !copy(donor_edges, t->donor_edges)) return false;
      for (size_t i = 0; i < t->count; ++i) contacts[i] = t->contacts[i];
      bundled = true;
      old_parse = false;
      carrier = t->carrier;
      exterior_edge = t->exterior_edge;
    }
    q.work = meter.used - start;
    if (!prices.push(q, err)) return false;
    if (better) winner = prices.size() - 1;
    report.trials = prices.size();
    return true;
  }

  // On an unforced absence question, keep the exact cut intact. Join
  // two maximal pieces of an excess pattern by moving one to the incoming
  // edge of the other. The full pattern need not be realized by this move.
  bool attachments(const plateau_detail::tree& t, topology_bound_meter& meter,
                   joint_pricer& pricer) noexcept {
    constexpr size_t cap = 131072;
    const auto n = tree.size(), locked = requests[selected].literal;
    buffer<uint64_t> hits{memory, true}, visited{memory, true}, depth{memory, true};
    buffer<uint8_t> inside{memory, true};
    buffer<attachment> moves{memory, true};
    if (!meter.take(3 * n) || !hits.resize(n, err) || !depth.resize(n, err) ||
        !inside.resize(n, err)) return false;
    for (auto v : t.order) {
      if (v == t.ua) continue;
      const auto parent = t.parents[v];
      depth[v] = depth[parent] + 1;
      inside[v] = parent == locked || inside[parent];
    }
    for (size_t p = 0; p < patterns.size() && !attachment_cap; ++p) {
      const auto& g = patterns[p];
      if (!meter.take()) return false;
      if (!g.excess || g.key.count > 128) continue;
      visited.clear();
      for (size_t i = 0; i < g.key.count; ++i) {
        auto v = names[ranks[g.key.begin + i]];
        while (v != t.ua) {
          if (!meter.take()) return false;
          if (!hits[v]++ && !visited.push(v, err)) return false;
          v = t.parents[v];
        }
      }
      uint64_t atoms[8]{};
      size_t count{};
      if (!meter.take(2 * visited.size())) return false;
      for (auto v : visited) {
        const auto parent = t.parents[v];
        if (hits[v] != tree[v].count || hits[parent] == tree[parent].count) continue;
        if (count < 8) atoms[count] = v;
        ++count;
      }
      for (auto v : visited) hits[v] = 0;
      if (count > 8 || count < 2) continue;
      if (!meter.take(count * count)) return false;
      for (size_t i = 0; i < count && !attachment_cap; ++i) {
        for (size_t j = 0; j < count; ++j) {
          const auto a = atoms[i], b = atoms[j];
          // A move into or out of the proper descendants destroys
          // the target. Moving the entire locked subtree is legal.
          if (t.parents[a] == t.parents[b] || inside[a] != inside[b]) continue;
          auto u = a, v = b;
          uint64_t cost{};
          while (u != v) {
            if (!meter.take()) return false;
            if (depth[u] >= depth[v]) {
              const auto e = literal.incoming[literal.nodes[u].incoming_begin];
              if (!checked_add(cost, 1 + literal.edges[e].mutation_count, cost))
                return fail(err, errc::overflow, u, "attachment cost overflow");
              u = t.parents[u];
            } else v = t.parents[v];
          }
          // Rank lower exposed path mass per current unit of excess
          // first. The exact score decides between priced layouts.
          if (!checked_mul(cost, 1000, cost))
            return fail(err, errc::overflow, u, "attachment priority overflow");
          if (!moves.push({a, b, p, u, cost / g.excess}, err)) return false;
          if (moves.size() == cap) { attachment_cap = true; break; }
        }
      }
    }
    if (moves.empty()) return true;
    if (!meter.take(128 * moves.size())) return false;
    const auto precedes = [](const attachment& a, const attachment& b) noexcept {
      if (a.priority != b.priority) return a.priority < b.priority;
      if (a.pattern != b.pattern) return a.pattern < b.pattern;
      if (a.from != b.from) return a.from < b.from;
      return a.to < b.to;
    };
    // Different patterns can nominate exactly the same ordered pair.
    ogi::sort(moves.begin(), moves.end(), [&](const attachment& a, const attachment& b) {
      if (a.from != b.from) return a.from < b.from;
      if (a.to != b.to) return a.to < b.to;
      return precedes(a, b);
    });
    size_t kept{};
    for (const auto& a : moves) {
      if (kept && moves[kept - 1].from == a.from && moves[kept - 1].to == a.to) continue;
      moves[kept++] = a;
    }
    if (!moves.resize(kept, err)) return false;
    ogi::sort(moves.begin(), moves.end(), precedes);

    buffer<layout_node> nodes{memory, true};
    buffer<uint64_t> children{memory, true}, displaced{memory, true}, empty{memory, true};
    buffer<plateau_detail::connector> scope{memory, true};
    for (const auto& move : moves) {
      if (prices.size() == bundles->trials) break;
      if (!meter.take(3 * n)) return false;
      nodes.clear(); children.clear(); displaced.clear(); scope.clear();
      for (auto& b : inside) b = 0;
      for (auto v : {move.from, move.to}) {
        while (v != move.carrier) {
          v = t.parents[v];
          inside[v] = 1;
          if (v != move.carrier && !displaced.push(v, err)) return false;
        }
      }
      // Only expand the two paths. Every untouched branch remains an
      // intact incumbent atom with its full named subtree.
      for (size_t i = t.order.size(); i > 1; --i) {
        const auto v = t.order[i - 1];
        if (v == move.from) continue;
        if (!inside[v]) {
          if (!inside[t.parents[v]]) continue;
          hits[v] = nodes.size();
          if (!nodes.push({v}, err)) return false;
          if (v == move.to) {
            const auto first = children.size();
            if (!children.push(hits[v], err) || !children.push(nodes.size(), err) ||
                !nodes.push({move.from}, err)) return false;
            hits[v] = nodes.size();
            if (!nodes.push({none, first, 2}, err)) return false;
          }
          continue;
        }
        const auto first = children.size();
        if (!meter.take(t.degree(v))) return false;
        for (size_t j = 0; j < t.degree(v); ++j) {
          const auto c = t.child(v, j);
          if (c != move.from && !children.push(hits[c], err)) return false;
        }
        if (first == children.size()) {
          hits[v] = none;
        } else if (children.size() == first + 1) {
          hits[v] = children[first];
          children.pop();
        } else {
          hits[v] = nodes.size();
          if (!nodes.push({none, first, children.size() - first}, err)) return false;
        }
      }
      if (!scope.push({move.carrier, hits[move.carrier]}, err)) return false;
      const auto a = tree[move.from], b = tree[move.to];
      const span key{ranks.size(), a.count + b.count};
      if (!meter.take(key.count)) return false;
      size_t x{}, y{};
      while (x < a.count || y < b.count) {
        const auto left = x < a.count ? ranks[a.begin + x] : none;
        const auto right = y < b.count ? ranks[b.begin + y] : none;
        if (!ranks.push(left < right ? left : right, err)) return false;
        if (left < right) ++x;
        else ++y;
      }
      joint_contact_trial trial{nodes, children, scope, displaced, empty};
      trial.count = 1;
      trial.method = "preserving_spr";
      trial.carrier = move.carrier;
      trial.exterior_edge = literal.incoming[literal.nodes[move.carrier].incoming_begin];
      trial.displaced = displaced.size();
      auto& c = trial.contacts[0];
      c.id = patterns.size() + prices.size();
      c.key = key;
      if (key.count == patterns[move.pattern].key.count) {
        c.id = move.pattern;
        c.site = patterns[move.pattern].first;
        c.weight = patterns[move.pattern].weight;
      }
      if (!price_trial(pricer, meter, &trial, &move)) return false;
    }
    return true;
  }

  bool menu(const plateau_detail::tree& initial, topology_bound_meter& meter,
            joint_pricer& pricer, bool legacy) noexcept {
    if (preserve) return attachments(initial, meter, pricer);
    if (legacy && !price_trial(pricer, meter, nullptr)) return false;
    if (prices.size() == bundles->trials) return true;
    const span key = selected == none ? span{} : requests[selected].names;
    const span primary = include ? key : legacy && !old_parse ? requested : span{};
    const joint_contact_input input{initial, source, names, old_names, ranks, old, tree,
        patterns, key, primary, include, *bundles, memory, meter, err, &pilot};
    struct runner { engine& query; joint_pricer& pricer; topology_bound_meter& meter; };
    runner state{*this, pricer, meter};
    return generate_joint_contacts(input, &state, [](void* payload, const joint_contact_trial& t,
                                                     bool& stop) noexcept {
      auto& r = *static_cast<runner*>(payload);
      if (!r.query.price_trial(r.pricer, r.meter, &t)) return false;
      stop = r.query.prices.size() == r.query.bundles->trials;
      return true;
    });
  }

  bool explore(const plateau_detail::tree& initial, uint64_t reserve, bool legacy) noexcept {
    if (!prepare_triple()) return false;
    const auto left = work.limit - work.used;
    // The active-site estimate alone misses layout expansion, assignment
    // setup, two independent identity checks and the price transcript. On
    // sparse panels leave some work for those too. This is a scheduling
    // estimate. Publication still consumes the actual remaining meter.
    if (reserve < left / 3) {
      const auto overhead = 64 * (literal.nodes.size() + names.size()) +
                            16 * (columns.size() + bundles->trials);
      const auto room = left / 3 - reserve;
      reserve += overhead < room ? overhead : room;
    }
    topology_bound_meter meter{left > reserve ? left - reserve : 0};
    meter.deadline_ns = work.deadline_ns;
    meter.cancellation = work.cancellation;
    if (bundles->persistent) bundles->persistent->observe(input_pin);
    joint_pricer pricer{initial, memory, meter, err, bundles->pricing, 64ULL << 20, bundles->persistent};
    const bool done = menu(initial, meter, pricer, legacy);
    report.bank_hits = pricer.bank_hits;
    report.bank_misses = pricer.bank_misses;
    report.bank_fallbacks = pricer.bank_fallbacks;
    report.bank_bytes = pricer.bank_bytes;
    report.bank_work = pricer.bank_work;
    report.direct_work = pricer.direct_work;
    report.persistent_hits = pricer.persistent_hits;
    report.persistent_resets = pricer.persistent_resets;
    report.persistent_work = pricer.persistent_work;
    report.reuse_policy = pricer.reuse_policy;
    report.reuse_age = pricer.reuse_age;
    report.persistent_bytes = bundles->persistent ? bundles->persistent->bytes() : 0;
    report.pilot_triples = pilot.pilot_triples;
    report.positive_triples = pilot.positive_triples;
    report.pilot_work = pilot.pilot_work;
    report.mode_iterations = pilot.mode_iterations;
    menu_work = meter.used;
    if (!work.take(meter.used) || !work.take(0)) return false;
    // Only the child work allowance can end early. Cancellation, deadline,
    // validation and allocation failures still abort the entire operation.
    work_capped = meter.stop == topology_bound_stop::work_limit && err.code == errc::none;
    if (!done && !work_capped) return false;
    if (winner == none) {
      report.status = work_capped ? "construction_capped" : "no_construction";
      return true;
    }
    report.contacts = prices[winner].contacts;
    return true;
  }

  bool trace(const char* path, const buffer<uint64_t>* trial = nullptr) noexcept {
    if (!path) return work.take(0);
    namespace io = ogi::io;
    char tmp[4096]{};
    const ogi::string_view parts[]{path, ".XXXXXX"};
    uint8_t bytes[8192];
    io::prepared_output file{};
    if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) ||
        file.create_temporary(path, tmp) || file.bind_buffer({bytes, sizeof(bytes)}))
      return fail(err, errc::io, 0, "could not prepare joint request trace");
    io_writer j{io::buffered_writer_sink(file)};
    constexpr char hex[] = "0123456789abcdef";
    const auto digest = [&](const char* label, const ogi::sha256_digest& d) noexcept {
      char value[64];
      for (size_t i = 0; i < sizeof(d.bytes); ++i) {
        value[2 * i] = hex[d.bytes[i] >> 4];
        value[2 * i + 1] = hex[d.bytes[i] & 15];
      }
      j.key(label).string({value, sizeof(value)});
    };
    const auto number = [&](const char* label, uint64_t n) noexcept {
      j.key(label);
      if (n == none) j.null();
      else j.number(n);
    };
    constexpr size_t limit = 4096;
    bool truncated{};
    const auto members = [&](const char* label, span row) noexcept {
      j.key(label).array();
      for (size_t i = 0; i < row.count && i < limit; ++i) j.number(ranks[row.begin + i]);
      truncated |= row.count > limit;
      j.end();
    };
    const auto context = [&](const graph& g, uint64_t id) noexcept {
      const auto& n = g.nodes[id];
      j.field("node", id).key("incoming_edge");
      if (n.incoming_count) {
        const auto e = g.incoming[n.incoming_begin];
        j.number(e).field("parent", g.edges[e].parent).field("slot", g.edges[e].clade);
      } else j.null();
      j.key("outgoing_edges").array();
      for (size_t i = 0; i < n.outgoing_count && i < limit; ++i) j.number(arc(g, id, i));
      truncated |= n.outgoing_count > limit;
      j.end();
    };
    if (!work.take(1 + names.size() + columns.size() + donor_edges.size() + requests.size())) return false;
    j.object().field("scope", "advisory").field("generation", generation).field("cutoff", cutoff)
      .field("status", report.status).field("distinct_floor", basis.distinct_floor)
      .field("input_total", incumbent).field("input_ua", original_ua)
      .field("requests", report.scanned).field("nomination_truncated", sampled);
    digest("observations_sha256", basis.observations_sha256);
    digest("reference_sha256", basis.reference_sha256);
    digest("source_structure_sha256", source_pin);
    digest("literal_sha256", input_pin);
    if (selected != none) {
      const auto& r = requests[selected];
      if (preserve) j.field("construction_direction", "preserve");
      j.field("request", selected).field("direction", include ? "present" : "absent")
        .field("required", report.required).field("forbidden", report.forbidden)
        .field("present", report.present).field("absent", report.absent)
        .field("represented", report.represented).field("in_incumbent", r.literal != none)
        .field("size", r.names.count).field("position_count", report.positions)
        .field("competing_position", report.other_site).key("positions").array();
      size_t count{};
      for (size_t i = 0; i < membership.size(); ++i)
        if (membership[i] == selected + 1 && count++ < limit) j.number(i + 1);
      truncated |= count > limit;
      j.end();
      // All positional evidence is expressed on original, one-based sites.
      j.key("site_costs").array();
      count = 0;
      if (!work.take(membership.size())) return false;
      for (size_t i = 0; i < membership.size(); ++i) {
        if (membership[i] != selected + 1 && i + 1 != report.other_site && i + 1 != report.site) continue;
        if (++count > limit) { truncated = true; break; }
        j.object().field("site", i + 1).field("incumbent", costs[i]);
        if (trial) j.field("trial", (*trial)[i]);
        j.end();
      }
      j.end().field("additional_crossing_positions", r.outside_crossings);
      members("named_ranks", r.names);
      j.key("names_hex").array();
      for (size_t i = 0; i < r.names.count && i < limit; ++i) {
        const auto& tip = literal.nodes[names[ranks[r.names.begin + i]]];
        const auto name = tip.sample_count ? literal.samples[tip.samples_begin] : tip.compat_sample;
        if (name.size > 256) { j.null(); truncated = true; continue; }
        if (!work.take(name.size)) return false;
        char value[512];
        for (size_t k = 0; k < name.size; ++k) {
          const auto byte = literal.strings[name.offset + k];
          value[2 * k] = hex[byte >> 4]; value[2 * k + 1] = hex[byte & 15];
        }
        j.string({value, 2 * name.size});
      }
      j.end().key("branches").array();
      for (size_t i = 0; i < requests.size(); ++i) {
        const auto& b = requests[i];
        j.object().field("id", i).field("first_site", b.first).field("weight", b.weight)
          .field("source", b.owner != none).field("incumbent", b.literal != none)
          .field("present", b.present).field("absent", b.absent)
          .field("crosses", bool((r.conflicts >> i) & 1));
        number("source_node", b.owner);
        j.end();
      }
      j.end().key("source_quote").object().field("complete", restricted.complete)
        .field("products", restricted.products);
      number("present", restricted.with);
      number("absent", restricted.without);
      if (r.owner != none) context(source, r.owner);
      j.end().key("source_enclosing_partition").object();
      context(source, enclosing);
      members("carrier", old[enclosing]);
      j.end();
    }
    if (bundles) {
      if (!work.take(1 + 16 * prices.size() + displaced_nodes.size())) return false;
      const auto mode = bundles->pricing;
      const auto order = bundles->order;
      j.key("bundles").object().field("contacts_cap", bundles->contacts)
        .field("trial_cap", bundles->trials).field("seed", bundles->seed)
        .field("pricing", mode == joint_bundle_pricing::direct ? "direct" :
               mode == joint_bundle_pricing::check ? "check" : "bank")
        .field("order", order == joint_bundle_order::direct ? "direct" :
               order == joint_bundle_order::pilot ? "pilot" :
               order == joint_bundle_order::spectral ? "spectral" :
               order == joint_bundle_order::contraction ? "contraction" :
               order == joint_bundle_order::exposure ? "exposure" :
               order == joint_bundle_order::random ? "random" : "signed")
        .field("trials", report.trials).field("contacts", report.contacts)
        .field("work", menu_work).field("work_capped", work_capped)
        .field("bank_hits", report.bank_hits).field("bank_misses", report.bank_misses)
        .field("bank_fallbacks", report.bank_fallbacks).field("bank_bytes", report.bank_bytes)
        .field("bank_work", report.bank_work).field("direct_work", report.direct_work);
      number("winner", winner);
      if (bundles->persistent && bundles->persistent->is_adaptive())
        j.field("reuse_policy", report.reuse_policy).field("reuse_age", report.reuse_age);
      if (bundles->persistent)
        j.field("persistent_hits", report.persistent_hits).field("persistent_resets", report.persistent_resets)
         .field("persistent_bytes", bundles->persistent->bytes()).field("persistent_work", report.persistent_work);
      if (uses_contact_pilot(order)) {
        if (!work.take(10 + pilot.pilot_sites + 6 * prices.size())) return false;
        j.field("pilot_sites", pilot.pilot_sites).field("pilot_base", pilot.pilot_base)
         .field("pilot_eligible", pilot.pilot_eligible).field("pilot_triples", pilot.pilot_triples)
         .field("positive_triples", pilot.positive_triples).field("pilot_work", pilot.pilot_work)
         .field("mode_iterations", pilot.mode_iterations).field("pilot_complete", pilot.pilot_complete)
         .key("pilot_positions").array();
        for (size_t i = 0; i < pilot.pilot_sites; ++i) j.number(pilot.pilot_positions[i]);
        j.end();
      }
      if (bundles->preserve_clade)
        j.field("preserve_clade", preserve).field("preserved_clade", report.preserved_clade)
          .field("attachment_cap", attachment_cap);
      if (bundles->triple) {
        j.key("induced_triple").array().number(bundles->a).number(bundles->b).number(bundles->c).end();
        if (trial) j.field("triple_realized", report.triple_realized);
      }
      j.key("prices").array();
      for (const auto& q : prices) {
        j.object().field("method", q.method).field("total", q.total).field("ua", q.ua)
          .field("work", q.work).field("contacts", q.contacts).field("opening", q.opening)
          .field("nested", q.nested).field("displaced", q.displaced).field("restored", q.restored)
          .field("credit", q.credit).field("debit", q.debit);
        if (order == joint_bundle_order::exposure && q.ids[0] != none)
          j.field("exposure", q.exposure).field("fanout", q.fanout);
        if (uses_contact_pilot(order)) {
          number("pilot_total", q.pilot_total);
          number("mode_rank", q.mode_rank);
          j.key("key_hashes").array();
          for (size_t i = 0; i < q.contacts; ++i) {
            if (q.ids[i] == none) j.null();
            else j.number(q.key_hashes[i]);
          }
          j.end();
        }
        if (bundles->triple) j.field("triple", q.triple);
        if (preserve) j.field("prune", q.move.from).field("regraft", q.move.to)
          .field("support_site", patterns[q.move.pattern].first).field("priority", q.move.priority);
        j.key("ids").array();
        for (size_t i = 0; i < q.contacts; ++i) {
          if (q.ids[i] == none) j.null();
          else j.number(q.ids[i]);
        }
        j.end().end();
      }
      j.end();
      if (trial) {
        if (!work.take(costs.size())) return false;
        size_t changes{};
        uint64_t saved{}, lost{};
        j.key("site_changes").array();
        for (size_t i = 0; i < costs.size(); ++i) {
          const auto before = costs[i], after = (*trial)[i];
          if (before == after) continue;
          if (before > after) saved += before - after;
          else lost += after - before;
          if (changes++ < limit) j.array().number(i + 1).number(before).number(after).end();
        }
        truncated |= changes > limit;
        j.end().field("saved", saved).field("lost", lost).field("changed_sites", changes);
      }
      j.end();
    }
    if (trial) {
      const auto& c = connectors[0];
      j.key("replacement").object().field("kind", preserve ? "preserving_spr" :
          bundled ? "contact_bundle" : old_parse ? "conditioned_parse" :
          include ? "partition" : "crossing_partition").field("new_named_clade", report.new_clade)
        .field("fixed_exterior", true);
      if (bundled) {
        number("exterior_edge", exterior_edge);
        j.key("displaced_nodes").array();
        for (size_t i = 0; i < displaced_nodes.size() && i < limit; ++i) j.number(displaced_nodes[i]);
        truncated |= displaced_nodes.size() > limit;
        j.end().key("contacts").array();
        for (size_t i = 0; i < report.contacts; ++i) {
          const auto& entry = contacts[i];
          if (!work.take(1 + entry.key.count)) return false;
          j.object().field("id", entry.id).field("site", entry.site).field("weight", entry.weight)
            .field("prerequisites", entry.prerequisites);
          number("donor_node", entry.donor);
          number("support_node", entry.support_node);
          members("named_ranks", entry.key);
          j.end();
        }
        j.end();
      } else if (!old_parse) {
        members("requested_child", requested);
        members("complement", remainder);
        number("existing_child_node", requested_owner);
        if (companion) j.field("crossing_position", companion).field("displaced_clades", opened);
      }
      context(literal, c.carrier);
      members("carrier", tree[c.carrier]);
      if (!bundled) {
        number("donor_node", donor);
        j.field("complement_reused", reused);
      }
      j.key("donor_edges").array();
      for (size_t i = 0; i < donor_edges.size() && i < limit; ++i) j.number(donor_edges[i]);
      truncated |= donor_edges.size() > limit;
      j.end().end().key("checked_trial").object().field("total", report.total).field("ua", report.ua);
      digest("literal_sha256", output_pin);
      j.end();
    }
    j.field("trace_truncated", truncated).end();
    if (!work.take(0)) return false;
    return (j.finish_line(false) && !file.finish() && !file.publish_no_replace()) ||
           fail(err, errc::io, 0, "could not publish joint request trace");
  }

  bool check_bundle(const graph& g, const buffer<uint64_t>& ids, memory_budget& scratch) noexcept {
    const auto& q = prices[winner];
    if (q.total != report.total || q.ua != report.ua)
      return invalid("contact price and independently assigned TOTAL or UA disagree");
    if (!bundled && !bundles->triple) return true;
    struct tally { uint64_t leaves{}, inside[4]{}; uint8_t marks{}; };
    buffer<tally> groups{scratch, true};
    if (!work.take(g.nodes.size() + ids.size()) || !groups.resize(g.nodes.size(), err)) return false;
    for (auto v : ids) groups[v].leaves = 1;
    const auto count = bundled ? q.contacts : 0;
    for (size_t j = 0; j < count; ++j) {
      const auto key = contacts[j].key;
      if (!work.take(key.count)) return false;
      for (size_t i = 0; i < key.count; ++i) {
        const auto rank = ranks[key.begin + i];
        if (rank >= ids.size() || (i && ranks[key.begin + i - 1] >= rank))
          return invalid("unsorted contact ranks");
        groups[ids[rank]].inside[j] = 1;
      }
    }
    if (bundles->triple) {
      groups[ids[bundles->a]].marks = 1;
      groups[ids[bundles->b]].marks = 2;
      groups[ids[bundles->c]].marks = 4;
    }
    bool found[4]{};
    for (size_t p = g.topological.size(); p; --p) {
      const auto u = g.topological[p - 1], n = g.nodes[u].outgoing_count;
      auto& row = groups[u];
      if (!work.take((n + 1) * (count + 1))) return false;
      for (size_t i = 0; i < n; ++i) {
        const auto& child = groups[g.edges[arc(g, u, i)].child];
        row.leaves += child.leaves;
        row.marks |= child.marks;
        for (size_t j = 0; j < count; ++j) row.inside[j] += child.inside[j];
      }
      report.triple_realized |= row.marks == 3;
      for (size_t j = 0; j < count; ++j)
        found[j] |= row.leaves == contacts[j].key.count && row.inside[j] == row.leaves;
    }
    for (size_t j = 0; j < count; ++j)
      if (!found[j]) return invalid("checked TREE dropped a requested contact");
    if (report.triple_realized != q.triple)
      return invalid("checked TREE differs from priced induced triple");
    if (selected == none && !report.triple_realized)
      return invalid("standalone triple was not realized");
    return true;
  }

  bool check(const graph& candidate, memory_budget& scratch, buffer<uint64_t>& trial) noexcept {
    buffer<uint64_t> ids{scratch, true};
    struct tally { uint64_t all{}, inside{}, proposed{}, complement{}; };
    buffer<tally> groups{scratch, true};
    uint64_t total{}, ua{};
    if (!collect_leaves(candidate, true, ids, work, err) ||
        !check_routes(candidate, scratch, work, &total, &ua, err) ||
        !same_observations(literal, names, candidate, ids, work, err) ||
        !pin_literal(candidate, ids, scratch, work, output_pin, err) ||
        !score_topology_block_literal(candidate, total, scratch, work, trial, err)) return false;
    if (total != report.total || ua != report.ua)
      return invalid("joint request trial differs from its verified totals");
    if (bundles && !check_bundle(candidate, ids, scratch)) return false;
    // The pilot only orders layouts. Audit its successful predictions on
    // the published tree using a separate all-original calculation.
    if (bundles && pilot.pilot_triples) {
      uint64_t before{}, after{};
      if (!work.take(pilot.pilot_sites)) return false;
      for (size_t i = 0; i < pilot.pilot_sites; ++i) {
        const auto site = pilot.pilot_positions[i];
        if (!site || site > costs.size() || site > trial.size()) return invalid("invalid pilot position");
        before += costs[site-1];
        after += trial[site-1];
      }
      const auto predicted = prices[winner].pilot_total;
      if (pilot.pilot_base != before || (predicted != none && predicted != after))
        return invalid("contact pilot disagrees with reassigned original columns");
    }
    if (selected == none) return true;
    if (!work.take(ids.size() + candidate.nodes.size()) ||
        !groups.resize(candidate.nodes.size(), err)) return false;
    const auto key = requests[selected].names;
    for (auto id : ids) groups[id].all = 1;
    for (size_t j = 0; j < key.count; ++j) groups[ids[ranks[key.begin + j]]].inside = 1;
    if (!bundled) {
      for (size_t j = 0; j < requested.count; ++j) groups[ids[ranks[requested.begin + j]]].proposed = 1;
      for (size_t j = 0; j < remainder.count; ++j) groups[ids[ranks[remainder.begin + j]]].complement = 1;
    }
    bool found{}, realized{}, complement{};
    for (size_t p = candidate.topological.size(); p; --p) {
      const auto u = candidate.topological[p - 1], n = candidate.nodes[u].outgoing_count;
      auto& g = groups[u];
      if (!work.take(1 + n)) return false;
      for (size_t j = 0; j < n; ++j) {
        const auto child = groups[candidate.edges[arc(candidate, u, j)].child];
        g.all += child.all;
        g.inside += child.inside;
        g.proposed += child.proposed;
        g.complement += child.complement;
      }
      if (g.inside == key.count && g.all == g.inside) found = true;
      if (g.proposed == requested.count && g.all == g.proposed) realized = true;
      if (g.complement == remainder.count && g.all == g.complement) complement = true;
    }
    if ((!bundled && !old_parse && (!realized || !complement)) || found != (include || preserve) ||
        total < (include || preserve ? report.present : report.absent) ||
        (old_parse && total != (include ? restricted.with : restricted.without)))
      return invalid("joint request trial differs from its topology, score or branch quote");
    report.preserved_clade = preserve;
    return true;
  }

  bool offer(const char* output, const char* log, bool legacy, uint64_t reserve) noexcept {
    uint64_t root{};
    if (legacy && (!construct(root) || !connectors.push({carrier, root}, err) || !work.take(0)))
      return false;
    plateau_detail::tree initial{memory};
    plateau_detail::meter steps{work.limit - work.used, 0, work.deadline_ns, clock_ns(),
                                nullptr, err, work.cancellation};
    const bool ready = initial.initialize(literal, steps);
    if (!work.take(steps.spent) || !ready || !work.take(0)) return false;
    if (bundles) {
      if (!explore(initial, reserve, legacy)) return false;
      if (winner == none) return trace(log);
      if (bundled) {
        for (size_t j = 0; j < report.contacts; ++j) {
          uint64_t owner{};
          if (!find(old, contacts[j].key, owner)) return false;
          if (owner == none) report.new_clade = true;
        }
      }
    }
    steps.limit = work.limit - work.used;
    steps.spent = steps.next_check = 0;
    // No parent allocations from here on. Partition the remaining budget
    // into disjoint publication providers, then report a conservative sum
    // of their actual high-water marks even on a failed assignment.
    const auto unit = (memory.limit() - memory.current()) / 3;
    memory_budget scratch{unit}, staging{unit}, destination{unit};
    const bool saved = publish(output, log, initial, steps, scratch, staging, destination);
    const auto peaks = scratch.peak() + staging.peak() + destination.peak();
    if (!memory.charge(peaks, err)) return false;
    memory.uncharge(peaks);
    return saved;
  }

  bool publish(const char* output, const char* log, const plateau_detail::tree& initial,
               plateau_detail::meter& steps,
               memory_budget& scratch, memory_budget& staging, memory_budget& destination) noexcept {
    const load_options options{.memory = &destination};
    const fitch_options algorithm{.tile_sites = 64, .max_active_sites = 1'000'000,
        .max_node_site_work = steps.limit, .genome_access = fitch_genome_access::stream_bulk,
        .emission = fitch_emission::transition_journal, .max_journal_entries = 10'000'000};
    graph candidate;
    const bool published = plateau_detail::publish(initial, layout, links, connectors, candidate,
        options, scratch, staging, algorithm, steps, report.total, report.ua);
    buffer<uint64_t> trial{scratch, true};
    if (!work.take(steps.spent) || !published || !work.take(0) ||
        !check(candidate, scratch, trial)) return false;
    if (!bundled) report.new_clade = !old_parse && (requested_owner == none || donor == none);
    report.status = "checked";
    if (!work.take(candidate.nodes.size() + candidate.mutations.size()) || !trace(log, &trial) ||
        !work.take(0)) return false;
    native_save_metrics metrics{};
    if (!save_native_bounded_atomic(candidate, output, max_file, scratch, err, metrics)) return false;
    report.verified = true;
    return true;
  }

  bool run(const char* snapshot, const char* path, const char* output, const char* log,
           buffer<uint64_t>* mask) noexcept {
    if (!output || !*output) return invalid("joint request requires a fresh TREE output path");
    if (log && ogi::string_view{log} == output) return invalid("joint request outputs must be distinct");
    if (bundles && (!bundles->contacts || bundles->contacts > 4 || !bundles->trials ||
        bundles->trials > 4096 || bundles->pricing > joint_bundle_pricing::check ||
        bundles->order > joint_bundle_order::spectral ||
        (uses_contact_pilot(bundles->order) && bundles->contacts < 3) ||
        (bundles->persistent && bundles->pricing == joint_bundle_pricing::direct) ||
        (bundles->preserve_clade && bundles->order != joint_bundle_order::signed_rank)))
      return invalid("joint contact options exceed the supported scope");
    if (!read(snapshot, path)) return false;
    if (bundles && bundles->triple && (bundles->a >= bundles->b || bundles->b >= names.size() ||
        bundles->c >= names.size() || bundles->a == bundles->c || bundles->b == bundles->c))
      return invalid("joint triple requires distinct named ranks with a < b");
    if (!collect() || !select()) return false;
    if (selected == none && !(bundles && bundles->triple)) return trace(log);
    if (selected != none && !quote_source()) return false;
    if (mask && selected != none) {
      const auto key = requests[selected].names;
      if (!work.take(key.count + basis.state_words) || !mask->resize(basis.state_words, err)) return false;
      for (size_t i = 0; i < key.count; ++i) {
        const auto rank = ranks[key.begin + i];
        (*mask)[rank / 64] |= uint64_t{1} << (rank % 64);
      }
    }
    const bool legacy = selected != none && include != (requests[selected].literal != none);
    preserve = bundles && bundles->preserve_clade && legacy && !include &&
               report.present <= cutoff && report.absent <= cutoff;
    if (!legacy && !bundles) {
      report.status = "already_satisfied";
      return trace(log);
    }
    // Reserve assignment, independent verification and trace work before
    // attempting a new connector. A completed quote survives this scope cap.
    uint64_t estimate{};
    if (!checked_mul(literal.nodes.size(), basis.active_sites, estimate) ||
        estimate > (work.limit - work.used) / 3) {
      report.status = "construction_capped";
      return trace(log);
    }
    return offer(output, log, legacy && !preserve, 3 * estimate);
  }
};

bool request_failed(const topology_bound_meter& work, joint_request_report& report, error& err) noexcept {
  if (work.stop != topology_bound_stop::none && err.code == errc::none)
    fail(err, errc::resource_limit, work.used, "joint request meter stopped");
  report = {};
  if (err.code == errc::resource_limit) report.status = "capped";
  return false;
}
} // namespace

bool preview_joint_request(const char* source, const char* incumbent,
                           uint64_t generation, uint64_t cutoff,
                           memory_budget& scratch, topology_bound_meter& work,
                           joint_request_report& report, error& err) noexcept {
  report = {};
  err = {};
  engine query{scratch, work, report, err, generation, cutoff};
  // The committed inputs still undergo full validation. Only trace pins
  // and work downstream of the direction choice are unnecessary here.
  if (!query.read(source, incumbent, false) || !query.collect() || !query.select() || !work.take(0))
    return request_failed(work, report, err);
  report.status = query.selected == none ? "none" : "nominated";
  return true;
}

bool build_joint_request(const char* source, const char* incumbent, const char* output,
                         const char* trace, uint64_t generation, uint64_t cutoff,
                         memory_budget& scratch, topology_bound_meter& work,
                         joint_request_report& report, error& err, buffer<uint64_t>* cut_mask,
                         const joint_bundle_options* bundles) noexcept {
  report = {};
  err = {};
  if (cut_mask) cut_mask->clear();
  engine query{scratch, work, report, err, generation, cutoff, bundles};
  if (query.run(source, incumbent, output, trace, cut_mask)) return true;
  if (cut_mask) cut_mask->clear();
  return request_failed(work, report, err);
}
} // namespace matsen::larch3
