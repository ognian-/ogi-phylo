#include "topology_family_grammar_query.hpp"

namespace matsen::family {
namespace {

struct query_engine {
  const family_grammar& grammar;
  symbolic_masks required;
  family_math& math;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<uint64_t> masks{memory, true}, local{memory, true};

  template <class T>
  bool append(buffer<T>& values, const T& value) noexcept {
    if (values.size() == values.capacity() && !work.take(values.size())) return false;
    return work.take() && values.push(value, err);
  }

  bool layout() noexcept {
    const auto n = grammar.tips, width = grammar.words;
    if (n < 2 || n > SIZE_MAX / 2 || width != (n - 1) / 64 + 1 || grammar.nodes.size() <= n ||
        grammar.nodes.size() > SIZE_MAX / width || grammar.masks.size() != grammar.nodes.size() * width)
      return fail(err, errc::invalid_graph, n, "invalid grammar mask layout");
    if (required.count && (!required.data || required.count > SIZE_MAX / sizeof(uint64_t) / width))
      return fail(err, errc::malformed, required.count, "invalid required grammar masks");
    for (size_t i = 0; i < required.count; ++i) {
      if (!work.take(width)) return false;
      const auto* key = required.data + i * width;
      uint64_t nonempty = 0;
      for (size_t w = 0; w < width; ++w) nonempty |= key[w];
      if (!nonempty || (n % 64 && (key[width - 1] >> (n % 64))))
        return fail(err, errc::malformed, i, "required grammar clade is empty or outside the tip set");
    }
    return true;
  }

  // Check structural prerequisites independently of the producer's argument
  // that alternative derivations of a choice cannot yield the same topology.
  bool validate(size_t v) noexcept {
    const auto& node = grammar.nodes[v];
    if (!work.take()) return false;
    if (v < grammar.tips) {
      if (node.op != grammar_op::leaf || node.count)
        return fail(err, errc::invalid_graph, v, "invalid grammar leaf");
      if (!work.take(grammar.words)) return false;
      for (size_t w = 0; w < grammar.words; ++w)
        if (grammar.mask(v)[w] != (w == v / 64 ? uint64_t{1} << (v % 64) : 0))
          return fail(err, errc::invalid_graph, v, "grammar leaf rank disagrees with mask");
      return true;
    }
    const bool choice = node.op == grammar_op::choice;
    if (node.begin > grammar.children.size() || node.count > grammar.children.size() - node.begin ||
        !((choice && node.count >= 2) || (node.op == grammar_op::join && node.count == 2) ||
          (node.op == grammar_op::refine && node.count >= 3)))
      return fail(err, errc::invalid_graph, v, "invalid grammar operation or child range");
    if (!work.take(node.count)) return false;
    for (size_t i = 0; i < node.count; ++i)
      if (grammar.children[node.begin + i] >= v)
        return fail(err, errc::invalid_graph, v, "grammar child must precede its parent");
    for (size_t w = 0; w < grammar.words; ++w) {
      if (!work.take(1 + node.count)) return false;
      const uint64_t parent = grammar.mask(v)[w];
      uint64_t joined = 0;
      for (size_t i = 0; i < node.count; ++i) {
        const auto child = grammar.mask(grammar.children[node.begin + i])[w];
        if (choice ? child != parent : (child & joined) != 0)
          return fail(err, errc::invalid_graph, v, "inconsistent grammar child clades");
        joined |= child;
      }
      if (joined != parent)
        return fail(err, errc::invalid_graph, v, "grammar child union differs from parent");
      if (v + 1 == grammar.nodes.size()) {
        const auto bits = grammar.tips % 64;
        const auto full = bits && w + 1 == grammar.words ? (uint64_t{1} << bits) - 1 : UINT64_MAX;
        if (parent != full) return fail(err, errc::invalid_graph, v, "incomplete grammar root");
      }
    }
    return true;
  }

  // A positive child has already excluded every required clade crossing
  // that child's mask. A requirement strictly inside a REFINE therefore
  // either belongs to one child or is a union of whole child blocks.
  bool constraints(size_t v, bool& compatible) noexcept {
    const auto& node = grammar.nodes[v];
    const auto* parent = grammar.mask(v);
    masks.clear();
    compatible = true;
    for (size_t j = 0; j < required.count; ++j) {
      const auto* query = required.data + j * grammar.words;
      if (!work.take(grammar.words)) return false;
      uint64_t both = 0, parent_only = 0, query_only = 0;
      for (size_t w = 0; w < grammar.words; ++w) {
        both |= parent[w] & query[w];
        parent_only |= parent[w] & ~query[w];
        query_only |= query[w] & ~parent[w];
      }
      if (!both || !parent_only) continue;
      if (query_only) {
        compatible = false;
        return true;
      }
      if (node.op != grammar_op::refine) continue;
      const size_t width = (node.count - 1) / 64 + 1;
      local.clear();
      if (!work.take(width) || !local.resize(width, err)) return false;
      size_t blocks = 0;
      for (size_t i = 0; i < node.count; ++i) {
        if (!work.take(grammar.words)) return false;
        const auto* child = grammar.mask(grammar.children[node.begin + i]);
        uint64_t hit = 0;
        for (size_t w = 0; w < grammar.words; ++w) hit |= query[w] & child[w];
        if (hit) {
          ++blocks;
          local[i / 64] |= uint64_t{1} << (i % 64);
        }
      }
      if (blocks > 1)
        for (const auto word : local)
          if (!append(masks, word)) return false;
    }
    return true;
  }

