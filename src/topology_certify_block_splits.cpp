#include "topology_certify_block_splits.hpp"

#include "topology_certify_block_count.hpp"

namespace matsen {
namespace {

constexpr size_t absent = SIZE_MAX;

struct vertex {
  size_t parent{absent}, entry{absent}, low{}, end{}, names{};
};

struct visit {
  size_t index{}, next{};
};

bool find_row(const buffer<uint64_t>& rows, uint64_t genome, size_t& index,
              topology_bound_meter& work) noexcept {
  size_t first = 0, last = rows.size();
  while (first < last) {
    if (!work.take()) return false;
    const auto middle = first + (last - first) / 2;
    if (rows[middle] < genome) first = middle + 1;
    else last = middle;
  }
  index = first < rows.size() && rows[first] == genome ? first : absent;
  return true;
}

size_t split_words(size_t leaves) noexcept { return leaves / 64 + 1; }

bool contained(const vertex& root, const vertex& candidate) noexcept {
  return root.entry <= candidate.entry && candidate.entry < root.end;
}

bool save_bridge(size_t block, size_t child, const topology_counted_block& basis,
                 const buffer<vertex>& visits, size_t leaves, topology_block_split_index& proof,
                 topology_bound_meter& work, error& err) noexcept {
  const auto& below = visits[child];
  if (below.names < 2 || leaves + 1 - below.names < 2) return true;
  const auto words = split_words(leaves);
  const auto offset = proof.masks.size();
  if (words > SIZE_MAX - offset)
    return fail(err, errc::resource_limit, block, "projected split mask capacity overflow");
  if (!work.take(words) || !work.take(leaves)) return false;
  const auto extent = offset + words;
  if (extent > proof.masks.capacity()) {
    const auto capacity = proof.masks.capacity();
    const auto next = capacity < SIZE_MAX / 2 && capacity * 2 > extent ? capacity * 2 : extent;
    if (!work.take(offset) || !proof.masks.reserve(next, err)) return false;
  }
  if (!proof.masks.resize(extent, err)) return false;
  const auto reference_inside = contained(below, visits[basis.names_to_row[leaves]]);
  for (size_t leaf = 0; leaf < leaves; ++leaf) {
    if ((leaf % 64) == 0 && !work.take(0)) {
      proof.masks.resize(offset, err);
      return false;
    }
    if (contained(below, visits[basis.names_to_row[leaf]]) != reference_inside)
      proof.masks[offset + leaf / 64] |= uint64_t{1} << (leaf % 64);
  }
  const auto first = basis.rows[below.parent], second = basis.rows[child];
  if (!work.take() || (proof.splits.size() == proof.splits.capacity() && !work.take(proof.splits.size())) ||
      !proof.splits.push({block, first < second ? first : second,
                          first < second ? second : first, offset}, err)) {
    proof.masks.resize(offset, err);
    return false;
  }
  return true;
}

bool incompatible(const uint64_t* a, const uint64_t* b, size_t words, bool& result,
                  topology_bound_meter& work) noexcept {
  bool common = false, first_only = false, second_only = false;
  result = false;
  for (size_t word = 0; word < words; ++word) {
    if (!work.take()) return false;
    common |= (a[word] & b[word]) != 0;
    first_only |= (a[word] & ~b[word]) != 0;
    second_only |= (b[word] & ~a[word]) != 0;
    // Both sides exclude the fixed UA, so the fourth intersection is
    // occupied regardless of the named leaves in the corresponding mask.
    if (common && first_only && second_only) {
      result = true;
      break;
    }
  }
  return true;
}

} // namespace

bool append_topology_block_splits(size_t block, size_t width, const topology_counted_block& basis,
                                  size_t named_leaves, topology_block_split_index& proof,
                                  memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (basis.components != 1) return true;
  if (!width || width > topology_block_sites_max || named_leaves >= SIZE_MAX ||
      basis.names_to_row.size() != named_leaves + 1 || basis.rows.empty())
    return fail(err, errc::invalid_graph, block, "invalid connected projected block");
  if (basis.rows.size() < 2 || named_leaves < 3) return true;

  buffer<vertex> states{memory, true};
  buffer<visit> stack{memory, true};
  const auto count = basis.rows.size();
  if (!work.take(count) || !states.resize(count, err) || !stack.reserve(count, err)) return false;
  for (const auto rank : basis.names_to_row) {
    if (!work.take()) return false;
    if (rank >= count) return fail(err, errc::invalid_graph, rank, "projected named row is invalid");
    ++states[rank].names;
  }
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if (!states[i].names || (i && basis.rows[i] <= basis.rows[i - 1]) ||
        (width < topology_block_sites_max && basis.rows[i] >> (2 * width)))
      return fail(err, errc::invalid_graph, i, "projected genome row is invalid or unordered");
  }

