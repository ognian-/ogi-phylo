#pragma once
namespace {
struct Demand34 {
    Rights target,valid;
    Wide reads{},links{},elapsed{};
    explicit Demand34(size_t n=0):target(n){}
    void close(const Graph& g,const Rights* active){
        auto t=clock_ns();
        valid=target;
        for(auto& bit:valid)bit=bool(bit);
        for(U p=0;p<g.nodes.size();++p){
            if(valid[p])continue;
            auto& v=g.nodes[p];
            for(U j=v.start;j<v.stop;++j){
                ++reads;
                if(active&&!(*active)[j])continue;
                auto [a,b]=g.arcs[j];
                ++links;
                if(valid[a]||valid[b]){
                    valid[p]=1;
                    break;
                }
            }
        }
        elapsed=clock_ns()-t;
    }
};

struct Source34 {
    Wide inherited{},inheritedPositive{},restored{},restoredPositive{},revived{},dropped{},lostPositive{};
    Wide newActive{},newParents{},edgesToRestore{},unchanged{},copied{};
};

void inside34(const Graph& g,const Rights& active,Snapshot& s,Work& w){
    auto tick=clock_ns();
    s.in.resize(g.nodes.size());
    for(U p=0;p<g.nodes.size();++p){
        auto& v=g.nodes[p];
        if(v.start==v.stop)s.in[p]=1;
        w.reads+=v.stop-v.start;
        for(U j=v.start;j<v.stop;++j)if(active[j]){
            auto [x,y]=g.arcs[j];
            addmul(s.in[p],s.in[x],s.in[y]);++w.inside;
        }
    }
    s.total=s.in.back();
    w.elapsed=clock_ns()-tick;
}

Vector outside34(const Graph& g,const Rights& active,const Vector& inside,const Rights& valid,Work& w){
    auto tick=clock_ns();
    Vector out(g.nodes.size());
    if(valid.back())out.back()=1;
    for(U p=id(g.nodes.size());p--;){
        if(!valid[p])continue;
        auto& v=g.nodes[p];
        w.out_reads+=v.stop-v.start;
        for(U j=v.start;j<v.stop;++j)if(active[j]){
            auto [x,y]=g.arcs[j];
            if(valid[x]){addmul(out[x],out[p],inside[y]);++w.outside;}
            if(valid[y]){addmul(out[y],out[p],inside[x]);++w.outside;}
        }
    }
    w.elapsed+=clock_ns()-tick;
    return out;
}

// Marked old children have every old parent available by closure.
// For a retained child on an old arc add dO(parent)*I'(sibling)
// + O(parent)*dI(sibling). For EVERY incoming arc to a restored
// child and every new arc to a retained child use the full new product.
Snapshot restore34(const Graph& g,const Rights& prior,const Rights& active,bool same,
                   const Snapshot& old,const Rights& was,const Rights& want,Work& w,Source34& src){
    Snapshot s;
    Vector di;
    if(same){
        s.in=old.in;
    }else{
        di.resize(g.nodes.size());
        s.in.resize(g.nodes.size());
        for(U p=0;p<g.nodes.size();++p){
            auto& v=g.nodes[p];
            w.reads+=v.stop-v.start;
            for(U j=v.start;j<v.stop;++j)if(active[j]){
                auto [x,y]=g.arcs[j];
                if(!prior[j]){
                    addmul(di[p],s.in[x],s.in[y]);++w.inside;
                }else{
                    if(di[x]){addmul(di[p],di[x],old.in[y]);++w.inside;}
                    if(di[y]){addmul(di[p],s.in[x],di[y]);++w.inside;}
                }
            }
            s.in[p]=old.in[p]+di[p];
        }
    }
    s.total=s.in.back();
    s.out.resize(g.nodes.size());
    bool missing=false;
    for(U p=0;p<want.size();++p)if(want[p]){
        if(was[p]){s.out[p]=old.out[p];++src.copied;}
        else missing=true;
    }
    if(same&&!missing)return s;
    if(want.back())s.out.back()=1;
    N d;
    for(U p=id(g.nodes.size());p--;){
        if(!want[p])continue;
        if(was[p])d=s.out[p]-old.out[p];
        auto& v=g.nodes[p];
        w.out_reads+=v.stop-v.start;
        auto contribute=[&](U x,U sibling,U j){
            if(!want[x])return;
            if(!was[x]||!prior[j]){
                src.edgesToRestore+=!was[x];
                src.newActive+=!prior[j];
                src.newParents+=!prior[j]&&was[x]&&!was[p];
                addmul(s.out[x],s.out[p],s.in[sibling]);++w.outside;
                return;
            }
            check(was[p],"omitted outside value on retained arc");
            if(same)return;
            if(d){addmul(s.out[x],d,s.in[sibling]);++w.outside;}
            if(di[sibling]){addmul(s.out[x],old.out[p],di[sibling]);++w.seeds;}
        };
        for(U j=v.start;j<v.stop;++j)if(active[j]){
            auto [x,y]=g.arcs[j];
            contribute(x,y,j);contribute(y,x,j);
        }
    }
    return s;
}

void witness34(const string& path){
    // A, B, C, AB, AC, ABC. The AC split is initially disabled.
    Graph g;
    g.nodes={{0,0,0,0},{1,0,0,0},{2,0,0,0},{3,0,1,0},{4,1,2,0},{5,2,4,0}};
    g.arcs={{0,1},{0,2},{3,2},{4,1}};
    Rights before{1,0,1,1},after{1,1,1,1};
    Snapshot start;
    Work basis;
    Demand34 initial(6);
    initial.target[0]=1;
    initial.close(g,&before);
    inside34(g,before,start,basis);
    start.out=outside34(g,before,start.in,initial.valid,basis);
    check(initial.valid==Rights({1,0,0,1,0,1})&&start.out[0]==1&&start.out[2]==0,"initial fixture");
    std::ofstream out(path+"fixture.tsv");
    out<<"grant\told_count\tnew_count\told_A\told_C_stored\tA\tC\tAC\tmarked\trestored_edges\tnew_parent_edges\n";
    for(bool change:{false,true}){
        auto& current=change?after:before;
        Demand34 query(6);
        query.target[0]=query.target[2]=1;
        query.close(g,&current);
        Work repair,test;
        Source34 src;
        auto s=restore34(g,before,current,!change,start,initial.valid,query.valid,repair,src);
        Snapshot ref;
        inside34(g,current,ref,test);
        ref.out=outside34(g,current,ref.in,query.valid,test);
        check(s.in==ref.in&&s.out==ref.out&&s.total==1+change&&s.out[0]==s.total&&
              s.out[2]==s.total&&s.out[4]==change,"bad restored fixture");
        check(src.newParents==change&&src.edgesToRestore==(change?3u:1u),"wrong repair work");
        out<<change<<'\t'<<start.total<<'\t'<<s.total<<'\t'<<start.out[0]<<'\t'<<start.out[2]<<'\t'
           <<s.out[0]<<'\t'<<s.out[2]<<'\t'<<s.out[4]<<'\t'<<activeCount(query.valid)<<'\t'
           <<src.edgesToRestore<<'\t'<<src.newParents<<'\n';
    }
    check(bool(out.flush()),"fixture file");
}
}
