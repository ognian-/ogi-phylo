// Input to a full open trial is the collection of exposed terminal
// ports, before forming the Cartesian products or applying a weak price.
// The closed trials are exact and identical for all four methods.
std::array<vector<std::pair<Key,U>>,3> external;
const Layer* child=nullptr;

void replay_open(const string& path,const Stream::Records& reference) {
    std::ofstream out(path+"/gather.clock");
    out<<"round\tslot\tmethod\topen\tsurvived\tprofiles\tjoins\tprices\twall_ns\tcpu_ticks\thz\n";
    for (U round=0;round<4;++round) for (U slot=0;slot<4;++slot) {
        constexpr U order[]={0,1,3,2};
        Strategy method=Strategy((round+order[slot])%4);
        using Clock=std::chrono::steady_clock;
        auto begin=Clock::now();
        auto start=std::clock();
        Wide swept=0,passed=0,profiles=0;
        Work result;
        {
            vector<Job> jobs;
            if (child) for (U d=0;d<3;++d) for (const auto& [key,cost]:external[d])
                for (U h=0;h+d<3;++h) for (const auto& [k,c]:(*child)[h]) {
                    ++swept;
                    Job trial{key,k,cost+c+offset,d,h};
                    U price=trial.base;
                    for (U w=0;w<20;++w) price+=std::popcount(failed(bank,trial,w));
                    if (price<target) jobs.push_back(trial);
                }
            passed=jobs.size();
            Stream fresh(bank,std::move(jobs));
            profiles=fresh.seed.profiles.size();
            if (passed) result=fresh.run(method);
        }
        auto elapsed=std::clock()-start;
        auto wall=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin);
        check(swept==open_trials && result==reference[method],"different paid open sweep");
        out<<round<<'\t'<<slot<<'\t'<<names[method]<<'\t'<<swept<<'\t'<<passed<<'\t'
           <<profiles<<'\t'<<result.joins<<'\t'<<result.prices<<'\t'
           <<wall.count()<<'\t'<<elapsed<<'\t'<<CLOCKS_PER_SEC<<'\n';
    }
    check(bool(out.flush()),"open timing");
}
