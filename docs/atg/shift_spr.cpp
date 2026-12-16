// Offline unrooted SPR control. Input uses terminal 0 for the fixed reference.
// All variables in this driver are local to the current dataset or traversal.
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <numeric>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#include <fstream>

using namespace std;
using bits = uint64_t;
struct mask { bits v[4]; };
using row = array<int,3>;
using graph = vector<row>;
struct move_id {
    int pivot{}, carry{}, u{}, v{}, depth{}, score{}, flips{}, changed{};
    bits hash{};
    void print() const {
        cout << ' ' << pivot << ' ' << carry << ' ' << u << ' ' << v << ' '
             << depth << ' ' << score << ' ' << flips << ' ' << changed;
    }
};
bits mix(bits x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x^(x>>30))*0xbf58476d1ce4e5b9ULL;
    x = (x^(x>>27))*0x94d049bb133111ebULL;
    return x^(x>>31);
}
bits disjoint(mask a, mask b) {
    return ~((a.v[0]&b.v[0]) | (a.v[1]&b.v[1]) | (a.v[2]&b.v[2]) | (a.v[3]&b.v[3]));
}
mask join(mask a, mask b) {
    bits d=disjoint(a,b);
    mask out{};
    for (int i=0;i<4;i++) out.v[i]=(a.v[i]&b.v[i]) | (d&(a.v[i]|b.v[i]));
    return out;
}
bits different(mask a, mask b) {
    return ((a.v[0]^b.v[0]) | (a.v[1]^b.v[1]) | (a.v[2]^b.v[2]) | (a.v[3]^b.v[3]));
}

int slot(const row& r, int x) {
    auto p = find(r.begin(),r.end(),x);
    assert(p!=r.end());
    return int(p-r.begin());
}
pair<int,int> others(const graph& g,int u,int parent) {
    int i=slot(g[u],parent);
    return {g[u][(i+1)%3],g[u][(i+2)%3]};
}
graph apply_move(graph g,const move_id& m) {
    auto [a,b]=others(g,m.pivot,m.carry);
    g[a][slot(g[a],m.pivot)]=b;
    g[b][slot(g[b],m.pivot)]=a;
    g[m.u][slot(g[m.u],m.v)]=m.pivot;
    g[m.v][slot(g[m.v],m.u)]=m.pivot;
    g[m.pivot]={m.carry,m.u,m.v};
    return g;
}

