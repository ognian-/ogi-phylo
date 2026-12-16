#include "../../src/larch3_joint_window.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;
using temporal::node;
using window::mode;

#define CHECK(v) do { if (!(v)) {fprintf(stderr,"window %d: %s\n",__LINE__,#v);abort();} } while(0)

uint64_t rng=615783;
unsigned pick(unsigned n) {
  rng^=rng<<13; rng^=rng>>7; rng^=rng<<17;
  return rng%n;
}

// Independent original-site Sankoff table with the reference above the root.
unsigned score(unsigned n,unsigned sites,const uint8_t* masks,const node* input) {
  bool seen[40]{};
  unsigned sum{};
  for (unsigned j=0;j<sites;++j) {
    unsigned price[40][4]{};
    for (unsigned i=0;i<n;++i)
      for (unsigned s=0;s<4;++s) price[i][s]=masks[(i+1)*sites+j]&(1u<<s)?0:100;
    for (unsigned i=n;i<2*n-1;++i) {
      auto a=input[i-n];
      const unsigned children[]{a.left,a.right};
      for (auto k:children) {
        CHECK(k<i && (j || !seen[k])); seen[k]=true;
        for (unsigned s=0;s<4;++s) {
          unsigned best=100;
          for (unsigned b=0;b<4;++b) {
            unsigned value=price[k][b]+(s!=b);
            if(value<best) best=value;
          }
          price[i][s]+=best;
        }
      }
    }
    unsigned best=100;
    for (unsigned s=0;s<4;++s) {
      auto value=price[2*n-2][s]+!(masks[j]&(1u<<s));
      if (value<best) best=value;
    }
    sum+=best;
  }
  return sum;
}

// Generate each binary tree once by increasing cluster bitset.
struct all {
  unsigned n,sites;
  const uint8_t* masks;
  node nodes[5]{};
  unsigned groups[10]{1,2,4,8,16},best{UINT32_MAX},count{};
  void visit(unsigned p,unsigned remaining) {
    if (p==2*n-1) {
      auto value=score(n,sites,masks,nodes);
      if (value<best) best=value;
      ++count;
      return;
    }
    for (unsigned i=0;i<p;++i) if ((remaining>>i)&1)
      for (unsigned j=0;j<i;++j) if ((remaining>>j)&1) {
        groups[p]=groups[i]|groups[j];
        if (p>n && groups[p]<groups[p-1]) continue;
        nodes[p-n]={i,j};
        visit(p+1,remaining^(1u<<i)^(1u<<j)^(1u<<p));
      }
  }
};

void test() {
  const mode choices[]{mode::single,mode::larger,mode::shift,mode::neutral};
  unsigned shifted{},carried{},neutral{};
  for (unsigned trial=0;trial<260;++trial) {
    const auto n=2+trial%15;
    const auto sites=trial%3==0 ? 65 : 3+pick(24);
    uint8_t masks[17*65]{};
    for (unsigned i=0;i<(n+1)*sites;++i)
      masks[i]=trial%2 ? 1u<<pick(2) : 1+pick(15);
    node tree[16]{},dest[16]{};
    unsigned bag[16];
    for (unsigned i=0;i<n;++i) bag[i]=i;
    for (unsigned i=0;i<n-1;++i) {
      auto k=pick(n-i);
      auto a=bag[k]; bag[k]=bag[n-i-1];
      k=pick(n-i-1);
      tree[i]={a,bag[k]};
      bag[k]=n+i;
    }
    const auto initial=score(n,sites,masks,tree);
    unsigned local{};
    for (auto choice:choices) {
      memory_budget mem{1u<<24};
      topology_bound_meter work{1'000'000'000};
      error err{};
      window::report r{};
      CHECK(window::construct(n,sites,masks,tree,choice,dest,r,mem,work,err));
      CHECK(r.start==initial && r.total==score(n,sites,masks,dest));
      if (choice==mode::neutral) {
        CHECK(r.total==initial);
        neutral+=r.offered;
        CHECK(r.offered==(r.first!=0));
      } else {
        CHECK(r.total<=initial && r.offered==(r.total<initial));
        if (choice==mode::single) local=r.total;
        CHECK(r.total<=local);
        if (choice==mode::shift) {
          CHECK(r.shifted==(r.total<local));
          CHECK(r.shifted==(r.span>0));
          shifted+=r.shifted;
          carried+=(r.span>1);
        }
        if (n<=4 || (n==5 && choice==mode::larger)) {
          all a{n,sites,masks};
          a.visit(n,(1u<<n)-1);
          CHECK(a.best==r.total);
          CHECK(a.count==(n==5 ? 105u : n==4 ? 15u : n==3 ? 3u : 1u));
        }
      }
      if (trial==28) {
        topology_bound_meter short_work{work.used-1};
        CHECK(!window::construct(n,sites,masks,tree,choice,dest,r,mem,short_work,err));
        CHECK(err.code==errc::resource_limit && !r.start && !r.offered);
        topology_bound_meter exact{work.used};
        CHECK(window::construct(n,sites,masks,tree,choice,dest,r,mem,exact,err));
        memory_budget tiny{1};
        CHECK(!window::construct(n,sites,masks,tree,choice,dest,r,tiny,work,err));
        CHECK(err.code==errc::resource_limit && !r.offered);
      }
    }
  }
  CHECK(shifted && carried && neutral);
  memory_budget memory{1u<<20};
  topology_bound_meter work{1'000'000};
  error err{};
  window::report r{};
  uint8_t masks[]{1,2,0};
  node tree[]{ {0,0} }, dest[1]{};
  CHECK(!window::construct(2,1,masks,tree,mode::shift,dest,r,memory,work,err));
  tree[0].right=1;
  CHECK(!window::construct(2,1,masks,tree,mode::single,dest,r,memory,work,err));
  CHECK(err.code==errc::malformed && !r.offered);
}
} // namespace
int main(){test();}
