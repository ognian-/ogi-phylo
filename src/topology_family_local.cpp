#include "topology_family_local.hpp"

#include "topology_family_incoming.hpp"
#include "topology_family_junction.hpp"
#include "topology_family_multiset.hpp"
#include "topology_family_residual.hpp"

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
      if (count > (job.opts.responses || job.opts.regions ? 12 : arity_limit)) continue;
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

namespace {

struct minimum {
  uint64_t score{UINT64_MAX};
  natural trees{};
  bool offer(uint64_t value, natural count, family_math& math) noexcept {
    if (value == score) return math.add(trees, count, trees);
    if (value < score) {
      score = value;
      trees = count;
    }
    return true;
  }
};

struct report {
  conditional_cache& cache;
  diagnostic& d;
  byte_sink conditional, inside;
  run& job{cache.job};
  family_math& math{cache.math};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  conditional_cache::entry row{};
  buffer<char> text{job.memory, true};
  buffer<uint8_t> exterior{job.memory, true};
  minimum open{}, reference{}, bound{};
  uint64_t outside{}, joins{}, fixed_work{};
  bool hit{};

  bool key() noexcept {
    // The local rank map preserves numeric mask order. The symbolic
    // hierarchy is already canonical. Normalize the projected bans too.
    auto& bans = d.banned;
    size_t count{};
    for (auto mask : bans) {
      if (!work.take()) return false;
      auto i = count;
      while (i && bans[i - 1] > mask) {
        if (!work.take()) return false;
        --i;
      }
      if (i && bans[i - 1] == mask) continue;
      if (!work.take(count - i)) return false;
      for (auto j = count; j > i; --j) bans[j] = bans[j - 1];
      bans[i] = mask;
      ++count;
    }
    if (!bans.resize(count, err)) return false;
    const auto words = d.tree.words;
    const auto* mask = d.tree.masks.data() + d.best * words;
    const auto n = d.required.size(), m = bans.size();
    for (const auto& entry : cache.entries) {
      if (!work.take()) return false;
      if (entry.required != n || entry.banned != m) continue;
      if (!work.take(words) || !work.take(n) || !work.take(m)) return false;
      const auto* ptr = cache.keys.data() + entry.key;
      if (__builtin_memcmp(ptr, mask, words * sizeof(uint64_t)) ||
          (n && __builtin_memcmp(ptr + words, d.required.data(), n * sizeof(uint64_t))) ||
          (m && __builtin_memcmp(ptr + words + n, bans.data(), m * sizeof(uint64_t)))) continue;
      row = entry;
      hit = true;
      return true;
    }
    row.box = d.box;
    row.key = cache.keys.size();
    row.required = n;
    row.banned = m;
    auto save = [&](const uint64_t* data, size_t size) noexcept {
      if (!work.take(size)) return false;
      for (size_t i = 0; i < size; ++i)
        if ((cache.keys.size() == cache.keys.capacity() && !work.take(cache.keys.size())) ||
            !cache.keys.push(data[i], err)) return false;
      return true;
    };
    return save(mask, words) && save(d.required.data(), n) && save(bans.data(), m);
  }

  bool populate(uint64_t start) noexcept {
    if (!d.observations()) return false;
    const topology_bound_input input{d.columns.data(), d.columns.size(), d.tips};
    const symbolic_masks need{d.required.data(), row.required}, avoid{d.banned.data(), row.banned};
    multiset_result all{}, optimum{};
    if (!multiset_chart({nullptr, 0, d.tips}, need, 0, d.math, d.memory, work, all, err, avoid) ||
        !multiset_chart(input, need, d.data.size(), d.math, d.memory, work, optimum, err, avoid) ||
        !math.import_count(d.math, optimum.count, row.trees) ||
        !math.import_count(d.math, all.count, row.refinements)) return false;
    int cmp{};
    if (!math.compare(row.trees, row.refinements, cmp)) return false;
    if (!row.trees.count || cmp > 0) return d.invalid("inconsistent local refinement count");
    row.active = optimum.active;
    row.score = optimum.score;
    row.profiles = optimum.profiles;
    row.cells = optimum.cells;
    row.joins = optimum.joins;
    fixed_work = work.used - start;
    return incoming_profiles(cache, input, need, avoid, row, joins) &&
           (cache.entries.size() < cache.entries.capacity() || work.take(cache.entries.size())) &&
           cache.entries.push(row, err);
  }

