// Four cold passes on the same stream of mixed cases surviving the
// single-column bound. Keep the B34 calculation as an untimed check.
#include <chrono>
#include <ctime>
#include <set>
#include "b27_distance_shell.hpp"
#define main b34_audit_main
#include "b34_distance_price.cpp"
#undef main

namespace {
constexpr U target=629;
enum Strategy : U { ambiguous, direct, strict, memo };
constexpr const char* names[]={"ambiguous","direct","strict","memo"};
enum Decision : U { letters, binary_pair, general_pair, resolved };
constexpr const char* stages[]={"letters","binary","general","resolved"};

struct Measurements {
    Wide subsets{},probes{},masks{},splits{},column_pairs{},split_pairs{},edges{};
};

struct Cutoff {
    U floor{},greedy{},paired{};
    Decision stage{resolved};
    Measurements work;
};

// Every possible orientation which excludes the last port. A trivial
// split is present on every binary resolution and imposes no restriction.
U supports(U n,U word,Measurements& work) {
    U all=(1u<<n)-1, m[64]{15}, choices=0;
    for (U i=1;i<=all;++i)
        m[i]=m[i&(i-1)]&(word>>(4*std::countr_zero(i)));
    check(!m[all],"incorrect failed site");
    work.masks+=all; work.splits+=all>>1;
    bool pendant=false;
    for (U i=1;i<=(all>>1);++i) if (m[i] && m[all^i]) {
        choices|=1u<<(i-1);
        pendant|=std::has_single_bit(i) || std::has_single_bit(all^i);
    }
    return pendant?0:choices;
}

// All selected sides omit a common port. Incompatibility requires that
// every pair of candidate sides overlap and neither contains the other.
bool conflict(U a,U b,Measurements& work) {
    for (;a;a&=a-1) {
        U x=1+std::countr_zero(a);
        for (U r=b;r;r&=r-1) {
            ++work.split_pairs;
            U y=1+std::countr_zero(r);
            if (!(x&y) || !(x&~y) || !(y&~x)) return false;
        }
    }
    return true;
}

U disjoint(const vector<U>& alternatives,Measurements& work) {
    const U count=id(alternatives.size());
    vector<std::set<U>> graph(count);
    for (U i=0;i<count;++i) for (U j=i+1;j<count;++j) {
        ++work.column_pairs;
        if (conflict(alternatives[i],alternatives[j],work)) {
            ++work.edges;
            graph[i].insert(j); graph[j].insert(i);
        }
    }
    auto remove=[&](U i) {
        for (auto v:graph[i]) graph[v].erase(i);
        graph[i].clear();
    };
    U matches=0;
    for (;;) {
        U x=none;
        for (U i=0;i<count;++i)
            if (!graph[i].empty() && (x==none || graph[i].size()<graph[x].size())) x=i;
        if (x==none) return matches;
        U y=*graph[x].begin();
        for (U v:graph[x]) if (graph[v].size()<graph[y].size()) y=v;
        remove(x); remove(y);
        ++matches;
    }
}

Cutoff classify(const Pattern& p,bool allow_sets) {
    Cutoff r;
    U n=p.outer+p.inner;
    check(2<=n && n<=6,"arity");
    r.floor=p.base;
    vector<U> keys,weights;
    for (U word:p.sites) {
        U forced=0,split=0;
        bool certain=true;
        for (U i=0;i<n;++i) {
            U v=15&(word>>(4*i));
            check(v,"empty allowed set");
            if (std::has_single_bit(v)) forced|=v;
            else certain=false;
            if (v==(word&15)) split|=1u<<i;
        }
        if (certain) {
            U k=std::popcount(forced),s=std::popcount(split);
            check(k>=2,"constant");
            r.floor+=k-1;
            if (k==2 && s>=2 && s+2<=n) {
                auto where=std::find(keys.begin(),keys.end(),split);
                if (where==keys.end()) {
                    keys.push_back(split); weights.push_back(1);
                } else ++weights[where-keys.begin()];
            }
        } else {
            U best=4;
            for (U a=1;a<16;++a) {
                ++r.work.subsets;
                U size=std::popcount(a);
                if (size>=best || (a&forced)!=forced) continue;
                U j=0;
                while (j<n && (a&(word>>(4*j)))) ++j;
                if (j==n) best=size;
            }
            check(best>=2,"unused constant");
            r.floor+=best-1;
        }
    }
    if (r.floor>=target) {
        r.stage=letters;
        return r;
    }
    r.greedy=r.floor;
    for (U i=0;i<keys.size();++i) for (U j=i+1;j<keys.size();++j) {
        ++r.work.probes;
        U x=keys[i],y=keys[j];
        if ((x&~y) && (y&~x) && (x|y)!=(1u<<n)-1) {
            U use=std::min(weights[i],weights[j]);
            r.greedy+=use;
            weights[i]-=use; weights[j]-=use;
        }
    }
    if (r.greedy>=target) r.stage=binary_pair;
    else if (allow_sets) {
        vector<U> alternatives;
        for (auto word:p.sites)
            if (auto q=supports(n,word,r.work)) alternatives.push_back(q);
        // Start over. Reusing the earlier pairs would double-charge
        // some columns and could also block a better matching.
        r.paired=r.floor+disjoint(alternatives,r.work);
        if (r.paired>=target) r.stage=general_pair;
    }
    return r;
}

struct Job {
    Key outer,inner;
    U base,d,h;
};

template<class Callback>
void ports(const Job& j,Callback read) {
    for (U i:j.outer) if (i!=none) read(i);
    for (U i:j.inner) if (i!=none) read(i);
}

Wide failed(const Bank& b,const Job& j,U word) {
    Wide s=~Wide(0);
    ports(j,[&](U k){s&=b.profiles[k].sets[word];});
    return ~(s|s>>1|s>>2|s>>3)&0x1111111111111111ULL;
}

Pattern sparse(const Bank& b,const Job& j) {
    Pattern p{0,0,j.base,{}};
    for (U i:j.outer) p.outer+=i!=none;
    for (U i:j.inner) p.inner+=i!=none;
    for (U w=0;w<20;++w) {
        for (Wide bits=failed(b,j,w);bits;bits&=bits-1) {
            U bit=std::countr_zero(bits),x=0,shift=0;
            ports(j,[&](U i){
                U a=15&(b.profiles[i].sets[w]>>bit);
                x|=a<<shift;
                shift+=4;
            });
            p.sites.push_back(x);
        }
    }
    std::sort(p.sites.begin(),p.sites.end());
    return p;
}

U exact(Bank& b,const Job& j,Wide& prices) {
    Key k;
    k.fill(none);
    U count=0;
    for (U i=1;i<j.outer.size();++i)
        if (j.outer[i]!=none) k.at(count++)=j.outer[i];
    for (U i:j.inner) if (i!=none) k.at(count++)=i;
    std::sort(k.begin(),k.end());
    U best=none;
    for (auto response:b.resolve(b.absorb(k))) {
        ++prices;
        best=std::min(best,j.base+response.cost+b.combine(response.label,j.outer[0]).cost);
    }
    b.trim();
    check(best!=none,"no exact resolution");
    return best;
}

struct Answer {
    Cutoff proof;
    U score{};
    Wide uses{};
};
struct Work {
    Wide classes{},columns{},sites{},calls{},prices{},joins{},resolved_keys{},sum{};
    std::array<Wide,4> count{};
    bool operator==(const Work&) const=default;
};

// These are the only data copied out of the larger dynamic program.
// No resolved answers, child identifiers or cache entries are copied.
struct Stream {
    Bank seed;
    vector<Job> jobs;
    Stream(const Bank& source,vector<Job> pending):jobs(std::move(pending)) {
        std::set<U> reached;
        for (auto& j:jobs) ports(j,[&](U i){reached.insert(i);});
        std::map<U,U> map;
        for (auto i:reached) map[i]=seed.intern(source.profiles[i]);
        for (Job& j:jobs)
            for (auto* side:{&j.outer,&j.inner})
                for (auto& k:*side) if (k!=none) k=map.at(k);
    }

