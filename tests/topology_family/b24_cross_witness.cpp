// Challenge the zero empirical correction. Identify actual projected
// endpoint masks whose mixed difference survives on a legal rectangle.
#include "b24_cross_domains.hpp"
namespace {
struct Sweep {
    string root;
    std::unordered_map<Mask,U,Hash> lookup;
    struct Record {U l,u,history,probe,next;Cell x,y;};
    struct Group {U begin{none};Cell left{},right{};};
    vector<Record> rows;
    vector<Group> groups;
    vector<Mask> spans;
    vector<std::array<Cell,2>> domains;
    vector<U> history(const string& path,bool live) {
        vector<U> ids;
        std::ifstream in(path);string row;std::getline(in,row);
        while(std::getline(in,row)) {
            const char *p=row.data(),*end=p+row.size();
            check(number(p,end)==ids.size()&&p!=end&&*p++=='\t',"grammar");
            auto m=mask(field(p,end));
            if(live&&(!spans.size()||spans.back()!=m)) {
                lookup.emplace(m,id(spans.size()));spans.push_back(m);
            }
            ids.push_back(lookup.at(m));
        }
        check(in.eof()&&ids.size(),"history");
        return ids;
    }
    void input(const vector<U>& ids,U source) {
        Reader data(root+(source?"fresh.tsv":"stale.tsv"));Candidate q{};
        while(data.next(q)) {
            U l=ids[q.t.x],r=ids[q.t.z],u=ids[q.t.y],p=ids[q.t.p];
            auto key=lookup.find(unite(spans[l],spans[r]));
            if(key==lookup.end())continue;
            auto& g=groups[key->second];
            Cell x=q.fresh&1?merge(domains[l][0],domains[r][0]):0;
            Cell y=q.fresh&2?merge(domains[u][0],domains[p][1]):0;
            g.left|=x;g.right|=y;
            rows.push_back({std::min(l,r),u,source,q.probe,g.begin,x,y});
            g.begin=id(rows.size()-1);
        }
    }
    void run(const string& past,const string& live,U column) {
        check(column<312,"active site");
        auto fresh=history(live,true),stale=history(past,false);
        groups.resize(spans.size());domains.resize(spans.size());
        std::ifstream in(root+"domains.bin",std::ios::binary);
        for(auto& d:domains)for(U k=0;k<2;++k) {
            Row row;
            check(bool(in.read(reinterpret_cast<char*>(&row),sizeof(Row))),"mask inventory");
            d[k]=row[column];
        }
        rows.reserve(8000000);
        input(stale,0);input(fresh,1);
        std::ofstream out(root+"exceptions.tsv");
        out<<"active_column\tmiddle\tunseen\tcomplete_unseen_rectangle\tL0\tL1\tU0\tU1\tx0\tx1\ty0\ty1\tdelta\n";
        for(U j=0;j<groups.size();++j) {
            auto& g=groups[j];
            if(!g.left||!g.right||!mixed(g.left,g.right))continue;
            std::set<U> ls,us;
            std::set<Wide> seen;
            for(U k=g.begin;k!=none;k=rows[k].next) {
                auto& r=rows[k];
                if(r.x)ls.insert(r.l);
                if(r.y)us.insert(r.u);
                if(r.x&&r.y)seen.insert((Wide(r.l)<<32)|r.u);
            }
            if(ls.size()*us.size()==seen.size())continue;
            // Seek a wholly undrawn 2x2 first, allowing two literal
            // states of the same named endpoint when both are attainable.
            std::map<std::pair<U,U>,U> left,right;
            for(U k=g.begin;k!=none;k=rows[k].next) {
                auto& r=rows[k];
                for(U h=1;h<=15;++h) {
                    if((r.x>>h)&1)left.emplace(std::pair{h,r.l},k);
                    if((r.y>>h)&1)right.emplace(std::pair{h,r.u},k);
                }
            }
            auto attempt=[&] {
                for(bool strict:{true,false})for(auto [l,i]:left)for(auto [r,t]:left) {
                    U a=l.first,b=r.first;
                    if(a>=b)continue;
                    auto legal=[&](U u){return !strict||(!seen.count((Wide(l.second)<<32)|u)&&
                                                        !seen.count((Wide(r.second)<<32)|u));};
                    for(auto [u,h]:right)if(legal(u.second))for(auto [v,k]:right)if(legal(v.second)) {
                        U c=u.first,d=v.first;
                        int delta=!(a&c)+!(b&d)-!(b&c)-!(a&d);
                        if(c>=d||!delta)continue;
                        out<<column<<'\t'<<name(spans[j])<<'\t'<<ls.size()*us.size()-seen.size()<<'\t'<<strict;
                        for(auto pos:{i,t,h,k})out<<'\t'<<rows[pos].history<<'/'<<rows[pos].probe;
                        out<<'\t'<<a<<'\t'<<b<<'\t'<<c<<'\t'<<d<<'\t'<<delta<<'\n';
                        return true;
                    }
                }
                return false;
            };
            check(attempt(),"missing mask obstruction");
        }
        check(bool(out.flush()),"output");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"S V PREFIX COLUMN");
    Sweep{argv[3]}.run(argv[1],argv[2],std::stoul(argv[4]));
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
