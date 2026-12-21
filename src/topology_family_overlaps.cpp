#include "topology_family_overlaps.hpp"

namespace matsen::larch3::family_commands {
namespace {

// Original event masks in one-based column order.  Use the narrow fourth
// event only after a strict replacement proves the implication in this box.
constexpr unsigned A = 1u << 1, AG = 1u << 5, AT = 1u << 9;
constexpr size_t sites[]{735, 891, 1170, 1692, 1455};
constexpr unsigned accept[]{A, AG, A | AT, A | AG, A};
constexpr uint64_t p = 0x10100000000000, q = 0x1000000000000000, r = 0x4000000;
constexpr unsigned edges[][2]{{0,1},{0,2},{0,3},{1,2},{1,3},{2,3}};

struct trial {
  overlap_analysis& a;
  size_t box, cls;
  symbolic_masks required, banned;
  const weighted_child* children;
  const size_t* ids;
  size_t n;
  run& job{a.job};
  family_math& math{a.math};
  buffer<weighted_child> local{job.memory, true};
  buffer<uint64_t> rows{job.memory, true};

  bool invalid(const char* label) noexcept {
    return fail(job.err, errc::invalid_graph, box, label);
  }

  bool equal(natural x, natural y) noexcept {
    int cmp;
    return math.compare(x, y, cmp) && (!cmp || invalid("overlap projection changed count"));
  }

  bool better(natural x, natural& y) noexcept {
    int cmp;
    if (!math.compare(x, y, cmp)) return false;
    if (cmp > 0) y = x;
    return true;
  }

  bool subtract_floor(natural x, natural y, natural& amount) noexcept {
    int cmp;
    if (!math.compare(x, y, cmp)) return false;
    amount = {};
    return cmp <= 0 || math.sub(x, y, amount);
  }

  // In addition to A14's cover, check that a target lacking E1..E3
  // needs A alone at 1455 to escape the same strictly cheaper rival.
  bool validate(const uint16_t* domains, int& gap) noexcept {
    auto& panel = a.panel;
    if (cls > panel.order.size() || cls < 3 || a.input.sites < sites[3]) return invalid("unknown target");
    gap = int(panel.score(cls - 1)) - int(panel.score(2));
    unsigned seen{};
    for (size_t g = 0; g < panel.patterns.size(); ++g) {
      if (!job.work.take(16)) return false;
      const auto& pattern = panel.patterns[g];
      unsigned domain = domains[g];
      for (size_t i = 0; i < 5; ++i) {
        if (i == 3 || sites[i] != pattern.site) continue;
        seen |= 1u << i;
        domain &= ~accept[i];
      }
      if (!domain) { gap = 0; return true; }
      int best = -1'000'001;
      for (; domain; domain &= domain - 1) {
        const auto m = pattern.bases[__builtin_ctz(domain)];
        const int saving = panel.penalty(2, g, m) - panel.penalty(cls - 1, g, m);
        if (saving > best) best = saving;
      }
      gap -= best;
    }
    constexpr unsigned required_tests = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 4);
    if (seen != required_tests || gap < 0) gap = 0;
    return true;
  }

  // Check that forcing a named unit directly beneath U preserves every
  // required clade and that its complement is not explicitly forbidden.
  bool placement(uint64_t tip, symbolic_masks& out) noexcept {
    const auto width = a.panel.width;
    if (width > 3 || !width || (a.cut[0] & tip) != tip) return true;
    uint64_t complement[3]{}, unit[3]{tip};
    bool present = __builtin_popcountll(tip) == 1;
    for (size_t w = 0; w < width; ++w) complement[w] = a.cut[w] ^ (w ? 0 : tip);
    for (size_t j = 0; j < required.count; ++j) {
      const auto* x = required.data + width * j;
      if (!job.work.take(width)) return false;
      if (!__builtin_memcmp(unit, x, 8 * width)) present = true;
      else if ((x[0] & tip) && __builtin_memcmp(a.cut, x, 8 * width)) return true;
    }
    if (!present) return true;
    for (size_t j = 0; j < banned.count; ++j) {
      if (!job.work.take(width)) return false;
      if (!__builtin_memcmp(banned.data + width * j, complement, 8 * width)) return true;
    }
    const size_t size = (required.count + 1) * width;
    if (!job.work.take(size) || !rows.resize(size, job.err)) return false;
    __builtin_memcpy(rows.data(), required.data, required.count * width * 8);
    __builtin_memcpy(rows.data() + required.count * width, complement, width * 8);
    out = {rows.data(), required.count + 1};
    return true;
  }

