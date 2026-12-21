#include "topology_family_lift.hpp"
#include "topology_family_suffix.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/fnv1a.hpp>

namespace matsen::larch3::family_commands {
namespace {

int compare(size_t x, size_t y) noexcept { return x < y ? -1 : int(x != y); }

struct range {
  size_t start{}, count{};
};
struct partition {
  range raw, lifted;
  size_t base{};
};
struct key {
  size_t part{}, rank{};
};
struct span_stats {
  size_t parents{}, states{};
  bool restricted{};
};
struct block {
  uint64_t owners{};
  size_t first{}, count{}, cached{};
};
struct choice {
  size_t first{}, count{}, previous{}, gate{};
};
struct selection {
  size_t first{}, count{}, cursor{};
};

struct compiler {
  run& job;
  const family_graph& graph;
  lift_stats& stats;
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_graph output{memory};

  buffer<span_stats> spans{memory, true};
  buffer<partition> parts{memory, true};
  buffer<key> raw{memory, true}, lifted{memory, true};
  buffer<uint64_t> order{memory, true}, targets{memory, true}, owners{memory, true};
  // Projections for one partition. Each child state belongs to a unique
  // block per slot, keyed by exactly the parents accepting that state.
  buffer<uint64_t> column{memory, true}, active{memory, true};
  buffer<block> blocks{memory, true};
  buffer<selection> slots{memory, true};
  buffer<size_t> alternatives{memory, true};
  buffer<choice> lists{memory, true};
  buffer<size_t> table{memory, true}, refs{memory, true};

  template <class T>
  bool push(buffer<T>& values, const T& entry) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(entry, err);
  }

  template <class Compare>
  bool sort(uint64_t* ids, size_t count, Compare order_by) noexcept {
    if (count < 2) return true;
    const auto cmp = [](void* data, uint64_t a, uint64_t b, int& result) noexcept {
      return (*static_cast<Compare*>(data))(a, b, result);
    };
    const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(data)->take();
    };
    return ogi::controlled_fallible_sort_u64(ids, count, cmp, &order_by, {&work, swap});
  }

  bool cap(const char* reason) noexcept {
    stats.fallback = reason;
    return true;
  }

  // The intake assigns distinct clade IDs in numeric mask order. Strict
  // subsets come first. Process the UA last even for single-tip inputs.
  bool prepare() noexcept {
    const auto n = graph.nodes.size();
    if (n > stats.tuple_limit) return cap("input");
    if (!work.take(graph.clades) || !spans.resize(graph.clades, err) ||
        !work.take(n) || !order.resize(n, err) || !work.take(n) || !raw.resize(n, err))
      return false;
    for (size_t i = 0; i < n; ++i) {
      order[i] = i;
      if (i + 1 < n) ++spans[graph.nodes[i].clade].parents;
    }
    auto by_partition = [&](uint64_t x, uint64_t y, int& cmp) noexcept {
      if (!work.take()) return false;
      const auto& a = graph.nodes[x];
      const auto& b = graph.nodes[y];
      cmp = compare(a.clade, b.clade);
      if (!cmp) cmp = compare(a.count, b.count);
      for (size_t i = 0; !cmp && i < a.count; ++i) {
        if (!work.take()) return false;
        cmp = compare(graph.slots[a.begin + i].clade, graph.slots[b.begin + i].clade);
      }
      return true;
    };
    if (!sort(order.data(), n - 1, [&](uint64_t x, uint64_t y, int& cmp) noexcept {
          if (!by_partition(x, y, cmp)) return false;
          if (!cmp) cmp = compare(x, y);
          return true;
        })) return false;
    for (size_t i = 0; i < n; ++i) {
      int cmp{1};
      if (i && !by_partition(order[i - 1], order[i], cmp)) return false;
      if (cmp && !push(parts, {{i, 0}, {}, 0})) return false;
      auto& p = parts[parts.size() - 1];
      if (p.raw.count == 64) return cap("owner-width");
      raw[order[i]] = {parts.size() - 1, p.raw.count++};
    }
    stats.partitions = parts.size();
    if (!work.take(graph.children.size()) || !targets.resize(graph.children.size(), err) ||
        !work.take(graph.slots.size()) || !table.resize(graph.slots.size(), err)) return false;
    for (size_t i = 0; i < targets.size(); ++i) targets[i] = graph.children[i];
    for (const auto& s : graph.slots) {
      if (!work.take()) return false;
      if (s.count != spans[s.clade].parents) spans[s.clade].restricted = true;
      if (!sort(targets.data() + s.begin, s.count, [&](uint64_t x, uint64_t y, int& cmp) noexcept {
            cmp = compare(raw[x].part, raw[y].part);
            return work.take();
          })) return false;
    }
    return true;
  }