struct spr_scan {
    const graph& g;
    const int leaves, words, offset;
    const bool oracle;
    const int barrier;
    vector<vector<mask>> msg, stack;
    vector<int> cost;
    vector<mask> initial;
    vector<bits> debit;
    int start{}, allowance{}, pivot{}, carry{};
    move_id best{};
    vector<move_id> equal;
    uint64_t cases{}, distant{}, improved{}, far_improved{}, neutral{}, far_neutral{};
    uint64_t joins{}, comparisons{}, neutral_comparisons{}, attachment{}, propagated{}, directed{};
    spr_scan(const graph& g,const vector<vector<mask>>& data,int offset,bool oracle,int uphill=0):
        g(g),leaves(data.size()),words(data.front().size()),offset(offset),oracle(oracle),barrier(uphill),
        msg(3*g.size()),stack(g.size()),cost(3*g.size()),initial(words),debit(words) {
        for(int i=0;i<leaves;i++) msg[3*i]=data[i];
    }
    int id(int u,int parent) const {return 3*u+slot(g[u],parent);}
    // This directed message excludes parent. Every edge is processed twice.
    const mask* branch(int u,int parent) {
        const int index=id(u,parent);
        auto& m=msg[index];
        if(!m.empty()) return m.data();
        assert(u>=leaves);
        auto [a,b]=others(g,u,parent);
        auto left=branch(a,u),right=branch(b,u);
        int c=cost[id(a,u)]+cost[id(b,u)];
        m.resize(words);
        for(int w=0;w<words;w++) {
            c+=popcount(disjoint(left[w],right[w]));
            m[w]=join(left[w],right[w]);
        }
        joins+=words;
        cost[index]=c;
        return m.data();
    }
    int price() {
        int root=g[0][0];
        auto a=branch(root,0),b=branch(0,root);
        int score=offset+cost[id(root,0)];
        for(int w=0;w<words;w++) score+=popcount(disjoint(a[w],b[w]));
        comparisons+=words;
        return score;
    }
    void candidate(int u,int v,int depth,const mask* outward,const mask* target,const mask* moved) {
        ++cases;
        distant+=depth>=6;
        int penalty=0;
        // The pruned residual tree has the same price no matter which
        // edge holds its temporary root. Only carried-edge costs change.
        int w=0;
        for(;w<words;w++) {
            penalty+=popcount(disjoint(join(outward[w],target[w]),moved[w]));
            if(!oracle && penalty>allowance+barrier) {
                attachment+=w+1;
                comparisons+=w+1;
                return;
            }
        }
        attachment+=words;
        comparisons+=words;
        move_id offer{pivot,carry,u,v,depth,start+penalty-allowance};
        if(oracle) {
            cout << "raw";
            offer.print();
            cout << '\n';
        }
        if(penalty<allowance) {
            ++improved;
            far_improved+=depth>=6;
            if(offer.score<best.score) best=offer;
        } else if(penalty==allowance) {
            ++neutral;
            far_neutral+=depth>=6;
        }
        if((!barrier && penalty==allowance) ||
           (barrier && penalty>allowance && penalty<=allowance+barrier) || barrier>3) {
            for(w=0;w<words;w++) {
                mask now=join(outward[w],target[w]);
                offer.flips+=popcount(disjoint(now,moved[w])^debit[w]);
                offer.changed+=popcount(different(initial[w],now));
            }
            neutral_comparisons+=2*words;
            attachment+=words;
            offer.hash=mix((uint64_t(pivot)<<48) ^ (uint64_t(carry)<<32) ^
                           (uint64_t(u)<<16) ^ v);
            equal.push_back(offer);
        }
    }
    void visit(int p,int u,int depth,const mask* previous,const mask* moved,bool keep_nni) {
        if(u<leaves) return;
        auto [a,b]=others(g,u,p);
        auto ma=branch(a,u),mb=branch(b,u);
        auto& tmp=stack[depth];
        if(tmp.empty()) tmp.resize(words);
        for(int i=0;i<2;i++) {
            int v=i?b:a;
            const auto* side=i?ma:mb;
            const auto* target=i?mb:ma;
            const bool price=depth>1 || keep_nni;
            if(!price && v<leaves) continue;
            for(int w=0;w<words;w++) tmp[w]=join(previous[w],side[w]);
            propagated+=words;
            if(price) candidate(u,v,depth,tmp.data(),target,moved);
            visit(u,v,depth+1,tmp.data(),moved,keep_nni);
        }
    }
    void run() {
        start=price();
        best.score=start;
        for(pivot=leaves;pivot<int(g.size());pivot++) {
            for(int s:g[pivot]) {
                carry=s;
                auto [a,b]=others(g,pivot,s);
                auto x=branch(a,pivot),y=branch(b,pivot),m=branch(s,pivot);
                allowance=0;
                for(int w=0;w<words;w++) {
                    initial[w]=join(x[w],y[w]);
                    debit[w]=disjoint(initial[w],m[w]);
                    allowance+=popcount(debit[w]);
                }
                directed+=words;
                comparisons+=words;
                // The four encodings of each NNI reduce to one canonical
                // choice of pivot and carried arm. More distant moves are unique.
                visit(pivot,a,1,y,m,pivot<a && s<b);
                visit(pivot,b,1,x,m,pivot<b && s<a);
            }
        }
        assert(cases==uint64_t(2*(leaves-3))*(2*leaves-7));
    }
    uint64_t work() const {
        return joins+directed+propagated+attachment+comparisons+neutral_comparisons;
    }
    void print() const {
        cout << "scan " << start << ' ' << cases << ' ' << distant << ' ' << improved << ' '
             << far_improved << ' ' << neutral << ' ' << far_neutral << ' ' << work()
             << ' ' << joins << ' ' << directed << ' ' << propagated << ' ' << attachment
             << ' ' << comparisons << ' ' << neutral_comparisons;
        best.print();
        cout << '\n';
    }
};