  // An optimum at k-1 uses each of k observed genomes once in the unit
  // graph. Its spanning tree must contain every bridge. Find the bridges
  // with iterative low links and defer split publication until the census
  // has proved connectivity.
  states[0].entry = 0;
  size_t visited = 1;
  if (!stack.push({0, 0}, err)) return false;
  while (!stack.empty()) {
    if (!work.take()) return false;
    auto& frame = stack[stack.size() - 1];
    auto& row = states[frame.index];
    if (frame.next == 4 * width) {
      row.end = visited;
      if (row.parent != absent) {
        auto& parent = states[row.parent];
        if (row.low < parent.low) parent.low = row.low;
        parent.names += row.names;
      }
      stack.pop();
      continue;
    }
    const auto edit = frame.next++;
    const auto shift = (edit / 4) * 2;
    const auto mask = uint64_t{3} << shift;
    const auto replacement = uint64_t(edit % 4) << shift;
    const auto current = basis.rows[frame.index];
    if ((current & mask) == replacement) continue;
    size_t neighbor{};
    if (!find_row(basis.rows, (current & ~mask) | replacement, neighbor, work)) return false;
    if (neighbor == absent || neighbor == row.parent) continue;
    auto& next = states[neighbor];
    if (next.entry == absent) {
      next.parent = frame.index;
      next.entry = next.low = visited++;
      if (!stack.push({neighbor, 0}, err)) return false;
    } else if (next.entry < row.low) {
      row.low = next.entry;
    }
  }
  if (visited != count)
    return fail(err, errc::invalid_graph, block, "projected unit graph disagrees with connected census");
  for (size_t child = 1; child < count; ++child) {
    if (!work.take()) return false;
    const auto& row = states[child];
    if (row.low > states[row.parent].entry &&
        !save_bridge(block, child, basis, states, named_leaves, proof, work, err)) return false;
  }
  return true;
}

bool pair_topology_block_splits(const topology_block_split_index& proof, size_t blocks,
                                size_t named_leaves, buffer<topology_block_split_pair>& pairs,
                                memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  const auto words = split_words(named_leaves);
  for (const auto& split : proof.splits) {
    if (!work.take()) return false;
    if (split.block >= blocks || split.side_offset > proof.masks.size() ||
        words > proof.masks.size() - split.side_offset)
      return fail(err, errc::invalid_graph, split.block, "invalid projected split index");
  }
  buffer<uint8_t> paid{memory, true};
  if (!work.take(blocks) || !paid.resize(blocks, err)) return false;
  // Preserve earlier sealed pairs when adding more under a fresh allowance.
  for (const auto& pair : pairs) {
    if (!work.take()) return false;
    const auto a = pair.left.block, b = pair.right.block;
    if (a >= blocks || b >= blocks || a == b || paid[a] || paid[b])
      return fail(err, errc::invalid_graph, a, "projected block split debits overlap");
    paid[a] = paid[b] = 1;
  }
  for (size_t i = 0; i < proof.splits.size(); ++i) {
    if (!work.take()) return false;
    const auto& left = proof.splits[i];
    if (paid[left.block]) continue;
    for (size_t j = i + 1; j < proof.splits.size(); ++j) {
      if (!work.take()) return false;
      const auto& right = proof.splits[j];
      if (right.block == left.block || paid[right.block]) continue;
      bool separate{};
      if (!incompatible(proof.masks.data() + left.side_offset, proof.masks.data() + right.side_offset,
                        words, separate, work)) return false;
      if (!separate) continue;
      if ((pairs.size() == pairs.capacity() && !work.take(pairs.size())) ||
          !pairs.push({left, right}, err)) return false;
      paid[left.block] = paid[right.block] = 1;
      break;
    }
  }
  return true;
}

} // namespace matsen