  bool project(const partition& p, size_t i) noexcept {
    active.clear();
    for (size_t j = 0; j < p.raw.count; ++j) {
      const auto& parent = graph.nodes[order[p.raw.start + j]];
      const auto& s = graph.slots[parent.begin + i];
      if (!work.take() || !work.take(s.count)) return false;
      for (size_t t = 0; t < s.count; ++t) {
        const auto child = raw[graph.children[s.begin + t]];
        const auto& row = parts[child.part].lifted;
        if (!work.take(row.count)) return false;
        for (size_t u = row.start; u < row.start + row.count; ++u) {
          if (!(owners[u] & (uint64_t{1} << child.rank))) continue;
          if (!column[u] && !push(active, u)) return false;
          column[u] |= uint64_t{1} << j;
        }
      }
    }
    if (!sort(active.data(), active.size(), [&](uint64_t x, uint64_t y, int& cmp) noexcept {
          cmp = compare(column[x], column[y]);
          if (!cmp) cmp = compare(x, y);
          return work.take();
        })) return false;
    const auto first = blocks.size();
    for (auto v : active) {
      if ((first == blocks.size() || blocks[blocks.size() - 1].owners != column[v]) &&
          !push(blocks, {column[v], alternatives.size(), 0})) return false;
      if (!push(alternatives, v)) return false;
      ++blocks[blocks.size() - 1].count;
      column[v] = 0;
    }
    if (blocks.size() == first) return fail(err, errc::invalid_graph, i, "empty lift column");
    return push(slots, {first, blocks.size() - first, 0});
  }

  // Share each distinct list of named child choices, even across parents
  // with different partitions. A hash hit must pass full sequence equality.
  bool intern(block& b) noexcept {
    uint64_t hash = ogi::fnv1a_init();
    if (!work.take(b.count)) return false;
    for (size_t j = 0; j < b.count; ++j) hash = ogi::fnv1a_word_fold(hash, alternatives[b.first + j]);
    auto& head = table[hash % table.size()];
    for (size_t i = head; i; i = lists[i - 1].previous) {
      if (!work.take()) return false;
      const auto& x = lists[i - 1];
      if (x.count != b.count) continue;
      if (!work.take(x.count)) return false;
      size_t j = 0;
      while (j < x.count && output.children[x.first + j] == alternatives[b.first + j]) ++j;
      if (j == x.count) {
        b.cached = i;
        return true;
      }
    }
    if (!push(lists, {output.children.size(), b.count, head, 0})) return false;
    head = b.cached = lists.size();
    for (size_t j = 0; j < b.count; ++j)
      if (!push(output.children, alternatives[b.first + j])) return false;
    return true;
  }

  // One H node is a product of disjoint classes, with the original
  // arity. Its owners realize *every* combination in the product.
  bool produce(size_t part) noexcept {
    auto& p = parts[part];
    const auto& v = graph.nodes[order[p.raw.start]];
    blocks.clear();
    slots.clear();
    alternatives.clear();
    uint64_t combinations = 1;
    for (size_t i = 0; i < v.count; ++i) {
      if (!project(p, i)) return false;
      if (slots[i].count > (stats.tuple_limit - stats.candidates) / combinations)
        return cap("rectangles");
      combinations *= slots[i].count;
    }
    if (combinations > stats.tuple_limit - stats.candidates) return cap("rectangles");
    stats.candidates += combinations;
    p.lifted.start = output.nodes.size();
    for (uint64_t t = 0; t < combinations; ++t) {
      if (!work.take() || !work.take(v.count)) return false;
      uint64_t mask = UINT64_MAX >> (64 - p.raw.count);
      auto code = t;
      for (auto& s : slots) {
        s.cursor = s.first + code % s.count;
        code /= s.count;
        mask &= blocks[s.cursor].owners;
      }
      if (!mask) continue;
      if (!push(owners, mask) || !push(column, uint64_t{}) ||
          !push(lifted, {part, p.lifted.count++}) ||
          !push(output.nodes, {v.clade, output.slots.size(), v.count})) return false;
      for (size_t i = 0; i < v.count; ++i) {
        auto& selected = blocks[slots[i].cursor];
        const auto clade = graph.slots[v.begin + i].clade;
        if (selected.count > stats.tuple_limit - stats.edges) return cap("edges");
        stats.edges += selected.count;
        if ((!selected.cached && !intern(selected)) || !push(refs, selected.cached - 1) ||
            !push(output.slots, {clade, lists[selected.cached - 1].first, selected.count})) return false;
      }
    }
    if (part + 1 < parts.size()) spans[v.clade].states += p.lifted.count;
    return p.lifted.count || fail(err, errc::invalid_graph, part, "no lifted production");
  }

