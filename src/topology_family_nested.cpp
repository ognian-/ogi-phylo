#include "topology_family_nested.hpp"

#include "topology_family_cross.hpp"
#include "topology_family_events.hpp"
#include "topology_family_overlaps.hpp"
#include "topology_family_marked.hpp"
#include "topology_family_junction.hpp"
#include "topology_family_regions.hpp"
#include "topology_family_stems.hpp"

namespace matsen::larch3::family_commands {
namespace {

// Frozen hypotheses of the d6 study. Every implication and dominance
// margin must be reconstructed on the actual receiving box.
constexpr uint64_t placement = 0x34108000000;
constexpr size_t sites[]{735, 891, 1170, 1692};
constexpr uint16_t accept[]{1u << 1, 1u << 5, (1u << 1) | (1u << 9), (1u << 1) | (1u << 5)};
enum stage { native, pooled, hierarchy, paired, combined, minimum, pilot, handoff,
             interiors, both, combined_regions, site166, events, placed, refined, stages, forest = stages, context, joint, exact_marks, extended };
constexpr const char* names[]{"native", "pooled", "hierarchy", "paired", "combined", "minimum",
                              "a13_pilot", "handoff", "regions_only", "native_regions",
                              "combined_regions", "site166", "events", "placement", "minimum_placement",
                              "overlap_forest", "conditional", "intersection", "exact_marks"};
static_assert(sizeof(names) / sizeof(*names) == extended);

struct box_record {
  size_t context{};
  natural trees{};
  uint64_t all{}, kept{};
};

struct analysis {
  priced_extension& s;
  run& job{s.job};
  const topology_bound_input input{s.input};
  memory_budget& memory{s.memory};
  topology_bound_meter& work{s.work};
  error& err{s.err};
  family_math& math{s.totals};
  const size_t width{s.width};
  conditional_cache outside{job};
  uint64_t cut[3]{};
  cross_panel panel{outside, input, cut, width};
  regional_cache local{job, input};
  weighted_events counter{job, math};
  overlap_analysis overlap{job, math, counter, local, panel, input, cut, {}};
  marked_panel marked{panel, local, math, s.ceiling};
  stem_panel stems{};
  byte_sink final_rows{}, distinctions{}, exact_rows{};
  size_t conclusion() const noexcept {
    if (job.opts.exact_marks) return exact_marks;
    return job.opts.distinguish ? (job.opts.overlaps ? joint : context) : job.opts.overlaps ? forest : refined;
  }
  bool enabled(size_t i) const noexcept {
    return i < stages || (i == forest && job.opts.overlaps) ||
           (i == context && job.opts.distinguish) || (i == joint && job.opts.overlaps && job.opts.distinguish) ||
           (i == exact_marks && job.opts.exact_marks);
  }
  buffer<box_record> records{memory};
  natural denominator{}, totals[extended]{};
  size_t boxes[extended]{};
  byte_sink regions{}, frequencies{}, replacements{};
  size_t box{};
  uint64_t occurrences{}, covers{};

  bool invalid(const char* label) noexcept { return s.invalid(box, label); }
  bool equal(natural x, natural y, const char* why) noexcept {
    int cmp{};
    return math.compare(x, y, cmp) && (!cmp || invalid(why));
  }
  bool subset(const uint64_t* x, const uint64_t* y) const noexcept {
    for (size_t w = 0; w < width; ++w)
      if (x[w] & ~y[w]) return false;
    return true;
  }
  bool apart(const uint64_t* x, const uint64_t* y) const noexcept {
    for (size_t w = 0; w < width; ++w)
      if (x[w] & y[w]) return false;
    return true;
  }

