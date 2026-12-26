// Independent literal binary tree census, using largest-tip insertion.
// Five bits per alignment contain five membership tests or one score.
#include <cstdint>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using U=std::uint64_t;
struct Profile { U a,b,steps; };
struct Tree {
  std::array<int,20> left{},right{},parent{},clade{};
  std::array<Profile,20> leaf{};
  U one{},full{},target{},total{};
  int n{},batch{},root{};
  void check(bool valid) const {
    if (!valid) throw std::runtime_error("invalid physical census");
  }
  U cost(U changes) const {
    U count=0;
    for (int j=0;j<5;++j) count+=(changes>>j)&one;
    return count;
  }
  Profile visit(int i) {
    if (!(i&1)) return leaf[i];
    auto x=visit(left[i]),y=visit(right[i]);
    clade[i]=clade[left[i]]|clade[right[i]];
    U a=x.a&y.a,b=x.b&y.b,change=full^(a|b);
    return {a|(change&(x.a|y.a)),b|(change&(x.b|y.b)),
            x.steps+y.steps+cost(change)};
  }
  void output() {
    auto q=visit(root);
    ++total;
    // Each site has <=5 changes at ten tips including the reference.
    // The full reference is A. Deduct no charge for a root A tie.
    U prices=q.steps+cost(full^q.a);
    for (int j=0;j<batch;++j) {
      U p=(prices>>(5*j))&31,t=(target>>(5*j))&31;
      check(p>=t);
      if (p==t) {
        std::cout<<j;
        for (int k=1;k<2*n-1;k+=2) std::cout<<' '<<clade[k];
        std::cout<<'\n';
      }
    }
  }
  void generate(int k) {
    if (k==n) {output();return;}
    int v=2*k-1;
    for (int i=0;i<v;++i) {
      int old=parent[i];
      int& edge=i==root?root:left[old]==i?left[old]:right[old];
      check(edge==i);
      left[v]=i; right[v]=v+1;
      parent[v]=old;parent[i]=parent[v+1]=edge=v;
      generate(k+1);
      edge=i;
      parent[i]=old;
    }
  }
  void run() {
    std::cin>>n>>batch;
    check(2<=n&&n<=10&&batch>0&&batch<=12);
    for (int j=0;j<batch;++j) {
      U value;std::string ref;
      std::cin>>value>>ref;
      check(value<32 && !ref.empty() && ref.size()<=5 && ref==std::string(ref.size(),'A'));
      target|=value<<(5*j);
      one|=U(1)<<(5*j);
      full|=((U(1)<<ref.size())-1)<<(5*j);
      for (int i=0;i<n;++i) {
        std::string t;
        std::cin>>t;
        check(t.size()==ref.size());
        for (int h=0;h<int(t.size());++h) {
          check(t[h]=='A'||t[h]=='C');
          (t[h]=='C'?leaf[2*i].b:leaf[2*i].a)|=U(1)<<(5*j+h);
        }
        clade[2*i]=1<<i;
      }
    }
    generate(1);
    std::cout<<-1<<' '<<total<<'\n';
  }
};
}
int main() {
  std::ios::sync_with_stdio(false);
  Tree t;
  t.run();
}
