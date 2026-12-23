#pragma once

#include "topology_family_interface_joint.hpp"

// Three marks on a compatible chain of four pure profiles. Generalize
// A22's joint root series by differentiating ambiguous leaves before
// extracting the (potentially large) four pure leaf multiplicities.
namespace matsen::family::joint_scores {

struct chain_series {
  static constexpr unsigned palette[10][3] = {
    {1,1,2},{1,2,2},{2,2,2},{2,2,1},{1,3,2},
    {3,2,2},{2,2,3},{3,3,2},{3,2,3},{3,3,3}};
  static constexpr uint64_t origin = 0x80808080ULL;
  static constexpr unsigned max_tips = radicals::max_tips;
  static constexpr uint64_t unit(unsigned i) noexcept {
    return uint64_t{1} << (i<4 ? 8*i : 32+4*(i-4));
  }
  static constexpr unsigned count(uint64_t u, unsigned i) noexcept {
    return (u/unit(i)) & (i<4 ? 255 : 15);
  }
  struct link { unsigned state{}, added{}; };
  static constexpr link connect(unsigned x, unsigned y) noexcept {
    unsigned code{}, added{};
    for (unsigned j = 0; j < 3; ++j) {
      auto u = palette[x][j] & palette[y][j];
      if (!u) { u = 3; added |= 1u<<(4*j); }
      code |= u<<(2*j);
    }
    for (unsigned i = 0; i < 10; ++i)
      if (code==(palette[i][0] | (palette[i][1]<<2) | (palette[i][2]<<4)))
        return {i,added};
    return {10,0};
  }
  static constexpr unsigned degree(unsigned x) noexcept {
    unsigned n{};
    for (; x; x >>= 4) n += x & 15;
    return n;
  }
  static constexpr int64_t scale(unsigned d) noexcept {
    return int64_t{1} << (d ? d-1 : 0);
  }
  meter& m;
  radicals arith{m};
  struct plan { range terms{}; bool done{}; };
  struct response { unsigned mask; integer value; };
  buffer<response> values{m.mem,true};
  table<plan> plans{m};
  table<int64_t> powers{m};
  table<range> profiles{m};
  unsigned choose[13][13]{};
  uint64_t products{}, combinations{};

