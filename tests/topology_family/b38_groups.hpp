// An impossibility proof shared by a range of newly paid splits.
// A grant P -> A+B can coexist with M if P is disjoint from M,
// P lies inside M, or one of its two children contains M. Use the
// intersection of the parents and unions of the respective children.
// Failing all four alternatives at a block rules out every member.
struct GrantIndex {
    struct Node {
        Mask common{},left{},right{};
        U split{};
    };
    using Split=std::array<U,3>;
    const Graph& g;
    vector<Node> tree;
    Wide comparisons=0,probes=0,leaves=0;
    explicit GrantIndex(const Dependency& d,const vector<U>& ids):g(d.g){
        vector<Split> rows;
        for(U x:ids){
            auto& e=d.p.places.at(d.p.head[x]);
            auto [a,b]=g.arcs[e.j];
            U l=g.nodes[a].span,r=g.nodes[b].span;
            if(l>r)std::swap(l,r);
            rows.push_back({g.nodes[e.p].span,l,r});
        }
        check(!rows.empty(),"empty cluster");
        std::sort(rows.begin(),rows.end(),[&](const auto& a,const auto& b){
            ++comparisons;
            return a<b;
        });
        tree.reserve(rows.size()*2);
        create(rows,0,id(rows.size()));
        check(tree.size()==2*rows.size()-1,"missing cluster");
    }
    U create(const vector<Split>& rows,U a,U b){
        U i=id(tree.size());
        auto& v=tree.emplace_back();
        if(a+1==b){
            auto [p,l,r]=rows[a];
            v.common=g.spans[p].m;
            v.left=g.spans[l].m;
            v.right=g.spans[r].m;
        }else{
            U mid=a+(b-a)/2;
            create(rows,a,mid);
            v.split=create(rows,mid,b);
            auto& x=tree[i+1];
            auto& y=tree[v.split];
            for(U k=0;k<v.left.size();++k){
                v.common[k]=x.common[k]&y.common[k];
                v.left[k]=x.left[k]|y.left[k];
                v.right[k]=x.right[k]|y.right[k];
            }
        }
        return i;
    }
    bool possible(const Mask& m,U root=0){
        auto& v=tree[root];
        ++probes;
        leaves+=!v.split;
        Wide overlap=0,beyond=0,left=0,right=0;
        for(U k=0;k<m.size();++k){
            overlap|=m[k]&v.common[k];
            beyond|=v.common[k]&~m[k];
            left|=m[k]&~v.left[k];
            right|=m[k]&~v.right[k];
        }
        if(overlap&&beyond&&left&&right)return false;
        return !v.split||possible(m,root+1)||possible(m,v.split);
    }
};
