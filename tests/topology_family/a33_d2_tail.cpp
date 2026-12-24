// A33 d2. Propagate a bound on total credit, including the
// contingent refunds, through the signed forest calculation. Adapted
// from A32 for unit-weight triples through slack five.
#include "../../src/topology_family_interface_chain.hpp"

#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::family::joint_scores;

struct weighted_tail : chain_chart {
  using core = chain_series;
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

  // At most eleven paid changes and one ambiguous input
  // create at most 14 free color components in all. A 333 token needs three of them, so its fourth bit can
  // hold the top bit of a three-by-three-bit score. Contractions
  // on the outer table therefore use arithmetic modulo 2^55.
  static constexpr uint64_t forest(uint64_t u) { return u & ((uint64_t{1}<<55)-1); }
  static constexpr unsigned rank(unsigned s) {
    return (s&7) | ((s>>1)&56) | ((s>>2)&448);
  }
  static constexpr uint64_t pack(uint64_t u,unsigned s) {
    return forest(u) | (uint64_t(rank(s))<<55);
  }
  static constexpr unsigned unpack(uint64_t key) {
    const auto a=unsigned(key>>55);
    return (a&7) | ((a&56)<<1) | ((a&448)<<2);
  }
  static constexpr unsigned stride() { return 512; }
  static unsigned sub(unsigned x, unsigned y) { return x>y ? x-y : 0; }

  // Every surviving term names a partially contracted forest.
  // Its current paid score cannot decrease. Opposite forced colors
  // in the remaining forest demand at least one further change.
  bool possible(unsigned t,uint64_t cut,unsigned s,unsigned need) {
    if (t+prefix<need) return false;
    const auto rest=full-cut;
    for (unsigned j=0; j<3; ++j)
      if ((rest & conflicts[j][0]) && (rest & conflicts[j][1])) s+=1u<<(4*j);
    if (price(s)>budget) return false;
    for (unsigned j=0; j<prefix; ++j)
      t+=((s>>(4*j))&15)<=1;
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
        if (possible(x.tag,forest(x.key),unpack(x.key),v.need) && !outer.add(x.key,x.tag,x.value)) return false;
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
        const auto s=unpack(x.key)+unpack(y.key);
        const auto c=forest(x.key)+forest(y.key);
        if (!possible(t,c,s,v.need)) continue;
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

  template<class T> void release_prefix(pages<T>& store,size_t count) {
    for (size_t j=0; j<count/store.page; ++j) {
      m.mem.deallocate(store.list[j]);
      store.list[j]=nullptr;
    }
  }

  bool close(range r) {
    top_size=r.end-r.begin;
    // After contracting the outer cuts, each remaining named object is a
    // tip with a Fitch mask. Any one may root the unrooted completion. An
    // ambiguous outgroup saves a derivative in the root series.
    // Keep only the pages that can be read by the final junction.
    outer.active.data={};
    outer.active.slots={};
    if (r.begin<r.end) {
      release_prefix(outer.data.digits,outer.data.rows[r.begin].offset);
      release_prefix(outer.data.rows,r.begin);
    }
    const unsigned h=2+budget;
    for (auto k=r.begin; k<r.end; ++k) {
      const auto x=outer.data[k];
      auto anchor=labels[n];
      if (!m.work.take(6)) return false;
      const auto all=forest(full-forest(x.key));
      for (unsigned j=4; j<=8; ++j)
        if (chain_series::count(all,j)) { anchor=j; break; }
      const auto code=all-core::unit(anchor);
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
              const auto total=s+delta+core::connect(w.mask,anchor).added;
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
    if (!reroot || goal>31 || cap!=32 || !n || n>chain_series::max_tips ||
        length>max_events || weight_a!=1 || weight_b!=1 || weight_c!=1 ||
        budget>5 || !prune) return m.bad("unsupported tail dimensions");
    unsigned ambiguous{};
    for (unsigned i=0; i<=n; ++i) {
      if (labels[i]>=10 || (labels[i]>=4 && ++ambiguous>1))
        return m.bad("at most one ordinary ambiguity");
      full+=core::unit(labels[i]);
    }
    for (unsigned k=0; k<10; ++k)
      for (unsigned j=0; j<3; ++j)
        if (chain_series::palette[k][j]<3)
          conflicts[j][chain_series::palette[k][j]-1] |= (k<4 ? 255 : 15)*chain_series::unit(k);
    const auto all=(bits{1}<<n)-1;
    // A24 encodes each interior in radix five. Certify the
    // minority bound on all event cuts separately from the root.
    hi=hj=hk=budget<3 ? 2+budget : 4;
    for (unsigned i=0; i<length; ++i) {
      auto x=events[i];
      if ((!x.sites && !x.scalar) || x.sites>sites || (x.cut&~all) ||
          size(x.cut)<2 || x.cut==all) return m.bad("invalid event");
      if (budget>=3) {
        for (unsigned j=0; j<3; ++j) {
          unsigned a{}, b{};
          for (auto q=x.cut; q; q&=q-1) {
            const auto v=core::palette[labels[first(q)]][j];
            a+=v==1; b+=v==2;
          }
          if (a>4 && b>4)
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
      if (!evaluate(i) || !project_leaf(i)) return false;
    node unit{};
    if (!outer.add(0,0,integer::word(1)) || !outer.finish(unit.rows) ||
        !m.push(plan,unit)) return false;
    unsigned root{};
    if (!build((bits{1}<<length)-1,root)) return false;
    plan[root].need=goal;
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
      if (v.need<=v.upper+prefix && (!join(v) || !outer.finish(v.rows))) return false;
    }
    return threshold>plan[root].upper || close(plan[root].rows);
  }
};

// Every admissible grade must round-trip without using a bit
// of the forest. In particular all three seventh changes fit.
static_assert([] {
  unsigned n{};
  constexpr auto high = (uint64_t{1}<<55)-1;
  for (unsigned i=0; i<=7; ++i)
    for (unsigned j=0; j<=7; ++j)
      for (unsigned k=0; k<=7; ++k) {
        if ((i>2 ? i-2 : 0)+(j>2 ? j-2 : 0)+(k>2 ? k-2 : 0)>5) continue;
        const auto s=i|(j<<4)|(k<<8);
        const auto key=weighted_tail::pack(high,s);
        if (weighted_tail::unpack(key)!=s || weighted_tail::forest(key)!=high) return false;
        ++n;
      }
  return n==262;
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
  if (printf("credit\tfirst\tsecond\tthird\tcount\n")<0) return 1;
  for (unsigned t=0; t<chart.cap; ++t)
    for (unsigned k=0; k<chart.stride(); ++k) {
      auto v=chart.bins[t*chart.stride()+k];
      const auto s=weighted_tail::unpack(uint64_t(k)<<55);
      if (v.n && (printf("%u\t%u\t%u\t%u\t",t,s&15,(s>>4)&15,s>>8)<0 ||
                  !print(v) || putchar('\n')==EOF)) return 1;
    }
  return !!fflush(stdout);
}
