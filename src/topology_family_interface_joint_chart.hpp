#pragma once

// Included by topology_family_interface_joint.hpp. The grant masks index
// distinct sites of one junction. Every pair of cuts sharing a site must
// intersect in the given orientation.
struct pair_chart {
  static constexpr unsigned max_events = 127;
  struct edge { bits cut{}; uint32_t sites{}, scalar{}; };
  struct memo { bits mask{}; uint32_t keep{}; range out{}; };
  struct child { unsigned id{}; uint32_t keep{}; range out{}; };
  meter& m;
  radicals roots{m};
  unsigned n{}, length{}, hi{}, hj{}, cap{};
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

  static uint64_t key(uint64_t u, unsigned a, unsigned b, unsigned credit) noexcept {
    return (u&0xffffffffffffULL) | (uint64_t(a)<<48) | (uint64_t(b)<<52) | (uint64_t(credit)<<56);
  }
  static unsigned a(uint64_t k) noexcept { return (k>>48)&15; }
  static unsigned b(uint64_t k) noexcept { return (k>>52)&15; }
  static unsigned credit(uint64_t k) noexcept { return unsigned(k>>56); }
  static uint64_t contraction(uint64_t k) noexcept { return k & 0xffffffffffffULL; }
  unsigned bound(unsigned v) const noexcept { return v < cap ? v : cap; }
  size_t cell(unsigned t, unsigned i, unsigned j) const noexcept {
    return (t*(hi+1)+i)*(hj+1)+j;
  }
  // At saturation the remaining branches, including the exterior,
  // must be resolvable without another mismatch at the saturated mark.
  bool impossible(uint64_t u, unsigned i, unsigned j) const noexcept {
    if (!prune || (i<hi && j<hj)) return false;
    const auto rest = full-u;
    return (i==hi && (rest & conflicts[0][0]) && (rest & conflicts[0][1])) ||
           (j==hj && (rest & conflicts[1][0]) && (rest & conflicts[1][1]));
  }

  bool times(range x, range y) noexcept {
    for (auto k = x.begin; k < x.end; ++k) {
      auto u = terms.data[k];
      if (!m.work.take(y.end-y.begin)) return false;
      products += y.end-y.begin;
      for (auto l = y.begin; l < y.end; ++l) {
        const auto& v = terms.data[l];
        const unsigned i = a(u.key)+a(v.key), j = b(u.key)+b(v.key);
        if (i>hi || j>hj) continue;
        const auto cut = contraction(u.key)+contraction(v.key);
        if (impossible(cut,i,j)) { ++discarded; continue; }
        if (u.tag & v.tag) return m.bad("duplicate sibling grant");
        const auto t = bound(credit(u.key)+credit(v.key));
        const auto tag = u.tag|v.tag;
        integer w{};
        if (!w.multiply(m,u.value,v.value) || !terms.add(key(cut,i,j,t),tag,w)) return false;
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
      if (!terms.add(key(x.key,a(x.key),b(x.key),t),x.tag & keep,x.value)) return false;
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
          range r{};
          if (!roots.counts(code,p,q,r) || !m.work.take(r.end-r.begin)) return false;
          for (auto j = r.begin; j < r.end; ++j) {
            const auto& w = roots.values[j];
            if (impossible(base-bit(w.mask),p+x,q+y)) continue;
            integer value{};
            if (!value.multiply(m,v.value,w.count) ||
                !profile.add(key(w.mask,p+x,q+y,t),v.tag,value)) return false;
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
        if (i+edge.a <= hi && j+edge.b <= hj &&
            !totals[cell(t,i+edge.a,j+edge.b)].plus(m,v.value)) return false;
      } else {
        for (unsigned sign = 0; sign < 2; ++sign) {
          const auto sites = v.tag | (sign ? grant : 0u);
          const auto charge = bound(t+size(sites & ~above)+(sign ? events[index].scalar : 0u));
          if (!terms.add(key(base-bit(state),i,j,charge),sites & above,v.value,!sign)) return false;
        }
      }
    }
    return top || terms.finish(corrections[index]);
  }

  bool run() noexcept {
    if (valid || !terms.data.empty() || !n || n > radicals::max_tips || length > max_events ||
        hi > radicals::max_score || hj > radicals::max_score || cap > 255)
      return m.bad("unsupported joint chart dimensions");
    const auto count = (cap+1)*(hi+1)*(hj+1);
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
