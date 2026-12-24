// Restrict the transportation problem by a shared physical reading.
// Each named left refinement appears on each side of the matching.
#define A34_PRICE_LIBRARY
#include "a34_d6_price.cpp"

namespace {
using Groups=std::map<int,Histogram>;
struct Slots { Groups labeled; Histogram wild; };

template<bool replay>
Big matching(const Groups& fresh,const Slots& old,int room) {
  require(room<=MAX_B,"matcher range");
  if (room<0) return 0;
  if constexpr (!replay) {
    // At global threshold t pay all wildcard slots with capacity >=t.
    // In each anchor group choose its own threshold u>=t. The minimum
    // cost of those dedicated cuts is a suffix minimum in u.
    std::array<Big,MAX_B+2> bound{};
    for (const auto& [g,demand]:fresh) {
      auto pos=old.labeled.find(g);
      Big cost=0;
      for (int i=0;i<=room;++i) cost+=demand.n[i];
      Big best=cost;
      bound[room+1]+=best;
      for (int t=room;t>=0;--t) {
        cost-=demand.n[t];
        if (pos!=old.labeled.end()) cost+=pos->second.n[room-t];
        best=std::min(best,cost);
        bound[t]+=best;
      }
    }
    Big wild=0,answer=bound[room+1];
    for (int t=room;t>=0;--t) {
      wild+=old.wild.n[room-t];
      Big value=wild+bound[t];
      answer=std::min(answer,value);
    }
    return answer;
  } else {
    // Fill each dedicated slot with the largest charge that fits,
    // starting at the smallest slot. Only then pool the spare demands.
    Big total=0;
    Histogram rest;
    for (const auto& [g,demand]:fresh) {
      auto pos=old.labeled.find(g);
      auto stock=demand.n;
      if (pos!=old.labeled.end()) {
        for (int space=0;space<=room;++space) {
          Big count=pos->second.n[room-space];
          for (int s=space;s>=0 && count;--s) {
            Big take=std::min(count,stock[s]);
            count-=take; stock[s]-=take; total+=take;
          }
        }
      }
      for (int i=0;i<=room;++i) rest.n[i]+=stock[i];
    }
    return total+fit<true>(rest,old.wild,room);
  }
}

struct Anchor {
  int axis,cap;
  std::vector<L> joint;
  int group(int z) const {return !z?-1:(z/4>cap?0:z);}
  void complete(const std::vector<L>& fresh) {
    std::map<U,Big> margin;
    for (const auto& x:fresh) margin[x.project(6)]+=x.count;
    for (const auto& x:joint) {
      require(group(x.obs(6))>0,"invalid anchor");
      margin[x.project(6)]-=x.count;
    }
    for (const auto& [k,n]:margin) {
      require(n>=0,"overfull anchor projection");
      // A zero in the seventh position denotes the known high bucket.
      if (n) joint.push_back({k&4095,k>>12,n});
    }
  }
};

template<bool replay>
Groups demands_by_anchor(const Item& q,const Anchor& a) {
  Groups groups;
  Big count;
  for (const auto& x:a.joint) {
    int cost=0;
    for (int j=0;j<6;++j) cost+=q.cost<replay>(16+j,x.obs(j),q.other[16+j]);
    groups[x.obs(6)].add(cost,x.count);
    count+=x.count;
  }
  require(count==q.volume,"wrong anchor volume");
  return groups;
}

template<bool replay>
Slots capacities(const Item& q,const LeftSet& bank,const Anchor& a,const OptionR& r,bool extend) {
  Slots result;
  const auto& obs=r.obs;
  int u=q.cost<replay>(1,q.lhs[1],obs[0]),v=q.cost<replay>(3,q.lhs[3],obs[1]);
  int other=q.cost<replay>(14,q.lhs[14],obs[2])+q.cost<replay>(15,q.lhs[15],obs[3]);
  result.wild.add(u+v+other,bank.missing);
  for (auto& x:(extend?bank.extended:bank.base)) {
    int cost=q.cost<replay>(0,x.obs(0),q.other[0])+q.cost<replay>(2,x.obs(2),q.other[2]);
    if (x.obs(1)) cost+=q.cost<replay>(1,x.obs(1),obs[0])+q.cost<replay>(3,x.obs(3),obs[1]);
    else if ((!extend || bank.aligned) && x.obs(0)/4<=4 && x.obs(2)/4<=5)
      cost+=std::min(std::max(u,5+obs[0]/4-q.fee[1])+v,u+std::max(v,5+obs[1]/4-q.fee[3]));
    else cost+=u+v;
    if (extend) cost+=q.cost<replay>(14,x.obs(4),obs[2])+q.cost<replay>(15,x.obs(5),obs[3]);
    else cost+=other;
    int group=a.group(x.obs(left[a.axis]));
    if (group<0) result.wild.add(cost,x.count);
    else result.labeled[group].add(cost,x.count);
  }
  return result;
}

template<bool replay>
Big price_anchor(const Item& q,const LeftSet& bank,const Anchor& a,const std::vector<R>& raw) {
  auto fresh=demands_by_anchor<replay>(q,a);
  auto rights=reduce<replay>(q,raw);
  Big result;
  for (const auto& r:rights) {
    int room=q.room-r.charge;
    if (room<0) continue;
    auto first=capacities<replay>(q,bank,a,r,true);
    auto n=matching<replay>(fresh,first,room);
    if (!bank.aligned) {
      auto second=capacities<replay>(q,bank,a,r,false);
      n=std::min(n,matching<replay>(fresh,second,room));
    }
    result+=n*r.count;
  }
  return result;
}

void controls() {
  int trials=0;
  int room,n;
  while (std::cin>>room>>n) {
    Groups demands;
    Slots slots;
    for (int i=0;i<n;++i) {
      int a,d,b,c;
      require(bool(std::cin>>a>>d>>b>>c),"truncated example");
      demands[a].add(d,1);
      if (b<0) slots.wild.add(c,1);
      else slots.labeled[b].add(c,1);
    }
    auto x=matching<false>(demands,slots,room);
    auto y=matching<true>(demands,slots,room);
    require(x==y,"different literal matching");
    std::cout<<x<<'\n';
    ++trials;
  }
  require(trials && std::cin.eof(),"invalid examples");
}
}

