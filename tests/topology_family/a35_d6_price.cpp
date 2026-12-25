// Simultaneous d6 payments on a fixed named right response. Use a
// measured left star when its allowance covers every affordable cell.
#define A34_PRICE_LIBRARY
#include "a34_d6_price.cpp"

namespace {
constexpr int N=128,side=13;
constexpr std::array<int,side> axis{0,1,2,3,14,15,16,17,18,19,20,21,26};
using Terms=std::array<int,N>;
using Status=std::array<int,side>;
constexpr Mask bit(int i) {return Mask(1)<<i;}
Mask first(int n) {return n==128?~Mask(0):bit(n)-1;}
bool charge_left(int j) {return j<4 || (j>=14 && j<22) || j==26;}

struct Request {
  int box,cls,rank,extra,old,rhs,fresh,measured,segment,aligned,room,extended,focus,star,all,n;
  U x,y,right_volume;
  Big prior,previous,volume;
  Terms fee{},a{},b{};
  Graph E,F;
  std::vector<Plan> plans{{0,0}};

  bool read() {
    if (!(std::cin>>box)) return false;
    std::cin>>cls>>rank>>x>>y>>extra>>old>>rhs>>fresh>>measured>>segment>>aligned>>room
            >>prior>>extended>>previous>>focus>>star>>all>>volume>>right_volume>>n;
    require(box==126 && previous<=prior && n>=27 && n<=N && room>=0 && room<=MAX_B,
            "wrong d6 row");
    for (auto v:{&fee,&a,&b}) for (int j=0;j<n;++j) std::cin>>(*v)[j];
    E=Graph{}; F=Graph{};
    for (auto g:{&E,&F}) {
      int m;
      std::cin>>m;
      for (int j=0;j<m;++j) {
        int u,v;std::cin>>u>>v;g->add(u,v);
      }
    }
    plans.resize(1);
    int m;
    std::cin>>m;
    for (int j=0;j<m;++j) {
      U hi,lo;
      int gain;
      std::cin>>gain>>hi>>lo;
      require(gain>0,"invalid Hamming plan");
      plans.push_back({gain,(Mask(hi)<<64)|lo});
    }
    require(bool(std::cin),"incomplete d6 row");
    return true;
  }
  template<bool replay>
  int cost(int j,int l,int r)const {
    return std::max(0,whole<replay>(l,r)-fee[j]);
  }
};

struct Joint {
  int room;
  U root,budget;
  std::vector<L> data;
};

struct Complete {
  std::vector<int> sites;
  std::vector<std::pair<std::string,U>> cells;
};

std::vector<Complete> load_right(const std::string& path) {
  std::ifstream file(path);
  int k;
  std::vector<Complete> bank;
  while (file>>k) {
    auto& q=bank.emplace_back();
    q.sites.resize(k);
    for (int& v:q.sites) file>>v;
    int n;
    file>>n;
    for (int i=0;i<n;++i) {
      auto& c=q.cells.emplace_back();
      for (int j=0;j<k;++j) {
        int v; file>>v;
        require(v>0 && v<64,"invalid incoming color");
        c.first.push_back(char(v));
      }
      file>>c.second;
      require(c.second && file.good(),"incomplete right cell");
    }
  }
  require(file.eof() && !bank.empty(),"missing right bank");
  return bank;
}

std::vector<Joint> load_joint(const std::string& path) {
  std::ifstream file(path);
  int k;
  U m,s;
  std::vector<Joint> bank;
  while (file>>k>>m>>s) bank.push_back({k,m,s,profile<L>(file)});
  require(file.eof() && !bank.empty(),"missing joint bank");
  return bank;
}

// Discharge a graph only outside the reserved sites. A measured
// minimum on this side cannot supply a missing detached payment.
template<bool replay>
int residual(const Graph& g,Mask observed,Mask support,Mask minima) {
  if (!g.sites) return 0;
  Mask removed=support|(observed&~minima);
  if constexpr (!replay) return g.cover(removed,minima);
  Mask forced=0;
  for (Mask edge:g.edges) if (!(edge&removed) && (edge&minima)) {
    if (!(edge&~minima)) return 1000;
    forced|=edge&~minima;
  }
  return size(forced)+g.cover(removed|forced);
}

struct Fixed {
  Status opp{};
  Mask minimum=0;
  U ways;
  std::vector<int> paid;
};
template<bool replay>
std::vector<Fixed> reduced(const Request& q,const std::vector<R>& raw,const Complete* wide) {
  std::map<std::vector<U>,std::size_t> index;
  std::vector<Fixed> histogram;
  U volume=0;
  auto emit=[&](Terms& current,U ways,Mask measured) {
    volume+=ways;
    int amount=0;
    Mask minimum=0;
    std::vector<int> billed(q.plans.size(),0);
    for (int i=0;i<q.n;++i) {
      if ((q.F.sites&measured&bit(i)) && current[i]/4==q.b[i]/4) minimum|=bit(i);
      if (charge_left(i)) continue;
      int paid=q.cost<replay>(i,q.a[i],current[i]);
      amount+=paid;
      if (amount>q.room) return;
      if (!paid) continue;
      for (std::size_t j=0;j<billed.size();++j)
        if (!(q.plans[j].support&bit(i))) billed[j]+=paid;
    }
    Fixed r;
    r.minimum=minimum;
    r.ways=ways;
    std::vector<U> key{U(minimum>>64),U(minimum)};
    for (int z=0;z<side;++z) key.push_back(r.opp[z]=current[axis[z]]);
    key.insert(key.end(),billed.begin(),billed.end());
    auto [it,first_seen]=index.emplace(key,histogram.size());
    if (first_seen) {
      r.paid=std::move(billed);
      histogram.push_back(std::move(r));
    } else histogram[it->second].ways+=ways;
  };
  if (wide) {
    for (const auto& [colors,count]:wide->cells) {
      Terms current=q.b;
      for (std::size_t i=0;i<colors.size();++i) current[wide->sites[i]]=colors[i];
      emit(current,count,first(q.n));
    }
  } else {
    Mask measured=0;
    for (int i=0;i<16;++i) if (right[i]>=0) measured|=bit(i);
    if (q.extended>=0) measured|=first(26)^first(22);
    for (const auto& c:raw) {
      Terms current=q.b;
      for (int i=0;i<16;++i) if (right[i]>=0) current[i]=c.obs(right[i]);
      if (q.extended>=0) for (int i=22;i<26;++i) current[i]=c.obs(i-11);
      emit(current,c.count,measured);
    }
  }
  require(volume==q.right_volume,"different right volume");
  return histogram;
}

struct Pair {Histogram plain,forced;};
template<bool replay>
Pair charges(const Request& q,const Fixed& r,const LeftSet& old,const std::vector<L>& fresh,
             Mask panel,Mask support,int group) {
  Pair answer;
  bool tail=group==0,extended=group==2;
  auto add=[&](const L& c,bool hidden) {
    int due=0;
    Mask minimum=0;
    for (int k=tail?6:0;k<(tail?12:6);++k) {
      int i=axis[k];
      if (support&bit(i)) continue;
      int obs=(!extended && !tail && k>=4)?0:c.obs(tail?k-6:k);
      if (obs && obs/4==q.a[i]/4) minimum|=bit(i);
      due+=q.cost<replay>(i,obs?obs:q.a[i],r.opp[k]);
    }
    if (!tail && !hidden && !c.obs(1) && (!extended || old.aligned)
        && c.obs(0)/4<=4 && c.obs(2)/4<=5) {
      int extra=1000;
      for (int j:{1,3}) {
        int soft=q.cost<replay>(j,q.a[j],r.opp[j]);
        int more=(support&bit(j))?0:std::max(0,5+r.opp[j]/4-q.fee[j]-soft);
        extra=std::min(extra,more);
      }
      due+=extra;
    }
    answer.plain.add(due,c.count);
    int above=residual<replay>(q.E,panel,support,minimum);
    answer.forced.add(due+above,c.count);
  };
  for (const auto& c:(tail?fresh:extended?old.extended:old.base)) add(c,false);
  if (!tail && old.missing>0) add({0,0,old.missing},true);
  return answer;
}

using DirectCache=std::unordered_map<std::string,Histogram>;
template<bool replay>
Big joint_bound(const Request& q,const Fixed& r,const Joint& star,DirectCache& cache,
                const Big& prior,bool& applied) {
  int free=q.room-r.paid[0];
  // A coordinate can consume at most its allowance deficit and one
  // extra unit if a cheaper opposite root was absent in the star query.
  int required=free;
  std::string key;
  pack(key,q.star);
  for (int k=0;k<side;++k) {
    int grant=q.fee[axis[k]]-r.opp[k]/4;
    int add=bool((r.opp[k]&3)&~(star.root>>(2*k)));
    required+=std::max(0,grant+add-int((star.budget>>(4*k))&15));
    if (required>star.room) return prior;
    require(grant>=-24 && grant<40,"grant cache range");
    key.push_back(char(4*(grant+24)+(r.opp[k]&3)));
  }
  applied=true;
  auto [it,new_request]=cache.try_emplace(key);
  auto& hist=it->second;
  if (new_request) {
    for (const auto& c:star.data) {
      int due=0;
      for (int k=0;k<side;++k) due+=q.cost<replay>(axis[k],c.obs(k),r.opp[k]);
      hist.add(due,c.count);
    }
  }
  Big cost=0;
  for (int i=0;i<=free;++i) cost+=hist.n[i];
  return std::min(cost,prior);
}

using Bills=std::array<Big,5>;
struct Result {
  Bills prices{};
  U cells=0,uncovered=0;
};

template<bool replay>
Result price(const Request& q,const LeftSet& old,const std::vector<L>& fresh,
             const std::vector<R>& raw,const Complete* wide,const std::vector<Joint>& stars,
             DirectCache& cache) {
  auto rights=reduced<replay>(q,raw,wide);
  Mask panel=first(wide?q.n:q.extended<0?22:26);
  Result result;
  result.cells=rights.size();
  // The graph and all plans are fixed by this row. Only the six
  // opposite readings for a given group can change its histograms.
  std::map<std::pair<int,Status>,std::vector<Pair>> profiles;
  for (const auto& r:rights) {
    int extra=q.cost<replay>(26,q.a[26],r.opp[12]);
    if (r.paid[0]+extra>q.room) continue;
    Bills best;
    best.fill(q.volume);
    auto at=[&](int g,std::size_t j)->const Pair& {
      Status obs=r.opp;
      if (g==0) std::fill_n(obs.begin(),6,0);
      else std::fill(obs.begin()+6,obs.end(),0);
      auto& answers=profiles[{g,obs}];
      if (answers.size()<=j) {
        require(answers.size()==j,"plan order");
        answers.push_back(charges<replay>(q,r,old,fresh,panel,q.plans[j].support,g));
      }
      return answers[j];
    };
    for (std::size_t j=0;j<q.plans.size();++j) {
      auto [gain,support]=q.plans[j];
      int allowance=q.room-r.paid[j]-gain-((support&bit(26))?0:extra);
      auto& demand=at(0,j);
      int coverL=residual<replay>(q.E,panel,support,0);
      int coverR=residual<replay>(q.F,panel,support,0);
      int dirR=residual<replay>(q.F,panel,support,r.minimum);
      for (int g=old.aligned?2:1;g<=2;++g) {
        auto& spent=at(g,j);
        if (!j) {
          Big plain=fit<replay>(demand.plain,spent.plain,allowance);
          Big cover=fit<replay>(demand.plain,spent.plain,allowance-coverL-coverR);
          best[0]=std::min(best[0],plain);
          best[1]=std::min(best[1],cover);
        }
        // Both tests use the same right minimum endpoints. The left
        // cover may be attached to either list, once in each test.
        Big bound=fit<replay>(demand.forced,spent.plain,allowance-dirR);
        Big other=fit<replay>(demand.plain,spent.forced,allowance-dirR);
        bound=std::min(bound,other);
        if (!j) best[2]=std::min(best[2],bound);
        best[3]=std::min(best[3],bound);
      }
    }
    require(best[3]<=best[2] && best[2]<=best[1] && best[1]<=best[0],"bad residual price");
    bool applied=false;
    best[4]=q.star<0?best[3]:joint_bound<replay>(q,r,stars.at(q.star),cache,best[3],applied);
    if (!applied && best[3]) ++result.uncovered;
    for (int j=0;j<5;++j) result.prices[j]+=best[j]*r.ways;
  }
  return result;
}

template<bool replay>
void execute(const Request& q,const LeftSet& old,const std::vector<L>& fresh,
             const std::vector<R>& raw,const Complete* wide,const std::vector<Joint>& stars,
             DirectCache& cache) {
  require(q.volume==old.volume && q.aligned==old.aligned,"old left identity");
  auto first=price<replay>(q,old,fresh,raw,nullptr,stars,cache);
  require(std::min(first.prices[0],q.prior)==q.previous,"A34 projection mismatch");
  auto last=wide?price<replay>(q,old,fresh,raw,wide,stars,cache):first;
  Big incumbent=q.previous;
  std::cout<<q.box<<'\t'<<q.cls<<'\t'<<q.rank<<'\t'<<q.x<<'\t'<<q.y<<'\t'<<q.extra<<'\t'
           <<q.measured<<'\t'<<q.rhs<<'\t'<<q.segment<<'\t'<<q.room<<'\t'<<q.focus<<'\t'
           <<q.star<<'\t'<<q.all<<'\t'<<q.E.edges.size()<<'\t'<<q.F.edges.size()<<'\t'
           <<q.plans.size()-1<<'\t'<<first.cells<<'\t'<<first.uncovered<<'\t'
           <<last.cells<<'\t'<<last.uncovered<<'\t'<<q.previous;
  for (int i=1;i<=4;++i) {
    incumbent=std::min(incumbent,first.prices[i]);
    std::cout<<'\t'<<incumbent;
  }
  std::cout<<'\t'<<std::min(q.previous,std::min(last.prices[3],first.prices[3]))<<'\t'
           <<std::min(incumbent,last.prices[4])<<'\n';
}
}
int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  if (argc==2 && std::string(argv[1])=="--literal") {
    U m,s,b;
    int n;
    while (std::cin>>m>>s>>b>>n) {
      Graph g;
      for (int i=0;i<n;++i) {
        int u,v;std::cin>>u>>v;g.add(u,v);
      }
      require(bool(std::cin),"truncated graph fixture");
      std::cout<<std::min(1000,residual<false>(g,m,s,b))<<' '
               <<std::min(1000,residual<true>(g,m,s,b))<<'\n';
    }
    require(std::cin.eof(),"invalid residual test");
    return 0;
  }
  require(argc==8,"price A28 A31 A32 A34 BUILD OUT REPLAY");
  const auto lefts=old_sets(argv[1],argv[2],argv[3],argv[5]);
  const auto rights=raw_bank<R>(std::string(argv[2])+"/d6-right.txt");
  const auto extended=raw_bank<R>(std::string(argv[4])+"/d6-wider.txt");
  const auto fresh=raw_bank<L>(std::string(argv[5])+"/tail");
  const auto wide=load_right(std::string(argv[6])+"/d6-right.txt");
  const auto stars=load_joint(std::string(argv[5])+"/joint");
  std::cout<<"box\tclass\trank\tleft\tright\textra\tmeasured_key\trhs\tsegment\troom\tfocus"
             "\tstar\tall\tleft_edges\tright_edges\tplans\tcells\tmiss\twide_cells\twide_miss"
             "\tprevious\tcover\tdirection\thamming\tjoint\tright_only\tcombined\n";
  bool replay=std::string(argv[7])=="1";
  DirectCache cache;
  Request q;
  int i=0;
  while (q.read()) {
    auto& R=q.extended<0?rights.at(q.rhs):extended.at(q.extended);
    auto W=q.all<0?nullptr:&wide.at(q.all);
    if (replay) execute<true>(q,lefts.at(q.old),fresh.at(q.fresh),R,W,stars,cache);
    else execute<false>(q,lefts.at(q.old),fresh.at(q.fresh),R,W,stars,cache);
    if (++i%1000==0) std::cerr<<i<<' '<<cache.size()<<'\n';
  }
  require(std::cin.eof() && i>0,"truncated prices");
}
