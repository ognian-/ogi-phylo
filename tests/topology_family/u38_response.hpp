// Included inside Chart<W>. Keys live for one center, one choice of
// the third operand and (for the sparse test) one physical price bucket.
struct Response {
    enum Field { centers, profiles, cells, bins, spent_rows, keys, distinct, unshifted,
        hits, translated, negative, retry, trivial, words, lookups, compared, same,
        tie_writes, tie_reads, installs, emitted, saved_pairs, digest_hits, length };
    std::array<Word,length> z{};
    std::string kind;
    bool reverse=false, collide=false;
    Response() {
        auto mode=std::getenv("U38_CHART");
        if (!mode) throw std::runtime_error("missing chart mode");
        kind=mode;
        if (kind.starts_with("rev-")) reverse=true, kind.erase(0,4);
        if (kind.starts_with("clash-")) collide=true, kind.erase(0,6);
        if (kind!="literal" && kind!="full" && kind!="sparse" && kind!="constant")
            throw std::runtime_error("chart mode");
    }
    void inc(Field f, Word n=1) { z[f]+=n; }
    ~Response() {
        std::cerr << "response";
        for (auto v:z) std::cerr << ' ' << v;
        std::cerr << '\n';
    }
} stats;
using R=Response;
struct Reply {
    int price=0, failed=-1, shift=0;
    std::vector<int> ties, offsets;
};
struct HashResponse {
    Response *stats;
    template<class P> Word operator()(const P &v) const {
        stats->inc(R::words,v.size());
        Word key=0;
        for (auto z:v) key=(key^Word(z))*0x9e3779b97f4a7c15ull+(key>>23);
        return stats->collide ? 0 : key^(key>>32);
    }
};
struct EqualResponse {
    Chart *c;
    template<class P> bool operator()(const P &x,const P &y) const {
        c->pay(checks);
        c->stats.inc(R::digest_hits);
        if (x.size()!=y.size()) throw std::runtime_error("changed right to respond");
        for (unsigned j=0;j<x.size();++j) {
            c->stats.inc(R::compared);
            if (x[j]!=y[j]) return false;
        }
        c->stats.inc(R::same);
        return true;
    }
};
template<class P> using Directory=std::unordered_map<P,Reply,HashResponse,EqualResponse>;

void install(int a,int b,int price) {
    if (price>cap) return;
    pay(checks);
    stats.inc(R::installs);
    if (price<cap) cap=price, root={full,0,{}};
    root.edges.emplace_back(a,b);
    root.count+=arena[a].count*arena[b].count;
}
void save(Reply &reply,int b,int d) {
    if (reply.ties.empty() || d<reply.price) {
        reply.ties.clear();
        reply.price=d;
    }
    if (d==reply.price) {
        pay(checks);
        stats.inc(R::tie_writes);
        reply.ties.push_back(b);
    }
}
void emit(int a,const Reply &reply,int base,bool reuse) {
    if (reply.ties.empty() || base+reply.price>cap) return;
    for (int b:reply.ties) {
        stats.inc(R::tie_reads);
        if (reuse) stats.inc(R::emitted);
        install(a,b,base+reply.price);
    }
}

