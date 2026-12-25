#pragma once
// Retrospective controls. Price all physical placements for a duplicated
// upper name. Recount each possible second purchase from the trial with
// a remote continuation. Neither test changes the registered policy.
struct Trace35 {
    struct Placement {
        U market,upper,k,parent,sibling;
        string middle;
    };
    vector<Placement> positions;
    std::ofstream terms,remote;
    bool fresh;
    Trace35(const Proof& p,const string& output,const string& tmp):terms(tmp+"terms.tsv"),
            remote(tmp+"remote.tsv"),fresh(false){
        std::ifstream file(output+"roles.tsv");
        string header;
        std::getline(file,header);
        Placement item;
        U begin,width,offset;
        while(file>>item.market>>item.middle>>begin>>width>>item.upper>>item.k>>item.parent>>item.sibling>>offset){
            if(p.grants.at(item.upper).positions.size()>1){
                require(width==1&&offset==0,"a multi-state role must stay a vector");
                positions.push_back(item);
            }
        }
        require(file.eof(),"failed role read");
        for(auto& q:p.jobs)fresh|=q.name=="D1";
        terms<<"stage\tmarket\tmiddle\tupper\tproduct\tparent\tsibling\tterm\n";
        remote<<"path\tlower\tupper\tsecond_lower\tsecond_upper\tproducts\tcount\n";
    }
    void sample(const Proof& p,const string& tag){
        for(auto& q:positions){
            N mass=p.node[q.parent].o*p.node[q.sibling].i;
            terms<<tag<<'\t'<<q.market<<'\t'<<q.middle<<'\t'<<q.upper<<'\t'<<q.k<<'\t'
                 <<q.parent<<'\t'<<q.sibling<<'\t'<<mass<<'\n';
        }
        require(bool(terms.flush()),"placement contributions");
    }

    void initial(Proof& p,Bits active){
        for(auto& v:p.node)v.o=0;
        p.node.back().o=1;
        for(U i=p.n;i--;){
            auto& v=p.node[i];
            for(U j=v.begin;j<v.end;++j){
                auto [a,b,t]=p.edge[j];
                if(p.grants[t].active&active){
                    p.node[a].o+=v.o*p.node[b].i;
                    p.node[b].o+=v.o*p.node[a].i;
                }
            }
        }
        sample(p,"start");
        if(!fresh)return;
        for(bool local:{true,false}){
            U lower=608053,upper=local?608054:404287,second=local?404286:926140,last=local?404287:608054;
            vector<N> values(p.n);
            Bits count=0;
            for(U i=0;i<p.n;++i){
                auto& v=p.node[i];
                if(v.begin==v.end)values[i]=1;
                for(U k=v.begin;k<v.end;++k){
                    auto [a,b,t]=p.edge[k];
                    if(!t||t==lower||t==upper||t==second||t==last){
                        values[i]+=values[a]*values[b];
                        ++count;
                    }
                }
            }
            remote<<(local?"local":"remote")<<'\t'<<lower<<'\t'<<upper<<'\t'<<second<<'\t'<<last<<'\t'
                  <<count<<'\t'<<values.back()<<'\n';
        }
        require(bool(remote.flush()),"remote alternatives");
    }
};
