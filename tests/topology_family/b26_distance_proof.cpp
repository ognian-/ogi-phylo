// Exclusion at a compulsory stem using B23 contraction signatures on
// both sides. A matching labeled response transfers a price, never a
// named count. The latter is verified by an independent grammar product.
#include "b26_distance_shell.hpp"

namespace {
using Layer=std::array<Frontier,3>;
struct Study {
    Observations obs;
    const U offset,goal;
    const Mask mask;
    Floor floor;
    Bank bank;
    Wide work_inside{},work_outside{},work_local{};
    U local_min{629},local_misses{},peak{},depth{};
    Wide scored{},closed_trials{},open_trials{},bounds{},remaining{};
    U best{};
    std::array<Wide,3> outside{},misses{},open_diff{},closed_diff{};
    Study(const char* path,const Mask& cut)
      :obs(path),offset(private_bases(obs)),goal(629-offset),mask(cut),floor(mask,obs),best(goal) {
#ifndef B26_SHELL_CONTROL
        check(offset==149,"unexpected private offset");
#endif
    }
    Key translate(const Bank& source,Key key) {
        for(auto& k:key)if(k!=none)k=bank.intern(source.profiles[k]);
        std::sort(key.begin(),key.end());
        return key;
    }
    // Use a single shared dictionary and a minimum cost for each
    // frontier. A root edge which survives is resolved on this side.
    void project(Shell& shell,Layer& exposed,Layer& closed) {
        shell.compute(2);
        work_inside+=shell.s.products;
        peak=std::max(peak,shell.s.peak);
        for(U d=0;d<3;++d) {
            for(auto& [key,price]:shell.terminal[d]){
                auto w=translate(shell.s.bank,key);
                minimize(exposed[d],w,price);
                for(auto v:bank.resolve(w))minimize(closed[d],single(v.label),price+v.cost);
                bank.trim();
            }
        }
        // Check the contracted-forest view at budget zero against the
        // ordinary bottom-up chart, independently of label numbers.
        Frontier ordinary;
        for(auto& it:shell.s.cells.back().open[0])
            minimize(ordinary,translate(shell.s.bank,it.key),it.cost);
        check(ordinary==closed[0],"inconsistent zero-budget resolution");
    }
    static void remove_covered(Frontier& f,const Layer& old,U d) {
        for(auto p=f.begin();p!=f.end();) {
            bool done=false;
            for(U j=0;j<=d;++j){
                auto it=old[j].find(p->first);
                if(it!=old[j].end() && it->second<=p->second)done=true;
            }
            if(done)p=f.erase(p);
            else ++p;
        }
    }
    void local(Graph& g,U cut) {
        Search s(g,obs,0,629,offset);
        s.select();s.originals();
        for(auto e:s.cells[cut].out) {
            U price=offset+floor.lower(s.bank,single(e.label),e.cost);
            local_min=std::min(local_min,price);
            local_misses+=price<629;
        }
        if(!local_misses)return;
        // An unchanged exterior only. Every budget-three contraction
        // entirely below this edge can be completed in the original
        // exterior, including closures internal to the changed part.
        for(U i=0;i<=cut;++i){
            auto& p=g.nodes[i];
            if(!subset_of(g.spans[p.span].m,mask))continue;
            if(p.start<p.stop)for(U d=0;d<=3;++d)s.changed(i,d);
            s.intersections(i);
        }
        best=std::min(best,s.best);
        work_local=s.products;
        peak=std::max(peak,s.peak);
    }
    // The stem is gone. Resolve at most six branches, keeping one as
    // the external port. An empty intersection costs at least one.
    void crossing(const Key& out,const Key& in,U price) {
        ++open_trials;
        U bound=price;
        for(U w=0;w<20;++w) {
            Wide common=~Wide(0);
            for(auto j:out)if(j!=none)common&=bank.profiles[j].sets[w];
            for(auto j:in)if(j!=none)common&=bank.profiles[j].sets[w];
            bound+=std::popcount(~(common|common>>1|common>>2|common>>3)&0x1111111111111111ULL);
        }
        if(bound>=goal)return;
        ++remaining;
        Key v;
        v.fill(none);
        U size=0;
        for(U i=1;i<out.size();++i)if(out[i]!=none)v.at(size++)=out[i];
        for(auto j:in)if(j!=none)v.at(size++)=j;
        check(size&&size<=5,"crossing arity");
        std::sort(v.begin(),v.end());
        for(auto t:bank.resolve(bank.absorb(v))) {
            ++scored;
            best=std::min(best,price+t.cost+bank.combine(t.label,out[0]).cost);
        }
    }
    // At a retained stem a zero on either side is covered by the
    // donor or the interior test. Small controls exercise those cases
    // here too, without relying on either premise.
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
                    for(auto& [k,c]:exposed[h])crossing(q,k,cost+c);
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
    void run(Graph& a,Graph& b) {
        U x=compulsory(a,mask),y=compulsory(b,mask);
        check(a.nodes[x].outside==b.nodes[y].outside&&a.total<b.total,"changed exterior count");
        same_exterior(a,b,mask,x,y);
        local(b,y);
        std::cerr<<"local "<<local_min<<" misses "<<local_misses<<" products "<<work_local<<'\n';
        Layer old_open,old_closed,new_open,new_closed;
        {
            Shell shell(a,obs,offset,x,false);
            project(shell,old_open,old_closed);
        }
        {
            Shell shell(b,obs,offset,y,false);
            project(shell,new_open,new_closed);
        }
        bool check_mixed=false;
        for(U d=0;d<3;++d) {
            remove_covered(new_open[d],old_open,d);
            remove_covered(new_closed[d],old_closed,d);
            open_diff[d]=new_open[d].size();
            closed_diff[d]=new_closed[d].size();
            if(open_diff[d]){depth=std::max(depth,2-d);check_mixed=true;}
            if(closed_diff[d]){
                check(d,"new unchanged cut response");
                depth=std::max(depth,3-d);
                check_mixed=true;
            }
            std::cerr<<"budget "<<d<<" open "<<open_diff[d]<<" closed "<<closed_diff[d]<<'\n';
        }
        if(check_mixed){
            Shell shell(b,obs,offset,y,true);
            mixed(shell,new_open,new_closed);
        }
        std::cout<<"tips\tbefore\tafter\tsites\tpair_bonus\tlocal_floor\tlocal_misses\tlocal_products\tinside_products\toutside_products\tpeak"
                 <<"\topen0\topen1\topen2\tclosed0\tclosed1\tclosed2\tdepth"
                 <<"\toutside0\toutside1\toutside2\tmiss0\tmiss1\tmiss2"
                 <<"\topen_trials\tremaining\tresolved\tclosed_trials\tbest\n"
                 <<bits(mask)<<'\t'<<a.total<<'\t'<<b.total<<'\t'<<floor.sites<<'\t'<<floor.pairs.size()
                 <<'\t'<<local_min<<'\t'<<local_misses<<'\t'<<work_local<<'\t'<<work_inside<<'\t'<<work_outside<<'\t'<<peak;
        for(auto v:open_diff)std::cout<<'\t'<<v;
        for(auto v:closed_diff)std::cout<<'\t'<<v;
        std::cout<<'\t'<<depth;
        for(auto v:outside)std::cout<<'\t'<<v;
        for(auto v:misses)std::cout<<'\t'<<v;
        std::cout<<'\t'<<open_trials<<'\t'<<remaining<<'\t'<<scored<<'\t'<<closed_trials<<'\t'<<offset+best<<'\n';
        check(bool(std::cout.flush())&&best==goal,"unresolved budget-three contraction");
    }
};
}
#ifndef B26_SHELL_CONTROL
int main(int argc,char** argv)try{
    check(argc==7,"OBS MASK OLD COUNT NEW COUNT");
    Graph a,b;
    a.read(argv[3],N(argv[4]));a.reverse();
    b.read(argv[5],N(argv[6]));b.reverse();
    Study s(argv[1],mask(argv[2]));
    s.run(a,b);
    return 0;
}catch(const std::exception& e){std::cerr<<"cut proof: "<<e.what()<<'\n';return 1;}
#endif
