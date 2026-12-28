#include <larch3/topology_certify.hpp>

#include "topology_certify_connector.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/hash.hpp>

namespace matsen {
namespace {

constexpr uint64_t no_rank = UINT64_MAX;

struct sparse_row {
  size_t begin{}, count{};
  uint64_t hash{};
};

bool concrete(uint8_t mask) noexcept {
  return mask && mask <= 8 && !(mask & (mask - 1));
}

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

struct projected_rows {
  buffer<sparse_row> rows;
  buffer<uint64_t> values;
  buffer<uint64_t> distinct;

  explicit projected_rows(memory_budget& memory) noexcept
      : rows{memory, true}, values{memory, true}, distinct{memory, true} {}

  uint64_t token(size_t rank, size_t index) const noexcept {
    return values[rows[rank].begin + index];
  }

  bool compare(size_t a, size_t b, topology_bound_meter& work, int& order) const noexcept {
    if (!work.take()) return false;
    const auto& left = rows[a];
    const auto& right = rows[b];
    if (left.hash != right.hash) {
      order = left.hash < right.hash ? -1 : 1;
      return true;
    }
    if (left.count != right.count) {
      order = left.count < right.count ? -1 : 1;
      return true;
    }
    for (size_t i = 0; i < left.count; ++i) {
      if (!work.take()) return false;
      const auto x = token(a, i);
      const auto y = token(b, i);
      if (x != y) {
        order = x < y ? -1 : 1;
        return true;
      }
    }
    order = 0;
    return true;
  }

  bool read(topology_bound_input input, const uint8_t* retained, memory_budget& memory,
            topology_bound_meter& work, error& err, buffer<uint64_t>* ordered_names = nullptr) noexcept {
    if (!input.leaves || input.leaves >= SIZE_MAX || input.sites > UINT64_MAX / 16 ||
        (input.sites && !input.columns))
      return fail(err, errc::invalid_graph, 0, "invalid connector observation extent");
    // The rank after the last named leaf is the fixed reference. Its sparse
    // row is empty on every projection, even if a named leaf also matches it.
    const auto terminals = size_t(input.leaves) + 1;
    if (!work.take(terminals) || !rows.resize(terminals, err)) return false;
    for (size_t site = 0; site < input.sites; ++site) {
      if (!work.take()) return false;
      if (retained && !retained[site]) continue;
      const auto& column = input.columns[site];
      if (!concrete(column.reference_mask) || (column.size && !column.deviations) ||
          column.size > input.leaves)
        return fail(err, errc::invalid_graph, site + 1, "invalid connector column");
      uint64_t previous = no_rank;
      for (size_t i = 0; i < column.size; ++i) {
        if (!work.take()) return false;
        const auto& deviation = column.deviations[i];
        if (deviation.leaf >= input.leaves || (i && deviation.leaf <= previous) ||
            !concrete(deviation.mask) || deviation.mask == column.reference_mask)
          return fail(err, errc::invalid_graph, site + 1, "invalid sparse connector deviation");
        ++rows[size_t(deviation.leaf)].count;
        previous = deviation.leaf;
      }
    }
    size_t entries = 0;
    for (auto& row : rows) {
      if (!work.take()) return false;
      if (row.count > SIZE_MAX - entries)
        return fail(err, errc::overflow, 0, "connector sparse rows overflow");
      row.begin = entries;
      entries += row.count;
      row.count = 0;
    }
    if (!work.take(entries) || !values.resize(entries, err)) return false;
    for (size_t site = 0; site < input.sites; ++site) {
      if (!work.take()) return false;
      if (retained && !retained[site]) continue;
      const auto& column = input.columns[site];
      for (size_t i = 0; i < column.size; ++i) {
        if (!work.take()) return false;
        const auto& deviation = column.deviations[i];
        auto& row = rows[size_t(deviation.leaf)];
        const uint64_t packed = (uint64_t(site) << 4) | deviation.mask;
        values[row.begin + row.count++] = packed;
        row.hash ^= ogi::hash<uint64_t>{}(packed);
      }
    }

    struct row_order {
      const projected_rows& basis;
      topology_bound_meter& work;
    } ordered{*this, work};
    const auto by_row = [](void* raw, uint64_t a, uint64_t b, int& order) noexcept {
      auto& state = *static_cast<row_order*>(raw);
      if (!state.basis.compare(size_t(a), size_t(b), state.work, order)) return false;
      if (!order) order = a < b ? -1 : (a > b ? 1 : 0);
      return true;
    };
    buffer<uint64_t> sorted{memory, true};
    if (!work.take(terminals) || !sorted.resize(terminals, err)) return false;
    for (size_t i = 0; i < terminals; ++i) sorted[i] = i;
    if (!ogi::controlled_fallible_sort_u64(sorted.data(), sorted.size(), by_row, &ordered,
                                          {&work, charge_swap})) return false;
    uint64_t last = no_rank;
    for (const auto rank : sorted) {
      int comparison = 1;
      if (last != no_rank && !compare(size_t(last), size_t(rank), work, comparison)) return false;
      if (comparison && (!work.take() || !distinct.push(rank, err))) return false;
      last = rank;
    }
    if (ordered_names) *ordered_names = static_cast<buffer<uint64_t>&&>(sorted);
    return true;
  }

