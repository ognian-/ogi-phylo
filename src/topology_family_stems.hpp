#pragma once

#include "topology_family_cross.hpp"
#include "topology_family_events.hpp"
#include "topology_family_priced.hpp"
#include "topology_family_probe.hpp"
#include "topology_family_regions.hpp"

namespace matsen::larch3::family_commands {

// A16 comparison only. The pool used by the earlier substitution proofs,
// and every retained alternative's mass and count bounds, are unchanged.
struct stem_panel {
  byte_sink probes{}, moments{}, conditions{};
  probe_trace trace{};
  size_t boxes{}, ids{}, questions{}, classes{}, equal{}, separated{}, unresolved{};
  size_t attempts{}, illegal{}, histograms{}, joint{}, squares{}, pooled{};
  uint64_t work{};
  size_t conditioned{}, admissible{}, tested{}, direct{}, reused{};
  uint64_t search_work{}, audit_work{};

  template <class F>
  bool extra(run& job, F solve) noexcept {
    if (!job.opts.condition_probes) return solve();
    trace.lazy = job.opts.lazy_probes;
    trace.any = job.opts.any_probe;
    return job.artifact("/stem-conditions.tsv", [&](byte_sink x) noexcept {
      conditions = x;
      return x.write("box\tpairs\tgate166\tmass\tdraws\tbad_prefix\tcharts\tlegal\tadmissible\t"
                     "direct\ttested\tfinal_legal\tfinal_admissible\tfinal_tested\t"
                     "moment_work\tsearch_work\t") &&
             (!trace.lazy || x.write("states\tedges\tlookups\tavailable\treads\tunions\ttests\tvalidations\t"
                                     "hits\tjoined\tmarker\tattempts\tfallback\tmenus\t")) &&
             x.write("order\tsuffix\n") && solve() && x.flush();
    });
  }

  template <class F>
  bool collect(run& job, F solve) noexcept {
    return job.artifact("/stem-probes.tsv", [&](byte_sink x) noexcept {
      probes = x;
      return job.artifact("/stem-moments.tsv", [&](byte_sink y) noexcept {
        moments = y;
        return x.write("box\tsupport636\tsupport166\tids\tfunctions\tminimum\ttrials\trejected\tprices\tclades\n") &&
               y.write("box\tleft\tright\tretained\tvarying\tpositive\tnegative\tsquare\tequal\n") &&
               extra(job, solve) && y.flush() && x.flush();
      });
    });
  }

  void report(json_writer& j) const noexcept {
    j.field("stem_boxes", boxes).field("stem_ids", ids).field("stem_functions", classes)
     .field("stem_questions", questions).field("stem_equal", equal).field("stem_separated", separated)
     .field("stem_unresolved", unresolved).field("stem_attempts", attempts).field("stem_illegal", illegal)
     .field("stem_histograms", histograms).field("stem_joint", joint).field("stem_squares", squares)
     .field("stem_extra_pairs", pooled).field("stem_work", work);
    if (conditioned) {
      j.field("stem_conditioned", conditioned);
      if (!trace.lazy) j.field("stem_admissible", admissible);
      j.field("stem_tested", tested);
      if (!trace.lazy) j.field("stem_direct", direct);
      j.field("stem_reused", reused).field("stem_search_work", search_work).field("stem_audit_work", audit_work);
    }
    if (trace.lazy)
      j.field("stem_probe_mode", trace.any ? "marker_with_lazy_fallback" : "lazy_first")
       .field("stem_order_counts", false);
  }

  template <class Partition>
  bool apply(Partition&, uint64_t) noexcept;
};

template <class Partition>
struct stem_test {
  Partition& p;
  uint64_t live;
  stem_panel& output;
  priced_extension& s{p.a.s};
  run& job{s.job};
  cross_panel& panel{p.a.panel};
  regional_cache& local{p.a.local};
  family_math& math{s.totals};
  topology_bound_meter& work{s.work};
  error& err{s.err};
  const size_t box{p.a.box}, width{s.width}, tips{s.input.leaves}, groups{panel.patterns.size()};
  static constexpr size_t limit = cross_panel::limit;
  static constexpr uint64_t bit(size_t k) noexcept { return uint64_t{1} << k; }
  bool invalid(const char* label) noexcept { return s.invalid(box, label); }

  // A coordinate is addressed by its canonical tip pattern. Recover the
  // exposed alphabet AFTER contracting the retained regions. A rare letter
  // inside a region may disappear from every retained response at its root.
  struct marginal {
    natural ways[16]{};
    uint16_t support{};    // raw masks, in the coordinates of the first column
    uint8_t encode[16]{}, decode[8]{};
    unsigned palette{};
  };
  struct pair_counts {
    size_t left{}, right{};
    natural ways[50]{};
  };
  buffer<marginal> data{job.memory, true};
  buffer<pair_counts> tables{job.memory, true};
  size_t index166{limit}, index636{limit};
  uint64_t same[limit]{};
  uint64_t mask[3]{};

