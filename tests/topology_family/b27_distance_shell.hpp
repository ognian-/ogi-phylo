#pragma once
// The labels and *sets* of child-pair languages determine every
// bounded response. Ignore derivation multiplicities for pricing.
#define B26_SHELL_CONTROL
#include "b26_distance_proof.cpp"
namespace {
struct HashPairs {
    size_t operator()(const vector<Arc>& v)const {
        Wide z=1;
        for(auto [x,y]:v)z=(z^((Wide(x)<<32)|y))*0xbf58476d1ce4e5b9ull;
        return z;
    }
};
void collapse(Shell& a) {
    auto& s=a.s;
    auto& g=a.g;
    vector<U> image(g.nodes.size()),tips;
    std::unordered_map<vector<Arc>,U,HashPairs> states;
    Graph h;
    vector<Arc> here;
    for(U i=0;i<g.nodes.size();++i) {
        auto& p=g.nodes[i];
        here.clear();
        if(a.tips[i]!=none)here.push_back({none,s.bank.intern(s.obs.tips[a.tips[i]])});
        for(U j=p.start;j<p.stop;++j) {
            U l=image[g.arcs[j].x],r=image[g.arcs[j].y];
            if(l>r)std::swap(l,r);
            here.push_back({l,r});
        }
        std::sort(here.begin(),here.end());
        here.erase(std::unique(here.begin(),here.end()),here.end());
        auto [it,first]=states.try_emplace(here,id(h.nodes.size()));
        image[i]=it->second;
        if(!first)continue;
        U start=id(h.arcs.size());
        if(a.tips[i]==none)h.arcs.insert(h.arcs.end(),here.begin(),here.end());
        h.nodes.push_back({none,start,id(h.arcs.size()),0});
        tips.push_back(a.tips[i]);
    }
    check(image.back()+1==h.nodes.size(),"root image");
    h.total=g.total;
    std::cerr<<"collapse "<<g.nodes.size()<<" "<<h.nodes.size()<<" products "<<g.arcs.size()<<" "<<h.arcs.size()<<'\n';
    g=std::move(h);
    a.tips=std::move(tips);
    s.cells.resize(g.nodes.size());
}
}