  // Rebuild A13 on terminal constraints, including masks and all ties.
  bool collect() noexcept {
    if (input.leaves > 192 || width > 3 || input.sites < sites[3] || input.sites > 1'000'000 ||
        s.seeds.roots.empty()) return invalid("expected d6 regional panel");
    outside.responses = true;
    if (!work.take(s.seeds.roots.size()) || !records.reserve(s.seeds.roots.size(), err)) return false;
    for (const auto& seed : s.seeds.roots) {
      box = seed.leaf;
      natural candidates{};
      if (!s.load(seed) || !s.intersect(s.required.size(), candidates) ||
          !math.add(denominator, candidates, denominator)) return false;
      conditional_cache::bounds limit{math, candidates};
      if (!outside.chart(input, s.need(), s.avoid(), box, {}, {}, {}, limit)) return false;
      if (limit.cut == SIZE_MAX || !limit.cut_count.count || !limit.kept)
        return invalid("no complementary junction at this cut");
      family_math scratch{memory, work, job.opts.max_limbs, 0, err};
      symbolic_result tree{memory};
      const auto required = s.need();
      if (!symbolic(input.leaves, &required, 1, {}, scratch, memory, work, tree, err)) return false;
      if (limit.cut >= tree.regions.size()) return invalid("missing required junction");
      const auto* key = tree.masks.data() + limit.cut * width;
      if (records.empty()) __builtin_memcpy(cut, key, width * sizeof(uint64_t));
      if (__builtin_memcmp(cut, key, width * sizeof(uint64_t))) return invalid("different junction cuts");
      const auto i = outside.context_id;
      if (!panel.collect(i, box, limit.kept) ||
          !records.push({i, limit.cut_count, limit.all, limit.kept}, err)) return false;
    }
    return panel.prepare();
  }

  struct region { const uint64_t* mask{}; size_t index{}; };
  struct partition {
    analysis& a;
    buffer<uint64_t> required{a.memory, true}, banned{a.memory, true};
    buffer<region> parts{a.memory, true};
    buffer<weighted_child> children{a.memory, true};
    natural all{}, kept{}, c166{};
    // Only the original filtered hierarchy can feed the stem audit. Keep
    // immutable arithmetic handles issued before that audit's checkpoint.
    // Temporary placement and unrestricted tests never write this cache.
    struct saved_histogram { size_t site{}; natural ways[16]{}; };
    saved_histogram saved[5]{};
    bool remember(size_t slot, size_t site, const natural (&freq)[16]) noexcept {
      if (!a.job.opts.condition_probes) return true;
      if (!a.work.take(16)) return false;
      saved[slot].site = site;
      __builtin_memcpy(saved[slot].ways, freq, sizeof(freq));
      return true;
    }
    bool stem_distribution(size_t site, natural (&out)[16], size_t& hits) noexcept {
      if (a.job.opts.condition_probes) {
        if (!a.work.take(5)) return false;
        for (const auto& entry : saved)
          if (entry.site == site) {
            if (!a.work.take(16)) return false;
            __builtin_memcpy(out, entry.ways, sizeof(out));
            ++hits;
            return true;
          }
      }
      return distribution(site, true, out);
    }
    bool placement_ready{};
    uint16_t support[cross_panel::limit]{};
    uint16_t root[cross_panel::limit]{};
    natural hits[2][4]{}, h[2]{}, cover[2]{}, reduced[2]{};
    symbolic_masks need() const noexcept { return {required.data(), required.size() / a.width}; }
    symbolic_masks avoid() const noexcept { return {banned.data(), banned.size() / a.width}; }

    bool project() noexcept {
      const auto width = a.width;
      const auto rows = a.s.need();
      for (size_t k = 0; k < rows.count; ++k) {
        const auto* x = rows.data + width * k;
        if (!a.work.take(width)) return false;
        if (a.subset(x, a.cut) && !a.s.append(required, x)) return false;
      }
      const auto bans = a.s.avoid();
      for (size_t i = 0; i < bans.count; ++i) {
        const auto* x = bans.data + width * i;
        if (!a.work.take(width)) return false;
        if (!a.subset(x, a.cut)) continue;
        bool crosses{};
        for (size_t k = 0; k < required.size(); k += width) {
          const auto* y = required.data() + k;
          if (!a.work.take(width * 3)) return false;
          crosses |= !a.apart(x, y) && !a.subset(x, y) && !a.subset(y, x);
        }
        if (!crosses && !a.s.append(banned, x)) return false;
      }
      return true;
    }