  // The cut event is derived from price differences of retained pairs.
  // Never condition the moment audit or the earlier substitution tests.
  struct conditional_search {
    uint16_t support{UINT16_MAX};
    unsigned pairs{}, target{}, n{};
    uint64_t patterns{};
    size_t tail[probe_tail::limit]{}, success[probe_tail::limit]{};
    size_t charts{}, legal{}, admissible{}, direct{}, tested{};
    unsigned last_legal{}, last_admissible{}, last_tested{};
  } gate{};
  probe_work bill{};
  uint64_t start_work{work.used}, moment_work{}, search_work{};

  bool single(size_t i) noexcept {
    auto& d = data[i];
    const auto& g = panel.patterns[i];
    natural raw[16]{}, total{};
    if (!p.stem_distribution(g.site, raw, output.reused)) return false;
    ++output.histograms;
    for (unsigned m = 1; m < 16; ++m) {
      if (!raw[m].count) continue;
      d.support |= 1u << m;
      const auto x = g.bases[m];
      if (!x || d.ways[x].count) return invalid("inconsistent root alphabet");
      d.ways[x] = raw[m];
      if (!math.add(total, raw[m], total)) return false;
    }
    return p.a.equal(total, p.kept, "lost weighted attachment") &&
           (job.opts.condition_probes || palette(i));
  }

  bool palette(size_t i) noexcept {
    auto& d = data[i];
    if (d.palette) return true;
    const auto& g = panel.patterns[i];
    unsigned used{};
    if (!work.take(tips + 32)) return false;
    for (size_t t = 0; t < tips; ++t)
      if (!(mask[t / 64] & bit(t % 64))) used |= g.labels[t];
    for (const auto& part : p.parts) {
      const auto& e = local.entries[part.index];
      if (!work.take(e.count * 130)) return false;
      for (size_t j = e.begin; j < e.begin + e.count; ++j)
        if (local.rows[j].keep) used |= g.bases[local.root_mask(j, g.site - 1)];
    }
    for (unsigned m = 1; m <= 8; m <<= 1)
      if (used & m) {
        d.encode[m] = uint8_t(d.palette + 1);
        d.palette |= d.encode[m];
      }
    for (unsigned m = 1; m < 16; ++m) {
      d.encode[m] = d.encode[m & (m-1)] | d.encode[m & -m];
      if (!(m & ~used) && d.encode[m] < 8) d.decode[d.encode[m]] = uint8_t(m);
      if (d.ways[m].count && (m & ~used)) return invalid("root outside contracted palette");
    }
    return true;
  }

  // One joint distribution follows identical child and split choices at
  // both coordinates. Distinct question pairs can reuse the same table.
  template <size_t Slots>
  bool distribution(size_t i, size_t j, pair_counts& result) noexcept {
    constexpr unsigned radix = Slots == 50 ? 7 : 3;
    result.left = i;
    result.right = j;
    const auto& x = panel.patterns[i];
    const auto& y = panel.patterns[j];
    const auto& a = data[i];
    const auto& b = data[j];
    topology_bound_deviation observations[192]{};
    size_t count{};
    if (!work.take(tips)) return false;
    for (size_t t = 0; t < tips; ++t) {
      if (!x.labels[t] || (mask[t / 64] & bit(t % 64))) continue;
      auto& z = observations[count++];
      z.leaf = t;
      z.mask = uint8_t(radix * (a.encode[x.labels[t]] - 1) + b.encode[y.labels[t]]);
    }
    // A masked tip never reaches a free junction, its entire region
    // receives the joint response of one retained grammar node below.
    const topology_bound_column col{observations, count, 1};
    buffer<event_child<Slots>> children{job.memory, true};
    if (!children.resize(p.parts.size(), err)) return false;
    for (size_t k = 0; k < p.parts.size(); ++k) {
      const auto& part = p.parts[k];
      const auto& e = local.entries[part.index];
      auto& child = children[k];
      child.mask = part.mask;
      if (!work.take(Slots + e.count * 260)) return false;
      for (size_t v = e.begin; v < e.begin + e.count; ++v) {
        const auto& row = local.rows[v];
        if (!row.keep) continue;
        const auto m = a.encode[x.bases[local.root_mask(v, x.site - 1)]];
        const auto n = b.encode[y.bases[local.root_mask(v, y.site - 1)]];
        if (!m || m > 7 || !n || n > radix) return invalid("unsupported stem pair");
        child.ways[radix * (m-1) + n] += row.trees;
      }
    }
    event_cache<Slots> pair{job, math};
    natural ways[Slots]{};
    if (!pair.distribution({&col, 1, tips}, p.need(), p.avoid(), panel.cut, 1,
                           children.data(), children.size(), ways)) return false;
    ++output.joint;
    natural left[16]{}, right[16]{};
    for (unsigned k = 0; k < Slots - 1; ++k) {
      const auto u = a.decode[1 + k/radix], v = b.decode[1 + k%radix];
      const auto n = ways[k + 1];
      result.ways[k + 1] = n;
      if (!math.add(left[u], n, left[u]) || !math.add(right[v], n, right[v])) return false;
    }
    for (unsigned k = 0; k < 16; ++k)
      if (!p.a.equal(left[k], a.ways[k], "wrong left marginal") ||
          !p.a.equal(right[k], b.ways[k], "wrong right marginal")) return false;
    return true;
  }

  struct signed_sum { natural positive{}, negative{}; };

