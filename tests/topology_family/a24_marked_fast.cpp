// Physical OR grants. Adapted from the A22 single-score circuit.
// A row tracks activated grants having a completion outside its scope.
// Once such a grant closes it contributes one power to the mark polynomial.
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <gmp.h>

namespace {
using U = unsigned long;
using Bits = __uint128_t;
constexpr unsigned limit = 128, capacity = 1u<<19, slots = 1u<<21;
static_assert(sizeof(U)==8);
unsigned pop(U x) { return __builtin_popcountl(x); }
unsigned count(Bits x) { return pop(U(x))+pop(U(x>>64)); }
unsigned first(Bits x) { return U(x) ? __builtin_ctzl(U(x)) : 64+__builtin_ctzl(U(x>>64)); }
void check(bool valid) { if (!valid) std::abort(); }
unsigned n, nedge, cap, degree;
U root, sides[limit+1];
U weights[limit+1],work{},peak{};
Bits arcs[64]{};
mpz_t scratch;
Bits tags[64], inside[limit+1], collide[limit+1];
U red, blue;

// Positive frontier distributions for unrestricted rooted resolutions.
// Truncate only the Fitch score. No truncation of the mark variable.
mpz_t trees[64], lift[64][64], binary[64][64][3][5], product;
U choose[64][64];
void init_binary() {
  mpz_init(product);
  for(unsigned i=0;i<=n;++i) {
    mpz_init_set_ui(trees[i],1);
    if(i>1) mpz_mul_ui(trees[i],trees[i-1],2*i-3);
    choose[i][0]=choose[i][i]=1;
    for(unsigned j=1;j<i;++j) choose[i][j]=choose[i-1][j-1]+choose[i-1][j];
    for(unsigned j=0;j<=i;++j) {
      mpz_init(lift[i][j]);
      mpz_divexact(lift[i][j],trees[i],trees[j]);
    }
  }
  for(unsigned a=0;a<=n;++a) for(unsigned b=0;b<=n-a;++b) {
    auto& out=binary[a][b];
    for(auto& row:out) for(auto& value:row) mpz_init(value);
    if(!a || !b) {
      mpz_set(out[a ? 0 : b ? 1 : 2][0],trees[a+b]);
      continue;
    }
    for(unsigned i=1;i<=a;++i) for(unsigned j=0;j<=b;++j) {
      if(i==a && j==b) continue;
      const U mult=choose[a-1][i-1]*choose[b][j];
      for(unsigned u=1;u<=3;++u) for(unsigned x=0;x<=cap;++x) {
        const auto& left=binary[i][j][u-1][x];
        if(!mpz_sgn(left)) continue;
        for(unsigned v=1;v<=3;++v) {
          const unsigned cost=x+!(u&v), mask=(u&v) ? u&v : u|v;
          for(unsigned y=0;y+cost<=cap;++y) {
            const auto& right=binary[a-i][b-j][v-1][y];
            if(!mpz_sgn(right)) continue;
            mpz_mul(product,left,right);
            mpz_addmul_ui(out[mask-1][cost+y],product,mult);
          }
        }
      }
    }
  }
}

struct Sum { U grants; unsigned key,index; mpz_t value; };
struct Row { Sum *terms{}; unsigned size{}, space{}; };
unsigned location[slots];
void clear(Row& row) {
  for(unsigned j=0;j<row.size;++j) mpz_clear(row.terms[j].value);
  std::free(row.terms);
  row={};
}
mpz_ptr add(Row& out,unsigned key,U grants=0) {
  U x=grants*0x9e3779b97f4a7c15UL+U(key)*0xbf58476d1ce4e5b9UL;
  unsigned i=unsigned(x^(x>>31))&(slots-1);
  while(location[i]) {
    auto& e=out.terms[location[i]-1];
    if(e.grants==grants && e.key==key) return e.value;
    i=(i+1)&(slots-1);
  }
  check(out.size<slots/2);
  if(out.size==out.space) {
    out.space=out.space ? 2*out.space : 16;
    out.terms=static_cast<Sum*>(std::realloc(out.terms,out.space*sizeof(Sum)));
    check(out.terms);
  }
  auto& v=out.terms[out.size++];
  location[i]=out.size;
  v.index=i; v.grants=grants;
  v.key=key;
  mpz_init(v.value);
  return v.value;
}
void finish(Row& out) {
  unsigned j=0;
  for(unsigned i=0;i<out.size;++i) {
    auto& v=out.terms[i];
    location[v.index]=0;
    if(mpz_sgn(v.value)) {
      if(j!=i) out.terms[j]=v;
      ++j;
    } else mpz_clear(v.value);
  }
  out.size=j;
  work+=j;
  if(j>peak)peak=j;
}

// Compile a circuit on residual sets of optional clades. A forest gate
// either omits an anchor, or joins the contracted clade containing it to
// a forest on candidates disjoint from that clade.
struct Branch { unsigned left, right; };
struct Stage {
  unsigned source{}, side{}, uses{}, begin{}, end{};
  Row value{};
  U boundary{};
};
Stage stage[capacity];
Branch branches[4*capacity];
unsigned stages=1, fan=0, tree_id[limit+1];
Bits keys[2*capacity];
unsigned ids[2*capacity];
U frontier(Bits active) {
  U mask=0;
  for(unsigned j=0;j<64;++j)
    if((active&arcs[j]) && (arcs[j]&~active)) mask|=1UL<<j;
  return mask;
}
unsigned forest(Bits);
unsigned retain(unsigned i) { ++stage[i].uses; return i; }
unsigned contract(unsigned i) {
  if(tree_id[i]) return tree_id[i];
  const unsigned child=forest(inside[i]);
  check(stages+1<capacity);
  const unsigned next=stages++;
  tree_id[i]=next;
  stage[next].side=i;
  if(i!=nedge) stage[next].boundary=frontier(inside[i]|(Bits(1)<<i));
  stage[next].source=retain(child);
  return next;
}
unsigned forest(Bits active) {
  if(!active) return 0;
  U x=U(active)^U(active>>64)*0x9e3779b97f4a7c15UL;
  x=(x^(x>>31))*0xbf58476d1ce4e5b9UL;
  x=(x^(x>>27))*0x94d049bb133111ebUL;
  unsigned index=unsigned(x^(x>>33))&(2*capacity-1);
  while(keys[index] && keys[index]!=active) index=(index+1)&(2*capacity-1);
  if(keys[index]) return ids[index];
  keys[index]=active;
  Bits best=0;
  unsigned low=limit+1;
  for(unsigned j=0;j<n;++j) {
    const auto set=active&tags[j];
    if(set && count(set)<low) { best=set; low=count(set); }
  }
  check(best && fan+low<4*capacity);
  const unsigned start=fan;
  fan+=low;
  const unsigned skip=forest(active^best);
  unsigned cursor=start;
  for(;best;best&=best-1) {
    const unsigned i=first(best);
    branches[cursor++]={retain(contract(i)),retain(forest(active&~collide[i]))};
  }
  check(stages+1<capacity);
  const unsigned id=ids[index]=stages++;
  stage[id].source=retain(skip);
  stage[id].boundary=frontier(active);
  stage[id].begin=start;
  stage[id].end=cursor;
  return id;
}

void emit(Row& out,unsigned key,U grants,U keep,const mpz_t v,bool negative=false) {
  auto z=add(out,key,grants&keep);
  auto shift=pop(grants&~keep)*degree;
  if(shift) mpz_mul_2exp(scratch,v,shift);
  if(negative) mpz_sub(z,z,shift?scratch:v);
  else mpz_add(z,z,shift?scratch:v);
}

void merge(Row& out,const Row& left,const Row& right,U keep) {
  for(unsigned i=0;i<left.size;++i) {
    const auto& a=left.terms[i];
    for(unsigned j=0;j<right.size;++j) {
      const auto& b=right.terms[j];
      const unsigned key=a.key+b.key;
      if((key>>18)>cap) continue;
      const U marks=a.grants|b.grants;
      if(marks&~keep) {
        mpz_mul(product,a.value,b.value);
        emit(out,key,marks,keep,product);
      } else mpz_addmul(add(out,key,marks),a.value,b.value);
    }
  }
}

void resolve(Row& out,unsigned side,const Row& input,U keep) {
  mpz_t v; mpz_init(v);
  const U mask=sides[side];
  const unsigned a=pop(mask&red), b=pop(mask&blue), m=pop(mask);
  for(unsigned j=0;j<input.size;++j) {
    const auto& term=input.terms[j];
    const unsigned key=term.key, x=a-(key&63), y=b-((key>>6)&63);
    const unsigned k=m-((key>>12)&63), cost=key>>18;
    check(k<=m && x<=k && y<=k && x+y<=k);
    mpz_mul(product,term.value,lift[k][x+y]);
    for(unsigned state=1;state<=3;++state) for(unsigned d=0;d+cost<=cap;++d) {
      const auto& mass=binary[x][y][state-1][d];
      if(!mpz_sgn(mass)) continue;
      check((state!=1 || a) && (state!=2 || b));
      const unsigned code=(a-(state==1))|((b-(state==2))<<6)|((m-1)<<12)|((cost+d)<<18);
      if(side==nedge) {
        mpz_mul(v,product,mass);
        emit(out,code,term.grants,keep,v);
      } else {
        mpz_mul(v,product,mass);
        const auto extra=weights[side];
        if(extra && !(extra&~term.grants)) continue;
        if(extra) emit(out,code,extra|term.grants,keep,v);
        emit(out,code,term.grants,keep,v,true);
      }
    }
  }
  mpz_clear(v);
}

unsigned uses[capacity];
void release(unsigned i) {
  check(uses[i]);
  if(!--uses[i]) clear(stage[i].value);
}
void evaluate(unsigned terminal,unsigned stem) {
  work=peak=0;
  for(unsigned i=0;i<stages;++i) uses[i]=stage[i].uses;
  Row& zero=stage[0].value;
  mpz_set_ui(add(zero,0),1);
  finish(zero);
  for(unsigned i=1;i<stages;++i) {
    auto& step=stage[i];
    const auto& input=stage[step.source].value;
    auto& out=step.value;
    if(step.begin==step.end) resolve(out,step.side,input,step.boundary);
    else {
      for(unsigned j=0;j<input.size;++j) {
        const auto& t=input.terms[j];
        emit(out,t.key,t.grants,step.boundary,t.value);
      }
      for(unsigned j=step.begin;j<step.end;++j) {
        const auto [a,b]=branches[j];
        merge(out,stage[a].value,stage[b].value,step.boundary);
        release(a); release(b);
      }
    }
    finish(out);
    release(step.source);
  }
  mpz_t totals[15];
  for(auto& v:totals) mpz_init(v);
  auto& answer=stage[terminal].value;
  for(unsigned j=0;j<answer.size;++j) {
    const auto& t=answer.terms[j];
    const unsigned key=t.key;
    const unsigned state=(pop(red)>(key&63)) ? 1 : (pop(blue)>((key>>6)&63)) ? 2 : 3;
    const unsigned score=(key>>18)+(stem && !(stem&state));
    check(!t.grants && mpz_sgn(t.value)>=0);
    if(score<=cap) mpz_add(totals[(stem?0:state-1)*5+score],totals[(stem?0:state-1)*5+score],t.value);
  }
  clear(answer);
  std::printf("%lu %lu\n",work,peak);
  for(unsigned i=0;i<15;++i) {
    if(i%5<=cap && (!stem || i<5)) gmp_printf("%Zd\n",totals[i]);
    mpz_clear(totals[i]);
  }
  std::fflush(stdout);
}
} // namespace