    bool select() noexcept {
      const auto width = a.width;
      const auto n = need().count;
      if (!a.work.take(n) || !parts.reserve(n, a.err) || !required.reserve((n + 1) * width, a.err)) return false;
      const auto rows = need();
      family_math scratch{a.memory, a.work, a.job.opts.max_limbs, 0, a.err};
      symbolic_result tree{a.memory};
      buffer<uint8_t> small{a.memory, true};
      if (!symbolic(a.input.leaves, &rows, 1, {}, scratch, a.memory, a.work, tree, a.err) ||
          !small.resize(tree.regions.size(), a.err)) return false;
      for (size_t r = 0; r + 1 < tree.regions.size(); ++r) {
        const auto [b, count] = tree.regions[r];
        bool ok = count <= 10;
        if (!a.work.take(count + width)) return false;
        for (size_t k = b; k < b + count; ++k) {
          const auto j = tree.children[k];
          if (j >= tree.tips && !small[j - tree.tips]) ok = false;
        }
        size_t tips{};
        const auto* m = tree.masks.data() + r * width;
        for (size_t w = 0; w < width; ++w) tips += __builtin_popcountll(m[w]);
        small[r] = ok && tips <= 16;
        if (!small[r] || tips < 3 || a.subset(a.cut, m)) continue;
        // A proper ancestor visited later replaces all its descendants.
        size_t keep{};
        for (auto part : parts) {
          if (!a.work.take(width)) return false;
          if (!a.subset(part.mask, m)) parts[keep++] = part;
        }
        if (!parts.resize(keep, a.err)) return false;
        size_t j{};
        for (; j < rows.count; ++j) {
          if (!a.work.take(width)) return false;
          if (a.subset(m, rows.data + j * width) && a.subset(rows.data + j * width, m)) break;
        }
        if (j == rows.count || !parts.push({rows.data + j * width, 0}, a.err)) return false;
      }
      if (!children.resize(parts.size(), a.err)) return false;
      const auto mode = a.job.opts.reroot ? regional_mode::hierarchy : regional_mode::palette;
      for (size_t i = 0; i < parts.size(); ++i) {
        auto& p = parts[i];
        if (!a.work.take(width * i)) return false;
        for (size_t j = 0; j < i; ++j)
          if (!a.apart(parts[j].mask, p.mask)) return a.invalid("overlapping replacements");
        if (!a.local.solve(a.s.need(), a.s.avoid(), p.mask, mode, p.index)) return false;
        children[i].mask = p.mask;
      }
      a.occurrences += parts.size();
      return true;
    }

    bool distribution(size_t site, bool filtered, natural (&out)[16], bool unrestricted = false) noexcept {
      if (filtered) {
        for (size_t i = 0; i < parts.size(); ++i) {
          auto& values = children[i].ways;
          __builtin_memset(values, 0, sizeof(values));
          if (!site) values[1] = a.local.entries[parts[i].index].kept;
          else if (!a.local.histogram(parts[i].index, site - 1, values)) return false;
        }
      }
      return a.counter.distribution(a.input, need(), unrestricted ? symbolic_masks{} : avoid(),
                                    a.cut, site, children.data(), filtered ? parts.size() : 0, out);
    }

    bool initialize(natural trees) noexcept {
      all = trees;
      if (!project() || !select()) return false;
      natural values[16]{};
      if (!distribution(0, true, values)) return false;
      kept = values[1];
      if (!kept.count) return a.invalid("empty regional family");
      natural x = all, y = kept;
      for (const auto& p : parts) {
        natural before{}, after{};
        const auto& e = a.local.entries[p.index];
        if (!a.math.literal(e.total, before) || !a.math.literal(e.kept, after) ||
            !a.math.mul(x, after, x) || !a.math.mul(y, before, y)) return false;
      }
      if (!a.equal(x, y, "regional factors disagree with contraction")) return false;
      if (!write_uint(a.regions, a.box)) return false;
      for (size_t field = 0; field < 3; ++field) {
        if (!a.regions.write("\t")) return false;
        for (size_t i = 0; i < parts.size(); ++i) {
          const auto& p = parts[i];
          const auto& e = a.local.entries[p.index];
          if ((i && !a.regions.write(",")) ||
              !(field ? write_uint(a.regions, field == 1 ? e.total : e.kept)
                      : write_mask(a.regions, p.mask, a.width))) return false;
        }
      }
      return a.s.digits(a.regions, all) && a.s.digits(a.regions, kept) && a.regions.write("\n");
    }

