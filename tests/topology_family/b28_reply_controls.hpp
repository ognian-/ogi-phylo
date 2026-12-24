// Challenge panels with actual multi-state contacts. Keep trials here
// separate from offers observed by the paired B28 histories.
#pragma once
namespace {
struct Control {
    Ledger& ledger;
    Summary s;
    Wide states{},placements{},lowers{},uppers{},live{},dead{};
    // Independent check by admitting both batches at once, then subtracting
    // the count at the cut before either purchase.
    static N recount(const Case& c,U i){
        N total;
        auto& b=c.b;
        auto [l,u]=c.lead[c.side(i)];auto [j,v]=c.reply(i);
        for(U k=0;k<b.width();++k){
            N a=b.inside[k]+b.rights[l].counts[k]+b.rights[j].counts[k];
            N e=b.outside[k]+b.rights[u].counts[k]+b.rights[v].counts[k];
            total+=a*e-b.inside[k]*b.outside[k];
        }
        return total;
    }
    void test(const Board& b,bool exhaustive=false){
        ++s.middles;
        states+=b.width();
        vector<Offer> pairs;
        U nl=0,nu=0;
        for(auto& right:b.rights)right.lower?++nl:++nu;
        lowers+=nl;uppers+=nu;
        for(U l=0;l<b.rights.size();++l)if(b.rights[l].lower)
            for(U u=0;u<b.rights.size();++u)if(!b.rights[u].lower){
                if(!b.interaction(l,u)){++dead;continue;}
                ++live;
                pairs.push_back({{l,u},b.price({l,u})});
            }
        if(nl<2||nu<2)return;
        ++s.eligible;s.ambiguous+=b.width()>1;
        vector<bool> ok(pairs.size());
        for(U i=0;i<pairs.size();++i)for(auto& r:pairs)
            if(disjoint(pairs[i].q,r.q))ok[i]=true;
        struct Pick {Pair a,b;N value;};
        Pick best[3];
        auto evaluate=[&](Pair a,Pair d){
            Case c(b,a,d,pairs);
            Price bounds{c,scratch};
            Vector truth,ceilings;
            for(U i=0;i<c.paths.size();++i){
                truth.push_back(recount(c,i));ceilings.push_back(bounds.bound(i));
            }
            ledger.record(s,c,truth,ceilings);
        };
        for(U i=0;i<pairs.size();++i)if(ok[i])for(U j=i+1;j<pairs.size();++j)
            if(ok[j]&&pairs[i].value==pairs[j].value){
                auto a=pairs[i].q,d=pairs[j].q;
                auto& pick=best[kind(a,d)];
                ++s.ties;
                if(exhaustive)evaluate(a,d);
                else if(pairs[i].value>pick.value)pick={a,d,pairs[i].value};
            }
        if(!exhaustive)for(auto& p:best)if(p.value)evaluate(p.a,p.b);
    }
    Work scratch{};
    void write(){
        ledger.coverage<<s.label<<'\t'<<s.middles<<'\t'<<states<<'\t'<<placements<<'\t'
                       <<lowers<<'\t'<<uppers<<'\t'<<s.ambiguous<<'\t'<<live<<'\t'<<dead<<'\n';
        ledger.write(s);
    }
};

void small(Ledger& ledger,const string& path){
    std::ifstream input(path);
    string row;
    std::getline(input,row);
    check(row=="clade\ttips\tinside\toutside\tinside_count\toutside_count\texcess","founder header");
    for(auto tips:{5u,70u}){
        U n=tips==5?3:5,m=tips==5?2:4;
        Board b{"",Vector(n),Vector(n)};
        vector<Vector> columns(m,Vector(n));
        N total;
        for(U i=0;i<n;++i){
            Vector one(n);one[i]=1;
            b.add(i,true,one);
            for(U j=0;j<m;++j){
                U x,r,c,excess;N inside,outside;
                string clade;
                check(bool(input>>clade>>x>>r>>c>>inside>>outside>>excess)&&x==tips&&i==r&&j==c,
                      "founder cell");
                if(!i&&!j)b.label=clade;
                check(b.label==clade&&inside>0&&outside>0,"founder profile");
                if(!excess){columns[j][i]=1;total+=inside*outside;}
            }
        }
        check(total==N{"2756148702220415328583680000"},"founder count");
        for(U j=0;j<m;++j)b.add(n+j,false,columns[j]);
        Control control{ledger,Summary{"founder"+std::to_string(tips)}};
        control.test(b,true);
        check(control.s.sharedSide==(tips==5?3u:238u)&&control.s.changedSide==(tips==5?2u:56u),
              "founder contact replay");
        control.write();
    }
    check(!(input>>row)&&input.eof(),"unexpected cut");
    // All nonzero two-coordinate masses in {0,1,2} on each side.
    // The four prefix configurations exercise both empty and live cuts.
    Control control{ledger,Summary{"constructed"}};
    for(U i:{0u,1u})for(U j:{0u,1u}){
        Board b{"basis"+std::to_string(i)+std::to_string(j),Vector{N(i),N(0)},Vector{N(0),N(j)}};
        for(bool lower:{true,false})for(U a=0;a<3;++a)for(U z=0;z<3;++z)if(a||z)
            b.add(id(b.rights.size()),lower,Vector{N(a),N(z)});
        control.test(b,true);
    }
    check(control.s.changedSide&&control.s.misleadingBound,"inactive challenges");
    control.write();
}

struct Contact {
    // At a fixed span, parent span and smaller child span identify the
    // named split. (x,y) identify the actual subtree pair or context.
    U parent,left,x,y,state;
    auto operator<=>(const Contact&)const=default;
};
// Match contacts across an actual grammar change by masks, never by
// chart-local state numbers. Middle + first lower child + upper parent
// determine both unordered named splits.
struct Transfer {
    using Key=std::array<Mask,3>;
    struct Value {N mass,unit;};
    using Cells=std::map<Key,Value>;
    Cells before,after;
    void write(const string& dir)const{
        U shared=0,live=0,increased=0,decreased=0,presence=0,changedUnit=0;
        std::set<Mask> changed;
        for(auto& [key,v]:before)if(auto it=after.find(key);it!=after.end()){
            auto& w=it->second;
            ++shared;
            live+=v.mass&&w.mass;
            increased+=v.mass<w.mass;decreased+=v.mass>w.mass;
            if(v.mass!=w.mass)changed.insert(key[0]);
            presence+=bool(v.mass)!=bool(w.mass);
            changedUnit+=v.unit!=w.unit;
        }
        check(shared>0&&increased>0,"inactive menu change");
        std::ofstream out(dir+"reply-transfer.tsv");
        out<<"old\tnew\tshared\tboth_live\tincreased\tdecreased\tchanged_spans\tchanged_presence\tchanged_unit\n"
           <<before.size()<<'\t'<<after.size()<<'\t'<<shared<<'\t'<<live<<'\t'<<increased<<'\t'<<decreased
           <<'\t'<<changed.size()<<'\t'<<presence<<'\t'<<changedUnit<<'\n';
        check(bool(out.flush()),"transfer output");
    }
};
void challenge(Ledger& ledger,const Graph& g,string panel,Transfer::Cells& cells){
    Control full{ledger,Summary{panel+"-cuts"}},unit{ledger,Summary{panel+"-units"}};
    struct Sides {vector<Contact> lower,upper;};
    std::map<U,Sides> cuts;
    vector<Sides*> index(g.spans.size());
    for(U i=0;i<g.spans.size();++i){
        auto& s=g.spans[i];
        if(s.end>s.first+1)index[i]=&cuts[i];
    }
    for(U p=0;p<g.nodes.size();++p){
        auto& n=g.nodes[p];
        for(U j=n.start;j<n.stop;++j){
            auto [x,y]=g.arcs[j];
            U l=g.nodes[x].span,u=g.nodes[y].span;
            if(index[n.span])index[n.span]->lower.push_back({n.span,l,x,y,p});
            if(index[l])index[l]->upper.push_back({n.span,l,p,y,x});
            if(index[u])index[u]->upper.push_back({n.span,l,p,x,y});
        }
    }
    for(auto& [m,entries]:cuts){
        auto& sp=g.spans[m];
        U width=sp.end-sp.first;
        Board f{sp.label,Vector(width),Vector(width)},one=f;
        U next=0;
        vector<Mask> labels;
        for(bool lower:{true,false}){
            auto& data=lower?entries.lower:entries.upper;
            std::sort(data.begin(),data.end());
            full.placements+=data.size();
            struct Candidate {U name;Vector mass,indicator;Mask key;};
            vector<Candidate> preferred,other;
            std::set<std::pair<Vector,Vector>> signatures;
            Vector all(width);
            for(U i=0,end;i<data.size();i=end){
                end=i+1;
                auto a=data[i];
                while(end<data.size()&&a.parent==data[end].parent&&a.left==data[end].left)++end;
                Vector support(width),mass(width),indicator(width);
                for(U k=i;k<end;++k){
                    auto& r=data[k];
                    U h=r.state-sp.first;
                    check(h<width,"contact span");
                    addmul(mass[h],lower?g.nodes[r.x].inside:g.nodes[r.x].outside,g.nodes[r.y].inside);
                    support[h]=1;
                    if(r.x==a.x&&r.y==a.y){
                        check(!indicator[h],"duplicate realization");
                        indicator[h]=1;
                    }
                }
                for(U k=0;k<width;++k)all[k]+=mass[k];
                check(!lower||dot(indicator,indicator)==1,"one named subtree has two states");
                auto& group=signatures.emplace(support,indicator).second?preferred:other;
                if(group.size()<6)group.push_back({next,mass,indicator,g.spans[lower?a.left:a.parent].m});
                ++next;
            }
            for(U k=0;k<width;++k){
                auto& node=g.nodes[sp.first+k];
                check(all[k]==(lower?node.inside:node.outside),"missing physical placement");
            }
            U used=0;
            for(auto* group:{&preferred,&other})for(auto& row:*group)if(used<6){
                ++used;
                labels.push_back(row.key);
                f.add(row.name,lower,row.mass);
                one.add(row.name,lower,row.indicator);
            }
        }
        for(U l=0;l<f.rights.size();++l)if(f.rights[l].lower)
            for(U u=0;u<f.rights.size();++u)if(!f.rights[u].lower){
                Transfer::Key key{sp.m,labels[l],labels[u]};
                Transfer::Value price{f.interaction(l,u),one.interaction(l,u)};
                check(cells.emplace(key,std::move(price)).second,"repeated contact");
            }
        full.test(f);
        unit.test(one);
    }
    unit.placements=full.placements;
    full.write();unit.write();
}
}
