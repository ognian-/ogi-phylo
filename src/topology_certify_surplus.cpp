#include "topology_certify_surplus.hpp"

namespace matsen::topology_certify_detail {
namespace {

constexpr size_t no_index = __SIZE_MAX__;

struct bounds { uint64_t low{}, high{}; };

uint64_t remainder(uint64_t amount, uint64_t paid) noexcept {
  return paid < amount ? amount - paid : 0;
}

void raise(uint64_t& value, uint64_t other, bool& changed) noexcept {
  if (value >= other) return;
  value = other;
  changed = true;
}

bool valid(const topology_surplus_input& model, const uint64_t* values,
           topology_bound_meter& work, error& err) noexcept {
  for (size_t i = 0; i < model.rank_count; ++i) {
    if (!work.take()) return false;
    const auto& row = model.ranks[i];
    if (remainder(row.rank, values[row.left]) > values[row.right])
      return fail(err, errc::invalid_graph, i, "surplus allocation misses a rank");
  }
  for (size_t i = 0; i < model.clause_count; ++i) {
    if (!work.take()) return false;
    const auto& row = model.clauses[i];
    if (values[row.left] < row.left_threshold &&
        (!row.right_threshold || values[row.right] < row.right_threshold))
      return fail(err, errc::invalid_graph, i, "surplus allocation misses a threshold");
  }
  return true;
}

bool propagate(const topology_surplus_input& model, bounds* domain, bool& feasible,
               topology_bound_meter& work) noexcept {
  bool changed;
  do {
    changed = false;
    for (size_t i = 0; i < model.rank_count; ++i) {
      if (!work.take()) return false;
      const auto& row = model.ranks[i];
      auto& left = domain[row.left];
      auto& right = domain[row.right];
      raise(left.low, remainder(row.rank, right.high), changed);
      raise(right.low, remainder(row.rank, left.high), changed);
    }
    for (size_t i = 0; i < model.clause_count; ++i) {
      if (!work.take()) return false;
      const auto& row = model.clauses[i];
      auto& left = domain[row.left];
      if (!row.right_threshold) {
        raise(left.low, row.left_threshold, changed);
        continue;
      }
      auto& right = domain[row.right];
      if (left.high < row.left_threshold) raise(right.low, row.right_threshold, changed);
      if (right.high < row.right_threshold) raise(left.low, row.left_threshold, changed);
    }
    for (size_t i = 0; i < model.blocks; ++i) {
      if (!work.take()) return false;
      if (domain[i].low > domain[i].high) {
        feasible = false;
        return true;
      }
    }
  } while (changed);
  feasible = true;
  return true;
}

struct arc { size_t to{}, next{}; uint64_t room{}, capacity{}; };

// Each augmenting path carries one unit because the source arcs have unit
// capacity. The traversal stack is an explicitly budgeted scratch array.
class threshold_flow {
  buffer<arc> arcs_;
  buffer<size_t> heads_, levels_, queue_, cursors_, path_;
  topology_bound_meter& work_;
  error& err_;

  bool visit(size_t source) noexcept {
    if (!work_.take(heads_.size())) return false;
    for (auto& level : levels_) level = no_index;
    size_t tail = 0;
    queue_[tail++] = source;
    levels_[source] = 0;
    for (size_t i = 0; i < tail; ++i) {
      const auto u = queue_[i];
      for (auto e = heads_[u]; e != no_index; e = arcs_[e].next) {
        if (!work_.take()) return false;
        const auto& arc = arcs_[e];
        if (arc.room && levels_[arc.to] == no_index) {
          levels_[arc.to] = levels_[u] + 1;
          queue_[tail++] = arc.to;
        }
      }
    }
    return true;
  }

