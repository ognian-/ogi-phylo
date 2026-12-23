#pragma once
#include "b24_cross_domains.hpp"
namespace {
struct Choice {
    U lower{none},upper{none},price{};
    Wide weight{};
};
struct Offer {
    Candidate c;
    U history{},middle{},left{},right{},sibling{},parent{};
    Wide key(U side) const {
        return side?Paid::edge(middle,sibling):Paid::edge(left,right);
    }
};
struct Pool {
    History& past;
    History& live;
    string root;
    vector<Offer> v;
    vector<U> forward;
    vector<N> inside,outside;
    U owned{};
    vector<U> order;
    History& history(U k) const {return k?live:past;}
    Search& search(U i) const {return history(v[i].history).s;}
    const vector<Node>& nodes(U i) const {return history(v[i].history).g.nodes;}
    U scope(U m) const {return m<inside.size()?0:m<owned?1:2;}
    void read() {
        // The acquisition recorded old ownership before generating
        // candidates. The only fresh masks added below are middles.
        for(auto h:{&past,&live}){h->s.old.clear();h->s.old.rehash(0);}
        std::unordered_map<Mask,U,Hash> lookup;
        lookup.reserve(2000000);
        auto rank=[&](const Mask& key) {
            auto [p,_]=lookup.emplace(key,id(lookup.size()));
            return p->second;
        };
        auto& g=live.g;
        for(auto& sp:g.spans)rank(sp.m);
        for(auto& sp:past.g.spans) {
            U index=rank(sp.m);
            check(index<g.spans.size(),"missing span");
            forward.push_back(index);
        }
        {
            std::ifstream in(root+"dormant.tsv");
            string p,a,b;
            std::getline(in,p);
            while(in>>p>>a>>b){rank(mask(p));rank(mask(a));rank(mask(b));}
            check(in.eof(),"dormant inventory");
        }
        owned=id(lookup.size());
        inside.resize(g.spans.size()+1);
        outside.resize(g.spans.size()+1);
        for(auto& n:g.nodes){inside[n.span]+=n.inside;outside[n.span]+=n.outside;}
        inside.pop_back();outside.pop_back();
        v.reserve(11000000);
        for(U k:{0u,1u}) {
            auto& h=history(k);
            Reader reader(root+(k?"fresh.tsv":"stale.tsv"));
            Candidate c{};
            auto span=[&](U i){auto j=h.g.nodes[i].span;return k?j:forward[j];};
            while(reader.next(c)) {
                auto t=c.t;
                U m=rank(unite(h.s.label(t.x),h.s.label(t.z)));
                auto x=span(t.x),z=span(t.z);
                check(c.fresh>0&&c.fresh<=3&&(m<owned||c.fresh==3),"charge");
                v.push_back({c,k,m,std::min(x,z),std::max(x,z),span(t.y),span(t.p)});
            }
        }
        order.resize(v.size());
        for(U i=0;i<v.size();++i)order[i]=i;
        std::sort(order.begin(),order.end(),[&](U a,U b) {
            return v[a].middle==v[b].middle?a<b:v[a].middle<v[b].middle;
        });
    }
};
}
