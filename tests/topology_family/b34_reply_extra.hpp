// Off-protocol third payment. No timing credit. Rebuild the grammar from
// unrestricted chart products, adding only the four purchased names.
void continuation(Proof& proof,const string& tmp){
    std::ifstream plan(tmp+"extra.tsv");
    if(!plan)return;
    U bit;
    N expected;
    require(bool(plan>>bit>>expected)&&proof.jobs.at(bit).name=="follow","third branch source");
    vector<bool> purchased;
    for(auto& q:proof.grants)purchased.push_back((q.active>>bit)&1);
    for(U t=0;t<4;++t){
        U k;
        require(bool(plan>>k)&&!purchased.at(k),"third permission repeated");
        purchased[k]=true;
    }
    auto& node=proof.node;
    auto& edge=proof.edge;
    Bits active=0;
    for(auto& p:node){
        p.i=(p.begin==p.end);p.o=0;
        for(U j=p.begin;j<p.end;++j){
            auto [x,y,t]=edge[j];
            if(purchased[t]){
                ++active;
                p.i+=node[x].i*node[y].i;
            }
        }
    }
    require(node.back().i==expected,"third purchase disagrees with full count");
    node.back().o=1;
    for(U i=proof.n;i--;){
        auto& p=node[i];
        for(U j=p.begin;j<p.end;++j){
            auto [x,y,t]=edge[j];
            if(purchased[t]){
                node[x].o+=p.o*node[y].i;
                node[y].o+=p.o*node[x].i;
            }
        }
    }
    std::ofstream out(tmp+"terminal.tsv");
    out<<active<<'\t'<<node.back().i<<'\n';
    out<<"market\tmiddle\tinside\toutside\tlower\tupper\n";
    U market;
    string middle;
    while(plan>>market>>middle){
        U first=proof.first.at(middle),width=1;
        while(node.at(first+width).label==first)++width;
        out<<market<<'\t'<<middle;
        for(bool inside:{true,false})for(U j=0;j<width;++j)
            out<<(j?',':'\t')<<(inside?node[first+j].i:node[first+j].o);
        for(bool lower:{true,false}){
            U n;
            require(bool(plan>>n)&&n>0,"empty third request");
            out<<'\t';
            for(U k=0;k<n;++k){
                U id;
                require(bool(plan>>id)&&!purchased.at(id),"third role already paid");
                vector<N> mass(width);
                for(U j:proof.grants[id].positions){
                    auto [a,b,t]=edge[j];
                    auto it=std::upper_bound(node.begin(),node.end(),j,
                                             [](U index,const State& v){return index<v.end;});
                    U p=U(it-node.begin());
                    if(lower){
                        require(node.at(p).label==first,"third lower");
                        mass.at(p-first)+=node[a].i*node[b].i;
                    }else{
                        if(node[b].label==first)std::swap(a,b);
                        require(node[a].label==first,"third upper");
                        mass.at(a-first)+=node[p].o*node[b].i;
                    }
                }
                out<<id<<':';
                for(U j=0;j<width;++j){if(j)out<<',';out<<mass[j];}
                out<<'|';
            }
        }
        out<<'\n';
    }
    require(plan.eof()&&out.flush(),"third request receipt");
}