    Work run(Strategy method,std::map<Pattern,Answer>* receipt=nullptr) const {
        Bank bank=seed;
        std::map<Pattern,Answer> lookup;
        Work w;
        for (const auto& job:jobs) {
            U value;
            Decision decision=resolved;
            if (method==direct) {
                ++w.calls;
                value=exact(bank,job,w.prices);
            } else {
                auto p=sparse(bank,job);
                w.sites+=p.sites.size();
                auto [it,new_entry]=lookup.try_emplace(std::move(p));
                auto& ans=it->second;
                if (new_entry) {
                    const auto& pattern=it->first;
                    ++w.classes;
                    w.columns+=pattern.sites.size();
                    if (method!=memo) ans.proof=classify(pattern,method==ambiguous);
                    if (ans.proof.stage==resolved) {
                        ++w.calls;
                        ans.score=exact(bank,job,w.prices);
                    } else ans.score=std::max({ans.proof.floor,ans.proof.greedy,ans.proof.paired});
                }
                ++ans.uses;
                value=ans.score;
                decision=ans.proof.stage;
            }
            check(value>=target,"strict mixed improvement");
            w.sum+=value;
            ++w.count[decision];
        }
        w.joins=bank.joins;
        w.resolved_keys=bank.resolutions;
        if (receipt) *receipt=std::move(lookup);
        return w;
    }

