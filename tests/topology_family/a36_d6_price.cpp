// Look up exact attainable responses to the physical right request.
// Every printed value is bounded by the submitted profile total.
#include <cstdint>
#include <vector>
#include <array>
#include <iostream>
#include <stdexcept>
#include <algorithm>
using U=std::uint64_t;
struct Row { U root,score,count; };
int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  if (argc!=2) return 1;
  bool replay=argv[1][0]=='1';
  unsigned n,width,queries;
  while (std::cin>>n>>width>>queries) {
    if (width>15) return 2;
    std::vector<Row> entries(n);
    for (auto& e:entries) if (!(std::cin>>e.root>>e.score>>e.count)) return 3;
    while (queries--) {
      int available;
      std::array<int,15> roots{},caps{};
      std::cin>>available;
      for (unsigned j=0;j<width;++j) std::cin>>roots[j]>>caps[j];
      if (!std::cin) return 4;
      U total=0;
      for (auto [u,s,v]:entries) {
        int free=available;
        for (unsigned k=0;k<width && free>=0;++k) {
          auto j=replay?width-1-k:k;
          int m=(u>>(2*j))&3,score=(s>>(4*j))&15;
          int join=!(m&roots[j]);
          if (replay) {
            auto attach=[&](int bit){return !(m&bit)+!(roots[j]&bit);};
            join=std::min(attach(1),attach(2));
          }
          free-=std::max(0,score+join-caps[j]);
        }
        if (free>=0) total+=v;
      }
      std::cout<<total<<'\n';
    }
  }
  return !std::cin.eof();
}
