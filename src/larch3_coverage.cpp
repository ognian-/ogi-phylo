#include "larch3_coverage.hpp"
#include "larch3_joint_recover.hpp"
#include "topology_certify_attainment.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3 {
namespace {

bool equal_pin(const ogi::sha256_digest& a, const ogi::sha256_digest& b) noexcept {
  for (size_t i = 0; i < sizeof(a.bytes); ++i) if (a.bytes[i] != b.bytes[i]) return false;
  return true;
}

struct intake {
  const graph& source;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<uint64_t> names{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};

  topology_bound_input input() const noexcept { return {columns.data(), columns.size(), names.size()}; }

  bool read(coverage_result& result) noexcept {
    using namespace topology_intake;
    if (!work.take(0) || !collect_leaves(source, false, names, work, err)) return false;
    if (names.size() > coverage_limit)
      return fail(err, errc::unsupported, names.size(), "binary coverage exceeds the tiny leaf limit");
    // Disjoint child covers and equality within each slot make independently
    // selected subderivations physically composable. Check those premises on
    // the immutable graph even if the caller has previously used its chart.
    validation_metrics stats{};
    const auto valid = validate_semantics(source, {.memory=&memory}, err, &stats);
    if (!work.take(stats.nodes_checked) || !work.take(stats.edges_checked) ||
        !work.take(stats.leaf_union_visits) || !work.take(stats.leaf_multiway_node_visits) ||
        !work.take(stats.genome_branch_visits) || !work.take(stats.genome_leaf_visits) ||
        !work.take(stats.genome_shared_subtrees_skipped) || !valid || !work.take(0)) return false;
    topology_bound_report basis{};
    uint64_t count{};
    if (!check_routes(source, memory, work, nullptr, nullptr, err) ||
        !census(source, names, columns, count, memory, work, basis, err) ||
        !gather_columns(source, names, columns, count, memory, entries, work, err) ||
        !pin_topology_source(source, input(), names.data(), memory, work, result.source_sha256, err))
      return false;
    if (!basis.identity_available || basis.ambiguous_cells)
      return fail(err, errc::unsupported, 0, "coverage requires concrete pinned observations");
    result.observations_sha256 = basis.observations_sha256;
    result.reference_sha256 = basis.reference_sha256;
    result.leaves = names.size();
    result.sites = columns.size();
    return true;
  }
};

struct pattern {
  uint64_t masks{}, weight{};
  uint8_t leaf(size_t rank) const noexcept { return uint8_t((masks >> (4*(rank+1))) & 15); }
  uint8_t reference() const noexcept { return uint8_t(masks & 15); }
};
static_assert(4 * (coverage_limit + 1) <= 64);

struct region {
  size_t first{}, past{};
  uint64_t head{UINT64_MAX};
};

struct state {
  size_t subset{}, left{}, right{};
  uint64_t score{}, count{1}, roots{}, hash{};
};

// Rows of one subset have the same residual obligations. The only other
// interface is the vector of full Fitch masks and the exact physical root
// set. For either child position these determine every possible continuation.
// Keep all topology counts, but only the cheapest baseline and its traceback.
struct chart {
  intake& in;
  coverage_result& out;
  const graph& source{in.source};
  topology_bound_meter& work{in.work};
  error& err{in.err};
  buffer<pattern> patterns{in.memory, true};
  buffer<region> regions{in.memory, true};
  buffer<uint64_t> next{in.memory, true};
  buffer<state> rows{in.memory, true};
  buffer<uint8_t> data{in.memory, true}, key{in.memory, true};
  buffer<size_t> table{in.memory, true};
  size_t stride{};