  bool distance_less_than(size_t a, size_t b, unsigned radius, topology_bound_meter& work,
                          bool& close) const noexcept {
    if (!work.take()) return false;
    size_t left = 0, right = 0;
    const auto a_count = rows[a].count;
    const auto b_count = rows[b].count;
    if ((a_count > b_count ? a_count - b_count : b_count - a_count) >= radius) {
      close = false;
      return true;
    }
    while (left < a_count && right < b_count && radius) {
      if (!work.take()) return false;
      const auto x = token(a, left);
      const auto y = token(b, right);
      const auto x_site = x >> 4;
      const auto y_site = y >> 4;
      left += x_site <= y_site;
      right += y_site <= x_site;
      radius -= x != y;
    }
    close = (a_count - left) + (b_count - right) < radius;
    return true;
  }
};

struct signature_index {
  buffer<uint64_t> keys;
  buffer<uint64_t> order;
  size_t size{};

  explicit signature_index(memory_budget& memory) noexcept : keys{memory, true}, order{memory, true} {}

  bool build(const projected_rows& basis, size_t lanes, topology_bound_meter& work,
             error& err) noexcept {
    size = basis.distinct.size();
    uint64_t key_cells{}, order_cells{};
    if (!checked_mul(lanes, basis.rows.size(), key_cells) ||
        !checked_mul(lanes, size, order_cells) || key_cells > SIZE_MAX || order_cells > SIZE_MAX)
      return fail(err, errc::overflow, 0, "connector signature extent overflows");
    if (!work.take(key_cells) || !keys.resize(size_t(key_cells), err) ||
        !work.take(order_cells) || !order.resize(size_t(order_cells), err)) return false;
    for (const auto rank : basis.distinct) {
      const auto& row = basis.rows[size_t(rank)];
      if (!work.take(row.count)) return false;
      for (size_t i = 0; i < row.count; ++i) {
        const auto value = basis.token(size_t(rank), i);
        const auto lane = size_t((value >> 4) % lanes);
        keys[lane * basis.rows.size() + size_t(rank)] ^= ogi::hash<uint64_t>{}(value);
      }
    }
    struct key_order {
      const uint64_t* keys;
      topology_bound_meter& work;
    } ordered{keys.data(), work};
    const auto by_key = [](void* raw, uint64_t a, uint64_t b, int& comparison) noexcept {
      auto& state = *static_cast<key_order*>(raw);
      if (!state.work.take()) return false;
      const auto x = state.keys[a];
      const auto y = state.keys[b];
      if (x != y) comparison = x < y ? -1 : 1;
      else comparison = a < b ? -1 : (a > b ? 1 : 0);
      return true;
    };
    for (size_t lane = 0; lane < lanes; ++lane) {
      auto* begin = order.data() + lane * size;
      for (size_t i = 0; i < size; ++i) begin[i] = basis.distinct[i];
      ordered.keys = keys.data() + lane * basis.rows.size();
      if (!ogi::controlled_fallible_sort_u64(begin, size, by_key, &ordered,
                                            {&work, charge_swap})) return false;
    }
    return true;
  }

