// Keep the A31 star bound d <= 29. Box 209 has 31 tips in total,
// distributed over several junctions. Products between different
// junctions are already taken with arbitrary precision.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main archived_a31
#include "a31_d6_left.cpp"
#undef main
#pragma GCC diagnostic pop

int main() {
  std::ios::sync_with_stdio(false);
  int width;
  require(bool(std::cin>>width));
  Response run(width);
  int n;
  int rows=0;
  while (std::cin>>n) {
    require(n>0 && n<=30);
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
      require(sizes[i]<=31);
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
    if (++rows%10==0) std::cerr<<"left "<<rows<<' '<<run.entries<<' '<<run.products<<'\n';
  }
  std::cerr<<run.cache.size()<<' '<<run.entries<<' '<<run.products<<'\n';
  require(std::cin.eof());
}
