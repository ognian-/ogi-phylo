#include "larch3_root.hpp"
#include "larch3_root_sheaf.hpp"

namespace matsen::larch3::root_detail {
namespace {
using panel = sheaf_bank::panel;
using quote = sheaf_bank::quote;
using wide = __int128_t;
constexpr size_t panel_limit = 128;
constexpr uint64_t ceiling = 10'000'000;
constexpr int64_t coefficient_limit = 1'000'000'000;
static_assert(feature_count == 28 && direct_features == 12);

bool same(lineage_id a, lineage_id b) noexcept { return a.hi == b.hi && a.lo == b.lo; }
uint64_t clip(wide x) noexcept { return x < 0 ? 0 : x > ceiling ? ceiling : static_cast<uint64_t>(x); }
wide magnitude(wide x) noexcept { return x < 0 ? -x : x; }

// The hard panel limit bounds lookup at eight comparisons per endpoint.
// The order of the unordered pairs and their orientation are immaterial.
size_t position(const buffer<right>& rights, uint64_t mark) noexcept {
  size_t lo{}, hi = rights.size();
  while (lo < hi) {
    const auto mid = (lo + hi) / 2;
    if (rights[mid].mark < mark) lo = mid + 1;
    else hi = mid;
  }
  return lo < rights.size() && rights[lo].mark == mark ? lo : rights.size();
}

bool assemble(problem& p, panel& current) noexcept {
  const size_t n = p.rights.size();
  if (n > panel_limit || (n && p.stats.baseline == none) || p.relations.size() > n*n/2)
    return p.invalid("invalid temporal panel size or baseline");
  current.baseline = p.stats.baseline;
  if (!p.work.take(n + n*n) || !current.contacts.resize(n, p.err) ||
      !current.cells.resize(n*n, p.err)) return false;
  for (size_t i = 0; i < n; ++i) {
    if (!p.work.take(1+i)) return false;
    const auto& r = p.rights[i];
    if (r.mark == none || (i && p.rights[i-1].mark >= r.mark) || r.single == none)
      return p.invalid("invalid temporal contact or order");
    auto& a = current.contacts[i];
    a.key = r.key;
    for (size_t j = 0; j < i; ++j) {
      auto& b = current.contacts[j];
      if (same(a.key,b.key)) a.ambiguous = b.ambiguous = true;
    }
  }
  for (const auto& q : p.relations) {
    if (!p.work.take(20)) return false;
    const auto a = position(p.rights, q.a), b = position(p.rights, q.b);
    if (a == n || b == n || a == b || q.ca == none || q.cb == none || q.cab == none ||
        current.cells[a*n+b].both != none) return p.invalid("invalid temporal pair probe");
    current.cells[a*n+b] = {q.ca, q.cb, q.cab};
    current.cells[b*n+a] = {q.cb, q.ca, q.cab};
    ++current.contacts[a].partners;
    ++current.contacts[b].partners;
  }
  return true;
}

struct field { wide d{}, g{}, h{}; };
field section(quote q, uint64_t baseline) noexcept {
  // Subtract in a signed wide type, before any clipping. The quantities
  // are mixed gain, conditional gain and advantage at the focal endpoint.
  return {wide{q.own} + q.other - baseline - q.both,
          wide{q.own} - q.both, wide{q.other} - q.both};
}

struct reductions {
  wide positive{}, negative{}, best{}, worst{};
  wide d_plus{}, d_minus{}, g_plus{}, g_minus{}, h_plus{}, h_minus{}, drift{};
  uint64_t shared{}, stable{}, rises{}, falls{}, flips{};

