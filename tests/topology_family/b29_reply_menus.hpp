// Named permissions are local to a chart. A physical placement always
// carries its actual middle state and both count inputs.
#pragma once
namespace {
enum Panel { Past,Cuts,Live,PanelCount };
constexpr const char* labels[]={"historical","ambiguous","unpaid"};
struct Term {
    U x,y,s,j; // L uses I(x)I(y) and U uses O(x)I(y)
};
struct Slot {
    U name;
    vector<Term> terms{};
};
struct Market {
    Panel panel;
    U m,begin,width;
    vector<Slot> slots;
    U nlower{};
    vector<U> offers;
    U original[2]{none,none};
    Market(Panel p,U m_,const Graph& g):panel(p),m(m_),begin(g.spans[m].first),width(g.spans[m].end-begin){}
    U total()const{return id(slots.size());}
    U upper()const{return total()-nlower;}
    U cells()const{return id(size_t(nlower)*upper());}
    U cell(U l,U u)const{return l*upper()+u-nlower;}
    U low(U q)const{return q/upper();}
    U high(U q)const{return nlower+q%upper();}
    Pair name(U q)const{return {slots[low(q)].name,slots[high(q)].name};}
    bool apart(U a,U b)const{return low(a)!=low(b)&&high(a)!=high(b);}
    U mixed(U a,U b)const{return cell(low(a),high(b));}
    void initialize(const vector<Pair>& intact,const Pair* leads=nullptr){
        std::set<U> left,right;
        for(auto q:intact){left.insert(q.l);right.insert(q.u);}
        if(leads)for(U i:{0u,1u}){left.insert(leads[i].l);right.insert(leads[i].u);}
        std::map<U,U> ix;
        for(U x:left){ix[x]=total();slots.push_back({x});}
        nlower=total();
        for(U x:right){check(!ix.contains(x),"duplicate side");ix[x]=total();slots.push_back({x});}
        for(auto q:intact)offers.push_back(cell(ix.at(q.l),ix.at(q.u)));
        std::sort(offers.begin(),offers.end());
        check(std::adjacent_find(offers.begin(),offers.end())==offers.end(),"duplicate offer");
        if(leads)for(U i:{0u,1u})original[i]=cell(ix.at(leads[i].l),ix.at(leads[i].u));
    }
    void attach(U role,const Graph& g,U p,U j){
        auto [x,y]=g.arcs[j];
        U state=p;
        if(role<nlower){
            check(g.nodes[p].span==m,"wrong lower span");
        }else{
            if(g.nodes[y].span==m)std::swap(x,y);
            state=x;
            x=p;
        }
        check(g.nodes[state].span==m,"wrong middle");
        slots[role].terms.push_back({x,y,state-begin,j});
    }
};

struct Catalogue {
    const Pricer& p;
    const Graph& g=p.g;
    const Epoch& start;
    std::array<vector<Market>,PanelCount> menus{};
    std::array<Wide,PanelCount> elapsed{};
    U span(const Mask& key)const{
        auto it=std::lower_bound(g.spans.begin(),g.spans.end(),key,[](auto& a,auto& b){return a.m<b;});
        check(it!=g.spans.end()&&it->m==key,"absent inherited span");
        return id(it-g.spans.begin());
    }
    void historical(const string& prior){
        // Read old IDs only as addresses in the old claim file. Translate
        // every right by the literal split before looking up new placements.
        struct Sample {Mask middle;Pair leads[2];std::set<Pair> sales;U first,x,y;};
        std::map<U,Sample> samples;
        std::ifstream records(prior+"roles/trials.tsv");
        string row;
        std::getline(records,row);
        while(samples.size()<773&&std::getline(records,row)){
            std::istringstream input(row);
            U n,keep,a,b,c,d,tests;
            string label,price;
            Sample s;
            int first;
            check(bool(input>>n>>label>>keep>>a>>b>>c>>d>>price>>s.leads[0].l>>s.leads[0].u
                 >>s.leads[1].l>>s.leads[1].u>>tests>>s.x>>s.y>>first),"old lead");
            if(first<0)continue;
            s.first=U(first);s.middle=mask(label);
            check(samples.emplace(n,std::move(s)).second,"duplicate trial");
        }
        check(samples.size()==773,"short historical sample");
        std::ifstream prices(prior+"roles/prices.tsv");
        std::getline(prices,row);
        U serial=0;
        for(auto& [n,s]:samples){
            check(serial==s.first,"archived reply start");
            for(U k=0;k<s.x+s.y;++k){
                U i,t,j;Pair q;
                check(bool(std::getline(prices,row))&&bool(std::istringstream(row)>>i>>t>>j>>q.l>>q.u)
                      &&i==serial++&&t==n&&j==(k>=s.x),"archived reply order");
                s.sales.insert(q);
            }
        }
        vector<U> names;
        for(auto& [n,s]:samples){
            Market market(Past,span(s.middle),g);
            market.initialize(vector<Pair>(s.sales.begin(),s.sales.end()),s.leads);
            for(auto& role:market.slots)names.push_back(role.name);
            for(U i:{0u,1u})check(std::count_if(market.offers.begin(),market.offers.end(),
                [&](U q){return market.apart(market.original[i],q);})==(i?s.y:s.x),"old menu changed");
            menus[Past].push_back(std::move(market));
        }
        std::sort(names.begin(),names.end());
        check(std::adjacent_find(names.begin(),names.end())==names.end(),"unreserved historical rights");
        std::map<U,Wide> byID;
        std::ifstream input(prior+"claims.tsv");
        std::getline(input,row);check(row=="parent\tleft\tright","historical claims");
        U line=0;
        for(U wanted:names){
            while(line<wanted){check(bool(std::getline(input,row)),"short prior list");++line;}
            const char *q=row.data(),*e=q+row.size();
            U parent=span(mask(field(q,e)));
            U left=span(mask(field(q,e)));
            byID[wanted]=edge(parent,left);
        }
        std::unordered_map<Wide,std::pair<U,U>> index;
        Rights required(g.spans.size());
        for(U i=0;i<menus[Past].size();++i){
            auto& market=menus[Past][i];
            for(U j=0;j<market.total();++j){
                Wide key=byID.at(market.slots[j].name);
                check(index.emplace(key,std::pair{i,j}).second,"duplicate named contact");
                required[key>>32]=1;
            }
        }
        for(U parent=0;parent<g.nodes.size();++parent){
            auto& v=g.nodes[parent];
            if(!required[v.span])continue;
            for(U j=v.start;j<v.stop;++j){
                auto it=index.find(edge(v.span,g.nodes[g.arcs[j].x].span));
                if(it==index.end())continue;
                auto [i,r]=it->second;
                check(start.active[j],"unpaid historical offer");
                menus[Past][i].attach(r,g,parent,j);
            }
        }
    }

