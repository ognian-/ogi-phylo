#include "topology_family_moments.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/fnv1a.hpp>

namespace matsen::larch3::family_commands {
namespace {

int compare(size_t a, size_t b) noexcept { return a < b ? -1 : int(a != b); }

template <class Compare>
bool sort_ids(run& job, uint64_t* ids, size_t count, Compare order) noexcept {
  if (count < 2) return true;
  const auto cmp = [](void* data, uint64_t a, uint64_t b, int& result) noexcept {
    return (*static_cast<Compare*>(data))(a, b, result);
  };
  const auto swap = [](void* data, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<topology_bound_meter*>(data)->take();
  };
  return ogi::controlled_fallible_sort_u64(ids, count, cmp, &order, {&job.work, swap});
}

// Fold only after matching the full signature. Each child class has
// the same named span and language by induction. Removing duplicate
// alternatives preserves the displayed set but can change every moment.
// Keep original clade IDs. The new graph is used only for the recurrence.
bool fold(run& job, const family_graph& graph, family_graph& out) noexcept {
  buffer<size_t> rep{job.memory, true}, table{job.memory, true};
  buffer<uint64_t> ids{job.memory, true};
  const auto n = graph.nodes.size();
  if (!job.work.take(n) || !rep.resize(n, job.err) || !job.work.take(2 * n) ||
      !table.resize(2 * n, job.err) || !out.nodes.reserve(n, job.err) ||
      !out.slots.reserve(graph.slots.size(), job.err) ||
      !out.children.reserve(graph.children.size(), job.err))
    return false;
  for (size_t v = 0; v < n; ++v) {
    const auto& node = graph.nodes[v];
    const auto start = out.slots.size(), first = out.children.size();
    uint64_t hash = ogi::fnv1a_word_fold(ogi::fnv1a_init(), node.clade);
    if (!job.work.take() || !job.work.take(node.count)) return false;
    for (size_t i = 0; i < node.count; ++i) {
      const auto& slot = graph.slots[node.begin + i];
      ids.clear();
      if (!job.work.take(slot.count) || !ids.resize(slot.count, job.err)) return false;
      for (size_t j = 0; j < slot.count; ++j) ids[j] = rep[graph.children[slot.begin + j]];
      if (!sort_ids(job, ids.data(), ids.size(), [&](uint64_t x, uint64_t y, int& cmp) noexcept {
            cmp = compare(x, y);
            return job.work.take();
          }) || !job.work.take(slot.count))
        return false;
      const auto begin = out.children.size();
      for (size_t j = 0; j < ids.size(); ++j) {
        if (j && ids[j] == ids[j - 1]) continue;
        if (!out.children.push(ids[j], job.err)) return false;
        hash = ogi::fnv1a_word_fold(hash, ids[j]);
      }
      const auto count = out.children.size() - begin;
      if (!out.slots.push({slot.clade, begin, count}, job.err)) return false;
      hash = ogi::fnv1a_word_fold(hash, count);
    }
    auto at = size_t(hash % table.size());
    while (table[at]) {
      if (!job.work.take()) return false;
      const auto& other = out.nodes[table[at] - 1];
      if (other.clade == node.clade && other.count == node.count) {
        size_t i = 0;
        for (; i < node.count; ++i) {
          const auto& a = out.slots[other.begin + i];
          const auto& b = out.slots[start + i];
          if (!job.work.take()) return false;
          if (a.clade != b.clade || a.count != b.count) break;
          if (!job.work.take(a.count)) return false;
          size_t j = 0;
          while (j < a.count && out.children[a.begin + j] == out.children[b.begin + j]) ++j;
          if (j != a.count) break;
        }
        if (i == node.count) break;
      }
      if (++at == table.size()) at = 0;
    }
    if (table[at]) {
      if (!out.children.resize(first, job.err) || !out.slots.resize(start, job.err)) return false;
    } else {
      if (!out.nodes.push({node.clade, start, node.count}, job.err)) return false;
      table[at] = out.nodes.size();
    }
    rep[v] = table[at] - 1;
  }
  return true;
}

struct group {
  size_t first{}, size{}, base{}, states{};
};
struct address {
  size_t partition{}, rank{};
};
struct stats {
  uint64_t states{}, products{};
  bool capped{};
};

// The intake assigns clade IDs in exact mask order. Every strict subset
// precedes its parent. Within a clade, compare actual partitions, including
// their arity. Leave the unary UA last, even for a graph on one tip.
struct index {
  run& job;
  const family_graph& graph;
  buffer<uint64_t> order{job.memory, true}, targets{job.memory, true};
  buffer<address> tags{job.memory, true};
  buffer<group> groups{job.memory, true};

