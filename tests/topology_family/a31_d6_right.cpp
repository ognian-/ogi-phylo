// Simultaneous binary Fitch profiles on the 17-tip side of d6 box 126.
// Up to eleven independent readings, including two shared sites. As in A30,
// a digit records the attainable root mask and another records its score.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {
using U = std::uint64_t;
using List = std::u32string;
using Cells = std::vector<std::pair<U,U>>;

void require(bool ok) {
  if (!ok) throw std::runtime_error("invalid A31 right profile");
}

struct Responses {
  const unsigned offset;
  const U mask;
  std::vector<U> delta;
  U binomial[18][18]{};
  std::unordered_map<List,Cells> memo;
  U products=0, entries=0;

  explicit Responses(unsigned width)
      :offset(2*width),mask((U{1}<<offset)-1),delta(mask+1) {
    for (U m=0;m<=mask;++m) for (unsigned j=0;j<width;++j)
      if (!(m & (U{3}<<(2*j)))) delta[m]|=U{1}<<(offset+3*j);
    for (int i=0;i<=17;++i) {
      binomial[i][0]=binomial[i][i]=1;
      for (int j=1;j<i;++j) binomial[i][j]=binomial[i-1][j]+binomial[i-1][j-1];
    }
  }

  U merge(U x,U y) const {
    U meet=x&y&mask;
    U empty=(mask/3)&~(meet|(meet>>1));
    return (x&~mask)+(y&~mask)+delta[meet]+(meet|3*empty);
  }

  const Cells& star(const List& s) {
    auto [pos,fresh]=memo.try_emplace(s);
    auto& out=pos->second;
    if (!fresh) return out;
    if (s.front()==s.back()) {
      U n=1;
      for (U i=2;i<=s.size();++i) n*=2*i-3;
      out.emplace_back(s.front(),n);
    } else {
      std::unordered_map<U,U> hist;
      // Anchor one named child. For each run of equal remaining masks,
      // sum over the number accompanying it, with the binomial multiplicity.
      List a(1,s.front()),b;
      auto split=[&](auto&& self,std::size_t i,U ways)->void {
        if (i<s.size()) {
          std::size_t j=i+1;
          while (j<s.size() && s[i]==s[j]) ++j;
          const auto start=a.size(),end=b.size();
          for (std::size_t k=0;k<=j-i;++k) {
            a.append(k,s[i]);
            b.append(j-i-k,s[i]);
            self(self,j,ways*binomial[j-i][k]);
            a.resize(start);
            b.resize(end);
          }
        } else if (!b.empty()) {
          const auto& left=star(a);
          const auto& right=star(b);
          products+=left.size()*right.size();
          for (auto [x,l]:left) for (auto [y,r]:right)
            hist[merge(x,y)]+=ways*l*r;
        }
      };
      split(split,1,1);
      out.assign(hist.begin(),hist.end());
    }
    entries+=out.size();
    return out;
  }

  // Child costs are part of the score but never part of a star's key.
  Cells node(List tips,const std::vector<Cells>& previous,const std::vector<int>& children) {
    std::unordered_map<U,U> hist;
    auto visit=[&](auto&& self,std::size_t k,U score,U ways)->void {
      if (k==children.size()) {
        auto signatures=tips;
        std::sort(signatures.begin(),signatures.end());
        const auto& cells=star(signatures);
        products+=cells.size();
        for (auto [x,r]:cells) hist[score+x]+=ways*r;
      } else {
        for (auto [x,r]:previous[children[k]]) {
          tips.push_back(static_cast<char32_t>(x&mask));
          self(self,k+1,score+(x&~mask),ways*r);
          tips.pop_back();
        }
      }
    };
    visit(visit,0,0,1);
    return Cells(hist.begin(),hist.end());
  }

  void read_tree(int count) {
    require(count>0 && count<=16);
    std::vector<Cells> nodes;
    // At most seven tips force the minority color at each queried
    // site. Coloring all internals with the other state proves that
    // the whole tree and every partial star fit three score bits.
    int red[11]{},blue[11]{};
    std::vector<int> sizes(count),used(count);
    for (int j=0;j<count;++j) {
      int n,m;
      require(bool(std::cin>>n>>m) && n>=0 && m>=0 && n<=17 && m<=17 && n+m>=2);
      List tips;
      for (int i=0;i<n;++i) {
        U x;
        require(bool(std::cin>>x) && x<=mask && !delta[x]);
        for (unsigned k=0;k<offset/2;++k) {
          const auto color=(x>>(2*k))&3;
          red[k]+=color==1;
          blue[k]+=color==2;
          require(std::min(red[k],blue[k])<=7);
        }
        tips.push_back(static_cast<char32_t>(x));
      }
      sizes[j]=n;
      std::vector<int> children(m);
      for (int& v:children) {
        require(bool(std::cin>>v) && v>=0 && v<j && !used[v]++);
        sizes[j]+=sizes[v];
      }
      // The named volume is at most 31!! with no truncation.
      require(sizes[j]<=17);
      nodes.push_back(node(tips,nodes,children));
    }
    require(std::count(used.begin(),used.end(),1)==count-1);
    auto& top=nodes.back();
    std::sort(top.begin(),top.end());
    std::cout<<top.size();
    for (auto [x,n]:top) {
      // Preserve the usual four-bit digits in the external record.
      U scores=0;
      for (unsigned j=0;j<offset/2;++j)
        scores|=((x>>(offset+3*j))&7)<<(4*j);
      std::cout<<' '<<(x&mask)<<' '<<scores<<' '<<n;
    }
    std::cout<<'\n';
  }
};
}

int main() {
  std::ios::sync_with_stdio(false);
  unsigned width;
  require(bool(std::cin>>width) && width>=1 && width<=11);
  Responses run(width);
  int n;
  int i=0;
  while (std::cin>>n) {
    run.read_tree(n);
    if (++i%50==0) std::cerr<<"right "<<i<<' '<<run.entries<<' '<<run.products<<'\n';
  }
  require(std::cin.eof());
  std::cerr<<run.memo.size()<<' '<<run.entries<<' '<<run.products<<'\n';
}
