// Physical walks with genuine prefix distances to an accepted language.
// A repair parse uses named grammar products, including the exterior.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <random>
#include <unordered_map>

namespace {
struct Hash {
    size_t operator()(const Mask& s)const{
        Wide z=1;
        for(auto v:s)z=(z^v)*0xbf58476d1ce4e5b9ull;
        return z;
    }
};
struct Grammar {
    const Graph& g;
    vector<vector<Arc>> tables;
    std::unordered_map<Mask,U,Hash> valid;
    vector<U> roots;
    Grammar(const Graph& grammar):g(grammar),tables(g.nodes.size()){
        for(U i=0;i<g.spans.size();++i)valid.emplace(g.spans[i].m,i);
        for(U i=0;i<g.nodes.size();++i){
            const auto& p=g.nodes[i];
            if(p.span==g.root())roots.push_back(i);
            for(U j=p.start;j<p.stop;++j){
                auto [x,y]=g.arcs[j];
                tables[x].push_back({y,i});
            }
        }
        for(auto& row:tables){
            std::sort(row.begin(),row.end());
            for(U j=1;j<row.size();++j)check(row[j-1].x<row[j].x,"ambiguous transition");
        }
    }
    bool possible(U x,U y)const{
        if(x==none||y==none)return false;
        for(U a=g.spans[x].first;a<g.spans[x].end;++a)
            for(U b=g.spans[y].first;b<g.spans[y].end;++b)
                if(join_id(a,b)!=none)return true;
        return false;
    }
    U join_id(U a,U b)const{
        if(a==none||b==none)return none;
        if(b<a)std::swap(a,b);
        const auto& tab=tables[a];
        auto it=std::lower_bound(tab.begin(),tab.end(),Arc{b,0});
        return it==tab.end()||it->x!=b?none:it->y;
    }
};
struct Node {
    U state{},parent{none},child[2]{none,none};
    Response value{};
    Mask clade{};
    U span{none};
    bool bad{};
};
struct Record {
    Wide tried{},outside{},witnessed{},strict{},neutral{},paid{},higher{},returns{},repairs{},tested{},dead{};
    U best{none};
};
struct Route {
    std::array<U,3> moves{},cost{},unknown{};
    string start;
};
struct Trial {
    const Observations& obs;
    const Grammar& grammar;
    std::mt19937_64 rng{0x86c155d93};
    std::array<Node,593> nodes;
    U top{},size{},missing{},broken{};
    vector<U> active;
    std::array<Record,3> stages;
    U tip_limit;
    bool anchor_edits{true};
    std::ofstream paths;
    Trial(const Observations& o,const Grammar& m,U n,const string& name)
       :obs(o),grammar(m),tip_limit(n),paths(name){
        paths<<"trial\tgoal\tstep1\tstep2\tstep3\tprice1\tprice2\tprice3\tmissing1\tmissing2\tmissing3\tstart\n";
    }
    U sample(U state,string& start){
        auto& g=grammar.g;
        const auto& p=g.nodes[state];
        const auto& span=g.spans[p.span];
        if(!start.empty())start.push_back(',');
        start+=std::to_string(state);
        U a=none,b=none;
        if(p.start!=p.stop){
            auto [x,y]=g.arcs[p.start+rng()%(p.stop-p.start)];
            a=sample(x,start);b=sample(y,start);
        }
        U v=size++;
        auto& r=nodes.at(v);
        r={state,none,{a,b},{},span.m,p.span,false};
        if(a==none)r.value=obs.tips[singleton(span.m)+1];
        else{
            nodes[a].parent=v;nodes[b].parent=v;
            r.value=join(nodes[a].value,nodes[b].value);
            check(grammar.join_id(nodes[a].state,nodes[b].state)==state,"bad start parse");
            if(p.span!=g.root()&&(tip_limit==297||
               (bits(span.m)<tip_limit&&!(span.m[0]|span.m[1]|span.m[2]|span.m[3])&&!(span.m[4]>>tip_limit))))
                active.push_back(v);
        }
        return v;
    }
    U score()const{return join(nodes[top].value,obs.tips[0]).cost;}
    // An NNI changes the clade of just its lower vertex. The operation
    // is an involution when the chosen child slot stays fixed.
    void swap(U v,U side,bool price){
        auto& n=nodes[v];
        U p=n.parent;
        auto& r=nodes[p];
        U other=r.child[0]==v;
        std::swap(n.child[side],r.child[other]);
        nodes[n.child[side]].parent=v;
        nodes[r.child[other]].parent=p;
        for(U w=0;w<5;++w)n.clade[w]=nodes[n.child[0]].clade[w]|nodes[n.child[1]].clade[w];
        missing-=n.span==none;
        auto found=grammar.valid.find(n.clade);
        n.span=found==grammar.valid.end()?none:found->second;
        missing+=n.span==none;
        for(U i:{v,p}){
            auto& at=nodes[i];
            broken-=at.bad;
            at.bad=!grammar.possible(nodes[at.child[0]].span,nodes[at.child[1]].span);
            broken+=at.bad;
        }
        for(U i=v;i!=none;i=nodes[i].parent){
            auto& at=nodes[i];
            const auto& a=nodes[at.child[0]];
            const auto& b=nodes[at.child[1]];
            U state=grammar.join_id(a.state,b.state);
            bool cached=at.state==state;
            at.state=state;
            if(price)at.value=join(a.value,b.value);
            // The partner of the pivot also changed a child. Above
            // this pair, an unchanged parse restores the whole suffix.
            if(!price&&i!=v&&cached)break;
        }
    }
    bool near(U budget,Record& row){
        if(nodes[top].state!=none)return true;
        if(!budget||missing>budget||(anchor_edits&&broken>2*budget))return false;
        // A bad named production must be touched. For one remaining
        // move it anchors the edge. For two remaining moves, the first
        // can also touch its neighbors. An edge farther away commutes
        // with a second edit touching this node and can be taken last.
        U anchor=none;
        if(anchor_edits&&broken){
            if(nodes[top].bad)anchor=top;
            else for(U x:active)if(nodes[x].bad){anchor=x;break;}
        }
        for(U v:active){
            // Every absent clade must be removed before acceptance.
            // At equality no repair step can afford another pivot.
            if(missing==budget&&nodes[v].span!=none)continue;
            U p=nodes[v].parent;
            if(anchor!=none&&anchor!=p&&anchor!=v){
                if(budget==1)continue;
                if(nodes[anchor].parent!=p&&nodes[anchor].parent!=v&&nodes[p].parent!=anchor)continue;
            }
            for(U side=0;side<2;++side){
                ++row.tested;
                swap(v,side,false);
                bool hit=near(budget-1,row);
                swap(v,side,false);
                if(hit)return true;
            }
        }
        return false;
    }
    // Explore all next orientations. Synthetic small controls expand
    // every geodesic prefix. The d10 panel retains one path per start.
    void walk(U depth,U trial,U goal,Route& route){
        Record& row=stages[depth];
        std::array<Wide,3> best{none,none,0};
        U move=none,choice=0,unseen=0;
        for(U v:active)for(U s=0;s<2;++s){
            ++row.tried;
            swap(v,s,true);
            if(nodes[top].state!=none)++row.returns;
            else if(near(depth,row))++row.repairs;
            else{
                ++row.outside;
                row.witnessed+=missing==depth+1;
                U cost=score();
                row.best=std::min(row.best,cost);
                row.strict+=cost<629;row.neutral+=cost==629;
                row.paid+=cost==630;row.higher+=cost>630;
                U target=depth==2?629:629+((goal>>depth)&1);
                U gap=cost>=target?cost-target:target-cost;
                if(depth==2)gap=cost;
                // Prefer the maximal absent-clade certificate within
                // each requested price. Repair-tested hits still count.
                std::array<Wide,3> rank{gap,depth+1-missing,rng()};
                if(rank<best){best=rank;move=2*v+s;choice=cost;unseen=missing;}
                if(tip_limit<297&&depth<2)walk(depth+1,trial,goal,route);
            }
            swap(v,s,true);
        }
        if(tip_limit<297)return;
        if(move==none){++row.dead;return;}
        route.moves[depth]=move;route.cost[depth]=choice;route.unknown[depth]=unseen;
        swap(move/2,move%2,true);
        check(score()==choice&&missing==unseen,"failed route restore");
        if(depth<2)walk(depth+1,trial,goal,route);
        else{
            paths<<trial<<'\t'<<goal;
            for(auto& group:{route.moves,route.cost,route.unknown})for(auto v:group)paths<<'\t'<<v;
            paths<<'\t'<<route.start<<'\n';
        }
        swap(move/2,move%2,true);
    }
    void run(U count){
        for(U i=0;i<count;++i){
            active.clear();size=0;missing=0;
            Route route;
            top=sample(grammar.roots[rng()%grammar.roots.size()],route.start);
            check(size==593&&score()==629,"nonwinning physical start");
            U original=nodes[top].state;
            if(tip_limit==297)check(active.size()==295,"missing physical edges");
            walk(0,i,i%4,route);
            check(!missing&&!broken&&nodes[top].state==original&&score()==629,"failed old restore");
            if((i+1)%16==0)std::cerr<<"starts "<<i+1<<" final "<<stages[2].outside
                <<" checks "<<stages[2].tested<<" strict "<<stages[2].strict<<'\n';
        }
        std::cout<<"stage\toriented\taccepted\trepaired\tgeodesic\tabsent_proof\tstrict\tneutral\tpaid\thigher\tbest\tsearch\tdead\n";
        U stage=0;
        for(auto& r:stages){
            check(r.tried==r.outside+r.returns+r.repairs,"missing cases");
            std::cout<<++stage<<'\t'<<r.tried<<'\t'<<r.returns<<'\t'<<r.repairs<<'\t'<<r.outside<<'\t'<<r.witnessed
                     <<'\t'<<r.strict<<'\t'<<r.neutral<<'\t'<<r.paid<<'\t'<<r.higher<<'\t'<<r.best<<'\t'<<r.tested<<'\t'<<r.dead<<'\n';
        }
        check(bool(paths.flush())&&bool(std::cout.flush()),"could not write path audit");
    }
};
}
int main(int argc,char** argv)try{
    check(argc==7||(argc==8&&string(argv[7])=="broad"),"expected OBS GRAMMAR COUNT STARTS TIPS PATHS [broad]");
    Observations obs(argv[1]);
    Graph g;
    g.read(argv[2],N{argv[3]});
    Grammar grammar(g);
    U n=std::stoul(argv[5]);
    check(n==297||(n>=4&&n<=10),"bad control size");
    Trial trial(obs,grammar,n,argv[6]);
    trial.anchor_edits=argc==7;
    trial.run(std::stoul(argv[4]));
    return 0;
}catch(const std::exception& e){
    std::cerr<<"physical walks: "<<e.what()<<'\n';return 1;
}
