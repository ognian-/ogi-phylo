// Independent full-menu verification and exact restrictions to submenus.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <unordered_map>
#include <unordered_set>

namespace {
Wide key(U a,U b) { return (Wide(a)<<32) | b; }

struct Recount {
    Graph g;
    vector<uint8_t> flags;
    std::map<Mask,U> ranks;
    std::unordered_set<Wide> prior;
    std::unordered_map<Wide,uint8_t> flags_by_pair;
    N initial;
    string prefix;
    Recount(const Observations& obs,const string& path,N base,N total,const string& folder)
        :initial(base),prefix(folder) {
        {
            Graph j;
            j.read(path,initial,&obs,629);
            for (auto& s:j.spans) ranks[s.m]=id(ranks.size());
            prior.reserve(4000000);
            for (auto [x,y]:j.arcs) prior.insert(key(j.nodes[x].span,j.nodes[y].span));
        }
        g.read(prefix+"both/repriced.tsv",total,&obs,629);
        g.reverse();
        vector<U> span;
        for (auto& s:g.spans) span.push_back(ranks.try_emplace(s.m,id(ranks.size())).first->second);
        U bit=1;
        for (const string& panel:vector<string>{"flat-bridge","flat-end","up-bridge","up-end"}) {
            std::ifstream input(prefix+panel+".tsv");
            string header,a,b,c;
            std::getline(input,header);
            check(header=="parent\tleft\tright","wrong supplement");
            while (input>>a>>b>>c) {
                auto p=mask(a),x=mask(b),y=mask(c);
                for (U j=0;j<5;++j) check(!(x[j]&y[j]) && p[j]==(x[j]|y[j]),"bad split");
                check(x<y,"noncanonical split");
                const auto left=ranks.try_emplace(x,id(ranks.size())).first->second;
                const auto right=ranks.try_emplace(y,id(ranks.size())).first->second;
                check(!prior.contains(key(left,right)),"old proposal");
                flags_by_pair[key(left,right)]|=bit;
            }
            check(input.eof(),"supplement read");
            bit*=2;
        }
        flags.reserve(g.arcs.size());
        for (auto [x,y]:g.arcs) {
            Wide k=key(span[g.nodes[x].span],span[g.nodes[y].span]);
            if (prior.contains(k)) flags.push_back(0);
            else flags.push_back(flags_by_pair.at(k));
        }
    }

    N tally(std::ostream& out,const string& name,U allowed,U second=15) const {
        vector<N> ways(g.nodes.size());
        auto usable=[&](U j){
            return !flags[j] || ((flags[j]&allowed) && (flags[j]&second));
        };
        for (U i=0;i<g.nodes.size();++i) {
            const auto& v=g.nodes[i];
            if (v.start==v.stop) ways[i]=1;
            for (U j=v.start;j<v.stop;++j) {
                auto [a,b]=g.arcs[j];
                if (usable(j))
                    mpz_addmul(ways[i].get_mpz_t(),ways[a].get_mpz_t(),ways[b].get_mpz_t());
            }
        }
        N total=0;
        for (U i=g.spans.back().first;i<g.nodes.size();++i) total+=ways[i];
        check(total>=initial && total<=g.total,"incumbent inclusion");
        if (!allowed) {
            check(total==initial,"wrong J");
            vector<N> ext(g.nodes.size());
            for (U i=g.spans.back().first;i<g.nodes.size();++i) ext[i]=1;
            U live=0,reused=0,expanded=0,internal=0;
            N new_exterior=0,cross_check=0;
            for (U i=id(g.nodes.size());i--;) {
                if (!ext[i]) continue;
                const auto& v=g.nodes[i];
                check(v.inside>=ways[i] && v.outside>=ext[i] && ways[i]>0,"missing prior derivation");
                ++live;
                expanded+=v.outside>ext[i];
                internal+=v.inside>ways[i];
                cross_check+=ways[i]*ext[i];
                new_exterior+=ways[i]*(v.outside-ext[i]);
                for (U j=v.start;j<v.stop;++j) {
                    auto [a,b]=g.arcs[j];
                    if (usable(j) && ways[a]!=0 && ways[b]!=0) {
                        ++reused;
                        mpz_addmul(ext[a].get_mpz_t(),ext[i].get_mpz_t(),ways[b].get_mpz_t());
                        mpz_addmul(ext[b].get_mpz_t(),ext[i].get_mpz_t(),ways[a].get_mpz_t());
                    }
                }
            }
            check(live==505223 && reused==41249271 && cross_check==initial*593,"old state recovery");
            std::ofstream edges(prefix+"exterior.tsv");
            edges<<"prior_states\tprior_rules\tmore_exteriors\tmore_interiors\told_inside_new_exterior_incidences\n"
                 <<live<<'\t'<<reused<<'\t'<<expanded<<'\t'<<internal<<'\t'<<new_exterior<<'\n';
            check(bool(edges.flush()),"exterior write");
        }
        U splits=0;
        for (auto [k,f]:flags_by_pair) splits+=(f&allowed)&&(f&second);
        out<<name<<'\t'<<splits<<'\t'<<total<<'\t'<<total-initial<<std::endl;
        return total;
    }
    void run() {
        std::ofstream out(prefix+"panels.tsv");
        out<<"panel\tsupplemental_splits\ttrees\tadded\n";
        tally(out,"J",0);
        tally(out,"flat_bridge",1);
        tally(out,"flat_end",2);
        tally(out,"up_bridge",4);
        tally(out,"up_end",8);
        tally(out,"both_bridges",5);
        tally(out,"both_ends",10);
        N a=tally(out,"flat",3), b=tally(out,"up",12);
        N c=tally(out,"intersection",3,12);
        check(g.total>=a+b-c,"literal union exceeds reprice");
        out<<"literal_union\t-\t"<<a+b-c<<'\t'<<a+b-c-initial<<'\n';
        out<<"both\t"<<flags_by_pair.size()<<'\t'<<g.total<<'\t'<<g.total-initial<<'\n';
        check(bool(out.flush()),"panel write");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"expected OBS GRAMMAR START_COUNT FINAL_COUNT PREFIX");
    Recount(Observations(argv[1]),argv[2],N{argv[3]},N{argv[4]},argv[5]).run();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"menu audit "<<e.what()<<'\n';
    return 1;
}