  bool prepare() noexcept {
    // All-reference originals are constant. Combine only columns with the
    // same reference and all the same named states, retaining their weights.
    const auto slots = in.columns.size() * 2 + 1;
    if (!work.take(slots) || !table.resize(slots, err)) return false;
    for (const auto& c : in.columns) {
      if (!work.take()) return false;
      if (!c.size) continue;
      if (!work.take(c.size) || !work.take(in.names.size())) return false;
      uint64_t packed = c.reference_mask;
      size_t d{};
      for (size_t i = 0; i < in.names.size(); ++i) {
        const auto mask = d < c.size && c.deviations[d].leaf == i ? c.deviations[d++].mask : c.reference_mask;
        packed |= uint64_t(mask) << (4 * (i+1));
      }
      size_t at = size_t((packed * 0x9e3779b97f4a7c15ULL) % slots);
      while (table[at] && patterns[table[at]-1].masks != packed) {
        if (!work.take()) return false;
        if (++at == slots) at = 0;
      }
      if (!table[at]) {
        if ((patterns.size() == patterns.capacity() && !work.take(patterns.size())) ||
            !patterns.push({packed, 0}, err)) return false;
        table[at] = patterns.size();
      }
      ++patterns[table[at]-1].weight;
    }
    const size_t subsets = size_t{1} << in.names.size();
    const auto nodes = size_t(source.nodes.size());
    const auto bytes = nodes / 8 + (nodes % 8 != 0);
    if (patterns.size() > SIZE_MAX - bytes)
      return fail(err, errc::overflow, nodes, "coverage key size overflows");
    stride = patterns.size() + bytes;
    buffer<size_t> covers{in.memory, true};
    if (!work.take(subsets) || !regions.resize(subsets, err) ||
        !work.take(stride) || !key.resize(stride, err) ||
        !work.take(nodes) || !covers.resize(nodes, err) ||
        !work.take(nodes) || !next.resize(nodes, err)) return false;
    for (size_t i = 0; i < in.names.size(); ++i) covers[in.names[i]] = size_t{1} << i;
    for (size_t i = nodes; i; --i) {
      const auto id = source.topological[i-1];
      const auto& node = source.nodes[id];
      if (!work.take() || !work.take(node.outgoing_count)) return false;
      for (size_t j = 0; j < node.outgoing_count; ++j)
        covers[id] |= covers[source.edges[source.outgoing[node.outgoing_begin+j]].child];
    }
    // Per-cover role lists in reverse topological order also compute the
    // closure through any number of genuine internal unary productions.
    for (const auto id : source.topological) {
      if (!work.take()) return false;
      if (id == source.root) continue;
      auto& head = regions[covers[id]].head;
      next[id] = head;
      head = id;
    }
    return true;
  }

  bool contains(const uint8_t* profile, uint64_t node) const noexcept {
    return (profile[patterns.size()+node/8] >> (node%8)) & 1;
  }

  bool recognize(state& row, const uint8_t* left, const uint8_t* right) noexcept {
    if (!work.take(stride - patterns.size())) return false;
    for (size_t i = patterns.size(); i < stride; ++i) key[i] = 0;
    for (auto id = regions[row.subset].head; id != UINT64_MAX; id = next[id]) {
      if (!work.take()) return false;
      const auto& node = source.nodes[id];
      bool matched = node.kind == node_kind::leaf;
      if (!matched) {
        const auto begin = node.outgoing_begin, count = node.outgoing_count;
        const auto last = source.edges[source.outgoing[begin+count-1]].clade;
        // A stored polytomy does not generate any of its refinements.
        if (last > 1 || (last == 1 && !left)) continue;
        if (!work.take(count)) return false;
        unsigned l{}, r{};
        for (size_t j = 0; j < count; ++j) {
          const auto& e = source.edges[source.outgoing[begin+j]];
          if (!last) matched |= contains(key.data(), e.child);
          else {
            if (contains(left, e.child)) l |= 1u << e.clade;
            if (contains(right, e.child)) r |= 1u << e.clade;
          }
        }
        // Both children have to fit under this one physical parent, in
        // different slots. Children of two equal-cover roles cannot mix.
        if (last) matched = ((l & 1) && (r & 2)) || ((r & 1) && (l & 2));
      }
      if (matched) {
        key[patterns.size()+id/8] |= uint8_t(1u << (id%8));
        ++row.roots;
      }
    }
    return true;
  }

  bool reset_index(size_t subset, size_t size) noexcept {
    table.clear();
    if (!work.take(size) || !table.resize(size, err)) return false;
    for (size_t i = regions[subset].first; i < rows.size(); ++i) {
      if (!work.take()) return false;
      auto k = size_t(rows[i].hash) % size;
      while (table[k]) {
        if (!work.take()) return false;
        if (++k == size) k = 0;
      }
      table[k] = i+1;
    }
    return true;
  }

