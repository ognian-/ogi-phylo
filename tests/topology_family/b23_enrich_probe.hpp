// Inputs are physical donor IDs from the historical B22 chart. All lists
// retain probe numbers so predictions can be tied to the literal donor.
#pragma once
#include "b22_enrich_donor.hpp"
#include <unordered_map>
namespace {
struct Hash {
    size_t operator()(const Mask& m) const {
        Wide v=0x9e3779b97f4a7c15ull;
        for(auto w:m)v=(v^w)*0xa24baed4963ee407ull;
        return v^(v>>32);
    }
};
struct Paid {
    Search& s;
    std::unordered_map<Mask,U,Hash> lookup;
    U rank(const Mask& key) {
        auto [p,_]=lookup.emplace(key,id(lookup.size()));
        return p->second;
    }
    static Wide edge(U a,U b){return (Wide(std::min(a,b))<<32)|std::max(a,b);}
    Paid(Search& search,const string& path):s(search) {
        lookup.reserve(500000);
        for(auto& sp:s.g.spans)rank(sp.m);
        std::ifstream list(path);
        string file;
        U seen=0;
        while(std::getline(list,file)) {
            std::ifstream source(file);string line;
            std::getline(source,line);
            if(!seen++) {
                check(line=="state\tmask\tnamed_count\tchildren","expected A19");
                continue;
            }
            check(line=="parent\tleft\tright","menu header");
            string p,a,b;
            while(source>>p>>a>>b) {
                rank(mask(p));auto child=rank(mask(a)),other=rank(mask(b));
                s.old.insert(edge(child,other));
            }
            check(source.eof(),"input menu");
        }
        check(list.eof()&&seen==31&&s.old.size()==6015463,"owned rule inventory");
    }
};
Wide encode(const N& n) {
    long exponent{};
    const auto m=mpz_get_d_2exp(&exponent,n.get_mpz_t());
    check(n>0&&exponent>0&&exponent<4096,"route mass");
    return (Wide(exponent)<<52)|Wide(m*(Wide(1)<<52));
}
struct Candidate {
    U probe{};
    Tripod t;
    U cost{},fresh{};
    Wide base{},receiver{};
};
struct Reader {
    std::ifstream in;
    string s;
    explicit Reader(const string& path):in(path) {
        std::getline(in,s);
        check(s=="probe\tp\tc\tx\ty\tz\tcost\tfresh\tlocal\treceiver","probe header");
    }
    bool next(Candidate& c) {
        if(!std::getline(in,s)) {check(in.eof(),"probe read");return false;}
        const char* p=s.data();const char* end=p+s.size();
        auto read=[&] {
            auto k=number(p,end);
            check(p!=end&&*p++=='\t',"probe separator");
            return k;
        };
        c.probe=read();
        c.t={read(),read(),read(),read(),read()};
        c.cost=read();c.fresh=read();
        auto first=std::from_chars(p,end,c.base);
        check(first.ec==std::errc{}&&first.ptr!=end&&*first.ptr=='\t',"probe weight");
        auto last=std::from_chars(first.ptr+1,end,c.receiver);
        check(last.ec==std::errc{}&&last.ptr==end&&c.receiver>=c.base&&c.cost>=629,"probe history");
        return true;
    }
};
}
