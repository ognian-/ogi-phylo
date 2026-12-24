// At each fixed reading on the right, match a new left cost profile
// to the same named trees in the earlier left panels.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main archived_a31_d6_main
#include "a31_d6_join.cpp"
#undef main
#pragma GCC diagnostic pop

namespace {
constexpr int MAX_B=12;
constexpr int count_sites=22;
struct Item {
  int box,cls,rank,li,ri,new_id,measured,segment,e;
  U x,y;
  Big old,prior,volume;
  U rhs;
  int room;
  int fee[count_sites],lhs[count_sites],other[count_sites];
  bool wider=false;
  int plus[4],soft[4];

  bool next(std::istream& source) {
    if (!(source>>box)) return false;
    source>>cls>>rank>>x>>y>>e>>li>>ri>>new_id>>measured>>segment>>old>>prior>>volume>>rhs>>room;
    for (auto& f:fee) source>>f;
    for (auto& l:lhs) source>>l;
    for (auto& r:other) source>>r;
    require(source.good() && box==126 && room>=0 && room<=MAX_B && old>=prior &&
            prior>=0 && volume>0 && rhs>0,"invalid request");
    return true;
  }
  template<bool replay> int cost(int i,int l,int r) const {
    return std::max(0,whole<replay>(l,r)-fee[i]);
  }
};

struct LeftSet {
  std::vector<L> base,extended;
  Big volume,missing;
  bool aligned=false;
};

// Use A31's exact four-site profile and residual pair, then refine
// with A32's bridge and, if available, the actual six-site association.
std::vector<LeftSet> old_sets(std::string first,std::string dir,std::string bridge,
                               std::string build) {
  auto old=left_bank(first,dir,build);
  std::ifstream full(build+"/aligned"),paired(bridge+"/d6-bridge.txt");
  int i;
  while (full>>i) {
    auto& a=old.at(i);
    require(!a.measured,"duplicate alignment");
    a.measured=true;
    a.aligned=profile<L>(full);
  }
  require(full.eof(),"invalid lifted inventory");
  std::vector<LeftSet> out;
  for (auto& a:old) {
    auto& s=out.emplace_back();
    s.base=std::move(a.base);
    for (auto& x:a.duo) s.volume+=x.count;
    if (!a.measured && a.duo.size()==1) {
      auto& c=a.duo.front();
      for (auto& x:s.base) if (x.obs(1))
        a.aligned.push_back({x.mask|(c.mask<<8),x.score|(c.score<<16),x.count});
      a.measured=true;
    }
    s.aligned=a.measured;
    s.extended=std::move(a.aligned);
    std::map<U,Big> margins,stock,pairs;
    Big used=0;
    for (auto& x:s.base) {
      if (s.aligned && x.obs(1)) margins[x.project(4)]+=x.count;
      pairs[x.obs(0)|(x.obs(2)<<8)]+=x.count;
      used+=x.count;
    }
    s.missing=s.volume-used;
    require(s.missing>=0,"excess base volume");
    for (auto& x:profile<L>(paired)) {
      pairs[x.obs(0)|(x.obs(1)<<8)]-=x.count;
      stock[x.project(4)]+=x.count;
    }
    for (const auto& [_,n]:pairs) require(n==0,"incorrect A32 pair");
    for (const auto& x:s.extended) {
      margins[x.project(4)]-=x.count;
      U mask=(x.mask&3)|((x.mask>>2)&12)|((x.mask>>4)&240);
      U score=(x.score&15)|((x.score>>4)&240)|((x.score>>8)&65280);
      stock[mask|(score<<8)]-=x.count;
    }
    for (const auto& [_,n]:margins) require(n==0,"lost exact cells");
    for (const auto& [k,n]:stock) {
      require(n>=0,"negative remaining columns");
      if (!n) continue;
      U m=k&255,h=k>>8;
      s.extended.push_back({(m&3)|((m&12)<<2)|((m&240)<<4),
                            (h&15)|((h&240)<<4)|((h&65280)<<8),n});
    }
  }
  require((paired>>std::ws).eof(),"unused A32 profiles");
  return out;
}

template<class T>
std::vector<std::vector<T>> raw_bank(std::string path) {
  std::ifstream file(path);
  std::vector<std::vector<T>> out;
  while ((file>>std::ws).peek()!=EOF) out.push_back(profile<T>(file));
  require(file.eof() && !out.empty(),"incomplete bank");
  return out;
}

struct Histogram {
  std::array<Big,MAX_B+1> n{};
  void add(int k,const Big& x) {
    require(k>=0,"negative fee");
    if (k<=MAX_B) n[k]+=x;
  }
};
template<bool replay>
Big fit(const Histogram& prices,const Histogram& spent,int room) {
  require(room<=MAX_B,"matcher range");
  if (room<0) return 0;
  if constexpr (!replay) {
    Big cap=0;
    for (int j=0;j<=room;++j) cap+=spent.n[j];
    Big best=cap;
    // At every threshold t, each passing pair consumes either a demand
    // below t or a cell with enough spare capacity for t.
    for (int t=1;t<=room+1;++t) {
      cap+=prices.n[t-1]-spent.n[room+1-t];
      best=std::min(best,cap);
    }
    return best;
  } else {
    Big result;
    auto stock=prices.n;
    for (int spare=0;spare<=room;++spare) {
      Big available=spent.n[room-spare];
      for (int t=spare;t>=0 && available;--t) {
        Big used=std::min(available,stock[t]);
        available-=used;
        stock[t]-=used;
        result+=used;
      }
    }
    return result;
  }
}

struct Response {
  Histogram coarse,joined,extended;
};
struct OptionR {
  int charge;
  int obs[4];
  U count;
};
using Replies=std::vector<OptionR>;

template<bool replay>
Replies reduce(const Item& q,const std::vector<R>& raw) {
  Replies result;
  std::unordered_map<U,std::size_t> index;
  U n=0;
  for (const auto& x:raw) {
    n+=x.count;
    int due=0;
    for (int i=4;i<14;++i) due+=q.cost<replay>(i,q.lhs[i],x.obs(right[i]));
    if (q.wider) for (int i=0;i<4;++i)
      due+=std::max(0,whole<replay>(q.soft[i],x.obs(11+i))-q.plus[i]);
    if (due>MAX_B) continue;
    U tag=due;
    OptionR add{due,{x.obs(4),x.obs(3),x.obs(9),x.obs(10)},x.count};
    for (auto v:add.obs) tag=(tag<<6)|v;
    auto [it,first]=index.emplace(tag,result.size());
    if (first) result.push_back(add);
    else result[it->second].count+=x.count;
  }
  require(n==q.rhs,"wrong right cardinality");
  return result;
}

template<bool replay>
Response prepare(const Item& q,const LeftSet& bank,const OptionR& opt) {
  Response out;
  const auto& r=opt.obs;
  int shared=q.cost<replay>(1,q.lhs[1],r[0])+q.cost<replay>(3,q.lhs[3],r[1]);
  int other=q.cost<replay>(14,q.lhs[14],r[2])+q.cost<replay>(15,q.lhs[15],r[3]);
  for (auto h:{&out.coarse,&out.joined,&out.extended}) h->add(shared+other,bank.missing);
  auto pair=[&](const L& x) {
    return q.cost<replay>(0,x.obs(0),q.other[0])+q.cost<replay>(2,x.obs(2),q.other[2]);
  };
  auto direct=[&](const L& x) {
    if (x.obs(1)) return q.cost<replay>(1,x.obs(1),r[0])+q.cost<replay>(3,x.obs(3),r[1]);
    // With both shared coordinates recorded through their caps, a
    // base overflow has to be either 807 or 2205. Account for it once.
    if (x.obs(0)/4>4 || x.obs(2)/4>5) return shared;
    int a=q.cost<replay>(1,q.lhs[1],r[0]),b=q.cost<replay>(3,q.lhs[3],r[1]);
    return std::min(std::max(a,5+r[0]/4-q.fee[1])+b,
                    a+std::max(b,5+r[1]/4-q.fee[3]));
  };
  for (auto& x:bank.base) {
    int u=pair(x);
    int s=x.obs(1)?q.cost<replay>(1,x.obs(1),q.other[1])
                   +q.cost<replay>(3,x.obs(3),q.other[3]):0;
    out.coarse.add(u+std::max(shared,s)+other,x.count);
    out.joined.add(u+direct(x)+other,x.count);
  }
  for (auto& x:bank.extended) {
    int s=bank.aligned?direct(x):shared;
    int t=q.cost<replay>(14,x.obs(4),r[2])+q.cost<replay>(15,x.obs(5),r[3]);
    out.extended.add(pair(x)+s+t,x.count);
  }
  return out;
}

template<bool replay>
Histogram demands(const Item& q,const std::vector<L>& data) {
  Histogram h;
  Big volume;
  for (auto& x:data) {
    int s=0;
    for (int j=0;j<6;++j) s+=q.cost<replay>(16+j,x.obs(j),q.other[16+j]);
    volume+=x.count;
    h.add(s,x.count);
  }
  require(volume==q.volume,"different new volume");
  return h;
}

using Series=std::array<Big,3>;
struct Cache {
  std::unordered_map<std::string,Histogram> demand;
  std::unordered_map<std::string,Replies> replies;
  std::unordered_map<std::string,Response> caps;
  std::unordered_map<std::string,Series> values;
};

void pack(std::string& k,int v) {
  require(v>=0 && v<65536,"identifier range");
  k.push_back(char(v&255));
  k.push_back(char(v>>8));
}

template<bool replay>
Series evaluate(const Item& q,const LeftSet& bank,const std::vector<L>& fresh,
                const std::vector<R>& other,Cache& cache) {
  require(bank.volume==q.volume,"left volume mismatch");
  std::string a,b,c;
  pack(a,q.new_id);
  for (int i=16;i<22;++i) {
    a.push_back(q.fee[i]);
    a.push_back(q.other[i]);
  }
  pack(b,q.ri);
  for (int i=4;i<14;++i) {
    b.push_back(q.fee[i]);
    b.push_back(q.lhs[i]);
  }
  if (q.wider) for (int i=0;i<4;++i) {
    b.push_back(q.plus[i]);
    b.push_back(q.soft[i]);
  }
  pack(c,q.li);
  for (int i:{0,1,2,3,14,15}) {
    c.push_back(q.fee[i]);
    c.push_back(q.other[i]);
    c.push_back(q.lhs[i]);
  }
  std::string key=a+b+c+char(q.room);
  auto [it,fresh_request]=cache.values.try_emplace(key);
  if (!fresh_request) return it->second;
  auto [da,fresh_demand]=cache.demand.try_emplace(a);
  if (fresh_demand) da->second=demands<replay>(q,fresh);
  auto [rb,fresh_reply]=cache.replies.try_emplace(b);
  if (fresh_reply) rb->second=reduce<replay>(q,other);
  const auto& h=da->second;
  auto& best=it->second;
  for (const auto& r:rb->second) {
    int remain=q.room-r.charge;
    if (remain<0) continue;
    for (int v:r.obs) c.push_back(v);
    if (cache.caps.size()>=90000) cache.caps.clear();
    auto [pc,new_cap]=cache.caps.try_emplace(c);
    c.resize(c.size()-4);
    if (new_cap) pc->second=prepare<replay>(q,bank,r);
    const auto& w=pc->second;
    Big u=fit<replay>(h,w.coarse,remain);
    Big v=fit<replay>(h,w.joined,remain);
    Big t=fit<replay>(h,w.extended,remain);
    require(v<=u && (!bank.aligned || t<=v),"nonmonotone response");
    best[0]+=u*r.count;
    best[1]+=v*r.count;
    best[2]+=std::min(t,v)*r.count;
  }
  return best;
}
}