  bool block(size_t source, size_t sink, uint64_t& total) noexcept {
    if (!work_.take(heads_.size())) return false;
    for (size_t i = 0; i < heads_.size(); ++i) cursors_[i] = heads_[i];
    size_t depth = 0, at = source;
    while (true) {
      if (!work_.take()) return false;
      if (at == sink) {
        if (!work_.take(depth)) return false;
        for (size_t i = 0; i < depth; ++i) {
          const auto e = path_[i];
          --arcs_[e].room;
          ++arcs_[e ^ 1].room;
        }
        ++total;
        depth = 0;
        at = source;
        continue;
      }
      auto& next = cursors_[at];
      while (next != no_index) {
        if (!work_.take()) return false;
        const auto& edge = arcs_[next];
        if (edge.room && levels_[edge.to] == levels_[at] + 1) break;
        next = edge.next;
      }
      if (next != no_index) {
        path_[depth++] = next;
        at = arcs_[next].to;
        continue;
      }
      if (!depth) return true;
      levels_[at] = no_index;
      const auto back = path_[--depth];
      at = arcs_[back ^ 1].to;
      cursors_[at] = arcs_[back].next;
    }
  }

  bool verify(size_t source, size_t sink, uint64_t value,
              memory_budget& memory) noexcept {
    struct balance { uint64_t in{}, out{}; };
    buffer<balance> paid{memory, true};
    if (!work_.take(heads_.size()) || !paid.resize(heads_.size(), err_)) return false;
    uint64_t cut{};
    for (size_t i = 0; i < arcs_.size(); i += 2) {
      if (!work_.take()) return false;
      const auto& arc = arcs_[i];
      const auto& back = arcs_[i ^ 1];
      const auto u = back.to, v = arc.to;
      if (back.room > arc.capacity || arc.room != arc.capacity - back.room ||
          !checked_add(paid[u].out, back.room, paid[u].out) ||
          !checked_add(paid[v].in, back.room, paid[v].in))
        return fail(err_, errc::invalid_graph, i, "invalid surplus flow balance");
      if (side(u) && !side(v) && !checked_add(cut, arc.capacity, cut))
        return fail(err_, errc::overflow, i, "surplus cut capacity overflows");
    }
    if (!work_.take(heads_.size())) return false;
    for (size_t i = 0; i < heads_.size(); ++i) {
      const auto& ledger = paid[i];
      if (i == source) {
        if (ledger.out < ledger.in || ledger.out - ledger.in != value)
          return fail(err_, errc::invalid_graph, i, "invalid surplus flow source");
      } else if (i == sink) {
        if (ledger.in < ledger.out || ledger.in - ledger.out != value)
          return fail(err_, errc::invalid_graph, i, "invalid surplus flow sink");
      } else if (ledger.in != ledger.out) {
        return fail(err_, errc::invalid_graph, i, "surplus flow lacks conservation");
      }
    }
    return cut == value || fail(err_, errc::invalid_graph, cut, "surplus flow and cut disagree");
  }

 public:
  threshold_flow(memory_budget& m, topology_bound_meter& w, error& e) noexcept
    : arcs_{m, true}, heads_{m, true}, levels_{m, true}, queue_{m, true},
      cursors_{m, true}, path_{m, true}, work_{w}, err_{e} {}

  bool prepare(size_t nodes, uint64_t forward) noexcept {
    uint64_t extent{};
    if (!checked_mul(forward, 2, extent) || extent > __SIZE_MAX__)
      return fail(err_, errc::resource_limit, forward, "surplus network extent is too large");
    if (!work_.take(nodes) || !arcs_.reserve(size_t(extent), err_) ||
        !heads_.resize(nodes, err_) || !levels_.resize(nodes, err_) ||
        !queue_.resize(nodes, err_) || !cursors_.resize(nodes, err_) || !path_.resize(nodes, err_))
      return false;
    for (auto& head : heads_) head = no_index;
    return true;
  }

  bool add(size_t a, size_t b, uint64_t capacity) noexcept {
    if (!work_.take()) return false;
    const auto index = arcs_.size();
    if (!arcs_.push({b, heads_[a], capacity, capacity}, err_) ||
        !arcs_.push({a, heads_[b], 0, 0}, err_))
      return false;
    heads_[a] = index;
    heads_[b] = index + 1;
    return true;
  }

