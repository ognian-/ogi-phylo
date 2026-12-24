// Fixed prior controls and additional, disjoint dense ambiguous menus.
#pragma once
namespace {
constexpr U Dense31=Panels, NPanels31=Panels+1;
string panel31(U j){return j==Dense31?"dense":panelName(j);}
string audit31(U j,const string& name){return j==Dense31?"dense."+name:auditName(j,name);}

struct Menus31 {
    Boards fixed;
    Markets dense;
    const Markets& operator[](U j)const{return j==Dense31?dense:fixed[j];}
    void build(const string& historical,const string& excluded,const string& out){
        std::ofstream catalog(out+"catalog.tsv"),extra(out+"dense.tsv");
        fixed.build(historical,catalog);
        auto& g=fixed.original.g;
        auto& old=fixed.original.start;
        using Contact=Catalogue::Contact;
        struct Gather {
            vector<Contact> sides[2];
            std::set<U> reserved;
            std::set<Wide> prior;
        };
        std::map<U,Gather> stock;
        vector<Gather*> refs(g.spans.size());
        for(U j:{U(Cuts),Extra})for(auto& m:fixed[j]){
            auto& at=stock[m.m];refs[m.m]=&at;
            for(auto& slot:m.slots)at.reserved.insert(slot.name);
        }
        // Numeric slot IDs on the previous chart are not transferable.
        if(!excluded.empty())for(auto file:{"catalog.tsv","dense.tsv"}){
            std::ifstream input(excluded+file);
            string row;
            check(bool(std::getline(input,row)),"prior menu");
            while(std::getline(input,row)){
                string panel,middle,side,parent,left;
                U name,n;
                check(bool(std::istringstream(row)>>panel>>middle>>side>>name>>parent>>left>>n),
                      "short old menu row");
                auto at=refs[fixed.original.span(mask(middle))];
                if(at)at->prior.insert(edge(fixed.original.span(mask(parent)),fixed.original.span(mask(left))));
            }
        }
        for(U parent=0;parent<g.nodes.size();++parent){
            const auto& node=g.nodes[parent];
            for(U j=node.start;j<node.stop;++j)if(old.active[j]){
                auto [x,y]=g.arcs[j];
                U l=g.nodes[x].span,r=g.nodes[y].span;
                if(refs[node.span])refs[node.span]->sides[0].push_back({node.span,l,x,y,parent,j});
                if(refs[l])refs[l]->sides[1].push_back({node.span,l,parent,y,x,j});
                if(refs[r])refs[r]->sides[1].push_back({node.span,l,parent,x,y,j});
            }
        }
        extra<<"panel\tmiddle\tside\tname\tparent\tleft\tplacements\n";
        for(auto& [middle,at]:stock){
            Market market(Cuts,middle,g);
            U ordinal=0;
            for(U side:{0u,1u}){
                auto& records=at.sides[side];
                std::sort(records.begin(),records.end());
                U selected=0;
                for(U k=0,end;k<records.size();k=end){
                    auto& a=records[k];
                    end=k+1;
                    while(end<records.size()&&a.parent==records[end].parent&&a.left==records[end].left)++end;
                    bool witnessed=false;
                    auto& s=old.count;
                    for(U i=k;i<end;++i){
                        auto& q=records[i];
                        if(s.in[q.y]&&(side?s.out[q.x]:s.in[q.x])&&(side?s.in[q.state]:s.out[q.state])){
                            witnessed=true;break;
                        }
                    }
                    if(!witnessed)continue;
                    U name=ordinal++;
                    if(selected==12||at.reserved.contains(name)||at.prior.contains(edge(a.parent,a.left)))continue;
                    Slot slot{name};
                    for(U i=k;i<end;++i){
                        auto& q=records[i];
                        slot.terms.push_back({q.x,q.y,q.state-market.begin,q.arc});
                    }
                    market.slots.push_back(std::move(slot));++selected;
                }
                if(!side)market.nlower=market.total();
            }
            if(market.nlower<8||market.upper()<8)continue;
            for(U i=0;i<market.total();++i){
                auto& slot=market.slots[i];
                auto& q=slot.terms.at(0);
                U parent=g.nodes[i<market.nlower?market.begin+q.s:q.x].span;
                U left=g.nodes[g.arcs[q.j].x].span;
                for(auto& term:slot.terms)
                    check(g.nodes[i<market.nlower?market.begin+term.s:term.x].span==parent&&
                          g.nodes[g.arcs[term.j].x].span==left,"mixed dense role");
                extra<<"dense\t"<<g.spans[middle].label<<'\t'<<(i<market.nlower?"lower":"upper")
                     <<'\t'<<slot.name<<'\t'<<g.spans[parent].label<<'\t'<<g.spans[left].label
                     <<'\t'<<slot.terms.size()<<'\n';
            }
            dense.push_back(std::move(market));
            if(dense.size()==24)break;
        }
        check(bool(extra.flush())&&!dense.empty(),"empty dense menus");
    }
};

struct Small31 {
    std::array<vector<U>,4> first,rights;
    Small31(const Pricer& p,const string& dir){
        std::ifstream input(dir+"draws.tsv");
        string row;
        std::getline(input,row);
        std::array<U,4> end;
        U last=0;
        for(U j=0;j<4;++j){
            U index,seed,arm,offset,n;
            check(bool(std::getline(input,row))&&bool(std::istringstream(row)>>index>>seed>>arm>>offset>>n)
                  &&index==j&&offset==last,"stream order");
            end[j]=last+=n;
        }
        U j=0;
        Rights seen(p.head.size());
        for(auto& d:p.packets){
            while(j<4&&d.probe>=end[j])++j;
            if(j==4)break;
            if(d.q.both()&&first[j].empty())first[j]={d.q.l,d.q.u};
            for(U x:{d.q.l,d.q.u})if(x&&seen[x]!=j+1&&rights[j].size()<2048){
                rights[j].push_back(x);seen[x]=j+1;
            }
        }
        for(U k=0;k<4;++k)check(first[k].size()==2&&rights[k].size()==2048,"short development stream");
    }
};
}
