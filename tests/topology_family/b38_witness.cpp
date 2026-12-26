// Existence of a new term through a market. The sampled grammar gives
// positive witnesses only. The dense recurrence is an independent judge.
#include "dependency-core.hpp"
#include <ctime>
#include "b38_access.hpp"
#include "b38_groups.hpp"

namespace {
Wide now(){
    timespec t;
    check(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t)==0,"process clock");
    return Wide(t.tv_sec)*1000000000+t.tv_nsec;
}
bool covered(Flag a,Flag b){
    return !(a.fresh&~a.live) && !(a.live&~b.live) && !(a.fresh&~b.fresh);
}
struct Sample {
    const Dependency& d;
    vector<U> ends,chosen;
    Wide tagged{},eligible{};
    vector<Flag> in,out;
    void select(U quota,Wide jobs){
        auto& g=d.g;
        vector<U> parent(g.nodes.size()),child(parent);
        ends.resize(g.nodes.size()+1);
        for(U i=0;i<g.nodes.size();++i){
            auto& v=g.nodes[i];
            for(U k=v.start;k<v.stop;++k){
                auto tag=d.p.tags[k];
                if(tag){
                    ++tagged;
                    if(!(jobs&d.owned[tag].live))continue;
                    ++eligible;
                }else{
                    auto [a,b]=g.arcs[k];
                    if(parent[i]>=quota&&child[a]>=quota&&child[b]>=quota)continue;
                    ++parent[i];++child[a];++child[b];
                }
                chosen.push_back(k);
            }
            ends[i+1]=id(chosen.size());
        }
    }
    void run(Wide jobs,const Snapshot* start){
        auto& g=d.g;
        in.assign(g.nodes.size(),{});out.assign(g.nodes.size(),{});
        for(U i=0;i<g.nodes.size();++i){
            auto& v=g.nodes[i];
            if(v.start==v.stop||(start&&start->in[i]!=0))in[i].live=jobs;
            if(start&&start->out[i]!=0)out[i].live=jobs;
            for(U j=ends[i];j<ends[i+1];++j){
                U k=chosen[j];
                auto [a,b]=g.arcs[k];
                in[i].add(d.owned[d.p.tags[k]].join(in[a]).join(in[b]));
            }
        }
        out.back().live=jobs;
        for(U i=id(g.nodes.size());i--;){
            for(U j=ends[i];j<ends[i+1];++j){
                U k=chosen[j];
                auto [a,b]=g.arcs[k];
                auto context=d.owned[d.p.tags[k]].join(out[i]);
                out[a].add(context.join(in[b]));
                out[b].add(context.join(in[a]));
            }
        }
    }
};
struct Menu {
    U state{},lo{};
    Wide active{};
    vector<std::pair<U,Wide>> roles;
};
vector<Menu> read(const Dependency& d,Wide& late){
    std::ifstream f(d.root+"queries.txt");
    U i,l,u;
    string name;
    vector<Menu> menus;
    check(bool(f>>late)&&late&&!(late&~d.all),"late lanes");
    while(f>>i>>name>>l>>u){
        check(i==menus.size()&&l&&u,"market order");
        auto& m=menus.emplace_back();
        m.lo=l;
        check(bool(f>>m.active)&&!(m.active&~d.all),"active markets");
        for(U j=0;j<l+u;++j){
            U x;
            Wide mask;
            check(bool(f>>x>>mask)&&x&&x<d.p.head.size()&&!(mask&~m.active),"role");
            if(!j){
                m.state=d.p.places.at(d.p.head[x]).p;
                auto& s=d.g.spans[d.g.nodes[m.state].span];
                check(s.label==name&&s.first==m.state&&s.end==m.state+1,"single state");
            }
            m.roles.emplace_back(x,mask);
        }
    }
    check(f.eof()&&!menus.empty(),"queries");
    return menus;
}
Flag role(const Dependency& d,U x,U center,bool lower,
          const vector<Flag>& in,const vector<Flag>& out,Wide& visits){
    Flag amount;
    for(U k=d.p.head[x];k!=none;k=d.p.places[k].next){
        auto& q=d.p.places[k];
        auto [a,b]=d.g.arcs[q.j];
        ++visits;
        if(lower){
            check(q.p==center,"lower contact");
            amount.add(in[a].join(in[b]));
        }else{
            check((a==center)!=(b==center),"upper contact");
            amount.add(out[q.p].join(in[a==center?b:a]));
        }
    }
    return amount;
}
struct Query {
    Wide screened=0,probes=0,visits=0;
    vector<Wide> witness;
    void run(const Dependency& d,const vector<Menu>& menus,Wide jobs,
             const vector<Flag>& in,const vector<Flag>& out){
        for(auto& m:menus){
            Wide live=jobs&m.active;
            if(!live){
                witness.push_back(0);
                continue;
            }
            ++screened;
            auto hit=live&(in[m.state].fresh|out[m.state].fresh);
            probes+=2;
            for(U j=0;j<m.roles.size();++j){
                auto [x,mask]=m.roles[j];
                ++probes;
                if(mask&live)hit|=live&mask&role(d,x,m.state,j<m.lo,in,out,visits).fresh;
            }
            witness.push_back(hit);
        }
    }
};
// If no newly allowed split can occur in a tree containing the
// middle clade, no paid entry or offered role at that middle can
// change on a menu with unchanged eligibility and positive contacts.
bool fits(const Mask& m,const Mask& a,const Mask& b){
    Wide both=0,extra=0,left=0,right=0;
    for(U k=0;k<m.size();++k){
        both|=m[k]&(a[k]|b[k]);
        extra|=(a[k]|b[k])&~m[k];
        left|=m[k]&~a[k];
        right|=m[k]&~b[k];
    }
    return !both||!extra||!left||!right;
}
void upper(const Dependency& d,const vector<Menu>& menus,const Query& full){
    vector<vector<U>> grants(d.jobs);
    for(U t=1;t<d.owned.size();++t)
        for(Wide f=d.owned[t].fresh;f;f&=f-1)
            grants[std::countr_zero(f)].push_back(t);
    auto mask_of=[&](U i)->const Mask&{return d.g.spans[d.g.nodes[i].span].m;};
    vector<Wide> direct(d.jobs),answer;
    std::ofstream out(d.root+"necessary.tsv");
    out<<"market\tactive\tchanged\tpossible\ttests\n";
    for(U k=0;k<menus.size();++k){
        auto& m=menus[k];
        const auto& base=mask_of(m.state);
        Wide possible=0,tests=0;
        for(Wide f=m.active;f;f&=f-1){
            auto j=std::countr_zero(f);
            for(U x:grants[j]){
                auto [a,b]=d.g.arcs[d.p.places[d.p.head[x]].j];
                ++tests;
                ++direct[j];
                if(fits(base,mask_of(a),mask_of(b))){
                    possible|=Wide(1)<<j;
                    break;
                }
            }
        }
        check(!(full.witness[k]&~possible),"omitted a changed contact");
        answer.push_back(possible);
        out<<k<<'\t'<<m.active<<'\t'<<full.witness[k]<<'\t'<<possible<<'\t'<<tests<<'\n';
    }
    check(bool(out.flush()),"clade tests");
    std::ofstream grouped(d.root+"grouped.tsv");
    grouped<<"job\tadded\tnodes\tcomparisons\tmenus\tactive\tyes\tdirect\tprobes\tleaves\tbytes\n";
    for(U j=0;j<d.jobs;++j){
        GrantIndex tree(d,grants[j]);
        Wide seen=0,total=0;
        for(U k=0;k<menus.size();++k){
            auto& menu=menus[k];
            if(!(menu.active>>j&1))continue;
            ++seen;
            bool hit=tree.possible(mask_of(menu.state));
            check(hit==bool(answer[k]>>j&1),"unsafe block shortcut");
            total+=hit;
        }
        grouped<<j<<'\t'<<grants[j].size()<<'\t'<<tree.tree.size()<<'\t'<<tree.comparisons
               <<'\t'<<menus.size()<<'\t'<<seen<<'\t'<<total<<'\t'<<direct[j]<<'\t'<<tree.probes
               <<'\t'<<tree.leaves<<'\t'<<tree.tree.size()*sizeof(GrantIndex::Node)<<'\n';
    }
    check(bool(grouped.flush()),"grouped proof");
}

