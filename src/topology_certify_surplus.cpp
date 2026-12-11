#include "topology_certify_surplus.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/magic/bit.hpp>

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
               topology_bound_meter& work, const uint64_t* budget = nullptr) noexcept {
  bool changed;
  do {
    changed = false;
    if (budget) {
      auto room = *budget;
      for (size_t i = 0; i < model.blocks; ++i) {
        if (!work.take()) return false;
        if (domain[i].low > room) {
          feasible = false;
          return true;
        }
        room -= domain[i].low;
      }
      if (!work.take(model.blocks)) return false;
      for (size_t i = 0; i < model.blocks; ++i) {
        const auto cap = domain[i].low + room;
        if (domain[i].high > cap) domain[i].high = cap;
      }
    }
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

struct residual_probe {
  buffer<uint64_t> room;
  buffer<size_t> touched;
  explicit residual_probe(memory_budget& memory) noexcept : room{memory, true}, touched{memory, true} {}
};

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
  size_t node_count() const noexcept { return heads_.size(); }
  size_t forward_count() const noexcept { return arcs_.size() / 2; }

  bool union_closure(const size_t* sources, size_t count, uint64_t slack = 0,
                     bool reverse = false) noexcept {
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
        if (arcs_[reverse ? e ^ 1 : e].room > slack && !side(edge.to)) {
          levels_[edge.to] = 0;
          queue_[tail++] = edge.to;
        }
      }
    }
    return true;
  }

  // Additional flow from the two fixed source-side vertices to either
  // fixed sink-side vertex lower-bounds the outgoing residual cut toll.
  // An overlay belongs to this query. The checked original flow is immutable.
  bool probe_toll(size_t source, size_t here, size_t sink, size_t other,
                  uint64_t slack, residual_probe& overlay, bool& blocked) noexcept {
    constexpr uint64_t unchanged = __UINT64_MAX__;
    if (overlay.room.empty()) {
      if (!work_.take(arcs_.size()) || !overlay.room.resize(arcs_.size(), err_)) return false;
      for (auto& room : overlay.room) room = unchanged;
    } else {
      if (!work_.take(overlay.touched.size())) return false;
      for (const auto arc : overlay.touched) overlay.room[arc] = unchanged;
      overlay.touched.clear();
    }
    const auto room = [&](size_t arc) noexcept {
      return overlay.room[arc] == unchanged ? arcs_[arc].room : overlay.room[arc];
    };
    const auto record = [&](size_t arc, uint64_t value) noexcept {
      if (overlay.room[arc] == unchanged &&
          ((overlay.touched.size() == overlay.touched.capacity() && !work_.take(overlay.touched.size())) ||
           !overlay.touched.push(arc, err_))) return false;
      overlay.room[arc] = value;
      return true;
    };
    blocked = false;
    for (uint64_t left = slack + 1; left;) {
      if (!work_.take(heads_.size())) return false;
      for (auto& level : levels_) level = no_index;
      queue_[0] = source;
      queue_[1] = here;
      levels_[source] = levels_[here] = arcs_.size();
      size_t tail = 2, at = no_index;
      for (size_t head = 0; head < tail; ++head) {
        const auto vertex = queue_[head];
        if (vertex == sink || vertex == other) {
          at = vertex;
          break;
        }
        for (auto e = heads_[vertex]; e != no_index; e = arcs_[e].next) {
          if (!work_.take()) return false;
          const auto to = arcs_[e].to;
          if (levels_[to] != no_index || !room(e)) continue;
          levels_[to] = e;
          queue_[tail++] = to;
        }
      }
      if (at == no_index) return true;
      auto amount = left;
      size_t depth = 0;
      while (at != source && at != here) {
        if (!work_.take()) return false;
        const auto e = levels_[at];
        path_[depth++] = e;
        const auto capacity = room(e);
        if (capacity < amount) amount = capacity;
        at = arcs_[e ^ 1].to;
      }
      if (!work_.take(depth)) return false;
      for (size_t i = 0; i < depth; ++i) {
        const auto e = path_[i];
        uint64_t back{};
        if (!checked_add(room(e ^ 1), amount, back) || back == unchanged)
          return fail(err_, errc::overflow, e, "surplus residual reverse room overflows");
        if (!record(e, room(e) - amount) || !record(e ^ 1, back)) return false;
      }
      left -= amount;
    }
    blocked = true;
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

struct residual_admission {
  uint64_t limit{};
  bool capped{};
};

bool charge_swap(void* context, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(context)->take();
}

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
           topology_bound_meter& work, error& err, residual_admission* admission = nullptr) noexcept {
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
  buffer<uint64_t> unique_pairs{memory, true};
  if (admission) {
    // Drop paid rows and collapse repeated threshold links before sizing
    // the admitted graph. The compact key is scoped to these layer IDs.
    uint64_t nodes{};
    if (!checked_mul(count, 4, nodes) || nodes > admission->limit ||
        (count && count > __UINT64_MAX__ / count)) {
      admission->capped = true;
      return true;
    }
    if (pairs > __SIZE_MAX__)
      return fail(err, errc::resource_limit, pairs, "surplus residual pair storage exceeds capacity");
    if (!work.take(pairs) || !unique_pairs.reserve(size_t(pairs), err)) return false;
    const auto offer = [&](size_t i, uint64_t a, size_t j, uint64_t b) noexcept {
      const auto left = levels.offsets[i] + a - 1, right = levels.offsets[j] + b - 1;
      const auto key = left < right ? left * count + right : right * count + left;
      return unique_pairs.push(key, err);
    };
    if (!residual_rows(model, domain, work,
        [&](size_t i, size_t j, uint64_t r) noexcept {
          for (uint64_t k = 1; k <= r; ++k)
            if (!offer(i, k, j, r + 1 - k)) return false;
          return true;
        }, offer)) return false;
    const auto compare = [](void* context, uint64_t a, uint64_t b, int& order) noexcept {
      order = a < b ? -1 : (a > b ? 1 : 0);
      return static_cast<topology_bound_meter*>(context)->take();
    };
    if (!ogi::controlled_fallible_sort_u64(unique_pairs.data(), unique_pairs.size(), compare, &work,
                                          {&work, charge_swap}) || !work.take(unique_pairs.size())) return false;
    size_t kept = 0;
    for (const auto key : unique_pairs)
      if (!kept || key != unique_pairs[kept - 1]) unique_pairs[kept++] = key;
    if ((admission->limit - nodes) / 2 < kept) {
      admission->capped = true;
      return true;
    }
    if (!unique_pairs.resize(kept, err)) return false;
    pairs = kept;
  }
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
  const auto link = [&](size_t left, size_t right) noexcept {
    return graph.add(left + levels.count, right, infinity) &&
           graph.add(right + levels.count, left, infinity);
  };
  if (admission) {
    for (const auto key : unique_pairs)
      if (!link(size_t(key / count), size_t(key % count))) return false;
  } else {
    const auto linked = [&](size_t i, uint64_t a, size_t j, uint64_t b) noexcept {
      return link(levels.offsets[i] + size_t(a - 1), levels.offsets[j] + size_t(b - 1));
    };
    if (!residual_rows(model, domain, work,
        [&](size_t i, size_t j, uint64_t r) noexcept {
          for (uint64_t k = 1; k <= r; ++k)
            if (!linked(i, k, j, r + 1 - k)) return false;
          return true;
        }, linked)) return false;
  }
  if (!graph.solve(levels.source(), levels.sink(), value, memory)) return false;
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

constexpr size_t unit_words = 4, unit_vertices = 64 * unit_words;

struct unit_set {
  uint64_t words[unit_words]{};

  void insert(size_t id) noexcept { words[id / 64] |= uint64_t{1} << (id % 64); }
  void erase(size_t id) noexcept { words[id / 64] &= ~(uint64_t{1} << (id % 64)); }
  bool contains(size_t id) const noexcept { return (words[id / 64] >> (id % 64)) & 1; }
  size_t first() const noexcept {
    for (size_t w = 0; w < unit_words; ++w)
      if (words[w]) return 64 * w + size_t(ogi::magic::countr_zero(static_cast<unsigned long long>(words[w])));
    return no_index;
  }
  bool same(unit_set other) const noexcept {
    for (size_t w = 0; w < unit_words; ++w)
      if (words[w] != other.words[w]) return false;
    return true;
  }
  void remove(unit_set other) noexcept {
    for (size_t w = 0; w < unit_words; ++w) words[w] &= ~other.words[w];
  }
};

size_t unit_degree(const unit_set* edges, unit_set active, size_t id, size_t& neighbor) noexcept {
  size_t degree{};
  for (size_t w = 0; w < unit_words; ++w) {
    const auto members = static_cast<unsigned long long>(edges[id].words[w] & active.words[w]);
    if (!members) continue;
    neighbor = 64 * w + size_t(ogi::magic::countr_zero(members));
    degree += size_t(ogi::magic::popcount(members));
  }
  return degree;
}

bool unit_reduce(const unit_set* edges, unit_set& active, size_t& fixed,
                 size_t& branch, size_t& degree, topology_bound_meter& work) noexcept {
  bool changed;
  do {
    changed = false;
    branch = no_index;
    degree = 0;
    auto visit = active;
    for (auto v = visit.first(); v != no_index; v = visit.first()) {
      if (!work.take(unit_words * 2)) return false;
      visit.erase(v);
      size_t neighbor{};
      const auto count = unit_degree(edges, active, v, neighbor);
      if (!count) active.erase(v);
      if (count == 1) {
        // A cover using only this leaf on its sole edge can exchange it
        // for its neighbor with the same cost and cover every other edge.
        active.erase(v);
        active.erase(neighbor);
        ++fixed;
        changed = true;
        break;
      }
      if (count > degree) {
        branch = v;
        degree = count;
      }
    }
  } while (changed);
  return true;
}

bool unit_component(const unit_set* edges, unit_set active, size_t from,
                    unit_set& component, topology_bound_meter& work) noexcept {
  unit_set frontier{};
  frontier.insert(from);
  component = frontier;
  for (auto v = frontier.first(); v != no_index; v = frontier.first()) {
    if (!work.take(unit_words * 2)) return false;
    frontier.erase(v);
    for (size_t w = 0; w < unit_words; ++w) {
      const auto next = edges[v].words[w] & active.words[w] & ~component.words[w];
      frontier.words[w] |= next;
      component.words[w] |= next;
    }
  }
  return true;
}

enum class unit_step : uint8_t { enter, first_component, second_component, included, excluded };
struct unit_frame {
  unit_set active{};
  size_t fixed{}, branch{}, degree{}, first{};
  unit_step step{};
};

bool exact_unit_cover(const unit_set* edges, unit_set active, uint64_t limit, memory_budget& memory,
                      topology_bound_meter& work, topology_unit_surplus_report& out,
                      size_t& returned, error& err) noexcept {
  // Charge the explicit search stack to the request. Each descent removes
  // at least one active vertex or restricts to a strict component.
  const auto stack_size = size_t(out.vertices + 1);
  buffer<unit_frame> frames{memory, true};
  if (!work.take(stack_size) || !frames.resize(stack_size, err)) return false;
  size_t depth = 1;
  frames[0].active = active;
  const auto push = [&](unit_set vertices) noexcept {
    frames[depth++] = {vertices};
  };
  while (depth) {
    if (!work.take()) return false;
    auto& frame = frames[depth - 1];
    switch (frame.step) {
      case unit_step::enter: {
        if (out.states == limit) {
          out.state_cap = true;
          return true;
        }
        ++out.states;
        if (!unit_reduce(edges, frame.active, frame.fixed, frame.branch, frame.degree, work)) return false;
        if (frame.branch == no_index) {
          returned = frame.fixed;
          --depth;
          break;
        }
        unit_set component{};
        if (!unit_component(edges, frame.active, frame.branch, component, work)) return false;
        if (!component.same(frame.active)) {
          frame.active.remove(component);
          frame.step = unit_step::first_component;
          push(component);
        } else {
          frame.active.erase(frame.branch);
          frame.step = unit_step::included;
          push(frame.active);
        }
        break;
      }
      case unit_step::first_component:
        frame.fixed += returned;
        frame.step = unit_step::second_component;
        push(frame.active);
        break;
      case unit_step::second_component:
        returned += frame.fixed;
        --depth;
        break;
      case unit_step::included:
        frame.first = 1 + returned;
        frame.active.remove(edges[frame.branch]);
        frame.step = unit_step::excluded;
        push(frame.active);
        break;
      case unit_step::excluded: {
        const auto alternative = frame.degree + returned;
        returned = frame.fixed + (frame.first < alternative ? frame.first : alternative);
        --depth;
        break;
      }
    }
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

bool cutoff_ranges(const topology_surplus_cutoff_input& in, topology_surplus_cutoff_limits limits,
                   const bounds* domain, const layered_bounds& levels, threshold_flow& graph,
                   memory_budget& memory, topology_bound_meter& work,
                   topology_surplus_cutoff_result& out, error& err) noexcept {
  auto& report = out.report;
  const auto slack = report.doubled_slack;
  const auto spare = in.cutoff - report.lower;
  const auto source = levels.source(), sink = levels.sink(), blocks = in.model.blocks;
  const bool check_paths = levels.count && slack < 2 * levels.count + 1;
  buffer<uint8_t> boundary{memory, true};
  if (check_paths) {
    const auto nodes = graph.node_count();
    if (!work.take(nodes) || !boundary.resize(nodes, err) ||
        !graph.union_closure(&source, 1, slack)) return false;
    for (size_t i = 0; i < nodes; ++i) boundary[i] = uint8_t(graph.side(i));
    if (boundary[sink])
      return fail(err, errc::invalid_graph, sink, "checked surplus flow has an augmenting path");
    if (!work.take(nodes) || !graph.union_closure(&sink, 1, slack, true)) return false;
    for (size_t i = 0; i < nodes; ++i) boundary[i] |= graph.side(i) ? uint8_t{2} : uint8_t{0};
  }
  buffer<uint64_t> order{memory, true};
  if (limits.residual_probes && check_paths && slack <= 2) {
    if (!work.take(blocks) || !order.resize(blocks, err)) return false;
    for (size_t i = 0; i < blocks; ++i) order[i] = i;
    struct quote_order {
      const size_t* widths;
      const uint64_t* heights;
      topology_bound_meter& work;
    } ordered{in.block_widths, levels.heights.data(), work};
    const auto compare = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
      const auto& policy = *static_cast<const quote_order*>(raw);
      if (policy.widths && policy.widths[a] != policy.widths[b])
        cmp = policy.widths[a] < policy.widths[b] ? -1 : 1;
      else if (policy.heights[a] != policy.heights[b])
        cmp = policy.heights[a] < policy.heights[b] ? -1 : 1;
      else cmp = a < b ? -1 : (a > b ? 1 : 0);
      return policy.work.take();
    };
    if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, &ordered,
                                          {&work, charge_swap})) return false;
  }
  residual_probe overlay{memory};
  const auto probe = [&](size_t here, size_t other, uint64_t room, bool& blocked) noexcept {
    ++report.residual_probes;
    if (!graph.probe_toll(source, here, sink, other, room, overlay, blocked)) return false;
    report.residual_vetoes += blocked;
    return true;
  };
  buffer<topology_surplus_cutoff_range> ranges{memory};
  if (!work.take(blocks) || !ranges.resize(blocks, err)) return false;
  for (size_t pick = 0; pick < blocks; ++pick) {
    if (!work.take()) return false;
    const auto i = order.empty() ? pick : size_t(order[pick]);
    const auto first = levels.offsets[i], end = levels.offsets[i + 1];
    const auto fixed = in.model.floors[i] + domain[i].low;
    const auto clipped = fixed + levels.heights[i];
    auto minimum = fixed, maximum = clipped;
    if (check_paths) {
      for (auto k = first; k < end; ++k) {
        for (unsigned arm = 0; arm < 2; ++arm) {
          if (!work.take()) return false;
          const bool present = arm == 0;
          const auto here = present ? k : k + levels.count;
          const auto other = present ? k + levels.count : k;
          bool blocked = (boundary[other] & 1) || (boundary[here] & 2);
          if (!blocked) {
            if (!graph.union_closure(&here, 1, slack)) return false;
            blocked = graph.side(other);
          }
          if (!blocked && slack <= 2 && report.residual_probes < limits.residual_probes &&
              !probe(here, other, slack, blocked)) return false;
          if (!blocked) continue;
          const auto score = fixed + (k - first) + 1;
          if (present && score - 1 < maximum) maximum = score - 1;
          if (!present && score > minimum) minimum = score;
        }
      }
    }
    if (minimum > maximum) {
      report.excluded = true;
      return checked_add(in.cutoff, 1, report.lower) ||
             fail(err, errc::overflow, i, "excluded surplus cutoff exceeds the score type");
    }
    // The integer cut encoded only this prefix. Every additional original
    // payment costs two units and requires the last threshold to be present.
    auto restored = maximum;
    if (maximum == clipped) {
      const auto absolute_cap = in.cutoff - (report.fixed_total - fixed);
      const auto room = absolute_cap - maximum;
      restored += room < spare ? room : spare;
      if (restored > maximum && end != first && slack == 2 &&
          report.residual_probes < limits.residual_probes) {
        bool blocked{};
        if (!probe(end - 1, end - 1 + levels.count, 0, blocked)) return false;
        if (blocked) restored = maximum;
      }
    }
    ranges[i] = {minimum, restored, maximum};
  }
  out.ranges = static_cast<buffer<topology_surplus_cutoff_range>&&>(ranges);
  report.ranges_complete = true;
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

bool solve_topology_unit_surplus(topology_surplus_input model, uint64_t state_limit,
                                 memory_budget& memory, topology_bound_meter& work,
                                 topology_unit_surplus_report& out, error& err) noexcept {
  out = {};
  if ((model.blocks && !model.floors) || (model.rank_count && !model.ranks) ||
      (model.clause_count && !model.clauses) || model.blocks == __SIZE_MAX__)
    return fail(err, errc::malformed, 0, "missing unit surplus model data");
  buffer<bounds> domain{memory, true};
  uint64_t fixed{};
  bool feasible{};
  if (!work.take(model.blocks) || !domain.resize(model.blocks, err) ||
      !intrinsic_rows(model, domain.data(), fixed, work, err) ||
      !propagate(model, domain.data(), feasible, work)) return false;
  if (!feasible) return fail(err, errc::invalid_graph, 0, "unit surplus fixed payments disagree");
  buffer<size_t> positions{memory, true};
  if (!work.take(model.blocks) || !positions.resize(model.blocks, err)) return false;
  for (size_t i = 0; i < model.blocks; ++i) {
    positions[i] = no_index;
    if (!checked_add(fixed, domain[i].low, fixed))
      return fail(err, errc::overflow, i, "unit surplus fixed payments overflow");
  }
  size_t vertices{};
  bool fits = true, relaxed = false;
  const auto compact = [&](size_t i) noexcept {
    if (positions[i] != no_index) return;
    if (vertices == unit_vertices) fits = false;
    else positions[i] = vertices++;
  };
  const auto inspect = [&](size_t i, uint64_t a, size_t j, uint64_t b) noexcept {
    relaxed |= a != 1 || b != 1;
    if (fits) {
      compact(i);
      compact(j);
    }
    return true;
  };
  if (!residual_rows(model, domain.data(), work,
      [&](size_t i, size_t j, uint64_t r) noexcept { return inspect(i, r, j, r); }, inspect)) return false;
  if (!fits) return true;
  out.applicable = true;
  out.relaxed = relaxed;
  out.lower = fixed;
  out.vertices = vertices;
  if (!vertices) {
    out.complete = true;
    return true;
  }
  unit_set active{};
  buffer<unit_set> edges{memory, true};
  if (!work.take(vertices) || !edges.resize(vertices, err)) return false;
  for (size_t i = 0; i < vertices; ++i) active.insert(i);
  const auto add = [&](size_t i, uint64_t, size_t j, uint64_t) noexcept {
    const auto left = positions[i], right = positions[j];
    out.edges += !edges[left].contains(right);
    edges[left].insert(right);
    edges[right].insert(left);
    return true;
  };
  if (!residual_rows(model, domain.data(), work,
      [&](size_t i, size_t j, uint64_t r) noexcept { return add(i, r, j, r); }, add)) return false;
  auto unmatched = active;
  size_t matching = 0;
  for (auto v = unmatched.first(); v != no_index; v = unmatched.first()) {
    if (!work.take(unit_words * 2)) return false;
    unmatched.erase(v);
    size_t neighbor{};
    if (unit_degree(edges.data(), unmatched, v, neighbor)) {
      unmatched.erase(neighbor);
      ++matching;
    }
  }
  if (!checked_add(fixed, matching, out.lower))
    return fail(err, errc::overflow, matching, "unit surplus edge debit overflows");
  size_t cover{};
  if (!exact_unit_cover(edges.data(), active, state_limit, memory, work, out, cover, err)) return false;
  if (out.state_cap) return true;
  if (cover < matching)
    return fail(err, errc::invalid_graph, cover, "unit surplus cover misses disjoint edge debit");
  if (!checked_add(fixed, cover, out.lower))
    return fail(err, errc::overflow, cover, "unit surplus cover score overflows");
  out.complete = true;
  return true;
}

bool bound_topology_surplus_cutoff(topology_surplus_cutoff_input in, topology_surplus_cutoff_limits limits,
                                   memory_budget& memory, topology_bound_meter& work,
                                   topology_surplus_cutoff_result& out, error& err) noexcept {
  out.report = {};
  out.ranges.clear();
  auto& report = out.report;
  const auto& model = in.model;
  if ((model.blocks && !model.floors) || (model.rank_count && !model.ranks) ||
      (model.clause_count && !model.clauses) || model.blocks == __SIZE_MAX__)
    return fail(err, errc::malformed, 0, "missing surplus cutoff model data");
  buffer<bounds> domain{memory, true};
  report.fixed_total = in.residue;
  if (!work.take(model.blocks) || !domain.resize(model.blocks, err) ||
      !intrinsic_rows(model, domain.data(), report.fixed_total, work, err)) return false;
  report.lower = report.fixed_total;
  if (report.lower > in.cutoff) {
    report.excluded = true;
    return true;
  }
  if (in.scoped_floors) {
    if (!work.take(model.blocks)) return false;
    for (size_t i = 0; i < model.blocks; ++i) {
      auto& range = domain[i];
      range.low = remainder(in.scoped_floors[i], model.floors[i]);
      if (range.high < range.low) range.high = range.low;
    }
  }
  const auto budget = in.cutoff - report.fixed_total;
  bool feasible{};
  if (!propagate(model, domain.data(), feasible, work, &budget)) return false;
  if (!feasible) {
    report.excluded = true;
    return checked_add(in.cutoff, 1, report.lower) ||
           fail(err, errc::overflow, in.cutoff, "excluded surplus cutoff exceeds the score type");
  }
  if (!work.take(model.blocks)) return false;
  // Propagation has checked that the sum of these additional payments fits.
  for (const auto& range : domain) report.fixed_total += range.low;
  report.lower = report.fixed_total;
  residual_admission admission{limits.flow_arcs};
  layered_bounds levels{memory};
  threshold_flow graph{memory, work, err};
  if (!relax(model, domain.data(), levels, graph, report.doubled_flow, memory, work, err, &admission)) return false;
  report.thresholds = levels.count;
  report.graph_cap = admission.capped;
  if (report.graph_cap) return true;
  report.flow_arcs = graph.forward_count();
  const auto rounded = report.doubled_flow / 2 + report.doubled_flow % 2;
  if (!checked_add(report.fixed_total, rounded, report.lower))
    return fail(err, errc::overflow, rounded, "surplus cutoff lower exceeds the score type");
  if (report.lower > in.cutoff) {
    report.excluded = true;
    return true;
  }
  const auto spare = in.cutoff - report.lower;
  if (!checked_mul(spare, 2, report.doubled_slack)) {
    report.doubled_slack = __UINT64_MAX__;
    report.slack_saturated = true;
  } else {
    report.doubled_slack += report.doubled_flow % 2;
  }
  return cutoff_ranges(in, limits, domain.data(), levels, graph, memory, work, out, err);
}

} // namespace matsen::topology_certify_detail