  bool insert(state row) noexcept {
    const auto count = rows.size() - regions[row.subset].first;
    if (count >= table.size()/2) {
      if (table.size() > SIZE_MAX/2) return fail(err, errc::overflow, count, "coverage table overflows");
      if (!reset_index(row.subset, 2 * table.size())) return false;
    }
    if (!work.take(stride)) return false;
    row.hash = 14695981039346656037ULL;
    for (auto byte : key) row.hash = (row.hash ^ byte) * 1099511628211ULL;
    auto slot = size_t(row.hash) % table.size();
    while (table[slot]) {
      if (!work.take()) return false;
      const size_t i = table[slot]-1;
      auto& current = rows[i];
      if (current.hash == row.hash) {
        if (!work.take(stride)) return false;
        size_t k{};
        while (k < stride && data[i*stride+k] == key[k]) ++k;
        if (k == stride) {
          if (!checked_add(current.count, row.count, row.count))
            return fail(err, errc::overflow, i, "binary coverage multiplicity overflows");
          if (row.score < current.score) current = row;
          else current.count = row.count;
          return true;
        }
      }
      if (++slot == table.size()) slot = 0;
    }
    if (!work.take(stride) || (rows.size() == rows.capacity() && !work.take(rows.size())) ||
        !rows.push(row, err)) return false;
    for (auto byte : key)
      if ((data.size() == data.capacity() && !work.take(data.size())) || !data.push(byte, err)) return false;
    table[slot] = rows.size();
    return true;
  }

  bool fill(size_t subset) noexcept {
    auto& region = regions[subset];
    region.first = rows.size();
    if (!reset_index(subset, 16)) return false;
    if (!(subset & (subset-1))) {
      const auto leaf = size_t(__builtin_ctzll(subset));
      state row{subset};
      if (!work.take(patterns.size())) return false;
      for (size_t i = 0; i < patterns.size(); ++i) key[i] = patterns[i].leaf(leaf);
      if (!recognize(row, nullptr, nullptr) || !insert(row)) return false;
    }
    // Each unordered split occurs once. Every nonempty proper submask has
    // already been completed, so no child's saved traceback can change.
    for (size_t a = (subset-1)&subset; a; a = (a-1)&subset) {
      if (!work.take()) return false;
      const auto b = subset ^ a;
      if (a > b) continue;
      for (size_t l = regions[a].first; l < regions[a].past; ++l) {
        for (size_t r = regions[b].first; r < regions[b].past; ++r) {
          if (!work.take() || !work.take(patterns.size())) return false;
          ++out.transitions;
          state row{subset, l, r};
          if (!checked_mul(rows[l].count, rows[r].count, row.count))
            return fail(err, errc::overflow, subset, "coverage join multiplicity overflows");
          // Scores are at most leaves * original sites (12 * INT32_MAX).
          row.score = rows[l].score + rows[r].score;
          const auto* left = data.data() + l*stride;
          const auto* right = data.data() + r*stride;
          for (size_t k = 0; k < patterns.size(); ++k) {
            const auto common = uint8_t(left[k] & right[k]);
            key[k] = common ? common : uint8_t(left[k] | right[k]);
            if (!common) row.score += patterns[k].weight;
          }
          if (!recognize(row, left, right) || !insert(row)) return false;
        }
      }
    }
    region.past = rows.size();
    return true;
  }

  bool trace(size_t row, coverage_join* joins, size_t& used, uint64_t& id) noexcept {
    if (!work.take()) return false;
    const auto& s = rows[row];
    if (!(s.subset & (s.subset-1))) {
      id = uint64_t(__builtin_ctzll(s.subset));
      return true;
    }
    uint64_t l{}, r{};
    if (!trace(s.left, joins, used, l) || !trace(s.right, joins, used, r)) return false;
    id = in.names.size() + used;
    joins[used++] = {l, r, s.subset, s.roots};
    return true;
  }

