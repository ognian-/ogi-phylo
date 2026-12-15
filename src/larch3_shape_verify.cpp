#include "larch3_shape.hpp"

#include "larch3_joint_profile.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3 {
namespace {

bool concrete(uint8_t mask) noexcept {
  return mask == 1 || mask == 2 || mask == 4 || mask == 8;
}

bool singleton_floors(topology_bound_input input, buffer<uint8_t>& floors, uint64_t& total,
                      topology_bound_meter& work, error& err) noexcept {
  if (!input.columns || !input.sites || input.leaves < 3 || input.leaves > SIZE_MAX)
    return fail(err, errc::invalid_graph, 0, "rooted triple requires original columns and three names");
  if (!work.take(input.sites) || !floors.resize(input.sites, err)) return false;
  for (size_t s = 0; s < input.sites; ++s) {
    if (!work.take()) return false;
    const auto& c = input.columns[s];
    if (!concrete(c.reference_mask) || c.size > input.leaves || (c.size && !c.deviations))
      return fail(err, errc::invalid_graph, s + 1, "invalid rooted triple column");
    unsigned mask = c.reference_mask;
    for (size_t j = 0; j < c.size; ++j) {
      if (!work.take()) return false;
      const auto d = c.deviations[j];
      if (d.leaf >= input.leaves || (j && d.leaf <= c.deviations[j - 1].leaf) ||
          !concrete(d.mask) || d.mask == c.reference_mask)
        return fail(err, errc::invalid_graph, s + 1, "invalid rooted triple deviation");
      mask |= d.mask;
    }
    floors[s] = uint8_t(__builtin_popcount(mask) - 1);
    if (!checked_add(total, floors[s], total))
      return fail(err, errc::overflow, s + 1, "rooted triple singleton sum overflows");
  }
  return true;
}

// Independent of the producer's subset DP. A slot stores a child vertex.
// Slot zero is the UA edge. Vertices 0..6 name tips and vertex 7+j has
// child slots 1+2*j, 2+2*j. Each site occupies four bits of each Fitch set.
struct enumerator {
  uint16_t tip[7]{}, reference{};
  uint8_t slots[13]{};
  unsigned tips{}, width{}, best{}, visited{};

  unsigned fitch(unsigned vertex, unsigned& cost) const noexcept {
    if (vertex < 7) return tip[vertex];
    const auto first = 1 + 2 * (vertex - 7);
    const auto x = fitch(slots[first], cost);
    const auto y = fitch(slots[first + 1], cost);
    unsigned out{};
    for (unsigned j = 0; j < width; ++j) {
      const auto mask = 15u << (4 * j);
      const auto common = x & y & mask;
      if (common) out |= common;
      else { out |= (x | y) & mask; ++cost; }
    }
    return out;
  }

  bool insert(unsigned n, topology_bound_meter& work) noexcept {
    if (n == tips || n >= 7) {
      if (!work.take(2 * n - 1 + n * width)) return false;
      unsigned cost{};
      const auto root = fitch(slots[0], cost);
      for (unsigned j = 0; j < width; ++j)
        if (!(root & reference & (15u << (4 * j)))) ++cost;
      if (cost < best) best = cost;
      ++visited;
      return true;
    }
    // Subdivide every edge, including the UA edge and edges below the
    // distinguishing split. Deleting tip n and suppressing its parent
    // gives the unique inverse. The paired anchors need not be siblings.
    for (unsigned edge = 0; edge < 2 * n - 1; ++edge) {
      if (!work.take()) return false;
      const auto old = slots[edge];
      slots[edge] = uint8_t(7 + n - 1);
      slots[2 * n - 1] = old;
      slots[2 * n] = uint8_t(n);
      if (!insert(n + 1, work)) return false;
      slots[edge] = old;
    }
    return true;
  }

  bool run(unsigned shape, topology_bound_meter& work, error& err) noexcept {
    if (tips < 3 || tips > 7)
      return fail(err, errc::invalid_graph, tips, "invalid rooted triple terminal count");
    constexpr uint8_t order[3][3]{{0,1,2}, {0,2,1}, {1,2,0}};
    slots[0] = 8;
    slots[1] = order[shape][0];
    slots[2] = order[shape][1];
    slots[3] = 7;
    slots[4] = order[shape][2];
    best = 1 + width * tips;
    visited = 0;
    if (!insert(3, work)) return false;
    constexpr unsigned counts[]{1, 5, 35, 315, 3465};
    if (visited != counts[tips - 3] || best > width * tips)
      return fail(err, errc::invalid_graph, shape, "incomplete rooted triple enumeration");
    return true;
  }
};

bool project(topology_bound_input input, const uint64_t* anchors, const shape_block& block,
             buffer<uint8_t>& floors, buffer<uint16_t>& rows, enumerator& trees, uint64_t& base,
             topology_bound_meter& work, error& err) noexcept {
  trees.width = unsigned(block.count);
  for (size_t j = 0; j < 3; ++j) {
    const auto site = block.sites[j];
    if (j >= block.count) {
      if (site) return fail(err, errc::malformed, site, "nonzero rooted triple block padding");
      continue;
    }
    if (!site || site > input.sites || (j && site <= block.sites[j - 1]) || floors[site - 1] == 255)
      return fail(err, errc::malformed, site, "invalid or repeated rooted triple coordinate");
    base += floors[site - 1];
    floors[site - 1] = 255;  // A floor is at most three. This site is now owned.
    trees.reference |= uint16_t(unsigned(input.columns[site - 1].reference_mask) << (4 * j));
  }
  for (auto& row : rows) {
    if (!work.take()) return false;
    row = trees.reference;
  }
  for (size_t j = 0; j < block.count; ++j) {
    const auto& c = input.columns[block.sites[j] - 1];
    for (size_t k = 0; k < c.size; ++k) {
      if (!work.take()) return false;
      const auto d = c.deviations[k];
      auto& row = rows[d.leaf];
      row = uint16_t((row & ~(15u << (4 * j))) | (unsigned(d.mask) << (4 * j)));
    }
  }
  for (unsigned a = 0; a < 3; ++a) trees.tip[trees.tips++] = rows[anchors[a]];
  // The UA is not a named representative. Even a name matching the UA
  // participates in the same rank order as the other non-anchor names.
  for (auto row : rows) {
    if (trees.tips == 7) break;
    if (!work.take(trees.tips)) return false;
    unsigned i{};
    while (i < trees.tips && trees.tip[i] != row) ++i;
    if (i == trees.tips) trees.tip[trees.tips++] = row;
  }
  return true;
}

} // namespace

