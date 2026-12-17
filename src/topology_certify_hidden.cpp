#include "topology_certify_hidden.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_network_catalog.hpp"

namespace matsen {
namespace {

struct scratch {
  size_t part[2]{}, queue{}, size{};
  bool full_seen{}, part_seen[2]{};
};

// Subdivide any edge changing several sites into unit changes. Identify
// identical words and take a spanning tree. At the independently verified
// lower bound L no edge can be lost, since the resulting tree would be a
// cheaper realization of these same projected observations. It therefore
// has L+1 vertices. Deleting edge colors of weight at least j leaves parts
// that must be joined by at least parts-1 edges of weight at least j.
// Sum the two levels *within each completion*, then minimize over choices.
bool inspect(const topology_counted_block& block, size_t width, uint64_t lower,
             const uint64_t* masks, uint64_t need, memory_budget& memory,
             topology_bound_meter& work, error& err) noexcept {
  const size_t n = block.rows.size();
  if (!n || lower < n-1 || lower > n || (lower == n && block.components == 1))
    return fail(err, errc::malformed, lower, "conditional projection requires zero or one hidden word");
  buffer<scratch> data{memory, true};
  if (!work.take(n) || !data.resize(n, err)) return false;
  size_t parts[2]{};
  const size_t levels = masks[1] ? 2 : 1;
  for (size_t t = 0; t < levels; ++t) {
    for (size_t seed = 0; seed < n; ++seed) {
      if (!work.take()) return false;
      if (!t) ++data[block.row_components[seed]].size;
      if (data[seed].part[t]) continue;
      data[seed].part[t] = ++parts[t];
      data[0].queue = seed;
      size_t tail = 1;
      for (size_t head = 0; head < tail; ++head) {
        if (!work.take(n)) return false;
        const uint64_t u = block.rows[data[head].queue];
        for (size_t j = 0; j < n; ++j) {
          const auto d = u ^ block.rows[j];
          if (data[j].part[t] || (d & masks[t]) ||
              topology_network_detail::hamming(u,block.rows[j]) != 1)
            continue;
          data[j].part[t] = parts[t];
          data[tail++].queue = j;
        }
      }
    }
  }
  // With n rows a buffer of n scratch records already fits size_t.
  const auto total = parts[0] + parts[1];
  if (lower == n-1)
    return block.components != 1 || total-levels >= need ||
           fail(err, errc::malformed, need, "excess exceeds conditional component count");

  // A single extra word in a connected completion touches every full
  // component. Exhaust neighbors of a smallest one. If no completion
  // exists the premise cannot be tight and the inequality holds anyway.
  size_t small{};
  for (size_t i = 1; i < block.components; ++i) {
    if (!work.take()) return false;
    if (data[i].size < data[small].size) small = i;
  }
  for (size_t i = 0; i < n; ++i) {
    if (!work.take()) return false;
    if (block.row_components[i] != small) continue;
    for (size_t c = 0; c < width; ++c) {
      for (uint64_t bit = 1; bit <= 3; ++bit) {
        if (!work.take(n)) return false;
        for (auto& d : data) d.full_seen = d.part_seen[0] = d.part_seen[1] = false;
        const auto extra = block.rows[i] ^ (bit << (2*c));
        size_t full{}, restricted{};
        if (!work.take(n)) return false;
        for (size_t j = 0; j < n; ++j) {
          if (topology_network_detail::hamming(extra,block.rows[j]) != 1) continue;
          auto& f = data[block.row_components[j]].full_seen;
          if (!f) { ++full; f = true; }
          for (size_t t = 0; t < levels; ++t) {
            auto& p = data[data[j].part[t]-1].part_seen[t];
            if (!p && !((extra ^ block.rows[j]) & masks[t])) { ++restricted; p = true; }
          }
        }
        // An observed word cannot touch two different full components.
        // The extra vertex merges exactly the restricted parts it touches.
        if (full == block.components && total-restricted < need)
          return fail(err, errc::malformed, need, "hidden completion disproves component count");
      }
    }
  }
  return true;
}

} // namespace

bool append_hybrid_hidden(topology_bound_input input, const topology_weighted_bank& bank,
                          const hybrid_label* labels, size_t count, uint64_t bonus,
                          memory_budget& memory, topology_bound_meter& work,
                          buffer<hybrid_coefficient>& out, uint64_t& rhs, error& err) noexcept {
  if (!count || !labels || labels[0].block >= bank.rows.size() || !bonus || bonus >= INT64_MAX-1 ||
      bank.singleton.size() != input.sites)
    return fail(err, errc::malformed, bonus, "invalid hidden projection request");
  const auto id = labels[0].block;
  const auto& row = bank.rows[id];
  if (row.kind != topology_weight_kind::projection || count > 2 * topology_block_sites_max ||
      row.count > topology_block_sites_max || row.first > bank.coordinates.size() ||
      row.count > bank.coordinates.size()-row.first || !row.excess.numerator || row.excess.denominator != 1)
    return fail(err, errc::malformed, id, "hidden rule requires an integral projection");
  uint64_t sites[topology_block_sites_max]{}, masks[2]{}, lower = row.excess.numerator, need = bonus;
  size_t selected{};
  for (size_t i = 0; i < row.count; ++i) {
    if (!work.take()) return false;
    const auto& cell = bank.coordinates[row.first+i];
    if (!cell.site || cell.site > input.sites || (i && sites[i-1] >= cell.site) ||
        cell.factor.numerator != 1 || cell.factor.denominator != 1)
      return fail(err, errc::malformed, i, "hidden rule requires ordered unit sites");
    sites[i] = cell.site;
    const auto floor = bank.singleton[cell.site-1];
    if (!checked_add(lower,floor,lower))
      return fail(err, errc::overflow, i, "projection floor overflows");
    for (size_t t = 0; t < 2 && selected < count && labels[selected].tip == cell.site &&
                     labels[selected].block == id; ++t) {
      ++selected;
      masks[t] |= uint64_t{3} << (2*i);
      if (!checked_add(need,floor,need))
        return fail(err, errc::overflow, i, "conditional floor overflows");
    }
  }
  if (selected != count)
    return fail(err, errc::malformed, selected, "hidden terms must select ordered sites of one projection");
  topology_counted_block block{memory};
  if (!project_topology_components(input,sites,row.count,memory,work,block,err)) return false;
  if (bonus > 2 * block.rows.size())
    return fail(err, errc::malformed, bonus, "conditional excess exceeds twice the word count");
  if (!inspect(block,row.count,lower,masks,need,memory,work,err)) return false;
  // At equality the selected sites pay the bonus. Otherwise integrality
  // pays it through the projection multiplier alone.
  if (!checked_mul(row.excess.numerator,bonus,rhs) || !checked_add(rhs,bonus,rhs))
    return fail(err, errc::overflow, id, "hidden row right hand side overflows");
  for (size_t i = 0; i < row.count; ++i) {
    if (!work.take() || (out.size() == out.capacity() && !work.take(out.size()))) return false;
    const auto value = int64_t(bonus) + int64_t((masks[0] >> (2*i)) & 1) +
                       int64_t((masks[1] >> (2*i)) & 1);
    if (!out.push({size_t(sites[i]-1),value},err)) return false;
  }
  return true;
}

} // namespace matsen