    // Relax bans only for domain tests. The weighted distribution on
    // this hierarchy supplies a mask iff some binary resolution realizes it.
    bool domains(uint16_t* out) noexcept {
      auto& patterns = a.panel.patterns;
      for (size_t i = 0; i < patterns.size(); ++i) {
        auto& p = patterns[i];
        natural freq[16]{};
        const auto mark = a.math.checkpoint();
        if (!distribution(p.site, false, freq, true)) return false;
        for (size_t m = 1; m < 16; ++m)
          if (freq[m].count) out[i] |= 1u << m;
        if (!a.math.rewind(mark) || !out[i]) return false;
      }
      return true;
    }

    bool compile() noexcept {
      if (!domains(root)) return false;
      for (size_t i = 0; i < a.panel.patterns.size(); ++i) {
        auto& p = a.panel.patterns[i];
        p.domain = 0;
        for (size_t m = 1; m < 16; ++m)
          if (root[i] & (1u << m)) p.domain |= 1u << p.bases[m];
      }
      natural freq[16]{};
      return distribution(166, true, freq) && sum(freq, 0xcccc, true, c166) && remember(0, 166, freq);
    }

    bool sum(const natural (&counts)[16], uint16_t mask, bool filtered, natural& out) noexcept {
      natural check{};
      for (size_t m = 1; m < 16; ++m) {
        if (!a.math.add(check, counts[m], check)) return false;
        if ((mask & (1u << m)) && !a.math.add(out, counts[m], out)) return false;
      }
      return a.equal(check, filtered ? kept : all, "incorrect root event histogram");
    }

    // For a fixed exterior the only variable charges are the stem
    // mismatches. Linearity gives their exact sum over one common interior
    // family without any independence assumption between columns.
    bool compare_prices() noexcept {
      if (a.box != 3 && a.box != 6) return true;
      auto& panel = a.panel;
      auto sink = a.distinctions;
      auto& math = a.math;
      const auto checkpoint = math.checkpoint();
      struct sample { natural ways[16]{}; };
      buffer<sample> data{a.memory, true};
      buffer<natural> prices{a.memory, true};
      if (!data.resize(panel.patterns.size(), a.err) || !prices.resize(panel.order.size(), a.err))
        return false;
      for (size_t g = 0; g < data.size(); ++g) {
        auto& f = data[g].ways;
        const auto& pattern = panel.patterns[g];
        natural total{};
        if (!distribution(pattern.site, true, f)) return false;
        for (size_t m = 1; m < 16; ++m)
          if (!math.add(total, f[m], total)) return false;
        if (!a.equal(total, kept, "inconsistent attachment histogram")) return false;
      }
      for (size_t i = 0; i < prices.size(); ++i) {
        natural k{};
        if (!math.literal(panel.score(i), k) || !math.mul(k, kept, prices[i])) return false;
        for (size_t g = 0; g < data.size(); ++g) {
          if (!a.work.take(16)) return false;
          const auto& p = panel.patterns[g];
          for (size_t m = 1; m < 16; ++m) {
            const auto v = data[g].ways[m];
            if (!v.count) continue;
            const auto loss = panel.penalty(i, g, p.bases[m]);
            natural cost{};
            if (!math.literal(uint64_t(loss), k) || !math.mul(k, v, cost) ||
                !math.add(prices[i], cost, prices[i])) return false;
          }
        }
      }
      for (size_t i = 0; i < prices.size(); ++i)
        for (size_t j = i + 1; j < prices.size(); ++j) {
          uint64_t lo = panel.score(i), hi = panel.score(i), offset = panel.score(j);
          size_t varying{};
          for (size_t g = 0; g < data.size(); ++g) {
            if (!a.work.take(16)) return false;
            const auto& p = panel.patterns[g];
            int low = 1'000'001, high = -1'000'001;
            for (size_t m = 1; m < 16; ++m) {
              if (!data[g].ways[m].count) continue;
              const int diff = panel.penalty(i, g, p.bases[m]) - panel.penalty(j, g, p.bases[m]);
              if (diff < low) low = diff;
              if (diff > high) high = diff;
            }
            if (low > high) return a.invalid("empty distinguishing domain");
            varying += low != high;
            if (low < 0) { offset += uint64_t(-low); hi += uint64_t(high - low); }
            else { lo += uint64_t(low); hi += uint64_t(high); }
          }
          int cmp{};
          if (!math.compare(prices[i], prices[j], cmp)) return false;
          const bool same = lo == offset && hi == offset;
          if (same && cmp) return a.invalid("inconsistent equality");
          const char* decision = same ? "equal" : (cmp || varying == 1) ? "separate" : "unresolved";
          // Both extrema are written relative to the same unsigned offset.
          if (!write_uint(sink, a.box) || !a.s.number(sink, i + 1) || !a.s.number(sink, j + 1) ||
              !a.s.number(sink, lo) || !a.s.number(sink, hi) || !a.s.number(sink, offset) ||
              !a.s.number(sink, varying) || !a.s.digits(sink, prices[i]) ||
              !a.s.digits(sink, prices[j]) || !sink.write("\t") || !sink.write(decision) ||
              !sink.write("\n")) return false;
        }
      return math.rewind(checkpoint);
    }

