#include "topology_family_blocks.hpp"
#include "topology_family_interfaces.hpp"
#include "topology_family_regions.hpp"

namespace matsen::larch3::family_commands {
namespace {

struct block {
  size_t region, chart;
};

struct panel {
  priced_extension& e;
  run& job{e.job};
  topology_bound_meter& work{job.work};
  memory_budget& mem{job.memory};
  error& err{job.err};
  family_math& math{e.totals};
  const size_t words{e.width};
  regional_cache cache{job, e.input};
  interface_panel interfaces{e};
  symbolic_result hierarchy{mem};
  buffer<uint64_t> shared{mem}, extra{mem};
  buffer<block> cuts{mem};
  question_set menu{mem};
  buffer<size_t> probes{mem}, added{mem};
  buffer<uint8_t> focus{mem};
  natural candidates{}, upper{}, largest{}, final{}, final_cells{}, closure_upper{}, closure_cells{};
  size_t live{}, tested{}, priced{}, excluded{}, accepted{}, retained{};
  byte_sink boxes{}, responses{}, placements{}, exceptions{}, prices{}, repriced{}, closure{};

  bool same(const uint64_t* a, const uint64_t* b) const noexcept {
    return !__builtin_memcmp(a, b, words * sizeof(uint64_t));
  }

  bool subset(const uint64_t* a, const uint64_t* b) const noexcept {
    for (size_t w = 0; w < words; ++w)
      if (a[w] & ~b[w]) return false;
    return true;
  }

  bool contains(symbolic_masks list, const uint64_t* key, bool& found) noexcept {
    found = false;
    for (size_t j = 0; j < list.count; ++j) {
      if (!work.take(words)) return false;
      if (same(list.data + j * words, key)) {
        found = true;
        break;
      }
    }
    return true;
  }

  bool insert(buffer<uint64_t>& out, const uint64_t* key) noexcept {
    size_t i = out.size();
    while (i) {
      if (!work.take(words)) return false;
      size_t j = words;
      const auto* old = out.data() + i - words;
      while (j && old[j - 1] == key[j - 1]) --j;
      if (!j) return true;
      if (old[j - 1] < key[j - 1]) break;
      i -= words;
    }
    if (!e.append(out, key)) return false;
    for (size_t j = 0; i + words + j < out.size(); ++j) {
      if (!work.take()) return false;
      out[out.size() - 1 - j] = out[out.size() - 1 - words - j];
    }
    for (size_t j = 0; j < words; ++j) out[i + j] = key[j];
    return true;
  }

  bool priority() noexcept {
    if (!job.opts.priority) return true;
    string_view ids{job.opts.priority};
    if (!work.take(ids.size())) return false;
    for (;;) {
      const auto end = ids.find(',');
      const auto item = ids.substr(0, end);
      const auto slash = item.find('/');
      uint64_t site{}, states{};
      if (slash == string_view::npos || !slash || slash + 1 == item.size() ||
          item[0] == '0' || item[slash + 1] == '0' ||
          !ogi::parse_decimal_u64(item.substr(0, slash), site) ||
          !ogi::parse_decimal_u64(item.substr(slash + 1), states))
        return e.invalid(0, "expected block priority site/states");
      size_t i = 0;
      if (!work.take(menu.rows.size()) || !work.take(probes.size())) return false;
      for (; i < menu.rows.size(); ++i)
        if (menu.rows[i].site == site && menu.rows[i].states == states) break;
      if (i == menu.rows.size()) return e.invalid(site, "block priority outside question menu");
      for (auto k : probes)
        if (k == i) return e.invalid(site, "duplicate block priority");
      if (!probes.push(i, err)) return false;
      if (end == string_view::npos) break;
      ids = ids.substr(end + 1);
    }
    return true;
  }

  bool label(byte_sink s, const uint64_t* key, bool literal) noexcept {
    for (const auto& q : menu.rows) {
      if (!work.take(words)) return false;
      if (same(key, menu.masks.data() + q.begin))
        return write_uint(s, q.site) && s.write("/") && write_uint(s, q.states);
    }
    return literal ? s.write("0x") && write_mask(s, key, words) : s.write("-");
  }

  const uint64_t* mask(size_t i) const noexcept { return hierarchy.masks.data() + i * words; }