  bool prepare() noexcept {
    auto by_partition = [&](uint64_t a, uint64_t b, int& cmp) noexcept {
      if (!job.work.take()) return false;
      const auto& x = graph.nodes[a];
      const auto& y = graph.nodes[b];
      cmp = compare(x.clade, y.clade);
      if (!cmp) cmp = compare(x.count, y.count);
      for (size_t j = 0; !cmp && j < x.count; ++j) {
        if (!job.work.take()) return false;
        cmp = compare(graph.slots[x.begin + j].clade, graph.slots[y.begin + j].clade);
      }
      return true;
    };
    const size_t n = graph.nodes.size();
    if (!job.work.take(n) || !order.resize(n, job.err) || !job.work.take(n) ||
        !tags.resize(n, job.err) || !groups.reserve(n, job.err)) return false;
    for (size_t v = 0; v < n; ++v) order[v] = v;
    if (!sort_ids(job, order.data(), n - 1, by_partition)) return false;
    for (size_t v = 0; v < n; ++v) {
      int cmp{1};
      if (v && !by_partition(order[v - 1], order[v], cmp)) return false;
      if (cmp && !groups.push({v}, job.err)) return false;
      const auto id = groups.size() - 1;
      tags[order[v]] = {id, groups[id].size++};
    }
    if (!job.work.take(graph.children.size()) || !targets.resize(graph.children.size(), job.err))
      return false;
    for (size_t i = 0; i < targets.size(); ++i) targets[i] = graph.children[i];
    for (const auto& slot : graph.slots) {
      if (!job.work.take() ||
          !sort_ids(job, targets.data() + slot.begin, slot.count, [&](uint64_t a, uint64_t b, int& cmp) noexcept {
            cmp = compare(tags[a].partition, tags[b].partition);
            return job.work.take();
          }))
        return false;
    }
    return true;
  }

  // Product of aligned slots. Merge the sorted child runs first so a
  // wide slot with many different splits does not incur cubic trial work.
  template <size_t K>
  bool sum(family_math& math, const family_node* (&nodes)[K], size_t slot,
           const buffer<natural>& values, stats& spent, natural& result) noexcept {
    size_t pos[K], end[K];
    for (size_t i = 0; i < K; ++i) {
      const auto& part = graph.slots[nodes[i]->begin + slot];
      pos[i] = part.begin;
      end[i] = part.begin + part.count;
    }
    for (;;) {
      if (!job.work.take()) return false;
      size_t id{};
      for (size_t i = 0; i < K; ++i) {
        if (pos[i] == end[i]) return true;
        const auto candidate = tags[targets[pos[i]]].partition;
        if (candidate > id) id = candidate;
      }
      bool aligned = true;
      for (size_t i = 0; i < K; ++i) {
        if (tags[targets[pos[i]]].partition != id) {
          ++pos[i];
          aligned = false;
        }
      }
      if (!aligned) continue;
      const auto& g = groups[id];
      size_t first[K], count[K], total = 1;
      for (size_t i = 0; i < K; ++i) {
        first[i] = pos[i];
        do {
          if (!job.work.take()) return false;
          ++pos[i];
        } while (pos[i] < end[i] && tags[targets[pos[i]]].partition == id);
        count[i] = pos[i] - first[i];
        // No physical child repeats in one slot. Product <= g.size^K.
        total *= count[i];
      }
      if (total > job.opts.tuple_limit - spent.states - spent.products) {
        spent.capped = true;
        return true;
      }
      spent.products += total;
      for (size_t j = 0; j < total; ++j) {
        size_t tuple = 0, q = j;
        for (size_t i = 0; i < K; ++i) {
          const auto v = targets[first[i] + q % count[i]];
          tuple = tuple * g.size + tags[v].rank;
          q /= count[i];
        }
        if (!math.add(result, values[g.base + tuple], result)) return false;
      }
    }
  }

