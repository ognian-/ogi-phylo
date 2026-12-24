// Joint test of one-change columns at an unresolved port set. A site
// can use either orientation of any split with an allowed base on each
// side. Each uncovered site must pay at least one additional change.
// Input prices from the unpruned calculation are used for checks only.
#include <algorithm>
#include <bit>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
using U=unsigned;
using std::string;
using std::vector;
void ensure(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }

struct Node {
    U edges,a,b;
};
struct Work {
    U built{},masks{},tested{},cached{},relevant{},trees{},tests{},charged{};
};
struct Catalog {
    U n{},all{},root{},trivial{};
    vector<Node> nodes;
    std::map<U,vector<U>> sub;
    std::map<U,U> choices;
    const vector<U>& build(U mask) {
        auto [it,ok]=sub.try_emplace(mask);
        auto& current=it->second;
        if (!ok) return current;
        U edge=1u<<(mask-1);
        if (std::has_single_bit(mask)) {
            current.push_back(nodes.size());
            nodes.push_back({edge,U(std::countr_zero(mask)),0});
            trivial|=edge;
        } else {
            for (U a=(mask-1)&mask;a;a=(a-1)&mask) if (a&(mask&-mask)) {
                const auto& left=build(a);
                const auto& right=build(mask^a);
                for (U x:left) for (U y:right) {
                    current.push_back(nodes.size());
                    nodes.push_back({edge|nodes[x].edges|nodes[y].edges,x,y});
                }
            }
        }
        return current;
    }
    explicit Catalog(U ports):n(ports),all((1u<<n)-1),root(all>>1),trivial(1u<<(root-1)) {
        const auto& t=build(root);
        ensure(t.size()==(n<=3?1:n==4?3:n==5?15:105),"incomplete port tree pool");
    }
    // A bit names the side of a split which omits the last port.
    U allowed(U column,Work& w) {
        auto [p,ok]=choices.try_emplace(column);
        if (ok) {
            U common[64]{15};
            for (U i=1;i<=all;++i)
                common[i]=common[i&(i-1)]&(column>>(4*std::countr_zero(i)));
            ensure(!common[all],"site has a common letter");
            for (U i=1;i<=root;++i)
                if (common[i] && common[all^i]) p->second|=1u<<(i-1);
            w.masks+=all; w.tested+=root;
        } else ++w.cached;
        return p->second;
    }
    U missing(const vector<U>& sites,Work& w) {
        vector<U> required;
        for (U v:sites) {
            U mask=allowed(v,w);
            // Empty means its distinct-base bound already pays >=2.
            if (mask && !(mask&trivial)) required.push_back(mask);
        }
        w.relevant=required.size();
        U low=w.relevant;
        for (U t:sub.at(root)) {
            U missed=0;
            ++w.trees;
            for (U q:required) {
                ++w.tests;
                missed+=!(nodes[t].edges&q);
                if (missed>=low) break;
            }
            low=std::min(low,missed);
            if (!low) break;
        }
        return low;
    }
    U resolve(const vector<U>& sites,Work& w) const {
        const auto& pool=sub.at(root);
        vector<U> total(pool.size()),cost(nodes.size()),label(nodes.size());
        for (U v:sites) {
            for (U i=0;i<nodes.size();++i) {
                auto k=nodes[i];
                if (std::has_single_bit(k.edges)) {
                    label[i]=15&(v>>(4*k.a));
                } else {
                    U x=label[k.a],y=label[k.b];
                    label[i]=(x&y)?x&y:x|y;
                    cost[i]=cost[k.a]+cost[k.b]+!(x&y);
                    ++w.charged;
                }
            }
            for (U i=0;i<pool.size();++i) {
                U t=pool[i];
                total[i]+=cost[t]+!(label[t]&(v>>(4*(n-1))));
                ++w.charged;
            }
        }
        return *std::min_element(total.begin(),total.end());
    }
};
}

int main(int argc,char** argv) try {
    ensure(argc==2,"CONFLICTS");
    std::ifstream input(argv[1]);
    string line;
    std::getline(input,line);
    ensure(line.starts_with("profile\td\th\touter\tinner\tbase\tpatterns\tcases\tprices\tbest\t"),"wrong columns");
    std::map<U,Catalog> catalogs;
    U next=0;
    std::cout << "profile\tports\tstrict\tjoint\texact\tbuilt\tmasks\ttested\tcached\trelevant\ttrees\ttests\tcharged\n";
    while (std::getline(input,line)) {
        std::istringstream row(line);
        U id,d,h,a,b,base,cases,prices,best,extra,subsets,splits,probes,edges,greedy,calls,packed;
        string patterns;
        row>>id>>d>>h>>a>>b>>base>>patterns>>cases>>prices>>best>>extra>>subsets>>splits
           >>probes>>edges>>greedy>>calls>>packed;
        ensure(bool(row) && a+b>=2 && a+b<=6 && d+h<=2 && prices>=cases && cases && id<=next,"invalid class");
        if (id<next) continue;
        ++next;
        vector<U> sites;
        if (patterns!="-") {
            std::replace(patterns.begin(),patterns.end(),',',' ');
            std::istringstream words(patterns);
            U z;
            while (words>>std::hex>>z) sites.push_back(z);
            ensure(words.eof() && !sites.empty(),"invalid pattern");
        }
        Work w;
        U floor=base+sites.size()+extra,strict=floor+packed,joint=0,exact=0;
        if (strict<629) {
            auto [it,new_pool]=catalogs.try_emplace(a+b,a+b);
            auto& pool=it->second;
            if (new_pool) w.built=pool.nodes.size();
            joint=floor+pool.missing(sites,w);
            ensure(joint>=strict,"missing a forced conflict");
            if (joint<629) exact=base+pool.resolve(sites,w);
        }
        U observed=exact?exact:joint?joint:strict;
        ensure(observed>=629 && observed<=best && (!exact || exact==best),"wrong mixed decision");
        std::cout << id << '\t' << a+b << '\t' << strict << '\t' << joint << '\t' << exact
                  << '\t' << w.built << '\t' << w.masks << '\t' << w.tested << '\t' << w.cached
                  << '\t' << w.relevant << '\t' << w.trees << '\t' << w.tests << '\t' << w.charged << '\n';
    }
    ensure(input.eof() && std::cout.flush(),"truncated records");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B34 port bound: " << e.what() << '\n';
    return 1;
}