  // At P the two masks are AG and A. In the complementary subtree
  // every A tip at 735 carries T at 1170. This implies A -> T and
  // AG -> contains T at each binary join. Hence E1 implies E3 under P.
  bool implication() noexcept {
    if (__builtin_popcountll(p) != 2 || a.input.leaves > 192) return invalid("unknown event cut");
    uint8_t bases[2][192]{};
    for (unsigned k = 0; k < 2; ++k) {
      const auto& col = a.input.columns[sites[2 * k] - 1];
      if (!job.work.take(a.input.leaves + col.size)) return false;
      for (size_t i = 0; i < a.input.leaves; ++i) bases[k][i] = col.reference_mask;
      for (size_t i = 0; i < col.size; ++i) {
        if (col.deviations[i].leaf >= a.input.leaves) return invalid("unknown observation");
        bases[k][col.deviations[i].leaf] = col.deviations[i].mask;
      }
    }
    unsigned seen{};
    for (size_t i = 0; i < a.input.leaves; ++i) {
      if (!(a.cut[i / 64] >> (i % 64) & 1)) continue;
      const auto x = bases[0][i], y = bases[1][i];
      if (x != 1 && x != 4) return invalid("expected concrete A/G observation");
      if (i < 64 && (p >> i & 1)) {
        seen |= x;
        if (y != 1) return invalid("wrong 1170 mask at P");
      } else if (x == 1 && y != 8) return invalid("missing A to T implication");
    }
    return seen == 5 || invalid("wrong 735 mask at P");
  }

  bool single(symbolic_masks need, unsigned i, natural& total, natural& hit) noexcept {
    for (size_t j = 0; j < n; ++j) {
      if (!a.local.histogram(ids[j], sites[i] - 1, local[j].ways)) return false;
    }
    natural d[16]{};
    if (!a.counter.distribution(a.input, need, banned, a.cut, sites[i], local.data(), n, d))
      return false;
    total = hit = {};
    for (unsigned m = 1; m < 16; ++m)
      if (!math.add(total, d[m], total) ||
          ((accept[i] & (1u << m)) && !math.add(hit, d[m], hit))) return false;
    return true;
  }

  // Both queried columns have palette {A,G} on the cut. Values 1..3
  // encode A, G, AG respectively. A joint region realization contributes
  // its multiplicity only once, always to the pair from that same row.
  static unsigned base(unsigned m) noexcept {
    return m == 1 ? 1 : m == 4 ? 2 : m == 5 ? 3 : 0;
  }
  bool encode(unsigned x, unsigned y, uint8_t& out) noexcept {
    if (!base(x) || !base(y)) return invalid("expected binary A/G pair");
    out = uint8_t(3 * (base(x) - 1) + base(y));
    return true;
  }