  template <size_t K>
  bool evaluate(family_math& math, stats& spent, natural& moment) noexcept {
    const auto mark = math.checkpoint();
    buffer<natural> values{job.memory, true};
    for (auto& g : groups) {
      if (!job.work.take()) return false;
      g.base = spent.states;
      g.states = 1;
      for (size_t i = 0; i < K; ++i) {
        if (g.size > (job.opts.tuple_limit - spent.states) / g.states) {
          spent.capped = true;
          spent.states = 0;  // no table allocation
          return true;
        }
        g.states *= g.size;
      }
      spent.states += g.states;
    }
    if (!job.work.take(spent.states) || !values.resize(spent.states, job.err)) return false;
    for (const auto& g : groups) {
      for (size_t j = 0; j < g.states; ++j) {
        const family_node* nodes[K];
        auto q = j;
        for (size_t i = K; i; --i) {
          nodes[i - 1] = &graph.nodes[order[g.first + q % g.size]];
          q /= g.size;
        }
        natural value{};
        const auto start = math.checkpoint();
        if (!math.one(value)) return false;
        for (size_t slot = 0; slot < nodes[0]->count && value.count; ++slot) {
          natural choices{};
          if (!sum(math, nodes, slot, values, spent, choices)) return false;
          if (spent.capped) return math.rewind(mark);
          if (!math.mul(value, choices, value)) return false;
        }
        if (!math.retain(start, value)) return false;
        values[g.base + j] = value;
      }
    }
    moment = values[values.size() - 1];
    return math.retain(mark, moment);
  }
};

// The certificate stores unordered collision counts. Divide only by
// two and six, after decimal conversion, checking exact divisibility.
bool divide(run& job, family_math& math, natural x, unsigned divisor, buffer<char>& text) noexcept {
  text.clear();
  if (!math.decimal(x, text) || !job.work.take(text.size())) return false;
  unsigned carry{};
  size_t used{};
  for (const auto digit : text) {
    const unsigned value = 10 * carry + unsigned(digit - '0');
    if (used || value >= divisor) text[used++] = char('0' + value / divisor);
    carry = value % divisor;
  }
  if (carry) return fail(job.err, errc::invalid_graph, divisor, "nonintegral route collision count");
  if (!used) text[used++] = '0';
  return text.resize(used, job.err);
}

bool measure(run& job, const family_graph& graph, byte_sink sink, string_view name,
             family_totals& shapes) noexcept {
  index data{job, graph};
  family_math math{job.memory, job.work, job.opts.max_limbs, 0, job.err};
  stats first{}, second{}, third{};
  natural routes{}, square{}, cube{}, pair{}, triple{}, twice{};
  // Every physical vertex and edge contributes a diagonal tuple at
  // every order. Skip the index if that lower bound is already too high.
  const bool have_one = graph.nodes.size() <= job.opts.tuple_limit &&
                        graph.children.size() <= job.opts.tuple_limit - graph.nodes.size();
  if (have_one && (!data.prepare() || !data.evaluate<1>(math, first, routes) ||
                   !data.evaluate<2>(math, second, square))) return false;
  const bool have_two = have_one && !second.capped;
  if (have_two && (!math.sub(square, routes, pair) || !data.evaluate<3>(math, third, cube))) return false;
  const bool have_three = have_two && !third.capped;
  if (have_three && (!math.sub(cube, square, triple) || !math.sub(triple, pair, triple) ||
                     !math.sub(triple, pair, triple))) return false;
  if (have_three && !pair.count && triple.count)
    return fail(job.err, errc::invalid_graph, 0, "route triple without a pair");
  // pair = sum m(m-1), triple = sum m(m-1)(m-2), over named trees.
  // If triple is zero, every multiplicity is one or two. In this case
  // 2D = 2R - pair. If pair is zero, R already certifies D.
  const bool exact = have_two && (!pair.count || (have_three && !triple.count));
  if (exact && pair.count &&
      (!math.sub(routes, pair, twice) || !math.add(twice, routes, twice))) return false;

  buffer<char> digits{job.memory, true};
  auto field = [&](bool available, natural value, unsigned divisor = 1) noexcept {
    if (!sink.write("\t")) return false;
    if (!available) return sink.write("-");
    return divide(job, math, value, divisor, digits) && sink.write({digits.data(), digits.size()});
  };
  auto cost = [&](const stats& row) noexcept {
    return sink.write("\t") && write_uint(sink, row.states) && sink.write("\t") &&
           write_uint(sink, row.products);
  };
  if (!sink.write(name) || !sink.write("\t") || !write_uint(sink, graph.nodes.size()) ||
      !sink.write("\t") || !write_uint(sink, job.opts.tuple_limit) ||
      !cost(first) || !cost(second) || !cost(third) ||
      !field(have_one, routes) || !field(have_two, square) || !field(have_three, cube) ||
      !field(have_two, pair, 2) || !field(have_three, triple, 6) ||
      !field(exact, pair.count ? twice : routes, pair.count ? 2 : 1) ||
      !sink.write("\n")) return false;
  if (!exact) return true;
  if (shapes.root.count)
    return (job.work.take(digits.size()) &&
            job.decimal(shapes, shapes.root) == string_view{digits.data(), digits.size()}) ||
           fail(job.err, errc::invalid_graph, 0, "route moment certificates disagree");
  shapes.root = {0, digits.size()};
  shapes.digits = static_cast<buffer<char>&&>(digits);
  return true;
}

}  // namespace

bool route_moments(run& job, const family_graph& graph, family_totals& shapes) noexcept {
  return job.artifact("/moments.tsv", [&](byte_sink sink) noexcept {
    family_graph folded{job.memory};
    return sink.write("graph\tnodes\ttuple_limit\tstates1\tproducts1\tstates2\tproducts2\tstates3\tproducts3"
                      "\troutes\tsquare\tcube\tpairs\ttriples\tdistinct\n") &&
           measure(job, graph, sink, "raw", shapes) && fold(job, graph, folded) &&
           measure(job, folded, sink, "signature_fold", shapes) && sink.flush();
  });
}

}  // namespace matsen::larch3::family_commands