  // Constructive lift by descending to any permitted physical child
  // marked as an owner. Re-check against the unmodified slot, independently
  // of the masks assigned by project(). One shared owner across all slots.
  bool check_lift() noexcept {
    if (parts[parts.size() - 1].lifted.count != 1 || owners[owners.size() - 1] != 1)
      return fail(err, errc::invalid_graph, 0, "missing lifted UA");
    for (size_t i = 0; i < output.nodes.size(); ++i) {
      const auto& v = output.nodes[i];
      const auto& p = parts[lifted[i].part];
      if (!work.take() || !owners[i]) return false;
      for (auto bits = owners[i]; bits; bits &= bits - 1) {
        const auto id = order[p.raw.start + size_t(__builtin_ctzll(bits))];
        const auto& physical = graph.nodes[id];
        if (physical.clade != v.clade || physical.count != v.count)
          return fail(err, errc::invalid_graph, i, "lift changed partition");
        for (size_t s = 0; s < v.count; ++s) {
          const auto& from = output.slots[v.begin + s];
          const auto& to = graph.slots[physical.begin + s];
          if (!work.take()) return false;
          if (from.clade != to.clade || !from.count ||
              (!spans[from.clade].restricted && from.count != spans[from.clade].states))
            return fail(err, errc::invalid_graph, i, "lift changed attachment");
          for (size_t j = 0; j < from.count; ++j) {
            const auto h = output.children[from.begin + j];
            if (h >= i || output.nodes[h].clade != from.clade ||
                (j && output.children[from.begin + j - 1] >= h))
              return fail(err, errc::invalid_graph, i, "invalid lift child");
            size_t k = 0;
            for (; k < to.count; ++k) {
              if (!work.take()) return false;
              const auto child = raw[graph.children[to.begin + k]];
              if (child.part == lifted[h].part && (owners[h] & (uint64_t{1} << child.rank))) break;
            }
            if (k == to.count) return fail(err, errc::invalid_graph, h, "no physical lift");
          }
        }
      }
    }
    return true;
  }

  family_math math{memory, work, job.opts.max_limbs, 0, err};
  buffer<natural> routes{memory, true}, trees{memory, true}, local_g{memory, true}, local_h{memory, true},
      squares{memory, true};
  natural cross{}, self{};

  // If every incoming slot at a clade includes every physical node of
  // that clade, selecting a subtree there is independent of its exterior
  // *whenever that clade occurs*. Replace each such slot by one marker.
  // Non-universal clades do not yield a global product of local counts.
  bool count(const family_graph& g, bool local, buffer<natural>& totals) noexcept {
    buffer<natural> temp{memory, true};
    auto& rows = local ? temp : totals;
    if (!work.take(g.nodes.size()) || !rows.resize(g.nodes.size(), err)) return false;
    if (local && (!work.take(graph.clades) || !totals.resize(graph.clades, err))) return false;
    for (size_t i = 0; i < g.nodes.size(); ++i) {
      const auto& node = g.nodes[i];
      auto& value = rows[i];
      const auto mark = math.checkpoint();
      if (!math.one(value)) return false;
      for (size_t j = 0; j < node.count; ++j) {
        const auto& slot = g.slots[node.begin + j];
        if (!work.take()) return false;
        if (local && !spans[slot.clade].restricted) continue;
        natural sum{};
        for (size_t k = 0; k < slot.count; ++k)
          if (!math.add(sum, rows[g.children[slot.begin + k]], sum)) return false;
        if (!math.mul(value, sum, value)) return false;
      }
      if (!math.retain(mark, value)) return false;
      if (local && i + 1 < g.nodes.size()) {
        auto& total = totals[node.clade];
        if (!math.add(total, value, total)) return false;
      }
    }
    return true;
  }

  enum class mode { hh, gh, gg };

