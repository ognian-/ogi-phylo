// Count a high-credit tail of A24's directional chain through total excess three.
// The existing recurrence handles the interior of every named cut. The outer
// forest gets a separate radix and an exact degree restriction on credits.
#include "../../src/topology_family_interface_chain.hpp"

#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::family::joint_scores;

struct tail : chain_chart {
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
    return (s&15) + 6*((s>>4)&15) + 36*(s>>8);
  }
  static uint64_t pack(uint64_t u, unsigned s) {
    return contraction(u) | (uint64_t(rank(s))<<56);
  }
  static unsigned unpack(uint64_t key) {
    const auto a = unsigned(key>>56);
    return a%6 | (((a/6)%6)<<4) | ((a/36)<<8);
  }
  static unsigned sub(unsigned x, unsigned y) { return x>y ? x-y : 0; }

  // Every top sibling closes its own repeated grant sites. Distinct siblings
  // never own the same grant. No later operation decreases the resulting credit.
  bool project_leaf(unsigned i) {
    node item{};
    item.mask = bits{1}<<i;
    auto r = corrections[i];
    for (auto k=r.begin; k<r.end; ++k) {
      auto x = terms.data[k];
      const auto t = credit(x.tag) + size(x.tag & sites);
      if (t >= 32) continue;  // named ban or beyond the range of interest
      if (item.upper<t) item.upper=t;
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
        if (x.tag>=v.need && !outer.add(x.key,x.tag,x.value)) return false;
      }
    }
    const auto a=plan[v.left].rows, b=plan[v.right].rows;
    for (auto k=a.begin; k<a.end; ++k) {
      auto x=outer.data[k];
      if (!m.work.take(b.end-b.begin)) return false;
      for (auto l=b.begin; l<b.end; ++l) {
        auto y=outer.data[l];
        const auto t=x.tag+y.tag;
        if (t<v.need || t>=32) continue;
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
    for (unsigned j=0; j<prefix; ++j) {
      auto x=(s>>(4*j))&15;
      t+=final ? x==1 : x<=1;
    }
    return t>=goal;
  }

  bool close(range r) {
    top_size=r.end-r.begin;
    // After contracting the outer cuts, each remaining named object is a
    // tip with a Fitch mask. Any one may root the unrooted completion. An
    // ambiguous outgroup saves a derivative in the root series.
    const auto base=full-chain_series::unit(labels[n]);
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
            if (!roots.counts(code,delta,res) || !m.work.take(res.end-res.begin)) return false;
            for (auto a=res.begin; a<res.end; ++a) {
              const auto& w=roots.values[a];
              const auto total=s+delta+chain_series::connect(w.mask,anchor).added;
              if (price(total)>budget || !enough(x.tag,total,true)) continue;
              integer tmp{};
              if (!tmp.multiply(m,x.value,w.value) ||
                  !bins[216*x.tag+rank(total)].plus(m,tmp)) return false;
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
    if (prefix>3 || goal>31 || cap!=32 || !n || n>chain_series::max_tips || length>max_events ||
        weight_a!=1 || weight_b!=1 || weight_c!=1 || budget>3 || !prune)
      return m.bad("unsupported tail dimensions");
    unsigned ambiguous{};
    for (unsigned i=0; i<=n; ++i) {
      if (labels[i]>=10 || (labels[i]>=4 && ++ambiguous+6+budget>12))
        return m.bad("unsupported ambiguous degree");
      full += chain_series::unit(labels[i]);
    }
    for (unsigned k=0; k<10; ++k)
      for (unsigned j=0; j<3; ++j)
        if (chain_series::palette[k][j]<3)
          conflicts[j][chain_series::palette[k][j]-1] |= (k<4 ? 255 : 15)*chain_series::unit(k);
    const auto all=(bits{1}<<n)-1;
    hi=hj=hk=2;
    for (unsigned i=0; i<length; ++i) {
      auto x=events[i];
      if ((!x.sites && !x.scalar) || x.sites>sites || (x.cut&~all) ||
          size(x.cut)<2 || x.cut==all) return m.bad("invalid event");
      // Even if all free tips take the majority color, this cut and every
      // disjoint forest in it cost at most two per mark. The old inner score
      // encoding therefore suffices even when the outer budget is three.
      for (unsigned j=0; j<3; ++j) {
        unsigned a{}, b{};
        for (auto q=x.cut; q; q&=q-1) {
          const auto state=chain_series::palette[labels[first(q)]][j];
          a+=state==1; b+=state==2;
        }
        if (a>2 && b>2) return m.bad("inner score bound exceeded");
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
    if (!m.work.take(length*length*2+n+32*216) || !bins.resize(32*216,m.err) ||
        !roots.prepare(n) || !terms.add(0,0,integer::word(1)) || !terms.finish(one)) return false;
    for (unsigned i=0; i<length; ++i)
      if (!evaluate(i) || !project_leaf(i)) return false;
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
  tail chart{{m}};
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
  for (unsigned t=threshold%32; t<32; ++t)
    for (unsigned k=0; k<216; ++k) {
      auto v=chart.bins[t*216+k];
      if (v.n && (printf("%u\t%u\t%u\t%u\t",t,k%6,(k/6)%6,k/36)<0 ||
                  !print(v) || putchar('\n')==EOF)) return 1;
    }
  return !!fflush(stdout);
}
