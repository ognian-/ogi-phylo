// Two binary characters on the same unordered named resolutions.
// No Larch3 includes. The caller handles signed expansion of optional clades.
#include <cstdint>
#include <cstdlib>
#include <cstdio>
namespace {
using U = uint64_t;
struct Nat { U a[4]; };
void check(bool valid) { if(!valid) std::abort(); }
void add(Nat& dst, const Nat& left, U mult, const Nat& right) {
  // At most 43 real or contracted terminals. F(43) is 209 bits.
  U next=0;
  for(unsigned i=0;i<4;++i) {
    const auto t=__uint128_t(left.a[i])*mult+next;
    const auto a=U(t);
    next=U(t>>64);
    if(!a) continue;
    U carry=0;
    for(unsigned j=0;j+i<4;++j) {
      const auto x=__uint128_t(right.a[j])*a+dst.a[j+i]+carry;
      dst.a[j+i]=U(x);
      carry=U(x>>64);
    }
    check(!carry);
    for(unsigned j=4-i;j<4;++j) check(!right.a[j]);
  }
  check(!next);
}
struct Item { U state; Nat ways; };
struct Row { U key; Item *v; unsigned n; };
constexpr unsigned cardinal=1u<<18, states=1024;
Row memo[cardinal]{};
unsigned nrows=0;
U counts[9]{}, choose[44][44]{};
Nat trees[44]{};
int join[states][states];
unsigned nstates,mask[states],first[states],second[states],extra[states];
int ids[9][16][16][16];
unsigned low(unsigned u) {return u<2?u:2;}
unsigned excess(unsigned u) {return u>2?u-2:0;}
unsigned combine(unsigned a,unsigned b) {return (a&b)?(a&b):(a|b);}
unsigned lim,clip,wx,wy;
void build() {
  for(unsigned i=0;i<44;++i) {
    choose[i][0]=choose[i][i]=1;
    for(unsigned j=1;j<i;++j) choose[i][j]=choose[i-1][j-1]+choose[i-1][j];
    trees[i]={};
    if(i<2) trees[i].a[0]=1;
    else add(trees[i],trees[i-1],2*i-3,trees[1]);
  }
  nstates=0;
  const unsigned top=clip?2:lim+2;
  for(unsigned i=0;i<=top;++i) for(unsigned j=0;j<=top;++j)
    for(unsigned k=0;k<=(clip?lim:0);++k) {
      if(!clip && wx*excess(i)+wy*excess(j)>lim) continue;
      for(unsigned m=0;m<9;++m) {
        check(nstates<states);
        ids[m][i][j][k]=int(nstates);
        mask[nstates]=m;
        first[nstates]=i;
        second[nstates]=j;
        extra[nstates++]=k;
      }
    }
  for(unsigned i=0;i<nstates;++i) for(unsigned j=0;j<nstates;++j) {
    const auto x=1+mask[i]/3, y=1+mask[i]%3, u=1+mask[j]/3, v=1+mask[j]%3;
    const auto a=first[i]+first[j]+!(x&u), b=second[i]+second[j]+!(y&v);
    const auto e=extra[i]+extra[j]+wx*excess(a)+wy*excess(b);
    const auto m=3*(combine(x,u)-1)+combine(y,v)-1;
    join[i][j]=e>lim?-1:clip?ids[m][low(a)][low(b)][e]:ids[m][a][b][0];
  }
}

struct Builder {
  Nat totals[states]{};
  bool touched[states]{};
  unsigned list[states], used{};
  void put(unsigned state,const Nat& v) {
    touched[state]=true;
    list[used++]=state;
    totals[state]=v;
  }
  void multiply(const Row& left,const Row& right,U mult) {
    ++counts[3];
    counts[4]+=U(left.n)*right.n;
    for(unsigned i=0;i<left.n;++i) {
      const auto& a=left.v[i];
      const auto* rule=join[a.state];
      for(unsigned j=0;j<right.n;++j) {
        const auto& b=right.v[j];
        const int address=rule[b.state];
        if(address<0) continue;
        ++counts[5];
        if(!touched[address]) {
          touched[address]=true;
          list[used++]=unsigned(address);
        }
        add(totals[address],a.ways,mult,b.ways);
      }
    }
  }
  const Row& lookup(U key);
  void split(U all,U todo,U take,U mult,bool anchor) {
    if(!todo) {
      if(take!=all) {
        const Row& left=lookup(take);
        const Row& right=lookup(all-take);
        multiply(left,right,mult);
      }
      return;
    }
    unsigned offset=(unsigned(__builtin_ctzll(todo))/6)*6;
    unsigned n=(todo>>offset)&63;
    U rest=todo^(U(n)<<offset);
    for(unsigned i=anchor;i<=n;++i)
      split(all,rest,take+(U(i)<<offset),mult*choose[n-anchor][i-anchor],false);
  }
  void fill(Row& dst,U key) {
    const unsigned i=unsigned(__builtin_ctzll(key))/6;
    const unsigned n=(key>>(6*i))&63;
    if(key==(U(n)<<(6*i))) put(unsigned(ids[i][0][0][0]),trees[n]);
    else split(key,key,0,1,true);
    dst.n=used;
    dst.v=static_cast<Item*>(std::malloc(sizeof(Item)*used));
    check(dst.v || !used);
    for(unsigned j=0;j<used;++j) {
      const unsigned idx=list[j];
      dst.v[j]={idx,totals[idx]};
    }
    counts[1]+=used;
    if(used>counts[2]) counts[2]=used;
  }
};
const Row& Builder::lookup(U key) {
  check(key);
  U z=key*0x9e3779b97f4a7c15ULL;
  z=(z^(z>>32))*0xbf58476d1ce4e5b9ULL;
  unsigned index=unsigned(z^(z>>29))&(cardinal-1);
  while(memo[index].key && memo[index].key!=key)
    index=(index+1)&(cardinal-1);
  auto& slot=memo[index];
  if(slot.key) return slot;
  check(++nrows<cardinal-1);
  slot.key=key;
  Builder generator;
  generator.fill(slot,key);
  return slot;
}
}

extern "C" void init_chart(unsigned limit,unsigned compressed,unsigned a,unsigned b) {
  check(limit<=5 && a && b && a<=8 && b<=8 && compressed<=1);
  for(auto& row:memo) {std::free(row.v); row={};}
  nrows=0;
  for(auto& v:counts) v=0;
  lim=limit; clip=compressed; wx=a; wy=b;
  build();
}
extern "C" unsigned chart(U key,U *out) {
  unsigned n=0;
  for(unsigned i=0;i<9;++i) n+=(key>>(6*i))&63;
  check(!(key>>54) && n && n<=43);
  Builder lookup;
  const Row& row=lookup.lookup(key);
  for(unsigned j=0;j<row.n;++j) {
    const auto& item=row.v[j];
    const auto s=item.state;
    *out++=mask[s]; *out++=first[s]; *out++=second[s]; *out++=extra[s];
    for(U v:item.ways.a) *out++=v;
  }
  return row.n;
}
extern "C" void metrics(U *out) {
  counts[0]=nrows;
  for(auto v:counts) *out++=v;
}
