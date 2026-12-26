// All 95 choose 3 cuts. Pruning records a postorder, so the possible
// insertions below one core node form a contiguous interval. Answer
// changes at its endpoints suffice for the entire sweep.
#include "u38_legacy.hpp"

struct Question { Mask a,b,c; };
vector<Question> queries;
// Optional second census reports exact collisions on the selected panel.
U exact_mask=0;
array<Tree,m> base;
set<string> unchanged;
array<array<bool,n>,n> cherry;
int card(Mask a){return popcount(U(a))+popcount(U(a>>64));}

struct Hit {
    U count=0;
    int a,b,c,edge;
};
struct Row {
    bool deficient=false;
    array<Hit,4> history{};
};
struct Witness {
    int i,phase;
    U response;
    Hit move;
};
map<string,Witness> failed;
array<U,4> raw{},skip{},miss{};
unordered_map<U,Row> answers;
set<Mask> original_triples;
constexpr int top=183;
struct Sweep {
    Tree core;
    array<U,top+1> change{};
    U all_positions=0;
    array<U,3> variable{};
    int find(Mask v,bool exact){
        for(int j=0;j<top;++j)
            if((core.a[j].mask&v)==v)return !exact||core.a[j].mask==v ? j : -1;
        if(!exact)throw runtime_error("no meeting point");
        return -1;
    }
    void interval(int pos,bool inside,U bit){
        if(pos<0)return;
        // Outside a clade includes the edge that subtends the clade.
        int left=pos+2-2*card(core.a[pos].mask);
        if(!inside)all_positions|=bit;
        change[left]^=bit;
        change[pos+int(inside)]^=bit;
    }
    void prepare(int i,Mask cut,const array<Mask,3>& pair){
        core.prune(base[i],2*n-2,cut);
        if(core.size!=top)throw runtime_error("missing core edge");
        for(unsigned j=0;j<queries.size();++j){
            auto [a,b,c]=queries[j];
            U bit=U(1)<<j;
            auto split=[&](Mask target){
                for(int k=0;k<3;++k)if(pair[k]==target)variable[k]|=bit;
            };
            if(!b){
                Mask common=a&cut,residual=a&~cut;
                if(!residual){
                    if(a==cut)all_positions|=bit;
                    else split(a);
                }else if(!common||common==cut)interval(find(residual,true),common==cut,bit);
                continue;
            }
            Mask q=a|b|c,in=q&cut;
            if(!in)all_positions|=originals[i]&bit;
            else if(in==q)split(a|b);
            else if(card(in)==2){
                if(in==(a|b))all_positions|=bit;
            }else{
                int meet=find(q^in,false);
                if(c==in)interval(meet,false,bit);
                else{
                    auto t=core.a[meet];
                    interval(core.a[t.a].mask&(a|b) ? t.a : t.b,true,bit);
                }
            }
        }
    }
    string literal(const Hit &h,U answer){
        Tree tree;
        auto apply=[&](auto &self,int j)->int{
            auto node=core.a[j];
            int k;
            if(node.a<0)k=tree.leaf(id(node.mask));
            else{
                int a=self(self,node.a),b=self(self,node.b);
                k=tree.link(a,b);
            }
            if(j==h.edge){
                int a=tree.leaf(h.a),b=tree.leaf(h.b),c=tree.leaf(h.c);
                k=tree.link(k,tree.link(tree.link(a,b),c));
            }
            return k;
        };
        apply(apply,top-1);
        enc.code(tree,-1,0);
        if(enc.response!=answer)throw runtime_error("different literal answer");
        return enc.bytes;
    }
    void collect(int i,int a,int b,int c){
        Mask x=Mask(1)<<a,y=Mask(1)<<b,z=Mask(1)<<c;
        Mask cut=x|y|z;
        array<Mask,3> pairs{x|y,x|z,y|z};
        prepare(i,cut,pairs);
        bool original=original_triples.contains(cut);
        int known=cherry[a][b]?0:cherry[a][c]?1:cherry[b][c]?2:-1;
        int phase=(known<0 ? 0 : find_if(base[i].a.begin(),base[i].a.begin()+base[i].size,
                   [&](auto &v){return v.mask==cut;})!=base[i].a.begin()+base[i].size?1:2);
        array<Hit,3> moves{{{0,a,b,c,0},{0,a,c,b,0},{0,b,c,a,0}}};
        U current=all_positions;
        for(int e=0;e<top;++e){
            current^=change[e];
            for(int k=0;k<3;++k){
                U code=current|variable[k];
                int bin=known>=0 && known!=k ? 3 : phase;
                auto [it,first_seen]=answers.try_emplace(code);
                auto &record=it->second;
                if(first_seen){
                    for(int j=0;j<m;++j)if(i!=j){
                        U d=code^originals[j];
                        if(exact_mask ? !(d&exact_mask) : popcount(d&panels[2])<3)
                            record.deficient=true;
                    }
                }
                Hit &ref=record.history[bin];
                if(record.deficient || !ref.count || original){
                    auto h=moves[k];
                    h.edge=e;
                    string name=literal(h,code);
                    if(original && unchanged.contains(name)){++skip[bin];continue;}
                    if(!ref.count)ref=h;
                    if(record.deficient){
                        failed.try_emplace(name,Witness{i,bin,code,h});
                        ++miss[bin];
                    }
                }
                ++ref.count;
                ++raw[bin];
            }
        }
    }
};

