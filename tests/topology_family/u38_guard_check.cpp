// Check every source, three-leaf graft, site and competitor. The
// certificate generator uses agreements after erasures. This verifier
// propagates actual clade and triple answers inside and outside each
// residual edge. Its state is bounded by the query count and 95 tips.
#include "u38_legacy.hpp"
#include <unordered_set>

namespace {
int count_bits(Mask a){return popcount(U(a))+popcount(U(a>>64));}
struct Hash {
    size_t operator()(Mask a)const{return U(a)*0x9e3779b97f4a7c15ull+U(a>>64);}
};
template<unsigned N>
struct Test {
    struct Code {
        array<U,N> v{};
        Code operator|(const Code &b)const{
            Code r;
            for(unsigned k=0;k<N;++k)r.v[k]=v[k]|b.v[k];
            return r;
        }
        Code operator^(const Code &b)const{
            Code r;
            for(unsigned k=0;k<N;++k)r.v[k]=v[k]^b.v[k];
            return r;
        }
        Code omit(const Code &b)const{
            Code r;
            for(unsigned k=0;k<N;++k)r.v[k]=v[k]&~b.v[k];
            return r;
        }
        void add(int b){v[b/64]|=U(1)<<(b%64);}
        int top()const{
            for(unsigned k=0;k<N;++k)if(v[k])return int(64*k+countr_zero(v[k]));
            return -1;
        }
        bool operator==(const Code &)const=default;
    };
    struct Label {
        Code a,b,c;
        Label plus(const Label &y)const{return {a|y.a,b|y.b,c|y.c};}
    };
    array<Mask,64*N> scope{};
    array<Label,n> tips{};
    array<Code,n> lost{};
    unordered_map<Mask,Code,Hash> single;
    array<Code,m> original{};
    array<Tree,m> base{};
    array<set<Mask>,m> names;
    set<Mask> maybe_old;
    unordered_set<U> differences;
    Code read(const Label &t,Mask x)const{
        Code r;
        for(unsigned k=0;k<N;++k)r.v[k]=t.a.v[k]&t.b.v[k]&~t.c.v[k];
        if(auto it=single.find(x);it!=single.end())r=r|it->second;
        return r;
    }
    void input(int length){
        if(!length||unsigned(length)>N*64)throw runtime_error("wrong panel");
        for(int j=0;j<length;++j){
            int d;cin>>d;
            Mask a=read_mask();
            if(d==1)single[a].add(j),scope[j]=a;
            else{
                Mask b=read_mask(),c=read_mask();
                if(d!=3||count_bits(a|b|c)!=3)throw runtime_error("bad triple");
                tips[id(a)].a.add(j);
                tips[id(b)].b.add(j);
                tips[id(c)].c.add(j);
                scope[j]=a|b|c;
            }
            for(Mask v=scope[j];v;v^=low(v))lost[id(v)].add(j);
        }
        for(int i=0;i<m;++i){
            for(int j=0;j<n-1;++j){
                Mask v=read_mask();
                Mask saved=v;
                names[i].insert(v);
                if(count_bits(v)==3)maybe_old.insert(v);
                Label l{};
                for(;v;v^=low(v))l=l.plus(tips[id(v)]);
                original[i]=original[i]|read(l,saved);
            }
            base[i].build(vector<Mask>(names[i].begin(),names[i].end()));
            cout<<"original "<<i;
            for(auto w:original[i].v)cout<<' '<<w;
            cout<<'\n';
        }
    }

    bool fails(Code d)const{
        // Any erasing set must hit a first surviving difference, then
        // another surviving one. For hidden damage allow two addresses,
        // one for each of the two putative inputs.
        int a=d.top();
        if(a<0)return true;
        for(Mask v=scope[a];v;v^=low(v)){
            Code reduced=d.omit(lost[id(v)]);
            int b=reduced.top();
            if(b<0)return true;
            if constexpr(N>1)
                for(Mask w=scope[b];w;w^=low(w))
                    if(reduced.omit(lost[id(w)]).top()<0)return true;
        }
        return false;
    }

    int challenge(Code response,int source){
        int result=0;
        for(int j=0;j<m;++j)if(j!=source){
            Code delta=response^original[j];
            if constexpr(N==1)differences.insert(delta.v[0]);
            if(fails(delta))result|=1<<j;
        }
        return result;
    }