  struct counts { natural total{}, left{}, right{}, both{}; };
  bool pair(symbolic_masks need, unsigned x, unsigned y, counts& out) noexcept {
    const size_t size = a.input.leaves;
    if (size > 192 || !job.work.take(size * 3)) return false;
    topology_bound_deviation observations[192]{};
    uint8_t labels[2][192]{};
    for (unsigned k = 0; k < 2; ++k) {
      const auto& col = a.input.columns[sites[k ? y : x] - 1];
      if (!job.work.take(col.size)) return false;
      for (size_t i = 0; i < size; ++i) labels[k][i] = col.reference_mask;
      for (size_t i = 0; i < col.size; ++i) {
        if (col.deviations[i].leaf >= size) return invalid("unknown observation");
        labels[k][col.deviations[i].leaf] = col.deviations[i].mask;
      }
    }
    size_t entries{};
    for (size_t i = 0; i < size; ++i) {
      if (!(a.cut[i / 64] >> (i % 64) & 1)) continue;
      auto& z = observations[entries++];
      z.leaf = i;
      if (!encode(labels[0][i], labels[1][i], z.mask)) return false;
    }
    const topology_bound_column joint{observations, entries, 1};
    for (size_t i = 0; i < n; ++i) {
      const auto& e = a.local.entries[ids[i]];
      auto& dist = local[i].ways;
      __builtin_memset(dist, 0, sizeof(dist));
      if (!job.work.take(16 + 260 * e.count)) return false;
      for (size_t j = e.begin; j < e.begin + e.count; ++j) {
        const auto& row = a.local.rows[j];
        if (!row.keep) continue;
        uint8_t m;
        if (!encode(a.local.root_mask(j, sites[x]-1), a.local.root_mask(j, sites[y]-1), m))
          return false;
        dist[m] += row.trees;
      }
    }
    natural d[16]{};
    if (!a.pairs.distribution({&joint, 1, size}, need, banned, a.cut, 1, local.data(), n, d))
      return false;
    constexpr unsigned raw[]{1, 4, 5};
    for (unsigned k = 0; k < 9; ++k) {
      const bool l = accept[x] & (1u << raw[k / 3]);
      const bool r = accept[y] & (1u << raw[k % 3]);
      const auto v = d[k + 1];
      if (!math.add(out.total, v, out.total) ||
          (l && !math.add(out.left, v, out.left)) || (r && !math.add(out.right, v, out.right)) ||
          (l && r && !math.add(out.both, v, out.both))) return false;
    }
    return true;
  }

  bool digits(natural value) noexcept {
    buffer<char> text{job.memory, true};
    return math.decimal(value, text) && a.sink.write("\t") && a.sink.write({text.data(), text.size()});
  }

  // A tree meeting k>0 event sets accounts for at most k-1 forest
  // edges. Lower bounds on individual intersections suffice.
  bool forest(natural (&edges_lb)[6], unsigned& chosen, natural& total) noexcept {
    unsigned used{}, components[]{0, 1, 2, 3};
    if (!job.work.take(36)) return false;
    for (unsigned step = 0; step < 6; ++step) {
      size_t pick = 6;
      for (size_t j = 0; j < 6; ++j) {
        if ((used & (1u << j)) || !edges_lb[j].count) continue;
        int cmp{};
        if (pick < 6 && !math.compare(edges_lb[j], edges_lb[pick], cmp)) return false;
        if (pick == 6 || cmp > 0) pick = j;
      }
      if (pick == 6) break;
      used |= 1u << pick;
      const auto x = components[edges[pick][0]], y = components[edges[pick][1]];
      if (x == y) continue;
      for (auto& c : components) if (c == x) c = y;
      chosen |= 1u << pick;
      if (!math.add(total, edges_lb[pick], total)) return false;
    }
    return true;
  }