  bool count(buffer<natural>& inside) noexcept {
    if (!layout() || !work.take(grammar.nodes.size()) || !inside.resize(grammar.nodes.size(), err))
      return false;
    natural one{};
    if (!math.one(one)) return false;
    for (size_t v = 0; v < grammar.nodes.size(); ++v) {
      if (!validate(v)) return false;
      const auto& node = grammar.nodes[v];
      auto& total = inside[v];
      if (node.op == grammar_op::leaf) {
        total = one;
        continue;
      }
      if (!work.take(node.count)) return false;
      // Choices inherit their children's tests on this same mask. Disjoint
      // alternatives add. In a product every child must be feasible.
      if (node.op == grammar_op::choice) {
        for (size_t i = 0; i < node.count; ++i)
          if (!math.add(total, inside[grammar.children[node.begin + i]], total)) return false;
        continue;
      }
      bool compatible = true;
      for (size_t i = 0; i < node.count; ++i)
        if (!inside[grammar.children[node.begin + i]].count) compatible = false;
      if (!compatible) continue;
      if (!constraints(v, compatible)) return false;
      if (!compatible) continue;
      if (node.op == grammar_op::join) {
        total = one;
      } else {
        // The unrestricted local hierarchy has one terminal per child.
        // Projected requirements are query masks, so a crossing gives zero.
        const symbolic_masks empty{}, query{masks.data(), masks.size() / ((node.count - 1) / 64 + 1)};
        symbolic_result resolutions{memory};
        if (!symbolic(node.count, &empty, 1, query, math, memory, work, resolutions, err)) return false;
        total = resolutions.total;
        if (!total.count) continue;
      }
      for (size_t i = 0; i < node.count; ++i)
        if (!math.mul(total, inside[grammar.children[node.begin + i]], total)) return false;
    }
    return work.take(0);
  }

  bool choose(size_t v, const buffer<natural>& inside, size_t& selected) noexcept {
    const auto& node = grammar.nodes[v];
    const size_t mark = math.checkpoint();
    natural ticket{};
    if (!math.random_below(inside[v], ticket)) return false;
    for (size_t i = 0; i < node.count; ++i) {
      if (!work.take()) return false;
      const size_t child = grammar.children[node.begin + i];
      const auto weight = inside[child];
      if (!weight.count) continue;
      int cmp{};
      if (!math.compare(ticket, weight, cmp)) return false;
      if (cmp < 0) {
        selected = child;
        return math.rewind(mark);
      }
      if (!math.sub(ticket, weight, ticket)) return false;
    }
    return fail(err, errc::invalid_graph, v, "grammar choices do not cover the draw");
  }

  // Select choices in depth-first child order. The remaining language is
  // precisely the refinements of the visited partition nodes. Each choice
  // contributes the selected child's conditioned count divided by its own.
  // These ratios telescope to the selected hierarchy's conditioned size
  // divided by the root count. A uniform draw in it cancels that size.
  bool draw(const buffer<natural>& inside, topology_bound_input input, uint64_t upper,
            sampled_tree& out) noexcept {
    if (!layout()) return false;
    const auto root = grammar.nodes.size() - 1;
    if (input.leaves != grammar.tips || inside.size() != grammar.nodes.size() || !inside[root].count)
      return fail(err, errc::invalid_graph, root, "expected a nonempty grammar query on these tips");
    buffer<size_t> stack{memory, true};
    if (!append(stack, root)) return false;
    while (!stack.empty()) {
      const size_t v = stack[stack.size() - 1];
      stack.pop();
      if (!validate(v)) return false;
      const auto& node = grammar.nodes[v];
      if (node.op == grammar_op::leaf) continue;
      if (node.op == grammar_op::choice) {
        size_t selected{};
        if (!choose(v, inside, selected) || !append(stack, selected)) return false;
        continue;
      }
      if (!work.take(grammar.words)) return false;
      if (__builtin_memcmp(grammar.mask(v), grammar.mask(root), grammar.words * sizeof(uint64_t))) {
        for (size_t w = 0; w < grammar.words; ++w)
          if (!append(masks, grammar.mask(v)[w])) return false;
      }
      for (size_t i = node.count; i; --i)
        if (!append(stack, grammar.children[node.begin + i - 1])) return false;
    }
    const size_t mark = math.checkpoint();
    const symbolic_masks chosen{masks.data(), masks.size() / grammar.words};
    symbolic_result group{memory};
    if (!symbolic(grammar.tips, &chosen, 1, required, math, memory, work, group, err)) return false;
    sampled_tree sample{memory};
    if (!sample_union(input, group, &upper, math, memory, work, sample, err)) return false;
    if (sample.score != upper)
      return fail(err, errc::invalid_graph, sample.score, "grammar draw differs from the certified optimum");
    if (!math.rewind(mark) || !work.take(0)) return false;
    out = static_cast<sampled_tree&&>(sample);
    return true;
  }
};

}  // namespace

bool grammar_count(const family_grammar& grammar, symbolic_masks required, family_math& math,
                   memory_budget& memory, topology_bound_meter& work, buffer<natural>& inside,
                   error& err) noexcept {
  buffer<natural> result{memory};
  query_engine engine{grammar, required, math, memory, work, err};
  if (!engine.count(result)) return false;
  inside = static_cast<buffer<natural>&&>(result);
  return true;
}

bool grammar_sample(const family_grammar& grammar, symbolic_masks required, const buffer<natural>& inside,
                    topology_bound_input input, uint64_t upper, family_math& math, memory_budget& memory,
                    topology_bound_meter& work, sampled_tree& out, error& err) noexcept {
  query_engine engine{grammar, required, math, memory, work, err};
  return engine.draw(inside, input, upper, out);
}

}  // namespace matsen::family