  // Common requirements license a single coherent rival for all boxes.
  // Box-specific decisions must still be applied to every counted shape.
  bool prepare(byte_sink out) noexcept {
    if (job.opts.if_better || e.seeds.roots.empty() || !words)
      return e.invalid(0, "block substitution needs an unconditional nonempty panel");
    if (!questions(e.input, e.state, e.base_required, e.base_forbidden, e.base, job.opts.max_limbs,
                   math, mem, work, menu, err) ||
        !priority() || !e.select(job.opts.local_focus, focus)) return false;
    const auto& seed = e.seeds.roots[0];
    for (size_t i = 0; i < seed.required; ++i) {
      const auto* key = e.seeds.masks.data() + seed.begin + i * words;
      bool found = true;
      for (const auto& r : e.seeds.roots) {
        const auto* first = r.required ? e.seeds.masks.data() + r.begin : nullptr;
        if (!work.take() || !contains({first, r.required}, key, found)) return false;
        if (!found) break;
      }
      if (found && !insert(shared, key)) return false;
    }
    const symbolic_masks common{shared.data(), shared.size() / words};
    if (!symbolic(e.input.leaves, &common, 1, {}, math, mem, work, hierarchy, err)) return false;
    if (hierarchy.regions.empty()) return e.invalid(0, "inconsistent block hierarchy");
    const auto root = hierarchy.regions[hierarchy.regions.size() - 1];
    if (!out.write("cut\ttips\tvarying\tprofiles\tshapes\tfunctions\twinning_functions\twinning_vectors\twinning_shapes\textra_requirements\n"))
      return false;
    for (size_t i = 0; i + 1 < hierarchy.regions.size(); ++i) {
      if (!work.take(words) || !work.take(root.count)) return false;
      bool child{};
      for (size_t j = root.begin; j < root.begin + root.count; ++j)
        child |= hierarchy.children[j] == hierarchy.tips + i;
      if (!child) continue;
      const auto* key = mask(i);
      size_t tips{};
      for (size_t w = 0; w < words; ++w) tips += __builtin_popcountll(key[w]);
      if (tips < 4 || tips > 16) continue;
      bool affordable = true;
      for (size_t j = 0; j <= i; ++j) {
        if (!work.take(words)) return false;
        if (hierarchy.regions[j].count > 10 && subset(mask(j), key)) affordable = false;
      }
      if (!affordable) continue;
      size_t id{};
      if (!cache.solve(common, {}, key, regional_mode::hierarchy, id) ||
          !work.take(cuts.size() + 1) || !cuts.push({i, id}, err)) return false;
      if (job.opts.interfaces && !interfaces.add(common, key)) return false;
      const auto& r = cache.entries[id];
      if (!write_mask(out, key, words) || !e.number(out, tips) || !e.number(out, r.variable) ||
          !e.number(out, r.count) || !e.number(out, r.total) || !e.number(out, r.functions) ||
          !e.number(out, r.winning_functions) || !e.number(out, r.winning_vectors) ||
          !e.number(out, r.kept) || !out.write("\t")) return false;
      buffer<uint64_t> forced{mem, true}, unique{mem, true};
      if (!cache.forced(id, forced)) return false;
      for (size_t j = 0; j < forced.size(); j += words) {
        const auto* x = forced.data() + j;
        bool found{};
        if (!contains(common, x, found) || (!found && (!insert(extra, x) || !insert(unique, x))))
          return false;
      }
      for (size_t j = 0; j < unique.size(); j += words)
        if ((j && !out.write(",")) || !label(out, unique.data() + j, true)) return false;
      if ((unique.empty() && !out.write("-")) || !out.write("\n")) return false;
    }
    return true;
  }

