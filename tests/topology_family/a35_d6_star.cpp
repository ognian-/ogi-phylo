// Count every named binary resolution of a specified junction with enough
// room under a simultaneous score budget. A partial clade already pays
// its internal score and can force another payment against the exterior.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include <gmpxx.h>
#if defined(__BMI2__) && defined(__x86_64__)
#include <immintrin.h>
#endif

namespace {
using U=std::uint64_t;
using Count=unsigned __int128;
using Mask=std::uint32_t;
void check(bool ok) {
  if (!ok) throw std::runtime_error("invalid d6 star");
}
struct Cell {
  U score;
  Mask root;
  bool operator==(const Cell& other)const {return score==other.score && root==other.root;}
  bool operator<(const Cell& other)const {
    return root<other.root || (root==other.root && score<other.score);
  }
};
struct Hash {
  std::size_t operator()(const Cell& c)const {
    U x=c.score^((c.root+U(0x9e3779b9))*U(0x9e3779b97f4a7c15ull));
    x^=x>>29;
    x*=U(0x94d049bb133111ebull);
    return x^(x>>31);
  }
};
struct Entry {Cell q;Count n;};
struct Group {
  int cost;
  U reserve;
  int begin,end;
};
struct Profile {
  std::vector<Entry> cells;
  std::vector<Group> groups;
};
struct Color {
  Mask value;
  int total,step;
};
struct Junction {
  U products=0,splits=0,kept=0,passes=0,screened=0;
  U choose[30][30]{};
  Mask ones=0;
  U flags=0,offset=0,low=0;
  int width,room;
  U prepaid;
  Mask opposite;
  unsigned char price[8][256]{};
  std::vector<Color> colors;
  std::vector<Profile> dp;
  explicit Junction(std::istream& source,int degree) {
    check(degree>=2 && degree<=29);
    source>>width>>room>>opposite>>prepaid;
    check(width>0 && width<=15 && room>=0 && room<=4);
    for (int j=0;j<width;++j) {
      int cap;
      source>>cap;
      check(cap>=0 && cap+room<=7);
      flags|=U(8)<<(4*j);
      ones|=Mask(1)<<(2*j);
      offset|=U(8-cap)<<(4*j);
      if (cap<int((prepaid>>(4*j))&15)+2) low|=U(15)<<(4*j);
      for (int i=0;i<256;++i) {
        int s=(i>>(4*(j%2)))&15;
        price[j/2][i]+=std::max(0,s+int((prepaid>>(4*j))&15)-cap);
      }
    }
    for (int i=0;i<30;++i) {
      choose[i][0]=choose[i][i]=1;
      for (int j=1;j<i;++j) choose[i][j]=choose[i-1][j]+choose[i-1][j-1];
    }
    std::vector<Mask> tips(degree);
    for (auto& m:tips) {
      source>>m;
      check(!empty(m) && m<=3*ones);
    }
    check(source.good() && opposite<=3*ones && !empty(opposite) && !(prepaid&flags));
    std::sort(tips.begin(),tips.end());
    int size=1;
    for (int i=0;i<degree;) {
      int j=i+1;
      while (j<degree && tips[i]==tips[j]) ++j;
      colors.push_back({tips[i],j-i,size});
      size*=j-i+1;
      i=j;
    }
    check(size<=5'000'000);
    dp.resize(size);
  }
  Mask empty(Mask m)const {return ones&~(m|(m>>1));}
  // Deposit one bit from each two-bit digit into a four-bit digit.
  static U widen(U m) {
#if defined(__BMI2__) && defined(__x86_64__)
    return _pdep_u64(m,0x3333333333333333ull);
#else
    m=(m|(m<<16))&0x0000555500005555ull;
    m=(m|(m<<8)) &0x0055005500550055ull;
    m=(m|(m<<4)) &0x0505050505050505ull;
    return (m|(m<<2))&0x1111111111111111ull;
#endif
  }
  template<bool replay>
  bool ok(Cell x,Mask outside)const {
    if constexpr (replay) {
      if (x.score&flags) return false;
      U s=x.score+widen(empty(x.root&outside));
      int used=0;
      for (int i=0;i<8;++i) used+=price[i][(s>>(8*i))&255];
      return used<=room;
    }
    // A passing score fits three bits per digit. A high bit excludes
    // this candidate before any further addition in that digit.
    if (x.score&flags) return false;
    U score=x.score+prepaid;
    if (score&flags) return false;
    score+=widen(empty(x.root&outside));
    if (score&flags) return false;
    U tag=score+offset,hit=tag&flags;
    U over=tag&(hit-(hit>>3));
    U pairs=(over&0x0f0f0f0f0f0f0f0full)+((over>>4)&0x0f0f0f0f0f0f0f0full);
    return ((pairs*0x0101010101010101ull)>>56)<=U(room);
  }
  // The obligation of one partial clade at one site is monotone as
  // more of the junction is resolved. Two disjoint clades can therefore
  // be charged their larger obligation. Where cap - prepaid >= 2 we
  // can charge the sum instead. Each side reserves at most one unit for
  // the exterior and their two allowances pay for both reservations.
  template<bool replay>
  void group(Profile& table,Mask outside)const {
    std::unordered_map<U,std::vector<Entry>> blocks;
    for (auto e:table.cells) {
      U tag=e.q.score+prepaid+widen(empty(e.q.root&outside))+offset,hit=tag&flags;
      U over=tag&(hit-(hit>>3)),reserve=0;
      int used=0;
      for (int j=0;j<width;++j) {
        int cost=(over>>(4*j))&15;
        bool overlap=low&(U(1)<<(4*j));
        if constexpr (replay) {
          int pre=(prepaid>>(4*j))&15;
          int cap=8-int((offset>>(4*j))&15);
          int mismatch=!((e.q.root&outside)&(Mask(3)<<(2*j)));
          cost=std::max(0,int((e.q.score>>(4*j))&15)+pre+mismatch-cap);
          overlap=pre+2>cap;
        }
        used+=cost;
        if (overlap) reserve|=U((1<<cost)-1)<<(4*j);
      }
      check(used<=room);
      int free=used-__builtin_popcountll(reserve);
      // The mandatory part occupies the high nibble of the key.
      blocks[reserve|(U(free)<<60)].push_back(e);
    }
    table.cells.clear();
    for (const auto& [key,items]:blocks) {
      U reserve=key&((U(1)<<60)-1);
      int first=table.cells.size(),cost=(key>>60)+__builtin_popcountll(reserve);
      table.cells.insert(table.cells.end(),items.begin(),items.end());
      table.groups.push_back({cost,reserve,first,int(table.cells.size())});
    }
    std::sort(table.groups.begin(),table.groups.end(),[](auto& a,auto& b){
      return a.cost-__builtin_popcountll(a.reserve)<b.cost-__builtin_popcountll(b.reserve);
    });
  }
  template<bool replay>
  void run() {
    std::array<int,30> digits{},active{};
    for (int i=1;i<int(dp.size());++i) {
      int terms=0,kinds=0;
      Mask outside=opposite;
      for (int j=0;j<int(colors.size());++j) {
        auto [m,n,step]=colors[j];
        int q=digits[j]=i/step%(n+1);
        terms+=q;
        if (q<n) outside&=m;
        if (q) active[kinds++]=j;
      }
      auto& table=dp[i];
      if (terms==1) {
        Cell x{0,colors[active[0]].value};
        if (ok<replay>(x,outside)) table.cells.push_back({x,1});
        group<replay>(table,outside);
        kept+=table.cells.size();
        continue;
      }
      std::unordered_map<Cell,Count,Hash> next;
      auto split=[&](auto&& self,int pos,int left,U ways)->void {
        if (pos<kinds) {
          int j=active[replay?kinds-1-pos:pos],n=digits[j];
          int first=!pos;
          for (int v=first;v<=n;++v)
            self(self,pos+1,left+v*colors[j].step,ways*choose[n-first][v-first]);
          return;
        }
        if (left==i) return;
        ++splits;
        const auto& a=dp[left];
        const auto& b=dp[i-left];
        products+=a.cells.size()*b.cells.size();
        for (const auto& g:a.groups) for (const auto& h:b.groups) {
          if (g.cost+h.cost-__builtin_popcountll(h.reserve)>room) break;
          if (g.cost+h.cost-__builtin_popcountll(g.reserve&h.reserve)>room) continue;
          screened+=U(g.end-g.begin)*(h.end-h.begin);
          for (int k=g.begin;k<g.end;++k) for (int l=h.begin;l<h.end;++l) {
            const auto& u=a.cells[k];
            const auto& v=b.cells[l];
            Mask meet=u.q.root&v.q.root;
            Mask diff=empty(meet);
            Cell x{u.q.score+v.q.score+widen(diff),meet|3*diff};
            if (!ok<replay>(x,outside)) continue;
            next[x]+=u.n*v.n*ways;
            ++passes;
          }
        }
      };
      split(split,0,0,1);
      table.cells.reserve(next.size());
      for (auto [x,n]:next) table.cells.push_back({x,n});
      group<replay>(table,outside);
      kept+=table.cells.size();
      check(kept<=32'000'000);
      if (i%10000==0) std::cerr<<"partial "<<i<<' '<<kept<<' '<<products<<' '<<screened<<' '<<passes<<'\n';
    }
    auto& top=dp.back().cells;
    std::sort(top.begin(),top.end(),[](auto& a,auto& b){return a.q<b.q;});
    std::cout<<top.size();
    for (auto& e:top) {
      mpz_class w;
      mpz_import(w.get_mpz_t(),1,1,sizeof(Count),0,0,&e.n);
      std::cout<<' '<<e.q.root<<' '<<e.q.score+prepaid<<' '<<w;
    }
    std::cout<<'\n';
    std::cerr<<"measured "<<dp.size()-1<<' '<<splits<<' '<<kept<<' '
             <<products<<' '<<screened<<' '<<passes<<' '<<top.size()<<'\n';
  }
};
}
int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  check(argc==2);
  int degree;
  while (std::cin>>degree) {
    Junction j(std::cin,degree);
    if (*argv[1]=='1') j.run<true>(); else j.run<false>();
  }
  check(std::cin.eof());
}
