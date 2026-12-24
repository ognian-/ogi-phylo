// A32 zero-slack probe. Exact four-mark chain on five pure tip
// profiles and at most one ambiguous tip. Reuse A24's arithmetic,
// metering and named event algebra.
#define main a24_d2_main
#include "a24_d2.cpp"
#undef main

namespace {
using namespace matsen;
using namespace matsen::family::joint_scores;

struct four_chart : chain_chart {
  // Profiles are intervals on the ordered set of five pure profiles.
  // Singleton intervals come first. The full interval is free.
  static constexpr unsigned ends[15][2] = {
    {0,0},{1,1},{2,2},{3,3},{4,4},
    {0,1},{1,2},{2,3},{3,4},{0,2},{1,3},{2,4},{0,3},{1,4},{0,4}
  };
  static unsigned color(unsigned i,unsigned j) {
    return j<ends[i][0] ? 1 : j<ends[i][1] ? 3 : 2;
  }
  static constexpr uint64_t unit(unsigned i) {
    return uint64_t{1}<<(i<5 ? 7*i : 35+2*(i-5));
  }
  static unsigned count(uint64_t u,unsigned i) {
    return (u/unit(i)) & (i<5 ? 127 : 3);
  }

  // Three bits per score during joins, two at rest. Each new
  // ambiguity requires a paid change on each of its free axes.
  // A retained forest can carry at most two new copies of each
  // ambiguous profile. One initial ambiguity fits the remaining slot.
  static unsigned compact(unsigned s) {
    return (s&3) | ((s>>1)&12) | ((s>>2)&48) | ((s>>3)&192);
  }
  static unsigned scores(uint64_t key) {
    auto t=unsigned(key>>56);
    return (t&3) | ((t&12)<<1) | ((t&48)<<2) | ((t&192)<<3);
  }
  static uint64_t key(uint64_t u,unsigned s) {
    return contraction(u) | (uint64_t(compact(s))<<56);
  }
  static bool over(unsigned s) {
    for (unsigned j=0; j<4; ++j)
      if (((s>>(3*j))&7)>2) return true;
    return false;
  }
  struct link { unsigned state{},added{}; };
  link join[15][15]{};
  uint64_t opposed[4][2]{};
  bool impossible(uint64_t u,unsigned s) const {
    const auto rest=full-u;
    for (unsigned j=0; j<4; ++j)
      if ((rest&opposed[j][0]) && (rest&opposed[j][1])) s+=1u<<(3*j);
    return over(s);
  }

  // As in the three-mark chain, differentiate ambiguous tips first.
  // Each plan key holds four score lanes and nine derivative lanes.
  // The monomial has five signed radical powers biased by 128.
  static constexpr uint64_t origin=0x8080808080ULL;
  static unsigned degree(unsigned index) {
    unsigned d{};
    for (; index; index>>=2) d+=index&3;
    return d;
  }
  static int64_t scale(unsigned index) { return chain_series::scale(degree(index)); }
  bool add(uint64_t key,int64_t a,int64_t b,int64_t k) {
    if (key>>40) return m.overflow();
    int64_t* out{};
    if (!roots.powers.lookup(key,0,out)) return false;
    int64_t v{};
    if (__builtin_mul_overflow(a,b,&v) || __builtin_mul_overflow(v,k,&v) ||
        __builtin_add_overflow(*out,v,out)) return m.overflow();
    return true;
  }
  bool series(unsigned s,unsigned index,range& out) {
    if (degree(index)>9) return m.bad("four-mark degree");
    chain_series::plan* p{};
    bool fresh{};
    if (!roots.plans.lookup(index,s,p,&fresh)) return false;
    if (!fresh) {
      if (!p->done) return m.bad("cyclic four-mark plan");
      out=p->terms;
      return true;
    }
    const auto shift=s<5 ? uint64_t{1}<<(8*s) : 0;
    if (!index) {
      if (s<5 && (!add(origin,1,1,1) || !add(origin+shift,-1,1,1))) return false;
    } else {
      for (unsigned pass=0; pass<2; ++pass) {
        if (!m.work.take(120)) return false;
        if (pass && s>=5 && s<14 && index==(1u<<(2*(s-1))) &&
            !add(origin,1,1,1)) return false;
        for (unsigned x=0; x<15; ++x)
          for (unsigned y=x; y<15; ++y) {
            auto v=join[x][y];
            if (v.state!=s) continue;
            const auto used=compact(v.added);
            if (used&~(index|(index>>1))) continue;
            const auto rest=index-used;
            for (unsigned a=rest;;) {
              if (!m.work.take()) return false;
              const unsigned b=rest-a;
              if ((x!=y || a<=b) && !(x==s && a==index) && !(y==s && b==index)) {
                range l{},r{};
                if (!series(x,a,l)) return false;
                if (l.begin!=l.end) {
                  if (!series(y,b,r)) return false;
                  if (pass && r.begin!=r.end) {
                    const auto div=scale(a)*scale(b)*(1+(x==y && a==b));
                    if (scale(index)%div) return m.bad("inexact four-mark scaling");
                    auto h=scale(index)/div;
                    for (unsigned k=8; k<26; k+=2)
                      h*=roots.choose[(rest>>k)&3][(a>>k)&3];
                    if (!m.work.take((l.end-l.begin)*(r.end-r.begin))) return false;
                    for (auto i=l.begin; i<l.end; ++i) {
                      auto u=roots.powers.data[i];
                      for (auto j=r.begin; j<r.end; ++j) {
                        auto w=roots.powers.data[j];
                        if (!add(u.key+w.key-origin-shift,u.value,w.value,h)) return false;
                      }
                    }
                  }
                }
              }
              if (!a) break;
              const auto low=unsigned(__builtin_ctz(a))&~1u;
              a=(a-(1u<<low)) | (rest&((1u<<low)-1));
            }
          }
      }
    }
    if (!roots.powers.finish(out) || !roots.plans.lookup(index,s,p)) return false;
    p->done=true;
    p->terms=out;
    return true;
  }