  bool solve(size_t source, size_t sink, uint64_t& value, memory_budget& memory) noexcept {
    value = 0;
    while (true) {
      if (!visit(source)) return false;
      if (!side(sink)) return verify(source, sink, value, memory);
      if (!block(source, sink, value)) return false;
    }
  }

  bool side(size_t node) const noexcept { return levels_[node] != no_index; }
  size_t forward_count() const noexcept { return arcs_.size() / 2; }

  bool union_closure(const size_t* sources, size_t count) noexcept {
    if (!work_.take(heads_.size())) return false;
    for (auto& level : levels_) level = no_index;
    size_t tail = 0;
    for (size_t i = 0; i < count; ++i) {
      const auto s = sources[i];
      if (side(s)) continue;
      levels_[s] = 0;
      queue_[tail++] = s;
    }
    for (size_t head = 0; head < tail; ++head) {
      for (auto e = heads_[queue_[head]]; e != no_index; e = arcs_[e].next) {
        if (!work_.take()) return false;
        const auto& edge = arcs_[e];
        if (edge.room && !side(edge.to)) {
          levels_[edge.to] = 0;
          queue_[tail++] = edge.to;
        }
      }
    }
    return true;
  }
};

struct layered_bounds {
  buffer<uint64_t> heights;
  buffer<size_t> offsets;
  size_t count{};
  explicit layered_bounds(memory_budget& m) noexcept : heights{m, true}, offsets{m, true} {}

