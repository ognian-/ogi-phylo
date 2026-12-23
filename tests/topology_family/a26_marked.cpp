// Two-sided response chart for A26's compulsory-edge d6 experiment.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>
#include <gmpxx.h>

namespace {
using Mask = __uint128_t;
using Side = std::uint64_t;
struct Force {
  Mask red=0, blue=0;
  void add(Force v) { red|=v.red; blue|=v.blue; }
  Force project() const { return {red&~blue,blue&~red}; }
};
int bits(Mask x) {
  return __builtin_popcountll(Side(x))+__builtin_popcountll(Side(x>>64));
}
int lo(Mask x) {
  return Side(x) ? __builtin_ctzll(Side(x)) : 64+__builtin_ctzll(Side(x>>64));
}
Mask bit(int i) { return Mask(1)<<i; }
Mask mask() { Side a=0,b=0; std::cin>>a>>b; return (Mask(a)<<64)|b; }
void check(bool ok) {
  if (!ok) throw std::runtime_error("invalid d6 factor chart");
}
struct Price { int gain=0; Mask paid=0; };
int n=0, deficit=0, width=0, count=0;
Force leaf[64];
Price fees[128];
std::vector<int> axes;

struct Graph {
  Mask adj[128]{}, active=0;
  void edge(int i,int j) {
    adj[i]|=bit(j); adj[j]|=bit(i);
    active|=bit(i)|bit(j);
  }
  // An optimum cover contains a leaf's neighbor. Otherwise branch
  // between including one maximum-degree vertex and all its neighbors.
  int solve(Mask rest) const {
    int delta=0, win=0;
    for (Mask t=rest;t;t&=t-1) {
      int i=lo(t), d=bits(rest&adj[i]);
      if (d==1) return 1+solve(rest&~bit(lo(rest&adj[i])));
      if (d>delta) { delta=d; win=i; }
    }
    if (!delta) return 0;
    int a=1+solve(rest&~bit(win));
    return a<=delta?a:std::min(a,delta+solve(rest&~adj[win]));
  }
  int cover(Mask omit=0) const { return solve(active&~omit); }
  void include(const Graph& g,Mask omit) {
    for (Mask t=g.active & ~omit;t;t&=t-1) {
      int j=lo(t);
      adj[j]|=g.adj[j]&~omit;
    }
    active|=g.active&~omit;
  }
};

struct Clause {
  int i,j,x,y;
  bool fires(Force p) const {
    auto state=[&](int a) { return p.red&bit(a)?1:p.blue&bit(a)?2:0; };
    return (x&(1<<state(i))) && (y&(1<<state(j)));
  }
};
struct Profile {
  Side chosen;
  Force root;
  Mask under=0, twice=0;
  int cost=0, matched=0, vc=0;
  Graph fixed, local;
  std::vector<Clause> conditional;
  std::array<int,128> partial{}, charged{};
  mpz_class volume=1;
  void compose(Graph& g,Force opposite,Mask eligible) const {
    g.include(fixed,~eligible);
    for (const auto& t:conditional)
      if ((eligible&bit(t.i)) && (eligible&bit(t.j)) && t.fires(opposite)) g.edge(t.i,t.j);
  }
};
struct Node {
  Force ports[64], result;
  int child[64], degree=0;
  void add(Force a,int k) {
    ports[degree]=a;
    child[degree++]=k;
  }
};

struct Chart {
  Node nodes[64];
  int size=0;
  Mask soft[64]{};
  int steps=0;
  void finish() {
    auto& node=nodes[size++];
    check(node.degree>=2);
    Force all;
    for (int j=0;j<node.degree;++j) all.add(node.ports[j]);
    node.result=all.project();
    Mask more=all.red&all.blue;
    for (int i=0;more;++i) {
      Mask old=soft[i];
      soft[i]|=more;
      more&=old;
      steps=std::max(steps,i+1);
    }
  }

