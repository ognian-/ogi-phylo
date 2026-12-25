// The B34 independent reader indexes by the opposite daughter. It does
// not include any native pricing or propagation code. Add all paid roots
// and the incidence counts for the three offer lists at fixed permissions.
#define main archived_b34_masks
#include "b34_reply_physical.cpp"
#undef main

namespace {
#include "b35_reply_trace.hpp"
void inspect35(Proof& p,const string& tmp,const string& output){
    Trace35 trace(p,output,tmp);
    trace.sample(p,p.jobs[p.choice].name);
    std::ofstream bill(tmp+"strata.tsv"),payments(tmp+"paid.tsv");
    bill<<"stage\tmembership\tstates\tvisits\tterms\n";
    payments<<"stage\tactive\tcount\n";
    for(U k=1;k<p.jobs.size();++k){
        auto& tag=p.jobs[k].name;
        Bits active=Bits(1)<<k;
        if(tag=="start"||tag=="P1"||tag=="D1"){
            require(p.jobs.at(k+1).name==tag+"-0"&&p.jobs.at(k+2).name==tag+"-1","wrong bank labels");
            // Bit zero denotes membership in the smallest bank's mask,
            // bit one the first wave, and bit two the complete bank.
            auto membership=[&](U i){
                Bits v=(p.node[i].declared>>k)&7;
                return (v>>1)|((v&1)<<2);
            };
            Bits states[8]{},visits[8]{},terms[8]{};
            for(U i=0;i<p.n;++i){
                auto& v=p.node[i];
                auto group=membership(i);
                ++states[group];visits[group]+=v.end-v.begin;
            }
            for(auto& q:p.edge)if(p.grants[q.tag].active&active){
                ++terms[membership(q.a)];++terms[membership(q.b)];
            }
            for(U group=0;group<8;++group)
                bill<<tag<<'\t'<<group<<'\t'<<states[group]<<'\t'<<visits[group]<<'\t'<<terms[group]<<'\n';
        }
        if(tag.find('-')==string::npos&&(tag=="start"||tag[0]=='P')){
            Bits count=0;
            for(auto& v:p.node){
                v.i=(v.begin==v.end);
                for(U j=v.begin;j<v.end;++j){
                    auto [a,b,t]=p.edge[j];
                    if(p.grants[t].active&active){
                        ++count;
                        v.i+=p.node[a].i*p.node[b].i;
                    }
                }
            }
            payments<<tag<<'\t'<<count<<'\t'<<p.node.back().i<<'\n';
            if(tag=="start")trace.initial(p,active);
        }
    }
    require(bool(bill.flush()&&payments.flush()),"incidence ledgers");
}
}
int main(int argc,char** argv)try{
    require(argc==4,"SOURCE/ OUTPUT/ SCRATCH/");
    Proof p;
    p.requests(argv[3],argv[2]);
    p.inventory(argv[1],argv[3]);
    p.evaluate(argv[1]);
    p.roleIndex(argv[2]);
    p.projection(argv[3]);
    p.report(argv[3]);
    inspect35(p,argv[3],argv[2]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