    bool original() const noexcept { return a.box == 4 || a.box == 7; }

    bool prepare_placement() noexcept {
      if (placement_ready) return true;
      if (original()) {
        // K must be required. Requiring its complement forces K to be an
        // immediate child. This extra clade cannot split a selected region.
        uint64_t k[3]{placement}, complement[3]{};
        bool present{};
        for (const auto& p : parts)
          if (a.subset(k, p.mask) && a.subset(p.mask, k)) present = true;
        if (!present) return a.invalid("missing placement block");
        for (size_t w = 0; w < a.width; ++w) complement[w] = a.cut[w] ^ k[w];
        const auto length = required.size();
        if (!a.s.append(required, complement) || !domains(support)) return false;
        for (unsigned i = 0; i < 2; ++i) {
          natural freq[16]{};
          if (!distribution(0, i, freq)) return false;
          h[i] = freq[1];
        }
        if (!required.resize(length, a.err)) return false;
      }
      for (unsigned i = original() ? 0u : 1u; i < 2; ++i) {
        for (size_t j = 0; j < 4; ++j) {
          natural freq[16]{};
          if (!distribution(sites[j], i, freq) || !sum(freq, accept[j], i, hits[i][j]) ||
              (i && !remember(j + 1, sites[j], freq)) ||
              !a.math.add(cover[i], hits[i][j], cover[i])) return false;
        }
        int cmp{};
        if (!a.math.compare(h[i], hits[i][3], cmp)) return false;
        if (cmp > 0) return a.invalid("invalid placement correction");
        if (!a.math.sub(cover[i], h[i], reduced[i])) return false;
      }
      placement_ready = true;
      return true;
    }

    // One coherent rival must win whenever the proposed covering events
    // fail. In the placed case H implies E4, so only E1..E3 may fail.
    bool prove(size_t i, size_t j, bool under_h, int& gap) noexcept {
      const auto& panel = a.panel;
      gap = int(panel.score(i)) - int(panel.score(j));
      unsigned tested{};
      for (size_t g = 0; g < panel.patterns.size(); ++g) {
        const auto& p = panel.patterns[g];
        unsigned domain = under_h ? support[g] : root[g];
        for (size_t k = 0; k < 4; ++k) {
          if (p.site != sites[k]) continue;
          ++tested;
          if (under_h && k == 3) {
            if (domain & ~accept[k]) return a.invalid("placement does not imply the fourth event");
          } else domain &= ~accept[k];
        }
        if (!domain || !a.work.take(16)) return false;
        int best = -1'000'001;
        for (; domain; domain &= domain - 1) {
          const auto m = p.bases[__builtin_ctz(domain)];
          const auto saving = panel.penalty(j, g, m) - panel.penalty(i, g, m);
          if (saving > best) best = saving;
        }
        gap -= best;
      }
      return (tested == 4 && gap > 0) || a.invalid("unproved four-event hypothesis");
    }

