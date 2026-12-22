#pragma once

#include "topology_family_partition_search.hpp"
#include "topology_certify_block_splits.hpp"

namespace matsen::larch3::family_commands::partition_detail {

struct cut {
  size_t seen{}, source{}, round{};
  uint64_t cover{};
  bool forced{};
};
struct choice {
  size_t cuts[15]{};
  size_t count{};
  bool live{true};
};
struct projection {
  size_t vertices{}, bridges{}, begin{}, count{}, surviving{}, extra{};
  uint64_t trees{};
};
struct evidence {
  partition_search& search;
  topology_bound_meter& work{search.work};
  memory_budget& memory{search.memory};
  error& err{search.err};
  size_t n{size_t(search.input.leaves)}, words{(n + 63) / 64};
  buffer<uint64_t> masks{memory, true}, required{memory, true};
  buffer<size_t> table{memory, true};
  buffer<cut> cuts{memory, true};
  buffer<choice> options{memory, true};
  buffer<projection> blocks{memory, true};
  size_t bridge_count{}, rounds{}, rejected{}, comparisons{};
  bool arc{};

  template <class T>
  bool push(buffer<T>& values, const T& v) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(v, err);
  }
  const uint64_t* mask(size_t i) const noexcept { return masks.data() + words * i; }

  size_t slot(const uint64_t* key, size_t width) const noexcept {
    uint64_t h{};
    for (size_t j = 0; j < words; ++j) h = partition_search::mix(h ^ key[j]);
    return size_t(h) & (width - 1);
  }
  bool intern(const uint64_t* key, size_t& id) noexcept {
    if (table.size() <= 2 * cuts.size()) {
      if (table.size() > SIZE_MAX / 2) return fail(err, errc::overflow, 0, "cut table size");
      const auto width = table.empty() ? 128 : 2 * table.size();
      table.clear();
      if (!work.take(width) || !table.resize(width, err)) return false;
      for (size_t j = 0; j < cuts.size(); ++j) {
        if (!work.take(words)) return false;
        size_t k = slot(mask(j), width);
        while (table[k]) {
          if (!work.take()) return false;
          k = (k + 1) & (width - 1);
        }
        table[k] = j + 1;
      }
    }
    if (!work.take(words)) return false;
    size_t i = slot(key, table.size());
    while (table[i]) {
      id = table[i] - 1;
      if (!work.take(words)) return false;
      size_t j{};
      while (j < words && mask(id)[j] == key[j]) ++j;
      if (j == words) return true;
      i = (i + 1) & (table.size() - 1);
    }
    id = cuts.size();
    table[i] = id + 1;
    for (size_t j = 0; j < words; ++j)
      if (!push(masks, key[j])) return false;
    return push(cuts, {});
  }

  bool force(size_t id, size_t source, size_t round) noexcept {
    auto& c = cuts[id];
    if (c.forced) return true;
    c.forced = true;
    c.source = source;
    c.round = round;
    for (size_t j = 0; j < words; ++j)
      if (!push(required, mask(id)[j])) return false;
    return true;
  }
  struct edge { size_t a{}, b{}; };
  struct forest { unsigned component[16]{}, adj[16]{}; };
  struct small_graph {
    evidence& owner;
    const topology_counted_block& rows;
    size_t v{rows.rows.size()}, edges{};
    edge links[120]{};
    buffer<uint64_t> named{owner.memory, true};

    // Matrix-tree cofactor by fraction-free elimination. For v <= 16
    // each minor has absolute value below 16^15 by the row-norm bound.
    // Products of two such minors and their difference fit signed 128.
    bool count(uint64_t& trees) noexcept {
      int64_t lap[16][16]{};
      for (size_t i = 0; i < v; ++i) {
        for (size_t j = 0; j < i; ++j) {
          if (!owner.work.take()) return false;
          const auto q = rows.rows[i] ^ rows.rows[j];
          if (__builtin_popcountll((q | (q >> 1)) & 0x5555555555555555ULL) != 1) continue;
          links[edges++] = {i, j};
          ++lap[i][i];
          ++lap[j][j];
          lap[i][j] = lap[j][i] = -1;
        }
      }
      int64_t divisor = 1;
      for (size_t k = 0; k + 1 < v; ++k) {
        if (lap[k][k] <= 0) return fail(owner.err, errc::invalid_graph, k, "invalid projection cofactor");
        for (size_t i = k + 1; i + 1 < v; ++i) {
          for (size_t j = k + 1; j + 1 < v; ++j) {
            if (!owner.work.take()) return false;
            const auto num = __int128_t(lap[i][j]) * lap[k][k] - __int128_t(lap[i][k]) * lap[k][j];
            if (num % divisor) return fail(owner.err, errc::invalid_graph, k, "nonintegral tree cofactor");
            lap[i][j] = int64_t(num / divisor);
          }
        }
        divisor = lap[k][k];
      }
      trees = uint64_t(divisor);
      return true;
    }