// Interleave three deterministic orderings of the neutral neighbors.
// Rank one maximizes the number of sites that exchange a point; then
// the number of sites changing attachment masks. Repeated carried
// components do not claim all the follow-up scans.
vector<pair<int,move_id>> rank_candidates(const vector<move_id>& offers,int count) {
    vector<pair<int,move_id>> selected;
    if(count==0) return selected;
    array<vector<int>,3> order;
    array<size_t,3> cursor{};
    for(int k=0;k<3;k++) {
        auto key=[&](const move_id& m) {
            if(k==0) return tuple(m.flips,m.changed,m.depth,m.hash);
            if(k==1) return tuple(m.depth,m.changed,m.flips,m.hash);
            return tuple(0,0,0,m.hash);
        };
        auto& ids=order[k];
        ids.resize(offers.size());
        iota(ids.begin(),ids.end(),0);
        sort(ids.begin(),ids.end(),[&](int a,int b){return key(offers[a])>key(offers[b]);});
    }
    set<pair<int,int>> seen;
    vector<bool> chosen(offers.size());
    while(int(selected.size())<count) {
        auto k=selected.size()%3;
        auto& pos=cursor[k];
        while(pos<offers.size()) {
            auto& m=offers[order[k][pos]];
            if(seen.emplace(m.pivot,m.carry).second) break;
            ++pos;
        }
        if(pos==offers.size()) break;
        chosen[order[k][pos]]=true;
        selected.emplace_back(k,offers[order[k][pos++]]);
    }
    // Exhaust the remaining tied moves in deterministic index order
    // when the budget outlasts the diversity pass.
    for(size_t i=0;i<offers.size() && int(selected.size())<count;i++)
        if(!chosen[i]) selected.emplace_back(3,offers[i]);
    return selected;
}

int main(int argc,char** argv) {
    const bool oracle=argc==3 && string(argv[2])=="oracle";
    const bool uphill=argc==3 && string(argv[2])=="uphill";
    const bool full=argc==3 && string(argv[2])=="full";
    if(argc<2 || argc>3 || (argc==3 && !oracle && !uphill && !full)) return 2;
    int limit=atoi(argv[1]);
    const auto begin=clock();
    int n,sites,expected,offset;
    if(!(cin>>n>>sites>>expected>>offset) || n<4 || n>4096 || sites<=0 || sites>100000) return 2;
    int words=(sites+63)/64;
    vector<vector<mask>> data(n,vector<mask>(words));
    for(auto& row:data) {
        string sequence;
        cin>>sequence;
        if(int(sequence.size())!=sites) return 2;
        for(int j=0;j<words*64;j++) {
            auto pos=string("ACGT").find(j<sites?sequence[j]:'A');
            if(pos>=4) return 2;
            row[j/64].v[pos]|=bits(1)<<(j%64);
        }
    }
    graph g(2*n-2);
    for(auto& r:g) if(!(cin>>r[0]>>r[1]>>r[2])) return 2;
    auto finish=[&] {
        // Linux reports the current executable's resident high-water mark
        // here. getrusage can include the Python parent's peak before exec.
        ifstream status("/proc/self/status");
        string field;
        long peak=0;
        while(status>>field) {
            if(field=="VmHWM:") { status>>peak; break; }
            getline(status,field);
        }
        cout << "cost " << (clock()-begin)*1000000/CLOCKS_PER_SEC << ' ' << peak << '\n' << flush;
    };
    spr_scan direct(g,data,offset,oracle,full?1000000:uphill?3:0);
    direct.run();
    assert(direct.start==expected);
    direct.print();
    vector<pair<int,move_id>> picks;
    if(full) {
        assert(direct.equal.size()==direct.cases);
        assert(limit>=int(direct.cases));
        for(auto& m:direct.equal) picks.emplace_back(3,m);
    } else if(uphill) {
        array<vector<move_id>,3> bands;
        for(auto& m:direct.equal) bands[m.score-expected-1].push_back(m);
        cout << "bands " << bands[0].size() << ' ' << bands[1].size() << ' ' << bands[2].size() << '\n';
        array<vector<pair<int,move_id>>,3> options;
        for(int i=0;i<3;i++) options[i]=rank_candidates(bands[i],limit);
        for(int i=0;i<limit;i++) for(auto& seq:options)
            if(i<int(seq.size())) picks.push_back(seq[i]);
    } else picks=rank_candidates(direct.equal,limit);
    finish();
    for(auto& [policy,move]:picks) {
        auto changed=apply_move(g,move);
        spr_scan follow(changed,data,offset,oracle);
        follow.run();
        assert(follow.start==move.score && follow.best.score<=expected);
        cout << "seed " << policy;
        move.print();
        cout << '\n';
        follow.print();
        finish();
    }
}
