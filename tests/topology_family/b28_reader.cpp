// Fixed questions only for a known menu of literal named B28 donors.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <bitset>
#include <set>
#include <sstream>
#include <iomanip>
#include <ctime>

namespace {
using Tree = vector<Mask>; // sorted non-singleton clades including the root
using Donor = std::array<U,5>;
using Code = std::bitset<128>;
using Menu = std::map<Tree,U>;

Wide tick() {
    timespec t;
    check(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0,"thread clock");
    return Wide(t.tv_sec)*1000000000+t.tv_nsec;
}
template<class F> Wide median(F f) {
    std::array<Wide,5> samples;
    for (auto& sample:samples) {
        Wide then=tick();
        f();
        sample=tick()-then;
    }
    std::sort(samples.begin(),samples.end());
    return samples[2];
}
Mask intersect(Mask a,const Mask& b) {
    for(U i=0;i<5;++i)a[i]&=b[i];
    return a;
}
Mask minus_set(Mask a,const Mask& b) {
    for(U i=0;i<5;++i)a[i]&=~b[i];
    return a;
}
Mask unite(Mask a,const Mask& b) {
    for(U i=0;i<5;++i)a[i]|=b[i];
    return a;
}
Mask one_tip(const Mask& a) {
    Mask b{};
    for(U i=0;i<5;++i)if(a[i]){b[i]=a[i]&-a[i];return b;}
    throw std::runtime_error("missing tip");
}

// Literal first inside production and first incoming production in descending
// state order, as in B27. Reconstruct the changed tree and score its cuts.
struct Literal {
    const Graph& g;
    const Observations& obs;
    vector<Arc> up;
    Literal(const Graph& g_,const Observations& obs_):g(g_),obs(obs_),up(g.nodes.size(),{none,none}){
        for(U i=id(g.nodes.size());i--;){
            auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j){
                auto [a,b]=g.arcs[j];
                if(up[a].x==none)up[a]={i,b};
                if(up[b].x==none)up[b]={i,a};
            }
        }
    }
    const Mask& label(U i)const{return g.spans[g.nodes.at(i).span].m;}
    bool has(U p,U a,U b)const{
        auto& n=g.nodes.at(p);
        if(a>b)std::swap(a,b);
        return std::binary_search(g.arcs.begin()+n.start,g.arcs.begin()+n.stop,Arc{a,b});
    }
    Response inside(Tree& tree,U i)const{
        auto& n=g.nodes.at(i);
        if(n.start==n.stop)return obs.tips.at(singleton(label(i))+1);
        tree.push_back(label(i));
        auto [a,b]=g.arcs[n.start];
        return join(inside(tree,a),inside(tree,b));
    }
    Tree tree(Donor d)const{
        auto [p,c,x,y,z]=d;
        check(has(p,c,z)&&has(c,x,y),"missing donor");
        Tree t{label(p),unite(label(x),label(z))};
        auto X=inside(t,x),Y=inside(t,y),Z=inside(t,z);
        auto before=join(join(X,Y),Z),after=join(join(X,Z),Y);
        while(up[p].x!=none){
            auto [parent,sibling]=up[p];
            auto other=inside(t,sibling);
            before=join(before,other);
            after=join(after,other);
            p=parent;
            t.push_back(label(p));
        }
        check(g.nodes[p].span==g.root()&&join(before,obs.tips[0]).cost==629&&
              join(after,obs.tips[0]).cost==629,"tree price");
        std::sort(t.begin(),t.end());
        check(t.size()==296&&std::adjacent_find(t.begin(),t.end())==t.end(),"named tree");
        return t;
    }
};
struct Question {
    Mask a{},b{},c{}; // single clade a if b is empty, otherwise ab|c
    auto operator<=>(const Question&)const=default;
    bool test(const Tree& t)const{
        if(b==Mask{})return std::binary_search(t.begin(),t.end(),a);
        for(auto& x:t)if(intersect(x,a)==a&&intersect(x,b)==b&&intersect(x,c)==Mask{})return true;
        return false;
    }
};
struct Bank {
    vector<Question> questions;
    vector<Code> words;
    Code read(const Tree& t)const{
        Code c;
        for(U i=0;i<questions.size();++i)c[i]=questions[i].test(t);
        return c;
    }
    U decode(Code c)const{
        for(U i=0;i<words.size();++i)if((c^words[i]).count()<=1)return i;
        return none;
    }
    explicit Bank(const vector<Tree>& trees){
        // Symmetric clade differences supply at least four questions except
        // for NNI neighbours. One extra rooted triplet suffices for those.
        std::set<Question> pool;
        auto n=id(trees.size());
        check(2<=n&&n<=8,"reader menu size");
        U pairs=n*(n-1)/2;
        for(U i=0;i<n;++i)for(U j=0;j<i;++j){
            Tree diff;
            auto& x=trees[i];auto& y=trees[j];
            std::set_symmetric_difference(x.begin(),x.end(),y.begin(),y.end(),std::back_inserter(diff));
            for(auto& a:diff)pool.insert({a});
            if(diff.size()==2){
                auto a=diff[0],b=diff[1];
                Question q{one_tip(intersect(a,b)),one_tip(minus_set(a,b)),one_tip(minus_set(b,a))};
                check(q.test(x)!=q.test(y),"bad separating triplet");
                pool.insert(q);
            }
        }
        vector<std::pair<Question,U>> choices;
        for(auto& q:pool){
            U mask=0,k=0;
            for(U i=0;i<n;++i)for(U j=0;j<i;++j,++k)
                if(q.test(trees[i])!=q.test(trees[j]))mask|=U(1)<<k;
            choices.push_back({q,mask});
        }
        U need=(1u<<pairs)-1,one=0,two=0;
        while(need){
            int best=0;
            auto selected=choices.end();
            for(auto it=choices.begin();it!=choices.end();++it){
                int gain=std::popcount(need&it->second);
                if(gain>best){best=gain;selected=it;}
            }
            check(best>0,"reader deficit");
            auto [question,m]=*selected;
            questions.push_back(question);
            selected->second=0;
            need&=~(two&m);
            two|=one&m;
            one|=m;
        }
        check(questions.size()<=3*pairs,"greedy cap");
        for(auto& tree:trees)words.push_back(read(tree));
        for(U i=0;i<n;++i){
            for(U j=0;j<i;++j)check((words[i]^words[j]).count()>=3,"reader distance");
            for(U bit=0;bit<questions.size();++bit)
                check(decode(Code(words[i]).flip(bit))==i,"one-bit repair");
        }
    }
};

