// A34 d2. Up to three copies of 2322 or 3322 through slack
// one, or pure inputs through slack two.
// Preserve the A33 credit thresholds, ordinary grants and named bans.
#define main a24_d2_main
#include "a24_d2.cpp"
#undef main

namespace {
using namespace matsen;
using namespace matsen::family::joint_scores;

#ifdef A34_SECOND
constexpr bool second=true;
#else
constexpr bool second=false;
#endif

struct four_chart : chain_chart {
  // At slack two a pair of legal terms can add to eight
  // changes on one axis. Keep four bits per lane during the
  // product. The retained values are at most four.
  static constexpr unsigned step=second ? 4 : 3;
  static constexpr unsigned mask=(1u<<step)-1;
  static constexpr unsigned bits_per_grade=4*(step-1);
  static constexpr unsigned stride=1u<<bits_per_grade;
  static constexpr unsigned low=64-bits_per_grade;
  static constexpr uint64_t contraction(uint64_t u) { return u&((uint64_t{1}<<low)-1); }

  // Profiles are intervals on the ordered set of five pure profiles.
  // Singleton intervals come first. The full interval is free.
  static constexpr unsigned ends[15][2] = {
    {0,0},{1,1},{2,2},{3,3},{4,4},
    {0,1},{1,2},{2,3},{3,4},{0,2},{1,3},{2,4},{0,3},{1,4},{0,4}
  };
  // A 2322 tip can yield four more states outside the intervals.
  // The singleton 2122 also needs a derivative. It cannot arise
  // from ordinary subtrees and is absent on the five pure rays.
  static constexpr unsigned extra_states[5][4] = {
    {2,3,2,2},{3,1,2,2},{3,1,3,2},{3,1,3,3},{2,1,2,2}
  };
  static unsigned color(unsigned i,unsigned j) {
    if (i>=15) return extra_states[i-15][j];
    return j<ends[i][0] ? 1 : j<ends[i][1] ? 3 : 2;
  }
  // An ordinary pure profile needs a tip of that profile or
  // at least one initial ambiguity or change. No pure lane
  // exceeds the checked initial total plus those resources.
  // Each exceptional state needs a 2322 descendant. Each free
  // axis needs a change unless all its tips began free there.
  // Uniform initial ambiguity then gives the original profile,
  // so only 3322 can consume more than three ordinary tokens.
  // For pure inputs only a single-axis ambiguity can occur
  // four times. Four occurrences of two free axes would pay
  // at least four extras. Widen only the four singleton lanes.
  static constexpr uint64_t unit(unsigned i) {
    if (second) return uint64_t{1}<<(i<5 ? 5*i : i<9 ? 25+3*(i-5) : 37+2*(i-9));
    return uint64_t{1}<<(i<5 ? 5*i : 25+2*(i-5)+(i>9));
  }
  static constexpr unsigned maximum(unsigned i) {
    if (second) return i<5 ? 31 : i<9 ? 7 : 3;
    return i<5 ? 31 : i==9 ? 7 : 3;
  }
  static unsigned count(uint64_t u,unsigned i) {
    return (u/unit(i)) & maximum(i);
  }
  static constexpr unsigned compact(unsigned s) {
    if (second) return (s&7) | ((s>>1)&56) | ((s>>2)&448) | ((s>>3)&3584);
    return (s&3) | ((s>>1)&12) | ((s>>2)&48) | ((s>>3)&192);
  }
  static constexpr unsigned scores(uint64_t key) {
    auto t=unsigned(key>>low);
    if (second) return (t&7) | ((t&56)<<1) | ((t&448)<<2) | ((t&3584)<<3);
    return (t&3) | ((t&12)<<1) | ((t&48)<<2) | ((t&192)<<3);
  }
  static uint64_t key(uint64_t u,unsigned s) {
    return contraction(u) | (uint64_t(compact(s))<<low);
  }
  bool over(unsigned s) const {
    unsigned price{};
    for (unsigned j=0; j<4; ++j) price+=extra((s>>(step*j))&mask);
    return price>budget;
  }
  struct link { unsigned state{},added{}; };
  link join[20][20]{};
  uint64_t opposed[4][2]{};
  unsigned unavoidable(uint64_t u,unsigned s) const {
    const auto rest=contraction(full-u);
    for (unsigned j=0; j<4; ++j)
      if ((rest&opposed[j][0]) && (rest&opposed[j][1])) s+=1u<<(step*j);
    return s;
  }
  bool impossible(uint64_t u,unsigned s) const { return over(unavoidable(u,s)); }

