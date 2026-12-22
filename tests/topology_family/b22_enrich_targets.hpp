#pragma once
#include "b22_enrich_donor.hpp"
namespace {
struct Basis {
    History& h;
    Search& s;
    const Graph& g;
    struct Record {History::Key key; U probe; Tripod t;};
    vector<Record> bank;
    std::set<Rule> paid;
    string folder;
    void remember(string path) {
        std::ifstream in(path);
        string p,a,b;
        std::getline(in,p);
        check(p=="parent\tleft\tright","split menu");
        while(in>>p>>a>>b) {
            Rule r(mask(a),mask(b));
            if(!s.known(r))paid.insert(r);
        }
        check(in.eof(),"input menu");
    }
    Basis(History& history,const string& earlier,const string& old,const string& prefix)
      :h(history),s(history.s),g(history.g),folder(prefix) {
        for(auto tag : {"A.tsv","B.tsv"})remember(earlier+tag);
        for(auto tag : {"Na","Nb","Ua","Ub","Ra","Rb","Sa","Sb","extra","F0","F1","F2","A0","A1","A2"})
            remember(old+tag+".tsv");
        std::ifstream input(prefix+"bank.tsv");
        string row;
        std::getline(input,row);
        bank.reserve(5000000);
        while(std::getline(input,row)) {
            const char *p=row.data(),*end=p+row.size();
            auto next=[&] {
                auto i=number(p,end);
                if(p!=end)check(*p++=='\t',"evidence separator");
                return i;
            };
            Record r{{next(),next(),next()},next(),{next(),next(),next(),next(),next()}};
            check(p==end&&r.t.p<g.nodes.size()&&r.t.child<r.t.p&&r.t.x<r.t.child&&
                  r.t.y<r.t.child&&r.t.z<r.t.p,"bank IDs");
            check(h.key(r.t)==r.key&&(bank.empty()||bank.back().key<r.key),"bank order");
            bank.push_back(r);
        }
        check(input.eof()&&!bank.empty(),"evidence file");
    }
    U find(const Tripod& p) const {
        auto key=h.key(p);
        auto it=std::lower_bound(bank.begin(),bank.end(),key,[](const auto& a,auto b){return a.key<b;});
        return it!=bank.end()&&it->key==key?id(it-bank.begin()):none;
    }
    bool present(U a,U b) const {
        return s.old.contains((Wide(std::min(a,b))<<32)|std::max(a,b));
    }
    U charge(const Tripod& t,U& mid) const {
        auto [x,z,y]=h.key(t);
        mid=s.span(unite(s.label(t.x),s.label(t.z)));
        U key=(present(x,z)?0u:1u)|(mid!=none&&present(mid,y)?0u:2u);
        if(key) {
            auto rules=s.rules(t);
            for(U b=0;b<2;++b)if((key>>b&1)&&paid.contains(rules[b]))key^=1u<<b;
        }
        return key;
    }
    void append(vector<Rule>& dst,const Tripod& t,U what) const {
        auto rules=s.rules(t);
        for(U b=0;b<2;++b)if(what>>b&1)dst.push_back(rules[b]);
    }
};
}
