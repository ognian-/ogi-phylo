#pragma once
namespace {
struct Audit {
    string phase,root;
    std::ofstream flow{root+"flow.tsv"},work{root+"work.tsv"},price{root+"prices.tsv"},
                  menu{root+"menus.tsv"},transfer{root+"transfer.tsv"},measure{root+"time.tsv"},
                  receipts{root+"decisions.tsv"},build{root+"build.tsv"},ties{root+"ties.tsv"};
    explicit Audit(string name,string path):phase(std::move(name)),root(std::move(path)){
        flow<<"stage\tfrom\tsubmitted\tadded\tedges\trights\tactive\tchanged_inside\tchanged_outside\told\tnew\n";
        work<<"stage\tmethod\tread_up\tinside\tseeds\tread_down\toutside\n";
        price<<"stage\tpanel\tmethod\tinput_checks\tterms\troles\trole_reuse\tremoved\trecomputed"
               "\tsingles\tdots\tcells\tprice_reuse\n";
        menu<<"stage\tpanel\tmarkets\tactive\toffers\tcontacts\tpositive\ttied_markets\tlead_ties"
              "\taccepted\tcases\tpaths\tbest_paths\tjoint_ties\tshared_best\tstrict\n";
        transfer<<"stage\tpanel\tretained\tboth_positive\tnew_positive\tchanged_h\tchanged_price"
                  "\tunchanged\tscaled\trefresh\tmenu_change\tvacant\tratio_tests"
                  "\tties_changed\tbest_set_changed\tordered_changed\tstrict_loss\treservation_changed\n";
        measure<<"stage\tpart\tmethod\tcpu_ns\n";
        receipts<<"stage\tpanel\tmarket\tmiddle\tmode\treserved\tlead0\tlead1\tlower\tupper"
                  "\tordered\tchosen\tmaxima\tsecond0\tsecond1\tpaths\n";
        build<<"states\tarcs\tplacements\tpermissions\tfirst_grants\tindex_bytes\n";
        ties<<"stage\tpanel\tmarket\tmiddle\tretained\tleads\n";
    }
    void timing(const string& label,const string& part,const string& method,Wide ns){
        measure<<label<<'\t'<<part<<'\t'<<method<<'\t'<<ns<<'\n';
    }
    void count(const string& label,const string& name,const Work& w){
        work<<label<<'\t'<<name<<'\t'<<w.reads<<'\t'<<w.inside<<'\t'<<w.seeds<<'\t'<<w.out_reads<<'\t'<<w.outside<<'\n';
        timing(label,"counts",name,w.elapsed);
    }
    void costs(const string& label,const string& panel,const string& method,const Charges& w,const Reuse& r){
        price<<label<<'\t'<<panel<<'\t'<<method<<'\t'<<w.probes<<'\t'<<w.terms<<'\t'<<w.mass<<'\t'<<w.reused
             <<'\t'<<w.dropped<<'\t'<<w.misses<<'\t'<<w.singles<<'\t'<<w.joints<<'\t'<<w.cells<<'\t'<<w.hits<<'\n';
        timing(label,panel,method+"-prices",w.elapsed);
        timing(label,panel,method+"-choose",r.elapsed);
    }
    void flush(){
        check(flow.flush()&&work.flush()&&price.flush()&&menu.flush()&&transfer.flush()&&measure.flush()&&
              receipts.flush()&&build.flush()&&ties.flush(),"ledger write");
    }
};

struct Totals {
    Wide active{},offers{},contacts{},positive{},tied{},leadTies{},accepted{},cases{},paths{},best{},multiple{},shared{},strict{};
    Wide held{},live{},newLive{},changed{},repriced{},tiesChanged{},bestChanged{},orderChanged{},lost{},reservation{};
};

using Choice=std::array<U,4>; // selected prefix pair, side and ordered second
struct Actions {
    std::set<Choice> best,first;
    explicit Actions(const Decision& d){
        for(auto& q:d.trials)if(q.balanced()){
            auto key=[&](auto w){return Choice{q.lead[0],q.lead[1],w.first,w.second};};
            first.insert(key(q.winners.front()));
            for(auto w:q.winners)best.insert(key(w));
        }
    }
};

string names(const Market& m,U q){
    auto [x,y]=m.name(q);
    return std::to_string(x)+","+std::to_string(y);
}
string names(const Market& m,const vector<U>& ids){
    string out;
    for(U q:ids){if(!out.empty())out+='|';out+=names(m,q);}
    return out;
}

// Also replay the original native lead, reply order, price and winning path
// records at the empty prefix, where the experiments have the same menu.
void prior_ledger(const string& src,const Graph& g,const Markets& list,const Evaluated& book){
    std::ifstream trials(src+"roles/trials.tsv"),prices(src+"roles/prices.tsv"),buys(src+"roles/buys.tsv");
    string row;
    std::getline(trials,row);std::getline(prices,row);std::getline(buys,row);
    std::map<U,U> best;
    U rank,path;
    while(buys>>row>>rank>>path)if(row=="all")check(best.emplace(rank,path).second,"duplicate buy");
    check(buys.eof()&&!best.empty(),"native purchases");
    U serial=0;
    for(U n=0;n<book.order.size();++n){
        U i=book.order[n];
        auto& m=list[i];auto& r=book.actions[i]->trials.front();auto& t=book.values[i];
        U index,kept,flag,role,x,y,k,lo,hi;Pair a,b;
        N tie;
        string label;
        int first;
        check(bool(trials>>index>>label>>kept>>flag>>role>>x>>y>>tie>>a.l>>a.u>>b.l>>b.u>>k>>lo>>hi>>first),
              "short trial record");
        bool used=book.reserved[i]&&r.balanced();
        check(index==n&&label==g.spans[m.m].label&&kept==book.reserved[i]&&tie==t.price[r.lead[0]]
              &&m.name(r.lead[0])==a&&m.name(r.lead[1])==b&&lo==r.legal[0].size()&&hi==r.legal[1].size()&&
              first==(used?int(serial):-1),"initial native menu");
        if(!used)continue;
        for(U j:{0u,1u})for(U q:r.legal[j]){
            U id,trial,side;
            N value,bound,total;
            Pair offer;
            Wide comparisons;
            check(bool(prices>>id>>trial>>side>>offer.l>>offer.u>>value>>bound>>total>>comparisons)
                  &&id==serial&&trial==n&&side==j&&offer==m.name(q)&&value==t.price[q]&&
                  total==joint(m,t,r.lead[j],q),"native path");
            if(std::pair{j,q}==r.winners.front()){
                check(best.at(n)==id,"native winner");
                best.erase(n);
            }
            ++serial;
        }
    }
    check(best.empty()&&!(trials>>row)&&!(prices>>row)&&trials.eof()&&prices.eof(),"trailing native decisions");
}

void audit(Audit& log,const string& stage,const Graph& g,const Markets& list,const Evaluated& book,
           const Evaluated* previous,const Reuse& reuse){
    Totals c;
    auto panel=list.at(0).panel;
    string tag=labels[panel];
    for(U i=0;i<list.size();++i){
        auto& m=list[i];auto& t=book.values[i];auto& d=*book.actions[i];
        if(panel==Live&&previous)c.reservation+=book.reserved[i]!=previous->reserved[i];
        if(!t.live())continue;
        ++c.active;c.offers+=t.offers.size();c.tied+=!d.ties.empty();c.leadTies+=d.ties.size();
        for(U q=0;q<m.cells();++q)if(t.enabled[m.low(q)]&&t.enabled[m.high(q)]){
            ++c.contacts;c.positive+=t.contact[q]>0;
            if(previous){
                auto& old=previous->values[i];
                check(old.enabled.at(m.low(q))&&old.enabled.at(m.high(q)),"new contact");
                ++c.held;c.live+=old.contact[q]>0;
                check(old.contact[q]<=t.contact[q]&&old.price[q]<=t.price[q],"nonmonotone weight");
                c.newLive+=!old.contact[q]&&t.contact[q]>0;
                c.changed+=old.contact[q]!=t.contact[q];c.repriced+=old.price[q]!=t.price[q];
            }
        }
        Reason reason=Changed;
        if(previous){
            Reuse dummy;
            auto& earlier=previous->values[i];
            reason=reusable(earlier,t,dummy);
            auto& last=*previous->actions[i];
            if(reason==Unchanged||reason==Scale)check(last==d,"invalid reuse");
            if(reason!=Menu){
                c.tiesChanged+=d.ties!=last.ties;
                Actions a(last),b(d);
                c.bestChanged+=a.best!=b.best;c.orderChanged+=a.first!=b.first;
                bool worse=false;
                for(auto& r:d.trials)if(r.balanced()){
                    for(auto w:a.first)if(w[0]==r.lead[0]&&w[1]==r.lead[1]){
                        auto [side,best]=r.winners.front();
                        worse|=joint(m,t,r.lead[w[2]],w[3])<joint(m,t,r.lead[side],best);
                    }
                }
                c.lost+=worse;
            }
        }
        bool admitted=panel!=Live||book.reserved[i];
        if(!d.ties.empty()){
            log.ties<<stage<<'\t'<<tag<<'\t'<<i<<'\t'<<g.spans[m.m].label<<'\t'<<admitted<<'\t';
            bool delimiter=false;
            for(auto [a,b]:d.ties){
                if(delimiter)log.ties<<'|';
                log.ties<<names(m,a)<<'/'<<names(m,b);
                delimiter=true;
            }
            log.ties<<'\n';
        }
        for(auto& r:d.trials){
            c.accepted+=admitted;
            // Direct cut recount independent of the two-mixed-term formula.
            // Recompute all tie sets, including ties on unreserved menus.
            std::set<std::pair<U,U>> winners;
            N maximum=0;
            for(U side:{0u,1u}){
                N top=0;
                vector<U> best;
                for(U q:r.legal[side]){
                    N gain=recount(m,t,r.lead[side],q);
                    check(gain==joint(m,t,r.lead[side],q),"joint price");
                    if(gain>top){top=gain;best.clear();}
                    if(gain==top)best.push_back(q);
                    if(gain>maximum){maximum=gain;winners.clear();}
                    if(gain==maximum)winners.emplace(side,q);
                }
                check(best==r.best[side],"reply tie");
            }
            check(winners==std::set<std::pair<U,U>>(r.winners.begin(),r.winners.end()),"winner set");
            if(!r.balanced())continue;
            U paths=id(r.legal[0].size()+r.legal[1].size());
            auto [side,q]=r.winners.front();
            if(admitted){
                ++c.cases;c.paths+=paths;c.best+=r.winners.size();c.multiple+=r.winners.size()>1;
                c.shared+=std::any_of(r.best[0].begin(),r.best[0].end(),[&](U x){
                    return std::find(r.best[1].begin(),r.best[1].end(),x)!=r.best[1].end();
                });
                c.strict+=maximum>joint(m,t,r.lead[0],r.legal[0].front());
            }
            auto chosen=m.name(q);
            log.receipts<<stage<<'\t'<<tag<<'\t'<<i<<'\t'<<g.spans[m.m].label<<'\t'<<reason<<'\t'
                        <<admitted<<'\t'<<names(m,r.lead[0])<<'\t'<<names(m,r.lead[1])<<'\t'
                        <<chosen.l<<'\t'<<chosen.u<<'\t'<<side<<'\t'<<maximum<<'\t'<<r.winners.size()
                        <<'\t'<<names(m,r.best[0])<<'\t'<<names(m,r.best[1])<<'\t'<<paths<<'\n';
        }
    }
    log.menu<<stage<<'\t'<<tag<<'\t'<<list.size()<<'\t'<<c.active<<'\t'<<c.offers<<'\t'<<c.contacts<<'\t'
            <<c.positive<<'\t'<<c.tied<<'\t'<<c.leadTies<<'\t'<<c.accepted<<'\t'<<c.cases<<'\t'<<c.paths
            <<'\t'<<c.best<<'\t'<<c.multiple<<'\t'<<c.shared<<'\t'<<c.strict<<'\n';
    if(previous){
        log.transfer<<stage<<'\t'<<tag<<'\t'<<c.held<<'\t'<<c.live<<'\t'<<c.newLive<<'\t'<<c.changed<<'\t'<<c.repriced;
        for(auto value:reuse.reasons)log.transfer<<'\t'<<value;
        log.transfer<<'\t'<<reuse.tests<<'\t'<<c.tiesChanged<<'\t'<<c.bestChanged<<'\t'<<c.orderChanged<<'\t'
                    <<c.lost<<'\t'<<c.reservation<<'\n';
    }
}
}
