// A35 d2. Preserve up to fifteen named incidence bits through the
// weighted four-mark exchange chart. Lower nine site bits remain
// available for recurring physical grants. Only these earn credit.
#include "../../src/topology_family_interface_chain.hpp"

#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::family::joint_scores;

#include "a33_d2_pair.hpp"

constexpr bool joint=true;
constexpr uint32_t labels_mask=0xfffe00;
using paired_tips=paired_series<joint>;

struct weighted_tail : chain_chart {
  paired_tips larger{roots};
  static constexpr unsigned extra_bits=3;
  static constexpr unsigned last=3;
  static uint64_t unit(unsigned k) { return paired_tips::unit(k)<<extra_bits; }
  unsigned due(unsigned s) const { return price(s&4095)+4*extra(s>>12); }

  // At most one changed tip lies below the anchor. In any disjoint
  // forest the total 163 score therefore differs from the 1042
  // score by at most one. A24 retains ordinary score sums through
  // four on the joint mode. Three low bits safely carry the fourth
  // score in every retained interior. This permits the unchanged
  // A24 set product on all named event interiors.
  static uint64_t interior(uint64_t u) { return u&~uint64_t{7}; }
  static unsigned inside_score(uint64_t k) {
    return scores(k)|(unsigned(k&7)<<12);
  }
  static uint64_t inside_key(uint64_t u,unsigned s) {
    return key(u|(s>>12),s&4095);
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
  table<integer> bins{m};

  // The interior score of the fourth mark fits in the three
  // reserved low bits. The outer product packs all four scores
  // at once, leaving the full 53 bits of the paired profile.
  static constexpr unsigned offset=53;
  static constexpr unsigned rank(unsigned s) {
    return (s&15)+7*((s>>4)&15)+49*((s>>8)&15)+343*(s>>12);
  }
  static uint64_t pack(uint64_t u,unsigned s) {
    return (contraction(u)>>3) | (uint64_t(rank(s))<<offset);
  }
  static uint64_t outer_forest(uint64_t key) {
    return contraction(key<<3);
  }
  static constexpr unsigned unpack(uint64_t key) {
    const auto a=unsigned(key>>offset);
    return a%7 | (((a/7)%7)<<4) | (((a/49)%7)<<8) | ((a/343)<<12);
  }
  static constexpr unsigned stride() { return 7*7*7*4; }
  static unsigned sub(unsigned x, unsigned y) { return x>y ? x-y : 0; }

  unsigned ordinary(unsigned tag) const {
    // At 255 the low nibble is ordinary credit. Tag 255 itself is
    // forbidden. Ordinary(a+b) <= ordinary(a)+ordinary(b),
    // even on intermediate signed terms where a carry might occur.
    return tag&15;
  }

  // Every top sibling closes its own repeated grant sites. Distinct siblings
  // never own the same grant. No later operation decreases the resulting credit.
  bool project_leaf(unsigned i) {
    node item{};
    item.mask = bits{1}<<i;
    auto r = corrections[i];
    for (auto k=r.begin; k<r.end; ++k) {
      auto x = terms.data[k];
      const auto t = credit(x.tag) + size(x.tag & sites & ~labels_mask);
      if (t >= cap) continue;  // named ban or beyond the range of interest
      if (item.upper<ordinary(t)) item.upper=ordinary(t);
      if (!outer.add(pack(interior(x.key),inside_score(x.key)),t|(x.tag&labels_mask),x.value)) return false;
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
        if (x.tag&y.tag&labels_mask) return m.bad("repeated event flag");
        const auto t=x.tag+y.tag;
        if (ordinary(t)<v.need || (t&511)>=cap) continue;
        const auto s=unpack(x.key)+unpack(y.key);
        const auto c=outer_forest(x.key)+outer_forest(y.key);
        if (due(s)>budget || impossible(c,s&4095)) continue;
        integer z{};
        if (!z.multiply(m,x.value,y.value) || !outer.add(pack(c,s),t,z)) return false;
      }
    }
    return true;
  }

