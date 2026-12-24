// Compare the B26 unpruned mixed response with two local certificates.
// Once all ports have agreed on a site it contributes zero on every
// resolution. Sort the remaining columns, retaining their multiplicities.
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"

namespace {
struct Pattern {
    U outer,inner,base;
    vector<U> sites;
    auto operator<=>(const Pattern&) const=default;
};
struct Row {
    U score{};
    Wide count{},prices{};
};
struct Bound {
    U ports{},extra{},subsets{},probes{},conflicts{},greedy{},calls{},packed{};
    vector<U> splits,weight,neighbors;

    void column(U pattern) {
        U forced=0,support=0,split=0;
        bool certain=true;
        for (U j=0;j<ports;++j) {
            U m=(pattern>>(4*j))&15;
            check(m,"invalid port");
            if (std::has_single_bit(m)) forced|=m;
            else certain=false;
            support|=1u<<m;
            if (m==(pattern&15)) split|=1u<<j;
        }
        if (certain) {
            U n=std::popcount(forced);
            check(n>=2,"constant split");
            extra+=n-2;
            U count=std::popcount(split);
            if (n==2 && count>=2 && count+2<=ports) {
                auto k=std::find(splits.begin(),splits.end(),split);
                if (k==splits.end()) {
                    splits.push_back(split); weight.push_back(1);
                } else ++weight[k-splits.begin()];
            }
        } else {
            // Minimum number of distinct letters hitting all ambiguous
            // port sets. Every connected extension pays at least k-1.
            U best=4;
            for (U x=1;x<16;++x) {
                ++subsets;
                U n=std::popcount(x);
                if (n>=best || (x&forced)!=forced) continue;
                bool ok=true;
                for (U bit=support;bit;bit&=bit-1)
                    if (!(x&std::countr_zero(bit))) {ok=false;break;}
                if (ok) best=n;
            }
            check(best>=2,"omitted common letter");
            extra+=best-2;
        }
    }

    // At most 25 nontrivial binary splits on six labeled ports.
    // Either pay the selected split or pay every conflicting neighbor.
    U cover(U mask) {
        ++calls;
        U i=0,degree=0;
        for (U b=mask;b;b&=b-1) {
            U h=std::countr_zero(b),d=std::popcount(neighbors[h]&mask);
            if (d>degree) { i=h;degree=d; }
        }
        if (!degree) return 0;
        U remaining=mask^(1u<<i),edges=neighbors[i]&remaining;
        U charge=0;
        for (U b=edges;b;b&=b-1) charge+=weight[std::countr_zero(b)];
        return std::min(weight[i]+cover(remaining),charge+cover(remaining^edges));
    }
    explicit Bound(const Pattern& p):ports(p.outer+p.inner) {
        check(ports>=2 && ports<=6,"wrong arity");
        for (U x:p.sites) column(x);
        check(splits.size()<=25,"split dimension");
        neighbors.resize(splits.size());
        vector<U> left=weight;
        for (U i=0;i<splits.size();++i) for (U j=i+1;j<splits.size();++j) {
            ++probes;
            U a=splits[i],b=splits[j];
            // Both selected sides include port zero.
            if (!(a&~b) || !(b&~a) || (a|b)==(1u<<ports)-1) continue;
            ++conflicts;
            neighbors[i]|=1u<<j; neighbors[j]|=1u<<i;
            U use=std::min(left[i],left[j]);
            left[i]-=use; left[j]-=use; greedy+=use;
        }
        packed=cover((1u<<splits.size())-1);
        check(greedy<=packed,"invalid greedy packing");
    }
};

struct Audit : Projected {
    using Projected::Projected;
    std::map<Pattern,std::map<std::pair<U,U>,Row>> groups;

    void trial(U d,U h,const Key& ext,const Key& in,U price) {
        // Always run the original complete check as the control. Reset
        // its running minimum briefly to obtain the exact local answer.
        Wide start=scored;
        U prior=best;
        best=none;
        Study::crossing(ext,in,price);
        U local=best;
        best=std::min(prior,best);
        if (start==scored) { check(local==none,"unpriced change"); return; }
        check(local>=goal && local!=none,"strict improvement");
        Pattern p{0,0,offset+price,{}};
        for (auto k:ext) p.outer+=k!=none;
        for (auto k:in) p.inner+=k!=none;
        for (U t=0;t<obs.width;++t) {
            U common=15,pattern=0,shift=0;
            auto add=[&](const Key& term) {
                for (auto k:term) if (k!=none) {
                    U v=digit(bank.profiles[k],t);
                    common&=v; pattern|=v<<shift; shift+=4;
                }
            };
            add(ext); add(in);
            if (!common) p.sites.push_back(pattern);
        }
        check(p.base+p.sites.size()<629,"bad site projection");
        std::sort(p.sites.begin(),p.sites.end());
        auto& row=groups[std::move(p)][{d,h}];
        if (!row.count) row.score=offset+local;
        check(row.score==offset+local,"inconsistent sparse response");
        ++row.count;
        row.prices+=scored-start;
    }

    void conflicts(const string& path) {
        std::ofstream out(path+"/conflicts.tsv");
        out << "profile\td\th\touter\tinner\tbase\tpatterns\tcases\tprices\tbest"
            << "\textra\tsubsets\tsplits\tprobes\tconflicts\tgreedy\tcalls\tpacked\n";
        U j=0;
        Wide cases=0,prices=0;
        for (const auto& [p,entries]:groups) {
            Bound b(p);
            for (const auto& [budget,r]:entries) {
                check(p.base+p.sites.size()+b.extra+b.packed<=r.score,"invalid conflict certificate");
                out << j << '\t' << budget.first << '\t' << budget.second << '\t'
                    << p.outer << '\t' << p.inner << '\t' << p.base << '\t';
                if (p.sites.empty()) out << '-';
                for (U i=0;i<p.sites.size();++i) out << (i?",":"") << std::hex << p.sites[i];
                out << std::dec << '\t' << r.count << '\t' << r.prices << '\t' << r.score
                    << '\t' << b.extra << '\t' << b.subsets << '\t' << b.splits.size()
                    << '\t' << b.probes << '\t' << b.conflicts << '\t' << b.greedy
                    << '\t' << b.calls << '\t' << b.packed << '\n';
                cases+=r.count; prices+=r.prices;
            }
            ++j;
        }
        check(cases==remaining && prices==scored && out.flush(),"missing mixed case");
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
}
int main(int argc, char** argv) try {
    check(argc==9, "OBS MASK OLD COUNT NEW COUNT DIR MODE");
    Graph a,b;
    a.read(argv[3],N(argv[4])); a.reverse();
    b.read(argv[5],N(argv[6])); b.reverse();
    Audit s(argv[1],mask(argv[2]));
    U x=compulsory(a,s.mask), y=compulsory(b,s.mask);
    same_exterior(a,b,s.mask,x,y);
    s.original(a,b,x,y);
    check(s.unmatched==0, "missing transfer on an unchanged interior");
    if (string(argv[8])=="anchor") {
        s.read(argv[7]);
        s.screen();
        s.price(b,y);
        s.report(a,b,argv[7]);
        s.conflicts(argv[7]);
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
    s.conflicts(argv[7]);
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B34 mixed proof: " << e.what() << '\n';
    return 1;
}