  bool accumulate(signed_sum& sum, int64_t value, natural trees) noexcept {
    if (!trees.count || !value) return true;
    natural k{}, contribution{};
    auto& dest = value < 0 ? sum.negative : sum.positive;
    return math.literal(value < 0 ? uint64_t(-value) : uint64_t(value), k) &&
           math.mul(k, trees, contribution) && math.add(dest, contribution, dest);
  }

  // Subtract the two exterior prices before taking moments. Constants
  // include every term that is constant on the true root support.
  bool compare(size_t l, size_t r, bool retained) noexcept {
    const auto a = panel.score(l), b = panel.score(r);
    if (a > 1'000'000'000 || b > 1'000'000'000) return invalid("stem price range");
    int64_t base = int64_t(a) - int64_t(b);
    int delta[limit][16]{};
    size_t used[limit]{}, n{};
    for (size_t i = 0; i < groups; ++i) {
      if (!work.take(16)) return false;
      if (!data[i].support) continue;
      bool constant = true;
      int first{};
      unsigned seen{};
      for (unsigned m = 1; m < 16; ++m) {
        if (!data[i].ways[m].count) continue;
        const auto d = delta[i][m] = panel.penalty(l, i, m) - panel.penalty(r, i, m);
        if (!seen++) first = d;
        else if (first != d) constant = false;
      }
      if (constant) base += first;
      else used[n++] = i;
    }
    signed_sum linear{}, square{};
    if (!accumulate(linear, base, p.kept) || !accumulate(square, base * base, p.kept)) return false;
    for (size_t k = 0; k < n; ++k) {
      const auto i = used[k];
      for (unsigned m = 1; m < 16; ++m) {
        const int64_t d = delta[i][m];
        const auto w = data[i].ways[m];
        if (!accumulate(linear, d, w) || !accumulate(square, d * (2 * base + d), w)) return false;
      }
    }
    int order{};
    if (!math.compare(linear.positive, linear.negative, order)) return false;
    // At 125 audit the full pool. Elsewhere only request pair histograms
    // when the first moment cancels. One varying term needs no pair table.
    bool evaluated = n <= 1 || !order || box == 125;
    for (size_t u = 0; evaluated && u < n; ++u) {
      for (size_t v = 0; v < u; ++v) {
        size_t i = used[u], j = used[v];
        if (job.opts.condition_probes && (!palette(i) || !palette(j))) return false;
        if (data[j].palette > data[i].palette || (data[j].palette == data[i].palette && j < i)) {
          i = used[v]; j = used[u];
        }
        if (data[i].palette > 7 || data[j].palette > 7) { evaluated = false; break; }
        const unsigned radix = data[j].palette > 3 ? 7 : 3;
        if (!work.take(tables.size() + 7 * radix)) return false;
        size_t k{};
        while (k < tables.size() && (tables[k].left != i || tables[k].right != j)) ++k;
        if (k == tables.size()) {
          pair_counts item{};
          if (!(radix == 3 ? distribution<22>(i, j, item) : distribution<50>(i, j, item)) ||
              !panel.push(tables, item)) return false;
        }
        for (size_t t = 0; t < 7 * radix; ++t) {
          const int64_t x = delta[i][data[i].decode[1 + t/radix]];
          const int64_t y = delta[j][data[j].decode[1 + t%radix]];
          if (!accumulate(square, 2 * x * y, tables[k].ways[t+1])) return false;
        }
      }
    }
    natural norm{};
    if (evaluated) {
      natural first{}, lhs{}, rhs{};
      int cmp{};
      if (!math.sub(square.positive, square.negative, norm) ||
          !(order < 0 ? math.sub(linear.negative, linear.positive, first)
                      : math.sub(linear.positive, linear.negative, first)) ||
          !math.mul(first, first, lhs) || !math.mul(p.kept, norm, rhs) ||
          !math.compare(lhs, rhs, cmp)) return false;
      if (cmp > 0) return invalid("inconsistent attachment moments");
      ++output.squares;
    }
    const bool equal = evaluated && !norm.count;
    if (job.opts.condition_probes && retained && !equal) {
      if (!work.take(n)) return false;
      for (size_t q = 0; q < n; ++q) gate.patterns |= bit(used[q]);
      if (n == 1 && used[0] == index166) {
        if (!work.take(16)) return false;
        uint16_t allowed{};
        for (unsigned m = 1; m < 16; ++m)
          if ((data[index166].support & bit(m)) && base + delta[index166][panel.patterns[index166].bases[m]])
            allowed |= bit(m);
        gate.support &= allowed;
        ++gate.pairs;
      }
    }
    if (retained && equal) {
      same[l] |= bit(r);
      same[r] |= bit(l);
      ++output.equal;
    }
    if (!retained) ++output.pooled;
    const auto x = output.moments;
    return write_uint(x, box) && s.number(x, l + 1) && s.number(x, r + 1) && s.number(x, retained)
        && s.number(x, n) && s.digits(x, linear.positive) && s.digits(x, linear.negative)
        && (evaluated ? s.digits(x, norm) : x.write("\t-")) && s.number(x, equal) && x.write("\n");
  }

