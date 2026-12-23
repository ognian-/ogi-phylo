// Restrict a deterministic grammar using global support and local
// capacity. Emit the actual named language for a separate RF check.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"

namespace {
struct Choice { N count; Arc pair; };
bool prefer(const Choice& a,const Choice& b) {
    return a.count==b.count?a.pair<b.pair:a.count>b.count;
}
struct Cell {
    N count;
    U end{},index{none};
    bool common{},fallback{},live{};
};

void select(Graph& g,U denominator,U cap,const char* path) {
    check(cap && denominator,"zero selector");
    vector<Cell> cells(g.nodes.size());
    vector<Choice> ranked;
    N total;
    // The full outside and inside counts stay fixed throughout.
    for (U i=0;i<g.nodes.size();++i) {
        const auto& p=g.nodes[i];
        auto& cell=cells[i];
        cell.common=p.outside*p.inside*denominator>=g.total;
        if (p.start==p.stop) cell.count=1;
        ranked.clear();
        Choice best{0,{none,none}};
        for (U j=p.start;j<p.stop;++j) {
            auto [a,b]=g.arcs[j];
            Choice row{cells[a].count*cells[b].count,g.arcs[j]};
            if (cells[a].common && cells[b].common) ranked.push_back(std::move(row));
            else if (ranked.empty() && prefer(row,best)) best=std::move(row);
        }
        // A bottleneck may have no pair of frequent children.
        if (ranked.empty() && p.start!=p.stop) {
            ranked.push_back(std::move(best));
            cell.fallback=true;
        }
        auto n=std::min(cap,id(ranked.size()));
        std::partial_sort(ranked.begin(),ranked.begin()+n,ranked.end(),prefer);
        cell.end=p.start;
        for (U j=0;j<n;++j) {
            cell.count+=ranked[j].count;
            g.arcs[cell.end++]=ranked[j].pair;
        }
        check(cell.count>0 && cell.count<=p.inside,"invalid restricted count");
        if (p.span==g.root()) {
            cell.live=true;
            total+=cell.count;
        }
    }
    check(total>0 && total<=g.total,"invalid restriction");
    for (U i=id(cells.size());i--;) if (cells[i].live) {
        for (U j=g.nodes[i].start;j<cells[i].end;++j) {
            auto [a,b]=g.arcs[j];
            cells[a].live=cells[b].live=true;
        }
    }
    U states=0,rescued=0,common=0,leaves=0;
    Wide rules=0,work=0;
    std::ofstream out(path);
    out<<"state\tmask\tnamed_count\tchildren\n";
    for (U i=0;i<cells.size();++i) if (cells[i].live) {
        auto& p=g.nodes[i];
        auto& cell=cells[i];
        cell.index=states++;
        rescued+=cell.fallback;
        common+=cell.common;
        out<<cell.index<<'\t'<<g.spans[p.span].label<<'\t'<<cell.count<<'\t';
        if (p.start==cell.end) {out<<'-';++leaves;}
        for (U j=p.start;j<cell.end;++j) {
            auto [a,b]=g.arcs[j];
            if (j>p.start) out<<',';
            check(cells[a].index<cells[b].index && cells[b].index<cell.index,"bad child");
            out<<cells[a].index<<'/'<<cells[b].index;
            ++rules;
            work+=Wide(1+cells[a].end-g.nodes[a].start)*(1+cells[b].end-g.nodes[b].start);
        }
        out<<'\n';
    }
    check(leaves==297 && bool(out.flush()),"missing leaves or short write");
    std::cout<<"denominator\tcapacity\ttrees\tstates\trules\tcommon\tfallback\tlocal_combinations\n"
             <<denominator<<'\t'<<cap<<'\t'<<total<<'\t'<<states<<'\t'<<rules<<'\t'<<common
             <<'\t'<<rescued<<'\t'<<work<<'\n';
}
}
int main(int argc,char** argv) try {
    check(argc==6,"GRAMMAR COUNT DENOMINATOR CAP OUTPUT");
    Graph g;
    g.read(argv[1],N(argv[2]));
    g.reverse();
    select(g,std::stoul(argv[3]),std::stoul(argv[4]),argv[5]);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"support selector: "<<e.what()<<'\n';
    return 1;
}
