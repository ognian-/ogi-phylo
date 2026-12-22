// Adjacent two-rotation discovery on the d10 A17 grid. Research-only oracle.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace {
constexpr U E = 16, ALL = 31;
struct Pairing {
    U x, y, z, t, s;
    Pairing flip() const { return {z,t,x,y,s}; }
    Pairing swap(bool left) const {
        return left ? Pairing{s,y,z,t,x} : Pairing{x,s,z,t,y};
    }
    std::array<U,2> clusters() const {
        auto cluster = [](U pair) { return pair & E ? ALL ^ pair : pair; };
        U a = cluster(x|y), b = cluster(z|t);
        if (b < a) std::swap(a,b);
        return {a,b};
    }
};
struct Product {
    Mask parent, left, right;
    auto operator<=>(const Product&) const = default;
};
Mask merge(Mask x,const Mask& y) {
    for (U j=0;j<x.size();++j) x[j] |= y[j];
    return x;
}
string name(const Mask& m) {
    string s;
    for (auto v:m) {
        char buf[17];
        std::snprintf(buf,sizeof buf,"%016lx",static_cast<unsigned long>(v));
        s += buf;
    }
    return s.substr(s.find_first_not_of('0'));
}
void write(std::ostream& f, const Product& p) {
    f<<name(p.parent)<<'\t'<<name(p.left)<<'\t'<<name(p.right)<<'\n';
}
struct Four {
    const Graph& g;
    std::array<U,4> atoms;
    Mask span(U v) const {
        Mask m{};
        for (U j=0;j<4;++j)
            if (v&(1u<<j)) m=merge(m,g.spans[g.nodes[atoms[j]].span].m);
        return m;
    }
    std::array<Product,3> splits(Pairing p) const {
        auto [a,b]=p.clusters();
        std::array<Product,3> result;
        U i=0;
        for (U m:{a,b,15u}) {
            U l = m & -m;
            // Each proper clade has two or three atoms, two children.
            for (U q:{a,b}) if (q != m && !(q&~m)) l=q;
            auto left=span(l),right=span(m^l);
            if (right < left) std::swap(left,right);
            result[i++] = {span(m),left,right};
        }
        return result;
    }
};
struct Discover {
    const Graph& g;
    const Observations& obs;
    const vector<Response>& in;
    vector<Response> out;
    vector<U> eligible;
    std::map<Mask,U> old_labels;
    std::unordered_set<Wide> old_products;
    std::set<Product> offered;
    bool known(const Product& v) const {
        auto a=old_labels.find(v.left), b=old_labels.find(v.right);
        return a!=old_labels.end() && b!=old_labels.end() &&
               old_products.contains((Wide(a->second)<<32)|b->second);
    }
    Wide state{0x36d5f68577a1c915ULL};
    U pick(U n) {
        Wide z=(state+=0x9e3779b97f4a7c15ULL);
        z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
        z=(z^(z>>27))*0x94d049bb133111ebULL;
        return U((__uint128_t(z^(z>>31))*n)>>64);
    }
    bool leaf(U i) const { return g.nodes[i].start == g.nodes[i].stop; }
    Arc sample(U i) {
        auto& v=g.nodes[i];
        return g.arcs[v.start+pick(v.stop-v.start)];
    }
    Discover(const Graph& grammar,const Observations& o,const vector<Response>& p)
      : g(grammar), obs(o), in(p), out(p.size()) {
        vector<bool> seen(in.size());
        for (U i=id(in.size());i--;) {
            const auto& r=g.nodes[i];
            if (r.span==g.root()) { seen[i]=true; out[i]=obs.tips[0]; }
            check(seen[i] && join(in[i],out[i]).cost==629,"bad exterior");
            if (bits(g.spans[r.span].m)>=4) eligible.push_back(i);
            for (U j=r.start;j<r.stop;++j) {
                auto [a,b]=g.arcs[j];
                if (!seen[a]) { seen[a]=true; out[a]=join(out[i],in[b]); }
                if (!seen[b]) { seen[b]=true; out[b]=join(out[i],in[a]); }
            }
        }
        for (U i=0;i<g.spans.size();++i) old_labels[g.spans[i].m]=i;
        old_products.reserve(4000000);
        for (auto [x,y]:g.arcs)
            old_products.insert((Wide(g.nodes[x].span)<<32)|g.nodes[y].span);
    }
    void run(const string& prefix,U draws,U budget,const char* match) {
        std::map<std::array<U,4>,U> needed;
        U remaining=0;
        if (match) {
            std::ifstream records(match);
            string header;
            std::getline(records,header);
            std::array<U,15> row;
            while (records>>row[0]) {
                for (U j=1;j<row.size();++j) check(bool(records>>row[j]),"match read");
                if (row[10]!=630) continue;
                ++needed[{row[1],row[12],row[13],row[14]}];
                ++remaining;
            }
            check(records.eof() && remaining,"match unavailable");
        }
        std::ofstream attempts(prefix+"paths.tsv"), stats(prefix+"prices.tsv");
        std::array<std::ofstream,4> panels;
        std::array<U,2> taken{};
        for (U i=0;i<4;++i) {
            panels[i].open(prefix+string(i&1?"up":"flat")+string(i&2?"-end.tsv":"-bridge.tsv"));
            panels[i]<<"parent\tleft\tright\n";
        }
        attempts<<"draw\tshape\tparent\ta\tb\tc\td\tfirst_side\tswap\tsecond_swap\tfirst\tfinal\tbridges\tending\tclades\n";
        std::map<std::pair<U,U>,Wide> prices;
        std::map<std::array<U,4>,Wide> classes;
        for (U j=0;j<draws;++j) {
            U parent=eligible[pick(id(eligible.size()))];
            auto [l,r]=sample(parent);
            if (leaf(l) || (!leaf(r)&&pick(2))) std::swap(l,r);
            auto [a,b]=sample(l);
            U c,d;
            bool balanced=!leaf(r) && ((leaf(a)&&leaf(b)) || !pick(2));
            if (balanced) {
                auto right=sample(r);
                c=right.x;
                d=right.y;
            } else {
                if (leaf(a) || (!leaf(b)&&pick(2))) std::swap(a,b);
                c=b;
                d=r;
                auto base=sample(a);
                a=base.x;
                b=base.y;
            }
            Four f{g,{a,b,c,d}};
            Pairing old = balanced ? Pairing{1,2,4,8,E} : Pairing{1,2,8,E,4};
            auto get=[&](U x)->const Response& {return x==E?out[parent]:in[f.atoms[std::countr_zero(x)]];};
            auto price=[&](Pairing p){
                return join(join(join(get(p.x),get(p.y)),get(p.s)),join(get(p.z),get(p.t))).cost;
            };
            check(price(old)==629,"bad sampled quartet");
            for (U side=0;side<2;++side) for (U i=0;i<2;++i) {
                auto step=(side?old.flip():old).swap(i);
                U mid=price(step);
                check(mid>=629,"unexpected single improvement");
                for (U k=0;k<2;++k) {
                    auto end=step.flip().swap(k);
                    U last=price(end);
                    ++prices[{mid,last}];
                    if (last<629) {
                        std::ofstream hit(prefix+"gain.tsv",std::ios::app);
                        hit<<"parent\tleft\tright\n";
                        for (auto& s:f.splits(end)) write(hit,s);
                        check(false,"strict gain found, reprice gain.tsv with J");
                    }
                    if (last!=629 || mid>630) continue;
                    // Tabulate each terminal path up to the quota for its stratum.
                    if (taken[mid-629]>=budget || (match && (mid!=629 || !remaining))) continue;
                    auto [x,y]=end.clusters();
                    auto m=f.span(x),n=f.span(y);
                    auto bridge=f.splits(step);
                    auto finish=f.splits(end);
                    U bridges=0,ends=0,clades=(!old_labels.contains(m))+(!old_labels.contains(n));
                    for (auto& u:bridge) bridges+=!known(u);
                    for (auto& u:finish) ends+=!known(u);
                    ++classes[{mid,bridges,ends,clades}];
                    if (!ends) continue;
                    std::array<U,4> tag{U(balanced),bridges,ends,clades};
                    if (match ? !needed[tag] : (mid==629 && clades!=2)) continue;
                    bool duplicate=true;
                    for (auto& u:finish) if (!known(u)&&!offered.contains(u)) duplicate=false;
                    if (duplicate) continue;
                    if (match) { --needed[tag]; --remaining; }
                    for (auto& u:finish) if (!known(u)) {
                        offered.insert(u);
                        write(panels[mid-629+2],u);
                    }
                    for (auto& u:bridge) if (!known(u)) write(panels[mid-629],u);
                    ++taken[mid-629];
                    attempts<<j<<'\t'<<balanced<<'\t'<<parent<<'\t'<<a<<'\t'<<b<<'\t'<<c<<'\t'<<d
                            <<'\t'<<side<<'\t'<<i<<'\t'<<k<<'\t'<<mid<<'\t'<<last<<'\t'<<bridges<<'\t'<<ends<<'\t'<<clades<<'\n';
                }
            }
        }
        std::ofstream report(prefix+"classes.tsv");
        report<<"first\tbridges\tending\tclades\tdraws\n";
        for (auto [path,n]:classes)
            report<<path[0]<<'\t'<<path[1]<<'\t'<<path[2]<<'\t'<<path[3]<<'\t'<<n<<'\n';
        stats<<"first\tfinal\torientations\n";
        for (auto [path,n]:prices) stats<<path.first<<'\t'<<path.second<<'\t'<<n<<'\n';
        for (auto& s:panels) check(bool(s.flush()),"panel write");
        check(attempts.flush() && stats.flush(),"path write");
        check(!remaining,"not enough matches");
        std::cout<<"retained "<<taken[0]<<" neutral and "<<taken[1]<<" uphill paths\n";
    }
};
} // namespace
int main(int argc,char** argv) try {
    check(argc==7 || argc==8,"expected OBS GRAMMAR COUNT PREFIX DRAWS LIMIT [MATCH]");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2],N{argv[3]},&obs,629,&profiles);
    Discover(g,obs,profiles).run(argv[4],std::stoul(argv[5]),std::stoul(argv[6]),argv[7]);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"two-step audit "<<e.what()<<'\n';
    return 1;
}