  // Independently count the disjoint pieces by each junction's legal
  // refinements. A ban crossing a required clade is automatically absent.
  // Every remaining ban belongs to a single piece or to the exterior.
  bool factors(size_t id, const profile_report& p, natural& bound) noexcept {
    buffer<natural> counts{mem, true};
    if (!work.take(cuts.size()) || !counts.resize(cuts.size(), err) || !math.one(bound))
      return false;
    for (auto& f : counts) if (!math.one(f)) return false;
    for (size_t i = 0; i < p.rows.size(); ++i) {
      natural* factor = &bound;
      for (size_t j = 0; j < cuts.size(); ++j) {
        if (!work.take(words)) return false;
        if (subset(p.masks.data() + words * i, mask(cuts[j].region))) {
          factor = &counts[j];
          break;
        }
      }
      if (!math.mul(*factor, p.rows[i].residual, *factor)) return false;
    }
    natural original = bound;
    for (size_t j = 0; j < cuts.size(); ++j) {
      size_t local{};
      if (!cache.solve(e.need(), e.avoid(), mask(cuts[j].region), regional_mode::match, local,
                       cuts[j].chart)) return false;
      const auto& r = cache.entries[local];
      natural before{}, after{};
      int cmp{};
      if (!math.literal(r.total, before) || !math.compare(before, counts[j], cmp)) return false;
      if (cmp || r.kept > r.total) return e.invalid(id, "wrong local block count");
      if (!math.mul(original, before, original) || !math.literal(r.kept, after) ||
          !math.mul(bound, after, bound)) return false;
    }
    int cmp{};
    if (!math.compare(original, p.residual, cmp)) return false;
    return !cmp || e.invalid(id, "wrong block product");
  }

  bool augment() noexcept {
    for (size_t j = 0; j < extra.size(); j += words) {
      bool found{};
      const auto* key = extra.data() + j;
      if (!contains(e.need(), key, found) || (!found && !e.append(e.required, key))) return false;
    }
    return true;
  }

  bool investigate(size_t box, size_t index) noexcept {
    const auto& q = menu.rows[index];
    const auto* key = menu.masks.data() + q.begin;
    bool found{};
    if (!contains(e.need(), key, found)) return false;
    if (found) return true;
    const auto start = math.checkpoint();
    const auto n = e.required.size(), m = e.forbidden.size();
    if (!contains(e.avoid(), key, found) || (!found && !e.append(e.forbidden, key))) return false;
    natural mass{}, remaining{};
    if (!e.intersect(n, mass)) return false;
    bool reject{};
    if (mass.count) {
      const auto need = e.need();
      symbolic_result tree{mem};
      profile_report p{mem};
      int cmp{};
      if (!symbolic(e.input.leaves, &need, 1, {}, math, mem, work, tree, err) ||
          !profile_hierarchy(e.input, tree, e.avoid(), math, mem, work, p, err) ||
          !math.compare(mass, p.residual, cmp)) return false;
      if (cmp) return e.invalid(box, "counterexample mass mismatch");
      if (!factors(box, p, remaining)) return false;
      ++tested;
      if (!write_uint(exceptions, box) || !e.number(exceptions, q.site) || !e.number(exceptions, q.states) ||
          !e.digits(exceptions, mass) || !e.digits(exceptions, remaining)) return false;
      if (remaining.count) {
        // Adding the newly necessary clades preserves every optimum in
        // this subdomain. A fresh price can rule out more of its trees.
        best_stats stats{};
        if (!augment() ||
            !price_best(e.input, e.ceiling, e.plan, e.price, e.state, e.need(), e.avoid(),
                        mem, work, prices, reject, err, stats) ||
            !e.number(exceptions, ++priced) || !e.number(exceptions, stats.winner) ||
            !e.number(exceptions, stats.numerator[stats.winner]) ||
            !e.number(exceptions, stats.denominator[stats.winner])) return false;
      } else if (!exceptions.write("\t-\t-\t-\t-")) return false;
      excluded += reject || !remaining.count;
      if (!e.number(exceptions, reject || !remaining.count) || !exceptions.write("\n")) return false;
    }
    if ((!remaining.count || reject) && !added.push(index, err)) return false;
    return e.required.resize(n, err) && e.forbidden.resize(m, err) && math.rewind(start);
  }

