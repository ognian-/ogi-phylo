#pragma once

// Included by topology_family_interface_joint.hpp. The grant masks index
// distinct sites of one junction. Every pair of cuts sharing a site must
// intersect in the given orientation.
// false,false preserves the full rectangle. true,false charges a weighted
// budget but keeps both full axes for comparison. true,true merges equal
// clipped-score and price states throughout the signed chart.
// The optional forced variant also reserves a guaranteed future mismatch.
template<bool priced, bool compressed = false, bool forced = false> struct pair_chart_t {
  static_assert(compressed || !forced);
  static_assert(priced || !compressed);
  static constexpr unsigned max_events = 127;
  struct edge { bits cut{}; uint32_t sites{}, scalar{}; };
  struct memo { bits mask{}; uint32_t keep{}; range out{}; };
  struct child { unsigned id{}; uint32_t keep{}; range out{}; };
  meter& m;
  radicals roots{m};
  unsigned n{}, length{}, hi{}, hj{}, cap{};
  unsigned weight_a{}, weight_b{}, budget{};
  bool prune{true};
  unsigned labels[radicals::max_tips+1]{};
  edge events[max_events]{};
  bits neighbors[max_events]{};
  range corrections[max_events]{};
  buffer<memo> cache{m.mem,true};
  buffer<child> children{m.mem,true};
  polynomial terms{m};
  table<integer> profile{m};
  uint64_t full{}, products{}, discarded{}, top_size{}, responses{}, peak{};
  uint64_t conflicts[2][2]{};
  buffer<integer> totals{m.mem};
  bool valid{};

  // The quotient is a homomorphism for addition with a Fitch increment.
  // If a mark already has two changes, its excess is included exactly
  // once in paid. Future changes can only increase that excess.
  static unsigned clip(unsigned i) noexcept { return i < 2 ? i : 2; }
  unsigned price(unsigned i, unsigned j, unsigned paid = 0) const noexcept {
    return paid + (i-clip(i))*weight_a + (j-clip(j))*weight_b;
  }
  bool fits(unsigned i, unsigned j, unsigned paid) const noexcept {
    if constexpr (priced) return price(i,j,paid)<=budget;
    return i<=hi && j<=hj;
  }
  uint64_t key(uint64_t u, unsigned i, unsigned j, unsigned credit, unsigned paid = 0) const noexcept {
    unsigned code = i | (j<<4);
    if constexpr (compressed) code = clip(i) | (clip(j)<<2) | (price(i,j,paid)<<4);
    return (u&0xffffffffffffULL) | (uint64_t(code)<<48) | (uint64_t(credit)<<56);
  }
  bool conflict(uint64_t rest, unsigned mark) const noexcept {
    return (rest & conflicts[mark][0]) && (rest & conflicts[mark][1]);
  }
  // Opposite pure colors imply a further change. Under any Fitch join,
  // losing that conflict already costs one, so excess over (2-conflict)
  // will still be excess in the final tree. A non-conflicting continuation
  // cannot consume it. Keep the two marks' common prepayment only.
  uint64_t advance(uint64_t u, unsigned i, unsigned j, unsigned t, unsigned previous,
                   uint64_t cut) const noexcept {
    if constexpr (forced) {
      const auto rest = full-cut;
      const unsigned x = conflict(rest,0), y = conflict(rest,1);
      previous = price(i+x,j+y,previous);
      i = clip(i+x)-x;
      j = clip(j+y)-y;
    }
    return key(u,i,j,t,previous);
  }
  static unsigned a(uint64_t k) noexcept { return (k>>48)&(compressed ? 3 : 15); }
  static unsigned b(uint64_t k) noexcept {
    return (k>>(compressed ? 50 : 52))&(compressed ? 3 : 15);
  }
  static unsigned paid(uint64_t k) noexcept { return compressed ? (k>>52)&15 : 0; }
  static unsigned credit(uint64_t k) noexcept { return unsigned(k>>56); }
  static uint64_t contraction(uint64_t k) noexcept { return k & 0xffffffffffffULL; }
  unsigned bound(unsigned v) const noexcept { return v < cap ? v : cap; }
  size_t cell(unsigned t, unsigned i, unsigned j, unsigned previous = 0) const noexcept {
    if constexpr (compressed)
      return ((t*(budget+1)+price(i,j,previous))*3+clip(i))*3+clip(j);
    return (t*(hi+1)+i)*(hj+1)+j;
  }
  // Opposite pure colors among remaining branches (including the
  // exterior) force at least one further change at that mark. Charge both
  // if necessary, even though a single edge may support both changes.
  bool impossible(uint64_t u, unsigned i, unsigned j, unsigned previous) const noexcept {
    if (!prune || (!priced && i<hi && j<hj)) return false;
    const auto rest = full-u;
    return !fits(i+conflict(rest,0),j+conflict(rest,1),previous);
  }

  bool times(range x, range y) noexcept {
    for (auto k = x.begin; k < x.end; ++k) {
      auto u = terms.data[k];
      if (!m.work.take(y.end-y.begin)) return false;
      products += y.end-y.begin;
      for (auto l = y.begin; l < y.end; ++l) {
        const auto& v = terms.data[l];
        const unsigned i = a(u.key)+a(v.key), j = b(u.key)+b(v.key);
        const unsigned previous = paid(u.key)+paid(v.key);
        if (!fits(i,j,previous)) continue;
        const auto cut = contraction(u.key)+contraction(v.key);
        if (impossible(cut,i,j,previous)) { ++discarded; continue; }
        if (u.tag & v.tag) return m.bad("duplicate sibling grant");
        const auto t = bound(credit(u.key)+credit(v.key));
        const auto tag = u.tag|v.tag;
        integer w{};
        if (!w.multiply(m,u.value,v.value) ||
            !terms.add(advance(cut,i,j,t,previous,cut),tag,w)) return false;
      }
    }
    return true;
  }
  bool project(unsigned id, uint32_t keep, range& out) noexcept {
    if (!m.work.take(children.size())) return false;
    for (auto c : children)
      if (c.id==id && c.keep==keep) { out = c.out; return true; }
    const auto r = corrections[id];
    for (auto j = r.begin; j < r.end; ++j) {
      auto x = terms.data[j];
      const auto t = bound(credit(x.key)+size(x.tag & ~keep));
      if (!terms.add(key(x.key,a(x.key),b(x.key),t,paid(x.key)),x.tag & keep,x.value)) return false;
    }
    return terms.finish(out) && m.push(children,child{id,keep,out});
  }

  bool sets(bits mask, uint32_t keep, range& out) noexcept {
    if (!mask) { out = {0,1}; return true; }
    if (!m.work.take(cache.size()+length*2)) return false;
    for (const auto& c : cache)
      if (c.mask==mask && c.keep==keep) { out = c.out; return true; }
    bits component = mask & -mask, front = component;
    while (front) {
      auto i = first(front);
      auto next = neighbors[i] & mask & ~component;
      component |= next;
      front = (front & (front-1)) | next;
    }
    range left{}, right{};
    if (component != mask) {
      if (!sets(component,keep,left) || !sets(mask^component,keep,right) || !times(left,right))
        return false;
    } else {
      unsigned pivot{}, best{};
      for (auto bits = mask; bits; bits &= bits-1) {
        const auto i = first(bits);
        const auto degree = size(mask & neighbors[i]);
        if (degree > best) { best = degree; pivot = i; }
      }
      range all{};
      if (!sets(mask ^ (bits{1}<<pivot),keep,all) || !project(pivot,keep,left) ||
          !sets(mask & ~neighbors[pivot],keep,right)) return false;
      for (auto j = all.begin; j < all.end; ++j) {
        auto x = terms.data[j];
        if (!terms.add(x.key,x.tag,x.value)) return false;
      }
      if (!times(left,right)) return false;
    }
    if (!terms.finish(out)) return false;
    if (out.end-out.begin>peak) peak = out.end-out.begin;
    return m.push(cache,memo{mask,keep,out});
  }

  bool evaluate(unsigned index) noexcept {
    const bool top = index == length;
    const auto cut = top ? (bits{1}<<n)-1 : events[index].cut;
    const auto grant = top ? 0u : events[index].sites;
    uint64_t base{};
    bits inner{};
    uint32_t above{};
    if (!m.work.take(length+n)) return false;
    for (auto s = cut; s; s &= s-1) base += bit(labels[first(s)]);
    for (unsigned j = 0; j < length; ++j) {
      const auto v = events[j];
      if (v.cut == cut) continue;
      if ((cut & v.cut) == v.cut) inner |= bits{1}<<j;
      if ((cut & v.cut) == cut) above |= v.sites;
    }
    range list{};
    if (!sets(inner,above|grant,list) || !m.work.take(list.end-list.begin)) return false;
    if (top) top_size = list.end-list.begin;
    for (auto k = list.begin; k < list.end; ++k) {
      const auto& v = terms.data[k];
      const unsigned x = a(v.key), y = b(v.key), t = credit(v.key);
      const auto code = contraction(base-contraction(v.key));
      if (!m.work.take((hi-x+1)*(hj-y+1))) return false;
      for (unsigned p = 0; p <= hi-x; ++p)
        for (unsigned q = 0; q <= hj-y; ++q) {
          if (!fits(p+x,q+y,paid(v.key))) continue;
          range r{};
          if (!roots.counts(code,p,q,r) || !m.work.take(r.end-r.begin)) return false;
          for (auto j = r.begin; j < r.end; ++j) {
            const auto& w = roots.values[j];
            if (impossible(base-bit(w.mask),p+x,q+y,paid(v.key))) continue;
            integer value{};
            if (!value.multiply(m,v.value,w.count) ||
                !profile.add(advance(w.mask,p+x,q+y,t,paid(v.key),base-bit(w.mask)),
                             v.tag,value)) return false;
          }
        }
    }
    range outputs{};
    if (!profile.finish(outputs) || !m.work.take(outputs.end-outputs.begin)) return false;
    responses += outputs.end-outputs.begin;
    for (auto k = outputs.begin; k < outputs.end; ++k) {
      auto& v = profile.data[k];
      const unsigned state = unsigned(contraction(v.key));
      const unsigned i = a(v.key), j = b(v.key), t = credit(v.key);
      if (v.value.neg) return m.bad("negative joint count");
      if (top) {
        if (v.tag) return m.bad("unclosed joint credit");
        const auto edge = combine(state,labels[n]);
        if (fits(i+edge.a,j+edge.b,paid(v.key)) &&
            !totals[cell(t,i+edge.a,j+edge.b,paid(v.key))].plus(m,v.value)) return false;
      } else {
        for (unsigned sign = 0; sign < 2; ++sign) {
          const auto sites = v.tag | (sign ? grant : 0u);
          const auto charge = bound(t+size(sites & ~above)+(sign ? events[index].scalar : 0u));
          if (!terms.add(key(base-bit(state),i,j,charge,paid(v.key)),
                         sites & above,v.value,!sign)) return false;
        }
      }
    }
    return top || terms.finish(corrections[index]);
  }

  bool run() noexcept {
    if constexpr (priced) {
      if (!weight_a || !weight_b || weight_a > 255 || weight_b > 255 || budget > 15 ||
          (forced && !prune))
        return m.bad("unsupported joint price");
      hi = 2+budget/weight_a;
      hj = 2+budget/weight_b;
    }
    if (valid || !terms.data.empty() || !n || n > radicals::max_tips || length > max_events ||
        hi > radicals::max_score || hj > radicals::max_score || cap > 255)
      return m.bad("unsupported joint chart dimensions");
    const auto count = (cap+1)*(compressed ? 9*(budget+1) : (hi+1)*(hj+1));
    if (!m.work.take(count+length*length*2+n+1) || !totals.resize(count,m.err)) return false;
    for (unsigned i = 0; i <= n; ++i) {
      if (labels[i] >= 6) return m.bad("invalid joint terminal state");
      full += bit(labels[i]);
    }
    for (unsigned i = 0; i < 6; ++i)
      for (unsigned j = 0; j < 2; ++j)
        if (states[i][j] < 3) conflicts[j][states[i][j]-1] |= 255*bit(i);
    const auto all = (bits{1}<<n)-1;
    for (unsigned i = 0; i < length; ++i) {
      auto x = events[i];
      if ((!x.sites && !x.scalar) || x.scalar > 255 || (x.cut & ~all) || size(x.cut)<2 || x.cut==all)
        return m.bad("invalid joint credit cut");
      for (unsigned j = 0; j < length; ++j) {
        auto y = events[j];
        auto common = x.cut & y.cut;
        if (i != j && x.cut==y.cut) return m.bad("duplicate joint cut");
        if (i < j && common == y.cut) return m.bad("unsorted joint cuts");
        if (!common && (x.sites & y.sites)) return m.bad("disjoint joint credits");
        if (common) neighbors[i] |= bits{1}<<j;
      }
    }
    range one{};
    if (!roots.prepare(n) || !terms.add(0,0,integer::word(1)) || !terms.finish(one)) return false;
    for (unsigned i = 0; i <= length; ++i)
      if (!evaluate(i)) return false;
    valid = true;
    return true;
  }
};

using pair_chart = pair_chart_t<false>;
using price_chart = pair_chart_t<true,true>;
using forced_price_chart = pair_chart_t<true,true,true>;
using price_reference = pair_chart_t<true>;
