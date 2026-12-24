// Simultaneous, untruncated Fitch profiles on the 17-tip side of box 126.
// Counts fit uint64_t since even the complete star has just 31!! refinements.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
using Word=std::uint32_t;
using Count=std::uint64_t;
using Key=std::u16string;
using Profile=std::map<Word,Count>;

void check(bool ok) {
  if (!ok) throw std::runtime_error("invalid d6 right-hand response");
}
constexpr Word masks=1023;
constexpr Word ones=341;
Word score_delta[1024];
Count choose[18][18];
std::unordered_map<Key,Profile> stars;

const Profile& star(const Key& tips) {
  auto [pos,first]=stars.try_emplace(tips);
  auto& ans=pos->second;
  if (!first) return ans;
  if (tips.size()==1) {
    ans[tips[0]]=1;
    return ans;
  }
  Key l,r;
  auto visit=[&](auto&& self,std::size_t i,Count ways)->void {
    if (i==tips.size()) {
      if (r.empty()) return;
      const auto& left=star(l);
      const auto& right=star(r);
      for (auto [x,a]:left) for (auto [y,b]:right) {
        const auto meet=x&y&masks;
        const auto roots=meet|3u*(ones&~(meet|(meet>>1)));
        auto added=score_delta[meet];
        ans[roots|((x&~masks)+(y&~masks)+added)]+=a*b*ways;
      }
      return;
    }
    const auto j=std::upper_bound(tips.begin()+i,tips.end(),tips[i])-tips.begin();
    const auto n=j-i;
    // One particular named child with the least color is always on the left.
    const std::size_t anchor=(i==0);
    for (auto k=anchor;k<=n;++k) {
      auto a=l.size(),b=r.size();
      l.append(k,tips[i]);
      r.append(n-k,tips[i]);
      self(self,j,ways*choose[n-anchor][k-anchor]);
      l.resize(a);
      r.resize(b);
    }
  };
  visit(visit,0,1);
  return ans;
}

struct Node {
  Profile profile;
  int leaves=0;
};
Node read(const std::vector<Node>& nodes,std::vector<bool>& used) {
  int direct,nested;
  check(bool(std::cin>>direct>>nested) && direct>=0 && nested>=0 &&
        direct<=17 && nested<=17 && direct+nested>=2);
  Key tips;
  for (int i=0;i<direct;++i) {
    Word c;
    check(bool(std::cin>>c) && c<=masks && score_delta[c]==0);
    tips+=char16_t(c);
  }
  Node ans;
  ans.leaves=direct;
  std::vector<int> children(nested);
  for (auto& i:children) {
    check(bool(std::cin>>i) && i>=0 && std::size_t(i)<nodes.size() && !used[i]);
    used[i]=true;
    ans.leaves+=nodes[i].leaves;
  }
  check(ans.leaves<=17);
  auto visit=[&](auto&& self,int k,Word scores,Count ways)->void {
    if (k==nested) {
      auto sorted=tips;
      std::sort(sorted.begin(),sorted.end());
      for (auto [x,n]:star(sorted)) ans.profile[x+scores]+=ways*n;
      return;
    }
    for (auto [v,n]:nodes[children[k]].profile) {
      tips+=char16_t(v&masks);
      self(self,k+1,scores+(v&~masks),ways*n);
      tips.pop_back();
    }
  };
  visit(visit,0,0,1);
  return ans;
}
}

int main() {
  std::ios::sync_with_stdio(false);
  for (int n=0;n<=17;++n) {
    choose[n][0]=choose[n][n]=1;
    for (int j=1;j<n;++j) choose[n][j]=choose[n-1][j-1]+choose[n-1][j];
  }
  for (Word i=0;i<=masks;++i) for (int h=0;h<5;++h)
    if (!(i&(3u<<(2*h)))) score_delta[i]|=1u<<(10+4*h);
  int size;
  while (std::cin>>size) {
    check(size>0 && size<=16);
    std::vector<Node> nodes;
    std::vector<bool> used(size,false);
    for (int i=0;i<size;++i) nodes.push_back(read(nodes,used));
    check(std::count(used.begin(),used.end(),true)==size-1);
    const auto& root=nodes.back().profile;
    std::cout<<root.size();
    for (auto [v,n]:root) std::cout<<' '<<(v&masks)<<' '<<(v>>10)<<' '<<n;
    std::cout<<'\n';
  }
  check(std::cin.eof());
}