  static void split(wide x, wide& plus, wide& minus) noexcept {
    if (x > 0) plus += x;
    else minus -= x;
  }
  void observe(field z) noexcept {
    split(z.d, positive, negative);
    if (z.d > best) best = z.d;
    if (-z.d > worst) worst = -z.d;
  }
  void compare(field z, field old, bool focused) noexcept {
    ++shared;
    split(old.d, d_plus, d_minus);
    split(old.g, g_plus, g_minus);
    split(old.h, h_plus, h_minus);
    // The two restrictions are coordinate projections onto equal partner
    // lineages. This is the L1 norm of their sheaf coboundary on that edge.
    const auto delta = magnitude(z.d-old.d) + magnitude(z.g-old.g) + magnitude(z.h-old.h);
    drift += delta;
    stable += delta == 0;
    if (focused) {
      // Only after restricting both endpoints to the common partner
      // stalk. Missing observations cannot induce a zero crossing.
      rises += z.d > old.d;
      falls += z.d < old.d;
      flips += (z.d > 0 && old.d < 0) || (z.d < 0 && old.d > 0);
    }
  }
};

int64_t mean(int64_t x, int64_t n) noexcept { return n ? (1024*x)/n : 0; }

void predict(const temporal_model& model, right& r) noexcept {
  // Clipped features and the checked coefficient bound imply absolute
  // score <= 1e9 * (1 + 28 * 1e7), including the intercept.
  int64_t f[feature_count]{};
  r.value = model.weights[0];
  for (size_t i = 0; i < feature_count; ++i) {
    f[i] = static_cast<int64_t>(r.features[i]);
    r.value += model.weights[i+1] * f[i];
  }
  // An untrained comparator in 1/1024 gain units. Add present gains and
  // mean context effects. Penalize drift in the shared three-channel field.
  // Empty means contribute zero. Signed means truncate toward zero.
  r.temporal = 1024*(f[0]+f[2]+f[5]) + mean(f[1],f[3]) + mean(f[4],f[6]) +
      mean(f[8]-f[9],f[14]+f[15]) +
      mean(f[18]-f[19]+f[20]-f[21]+f[22]-f[23]-f[24],3*f[14]) +
      mean(f[26]-f[27],f[14]+f[16]);
}

void summarize(problem& p, size_t i, const reductions& q, sheaf_bank::contact& a,
               const sheaf_bank::contact* prior) noexcept {
  auto& r = p.rights[i];
  auto& f = r.features;
  const auto base = p.stats.baseline;
  // Current-only columns. Positive and negative parts are both unsigned.
  f[0] = clip(wide{base}-r.single);
  f[1] = clip(r.pair_sum);
  f[2] = clip(r.pair_best);
  f[3] = clip(r.pair_count);
  f[4] = clip(r.triple_sum);
  f[5] = clip(r.triple_best);
  f[6] = clip(r.triple_count);
  f[7] = r.cost == none ? ceiling : clip(wide{r.cost}-base);
  f[8] = clip(q.positive);
  f[9] = clip(q.negative);
  f[10] = clip(q.best);
  f[11] = clip(q.worst);

  // Previous section on the intersection. New and lost partners are
  // counted separately, never interpreted as an observed zero field.
  a.first_tick = prior ? prior->first_tick : p.cap.tick;
  f[12] = prior ? prior->seen : 0;
  f[13] = clip((wide{p.cap.tick}-a.first_tick)/1000);
  f[14] = q.shared;
  f[15] = a.partners - q.shared;
  f[16] = prior ? prior->partners - q.shared : 0;
  f[17] = q.shared ? clip(1024*(q.d_plus + q.d_minus)/q.shared) : 0;
  f[18] = clip(q.d_plus);
  f[19] = clip(q.d_minus);
  f[20] = clip(q.g_plus);
  f[21] = clip(q.g_minus);
  f[22] = clip(q.h_plus);
  f[23] = clip(q.h_minus);
  f[24] = clip(q.drift);
  f[25] = q.stable;
  f[26] = prior ? prior->positive : 0;
  f[27] = prior ? prior->negative : 0;
  r.motion = q.shared-q.stable;
  r.rises = q.rises;
  r.falls = q.falls;
  r.flips = q.flips;
  predict(p.cap.model, r);

  // The prediction sees the *previous* exponential means only. A gap
  // or ambiguous identity starts a fresh trajectory for this contact.
  a.seen = clip(f[12]+1);
  a.positive = prior ? (f[26]+f[8])/2 : f[8];
  a.negative = prior ? (f[27]+f[9])/2 : f[9];
}
} // namespace

bool transport(problem& p) noexcept {
  auto* bank = p.cap.sheaf;
  const auto* old = bank ? &bank->previous : nullptr;
  const size_t previous = old ? old->contacts.size() : 0;
  const size_t n = p.rights.size();
  if (!p.work.take(feature_count+1)) return false;
  for (const auto w : p.cap.model.weights)
    if (w < -coefficient_limit || w > coefficient_limit) return p.invalid("invalid temporal coefficient");
  panel current{bank ? bank->memory : p.memory, bank == nullptr};
  if (!assemble(p, current)) return false;
  // Graph sheaf on the path of successful panels. Each contact stalk
  // consists of the ordered triples indexed by its observed partners.
  // Match BOTH endpoints by lineage, never by position or local mark.
  size_t binding[panel_limit]{};
  for (size_t i = 0; i < n; ++i) {
    if (!p.work.take(previous+1)) return false;
    binding[i] = previous;
    const auto& a = current.contacts[i];
    if (a.ambiguous) continue;
    for (size_t j = 0; j < previous; ++j) {
      const auto& b = old->contacts[j];
      if (!b.ambiguous && same(a.key, b.key)) {
        binding[i] = j;
        break;
      }
    }
  }
  const bool focused = p.cap.focus != retain_focus::off;
  for (size_t i = 0; i < n; ++i) {
    if (!p.work.take(4*feature_count + (focused ? 28 : 20)*n)) return false;
    reductions q;
    for (size_t j = 0; j < n; ++j) {
      const auto now = current.cells[i*n+j];
      if (now.both == none) continue;
      const auto z = section(now, current.baseline);
      q.observe(z);
      if (binding[i] == previous || binding[j] == previous) continue;
      const auto before = old->cells[binding[i]*previous + binding[j]];
      if (before.both != none) q.compare(z, section(before, old->baseline), focused);
    }
    summarize(p, i, q, current.contacts[i],
              binding[i] == previous ? nullptr : &old->contacts[binding[i]]);
  }
  if (!p.work.take(0)) return false;
  if (bank) {
    bank->pending = static_cast<panel&&>(current);
    bank->ready = true;
    if (!bank->deferred) bank->finish(true);
  }
  return true;
}
} // namespace matsen::larch3::root_detail