  // Within an event only one distinguished tip can occur.
  bool inner_response(unsigned index) {
    const auto cut=events[index].cut;
    const auto grant=events[index].sites;
    uint64_t base{};
    bits inner{};
    // A named flag remains visible even after all enclosing
    // grant edges have closed. It must not be paid as a site.
    uint32_t above=labels_mask;
    if (!m.work.take(length+n)) return false;
    for (auto t=cut; t; t&=t-1) base+=unit(labels[first(t)]);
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
      const unsigned s=inside_score(v.key);
      if ((s>>12)>((s>>8)&15)+1) return m.bad("fourth credit overflow");
      const auto code=contraction(base-contraction(interior(v.key)))>>extra_bits;
      if (!m.work.take(25*(hk+1)*(last+1))) return false;
      for (unsigned i=0; i+(s&15)<=hi; ++i)
        for (unsigned j=0; j+((s>>4)&15)<=hj; ++j)
          for (unsigned t=0; t+((s>>8)&15)<=hk; ++t)
          for (unsigned d=0; d+(s>>12)<=last; ++d) {
            const unsigned incr=i|(j<<4)|(t<<8)|(d<<12);
            if (due(s+incr)>budget) continue;
            range r{};
            if (!larger.counts(code,incr,r) || !m.work.take(r.end-r.begin)) return false;
            for (auto z=r.begin; z<r.end; ++z) {
              const auto& w=roots.values[z];
              if (w.mask>=paired_tips::separated) return m.bad("mixed event profile");
              if (impossible(base-unit(w.mask),(s+incr)&4095)) continue;
              integer a{};
              if (!a.multiply(m,v.value,w.value) ||
                  !profile.add(inside_key(uint64_t(w.mask)<<extra_bits,s+incr),v.tag,a)) return false;
            }
          }
    }
    range entries{};
    if (!profile.finish(entries) || !m.work.take(entries.end-entries.begin)) return false;
    for (auto k=entries.begin; k<entries.end; ++k) {
      auto& v=profile.data[k];
      const auto state=unsigned(contraction(v.key)>>extra_bits), s=inside_score(v.key), t=credit(v.tag);
      if (v.value.neg) return m.bad("negative inner response");
      for (unsigned sign=0; sign<2; ++sign) {
        const auto active=(v.tag&sites)|(sign ? grant : 0u);
        const auto charge=bound(t+size(active&~above)+(sign ? events[index].scalar : 0u));
        if (!terms.add(inside_key(base-unit(state),s),(active&above)|(charge<<24),
                       v.value,!sign)) return false;
      }
    }
    return terms.finish(corrections[index]);
  }

  bool close(range r) {
    top_size=r.end-r.begin;
    const auto anchor=labels[n];
    const unsigned h=2+budget;
    for (auto k=r.begin; k<r.end; ++k) {
      const auto x=outer.data[k];
      const auto code=contraction(full-outer_forest(x.key))>>extra_bits;
      const auto s=unpack(x.key);
      if (!m.work.take((h+1)*(h+1)*(h+1)*(last+1))) return false;
      for (unsigned i=0; i+(s&15)<=h; ++i)
        for (unsigned j=0; j+((s>>4)&15)<=h; ++j)
          for (unsigned z=0; z+((s>>8)&15)<=h; ++z)
          for (unsigned d=0; d+(s>>12)<=last; ++d) {
            const unsigned delta=i|(j<<4)|(z<<8)|(d<<12);
            if (due(s+delta)>budget) continue;
            range res{};
            if (!larger.counts(code,delta,res) || !m.work.take(res.end-res.begin)) return false;
            for (auto a=res.begin; a<res.end; ++a) {
              const auto& w=roots.values[a];
              const auto total=s+delta+paired_tips::connect(w.mask,anchor).added;
              if (due(total)>budget) continue;
              integer tmp{};
              if (!tmp.multiply(m,x.value,w.value) ||
                  !bins.add(rank(total),x.tag,tmp)) return false;
            }
          }
    }
    return true;
  }

  bool run_tail(unsigned threshold) {
    if (threshold>15 || cap!=255 || !n || n>=128 || n>chain_series::max_tips ||
        length>max_events || weight_a!=1 || weight_b!=1 || weight_c!=1 ||
        budget>4 || !prune || labels[n]!=paired_tips::anchor)
      return m.bad("unsupported paired dimensions");
    bits exceptional{};
    unsigned seen{};
    for (unsigned i=0; i<n; ++i) {
      auto x=labels[i];
      if (x==10 || x==15) {
        if (seen&(1u<<x)) return m.bad("duplicate exceptional tip");
        seen|=1u<<x;
        exceptional|=bits{1}<<i;
      } else if (x>=4 && x!=9) return m.bad("unexpected tip");
      full+=unit(x);
    }
    // Reserve all three low bits in full. The inside product
    // tests conflicts by subtracting contracted terms, including
    // their fourth score. This prevents a borrow into a counter.
    full|=7;
    // A non-pure component needs a free input or a new change on a
    // free axis. At most six changes on each axis plus at most one
    // free input per axis fit each three-bit counter.
    unsigned free{};
    for (unsigned i=0; i<n; ++i) free+=labels[i]==9 || labels[i]==10;
    if (free>1) return m.bad("too many ambiguous tips");
    for (unsigned k=0; k<10; ++k)
      for (unsigned j=0; j<3; ++j)
        if (chain_series::palette[k][j]<3)
          conflicts[j][chain_series::palette[k][j]-1]|=(k<4 ? 127 : 7)*unit(k);
    const auto all=(bits{1}<<n)-1;
    hi=hj=hk=budget<3 ? 2+budget : 4;
    uint32_t named{};
    for (unsigned i=0; i<length; ++i) {
      auto x=events[i];
      if ((!x.sites && !x.scalar) || x.sites>sites || (x.cut&~all) ||
          size(x.cut)<2 || x.cut==all) return m.bad("invalid event");
      if (x.sites&named) return m.bad("repeated event flag");
      named|=x.sites&labels_mask;
      if (size(x.cut&exceptional)>1) return m.bad("mixed event interior");
      if (budget>=3)
        for (unsigned j=0; j<3; ++j) {
          unsigned a{},b{};
          for (auto q=x.cut; q; q&=q-1) {
            const auto v=paired_tips::color(labels[first(q)],j);
            a+=v==1; b+=v==2;
          }
          if (a>4 && b>4) return m.bad("uncertified inner score");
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
    if (!m.work.take(length*length*2+n) ||
        !roots.prepare(n) || !terms.add(0,0,integer::word(1)) || !terms.finish(one)) return false;
    for (unsigned i=0; i<length; ++i)
      if (!inner_response(i) || !project_leaf(i)) return false;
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

static_assert([] {
  for (unsigned j=0; j<weighted_tail::stride(); ++j) {
    const auto score=weighted_tail::unpack(uint64_t(j)<<53);
    if (weighted_tail::rank(score)!=j) return false;
  }
  return true;
}());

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
  if (puts("credit\tfirst\tsecond\tthird\tfourth\tcount")<0) return 1;
  for (const auto& bin:chart.bins.data) {
    if (!bin.value.n) continue;
    const auto s=weighted_tail::unpack(uint64_t(bin.key)<<weighted_tail::offset);
    if (bin.value.neg || printf("%u\t%u\t%u\t%u\t%u\t",bin.tag,s&15,(s>>4)&15,(s>>8)&15,s>>12)<0 ||
        !print(bin.value) || putchar('\n')==EOF) return 1;
  }
  return !!fflush(stdout);
}