    using Records=std::array<Work,4>;
    Records measure(const string& path) const {
        std::ofstream timing(path+"/timing.clock"),results(path+"/methods.tsv");
        timing<<"round\tslot\tmethod\trepeats\twall_ns\tcpu_ticks\tticks_per_second\n";
        // Complete and balanced precedences, two four-round cycles.
        constexpr U order[]={0,1,3,2};
        Records reference{};
        U m=id(jobs.size());
        U repeats=m?std::min(16u,1+(9999u/m)):0;
        for (U round=0;round<8;++round) for (U slot=0;slot<4;++slot) {
            auto method=Strategy((round+order[slot])%4);
            using Clock=std::chrono::steady_clock;
            auto begin=Clock::now();
            auto start=std::clock();
            for (U j=0;j<repeats;++j) {
                Work result=run(method);
                if (!round && !j) reference[method]=result;
                check(result==reference[method],"cold pass mismatch");
            }
            auto elapsed=std::clock()-start;
            auto wall=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin);
            timing<<round<<'\t'<<slot<<'\t'<<names[method]<<'\t'<<repeats<<'\t'
                  <<(m?wall.count():0)<<'\t'<<(m?elapsed:0)<<'\t'<<CLOCKS_PER_SEC<<'\n';
        }
        results<<"method\tinput_profiles\ttrials\tclasses\tcolumns\tsites\tletters\tbinary\tgeneral\tresolved"
               <<"\texact_calls\tprices\tjoins\tkeys\tscore_sum\n";
        for (auto method:{ambiguous,direct,strict,memo}) {
            auto r=reference[method];
            results<<names[method]<<'\t'<<seed.profiles.size()<<'\t'<<m<<'\t'<<r.classes<<'\t'
                   <<r.columns<<'\t'<<r.sites;
            for (auto c:r.count) results<<'\t'<<c;
            results<<'\t'<<r.calls<<'\t'<<r.prices<<'\t'<<r.joins<<'\t'<<r.resolved_keys<<'\t'<<r.sum<<'\n';
        }
        check(results.flush() && timing.flush(),"timing receipts");
        return reference;
    }
};