  bool counts(uint64_t code,unsigned s,range& out) {
    out={};
    range* saved{};
    bool fresh{};
    if (!roots.profiles.lookup(code,s,saved,&fresh)) return false;
    if (!fresh) { out=*saved; return true; }
    const auto f=count(code,14);
    unsigned total{},pure[4][2]{};
    if (!m.work.take(60)) return false;
    for (unsigned i=0; i<14; ++i) {
      const auto c=count(code,i);
      total+=c;
      for (unsigned j=0; j<4; ++j)
        if (color(i,j)<3) pure[j][color(i,j)-1]+=c;
    }
    if (total+f>roots.arith.prepared || !(total+f)) return m.bad("invalid four-mark response");
    for (unsigned j=0; j<4; ++j) {
      const auto v=(s>>(3*j))&7;
      if ((!v && pure[j][0] && pure[j][1]) || v>pure[j][0] || v>pure[j][1]) return true;
    }
    saved->begin=roots.values.size();
    if (!total) {
      if (!m.push(roots.values,chain_series::response{14,roots.arith.trees[f]})) return false;
    } else {
      const auto index=compact(s) | ((unsigned(code>>35)&0x3ffff)<<8);
      for (unsigned state=0; state<15; ++state) {
        range list{};
        if (!series(state,index,list) || !m.work.take(list.end-list.begin)) return false;
        integer value{};
        for (auto k=list.begin; k<list.end; ++k) {
          auto row=roots.powers.data[k];
          integer term=integer::word(1);
          for (unsigned i=0; i<5; ++i) {
            int power=int((row.key>>(8*i))&255)-128;
            if (power < -64 || power > 64) return m.overflow();
            const auto& d=roots.arith.diff(power,count(code,i));
            if (!d.n) { term={}; break; }
            if (!term.multiply(m,term,d)) return false;
          }
          if (term.n && (!term.scale(m,row.value) || !value.plus(m,term))) return false;
        }
        if (!value.n) continue;
        if (value.neg || value.divide(uint64_t(scale(index))))
          return m.bad("invalid four-mark count");
        for (unsigned j=total+1; j<=total+f; ++j)
          if (!value.scale(m,2*j-3)) return false;
        if (!m.push(roots.values,chain_series::response{state,value})) return false;
      }
    }
    saved->end=roots.values.size();
    out=*saved;
    return true;
  }

  // The A24 event recurrence with the four-mark fields above.
  bool times(range x, range y) noexcept {
    for (auto k = x.begin; k < x.end; ++k) {
      auto u = terms.data[k];
      if (!m.work.take(y.end-y.begin)) return false;
      products += y.end-y.begin;
      for (auto l = y.begin; l < y.end; ++l) {
        const auto v = terms.data[l];
        const auto s = scores(u.key)+scores(v.key);
        if (over(s)) continue;
        const auto cut = contraction(u.key)+contraction(v.key);
        if (impossible(cut,s)) { ++discarded; continue; }
        if (u.tag & v.tag & sites) return m.bad("duplicate sibling grant");
        const auto t = bound(credit(u.tag)+credit(v.tag));
        if (t>=cap) continue;
        const auto tag = ((u.tag|v.tag)&sites) | (t<<24);
        integer w{};
        if (!w.multiply(m,u.value,v.value) || !terms.add(key(cut,s),tag,w)) return false;
      }
    }
    return true;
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
    for (auto s = cut; s; s &= s-1) base += unit(labels[first(s)]);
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
      if (!m.work.take(81)) return false;
      for (unsigned i = 0; i+(s&7) <= 2; ++i)
        for (unsigned j = 0; j+((s>>3)&7) <= 2; ++j)
          for (unsigned l = 0; l+((s>>6)&7) <= 2; ++l)
            for (unsigned q = 0; q+(s>>9) <= 2; ++q) {
              unsigned incr = i | (j<<3) | (l<<6) | (q<<9);
              range r{};
              if (!counts(code,incr,r) || !m.work.take(r.end-r.begin)) return false;
              for (auto z = r.begin; z < r.end; ++z) {
                const auto& w = roots.values[z];
                if (impossible(base-unit(w.mask),s+incr)) continue;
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
        const auto total = s + join[state][labels[n]].added;
        if (!over(total) && t<cap && !totals[t*256+compact(total)].plus(m,v.value)) return false;
      } else {
        for (unsigned sign = 0; sign < 2; ++sign) {
          const auto active = (v.tag&sites) | (sign ? grant : 0u);
          const auto charge = bound(t+size(active & ~above)+(sign ? events[index].scalar : 0u));
          if (charge>=cap) continue;
          if (!terms.add(key(base-unit(state),s),(active & above) | (charge<<24),
                         v.value,!sign)) return false;
        }
      }
    }
    return top || terms.finish(corrections[index]);
  }

