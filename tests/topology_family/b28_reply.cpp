// Independent B27/B28 reply replay using the same projected physical
// grammar as the full portfolio checks. No grammar is changed here.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include "b28_reply_engine.hpp"

namespace {
struct Ledger {
    string dir;
    std::ofstream cases{dir+"reply-cases.tsv"},actions{dir+"reply-actions.tsv"};
    std::ofstream costs{dir+"reply-costs.tsv"},timing{dir+"reply-time.tsv"};
    std::ofstream examples{dir+"reply-examples.tsv"},coverage{dir+"reply-cuts.tsv"};
    std::ofstream retention{dir+"reply-retained.tsv"},warm{dir+"reply-scan-time.tsv"};
    std::set<std::pair<string,string>> saved;
    explicit Ledger(string path):dir(std::move(path)){
        retention<<"panel\tcomputed\tpeak_temporary\ttied_middles\tretained\tused\tunused\tlookups"
                   "\tinvalidated\tmagnitude_bytes\n";
        warm<<"panel\tplain_scan_ns\tretain_scan_ns\treply_lookup_ns\tdiscard_ns\n";
        cases<<"panel\tmiddles\teligible_middles\tambiguous_middles\ttied_pairs\tcases\tmulti_cases\tpaths"
               "\tloose\tloose_cases\tcommon_paths\tchanged\tshared_side\tchanged_shared_side\tscalar_reuse\n";
        actions<<"panel\tequal_best\tshared_best\tequal_but_disjoint\tdifferent_first\tpositive_incomplete"
                 "\tsame_first_but_disjoint\tbound_path_errors\tbound_loss\tstrict_gain\twithdrawals"
                 "\tchecked\tempty\tdisjoint\trestored\trobust\n";
        costs<<"panel\tmethod\tquotes\tdots\tproducts\tlookups\thits\tinvalidated\tbounds\tmass_adds"
               "\tvertices\tedges\tinferred\n";
        timing<<"panel\tmethod\tcases\tpaths\tcpu_ns\n";
        examples<<"panel\ttest\tmiddle\tstates\tlead\tl\tu\tprice\tj\tv\tstandalone\tbound\tjoint\tbest"
                  "\tcommon_best\tchosen\n";
        coverage<<"panel\tspans\tstates\tplacements\tlowers\tuppers\twidth2plus\tlive_rectangles"
                  "\tdead_rectangles\n";
    }
    void record(Summary& s,const Case& c,const Vector& reference,const Vector& ceilings){
        auto old=s;
        s.audit(c,reference,ceilings);
        auto keep=[&](string reason,bool condition){
            if(!condition||!saved.emplace(s.label,reason).second)return;
            Decisions d(c,reference);
            for(U i=0;i<c.paths.size();++i){
                U side=c.side(i);
                auto [l,u]=c.b.name(c.lead[side]);
                auto [j,v]=c.b.name(c.reply(i));
                examples<<s.label<<'\t'<<reason<<'\t'<<c.b.label<<'\t'<<c.b.width()<<'\t'<<side
                        <<'\t'<<l<<'\t'<<u<<'\t'<<c.tie<<'\t'<<j<<'\t'<<v<<'\t'<<c.offers[c.paths[i]].value
                        <<'\t'<<ceilings[i]<<'\t'<<reference[i]<<'\t'<<d.best[side].contains(c.paths[i])
                        <<'\t'<<d.common.contains(c.paths[i])<<'\t'<<(d.choice==i)<<'\n';
            }
        };
        keep("disjoint",s.falseValue!=old.falseValue);
        keep("loose",s.loose!=old.loose);
        keep("changed",s.changedSide!=old.changedSide);
        keep("loss",s.misleadingBound!=old.misleadingBound);
    }
    void write(const Summary& s){
        cases<<s.label<<'\t'<<s.middles<<'\t'<<s.eligible<<'\t'<<s.ambiguous<<'\t'<<s.ties<<'\t'
             <<s.cases<<'\t'<<s.multi<<'\t'<<s.paths<<'\t'<<s.loose<<'\t'<<s.looseCases<<'\t'
             <<s.shared<<'\t'<<s.changed<<'\t'<<s.sharedSide<<'\t'<<s.changedSide<<'\t'<<s.scalar<<'\n';
        actions<<s.label<<'\t'<<s.sameValue<<'\t'<<s.action<<'\t'<<s.falseValue<<'\t'<<s.differentFirst
               <<'\t'<<s.wrongFirst<<'\t'<<s.missedAlone<<'\t'<<s.wrongBound<<'\t'<<s.misleadingBound
               <<'\t'<<s.strict<<'\t'<<s.withdrawals<<'\t'<<s.checked<<'\t'<<s.empty<<'\t'<<s.lost
               <<'\t'<<s.restored<<'\t'<<s.robust<<'\n';
        for(U i=0;i<Count;++i){
            auto& w=s.work[i];
            costs<<s.label<<'\t'<<names[i]<<'\t'<<w.quotes<<'\t'<<w.dots<<'\t'<<w.products<<'\t'<<w.lookups
                 <<'\t'<<w.hits<<'\t'<<w.drops<<'\t'<<w.bounds<<'\t'<<w.sums<<'\t'<<w.nodes<<'\t'
                 <<w.edges<<'\t'<<w.derived<<'\n';
            timing<<s.label<<'\t'<<names[i]<<'\t'<<s.cases<<'\t'<<s.paths<<'\t'<<w.elapsed<<'\n';
        }
        check(cases.flush()&&actions.flush()&&costs.flush()&&timing.flush()&&examples.flush()&&coverage.flush(),
              "reply ledger");
    }
};

struct Prior {
    std::ifstream prices,trials;
    std::map<U,U> best;
    bool enabled{};
    explicit Prior(const string& prefix){
        if(prefix.empty())return;
        enabled=true;
        prices.open(prefix+"prices.tsv");
        trials.open(prefix+"trials.tsv");
        std::ifstream input(prefix+"buys.tsv");
        string row;
        for(auto* file:{&prices,&trials,&input})check(bool(std::getline(*file,row)),"prior header");
        U t,h;
        while(input>>row>>t>>h)if(row=="all")check(best.emplace(t,h).second,"duplicate selection");
        check(input.eof()&&!best.empty(),"prior selections");
    }
    void trial(U n,const string& name,const N& price,Pair a,Pair b,bool keep,U x,U y,int first){
        if(!enabled)return;
        U i,r,flag,role,local,remote,k,nx,ny;int path;
        Pair p,q;string label;N tie;
        check(bool(trials>>i>>label>>r>>flag>>role>>local>>remote>>tie>>p.l>>p.u>>q.l>>q.u>>k>>nx>>ny>>path)
            &&i==n&&name==label&&tie==price&&p==a&&q==b&&keep==bool(r)&&x==nx&&y==ny&&path==first,
            "prior trial");
    }
    void compare(U t,U initial,const Case& c,const Vector& g,const Vector& h){
        if(!enabled)return;
        for(U i=0;i<c.paths.size();++i){
            U path,trial,side;Pair q;
            N value,bound,gain;Wide comparisons;
            check(bool(prices>>path>>trial>>side>>q.l>>q.u>>value>>bound>>gain>>comparisons)
                  &&path==initial+i&&trial==t&&side==c.side(i)&&q==c.b.name(c.reply(i))
                  &&value==c.offers[c.paths[i]].value&&bound==h[i]&&gain==g[i],"prior path");
        }
        check(best.at(t)==initial+Decisions(c,g).choice,"prior path choice");
        best.erase(t);
    }
    void finish(){
        if(!enabled)return;
        string token;
        check(!(trials>>token)&&!(prices>>token)&&trials.eof()&&prices.eof()&&best.empty(),"prior suffix");
    }
};

struct Native {
    Ledger& ledger;
    Pricer& p;
    const Snapshot& basis;
    const Graph& g=p.g;
    U middle(Pair q)const{return g.nodes[p.places[p.head[q.l]].p].span;}
    N price(Pair q)const{
        return p.single(basis,q.l)+p.single(basis,q.u)+p.interaction(basis,q);
    }
    Vector coordinates(U span,U right,bool lower)const{
        auto& m=g.spans[span];
        Vector v(m.end-m.first);
        for(U k=p.head[right];k!=none;k=p.places[k].next){
            auto pos=p.places[k];
            auto [x,y]=g.arcs[pos.j];
            if(lower){
                check(g.nodes[pos.p].span==span,"wrong lower span");
                addmul(v[pos.p-m.first],basis.in[x],basis.in[y]);
            }else{
                if(g.nodes[y].span==span)std::swap(x,y);
                check(g.nodes[x].span==span,"wrong upper span");
                addmul(v[x-m.first],basis.out[pos.p],basis.in[y]);
            }
        }
        return v;
    }
    struct Trial {
        U start,end;
        Pair a{},b{};
        N tie{};
        std::map<Pair,N> memo{};
    };
    void replay(Summary& s,Prior& prior,U t,U m,const Trial& trial,const vector<Offer>& sales,Wide& lookup)const{
        auto a=trial.a,b=trial.b;
        auto& sp=g.spans[m];
        Board board{sp.label,Vector(basis.in.begin()+sp.first,basis.in.begin()+sp.end),
                              Vector(basis.out.begin()+sp.first,basis.out.begin()+sp.end)};
        std::map<U,U> ids;
        auto get=[&](U x,bool lower){
            auto [it,fresh]=ids.try_emplace(x);
            if(fresh){
                it->second=board.add(x,lower,coordinates(m,x,lower));
                check(board.rights.back().single==p.single(basis,x),"single right");
            }
            check(board.rights[it->second].lower==lower,"inconsistent right at same middle");
            return it->second;
        };
        auto local=[&](Pair q){return Pair{get(q.l,true),get(q.u,false)};};
        vector<Offer> menu;
        for(auto& d:sales){
            if(d.q==a)continue;
            Pair q=local(d.q);
            check(board.price(q)==d.value&&p.interaction(basis,d.q)>0,"intact joint witness");
            menu.push_back({q,d.value});
        }
        auto x=local(a),y=local(b);
        Case c(board,x,y,std::move(menu));
        check(c.tie==price(a)&&c.tie==price(b)&&p.interaction(basis,a)>0&&p.interaction(basis,b)>0,
              "native lead witness");
        // Replay mixed terms against literal pairs of physical placements.
        // This reference does not use any of the vector algorithms.
        Vector truth,ceilings;
        Work unused;
        Price screen{c,unused};
        for(U i=0;i<c.paths.size();++i){
            auto [l,u]=board.name(c.lead[c.side(i)]);
            auto [j,v]=board.name(c.reply(i));
            truth.push_back(c.tie+c.offers[c.paths[i]].value+
                            p.interaction(basis,{l,v})+p.interaction(basis,{j,u}));
            ceilings.push_back(screen.bound(i));
        }
        Wide then=clock_ns();
        Vector retained(c.paths.size());
        for(U i=0;i<c.paths.size();++i){
            auto [l,u]=board.name(c.lead[c.side(i)]);
            auto [j,v]=board.name(c.reply(i));
            retained[i]=c.tie+c.offers[c.paths[i]].value+trial.memo.at({l,v})+trial.memo.at({j,u});
        }
        lookup+=clock_ns()-then;
        check(retained==truth,"stale retained product");
        prior.compare(t,id(s.paths),c,truth,ceilings);
        ledger.record(s,c,truth,ceilings);
    }
    void run(string name,string archive,int panel=-1)const{
        Prior prior(archive);
        Summary s{name};
        vector<std::pair<U,Pair>> rows;
        for(auto& d:p.packets)if(d.q.both()){
            int k=int(d.probe/500000);
            if(panel>=0&&(panel<12?k!=panel:k%3!=panel-12))continue;
            rows.emplace_back(middle(d.q),d.q);
        }
        std::sort(rows.begin(),rows.end());
        rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
        Wide computed=0,peak=0,lookup=0;
        auto scan=[&](Summary& stats,bool keep,Wide& duration){
            Wide then=clock_ns();
            vector<Trial> trials;
            for(U start=0,end;start<rows.size();start=end){
                end=start+1;
                U m=rows[start].first;
                while(end<rows.size()&&rows[end].first==m)++end;
                ++stats.middles;
                if(end==start+1)continue;
                ++stats.eligible;
                stats.ambiguous+=g.spans[m].end-g.spans[m].first>1;
                std::set<U> left,right;
                std::map<N,Pair> intact;
                vector<std::pair<Pair,N>> terms;
                auto interaction=[&](Pair q){
                    N joint=p.interaction(basis,q);
                    if(keep)terms.emplace_back(q,joint);
                    return joint;
                };
                for(U i=start;i<end;++i){
                    auto q=rows[i].second;
                    left.insert(q.l);right.insert(q.u);
                    N value=interaction(q)+p.single(basis,q.l)+p.single(basis,q.u);
                    intact.emplace(value,q);
                }
                Trial top{start,end};
                for(U l:left)for(U u:right){
                    Pair q{l,u};
                    if(std::binary_search(rows.begin()+start,rows.begin()+end,std::pair{m,q}))continue;
                    auto joint=interaction(q);
                    if(!joint)continue;
                    N value=joint+p.single(basis,l)+p.single(basis,u);
                    auto it=intact.find(value);
                    if(it==intact.end())continue;
                    ++stats.ties;
                    if(value>top.tie){top.a=it->second;top.b=q;top.tie=value;}
                }
                if(keep){computed+=terms.size();peak=std::max<Wide>(peak,terms.size());}
                if(!top.tie)continue;
                // Keep just the mixed products needed by legal reply candidates
                // until the price-ordered reservation pass. A zero is a value.
                if(keep){
                    for(U i=start;i<end;++i){
                        auto q=rows[i].second;
                        if(q!=top.a)for(auto lead:{top.a,top.b})if(disjoint(q,lead)){
                            top.memo.try_emplace(Pair{lead.l,q.u},-1);
                            top.memo.try_emplace(Pair{q.l,lead.u},-1);
                        }
                    }
                    for(auto& [q,value]:terms){
                        auto it=top.memo.find(q);
                        if(it!=top.memo.end())it->second=std::move(value);
                    }
                }
                trials.push_back(std::move(top));
            }
            std::sort(trials.begin(),trials.end(),[](auto& a,auto& b){
                return a.tie!=b.tie?a.tie>b.tie:a.start<b.start;
            });
            duration=clock_ns()-then;
            return trials;
        };
        Summary plain{name};
        Wide warmTime=0,coldTime=0,kept=0,used=0,magnitude=0;
        vector<Trial> trials,reference;
        if(rows.size()%2)trials=scan(s,true,warmTime);
        reference=scan(plain,false,coldTime);
        if(rows.size()%2==0)trials=scan(s,true,warmTime);
        check(trials.size()==reference.size()&&s.ties==plain.ties,"retention changed trial count");
        for(U n=0;n<trials.size();++n){
            auto& x=trials[n];auto& y=reference[n];
            check(x.start==y.start&&x.end==y.end&&x.a==y.a&&x.b==y.b&&x.tie==y.tie,"retention changed lead");
            kept+=x.memo.size();
            for(auto& [q,v]:x.memo){
                check(v>=0,"missing cached contact");
                if(v)magnitude+=(mpz_sizeinbase(v.get_mpz_t(),2)+7)/8;
            }
        }
        reference.clear();
        Rights occupied(p.head.size());
        for(U n=0;n<trials.size();++n){
            auto& t=trials[n];
            U m=rows[t.start].first,x=0,y=0;
            bool available=true;
            for(U i=t.start;i<t.end;++i){
                auto q=rows[i].second;
                if(occupied[q.l]||occupied[q.u])available=false;
                if(q!=t.a){x+=disjoint(q,t.a);y+=disjoint(q,t.b);}
            }
            prior.trial(n,g.spans[m].label,t.tie,t.a,t.b,available,x,y,available&&x&&y?int(s.paths):-1);
            if(!available)continue;
            vector<Offer> sales;
            for(U i=t.start;i<t.end;++i){
                auto q=rows[i].second;
                occupied[q.l]=occupied[q.u]=1;
                if(x&&y)sales.push_back({q,price(q)});
            }
            if(x&&y){
                used+=t.memo.size();
                replay(s,prior,n,m,t,sales,lookup);
            }
        }
        prior.finish();
        check(used==s.work[Endpoint].dots,"incomplete endpoint hits");
        ledger.retention<<name<<'\t'<<computed<<'\t'<<peak<<'\t'<<trials.size()<<'\t'<<kept
                        <<'\t'<<used<<'\t'<<kept-used<<'\t'<<2*s.paths<<'\t'<<kept<<'\t'<<magnitude<<'\n';
        Wide then=clock_ns();
        for(auto& t:trials)t.memo.clear();
        Wide discard=clock_ns()-then;
        ledger.warm<<name<<'\t'<<coldTime<<'\t'<<warmTime<<'\t'<<lookup<<'\t'<<discard<<'\n';
        check(ledger.retention.flush()&&ledger.warm.flush(),"retention ledger");
        ledger.write(s);
    }
};
}
#include "b28_reply_controls.hpp"

