// Weighted coefficient products for children sharing a pure query region
// but admitting different transfers. At most one slot-2 continuation in JUMP.
#pragma once
struct Polynomial {
    std::vector<std::array<Z,4>> weights;
    std::vector<std::map<Key,Z>> prefix;
    std::map<Key,Z> adj;
    void compile(bool single,L cap,L &cells,L &adds) {
        prefix.resize(weights.size()+1);
        prefix[0][{}]=1;
        check(++cells<=cap,"prefix limit");
        for (int i=0;i<int(weights.size());++i) for (auto const &[k,b]:prefix[i]) {
            for (int j=0;j<4;++j) if (weights[i][j]) {
                if (single && j==2 && k[j]) continue;
                Key dest=k;
                ++dest[j];
                check(++adds<=16*cap,"product limit");
                auto [it,inserted]=prefix[i+1].try_emplace(dest,0);
                if (inserted) check(++cells<=cap,"prefix limit");
                it->second+=b*weights[i][j];
            }
        }
    }
    template<class Send>
    void reverse(Send put) {
        for (int i=int(weights.size())-1;i>=0;--i) {
            std::map<Key,Z> prev;
            for (auto const &[k,w]:adj) for (int j=0;j<4;++j) if (k[j] && weights[i][j]) {
                Key p=k;
                --p[j];
                auto it=prefix[i].find(p);
                if (it==prefix[i].end()) continue;
                put(i,j,w*it->second);
                prev[p]+=w*weights[i][j];
            }
            adj.swap(prev);
        }
        adj.clear();
    }
    void decode(Key k,Z &r,std::vector<int> &assignment,V &digits) const {
        Z q=pop(r,prefix.back().at(k));
        for (int i=int(weights.size())-1;i>=0;--i) {
            int j=0;
            for (;j<4;++j) if (k[j] && weights[i][j]) {
                Key p=k;
                --p[j];
                auto it=prefix[i].find(p);
                if (it==prefix[i].end()) continue;
                Z w=it->second*weights[i][j];
                if (q<w) { k=p; break; }
                q-=w;
            }
            check(j!=4,"missing prefix factor");
            assignment[i]=j;
            digits[i]=pop(q,weights[i][j]);
        }
        check(!q,"prefix remainder");
    }
    Z encode(Z high,std::vector<Arm> const &arms,V const &digits) const {
        Key key{};
        Z r=0;
        for (int i=0;i<int(weights.size());++i) {
            int j=arms[i].slot;
            ++key[j];
            r=combine(r,weights[i][j],digits[i]);
            for (int a=0;a<j;++a) if (key[a] && weights[i][a]) {
                Key p=key;
                --p[a];
                auto it=prefix[i].find(p);
                if (it!=prefix[i].end()) r+=it->second*weights[i][a];
            }
        }
        return combine(high,prefix.back().at(key),r);
    }
};