    bool frequency_table() noexcept {
      auto sink = a.frequencies;
      if (!write_uint(sink, a.box) || !a.s.digits(sink, c166)) return false;
      for (unsigned j = 0; j < 5; ++j) {
        if (placement_ready && (j < 4 || original())) {
          if (!a.s.digits(sink, j == 4 ? h[1] : hits[1][j])) return false;
        } else if (!sink.write("\t-")) return false;
      }
      return sink.write("\n");
    }
  };

  bool take_smaller(natural value, natural& bound) noexcept {
    int cmp{};
    if (!math.compare(value, bound, cmp)) return false;
    if (cmp < 0) bound = value;
    return true;
  }

  bool process(size_t index) noexcept {
    const auto& seed = s.seeds.roots[index];
    const auto& rec = records[index];
    box = seed.leaf;
    partition p{*this};
    if (!s.load(seed) || !p.initialize(rec.trees) || !p.compile()) return false;
    if (job.opts.distinguish && !p.compare_prices()) return false;
    uint64_t live{};
    natural bounds[extended]{};
    const auto add = [&](stage i, uint64_t weight, natural n) noexcept {
      natural k{}, contribution{};
      return math.literal(weight, k) && math.mul(k, n, contribution) &&
             math.add(bounds[i], contribution, bounds[i]);
    };
    if (!add(native, rec.kept, p.all) || !add(interiors, rec.all, p.kept) ||
        !add(both, rec.kept, p.kept)) return false;
    const auto& row = outside.junction_memo[rec.context];
    for (size_t j = row.first; j < row.first + row.size; ++j) {
      const auto& key = panel.unique[panel.compressed[j]];
      if (key.gap) continue;
      const auto i = key.id - 1;
      const auto w = outside.alternatives[j].ways;
      cross_panel::verdict v{};
      if (!panel.support(i, v) || !add(pooled, w, p.all) ||
          (!v.individual.margin && !add(hierarchy, w, p.all)) ||
          (!v.paired.margin && !add(paired, w, p.all))) return false;
      auto emit = [&](const cross_panel::restriction& r) noexcept {
        return s.number(replacements, r.rival + 1) && s.number(replacements, r.margin) &&
               s.number(replacements, r.left) && s.number(replacements, r.right);
      };
      if (!write_uint(replacements, box) || !s.number(replacements, key.id) ||
          !s.number(replacements, w) || !emit(v.individual) || !emit(v.paired) ||
          !emit(v.combined)) return false;
      if (v.combined.margin) {
        if (!replacements.write("\t0\t0\t0\t0\t0\n")) return false;
        continue;
      }
      if (v.individual.margin || v.paired.margin) return invalid("inconsistent combination");
      if (!add(combined, w, p.all) || !add(combined_regions, w, p.kept)) return false;
      natural best[]{p.all, p.kept};
      natural fixed = p.kept;
      bool checked166{};
      for (size_t g = 0; g < panel.patterns.size(); ++g) {
        const auto& pattern = panel.patterns[g];
        if (v.required[g] == pattern.domain) continue;
        uint16_t accepted{};
        for (size_t m = 1; m < 16; ++m)
          if (v.required[g] & (1u << pattern.bases[m])) accepted |= 1u << m;
        for (unsigned k = 0; k < 2; ++k) {
          natural freq[16]{}, amount{};
          if (!p.distribution(pattern.site, k, freq) || !p.sum(freq, accepted, k, amount) ||
              !take_smaller(amount, best[k])) return false;
          if (pattern.site == 166 && k && key.id <= 2) {
            if (!equal(amount, p.c166, "different site 166 restriction")) return false;
            fixed = amount;
            checked166 = !(accepted & ~0xccccu);
          }
        }
      }

      if (!add(minimum, w, best[0]) || !add(site166, w, fixed)) return false;
      natural candidate = best[0], previous = best[0], four = fixed, corrected = fixed;
      int gap{}, placed_gap{};
      if (key.id == 9 || key.id == 10) {
        if (!p.prepare_placement() || !p.prove(i, 2, false, gap)) return false;
        if (p.original()) {
          if (!p.prove(i, 2, true, placed_gap) || !take_smaller(p.cover[0], candidate) ||
              !take_smaller(p.reduced[0], previous) || !take_smaller(p.cover[1], four) ||
              !take_smaller(p.reduced[1], corrected)) return false;
        }
        if (!take_smaller(p.reduced[1], best[1])) return false;
        ++covers;
      }
      if (conclusion() != refined) {
        natural covered = best[1], tested = best[1], both_bounds = best[1], improved{};
        if (job.opts.witnesses) {
          if (i >= 64) return invalid("too many retained stem classes");
          live |= uint64_t{1} << i;
        }
        size_t ids[64]{};
        if (p.parts.size() > 64) return invalid("too many event regions");
        for (size_t k = 0; k < p.parts.size(); ++k) ids[k] = p.parts[k].index;
        if (job.opts.distinguish) {
          natural amount{};
          if (!marked.apply(box, key.id, p.need(), p.avoid(), ids, p.parts.size(), amount,
                            job.opts.exact_marks ? &improved : nullptr,
                            checked166 ? 1u : gap && placed_gap ? 4u : 0u) ||
              !take_smaller(amount, tested)) return false;
        }
        if (job.opts.overlaps && gap) {
          natural amount = p.reduced[1];
          if (!overlap.apply(box, key.id, p.need(), p.avoid(), p.children.data(), ids,
                             p.parts.size(), p.root, p.reduced[1], amount) ||
              !take_smaller(amount, covered)) return false;
        }
        // Compare upper bounds on the same interior, never multiply pass rates.
        if (!take_smaller(covered, both_bounds) || !take_smaller(tested, both_bounds) ||
            (job.opts.overlaps && !add(forest, w, covered)) ||
            (job.opts.distinguish && !add(context, w, tested)) ||
            (enabled(joint) && !add(joint, w, both_bounds)) ||
            !write_uint(final_rows, box) || !s.number(final_rows, key.id) ||
            !s.number(final_rows, w) || !s.digits(final_rows, best[1]) ||
            !s.digits(final_rows, covered) || !s.digits(final_rows, tested) ||
            !s.digits(final_rows, both_bounds) || !final_rows.write("\n")) return false;
        if (job.opts.exact_marks) {
          natural final = both_bounds;
          if (!take_smaller(improved, final) || !add(exact_marks, w, final) ||
              !write_uint(exact_rows, box) || !s.number(exact_rows, key.id) ||
              !s.number(exact_rows, w) || !s.digits(exact_rows, both_bounds) ||
              !s.digits(exact_rows, improved) || !s.digits(exact_rows, final) ||
              !exact_rows.write("\n")) return false;
        }
      }
      if (!add(pilot, w, candidate) || !add(handoff, w, previous) ||
          !add(events, w, four) || !add(placed, w, corrected) || !add(refined, w, best[1]) ||
          !s.number(replacements, gap ? 3 : 0) || !s.number(replacements, gap) ||
          !s.number(replacements, placed_gap) || !s.digits(replacements, best[0]) ||
          !s.digits(replacements, best[1]) || !replacements.write("\n")) return false;
    }
    // A witness identifies a function on this one retained interior.
    // Keep the earlier rival set, the named alternatives and all bounds.
    if (job.opts.witnesses && live && !stems.apply(p, live)) return false;
    for (size_t i = 0; i <= conclusion(); ++i) {
      if (!enabled(i)) continue;
      boxes[i] += bounds[i].count != 0;
      if (!math.add(totals[i], bounds[i], totals[i])) return false;
    }
    return p.frequency_table();
  }

