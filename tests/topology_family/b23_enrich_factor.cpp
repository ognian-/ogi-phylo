// Post-acquisition identity and compressed pricing test on exactly the
// prospective donor pool. No enlarged-chart outcomes enter this replay.
#include "b23_enrich_probe.hpp"
#define main b23_prospective_driver
#include "b23_enrich_cross.cpp"
#undef main
namespace {
struct Factor {
    Planner& p;
    U width;
    struct End {
        U row{};
        Response response;
        N weight;
        U anchored{};
        U group{};
    };
    struct Block {
        vector<U> members;
    };
    struct Axis {
        vector<End> v;
        vector<Block> groups;
        static U mask(const End& x,U k) {return (x.response.sets[k/16]>>(4*(k%16)))&15;}
        U variety(U k) const {
            U bits{};
            for(auto& x:v)bits|=1u<<mask(x,k);
            return bits;
        }
        void group(const Response& opposite,const vector<U>& mixed) {
            std::map<vector<U>,U> ids;
            for(U i=0;i<v.size();++i) {
                auto& item=v[i];
                item.anchored=join(item.response,opposite).cost;
                vector<U> key{item.anchored};
                for(U k:mixed)key.push_back(mask(item,k));
                auto [it,inserted]=ids.emplace(key,id(groups.size()));
                if(inserted)groups.emplace_back();
                item.group=it->second;
                groups[item.group].members.push_back(i);
            }
            for(auto& block:groups) {
                std::sort(block.members.begin(),block.members.end(),[&](U i,U j) {
                    if(v[i].weight!=v[j].weight)return v[i].weight>v[j].weight;
                    return v[i].row<v[j].row;
                });
            }
        }
        const End& first(U block) const {return v[groups[block].members.front()];}
    };
    static int lost(U x,U y){return !(x&y);}
    static int residual(U x,U y,U a,U b) {
        return lost(x,y)-lost(x,b)-lost(a,y)+lost(a,b);
    }
    static bool contributes(U xs,U ys,U a,U b) {
        if(std::has_single_bit(xs)||std::has_single_bit(ys))return false;
        for(U i=xs;i;i&=i-1)for(U j=ys;j;j&=j-1)
            if(residual(std::countr_zero(i),std::countr_zero(j),a,b))return true;
        return false;
    }
    std::map<int,std::array<Wide,5>> histogram;
    std::map<U,std::array<Wide,6>> profile;
    Wide groups{},products{},classes{},quotes{},novel{},neutral{},any_cost_error{},false_pos{},false_neg{};
    Wide memberships{},scored{},corrected{},anchors{},choices{},anchor_changed{};
    void run_group(U begin,U end) {
        if(end<=begin+1)return;
        auto& s=p.s;auto& v=p.v;auto& n=p.g.nodes;
        std::map<Wide,U> l,r;
        std::set<Wide> seen;
        for(U j=begin;j<end;++j) {
            auto& e=v[j];auto t=e.c.t;
            l.emplace(Paid::edge(t.x,t.z),j);r.emplace(Planner::edge(t.p,t.y),j);
            seen.insert(Planner::edge(e.lo,e.hi));
        }
        if(l.size()<2||r.size()<2)return;
        Axis left,right;
        for(auto [_,i]:l) {
            auto t=v[i].c.t;
            left.v.push_back({i,join(s.in[t.x],s.in[t.z]),n[t.x].inside*n[t.z].inside});
        }
        for(auto [_,j]:r) {
            auto u=v[j].c.t;
            right.v.push_back({j,join(s.out[u.p],s.in[u.y]),n[u.p].outside*n[u.y].inside});
        }
        // Fixed first physical IDs along each axis define the anchors.
        auto& a=left.v.front();auto& b=right.v.front();
        U origin=join(a.response,b.response).cost;
        vector<U> mixed;
        U both{};
        for(U k=0;k<width;++k) {
            U xs=left.variety(k),ys=right.variety(k);
            both+=!std::has_single_bit(xs)&&!std::has_single_bit(ys);
            if(contributes(xs,ys,Axis::mask(a,k),Axis::mask(b,k)))mixed.push_back(k);
        }
        left.group(b.response,mixed);right.group(a.response,mixed);
        ++groups;
        anchors+=left.v.size()+right.v.size();
        products+=left.v.size()*right.v.size();
        vector<vector<U>> price(left.groups.size(),vector<U>(right.groups.size()));
        for(U i=0;i<left.groups.size();++i)for(U j=0;j<right.groups.size();++j) {
            auto& x=left.first(i);auto& y=right.first(j);
            int value=int(x.anchored)+int(y.anchored)-int(origin);
            for(U k:mixed)value+=residual(Axis::mask(x,k),Axis::mask(y,k),Axis::mask(a,k),Axis::mask(b,k));
            check(value>=629,"unexpected strict price in matrix");
            price[i][j]=U(value);
            ++classes;
            corrected+=mixed.size();
        }
        auto& row=profile[id(mixed.size())];
        ++row[0];row[1]+=both;row[2]+=left.v.size()*right.v.size();
        row[3]+=left.groups.size()*right.groups.size();
        auto pair_seen=[&](U i,U j){return seen.contains(Planner::edge(v[i].lo,v[j].hi));};
        // Retrieve a best unseen upper in each admissible class.
        // On leading-mantissa ties still inspect every tied candidate.
        Proposal compressed;
        for(auto& lo:left.v)for(U j=0;j<right.groups.size();++j) {
            if(price[lo.group][j]!=629)continue;
            Wide high{};
            for(auto at:right.groups[j].members) {
                auto& hi=right.v[at];
                ++memberships;
                if(pair_seen(lo.row,hi.row))continue;
                Wide score=encode(lo.weight*hi.weight);
                ++scored;
                if(score<high)break;
                high=score;
                compressed.lift({lo.row,hi.row,629,score});
            }
        }
        // Exhaustive pricing below is solely the independent reference.
        Proposal direct,uncorrected;
        for(auto& x:left.v)for(auto& y:right.v) {
            auto value=join(x.response,y.response).cost;
            ++quotes;
            check(value==price[x.group][y.group],"compressed price mismatch");
            if(pair_seen(x.row,y.row))continue;
            U estimate=x.anchored+y.anchored-origin;
            ++novel;++row[4];
            neutral+=value==629;
            any_cost_error+=estimate!=value;
            row[5]+=estimate!=value;
            false_pos+=estimate<=629&&value!=629;
            false_neg+=estimate>629&&value==629;
            if(value==629)direct.lift({x.row,y.row,629,encode(x.weight*y.weight)});
            if(estimate<=629)uncorrected.lift({x.row,y.row,629,encode(x.weight*y.weight)});
            auto& lo=v[x.row].c;auto& hi=v[y.row].c;
            auto rev=join(join(s.in[hi.t.x],s.in[hi.t.z]),join(s.out[lo.t.p],s.in[lo.t.y])).cost;
            int delta=int(lo.cost)+int(hi.cost)-int(value)-int(rev);
            auto& h=histogram[delta];
            ++h[0];h[1]+=value==629;h[2]+=value==629&&lo.cost>629&&hi.cost>629;
            h[3]+=value==629&&lo.cost==630&&hi.cost==630&&rev==631;
            h[4]+=value==629&&rev==629;
        }
        if(direct.weight)++choices;
        anchor_changed+=direct.lower!=uncorrected.lower||direct.upper!=uncorrected.upper;
        check(compressed.weight==direct.weight&&compressed.lower==direct.lower&&compressed.upper==direct.upper,
              "compressed partner mismatch");
    }
    void run() {
        for(U i=0;i<p.v.size();) {
            U j=i+1;
            while(j<p.v.size()&&p.v[i].middle==p.v[j].middle)++j;
            run_group(i,j);i=j;
        }
        std::ofstream profile_out(p.root+"mixed-sites.tsv"),hist(p.root+"reciprocal.tsv");
        profile_out<<"mixed_sites\tgroups\tboth_vary_sum\tproducts\tblocks\tunseen\tanchor_price_errors\n";
        for(auto [k,row]:profile){profile_out<<k;for(auto u:row)profile_out<<'\t'<<u;profile_out<<'\n';}
        hist<<"whole_minus_crossed\tpairs\tcompatible\tboth_up\t630_630_629_631\treverse_also_neutral\n";
        for(auto [k,row]:histogram){hist<<k;for(auto u:row)hist<<'\t'<<u;hist<<'\n';}
        check(quotes==products&&profile_out.flush()&&hist.flush(),"factor audit");
        std::cout<<"groups\tproducts\tanchors\tclasses\tresidual_terms\tmembership_probes\texposure_probes\tundrawn"
                 <<"\tneutral\tanchor_price_errors\tfalse_positive\tfalse_negative\tchoices\tanchor_changed\n"
                 <<groups<<'\t'<<products<<'\t'<<anchors<<'\t'<<classes<<'\t'<<corrected<<'\t'<<memberships<<'\t'<<scored
                 <<'\t'<<novel<<'\t'<<neutral<<'\t'<<any_cost_error<<'\t'<<false_pos<<'\t'<<false_neg<<'\t'
                 <<choices<<'\t'<<anchor_changed<<'\n';
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"expected OBS GRAMMAR COUNT PREFIX");
    Observations obs(argv[1]);
    History history(obs,argv[2],argv[3]);
    Planner p(history,argv[4]);
    Factor{p,obs.width}.run();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