  // Distances below `lanes` leave at least one of the disjoint projections
  // unchanged. Equal fingerprints only propose a pair. The exact sparse
  // distance comparison decides if the pair really conflicts.
  bool too_close(const projected_rows& basis, size_t rank, size_t lanes,
                 const buffer<uint8_t>& selected, topology_bound_meter& work,
                 bool& result) const noexcept {
    for (size_t lane = 0; lane < lanes; ++lane) {
      const auto* projected_keys = keys.data() + lane * basis.rows.size();
      const auto* sorted = order.data() + lane * size;
      const uint64_t key = projected_keys[rank];
      size_t low = 0, high = size;
      while (low < high) {
        if (!work.take()) return false;
        const auto mid = low + (high - low) / 2;
        if (projected_keys[sorted[mid]] < key) low = mid + 1;
        else high = mid;
      }
      for (size_t i = low; i < size; ++i) {
        if (!work.take()) return false;
        const auto other = size_t(sorted[i]);
        if (projected_keys[other] != key) break;
        if (!selected[other]) continue;
        bool close{};
        if (!basis.distance_less_than(rank, other, unsigned(lanes), work, close)) return false;
        if (close) {
          result = true;
          return true;
        }
      }
    }
    result = false;
    return true;
  }
};

struct distance_components {
  struct member { size_t parent{}, size{1}; };
  buffer<member> members;
  uint64_t forest{};

  explicit distance_components(memory_budget& memory) noexcept : members{memory, true} {}

  bool root(size_t rank, topology_bound_meter& work, size_t& representative) noexcept {
    while (members[rank].parent != rank) {
      if (!work.take()) return false;
      members[rank].parent = members[members[rank].parent].parent;
      rank = members[rank].parent;
    }
    representative = rank;
    return true;
  }

  bool census(const projected_rows& basis, memory_budget& memory, topology_bound_meter& work,
              error& err) noexcept {
    if (!work.take(basis.rows.size()) || !members.resize(basis.rows.size(), err)) return false;
    for (size_t i = 0; i < members.size(); ++i) members[i].parent = i;
    constexpr size_t lanes = 2;
    signature_index signatures{memory};
    if (!signatures.build(basis, lanes, work, err)) return false;
    const auto count = signatures.size;
    for (size_t lane = 0; lane < lanes; ++lane) {
      const auto* keys = signatures.keys.data() + lane * basis.rows.size();
      const auto* sorted = signatures.order.data() + lane * count;
      size_t begin = 0;
      while (begin < count) {
        if (!work.take()) return false;
        size_t end = begin + 1;
        while (end < count && keys[sorted[end]] == keys[sorted[begin]]) {
          if (!work.take()) return false;
          ++end;
        }
        for (size_t i = begin; i < end; ++i) {
          if (!work.take()) return false;
          for (size_t j = i + 1; j < end; ++j) {
            if (!work.take()) return false;
            size_t a{}, b{};
            if (!root(size_t(sorted[i]), work, a) || !root(size_t(sorted[j]), work, b)) return false;
            if (a == b) continue;
            bool close{};
            if (!basis.distance_less_than(size_t(sorted[i]), size_t(sorted[j]), 2, work, close)) return false;
            if (!close) continue;
            if (members[a].size < members[b].size) {
              const auto swap = a;
              a = b;
              b = swap;
            }
            members[a].size += members[b].size;
            members[b].parent = a;
            ++forest;
          }
        }
        begin = end;
      }
    }
    return true;
  }

  bool isolated(size_t rank) const noexcept {
    return members[rank].parent == rank && members[rank].size == 1;
  }
};

bool pack_isolates(const projected_rows& basis, buffer<uint64_t>& candidates, memory_budget& memory,
                   topology_bound_meter& work, buffer<uint64_t>& packing,
                   topology_connector_report& report, error& err) noexcept {
  struct candidate_order {
    const projected_rows& basis;
    topology_bound_meter& work;
  } ordered{basis, work};
  const auto by_length = [](void* raw, uint64_t a, uint64_t b, int& comparison) noexcept {
    auto& state = *static_cast<candidate_order*>(raw);
    if (!state.work.take()) return false;
    const auto x = state.basis.rows[size_t(a)].count;
    const auto y = state.basis.rows[size_t(b)].count;
    if (x != y) comparison = x < y ? -1 : 1;
    else comparison = a < b ? -1 : (a > b ? 1 : 0);
    return true;
  };
  if (!ogi::controlled_fallible_sort_u64(candidates.data(), candidates.size(), by_length,
                                        &ordered, {&work, charge_swap})) return false;
  constexpr size_t lanes = 3;
  signature_index signatures{memory};
  buffer<uint8_t> selected{memory, true};
  if (!signatures.build(basis, lanes, work, err) || !work.take(basis.rows.size()) ||
      !selected.resize(basis.rows.size(), err)) return false;
  for (const auto rank : candidates) {
    bool collision{};
    if (!signatures.too_close(basis, size_t(rank), lanes, selected, work, collision)) return false;
    if (collision) continue;
    uint64_t lower{};
    if (!checked_add(report.genomes, report.packed, lower))
      return fail(err, errc::overflow, 0, "connector packing floor overflows");
    if (!work.take() || !packing.push(rank, err)) return false;
    selected[size_t(rank)] = 1;
    ++report.packed;
    report.lower = lower;
  }
  return true;
}

struct steiner_axis {
  size_t site{}, stride{}, states{};
  uint8_t observed{}, reference{};
};

constexpr auto terminal_limit = topology_certify_detail::steiner_terminal_limit;

struct steiner_trace {
  uint64_t target;
  buffer<uint64_t>& names;
  buffer<topology_certify_detail::topology_refinement_join>& joins;
  topology_bound_meter& work;
  error& err;
  size_t roots[terminal_limit]{};