  // Keep the symbolic hierarchy fixed across trials. Each selected block
  // is a leaf of the contracted tree and names a retained backpointer.
  struct vertex {
    uint64_t clade[3]{};
    uint8_t states[limit]{};
    size_t regional{SIZE_MAX}, left{}, right{};
  };
  struct block {
    size_t first{}, count{};
    bool hidden{};
  };
  family_math rng{job.memory, work, job.opts.max_limbs, 1500 + box, err};
  symbolic_result tree{job.memory};
  buffer<vertex> choices{job.memory, true}, nodes{job.memory, true};
  buffer<block> roles{job.memory, true};
  buffer<size_t> address{job.memory, true};
  buffer<uint64_t> named{job.memory, true};
  size_t end{}, root{}, attempts{}, illegal{};
  uint64_t prices[limit]{};
  bool found{};

  bool prepare() noexcept {
    const auto required = p.need();
    if (!symbolic(tips, &required, 1, {}, rng, job.memory, work, tree, err) ||
        !roles.resize(tree.regions.size(), err) || !nodes.resize(2*tips, err) ||
        !address.resize(tips + tree.regions.size(), err)) return false;
    if (!work.take(tips * (groups + 2))) return false;
    for (size_t t = 0; t < tips; ++t) {
      auto& v = nodes[t];
      v.clade[t / 64] = bit(t % 64);
      for (size_t g = 0; g < groups; ++g) v.states[g] = panel.patterns[g].labels[t];
      address[t] = t;
    }
    for (size_t r = 0; r < roles.size(); ++r) {
      auto& role = roles[r];
      const auto* key = tree.masks.data() + r * width;
      if (!work.take(width * (1 + p.parts.size() * 2))) return false;
      if (!p.a.subset(key, panel.cut)) { role.hidden = true; continue; }
      for (const auto& part : p.parts) {
        if (!p.a.subset(key, part.mask)) continue;
        if (!p.a.subset(part.mask, key)) { role.hidden = true; break; }
        const auto& e = local.entries[part.index];
        role.first = choices.size();
        if (!work.take(e.count)) return false;
        for (size_t i = e.begin; i < e.begin + e.count; ++i) {
          if (!local.rows[i].keep) continue;
          vertex v{};
          if (!work.take(width + 130 * groups)) return false;
          v.regional = i;
          __builtin_memcpy(v.clade, key, width * sizeof(uint64_t));
          for (size_t g = 0; g < groups; ++g) {
            const auto& column = panel.patterns[g];
            v.states[g] = column.bases[local.root_mask(i, column.site - 1)];
          }
          if (!panel.push(choices, v)) return false;
        }
        role.count = choices.size() - role.first;
        if (!role.count) return invalid("no retained regional root");
        break;
      }
    }
    return true;
  }

  static uint8_t join(uint8_t x, uint8_t y) noexcept {
    return (x & y) ? uint8_t(x & y) : uint8_t(x | y);
  }

  // At the cut finish a comb with carriers of a rare observed base.
  // The other trials draw binary resolutions without a target column.
  bool arrange(size_t* children, size_t count, size_t site) noexcept {
    for (size_t i = count; i > 1; --i) {
      size_t pick{};
      if (!rng.pick_index(i, pick)) return false;
      const auto old = children[pick];
      children[pick] = children[i-1];
      children[i-1] = old;
    }
    if (!site) return true;
    const auto& col = s.input.columns[site-1];
    if (!work.take(tips * 3 + count * (width + count) + col.size)) return false;
    unsigned freq[16]{}, rank[192]{};
    uint8_t bases[192]{};
    for (size_t t = 0; t < tips; ++t) bases[t] = col.reference_mask;
    for (size_t k = 0; k < col.size; ++k) bases[col.deviations[k].leaf] = col.deviations[k].mask;
    for (size_t t = 0; t < tips; ++t)
      if (panel.cut[t / 64] & bit(t % 64)) ++freq[bases[t]];
    for (size_t k = 0; k < count; ++k) {
      const auto id = children[k];
      const auto& v = nodes[id];
      unsigned priority = 193;
      for (size_t w = 0; w < width; ++w)
        for (auto bits = v.clade[w]; bits; bits &= bits-1) {
          const auto f = freq[bases[64*w + __builtin_ctzll(bits)]];
          if (f < priority) priority = f;
        }
      size_t j = k;
      while (j && rank[j-1] > priority) {
        rank[j] = rank[j-1];
        children[j] = children[j-1];
        --j;
      }
      rank[j] = priority;
      children[j] = id;
    }
    return true;
  }

  // Fix one legal prefix, varying a small suffix. Keep a carrier of the
  // ambiguous mask and two of the required singleton whenever possible.
  // Break ties by rare responses on coordinates that can change a price.
  bool choose_tail(size_t* order, size_t count) noexcept {
    const auto n = gate.n = unsigned(count > probe_tail::limit ? probe_tail::limit : count - 1);
    const auto active = __builtin_popcountll(gate.patterns);
    if (!work.take(active * (16 + 2 * count) + n * count)) return false;
    unsigned interest[192]{};
    for (auto bits = gate.patterns; bits; bits &= bits-1) {
      const auto g = __builtin_ctzll(bits);
      unsigned freq[16]{};
      for (size_t i = 0; i < count; ++i) ++freq[nodes[order[i]].states[g]];
      for (size_t i = 0; i < count; ++i) interest[i] += 1024 / freq[nodes[order[i]].states[g]];
    }
    for (unsigned j = 0; j < n; ++j) {
      const auto want = j == 0 ? 3u : j <= 2 ? gate.target : 0u;
      size_t pick = j;
      unsigned best{};
      for (size_t i = j; i < count; ++i) {
        const auto m = nodes[order[i]].states[index166];
        unsigned value = attempts % 3 == 1 ? interest[i] : 0;
        if (m & gate.target) value += 1u << 17;
        if (m == want) value += 1u << 18;
        if (value > best) { best = value; pick = i; }
      }
      const auto id = gate.tail[j] = order[pick];
      order[pick] = order[j];
      order[j] = id;
      const auto v = interest[pick];
      interest[pick] = interest[j];
      interest[j] = v;
    }
    return true;
  }