  // A joint survivor must satisfy *all* proved implications at once.
  // Recount their intersection on the original grammar rather than
  // subtracting possibly overlapping rejected subfamilies.
  bool close(size_t index, size_t box, bool dead, natural prior) noexcept {
    if (!write_uint(closure, box) || !closure.write("\t")) return false;
    for (size_t j = 0; j < added.size(); ++j) {
      const auto& q = menu.rows[added[j]];
      if (!work.take() || (j && !closure.write(",")) || !write_uint(closure, q.site) ||
          !closure.write("/") || !write_uint(closure, q.states)) return false;
    }
    if (added.empty() && !closure.write("-")) return false;
    natural mass{}, bound{}, cells{};
    if (!dead) {
      const auto n = e.required.size();
      for (auto k : added) {
        const auto* key = menu.masks.data() + menu.rows[k].begin;
        bool found{};
        if (!contains(e.need(), key, found) || (!found && !e.append(e.required, key))) return false;
      }
      if (!e.intersect(n, mass)) return false;
      if (mass.count) {
        symbolic_result tree{mem};
        const auto need = e.need();
        profile_report p{mem};
        int cmp{};
        if (!symbolic(e.input.leaves, &need, 1, {}, math, mem, work, tree, err) ||
            !profile_hierarchy(e.input, tree, e.avoid(), math, mem, work, p, err) ||
            !math.compare(p.residual, mass, cmp)) return false;
        if (cmp) return e.invalid(box, "closure mass mismatch");
        if (!factors(box, p, bound) || !math.compare(bound, prior, cmp)) return false;
        if (cmp > 0) return e.invalid(box, "closure gained optimum candidates");
        if (bound.count) {
          if (job.opts.interfaces && !interfaces.analyze(box, focus[index], menu, tree, p, bound))
            return false;
          ++retained;
          cells = p.max_cells;
          if (!math.add(closure_upper, bound, closure_upper) ||
              !math.compare(cells, closure_cells, cmp)) return false;
          if (cmp > 0) closure_cells = cells;
        }
      }
    }
    return e.digits(closure, mass) && e.digits(closure, bound) && e.digits(closure, cells) &&
           closure.write("\n");
  }

  bool diagnostic(size_t id, const symbolic_result&, const profile_report&) noexcept;

  bool filter(size_t index, natural& bound) noexcept {
    auto& seed = e.seeds.roots[index];
    if (!e.load(seed) || !e.intersect(e.required.size(), seed.mass)) return false;
    if (!seed.mass.count) return e.invalid(seed.leaf, "empty inherited block box");
    const auto need = e.need();
    symbolic_result tree{mem};
    profile_report p{mem};
    int cmp{};
    if (!symbolic(e.input.leaves, &need, 1, {}, math, mem, work, tree, err) ||
        !profile_hierarchy(e.input, tree, e.avoid(), math, mem, work, p, err) ||
        !math.compare(seed.mass, p.residual, cmp)) return false;
    if (cmp) return e.invalid(seed.leaf, "inconsistent inherited count");
    return factors(seed.leaf, p, bound) && (!focus[index] || diagnostic(seed.leaf, tree, p));
  }

  bool process(size_t index) noexcept {
    auto& seed = e.seeds.roots[index];
    natural bound{}, cells{};
    int cmp{};
    if (!filter(index, bound)) return false;
    added.clear();
    for (auto i : probes)
      if (!investigate(seed.leaf, i)) return false;
    bool rejected{};
    if (bound.count) {
      ++live;
      if (!augment()) return false;
      const auto all = e.need();
      symbolic_result reduced{mem};
      profile_report summary{mem};
      if (!symbolic(e.input.leaves, &all, 1, {}, math, mem, work, reduced, err) ||
          !profile_boxes(e.input, reduced, e.avoid(), math, mem, work, summary, err) ||
          !math.compare(summary.max_cells, largest, cmp)) return false;
      cells = summary.max_cells;
      if (cmp > 0) largest = cells;
      // Reprice every surviving box on all new requirements. A failed
      // price keeps the regional upper count unchanged.
      best_stats stats{};
      if (!price_best(e.input, e.ceiling, e.plan, e.price, e.state, e.need(), e.avoid(),
                      mem, work, prices, rejected, err, stats) ||
          !write_uint(repriced, seed.leaf) || !e.number(repriced, ++priced) || !e.number(repriced, stats.winner) ||
          !e.number(repriced, stats.numerator[stats.winner]) ||
          !e.number(repriced, stats.denominator[stats.winner]) || !e.number(repriced, rejected) ||
          !e.digits(repriced, rejected ? natural{} : bound) || !repriced.write("\n")) return false;
      if (!rejected) {
        ++accepted;
        if (!math.add(final, bound, final) || !math.compare(cells, final_cells, cmp)) return false;
        if (cmp > 0) final_cells = cells;
      }
    }
    return close(index, seed.leaf, rejected || !bound.count, bound) &&
           math.add(candidates, seed.mass, candidates) && math.add(upper, bound, upper) &&
           write_uint(boxes, seed.leaf) && e.digits(boxes, seed.mass) && e.digits(boxes, bound) &&
           e.digits(boxes, cells) && boxes.write("\n");
  }