void rule_header(std::ostream& out) {
    out<<"profile\tuses\tstage\tfloor\tgreedy\tpaired\tvalue\tsubsets\tprobes\tmasks\tsplits\tcolumn_pairs\tsplit_pairs\tedges\n";
}
void rule(std::ostream& out,U i,const Answer& r) {
    const auto& c=r.proof;
    const auto& w=c.work;
    out<<i<<'\t'<<r.uses<<'\t'<<stages[c.stage]<<'\t'<<c.floor<<'\t'<<c.greedy<<'\t'
       <<c.paired<<'\t'<<r.score<<'\t'<<w.subsets<<'\t'<<w.probes<<'\t'<<w.masks<<'\t'
       <<w.splits<<'\t'<<w.column_pairs<<'\t'<<w.split_pairs<<'\t'<<w.edges<<'\n';
}

struct Timed : Audit {
    using Audit::Audit;
    vector<Job> pending;

    void trial(U d,U h,const Key& ext,const Key& in,U price) {
        ++open_trials;
        Job j{ext,in,price+offset,d,h};
        U bound=j.base;
        for (U w=0;w<20;++w) bound+=std::popcount(failed(bank,j,w));
        if (bound<target) pending.push_back(j);
    }

    void certify(const string& path) {
        Stream stream(bank,std::move(pending));
        const auto data=stream.measure(path);
        std::map<Pattern,Answer> rows;
        check(stream.run(ambiguous,&rows)==data[ambiguous],"unstable decisions");
        // Repeat the full B34 computation on the same captured rows.
        // Restore the original labels so that private bank numbering
        // does not change the independent price.
        vector<U> original;
        for (const auto& q:stream.seed.profiles) original.push_back(bank.names.at(q.sets));
        open_trials-=stream.jobs.size();
        for (Job j:stream.jobs) {
            for (auto* side:{&j.outer,&j.inner})
                for (auto& k:*side) if (k!=none) k=original.at(k);
            Audit::trial(j.d,j.h,j.outer,j.inner,j.base-offset);
            bank.trim();
        }
        check(remaining==stream.jobs.size() && scored==data[direct].prices &&
              groups.size()==rows.size(),"incomplete comparison");
        std::ofstream out(path+"/rules.tsv");
        rule_header(out);
        U i=0;
        Wide sum=0;
        for (const auto& [p,entries]:groups) {
            const auto& row=rows.at(p);
            Wide used=0;
            for (const auto& [budget,r]:entries) {
                check(r.score>=row.score && (row.proof.stage!=resolved || r.score==row.score),
                      "unsound ambiguity bound");
                used+=r.count;
                sum+=r.count*r.score;
            }
            check(used==row.uses,"wrong population");
            rule(out,i++,row);
        }
        check(sum==data[direct].sum && sum==data[memo].sum &&
              sum>=data[strict].sum && sum>=data[ambiguous].sum && out.flush(),
              "wrong baseline or bound price");
        conflicts(path);
    }
    // B26 and B27 mixed loops with the same budgets and charged calls.
    void mixed(Shell& shell,const Layer& exposed,const Layer& closed,U first=1) {
        shell.compute(depth);
        work_outside=shell.s.products;
        peak=std::max(peak,shell.s.peak);
        for(U d=0;d<=depth;++d){
            outside[d]=shell.terminal[d].size();
            Frontier singleton;
            for(auto& [key,cost]:shell.terminal[d]){
                ++bounds;
                if(offset+floor.lower(shell.s.bank,key,cost)>=629)continue;
                ++misses[d];
                auto q=translate(shell.s.bank,key);
                for(U h=0;h+d<=2;++h)
                    for(auto& [k,c]:exposed[h])trial(d,h,q,k,cost+c);
                if(d>=first)for(auto v:bank.resolve(q))minimize(singleton,single(v.label),cost+v.cost);
                bank.trim();
            }
            if(d>=first)for(auto& [q,cost]:singleton)
                for(U h=first;h<3&&h+d<=3;++h)for(auto& [k,c]:closed[h]){
                    ++closed_trials;
                    best=std::min(best,cost+c+bank.combine(q[0],k[0]).cost);
                }
        }
    }