  // As in the three-mark chain, differentiate ambiguous tips first.
  // Expand derivatives to three bits per lane for mixed radix iteration.
  // The monomial has five signed radical powers biased by 128.
  static constexpr uint64_t origin=0x8080808080ULL;
  static constexpr unsigned offset(unsigned state) { return bits_per_grade+3*(state-5); }
  static unsigned degree(uint64_t index) {
    unsigned d{};
    for (unsigned j=0; j<4; ++j,index>>=step-1) d+=index&(mask>>1);
    for (; index; index>>=3) d+=index&7;
    return d;
  }
  static int64_t scale(uint64_t index) { return chain_series::scale(degree(index)); }
  bool add(uint64_t key,int64_t a,int64_t b,int64_t k) {
    if (key>>40) return m.overflow();
    int64_t* out{};
    if (!roots.powers.lookup(key,0,out)) return false;
    int64_t v{};
    if (__builtin_mul_overflow(a,b,&v) || __builtin_mul_overflow(v,k,&v) ||
        __builtin_add_overflow(*out,v,out)) return m.overflow();
    return true;
  }
  bool series(unsigned s,uint64_t index,range& out) {
    const unsigned width=(index>>offset(15)) ? 20 : 15;
    if (s>=width) { out={}; return true; }
    if (degree(index)>12) return m.bad("four-mark degree");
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
        if (!m.work.take(width*(width+1)/2)) return false;
        if (pass && s>=5 && s!=14 && index==(uint64_t{1}<<offset(s)) &&
            !add(origin,1,1,1)) return false;
        for (unsigned x=0; x<width; ++x)
          for (unsigned y=x; y<width; ++y) {
            auto v=join[x][y];
            if (v.state!=s) continue;
            const auto used=compact(v.added);
            if (used&~(index|(index>>1)|(second ? index>>2 : 0))) continue;
            const auto rest=index-used;
            for (uint64_t a=rest;;) {
              if (!m.work.take()) return false;
              const uint64_t b=rest-a;
              if ((x!=y || a<=b) && !(x==s && a==index) && !(y==s && b==index)) {
                range l{},r{};
                if (!series(x,a,l)) return false;
                if (l.begin!=l.end) {
                  if (!series(y,b,r)) return false;
                  if (pass && r.begin!=r.end) {
                    const auto div=scale(a)*scale(b)*(1+(x==y && a==b));
                    if (scale(index)%div) return m.bad("inexact four-mark scaling");
                    auto h=scale(index)/div;
                    for (unsigned k=bits_per_grade; k<offset(width); k+=3)
                      h*=roots.choose[(rest>>k)&7][(a>>k)&7];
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
              const auto bit=unsigned(__builtin_ctzll(a));
              const auto digit=second ? bit-bit%3 : bit<8 ? bit&~1u : 8+3*((bit-8)/3);
              const auto one=uint64_t{1}<<digit;
              a=(a-one) | (rest&(one-1));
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
    // Avoid caching the abundant impossible zero-score entries
    // of the second-order root table.
    if (second) {
      if (!m.work.take(4)) return false;
      for (unsigned j=0; j<4; ++j)
        if (!((s>>(step*j))&mask) && (code&opposed[j][0]) && (code&opposed[j][1])) return true;
    }
    if (!roots.profiles.lookup(code,s,saved,&fresh)) return false;
    if (!fresh) { out=*saved; return true; }
    const auto f=count(code,14);
    unsigned total{},pure[4][2]{};
    uint64_t index=compact(s);
    const unsigned width=code>=unit(15) ? 20 : 15;
    if (!m.work.take(4*width)) return false;
    for (unsigned i=0; i<width; ++i) {
      if (i==14) continue;
      const auto c=count(code,i);
      if (i>=5) index |= uint64_t(c)<<offset(i);
      total+=c;
      for (unsigned j=0; j<4; ++j)
        if (color(i,j)<3) pure[j][color(i,j)-1]+=c;
    }
    if (total+f>roots.arith.prepared || !(total+f)) return m.bad("invalid four-mark response");
    for (unsigned j=0; j<4; ++j) {
      const auto v=(s>>(step*j))&mask;
      if ((!v && pure[j][0] && pure[j][1]) || v>pure[j][0] || v>pure[j][1]) return true;
    }
    saved->begin=roots.values.size();
    if (!total) {
      if (!m.push(roots.values,chain_series::response{14,roots.arith.trees[f]})) return false;
    } else {
      for (unsigned state=0; state<width; ++state) {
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
    const auto cut = events[index].cut;
    const auto grant = events[index].sites;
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
    for (auto k = list.begin; k < list.end; ++k) {
      const auto v = terms.data[k];
      const unsigned s = scores(v.key);
      const auto code = contraction(base-contraction(v.key));
      const unsigned h=2+budget;
      if (!m.work.take((h+1)*(h+1)*(h+1)*(h+1))) return false;
      for (unsigned i = 0; i+(s&mask) <= h; ++i)
        for (unsigned j = 0; j+((s>>step)&mask) <= h; ++j)
          for (unsigned l = 0; l+((s>>(step*2))&mask) <= h; ++l)
            for (unsigned q = 0; q+(s>>(step*3)) <= h; ++q) {
              unsigned incr = i | (j<<step) | (l<<(step*2)) | (q<<(step*3));
              if (over(s+incr)) continue;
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
        for (unsigned sign = 0; sign < 2; ++sign) {
          const auto active = (v.tag&sites) | (sign ? grant : 0u);
          const auto charge = bound(t+size(active & ~above)+(sign ? events[index].scalar : 0u));
          if (charge>=cap) continue;
          if (!terms.add(key(base-unit(state),s),(active & above) | (charge<<24),
                         v.value,!sign)) return false;
        }
    }
    return terms.finish(corrections[index]);
  }

  // For a mask of available outer cuts, take either a product of disconnected
  // components or a deletion and the product containing a chosen pivot.
  static constexpr unsigned none = ~0u;
  struct node {
    bits mask{};
    unsigned upper{}, need{none}, left{}, right{}, omit{none};
    range rows{};
  };
  buffer<node> plan{m.mem,true};
  polynomial outer{m};
  static unsigned sub(unsigned x,unsigned y) { return x>y ? x-y : 0; }
  unsigned prefix{};
  // On input weight_a is the minimum total credit and weight_b is
  // the mask of score-one refunds. All four marks have weight one.
  bool enough(unsigned t,unsigned s,bool final=false) const {
    for (unsigned j=0; j<4; ++j) {
      auto x=(s>>(step*j))&mask;
      if ((weight_b>>j)&1) t+=final ? x==1 : x<=1;
    }
    return t>=weight_a;
  }
  bool possible(unsigned t,uint64_t cut,unsigned s,unsigned need) const {
    if (t+prefix<need) return false;
    s=unavoidable(cut,s);
    if (over(s)) return false;
    for (unsigned j=0; j<4; ++j)
      if ((weight_b>>j)&1) t+=((s>>(step*j))&mask)<=1;
    return t>=need;
  }
  // Every top sibling closes its own repeated grant sites. Distinct siblings
  // never own the same grant. No later operation decreases the resulting credit.
  bool project_leaf(unsigned i) {
    node item{};
    item.mask = bits{1}<<i;
    auto r = corrections[i];
    for (auto k=r.begin; k<r.end; ++k) {
      auto x = terms.data[k];
      const auto t = credit(x.tag) + size(x.tag & sites);
      if (t >= cap) continue;  // named ban or beyond the range of interest
      if (item.upper<t) item.upper=t;
      if (!outer.add(x.key,t,x.value)) return false;
    }
    return outer.finish(item.rows) && m.push(plan,item);
  }

  bool build(bits mask, unsigned& id) {
    if (!m.work.take(plan.size()+length*2)) return false;
    for (unsigned k=length; k<plan.size(); ++k)
      if (plan[k].mask==mask) { id=k; return true; }
    bits component=mask&-mask, front=component;
    while (front) {
      const auto next=neighbors[first(front)] & mask & ~component;
      component |= next;
      front = (front&(front-1)) | next;
    }
    node v{};
    v.mask=mask;
    if (component!=mask) {
      if (!build(component,v.left) || !build(mask^component,v.right)) return false;
    } else {
      unsigned best{};
      for (auto a=mask; a; a&=a-1) {
        const auto i=first(a), d=size(neighbors[i]&mask);
        if (d>best) { best=d; v.left=i; }
      }
      if (!build(mask ^ (bits{1}<<v.left),v.omit) ||
          !build(mask & ~neighbors[v.left],v.right)) return false;
    }
    v.upper=plan[v.left].upper+plan[v.right].upper;
    if (v.omit!=none && plan[v.omit].upper>v.upper) v.upper=plan[v.omit].upper;
    id=unsigned(plan.size());
    return m.push(plan,v);
  }

  bool combine(const node& v) {
    if (v.omit!=none) {
      auto r=plan[v.omit].rows;
      if (!m.work.take(r.end-r.begin)) return false;
      for (auto k=r.begin; k<r.end; ++k) {
        auto x=outer.data[k];
        if (possible(x.tag,contraction(x.key),scores(x.key),v.need) && !outer.add(x.key,x.tag,x.value)) return false;
      }
    }
    const auto a=plan[v.left].rows, b=plan[v.right].rows;
    for (auto k=a.begin; k<a.end; ++k) {
      auto x=outer.data[k];
      if (!m.work.take(b.end-b.begin)) return false;
      for (auto l=b.begin; l<b.end; ++l) {
        auto y=outer.data[l];
        const auto t=x.tag+y.tag;
        if (t+prefix<v.need || t>=cap) continue;
        const auto s=scores(x.key)+scores(y.key);
        const auto c=contraction(x.key)+contraction(y.key);
        if (!possible(t,c,s,v.need)) continue;
        integer z{};
        if (!z.multiply(m,x.value,y.value) || !outer.add(key(c,s),t,z)) return false;
      }
    }
    return true;
  }

  template<class T> void release_prefix(pages<T>& store,size_t count) {
    for (size_t j=0; j<count/store.page; ++j) {
      m.mem.deallocate(store.list[j]);
      store.list[j]=nullptr;
    }
  }

  bool close(range r) {
    top_size=r.end-r.begin;
    // Keep only the pages that can be read by the final junction.
    outer.active.data={};
    outer.active.slots={};
    if (r.begin<r.end) {
      release_prefix(outer.data.digits,outer.data.rows[r.begin].offset);
      release_prefix(outer.data.rows,r.begin);
    }
    const unsigned h=2+budget;
    const auto base=full-unit(labels[n]);
    for (auto k=r.begin; k<r.end; ++k) {
      const auto x=outer.data[k];
      const auto s=scores(x.key);
      const auto code=contraction(base-contraction(x.key));
      if (!m.work.take((h+1)*(h+1)*(h+1)*(h+1))) return false;
      for (unsigned i=0; i+(s&mask)<=h; ++i)
        for (unsigned j=0; j+((s>>step)&mask)<=h; ++j)
          for (unsigned l=0; l+((s>>(step*2))&mask)<=h; ++l)
            for (unsigned q=0; q+(s>>(step*3))<=h; ++q) {
              const auto delta=i | (j<<step) | (l<<(step*2)) | (q<<(step*3));
              if (over(s+delta) || !enough(x.tag,s+delta)) continue;
              range res{};
              if (!counts(code,delta,res) || !m.work.take(res.end-res.begin)) return false;
              for (auto a=res.begin; a<res.end; ++a) {
                const auto& w=roots.values[a];
                const auto total=s+delta+join[w.mask][labels[n]].added;
                if (over(total) || !enough(x.tag,total,true)) continue;
                integer temp{};
                if (!temp.multiply(m,x.value,w.value) ||
                    !totals[x.tag*stride+compact(total)].plus(m,temp)) return false;
              }
            }
    }
    return true;
  }

  bool run_four() {
    if (!n || n>=127 || length>max_events || budget>(second ? 2u : 1u) || weight_a>31 || weight_b>15 || weight_c!=1 || cap!=32 || !prune)
      return m.bad("four-mark dimensions");
    if (!m.work.take(cap*stride+length*length*2+n+20*20*80) ||
        !totals.resize(cap*stride,m.err)) return false;
    unsigned special{},pure[5]{};
    for (unsigned i=0; i<=n; ++i) {
      const auto x=labels[i];
      if (x<5) ++pure[x];
      else if (second || (x!=9 && x!=15) || ++special>3 ||
               (x==9 ? count(full,15) : count(full,9))) return m.bad("invalid ambiguity");
      full+=unit(x);
    }
    for (auto v:pure)
      if (v+special+8+budget>31) return m.bad("pure lane may overflow");
    for (unsigned i=0; i<(second ? 15u : 20u); ++i) {
      for (unsigned j=0; j<4; ++j)
        if (color(i,j)<3) opposed[j][color(i,j)-1]|=maximum(i)*unit(i);
      for (unsigned k=0; k<(second ? 15u : 20u); ++k) {
        unsigned added{},state{};
        for (unsigned r=0; r<20; ++r) {
          bool matches=true;
          for (unsigned j=0; j<4; ++j) {
            const auto v=color(i,j)&color(k,j);
            if (!v) added|=1u<<(step*j);
            if ((v ? v : 3)!=color(r,j)) matches=false;
          }
          if (matches) { state=r; break; }
          if (r==19) return m.bad("invalid four-mark alphabet");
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
    prefix=__builtin_popcount(weight_b);
    for (unsigned i=0; i<length; ++i)
      if (!evaluate(i) || !project_leaf(i)) return false;
    node unit{};
    if (!outer.add(0,0,integer::word(1)) || !outer.finish(unit.rows) ||
        !m.push(plan,unit)) return false;
    unsigned root{};
    if (!build((bits{1}<<length)-1,root)) return false;
    const auto threshold=sub(weight_a,prefix);
    plan[root].need=weight_a;
    // The child inherits its parent's total goal less only the
    // ordinary credit available from its sibling. The possible
    // global refunds remain in the child's bound exactly once.
    auto relax=[&](unsigned i,unsigned bound) {
      if (plan[i].need>bound) plan[i].need=bound;
    };
    for (size_t j=plan.size(); j-- > length+1;) {
      auto& v=plan[j];
      if (v.need>v.upper+prefix) continue;
      if (v.omit!=none) relax(v.omit,v.need);
      relax(v.left,sub(v.need,plan[v.right].upper));
      relax(v.right,sub(v.need,plan[v.left].upper));
    }
    for (size_t j=length+1; j<plan.size(); ++j) {
      auto& v=plan[j];
      if (v.need<=v.upper+prefix && (!combine(v) || !outer.finish(v.rows))) return false;
    }
    return threshold>plan[root].upper || close(plan[root].rows);
  }
};

static_assert(second ? four_chart::unit(14)*4<(uint64_t{1}<<52) :
                       four_chart::unit(19)*4==(uint64_t{1}<<56));
static_assert([] {
  unsigned n{};
  for (unsigned u=0; u<four_chart::stride; ++u) {
    auto key=uint64_t(u)<<four_chart::low;
    auto s=four_chart::scores(key);
    if (four_chart::compact(s)!=u) return false;
    unsigned price{};
    for (unsigned j=0; j<4; ++j) {
      const auto x=(s>>(four_chart::step*j))&four_chart::mask;
      if (x>2) price+=x-2;
    }
    if (price<=(second ? 2u : 1u)) ++n;
  }
  return n==(second ? 351u : 189u);
}());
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
    for (unsigned s=0; s<chart.stride; ++s) {
      const auto& v=chart.totals[t*chart.stride+s];
      const auto width=chart.step-1, mask=chart.mask>>1;
      if (v.n && (printf("%u\t%u\t%u\t%u\t%u\t",t,s&mask,(s>>width)&mask,
                         (s>>(2*width))&mask,s>>(3*width))<0 ||
                  !print(v) || putchar('\n')==EOF)) return 1;
    }
  return !!fflush(stdout);
}