  bool compare() noexcept {
    if (!exterior_response(job, d.input, d.tree, d.best, exterior, outside)) return false;
    const size_t sites = d.input.sites;
    for (size_t j = row.begin; j < row.begin + row.count; ++j) {
      if (!work.take() || !work.take(sites)) return false;
      const auto p = cache.rows[j];
      uint64_t fixed = p.score, relaxed = p.score;
      for (size_t s = 0; s < sites; ++s) {
        const auto mask = cache.states[j * sites + s];
        fixed += !(mask & d.input.columns[s].reference_mask);
        relaxed += !(mask & exterior[s]);
      }
      // The stem costs one iff the two endpoint sets are disjoint.
      // No penalty is charged twice, even if both endpoints are flexible.
      if (!open.offer(p.score, p.ways, math) || !reference.offer(fixed, p.ways, math) ||
          !bound.offer(relaxed, p.ways, math)) return false;
    }
    if (!checked_add(outside, bound.score, bound.score))
      return fail(err, errc::overflow, d.box, "conditional bound overflow");
    int cmp{};
    if (!math.compare(reference.trees, row.trees, cmp)) return false;
    return (reference.score == row.score && !cmp) || d.invalid("fixed reference cross-check failed");
  }

  bool count(byte_sink sink, natural value) noexcept {
    text.clear();
    return math.decimal(value, text) && sink.write("\t") && sink.write({text.data(), text.size()});
  }

  bool states(byte_sink sink, const buffer<uint8_t>& values, size_t begin) noexcept {
    const auto n = d.input.sites;
    if (!work.take(n) || !text.resize(n, err)) return false;
    for (size_t j = 0; j < n; ++j) text[j] = hex_digits[values[begin + j]];
    return sink.write("\t") && (!n || sink.write({text.data(), n})) && sink.write("\n");
  }

  // Recount the complementary factors independently. A required clade
  // behaves as one atomic tip in its exterior. A crossing ban is already
  // satisfied and must never be truncated into a smaller ban.
  bool factor(symbolic_masks bans, size_t inside_region, size_t atom_a, size_t atom_b,
              natural& ways) noexcept {
    const auto& tree = d.tree;
    const auto n = tree.tips, words = tree.words;
    const auto mask = [&](size_t i) noexcept { return tree.masks.data() + i * words; };
    const auto bit = [&](size_t r, size_t t) noexcept {
      return r != SIZE_MAX && (mask(r)[t / 64] >> (t % 64) & 1);
    };
    buffer<size_t> rank{job.memory, true};
    if (!work.take(n) || !rank.resize(n, err)) return false;
    size_t tips = size_t(atom_a != SIZE_MAX) + size_t(atom_b != SIZE_MAX);
    for (size_t t = 0; t < n; ++t) {
      if (inside_region != SIZE_MAX && !bit(inside_region, t)) rank[t] = SIZE_MAX;
      else if (bit(atom_a, t)) rank[t] = 0;
      else if (bit(atom_b, t)) rank[t] = 1;
      else rank[t] = tips++;
    }
    if (tips < 2 || tips > n) return d.invalid("invalid size of complementary hierarchy");
    const size_t width = (tips - 1) / 64 + 1;
    auto project = [&](symbolic_masks input, buffer<uint64_t>& out, bool required) noexcept {
      for (size_t i = 0; i < input.count; ++i) {
        const auto* row = input.data + i * words;
        if (!work.take(3 * words)) return false;
        bool outside{}, a{}, b{}, missing_a{}, missing_b{};
        for (size_t w = 0; w < words; ++w) {
          if (inside_region != SIZE_MAX) outside |= bool(row[w] & ~mask(inside_region)[w]);
          if (atom_a != SIZE_MAX) {
            a |= bool(mask(atom_a)[w] & row[w]);
            missing_a |= bool(mask(atom_a)[w] & ~row[w]);
          }
          if (atom_b != SIZE_MAX) {
            b |= bool(mask(atom_b)[w] & row[w]);
            missing_b |= bool(mask(atom_b)[w] & ~row[w]);
          }
        }
        if (outside || (a && missing_a) || (b && missing_b)) continue;
        const auto first = out.size();
        if (first > SIZE_MAX - width || !work.take(n) || !work.take(width) ||
            (out.capacity() < first + width && !work.take(first)) ||
            !out.resize(first + width, err)) return false;
        auto* reduced = out.data() + first;
        for (size_t w = 0; w < width; ++w) reduced[w] = 0;
        for (size_t t = 0; t < n; ++t)
          if (row[t / 64] >> (t % 64) & 1)
            reduced[rank[t] / 64] |= uint64_t{1} << (rank[t] % 64);
        size_t count{};
        for (size_t w = 0; w < width; ++w) count += size_t(__builtin_popcountll(reduced[w]));
        if (count < 2 || count == tips) {
          if (!required) return d.invalid("forbidden complementary boundary");
          if (!out.resize(first, err)) return false;
        }
      }
      return true;
    };
    buffer<uint64_t> need{job.memory, true}, avoid{job.memory, true};
    if (!project({tree.masks.data(), tree.regions.size() - 1}, need, true) ||
        !project(bans, avoid, false)) return false;
    const symbolic_masks positive{need.data(), need.size() / width};
    symbolic_result reduced{job.memory};
    return symbolic(tips, &positive, 1, {}, math, job.memory, work, reduced, err) &&
           residual_count(reduced, {avoid.data(), avoid.size() / width}, math,
                          job.memory, work, ways, err);
  }

