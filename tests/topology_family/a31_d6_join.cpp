// Price a pair of A31 colored hierarchy readings. The old expression is
// the projection to the first fourteen sites, checked on every named row.
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <gmpxx.h>

namespace {
using U = std::uint64_t;
using Mask = unsigned __int128;
using Big = mpz_class;
using Costs = std::array<int,16>;
constexpr int original=(1<<14)-1, s960=1<<14, s1815=1<<15, both=65535;
constexpr int panels[4]={original,original|s960,original|s1815,both};
constexpr int left[16]={0,1,2,3,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,4,5};
constexpr int right[16]={-1,4,-1,3,0,1,2,5,6,6,6,2,7,8,9,10};
void require(bool ok,const char* why) {
  if (!ok) throw std::runtime_error(why);
}

template<class T>
struct Cell {
  U mask,score;
  T count;
  int obs(int j) const {
    // Pack each score and root mask as 4*score + mask. Zero is
    // reserved for a missing reading.
    return j<0?0:4*((score>>(4*j))&15)+((mask>>(2*j))&3);
  }
  U project(int n) const {
    return (mask&((U{1}<<(2*n))-1))|((score&((U{1}<<(4*n))-1))<<(2*n));
  }
};
using L=Cell<Big>;
using R=Cell<U>;

template<class C>
std::vector<C> profile(std::istream& f) {
  int n;
  require(bool(f>>n) && n>=0,"missing profile");
  std::vector<C> raw(n);
  for (auto& r:raw)
    require(bool(f>>r.mask>>r.score>>r.count) && r.count>0,"invalid response");
  return raw;
}
template<class C>
std::vector<std::vector<C>> bank(std::istream& f) {
  std::vector<std::vector<C>> out;
  std::size_t n;
  while (f>>n) {
    require(n==out.size(),"misordered premise");
    out.push_back(profile<C>(f));
  }
  require(f.eof() && !out.empty(),"premise missing");
  return out;
}

struct Left {
  std::vector<L> base,duo,aligned,tail,rest;
  bool measured=false;
};

std::vector<Left> left_bank(std::string old,std::string dir,std::string build) {
  std::ifstream full(old+"/d6-left.txt"),pair(old+"/d6-pair.txt"),raw(dir+"/d6-left.txt"),
                joint(dir+"/d6-duo.txt"),index(build+"/map0");
  const auto four=bank<L>(full),two=bank<L>(pair);
  std::vector<Left> out;
  int i,j,measured;
  while (index>>i>>j>>measured) {
    auto& a=out.emplace_back();
    a.duo=profile<L>(joint);
    a.base=four.at(i);
    std::unordered_map<U,Big> margin,rest,pool;
    Big balance=0;
    for (auto& c:two.at(j)) {
      rest[c.project(2)]+=c.count;
      balance+=c.count;
    }
    for (auto& c:a.base) {
      margin[c.project(4)]+=c.count;
      const U masks=(c.mask&3)|((c.mask>>2)&12);
      const U scores=(c.score&15)|((c.score>>4)&240);
      rest[masks|(scores<<4)]-=c.count;
    }
    for (auto& c:a.duo) {
      require((c.obs(0)&3) && (c.obs(1)&3) && c.obs(0)/4<=2 && c.obs(1)/4<=4,
              "bad new two-site profile");
      balance-=c.count;
      pool[c.project(2)]+=c.count;
    }
    require(balance<=0 && a.duo.size()<32,"two-site volume or width");
    for (auto& [k,x]:rest) {
      require(x>=0,"left residual underflow");
      // Lift just 813 and 735 into their original positions.
      if (x>0) {
        a.tail.push_back({(k&3)|((k&12)<<2),((k>>4)&15)|(k&3840),x});
        a.base.push_back(a.tail.back());
      }
    }
    if (!measured) continue;
    a.measured=true;
    a.aligned=profile<L>(raw);
    for (auto& c:a.aligned) {
      constexpr int caps[]={4,4,5,4,2,4};
      for (int k=0;k<6;++k)
        require((c.obs(k)&3) && c.obs(k)/4<=caps[k],"left reading outside cap");
      margin[c.project(4)]-=c.count;
      pool[(c.mask>>8)|((c.score>>16)<<4)]-=c.count;
    }
    for (auto& [k,x]:margin) require(x==0,"left marginal differs from A28");
    for (auto& [k,x]:pool) {
      require(x>=0,"negative remaining two-site count");
      if (x>0) a.rest.push_back({k&15,k>>4,x});
    }
  }
  require(index.eof() && (raw>>std::ws).eof() && (joint>>std::ws).eof(),
          "left inventory mismatch");
  return out;
}

std::vector<std::vector<R>> right_bank(std::string old,std::string dir,std::string build) {
  std::ifstream full(old+"/d6-combined.txt"),raw(dir+"/d6-right.txt"),index(build+"/map1");
  const auto nine=bank<R>(full);
  std::vector<std::vector<R>> out;
  int i;
  while (index>>i) {
    auto cells=profile<R>(raw);
    std::unordered_map<U,U> margin;
    for (auto& c:nine.at(i)) margin[c.project(9)]+=c.count;
    for (auto& c:cells) {
      for (int k=0;k<11;++k)
        require((c.obs(k)&3) && c.obs(k)/4<=7,"invalid right reading");
      auto& x=margin[c.project(9)];
      require(c.count<=x,"right marginal underflow");
      x-=c.count;
    }
    for (auto& [k,x]:margin) require(x==0,"right marginal differs from A30");
    out.push_back(std::move(cells));
  }
  require(index.eof() && (raw>>std::ws).eof(),"right inventory mismatch");
  return out;
}

inline int size(Mask m) {
  return __builtin_popcountll(U(m))+__builtin_popcountll(U(m>>64));
}
struct Graph {
  std::vector<Mask> edges;
  Mask sites=0;
  void add(int i,int j) {
    require(0<=i && i<j && j<128,"invalid crossing");
    Mask e=(Mask(1)<<i)|(Mask(1)<<j);
    edges.push_back(e);
    sites|=e;
  }
  // With known minimum endpoints, forbid those vertices in the cover.
  int cover(Mask removed,Mask forbid=0) const {
    for (Mask e:edges) if (!(removed&e)) {
      Mask a=e&~forbid;
      if (!a) return 1000;
      Mask x=a&-a;
      int first=cover(removed|x,forbid);
      if (a!=x) first=std::min(first,cover(removed|(a^x),forbid));
      return first+1;
    }
    return 0;
  }
  int directed(Mask reserved,int minima) const {
    // Block a measured site only when the detached cost at this
    // particular end is known to be minimal for this refinement.
    Mask removed=reserved|(both^minima),forced=0;
    for (Mask e:edges) if (!(e&removed) && (e&minima)) {
      if (!(e&~Mask(minima))) return 1000;
      forced|=e&~Mask(minima);
    }
    return size(forced)+cover(removed|forced);
  }
};
struct Plan {int gain;Mask support;};
int sum(const Costs& paid,int sel) {
  int z=0;
  for (;sel;sel&=sel-1) z+=paid[__builtin_ctz(sel)];
  return z;
}
struct Budget {
  int free;
  Graph E,F;
  std::vector<Plan> plans{{0,0}};
  // Distinct supports giving the same charged set reduce to their
  // smallest allowance. Vertices outside both graphs can always be
  // charged. This enumerates every other possibility.
  std::array<std::map<int,int>,4> bills;
  int allowance(Plan plan,int subset) const {
    Mask erase=plan.support|subset;
    return free-plan.gain-E.cover(erase)-F.cover(erase);
  }
  void compile() {
    for (int i=0;i<4;++i) for (Plan p:plans) {
      int all=panels[i]&~p.support,incident=all&(E.sites|F.sites);
      int outside=all^incident;
      int base=allowance(p,all);
      int scope=(base==allowance(p,outside))?0:incident;
      for (int skip=scope;;skip=(skip-1)&scope) {
        int keep=all^skip,room=skip?allowance(p,keep):base;
        if (!skip || room<base) {
          auto [it,inserted]=bills[i].emplace(keep,room);
          if (!inserted) it->second=std::min(room,it->second);
        }
        if (!skip) break;
      }
    }
  }
  template<bool replay>
  bool ok(int index,const Costs& due) const {
    if (!replay && !(E.sites|F.sites)) {
      for (Plan p:plans) if (sum(due,panels[index]&~p.support)>free-p.gain) return false;
      return true;
    }
    if constexpr (!replay) {
      for (auto [charged,room]:bills[index]) if (sum(due,charged)>room) return false;
    } else {
      // Alternative exact calculation, driven by costs. Including a
      // site drops the cover bill by at most one per incident graph.
      int take=0,maybe=0;
      for (int k=0;k<16;++k) if (panels[index]&(1<<k)) {
        if (due[k]==0) continue;
        if (due[k]>=2 || !(E.sites&F.sites&(1<<k))) take|=1<<k;
        else maybe|=1<<k;
      }
      for (Plan plan:plans) {
        int opt=maybe&~plan.support;
        for (int x=opt;;x=(x-1)&opt) {
          int chosen=(take&~plan.support)|x;
          if (sum(due,chosen)>allowance(plan,chosen)) return false;
          if (!x) break;
        }
      }
    }
    return true;
  }
  template<bool replay>
  bool direction(const Costs& due,int minimumL,int minimumR) const {
    if (!(E.sites|F.sites)) {
      for (Plan p:plans) if (sum(due,both&~p.support)>free-p.gain) return false;
      return true;
    }
    for (Plan p:plans) {
      int spend=p.gain+sum(due,both&~p.support);
      if constexpr (!replay) {
        spend+=E.directed(p.support,minimumL)+F.directed(p.support,minimumR);
      } else {
        spend+=E.cover(p.support|(both^minimumL),minimumL)
              +F.cover(p.support|(both^minimumR),minimumR);
      }
      if (spend>free) return false;
    }
    return true;
  }
};

template<bool replay>
int whole(int a,int b) {
  if constexpr (!replay) return a/4+b/4+!(a&b&3);
  // A binary message costs its optimum plus one outside its root set.
  int red=!(a&1)+!(b&1),blue=!(a&2)+!(b&2);
  return a/4+b/4+std::min(red,blue);
}
struct Row {
  int box,cls,rank,extra,li,ri;
  U x,y;
  Big wide,previous;
  Costs floor,softL,softR;
  std::array<int,12> caps;
  Budget price;
  bool read(std::istream& f) {
    if (!(f>>box)) return false;
    f>>cls>>rank>>x>>y>>extra>>wide>>previous>>li>>ri>>price.free;
    for (auto& i:floor) f>>i;
    for (auto& i:caps) f>>i;
    for (auto& i:softL) f>>i;
    for (auto& i:softR) f>>i;
    for (Graph* g:{&price.E,&price.F}) {
      int n,i,j;
      require(bool(f>>n) && n>=0,"missing crossing graph");
      while (n--) {
        require(bool(f>>i>>j),"missing edge");
        g->add(i,j);
      }
    }
    int n;
    require(bool(f>>n) && n>=0,"missing plans");
    while (n--) {
      U hi,lo;
      int gain;
      require(bool(f>>gain>>hi>>lo) && gain>0,"invalid tariff");
      price.plans.push_back({gain,(Mask(hi)<<64)|lo});
    }
    return true;
  }
  int due(int i,int cost) const {return std::max(0,cost-floor[i]);}
};
struct Choice {
  Costs charges{};
  int shared[4]{};
  int paid=0,minima=0;
  U n;
};
template<bool replay>
std::vector<Choice> options(const std::vector<R>& cells,const Row& row) {
  std::vector<Choice> out;
  std::unordered_map<U,std::size_t> index;
  for (const R& c:cells) {
    Choice v;
    bool ok=true;
    for (int i=4;i<14;++i) {
      int obs=c.obs(right[i]),cost=whole<replay>(row.softL[i],obs);
      if (i<12 && cost>row.caps[i]) {ok=false;break;}
      v.paid+=v.charges[i]=row.due(i,cost);
      if (v.paid>row.price.free) {ok=false;break;}
      if (obs/4==row.softR[i]/4) v.minima|=1<<i;
    }
    if (!ok) continue;
    int pos=0;
    for (int i:{1,3,14,15}) {
      int obs=c.obs(right[i]);
      if (obs && obs/4==row.softR[i]/4) v.minima|=1<<i;
      v.shared[pos++]=obs?obs:row.softR[i];
    }
    // Equal payments, relevant local minima and all four shared
    // readings give the same left compatibility tests. Charges fit
    // three bits after the row budget check. Right scores fit three.
    if (row.price.free>7) {
      v.n=c.count;
      out.push_back(v);
      continue;
    }
    U key=(v.minima&row.price.F.sites)>>4&1023;
    for (int i=4;i<14;++i) key=(key<<3)|v.charges[i];
    for (int amount:v.shared) key=(key<<5)|amount;
    auto [it,inserted]=index.emplace(key,out.size());
    if (inserted) {
      v.n=c.count;
      out.push_back(v);
    } else out[it->second].n+=c.count;
  }
  return out;
}

// Left profiles share the same named refinements but need not identify
// the common refinement. Each compatible coupling is a transportation
// flow. Maximize its possible pass count separately for every right
// reading. There is no multiplication of marginal fractions.
struct Match {
  using Request=std::pair<unsigned,Big>;
  std::vector<Request> orders;
  void add(unsigned eligible,const Big& n) {
    if (!eligible) return;
    for (auto& [m,v]:orders) if (eligible==m) {v+=n;return;}
    orders.emplace_back(eligible,n);
  }
  static Big capacity(const std::vector<L>& pool,unsigned mask) {
    Big n=0;
    for (;mask;mask&=mask-1) n+=pool[__builtin_ctz(mask)].count;
    return n;
  }
  Big cuts(const std::vector<L>& pool) const {
    // At a tight cut the bought columns are precisely a union of
    // complete neighborhoods. Drop any others and the bill only falls.
    std::vector<unsigned> candidates{0};
    for (const auto& demand:orders) {
      std::size_t n=candidates.size();
      for (std::size_t i=0;i<n;++i) {
        unsigned both=candidates[i]|demand.first;
        if (std::find(candidates.begin(),candidates.end(),both)==candidates.end())
          candidates.push_back(both);
      }
    }
    Big best=-1;
    for (unsigned bought:candidates) {
      Big cost=capacity(pool,bought);
      for (auto& [options,count]:orders) if (options&~bought) cost+=count;
      if (best<0 || cost<best) best=cost;
    }
    return best;
  }
  Big flow(const std::vector<L>& pool) const {
    // Independent replay with residual arcs. Each compatible row-column
    // edge can carry the full capacity of its row.
    int n=orders.size(),t=1+n+pool.size();
    std::vector<std::vector<Big>> room(t+1,std::vector<Big>(t+1));
    for (int i=0;i<n;++i) {
      const auto& [mask,value]=orders[i];
      room[0][i+1]=value;
      for (unsigned x=mask;x;x&=x-1)
        room[i+1][n+1+__builtin_ctz(x)]=value;
    }
    for (std::size_t k=0;k<pool.size();++k) room[n+1+k][t]=pool[k].count;
    Big total=0;
    while (true) {
      std::vector<int> pred(t+1,-1),q{0};
      pred[0]=0;
      for (std::size_t k=0;k<q.size() && pred[t]<0;++k)
        for (int v=1;v<=t;++v) if (pred[v]<0 && room[q[k]][v]>0) {
          pred[v]=q[k];q.push_back(v);
        }
      if (pred[t]<0) return total;
      Big delta=room[pred[t]][t];
      for (int v=t;v;v=pred[v]) delta=std::min(delta,room[pred[v]][v]);
      for (int v=t;v;v=pred[v]) {
        room[pred[v]][v]-=delta;room[v][pred[v]]+=delta;
      }
      total+=delta;
    }
  }
  template<bool replay>
  Big max_ways(const std::vector<L>& pool) const {
    if (orders.empty()) return 0;
    if (orders.size()==1)
      return std::min(orders[0].second,capacity(pool,orders[0].first));
    if constexpr (replay) return flow(pool);
    return cuts(pool);
  }
};
enum Stage { PRIOR, R960, R1815, RIGHT, J960, J1815, SAME, COMMON, DIRECTED, JOINT, COUNT };

struct Option {
  int a,b,minL;
  bool overflow;
  Costs due{};
  int extra[2]{};
  Big count;
};
template<bool replay>
std::vector<Option> restrict_left(const Row& row,const std::vector<L>& cells) {
  std::vector<Option> out;
  std::unordered_map<U,std::size_t> index;
  for (const L& c:cells) {
    int a=whole<replay>(c.obs(0),row.softR[0]);
    int b=whole<replay>(c.obs(2),row.softR[2]);
    if (a>row.caps[0] || b>row.caps[2]) continue;
    int x=row.due(0,a),y=row.due(2,b);
    if (x+y>row.price.free) continue;
    Option v;
    v.a=c.obs(1)?c.obs(1):row.softL[1];
    v.b=c.obs(3)?c.obs(3):row.softL[3];
    v.due[0]=x;
    v.due[2]=y;
    v.minL=0;
    for (int i:{0,1,2,3,14,15}) {
      int obs=c.obs(left[i]);
      if (obs && obs/4==row.softL[i]/4) v.minL|=1<<i;
    }
    v.overflow=!c.obs(1) && c.obs(0)/4<=4 && c.obs(2)/4<=5;
    for (int j=0;j<2;++j) v.extra[j]=c.obs(j+4);
    U key=v.minL&row.price.E.sites;
    for (int value:{x,y,int(v.overflow),v.a,v.b,v.extra[0],v.extra[1]}) {
      require(0<=value && value<64,"left bundle");
      key=(key<<6)|value;
    }
    auto [it,inserted]=index.emplace(key,out.size());
    if (inserted) {
      v.count=c.count;
      out.push_back(std::move(v));
    } else out[it->second].count+=c.count;
  }
  return out;
}

struct Link {int x,y,minL;};
template<bool replay>
Link link(const Row& row,const Choice& r,int a,int b) {
  int mask=(a/4==row.softL[14]/4?s960:0)|(b/4==row.softL[15]/4?s1815:0);
  return {row.due(14,whole<replay>(a,r.shared[2])),
          row.due(15,whole<replay>(b,r.shared[3])),mask};
}

template<bool replay>
int accepted(const Budget& b,Costs& due,const Link& extra,int L,int R) {
  due[14]=extra.x;
  due[15]=extra.y;
  bool ok1=b.ok<replay>(1,due),ok2=b.ok<replay>(2,due);
  int result=(int(ok1)<<J960)|(int(ok2)<<J1815);
  if (ok1 && ok2 && b.ok<replay>(3,due)) {
    result|=1<<COMMON;
    if (!(b.E.sites|b.F.sites) || b.direction<replay>(due,extra.minL|L,R)) result|=1<<DIRECTED;
  }
  return result;
}

template<bool replay>
std::array<Big,COUNT> price(const Row& row,const Choice& opt,const std::vector<Option>& cells,
                            const std::vector<L>& pool,bool aligned=false) {
  std::array<Big,COUNT> raw{};
  std::array<Match,5> matching;
  std::vector<Link> positions;
  for (auto& c:pool) positions.push_back(link<replay>(row,opt,c.obs(0),c.obs(1)));
  Link relaxed=link<replay>(row,opt,row.softL[14],row.softL[15]);
  auto r=opt.shared;
  for (auto& c:cells) {
    int before=opt.paid+c.due[0]+c.due[2];
    if (before>row.price.free) continue;
    int u=whole<replay>(c.a,r[0]),v=whole<replay>(c.b,r[1]);
    if (u>row.caps[1] || v>row.caps[3]) continue;
    Costs p=opt.charges;
    p[0]=c.due[0];
    p[2]=c.due[2];
    std::array<unsigned,5> neighbors{};
    bool prior=false;
    int hits=0;
    auto attempt=[&](int h,int k) {
      if (h>row.caps[1] || k>row.caps[3]) return;
      p[1]=row.due(1,h);
      p[3]=row.due(3,k);
      if (before+p[1]+p[3]>row.price.free || !row.price.ok<replay>(0,p)) return;
      prior=true;
      if (aligned) {
        hits|=accepted<replay>(row.price,p,link<replay>(row,opt,c.extra[0],c.extra[1]),
                               c.minL,opt.minima);
        return;
      }
      hits|=accepted<replay>(row.price,p,relaxed,c.minL,opt.minima);
      for (std::size_t j=0;j<positions.size();++j) {
        int ok=accepted<replay>(row.price,p,positions[j],c.minL,opt.minima);
        for (int i=J960;i<=DIRECTED;++i) if (ok&(1<<i)) neighbors[i-J960]|=1u<<j;
      }
    };
    // A residual not explained at 813 or 735 must have overflowed
    // one of the two remaining A28 caps. Use the union, with each
    // single candidate required to pass every subset and tariff.
    if (c.overflow) {
      attempt(5+r[0]/4,v);
      attempt(u,5+r[1]/4);
    } else attempt(u,v);
    if (!prior) continue;
    if (aligned) {
      if (hits&(1<<DIRECTED)) raw[JOINT]+=c.count;
      continue;
    }
    raw[PRIOR]+=c.count;
    if (hits&(1<<J960)) raw[R960]+=c.count;
    if (hits&(1<<J1815)) raw[R1815]+=c.count;
    if (hits&(1<<COMMON)) raw[RIGHT]+=c.count;
    neighbors[SAME-J960]=neighbors[0]&neighbors[1];
    for (int i=0;i<5;++i) matching[i].add(neighbors[i],c.count);
  }
  if (!aligned)
    for (int i=0;i<5;++i) raw[J960+i]=matching[i].max_ways<replay>(pool);
  return raw;
}
template<bool replay>
std::array<Big,COUNT> solve(Row& row,const Left& bank,const std::vector<R>& Rs) {
  if constexpr (!replay) row.price.compile();
  auto base=restrict_left<replay>(row,bank.base);
  auto aligned=restrict_left<replay>(row,bank.aligned);
  auto tail=restrict_left<replay>(row,bank.tail);
  auto choices=options<replay>(Rs,row);
  std::array<Big,COUNT> raw{};
  for (const auto& opt:choices) {
    auto value=price<replay>(row,opt,base,bank.duo);
    if (bank.measured) {
      auto direct=price<replay>(row,opt,aligned,{},true);
      auto residual=price<replay>(row,opt,tail,bank.rest);
      value[JOINT]=direct[JOINT]+residual[DIRECTED];
      require(value[JOINT]<=value[DIRECTED],"aligned response too large");
    } else value[JOINT]=value[DIRECTED];
    for (int i=0;i<COUNT;++i) raw[i]+=value[i]*opt.n;
  }
  return raw;
}
void print(const Row& row,std::array<Big,COUNT> raw) {
  for (Big& n:raw) n=std::min(n,row.wide);
  if (raw[PRIOR]!=row.previous) {
    std::cerr<<row.box<<'/'<<row.cls<<' '<<row.rank<<" old "<<row.previous<<" got "<<raw[PRIOR]<<'\n';
    throw std::runtime_error("changed A30 bound");
  }
  std::cout<<row.box<<'\t'<<row.cls<<'\t'<<row.rank<<'\t'<<row.x<<'\t'<<row.y<<'\t'<<row.extra;
  for (int i=0;i<COUNT;++i) {
    if (i==SAME) std::cout<<'\t'<<std::min(raw[J960],raw[J1815]);
    std::cout<<'\t'<<raw[i];
  }
  std::cout<<'\n';
}
template<class Cells>
void singles(std::ostream& f,const Cells& cells,int offset) {
  for (int j=offset;j<offset+2;++j) {
    std::map<int,Big> tally;
    for (auto& c:cells) tally[c.obs(j)]+=c.count;
    f<<tally.size();
    for (const auto& [obs,n]:tally) f<<' '<<obs<<' '<<n;
    f<<'\n';
  }
  std::map<std::pair<int,int>,Big> pairs;
  for (auto& c:cells) pairs[{c.obs(offset),c.obs(offset+1)}]+=c.count;
  f<<pairs.size();
  for (const auto& [pair,n]:pairs) f<<' '<<pair.first<<' '<<pair.second<<' '<<n;
  f<<'\n';
}

// Deterministic literal controls from a31_d6_literal.py.
void trials() {
  int mode;
  while (std::cin>>mode) {
    if (mode==1) {
      Row row;
      require(row.read(std::cin),"missing control row");
      int a,b;
      Costs p;
      for (int& v:p) std::cin>>v;
      require(bool(std::cin>>a>>b),"missing control observation");
      row.price.compile();
      for (int i=0;i<4;++i)
        std::cout<<row.price.ok<false>(i,p)<<' '<<row.price.ok<true>(i,p)<<' ';
      std::cout<<row.price.direction<false>(p,a,b)<<' '
               <<row.price.direction<true>(p,a,b)<<'\n';
    } else {
      int n,k;
      require(bool(std::cin>>n>>k) && mode==2,"bad flow trial");
      std::vector<L> pool(n);
      Match m;
      for (auto& c:pool) std::cin>>c.count;
      while (k--) {
        unsigned mask;
        Big count;
        require(bool(std::cin>>mask>>count),"bad transport data");
        m.add(mask,count);
      }
      std::cout<<m.cuts(pool)<<' '<<m.flow(pool)<<'\n';
    }
  }
}

}
int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  if (argc==2 && std::string(argv[1])=="--trials") {trials();return 0;}
  require(argc==6,"usage: join A28 A30 DIR BUILD REPLAY");
  const auto l=left_bank(argv[1],argv[3],argv[4]);
  const auto r=right_bank(argv[2],argv[3],argv[4]);
  const bool replay=std::string(argv[5])=="1";
  if (replay) {
    std::ofstream marginals(std::string(argv[4])+"/singles");
    for (auto& bank:l) singles(marginals,bank.duo,0);
    for (auto& cells:r) singles(marginals,cells,9);
    require(bool(marginals),"missing singletons");
  }
  std::cerr<<"projected "<<l.size()<<' '<<r.size()<<'\n';
  std::cout<<"box\tclass\trank\tleft\tright\textra\tprevious\ts960\ts1815\tright"
             "\tboth960\tboth1815\tbest\tsame\tcommon\tdirected\tjoint\n";
  // Equal full conditional contexts can recur across named menus.
  // Cache only the unclipped counts. Apply each old cap independently.
  std::unordered_map<std::string,std::array<Big,COUNT>> memo;
  std::string line;
  while (std::getline(std::cin,line)) {
    Row row;
    std::istringstream input(line);
    require(row.read(input) && (input>>std::ws).eof(),"row format");
    std::size_t start=0;
    for (int i=0;i<8;++i) start=line.find(' ',start)+1;
    auto [it,first]=memo.try_emplace(line.substr(start));
    if (first) it->second=replay?solve<true>(row,l.at(row.li),r.at(row.ri))
                                :solve<false>(row,l.at(row.li),r.at(row.ri));
    print(row,it->second);
    if (row.rank%10000==0) std::cerr<<"d6 "<<row.cls<<' '<<row.rank<<'\n';
  }
  require(std::cin.eof(),"invalid context");
}
