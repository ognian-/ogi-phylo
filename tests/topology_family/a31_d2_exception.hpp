#pragma once

// Included inside a31_d2_tail.cpp. A single named tip outside the ordinary
// chain can occur in an inner clade. The exceptional child is distinguished
// throughout the series, so no division by two is needed at its parent.
struct exceptional {
  using core = chain_series;
  core& data;
  static constexpr unsigned special[5][3]={{3,2,1},{1,2,3},{1,3,3},{1,2,1},{1,1,1}};
  static unsigned color(unsigned i,unsigned j) {
    return i<10 ? core::palette[i][j] : special[i-10][j];
  }
  // A 323 token uses two free components. The checked bound of
  // eleven leaves its high count bit free to encode a fourth state.
  static constexpr uint64_t fourth=uint64_t{1}<<51;
  static uint64_t unit(unsigned i) {
    if (i==13) return fourth;
    return i<10 ? core::unit(i) : uint64_t(i-9)<<54;
  }
  static core::link connect(unsigned x,unsigned y) {
    unsigned code{},cost{};
    for (unsigned j=0; j<3; ++j) {
      auto a=color(x,j)&color(y,j);
      if (!a) { a=3; cost+=1u<<(4*j); }
      code|=a<<(2*j);
    }
    for (unsigned s=0; s<14; ++s)
      if (code==(color(s,0)|(color(s,1)<<2)|(color(s,2)<<4))) return {s,cost};
    return {14,cost}; // Outside the closed alphabet only at the final edge.
  }
  bool series(unsigned s,unsigned idx,unsigned tag,range& out) {
    using C=core;
    auto& m=data.m;
    const unsigned d=C::degree(idx)+1;
    if (d>12) return m.bad("exceptional series degree");
    const unsigned key=s+16*tag;
    C::plan* p{};
    bool fresh{};
    if (!data.plans.lookup(idx,key,p,&fresh)) return false;
    if (!fresh) {
      if (!p->done) return m.bad("cyclic exceptional series");
      out=p->terms;
      return true;
    }
    const auto shift=s<4 ? unit(s) : 0;
    const unsigned states=tag==4 ? 14 : 13;
    for (unsigned pass=0; pass<2; ++pass) {
      if (!m.work.take(10*states)) return false;
      if (pass && !idx && s==tag+9 && !data.add(C::origin,1,1,1)) return false;
      // Child x is ordinary and y contains the exceptional tip. The
      // pure child multiplying the very same series is absorbed in shift.
      for (unsigned x=0; x<10; ++x)
        for (unsigned y=0; y<states; ++y) {
          auto v=connect(x,y);
          if (v.state>=states) return m.bad("unclosed exceptional alphabet");
          if (v.state!=s || ((v.added&1) && !(idx&15)) ||
              ((v.added&16) && !(idx&240)) || ((v.added&256) && !(idx&3840))) continue;
          unsigned rest=idx-v.added;
          for (unsigned a=rest;;) {
            if (!m.work.take()) return false;
            const auto b=rest-a;
            if (!(y==s && b==idx)) {
              range l{},r{};
              if (!data.series(x,a,l)) return false;
              if (l.begin!=l.end) {
                if (!series(y,b,tag,r)) return false;
                if (pass && r.begin!=r.end) {
                  const auto div=C::scale(C::degree(a))*C::scale(C::degree(b)+1);
                  if (C::scale(d)%div) return m.bad("inexact exceptional scaling");
                  auto h=C::scale(d)/div;
                  for (unsigned j=12; j<32; j+=4)
                    h*=data.choose[(rest>>j)&15][(a>>j)&15];
                  if (!m.work.take((l.end-l.begin)*(r.end-r.begin))) return false;
                  for (auto i=l.begin; i<l.end; ++i) {
                    const auto u=data.powers.data[i];
                    for (auto j=r.begin; j<r.end; ++j) {
                      const auto w=data.powers.data[j];
                      if (!data.add(u.key+w.key-C::origin-shift,u.value,w.value,h)) return false;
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
    if (!data.powers.finish(out) || !data.plans.lookup(idx,key,p)) return false;
    p->done=true;
    p->terms=out;
    return true;
  }
  bool counts(uint64_t code,unsigned score,range& out) {
    using C=core;
    const auto tag=code&fourth ? 4u : unsigned(code>>54);
    if (!tag) return data.counts(code,score,out);
    auto& m=data.m;
    out={};
    range* saved{};
    bool fresh{};
    if (!data.profiles.lookup(code,score,saved,&fresh)) return false;
    if (!fresh) { out=*saved; return true; }
    code&=((uint64_t{1}<<54)-1)^fourth;
    const auto free=C::count(code,9);
    unsigned n{1},pure[3][2]{};
    if (!m.work.take(30)) return false;
    for (unsigned i=0; i<10; ++i) {
      const auto count=i<9 ? C::count(code,i) : 1;
      if (i<9) n+=count;
      for (unsigned j=0; j<3; ++j) {
        const auto v=color(i<9 ? i : tag+9,j);
        if (v<3) pure[j][v-1]+=count;
      }
    }
    if (n+free>data.arith.prepared) return m.bad("invalid exceptional width");
    for (unsigned j=0; j<3; ++j) {
      const auto v=(score>>(4*j))&15;
      if ((!v && pure[j][0] && pure[j][1]) || v>pure[j][0] || v>pure[j][1]) return true;
    }
    saved->begin=data.values.size();
    const unsigned idx=score|(unsigned(code>>32)<<12);
    for (unsigned s=0; s<(tag==4 ? 14u : 13u); ++s) {
      range terms{};
      if (!series(s,idx,tag,terms) || !m.work.take(terms.end-terms.begin)) return false;
      integer value{};
      for (auto k=terms.begin; k<terms.end; ++k) {
        auto row=data.powers.data[k];
        integer term=integer::word(1);
        for (unsigned i=0; i<4; ++i) {
          int power=int(C::count(row.key,i))-128;
          if (power < -64 || power > 64) return m.overflow();
          const auto& f=data.arith.diff(power,C::count(code,i));
          if (!f.n) { term={}; break; }
          if (!term.multiply(m,term,f)) return false;
        }
        if (term.n && (!term.scale(m,row.value) || !value.plus(m,term))) return false;
      }
      if (!value.n) continue;
      if (value.neg || value.divide(uint64_t(C::scale(C::degree(idx)+1))))
        return m.bad("invalid exceptional coefficient");
      for (unsigned i=n+1; i<=n+free; ++i)
        if (!value.scale(m,2*i-3)) return false;
      if (!m.push(data.values,C::response{s,value})) return false;
    }
    saved->end=data.values.size();
    out=*saved;
    return true;
  }
};
