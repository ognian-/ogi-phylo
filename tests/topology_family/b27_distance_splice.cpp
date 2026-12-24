// Restrict a panel to derivations visiting one optional state. Replace
// only its interior with the checked source state's full language.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
namespace {
struct Active {
    const Graph& panel;
    const Graph& donor;
    const U cut,target;
    vector<bool> arrives;
    U inside_states{},inside_rules{},exterior_rules{};
    Active(const Graph& a,const Graph& b,U x,U y)
      :panel(a),donor(b),cut(x),target(y),arrives(a.nodes.size()) {
        check(a.spans[a.nodes[x].span].m==b.spans[b.nodes[y].span].m,"unequal spans");
        arrives[cut]=true;
        for(U i=cut+1;i<a.nodes.size();++i) {
            const auto& p=a.nodes[i];
            for(U k=p.start;k<p.stop;++k) {
                auto [l,r]=a.arcs[k];
                if(arrives[l]||arrives[r]){arrives[i]=true;break;}
            }
        }
        check(arrives.back(),"absent state");
    }
    bool keep(U i,Arc arc)const{
        return i==cut||!arrives[i]||arrives[arc.x]||arrives[arc.y];
    }
    N write(bool graft,const string& path) {
        vector<U> outer(panel.nodes.size(),none),inner(donor.nodes.size(),none);
        vector<std::pair<Mask,Arc>> names;
        if(graft)inner[target]=0;
        outer.back()=0;
        for(U d=0;d<2;++d) {
            auto& g=d?donor:panel;
            auto& ids=d?inner:outer;
            for(U i=id(ids.size());i--;)if(ids[i]!=none) {
                if(!d&&graft&&i==cut)continue;
                auto& p=g.nodes[i];
                names.push_back({g.spans[p.span].m,{d,i}});
                if(d)++inside_states;
                for(U k=p.start;k<p.stop;++k) {
                    auto arc=g.arcs[k];
                    if(!d&&!keep(i,arc))continue;
                    ids[arc.x]=ids[arc.y]=0;
                    if(d)++inside_rules;
                    else if(graft)++exterior_rules;
                }
            }
        }
        std::sort(names.begin(),names.end());
        std::ofstream out(path);
        out<<"state\tmask\tnamed_count\tchildren\n";
        vector<N> counts;
        vector<Arc> rules;
        for(const auto& item:names) {
            auto [d,i]=item.second;
            auto& g=d?donor:panel;
            auto& ids=d?inner:outer;
            U j=id(counts.size());
            ids[i]=j;
            if(d&&i==target)outer[cut]=j;
            auto& p=g.nodes[i];
            N n=p.start==p.stop?1:0;
            rules.clear();
            for(U k=p.start;k<p.stop;++k) {
                auto arc=g.arcs[k];
                if(!d&&!keep(i,arc))continue;
                U l=ids[arc.x],r=ids[arc.y];
                check(l<r&&r<j,"graft order");
                addmul(n,counts[l],counts[r]);
                rules.push_back({l,r});
            }
            check(n>0,"empty active state");
            counts.push_back(n);
            out<<j<<'\t'<<g.spans[p.span].label<<'\t'<<n<<'\t';
            if(rules.empty())out<<'-';
            bool first=true;
            for(auto [l,r]:rules){if(!first)out<<',';first=false;out<<l<<'/'<<r;}
            out<<'\n';
        }
        check(bool(out.flush()),"panel output");
        return counts.back();
    }
};
}
int main(int argc,char** argv)try{
    check(argc>=8&&argc%2==0,"OLD COUNT SOURCE COUNT DIR STATE IMAGE ...");
    Graph a,b;
    a.read(argv[1],N(argv[2]));
    b.read(argv[3],N(argv[4]));
    a.reverse();
    Product pairs(a,b);
    pairs.intersect();
    check(pairs.matches.back().inside==a.total,"panel outside source grammar");
    std::cout<<"state\timage\ttips\tbefore\tafter\tadded\texterior_rules\tinterior_states\tinterior_rules\n";
    for(int k=6;k<argc;k+=2) {
        U x=id(std::stoul(argv[k])),y=id(std::stoul(argv[k+1]));
        const auto& p=a.nodes.at(x);
        const auto& q=b.nodes.at(y);
        const auto& s=a.spans[p.span];
        check(s.end==s.first+1,"ambiguous optional span");
        check(s.m==b.spans[q.span].m,"bad target");
        auto& m=pairs.matches.at(pairs.at(x,y));
        check(m.i==x&&m.j==y&&m.inside==p.inside&&m.outside==p.outside,"unverified donor");
        Active active(a,b,x,y);
        string prefix=string(argv[5])+"/"+std::to_string(x);
        N old=active.write(false,prefix+"-old.tsv");
        N next=active.write(true,prefix+"-new.tsv");
        check(old==p.outside*p.inside&&next==p.outside*q.inside&&next>old,"active mass");
        std::cout<<x<<'\t'<<y<<'\t'<<bits(s.m)<<'\t'<<old<<'\t'<<next<<'\t'<<next-old
                 <<'\t'<<active.exterior_rules<<'\t'<<active.inside_states<<'\t'<<active.inside_rules<<std::endl;
    }
    return 0;
}catch(const std::exception& e){std::cerr<<"optional graft: "<<e.what()<<'\n';return 1;}