  bool run() noexcept {
    if (!prepare()) return false;
    for (size_t s = 1; s < regions.size(); ++s) if (!fill(s)) return false;
    out.states = rows.size();
    const auto& top = regions[regions.size()-1];
    const auto& ua = source.nodes[source.root];
    size_t best{}, missing{};
    for (size_t i = top.first; i < top.past; ++i) {
      if (!work.take() || !work.take(patterns.size()) || !work.take(ua.outgoing_count)) return false;
      const auto* data_i = data.data()+i*stride;
      bool inside{};
      for (size_t j = 0; j < ua.outgoing_count; ++j)
        inside |= contains(data_i, source.edges[source.outgoing[ua.outgoing_begin+j]].child);
      uint64_t edge{};
      for (size_t k = 0; k < patterns.size(); ++k)
        if (!(data_i[k] & patterns[k].reference())) edge += patterns[k].weight;
      const auto total = rows[i].score + edge;
      auto& count = inside ? out.inside_count : out.outside_count;
      if (!checked_add(count, rows[i].count, count))
        return fail(err, errc::overflow, i, "coverage language size overflows");
      if (inside && total < out.inside_minimum) out.inside_minimum = total;
      if (!inside && total < out.outside_minimum) {
        out.outside_minimum = total;
        out.outside_ua = edge;
        missing = i;
      }
      if (total < out.minimum) {
        out.minimum = total;
        out.actual_ua = edge;
        best = i;
      }
    }
    uint64_t expected{1}, observed{};
    for (size_t n = 2; n <= in.names.size(); ++n) expected *= 2*n-3;
    if (!checked_add(out.inside_count, out.outside_count, observed) || observed != expected)
      return fail(err, errc::invalid_graph, observed, "coverage misses a binary topology");
    size_t used{};
    uint64_t root{};
    if (!trace(best, out.joins, used, root)) return false;
    used = 0;
    if (out.outside_count && !trace(missing, out.outside_joins, used, root)) return false;
    return work.take(0);
  }
};

} // namespace

bool prove_coverage(const graph& source, memory_budget& memory, topology_bound_meter& work,
                    coverage_result& result, error& err) noexcept {
  result = {};
  err = {};
  intake in{source, memory, work, err};
  coverage_result checked{};
  if (!in.read(checked)) return false;
  chart computation{in, checked};
  if (!computation.run()) return false;
  checked.complete = true;
  result = checked;
  return true;
}

bool save_coverage(const graph& source, const coverage_result& result, const char* path,
                   memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  err = {};
  if (!path || !*path || !result.complete || !result.leaves || result.leaves > coverage_limit ||
      result.minimum == UINT64_MAX || result.actual_ua > result.sites)
    return fail(err, errc::malformed, 0, "coverage export requires a complete trace and an output path");
  intake in{source, memory, work, err};
  coverage_result basis{};
  if (!in.read(basis)) return false;
  if (result.leaves != basis.leaves || result.sites != basis.sites ||
      !equal_pin(basis.source_sha256, result.source_sha256) ||
      !equal_pin(basis.observations_sha256, result.observations_sha256) ||
      !equal_pin(basis.reference_sha256, result.reference_sha256))
    return fail(err, errc::invalid_graph, 0, "coverage trace belongs to another Source or observation basis");
  buffer<joint_recovery_join> joins{memory, true};
  uint64_t masks[2*coverage_limit]{};
  for (size_t i = 0; i < result.leaves; ++i) masks[i] = uint64_t{1} << i;
  for (size_t j = 0; j+1 < result.leaves; ++j) {
    const auto& step = result.joins[j];
    const size_t id = result.leaves+j;
    if (step.left >= id || step.right >= id || (masks[step.left] & masks[step.right]) ||
        step.subset != (masks[step.left] | masks[step.right]))
      return fail(err, errc::invalid_graph, j, "invalid named subset in coverage trace");
    masks[id] = step.subset;
    if (!work.take() || !joins.push({size_t(step.left), size_t(step.right)}, err)) return false;
  }
  return save_joint_traceback(source, in.names, in.input(), joins, result.minimum, result.actual_ua,
                              path, memory, work, err);
}

} // namespace matsen::larch3