using Bins=std::map<int,Bucket>;
void vectors(const std::vector<Cell> &xs,const Bins &last) {
    // All legal cells are used, including ones currently over the cap.
    // The positions of z, hence their node ids, are fixed for the call.
    std::vector<const Cell*> columns;
    for (auto &[p,w]:last) for (auto z:w.values) columns.push_back(z);
    using Key=std::vector<int>;
    Directory<Key> by(0,HashResponse{&stats},EqualResponse{this});
    for (auto &x:xs) {
        Key v(columns.size());
        for (unsigned j=0;j<v.size();++j) {
            pay(exact);
            auto z=columns[j];
            v[j]=mismatch(x.p,z->p);
        }
        pay(probes);
        stats.inc(R::keys);
        int delta=v[stats.reverse ? v.size()-1 : 0];
        for (int &u:v) u-=delta;
        if (stats.reverse) std::reverse(v.begin(),v.end());
        auto [it,initial]=by.try_emplace(v);
        auto &reply=it->second;
        if (initial) {
            stats.inc(R::distinct);
            reply.shift=delta;
            for (unsigned j=0;j<v.size();++j) {
                auto z=columns[j];
                stats.inc(R::lookups);
                save(reply,z->node,z->price+v[stats.reverse ? v.size()-1-j : j]);
            }
        } else {
            stats.inc(R::hits);
            if (reply.shift!=delta) stats.inc(R::translated);
            stats.inc(R::saved_pairs,v.size());
        }
        // At fixed normalized v two vectors coincide exactly iff the
        // scalar offsets coincide. Keep this unshifted control separately.
        bool seen=false;
        for (int d:reply.offsets) {
            stats.inc(R::lookups);
            if (d==delta) { seen=true; break; }
        }
        if (!seen) {
            reply.offsets.push_back(delta);
            stats.inc(R::unshifted);
        }
        emit(x.node,reply,x.price+delta,!initial);
    }
}
struct Part {
    Profile common{};
    Directory<Profile> by;
    Part(Chart *c,const Bucket &w):by(0,HashResponse{&c->stats},EqualResponse{c}) {
        c->pay(unions,w.values.size()-1);
        c->stats.inc(R::spent_rows,w.values.size());
        common=w.values.front()->p;
        for (unsigned j=1;j<w.values.size();++j)
            for (int i=0;i<W;++i) common[i]&=w.values[j]->p[i];
    }
};
// If x misses the union, every z contributes 1. Subtract that
// offset. If x hits the intersection, every z contributes 0. Both
// cases can now be represented by an all-ones nibble.
static Word nonempty(Word a) {
    return ((a|(a>>1)|(a>>2)|(a>>3))&0x1111111111111111ull)*15;
}
void responses(const std::vector<Cell> &xs,const Bins &last) {
    if (xs.empty()) return;
    stats.inc(R::centers);
    stats.inc(R::profiles,xs.size());
    stats.inc(R::bins,last.size());
    for (auto &[p,w]:last) stats.inc(R::cells,xs.size()*w.values.size());
    if (stats.kind=="full") {
        vectors(xs,last);
        return;
    }
    std::map<int,Part> parts;
    for (auto &x:xs) for (auto &[price,w]:last) {
        int base=x.price+price;
        if (base>cap) break;
        int offset=0;
        if (w.values.size()>1) {
            pay(probes);
            offset=mismatch(x.p,w.allowed);
            if (base+offset>cap) continue;
        }
        auto literal=[&]() {
            matches(w,x.p,cap-base,[&](auto z) {
                pay(exact);
                install(x.node,z->node,base+mismatch(x.p,z->p));
            });
        };
        if (w.values.size()==1 || stats.kind=="literal") {
            literal();
            continue;
        }
        auto &part=parts.try_emplace(price,this,w).first->second;
        pay(probes);
        stats.inc(R::keys);
        Profile key{};
        bool varies=false;
        for (int i=0;i<W;++i) {
            auto a=x.p[i]&w.allowed[i];
            auto v=a|~nonempty(a)|nonempty(x.p[i]&part.common[i]);
            key[stats.reverse ? W-1-i : i]=v;
            if (~v) varies=true;
        }
        if (!varies) {
            stats.inc(R::trivial);
            stats.inc(R::saved_pairs,w.values.size());
            for (auto z:w.values) install(x.node,z->node,base+offset);
            continue;
        }
        if (stats.kind=="constant") {
            literal();
            continue;
        }
        auto [it,initial]=part.by.try_emplace(key);
        auto &reply=it->second;
        int slack=cap-base-offset;
        if (initial) {
            stats.inc(R::distinct);
            reply.shift=offset;
        } else if (!reply.ties.empty() || slack<=reply.failed) {
            stats.inc(R::hits);
            if (offset!=reply.shift) stats.inc(R::translated);
            if (reply.ties.empty()) stats.inc(R::negative);
            stats.inc(R::saved_pairs,w.values.size());
            emit(x.node,reply,base+offset,true);
            continue;
        } else {
            stats.inc(R::retry);
        }
        // The filter promises all rows within the current bound. If no
        // such row exists, only a one-sided refusal is licensed.
        matches(w,x.p,cap-base,[&](auto z) {
            pay(exact);
            int d=mismatch(x.p,z->p)-offset;
            if (d<0) throw std::runtime_error("bad translation");
            if (d<=slack) save(reply,z->node,d);
        });
        if (reply.ties.empty()) reply.failed=slack;
        emit(x.node,reply,base+offset,false);
    }
}