  bool requirements(byte_sink out) noexcept {
    if (!out.write("mask\tquestion\topposing_boxes\tids\n")) return false;
    buffer<size_t> against{mem, true};
    if (!against.reserve(e.seeds.roots.size(), err)) return false;
    for (size_t i = 0; i < extra.size(); i += words) {
      const auto* key = extra.data() + i;
      against.clear();
      for (auto r : e.seeds.roots) {
        const auto mark = math.checkpoint();
        natural yes{};
        int cmp{};
        if (!e.load(r)) return false;
        const auto n = e.required.size();
        if (!e.append(e.required, key) || !e.intersect(n, yes) || !math.compare(yes, r.mass, cmp) ||
            !math.rewind(mark) || (cmp < 0 && !against.push(r.leaf, err))) return false;
        if (cmp > 0) return e.invalid(r.leaf, "opposing block count underflow");
      }
      if (!write_mask(out, key, words) || !out.write("\t") || !label(out, key, false) ||
          !e.number(out, against.size()) || !out.write("\t")) return false;
      for (size_t j = 0; j < against.size(); ++j)
        if (!work.take() || (j && !out.write(",")) || !write_uint(out, against[j])) return false;
      if ((against.empty() && !out.write("-")) || !out.write("\n")) return false;
    }
    return true;
  }

  bool solve() noexcept {
    if (!added.reserve(probes.size(), err) ||
        !boxes.write("box\tcandidates\tupper\tcells_after_requirements\n") ||
        !closure.write("box\tadded\tmass\tupper\tcells\n") ||
        !repriced.write("box\tproof\tmode\tnumerator\tdenominator\trejected\tupper\n") ||
        !exceptions.write("box\tsite\tstates\tcandidates\tupper\tproof\tmode\tnumerator\tdenominator\texcluded\n") ||
        !prices.write("record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n\tpacked_d\trejected\twork\tpacking\n") ||
        !responses.write("box\tcut\tscope\tfunctions\tcheapest_shapes\twinning_functions\twinning_vectors\twinning_shapes\n") ||
        !placements.write("box\tcut\tkind\tfirst\tsecond\trow\tban_hits\tscore\n")) return false;
    for (size_t i = 0; i < e.seeds.roots.size(); ++i)
      if (!process(i)) return false;
    if (!retained || !closure_upper.count) return e.invalid(0, "block filters excluded all optima");
    return boxes.write("total") && e.digits(boxes, candidates) && e.digits(boxes, upper) &&
           e.digits(boxes, largest) && boxes.write("\n");
  }

