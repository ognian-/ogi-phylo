// Share A19 observation checks, physical grammar recount and exterior envelopes.
#pragma once
#define main a19_distance_main
#include "a19_enrich_distance.cpp"
#undef main


namespace {

struct Offer {
    U p, x, y, z;
    Wide count{};
    int loose{}, original{}, reserved{};
};
constexpr U bit(U a){return U(1)<<a;}
constexpr U f(U a,U b){return a&b?a&b:a|b;}
int lower(U old,U alt,U options){
    check(options,"empty exterior");
    int v=1;
    for(U opts=options;opts;opts&=opts-1){
        U q=std::countr_zero(opts);
        v=std::min(v,int(!(q&alt))-int(!(q&old)));
    }
    return v;
}
} // namespace
