#include "topology_certify_conflict.hpp"

namespace matsen::topology_certify_detail {
namespace {

constexpr uint64_t no_group = UINT64_MAX;

uint64_t bit(size_t value) noexcept { return uint64_t{1} << (value % 64); }

bool test_group_pair(conflict_basis& basis, size_t left, size_t right,
                     topology_bound_meter& work) noexcept {
  if (!work.take()) return false;
  bool conflict{};
  if (!topology_bound_detail::incompatible(basis.groups[left], basis.groups[right], basis.state_words, work, conflict))
    return false;
  ++basis.conflict_tests;
  if (conflict) {
    ++basis.conflict_edges;
    const auto words = basis.graph_words;
    basis.conflicts[left * words + right / 64] |= bit(right);
    basis.conflicts[right * words + left / 64] |= bit(left);
  }
  return true;
}

enum class sparse_scan { dense, complete, stopped };

uint64_t unordered_pairs(uint64_t count) noexcept {
  uint64_t result{};
  if (count < 2) return 0;
  const bool odd = count % 2;
  return checked_mul(odd ? count : count / 2, odd ? (count - 1) / 2 : count - 1, result)
    ? result : UINT64_MAX;
}

sparse_scan sparse_conflicts(topology_bound_input input, conflict_basis& basis, memory_budget& memory,
                             topology_bound_meter& work, error& err) noexcept {
  const auto count = basis.groups.size();
  if (count < 256 || basis.leaves == SIZE_MAX) return sparse_scan::dense;
  const auto leaf_slots = basis.leaves + 1;
  uint64_t postings{};
  if (!work.take(count)) return sparse_scan::stopped;
  const auto column = [&](size_t group) noexcept -> const topology_bound_column& {
    return input.columns[basis.groups[group].site - 1];
  };
  for (size_t group = 0; group < count; ++group)
    if (!checked_add(postings, column(group).size, postings)) return sparse_scan::dense;

  uint64_t slots{}, bytes{}, setup{}, indices{};
  if (!checked_add(leaf_slots, count, slots) || !checked_add(slots, postings, slots) ||
      !checked_mul(slots, sizeof(size_t), bytes) || !checked_add(bytes, 96, bytes) ||
      bytes > SIZE_MAX || bytes > memory.limit() - memory.current() ||
      !checked_mul(postings, 3, setup) || !checked_mul(leaf_slots, 2, indices) ||
      !checked_add(indices, count, indices) || !checked_add(setup, indices, setup) ||
      setup > work.limit - work.used) return sparse_scan::dense;

  // Two groups whose non-UA leaf sets are disjoint have only the reference
  // intersection and edges from one reference state to the other states.
  // Their observed incidence graph is acyclic. The non-UA set is invariant
  // under the partition grouping because each representative includes UA.
  buffer<size_t> offsets{memory, true}, members{memory, true}, seen{memory, true};
  error scratch_error{};
  const auto allocation_stop = [&]() noexcept {
    if (scratch_error.code == errc::resource_limit) return sparse_scan::dense;
    err = scratch_error;
    return sparse_scan::stopped;
  };
  if (!work.take(leaf_slots)) return sparse_scan::stopped;
  if (!offsets.resize(leaf_slots, scratch_error)) return allocation_stop();
  for (size_t group = 0; group < count; ++group) {
    const auto& site = column(group);
    for (size_t i = 0; i < site.size; ++i) {
      if (!work.take()) return sparse_scan::stopped;
      ++offsets[site.deviations[i].leaf];
    }
  }

  // Avoid repeated posting visits on dense inputs. This estimate affects
  // only routing. Both scan paths check the same complete conflict graph.
  uint64_t pair_budget{};
  const auto pairs = unordered_pairs(count);
  if (!checked_mul(pairs, 8, pair_budget)) pair_budget = UINT64_MAX;
  size_t end = 0;
  for (auto& offset : offsets) {
    if (!work.take()) return sparse_scan::stopped;
    const auto visits = unordered_pairs(offset);
    if (visits > pair_budget) return sparse_scan::dense;
    pair_budget -= visits;
    end += offset;
    offset = end;
  }
  if (!work.take(postings) || !work.take(count)) return sparse_scan::stopped;
  if (!members.resize(size_t(postings), scratch_error) || !seen.resize(count, scratch_error))
    return allocation_stop();
  for (size_t group = 0; group < count; ++group) {
    const auto& site = column(group);
    for (size_t i = 0; i < site.size; ++i) {
      if (!work.take()) return sparse_scan::stopped;
      members[--offsets[site.deviations[i].leaf]] = group;
    }
  }

  for (size_t left = 0; left < count; ++left) {
    const auto& site = column(left);
    for (size_t i = 0; i < site.size; ++i) {
      if (!work.take()) return sparse_scan::stopped;
      const auto leaf = site.deviations[i].leaf;
      for (size_t at = offsets[leaf]; at < offsets[leaf + 1]; ++at) {
        if (!work.take()) return sparse_scan::stopped;
        const auto right = members[at];
        // Reverse fill ordered each posting list by descending group ID.
        if (right <= left) break;
        if (seen[right] == left + 1) continue;
        seen[right] = left + 1;
        if (!test_group_pair(basis, left, right, work)) return sparse_scan::stopped;
      }
    }
  }
  return sparse_scan::complete;
}

// Count exact nonempty joint classes. Each new coordinate refines the
// intersection inherited from the preceding coordinates.
bool count_tuples(const topology_bound_detail::partition* const* partitions,
                  unsigned count, unsigned depth, size_t words, const uint64_t* parent,
                  uint64_t* scratch, topology_bound_meter& work, uint64_t& distinct) noexcept {
  const auto& column = *partitions[depth];
  for (unsigned state = 0; state < column.count; ++state) {
    const auto* row = column.states + size_t(state) * words;
    if (!parent) {
      if (!count_tuples(partitions, count, depth + 1, words, row, scratch, work, distinct)) return false;
      continue;
    }
    if (depth + 1 == count) {
      for (size_t w = 0; w < words; ++w) {
        if (!work.take()) return false;
        if (parent[w] & row[w]) {
          ++distinct;
          break;
        }
      }
      continue;
    }
    if (!work.take(words)) return false;
    uint64_t present = 0;
    for (size_t w = 0; w < words; ++w) {
      scratch[w] = parent[w] & row[w];
      present |= scratch[w];
    }
    if (present && !count_tuples(partitions, count, depth + 1, words, scratch, scratch + words, work, distinct))
      return false;
  }
  return true;
}

bool inspect_block(const conflict_basis& basis, const topology_joint_block& block, uint64_t* scratch,
                   topology_bound_meter& work, topology_block_receipt& receipt, uint64_t& separate,
                   error& err) noexcept {
  if (block.count < 2 || block.count > 4)
    return fail(err, errc::invalid_graph, block.count, "joint topology block requires two to four original columns");
  const topology_bound_detail::partition* parts[4]{};
  separate = 0;
  if (!work.take(4)) return false;
  for (unsigned i = 0; i < 4; ++i) {
    const auto site = block.sites[i];
    if (i >= block.count) {
      if (site) return fail(err, errc::invalid_graph, site, "unused joint block coordinate must be zero");
      continue;
    }
    if (!site || site > basis.site_group.size() || basis.site_group[site - 1] == no_group)
      return fail(err, errc::invalid_graph, site, "joint topology block needs an active column in its domain");
    for (unsigned j = 0; j < i; ++j)
      if (site == block.sites[j]) return fail(err, errc::invalid_graph, site, "repeated column in joint topology block");
    parts[i] = &basis.groups[basis.site_group[site - 1]];
    separate += parts[i]->count - 1;
  }
  uint64_t distinct{};
  if (!count_tuples(parts, block.count, 0, basis.state_words, nullptr, scratch, work, distinct)) return false;
  if (!distinct) return fail(err, errc::invalid_graph, 0, "joint topology block has no observations");
  const auto joint = distinct - 1;
  receipt = {block, distinct, joint > separate ? joint : separate};
  return true;
}

bool adopt_block(const conflict_basis& basis, const topology_block_receipt& row, buffer<uint8_t>& used,
                 buffer<uint64_t>& remaining, topology_bound_meter& work,
                 buffer<topology_block_receipt>& output, error& err) noexcept {
  if (!work.take(row.block.count)) return false;
  for (unsigned i = 0; i < row.block.count; ++i) {
    if (used[row.block.sites[i] - 1])
      return fail(err, errc::invalid_graph, row.block.sites[i], "joint topology blocks overlap on original columns");
  }
  if (!output.push(row, err)) return false;
  for (unsigned i = 0; i < row.block.count; ++i) {
    const auto site = row.block.sites[i] - 1;
    used[site] = 1;
    --remaining[basis.site_group[site]];
  }
  return true;
}

struct proposal {
  topology_block_receipt receipt{};
  uint64_t gain{};
};

bool discover(const conflict_basis& basis, unsigned width, unsigned next, topology_joint_block& block,
              uint64_t* scratch, topology_bound_meter& work, buffer<proposal>& bank, error& err) noexcept {
  if (block.count >= 2) {
    topology_block_receipt receipt{};
    uint64_t base{};
    if (!inspect_block(basis, block, scratch, work, receipt, base, err)) return false;
    if (receipt.floor > base && !bank.push({receipt, receipt.floor - base}, err)) return false;
  }
  if (block.count == 4) return true;
  auto& coordinate = block.sites[block.count];
  for (unsigned i = next; i < width; ++i) {
    if (!work.take()) return false;
    coordinate = basis.groups[i].site;
    ++block.count;
    if (!discover(basis, width, i + 1, block, scratch, work, bank, err)) return false;
    --block.count;
  }
  coordinate = 0;
  return true;
}

bool auto_blocks(const conflict_basis& basis, uint64_t* scratch, buffer<uint8_t>& used,
                 buffer<uint64_t>& remaining, memory_budget& memory, topology_bound_meter& work,
                 buffer<topology_block_receipt>& output, error& err) noexcept {
  // Screen a finite menu of the highest-multiplicity partition types.
  // Their minimum original coordinates retain deterministic provenance.
  constexpr unsigned width_limit = 16;
  const auto count = basis.groups.size();
  const auto width = count < width_limit ? unsigned(count) : width_limit;
  topology_joint_block seed{};
  buffer<proposal> bank{memory, true};
  if (!discover(basis, width, 0, seed, scratch, work, bank, err)) return false;
  for (;;) {
    const proposal* best = nullptr;
    for (const auto& candidate : bank) {
      const auto& block = candidate.receipt.block;
      if (!work.take(block.count)) return false;
      bool free = true;
      for (unsigned i = 0; i < block.count; ++i) free &= !used[block.sites[i] - 1];
      if (!free) continue;
      if (!best || candidate.gain > best->gain ||
          (candidate.gain == best->gain && block.count < best->receipt.block.count)) best = &candidate;
    }
    if (!best) return true;
    if (!adopt_block(basis, best->receipt, used, remaining, work, output, err)) return false;
  }
}

} // namespace

bool build_conflicts(topology_bound_input input, const uint8_t* included, conflict_basis& basis,
                     memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  topology_bound_report prepared{};
  {
    buffer<topology_bound_detail::partition> active{memory, true};
    const bool ready = prepare_conflict_partitions(input, included, active, basis.masks, prepared, work, err);
    basis.distinct_floor = prepared.distinct_floor;
    if (!ready) return false;
    basis.leaves = size_t(input.leaves);
    basis.state_words = size_t(prepared.state_words);
    if (!work.take(input.sites) || !basis.site_group.resize(input.sites, err)) return false;
    for (auto& index : basis.site_group) index = no_group;
    if (!group_conflict_partitions(active.data(), active.size(), basis, memory, work, err)) return false;
  }
  basis.groups_complete = true;

  const size_t count = basis.groups.size();
  if (count < 2) {
    basis.graph_complete = true;
    return true;
  }
  const size_t words = count / 64 + size_t(count % 64 != 0);
  uint64_t cells{};
  if (!checked_mul(count, words, cells) || cells > SIZE_MAX / sizeof(uint64_t))
    return fail(err, errc::resource_limit, 0, "topology certification conflict storage exceeds the address space");
  if (!work.take(cells) || !basis.conflicts.resize(size_t(cells), err)) return false;
  basis.graph_words = words;
  const auto scanned = sparse_conflicts(input, basis, memory, work, err);
  if (scanned == sparse_scan::stopped) return false;
  if (scanned == sparse_scan::dense) {
    for (size_t i = 0; i < count; ++i)
      for (size_t j = i + 1; j < count; ++j)
        if (!test_group_pair(basis, i, j, work)) return false;
  }
  basis.graph_complete = true;
  return true;
}

bool certify_blocks(const conflict_basis& basis, const topology_certify_proposals& proposals,
                    memory_budget& memory, topology_bound_meter& work,
                    buffer<topology_block_receipt>& output, buffer<uint64_t>& remaining, error& err) noexcept {
  if (!basis.groups_complete || (proposals.block_count && !proposals.blocks))
    return fail(err, errc::invalid_graph, 0, "joint topology certification needs validated groups and proposals");
  if (!work.take(basis.capacities.size()) || !remaining.resize(basis.capacities.size(), err)) return false;
  for (size_t i = 0; i < remaining.size(); ++i) remaining[i] = basis.capacities[i];
  if (proposals.supplied && !proposals.block_count) return true;
  if (!proposals.supplied && basis.groups.size() < 2) return true;

  buffer<uint8_t> used{memory, true};
  buffer<uint64_t> scratch{memory, true};
  uint64_t scratch_words{};
  if (!checked_mul(basis.state_words, 2, scratch_words) || scratch_words > SIZE_MAX / sizeof(uint64_t))
    return fail(err, errc::resource_limit, 0, "joint topology block scratch exceeds the address space");
  if (!work.take(basis.site_group.size()) || !used.resize(basis.site_group.size(), err) ||
      !work.take(scratch_words) || !scratch.resize(size_t(scratch_words), err)) return false;
  if (!proposals.supplied) return auto_blocks(basis, scratch.data(), used, remaining, memory, work, output, err);
  for (size_t i = 0; i < proposals.block_count; ++i) {
    topology_block_receipt receipt{};
    uint64_t separate{};
    if (!inspect_block(basis, proposals.blocks[i], scratch.data(), work, receipt, separate, err) ||
        !adopt_block(basis, receipt, used, remaining, work, output, err)) return false;
  }
  return true;
}

} // namespace matsen::topology_certify_detail
