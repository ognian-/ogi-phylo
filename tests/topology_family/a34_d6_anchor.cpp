// A34. Joint response to the six A33 sites and one old anchor.
// Generalize the A31 star recurrence to fourteen mask bits and seven
// score digits. Keep exact child masks until the profile reaches its
// final junction. A cap failure can be recovered only as a coarser
// bucket by projecting onto the existing complete six-site bank.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include <gmpxx.h>

namespace {
void require(bool ok) {
  if (!ok) throw std::runtime_error("invalid labelled response");
}
using Small = unsigned __int128;
using Word = std::uint64_t;
template<class N>
struct Cell { Word mask,score; N count; };
using Profile=std::vector<Cell<Small>>;
using Full=std::vector<Cell<mpz_class>>;

// Each digit has two bits for a mask. A separate score word has four
// bits per digit and a carry flag in the high bit for truncation.
struct Response {
  Word cap=0, flags=0, ones=0;
  static constexpr int offset=14;
  static constexpr Word masks=Word{1}<<offset;
  Word delta[masks]{};
  Word products=0,entries=0;
  std::unordered_map<std::u16string,Profile> cache;
  std::array<Small,30> trees{};
  std::uint64_t choose[30][30]{};

  explicit Response(int width) {
    require(width==7);
    for (int j=0;j<width;++j) {
      int n;
      require(bool(std::cin>>n) && n>=0 && n<=7);
      cap|=(7-n)<<(4*j); flags|=8u<<(4*j); ones|=1u<<(2*j);
      for (Word h=0;h<masks;++h) if (!(h&(3u<<(2*j)))) delta[h]|=1u<<(4*j);
    }
    trees[0]=1;
    for (int i=0;i<30;++i) {
      if (i) trees[i]=trees[i-1]*std::max(1,2*i-3);
      choose[i][0]=choose[i][i]=1;
      for (int j=1;j<i;++j) choose[i][j]=choose[i-1][j-1]+choose[i-1][j];
    }
  }

  // Group only exchangeable signatures, orient by a particular terminal.
  // For d<=29 the entire star has (2d-3)!! < 2^123 labelled resolutions.
  const Profile& star(const std::u16string& s) {
    require(!s.empty() && s.size()<30);
    auto [it,inserted]=cache.try_emplace(s);
    auto& out=it->second;
    if (!inserted) return out;
    if (s[0]==s.back()) {
      out.push_back({static_cast<char16_t>(s[0]),0,trees[s.size()]});
      ++entries;
      return out;
    }
    std::unordered_map<Word,Small> counts;
    std::u16string left,right;
    auto visit=[&](auto&& self,std::size_t i,std::uint64_t ways)->void {
      if (i==s.size()) {
        if (right.empty()) return;
        const auto& a=star(left);
        if (a.empty()) return;
        const auto& b=star(right);
        products+=a.size()*b.size();
        for (auto& u:a) for (auto& v:b) {
          Word shared=u.mask&v.mask;
          Word score=u.score+v.score+delta[shared];
          if ((score+cap)&flags) continue;
          Word miss=ones&~(shared|(shared>>1));
          counts[(score<<offset)|(shared|3*miss)]+=u.count*v.count*ways;
        }
        return;
      }
      std::size_t j=i+1;
      while (j<s.size() && s[i]==s[j]) ++j;
      unsigned n=j-i,first=!i;
      for (unsigned k=first;k<=n;++k) {
        left.append(k,s[i]); right.append(n-k,s[i]);
        self(self,j,ways*choose[n-first][k-first]);
        left.resize(left.size()-k);
        right.resize(right.size()-(n-k));
      }
    };
    visit(visit,0,1);
    entries+=counts.size();
    for (auto& [k,c]:counts) out.push_back({k&(masks-1),k>>offset,c});
    return out;
  }

  Full resolve(std::u16string tips,const std::vector<Full>& nodes,const std::vector<int>& children) {
    std::unordered_map<Word,mpz_class> count;
    auto visit=[&](auto&& self,std::size_t j,Word used,const mpz_class& weight)->void {
      if (j==children.size()) {
        std::u16string signature=tips;
        std::sort(signature.begin(),signature.end());
        const auto& cells=star(signature);
        products+=cells.size();
        for (auto& cell:cells) {
          Word score=cell.score+used;
          if ((score+cap)&flags) continue;
          mpz_class ways;
          mpz_import(ways.get_mpz_t(),1,1,sizeof(Small),0,0,&cell.count);
          count[(score<<offset)|cell.mask]+=ways*weight;
        }
        return;
      }
      for (auto& cell:nodes.at(children[j])) {
        Word next=cell.score+used;
        if ((next+cap)&flags) continue;
        tips.push_back(static_cast<char16_t>(cell.mask));
        self(self,j+1,next,weight*cell.count);
        tips.pop_back();
      }
    };
    visit(visit,0,0,1);
    Full out;
    for (auto& [k,c]:count) out.push_back({k&(masks-1),k>>offset,c});
    return out;
  }
};
}
int main() {
  std::ios::sync_with_stdio(false);
  int width;
  require(bool(std::cin>>width));
  Response run(width);
  int n;
  int rows=0;
  while (std::cin>>n) {
    require(n>0 && n<=29);
    std::vector<int> sizes(n),seen(n);
    std::vector<Full> nodes;
    for (int i=0;i<n;++i) {
      int a,b;
      require(bool(std::cin>>a>>b) && a>=0 && b>=0 && a<=29 && b<=29 && a+b>=2 && a+b<=29);
      std::u16string tips;
      for (int j=0;j<a;++j) {
        unsigned v;
        require(bool(std::cin>>v));
        require(v<=run.ones*3 && run.delta[v]==0);
        tips.push_back(static_cast<char16_t>(v));
      }
      std::vector<int> children(b);
      sizes[i]=a;
      for (auto& j:children) {
        require(bool(std::cin>>j) && j>=0 && j<i && !seen[j]++);
        sizes[i]+=sizes[j];
      }
      require(sizes[i]<=30);
      require(bool(std::cin));
      nodes.push_back(run.resolve(tips,nodes,children));
    }
    require(std::count(seen.begin(),seen.end(),1)==n-1);
    auto& top=nodes.back();
    std::sort(top.begin(),top.end(),[](const auto& a,const auto& b) {
      return a.mask<b.mask || (a.mask==b.mask && a.score<b.score);
    });
    std::cout<<nodes.back().size();
    for (auto& x:nodes.back()) std::cout<<' '<<x.mask<<' '<<x.score<<' '<<x.count;
    std::cout<<'\n';
    ++rows;
    std::cerr<<"anchor "<<rows<<' '<<run.entries<<' '<<run.products<<'\n';
  }
  std::cerr<<run.cache.size()<<' '<<run.entries<<' '<<run.products<<'\n';
  require(std::cin.eof());
}