  bool join(size_t left, size_t right, size_t& id) noexcept {
    id = names.size() - 1 + joins.size();
    return work.take() && joins.push({left, right}, err);
  }

  // Give every named leaf its own slot. Equal genotypes can be joined in
  // balanced rounds at zero cost. The synthetic UA is never a named tip.
  bool terminals(const projected_rows& basis, size_t& active) noexcept {
    const auto leaves = names.size() - 1;
    if (leaves > SIZE_MAX / 2)
      return fail(err, errc::overflow, leaves, "connector traceback extent overflows");
    if (!work.take(leaves) || !joins.reserve(leaves - 1, err)) return false;
    size_t first{};
    for (size_t t = 0; t < basis.distinct.size(); ++t) {
      if (!work.take()) return false;
      if (first >= names.size() || names[first] != basis.distinct[t])
        return fail(err, errc::invalid_graph, t, "connector traceback terminal order changed");
      size_t end = first + 1;
      while (end < names.size()) {
        int cmp{};
        if (!basis.compare(names[first], names[end], work, cmp)) return false;
        if (cmp) break;
        ++end;
      }
      // The tie break is increasing rank, so the UA, if present, is last.
      size_t length = end - first - (names[end - 1] == leaves);
      while (length > 1) {
        size_t used{};
        for (size_t i = 0; i + 1 < length; i += 2)
          if (!join(names[first + i], names[first + i + 1], names[first + used++])) return false;
        if (length % 2) names[first + used++] = names[first + length - 1];
        length = used;
      }
      if (length) {
        active |= size_t{1} << t;
        roots[t] = names[first];
      }
      first = end;
    }
    return (first == names.size() && active) ||
           fail(err, errc::invalid_graph, first, "connector traceback lost named terminals");
  }