  bool restrict_optima(symbolic_masks bans, conditional_cache::bounds& result) noexcept {
    auto sink = cache.optimal;
    natural candidates{}, exterior{}, product{}, upper{}, profile_upper{};
    int cmp{};
    if (!math.import_count(result.owner, result.candidates, candidates) ||
        !factor(bans, SIZE_MAX, d.best, SIZE_MAX, exterior) ||
        !math.mul(exterior, row.refinements, product) ||
        !math.compare(product, candidates, cmp)) return false;
    if (cmp || !row.possible.count) return d.invalid("local subtree mass does not factor");
    if (!math.mul(exterior, row.possible, profile_upper) ||
        !math.compare(profile_upper, candidates, cmp)) return false;
    if (cmp > 0) return d.invalid("response union exceeds input count");
    if (!write_uint(sink, d.box) || !sink.write("\t") || !write_uint(sink, row.box) ||
        !count(sink, candidates) || !count(sink, exterior) || !count(sink, row.refinements) ||
        !count(sink, row.possible) || !count(sink, profile_upper)) return false;
    size_t cut = SIZE_MAX;
    uint64_t all{}, kept{};
    if (!coupled_junction(cache, row, d.tree, d.best, bans, d.box, cache.junction, cut, all, kept))
      return false;
    if (cut == SIZE_MAX) {
      if (!sink.write("\t-\t-\t-\t-\t-")) return false;
      upper = profile_upper;
    } else {
      if (cut + 1 >= d.tree.regions.size() || !kept || kept > all)
        return d.invalid("invalid coupled subtree multiplicity");
      natural cut_count{}, contexts{}, joined{}, remaining{};
      if (!factor(bans, cut, SIZE_MAX, SIZE_MAX, cut_count) ||
          !factor(bans, SIZE_MAX, d.best, cut, contexts) ||
          !math.literal(all, joined) || !math.literal(kept, remaining) ||
          !math.mul(row.refinements, contexts, product) || !math.compare(product, joined, cmp))
        return false;
      if (cmp) return d.invalid("incorrect coupled context count");
      if (!math.mul(joined, cut_count, product) || !math.compare(product, candidates, cmp)) return false;
      if (cmp) return d.invalid("coupled subtree mass does not factor");
      if (!math.mul(remaining, cut_count, upper) || !math.compare(upper, profile_upper, cmp)) return false;
      if (cmp > 0) return d.invalid("coupling loosened local bound");
      if (job.opts.regions) {
        if (!result.owner.import_count(math, cut_count, result.cut_count)) return false;
        result.all = all;
        result.kept = kept;
        result.cut = cut;
      }
      if (!work.take(d.tree.words) || !sink.write("\t") ||
          !write_mask(sink, d.tree.masks.data() + cut * d.tree.words, d.tree.words) ||
          !count(sink, cut_count) || !count(sink, contexts) ||
          !count(sink, joined) || !count(sink, remaining)) return false;
    }
    return count(sink, upper) && sink.write("\n") &&
           result.owner.import_count(math, profile_upper, result.profile_upper) &&
           result.owner.import_count(math, upper, result.upper);
  }

