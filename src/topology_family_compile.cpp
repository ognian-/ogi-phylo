#include "topology_family_grammar.hpp"
#include "topology_family_grammar_check.hpp"

#include <ogi/fnv1a.hpp>

namespace matsen::family {
namespace {

using mask = __uint128_t;
constexpr size_t max_tips = 127;

mask span(const dag_node& node) noexcept { return (mask(node.high) << 64) | node.mask; }

bool crossing(mask a, mask b) noexcept { return (a & b) && (a & ~b) && (b & ~a); }

struct count {
  uint64_t inside{}, outside{};
};
struct clade {
  mask tips{};
  uint64_t support{};
};
struct atom {
  mask tips{};
  size_t id{};
};

struct compiler {
  const family_dag& source;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  family_grammar grammar{memory};

  template <class T>
  bool append(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool emit(grammar_op op, mask tips, const size_t* children, size_t n, size_t& id) noexcept {
    id = grammar.nodes.size();
    if (!append(grammar.nodes, {op, grammar.children.size(), n}) || !append(grammar.masks, uint64_t(tips)) ||
        (grammar.words == 2 && !append(grammar.masks, uint64_t(tips >> 64))))
      return false;
    for (size_t j = 0; j < n; ++j)
      if (!append(grammar.children, children[j])) return false;
    return true;
  }

  bool leaves() noexcept {
    for (size_t i = 0; i < grammar.tips; ++i) {
      size_t id{};
      if (!emit(grammar_op::leaf, mask{1} << i, nullptr, 0, id)) return false;
    }
    return true;
  }

  bool validate() noexcept {
    const auto n = source.nodes.size();
    if (grammar.tips < 2 || grammar.tips > max_tips || n <= grammar.tips)
      return fail(err, errc::unsupported, grammar.tips, "invalid explicit grammar tip count");
    const auto full = (mask{1} << grammar.tips) - 1;
    size_t pairs{};
    for (size_t i = 0; i < n; ++i) {
      if (!work.take()) return false;
      const auto& node = source.nodes[i];
      if (node.begin != pairs || node.count > source.choices.size() - pairs ||
          (i < grammar.tips ? node.count || span(node) != (mask{1} << i) : !node.count))
        return fail(err, errc::invalid_graph, i, "invalid explicit grammar node");
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take()) return false;
        const auto [a, b] = source.choices[pairs++];
        if (a >= i || b >= i || (span(source.nodes[a]) & span(source.nodes[b])) ||
            (span(source.nodes[a]) | span(source.nodes[b])) != span(node))
          return fail(err, errc::invalid_graph, i, "invalid explicit grammar split");
      }
    }
    if (pairs != source.choices.size() || span(source.nodes[n - 1]) != full)
      return fail(err, errc::invalid_graph, n, "incomplete explicit grammar");
    return true;
  }

  // Counts are only an optimization. If they exceed the available word,
  // retain the exact disjoint pair grammar rather than infer independence.
  static bool accumulate(uint64_t a, uint64_t b, uint64_t& total) noexcept {
    uint64_t product{};
    return checked_mul(a, b, product) && checked_add(total, product, total);
  }

  bool lookup(const buffer<clade>& table, mask key, size_t& slot) noexcept {
    const auto low = ogi::fnv1a_word_fold(ogi::fnv1a_init(), uint64_t(key));
    slot = size_t(ogi::fnv1a_word_fold(low, uint64_t(key >> 64))) & (table.size() - 1);
    while (table[slot].tips && table[slot].tips != key) {
      if (!work.take()) return false;
      slot = (slot + 1) & (table.size() - 1);
    }
    return work.take();
  }

