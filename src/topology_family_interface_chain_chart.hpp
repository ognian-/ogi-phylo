#pragma once

// Included by topology_family_interface_chain.hpp. H <= 2 and positive
// weights bound each score by four. Use a single radix-five byte for the
// triple. Pure counts use bytes and the other six counts use nibbles.
// A retained forest creates at most 6+H new ambiguous profiles. Up to
// four initially ambiguous tips are allowed, keeping each lane below 16.
struct chain_chart {
  static constexpr unsigned max_events = 127;
  struct edge { bits cut{}; uint32_t sites{}, scalar{}; };
  struct memo { bits mask{}; uint32_t keep{}; range out{}; };
  struct child { unsigned id{}; uint32_t keep{}; range out{}; };
  meter& m;
  chain_series roots{m};
  unsigned n{}, length{},  cap{};
  unsigned weight_a{}, weight_b{}, weight_c{}, budget{};
  bool prune{true}, directional{};
  unsigned labels[radicals::max_tips+1]{};
  edge events[max_events]{};
  bits neighbors[max_events]{};
  range corrections[max_events]{};
  buffer<memo> cache{m.mem,true};
  buffer<child> children{m.mem,true};
  polynomial terms{m};
  table<integer> profile{m};
  uint64_t full{}, products{}, discarded{}, top_size{}, responses{}, peak{};
  uint64_t conflicts[3][2]{};
  buffer<integer> totals{m.mem};
  bool valid{};