  // The current prefix is the cut minus the remaining disjoint children.
  // Read only the queried named bans. Exact membership includes the final
  // clade and is cached per draw, never per site or across boxes.
  bool permitted(unsigned remaining, bool& ok) noexcept {
    const auto bans = p.avoid();
    const auto count = __builtin_popcount(remaining);
    if (!work.take(width * (1 + count))) return false;
    bill.unions += count;
    uint64_t current[3]{};
    __builtin_memcpy(current, panel.cut, width * sizeof(uint64_t));
    for (auto bits = remaining; bits; bits &= bits-1) {
      const auto& part = nodes[gate.tail[__builtin_ctz(bits)]];
      for (size_t w = 0; w < width; ++w) current[w] ^= part.clade[w];
    }
    ok = true;
    for (size_t j = 0; j < bans.count; ++j) {
      ++bill.tests;
      if (!work.take(width)) return false;
      if (!__builtin_memcmp(current, bans.data + j * width, width * sizeof(uint64_t))) {
        ok = false;
        break;
      }
    }
    return true;
  }

  // Traverse successful suffixes in decreasing digit order. Full mode
  // counts orders. Lazy mode asks only if a continuation exists. The
  // optional marked shortcut tries exactly one checked order first.
  bool extend_tail(const probe_tail& chart, size_t prefix, unsigned rest, unsigned depth,
                   lazy_probe* lazy = nullptr, unsigned marked = probe_tail::limit) noexcept {
    const auto& left = nodes[prefix];
    const bool shortcut = marked < probe_tail::limit;
    if (!rest) {
      if (shortcut && left.states[index166] != gate.target) return true;
      if (left.states[index166] != gate.target ||
          __builtin_memcmp(left.clade, panel.cut, width * sizeof(uint64_t)))
        return invalid("wrong conditioned root");
      root = prefix;
      ++gate.tested;
      ++gate.last_tested;
      if (!lazy) ++gate.direct;
      return evaluate();
    }
    for (unsigned available = rest; available; ) {
      if (!work.take()) return false;
      const auto k = 31u - __builtin_clz(available);
      available ^= 1u << k;
      if (shortcut && k != marker_digit(marker_order[depth], marked)) continue;
      const unsigned next = rest ^ (1u << k);
      const auto id = gate.tail[k];
      const auto& right = nodes[id];
      const auto m = join(left.states[index166], right.states[index166]);
      if (lazy) {
        auto read = [&](unsigned r, bool& ok) noexcept { return permitted(r, ok); };
        bool ok{};
        if (!lazy->available(next, read, ok)) return false;
        if (!ok) continue;
        if (!shortcut && !lazy->possible(next, m, read, ok)) return false;
        if (!ok) continue;
        ++bill.joined;
      } else if (!chart.ways[next][m]) {
        gate.direct += chart.legal[next];
        continue;
      }
      if (!work.take(groups + 2 * width)) return false;
      if (!p.a.apart(left.clade, right.clade)) return invalid("overlapping stem suffix");
      auto& v = nodes[end];
      v.regional = SIZE_MAX;
      v.left = prefix;
      v.right = id;
      for (size_t w = 0; w < width; ++w) v.clade[w] = left.clade[w] | right.clade[w];
      for (size_t g = 0; g < groups; ++g) v.states[g] = join(left.states[g], right.states[g]);
      gate.success[depth] = id;
      const auto parent = end++;
      if (!extend_tail(chart, parent, next, depth+1, lazy, marked)) return false;
      if (found) return true;
      --end;
    }
    return true;
  }

  bool lazy_tail(const probe_tail& chart, size_t prefix, unsigned full, bool& legal) noexcept {
    const auto state = nodes[prefix].states[index166];
    if (!gate.n || gate.n > probe_tail::limit || !gate.target || gate.target > 3 || !state || state > 3)
      return invalid("invalid lazy probe target");
    for (unsigned j = 0; j < gate.n; ++j)
      if (!chart.label[j] || chart.label[j] > 3) return invalid("invalid lazy probe label");
    lazy_probe lazy{chart, gate.target, output.trace.failures, bill};
    auto read = [&](unsigned r, bool& ok) noexcept { return permitted(r, ok); };
    gate.last_tested = 0;
    ++gate.charts;
    if (!lazy.available(full, read, legal)) return false;
    if (!legal) return true;
    if (output.trace.any) {
      if (gate.n == probe_tail::limit) {
        for (unsigned i = 0; i < gate.n; ++i) {
          if (!work.take(width)) return false;
          ++bill.marker;
          const auto& node = nodes[gate.tail[i]];
          bool match = node.clade[0] == 0x80400000000ULL;
          for (size_t w = 1; w < width; ++w) match &= !node.clade[w];
          if (!match) continue;
          ++bill.attempts;
          if (!extend_tail(chart, prefix, full, 0, &lazy, i)) return false;
          if (found) return true;
          break;
        }
      }
      ++bill.fallback;
    }
    ++bill.menus;
    if (!lazy.possible(full, state, read, legal)) return false;
    return !legal || extend_tail(chart, prefix, full, 0, &lazy);
  }