  bool prepare(unsigned n) noexcept {
    if (!arith.prepare(n) || !m.work.take(169)) return false;
    for (unsigned i = 0; i <= 12; ++i)
      for (unsigned j = 0; j <= i; ++j)
        choose[i][j] = (!j || j==i) ? 1 : choose[i-1][j]+choose[i-1][j-1];
    return true;
  }
  bool add(uint64_t key, int64_t a, int64_t b, int64_t h) noexcept {
    if (key>>32) return m.overflow();
    int64_t* out{};
    if (!powers.lookup(key,0,out)) return false;
    int64_t v{};
    if (__builtin_mul_overflow(a,b,&v) || __builtin_mul_overflow(v,h,&v) ||
        __builtin_add_overflow(*out,v,out)) return m.overflow();
    return true;
  }
  // The eight nibbles of index are the three mismatch counts and the
  // multiplicities of the five nontrivial ambiguous leaf profiles.
  bool series(unsigned s, unsigned index, range& out) noexcept {
    const auto d = degree(index);
    if (d>12) return m.bad("chain series degree");
    plan* p{};
    bool fresh{};
    if (!plans.lookup(index,s,p,&fresh)) return false;
    if (!fresh) {
      if (!p->done) return m.bad("cyclic chain recurrence");
      out = p->terms;
      return true;
    }
    if (!d) {
      if (s<4 && (!add(origin,1,1,1) || !add(origin+unit(s),-1,1,1))) return false;
    } else {
      const auto shift = s<4 ? unit(s) : 0;
      for (unsigned pass = 0; pass < 2; ++pass) {
        if (!m.work.take(55)) return false;
        if (pass && s>=4 && s<9 && index==(1u<<(4*(s-1))) &&
            !add(origin,1,1,1)) return false;
        for (unsigned x = 0; x < 10; ++x)
          for (unsigned y = x; y < 10; ++y) {
            const auto v = connect(x,y);
            if (v.state != s || ((v.added&0x001) && !(index&0x00f)) ||
                ((v.added&0x010) && !(index&0x0f0)) ||
                ((v.added&0x100) && !(index&0xf00))) continue;
            const auto rest = index-v.added;
            // Visit all sub-multisets in mixed radix order.
            for (unsigned a = rest;;) {
              if (!m.work.take()) return false;
              const unsigned b = rest-a;
              if ((x!=y || a<=b) && !(x==s && a==index) && !(y==s && b==index)) {
                range l{}, r{};
                if (!series(x,a,l)) return false;
                if (l.begin!=l.end) {
                  if (!series(y,b,r)) return false;
                  if (pass && r.begin!=r.end) {
                    const auto div = scale(degree(a))*scale(degree(b))*(1+(x==y && a==b));
                    if (scale(d)%div) return m.bad("inexact chain scaling");
                    auto h = scale(d)/div;
                    for (unsigned k = 12; k < 32; k+=4)
                      h *= choose[(rest>>k)&15][(a>>k)&15];
                    if (!m.work.take((l.end-l.begin)*(r.end-r.begin))) return false;
                    products += (l.end-l.begin)*(r.end-r.begin);
                    for (auto i = l.begin; i < l.end; ++i) {
                      auto u = powers.data[i];
                      for (auto j = r.begin; j < r.end; ++j) {
                        auto w = powers.data[j];
                        if (!add(u.key+w.key-origin-shift,u.value,w.value,h)) return false;
                      }
                    }
                  }
                }
              }
              if (!a) break;
              const auto low = unsigned(__builtin_ctz(a)) & ~3u;
              a = (a-(1u<<low)) | (rest & ((1u<<low)-1));
            }
          }
      }
    }
    if (!powers.finish(out) || !plans.lookup(index,s,p)) return false;
    p->done = true;
    p->terms = out;
    return true;
  }
  bool counts(uint64_t code, unsigned score, range& out) noexcept {
    out = {};
    range* saved{};
    bool fresh{};
    if (!profiles.lookup(code,score,saved,&fresh)) return false;
    if (!fresh) { out = *saved; return true; }
    const auto f = count(code,9);
    unsigned n{}, pure[3][2]{};
    if (!m.work.take(30)) return false;
    for (unsigned i = 0; i < 9; ++i) {
      const unsigned c = count(code,i);
      n += c;
      for (unsigned j = 0; j < 3; ++j)
        if (palette[i][j]<3) pure[j][palette[i][j]-1] += c;
    }
    if (n+f>arith.prepared || !(n+f)) return m.bad("invalid chain response");
    for (unsigned j = 0; j < 3; ++j) {
      const auto v = (score>>(4*j))&15;
      if ((!v && pure[j][0] && pure[j][1]) || v>pure[j][0] || v>pure[j][1]) return true;
    }
    saved->begin = values.size();
    if (!n) {
      if (!m.push(values,response{9,arith.trees[f]})) return false;
    } else {
      const unsigned index = score | (unsigned(code>>32)<<12);
      for (unsigned s = 0; s < 10; ++s) {
        range list{};
        if (!series(s,index,list) || !m.work.take(list.end-list.begin)) return false;
        integer value{};
        combinations += list.end-list.begin;
        for (auto k = list.begin; k < list.end; ++k) {
          auto row = powers.data[k];
          integer term = integer::word(1);
          for (unsigned i = 0; i < 4; ++i) {
            int power = int(count(row.key,i))-128;
            if (power < -64 || power > 64) return m.overflow();
            const auto& f0 = arith.diff(power,count(code,i));
            if (!f0.n) { term = {}; break; }
            if (!term.multiply(m,term,f0)) return false;
          }
          if (term.n && (!term.scale(m,row.value) || !value.plus(m,term))) return false;
        }
        if (!value.n) continue;
        if (value.neg || value.divide(uint64_t(scale(degree(index)))))
          return m.bad("invalid chain root count");
        for (unsigned i = n+1; i <= n+f; ++i)
          if (!value.scale(m,2*i-3)) return false;
        if (!m.push(values,response{s,value})) return false;
      }
    }
    saved->end = values.size();
    out = *saved;
    return true;
  }
};

#include "topology_family_interface_chain_chart.hpp"

} // namespace matsen::family::joint_scores