    void price(Graph& b,U y) {
        Shell q(b,obs,offset,y,false);
        collapse(q);
        q.compute(degree);
        work_inside=q.s.products;
        for(U h=0;h<=degree;++h){
            for(auto& [key,c]:q.terminal[h]) {
                auto k=translate(q.s.bank,key);
                minimize(inside[h],k,c);
                if(h)for(auto v:bank.resolve(k))minimize(retained[h],single(v.label),c+v.cost);
                bank.trim();
            }
            std::cerr<<"budget "<<h<<" exposed "<<inside[h].size()<<" retained "<<retained[h].size()<<'\n';
        }
        for(U d=0;d<3;++d){
            for(auto& [key,c]:opened[d])
                for(U h=0;h+d<=2;++h)
                    for(auto& [k,p]:inside[h])trial(d,h,key,k,c+p);
            for(auto& [key,c]:closed[d])
                for(U h=1;h<=2&&h+d<=3;++h)
                    for(auto& [k,p]:retained[h]){
                        ++closed_trials;
                        best=std::min(best,c+p+bank.combine(key[0],k[0]).cost);
                    }
            std::cerr<<"depth "<<d<<" checks "<<open_trials<<" retained "<<closed_trials
                     <<" unresolved "<<remaining<<" minimum "<<offset+best<<'\n';
        }
    }
};