  bool complete_tail(size_t prefix, bool& legal) noexcept {
    probe_tail chart{};
    const auto full = (1u << gate.n) - 1;
    const auto bans = p.avoid();
    for (unsigned j = 0; j < gate.n; ++j)
      chart.label[j] = nodes[gate.tail[j]].states[index166];
    if (output.trace.lazy) {
      const auto before = bill.logic();
      return work.take(2 * gate.n + 1) && lazy_tail(chart, prefix, full, legal) && work.take(bill.logic() - before);
    }
    if (!work.take((full + 1) * (width * (1 + gate.n + bans.count) + 4 * (gate.n + 1)))) return false;
    for (unsigned remaining = 0; remaining <= full; ++remaining) {
      uint64_t current[3]{};
      __builtin_memcpy(current, panel.cut, width * sizeof(uint64_t));
      for (auto bits = remaining; bits; bits &= bits-1) {
        const auto& part = nodes[gate.tail[__builtin_ctz(bits)]];
        for (size_t w = 0; w < width; ++w) current[w] ^= part.clade[w];
      }
      for (size_t j = 0; j < bans.count; ++j)
        if (!__builtin_memcmp(current, bans.data + width*j, width * sizeof(uint64_t))) {
          chart.blocked[remaining] = true;
          break;
        }
    }
    const auto base = nodes[prefix].states[index166];
    if (!chart.build(gate.n, gate.target) || !base || base > 3)
      return invalid("invalid binary probe chart");
    gate.last_legal = chart.legal[full];
    gate.last_admissible = chart.ways[full][base];
    gate.last_tested = 0;
    ++gate.charts;
    gate.legal += gate.last_legal;
    gate.admissible += gate.last_admissible;
    legal = gate.last_admissible != 0;
    if (!legal) {
      gate.direct += gate.last_legal;
      return true;
    }
    return extend_tail(chart, prefix, full, 0);
  }

  bool write_condition() noexcept {
    output.conditioned += bool(gate.target);
    output.admissible += gate.admissible;
    output.tested += gate.tested;
    output.direct += gate.direct;
    output.search_work += search_work;
    output.audit_work += moment_work;
    const auto x = output.conditions;
    const auto orders = [&](size_t n) noexcept { return output.trace.lazy ? x.write("\t-") : s.number(x, n); };
    const auto mass = gate.target ? data[index166].ways[gate.target] : natural{};
    if (!write_uint(x, box) || !s.number(x, gate.pairs) ||
        !s.number(x, gate.target ? gate.support : 0) || !s.digits(x, mass) ||
        !s.number(x, attempts) || !s.number(x, gate.target ? attempts - gate.charts : 0) ||
        !s.number(x, gate.charts) || !orders(gate.legal) ||
        !orders(gate.admissible) || !orders(gate.direct) ||
        !s.number(x, gate.tested) || !orders(gate.last_legal) ||
        !orders(gate.last_admissible) || !s.number(x, gate.last_tested) ||
        !s.number(x, moment_work) || !s.number(x, search_work)) return false;
    if (output.trace.lazy &&
        (!s.number(x, bill.states) || !s.number(x, bill.edges) || !s.number(x, bill.lookups) ||
         !s.number(x, bill.available) || !s.number(x, bill.reads) || !s.number(x, bill.unions) ||
         !s.number(x, bill.tests) || !s.number(x, bill.validations) || !s.number(x, bill.hits) ||
         !s.number(x, bill.joined) || !s.number(x, bill.marker) || !s.number(x, bill.attempts) ||
         !s.number(x, bill.fallback) || !s.number(x, bill.menus))) return false;
    if (!x.write("\t")) return false;
    if (!gate.target || !found) return x.write("-\t-\n");
    if (!work.take(gate.n * gate.n)) return false;
    for (unsigned j = 0; j < gate.n; ++j) {
      unsigned digit{};
      while (digit < gate.n && gate.tail[digit] != gate.success[j]) ++digit;
      if (digit == gate.n || !write_uint(x, digit)) return false;
    }
    if (!x.write("\t")) return false;
    for (unsigned j = 0; j < gate.n; ++j)
      if (!work.take(width) || (j && !x.write(",")) ||
          !write_mask(x, nodes[gate.success[j]].clade, width)) return false;
    return x.write("\n");
  }