  size_t source() const noexcept { return 2 * count; }
  size_t sink() const noexcept { return source() + 1; }
  unsigned twice(const threshold_flow& graph, size_t i) const noexcept {
    return unsigned(graph.side(i)) + unsigned(!graph.side(i + count));
  }
};

template<class Rank, class Clause>
bool residual_rows(const topology_surplus_input& model, const bounds* domain,
                   topology_bound_meter& work, Rank rank, Clause clause) noexcept {
  for (size_t i = 0; i < model.rank_count; ++i) {
    if (!work.take()) return false;
    const auto& row = model.ranks[i];
    const auto needed = remainder(remainder(row.rank, domain[row.left].low), domain[row.right].low);
    if (needed && !rank(row.left, row.right, needed)) return false;
  }
  for (size_t i = 0; i < model.clause_count; ++i) {
    if (!work.take()) return false;
    const auto& row = model.clauses[i];
    const auto left = remainder(row.left_threshold, domain[row.left].low);
    if (!left || !row.right_threshold) continue;
    const auto right = remainder(row.right_threshold, domain[row.right].low);
    if (right && !clause(row.left, left, row.right, right)) return false;
  }
  return true;
}

bool relax(const topology_surplus_input& model, const bounds* domain, layered_bounds& levels,
           threshold_flow& graph, uint64_t& value, memory_budget& memory,
           topology_bound_meter& work, error& err) noexcept {
  if (!work.take(model.blocks) || !levels.heights.resize(model.blocks, err) ||
      !levels.offsets.resize(model.blocks + 1, err))
    return false;
  uint64_t pairs{};
  const auto layer = [&](size_t i, uint64_t height) noexcept {
    if (height > domain[i].high - domain[i].low)
      return fail(err, errc::invalid_graph, i, "unpropagated surplus threshold");
    if (height > levels.heights[i]) levels.heights[i] = height;
    return true;
  };
  const auto size = [&](size_t i, uint64_t a, size_t j, uint64_t b, uint64_t rows) noexcept {
    if (!checked_add(pairs, rows, pairs))
      return fail(err, errc::resource_limit, pairs, "surplus threshold rows exceed capacity");
    return layer(i, a) && layer(j, b);
  };
  if (!residual_rows(model, domain, work,
      [&](size_t i, size_t j, uint64_t r) noexcept { return size(i, r, j, r, r); },
      [&](size_t i, uint64_t a, size_t j, uint64_t b) noexcept { return size(i, a, j, b, 1); }))
    return false;
  uint64_t count{}, prefix{};
  for (size_t i = 0; i < model.blocks; ++i) {
    if (!work.take()) return false;
    levels.offsets[i] = size_t(count);
    const auto h = levels.heights[i];
    if (!checked_add(count, h, count) || count > (__SIZE_MAX__ - 2) / 2)
      return fail(err, errc::resource_limit, count, "surplus threshold heights exceed capacity");
    if (h) prefix += h - 1;
  }
  levels.offsets[model.blocks] = levels.count = size_t(count);
  uint64_t forward{};
  if (!checked_add(pairs, prefix, forward) || !checked_add(forward, count, forward) ||
      !checked_mul(forward, 2, forward))
    return fail(err, errc::resource_limit, pairs, "surplus threshold graph exceeds capacity");
  if (!work.take(forward) || !graph.prepare(levels.sink() + 1, forward)) return false;
  const uint64_t infinity = 2 * count + 1;
  for (size_t i = 0; i < levels.count; ++i)
    if (!graph.add(i, levels.sink(), 1) || !graph.add(levels.source(), i + levels.count, 1)) return false;
  for (size_t i = 0; i < model.blocks; ++i) {
    if (!work.take()) return false;
    for (size_t k = levels.offsets[i] + 1; k < levels.offsets[i + 1]; ++k)
      if (!graph.add(k, k - 1, infinity) ||
          !graph.add(k - 1 + levels.count, k + levels.count, infinity))
        return false;
  }
  const auto linked = [&](size_t i, uint64_t a, size_t j, uint64_t b) noexcept {
    const auto left = levels.offsets[i] + size_t(a - 1), right = levels.offsets[j] + size_t(b - 1);
    return graph.add(left + levels.count, right, infinity) &&
           graph.add(right + levels.count, left, infinity);
  };
  if (!residual_rows(model, domain, work,
      [&](size_t i, size_t j, uint64_t r) noexcept {
        for (uint64_t k = 1; k <= r; ++k)
          if (!linked(i, k, j, r + 1 - k)) return false;
        return true;
      }, linked) || !graph.solve(levels.source(), levels.sink(), value, memory))
    return false;
  if (!work.take(levels.count)) return false;
  uint64_t cut_score{};
  for (size_t i = 0; i < levels.count; ++i) cut_score += levels.twice(graph, i);
  return cut_score == value || fail(err, errc::invalid_graph, cut_score, "surplus layers disagree with checked cut");
}

bool intrinsic_rows(const topology_surplus_input& model, bounds* domain, uint64_t& total,
                    topology_bound_meter& work, error& err) noexcept {
  for (size_t i = 0; i < model.blocks; ++i) {
    if (!work.take() || !checked_add(total, model.floors[i], total))
      return work.stop != topology_bound_stop::none ? false
        : fail(err, errc::overflow, i, "surplus intrinsic score overflows");
  }
  for (size_t i = 0; i < model.rank_count; ++i) {
    if (!work.take()) return false;
    const auto& row = model.ranks[i];
    if (row.left >= row.right || row.right >= model.blocks || !row.rank)
      return fail(err, errc::malformed, i, "invalid surplus rank row");
    if (row.rank > domain[row.left].high) domain[row.left].high = row.rank;
    if (row.rank > domain[row.right].high) domain[row.right].high = row.rank;
  }
  for (size_t i = 0; i < model.clause_count; ++i) {
    if (!work.take()) return false;
    const auto& row = model.clauses[i];
    if (row.left >= model.blocks || !row.left_threshold ||
        (row.right_threshold && (row.right >= model.blocks || row.left == row.right)))
      return fail(err, errc::malformed, i, "invalid surplus threshold row");
    if (row.left_threshold > domain[row.left].high) domain[row.left].high = row.left_threshold;
    if (row.right_threshold && row.right_threshold > domain[row.right].high)
      domain[row.right].high = row.right_threshold;
  }
  return true;
}

bool pack_residual(const topology_surplus_input& model, const bounds* domain,
                   uint64_t* occupied, uint64_t& lower,
                   topology_bound_meter& work, error& err) noexcept {
  if (!work.take(model.blocks)) return false;
  for (size_t i = 0; i < model.blocks; ++i) occupied[i] = 0;
  const auto pay = [&](size_t i, size_t j, uint64_t debit) noexcept {
    if (!debit || occupied[i] || occupied[j]) return true;
    if (!checked_add(lower, debit, lower))
      return fail(err, errc::overflow, i, "disjoint surplus debit overflows");
    occupied[i] = occupied[j] = 1;
    return true;
  };
  return residual_rows(model, domain, work, pay,
    [&](size_t i, uint64_t a, size_t j, uint64_t b) noexcept {
      return pay(i, j, a < b ? a : b);
    });
}

// A residual closure gives a minimum cut respecting one block's value.
// For an LP-tight integer optimum, its integral layers can be exchanged
// into the current optimum. Check every resulting integer allocation.
bool check_bindings(const topology_surplus_input& model, const bounds* domain,
                    const layered_bounds& levels, threshold_flow& graph,
                    topology_surplus_result& out, memory_budget& memory,
                    topology_bound_meter& work, error& err) noexcept {
  const auto& optimum = out.allocation;
  buffer<uint64_t> exchange{memory, true}, values{memory};
  buffer<topology_surplus_range> ranges{memory};
  if (!work.take(model.blocks) || !exchange.resize(model.blocks, err) || !ranges.resize(model.blocks, err))
    return false;
  for (size_t i = 0; i < model.blocks; ++i) {
    const auto first = levels.offsets[i], width = levels.heights[i];
    if (optimum[i] < domain[i].low || optimum[i] - domain[i].low > width)
      return fail(err, errc::invalid_graph, i, "model optimum pays an unused surplus layer");
    auto& range = ranges[i];
    range.offset = values.size();
    for (uint64_t k = 0; k <= width; ++k) {
      if (!work.take()) return false;
      size_t on[3]{levels.source()}, off[3]{levels.sink()};
      size_t slots = 1;
      if (k) {
        on[slots] = first + size_t(k - 1);
        off[slots++] = first + size_t(k - 1) + levels.count;
      }
      if (k < width) {
        on[slots] = first + size_t(k) + levels.count;
        off[slots++] = first + size_t(k);
      }
      if (!graph.union_closure(on, slots)) return false;
      bool blocked = false;
      for (size_t s = 0; s < slots; ++s) blocked |= graph.side(off[s]);
      if (blocked) continue;
      if (!work.take(model.blocks) || !work.take(levels.count)) return false;
      auto total = out.report.intrinsic;
      for (size_t block = 0; block < model.blocks; ++block) {
        auto value = domain[block].low;
        bool prefix = true;
        for (size_t u = levels.offsets[block]; u < levels.offsets[block + 1]; ++u) {
          const auto layer = levels.twice(graph, u);
          const bool chosen = layer == 2 || (layer == 1 && u - levels.offsets[block] < optimum[block] - domain[block].low);
          if (chosen && !prefix)
            return fail(err, errc::invalid_graph, block, "surplus exchange violates prefix");
          prefix = chosen;
          value += chosen;
        }
        exchange[block] = value;
        if (!checked_add(total, value, total))
          return fail(err, errc::overflow, block, "surplus exchange score overflows");
      }
      if (exchange[i] != domain[i].low + k || total != out.report.allocation_score)
        return fail(err, errc::invalid_graph, i, "surplus exchange changes optimum");
      if (!valid(model, exchange.data(), work, err) ||
          (values.size() == values.capacity() && !work.take(values.size())) ||
          !values.push(exchange[i], err)) return false;
      if (!range.count++) range.minimum = exchange[i];
      range.maximum = exchange[i];
    }
    if (!range.count)
      return fail(err, errc::invalid_graph, i, "surplus binding lost the checked optimum");
  }
  out.ranges = static_cast<buffer<topology_surplus_range>&&>(ranges);
  out.binding_values = static_cast<buffer<uint64_t>&&>(values);
  out.report.bindings_complete = true;
  return true;
}

} // namespace

bool solve_topology_surplus(topology_surplus_input model, topology_surplus_limits limits,
                            memory_budget& memory, topology_bound_meter& work,
                            topology_surplus_result& out, error& err) noexcept {
  out.report = {};
  out.allocation.clear();
  out.ranges.clear();
  out.binding_values.clear();
  auto& report = out.report;
  if ((model.blocks && !model.floors) || (model.rank_count && !model.ranks) ||
      (model.clause_count && !model.clauses) || model.blocks == __SIZE_MAX__)
    return fail(err, errc::malformed, 0, "missing surplus model data");
  buffer<bounds> domain{memory, true}, pending{memory, true}, root{memory, true};
  buffer<uint64_t> values{memory, true};
  if (!work.take(model.blocks) || !domain.resize(model.blocks, err) ||
      !intrinsic_rows(model, domain.data(), report.intrinsic, work, err))
    return false;
  report.lower = report.intrinsic;
  report.available = true;
  if (!model.blocks) {
    report.allocation_available = report.relaxation_available = report.exact = true;
    report.bindings_complete = limits.bindings;
    return true;
  }
  if (!work.take(model.blocks) || !values.resize(model.blocks, err)) return false;
  const auto retain = [&](const uint64_t* candidate) noexcept {
    auto score = report.intrinsic;
    if (!work.take(model.blocks)) return false;
    for (size_t i = 0; i < model.blocks; ++i)
      if (!checked_add(score, candidate[i], score)) return true;
    if (report.allocation_available && score >= report.allocation_score) return true;
    if (!valid(model, candidate, work, err) || !work.take(model.blocks) ||
        !out.allocation.resize(model.blocks, err))
      return false;
    for (size_t i = 0; i < model.blocks; ++i) out.allocation[i] = candidate[i];
    report.allocation_score = score;
    report.allocation_available = true;
    return true;
  };
  if (model.allocation_hint) {
    if (!work.take(model.blocks)) return false;
    for (size_t i = 0; i < model.blocks; ++i) values[i] = model.allocation_hint[i];
    if (!valid(model, values.data(), work, err) || !retain(values.data())) return false;
  }
  if (limits.bindings) {
    if (!work.take(model.blocks) || !root.resize(model.blocks, err)) return false;
    for (size_t i = 0; i < model.blocks; ++i) root[i] = domain[i];
  }
  const auto push = [&](size_t index, uint64_t ceiling) noexcept {
    const auto begin = pending.size();
    uint64_t end{};
    if (!checked_add(begin, model.blocks, end) || end > __SIZE_MAX__)
      return fail(err, errc::resource_limit, begin, "surplus branches exceed capacity");
    if (!work.take(model.blocks) || (end > pending.capacity() && !work.take(begin)) ||
        !pending.resize(size_t(end), err)) return false;
    for (size_t i = 0; i < model.blocks; ++i) pending[begin + i] = domain[i];
    pending[begin + index].high = ceiling;
    return true;
  };
  bool finished = false;
  while (true) {
    if (report.nodes == limits.nodes) {
      report.node_cap = true;
      break;
    }
    if (!work.take()) return false;
    const bool at_root = report.nodes++ == 0;
    bool feasible{};
    if (!propagate(model, domain.data(), feasible, work)) return false;
    if (feasible) {
      uint64_t spent{};
      if (!work.take(model.blocks)) return false;
      for (size_t i = 0; i < model.blocks; ++i)
        if (!checked_add(spent, domain[i].low, spent))
          return fail(err, errc::overflow, i, "surplus node floors overflow");
      uint64_t lower{};
      if (!checked_add(report.intrinsic, spent, lower))
        return fail(err, errc::overflow, spent, "surplus lower exceeds the score type");
      if (at_root) {
        report.lower = lower;
        if (!pack_residual(model, domain.data(), values.data(), report.lower, work, err)) return false;
        if (report.allocation_available && report.allocation_score < report.lower)
          return fail(err, errc::invalid_graph, report.lower, "surplus packing exceeds a model allocation");
      }
      if (!report.allocation_available || lower < report.allocation_score || at_root) {
        layered_bounds layers{memory};
        threshold_flow graph{memory, work, err};
        uint64_t cut{};
        if (!relax(model, domain.data(), layers, graph, cut, memory, work, err)) return false;
        ++report.flow_calls;
        report.flow_arcs += graph.forward_count();
        if (!checked_add(lower, cut / 2 + (cut % 2), lower))
          return fail(err, errc::overflow, cut, "surplus rounded floor overflows");
        if (at_root) {
          uint64_t twice{};
          if (!checked_mul(spent, 2, twice) || !checked_add(twice, cut, report.root_relaxation_twice))
            return fail(err, errc::overflow, spent, "surplus twice-relaxation overflows");
          report.relaxation_available = true;
          if (report.lower < lower) report.lower = lower;
          if (report.allocation_available && report.allocation_score < lower)
            return fail(err, errc::invalid_graph, lower, "surplus cut exceeds a model allocation");
        }
        if (!report.allocation_available || lower < report.allocation_score) {
          if (!work.take(model.blocks) || !work.take(layers.count)) return false;
          size_t branch = no_index;
          uint64_t branch_value{}, widest{};
          for (size_t i = 0; i < model.blocks; ++i) {
            uint64_t fixed{}, fractional{};
            unsigned previous = 2;
            for (auto k = layers.offsets[i]; k < layers.offsets[i + 1]; ++k) {
              const auto price = layers.twice(graph, k);
              if (price > previous)
                return fail(err, errc::invalid_graph, i, "surplus cut violates prefix ordering");
              previous = price;
              fixed += price == 2;
              fractional += price == 1;
            }
            // Half-integral persistency preserves a minimum integer
            // completion after fixing the integral coordinates of the cut.
            // Exchange those coordinates into any incumbent. The prefix
            // and OR constraints survive, and a cost increase would imply
            // a cheaper feasible half-integral solution by exchange.
            domain[i].low += fixed;
            domain[i].high = domain[i].low + fractional;
            values[i] = domain[i].high;
            if (fractional > widest) {
              widest = fractional;
              branch = i;
              branch_value = domain[i].low + 1 + (fractional - 1) / 2;
            }
          }
          if (!retain(values.data())) return false;
          if (branch != no_index && (!report.allocation_available || lower < report.allocation_score)) {
            if (!push(branch, branch_value - 1)) return false;
            domain[branch].low = branch_value;
            continue;
          }
        }
        if (report.allocation_available && report.lower == report.allocation_score) {
          finished = true;
          break;
        }
      }
    }
    if (pending.empty()) {
      finished = true;
      break;
    }
    if (!work.take(model.blocks)) return false;
    const auto offset = pending.size() - model.blocks;
    for (size_t i = 0; i < model.blocks; ++i) domain[i] = pending[offset + i];
    if (!pending.resize(offset, err)) return false;
  }
  if (finished && report.allocation_available) {
    report.exact = true;
    report.lower = report.allocation_score;
  }
  // The cut-exchange shortcut applies only when the root doubled LP
  // value itself equals the integer optimum, without integer rounding.
  if (limits.bindings && report.exact && report.relaxation_available &&
      !(report.root_relaxation_twice % 2) &&
      report.root_relaxation_twice / 2 == report.allocation_score - report.intrinsic) {
    bool feasible{};
    if (!propagate(model, root.data(), feasible, work)) return false;
    if (!feasible)
      return fail(err, errc::invalid_graph, 0, "root surplus domain is infeasible");
    layered_bounds layers{memory};
    threshold_flow graph{memory, work, err};
    uint64_t cut{};
    if (!relax(model, root.data(), layers, graph, cut, memory, work, err)) return false;
    ++report.flow_calls;
    report.flow_arcs += graph.forward_count();
    if (!check_bindings(model, root.data(), layers, graph, out, memory, work, err)) return false;
  }
  return true;
}

} // namespace matsen::topology_certify_detail