int main(int argc,char** argv){
    if(argc==2)exact_mask=stoull(argv[1]);
    if(argc>2 || (argc==2&&!exact_mask))throw runtime_error("invalid collision panel");
    int q;
    if(!(cin>>q)||q<=0||q>=64)throw runtime_error("invalid menu");
    for(int j=0;j<q;++j){
        int kind;cin>>kind;
        Mask a=read_mask(),b=0,c=0;
        U bit=U(1)<<j;
        if(kind==1){
            if(card(a)<2)throw runtime_error("invalid clade");
            clades.emplace_back(a,bit);
        }else{
            b=read_mask();c=read_mask();
            if(kind!=3||card(a|b|c)!=3)throw runtime_error("invalid triple");
            first[id(a)]|=bit;second[id(b)]|=bit;third[id(c)]|=bit;
        }
        queries.push_back({a,b,c});
    }
    for(U &v:panels)cin>>v;
    if(exact_mask>>queries.size())throw runtime_error("panel outside bank");
    for(int i=0;i<m;++i){
        vector<Mask> sets;
        for(int j=0;j<n-1;++j){
            Mask v=read_mask();
            sets.push_back(v);
            if(card(v)==3)original_triples.insert(v);
        }
        base[i].build(sets);
        enc.code(base[i],-1,0);
        unchanged.insert(enc.bytes);
        originals[i]=enc.response;
        cout<<"base "<<i<<' '<<originals[i]<<'\n';
    }
    if(unchanged.size()!=m)throw runtime_error("duplicate input");
    auto emit=[](int i,int p,U code,const Hit &h){
        cout<<i<<' '<<p<<' '<<code<<' '<<h.count<<' '<<h.a<<' '<<h.b<<' '<<h.c<<' '<<h.edge<<'\n';
    };
    for(int i=0;i<m;++i){
        cherry={};
        answers.clear();
        for(int k=n;k<base[i].size;++k){
            Mask v=base[i].a[k].mask;
            if(card(v)==2)cherry[id(v)][id(v^low(v))]=true;
        }
        for(int a=0;a<n;++a)for(int b=a+1;b<n;++b)for(int c=b+1;c<n;++c)Sweep{}.collect(i,a,b,c);
        vector<U> keys;
        for(auto &[v,r]:answers)keys.push_back(v);
        sort(keys.begin(),keys.end());
        for(U v:keys)for(int k=0;k<4;++k){
            auto &h=answers.at(v).history[k];
            if(h.count){
                cout<<"code ";
                emit(i,k,v,h);
            }
        }
        cerr<<i<<' '<<keys.size()<<' '<<failed.size()<<endl;
    }
    for(auto &[name,r]:failed){
        cout<<"failure ";
        emit(r.i,r.phase,r.response,r.move);
    }
    for(int k=0;k<4;++k)cout<<"total "<<k<<' '<<raw[k]<<' '<<skip[k]<<' '<<miss[k]<<'\n';
}