bool verify_shape_panel(topology_bound_input input, const shape_panel& panel, memory_budget& memory,
                        topology_bound_meter& work, error& err) noexcept {
  err = {};
  if (!work.take(0)) return false;
  if (!panel.count || panel.count > shape_panel::capacity ||
      panel.anchors[0] >= panel.anchors[1] || panel.anchors[1] >= panel.anchors[2] ||
      panel.anchors[2] >= input.leaves)
    return fail(err, errc::malformed, 0, "invalid rooted triple panel size or anchor ranks");
  buffer<uint8_t> floors{memory, true};
  buffer<uint16_t> rows{memory, true};
  uint64_t singleton{};
  if (!singleton_floors(input, floors, singleton, work, err)) return false;
  if (panel.singleton != singleton)
    return fail(err, errc::malformed, 0, "rooted triple singleton total differs");
  if (!work.take(input.leaves) || !rows.resize(size_t(input.leaves), err)) return false;
  uint64_t independent = singleton, totals[]{singleton, singleton, singleton};
  for (size_t i = 0; i < panel.count; ++i) {
    if (!work.take()) return false;
    const auto& block = panel.blocks[i];
    if (!block.count || block.count > 3 || (i && block.sites[0] <= panel.blocks[i - 1].sites[0]))
      return fail(err, errc::malformed, i, "invalid rooted triple block size or order");
    enumerator trees{};
    uint64_t base{}, minimum = UINT64_MAX;
    if (!project(input, panel.anchors, block, floors, rows, trees, base, work, err)) return false;
    for (unsigned shape = 0; shape < 3; ++shape) {
      if (!trees.run(shape, work, err)) return false;
      const uint64_t price = trees.best > base ? trees.best : base;
      if (block.cells[shape] != price)
        return fail(err, errc::malformed, i, "rooted triple cell differs from exhaustive enumeration");
      if (price < minimum) minimum = price;
      if (!checked_add(totals[shape], price - base, totals[shape]))
        return fail(err, errc::overflow, i, "rooted triple shape sum overflows");
    }
    if (!checked_add(independent, minimum - base, independent))
      return fail(err, errc::overflow, i, "rooted triple independent sum overflows");
  }
  unsigned preferred{};
  for (unsigned shape = 0; shape < 3; ++shape) {
    if (totals[shape] != panel.totals[shape])
      return fail(err, errc::malformed, shape, "rooted triple branch sum differs");
    if (totals[shape] < totals[preferred]) preferred = shape;
  }
  if (panel.lower != totals[preferred] || panel.preferred != preferred || panel.independent != independent)
    return fail(err, errc::malformed, 0, "rooted triple summary differs");
  return work.take(0);
}

bool verify_shape_founder(const char* founder, const ogi::sha256_digest& observations,
                          const ogi::sha256_digest& reference, const shape_panel& panel,
                          memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  err = {};
  graph source{};
  buffer<uint64_t> names{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  topology_bound_report basis{};
  uint64_t count{};
  using namespace topology_intake;
  if (!load_joint_graph(founder, source, memory, work, err) ||
      !collect_leaves(source, false, names, work, err) ||
      !check_routes(source, memory, work, nullptr, nullptr, err) ||
      !census(source, names, columns, count, memory, work, basis, err)) return false;
  for (size_t i = 0; i < sizeof(observations.bytes); ++i) {
    if (!basis.identity_available || observations.bytes[i] != basis.observations_sha256.bytes[i] ||
        reference.bytes[i] != basis.reference_sha256.bytes[i])
      return fail(err, errc::malformed, i, "rooted triple founder observation or reference pin differs");
  }
  if (!gather_columns(source, names, columns, count, memory, entries, work, err)) return false;
  return verify_shape_panel({columns.data(), columns.size(), names.size()}, panel, memory, work, err);
}

} // namespace matsen::larch3
