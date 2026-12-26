// Compare granted split names, active placements and the subset actually
// supported above and below in a complete tree at each paid transition.
// No product is removed from the inventory.
void audit_access(const Dependency& d,const Snapshot& start){
    auto& p=d.p;
    auto& g=d.g;
    const auto zero=Wide(1)<<d.jobs;
    const auto all=zero|d.all;
    struct Counts {
        Wide live=0,tagged=0,paid=0,enabled=0,below=0,above=0,dead=0,idle=0;
        Wide added=0,asleep=0,reactivated=0,new_hits=0;
    };
    vector<Counts> cases(d.jobs+1);
    auto each=[&](Wide flags,auto fn){
        for(;flags;flags&=flags-1)fn(cases[std::countr_zero(flags)]);
    };
    auto inside=[&](U i){return d.inside[i].live|(start.in[i]!=0?zero:0);};
    auto outside=[&](U i){return d.outside[i].live|(start.out[i]!=0?zero:0);};
    vector<Wide> visible(p.head.size());
    Wide free=0,rare=0,charged=0;
    for(U i=0;i<g.nodes.size();++i){
        auto& v=g.nodes[i];
        each(inside(i)&outside(i),[](auto& c){++c.live;});
        for(U j=v.start;j<v.stop;++j){
            auto [a,b]=g.arcs[j];
            auto x=p.tags[j];
            auto active=x?d.owned[x].live:all;
            if(!x)++free;else ++charged;
            auto bot=inside(a)&inside(b),top=outside(i);
            auto reached=active&top&bot;
            auto lost=active&~reached;
            if(x){
                visible[x]|=reached;
                each(active,[](auto& c){++c.tagged;});
                each(d.owned[x].fresh&reached,[](auto& c){++c.new_hits;});
            }else if(!(reached&zero)){
                each(reached,[](auto& c){++c.reactivated;});
            }
            if(lost){
                ++rare;
                each(lost,[](auto& c){++c.dead;});
                each(lost&~bot,[](auto& c){++c.below;});
                each(lost&~top,[](auto& c){++c.above;});
            }
        }
    }
    for(U x=1;x<d.owned.size();++x){
        auto r=d.owned[x];
        check(!(visible[x]&~r.live),"unsupported placement");
        each(r.live,[](auto& c){++c.paid;});
        each(visible[x],[](auto& c){++c.enabled;});
        each(r.live&~visible[x],[](auto& c){++c.idle;});
        each(r.fresh,[](auto& c){++c.added;});
        each(r.fresh&~visible[x],[](auto& c){++c.asleep;});
    }
    check(free+charged==g.arcs.size()&&charged==p.places.size(),"missed placement");
    std::ofstream out(d.root+"access.tsv");
    out<<"live\tfree\tpaid\tactive\treached\tdead\tbelow\tabove\tusable\tdormant\tadded"
         "\tdormant_added\treactivated\tadded_hits\tvisits\tunreached_somewhere\n";
    for(U j=0;j<=d.jobs;++j){
        auto& c=cases[j?j-1:d.jobs];
        auto active=free+c.tagged;
        out<<c.live<<'\t'<<free<<'\t'<<c.paid<<'\t'<<active<<'\t'<<active-c.dead<<'\t'<<c.dead
           <<'\t'<<c.below<<'\t'<<c.above<<'\t'<<c.enabled<<'\t'<<c.idle<<'\t'<<c.added<<'\t'
           <<c.asleep<<'\t'<<c.reactivated<<'\t'<<c.new_hits<<'\t'<<g.arcs.size()<<'\t'<<rare<<'\n';
    }
    check(bool(out.flush()),"market access");
}