  bool tables(size_t i = 0) noexcept {
    const char* names[]{"/block-boxes.tsv", "/block-responses.tsv", "/block-placements.tsv",
                        "/block-counterexamples.tsv", "/block-prices.tsv", "/block-repriced.tsv",
                        "/block-closure.tsv", "/interfaces.tsv", "/interfaces-prices.tsv", "/interfaces-pairs.tsv"};
    byte_sink* sinks[]{&boxes, &responses, &placements, &exceptions, &prices, &repriced, &closure,
                          &interfaces.ledger, &interfaces.prices, &interfaces.pairs};
    if (i == (job.opts.interfaces ? 10 : 7)) return solve();
    return job.artifact(names[i], [&](byte_sink sink) noexcept {
      *sinks[i] = sink;
      return tables(i + 1);
    });
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> baseline{mem}, limit{mem}, cells{mem}, kept{mem}, last{mem}, closed{mem}, peak{mem};
    if (!math.decimal(candidates, baseline) || !math.decimal(upper, limit) ||
        !math.decimal(largest, cells) || !math.decimal(final, kept) ||
        !math.decimal(final_cells, last) || !math.decimal(closure_upper, closed) ||
        !math.decimal(closure_cells, peak)) return false;
    json_writer j{sink};
    return j.object().field("schema", "larch3.blocks.v1").field("source_sha256", job.pin)
        .field("premise_sha256", job.opts.extend).field("ceiling", e.ceiling)
        .field("priority", job.opts.priority ? job.opts.priority : "")
        .field("local_focus", job.opts.local_focus ? job.opts.local_focus : "")
        .field("boxes", e.seeds.roots.size()).field("remaining_boxes", live)
        .field("cuts", cuts.size()).field("requirements", extra.size() / words)
        .field("candidates", string_view{baseline.data(), baseline.size()})
        .field("optimal_upper", string_view{limit.data(), limit.size()})
        .field("max_cells", string_view{cells.data(), cells.size()})
        .field("opposing", tested).field("proofs", priced).field("excluded", excluded)
        .field("repriced_boxes", accepted).field("repriced_upper", string_view{kept.data(), kept.size()})
        .field("repriced_max_cells", string_view{last.data(), last.size()})
        .field("closure_boxes", retained).field("closure_upper", string_view{closed.data(), closed.size()})
        .field("closure_max_cells", string_view{peak.data(), peak.size()})
        .field("charts", cache.charts.size()).field("joins", cache.joins)
        .field("hits", cache.hits).end().finish_line();
  }
};

// Diagnostic for the largest-arity cut in a chosen box. Complete the other
// junctions as left combs in least-tip order, and vary which two neighbours
// are joined to the cut first. Every accepted placement is a full named
// tree. These observations distinguish responses and never exclude a tree.
struct placement {
  panel& p;
  const symbolic_result& tree;
  const profile_report& report;
  size_t box, wide, selected, slot, chosen;
  const auto& region() const noexcept { return tree.regions[wide]; }
  const uint64_t* cut() const noexcept { return tree.masks.data() + selected * tree.words; }
  topology_bound_meter& work{p.work};
  error& err{p.err};
  topology_bound_input input{p.e.input};
  size_t width{input.sites ? (input.sites - 1) / 16 + 1 : 1};
  buffer<uint64_t> masks{p.mem, true}, bases{p.mem, true}, outputs{p.mem, true};
  buffer<size_t> order{p.mem, true}, rows{p.mem, true};
  buffer<uint8_t> skip{p.mem, true};
  byte_sink sink{p.placements};

  bool prepare() noexcept {
    const auto& chart = p.cache.entries[chosen];
    for (size_t j = 0; j < chart.count; ++j) {
      const auto i = chart.begin + j;
      if (!work.take() || (p.cache.rows[i].keep &&
          ((rows.size() == rows.capacity() && !work.take(rows.size())) || !rows.push(i, err))))
        return false;
    }
    const size_t n = tree.tips + tree.regions.size();
    if (rows.empty() || !work.take(tree.regions.size()) || !skip.resize(tree.regions.size(), err) ||
        !work.take(region().count) || !order.reserve(region().count, err) ||
        !work.take(tree.words) || !masks.resize(tree.words, err)) return false;
    if (n + 1 > SIZE_MAX / width || rows.size() > SIZE_MAX / width)
      return fail(err, errc::overflow, box, "placement table overflow");
    if (!work.take((n + 1) * width) || !bases.resize((n + 1) * width, err) ||
        !work.take(rows.size() * width) || !outputs.resize(rows.size() * width, err)) return false;
    for (auto& x : bases) x = 0x1111111111111111ULL;
    for (auto& x : outputs) x = 0x1111111111111111ULL;
    for (size_t i = 0; i < skip.size(); ++i) {
      if (!work.take(tree.words)) return false;
      skip[i] = p.subset(tree.masks.data() + i * tree.words, cut());
    }
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& c = input.columns[s];
      const size_t shift = 4 * (s % 16);
      auto set = [&](uint64_t& field, unsigned state) noexcept {
        field = (field & ~(uint64_t{15} << shift)) | (uint64_t{state} << shift);
      };
      if (!work.take(tree.tips + 1) || !work.take(rows.size())) return false;
      size_t next{};
      for (size_t i = 0; i < tree.tips; ++i) {
        const auto m = next < c.size && c.deviations[next].leaf == i
                       ? c.deviations[next++].mask : c.reference_mask;
        set(bases[i * width + s / 16], m);
      }
      set(bases[n * width + s / 16], c.reference_mask);
      for (size_t i = 0; i < rows.size(); ++i)
        set(outputs[i * width + s / 16], p.cache.root_mask(rows[i], s));
    }
    return true;
  }

  size_t child(size_t i, size_t j) const noexcept {
    return i == wide ? order[j] : tree.children[tree.regions[i].begin + j];
  }

