// Compare B30 and B31 by entire priced port vectors. Integer IDs are
// private to each run. Reintern both in a shared dictionary before
// transferring any of the previously checked mixed combinations.
#include <iomanip>
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"

namespace {
struct Audit : Projected {
    using Projected::Projected;

    struct Panel {
        Layer exterior, failed, interior;
        Wide work{};
    };

    Panel panel(const string& path, const string& grammar, const N& count) {
        outer={}; opened={}; closed={};
        charged={}; floor_miss={}; strength_miss={}; resolved_miss={}; degree=0;
        read(path);
        screen();
        check(!resolved_miss[0] && !resolved_miss[1] && !resolved_miss[2], "uncovered retained stem");
        Graph g;
        g.read(grammar,count);
        g.reverse();
        U x=compulsory(g,mask);
        Shell shell(g,obs,offset,x,false);
        collapse(shell);
        shell.compute(degree);
        Panel p;
        for (U d=0; d<=degree; ++d)
            for (const auto& [key,price]:shell.terminal[d])
                minimize(p.interior[d],translate(shell.s.bank,key),price);
        p.exterior=std::move(outer);
        p.failed=std::move(opened);
        p.work=shell.s.products;
        return p;
    }

    static bool covers(const Frontier& old,const Key& key,U price) {
        auto i=old.find(key);
        return i!=old.end() && i->second<=price;
    }

    static Wide hits(const Frontier& old,const Frontier& fresh) {
        Wide number=0;
        for (const auto& [key,price]:fresh) number+=covers(old,key,price);
        return number;
    }

    // A constant frontier size can conceal changed prices or a
    // substitution of entire keys. Emit complete masks of exceptions.
    void differences(const Panel& old,const Panel& fresh,const string& path) {
        std::ofstream out(path);
        out << "budget\tside\tprice\tother_price\tprofiles\n";
        for (U h=0;h<3;++h) for (U j=0;j<2;++j) {
            const auto &a=(j?fresh:old).interior[h], &b=(j?old:fresh).interior[h];
            std::vector<std::pair<string,U>> rows;
            for (auto& [k,c]:a) {
                if (covers(b,k,c)) continue;
                vector<string> names;
                for (auto label:k) if (label!=none) {
                    std::ostringstream s;
                    for (auto w:bank.profiles[label].sets)
                        s << std::hex << std::setfill('0') << std::setw(16) << w;
                    names.push_back(s.str());
                }
                std::sort(names.begin(),names.end());
                string name;
                for (auto& v:names) name+=(name.empty()?"":",")+v;
                auto p=b.find(k);
                rows.emplace_back((p==b.end()?"-":std::to_string(p->second))+"\t"+name,c);
            }
            std::sort(rows.begin(),rows.end());
            for (auto& [name,c]:rows)
                out << h << '\t' << (j?"fresh":"old") << '\t' << c << '\t' << name << '\n';
        }
        check(bool(out.flush()),"signature differences");
    }

    void compare(const Panel& old,const Panel& fresh) {
        std::cout << "outer_budget\tinner_budget\tprior_frontier\tfrontier\told_exterior\tnew_exterior"
                  << "\ttransferred_exterior\told_interior\tnew_interior\ttransferred_interior"
                  << "\told_pairs\tpairs\ttransferred\ttested\tsurvived\tprices\tbest\tprior_work\twork\n";
        for (U d=0; d<3; ++d) for (U h=0; h+d<=2; ++h) {
            const auto &a=old.failed[d], &b=fresh.failed[d], &x=old.interior[h], &y=fresh.interior[h];
            auto bx=hits(a,b), yx=hits(x,y);
            Frontier extra;
            for (const auto& [q,v]:y) if (!covers(x,q,v)) extra.emplace(q,v);
            Wide trials=open_trials, left=remaining, prices=scored;
            for (auto& [k,c]:b) {
                const auto& active=covers(a,k,c)?extra:y;
                for (auto& [q,v]:active) crossing(k,q,c+v);
                bank.trim();
            }
            check(open_trials-trials+bx*yx==b.size()*y.size(), "incomplete mixed partition");
            std::cout << d << '\t' << h << '\t' << old.exterior[d].size() << '\t' << fresh.exterior[d].size()
                      << '\t' << a.size() << '\t' << b.size() << '\t' << bx << '\t' << x.size()
                      << '\t' << y.size() << '\t' << yx << '\t' << a.size()*x.size() << '\t'
                      << b.size()*y.size() << '\t' << bx*yx << '\t' << open_trials-trials << '\t'
                      << remaining-left << '\t' << scored-prices << '\t' << offset+best << '\t'
                      << old.work << '\t' << fresh.work << std::endl;
        }
        check(best==goal && bool(std::cout.flush()), "new unresolved mixed price");
    }
};
}

int main(int argc,char** argv) try {
    check(argc==9 || argc==10,"OBS MASK OLD_DIR OLD_GRAMMAR COUNT NEW_DIR NEW_GRAMMAR COUNT [DIFF]");
    Audit a(argv[1],mask(argv[2]));
    auto before=a.panel(argv[3],argv[4],N(argv[5]));
    auto after=a.panel(argv[6],argv[7],N(argv[8]));
    if (argc==10) a.differences(before,after,argv[9]);
    a.compare(before,after);
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B31 mixed reuse: " << e.what() << '\n';
    return 1;
}
