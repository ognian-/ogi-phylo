#include "larch3_root.hpp"
#include "larch3_root_rank_cost.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::root_detail {
namespace {
constexpr uint64_t limit = __UINT64_MAX__;
uint64_t add(uint64_t a, uint64_t b) noexcept { return a > limit-b ? limit : a+b; }
uint64_t multiply(uint64_t a, uint64_t b) noexcept { return a && b > limit/a ? limit : a*b; }
void raise(uint64_t& current, uint64_t x) noexcept { if (x > current) current = x; }

// Whole-root counts can exceed 2^64 even in a small DAG. Keep the leading
// 64 bits, rounding downward after each large operation. Counts below 2^64
// remain exact. Bit lengths above saturation are scale estimates only.
struct number {
  uint64_t high{}, shift{};
  uint64_t clipped() const noexcept { return shift ? limit : high; }
  uint64_t bits() const noexcept {
    return high ? add(shift, 64 - __builtin_clzll(high)) : 0;
  }
};

number sum(number a, number b) noexcept {
  if (a.shift < b.shift) return sum(b, a);
  const auto gap = a.shift - b.shift;
  if (gap >= 64) return a;
  const auto n = __uint128_t{a.high} + (b.high >> gap);
  if (n <= limit) return {static_cast<uint64_t>(n), a.shift};
  return {static_cast<uint64_t>(n >> 1), add(a.shift,1)};
}

number product(number a, number b) noexcept {
  if (!a.high || !b.high) return {};
  const auto n = __uint128_t{a.high} * b.high;
  const auto top = static_cast<uint64_t>(n >> 64);
  const auto drop = top ? 64 - __builtin_clzll(top) : 0;
  return {static_cast<uint64_t>(n >> drop), add(add(a.shift,b.shift), drop)};
}

// F_v(t) = product over slots of sum over their alternatives (v -> u)
// of t^[missing(v,u)] F_u(t). The slots partition disjoint named covers.
// Keep F_v(1) and the coefficients through degree four. No genomes,
// profiles or prices are read, and no contact set is materialized.
struct projection {
  number all{}, by_degree[5]{};
  uint64_t height{};