#ifndef A34_PRICE_LIBRARY
int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  require(argc==6 || argc==7,"price A28 A31 A32 BUILD REPLAY [WIDER]");
  const auto lefts=old_sets(argv[1],argv[2],argv[3],argv[4]);
  const auto rights=raw_bank<R>(argc==7?std::string(argv[6]):std::string(argv[2])+"/d6-right.txt");
  const auto added=raw_bank<L>(std::string(argv[4])+"/tail");
  bool replay=std::string(argv[5])=="1";
  std::cerr<<"profiles "<<lefts.size()<<' '<<rights.size()<<' '<<added.size()<<'\n';
  Cache cache;
  Item q;
  int rows=0;
  if (argc==7) {
    std::cout<<"box\tclass\trank\tleft\tright\textra\trhs\twider\tprevious\tjoint\n";
    q.wider=true;
    int idx,k;
    Big last;
    while (std::cin>>idx>>k>>last) {
      for (int& x:q.plus) std::cin>>x;
      for (int& x:q.soft) std::cin>>x;
      require(q.next(std::cin) && last<=q.prior,"invalid extended context");
      int original=q.ri;
      q.ri=idx;
      auto& lefts_=lefts.at(q.li);
      auto& rhs=rights.at(idx);
      auto val=replay?evaluate<true>(q,lefts_,added.at(q.new_id),rhs,cache):
                      evaluate<false>(q,lefts_,added.at(q.new_id),rhs,cache);
      std::cout<<q.box<<'\t'<<q.cls<<'\t'<<q.rank<<'\t'<<q.x<<'\t'<<q.y<<'\t'
               <<q.e<<'\t'<<original<<'\t'<<k<<'\t'<<last<<'\t'<<std::min(val[2],last)<<'\n';
      ++rows;
    }
    require(rows>0 && std::cin.eof(),"invalid wider context");
    std::cerr<<rows<<' '<<cache.values.size()<<'\n';
    return 0;
  }
  std::cout<<"box\tclass\trank\tleft\tright\textra\told_key\trhs\tfull_key\tmeasured_key"
             "\tsegment\taligned\troom\tprevious\ttransfer\tshared\tassociation\n";
  while (q.next(std::cin)) {
    const auto& bank=lefts.at(q.li);
    auto prices=replay?evaluate<true>(q,bank,added.at(q.new_id),rights.at(q.ri),cache):
                       evaluate<false>(q,bank,added.at(q.new_id),rights.at(q.ri),cache);
    if (!q.segment) require(std::min(q.old,prices[0])==q.prior,"A33 transfer failed");
    std::cout<<q.box<<'\t'<<q.cls<<'\t'<<q.rank<<'\t'<<q.x<<'\t'<<q.y<<'\t'
             <<q.e<<'\t'<<q.li<<'\t'<<q.ri<<'\t'<<q.new_id<<'\t'<<q.measured
             <<'\t'<<q.segment<<'\t'<<bank.aligned<<'\t'<<q.room<<'\t'<<q.prior;
    for (auto& v:prices) std::cout<<'\t'<<std::min(v,q.prior);
    std::cout<<'\n';
    if (++rows%10000==0) std::cerr<<rows<<' '<<cache.values.size()<<' '<<cache.caps.size()<<'\n';
  }
  require(std::cin.eof(),"trailing rows");
  return 0;
}
#endif