void judge(const Dependency& d,const vector<Menu>& menus,const Sample& s,Wide mask,Wide& checks){
    for(U i=0;i<d.g.nodes.size();++i){
        check(covered(s.in[i],d.inside[i])&&covered(s.out[i],d.outside[i]),"false witness");
        check(!((s.in[i].live|s.out[i].live)&~mask),"unpaid lane");
    }
    Wide other=0;
    for(auto& m:menus)for(U j=0;j<m.roles.size();++j){
        U x=m.roles[j].first;
        auto y=role(d,x,m.state,j<m.lo,s.in,s.out,checks);
        auto z=role(d,x,m.state,j<m.lo,d.inside,d.outside,other);
        check(covered(y,z),"wrong role");
    }
    check(checks==other&&checks,"audit incomplete");
}

void run(Dependency& d){
    Wide late=0;
    auto menus=read(d,late);
    auto begin=now();
    Rights free(d.p.head.size());
    free[0]=1;
    auto start=d.p.evaluate(free,true);
    auto prep=now()-begin;
    check(start.total>0,"empty start");
    auto t=now();
    d.solve();
    auto dense=now()-t;
    audit_access(d,start);
    Query full;
    full.run(d,menus,d.all,d.inside,d.outside);
    upper(d,menus,full);
    std::ofstream bills(d.root+"witness-bill.tsv"),timing(d.root+"witness-time.tsv"),
                  out(d.root+"witness-mask.tsv");
    out<<"scope\tquota\tbase\tmarket\tpositive\n";
    timing<<"scope\tquota\tbase\trepeat\tbase_ns\tdense_ns\tselect_ns\trun_ns\tqueries_ns\n";
    bills<<"scope\tquota\tbase\tjobs\tstates\tproducts\ttag_tests\tenabled\tselected\tsetup"
           "\tvisits\tjoins\tmarkets\tprobes\trole_visits\tstates_checked\tplacements_checked\n";
    for(Wide jobs:{d.all,late})for(U q:{1,4}){
        auto name=jobs==d.all?"all":"late";
        Sample s{d};
        auto time=now();
        s.select(q,jobs);
        auto setup=now()-time;
        for(U base:{0,1}){
            Query test;
            for(U rep=0;rep<4;++rep){
                test=Query{};
                auto a=now();
                s.run(jobs,base?&start:nullptr);
                auto b=now();
                test.run(d,menus,jobs,s.in,s.out);
                auto c=now();
                timing<<name<<'\t'<<q<<'\t'<<base<<'\t'<<rep<<'\t'<<prep<<'\t'<<dense<<'\t'
                      <<setup<<'\t'<<b-a<<'\t'<<c-b<<'\n';
            }
            Wide audit=0;
            judge(d,menus,s,jobs,audit);
            auto count=d.g.arcs.size();
            bills<<name<<'\t'<<q<<'\t'<<base<<'\t'<<std::popcount(jobs)<<'\t'<<d.g.nodes.size()
                 <<'\t'<<count<<'\t'<<s.tagged<<'\t'<<s.eligible<<'\t'<<s.chosen.size()<<'\t'
                 <<(1+2*base)*count<<'\t'<<2*s.chosen.size()<<'\t'<<5*s.chosen.size()
                 <<'\t'<<test.screened<<'\t'<<test.probes<<'\t'<<test.visits
                 <<'\t'<<2*d.g.nodes.size()<<'\t'<<audit<<'\n';
            for(U i=0;i<menus.size();++i){
                auto witness=test.witness[i];
                check(!(witness&~(full.witness[i]&jobs)),"spurious change");
                out<<name<<'\t'<<q<<'\t'<<base<<'\t'<<i<<'\t'<<witness<<'\n';
            }
        }
    }
    check(bool(timing.flush()&&out.flush()&&bills.flush()),"incomplete witness");
}
}

int main(int argc,char** argv)try{
    check(argc==6&&string(argv[1])=="witness","mode file count path/ tmp/");
    Graph g;
    g.read(argv[2],N(argv[3]));
    Pricer p{g,argv[4],{},{none},{},{}};
    p.read();
    Dependency d{p,g,argv[5],{},{},{}};
    d.load();
    run(d);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