  // Symmetric charts store the lower triangle. Each slot still enumerates
  // ordered pairs of choices, including both orders of two distinct routes.
  static size_t entry(mode task, const partition& p, size_t i, size_t j) noexcept {
    if (task == mode::gh) return p.base + i * p.lifted.count + j;
    return p.base + (i >= j ? i * (i + 1) / 2 + j : j * (j + 1) / 2 + i);
  }

  bool matches(mode task, const family_slot& a, const family_slot& b, const buffer<natural>& data,
               uint64_t& used, natural& total) noexcept {
    // At H x H, every smaller partition has already passed the row
    // identity: diagonal counts equal route counts and all other entries
    // vanish by nonnegativity. Only identical child states can contribute.
    if (task == mode::hh) {
      size_t i = 0, j = 0;
      while (i < a.count && j < b.count) {
        if (!work.take()) return false;
        const auto x = output.children[a.begin + i], y = output.children[b.begin + j];
        if (x == y) {
          if (used == stats.tuple_limit) return cap("matched-edges");
          ++used;
          const auto k = lifted[x];
          if (!math.add(total, data[entry(task, parts[k.part], k.rank, k.rank)], total)) return false;
        }
        i += x <= y;
        j += y <= x;
      }
      return true;
    }
    const auto left = [&](size_t i) noexcept {
      return raw[targets[a.begin + i]];
    };
    const auto right = [&](size_t i) noexcept {
      return task == mode::gg ? raw[targets[b.begin + i]] : lifted[output.children[b.begin + i]];
    };
    size_t i = 0, j = 0;
    while (i < a.count && j < b.count) {
      if (!work.take()) return false;
      const auto x = left(i).part, y = right(j).part;
      if (x != y) {
        if (x < y) ++i;
        else ++j;
        continue;
      }
      const auto u = i, v = j;
      do {
        if (!work.take()) return false;
        ++i;
      } while (i < a.count && left(i).part == x);
      do {
        if (!work.take()) return false;
        ++j;
      } while (j < b.count && right(j).part == x);
      if (i - u > (stats.tuple_limit - used) / (j - v)) return cap("matched-edges");
      used += (i - u) * (j - v);
      for (size_t first = u; first < i; ++first) {
        const auto row = left(first).rank;
        for (size_t second = v; second < j; ++second) {
          const auto at = entry(task, parts[x], row, right(second).rank);
          if (!math.add(total, data[at], total)) return false;
        }
      }
    }
    return true;
  }

  // K(A,B) sums m_A(T) m_B(T) over common named displays. Compare each
  // row to its original route total as well as checking the complete UA.
  bool pair(mode task, uint64_t& used) noexcept {
    const auto& a = task == mode::hh ? output : graph;
    const auto& b = task == mode::gg ? graph : output;
    const auto& reference = task == mode::hh ? trees : routes;
    buffer<natural> data{memory, true};
    for (auto& p : parts) {
      if (!work.take()) return false;
      p.base = used;
      const auto left = task == mode::hh ? p.lifted.count : p.raw.count;
      const auto right = task == mode::gg ? p.raw.count : p.lifted.count;
      uint64_t count{};
      if (!checked_mul(left, task == mode::gh ? right : left + 1, count)) return cap("pair-extent");
      if (task != mode::gh) count /= 2;
      if (count > stats.tuple_limit - used) return cap("pair-states");
      used += count;
    }
    if (!work.take(used) || !data.resize(used, err)) return false;
    if (task == mode::gg && (!work.take(graph.clades) || !squares.resize(graph.clades, err)))
      return false;
    for (const auto& p : parts) {
      const auto left = task == mode::hh ? p.lifted : p.raw;
      const auto right = task == mode::gg ? p.raw : p.lifted;
      for (size_t i = 0; i < left.count; ++i) {
        const auto id = task == mode::hh ? left.start + i : order[left.start + i];
        const auto& x = a.nodes[id];
        const size_t width = task == mode::gh ? right.count : i + 1;
        for (size_t j = 0; j < width; ++j) {
          const auto& y = b.nodes[task == mode::gg ? order[right.start + j] : right.start + j];
          auto& value = data[entry(task, p, i, j)];
          const auto mark = math.checkpoint();
          if (!math.one(value)) return false;
          // A differing H slot often proves zero immediately. Even if
          // two lists intersect, all other slots still need to match.
          size_t test = 0;
          if (task == mode::hh && i != j) {
            while (test < x.count && refs[x.begin + test] == refs[y.begin + test]) {
              if (!work.take()) return false;
              ++test;
            }
            if (test == x.count) test = 0;
          }
          for (size_t step = 0; step < x.count && value.count; ++step) {
            const auto k = step == 0 ? test : step == test ? 0 : step;
            const auto& s = a.slots[x.begin + k];
            if (!work.take()) return false;
            if (task == mode::gg && !spans[s.clade].restricted) continue;
            natural total{};
            if (!matches(task, s, b.slots[y.begin + k], data, used, total)) return false;
            if (stats.fallback) return true;
            if (!math.mul(value, total, value)) return false;
          }
          if (!math.retain(mark, value)) return false;
        }
      }
      for (size_t i = 0; i < left.count; ++i) {
        const auto id = task == mode::hh ? left.start + i : order[left.start + i];
        natural sum{};
        const auto mark = math.checkpoint();
        for (size_t j = 0; j < right.count; ++j)
          if (!math.add(sum, data[entry(task, p, i, j)], sum)) return false;
        if (task == mode::gg && id + 1 < graph.nodes.size()) {
          auto& total = squares[a.nodes[id].clade];
          if (!math.add(total, sum, total) || !math.retain(mark, total)) return false;
        } else {
          int comparison{};
          if (task != mode::gg) {
            if (!math.compare(sum, reference[id], comparison)) return false;
            if (comparison)
              return fail(err, errc::invalid_graph, id, task == mode::hh ? "ambiguous lift" :
                                                                    "uncovered physical route");
          }
          if (!math.rewind(mark)) return false;
        }
      }
    }
    if (task == mode::hh) self = data[data.size() - 1];
    if (task == mode::gh) cross = data[data.size() - 1];
    return true;
  }

