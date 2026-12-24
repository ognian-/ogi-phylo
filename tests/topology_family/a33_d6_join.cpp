// Apply the A31 necessary bills to the expanded A33 word inventory.
// The replay uses the independent subset algorithm and residual paths.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main archived_a31
#include "a31_d6_join.cpp"
#undef main
#pragma GCC diagnostic pop

namespace {
struct Measures {
  std::vector<L> old,stock;
};
struct Response {
  std::vector<Measures> groups;
  std::vector<L> resolved;
  bool aligned=false;
  Big total,absent;
};
struct RBank {std::vector<R> cells; bool compact;};

U first(U i,U j) {return i|(j<<8);}
L partial(U pair,Big n) {
  U a=pair&255,b=pair>>8;
  return {(a&3)|((b&3)<<4),(a>>2)|((b>>2)<<8),n};
}
L column(U pair,Big n) {
  U a=pair&255,b=pair>>8;
  return {(a&3)|((b&3)<<2),(a>>2)|((b>>2)<<4),n};
}

std::vector<RBank> read_right(const std::string& out,const std::string& build) {
  std::ifstream index(build+"/map1"),rich(out+"/d6-right.txt"),few(out+"/d6-compact.txt");
  std::vector<RBank> result;
  bool small;
  U total;
  while (index>>small>>total) {
    auto cells=profile<R>(small?few:rich);
    U n=0;
    for (auto& x:cells) {
      require(x.count<=total-n,"right overflow");
      for(int j=0;j<11;++j) {
        if (small && j>=7) require(!x.obs(j),"spurious reading");
        else require((x.obs(j)&3) && x.obs(j)<32,"right state");
      }
      n+=x.count;
    }
    require(n==total,"incomplete right profile");
    result.push_back({std::move(cells),small});
  }
  require(index.eof() && (few>>std::ws).eof() && (rich>>std::ws).eof(),"right coverage");
  return result;
}

std::vector<std::vector<L>> read_profile(std::string path) {
  std::ifstream f(path);
  std::vector<std::vector<L>> result;
  while ((f>>std::ws).peek()!=EOF) result.push_back(profile<L>(f));
  require(f.eof() && !result.empty(),"missing left profile");
  return result;
}

std::vector<Response> read_left(const std::string& out,const std::string& build) {
  std::ifstream index(build+"/map0"),known(build+"/aligned");
  auto base=read_profile(out+"/d6-base.txt"),four=read_profile(out+"/d6-bridge.txt");
  std::map<int,std::vector<L>> measured;
  int i,j,h;
  while (known>>h) {
    require(!measured.count(h),"duplicate six-coordinate answer");
    measured[h]=profile<L>(known);
  }
  require(known.eof(),"invalid six-coordinate answer");
  std::vector<Response> result;
  Big n;
  int max_columns=0;
  while (index>>i>>j>>n) {
    const auto id=result.size();
    Response& a=result.emplace_back();
    a.total=n;
    a.absent=n;
    a.aligned=measured.count(id);
    std::map<U,std::size_t> positions;
    std::map<U,Big> pair,projection,joint;
    for (auto& x:four.at(j)) {
      U tag=first(x.obs(0),x.obs(1)),col=first(x.obs(2),x.obs(3));
      auto [it,created]=positions.emplace(tag,a.groups.size());
      if (created) a.groups.emplace_back();
      auto& g=a.groups[it->second];
      g.stock.push_back(column(col,x.count));
      max_columns=std::max(max_columns,int(g.stock.size()));
      pair[tag]+=x.count;
      if (a.aligned) joint[tag|(col<<16)]+=x.count;
      a.absent-=x.count;
    }
    require(a.absent>=0,"excess paired volume");
    for (auto& x:base.at(i)) {
      U tag=first(x.obs(0),x.obs(2));
      pair.at(tag)-=x.count;
      a.groups[positions.at(tag)].old.push_back(x);
      if (a.aligned) projection[x.project(4)]+=x.count;
    }
    for (auto& [tag,value]:pair) {
      require(value>=0,"pair underflow");
      if (value) a.groups[positions.at(tag)].old.push_back(partial(tag,value));
    }
    if (!a.aligned) continue;
    a.resolved=std::move(measured[id]);
    measured.erase(id);
    for (auto& item:a.resolved) {
      U tag=first(item.obs(0),item.obs(2)),col=first(item.obs(4),item.obs(5));
      projection[item.project(4)]-=item.count;
      joint[tag|(col<<16)]-=item.count;
    }
    for (auto& [_,v]:projection) require(!v,"six-site projection");
    for (auto& [label,v]:joint) {
      require(v>=0,"six-site surplus");
      if (!v) continue;
      auto x=partial(label&65535,v),y=column(label>>16,v);
      a.resolved.push_back({x.mask|(y.mask<<8),x.score|(y.score<<16),v});
    }
  }
  require(index.eof() && measured.empty() && max_columns<=32,"profile inventory");
  std::cerr<<"left keys "<<result.size()<<" max columns "<<max_columns<<'\n';
  return result;
}

struct Query : Row {
  int large[4];
  int cut(int i) const {return i<12?caps[i]:large[i-12];}
  bool read_full(std::istream& f) {
    if (!read(f)) return false;
    for (int& v:large) if (!(f>>v)) return false;
    return (f>>std::ws).eof();
  }
};

template<bool replay>
std::vector<Choice> choices(const RBank& menu,const Query& row) {
  std::vector<Choice> out;
  std::unordered_map<U,std::size_t> seen;
  for (const R& c:menu.cells) {
    Choice v;
    bool ok=true;
    for (int i=4;i<14;++i) {
      int item=c.obs(right[i]),cost=whole<replay>(row.softL[i],item?item:row.softR[i]);
      if (cost>row.cut(i)) {ok=false;break;}
      v.paid+=v.charges[i]=row.due(i,cost);
      if (v.paid>row.price.free) {ok=false;break;}
      if (item && item/4==row.softR[i]/4) v.minima|=1<<i;
    }
    if (!ok) continue;
    int pos=0;
    for (int i:{1,3,14,15}) {
      int item=c.obs(right[i]);
      if (item && item/4==row.softR[i]/4) v.minima|=1<<i;
      v.shared[pos++]=item?item:row.softR[i];
    }
    if (row.price.free>7) {
      v.n=c.count;
      out.push_back(v);
      continue;
    }
    U key=(v.minima&row.price.F.sites)>>4&1023;
    for (int i=4;i<14;++i) key=(key<<3)|v.charges[i];
    for (int item:v.shared) {
      require(item>0 && item<32,"bad shared reading");
      key=(key<<5)|item;
    }
    auto [it,added]=seen.emplace(key,out.size());
    if (added) {
      v.n=c.count;
      out.push_back(v);
    } else out[it->second].n+=c.count;
  }
  return out;
}

template<bool replay>
Link extra(const Query& row,const Choice& right,int a,int b,bool measured=true) {
  auto x=whole<replay>(a,right.shared[2]),y=whole<replay>(b,right.shared[3]);
  auto v=link<replay>(row,right,a,b);
  if (!measured) v.minL=0;
  if (x>row.cut(14) || y>row.cut(15)) v.x=1000;
  return v;
}

template<bool replay>
bool admit(const Query& row,const Choice& choice,const Option& cell,const Link& obs) {
  int prior=choice.paid+cell.due[0]+cell.due[2]+obs.x+obs.y;
  if (prior>row.price.free) return false;
  auto r=choice.shared;
  int a=whole<replay>(cell.a,r[0]),b=whole<replay>(cell.b,r[1]);
  if (a>row.caps[1] || b>row.caps[3]) return false;
  Costs due=choice.charges;
  due[0]=cell.due[0];
  due[2]=cell.due[2];
  due[14]=obs.x;
  due[15]=obs.y;
  auto fits=[&](int h,int k) {
    if (h>row.caps[1] || k>row.caps[3]) return false;
    due[1]=row.due(1,h);
    due[3]=row.due(3,k);
    return prior+due[1]+due[3]<=row.price.free && row.price.ok<replay>(3,due)
           && row.price.direction<replay>(due,cell.minL|obs.minL,choice.minima);
  };
  if (!cell.overflow) return fits(a,b);
  // A hidden overflow must still meet the soft bound, including any
  // forced root mismatch when the detached optimum already costs five.
  return fits(std::max(a,5+r[0]/4),b) || fits(a,std::max(b,5+r[1]/4));
}

enum Field {ONLY_RIGHT, PAIR_PANEL, BASE_PANEL, SMALLER, FLOW, ALIGNED, N_FIELDS};
using Volumes=std::array<Big,N_FIELDS>;
struct Group {
  std::vector<Option> old;
  const std::vector<L>* stock;
  Option pair;
};

template<bool replay>
Volumes quote(Query& row,const Response& bank,const RBank& rhs) {
  Volumes amounts{};
  if constexpr (!replay) row.price.compile();
  Option soft{};
  soft.a=row.softL[1];
  soft.b=row.softL[3];
  for (auto i:{0,2}) {
    int t=whole<replay>(row.softL[i],row.softR[i]);
    if (t>row.caps[i]) return amounts;
    soft.due[i]=row.due(i,t);
  }
  std::vector<Group> groups;
  auto exact=restrict_left<replay>(row,bank.resolved);
  Big missing=(row.caps[0]>7 || row.caps[2]>7)?bank.absent:Big(0);
  for (auto& g:bank.groups) {
    auto old=restrict_left<replay>(row,g.old);
    if (old.empty()) continue;
    auto v=soft;
    v.due[0]=old.front().due[0];
    v.due[2]=old.front().due[2];
    v.minL=old.front().minL&5;
    groups.push_back({std::move(old),&g.stock,std::move(v)});
  }
  auto menu=choices<replay>(rhs,row);
  for (const Choice& r:menu) {
    Link guess=extra<replay>(row,r,row.softL[14],row.softL[15],false);
    if (!admit<replay>(row,r,soft,guess)) continue;
    amounts[ONLY_RIGHT]+=bank.total*r.n;
    Big on_pair=missing,on_base=missing,both_pass=missing,flow=missing;
    std::vector<Link> positions;
    std::vector<const Option*> requests;
    for (auto& g:groups) {
      if (!admit<replay>(row,r,g.pair,guess)) continue;
      Big a=0,b=0;
      requests.clear();
      for (auto& old:g.old) if (admit<replay>(row,r,old,guess)) {
        requests.push_back(&old);
        a+=old.count;
      }
      const auto& stock=*g.stock;
      positions.clear();
      unsigned available=0;
      for (auto& c:stock) {
        auto z=extra<replay>(row,r,c.obs(0),c.obs(1));
        if (admit<replay>(row,r,g.pair,z)) {
          b+=c.count;
          available|=1u<<positions.size();
        }
        positions.push_back(z);
      }
      on_base+=a;
      on_pair+=b;
      both_pass+=std::min(a,b);
      if (!available || requests.empty()) continue;
      Match matching;
      for (const auto* c:requests) {
        unsigned allowed=0;
        for (auto m=available;m;m&=m-1) {
          auto j=__builtin_ctz(m);
          if (admit<replay>(row,r,*c,positions[j])) allowed|=1u<<j;
        }
        matching.add(allowed,c->count);
      }
      flow+=matching.max_ways<replay>(stock);
    }
    Big actual=flow;
    if (bank.aligned) {
      actual=missing;
      for (const auto& cell:exact)
        if (admit<replay>(row,r,cell,extra<replay>(row,r,cell.extra[0],cell.extra[1])))
          actual+=cell.count;
    }
    require(actual<=flow && flow<=both_pass && both_pass<=std::min(on_base,on_pair)
            && std::max(on_base,on_pair)<=bank.total,"incompatible counts");
    amounts[BASE_PANEL]+=on_base*r.n;
    amounts[PAIR_PANEL]+=on_pair*r.n;
    amounts[SMALLER]+=both_pass*r.n;
    amounts[FLOW]+=flow*r.n;
    amounts[ALIGNED]+=actual*r.n;
  }
  return amounts;
}

struct Cached {Volumes raw;std::size_t id;};
}
int main(int argc,char** argv) {
  std::ios::sync_with_stdio(false);
  std::cin.tie(nullptr);
  require(argc==4,"usage: join DIR BUILD REPLAY");
  const auto rights=read_right(argv[1],argv[2]);
  const auto lefts=read_left(argv[1],argv[2]);
  const bool replay=std::string(argv[3])=="1";
  std::unordered_map<std::string,Cached> cache;
  std::cout<<"box\tclass\trank\tleft\tright\textra\tleft_key\tright_key\tcompact\taligned"
             "\tcontext\treused\tprevious\tright_only\tbridge\tbase\tmargins\tflow\tjoint\n";
  std::string line;
  int box=-1;
  std::size_t count=0,next=0,repeated=0;
  while (std::getline(std::cin,line)) {
    Query row;
    std::istringstream input(line);
    require(row.read_full(input),"incomplete A33 entry");
    if (row.box!=box) {cache.clear();box=row.box;}
    std::size_t pos=0;
    for (int i=0;i<8;++i) pos=line.find(' ',pos)+1;
    const auto& a=lefts.at(row.li);
    const auto& b=rights.at(row.ri);
    auto [it,first]=cache.try_emplace(line.substr(pos));
    if (first) {
      it->second.raw=replay?quote<true>(row,a,b):quote<false>(row,a,b);
      it->second.id=++next;
    } else {
      ++repeated;
      if (replay && repeated%113==1)
        require(it->second.raw==quote<true>(row,a,b),"different shared price");
    }
    std::cout<<row.box<<'\t'<<row.cls<<'\t'<<row.rank<<'\t'<<row.x<<'\t'<<row.y<<'\t'
             <<row.extra<<'\t'<<row.li<<'\t'<<row.ri<<'\t'<<b.compact<<'\t'<<a.aligned
             <<'\t'<<it->second.id<<'\t'<<!first<<'\t'<<row.previous;
    for (auto& n:it->second.raw) std::cout<<'\t'<<std::min(n,row.previous);
    std::cout<<'\n';
    if (++count%50000==0) std::cerr<<"d6 "<<count<<' '<<next<<' '<<repeated<<'\n';
  }
  require(std::cin.eof(),"invalid row end");
  std::cerr<<"finished "<<count<<' '<<next<<' '<<repeated<<'\n';
}
