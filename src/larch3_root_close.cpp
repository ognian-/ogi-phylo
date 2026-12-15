#include "larch3_root_close.hpp"

namespace matsen::larch3::root_detail {
closure_scope::~closure_scope() noexcept {
  // Shrinking these append-only buffers cannot allocate or fail, including
  // after a partial product, width or work stop. Counts remain metered.
  p.rows.resize(rows, p.err);
  p.masks.resize(masks, p.err);
  p.children.resize(children, p.err);
}

namespace {
bool index_closure(problem& p, expansion& x) noexcept {
  const auto hub = x.stats.pivot;
  if (&x.p != &p || !p.cap.forced || p.stats.baseline == none ||
      x.degree < 2 || x.degree > 3 || x.enabled.size() != p.stats.marks ||
      p.allow.size() != x.enabled.size() || hub >= x.enabled.size() || !x.enabled[hub] ||
      !x.active.empty() || !x.replies.empty() || x.stats.rows || x.stats.products)
    return p.invalid("invalid closure selection");
  if (!p.work.take(x.enabled.size())) return false;
  size_t count{};
  for (size_t i = 0; i < x.enabled.size(); ++i) {
    if (!x.enabled[i]) continue;
    if (x.enabled[i] != 1 || p.allow[i] != 1)
      return p.invalid("closure uses a contact outside the priced panel");
    ++count;
  }
  if (count != x.degree + 1) return p.invalid("closure anchor count differs from degree");
  // The forced chart retains every support separately. Its unmarked
  // prefixes are therefore complete and safe to share with an optional DP.
  return expansion_dependencies(p, x);
}
} // namespace

bool closure_chart(problem& p, expansion& x) noexcept {
  const auto start = p.work.spent;
  const bool indexed = index_closure(p, x);
  x.stats.index_work = p.work.spent - start;
  if (!indexed) return false;
  const auto split = p.work.spent;
  const bool ok = expanded_chart(p, x);
  x.stats.chart_work = p.work.spent - split;
  return ok;
}
} // namespace matsen::larch3::root_detail
