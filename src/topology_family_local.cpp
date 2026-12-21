#include "topology_family_local.hpp"

#include "topology_family_multiset.hpp"

namespace matsen::larch3::family_commands {
namespace {

constexpr size_t tip_limit = 20, arity_limit = 11;

struct diagnostic {
  run& job;
  topology_bound_input input;
  size_t box;
  byte_sink sink;
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math math{memory, work, job.opts.max_limbs, 0, err};
  symbolic_result tree{memory};
  size_t best{SIZE_MAX}, tips{}, arity{};
  buffer<size_t> rank{memory, true};
  buffer<uint64_t> required{memory, true}, banned{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> data{memory, true};

  bool invalid(const char* reason) noexcept { return fail(err, errc::invalid_graph, box, reason); }

  // Every descendant junction must fit the cap. Among proper subtrees,
  // maximize root arity, then tip count. The symbolic postorder visits
  // integer masks in increasing order and breaks any remaining tie.
  bool select() noexcept {
    buffer<uint8_t> small{memory, true};
    if (!work.take(tree.regions.size()) || !small.resize(tree.regions.size(), err)) return false;
    for (size_t r = 0; r + 1 < tree.regions.size(); ++r) {
      const auto [begin, count] = tree.regions[r];
      if (!work.take()) return false;
      if (count > arity_limit) continue;
      if (!work.take(count) || !work.take(tree.words)) return false;
      bool fits = true;
      for (size_t j = 0; j < count; ++j) {
        const auto child = tree.children[begin + j];
        if (child >= tree.tips && !small[child - tree.tips]) fits = false;
      }
      size_t size{};
      for (size_t w = 0; w < tree.words; ++w)
        size += __builtin_popcountll(tree.masks[r * tree.words + w]);
      if (!fits || size > tip_limit) continue;
      small[r] = 1;
      if (count > arity || (count == arity && size > tips)) {
        best = r;
        arity = count;
        tips = size;
      }
    }
    return true;
  }

  bool ranks() noexcept {
    if (!work.take(tree.tips) || !rank.resize(tree.tips, err)) return false;
    const auto* key = tree.masks.data() + best * tree.words;
    size_t next{};
    for (size_t i = 0; i < tree.tips; ++i)
      rank[i] = (key[i / 64] >> (i % 64)) & 1 ? next++ : SIZE_MAX;
    return next == tips || invalid("inconsistent local tip ranks");
  }

  // Only strict subsets of the selected clade constrain an internal
  // resolution. In particular, never truncate a crossing ban to the tips
  // it shares with the subtree.
  bool restrict_masks(symbolic_masks rows, buffer<uint64_t>& out) noexcept {
    if (rows.count && (!rows.data || rows.count > SIZE_MAX / sizeof(uint64_t) / tree.words))
      return invalid("invalid local mask extent");
    const auto* root = tree.masks.data() + best * tree.words;
    for (size_t i = 0; i < rows.count; ++i) {
      if (!work.take(tree.words)) return false;
      const auto* m = rows.data + i * tree.words;
      uint64_t outside{}, missing{};
      for (size_t w = 0; w < tree.words; ++w) {
        outside |= m[w] & ~root[w];
        missing |= root[w] & ~m[w];
      }
      if (outside || !missing) continue;
      if (!work.take(tree.words) || !work.take(tips)) return false;
      uint64_t local{};
      for (size_t w = 0; w < tree.words; ++w)
        for (auto bits = m[w]; bits; bits &= bits - 1)
          local |= uint64_t{1} << rank[64 * w + size_t(__builtin_ctzll(bits))];
      if ((out.size() == out.capacity() && !work.take(out.size())) || !out.push(local, err)) return false;
    }
    return true;
  }

  // Keep the original site order, reference states, and relative order of
  // named tips. Bind sparse pointers only after all reallocations finish.
  bool observations() noexcept {
    if (input.sites && !input.columns) return invalid("missing local observations");
    if (!work.take(input.sites) || !columns.resize(input.sites, err)) return false;
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& col = input.columns[s];
      if (col.size > tree.tips || (col.size && !col.deviations))
        return invalid("invalid local column");
      if (!work.take(col.size)) return false;
      const auto start = data.size();
      for (size_t j = 0; j < col.size; ++j) {
        const auto d = col.deviations[j];
        if (d.leaf >= tree.tips) return invalid("invalid local leaf rank");
        const auto k = rank[d.leaf];
        if (k == SIZE_MAX) continue;
        if ((data.size() == data.capacity() && !work.take(data.size())) ||
            !data.push({k, d.mask}, err)) return false;
      }
      columns[s] = {nullptr, data.size() - start, col.reference_mask};
    }
    if (!work.take(columns.size())) return false;
    size_t start{};
    for (auto& col : columns) {
      if (col.size) col.deviations = data.data() + start;
      start += col.size;
    }
    return true;
  }

  bool number(uint64_t n) noexcept { return sink.write("\t") && write_uint(sink, n); }
  bool digits(natural n) noexcept {
    buffer<char> text{memory, true};
    return math.decimal(n, text) && sink.write("\t") && sink.write({text.data(), text.size()});
  }

  bool evaluate(symbolic_masks need, symbolic_masks avoid) noexcept {
    const auto start = work.used;
    if (!symbolic(input.leaves, &need, 1, {}, math, memory, work, tree, err) || !select()) return false;
    if (best == SIZE_MAX)
      return write_uint(sink, box) && sink.write("\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-") &&
             number(work.used - start) && sink.write("\n");
    if (!ranks() || !restrict_masks({tree.masks.data(), tree.regions.size() - 1}, required) ||
        !restrict_masks(avoid, banned) || !observations()) return false;

    const symbolic_masks a{required.data(), required.size()}, b{banned.data(), banned.size()};
    multiset_result all{}, optimum{};
    // Empty observations count every admissible local refinement. On the
    // real observations, copying the reference to every internal vertex
    // bounds every tree by the number of deviations, including its stem.
    if (!multiset_chart({nullptr, 0, tips}, a, 0, math, memory, work, all, err, b) ||
        !multiset_chart({columns.data(), columns.size(), tips}, a, data.size(), math, memory, work,
                        optimum, err, b)) return false;
    const auto cost = work.used - start;
    int cmp{};
    if (!math.compare(optimum.count, all.count, cmp)) return false;
    if (!optimum.count.count || cmp > 0) return invalid("inconsistent local refinement count");
    return work.take(tree.words) && write_uint(sink, box) && sink.write("\t") &&
           write_mask(sink, tree.masks.data() + best * tree.words, tree.words) &&
           number(tips) && number(arity) && number(a.count) && number(b.count) &&
           number(optimum.active) && number(optimum.score) && digits(optimum.count) && digits(all.count) &&
           number(optimum.cells) && number(optimum.profiles) && number(optimum.joins) &&
           number(cost) && sink.write("\n");
  }
};

}  // namespace

bool local_chart(run& job, topology_bound_input input, symbolic_masks required, symbolic_masks banned,
                 size_t box, byte_sink sink) noexcept {
  diagnostic d{job, input, box, sink};
  return d.evaluate(required, banned) && job.work.take(0);
}

}  // namespace matsen::larch3::family_commands