  bool analyze(const uint16_t* domains, natural previous, natural& bound) noexcept {
    if (!job.work.take(n) || !local.resize(n, job.err)) return false;
    for (size_t j = 0; j < n; ++j) {
      if (ids[j] >= a.local.entries.size()) return invalid("unknown regional chart");
      local[j].mask = children[j].mask;
    }
    int gap{};
    if (!validate(domains, gap)) return false;
    counts w, x, y, xy, xw, yw;
    natural total{}, third{};
    if (!pair(required, 3, 4, w) || !pair(required, 0, 3, x) || !pair(required, 1, 3, y) ||
        !pair(required, 0, 1, xy) || !single(required, 2, total, third) ||
        !equal(w.total, total) || !equal(x.total, total) || !equal(y.total, total) ||
        !equal(xy.total, total) || !equal(x.right, w.left) || !equal(y.right, w.left) ||
        !equal(x.left, xy.left) || !equal(y.left, xy.right)) return false;
    // Rebuild the cover on this entire box starting with raw E4. A14's
    // earlier placement was subtracted in two boxes only. It must not be
    // charged a second time when replacing E4 by E4 intersected with W.
    natural raw{}, before{}, after{}, discount{}, lower[6]{};
    if (!math.add(x.left, y.left, raw) || !math.add(raw, third, raw) ||
        !math.add(raw, w.left, raw) || !math.sub(raw, previous, discount)) return false;
    lower[0] = xy.both;
    if (gap > 0) {
      if (!pair(required, 0, 4, xw) || !pair(required, 1, 4, yw) ||
          !equal(xw.total, total) || !equal(yw.total, total) ||
          !equal(xw.left, x.left) || !equal(yw.left, y.left) ||
          !equal(xw.right, w.right) || !equal(yw.right, w.right)) return false;
      natural loss{};
      if (!math.sub(w.left, w.both, loss) || !math.sub(raw, loss, before) ||
          !math.sub(x.left, xw.both, loss) || !subtract_floor(x.both, loss, lower[2]) ||
          !math.sub(y.left, yw.both, loss) || !subtract_floor(y.both, loss, lower[4])) return false;
    } else {
      before = raw;
      lower[2] = x.both;
      lower[4] = y.both;
    }
    // At P use the implication E1 -> E3 to count a subset of edge 13.
    symbolic_masks place{};
    if (!placement(p, place)) return false;
    if (place.count) {
      natural placed{};
      if (!implication() || !single(place, 0, placed, lower[1])) return false;
    }
    // With R immediately below U, verify E2 on every retained tree.
    // Count E4' on that restriction, obtaining a second lower bound
    // on edge 24. Use max, since these certificates can overlap.
    place = {};
    natural r_total{}, r_hit{}, q_total{}, q_three{}, q_loss{};
    if (!placement(r, place)) return false;
    if (place.count) {
      natural check{};
      counts limited;
      if (!single(place, 1, r_total, check) || !pair(place, 3, 4, limited) ||
          !equal(limited.total, r_total)) return false;
      int cmp{};
      if (!math.compare(r_total, check, cmp)) return false;
      if (!cmp) {
        r_hit = gap ? limited.both : limited.left;
        if (!better(r_hit, lower[4])) return false;
      }
    }
    // The third event is ternary. Instead of assuming independent
    // choices, restrict to a direct root child q and deduct all failures
    // of E4' in that placement from the exact placed E3 count.
    place = {};
    if (!placement(q, place)) return false;
    if (place.count) {
      counts limited;
      if (!single(place, 2, q_total, q_three) || !pair(place, 3, 4, limited) ||
          !equal(limited.total, q_total) ||
          !math.sub(q_total, gap ? limited.both : limited.left, q_loss) ||
          !subtract_floor(q_three, q_loss, lower[5])) return false;
    }
    unsigned selected{};
    natural deduct{};
    int order{};
    if (!forest(lower, selected, deduct) || !math.sub(before, deduct, after) ||
        !math.compare(previous, after, order)) return false;
    bound = order < 0 ? previous : after;
    auto sink = a.sink;
    if (!write_uint(sink, box) || !sink.write("\t") || !write_uint(sink, cls) ||
        !sink.write("\t") || !write_uint(sink, unsigned(gap)) ||
        !digits(total) || !digits(x.left) || !digits(y.left) || !digits(third) ||
        !digits(w.left) || !digits(w.both) || !digits(x.both) || !digits(y.both) ||
        !digits(xw.both) || !digits(yw.both) || !digits(r_total) || !digits(r_hit) ||
        !digits(q_total) || !digits(q_three) || !digits(q_loss)) return false;
    for (auto value : lower) if (!digits(value)) return false;
    return sink.write("\t") && write_uint(sink, selected) && digits(deduct) &&
           digits(previous) && digits(before) && digits(bound) && sink.write("\n");
  }
};

}  // namespace

bool overlap_analysis::header() noexcept {
  return sink.write("box\tclass\tgap\ttotal\te1\te2\te3\te4\te4w\te14\te24\te1w\te2w"
                    "\tr_total\tr_hit\tq_total\tq_three\tq_loss\tl12\tl13\tl14\tl23\tl24\tl34"
                    "\tforest\tdeduction\tprevious\tbefore\tupper\n");
}

bool overlap_analysis::apply(size_t box, size_t cls, symbolic_masks required,
                             symbolic_masks banned, const weighted_child* children,
                             const size_t* region_ids, size_t n, const uint16_t* domains,
                             natural previous_cover, natural& bound) noexcept {
  trial t{*this, box, cls, required, banned, children, region_ids, n};
  return t.analyze(domains, previous_cover, bound);
}

}  // namespace matsen::larch3::family_commands