  bool solve() noexcept {
    if (!regions.write("box\tregions\ttrees\tkept\tcut_trees\tcut_kept\n") ||
        !frequencies.write("box\t166\t735\t891\t1170\t1692\tH\n") ||
        !replacements.write("box\tclass\tways\thierarchy_rival\thierarchy_gap\thierarchy_patterns"
                            "\thierarchy_loss\tpaired_rival\tpaired_gap\tpaired_patterns\tpaired_loss"
                            "\tcombined_rival\tcombined_gap\tcombined_patterns\tcombined_loss\tcover_rival"
                            "\tcover_gap\tplacement_gap\tminimum\tretained\n")) return false;
    for (size_t i = 0; i < records.size(); ++i)
      if (!process(i)) return false;
    return regions.flush() && frequencies.flush() && replacements.flush() && local.write();
  }

  bool extra() noexcept {
    auto solve_all = [&]() noexcept {
      return marked.header() && (job.opts.witnesses ? stems.collect(job, [&]() noexcept { return solve(); })
                                                   : solve());
    };
    if (!job.opts.exact_marks) return solve_all();
    return job.artifact("/exact-marks.tsv", [&](byte_sink x) noexcept {
      marked.exact_sink = x;
      return job.artifact("/exact-bounds.tsv", [&](byte_sink y) noexcept {
        exact_rows = y;
        return y.write("box\tclass\tways\tintersection\texact\tbest\n") &&
               solve_all() && y.flush() && x.flush();
      });
    });
  }