  bool grammar(byte_sink sink) noexcept {
    if (!sink.write("state\tclade\towners\tslots\n")) return false;
    size_t next = 0;
    for (size_t i = 0; i < output.nodes.size(); ++i) {
      const auto& v = output.nodes[i];
      const auto& p = parts[lifted[i].part];
      if (!work.take() || !write_uint(sink, i) || !sink.write("\t") || !write_uint(sink, v.clade))
        return false;
      for (auto bits = owners[i]; bits; bits &= bits - 1) {
        const auto id = order[p.raw.start + size_t(__builtin_ctzll(bits))];
        if (!work.take() || !sink.write(bits == owners[i] ? "\t" : ",") || !write_uint(sink, id))
          return false;
      }
      if (!v.count && !sink.write("\t-")) return false;
      for (size_t j = 0; j < v.count; ++j) {
        const auto& slot = output.slots[v.begin + j];
        const auto ref = refs[v.begin + j];
        if (!work.take() || !sink.write(j ? "|" : "\t") || !write_uint(sink, ref)) return false;
        if (ref < next) continue;
        if (ref != next || !sink.write("=")) return false;
        ++next;
        for (size_t k = 0; k < slot.count; ++k)
          if (!work.take() || (k && !sink.write(",")) || !write_uint(sink, output.children[slot.begin + k]))
            return false;
      }
      if (!sink.write("\n")) return false;
    }
    return sink.flush();
  }

