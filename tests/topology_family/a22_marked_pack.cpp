// Greedy proposal engine. No topology bound depends on its optimality.
// Python verifies all selected site identities and Hamming certificates.
#include <cstdio>
#include <cstdlib>
#include <cstdint>
using U = unsigned long long;
struct Column { unsigned id; U side; };
struct Pack {
  unsigned n{}, rank{}, selected[32]{};
};
constexpr unsigned max_sites = 256;
unsigned n, m;
Column cols[max_sites];
static unsigned pop(U x) { return __builtin_popcountll(x); }
void check(bool x) { if(!x) std::abort(); }
Pack choose(const bool* busy, unsigned seed) {
  U cells[64]{cols[seed].side, ((U(1)<<n)-1)^cols[seed].side};
  unsigned width=2;
  Pack best{}, trial{1,0,{seed}};
  while(trial.n<32) {
    unsigned high=0,index=0;
    for(unsigned i=0;i<m;++i) {
      if(busy[i]) continue;
      const U set=cols[i].side;
      unsigned score=0;
      for(unsigned j=0;j<width;++j) {
        const U l=cells[j]&set, r=cells[j]&~set;
        if(l && r) {
          auto a=pop(l), b=pop(r);
          score+=64+(a<b ? a:b);
        }
      }
      if(score>high) { high=score; index=i; }
    }
    const unsigned strips=high/64;
    if(strips<2 || (trial.n>=2 && strips<3)) break;
    unsigned k=width;
    for(unsigned j=0;j<width;++j) {
      const U l=cells[j]&cols[index].side, r=cells[j]&~cols[index].side;
      if(l && r) { cells[j]=l; cells[k++]=r; }
    }
    width=k;
    trial.selected[trial.n++]=index;
    if(width>1+2*trial.n) {
      trial.rank=width-1-2*trial.n;
      if(trial.rank>best.rank) best=trial;
    }
  }
  return best;
}
void solve(bool reserve) {
  bool busy[max_sites]{};
  const unsigned menu[]{1665,1035,1482,813,2166,504,177,1491,634};
  if(reserve) for(unsigned i=0;i<m;++i)
    for(unsigned label:menu) if(cols[i].id==label) busy[i]=true;
  bool any=false;
  for(;;) {
    Pack best{};
    for(unsigned i=0;i<m;++i) {
      if(busy[i]) continue;
      const auto option=choose(busy,i);
      if(option.rank>best.rank || (option.rank==best.rank && option.n<best.n)) best=option;
    }
    if(!best.rank) break;
    if(any) std::putchar(',');
    any=true;
    for(unsigned k=0;k<best.n;++k) {
      const unsigned i=best.selected[k];
      check(!busy[i]); busy[i]=true;
      std::printf("%s%u",k?"/":"",cols[i].id);
    }
  }
  if(!any) std::putchar('-');
}
int main() {
  unsigned box,id;
  char items[100000];
  check(std::fgets(items,sizeof(items),stdin));
  std::puts("box\tclass\tall\treserve");
  while(std::scanf("%u%u%u%99999s",&box,&id,&n,items)==4) {
    check(n<64);
    char* s=items; m=0;
    while(*s) {
      check(m<max_sites);
      cols[m].id=std::strtoul(s,&s,10);
      check(*s++=='/');
      cols[m].side=std::strtoull(s,&s,10);
      check(cols[m].side && cols[m].side<(U(1)<<n));
      ++m;
      if(*s) check(*s++==',');
    }
    std::printf("%u\t%u\t",box,id); solve(false); std::putchar('\t'); solve(true); std::putchar('\n');
  }
}