    bool record(const forest& f) noexcept {
      const auto n = owner.n, w = owner.words;
      if (!owner.work.take(v*w + n + v*v)) return false;
      for (auto& m : named) m = 0;
      for (size_t i = 0; i < n; ++i)
        named[size_t(rows.names_to_row[i])*w + i/64] |= uint64_t{1} << (i % 64);
      size_t order[16]{size_t(rows.names_to_row[n])}, parent[16]{}, end = 1;
      unsigned used = 1u << order[0];
      for (size_t k = 0; k < end; ++k) {
        const auto x = order[k];
        for (auto b = f.adj[x] & ~used; b; b &= b - 1) {
          const auto y = size_t(__builtin_ctz(b));
          used |= 1u << y;
          order[end++] = y;
          parent[y] = x;
        }
      }
      if (end != v) return fail(owner.err, errc::invalid_graph, end, "incomplete spanning tree");
      choice item{};
      while (end > 1) {
        const auto x = order[--end];
        const auto* key = named.data() + x*w;
        size_t size{};
        if (!owner.work.take(w)) return false;
        for (size_t j = 0; j < w; ++j) {
          named[parent[x]*w + j] |= key[j];
          size += size_t(__builtin_popcountll(key[j]));
        }
        if (size > 1 && size < n && !owner.intern(key, item.cuts[item.count++])) return false;
      }
      return owner.push(owner.options, item);
    }

    // Only forests are extended. Depth is bounded by the 15 accepted
    // edges, even when the Hamming graph contains many cycles.
    bool enumerate(size_t start, size_t missing, const forest& f) noexcept {
      if (!missing) return record(f);
      for (size_t i = start; i + missing <= edges; ++i) {
        if (!owner.work.take()) return false;
        const auto [a, b] = links[i];
        if (f.component[a] == f.component[b]) continue;
        forest next = f;
        const auto merged = next.component[a] | next.component[b];
        for (auto j = merged; j; j &= j - 1) next.component[__builtin_ctz(j)] = merged;
        next.adj[a] |= 1u << b;
        next.adj[b] |= 1u << a;
        if (!enumerate(i + 1, missing - 1, next)) return false;
      }
      return true;
    }

    bool generate(projection& report) noexcept {
      if (v > 16) return true;
      if (!count(report.trees)) return false;
      // Retain bridges alone above the cap. No partial family can imply
      // any extra clade or exclude any option of another projection.
      if (report.trees > 1024) return true;
      if (!owner.work.take(v*owner.words) || !named.resize(v*owner.words, owner.err)) return false;
      forest empty{};
      for (size_t i = 0; i < v; ++i) empty.component[i] = 1u << i;
      report.begin = owner.options.size();
      if (!enumerate(0, v - 1, empty)) return false;
      report.count = report.surviving = owner.options.size() - report.begin;
      return report.count == report.trees ||
             fail(owner.err, errc::invalid_graph, report.count, "spanning tree census mismatch");
    }
  };

  bool project(offer& row, size_t index, size_t side) noexcept {
    const auto number = 2*index + side;
    uint64_t sites[topology_block_sites_max]{};
    size_t width{};
    for (auto m = side ? row.right : row.left; m; m &= m - 1)
      sites[width++] = uint64_t(__builtin_ctzll(m)) + 1;
    topology_counted_block basis{memory};
    if (!project_topology_components(search.input, sites, width, memory, work, basis, err)) return false;
    if (basis.components != 1 || basis.row_components.size() != basis.rows.size())
      return fail(err, errc::unsupported, number, "projected graph is disconnected at the distinct-row floor");
    row.distinct[side] = basis.rows.size();
    topology_block_split_index indexer{memory};
    if (!append_topology_block_splits(number, width, basis, n, indexer, memory, work, err)) return false;
    for (auto v : indexer.splits) {
      size_t id{};
      if (!intern(indexer.masks.data() + v.side_offset, id)) return false;
      auto& c = cuts[id];
      if (c.seen != index + 1) ++row.cuts;
      c.seen = index + 1;
      if (index < 64) c.cover |= uint64_t{1} << index;
      if (!c.forced) ++row.gained;
      if (!force(id, number, 0)) return false;
    }
    projection item{basis.rows.size(), indexer.splits.size()};
    small_graph graph{*this, basis};
    return graph.generate(item) && push(blocks, item);
  }

