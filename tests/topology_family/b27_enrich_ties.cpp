// B26 intact-vs-crossed ties. An unrestricted product of two role masses
// bounds each state-matched interaction at a common middle.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include <map>
#include <numeric>
namespace {
#include "b26_enrich_rights.hpp"
bool disjoint(Pair a,Pair b){
    return a.l!=b.l&&a.l!=b.u&&a.u!=b.l&&a.u!=b.u;
}
struct Donation { Pair q; U m; N value; };
struct Trial {
    U m,begin,end;
    Pair lead[2];
    N tie;
    bool leading{},role{},keep{};
    U local{},remote{},legal[2]{},first{none};
    bool same() const { return local&&legal[0]==legal[1]; }
};
struct Path {
    U trial,lead,row;
    N bound,gain; // whole path increments, including the first grant
    Wide comparisons;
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
    vector<Path> paths;
    vector<U> options;
    Wide crossed{},supported{},scanned{},groups{},tied{},tested{},massVisits{},masses{};
    U middle(Pair q)const{return p.g.nodes[p.places[p.head[q.l]].p].span;}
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
        // Highest-price intact/crossed tie at each middle, as in B26.
        for(U i=0,end;i<rows.size();i=end){
            end=i+1;
            U m=rows[i].m;
            while(end<rows.size()&&rows[end].m==m)++end;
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
                if(!joint)continue;
                ++supported;
                N value=joint+p.single(basis,l)+p.single(basis,u);
                if(value>peak)peak=value;
                auto hit=byPrice.find(value);
                if(hit==byPrice.end())continue;
                ++tied;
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
    // With m fixed, a lower right has one parent m, an upper right one
    // child m. Project away that child's physical state. A right serving
    // another role at another m gets a separate entry there.
    struct Mass {N value; Wide n{};};
    Mass mass(U m,U right,bool lower){
        Mass result;
        for(U i=p.head[right];i!=none;i=p.places[i].next){
            auto& w=p.places[i];
            auto [x,y]=p.g.arcs[w.j];
            if(lower){
                check(p.g.nodes[w.p].span==m,"wrong parent");
                addmul(result.value,basis.in[x],basis.in[y]);
            }else{
                if(p.g.nodes[y].span==m)std::swap(x,y);
                check(p.g.nodes[x].span==m,"wrong child");
                addmul(result.value,basis.out[w.p],basis.in[y]);
            }
            ++result.n;
        }
        massVisits+=result.n;++masses;
        return result;
    }
    void menus(){
        Rights reserved(heads.size());reserved[0]=1;
        std::ofstream out(p.root+"trials.tsv");
        out<<"trial\tmiddle\tretained\tleading\trole\tlocal_change\tremote_change\ttied_value"
             "\tl0\tu0\tl1\tu1\ttested_each\tlegal0\tlegal1\tfirst\n";
        for(U n=0;n<trials.size();++n){
            auto& t=trials[n];
            vector<U> incident;
            for(auto q:t.lead)for(U x:{q.l,q.u}){
                t.role|=roles[x]==3;
                for(U h=heads[x];h!=none;h=links[h].next){
                    ++scanned;incident.push_back(links[h].row);
                }
            }
            std::sort(incident.begin(),incident.end());
            incident.erase(std::unique(incident.begin(),incident.end()),incident.end());
            for(auto i:incident){
                auto& d=rows[i];
                if(d.q==t.lead[0]||disjoint(d.q,t.lead[0])==disjoint(d.q,t.lead[1]))continue;
                ++(d.m==t.m?t.local:t.remote);
            }
            vector<U> queue;
            bool available=true;
            for(U i=t.begin;i<t.end;++i){
                auto q=rows[i].q;
                if(q!=t.lead[0])queue.push_back(i);
                if(!Pricer::free(reserved,q))available=false;
            }
            // Reserve all possibly affected splits before pricing replies.
            if(available){
                t.keep=true;
                for(U i=t.begin;i<t.end;++i){
                    auto q=rows[i].q;reserved[q.l]=reserved[q.u]=1;
                }
            }
            std::sort(queue.begin(),queue.end(),[&](U a,U b){
                return rows[a].value!=rows[b].value?rows[a].value>rows[b].value:a<b;
            });
            vector<U> eligible[2];
            U delta=0;
            for(auto i:queue){
                auto q=rows[i].q;
                bool a=disjoint(q,t.lead[0]),b=disjoint(q,t.lead[1]);
                if(a)eligible[0].push_back(i);
                if(b)eligible[1].push_back(i);
                delta+=a!=b;
                tested+=2;
            }
            check(delta==t.local,"reverse index mismatch");
            t.legal[0]=id(eligible[0].size());t.legal[1]=id(eligible[1].size());
            if(t.keep&&t.legal[0]&&t.legal[1]){
                t.first=id(paths.size());
                std::map<U,Mass> cache;
                auto get=[&](U x,bool lower)->const Mass&{
                    auto [it,ok]=cache.try_emplace(x);
                    if(ok)it->second=mass(t.m,x,lower);
                    return it->second;
                };
                for(U a:{0u,1u})for(auto i:eligible[a]){
                    auto [l,u]=t.lead[a];auto [j,v]=rows[i].q;
                    const Mass &L=get(l,true),&U1=get(u,false),&J=get(j,true),&V=get(v,false);
                    N bound=t.tie+rows[i].value+L.value*V.value+J.value*U1.value;
                    if(paths.size()!=t.first)options.push_back(id(paths.size()));
                    paths.push_back({n,a,i,std::move(bound),0,L.n*V.n+J.n*U1.n});
                }
            }
            out<<n<<'\t'<<p.g.spans[t.m].label<<'\t'<<t.keep<<'\t'<<t.leading<<'\t'
               <<t.role<<'\t'<<t.local<<'\t'<<t.remote<<'\t'<<t.tie;
            for(auto q:t.lead)out<<'\t'<<q.l<<'\t'<<q.u;
            out<<'\t'<<queue.size()<<'\t'<<t.legal[0]<<'\t'<<t.legal[1]<<'\t'
               <<(t.first==none?-1:int(t.first))<<'\n';
        }
        check(bool(out.flush()),"trial ledger");
    }
    N quote(const Path& h)const{
        auto& t=trials[h.trial];
        auto a=t.lead[h.lead],b=rows[h.row].q;
        check(disjoint(a,b)&&middle(a)==middle(b),"illegal reply");
        return t.tie+rows[h.row].value+p.interaction(basis,{a.l,b.u})+p.interaction(basis,{b.l,a.u});
    }
    void run(){
        vector<U> direct(trials.size(),none);
        Wide initial=0;
        for(U i=0;i<trials.size();++i)if(trials[i].first!=none){
            auto& h=paths[direct[i]=trials[i].first];
            h.gain=quote(h);
            initial+=h.comparisons;
        }
        auto hidden=[&](U i){return trials[paths[i].trial].same();};
        auto headroom=[&](U i)->N{
            return paths[i].bound-paths[direct[paths[i].trial]].gain;
        };
        auto menu=options,bounds=options;
        std::stable_partition(menu.begin(),menu.end(),hidden);
        std::stable_sort(bounds.begin(),bounds.end(),[&](U a,U b){return headroom(a)>headroom(b);});
        U prospect=id(std::count_if(menu.begin(),menu.end(),hidden));
        U compressed=id(std::count_if(bounds.begin(),bounds.end(),[&](U i){return headroom(i)>0;}));
        check(prospect&&compressed,"empty quota");
        // Freeze both schedules before requesting any non-incumbent price.
        std::ofstream queue(p.root+"queue.tsv");
        queue<<"rank\tbroad\tsame\tbound\theadroom\n";
        for(U i=0;i<options.size();++i)queue<<i<<'\t'<<options[i]<<'\t'<<menu[i]<<'\t'
                                          <<bounds[i]<<'\t'<<headroom(bounds[i])<<'\n';
        check(bool(queue.flush()),"schedule receipt");
        p.counts<<"policy\tcases\tslots\tprobed\treprices\tmixed_terms\tstate_tests\tchanged_lead"
                  "\tchanged_second\timproved\tisolated\tbetween_cases\tgain\tcommon_direct"
                  "\tnew_vs_direct\tlost_direct\tcount\n";
        p.buys<<"policy\ttrial\tpath\n";
        Rights base;
        N original;
        vector<U> certified;
        auto policy=[&](string name,const vector<U>& order,U cap){
            auto chosen=direct;
            Rights bought(p.head.size()),touched(trials.size());
            bought[0]=1;
            U probes=0,leaders=0,seconds=0,improved=0;
            Wide comparisons=0;
            for(U k=0;k<cap;++k){
                U i=order.at(k);
                auto& h=paths[i];
                auto& best=chosen[h.trial];
                // Deliberately request both prices again on every arm.
                h.gain=quote(h);comparisons+=h.comparisons;
                check(h.gain<=h.bound,"unsafe upper bound");
                if(!touched[h.trial])++probes;
                touched[h.trial]=1;
                if(h.gain>paths[best].gain||(h.gain==paths[best].gain&&i<best))best=i;
            }
            if(name=="bound-positive")certified=chosen;
            if(name=="all")check(certified==chosen,"pruning changed selection");
            N isolated;
            U cases=0;
            for(U j=0;j<trials.size();++j)if(chosen[j]!=none){
                auto& t=trials[j];
                auto& h=paths[chosen[j]];
                auto& incumbent=paths[direct[j]];
                Pricer::buy(bought,t.lead[h.lead]);
                Pricer::buy(bought,rows[h.row].q);
                ++cases;
                leaders+=h.lead;
                seconds+=h.row!=incumbent.row;
                improved+=h.gain>incumbent.gain;
                isolated+=h.gain;
                p.buys<<name<<'\t'<<j<<'\t'<<chosen[j]<<'\n';
            }
            check(cases&&size_of(bought)==4*cases,"portfolio size");
            N total=p.evaluate(bought).total;
            if(name=="direct"){base=bought;original=total;}
            N common=p.evaluate(join_rights(bought,base,true)).total;
            N gain=total-basis.total;
            check(total<=p.g.total&&gain>=isolated&&common>=basis.total&&common<=original&&
                  common<=total,"portfolio count");
            p.counts<<name<<'\t'<<cases<<'\t'<<4*cases<<'\t'<<probes<<'\t'<<cap<<'\t'
                    <<2*cap<<'\t'<<comparisons<<'\t'<<leaders<<'\t'<<seconds<<'\t'<<improved<<'\t'
                    <<isolated<<'\t'<<gain-isolated<<'\t'<<gain<<'\t'<<common-basis.total<<'\t'
                    <<total-common<<'\t'<<original-common<<'\t'<<total<<'\n'<<std::flush;
        };
        policy("direct",options,0);
        policy("broad-same",options,prospect);
        policy("same",menu,prospect);
        policy("bound-same",bounds,prospect);
        policy("broad-positive",options,compressed);
        policy("same-positive",menu,compressed);
        policy("bound-positive",bounds,compressed);
        policy("all",options,id(options.size()));
        check(p.buys.flush()&&p.counts.flush(),"selection receipt");
        p.prices<<"path\ttrial\tlead\tlower\tupper\tstandalone\tbound\tgain\tstate_tests\n";
        U loose=0;
        for(U i=0;i<paths.size();++i){
            auto& h=paths[i];
            auto& d=rows[h.row];
            check(h.gain>0&&h.gain<=h.bound,"omitted path");
            loose+=h.gain<h.bound;
            p.prices<<i<<'\t'<<h.trial<<'\t'<<h.lead<<'\t'<<d.q.l<<'\t'<<d.q.u<<'\t'
                    <<d.value<<'\t'<<h.bound<<'\t'<<h.gain<<'\t'<<h.comparisons<<'\n';
        }
        std::ofstream out(p.root+"index.tsv");
        out<<"distinct_doubles\tgroups\tincidences\tdual_role\tcrossed\tcooccurring\ttied_crosses"
             "\tselected_ties\tlookups\tincidences_read\tlegality_tests\tmasses\tmass_visits"
             "\tpaths\tdirect_state_tests\tloose\tsame_cap\tpositive_cap\n"
           <<rows.size()<<'\t'<<groups<<'\t'<<links.size()<<'\t'<<std::count(roles.begin(),roles.end(),3)
           <<'\t'<<crossed<<'\t'<<supported<<'\t'<<tied<<'\t'<<trials.size()<<'\t'<<4*trials.size()
           <<'\t'<<scanned<<'\t'<<tested<<'\t'<<masses<<'\t'<<massVisits<<'\t'<<paths.size()
           <<'\t'<<initial<<'\t'<<loose<<'\t'<<prospect<<'\t'<<compressed<<'\n';
        check(out.flush()&&p.prices.flush(),"price ledger");
        // Check a strict change on the full chart, including both orders.
        std::ofstream test(p.root+"orders.tsv");
        test<<"trial\tpath\tlead_only\tsecond_only\tboth\n";
        bool done=false;
        for(U i=0;i<trials.size();++i)if(certified[i]!=direct[i]){
            for(U h:{direct[i],certified[i]}){
                auto& v=paths[h];
                auto a=trials[i].lead[v.lead],b=rows[v.row].q;
                Rights first(p.head.size());first[0]=1;
                auto second=first;
                Pricer::buy(first,a);Pricer::buy(second,b);
                N x=p.evaluate(first).total-basis.total;
                N y=p.evaluate(second).total-basis.total;
                Pricer::buy(first,b);Pricer::buy(second,a);
                N z=p.evaluate(first).total-basis.total;
                check(first==second&&x==trials[i].tie&&y==rows[v.row].value&&z==v.gain,"order check");
                test<<i<<'\t'<<h<<'\t'<<x<<'\t'<<y<<'\t'<<z<<'\n';
            }
            done=true;break;
        }
        check(done&&test.flush(),"missing independent example");
    }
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
    index.build();index.menus();index.run();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
