// Use the same binary observations, compulsory-edge fees and admissible
// overflow alternatives as A31. The only new constraint is which left
// observations can belong to the same named refinement.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main archived_a31_d6_join
#include "a31_d6_join.cpp"
#undef main
#pragma GCC diagnostic pop

namespace {
struct Bucket {
  std::vector<L> old, columns;
};
struct Association {
  bool measured=false, varying=false;
  std::vector<L> known, residual, remaining;
  std::vector<Bucket> buckets;
};

U first_pair(const L& x) {
  return U(x.obs(0))|(U(x.obs(2))<<8);
}
U last_pair(const L& x) {
  return U(x.obs(4))|(U(x.obs(5))<<8);
}
L pair_cell(U pair,const Big& n) {
  U a=pair&255,b=pair>>8;
  return {(a&3)|((b&3)<<2),(a>>2)|((b>>2)<<4),n};
}
L lift(U pair,U column,const Big& n) {
  auto x=pair_cell(pair,n),y=pair_cell(column,n);
  return {(x.mask&3)|((x.mask&12)<<2)|(y.mask<<8),
          (x.score&15)|((x.score&240)<<4)|(y.score<<16),n};
}

std::vector<Association> load(const std::vector<Left>& old,std::string dir,std::string build) {
  std::ifstream measured(build+"/aligned"),bridge(dir+"/d6-bridge.txt");
  std::vector<Association> bank(old.size());
  std::size_t k;
  while (measured>>k) {
    auto& a=bank.at(k);
    require(!a.measured && !old[k].measured,"duplicate alignment");
    a.known=profile<L>(measured);
    a.measured=true;
  }
  require(measured.eof(),"invalid alignment");
  for (std::size_t i=0;i<old.size();++i) {
    auto& a=bank[i];
    auto& b=old[i];
    if (b.measured) {
      a.measured=true;
      a.known=b.aligned;
    }
    if (!a.measured && b.duo.size()==1) {
      auto& c=b.duo.front();
      a.measured=true;
      for (auto& x:b.base) if (x.obs(1))
        a.known.push_back({x.mask|(c.mask<<8),x.score|(c.score<<16),x.count});
    }
    std::map<U,std::size_t> ids;
    std::map<U,Big> pair,columns,remaining,old_four,exact;
    for (auto& x:b.base) {
      U tag=first_pair(x);
      pair[tag]+=x.count;
      if (x.obs(1)) old_four[x.project(4)]+=x.count;
      if (!b.measured && b.duo.size()>1) {
        auto [it,first]=ids.emplace(tag,a.buckets.size());
        if (first) a.buckets.emplace_back();
        a.buckets[it->second].old.push_back(x);
      }
    }
    for (auto& x:b.duo) {
      U tag=U(x.obs(0))|(U(x.obs(1))<<8);
      columns[tag]+=x.count;
      remaining[tag]+=x.count;
      a.varying|=x.obs(0)!=b.duo.front().obs(0);
    }
    for (auto& x:profile<L>(bridge)) {
      // Old 813,735 observations and new 960,1815 observations.
      U tag=U(x.obs(0))|(U(x.obs(1))<<8);
      U col=U(x.obs(2))|(U(x.obs(3))<<8);
      pair[tag]-=x.count;
      columns[col]-=x.count;
      exact[tag|(col<<16)]+=x.count;
      if (!a.buckets.empty()) a.buckets.at(ids.at(tag)).columns.push_back(pair_cell(col,x.count));
    }
    for (auto& [tag,n]:pair) require(n==0,"different A28 pair");
    // A28 omits left 813 or 735 scores above seven. These are already
    // impossible on the selected rows. The A31 duo has no such cap.
    for (auto& [col,n]:columns) require(n>=0,"inconsistent A31 duo");
    for (auto& group:a.buckets) require(group.columns.size()<32,"wide bucket");
    if (!a.measured) continue;
    for (const auto& x:a.known) {
      constexpr int caps[]={4,4,5,4,2,4};
      for (int j=0;j<6;++j) require((x.obs(j)&3) && x.obs(j)/4<=caps[j],"six-site cap");
      old_four[x.project(4)]-=x.count;
      auto col=last_pair(x);
      remaining[col]-=x.count;
      exact[first_pair(x)|(col<<16)]-=x.count;
    }
    for (auto& [tag,n]:old_four) require(n==0,"changed A28 four-site response");
    for (auto& [col,n]:remaining) {
      require(n>=0,"inconsistent six-site columns");
      if (n>0) a.remaining.push_back(pair_cell(col,n));
    }
    for (auto& [tag,n]:exact) {
      require(n>=0,"inconsistent four-site subtraction");
      if (n>0) a.residual.push_back(lift(tag&65535,tag>>16,n));
    }
  }
  require((bridge>>std::ws).eof(),"unused bridge profile");
  return bank;
}

// The full panel already tests every subset. A31's replay below also
// calculates the smaller intermediate panels and uses a separate flow
// algorithm to price the feasible associations.
bool allowed(const Row& row,const Choice& right,const Option& left,const Link& extra) {
  int before=right.paid+left.due[0]+left.due[2]+extra.x+extra.y;
  if (before>row.price.free) return false;
  auto r=right.shared;
  int a=whole<false>(left.a,r[0]),b=whole<false>(left.b,r[1]);
  if (a>row.caps[1] || b>row.caps[3]) return false;
  Costs p=right.charges;
  p[0]=left.due[0];p[2]=left.due[2];p[14]=extra.x;p[15]=extra.y;
  auto attempt=[&](int h,int k) {
    if (h>row.caps[1] || k>row.caps[3]) return false;
    p[1]=row.due(1,h);
    p[3]=row.due(3,k);
    return before+p[1]+p[3]<=row.price.free && row.price.ok<false>(3,p)
           && row.price.direction<false>(p,left.minL|extra.minL,right.minima);
  };
  if (!left.overflow) return attempt(a,b);
  return attempt(5+r[0]/4,b) || attempt(a,5+r[1]/4);
}

using States=std::vector<Option>;
template<bool replay>
Big fit(const Row& row,const Choice& opt,const States& cells,const std::vector<L>& stock) {
  if (cells.empty()) return 0;
  if constexpr (replay) return price<true>(row,opt,cells,stock)[DIRECTED];
  Match match;
  std::vector<Link> positions;
  for (auto& x:stock) positions.push_back(link<false>(row,opt,x.obs(0),x.obs(1)));
  for (const auto& v:cells) {
    unsigned possible=0;
    for (std::size_t i=0;i<positions.size();++i)
      if (allowed(row,opt,v,positions[i])) possible|=1u<<i;
    match.add(possible,v.count);
  }
  return match.max_ways<false>(stock);
}
template<bool replay>
Big fixed(const Row& row,const Choice& opt,const States& cells,bool relax=false) {
  if constexpr (replay) {
    if (!relax) return price<true>(row,opt,cells,{},true)[JOINT];
    auto copy=cells;
    for (auto& v:copy) v.extra[0]|=3;
    return price<true>(row,opt,copy,{},true)[JOINT];
  }
  Big count=0;
  for (auto& v:cells) {
    auto item=link<false>(row,opt,v.extra[0]|(relax?3:0),v.extra[1]);
    if (allowed(row,opt,v,item)) count+=v.count;
  }
  return count;
}

enum Step { OLD, BRIDGE, FIVE, SIX, UNION, DISPLAYED, WIDTH };
using Amounts=std::array<Big,WIDTH>;
template<bool replay>
Amounts quote(Row& row,const Left& bank,const Association& a,const std::vector<R>& right) {
  if constexpr (!replay) row.price.compile();
  States old;
  if (!bank.measured) old=restrict_left<replay>(row,bank.base);
  auto known=restrict_left<replay>(row,a.known);
  auto excess=restrict_left<replay>(row,a.residual);
  auto tail=restrict_left<replay>(row,bank.tail);
  auto choices=options<replay>(right,row);
  std::vector<std::pair<States,const Bucket*>> groups;
  for (auto& g:a.buckets) {
    auto states=restrict_left<replay>(row,g.old);
    if (!states.empty()) groups.emplace_back(std::move(states),&g);
  }
  Amounts amounts{};
  for (const auto& opt:choices) {
    Big prior=0,restricted=0,six=0,actual=0,weak=0,measured=0;
    if (!bank.measured) {
      prior=fit<replay>(row,opt,old,bank.duo);
      if (!prior) continue;
      if (bank.duo.size()==1) restricted=prior;
      else for (auto& [states,g]:groups) restricted+=fit<replay>(row,opt,states,g->columns);
    }
    if (a.measured) {
      measured=fixed<replay>(row,opt,known);
      six=measured+fit<replay>(row,opt,tail,a.remaining);
      actual=measured+fixed<replay>(row,opt,excess);
      if (bank.measured) {
        prior=six;
        restricted=actual;
      }
      if (!bank.measured && a.varying && !(opt.shared[2]&1))
        weak=fixed<replay>(row,opt,known,true)+fixed<replay>(row,opt,excess,true);
      else weak=actual;
    } else {
      actual=weak=restricted;
      six=prior;
      if (bank.duo.size()==1) measured=prior;
    }
    require(actual<=restricted && restricted<=prior && actual<=six && six<=prior &&
            actual<=weak && actual>=measured,"nonmonotone raw comparison");
    weak=std::min(weak,restricted);
    amounts[OLD]+=prior*opt.n;
    amounts[BRIDGE]+=restricted*opt.n;
    amounts[FIVE]+=weak*opt.n;
    amounts[SIX]+=six*opt.n;
    amounts[UNION]+=actual*opt.n;
    amounts[DISPLAYED]+=measured*opt.n;
  }
  return amounts;
}
void output(const Row& row,Amounts v) {
  for (auto& z:v) z=std::min(z,row.wide);
  require(v[OLD]<=row.previous,"A30 cap exceeded");
  std::cout<<row.box<<'\t'<<row.cls<<'\t'<<row.rank<<'\t'<<row.x<<'\t'<<row.y<<'\t'
           <<row.extra<<'\t'<<row.li<<'\t'<<v[DISPLAYED]<<'\t'<<v[OLD];
  bool priority=false;
  for (int i:{8,13,12,20}) {
    priority|=row.li==i;
    std::cout<<'\t'<<(row.li==i?v[UNION]:v[OLD]);
  }
  for (int j:{BRIDGE,SIX,UNION}) std::cout<<'\t'<<(priority?v[j]:v[OLD]);
  std::cout<<'\t'<<v[BRIDGE]<<'\t'<<(priority?v[UNION]:v[BRIDGE])<<'\t'<<v[FIVE]
           <<'\t'<<v[SIX]<<'\t'<<v[UNION]<<'\n';
}
}
int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  require(argc==7,"usage: join A28 A30 A31 DIR BUILD REPLAY");
  const auto lefts=left_bank(argv[1],argv[3],argv[5]);
  const auto rights=right_bank(argv[2],argv[3],argv[5]);
  const auto linked=load(lefts,argv[4],argv[5]);
  bool replay=std::string(argv[6])=="1";
  std::cerr<<"projected "<<lefts.size()<<' '<<rights.size()<<'\n';
  std::cout<<"box\tclass\trank\tleft\tright\textra\tkey\trecorded\tprevious\ts8\ts13\ts12\ts20"
             "\ttarget_bridge\ttarget_six\tpriority\tbridge\tboth\tfive\tsix\tjoint\n";
  std::unordered_map<std::string,Amounts> cache;
  std::string line;
  while (std::getline(std::cin,line)) {
    Row row;
    std::istringstream input(line);
    require(row.read(input) && (input>>std::ws).eof(),"invalid A32 row");
    std::size_t start=0;
    for (int i=0;i<8;++i) start=line.find(' ',start)+1;
    auto [it,first]=cache.try_emplace(line.substr(start));
    if (first) {
      auto& l=lefts.at(row.li);
      auto& a=linked.at(row.li);
      auto& r=rights.at(row.ri);
      it->second=replay?quote<true>(row,l,a,r):quote<false>(row,l,a,r);
    }
    output(row,it->second);
    if (row.rank%10000==0) std::cerr<<"d6 "<<row.cls<<' '<<row.rank<<'\n';
  }
  require(std::cin.eof(),"invalid row stream");
}