  // At least three forced color pairs must already occur among the
  // children. A fourth can be supplied by the opposite side. Compute
  // the exact effect of external wildcard, red, blue on every path.
  void faces(Profile& p) const {
    Force outside[64][3];
    outside[size-1][1].red=~Mask(0);
    outside[size-1][2].blue=~Mask(0);
    for (int j=size-1;j>=0;--j) {
      const auto& node=nodes[j];
      Force once;
      Mask rr=0,bb=0;
      for (int h=0;h<node.degree;++h) {
        auto z=node.ports[h];
        rr|=once.red&z.red; bb|=once.blue&z.blue; once.add(z);
      }
      for (int h=0;h<node.degree;++h) if (node.child[h]>=0) {
        auto z=node.ports[h];
        Force other{once.red&(~z.red|rr),once.blue&(~z.blue|bb)};
        for (int r=0;r<3;++r) {
          Force u=outside[j][r];
          u.add(other);
          outside[node.child[h]][r]=u.project();
        }
      }
      if (node.degree<3) continue;
      Side colors[128][2];
      Mask critical=once.red&once.blue&(rr|bb);
      for (auto v=critical;v;v&=v-1) {
        int i=lo(v);
        Side red=0,blue=0;
        for (int h=0;h<node.degree;++h) {
          red |= Side(bool(node.ports[h].red&bit(i)))<<h;
          blue |= Side(bool(node.ports[h].blue&bit(i)))<<h;
        }
        colors[i][0]=red; colors[i][1]=blue;
        for (auto t=critical&(bit(i)-1);t;t&=t-1) {
          int k=lo(t), missing=0, x=0, y=0;
          for (int a=0;a<2;++a) for (int b=0;b<2;++b) {
            if (!(colors[i][a]&colors[k][b])) { x=a; y=b; ++missing; }
          }
          if (missing>1) continue;
          int u=7,w=7;
          if (missing) {
            u=w=0;
            for (int r=0;r<3;++r) {
              auto z=outside[j][r];
              if ((x?z.blue:z.red)&bit(i)) u|=1<<r;
              if ((y?z.blue:z.red)&bit(k)) w|=1<<r;
            }
          }
          if (!(u && w)) continue;
          if ((u&w&1) && !(p.under&(bit(i)|bit(k)))) p.local.edge(i,k);
          if (u==7 && w==7) p.fixed.edge(i,k);
          else p.conditional.push_back({i,k,u,w});
        }
      }
    }
    p.vc=p.local.cover();
  }
};

struct Entry { Side chosen; int bound; };
struct Factor {
  int ne=0;
  Side side=0, required=0, arc[64]{}, neighbors[64]{};
  Mask grant[64]{}, base[8]{};
  std::vector<Entry> bank;
  std::vector<Profile> inventory;
  int minimum=10000;
  void read() {
    std::cin>>side>>ne;
    check(ne>=0 && ne<64 && side && side<(Side(1)<<n));
    for (int i=0;i<width;++i) {
      int u;std::cin>>u;check(u>=0 && u<8);
      for (int k=0;k<u;++k) base[k]|=bit(i);
    }
    for (int i=0;i<ne;++i) {
      std::cin>>arc[i]; grant[i]=mask();
      check(bits(arc[i])>=2 && (arc[i]&side)==arc[i] && arc[i]!=side);
      if (!grant[i]) required|=Side(1)<<i;
      for (int j=0;j<i;++j) {
        check(arc[j]<arc[i]);
        if (!(arc[j]&arc[i]) || (arc[j]&arc[i])==arc[j]) neighbors[j]|=Side(1)<<i;
        else check(grant[j] && grant[i]);
      }
    }
    check(bool(std::cin));
  }

  void resolve(Side chosen,Mask credits,bool detailed) {
    Chart chart;
    Side pending[64]{};
    for (Side t=chosen|required;;t&=t-1) {
      Side group=t?arc[lo(t)]:side, direct=group;
      auto& node=chart.nodes[chart.size];
      for (int j=0;j<chart.size;++j) if (pending[j]&group) {
        node.add(chart.nodes[j].result,j);
        direct^=pending[j]; pending[j]=0;
      }
      for (Side v=direct;v;v&=v-1) node.add(leaf[lo(v)],-1);
      pending[chart.size]=group;
      chart.finish();
      if (!t) break;
    }
    Mask under=0, twice=0, hard[64];
    int cost=0, length=std::max(chart.steps,7);
    for (int i=0;i<length;++i) {
      Mask demand=i<7?base[i]&(~credits|base[i+1]):0;
      twice|=under&demand&~chart.soft[i];
      under|=demand&~chart.soft[i];
      hard[i]=demand|chart.soft[i];
      cost+=bits(hard[i]);
    }
    if (!detailed) {
      // Only a greedy matching on child-only crossings for the first
      // screening pass. Every survivor sees all incident messages.
      Mask used=under;
      for (int j=0;j<chart.size;++j) {
        const auto& a=chart.nodes[j];
        if (a.degree<4) continue;
        Mask rr=0,bb=0;
        Force f;
        for (int h=0;h<a.degree;++h) {
          rr|=f.red&a.ports[h].red; bb|=f.blue&a.ports[h].blue;
          f.add(a.ports[h]);
        }
        Side red[128],blue[128];
        for (auto v=rr&bb&~used;v;v&=v-1) {
          const int i=lo(v);
          Side x=0,y=0;
          for (int h=0;h<a.degree;++h) {
            x|=Side(bool(a.ports[h].red&bit(i)))<<h;
            y|=Side(bool(a.ports[h].blue&bit(i)))<<h;
          }
          red[i]=x; blue[i]=y;
          for (auto c=(bit(i)-1)&rr&bb&~used;c;c&=c-1) {
            int l=lo(c);
            if ((x&red[l]) && (y&red[l]) && (x&blue[l]) && (y&blue[l])) {
              used|=bit(i)|bit(l); ++cost; break;
            }
          }
        }
      }
      bank.push_back({chosen,cost});
      minimum=std::min(minimum,cost);
      return;
    }
    Profile p;
    p.chosen=chosen; p.cost=cost; p.under=under; p.twice=twice;
    p.root=chart.nodes[chart.size-1].result;
    chart.faces(p);
    for (int j=0;j<chart.size;++j)
      for (int h=3;h<2*chart.nodes[j].degree-2;h+=2) p.volume*=h;
    for (int i=0;i<length;++i) {
      for (int j=0;j<count;++j) p.partial[j]+=bits(hard[i]&~fees[j].paid);
      for (int q:axes) p.charged[q]+=bool(hard[i]&bit(q));
    }
    inventory.push_back(std::move(p));
  }

