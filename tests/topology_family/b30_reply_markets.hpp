// Second ambiguous test. Its rights have no overlap with the original
// B29 menu at the same middle. All physical placements remain attached.
#pragma once
namespace {
constexpr U Extra=PanelCount;
constexpr U Panels=Extra+1;
string panelName(U k){return k==Extra?"heldout":labels[k];}
// Older audit files use three fixed panel labels. Prefix the extra branch
// in these files only. The reader decodes both axes before comparison.
string auditName(U k,const string& name){return k==Extra?"heldout."+name:name;}

struct Boards {
    Catalogue original;
    Markets extra;
    const Markets& operator[](U panel)const{
        return panel==Extra?extra:original.menus[panel];
    }
    void build(const string& prior,std::ofstream& catalog){
        original.build(prior);
        auto& g=original.g;
        auto& old=original.start;
        using Contact=Catalogue::Contact;
        struct Incident {vector<Contact> lower,upper;};
        std::map<U,Incident> selected;
        vector<Incident*> index(g.spans.size());
        for(auto& market:original.menus[Cuts])index[market.m]=&selected[market.m];
        for(U parent=0;parent<g.nodes.size();++parent){
            auto& node=g.nodes[parent];
            for(U j=node.start;j<node.stop;++j)if(old.active[j]){
                auto [x,y]=g.arcs[j];
                U l=g.nodes[x].span,u=g.nodes[y].span;
                if(index[node.span])index[node.span]->lower.push_back({node.span,l,x,y,parent,j});
                if(index[l])index[l]->upper.push_back({node.span,l,parent,y,x,j});
                if(index[u])index[u]->upper.push_back({node.span,l,parent,x,y,j});
            }
        }
        for(auto& priorMenu:original.menus[Cuts]){
            auto m=priorMenu.m;
            auto& data=selected.at(m);
            Market next(Cuts,m,g);
            std::set<U> withheld;
            for(auto& r:priorMenu.slots)withheld.insert(r.name);
            U ordinal=0;
            for(bool lower:{true,false}){
                auto& rows=lower?data.lower:data.upper;
                std::sort(rows.begin(),rows.end());
                vector<std::array<U,3>> choices;
                for(U i=0,end;i<rows.size();i=end){
                    auto a=rows[i];
                    end=i+1;
                    while(end<rows.size()&&rows[end].parent==a.parent&&rows[end].left==a.left)++end;
                    bool available=false;
                    for(U k=i;k<end;++k){
                        auto& q=rows[k];
                        if((lower?old.count.in[q.x]:old.count.out[q.x])&&old.count.in[q.y]&&
                           (lower?old.count.out[q.state]:old.count.in[q.state])){
                            available=true;
                            break;
                        }
                    }
                    if(!available)continue;
                    if(!withheld.contains(ordinal))choices.push_back({ordinal,i,end});
                    ++ordinal;
                }
                std::reverse(choices.begin(),choices.end());
                if(choices.size()>8)choices.resize(8);
                for(auto [name,first,end]:choices){
                    Slot slot{name};
                    for(U k=first;k<end;++k){
                        auto& q=rows[k];
                        slot.terms.push_back({q.x,q.y,q.state-next.begin,q.arc});
                    }
                    next.slots.push_back(std::move(slot));
                }
                if(lower)next.nlower=next.total();
            }
            if(next.nlower>=2&&next.upper()>=2)extra.push_back(std::move(next));
        }
        check(!extra.empty(),"no held-out rights");
        catalog<<"panel\tmiddle\tside\tname\tparent\tleft\tplacements\n";
        for(U panel:{U(Cuts),Extra})for(auto& m:(*this)[panel]){
            for(U r=0;r<m.total();++r){
                auto& slot=m.slots[r];
                auto key=[&](const Term& q){
                    U parent=r<m.nlower?m.begin+q.s:q.x;
                    U left=g.arcs[q.j].x;
                    return std::pair{g.nodes[parent].span,g.nodes[left].span};
                };
                auto [parent,left]=key(slot.terms.at(0));
                for(auto& q:slot.terms)check(key(q)==std::pair{parent,left},"mixed permission");
                catalog<<panelName(panel)<<'\t'<<g.spans[m.m].label<<'\t'<<(r<m.nlower?"lower":"upper")
                       <<'\t'<<slot.name<<'\t'<<g.spans[parent].label<<'\t'<<g.spans[left].label
                       <<'\t'<<slot.terms.size()<<'\n';
            }
        }
        check(bool(catalog.flush()),"panel catalog");
    }
};

struct Histories {
    Plan arms;
    std::array<vector<U>,4> shared;
    Histories(const Pricer& p,const string& current,bool test):arms(p,current,true){
        if(!test)return;
        std::ifstream input(current+"draws.tsv");
        string row;
        std::getline(input,row);
        vector<U> offsets;
        while(std::getline(input,row)){
            std::istringstream read(row);
            U stream,seed,arm,offset,draws;
            check(bool(read>>stream>>seed>>arm>>offset>>draws)&&draws>400000,"common prefix");
            offsets.push_back(offset);
        }
        check(offsets.size()==12,"stream offsets");
        for(U i=0;i<4;++i){
            auto trace=[&](U s){
                vector<std::pair<U,Pair>> prefix;
                auto first=std::lower_bound(p.packets.begin(),p.packets.end(),offsets[s],
                                            [](auto& d,U probe){return d.probe<probe;});
                for(auto it=first;it!=p.packets.end()&&it->probe-offsets[s]<400000;++it)
                    prefix.emplace_back(it->probe-offsets[s],it->q);
                return prefix;
            };
            auto common=trace(4+2*i);
            check(common==trace(5+2*i),"paired prefix differs");
            for(auto& entry:common)for(U x:{entry.second.l,entry.second.u})if(x)shared[i].push_back(x);
            auto& v=shared[i];
            std::sort(v.begin(),v.end());
            v.erase(std::unique(v.begin(),v.end()),v.end());
            for(U s:{4+2*i,5+2*i}){
                auto& all=arms.streams[s];
                check(std::includes(all.begin(),all.end(),v.begin(),v.end()),"lost prefix permission");
            }
        }
    }
};
}