  // Each named tree has one derivation, and a clade occurs at most once
  // in that derivation. Aggregate *all* states of a given clade before
  // testing whether it is compulsory or one of a disjoint set of events.
  bool supports(buffer<clade>& table, uint64_t& total) noexcept {
    buffer<count> ways{memory, true};
    const auto n = source.nodes.size();
    if (!work.take(n) || !ways.resize(n, err)) return false;
    for (size_t i = 0; i < n; ++i) {
      if (!work.take()) return false;
      const auto& node = source.nodes[i];
      if (!node.count) ways[i].inside = 1;
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take()) return false;
        const auto [a, b] = source.choices[node.begin + j];
        if (!accumulate(ways[a].inside, ways[b].inside, ways[i].inside)) return true;
      }
    }
    size_t extent = 4;
    while (extent / 2 < n) {
      if (extent > SIZE_MAX / 2) return fail(err, errc::overflow, n, "clade support table overflows");
      extent *= 2;
    }
    if (!work.take(extent) || !table.resize(extent, err)) return false;
    ways[n - 1].outside = 1;
    for (size_t i = n; i--;) {
      const auto& node = source.nodes[i];
      if (!ways[i].outside) return fail(err, errc::invalid_graph, i, "unreachable explicit grammar node");
      size_t slot{};
      if (!lookup(table, span(node), slot)) return false;
      table[slot].tips = span(node);
      if (!accumulate(ways[i].inside, ways[i].outside, table[slot].support)) return true;
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take()) return false;
        const auto [a, b] = source.choices[node.begin + j];
        if (!accumulate(ways[i].outside, ways[b].inside, ways[a].outside) ||
            !accumulate(ways[i].outside, ways[a].inside, ways[b].outside))
          return true;
      }
    }
    total = ways[n - 1].inside;
    return true;
  }

  // In a region of three or four children, one proper internal clade
  // leaves respectively one or three possible rooted binary shapes.
  // Pairwise crossing clades cannot co-occur. A support sum equal to the
  // full count therefore proves exactly one must occur. Seek a strict
  // reduction from the unrestricted three or fifteen shapes.
  bool cover(const buffer<clade>& table, uint64_t total, const atom* units, size_t n,
             mask* selected, size_t& count) noexcept {
    clade candidates[10]{};  // 4 choose 2 plus 4 choose 3.
    size_t size{};
    for (size_t bits = 1; bits + 1 < (size_t{1} << n); ++bits) {
      if (!work.take(n)) return false;
      if (!(bits & (bits - 1))) continue;
      mask key{};
      for (size_t j = 0; j < n; ++j)
        if ((bits >> j) & 1) key |= units[j].tips;
      size_t pos{};
      if (!lookup(table, key, pos)) return false;
      if (table[pos].support) candidates[size++] = table[pos];
    }
    for (size_t subset = 1; subset < (size_t{1} << size); ++subset) {
      if (!work.take()) return false;
      const auto k = size_t(__builtin_popcountll(subset));
      if (k < 2 || k >= 2 * n - 3) continue;
      if (!work.take(k * k)) return false;
      size_t used{};
      uint64_t sum{};
      for (auto rest = subset; rest; rest &= rest - 1) {
        const auto [key, support] = candidates[__builtin_ctzll(rest)];
        bool disjoint = true;
        for (size_t i = 0; i < used; ++i) disjoint &= crossing(selected[i], key);
        if (!disjoint || support > total - sum) break;
        selected[used++] = key;
        sum += support;
      }
      if (used == k && sum == total) {
        count = k;
        break;
      }
    }
    return true;
  }

  bool product(mask tips, const size_t* ids, size_t n, size_t& id) noexcept {
    return emit(n == 2 ? grammar_op::join : grammar_op::refine, tips, ids, n, id);
  }

  bool alternatives(mask tips, const atom* units, size_t n, const mask* selected, size_t count,
                    size_t& id) noexcept {
    size_t options[4]{};
    for (size_t i = 0; i < count; ++i) {
      if (!work.take(n)) return false;
      size_t inner[4]{}, outer[4]{}, in{}, out{};
      for (size_t j = 0; j < n; ++j) {
        if (units[j].tips & selected[i])
          inner[in++] = units[j].id;
        else
          outer[out++] = units[j].id;
      }
      if (!product(selected[i], inner, in, outer[out]) ||
          !product(tips, outer, out + 1, options[i]))
        return false;
    }
    return emit(grammar_op::choice, tips, options, count, id);
  }

  // A superset is easy to construct by forgetting correlations between
  // regions. Its exact cardinality is the product of their local counts.
  // Accept that factorization only on equality with the source count.
  bool factor(bool& exact) noexcept {
    buffer<clade> table{memory, true};
    uint64_t total{};
    if (!supports(table, total)) return false;
    if (!total) return true;
    mask order[max_tips]{};
    size_t regions{};
    for (auto [key, support] : table) {
      if (!work.take()) return false;
      if (support != total || !(key & (key - 1))) continue;
      if (regions >= grammar.tips - 1) return fail(err, errc::invalid_graph, regions, "excess clades");
      if (!work.take(regions)) return false;
      size_t j = regions++;
      while (j && order[j - 1] > key) {
        order[j] = order[j - 1];
        --j;
      }
      order[j] = key;
    }
    atom frontier[max_tips]{};
    size_t available = grammar.tips;
    if (!work.take(available)) return false;
    for (size_t i = 0; i < available; ++i) frontier[i] = {mask{1} << i, i};
    uint64_t represented = 1;
    for (size_t i = 0; i < regions; ++i) {
      const auto parent = order[i];
      atom units[max_tips]{};
      size_t ids[max_tips]{}, n{}, next{};
      if (!work.take(available)) return false;
      for (size_t j = 0; j < available; ++j) {
        const auto item = frontier[j];
        if (!(item.tips & parent)) {
          frontier[next++] = item;
          continue;
        }
        if (item.tips & ~parent) return fail(err, errc::invalid_graph, i, "crossing mandatory clades");
        units[n] = item;
        ids[n++] = item.id;
      }
      if (n < 2) return fail(err, errc::invalid_graph, i, "invalid mandatory clade");
      size_t count{}, id{};
      mask selected[4]{};
      if ((n == 3 || n == 4) && !cover(table, total, units, n, selected, count)) return false;
      if (count) {
        if (!checked_mul(represented, count * (n == 3 ? 1 : 3), represented)) return true;
        if (!alternatives(parent, units, n, selected, count, id)) return false;
      } else {
        if (!work.take(n)) return false;
        for (size_t j = 2; j < n; ++j)
          if (!checked_mul(represented, 2 * j - 1, represented)) return true;
        if (!product(parent, ids, n, id)) return false;
      }
      if (represented > total) return true;
      frontier[next++] = {parent, id};
      available = next;
    }
    exact = represented == total && available == 1;
    return true;
  }

  // Any coupling left unresolved is kept verbatim. Each source choice
  // is a disjoint sum of products, including pairs with equal root splits.
  bool explicit_pairs() noexcept {
    buffer<size_t> ids{memory, true}, options{memory, true};
    if (!work.take(source.nodes.size()) || !ids.resize(source.nodes.size(), err)) return false;
    for (size_t i = 0; i < grammar.tips; ++i) ids[i] = i;
    for (size_t i = grammar.tips; i < source.nodes.size(); ++i) {
      const auto& node = source.nodes[i];
      options.clear();
      if (!work.take(node.count) || !options.resize(node.count, err)) return false;
      for (size_t j = 0; j < node.count; ++j) {
        const auto [a, b] = source.choices[node.begin + j];
        const size_t children[]{ids[a], ids[b]};
        if (!product(span(node), children, 2, options[j])) return false;
      }
      if (node.count == 1)
        ids[i] = options[0];
      else if (!emit(grammar_op::choice, span(node), options.data(), node.count, ids[i]))
        return false;
    }
    return true;
  }

  bool prepare(size_t tips) noexcept {
    grammar.tips = tips;
    grammar.words = tips <= 64 ? 1 : 2;
    return validate() && leaves();
  }

  bool run(size_t tips) noexcept {
    bool exact{};
    if (!prepare(tips) || !factor(exact)) return false;
    if (!exact) {
      if (!grammar.nodes.resize(tips, err) || !grammar.masks.resize(tips * grammar.words, err)) return false;
      grammar.children.clear();
      if (!explicit_pairs()) return false;
    }
    return work.take(0);
  }
};

}  // namespace

bool check_chart_grammar(const family_dag& source, size_t tips, memory_budget& memory,
                         topology_bound_meter& work, error& err) noexcept {
  compiler run{source, memory, work, err};
  // Keep every original pair. Factoring assumes unambiguity and could
  // conceal a repeated derivation in the chart being checked here.
  return run.prepare(tips) && run.explicit_pairs() && check_grammar(run.grammar, memory, work, err);
}

bool compile_grammar(const family_dag& source, size_t tips, memory_budget& memory, topology_bound_meter& work,
                     family_grammar& out, error& err) noexcept {
  compiler run{source, memory, work, err};
  if (!run.run(tips)) return false;
  out = static_cast<family_grammar&&>(run.grammar);
  return true;
}

}  // namespace matsen::family