  bool sample(size_t site, bool& legal) noexcept {
    end = tips;
    root = SIZE_MAX;
    for (size_t r = 0; r < roles.size(); ++r) {
      if (!work.take()) return false;
      const auto& role = roles[r];
      if (role.hidden) continue;
      if (role.count) {
        size_t k{};
        if (!rng.pick_index(role.count, k) || !work.take(groups + width)) return false;
        address[tips + r] = end;
        nodes[end++] = choices[role.first + k];
        continue;
      }
      const auto [b, m] = tree.regions[r];
      const auto* key = tree.masks.data() + width * r;
      const bool at_cut = p.a.subset(panel.cut, key);
      size_t order[192]{};
      if (m < 2 || m > tips || end + m - 1 > nodes.size()) return invalid("invalid witness hierarchy");
      if (!work.take(m + width)) return false;
      for (size_t k = 0; k < m; ++k) order[k] = address[tree.children[b+k]];
      if (!arrange(order, m, at_cut ? site : 0)) return false;
      if (at_cut && gate.target) {
        if (!choose_tail(order, m)) return false;
      }
      const auto stop = at_cut && gate.target ? gate.n + 1 : 1;
      for (size_t count = m; count > stop; --count) {
        size_t k = count - 2;
        if (!site && stop == 1 && !rng.pick_index(count - 1, k)) return false;
        const auto left = order[count-1], right = order[k];
        const auto& l = nodes[left];
        const auto& h = nodes[right];
        auto& next = nodes[end];
        next.left = left;
        next.right = right;
        next.regional = SIZE_MAX;
        if (!work.take(groups + width * (2 + p.avoid().count))) return false;
        if (!p.a.apart(l.clade, h.clade)) return invalid("overlapping stem children");
        for (size_t w = 0; w < width; ++w) next.clade[w] = l.clade[w] | h.clade[w];
        for (size_t j = 0; j < p.avoid().count; ++j)
          if (!__builtin_memcmp(p.avoid().data + width*j, next.clade, width*sizeof(uint64_t)))
            return true;
        for (size_t g = 0; g < groups; ++g) next.states[g] = join(l.states[g], h.states[g]);
        order[k] = end++;
      }
      if (stop > 1) return complete_tail(order[gate.n], legal);
      if (__builtin_memcmp(nodes[end-1].clade, key, width*sizeof(uint64_t)))
        return invalid("wrong witness junction");
      address[tips+r] = end-1;
      if (at_cut) { root = end-1; break; }
    }
    if (root == SIZE_MAX) return invalid("missing stem root");
    legal = true;
    return true;
  }

  bool name() noexcept {
    for (size_t t = tips; t < end; ++t) {
      const auto& v = nodes[t];
      if (v.regional != SIZE_MAX) {
        if (!local.representative(v.regional, named)) return false;
      } else if (!s.append(named, v.clade)) return false;
    }
    size_t count{};
    for (size_t w = 0; w < width; ++w) count += __builtin_popcountll(panel.cut[w]);
    if (named.size() != (count - 1) * width) return invalid("incomplete stem witness");
    // Score all stored columns, including the common additive charges.
    // The compressed calculation is used only to search for a separator.
    uint64_t raw[limit]{};
    size_t cursor[384]{};
    const auto first = size_t(__builtin_ctzll(live));
    for (auto bits = live; bits; bits &= bits-1) {
      const auto i = __builtin_ctzll(bits);
      raw[i] = panel.score(i);
    }
    for (size_t k = 0; k < s.input.sites; ++k) {
      if (!work.take()) return false;
      if (!panel.state(first, k)) continue;
      const auto& col = s.input.columns[k];
      uint8_t bases[384]{};
      const size_t query = job.opts.condition_probes ? 4 : 130;
      if (!work.take(end + col.size + query * p.parts.size() + __builtin_popcountll(live))) return false;
      for (size_t t = 0; t < tips; ++t) bases[t] = col.reference_mask;
      for (size_t j = 0; j < col.size; ++j) bases[col.deviations[j].leaf] = col.deviations[j].mask;
      for (size_t t = tips; t < end; ++t) {
        const auto& v = nodes[t];
        if (v.regional == SIZE_MAX) {
          bases[t] = join(bases[v.left], bases[v.right]);
        } else if (!job.opts.condition_probes) {
          bases[t] = local.root_mask(v.regional, k);
        } else {
          // Ordered scalar replay visits sites monotonically. Advance
          // once through this chart's variable columns. Invariant columns
          // use the first named observation already unpacked above.
          const auto& row = local.rows[v.regional];
          const auto& ch = local.charts[row.chart];
          auto& i = cursor[t];
          while (i < ch.variable && local.columns[ch.columns + i] < k) {
            if (!work.take()) return false;
            ++i;
          }
          bases[t] = i < ch.variable && local.columns[ch.columns + i] == k
                   ? local.states[local.nodes[row.node].states + i] : bases[ch.ranks[0]];
        }
      }
      for (auto bits = live; bits; bits &= bits-1) {
        const auto i = __builtin_ctzll(bits);
        raw[i] += !(panel.state(i, k) & bases[root]);
      }
    }
    for (auto bits = live; bits; bits &= bits-1) {
      const auto i = __builtin_ctzll(bits);
      if (prices[i] + raw[first] != raw[i] + prices[first]) return invalid("inconsistent stem prices");
    }
    __builtin_memcpy(prices, raw, sizeof(raw));
    return true;
  }