  bool selected() noexcept {
    if (!job.opts.distinguish) return solve();
    return job.artifact("/distinguish.tsv", [&](byte_sink out) noexcept {
      marked.sink = out;
      return job.artifact("/stem-prices.tsv", [&](byte_sink x) noexcept {
        distinctions = x;
        return x.write("box\tleft\tright\tlo\thi\toffset\tvarying\tleft_sum\tright_sum\tdecision\n") &&
               extra() && x.flush() && out.flush();
      });
    });
  }

  bool extensions() noexcept {
    if (conclusion() == refined) return solve();
    return job.artifact("/refined.tsv", [&](byte_sink z) noexcept {
      final_rows = z;
      if (!z.write("box\tclass\tways\tprevious\tforest\tconditional\tintersection\n")) return false;
      if (job.opts.overlaps) {
        if (!job.artifact("/overlaps.tsv", [&](byte_sink out) noexcept {
              overlap.sink = out;
              return overlap.header() && selected() && out.flush();
            })) return false;
      } else if (!selected()) return false;
      return z.flush();
    });
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> mass{memory, true}, kept{memory, true};
    if (!math.decimal(denominator, mass) || !math.decimal(totals[conclusion()], kept)) return false;
    json_writer j{sink};
    j.object();
    if (conclusion() != refined) j.field("method", names[conclusion()]);
    if (job.opts.witnesses) stems.report(j);
    return j.field("schema", "larch3.regional-substitution.v1")
        .field("source_sha256", job.pin).field("premise_sha256", job.opts.extend)
        .field("scope", "unrestricted_optimum_count_upper")
        .field("score", s.ceiling).field("boxes", records.size()).field("reroot", job.opts.reroot)
        .field("regions", occurrences).field("charts", local.charts.size())
        .field("domain_views", local.entries.size()).field("pooled", panel.order.size())
        .field("patterns", panel.patterns.size()).field("covers", covers)
        .field("candidates", string_view{mass.data(), mass.size()})
        .field("upper", string_view{kept.data(), kept.size()}).end().finish_line();
  }

  bool execute() noexcept {
    if (!collect() || !job.artifact("/pool.tsv", [&](byte_sink out) noexcept { return panel.write(out); }))
      return false;
    if (!job.artifact("/regions.tsv", [&](byte_sink x) noexcept {
          regions = x;
          return job.artifact("/events.tsv", [&](byte_sink y) noexcept {
            frequencies = y;
            return job.artifact("/replacements.tsv", [&](byte_sink z) noexcept {
              replacements = z;
              return extensions();
            });
          });
        })) return false;
    if (!job.artifact("/uppers.tsv", [&](byte_sink sink) noexcept {
          if (!sink.write("method\tupper\tdenominator\tboxes\n")) return false;
          for (size_t i = 0; i <= conclusion(); ++i) {
            if (!enabled(i)) continue;
            int cmp{};
            if (!math.compare(totals[i], denominator, cmp)) return false;
            if (cmp > 0 || !totals[i].count) return invalid("inconsistent optimum count interval");
            if (!sink.write(names[i]) || !s.digits(sink, totals[i]) || !s.digits(sink, denominator) ||
                !s.number(sink, boxes[i]) || !sink.write("\n")) return false;
          }
          return sink.flush();
        })) return false;
    return job.artifact("/regions.json", [&](byte_sink sink) noexcept { return report(sink); });
  }
};
}  // namespace

bool nested(priced_extension& search) noexcept {
  analysis test{search};
  return test.execute();
}
}  // namespace matsen::larch3::family_commands