  static constexpr uint32_t sites = 0xffffffu;
  static uint64_t contraction(uint64_t u) noexcept { return u & 0x00ffffffffffffffULL; }
  static uint64_t key(uint64_t u, unsigned score) noexcept {
    const unsigned rank = (score&15) + 5*((score>>4)&15) + 25*(score>>8);
    return contraction(u) | (uint64_t(rank)<<56);
  }
  static unsigned scores(uint64_t key) noexcept {
    const unsigned rank = unsigned(key>>56);
    return (rank%5) | (((rank/5)%5)<<4) | ((rank/25)<<8);
  }
  static unsigned extra(unsigned v) noexcept { return v>2 ? v-2 : 0; }
  unsigned price(unsigned s) const noexcept {
    return weight_a*extra(s&15) + weight_b*extra((s>>4)&15) + weight_c*extra(s>>8);
  }
  unsigned bound(unsigned v) const noexcept { return v < cap ? v : cap; }
  unsigned credit(uint32_t tag) const noexcept { return tag>>24; }
  size_t cell(unsigned t, unsigned s) const noexcept {
    return ((t*5+(s&15))*5+((s>>4)&15))*(hk+1)+(s>>8);
  }
  bool impossible(uint64_t u, unsigned s) const noexcept {
    if (!prune) return false;
    const auto rest = full-u;
    for (unsigned j = 0; j < 3; ++j)
      if ((rest & conflicts[j][0]) && (rest & conflicts[j][1])) s += 1u<<(4*j);
    return price(s)>budget;
  }
  bool times(range x, range y) noexcept {
    for (auto k = x.begin; k < x.end; ++k) {
      auto u = terms.data[k];
      if (!m.work.take(y.end-y.begin)) return false;
      products += y.end-y.begin;
      for (auto l = y.begin; l < y.end; ++l) {
        const auto v = terms.data[l];
        const auto s = scores(u.key)+scores(v.key);
        if (price(s)>budget) continue;
        const auto cut = contraction(u.key)+contraction(v.key);
        if (impossible(cut,s)) { ++discarded; continue; }
        if (u.tag & v.tag & sites) return m.bad("duplicate sibling grant");
        const auto t = bound(credit(u.tag)+credit(v.tag));
        const auto tag = ((u.tag|v.tag)&sites) | (t<<24);
        integer w{};
        if (!w.multiply(m,u.value,v.value) || !terms.add(key(cut,s),tag,w)) return false;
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
      const auto t = bound(credit(x.tag)+size(x.tag & sites & ~keep));
      if (!terms.add(x.key,(x.tag & keep)|(t<<24),x.value)) return false;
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
    for (auto s = cut; s; s &= s-1) base += chain_series::unit(labels[first(s)]);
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
      const auto v = terms.data[k];
      const unsigned s = scores(v.key);
      const auto code = contraction(base-contraction(v.key));
      if (!m.work.take(25*(hk+1))) return false;
      for (unsigned i = 0; i+(s&15) <= hi; ++i)
        for (unsigned j = 0; j+((s>>4)&15) <= hj; ++j)
          for (unsigned l = 0; l+(s>>8) <= hk; ++l) {
            unsigned incr = i | (j<<4) | (l<<8);
            if (price(s+incr)>budget) continue;
            range r{};
            if (!roots.counts(code,incr,r) || !m.work.take(r.end-r.begin)) return false;
            for (auto z = r.begin; z < r.end; ++z) {
              const auto& w = roots.values[z];
              if (impossible(base-chain_series::unit(w.mask),s+incr)) continue;
              integer value{};
              if (!value.multiply(m,v.value,w.value) ||
                  !profile.add(key(w.mask,s+incr),v.tag,value)) return false;
            }
          }
    }
    range outputs{};
    if (!profile.finish(outputs) || !m.work.take(outputs.end-outputs.begin)) return false;
    responses += outputs.end-outputs.begin;
    for (auto k = outputs.begin; k < outputs.end; ++k) {
      auto& v = profile.data[k];
      const unsigned state = unsigned(contraction(v.key)), s = scores(v.key), t = credit(v.tag);
      if (v.value.neg) return m.bad("negative chain count");
      if (top) {
        if (v.tag & sites) return m.bad("unclosed chain credit");
        const auto total = s + chain_series::connect(state,labels[n]).added;
        if (price(total)<=budget && !totals[cell(t,total)].plus(m,v.value)) return false;
      } else {
        for (unsigned sign = 0; sign < 2; ++sign) {
          const auto active = (v.tag&sites) | (sign ? grant : 0u);
          const auto charge = bound(t+size(active & ~above)+(sign ? events[index].scalar : 0u));
          if (!terms.add(key(base-chain_series::unit(state),s),(active & above) | (charge<<24),
                         v.value,!sign)) return false;
        }
      }
    }
    return top || terms.finish(corrections[index]);
  }

  unsigned hi{}, hj{}, hk{};
  bool run() noexcept {
    if (valid || !terms.data.empty() || !n || n > chain_series::max_tips || length > max_events ||
        !weight_a || !weight_b || !weight_c || (!directional && weight_c <= budget) ||
        weight_a > 255 || weight_b > 255 ||
        weight_c > 255 || budget > 2 || cap > 255)
      return m.bad("unsupported chain chart dimensions");
    hi = 2+budget/weight_a;
    hj = 2+budget/weight_b;
    hk = 2+budget/weight_c;
    const auto count = (cap+1)*25*(hk+1);
    if (!m.work.take(count+length*length*2+n+31) || !totals.resize(count,m.err)) return false;
    unsigned ambiguous{};
    for (unsigned i = 0; i <= n; ++i) {
      if (labels[i] >= 10) return m.bad("invalid chain state");
      if (labels[i]>=4 && ++ambiguous>4) return m.bad("too many ambiguous tips");
      full += chain_series::unit(labels[i]);
    }
    for (unsigned i = 0; i < 10; ++i)
      for (unsigned j = 0; j < 3; ++j)
        if (chain_series::palette[i][j] < 3)
          conflicts[j][chain_series::palette[i][j]-1] |= (i<4 ? 255 : 15)*chain_series::unit(i);
    const auto all = (bits{1}<<n)-1;
    for (unsigned i = 0; i < length; ++i) {
      auto x = events[i];
      if ((!x.sites && !x.scalar) || x.sites>sites || x.scalar > 255 || (x.cut & ~all) || size(x.cut)<2 || x.cut==all)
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