    static constexpr int edges=2*(n-3)-1;
    array<Label,edges> tags;
    array<Code,edges> inside,outside,added;
    bool same(const Tree &t,Mask cut,Mask pair,Mask edge){
        set<Mask> tree{cut,pair,edge|cut};
        for(int h=0;h<edges;++h)if(t.a[h].a>=0){
            Mask v=t.a[h].mask;
            tree.insert(v!=edge&&(v&edge)==edge?v|cut:v);
        }
        return find(names.begin(),names.end(),tree)!=names.end();
    }
    void batch(int source){
        U tested=0,removed=0,queries=0,clash=0;
        Tree t;
        if(challenge(original[source],source))throw runtime_error("unprotected original");
        for(int a=0;a<n;++a)for(int b=a+1;b<n;++b)for(int c=b+1;c<n;++c){
            Mask x=Mask(1)<<a,y=Mask(1)<<b,z=Mask(1)<<c,cut=x|y|z;
            Label f=tips[a].plus(tips[b]).plus(tips[c]);
            Code common=read(f,cut);
            const array<Mask,3> pair{x|y,x|z,y|z};
            const array<Code,3> branch{read(tips[a].plus(tips[b]),x|y).omit(common),
                                       read(tips[a].plus(tips[c]),x|z).omit(common),
                                       read(tips[b].plus(tips[c]),y|z).omit(common)};
            const bool fixed=branch[0]==branch[1] && branch[0]==branch[2];
            const bool old=maybe_old.contains(cut);
            t.size=0;
            t.prune(base[source],2*n-2,cut);
            if(t.size!=edges)throw runtime_error("wrong residual");
            for(int h=0;h<edges;++h){
                auto [p,q,v]=t.a[h];
                if(p<0){
                    tags[h]=tips[id(v)];
                    inside[h]=Code{};
                }else{
                    tags[h]=tags[p].plus(tags[q]);
                    inside[h]=inside[p]|inside[q]|read(tags[h],v);
                }
                added[h]=read(f.plus(tags[h]),v|cut);
            }
            Code previous{};
            array<int,3> bad{};
            outside[edges-1]=common;
            for(int h=edges-1;h>=0;--h){
                auto [p,q,v]=t.a[h];
                Code from=outside[h]|added[h],all_here=inside[h]|from;
                if(p>=0){
                    outside[p]=from|inside[q];
                    outside[q]=from|inside[p];
                }
                if(old){
                    for(int k=0;k<3;++k){
                        if(same(t,cut,pair[k],v)){++removed;continue;}
                        ++tested;
                        ++queries;
                        int invalid=challenge(all_here|branch[k],source);
                        if(invalid){
                            cout<<"ambiguous "<<source<<' '<<a<<' '<<b<<' '<<c<<' '<<h<<' '<<k<<' '<<invalid<<'\n';
                            ++clash;
                        }
                    }
                    continue;
                }
                tested+=3;
                if(h==edges-1 || previous!=all_here){
                    previous=all_here;
                    for(int k=0;k<3;++k){
                        if(k && fixed)bad[k]=bad[0];
                        else{++queries;bad[k]=challenge(all_here|branch[k],source);}
                    }
                }
                for(int k=0;k<3;++k)if(bad[k]){
                    cout<<"ambiguous "<<source<<' '<<a<<' '<<b<<' '<<c<<' '<<h<<' '<<k<<' '<<bad[k]<<'\n';
                    ++clash;
                }
            }
        }
        cout<<"checked "<<source<<' '<<tested<<' '<<removed<<' '<<queries<<' '<<clash<<endl;
    }
    void run(int length){
        input(length);
        for(int i=0;i<m;++i)batch(i);
        if constexpr(N==1){
            vector<U> sorted(differences.begin(),differences.end());
            sort(sorted.begin(),sorted.end());
            for(auto v:sorted)cout<<"delta "<<v<<'\n';
        }
    }
};
}

int main(){
    int h,k;
    if(!(cin>>h>>k))throw runtime_error("no questions");
    if(h==1)Test<1>{}.run(k);
    else if(h==2)Test<5>{}.run(k);
    else throw runtime_error("unknown erasure model");
}