  bool evaluate() noexcept {
    bool separates = true;
    for (auto bits = live; bits; bits &= bits-1) {
      const auto i = size_t(__builtin_ctzll(bits));
      if (!work.take(groups + __builtin_popcountll(live))) return false;
      prices[i] = panel.score(i);
      for (size_t g = 0; g < groups; ++g)
        prices[i] += panel.penalty(i, g, nodes[root].states[g]);
      for (auto prior = live & (bit(i)-1); prior; prior &= prior-1) {
        const auto j = __builtin_ctzll(prior);
        if (prices[j] == prices[i]) separates &= bool(same[i] & bit(j));
        else if (same[i] & bit(j)) return invalid("separated an equal pair");
      }
    }
    found = separates;
    return true;
  }

  bool search() noexcept {
    constexpr size_t targets[]{166, 279, 735, 891, 1170, 1455, 1626, 1692};
    if (!prepare()) return false;
    while (attempts < 4096) {
      bool legal{};
      const auto site = attempts % 5 ? targets[attempts % 8] : 0;
      ++attempts;
      if (!sample(site, legal)) return false;
      if (!legal) { ++illegal; continue; }
      if (!gate.target && !evaluate()) return false;
      if (found) return name();
    }
    return true; // Search failure is an unresolved comparison, never equality.
  }

  bool run_test() noexcept {
    if (panel.order.size() > limit || !live || groups > limit) return invalid("invalid retained pool");
    if (!data.resize(groups, err)) return false;
    for (const auto& part : p.parts)
      for (size_t w = 0; w < width; ++w) mask[w] |= part.mask[w];
    const uint64_t menu = box == 125 ? (panel.order.size() == limit ? UINT64_MAX
                                          : bit(panel.order.size())-1) : live;
    for (size_t g = 0; g < groups; ++g) {
      const auto site = panel.patterns[g].site;
      if (site == 166) index166 = g;
      if (site == 636) index636 = g;
      bool use = site == 166 || site == 636;
      const auto first = __builtin_ctzll(menu);
      if (!work.take(panel.order.size() * 16)) return false;
      for (auto bits = menu; bits; bits &= bits-1)
        for (unsigned m = 1; m <= panel.patterns[g].palette; ++m)
          use |= panel.penalty(first, g, m) != panel.penalty(__builtin_ctzll(bits), g, m);
      if (use && !single(g)) return false;
    }
    if (index166 == limit || index636 == limit) return invalid("missing fixed stem probes");
    const auto before = output.equal;
    for (auto bits = menu; bits; bits &= bits-1) {
      const auto i = size_t(__builtin_ctzll(bits));
      same[i] |= bit(i);
      for (auto more = bits & (bits-1); more; more &= more-1) {
        const auto j = size_t(__builtin_ctzll(more));
        if (!compare(i, j, (live & bit(i)) && (live & bit(j)))) return false;
      }
    }
    size_t classes{};
    for (auto bits = live; bits; bits &= bits-1) {
      const auto i = __builtin_ctzll(bits);
      if (!(same[i] & (bit(i)-1))) ++classes;
    }
    moment_work = work.used - start_work;
    if (job.opts.condition_probes && gate.pairs && __builtin_popcount(gate.support) == 1 &&
        panel.patterns[index166].palette == 3)
      gate.target = panel.patterns[index166].bases[__builtin_ctz(gate.support)];
    if (classes > 1 && !search()) return false;
    search_work = work.used - start_work - moment_work;
    if (job.opts.condition_probes && !write_condition()) return false;
    const auto count = size_t(__builtin_popcountll(live));
    const auto pairs = count * (count - 1)/2;
    const auto unknown = classes > 1 && !found;
    ++output.boxes;
    output.ids += count;
    output.attempts += attempts;
    output.illegal += illegal;
    output.unresolved += unknown;
    if (!unknown) {
      output.classes += classes;
      output.questions += found;
      output.separated += pairs - (output.equal - before);
    }
    const auto x = output.probes;
    if (!write_uint(x, box) || !s.number(x, data[index636].support) || !s.number(x, data[index166].support) ||
        !x.write("\t")) return false;
    for (auto bits = live; bits; bits &= bits-1)
      if ((bits != live && !x.write(",")) || !write_uint(x, __builtin_ctzll(bits)+1)) return false;
    if (!(unknown ? x.write("\t-\t-") : s.number(x, classes) && s.number(x, found)) ||
        !s.number(x, attempts) || !s.number(x, illegal) || !x.write("\t")) return false;
    if (!found) return x.write("-\t-\n");
    for (auto bits = live; bits; bits &= bits-1)
      if ((bits != live && !x.write(",")) || !write_uint(x, prices[__builtin_ctzll(bits)])) return false;
    if (!x.write("\t")) return false;
    for (size_t k = 0; k < named.size(); k += width)
      if (!work.take(width) || (k && !x.write(",")) || !write_mask(x, named.data()+k, width)) return false;
    return x.write("\n");
  }
};

template <class Partition>
bool stem_panel::apply(Partition& p, uint64_t live) noexcept {
  auto& math = p.a.math;
  const auto mark = math.checkpoint(), start = p.a.work.used;
  stem_test<Partition> test{p, live, *this};
  if (!test.run_test() || !math.rewind(mark)) return false;
  work += p.a.work.used - start;
  return true;
}

}  // namespace matsen::larch3::family_commands