  void visit(Side options,Side chosen,Mask credits,Mask repeated) {
    if (repeated) for (Side a=chosen;a;a&=a-1)
      if (!(grant[lo(a)]&~repeated)) return;
    resolve(chosen,credits,false);
    while (options) {
      int i=lo(options); options&=options-1;
      Mask add=grant[i];
      if (add&~credits) visit(options&neighbors[i],chosen|(Side(1)<<i),credits|add,repeated|(credits&add));
    }
  }
  void fill(int limit) {
    for (auto v:bank) if (v.bound<=limit) {
      Mask credit=0;
      for (Side a=v.chosen;a;a&=a-1) credit|=grant[lo(a)];
      resolve(v.chosen,credit,true);
      auto& p=inventory.back();
      p.matched=v.bound;
      check(p.cost+p.vc>=v.bound);
    }
  }
};

using Hist=std::map<int,mpz_class>;
void combine(Factor& a,Factor& b) {
  const int limit=2*width-deficit;
  a.fill(limit-b.minimum); b.fill(limit-a.minimum);
  std::uint64_t visits[5]{};
  Hist hist[5];
  for (const auto& x:a.inventory) for (const auto& y:b.inventory) {
    if (x.matched+y.matched>limit) continue;
    mpz_class mass=x.volume*y.volume;
    int price=x.matched+y.matched;
    auto save=[&](int j) {
      if (price>limit) return false;
      ++visits[j]; hist[j][limit-price]+=mass;
      return true;
    };
    save(0);
    const int base=x.cost+y.cost;
    price=base+x.vc+y.vc;
    if (!save(1)) continue;
    const Mask disagree=(x.root.red&y.root.blue)|(x.root.blue&y.root.red);
    const Mask miss=disagree&~(x.under|y.under);
    if (base+bits(miss)>limit) continue;
    auto charge=[&](Mask omit) { return x.local.cover(omit|miss)+y.local.cover(omit|miss); };
    price=std::max(price,base+bits(miss)+charge(0));
    if (!save(2)) continue;
    Graph cross;
    cross.include(x.local,miss); cross.include(y.local,miss);
    Mask exact=~(x.under|y.under) | (disagree&~(x.twice|y.twice|(x.under&y.under)));
    x.compose(cross,y.root,exact);
    y.compose(cross,x.root,exact);
    price=std::max(price,base+bits(miss)+cross.cover());
    if (!save(3)) continue;
    for (int j=0;j<count;++j) {
      Mask u=fees[j].paid;
      int scalar=fees[j].gain+2*bits(u)+x.partial[j]+y.partial[j]+bits(miss&~u);
      if (scalar<=limit) scalar+=std::max(charge(u),cross.cover(u));
      price=std::max(price,scalar);
      if (price>limit) break;
    }
    if (!save(4)) continue;
    std::cout<<x.chosen<<' '<<y.chosen<<' '<<limit-price;
    for (int q:axes) {
      int room=limit-base-bits(miss)-std::max(charge(bit(q)),cross.cover(bit(q)));
      int cap=room+x.charged[q]+y.charged[q]+bool(miss&bit(q));
      std::cout<<' '<<cap;
    }
    std::cout<<'\n';
  }
  std::cout<<"summary "<<a.bank.size()<<' '<<b.bank.size()<<' '<<a.inventory.size()<<' '<<b.inventory.size();
  for (int i=0;i<5;++i) {
    std::cout<<' '<<visits[i]<<' ';
    if (hist[i].empty()) std::cout<<0;
    else for (int j=0;j<=hist[i].rbegin()->first;++j) std::cout<<(j?",":"")<<hist[i][j];
  }
  std::cout<<'\n';
}
}
int main() {
  std::cin>>n>>deficit>>width>>count;
  check(n>=3 && n<=63 && width>0 && width<=128 && count>=1 && count<=128);
  for (int j=0;j<n;++j) leaf[j]={mask(),mask()};
  for (int i=0;i<count;++i) { std::cin>>fees[i].gain; fees[i].paid=mask(); }
  Factor a,b;
  a.read(); b.read();
  check((a.side^b.side)==(Side(1)<<n)-1);
  int q;
  while (std::cin>>q) { check(q>=0 && q<width); axes.push_back(q); }
  a.visit(((Side(1)<<a.ne)-1)^a.required,0,0,0);
  b.visit(((Side(1)<<b.ne)-1)^b.required,0,0,0);
  combine(a,b);
}