  // H is now unambiguous. Sum each interned slot list just once. The
  // reverse pass accumulates every use before descending a shared gate.
  bool circuit(family_circuit& out) noexcept {
    buffer<size_t> gates{memory, true};
    if (!work.take(output.nodes.size()) || !gates.resize(output.nodes.size(), err)) return false;
    size_t next = 0;
    for (size_t v = 0; v < output.nodes.size(); ++v) {
      const auto& n = output.nodes[v];
      if (!work.take()) return false;
      for (size_t j = 0; j < n.count; ++j) {
        if (!work.take()) return false;
        const auto ref = refs[n.begin + j];
        auto& list = lists[ref];
        if (ref == next) {
          ++next;
          list.gate = gates[output.children[list.first]];
          for (size_t k = 1; k < list.count; ++k) {
            const auto term = gates[output.children[list.first + k]];
            if (!push(out.gates, {list.gate, term, false})) return false;
            list.gate = out.gates.size();
          }
        }
        if (!j) gates[v] = list.gate;
        else {
          if (!push(out.gates, {gates[v], list.gate, true})) return false;
          gates[v] = out.gates.size();
        }
      }
      if (job.opts.support && n.count && n.clade != graph.nodes[graph.nodes.size() - 1].clade &&
          !push(out.marks, {gates[v], n.clade})) return false;
    }
    out.root = gates[gates.size() - 1];
    out.states = output.nodes.size() - 1;
    for (const auto& p : parts) {
      if (!work.take()) return false;
      if (out.max_partition_nodes < p.raw.count) out.max_partition_nodes = p.raw.count;
    }
    return next == lists.size() || fail(err, errc::invalid_graph, next, "incomplete slot schedule");
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> digits{memory, true};
    auto number = [&](natural value) noexcept {
      digits.clear();
      return math.decimal(value, digits) && sink.write("\t") && sink.write({digits.data(), digits.size()});
    };
    if (!sink.write("clade\troutes\tdistinct\tlocal_GG\tHH\tGH\tmax_routes\n")) return false;
    for (size_t c = 0; c < spans.size(); ++c) {
      if (!work.take()) return false;
      const auto& s = spans[c];
      if (s.restricted) continue;
      const auto* mask = graph.masks.data() + c * graph.words;
      if (!work.take(graph.words)) return false;
      size_t size{};
      for (size_t i = 0; i < graph.words; ++i) size += __builtin_popcountll(mask[i]);
      if (size == 1) continue;
      // M2 - R - 2(R-D) = sum (m-1)(m-2), nonnegative integer terms.
      // Zero proves no local tree has more than two physical routes.
      natural loss{}, excess{};
      if (!math.sub(local_g[c], local_h[c], loss) || !math.sub(squares[c], local_g[c], excess) ||
          !math.sub(excess, loss, excess) || !math.sub(excess, loss, excess)) return false;
      if (excess.count) ++stats.local_multiple;
      else if (loss.count) ++stats.local_double;
      else ++stats.local_unique;
      if (!write_uint(sink, c) || !number(local_g[c]) || !number(local_h[c]) || !number(squares[c]) ||
          !sink.write(excess.count ? "\t-\t-\t3+\n" : loss.count ? "\t-\t-\t2\n" : "\t-\t-\t1\n"))
        return false;
    }
    return sink.write("UA") && number(routes[routes.size() - 1]) && number(trees[trees.size() - 1]) &&
           sink.write("\t-") && number(self) && number(cross) && sink.write("\t-\n") && sink.flush();
  }

  bool build(family_circuit& result) noexcept {
    if (!prepare()) return false;
    if (stats.fallback) return true;
    for (size_t i = 0; i < parts.size(); ++i) {
      if (!produce(i)) return false;
      if (stats.fallback) return true;
    }
    stats.nodes = output.nodes.size();
    stats.slots = output.slots.size();
    stats.choices = lists.size();
    stats.targets = output.children.size();
    if (!check_lift() || !count(graph, true, local_g) || !count(output, true, local_h) ||
        !pair(mode::gg, stats.component_tuples)) return false;
    if (stats.fallback) return true;
    if (!count(output, false, trees) || !pair(mode::hh, stats.self_tuples)) return false;
    if (stats.fallback) return true;
    if (!count(graph, false, routes) || !pair(mode::gh, stats.cross_tuples)) return false;
    if (stats.fallback) return true;
    return circuit(result) &&
           job.artifact("/lift.tsv", [&](byte_sink sink) noexcept { return grammar(sink); }) &&
           job.artifact("/lift-check.tsv", [&](byte_sink sink) noexcept { return report(sink); });
  }
};

}  // namespace

bool compile_lift(run& job, const family_graph& graph, family_circuit& circuit, lift_stats& stats,
                  family_totals& certificate) noexcept {
  stats.tuple_limit = job.opts.tuple_limit;
  {
    compiler pass{job, graph, stats};
    if (!pass.build(circuit)) return false;
    if (!stats.fallback) {
      if (!pass.math.decimal(pass.self, certificate.digits)) return false;
      certificate.root = {0, certificate.digits.size()};
      return true;
    }
  }
  auto omitted = [&](byte_sink sink) noexcept {
    return sink.write("fallback\t") && sink.write(stats.fallback) && sink.write("\n") && sink.flush();
  };
  suffix_stats suffix{};
  return compile_suffix_counts(graph, job.opts.support, job.memory, job.work, circuit, suffix, job.err, false) &&
         job.artifact("/lift.tsv", omitted) && job.artifact("/lift-check.tsv", omitted);
}

}  // namespace matsen::larch3::family_commands