namespace {
void campaign(Ledger& ledger,string prefix,string dir,string oldTotal,string total,string scratch,Transfer::Cells& cells){
    Graph g;
    g.read(dir+"full/restricted.tsv",N(total));
    g.reverse();
    challenge(ledger,g,prefix,cells);
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    Rights empty(p.head.size());empty[0]=1;
    auto basis=p.evaluate(empty,true);
    check(basis.total==N(oldTotal),"projected total");
    Native experiment{ledger,p,basis};
    experiment.run(prefix,dir+"roles/");
    if(prefix=="B28"){
        for(int i=0;i<15;++i){
            string panel=i<12?std::to_string(i/3):"pool";
            experiment.run(panel+"-"+"PYR"[i%3],"",i);
        }
    }
}
}
int main(int argc,char** argv)try{
    check(argc==10,"FOUNDER B27/ B28/ B26_COUNT B27_COUNT B28_COUNT TMP27/ TMP28/ OUTPUT/");
    Ledger ledger(argv[9]);
    small(ledger,argv[1]);
    Transfer transfer;
    campaign(ledger,"B27",argv[2],argv[4],argv[5],argv[7],transfer.before);
    campaign(ledger,"B28",argv[3],argv[5],argv[6],argv[8],transfer.after);
    transfer.write(argv[9]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