// A single rooted NNI replaces one non-root internal clade. Enumerate
// both alternatives from the named hierarchy, without scoring the edit.
template<class F> void edits(const Tree& tree,F observe){
    std::map<Mask,vector<Mask>> children;
    Tree all=tree;
    for(U i=0;i<297;++i){
        Mask x{};x[4-i/64]=Wide(1)<<(i%64);all.push_back(x);
    }
    for(auto& x:all)if(x!=tree.back()){
        auto p=std::upper_bound(tree.begin(),tree.end(),x);
        while(p!=tree.end()&&intersect(*p,x)!=x)++p;
        check(p!=tree.end(),"missing parent");
        children[*p].push_back(x);
    }
    U n=0;
    for(auto& [p,branches]:children){
        check(branches.size()==2,"binary tree");
        for(auto& x:branches)if(children.contains(x)){
            for(auto& keep:children.at(x)){
                Mask add=unite(keep,minus_set(p,x));
                Tree t=tree;
                t.erase(std::lower_bound(t.begin(),t.end(),x));
                t.insert(std::lower_bound(t.begin(),t.end(),add),add);
                observe(t);
                ++n;
            }
        }
    }
    check(n==590,"edit count");
}

struct Report {
    string dir;
    std::ofstream donors{dir+"reader-donors.tsv"},counts{dir+"reader-counts.tsv"},timing{dir+"reader-time.tsv"};
    std::ofstream bankLog{dir+"reader-bank.tsv"};
    static string label(const Mask& mask){
        std::ostringstream text;
        for(auto x:mask)text<<std::hex<<std::setfill('0')<<std::setw(16)<<x;
        auto raw=text.str();
        auto i=raw.find_first_not_of('0');
        return i==string::npos?"-":raw.substr(i);
    }
    void answers(U stream,U version,const Bank& bank){
        for(U i=0;i<bank.questions.size();++i){
            auto& q=bank.questions[i];
            U column=0;
            for(U j=0;j<bank.words.size();++j)if(bank.words[j][i])column|=1u<<j;
            bankLog<<stream<<'\t'<<version<<'\t'<<i<<'\t'<<label(q.a)<<'\t'<<label(q.b)
                   <<'\t'<<label(q.c)<<'\t'<<column<<'\n';
        }
    }
    void study(U stream,const Literal& literal,const std::map<Donor,U>& frequency){
        vector<std::pair<U,Donor>> rank;
        for(auto& [d,n]:frequency)rank.emplace_back(~n,d);
        std::partial_sort(rank.begin(),rank.begin()+8,rank.end());
        Menu names;
        U total=0;
        for(U i=0;i<8;++i){
            auto [neg,d]=rank[i];
            U n=~neg;
            names[literal.tree(d)]+=n;
            total+=n;
            donors<<stream<<'\t'<<i<<'\t'<<n;
            for(auto x:d)donors<<'\t'<<x;
            donors<<'\n';
        }
        vector<Tree> trees;
        for(auto& [t,n]:names)trees.push_back(t);
        Bank bank(trees);
        vector<Tree> queries;
        for(U i=0;i<trees.size();++i)
            for(U k=1;k<names.at(trees[i]);++k)queries.push_back(trees[i]);
        U reused=id(queries.size());
        if(!reused)queries=trees;
        U duplicates=0,stale=0,editsByDistance[4]{};
        vector<Tree> changed;
        for(U i=0;i<trees.size();++i)edits(trees[i],[&](const Tree& t){
            if(names.contains(t)){++duplicates;return;}
            auto c=bank.read(t);
            U distance=3;
            for(U j=0;j<trees.size();++j)if(i!=j)
                distance=std::min(distance,id((c^bank.words[j]).count()));
            ++editsByDistance[distance];
            stale+=bank.decode(c)!=none;
            if(changed.empty()&&distance<3){changed=trees;changed[i]=t;}
        });
        U replacement=0;
        answers(stream,0,bank);
        if(!changed.empty()){
            Bank replacementBank(changed);
            answers(stream,1,replacementBank);
            replacement=id(replacementBank.questions.size());
        }
        U triplets=0;
        for(auto& q:bank.questions)triplets+=q.b!=Mask{};
        counts<<stream<<'\t'<<stream/3<<'\t'<<"PYR"[stream%3]<<'\t'<<rank.size()<<'\t'<<trees.size()
              <<'\t'<<total<<'\t'<<reused<<'\t'<<bank.questions.size()<<'\t'<<triplets
              <<'\t'<<trees.size()*bank.questions.size()<<'\t'<<duplicates;
        for(auto d:editsByDistance)counts<<'\t'<<d;
        counts<<'\t'<<stale<<'\t'<<replacement<<'\n';
        Wide checksum=0;
        auto build=median([&]{checksum+=Bank(trees).words.size();});
        Wide rebuild=0;
        if(!changed.empty())rebuild=median([&]{checksum+=Bank(changed).words.size();});
        auto exact=[&](const Tree& t){
            auto it=std::lower_bound(trees.begin(),trees.end(),t);
            return it==trees.end()||*it!=t?none:id(it-trees.begin());
        };
        auto scan=[&](const Tree& t){
            for(U i=0;i<trees.size();++i)if(t==trees[i])return i;
            return none;
        };
        auto blind=[&](const Tree& t){return bank.decode(bank.read(t));};
        auto guarded=[&](const Tree& t){auto i=blind(t);return i!=none&&t==trees[i]?i:scan(t);};
        for(auto& q:queries)check(exact(q)==scan(q)&&exact(q)==blind(q)&&exact(q)==guarded(q)&&exact(q)!=none,"menu lookup");
        if(!changed.empty())for(auto& t:changed)check(guarded(t)==exact(t),"edited menu fallback");
        U repeats=1+8192/id(queries.size());
        auto measure=[&](auto lookup){
            return median([&]{
                for(U k=0;k<repeats;++k)for(auto& q:queries)checksum+=lookup(q);
            });
        };
        Wide plain=measure(exact),linear=measure(scan),fast=measure(blind),safe=measure(guarded);
        timing<<stream<<'\t'<<build<<'\t'<<rebuild<<'\t'<<queries.size()*repeats<<'\t'
              <<plain<<'\t'<<linear<<'\t'<<fast<<'\t'<<safe<<'\t'<<checksum<<'\n';
    }
    void run(const Literal& literal,const string& path){
        bankLog<<"stream\tversion\tbit\ta\tb\tc\tanswers\n";
        donors<<"stream\trank\toccurrences\tp\tc\tx\ty\tz\n";
        counts<<"stream\tseed\tarm\tdistinct_donors\tnames\toccurrences\trepeated_lookups\tquestions\ttriplets"
                "\tflips\tduplicate_edits\td0\td1\td2\td3plus\tstale_accepts\trebuilt_questions\n";
        timing<<"stream\tbuild_ns\trebuild_ns\tqueries\tbinary_ns\tscan_ns\tblind_ns\tguarded_ns\tchecksum\n";
        std::ifstream input(path);
        string line;
        std::getline(input,line);
        check(line=="probe\tp\tc\tx\ty\tz\troute","donor header");
        U stream=0,prior=0;
        std::map<Donor,U> frequency;
        while(std::getline(input,line)){
            const char *p=line.data(),*end=p+line.size();
            auto next=[&]{U x=number(p,end);check(p<end&&*p++=='\t',"donor field");return x;};
            U probe=next();
            check(frequency.empty()||prior<probe,"donor order");
            prior=probe;
            if(probe/500000!=stream){
                check(frequency.size()>=8,"missing stream");
                study(stream++,literal,frequency);
                frequency.clear();
            }
            check(probe/500000==stream,"stream sequence");
            Donor d;
            for(auto& x:d)x=next();
            ++frequency[d];
        }
        check(input.eof()&&stream==11&&frequency.size()>=8,"donor file");
        study(stream,literal,frequency);
        check(donors.flush()&&counts.flush()&&timing.flush()&&bankLog.flush(),"reader outputs");
    }
};
}
int main(int argc,char** argv)try{
    check(argc==6,"OBS B27_GRAMMAR COUNT B28_DONORS OUTPUT/");
    Observations obs(argv[1]);
    Graph g;g.read(argv[2],N{argv[3]});
    Literal literal(g,obs);
    Report{argv[5]}.run(literal,argv[4]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
