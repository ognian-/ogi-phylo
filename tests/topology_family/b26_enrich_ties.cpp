// Named reverse index and two-purchase controls. Start from exactly the
// same priced prefix as the sampler experiment.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include <set>
namespace {
#include "b26_enrich_rights.hpp"
bool disjoint(Pair a,Pair b){
    return a.l!=b.l&&a.l!=b.u&&a.u!=b.l&&a.u!=b.u;
}
struct Donation {
    Pair q;
    U middle;
    N value;
};
struct Path {
    Pair second;
    N total;
};
struct Reply {
    U tested{},legal{};
    Path direct,best;
    U remote{none};
};
struct Trial {
    U m,begin,end;
    Pair lead[2]; // neutral intact and different pairing at the same price
    N tie;
    bool leading{},role{},keep{};
    U localDiff{},remoteDiff{};
    Reply reply[2];
    bool balanced()const{return reply[0].legal&&reply[1].legal;}
    U cost(U arm) const {
        auto& r=reply[arm];
        return r.tested+2*r.legal; // one disjointness check and two mixed prices
    }
    U charge()const{return cost(0)+cost(1);}
};
struct Index {
    Pricer& p;
    const Snapshot& basis;
    vector<Donation> rows;
    struct Link{U row,next;};
    vector<Link> links;
    vector<U> heads;
    vector<uint8_t> roles;
    vector<Trial> trials;
    Wide crossed{},supported{},scanned{},roleCount{},groups{},allCrossTies{};
    U middle(Pair q) const{return p.g.nodes[p.places[p.head[q.l]].p].span;}
    N price(Pair q)const{
        return p.single(basis,q.l)+p.single(basis,q.u)+p.interaction(basis,q);
    }
    void build(){
        vector<std::pair<U,Pair>> all;
        for(auto& packet:p.packets)if(packet.q.both())all.emplace_back(middle(packet.q),packet.q);
        std::sort(all.begin(),all.end());
        all.erase(std::unique(all.begin(),all.end()),all.end());
        rows.reserve(all.size());links.reserve(2*all.size());
        heads.assign(p.head.size(),none);roles.resize(heads.size());
        for(auto [m,q]:all){
            auto attach=[&](U right,U type){
                links.push_back({id(rows.size()),heads[right]});
                heads[right]=id(links.size()-1);
                roles[right]|=type;
            };
            attach(q.l,1);attach(q.u,2);
            N value=price(q);
            check(value>0,"empty offer");
            rows.push_back({q,m,std::move(value)});
        }
        roleCount=std::count(roles.begin(),roles.end(),3);
        // Keep the highest exact tie at each middle. Compute all ties
        // before asking anything about the subsequent legal menus.
        for(U i=0,end;i<rows.size();i=end){
            end=i+1;
            U m=rows[i].middle;
            while(end<rows.size()&&rows[end].middle==m)++end;
            ++groups;
            if(end==i+1)continue;
            std::map<N,Pair> byPrice;
            vector<U> left,right;
            for(U j=i;j<end;++j){
                auto& d=rows[j];
                left.push_back(d.q.l);right.push_back(d.q.u);
                byPrice.emplace(d.value,d.q);
            }
            auto clean=[](auto& v){
                std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());
            };
            clean(left);clean(right);
            N peak=byPrice.rbegin()->first;
            Trial trial{m,i,end};
            for(U l:left)for(U u:right){
                Pair q{l,u};
                if(std::binary_search(all.begin()+i,all.begin()+end,std::pair{m,q}))continue;
                ++crossed;
                auto joint=p.interaction(basis,q);
                if(!joint)continue; // require a legal complete co-occurrence
                ++supported;
                N value=joint+p.single(basis,l)+p.single(basis,u);
                if(value>peak)peak=value;
                auto hit=byPrice.find(value);
                if(hit==byPrice.end())continue;
                ++allCrossTies;
                if(value>trial.tie){
                    trial.tie=value;
                    trial.lead[0]=hit->second;trial.lead[1]=q;
                }
            }
            if(trial.tie>0){trial.leading=trial.tie==peak;trials.push_back(std::move(trial));}
        }
        std::sort(trials.begin(),trials.end(),[](auto& a,auto& b){
            return a.tie!=b.tie?a.tie>b.tie:a.m<b.m;
        });
    }
    // Count exact four-right gain at one middle. At most one lower and
    // one upper can occur in a tree. The two missing terms are precisely
    // those pairing one new right from each of the disjoint packets.
    N extra(Pair a,Pair b)const{
        check(disjoint(a,b)&&middle(a)==middle(b),"illegal local continuation");
        return p.interaction(basis,{a.l,b.u})+p.interaction(basis,{b.l,a.u});
    }
    void menus(){
        Rights reserved(heads.size());reserved[0]=1;
        for(auto& t:trials){
            vector<U> incident;
            for(auto q:t.lead)for(U x:{q.l,q.u}){
                t.role|=roles[x]==3;
                for(U h=heads[x];h!=none;h=links[h].next){
                    ++scanned;incident.push_back(links[h].row);
                }
            }
            std::sort(incident.begin(),incident.end());
            incident.erase(std::unique(incident.begin(),incident.end()),incident.end());
            for(auto id:incident){
                auto& d=rows[id];
                if(d.q==t.lead[0])continue;
                bool first=disjoint(d.q,t.lead[0]),second=disjoint(d.q,t.lead[1]);
                if(first==second)continue;
                if(d.middle==t.m){++t.localDiff;continue;}
                ++t.remoteDiff;
                auto& best=t.reply[second].remote;
                if(best==none||rows[best].value<d.value)best=id;
            }
            vector<U> queue;
            bool available=true;
            for(U i=t.begin;i<t.end;++i){
                auto q=rows[i].q;
                if(q!=t.lead[0])queue.push_back(i);
                if(!Pricer::free(reserved,q))available=false;
            }
            // Reserve all possible outcomes per case. No later policy
            // gets to see a changed first-stage menu due to another case.
            if(available){
                t.keep=true;
                for(U i=t.begin;i<t.end;++i){
                    auto q=rows[i].q;
                    reserved[q.l]=reserved[q.u]=1;
                }
            }
            std::sort(queue.begin(),queue.end(),[&](U a,U b){
                return rows[a].value!=rows[b].value?rows[a].value>rows[b].value:a<b;
            });
            U checkDelta=0;
            for(auto i:queue)checkDelta+=disjoint(rows[i].q,t.lead[0])!=disjoint(rows[i].q,t.lead[1]);
            check(checkDelta==t.localDiff,"reverse index mismatch");
            for(U a:{0u,1u}){
                auto& r=t.reply[a];
                r.direct.total=r.best.total=t.tie;
                for(U i:queue){
                    auto& d=rows[i];++r.tested;
                    if(!disjoint(t.lead[a],d.q))continue;
                    N h=extra(t.lead[a],d.q);
                    check(h==extra(d.q,t.lead[a]),"order dependence");
                    Path candidate{d.q,t.tie+d.value+h};
                    if(!r.legal++)r.direct=candidate;
                    if(candidate.total>r.best.total)r.best=std::move(candidate);
                }
            }
        }
        std::ofstream out(p.root+"index.tsv");
        out<<"distinct_doubles\tgroups\tincidences\tdual_role\tcrossed\tcooccurring\ttied_crosses"
             "\tselected_ties\tlookups\tincidences_read\n"
           <<rows.size()<<'\t'<<groups<<'\t'<<links.size()<<'\t'<<roleCount<<'\t'<<crossed<<'\t'
           <<supported<<'\t'<<allCrossTies<<'\t'<<trials.size()<<'\t'<<4*trials.size()<<'\t'<<scanned<<'\n';
        check(bool(out.flush()),"index summary");
    }
    void record(){
        auto& out=p.prices;
        out<<"case\tmiddle\tretained\tleading\trole\tlocal_change\tremote_change\ttied_value"
             "\tlead\tlower\tupper\ttested\tlegal\tfirst_l\tfirst_u\tfirst_gain\tbest_l\tbest_u\tbest_gain\n";
        for(U i=0;i<trials.size();++i){
            auto& t=trials[i];
            for(U a:{0u,1u}){
                auto& r=t.reply[a];
                out<<i<<'\t'<<p.g.spans[t.m].label<<'\t'<<t.keep<<'\t'<<t.leading<<'\t'
                   <<t.role<<'\t'<<t.localDiff<<'\t'<<t.remoteDiff<<'\t'<<t.tie<<'\t'
                   <<a<<'\t'<<t.lead[a].l<<'\t'<<t.lead[a].u<<'\t'<<r.tested<<'\t'<<r.legal;
                for(auto& path:{r.direct,r.best})out<<'\t'<<path.second.l<<'\t'<<path.second.u<<'\t'<<path.total;
                out<<'\n';
            }
        }
        check(bool(out.flush()),"continuation ledger");
    }
    // Independent graph counts at selected ties, including the first
    // cross-middle cases. The disjoint purchase rule is symmetric. Both
    // first steps must be nonempty and their terminal rights identical.
    void check_paths(){
        std::ofstream out(p.root+"orders.tsv");
        out<<"case\tkind\tleader\tlower\tupper\tother_l\tother_u\tfirst\tsecond\tjoint\textra\n";
        auto recount=[&](Pair a,Pair b=Pair{})->N{
            Rights allow(p.head.size());allow[0]=1;
            Pricer::buy(allow,a);
            if(b.both())Pricer::buy(allow,b);
            return p.evaluate(allow).total-basis.total;
        };
        U remote=0,local=0;
        for(U i=0;i<trials.size();++i){
            auto& t=trials[i];
            bool checkLocal=t.balanced()&&local<2;
            if(checkLocal)++local;
            for(U a:{0u,1u}){
                auto& r=t.reply[a];auto q=t.lead[a];
                auto test=[&](const char* kind,Pair b,bool here){
                    N left=recount(q),right=recount(b);
                    check(left==t.tie&&right==price(b)&&right>0,"isolated gain");
                    N combined=recount(q,b);
                    check(combined==recount(b,q)&&combined>=left+right,"terminal order");
                    if(here)check(combined==r.best.total,"exact four-right price");
                    else check(!disjoint(t.lead[1-a],b)&&middle(b)!=t.m,"remote pivot");
                    out<<i<<'\t'<<kind<<'\t'<<a<<'\t'<<q.l<<'\t'<<q.u<<'\t'<<b.l<<'\t'<<b.u
                       <<'\t'<<left<<'\t'<<right<<'\t'<<combined<<'\t'<<combined-left-right<<'\n'<<std::flush;
                };
                if(checkLocal)test("local",r.best.second,true);
                if(r.remote!=none&&remote<6){
                    ++remote;test("remote",rows[r.remote].q,false);
                }
            }
        }
        check(local&&out.flush(),"no balanced orders");
    }
    void policies(){
        auto& out=p.counts;
        out<<"group\tpolicy\tcases\tslots\tprobed\tchanged_lead\tchanged_second\tscan\tquotes\tcap"
             "\tisolated\tbetween_cases\tgain\tcommon_direct\tnew_vs_direct\tlost_direct\tcount\n";
        p.buys<<"group\tpolicy\tcase\tlead\tsecond_l\tsecond_u\n";
        for(bool balanced:{false,true}){
            Wide totalCost=0,sameCost=0;
            auto included=[&](const Trial& t){return t.keep&&(!balanced||t.balanced());};
            // Exploratory follow-up. Equal legal counts can conceal a
            // different named menu. Match a broad queue to its exact cap.
            auto hidden=[](const Trial& t){
                return t.localDiff&&t.reply[0].legal==t.reply[1].legal;
            };
            for(auto& t:trials)if(included(t)){
                totalCost+=t.charge();
                if(hidden(t))sameCost+=t.charge();
            }
            string group=balanced?"balanced":"all";
            Rights baseline;
            N direct;
            for(string name:{"direct","one","role","degree","menu","broad","degree25","broad25","same","broad-same"}){
                bool capped=name.ends_with("25");
                Wide cap=capped?totalCost/4:totalCost,scans=0,quotes=0;
                if(name.ends_with("same"))cap=sameCost;
                U cases=0,probed=0,changed=0,replaced=0;
                Rights allow(p.head.size());allow[0]=1;
                N sum=0;
                for(U i=0;i<trials.size();++i){
                    auto& t=trials[i];if(!included(t))continue;
                    auto& r=t.reply;
                    bool test=name=="one"||name.starts_with("broad")||
                        (name=="same"&&hidden(t))||
                        (name=="role"&&t.role)||
                        (name.starts_with("degree")&&(t.role||r[0].legal!=r[1].legal))||
                        (name=="menu"&&(t.role||t.localDiff));
                    U charge=name=="one"?t.cost(0):t.charge();
                    if(quote_cost(scans,quotes)+charge>cap)test=false;
                    U chosen=0;
                    if(test){
                        ++probed;
                        for(U a=0;a<(name=="one"?1:2);++a){
                            scans+=r[a].tested;quotes+=2*r[a].legal;
                        }
                        if(name!="one"&&r[1].best.total>r[0].best.total)chosen=1;
                    }
                    auto& path=test?r[chosen].best:r[0].direct;
                    ++cases;changed+=chosen;replaced+=path.second!=r[0].direct.second;
                    Pricer::buy(allow,t.lead[chosen]);
                    if(path.second.both())Pricer::buy(allow,path.second);
                    sum+=path.total;
                    p.buys<<group<<'\t'<<name<<'\t'<<i<<'\t'<<chosen<<'\t'<<path.second.l<<'\t'
                          <<path.second.u<<'\n';
                }
                check(cases&&scans+quotes<=cap&&(!balanced||size_of(allow)==4*cases),"case coverage");
                if(name=="direct")baseline=allow;
                auto total=p.evaluate(allow).total;
                auto common=p.evaluate(join_rights(allow,baseline,true)).total;
                if(name=="direct")direct=total;
                N extra=total-basis.total-sum;
                check(common<=total&&common<=direct&&common>=basis.total&&extra>=0,"portfolio accounting");
                out<<group<<'\t'<<name<<'\t'<<cases<<'\t'<<size_of(allow)<<'\t'<<probed<<'\t'
                   <<changed<<'\t'<<replaced<<'\t'<<scans<<'\t'<<quotes<<'\t'<<cap<<'\t'<<sum
                   <<'\t'<<extra<<'\t'<<total-basis.total<<'\t'<<common-basis.total<<'\t'
                   <<total-common<<'\t'<<direct-common<<'\t'<<total<<'\n'<<std::flush;
            }
        }
        check(p.buys.flush()&&out.flush(),"policy outputs");
    }
    static Wide quote_cost(Wide scans,Wide quotes){return scans+quotes;}
};
}
int main(int argc,char** argv) try {
    check(argc==5,"PREFIX_COUNT FULL_GRAMMAR FULL_COUNT OUTPUT");
    Graph g;g.read(argv[2],N{argv[3]});
    Pricer p{g,argv[4]};p.read();
    Rights empty(p.head.size());empty[0]=1;
    auto s=p.evaluate(empty,true);
    check(s.total==N{argv[1]},"prefix projection");
    Index index{p,s};
    index.build();index.menus();index.record();index.check_paths();index.policies();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