  // Check only intermediate unions. The hierarchy itself is already
  // admissible and each retained subtree respects its own internal bans.
  bool legal(bool& ok, size_t& hits) noexcept {
    hits = 0;
    for (size_t i = 0; i < tree.regions.size(); ++i) {
      if (!work.take()) return false;
      const auto n = tree.regions[i].count;
      if (skip[i] || n < 3) continue;
      if (!work.take(tree.words)) return false;
      for (auto& x : masks) x = 0;
      for (size_t j = 0; j + 1 < n; ++j) {
        if (!work.take(tree.words)) return false;
        const auto k = child(i, j);
        if (k < tree.tips) masks[k / 64] |= uint64_t{1} << (k % 64);
        else
          for (size_t w = 0; w < tree.words; ++w)
            masks[w] |= tree.masks[(k - tree.tips) * tree.words + w];
        bool banned{};
        if (j && !p.contains(p.e.avoid(), masks.data(), banned)) return false;
        hits += banned;
      }
    }
    ok = !hits;
    return true;
  }

  // Exactly one four-bit lane per original coordinate, including fixed
  // columns. Padding matches at every join. Charge the unary reference last.
  bool score(size_t k, uint64_t& value) noexcept {
    value = p.cache.rows[rows[k]].score;
    if (!work.take(width)) return false;
    __builtin_memcpy(bases.data() + (tree.tips + selected) * width, outputs.data() + k * width,
                     width * sizeof(uint64_t));
    auto combine = [&](size_t i, size_t j, size_t dest) noexcept {
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) {
        const auto a = bases[i * width + w], b = bases[j * width + w];
        const auto c = a & b;
        const auto miss = ~(c | (c >> 1) | (c >> 2) | (c >> 3)) & 0x1111111111111111ULL;
        value += __builtin_popcountll(miss);
        bases[dest * width + w] = c | ((a | b) & (15 * miss));
      }
      return true;
    };
    for (size_t i = 0; i < tree.regions.size(); ++i) {
      if (!work.take()) return false;
      if (skip[i]) continue;
      const auto dst = tree.tips + i;
      size_t left = child(i, 0);
      for (size_t j = 1; j < tree.regions[i].count; ++j) {
        if (!combine(left, child(i, j), dst)) return false;
        left = dst;
      }
    }
    const auto n = tree.tips + tree.regions.size();
    return combine(n - 1, n, n - 1);
  }

  bool arrange(bool first, size_t x, size_t y) noexcept {
    order.clear();
    auto add = [&](size_t i) noexcept { return order.push(tree.children[region().begin + i], err); };
    if (!work.take(region().count) || (first && !add(slot)) || !add(x) || !add(y)) return false;
    for (size_t i = 0; i < region().count; ++i)
      if (i != x && i != y && (!first || i != slot) && !add(i)) return false;
    return true;
  }

  bool emit(bool witness, size_t x, size_t y, size_t k, size_t hits) noexcept {
    uint64_t value{};
    return (hits || score(k, value)) && work.take(tree.words) && write_uint(sink, box) &&
           sink.write("\t") && write_mask(sink, cut(), tree.words) &&
           sink.write(witness ? "\tban" : "\tcontext") && p.e.number(sink, x) && p.e.number(sink, y) &&
           p.e.number(sink, rows[k] + 1) && p.e.number(sink, hits) &&
           (hits ? sink.write("\t-") : p.e.number(sink, value)) && sink.write("\n");
  }

  bool run() noexcept {
    if (!prepare()) return false;
    // A separating example for slots indistinguishable before bans.
    profile_report coarse{p.mem};
    if (!profile_boxes(input, tree, {}, p.math, p.mem, work, coarse, err)) return false;
    const auto [b, n] = region();
    for (size_t x = 0; x < n; ++x)
      for (size_t z = x + 1; z < n; ++z) {
        if (!work.take()) return false;
        if (coarse.group[b+x] != coarse.group[b+z] || report.group[b+x] == report.group[b+z]) continue;
        for (size_t y = 0; y < n; ++y) {
          if (y == x || y == z) continue;
          bool a{}, c{};
          size_t u{}, v{};
          if (!arrange(false, x, y) || !legal(a, u) || !arrange(false, z, y) || !legal(c, v)) return false;
          if (a == c) continue;
          if (!arrange(false, x, y) || !emit(true, x, y, 0, u) ||
              !arrange(false, z, y) || !emit(true, z, y, 0, v)) return false;
        }
      }
    for (size_t x = 0; x < n; ++x)
      for (size_t y = x + 1; y < n; ++y) {
        if (!work.take()) return false;
        if (x == slot || y == slot) continue;
        bool ok{};
        size_t hits{};
        if (!arrange(true, x, y) || !legal(ok, hits)) return false;
        if (ok)
          for (size_t k = 0; k < rows.size(); ++k)
            if (!emit(false, x, y, k, 0)) return false;
      }
    return true;
  }
};

