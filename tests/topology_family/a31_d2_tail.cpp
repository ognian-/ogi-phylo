// A31 extension of a30_d2_tail.cpp. Split the chart label into the low
// ordinary credit and high display flags. Preserve every flag while pruning
// the disjoint-forest polynomial. Support both weighted and unit chains.
#include "../../src/topology_family_interface_chain.hpp"

#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::family::joint_scores;

#include "a31_d2_exception.hpp"

struct weighted_tail : chain_chart {
  exceptional larger{roots};
  bool special{};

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
  buffer<integer> bins{m.mem};

  static unsigned rank(unsigned s) {
    // A sixth change requires a slack-four unit-weight query. Only
    // one mark can reach six, and both other scores then lie in [0,2].
    const auto a=s&15, b=(s>>4)&15, c=s>>8;
    if (a==6) return 216+b+3*c;
    if (b==6) return 225+a+3*c;
    if (c==6) return 234+a+3*b;
    return a+6*b+36*c;
  }
  static uint64_t pack(uint64_t u, unsigned s) {
    return contraction(u) | (uint64_t(rank(s))<<56);
  }
  static unsigned unpack(uint64_t key) {
    const auto a = unsigned(key>>56);
    if (a>=234) return a%3 | (((a-234)/3)<<4) | (6<<8);
    if (a>=225) return a%3 | (6<<4) | (((a-225)/3)<<8);
    if (a>=216) return 6 | ((a%3)<<4) | (((a-216)/3)<<8);
    return a%6 | (((a/6)%6)<<4) | ((a/36)<<8);
  }
  unsigned stride() const { return budget==4 ? 243 : 216; }
  static unsigned sub(unsigned x, unsigned y) { return x>y ? x-y : 0; }

