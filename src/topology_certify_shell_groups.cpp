#include "topology_certify_shells.hpp"
#include "topology_certify_conflict.hpp"

namespace matsen::topology_certify_detail {
namespace {

// Each partition can represent several original columns. Keep one list of
// the unused sites per partition. The degree counts adjacent *sites*, so
// repeated columns compete on the same terms as the uncompressed graph.
struct live_partition {
  uint64_t first{};
  uint64_t degree{};
};

template<class Visit>
bool neighbors(const conflict_basis& basis, size_t i, topology_bound_meter& work,
               Visit visit) noexcept {
  if (!work.take(basis.graph_words)) return false;
  for (size_t w = 0; w < basis.graph_words; ++w) {
    auto bits = basis.conflicts[i * basis.graph_words + w];
    while (bits) {
      if (!work.take()) return false;
      visit(64 * w + unsigned(__builtin_ctzll(bits)));
      bits &= bits - 1;
    }
  }
  return true;
}

void order(uint64_t& a, uint64_t& b) noexcept {
  if (b < a) {
    const auto temp = a;
    a = b;
    b = temp;
  }
}

} // namespace

bool select_topology_shell_groups(topology_bound_input input, const uint64_t* complement, size_t count,
                                  memory_budget& memory, topology_bound_meter& work,
                                  buffer<topology_shell_group>& out, error& err) noexcept {
  out.clear();
  if (count > input.sites || (count && !complement))
    return fail(err, errc::invalid_graph, count, "invalid shell complement extent");
  buffer<uint8_t> included{memory, true};
  if (!work.take(input.sites) || !included.resize(input.sites, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    const auto site = complement[i];
    if (!site || site > input.sites || (i && site <= complement[i - 1]))
      return fail(err, errc::invalid_graph, site, "shell complement must be strictly increasing");
    included[site - 1] = 1;
  }
  conflict_basis basis{memory};
  if (!build_conflicts(input, included.data(), basis, memory, work, err)) return false;
  const auto n = basis.groups.size();
  if (!basis.conflict_edges) return true;
  buffer<live_partition> live{memory, true};
  buffer<uint64_t> next{memory, true};
  if (!work.take(n) || !live.resize(n, err) ||
      !work.take(input.sites) || !next.resize(input.sites, err)) return false;
  for (size_t i = count; i; --i) {
    if (!work.take()) return false;
    const auto site = complement[i - 1];
    const auto g = basis.site_group[site - 1];
    if (g == UINT64_MAX) continue; // Constant sites have no conflicts.
    next[site - 1] = live[g].first;
    live[g].first = site;
  }
  for (size_t i = 0; i < n; ++i) {
    if (!neighbors(basis, i, work, [&](size_t j) noexcept {
          live[i].degree += basis.capacities[j];
        })) return false;
  }

  // Finish scarce endpoints first. If their edge lies in a triangle, one
  // extra original column buys another unit. Proposals only, verified by
  // the independent shell proof before crediting either kind of charge.
  const auto prefer = [&](size_t i, size_t j) noexcept {
    return live[i].first && live[i].degree &&
           (j == n || live[i].degree < live[j].degree ||
            (live[i].degree == live[j].degree && live[i].first < live[j].first));
  };
  const auto spend = [&](size_t i) noexcept {
    live[i].first = next[live[i].first - 1];
    return neighbors(basis, i, work, [&](size_t j) noexcept { --live[j].degree; });
  };
  buffer<topology_shell_group> proposals{memory, true};
  if (!proposals.reserve(count / 2, err)) return false;
  for (;;) {
    size_t a = n, b = n, c = n;
    if (!work.take(n)) return false;
    for (size_t i = 0; i < n; ++i)
      if (prefer(i, a)) a = i;
    if (a == n) break;
    if (!neighbors(basis, a, work, [&](size_t j) noexcept {
          if (prefer(j, b)) b = j;
        })) return false;
    if (b == n) return fail(err, errc::invalid_graph, a, "inconsistent shell conflict degree");
    if (!neighbors(basis, a, work, [&](size_t j) noexcept {
          if ((basis.conflicts[b * basis.graph_words + j / 64] >> (j % 64) & 1) &&
              prefer(j, c)) c = j;
        })) return false;
    topology_shell_group group{live[a].first, live[b].first, c == n ? 0 : live[c].first};
    order(group.left, group.right);
    if (group.third) {
      order(group.right, group.third);
      order(group.left, group.right);
    }
    if (!spend(a) || !spend(b) || (c != n && !spend(c)) ||
        !work.take() || !proposals.push(group, err)) return false;
  }
  if (!work.take(proposals.size()) || !out.resize(proposals.size(), err)) return false;
  for (size_t i = 0; i < proposals.size(); ++i) out[i] = proposals[i];
  return true;
}

bool propose_topology_shell_restoration(topology_bound_input input, const uint64_t* complement,
                                        size_t count, const topology_shell_group* groups,
                                        size_t group_count, memory_budget& memory,
                                        topology_bound_meter& work, buffer<uint64_t>& out,
                                        error& err) noexcept {
  out.clear();
  if (!input.leaves || input.leaves >= SIZE_MAX || (input.sites && !input.columns) ||
      count > input.sites || (count && !complement) ||
      group_count > count / 2 || (group_count && !groups))
    return fail(err, errc::invalid_graph, count, "invalid shell restoration extent");
  buffer<uint8_t> side{memory, true};
  if (!work.take(input.sites) || !side.resize(input.sites, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    const auto site = complement[i];
    if (!site || site > input.sites || (i && site <= complement[i - 1]))
      return fail(err, errc::invalid_graph, site, "invalid shell restoration complement");
    side[site - 1] = 1;
  }
  for (size_t i = 0; i < group_count; ++i) {
    if (!work.take(3)) return false;
    const auto [a, b, c] = groups[i];
    if (!a || a >= b || b > input.sites || (c && (b >= c || c > input.sites)) ||
        side[a - 1] != 1 || side[b - 1] != 1 || (c && side[c - 1] != 1))
      return fail(err, errc::invalid_graph, i, "invalid shell restoration group");
    side[a - 1] = side[b - 1] = 2;
    if (c) side[c - 1] = 2;
  }

  // Refine equivalence classes by retained coordinates, including the UA
  // in the reference class. Every live class is nonempty, so at most one
  // class per observation is needed. Only touch classes with deviations.
  struct bucket {
    size_t size{}, moved{}, child[4]{};
    unsigned states{};
  };
  const auto names = size_t(input.leaves) + 1;
  buffer<size_t> label{memory, true}, changed{memory, true};
  buffer<bucket> cells{memory, true};
  buffer<uint64_t> proposal{memory, true};
  if (!work.take(names) || !label.resize(names, err) ||
      !work.take(names) || !changed.resize(names, err) ||
      !work.take(names) || !cells.resize(names, err) || !proposal.reserve(count, err)) return false;
  cells[0].size = names;
  size_t next = 1;
  const auto concrete = [](unsigned mask) noexcept {
    return mask && mask <= 8 && !(mask & (mask - 1));
  };
  for (unsigned probe = 0; probe < 2; ++probe) {
    for (size_t s = 0; s < input.sites; ++s) {
      if (!work.take()) return false;
      if (bool(side[s]) != bool(probe)) continue;
      const auto& col = input.columns[s];
      if (!concrete(col.reference_mask) || col.size > input.leaves || (col.size && !col.deviations))
        return fail(err, errc::invalid_graph, s + 1, "invalid shell restoration column");
      size_t touched = 0;
      unsigned alleles = 0;
      for (size_t i = 0; i < col.size; ++i) {
        if (!work.take()) return false;
        const auto [leaf, mask] = col.deviations[i];
        if (leaf >= input.leaves || (i && leaf <= col.deviations[i - 1].leaf) ||
            !concrete(mask) || mask == col.reference_mask)
          return fail(err, errc::invalid_graph, s + 1, "invalid shell restoration deviation");
        auto& cell = cells[label[leaf]];
        if (!cell.moved) changed[touched++] = label[leaf];
        ++cell.moved;
        cell.states |= mask;
        alleles |= mask;
      }
      size_t splits = 0;
      for (size_t j = 0; j < touched; ++j) {
        if (!work.take()) return false;
        const auto id = changed[j];
        auto& cell = cells[id];
        // If no reference remains, reuse the parent for the first child.
        bool reuse = cell.moved == cell.size;
        splits += unsigned(__builtin_popcount(cell.states)) - unsigned(reuse);
        if (!probe) {
          for (auto bits = cell.states; bits; bits &= bits - 1) {
            cell.child[__builtin_ctz(bits)] = reuse ? id : next++;
            reuse = false;
          }
        }
        cell.moved = cell.states = 0;
      }
      if (probe) {
        // One-site gains are measured against the same frozen partition.
        // Protect a tied site only if used by the current group proposal.
        const auto singleton = unsigned(__builtin_popcount(alleles));
        if ((splits < singleton || (splits == singleton && side[s] == 2)) &&
            !proposal.push(s + 1, err)) return false;
      } else {
        for (size_t i = 0; i < col.size; ++i) {
          if (!work.take()) return false;
          const auto [leaf, mask] = col.deviations[i];
          auto& parent = cells[label[leaf]];
          label[leaf] = parent.child[__builtin_ctz(mask)];
          --parent.size;
          ++cells[label[leaf]].size;
        }
      }
    }
  }
  if (!work.take(proposal.size()) || !out.resize(proposal.size(), err)) return false;
  for (size_t i = 0; i < proposal.size(); ++i) out[i] = proposal[i];
  return true;
}

} // namespace matsen::topology_certify_detail