  void include(const projection& child, bool missing) noexcept {
    all = sum(all, child.all);
    for (size_t j = missing; j < 5; ++j)
      by_degree[j] = sum(by_degree[j], child.by_degree[j-missing]);
    raise(height, child.height);
  }
  void join(const projection& choices) noexcept {
    all = product(all, choices.all);
    // Descend to reuse the prefix in place.
    for (size_t k = 5; k; --k) {
      number n{};
      for (size_t j = 0; j < k; ++j)
        n = sum(n, product(by_degree[j], choices.by_degree[k-1-j]));
      by_degree[k-1] = n;
    }
    raise(height, add(choices.height,1));
  }
  number two() const noexcept { return sum(sum(by_degree[0], by_degree[1]), by_degree[2]); }
  number four() const noexcept { return sum(two(),sum(by_degree[3],by_degree[4])); }
};

bool fits(row_span span, size_t n) noexcept {
  return span.count && span.begin <= n && span.count <= n - span.begin;
}

bool measure(problem& p, rank_cost& r) noexcept {
  const size_t n = p.nodes.size();
  if (n != p.order.size() || p.roots.empty()) return p.invalid("incomplete structural rank input");
  buffer<projection> table{p.memory,true};
  if (!p.work.take(n) || !table.resize(n,p.err)) return false;
  for (const auto id : p.order) {
    if (!p.work.take(2)) return false;
    if (id >= n || table[id].all.high) return p.invalid("invalid structural rank order");
    const auto& node = p.nodes[id];
    projection value;
    value.all = value.by_degree[0] = {1};
    if (node.rank != none) {
      if (node.slots.count) return p.invalid("structural terminal has children");
      table[id] = value;
      continue;
    }
    if (!fits(node.slots,p.slots.size())) return p.invalid("empty structural partition");
    raise(r.max_arity,node.slots.count);
    uint64_t local = 1;
    for (size_t j = 0; j < node.slots.count; ++j) {
      if (!p.work.take(40)) return false; // 15 coefficient products and additions plus scalar work.
      const auto slot = p.slots[node.slots.begin+j];
      if (!fits(slot,p.alternatives.size())) return p.invalid("invalid structural slot range");
      ++r.slots;
      r.branching += slot.count > 1;
      raise(r.max_fan,slot.count);
      local = multiply(local,slot.count);
      projection pool;
      bool marked{};
      for (size_t i = 0; i < slot.count; ++i) {
        if (!p.work.take(8)) return false;
        const auto a = p.alternatives[slot.begin+i];
        if (a.child >= n || !table[a.child].all.high)
          return p.invalid("unavailable structural child");
        marked |= a.mark != none;
        pool.include(table[a.child],a.mark != none);
      }
      if (!pool.by_degree[0].high) return p.invalid("structural slot without observed child");
      r.marked_slots += marked;
      // Exchange shares one response frontier across all partitions of a
      // named cover. Every non-root cover occurs as an entire slot pool.
      raise(r.exchange_width,pool.all.clipped());
      value.join(pool);
    }
    if (!p.work.take(18)) return false;
    const auto observed = value.by_degree[0].clipped();
    const auto degree2 = value.two().clipped();
    const auto wide = value.four().clipped();
    const auto unrestricted = value.all.clipped();
    r.observed_products = add(r.observed_products,observed);
    r.degree2_products = add(r.degree2_products,degree2);
    r.wide_products = add(r.wide_products,wide);
    r.exchange_products = add(r.exchange_products,unrestricted);
    raise(r.observed_width,observed);
    raise(r.degree2_width,degree2);
    raise(r.wide_width,wide);
    // Compare the pre-stabilization threshold under two assumptions:
    // one surviving reply per child rule, or every child derivation.
    r.local_products = add(r.local_products,local);
    r.local_wide += local > 128;
    r.exchange_wide += unrestricted > 128;
    table[id] = value;
  }
  projection root;
  for (const auto id : p.roots) {
    if (!p.work.take(8)) return false;
    if (id >= n || !table[id].all.high) return p.invalid("invalid structural root");
    root.include(table[id],false);
  }
  if (!p.work.take(12)) return false;
  raise(r.exchange_width,root.all.clipped());
  r.height = root.height;
  r.observed_bits = root.by_degree[0].bits();
  r.degree2_bits = root.two().bits();
  r.wide_bits = root.four().bits();
  r.exchange_bits = root.all.bits();
  return p.work.take(0);
}
} // namespace

bool rank_structure(problem& p, rank_cost& out) noexcept {
  const auto before = p.work.spent;
  rank_cost r{};
  const auto ok = measure(p,r);
  out = ok ? r : rank_cost{};
  out.work = p.work.spent - before;
  return ok;
}

void rank_cost_fields(ogi::io::json_writer& j, const rank_cost& r) noexcept {
  j.key("structure").object().field("slots",r.slots).field("branching",r.branching)
   .field("marked_slots",r.marked_slots).field("max_arity",r.max_arity)
   .field("max_fan",r.max_fan).field("height",r.height)
   .field("local_products",r.local_products).field("local_wide",r.local_wide)
   .field("observed_products",r.observed_products).field("observed_width",r.observed_width)
   .field("degree2_products",r.degree2_products).field("degree2_width",r.degree2_width)
   .field("wide_products",r.wide_products).field("wide_width",r.wide_width)
   .field("exchange_products",r.exchange_products).field("exchange_width",r.exchange_width)
   .field("exchange_wide",r.exchange_wide).field("observed_bits",r.observed_bits)
   .field("degree2_bits",r.degree2_bits).field("wide_bits",r.wide_bits)
   .field("exchange_bits",r.exchange_bits).field("work",r.work).end();
}
} // namespace matsen::larch3::root_detail