  unsigned ordinary(unsigned tag) const {
    // At 255 the low nibble is ordinary credit. Tag 255 itself is
    // forbidden. In either mode ordinary(a+b) <= ordinary(a)+ordinary(b),
    // even on intermediate signed terms where a carry might occur.
    return cap==255 ? tag&15 : tag;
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
      if (item.upper<ordinary(t)) item.upper=ordinary(t);
      if (!outer.add(pack(x.key,scores(x.key)),t,x.value)) return false;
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

  bool join(const node& v) {
    if (v.omit!=none) {
      auto r=plan[v.omit].rows;
      if (!m.work.take(r.end-r.begin)) return false;
      for (auto k=r.begin; k<r.end; ++k) {
        auto x=outer.data[k];
        if (ordinary(x.tag)>=v.need && !outer.add(x.key,x.tag,x.value)) return false;
      }
    }
    const auto a=plan[v.left].rows, b=plan[v.right].rows;
    for (auto k=a.begin; k<a.end; ++k) {
      auto x=outer.data[k];
      if (!m.work.take(b.end-b.begin)) return false;
      for (auto l=b.begin; l<b.end; ++l) {
        auto y=outer.data[l];
        const auto t=x.tag+y.tag;
        if (ordinary(t)<v.need || t>=cap) continue;
        const auto s=unpack(x.key)+unpack(y.key);
        const auto c=contraction(x.key)+contraction(y.key);
        if (price(s)>budget || impossible(c,s)) continue;
        integer z{};
        if (!z.multiply(m,x.value,y.value) || !outer.add(pack(c,s),t,z)) return false;
      }
    }
    return true;
  }

  unsigned prefix{}, goal{};
  bool reroot{};
  // The leading marks each pay one extra credit precisely at score one.
  // Until closure, count any score still <=1 as a possible such credit.
  bool enough(unsigned t, unsigned s, bool final=false) const {
    t=ordinary(t);
    for (unsigned j=0; j<prefix; ++j) {
      auto x=(s>>(4*j))&15;
      t+=final ? x==1 : x<=1;
    }
    return t>=goal;
  }

  // Only for the exceptional mode. Retain the A24 nested grant
  // calculus, changing the local profiles and the root response.
  bool inner_response(unsigned index) {
    const auto cut=events[index].cut;
    const auto grant=events[index].sites;
    uint64_t base{};
    bits inner{};
    uint32_t above{};
    if (!m.work.take(length+n)) return false;
    for (auto t=cut; t; t&=t-1) base+=exceptional::unit(labels[first(t)]);
    for (unsigned j=0; j<length; ++j) {
      auto v=events[j];
      if (v.cut==cut) continue;
      if ((cut&v.cut)==v.cut) inner|=bits{1}<<j;
      if ((cut&v.cut)==cut) above|=v.sites;
    }
    range list{};
    if (!sets(inner,above|grant,list) || !m.work.take(list.end-list.begin)) return false;
    for (auto k=list.begin; k<list.end; ++k) {
      const auto v=terms.data[k];
      const unsigned s=scores(v.key);
      const auto code=contraction(base-contraction(v.key));
      if (!m.work.take(25*(hk+1))) return false;
      for (unsigned i=0; i+(s&15)<=hi; ++i)
        for (unsigned j=0; j+((s>>4)&15)<=hj; ++j)
          for (unsigned t=0; t+(s>>8)<=hk; ++t) {
            const unsigned incr=i|(j<<4)|(t<<8);
            if (price(s+incr)>budget) continue;
            range r{};
            if (!larger.counts(code,incr,r) || !m.work.take(r.end-r.begin)) return false;
            for (auto z=r.begin; z<r.end; ++z) {
              const auto& w=roots.values[z];
              if (impossible(base-exceptional::unit(w.mask),s+incr)) continue;
              integer a{};
              if (!a.multiply(m,v.value,w.value) ||
                  !profile.add(key(w.mask,s+incr),v.tag,a)) return false;
            }
          }
    }
    range entries{};
    if (!profile.finish(entries) || !m.work.take(entries.end-entries.begin)) return false;
    for (auto k=entries.begin; k<entries.end; ++k) {
      auto& v=profile.data[k];
      const auto state=unsigned(contraction(v.key)), s=scores(v.key), t=credit(v.tag);
      if (v.value.neg) return m.bad("negative inner response");
      for (unsigned sign=0; sign<2; ++sign) {
        const auto active=(v.tag&sites)|(sign ? grant : 0u);
        const auto charge=bound(t+size(active&~above)+(sign ? events[index].scalar : 0u));
        if (!terms.add(key(base-exceptional::unit(state),s),(active&above)|(charge<<24),
                       v.value,!sign)) return false;
      }
    }
    return terms.finish(corrections[index]);
  }

  bool close(range r) {
    top_size=r.end-r.begin;
    // After contracting the outer cuts, each remaining named object is a
    // tip with a Fitch mask. Any one may root the unrooted completion. An
    // ambiguous outgroup saves a derivative in the root series.
    const auto base=special ? full : full-chain_series::unit(labels[n]);
    const unsigned h=2+budget;
    for (auto k=r.begin; k<r.end; ++k) {
      const auto x=outer.data[k];
      auto anchor=labels[n];
      auto code=contraction(base-contraction(x.key));
      if (reroot) {
        if (!m.work.take(6)) return false;
        const auto all=contraction(full-contraction(x.key));
        for (unsigned j=4; j<=8; ++j)
          if (chain_series::count(all,j)) { anchor=j; break; }
        code=all-chain_series::unit(anchor);
      }
      const auto s=unpack(x.key);
      if (!m.work.take((h+1)*(h+1)*(h+1))) return false;
      for (unsigned i=0; i+(s&15)<=h; ++i)
        for (unsigned j=0; j+((s>>4)&15)<=h; ++j)
          for (unsigned z=0; z+(s>>8)<=h; ++z) {
            const unsigned delta=i|(j<<4)|(z<<8);
            if (price(s+delta)>budget || !enough(x.tag,s+delta)) continue;
            range res{};
            if (!(special ? larger.counts(code,delta,res) : roots.counts(code,delta,res)) || !m.work.take(res.end-res.begin)) return false;
            for (auto a=res.begin; a<res.end; ++a) {
              const auto& w=roots.values[a];
              const auto total=s+delta+(special ? exceptional::connect(w.mask,anchor) :
                                               chain_series::connect(w.mask,anchor)).added;
              if (price(total)>budget || !enough(x.tag,total,true)) continue;
              integer tmp{};
              if (!tmp.multiply(m,x.value,w.value) ||
                  !bins[stride()*x.tag+rank(total)].plus(m,tmp)) return false;
            }
          }
    }
    return true;
  }

  bool run_tail(unsigned encoded) {
    reroot=(encoded&128)!=0;
    prefix=(encoded/32)&3;
    const unsigned threshold=encoded%32;
    goal=threshold+prefix;
    if (prefix>3 || goal>(cap==255 ? 15u : 31u) || (cap!=32 && cap!=255) || !n || n>chain_series::max_tips || length>max_events ||
        weight_a!=1 || weight_b!=1 || (weight_c!=1 && weight_c!=4) || (budget>3 && (budget>4 || weight_c!=1)) || !prune)
      return m.bad("unsupported tail dimensions");
    special=labels[n]>=10;
    if (special && (labels[n]>14 || budget>2 || reroot))
      return m.bad("unsupported outgroup");
    unsigned ambiguous{},distinguished{},free_components{};
    for (unsigned i=0; i<=n; ++i) {
      if (special) {
        if (i==n) continue; // omit the anchor from the pruning test
        if (labels[i]>=14 || (labels[i]>=10 && ++distinguished>1))
          return m.bad("multiple exceptional interior tips");
        for (unsigned j=0; j<3; ++j)
          free_components+=exceptional::color(labels[i],j)==3;
        // A 333 token needs three free components. Contractions
        // supply at most one component per change. Two bits for
        // these tokens suffice, leaving two for the exception.
        if (free_components+6+budget>=12) return m.bad("ambiguous token bound");
        full+=exceptional::unit(labels[i]);
        continue;
      }
      if (labels[i]>=10 || (labels[i]>=4 && ++ambiguous+6+budget>12))
        return m.bad("unsupported ambiguous degree");
      full += chain_series::unit(labels[i]);
    }
    for (unsigned k=0; k<10; ++k)
      for (unsigned j=0; j<3; ++j)
        if (chain_series::palette[k][j]<3)
          conflicts[j][chain_series::palette[k][j]-1] |= (k<4 ? 255 : 15)*chain_series::unit(k);
    const auto all=(bits{1}<<n)-1;
    // A24 encodes the inside scores in radix five. If the total
    // budget would allow a fifth change, prove separately that no
    // retained event interior can reach it. At a cut, Fitch cost is
    // at most the smaller forced color class. Also, two characters
    // differing at d tips have scores differing by at most d even
    // after either one is flipped globally. This second certificate
    // handles the exterior edges of the 1042 obstruction.
    hi=hj=budget<3 ? 2+budget : 4;
    hk=weight_c==4 ? 2 : hi;
    for (unsigned i=0; i<length; ++i) {
      auto x=events[i];
      if ((!x.sites && !x.scalar) || x.sites>sites || (x.cut&~all) ||
          size(x.cut)<2 || x.cut==all) return m.bad("invalid event");
      if (budget>=3) {
        for (unsigned j=0; j<(weight_c==4 ? 2u : 3u); ++j) {
          unsigned a{}, b{}, same{}, flipped{};
          for (auto q=x.cut; q; q&=q-1) {
            const auto v=chain_series::palette[labels[first(q)]];
            const unsigned z=v[2]==3 ? 3 : 3-v[2];
            a+=v[j]==1; b+=v[j]==2;
            same+=v[j]!=v[2];
            flipped+=v[j]!=z;
          }
          if (a>4 && b>4 && (weight_c!=4 || (same>2 && flipped>2)))
            return m.bad("uncertified inner score");
        }
      }
      for (unsigned j=0; j<length; ++j) {
        const auto y=events[j];
        const auto overlap=x.cut&y.cut;
        if (i<j && overlap==y.cut) return m.bad("unordered or duplicate event");
        if (!overlap && (x.sites&y.sites)) return m.bad("duplicate sibling grant");
        if (overlap) neighbors[i] |= bits{1}<<j;
      }
    }
    range one{};
    if (!m.work.take(length*length*2+n+cap*stride()) || !bins.resize(cap*stride(),m.err) ||
        !roots.prepare(n) || !terms.add(0,0,integer::word(1)) || !terms.finish(one)) return false;
    for (unsigned i=0; i<length; ++i)
      if (!(special ? inner_response(i) : evaluate(i)) || !project_leaf(i)) return false;
    node unit{};
    if (!outer.add(0,0,integer::word(1)) || !outer.finish(unit.rows) ||
        !m.push(plan,unit)) return false;
    unsigned root{};
    if (!build((bits{1}<<length)-1,root)) return false;
    plan[root].need=threshold;
    // The least threshold over every incoming use suffices. A product needs
    // at least its threshold less the other factor's maximum possible credit.
    auto relax=[&](unsigned i,unsigned bound) {
      if (plan[i].need>bound) plan[i].need=bound;
    };
    for (size_t j=plan.size(); j-- > length+1;) {
      auto& v=plan[j];
      if (v.need>v.upper) continue;
      if (v.omit!=none) relax(v.omit,v.need);
      relax(v.left,sub(v.need,plan[v.right].upper));
      relax(v.right,sub(v.need,plan[v.left].upper));
    }
    for (size_t j=length+1; j<plan.size(); ++j) {
      auto& v=plan[j];
      if (v.need<=v.upper && (!join(v) || !outer.finish(v.rows))) return false;
    }
    return threshold>plan[root].upper || close(plan[root].rows);
  }
};

// Reuse A24's checked chart parser and decimal writer.
} // namespace
#define main a24_d2_main
#include "a24_d2.cpp"
#undef main