int main() {
  check(std::scanf("%u%u%u",&n,&cap,&nedge)==3 && n<=50 && n>=2 && cap<=4 && nedge<=limit);
  init_binary();
  mpz_init(scratch);
  degree=unsigned(mpz_sizeinbase(trees[n],2));
  sides[nedge]=root=(1UL<<n)-1;
  for(unsigned i=0;i<nedge;++i) {
    check(std::scanf("%lu%lu",sides+i,weights+i)==2);
    for(U q=weights[i];q;q&=q-1) arcs[__builtin_ctzl(q)] |= Bits(1)<<i;
    check(sides[i]<root && pop(sides[i])>=2);
    for(unsigned j=0;j<i;++j) check(sides[i]!=sides[j]);
    for(unsigned j=0;j<n;++j) if(sides[i]>>j&1) tags[j]|=Bits(1)<<i;
  }
  for(unsigned i=0;i<=nedge;++i) for(unsigned j=0;j<nedge;++j) {
    const U both=sides[j]&sides[i];
    if(both==sides[j] && i!=j) inside[i]|=Bits(1)<<j;
    if(i!=nedge && both) collide[i]|=Bits(1)<<j;
  }
  const unsigned target=contract(nedge);
  std::printf("%u %u %u\n",degree,stages,fan);
  std::fflush(stdout);
  unsigned stem{};
  while(std::scanf("%lu%lu%u",&red,&blue,&stem)==3) {
    check(!(red&blue) && (red|blue)<=root && stem<=3);
    evaluate(target,stem);
  }
}