  bool add(offer& row, size_t index) noexcept {
    if (!project(row, index, 0) || !project(row, index, 1)) return false;
    const auto value = row.distinct[0] + row.distinct[1] - 2;
    if (!index && search.job.opts.partitions) search.floor = value;
    if (value != search.floor) return fail(err, errc::invalid_graph, index, "unequal partition floors");
    row.cumulative = required.size() / words;
    return true;
  }

  size_t proposed{}, anchors{}, flips{}, added{};
  bool early{};
  struct pivot {
    size_t index{}, anchor{}, column{};
  };
  buffer<pivot> pivots{memory, true};

  bool probe(uint64_t left, size_t anchor, size_t column, size_t& index) noexcept {
    const auto m = search.key(left);
    auto& menu = search.menu;
    if (!work.take(menu.size() + 1)) return false;
    for (size_t j = 0; j < menu.size(); ++j)
      if (menu[j].left == m) {
        index = j;
        return true;
      }
    index = menu.size();
    if (index >= 64) return fail(err, errc::overflow, index, "pivot offer panel exceeds 64 rows");
    if (!push(menu, {m, search.full ^ m}) || !add(menu[index], index)) return false;
    if (column) {
      if (!push(pivots, {index, anchor, column})) return false;
      ++added;
    }
    // When this new row finishes a full cover, intersect the earlier
    // providers of each cut absent from it. A common provider is a partner.
    if (menu[index].cumulative == n - 2) {
      const auto bit = uint64_t{1} << index;
      auto partners = bit - 1;
      if (!work.take(cuts.size())) return false;
      for (auto c : cuts)
        if (c.seen && !(c.cover & bit)) partners &= c.cover;
      early = partners || menu[index].cuts == n - 2;
    }
    return true;
  }

  bool pivot_search() noexcept {
    auto pending = static_cast<buffer<offer>&&>(search.menu);
    proposed = pending.size();
    search.menu = buffer<offer>{memory, true};
    size_t best{};
    for (auto row : pending) {
      size_t index{};
      if (!probe(row.left, 0, 0, index)) return false;
      if (early) break;
      if (search.menu[index].cuts <= best || added >= 16) continue;
      best = search.menu[index].cuts;
      ++anchors;
      for (size_t j = 0; j < search.input.sites && added < 16; ++j) {
        const auto m = row.left ^ (uint64_t{1} << j);
        if (!search.legal(m)) continue;
        ++flips;
        uint64_t price{};
        if (!search.evaluate(m, price)) return false;
        if (price != search.floor) continue;
        size_t extra{};
        if (!probe(m, index, j + 1, extra)) return false;
        if (early) break;
      }
      if (early) break;
    }
    return true;
  }

  bool collect() noexcept {
    if (search.job.opts.pivot_partitions) {
      if (!pivot_search()) return false;
    } else {
      for (size_t j = 0; j < search.menu.size(); ++j)
        if (!add(search.menu[j], j)) return false;
    }
    bridge_count = required.size() / words;
    return true;
  }

  // On small menus, each bridge is covered by a bit set of offers.
  // Delete redundant supersets, take a greedy cover, then search smaller
  // covers. The core is an independent proposal for replay. It need only
  // preserve the bridge union, since callers reprice all projected options.
  buffer<uint64_t> clauses{memory, true};
  uint64_t core{};
  size_t visits{}, kept{};
  bool exact{true};

