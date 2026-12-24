#pragma once

// Two distinguished tips. In the 1179, 574, 1042 order the missing
// observations are 231 and 121. The outgroup is 111. Inner events
// contain at most one distinguished tip, but the root needs both.
// With the joint test, the fourth score is for the former
// 163 group. It agrees with the third score except at 14 and
// the anchor, so only the child containing 14 needs a separate
// score for it. The original radical variables are unchanged.
template<bool joint> struct paired_series {
  using core = chain_series;
  core& data;
  // Indices 10..14 can come from 231. Indices 15..18 can come
  // from 121. The remaining three occur only after a join.
  static constexpr unsigned special[13][3] = {
    {2,3,1},{2,3,2},{2,3,3},{3,1,2},{3,1,3},
    {1,2,1},{1,2,3},{1,3,3},{3,2,1},
    {1,1,3},{1,3,1},{3,3,1},{1,1,1}
  };
  // For four scores the separated states use 10..14 and 15..24.
  // Eight more are reachable at the last junction only.
  static constexpr unsigned extended[24][4] = {
    {2,3,1,1},{2,3,2,2},{2,3,3,3},{3,1,2,2},{3,1,3,3},
    {1,2,1,2},{1,2,3,2},{1,3,3,2},{2,2,1,2},{2,2,1,3},
    {2,2,3,2},{3,2,1,2},{3,2,1,3},{3,2,3,2},{3,3,3,2},
    {1,1,3,2},{1,3,1,2},{2,3,1,2},{2,3,1,3},{2,3,3,2},
    {3,1,3,2},{3,3,1,2},{3,3,1,3},{1,1,1,2}
  };
  static constexpr unsigned anchor=joint ? 33 : 22;
  static constexpr unsigned separated=joint ? 25 : 19;
  static constexpr unsigned axes=joint ? 4 : 3;
  static unsigned color(unsigned i,unsigned j) {
    if (i<10) return core::palette[i][j==3 ? 2 : j];
    return joint ? extended[i-10][j] : special[i-10][j];
  }
  static core::link connect(unsigned x,unsigned y) {
    unsigned code{},cost{};
    for (unsigned j=0; j<axes; ++j) {
      auto a=color(x,j)&color(y,j);
      if (!a) { a=3; cost+=1u<<(4*j); }
      code|=a<<(2*j);
    }
    for (unsigned s=0; s<anchor; ++s) {
      auto z=color(s,0)|(color(s,1)<<2)|(color(s,2)<<4);
      if (joint) z|=color(s,3)<<6;
      if (code==z) return {s,cost};
    }
    return {anchor,cost}; // Only the final edge can leave the closure.
  }
  // The ten ordinary counters need four 7-bit and six 3-bit
  // fields. Two more fields of three and four bits store one
  // exceptional state apiece. No mixed state can occur here.
  static constexpr uint64_t unit(unsigned i) {
    return i<4 ? uint64_t{1}<<(7*i) :
           i<10 ? uint64_t{1}<<(28+3*(i-4)) :
           i<15 ? uint64_t(i-9)<<46 : uint64_t(i-14)<<49;
  }
  static unsigned count(uint64_t u,unsigned i) {
    return unsigned(u/unit(i)) & (i<4 ? 127 : 7);
  }
  static constexpr unsigned order(unsigned t) { return !!(t&7)+!!(t>>3); }
  static constexpr unsigned width(unsigned tag) {
    return !tag ? 10 : order(tag)==2 ? anchor : tag&7 ? 15 : separated-5;
  }
  static constexpr unsigned state(unsigned k,unsigned tag) {
    return k<10 || (tag&7) ? k : k+5;
  }
  static constexpr unsigned singleton(unsigned tag) {
    return tag&7 ? 9+(tag&7) : 14+(tag>>3);
  }
  bool series(unsigned s,unsigned idx,unsigned tag,unsigned fourth,range& out) {
    if (joint && !(tag>>3) && ((idx>>8)&15)!=fourth) { out={}; return true; }
    if (!tag) return data.series(s,idx,out);
    auto& m=data.m;
    const auto degree=core::degree(idx)+order(tag);
    if (degree>12) return m.bad("paired series degree");
    const unsigned key=joint ? s+64*(tag+128*fourth) : s+32*tag;
    core::plan* p{};
    bool fresh{};
    if (!data.plans.lookup(idx,key,p,&fresh)) return false;
    if (!fresh) {
      if (!p->done) return m.bad("cyclic paired series");
      out=p->terms;
      return true;
    }
    const auto shift=s<4 ? core::unit(s) : 0;
    for (unsigned pass=0; pass<2; ++pass) {
      if (pass && !idx && !fourth && order(tag)==1 && s==singleton(tag) &&
          !data.add(core::origin,1,1,1)) return false;
      // Either all distinguished tips enter the same child, or the
      // 231 child and 121 child are separate. Their roles fix the
      // order, including when both children have the same colors.
      for (unsigned split=0; split<order(tag); ++split) {
        const unsigned ltag=split ? tag&7 : 0, rtag=tag-ltag;
        if (!m.work.take(width(ltag)*width(rtag))) return false;
        for (unsigned u=0; u<width(ltag); ++u)
          for (unsigned v=0; v<width(rtag); ++v) {
            const auto x=state(u,ltag), y=state(v,rtag);
            const auto link=connect(x,y);
            if (link.state==anchor) return m.bad("unclosed paired alphabet");
            if (link.state!=s || ((link.added&1) && !(idx&15)) ||
                ((link.added&16) && !(idx&240)) || ((link.added&256) && !(idx&3840))) continue;
            const auto added=link.added>>12;
            if (added>fourth) continue;
            const auto rest=idx-(link.added&4095);
            for (unsigned a=rest;;) {
              if (!m.work.take()) return false;
              const auto b=rest-a;
              // The left child lacks slot 14. Its 163 and 1042
              // changes are identical even in a separated pair.
              const auto paid=joint ? ((a>>8)&15) : 0;
              if (paid+added<=fourth && (split || y!=s || b!=idx)) {
                range l{},r{};
                if (!series(x,a,ltag,paid,l)) return false;
                if (l.begin!=l.end) {
                  if (!series(y,b,rtag,fourth-paid-added,r)) return false;
                  if (pass && r.begin!=r.end) {
                    const auto div=core::scale(core::degree(a)+order(ltag))*
                                   core::scale(core::degree(b)+order(rtag));
                    if (core::scale(degree)%div) return m.bad("inexact paired scaling");
                    auto h=core::scale(degree)/div;
                    for (unsigned j=12; j<32; j+=4)
                      h*=data.choose[(rest>>j)&15][(a>>j)&15];
                    if (!m.work.take((l.end-l.begin)*(r.end-r.begin))) return false;
                    for (auto i=l.begin; i<l.end; ++i) {
                      const auto term=data.powers.data[i];
                      for (auto j=r.begin; j<r.end; ++j) {
                        const auto w=data.powers.data[j];
                        if (!data.add(term.key+w.key-core::origin-shift,term.value,w.value,h))
                          return false;
                      }
                    }
                  }
                }
              }
              if (!a) break;
              const auto low=unsigned(__builtin_ctz(a))&~3u;
              a=(a-(1u<<low))|(rest&((1u<<low)-1));
            }
          }
      }
    }
    if (!data.powers.finish(out) || !data.plans.lookup(idx,key,p)) return false;
    p->done=true;
    p->terms=out;
    return true;
  }
  bool counts(uint64_t code,unsigned score,range& out) {
    auto& m=data.m;
    const auto tag=unsigned(code>>46);
    if ((tag&7)>5 || (tag>>3)>separated-15) return m.bad("invalid exceptional state");
    out={};
    range* saved{};
    bool fresh{};
    if (!data.profiles.lookup(code,score|65536,saved,&fresh)) return false;
    if (!fresh) { out=*saved; return true; }
    const auto free=count(code,9);
    unsigned n{order(tag)},pure[axes][2]{};
    if (!m.work.take(12*axes)) return false;
    uint64_t expanded{};
    for (unsigned i=0; i<11; ++i) {
      const auto w=i<9 ? count(code,i) : i==9 ? unsigned(!!(tag&7)) : unsigned(!!(tag>>3));
      if (!w) continue;
      if (i<9) {
        n+=w;
        expanded+=core::unit(i)*w;
      }
      const auto label=i<9 ? i : i==9 ? 9+(tag&7) : 14+(tag>>3);
      for (unsigned j=0; j<axes; ++j) {
        const auto v=color(label,j);
        if (v<3) pure[j][v-1]+=w;
      }
    }
    if (n+free>data.arith.prepared || !(n+free)) return m.bad("invalid paired width");
    for (unsigned j=0; j<axes; ++j) {
      const auto v=(score>>(4*j))&15;
      if ((!v && pure[j][0] && pure[j][1]) || v>pure[j][0] || v>pure[j][1]) return true;
    }
    saved->begin=data.values.size();
    if (!n && !m.push(data.values,core::response{9,data.arith.trees[free]})) return false;
    const unsigned idx=(score&4095)|(unsigned(expanded>>32)<<12);
    for (unsigned k=0; n && k<width(tag); ++k) {
      const auto s=state(k,tag);
      range terms{};
      if (!series(s,idx,tag,score>>12,terms) || !m.work.take(terms.end-terms.begin)) return false;
      integer value{};
      for (auto j=terms.begin; j<terms.end; ++j) {
        auto row=data.powers.data[j];
        integer term=integer::word(1);
        for (unsigned i=0; i<4; ++i) {
          const int power=int(core::count(row.key,i))-128;
          if (power < -64 || power > 64) return m.overflow();
          const auto& f=data.arith.diff(power,count(code,i));
          if (!f.n) { term={}; break; }
          if (!term.multiply(m,term,f)) return false;
        }
        if (term.n && (!term.scale(m,row.value) || !value.plus(m,term))) return false;
      }
      if (!value.n) continue;
      if (value.neg || value.divide(uint64_t(core::scale(core::degree(idx)+order(tag)))))
        return m.bad("invalid paired coefficient");
      for (unsigned i=n+1; i<=n+free; ++i)
        if (!value.scale(m,2*i-3)) return false;
      if (!m.push(data.values,core::response{s,value})) return false;
    }
    saved->end=data.values.size();
    out=*saved;
    return true;
  }
};