  bool run_four() {
    if (!n || n>=127 || length>max_events || budget || cap!=32 || !prune)
      return m.bad("four-mark dimensions");
    if (!m.work.take(cap*256+length*length*2+n+15*15*60) ||
        !totals.resize(cap*256,m.err)) return false;
    unsigned extras{};
    for (unsigned i=0; i<=n; ++i) {
      if (labels[i]>=5 && (labels[i]!=9 || ++extras>1))
        return m.bad("at most one 3322 ambiguity");
      full+=unit(labels[i]);
    }
    for (unsigned i=0; i<15; ++i) {
      for (unsigned j=0; j<4; ++j)
        if (color(i,j)<3) opposed[j][color(i,j)-1]|=(i<5 ? 127 : 3)*unit(i);
      for (unsigned k=0; k<15; ++k) {
        unsigned added{},state{};
        for (unsigned r=0; r<15; ++r) {
          bool matches=true;
          for (unsigned j=0; j<4; ++j) {
            const auto v=color(i,j)&color(k,j);
            if (!v) added|=1u<<(3*j);
            if ((v ? v : 3)!=color(r,j)) matches=false;
          }
          if (matches) { state=r; break; }
          if (r==14) return m.bad("invalid four-mark alphabet");
        }
        join[i][k]={state,added};
      }
    }
    const auto all=(bits{1}<<n)-1;
    for (unsigned i=0; i<length; ++i) {
      auto x=events[i];
      if ((!x.sites && !x.scalar) || x.sites>sites || (x.cut&~all) ||
          size(x.cut)<2 || x.cut==all) return m.bad("invalid event");
      for (unsigned j=0; j<length; ++j) {
        const auto y=events[j];
        const auto overlap=x.cut&y.cut;
        if (i<j && overlap==y.cut) return m.bad("unordered or duplicate event");
        if (!overlap && (x.sites&y.sites)) return m.bad("duplicate sibling grant");
        if (overlap) neighbors[i]|=bits{1}<<j;
      }
    }
    range one{};
    if (!roots.prepare(n) || !terms.add(0,0,integer::word(1)) || !terms.finish(one)) return false;
    for (unsigned i=0; i<=length; ++i)
      if (!evaluate(i)) return false;
    return true;
  }
};
} // namespace

int main(int argc,char** argv) {
  if (argc!=2 || strcmp(argv[1],"--directional")) return 2;
  uint64_t bytes{},limit{};
  if (!read_u64(bytes) || !read_u64(limit)) return 2;
  memory_budget memory{bytes};
  topology_bound_meter work{limit};
  error err{};
  meter m{memory,work,err};
  four_chart chart{{m}};
  if (!read_chart(chart)) return 2;
  auto start=clock_ns();
  const bool ok=chart.run_four();
  const auto elapsed=clock_ns()-start;
  fprintf(stderr,"work=%llu peak=%llu elapsed_ns=%llu terms=%zu top=%llu roots=%zu powers=%zu\n",
          (unsigned long long)work.used,(unsigned long long)memory.peak(),
          (unsigned long long)elapsed,chart.terms.data.size(),(unsigned long long)chart.top_size,
          chart.roots.profiles.data.size(),chart.roots.powers.data.size());
  if (!ok) {
    fprintf(stderr,"%s\n",work.stop!=topology_bound_stop::none ? "work limit" : err.message);
    return 1;
  }
  if (printf("credit\tfirst\tsecond\tthird\tfourth\tcount\n")<0) return 1;
  for (unsigned t=0; t<chart.cap; ++t)
    for (unsigned s=0; s<256; ++s) {
      const auto& v=chart.totals[t*256+s];
      if (v.n && (printf("%u\t%u\t%u\t%u\t%u\t",t,s&3,(s>>2)&3,(s>>4)&3,s>>6)<0 ||
                  !print(v) || putchar('\n')==EOF)) return 1;
    }
  return !!fflush(stdout);
}