int main(int argc, char** argv) {
  if (argc!=2 || strcmp(argv[1],"--directional")) return 2;
  unsigned threshold{};
  uint64_t bytes{}, limit{};
  if (!read_small(threshold) || !read_u64(bytes) || !read_u64(limit)) return 2;
  memory_budget memory{bytes};
  topology_bound_meter work{limit};
  error err{};
  meter m{memory,work,err};
  weighted_tail chart{{m}};
  if (!read_chart(chart)) return 2;
  auto start=clock_ns();
  const bool ok=chart.run_tail(threshold);
  fprintf(stderr,"work=%llu peak=%llu elapsed_ns=%llu terms=%zu top=%llu roots=%zu powers=%zu\n",
          (unsigned long long)work.used,(unsigned long long)memory.peak(),
          (unsigned long long)(clock_ns()-start),chart.outer.data.size(),
          (unsigned long long)chart.top_size,chart.roots.profiles.data.size(),
          chart.roots.powers.data.size());
  if (!ok) {
    fprintf(stderr,"%s\n",work.stop!=topology_bound_stop::none ? "work limit" : err.message);
    return 1;
  }
  if (printf("credit\tfirst\tsecond\tthird\tcount\n")<0) return 1;
  for (unsigned t=0; t<chart.cap; ++t)
    for (unsigned k=0; k<chart.stride(); ++k) {
      auto v=chart.bins[t*chart.stride()+k];
      const auto s=weighted_tail::unpack(uint64_t(k)<<56);
      if (v.n && (printf("%u\t%u\t%u\t%u\t",t,s&15,(s>>4)&15,s>>8)<0 ||
                  !print(v) || putchar('\n')==EOF)) return 1;
    }
  return !!fflush(stdout);
}
