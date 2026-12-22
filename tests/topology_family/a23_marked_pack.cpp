// Proposal search only. Python verifies supports and every charge.
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {
using U = unsigned long long;
constexpr unsigned limit=256, max_size=12;
void check(bool v) {if(!v) std::abort();}
unsigned pop(U u) {return __builtin_popcountll(u);}
struct Column {unsigned site; U side; unsigned varies;};
struct Pack {
  unsigned n,ids[max_size];
  int price;
};
unsigned ncols,ncells;
Column cols[limit];
U cells[64];

unsigned noise(unsigned v) {
  v=(v^(v>>16))*0x7feb352du;
  v=(v^(v>>15))*0x846ca68bu;
  return v^(v>>16);
}

struct Proposal {
  bool reverse;
  unsigned variant;
  bool global;
  bool active[limit]{},spent[limit]{},first=true;

  int cost(unsigned i) const {
    return 1+int(global || (!active[i] && cols[i].varies<2));
  }
  Pack seed(U cell,unsigned i) const {
    const U t=cols[i].side&cell;
    if(!t || t==cell) return {};
    U blocks[64]{t,t^cell};
    unsigned width=2;
    Pack best{},trial{1,{i},1-cost(i)};
    while(trial.n<max_size) {
      int high=-10;
      unsigned bonus=0,id=0;
      for(unsigned j=0;j<ncols;++j) {
        if(spent[j]) continue;
        U side=cols[j].side;
        unsigned strips=0,even=0;
        for(unsigned k=0;k<width;++k) {
          const U a=blocks[k]&side,b=blocks[k]&~side;
          if(a && b) {
            ++strips;
            unsigned u=pop(a),v=pop(b);
            even+=u<v?u:v;
          }
        }
        if(strips<2) continue;
        const int net=int(strips)-cost(j);
        unsigned score;
        switch(variant%4) {
          case 0: score=even;break;
          case 1: score=even*4+strips;break;
          case 2: score=64-even;break;
          default: score=0;break;
        }
        score=1024*score+(noise(i+251*j+1331*variant)&1023);
        if(net>high || (net==high && score>bonus)) {
          high=net;bonus=score;id=j;
        }
      }
      if(high<0) break;
      unsigned width2=width;
      for(unsigned j=0;j<width;++j) {
        const U a=blocks[j]&cols[id].side,b=blocks[j]&~cols[id].side;
        if(a && b) {blocks[j]=a;blocks[width2++]=b;}
      }
      width=width2;
      trial.ids[trial.n++]=id;
      trial.price+=high;
      if(trial.price>best.price || (trial.price==best.price && trial.price && (variant&4))) best=trial;
    }
    return best;
  }
  void solve(U cell,unsigned mode) {
    for(unsigned i=0;i<ncols;++i) {
      auto s=cols[i].site;
      spent[i]=(mode==1 && (s==807 || s==2205)) ||
               (mode==2 && (s==1035 || s==1482 || s==2166 || s==177 || s==813));
    }
    for(;;) {
      Pack best{};
      for(unsigned i=0;i<ncols;++i) if(!spent[i]) {
        auto q=seed(cell,i);
        if(q.price>best.price || (q.price==best.price && q.n<best.n)) best=q;
      }
      if(!best.price) return;
      std::printf("%s%llu",first?"":",",cell);
      first=false;
      for(unsigned j=0;j<best.n;++j) {
        const auto i=best.ids[j];
        check(!spent[i]);
        std::printf("/%u",cols[i].site);
        active[i]=spent[i]=true;
      }
    }
  }
  void run(U whole,unsigned mode) {
    if(global) solve(whole,mode);
    else for(unsigned k=0;k<ncells;++k) solve(cells[reverse?ncells-k-1:k],mode);
    if(first) std::putchar('-');
  }
};
}
int main() {
  char raw[100000],items[10000];
  unsigned b,c,n;
  check(std::fgets(raw,sizeof(raw),stdin));
  std::puts("box\tclass\tglobal\treserve\tvariant\tgroups");
  while(std::scanf("%u%u%u%9999s%99999s",&b,&c,&n,items,raw)==5) {
    check(n<64);
    ncells=ncols=0;
    for(char* s=items;*s;) {
      check(ncells<64);
      cells[ncells++]=std::strtoull(s,&s,10);
      if(*s) check(*s++==',');
    }
    for(char* s=raw;*s;) {
      check(ncols<limit);
      auto& col=cols[ncols++];
      col.site=std::strtoul(s,&s,10);
      check(*s++=='/');
      col.side=std::strtoull(s,&s,10);
      col.varies=0;
      for(unsigned j=0;j<ncells;++j) if((col.side&cells[j]) && (cells[j]&~col.side)) ++col.varies;
      if(*s) check(*s++==',');
    }
    for(unsigned g=0;g<=1;++g) {
      if(!g && ncells==1) continue;
      for(unsigned mode=0;mode<3;++mode) for(unsigned v=0;v<8;++v) {
        std::printf("%u\t%u\t%u\t%u\t%u\t",b,c,g,mode,v);
        Proposal search{bool(v&1),v,bool(g)};
        search.run((U(1)<<n)-1,mode);
        std::putchar('\n');
      }
    }
  }
}
