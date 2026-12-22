// A physical response is attached to each end. Arm C has never seen its
// two purchased named rules together, even as a sampled uphill pair.
#include "b23_enrich_probe.hpp"
namespace {
struct Proposal {
    U lower{none},upper{none},cost{};
    Wide weight{};
    bool better(const Proposal& q) const {
        return weight>q.weight||(weight==q.weight&&std::pair{lower,upper}<std::pair{q.lower,q.upper});
    }
    void lift(const Proposal& q){if(q.better(*this))*this=q;}
};
struct Arm {
    string name;
    vector<Proposal> purchases;
    void add(Proposal q) {check(q.lower!=none,"unavailable proposal");purchases.push_back(q);}
};
struct Planner {
    History& h;
    Search& s;
    const Graph& g;
    string root;
    struct Record {Mask middle;Candidate c;U lo,hi;};
    vector<Record> v;
    vector<Arc> up;
    U groups{},eligible{},shared{},recovered{},largest{},never{},blind_up{},different{},mixed{};
    Wide tested{},novel{},neutral{},either_up{},both_up{},unseen_upper{},nontrivial{};
    Arm C{"C"},W{"W"},F{"F"},A{"A"},D{"D"},H{"H"},X{"X"},I{"I"};
    explicit Planner(History& history,const string& prefix)
      :h(history),s(history.s),g(h.g),root(prefix) {
        Reader data(prefix+"missing.tsv");
        Candidate c{};
        v.reserve(3000000);
        while(data.next(c)) {
            check(c.fresh==3&&c.base==c.receiver,"expected fresh span");
            auto [l,r,y]=h.key(c.t);
            v.push_back({unite(s.label(c.t.x),s.label(c.t.z)),c,l,y});
        }
        std::sort(v.begin(),v.end(),[](auto& a,auto& b){
            return a.middle==b.middle?a.c.probe<b.c.probe:a.middle<b.middle;
        });
        up.assign(g.nodes.size(),Arc{none,none});
        for(U i=id(g.nodes.size());i--;) {
            const auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                if(up[a].x==none)up[a]={i,b};
                if(up[b].x==none)up[b]={i,a};
            }
        }
    }
    static Wide edge(U a,U b){return (Wide(a)<<32)|b;}
    void group(U begin,U end,std::ofstream& grid) {
        ++groups;
        largest=std::max(largest,end-begin);
        Proposal whole,cross,blind,rescue,incompatible;
        std::map<Wide,U> lo,hi;
        std::set<Wide> observed;
        std::set<U> goodU;
        for(U j=begin;j<end;++j) {
            auto& row=v[j];auto t=row.c.t;
            if(row.c.cost==629) {
                whole.lift({j,j,629,row.c.base});
                goodU.insert(row.hi);
            }
            if(end==begin+1)continue;
            lo.emplace(Paid::edge(t.x,t.z),j);
            hi.emplace(edge(t.p,t.y),j);
            observed.insert(edge(row.lo,row.hi));
        }
        eligible+=whole.lower!=none;
        if(lo.size()<2||hi.size()<2)return;
        ++nontrivial;
        for(auto [_,i]:lo) {
            auto& l=v[i];auto t=l.c.t;
            Response lower=join(s.in[t.x],s.in[t.z]);
            for(auto [right_key,j]:hi) {
                ++tested;
                auto& r=v[j];auto u=r.c.t;
                if(observed.count(edge(l.lo,r.hi)))continue;
                ++novel;
                auto upper=join(s.out[u.p],s.in[u.y]);
                auto price=join(lower,upper).cost;
                check(price==join(join(lower,s.in[u.y]),s.out[u.p]).cost,"Fitch rooting mismatch");
                check(price>=629,"strict improvement in cross");
                const auto& n=g.nodes;
                N volume=n[t.x].inside*n[t.z].inside*n[u.y].inside*n[u.p].outside;
                Proposal p{i,j,price,encode(volume)};
                blind.lift(p);
                if(price!=629){incompatible.lift(p);continue;}
                ++neutral;
                either_up+=std::max(l.c.cost,r.c.cost)>629;
                both_up+=std::min(l.c.cost,r.c.cost)>629;
                cross.lift(p);
                if(!goodU.count(r.hi)) {
                    ++unseen_upper;
                    rescue.lift(p);
                }
            }
        }
        if(!cross.weight)return;
        X.add(cross);
        if(whole.weight) {
            ++shared;
            C.add(cross);W.add(whole);F.add(blind);A.add(cross.better(whole)?cross:whole);
            blind_up+=blind.cost>629;
            different+=cross.lower!=blind.lower||cross.upper!=blind.upper;
            mixed+=cross.better(whole);
        }
        if(rescue.weight) {
            ++recovered;
            D.add(rescue);
            U j=rescue.upper;
            check(v[j].c.cost>629,"uphill source");
            H.add({j,j,v[j].c.cost,v[j].c.base});
        }
        if(incompatible.weight)I.add(incompatible);
        if(!whole.weight)++never;
        grid<<name(v[begin].middle)<<'\t'<<end-begin<<'\t'<<lo.size()<<'\t'<<hi.size()<<'\t'<<observed.size()
            <<'\t'<<whole.weight<<'\t'<<cross.weight<<'\t'<<blind.cost<<'\t'<<rescue.weight<<'\t'<<incompatible.weight<<'\n';
    }
    string tree(U lower,U upper,bool rotate) const {
        vector<Mask> spans;
        auto pair=[&](Mask l,Mask r){auto m=unite(l,r);spans.push_back(m);return m;};
        auto inside=[&](auto self,U i)->Mask {
            auto& n=g.nodes[i];
            if(n.start==n.stop)return s.label(i);
            auto [a,b]=g.arcs[n.start];
            return pair(self(self,a),self(self,b));
        };
        auto get=[&](U i){return inside(inside,i);};
        auto l=v[lower].c.t,r=v[upper].c.t;
        check(rotate||lower==upper,"missing donor");
        auto m=rotate?pair(pair(get(l.x),get(l.z)),get(r.y)):pair(pair(get(l.x),get(l.y)),get(l.z));
        check(m==s.label(r.p),"off-span graft");
        for(U i=r.p;up[i].x!=none;) {
            auto [p,b]=up[i];
            m=pair(m,get(b));i=p;
        }
        check(m==g.spans.back().m&&spans.size()==296,"missing leaves");
        spans.pop_back();std::sort(spans.begin(),spans.end());
        std::ostringstream line;
        for(U i=0;i<spans.size();++i)line<<(i?",":"")<<name(spans[i]);
        return line.str();
    }
    void save() {
        std::ofstream grid(root+"grid.tsv");
        grid<<"middle\tdraws\tlower\tupper\twhole\tneutral_weight\tcross_weight\tblind_cost\trescue_weight\tincompatible_weight\n";
        for(U i=0;i<v.size();) {
            U end=i+1;
            while(end<v.size()&&v[end].middle==v[i].middle)++end;
            group(i,end,grid);i=end;
        }
        std::ofstream stats(root+"forecast.tsv"),rows(root+"selected.tsv"),literal(root+"physical.tsv");
        stats<<"draws\tgroups\tlargest\thas_neutral\tmultiple\tproducts\tundrawn\tcompatible\tany_up\tboth_up\tno_upper_neutral"
             <<"\tcrossable\tmatched\tno_whole\trescue\tblind_up\tdifferent\tswitch_to_cross\tnegative\n";
        stats<<v.size()<<'\t'<<groups<<'\t'<<largest<<'\t'<<eligible<<'\t'<<nontrivial<<'\t'<<tested<<'\t'<<novel<<'\t'<<neutral
             <<'\t'<<either_up<<'\t'<<both_up<<'\t'<<unseen_upper<<'\t'<<X.purchases.size()<<'\t'<<shared<<'\t'<<never
             <<'\t'<<recovered<<'\t'<<blind_up<<'\t'<<different<<'\t'<<mixed<<'\t'<<I.purchases.size()<<'\n'<<std::flush;
        rows<<"arm\ti\tmiddle\tlo_probe\thi_probe\tlo_cost\thi_cost\tcost\texposure\tlo_p\tlo_c\tlo_x\tlo_y\tlo_z\thi_p\thi_c\thi_x\thi_y\thi_z\n";
        literal<<"arm\ti\tl_old\tl_offer\th_old\th_offer\tbought\n";
        for(auto arm:{&C,&W,&F,&A,&D,&H,&X,&I}) {
            std::ofstream out(root+arm->name+".tsv");
            out<<"parent\tleft\tright\n";
            U index=0,examples=0;
            for(auto p:arm->purchases) {
                U a=p.lower,b=p.upper;
                auto& l=v[a].c;auto& r=v[b].c;
                check(v[a].middle==v[b].middle,"span mismatch");
                if(a!=b)check(v[a].lo!=v[b].lo&&v[a].hi!=v[b].hi,"origins not crossed");
                s.rules(l.t)[0].print(out);s.rules(r.t)[1].print(out);
                rows<<arm->name<<'\t'<<index<<'\t'<<name(v[a].middle)<<'\t'<<l.probe<<'\t'<<r.probe<<'\t'
                    <<l.cost<<'\t'<<r.cost<<'\t'<<p.cost<<'\t'<<p.weight<<'\t';
                l.t.print(rows);rows<<'\t';r.t.print(rows);rows<<'\n';
                if(examples<6&&a!=b&&(arm==&D||arm==&C||arm==&I||(arm==&F&&p.cost>629))) {
                    literal<<arm->name<<'\t'<<index<<'\t'<<tree(a,a,0)<<'\t'<<tree(a,a,1)<<'\t'
                           <<tree(b,b,0)<<'\t'<<tree(b,b,1)<<'\t'<<tree(a,b,1)<<'\n';
                    ++examples;
                }
                ++index;
            }
            check(bool(out.flush()),"selection");
        }
        check(stats.flush()&&grid.flush()&&rows.flush()&&literal.flush()&&shared&&recovered,"empty or failed forecast");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"expected OBS GRAMMAR COUNT PREFIX");
    Observations obs(argv[1]);
    History history(obs,argv[2],argv[3]);
    Planner(history,argv[4]).save();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
