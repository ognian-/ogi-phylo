// Replay the same starting derivations. Deliberately look for
// adjacent uphill-then-neutral paths that leave the two-step interior.
#define main b23_walk_main
#include "b23_distance_paths.cpp"
#undef main
namespace {
struct Replay:Trial{
    using Trial::Trial;
    U restore(const char*& p,const char* end){
        U state=number(p,end);
        if(p<end)check(*p++==',',"bad preorder");
        const auto& g=grammar.g;
        const auto& old=g.nodes.at(state);
        const auto& span=g.spans[old.span];
        U a=none,b=none;
        if(old.start!=old.stop){
            a=restore(p,end);
            b=restore(p,end);
        }
        U v=size++;
        auto& r=nodes.at(v);
        r={state,none,{a,b},{},span.m,old.span,false};
        if(a==none)r.value=obs.tips[singleton(span.m)+1];
        else{
            nodes[a].parent=v;nodes[b].parent=v;
            r.value=join(nodes[a].value,nodes[b].value);
            check(grammar.join_id(nodes[a].state,nodes[b].state)==state,"absent source product");
            if(old.span!=g.root())active.push_back(v);
        }
        return v;
    }
    void test(const string& path,U count){
        std::ifstream input(path);
        string line;
        std::getline(input,line);
        std::cout<<"trial\tuphill\tadjacent\tstrict\tties\thigh_ties\taccepted\trepaired\tproper\tthird\tthird_strict\tthird_tie\tthird_paid\n";
        for(U trial=0;trial<count;++trial){
            check(bool(std::getline(input,line)),"missing trial");
            Route route;
            route.start=line.substr(line.rfind('\t')+1);
            auto first=route.start.c_str();
            auto end=first+route.start.size();
            active.clear();size=0;missing=0;broken=0;
            top=restore(first,end);
            check(first==end&&size==593&&active.size()==295&&score()==629,"wrong original");
            Record row;
            U uphill=0,adjacent=0,strict=0,ties=0,high=0,accepted=0,repaired=0,proper=0;
            for(U v:active)for(U s=0;s<2;++s){
                swap(v,s,true);
                U price=score();
                if(price>629){
                    ++uphill;
                    check(nodes[top].state==none,"paid inside family");
                    U p=nodes[v].parent;
                    auto sibling=nodes[p].child[nodes[p].child[0]==v];
                    // Current incident edges after the first rotation.
                    for(U x:{p,sibling,nodes[v].child[0],nodes[v].child[1]}){
                        if(x==top||nodes[x].child[0]==none)continue;
                        for(U y=0;y<2;++y){
                            swap(x,y,true);
                            ++adjacent;
                            U final=score();
                            strict+=final<629;
                            if(final==629){
                                ++ties;
                                high+=price>630;
                                if(nodes[top].state!=none)++accepted;
                                else if(near(1,row))++repaired;
                                else if(++proper==1){
                                    route.moves[0]=2*v+s;route.moves[1]=2*x+y;
                                    route.cost[0]=price;route.cost[1]=final;
                                    route.unknown[1]=missing;
                                }
                            }
                            swap(x,y,true);
                        }
                    }
                }
                swap(v,s,true);
            }
            check(!missing&&!broken&&score()==629,"failed old restore");
            stages[2]={};
            if(proper){
                swap(route.moves[0]/2,route.moves[0]%2,true);
                route.unknown[0]=missing;
                swap(route.moves[1]/2,route.moves[1]%2,true);
                walk(2,trial,4,route);
            }
            const auto& r=stages[2];
            std::cout<<trial<<'\t'<<uphill<<'\t'<<adjacent<<'\t'<<strict<<'\t'<<ties<<'\t'<<high<<'\t'
                     <<accepted<<'\t'<<repaired<<'\t'<<proper<<'\t'<<r.outside<<'\t'<<r.strict<<'\t'
                     <<r.neutral<<'\t'<<r.paid<<'\n';
            if((trial+1)%256==0)std::cerr<<"bridges "<<trial+1<<'\n';
        }
        check(bool(std::cout.flush())&&bool(paths.flush()),"could not write bridge receipts");
    }
};
}
int main(int argc,char** argv)try{
    check(argc==7,"expected OBS GRAMMAR COUNT PATHS COUNT OUTPUT");
    Observations obs(argv[1]);
    Graph g;
    g.read(argv[2],N{argv[3]});
    Grammar grammar(g);
    Replay(obs,grammar,297,argv[6]).test(argv[4],std::stoul(argv[5]));
    return 0;
}catch(const std::exception& e){
    std::cerr<<"bridge: "<<e.what()<<'\n';return 1;
}