  bool emit(uint64_t total) noexcept {
    auto prefix = [&](byte_sink sink) noexcept {
      return work.take(d.tree.words) && write_uint(sink, d.box) && sink.write("\t") &&
             write_mask(sink, d.tree.masks.data() + d.best * d.tree.words, d.tree.words);
    };
    if (!prefix(d.sink) || !d.number(d.tips) || !d.number(d.arity) || !d.number(row.required) ||
        !d.number(row.banned) || !d.number(row.active) || !d.number(row.score) ||
        !count(d.sink, row.trees) || !count(d.sink, row.refinements) || !d.number(row.cells) ||
        !d.number(row.profiles) || !d.number(row.joins) || !d.number(fixed_work) ||
        !d.sink.write("\n")) return false;
    auto number = [&](uint64_t n) noexcept { return conditional.write("\t") && write_uint(conditional, n); };
    if (!prefix(conditional) || !number(row.box) || !number(row.variable) || !number(row.count) ||
        !number(open.score) || !count(conditional, open.trees) || !number(reference.score) ||
        !count(conditional, reference.trees) || !number(outside) || !number(bound.score) ||
        !count(conditional, bound.trees) || !number(joins) || !number(total) ||
        !states(conditional, exterior, 0)) return false;
    if (hit) return true;
    for (size_t i = 0; i < row.count; ++i) {
      const auto p = cache.rows[row.begin + i];
      if (!work.take() || !write_uint(inside, row.box) || !inside.write("\t") ||
          !write_uint(inside, i + 1) || !inside.write("\t") || !write_uint(inside, p.score) ||
          !count(inside, p.ways) || !states(inside, cache.states, (row.begin + i) * d.input.sites))
        return false;
    }
    return true;
  }
};

}  // namespace

bool conditional_cache::chart(topology_bound_input input, symbolic_masks required, symbolic_masks banned,
                              size_t box, byte_sink local, byte_sink conditional, byte_sink inside,
                              bounds& result) noexcept {
  diagnostic d{job, input, box, local};
  if (entries.empty()) basis = input;
  if (input.columns != basis.columns || input.sites != basis.sites || input.leaves != basis.leaves)
    return d.invalid("conditional cache observation basis changed");
  const auto start = job.work.used;
  if (!symbolic(input.leaves, &required, 1, {}, d.math, d.memory, d.work, d.tree, d.err) || !d.select())
    return false;
  if (d.best == SIZE_MAX) {
    const auto cost = job.work.used - start;
    auto empty = [&](byte_sink sink) noexcept {
      return write_uint(sink, box) && sink.write("\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t") &&
             write_uint(sink, cost);
    };
    return empty(local) && local.write("\n") && empty(conditional) && conditional.write("\t-\n");
  }
  report r{*this, d, conditional, inside};
  if (!d.ranks() || !d.restrict_masks({d.tree.masks.data(), d.tree.regions.size() - 1}, d.required) ||
      !d.restrict_masks(banned, d.banned) || !r.key()) return false;
  if (r.hit) r.fixed_work = job.work.used - start;
  else if (!r.populate(start)) return false;
  const auto mark = math.checkpoint();
  return r.compare() && (!responses || r.restrict_optima(banned, result)) &&
         r.emit(job.work.used - start) && math.rewind(mark) && job.work.take(0);
}

}  // namespace matsen::larch3::family_commands