    struct Contact {
        U parent,left,x,y,state,arc;
        auto operator<=>(const Contact&)const=default;
    };
    void ambiguous(){
        struct Sides {vector<Contact> lower,upper;};
        std::map<U,Sides> cuts;
        vector<Sides*> index(g.spans.size());
        for(U i=0;i<g.spans.size();++i){
            auto& s=g.spans[i];
            if(s.end-s.first<2)continue;
            U live=0;
            for(U j=s.first;j<s.end;++j)live+=start.count.in[j]&&start.count.out[j];
            if(live>=2)index[i]=&cuts[i];
        }
        // All inherited named splits. Keep placements that may acquire
        // positive mass later, even if they have zero current support.
        for(U parent=0;parent<g.nodes.size();++parent){
            auto& n=g.nodes[parent];
            for(U j=n.start;j<n.stop;++j)if(start.active[j]){
                auto [x,y]=g.arcs[j];
                U l=g.nodes[x].span,u=g.nodes[y].span;
                if(index[n.span])index[n.span]->lower.push_back({n.span,l,x,y,parent,j});
                if(index[l])index[l]->upper.push_back({n.span,l,parent,y,x,j});
                if(index[u])index[u]->upper.push_back({n.span,l,parent,x,y,j});
            }
        }
        for(auto& [m,data]:cuts){
            Market board(Cuts,m,g);
            U ordinal=0;
            for(bool lower:{true,false}){
                auto& rows=lower?data.lower:data.upper;
                std::sort(rows.begin(),rows.end());
                vector<Slot> first,rest;
                std::set<std::pair<Rights,Rights>> seen;
                for(U i=0,end;i<rows.size();i=end){
                    auto a=rows[i];
                    end=i+1;
                    while(end<rows.size()&&rows[end].parent==a.parent&&rows[end].left==a.left)++end;
                    Rights support(board.width),unit(board.width);
                    std::pair<U,U> witness{none,none};
                    for(U k=i;k<end;++k){
                        auto& q=rows[k];
                        auto& old=start.count;
                        if(!(lower?old.in[q.x]:old.out[q.x])||!old.in[q.y]||
                           !(lower?old.out[q.state]:old.in[q.state]))continue;
                        if(witness.first==none)witness={q.x,q.y};
                        support[q.state-board.begin]=1;
                        if(witness==std::pair{q.x,q.y})unit[q.state-board.begin]=1;
                    }
                    if(witness.first==none)continue;
                    auto& list=seen.emplace(support,unit).second?first:rest;
                    if(list.size()<6){
                        Slot r{ordinal};
                        for(U k=i;k<end;++k){
                            auto& q=rows[k];
                            r.terms.push_back({q.x,q.y,q.state-board.begin,q.arc});
                        }
                        list.push_back(std::move(r));
                    }
                    ++ordinal;
                }
                U count=0;
                for(auto* list:{&first,&rest})for(auto& r:*list)if(count<6){
                    ++count;board.slots.push_back(std::move(r));
                }
                if(lower)board.nlower=count;
            }
            check(board.nlower&&board.upper(),"empty ambiguous cut");
            menus[Cuts].push_back(std::move(board));
        }
    }
    void live(){
        vector<std::pair<U,Pair>> rows;
        for(auto& d:p.packets)if(d.q.both()){
            U m=g.nodes[p.places[p.head[d.q.l]].p].span;
            rows.emplace_back(m,d.q);
        }
        std::sort(rows.begin(),rows.end());
        rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
        for(U i=0,end;i<rows.size();i=end){
            U m=rows[i].first;
            end=i+1;
            while(end<rows.size()&&rows[end].first==m)++end;
            if(end==i+1)continue;
            vector<Pair> sales;
            for(U k=i;k<end;++k)sales.push_back(rows[k].second);
            Market market(Live,m,g);
            market.initialize(sales);
            for(U r=0;r<market.total();++r)
                for(U k=p.head[market.slots[r].name];k!=none;k=p.places[k].next){
                    auto w=p.places[k];
                    market.attach(r,g,w.p,w.j);
                }
            menus[Live].push_back(std::move(market));
        }
    }
    void build(const string& previous){
        Wide tick=clock_ns();historical(previous);elapsed[Past]=clock_ns()-tick;
        tick=clock_ns();ambiguous();elapsed[Cuts]=clock_ns()-tick;
        tick=clock_ns();live();elapsed[Live]=clock_ns()-tick;
        for(auto& panel:menus)for(auto& m:panel)for(auto& r:m.slots)
            check(!r.terms.empty(),"missing physical witness");
    }
};
}