  bool selected(size_t i) const noexcept {
    return search.menu.size() > 64 || (core & (uint64_t{1} << i));
  }
  bool minimize(uint64_t picked, size_t depth) noexcept {
    if (depth >= kept) return true;
    if (visits == 30000) {
      exact = false;
      return true;
    }
    ++visits;
    uint64_t branch{}, disjoint{};
    size_t minimum = depth;
    for (auto clause : clauses) {
      if (!work.take()) return false;
      if (clause & picked) continue;
      if (!branch) branch = clause;
      if (!(clause & disjoint)) {
        disjoint |= clause;
        if (++minimum >= kept) return true;
      }
    }
    if (!branch) {
      core = picked;
      kept = depth;
      return true;
    }
    while (branch && exact) {
      const auto pivot = branch & (~branch + 1);
      if (!minimize(picked | pivot, depth + 1)) return false;
      branch ^= pivot;
    }
    return true;
  }
  bool compress() noexcept {
    if (search.menu.size() > 64) {
      exact = false;
      kept = search.menu.size();
      return true;
    }
    if (!bridge_count) {
      core = kept = 1;  // A floor still needs a nonempty partition list.
      return true;
    }
    for (size_t size = 1; size <= search.menu.size(); ++size) {
      if (!work.take(cuts.size())) return false;
      for (auto c : cuts) {
        if (!c.cover || size_t(__builtin_popcountll(c.cover)) != size) continue;
        bool implied = false;
        for (auto existing : clauses) {
          if (!work.take()) return false;
          if (!(existing & ~c.cover)) {
            implied = true;
            break;
          }
        }
        if (!implied && !push(clauses, c.cover)) return false;
      }
    }
    for (;;) {
      size_t support[64]{}, best{};
      for (auto clause : clauses) {
        if (!work.take(1 + uint64_t(__builtin_popcountll(clause)))) return false;
        if (core & clause) continue;
        for (auto bits = clause; bits; bits &= bits - 1) {
          const auto i = size_t(__builtin_ctzll(bits));
          if (++support[i] > support[best]) best = i;
        }
      }
      if (!support[best]) break;
      core |= uint64_t{1} << best;
      ++kept;
    }
    if (!minimize(0, 0) || !work.take(cuts.size())) return false;
    for (auto c : cuts)
      if (c.seen && !(c.cover & core))
        return fail(err, errc::invalid_graph, c.seen, "reduced menu lost a bridge");
    return true;
  }

  bool compatible(size_t a, const uint64_t* y, bool& ok) noexcept {
    if (!work.take(words)) return false;
    ++comparisons;
    const auto* x = mask(a);
    uint64_t common{}, left{}, right{};
    for (size_t j = 0; j < words; ++j) {
      common |= x[j] & y[j];
      left |= x[j] & ~y[j];
      right |= y[j] & ~x[j];
    }
    ok = !(common && left && right);
    return true;
  }
  bool support(const choice& x, const projection& b, bool& found) noexcept {
    found = false;
    for (size_t i = b.begin; i < b.begin + b.count; ++i) {
      if (!work.take()) return false;
      const auto& y = options[i];
      if (!y.live) continue;
      bool ok = true;
      for (size_t a = 0; ok && a < x.count; ++a)
        for (size_t j = 0; ok && j < y.count; ++j)
          if (!compatible(x.cuts[a], mask(y.cuts[j]), ok)) return false;
      if (ok) {
        found = true;
        return true;
      }
    }
    return true;
  }

  bool propagate() noexcept {
    // At equality one complete projected tree must survive in each
    // enumerated block. Filter against all compulsory clades. For small
    // panels require a compatible partner in every other complete block.
    arc = !options.empty() && options.size() <= 512;
    bool changed = true;
    while (changed) {
      changed = false;
      ++rounds;
      for (size_t i = 0; i < blocks.size(); ++i) {
        auto& b = blocks[i];
        if (!work.take() || !work.take(b.count)) return false;
        if (!b.count) continue;
        size_t first = SIZE_MAX;
        for (size_t k = b.begin; k < b.begin + b.count; ++k) {
          auto& x = options[k];
          if (!x.live) continue;
          bool ok = true;
          for (size_t a = 0; ok && a < x.count; ++a) {
            if (cuts[x.cuts[a]].forced) continue;
            for (size_t j = 0; ok && j < required.size(); j += words)
              if (!compatible(x.cuts[a], required.data() + j, ok)) return false;
          }
          if (arc)
            for (size_t j = 0; ok && j < blocks.size(); ++j) {
              if (!work.take()) return false;
              if (i != j && blocks[j].count && !support(x, blocks[j], ok)) return false;
            }
          if (ok) {
            first = k;
          } else {
            x.live = false;
            --b.surviving;
            ++rejected;
            changed = true;
          }
        }
        if (!b.surviving) return fail(err, errc::unsupported, i, "no compatible tight projection");
        const auto& sample = options[first];
        for (size_t j = 0; j < sample.count; ++j) {
          const auto id = sample.cuts[j];
          if (cuts[id].forced) continue;
          bool common = true;
          for (size_t k = b.begin; common && k < b.begin + b.count; ++k) {
            const auto& candidate = options[k];
            if (!work.take(candidate.count + 1)) return false;
            if (!candidate.live) continue;
            common = false;
            for (size_t t = 0; t < candidate.count; ++t) common |= candidate.cuts[t] == id;
          }
          if (common) {
            if (!force(id, i, rounds)) return false;
            ++b.extra;
            changed = true;
          }
        }
      }
    }
    return true;
  }
};

}  // namespace matsen::larch3::family_commands::partition_detail