void controls(const string& path) {
    std::ifstream input(path+"/control-input.tsv");
    std::ofstream out(path+"/control-rules.tsv"),pairs(path+"/support-tests.tsv");
    rule_header(out);
    string line;
    std::getline(input,line);
    U next=0;
    while (std::getline(input,line)) {
        std::istringstream parser(line);
        U i,d,h,a,b,base,cases,prices,best;
        string sites;
        parser>>i>>d>>h>>a>>b>>base>>sites>>cases>>prices>>best;
        check(parser && i==next++ && a+b<=6 && a && b,"control data");
        Pattern p{a,b,base,{}};
        std::replace(sites.begin(),sites.end(),',',' ');
        std::istringstream terms(sites);
        U word;
        while (terms>>std::hex>>word) p.sites.push_back(word);
        check(terms.eof() && p.sites.size()<=16,"control columns");
        Bank bank;
        Job j{Key{},Key{},base,d,h};
        j.outer.fill(none); j.inner.fill(none);
        for (U v=0;v<a+b;++v) {
            Response f{};
            f.sets.fill(~Wide(0));
            for (U k=0;k<p.sites.size();++k) {
                f.sets[0]&=~(Wide(15)<<(4*k));
                f.sets[0]|=Wide((p.sites[k]>>(4*v))&15)<<(4*k);
            }
            (v<a?j.outer[v]:j.inner[v-a])=bank.intern(f);
        }
        check(sparse(bank,j)==p,"wrong synthetic extraction");
        Answer r{classify(p,true),0,1};
        Wide cost=0;
        U actual=exact(bank,j,cost);
        r.score=r.proof.stage==resolved?actual:std::max({r.proof.floor,r.proof.greedy,r.proof.paired});
        check(cost && r.score<=actual && actual==best,"wrong control minimum");
        rule(out,i,r);
    }
    check(next==6 && input.eof(),"incomplete controls");
    pairs<<"ports\tpatterns\tvariable\trelevant\tpairs\tconflicts\tsplit_pairs\n";
    for (U n=3,limit=27;n<=6;++n,limit*=3) {
        vector<U> alternatives;
        Measurements m;
        U variable=0;
        for (U i=0;i<limit;++i) {
            U word=0,common=15,z=i;
            for (U j=0;j<n;++j,z/=3) {
                U v=z%3+1;
                common&=v; word|=v<<(4*j);
            }
            if (common) continue;
            ++variable;
            if (auto t=supports(n,word,m)) alternatives.push_back(t);
        }
        U queried=0,edges=0;
        for (U i=0;i<alternatives.size();++i) for (U j=i;j<alternatives.size();++j) {
            ++queried;
            edges+=conflict(alternatives[i],alternatives[j],m);
        }
        pairs<<n<<'\t'<<limit<<'\t'<<variable<<'\t'<<alternatives.size()<<'\t'
             <<queried<<'\t'<<edges<<'\t'<<m.split_pairs<<'\n';
    }
    check(out.flush() && pairs.flush(),"control output");
}
}
int main(int argc, char** argv) try {
    if (argc==3 && string(argv[1])=="--controls") { controls(argv[2]); return 0; }
    check(argc==9, "OBS MASK OLD COUNT NEW COUNT DIR MODE");
    Graph a,b;
    a.read(argv[3],N(argv[4])); a.reverse();
    b.read(argv[5],N(argv[6])); b.reverse();
    Timed s(argv[1],mask(argv[2]));
    U x=compulsory(a,s.mask), y=compulsory(b,s.mask);
    same_exterior(a,b,s.mask,x,y);
    s.original(a,b,x,y);
    check(s.unmatched==0, "missing transfer on an unchanged interior");
    if (string(argv[8])=="anchor") {
        s.read(argv[7]);
        s.screen();
        s.price(b,y);
        s.certify(argv[7]);
        s.report(a,b,argv[7]);
        return 0;
    }
    check(string(argv[8])=="literal","incorrect pricing mode");
    s.local(b,y);
    std::cerr << "local " << s.local_min << " unresolved " << s.local_misses
              << " trials " << s.work_local << '\n';
    Layer old_open, old_closed, new_open, new_closed;
    {
        Shell p(a,s.obs,s.offset,x,false), q(b,s.obs,s.offset,y,false);
        collapse(p); collapse(q);
        s.project(p,old_open,old_closed);
        s.project(q,new_open,new_closed);
    }
    bool mixed=false;
    for (U d=0; d<3; ++d) {
        s.remove_covered(new_open[d],old_open,d);
        s.remove_covered(new_closed[d],old_closed,d);
        s.open_diff[d]=new_open[d].size();
        s.closed_diff[d]=new_closed[d].size();
        if (s.open_diff[d]) { mixed=true; s.depth=std::max(s.depth,2-d); }
        // Unedited closures were proved by the physical donors above.
        if (d && s.closed_diff[d]) { mixed=true; s.depth=std::max(s.depth,3-d); }
        std::cerr << "budget " << d << " open " << s.open_diff[d] << " closed " << s.closed_diff[d] << '\n';
    }
    if (mixed) {
        Shell out(a,s.obs,s.offset,x,true);
        collapse(out);
        s.mixed(out,new_open,new_closed);
    }
    s.certify(argv[7]);
    std::cout << "tips\tbefore\tafter\tsites\tpair_bonus\tlocal_floor\tlocal_misses\tlocal_products\tinside_products\toutside_products\tpeak"
              << "\topen0\topen1\topen2\tclosed0\tclosed1\tclosed2\tdepth"
              << "\toutside0\toutside1\toutside2\tmiss0\tmiss1\tmiss2"
              << "\topen_trials\tremaining\tresolved\tclosed_trials\tbest"
              << "\tprior_profiles\tnew_profiles\tliteral\tcolumns\tmissing\n"
              << bits(s.mask) << '\t' << a.total << '\t' << b.total << '\t' << s.floor.sites
              << '\t' << s.floor.pairs.size() << '\t' << s.local_min << '\t' << s.local_misses
              << '\t' << s.work_local << '\t' << s.work_inside << '\t' << s.work_outside << '\t' << s.peak;
    for (auto v:s.open_diff) std::cout << '\t' << v;
    for (auto v:s.closed_diff) std::cout << '\t' << v;
    std::cout << '\t' << s.depth;
    for (auto v:s.outside) std::cout << '\t' << v;
    for (auto v:s.misses) std::cout << '\t' << v;
    std::cout << '\t' << s.open_trials << '\t' << s.remaining << '\t' << s.scored << '\t' << s.closed_trials
              << '\t' << s.offset+s.best << '\t' << s.old_count << '\t' << s.comparisons << '\t' << s.literal
              << '\t' << s.columns << '\t' << s.unmatched << '\n';
    check(std::cout.flush() && s.best==s.goal, "unresolved improvement");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B35 mixed proof: " << e.what() << '\n';
    return 1;
}