bool panel::diagnostic(size_t id, const symbolic_result& tree, const profile_report& p) noexcept {
  size_t wide{}, selected{}, slot{}, largest_arity{};
  if (!work.take(tree.regions.size())) return false;
  for (size_t j = 0; j < tree.regions.size(); ++j)
    if (tree.regions[j].count > tree.regions[wide].count) wide = j;
  const auto [b, n] = tree.regions[wide];
  for (size_t j = 0; j < n; ++j) {
    if (!work.take()) return false;
    const auto child = tree.children[b+j];
    if (child < tree.tips) continue;
    const auto i = child - tree.tips;
    if (tree.regions[i].count <= largest_arity) continue;
    for (auto c : cuts) {
      if (!work.take(words)) return false;
      if (same(tree.masks.data() + i * words, mask(c.region))) {
        largest_arity = tree.regions[i].count;
        selected = i;
        slot = j;
        break;
      }
    }
  }
  if (!largest_arity) return e.invalid(id, "no eligible child at the selected block junction");
  const auto* key = tree.masks.data() + selected * words;
  size_t chart{};
  constexpr regional_mode modes[]{regional_mode::parent, regional_mode::palette, regional_mode::hierarchy};
  constexpr const char* labels[]{"parent", "observed", "hierarchy"};
  for (size_t i = 0; i < 3; ++i) {
    if (!cache.solve(e.need(), e.avoid(), key, modes[i], chart)) return false;
    const auto& r = cache.entries[chart];
    if (!work.take(words) || !write_uint(responses, id) || !responses.write("\t") ||
        !write_mask(responses, key, words) || !responses.write("\t") || !responses.write(labels[i]) ||
        !e.number(responses, r.functions) || !e.number(responses, r.cheap_trees) ||
        !e.number(responses, r.winning_functions) || !e.number(responses, r.winning_vectors) ||
        !e.number(responses, r.kept) || !responses.write("\n")) return false;
  }
  placement experiment{*this, tree, p, id, wide, selected, slot, chart};
  return experiment.run();
}

}  // namespace

bool blocks(priced_extension& e) noexcept {
  panel p{e};
  return e.job.artifact("/blocks.tsv", [&](byte_sink out) noexcept { return p.prepare(out); }) &&
         p.tables() &&
         e.job.artifact("/block-required.tsv", [&](byte_sink out) noexcept { return p.requirements(out); }) &&
         p.cache.write() &&
         (!e.job.opts.interfaces || e.job.artifact("/interfaces.json", [&](byte_sink out) noexcept {
            return p.interfaces.report(out);
          })) &&
         e.job.artifact("/blocks.json", [&](byte_sink out) noexcept { return p.report(out); });
}

bool amended(priced_extension& e, adaptive_inputs& out) noexcept {
  panel p{e};
  if (!out.roots.empty() || !out.masks.empty() || e.job.opts.local_focus || e.job.opts.priority ||
      e.ceiling != e.job.certificate_lower)
    return e.invalid(0, "expected unconditional regional sweep");
  if (!e.job.artifact("/blocks.tsv", [&](byte_sink s) noexcept { return p.prepare(s); })) return false;
  for (size_t i = 0; i < e.seeds.roots.size(); ++i) {
    natural bound{}, mass{};
    if (!p.filter(i, bound)) return false;
    if (!bound.count) continue;
    const auto id = e.seeds.roots[i].leaf;
    const auto n = e.required.size();
    int cmp{};
    if (!p.augment() || !e.intersect(n, mass) || !e.totals.compare(mass, bound, cmp)) return false;
    if (cmp < 0) return e.invalid(id, "amended hierarchy lost a regional survivor");
    if (!out.save(id, e.width, e.need(), e.avoid(), mass, e.work, e.err)) return false;
  }
  if (out.roots.empty()) return e.invalid(0, "amended hierarchy excluded all optima");
  return p.cache.write();
}

}  // namespace matsen::larch3::family_commands