  // Each split decreases the terminal count, bounding recursion by nine.
  // Between splits follow unit neighbors of strictly smaller closed cost.
  // No backpointer table is needed and the proof path stays unchanged.
  bool descend(const uint32_t* costs, size_t vertices, const steiner_axis* axes, size_t count,
               size_t subset, size_t v, size_t& root) noexcept {
    if (!(subset & (subset - 1))) {
      root = roots[__builtin_ctzll(subset)];
      return true;
    }
    const auto* row = costs + subset * vertices;
    for (;;) {
      for (auto left = (subset - 1) & subset; left; left = (left - 1) & subset) {
        if (!work.take()) return false;
        const auto right = subset ^ left;
        if (left > right || costs[left * vertices + v] + costs[right * vertices + v] != row[v]) continue;
        size_t a{}, b{};
        return descend(costs, vertices, axes, count, left, v, a) &&
               descend(costs, vertices, axes, count, right, v, b) && join(a, b, root);
      }
      size_t next = v;
      for (size_t i = 0; i < count && next == v; ++i) {
        const auto& axis = axes[i];
        if (!work.take(axis.states)) return false;
        const auto base = v - ((v / axis.stride) % axis.states) * axis.stride;
        for (size_t j = 0; j < axis.states; ++j) {
          const auto neighbor = base + j * axis.stride;
          if (row[neighbor] + 1 == row[v]) { next = neighbor; break; }
        }
      }
      if (next == v) return fail(err, errc::invalid_graph, v, "connector traceback lacks a predecessor");
      v = next;
    }
  }
};

// Minimize over the complete projected Hamming graph, using observed states
// as its alphabet. Relabeling an unobserved state to a surviving state cannot
// increase any edge cost. Small state products fit an exact subset DP in
// which each cell records a minimum connector tree through one vertex.
bool small_steiner(topology_bound_input input, const uint8_t* included, const projected_rows& basis,
                   memory_budget& memory, topology_bound_meter& work,
                   topology_connector_report& report, error& err, steiner_trace* trace = nullptr,
                   bool require_steiner = false) noexcept {
  constexpr auto vertex_limit = topology_certify_detail::steiner_vertex_limit;
  constexpr auto cell_limit = topology_certify_detail::steiner_cell_limit;
  const auto terminals = basis.distinct.size();
  if (terminals > terminal_limit || (!trace && report.components <= 1)) return true;
  steiner_axis axes[12]{};
  size_t axes_count = 0, vertices = 1;
  for (size_t site = 0; site < input.sites; ++site) {
    if (!work.take()) return false;
    if (included && !included[site]) continue;
    const auto& column = input.columns[site];
    if (!column.size) continue;
    if (!work.take(column.size)) return false;
    auto states = column.reference_mask;
    for (size_t i = 0; i < column.size; ++i) states |= column.deviations[i].mask;
    const auto count = size_t(__builtin_popcount(states));
    if (count < 2) continue;
    if (vertices > vertex_limit / count || axes_count == sizeof(axes) / sizeof(*axes)) return true;
    axes[axes_count++] = {site, vertices, count, states, column.reference_mask};
    vertices *= count;
  }
  const auto subsets = size_t{1} << terminals;
  if (vertices > cell_limit / subsets) return true;
  const auto cells = subsets * vertices;
  const bool optional = !trace && !require_steiner;
  if (optional && cells > (memory.limit() - memory.current()) / sizeof(uint32_t)) return true;

  // Every proper split of a nonempty terminal subset chooses one of three
  // roles for each terminal. Remove the empty-side cases and divide by two
  // for the value updates, which visit each unordered split once.
  uint64_t ternary = 1;
  for (size_t i = 0; i < terminals; ++i) ternary *= 3;
  const auto orientations = ternary - 2 * subsets + 1;
  const uint64_t projected_work = cells + terminals * axes_count + orientations +
      orientations / 2 * vertices + (subsets - 1) * vertices * (1 + 2 * axes_count);
  if (projected_work > work.limit - work.used) return optional || work.take(projected_work);
  buffer<uint32_t> costs{memory, true};
  if (!work.take(cells) || !costs.resize(cells, err)) return false;
  size_t terminal_vertices[terminal_limit]{};
  size_t reference_vertex = 0;
  const auto digit = [](const steiner_axis& axis, uint8_t allele) noexcept {
    return size_t(__builtin_popcount(axis.observed & (allele - 1)));
  };
  for (size_t axis = 0; axis < axes_count; ++axis)
    reference_vertex += axes[axis].stride * digit(axes[axis], axes[axis].reference);
  for (size_t i = 0; i < terminals; ++i) {
    const auto rank = size_t(basis.distinct[i]);
    size_t entry = 0, vertex = 0;
    for (size_t axis = 0; axis < axes_count; ++axis) {
      if (!work.take()) return false;
      const auto& coordinate = axes[axis];
      auto allele = coordinate.reference;
      if (entry < basis.rows[rank].count && (basis.token(rank, entry) >> 4) == coordinate.site)
        allele = uint8_t(basis.token(rank, entry++) & 15);
      vertex += coordinate.stride * digit(coordinate, allele);
    }
    terminal_vertices[i] = vertex;
  }

  constexpr uint32_t infinity = UINT32_MAX / 4;
  for (size_t subset = 1; subset < subsets; ++subset) {
    if (!work.take(vertices)) return false;
    auto* row = costs.data() + subset * vertices;
    for (size_t v = 0; v < vertices; ++v) row[v] = infinity;
    if (!(subset & (subset - 1))) {
      row[terminal_vertices[__builtin_ctzll(subset)]] = 0;
    } else {
      auto side = (subset - 1) & subset;
      while (side) {
        if (!work.take()) return false;
        const auto other = subset ^ side;
        if (side < other) {
          if (!work.take(vertices)) return false;
          const auto* left = costs.data() + side * vertices;
          const auto* right = costs.data() + other * vertices;
          for (size_t v = 0; v < vertices; ++v) {
            const auto joined = left[v] + right[v];
            if (joined < row[v]) row[v] = joined;
          }
        }
        side = (side - 1) & subset;
      }
    }
    // Close under arbitrary paths from the joining vertex. Hamming distance
    // is separable, so each axis takes a minimum within its own fibers.
    for (size_t axis = 0; axis < axes_count; ++axis) {
      if (!work.take(vertices * 2)) return false;
      const auto stride = axes[axis].stride;
      const auto fiber = stride * axes[axis].states;
      for (size_t block = 0; block < vertices; block += fiber) {
        for (size_t base = block; base < block + stride; ++base) {
          uint32_t minimum = infinity;
          for (size_t v = base; v < block + fiber; v += stride)
            if (row[v] < minimum) minimum = row[v];
          for (size_t v = base; v < block + fiber; v += stride)
            if (minimum + 1 < row[v]) row[v] = minimum + 1;
        }
      }
    }
  }
  const auto exact = costs[(subsets - 1) * vertices + reference_vertex];
  if (exact < report.lower || exact >= infinity)
    return fail(err, errc::invalid_graph, 0, "connector exact Steiner score contradicts the sealed floor");
  if (trace && trace->target == exact) {
    size_t active{}, root{};
    if (!trace->terminals(basis, active)) return false;
    // The UA is already imposed at the root vertex, so an otherwise
    // unnamed reference terminal can be dropped without changing cost.
    if (costs[active * vertices + reference_vertex] != exact)
      return fail(err, errc::invalid_graph, active, "connector traceback lost its fixed reference");
    if (!trace->descend(costs.data(), vertices, axes, axes_count, active, reference_vertex, root)) return false;
    if (trace->joins.size() != input.leaves - 1 || root != 2 * input.leaves - 2)
      return fail(err, errc::invalid_graph, root, "connector traceback is incomplete");
  }
  report.steiner_vertices = vertices;
  report.steiner_floor = exact;
  report.steiner_complete = true;
  report.lower = exact;
  return true;
}

} // namespace

bool topology_certify_detail::trace_topology_connector(topology_bound_input input, uint64_t target,
                                                        memory_budget& memory, topology_bound_meter& work,
                                                        buffer<topology_refinement_join>& joins,
                                                        bool& traced, error& err) noexcept {
  traced = false;
  joins.clear();
  projected_rows basis{memory};
  buffer<uint64_t> names{memory, true};
  topology_connector_report report{};
  steiner_trace trace{target, names, joins, work, err};
  if (!basis.read(input, nullptr, memory, work, err, &names) ||
      !small_steiner(input, nullptr, basis, memory, work, report, err, &trace) || !work.take(0)) {
    joins.clear();
    return false;
  }
  traced = report.steiner_complete && report.steiner_floor == target;
  return true;
}

bool prove_topology_connectors(topology_bound_input input, const uint8_t* included,
                               memory_budget& memory, topology_bound_meter& work,
                               buffer<uint64_t>& packing, topology_connector_report& report,
                               error& err) noexcept {
  return topology_certify_detail::evaluate_topology_connectors(input, included, memory, work,
                                                               packing, report, false, err);
}

bool topology_certify_detail::evaluate_topology_connectors(
    topology_bound_input input, const uint8_t* included, memory_budget& memory, topology_bound_meter& work,
    buffer<uint64_t>& packing, topology_connector_report& report, bool require_steiner, error& err) noexcept {
  report = {};
  packing.clear();
  projected_rows basis{memory};
  if (!basis.read(input, included, memory, work, err)) return false;
  report.genomes = basis.distinct.size();
  report.lower = report.genomes - 1;
  report.available = true;

  distance_components components{memory};
  if (!components.census(basis, memory, work, err)) return false;
  buffer<uint64_t> candidates{memory, true};
  for (const auto rank : basis.distinct) {
    if (!work.take()) return false;
    if (components.isolated(size_t(rank)) && !candidates.push(rank, err)) return false;
  }
  report.forest_edges = components.forest;
  report.components = report.genomes - report.forest_edges;
  report.isolates = candidates.size();
  report.components_complete = true;

  if (report.components > 1) {
    // The complete observed unit graph is disconnected, so even without a
    // selected isolate there must be at least one unobserved genotype.
    report.lower = report.genomes;
    // Distance at least three prevents two selected singleton components
    // from sharing their mandatory unobserved neighbor.
    if (!candidates.empty() &&
        !pack_isolates(basis, candidates, memory, work, packing, report, err)) return false;
  }
  report.packing_complete = true;
  return small_steiner(input, included, basis, memory, work, report, err, nullptr, require_steiner);
}

} // namespace matsen