int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  if (argc==2 && std::string(argv[1])=="--literal") {controls();return 0;}
  require(argc==6,"condition A28 A31 A32 BUILD REPLAY");
  const auto lefts=old_sets(argv[1],argv[2],argv[3],argv[4]);
  const auto rights=raw_bank<R>(std::string(argv[2])+"/d6-right.txt");
  const auto added=raw_bank<L>(std::string(argv[4])+"/tail");
  bool replay=std::string(argv[5])=="1";
  std::ifstream file(std::string(argv[4])+"/anchors");
  std::vector<Anchor> anchors;
  int axis,cap,full;
  while (file>>axis>>cap>>full) {
    Anchor a{axis,cap,profile<L>(file)};
    a.complete(added.at(full));
    anchors.push_back(std::move(a));
  }
  require(file.eof() && !anchors.empty(),"incomplete anchor bank");
  std::cout<<"box\tclass\trank\tleft\tright\textra\tmeasured_key\tsite\tprofile\tprevious\tjoint\n";
  Item q;
  Big prior;
  int anchor,site;
  int rows=0;
  while (std::cin>>anchor>>site>>prior) {
    require(q.next(std::cin),"missing anchor row");
    const auto& a=anchors.at(anchor);
    const auto& s=lefts.at(q.li);
    auto& r=rights.at(q.ri);
    Big bound=replay?price_anchor<true>(q,s,a,r):price_anchor<false>(q,s,a,r);
    std::cout<<q.box<<'\t'<<q.cls<<'\t'<<q.rank<<'\t'<<q.x<<'\t'<<q.y<<'\t'
             <<q.e<<'\t'<<q.measured<<'\t'<<site<<'\t'<<anchor<<'\t'<<prior<<'\t'
             <<std::min(prior,bound)<<'\n';
    if (++rows%1000==0) std::cerr<<rows<<'\n';
  }
  require(std::cin.eof() && rows>0,"empty anchor rows");
}
