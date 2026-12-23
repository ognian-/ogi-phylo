#include "b24_cross_price.hpp"
namespace {
using Set=std::unordered_set<Wide>;
struct Policy {
    vector<Choice> one,two;
    Set owned;
    bool available(const vector<Offer>& v,const Choice& c) const {
        return !owned.count(v[c.lower].key(0))&&!owned.count(v[c.upper].key(1));
    }
    void add(const vector<Offer>& v,const Choice& c) {
        owned.insert(v[c.lower].key(0));owned.insert(v[c.upper].key(1));
        two.push_back(c);
    }
    void whole(const vector<Offer>& v,U i) {
        auto& o=v[i];auto& r=o.c;
        Choice c{i,i,r.cost,r.receiver};
        if(r.fresh==3) {
            if(two.size()<150000&&available(v,c))add(v,c);
        } else if(one.size()<450000&&owned.insert(o.key(r.fresh==2)).second)one.push_back(c);
    }
};
struct Auction {
    Pool& data;
    Price& matrix;
    const vector<Offer>& v;
    const string root;
    std::array<vector<U>,2> order;
    vector<U> local;
    using Pair=std::array<Wide,2>;
    const string names="SVLGPCFMXE";
    struct Claim {U row,side,owners;};
    std::unordered_map<Wide,U> index;
    vector<Claim> claims;
    std::ofstream meta{root+"selection.tsv"},ledger{root+"offers.tsv"},origins{root+"origins.tsv"};
    U paid{};
    void prepare() {
        for(U i=0;i<v.size();++i)if(v[i].c.cost==629) {
            order[v[i].history].push_back(i);local.push_back(i);
        }
        auto sort=[&](vector<U>& rows,bool base){
            std::sort(rows.begin(),rows.end(),[&](U i,U j){
                auto score=[&](U k){return base?v[k].c.base:v[k].c.receiver;};
                return score(i)!=score(j)?score(i)>score(j):i<j;
            });
        };
        for(auto& rows:order)sort(rows,false);
        sort(local,true);
        auto& q=matrix.output;
        std::sort(q.begin(),q.end(),[](auto& a,auto& b){
            auto& x=a.crossed;auto& y=b.crossed;
            return x.weight!=y.weight?x.weight>y.weight:x.lower<y.lower;
        });
        index.reserve(7000000);claims.reserve(7000000);
        meta<<"arm\tone\ttwo\tslots\tfirst_licensed\tmixed_history\tuphill_source\tuphill_result\n";
        ledger<<"arm\ti\tlower\tupper\tfresh\tprice\texposure\n";
        origins<<"arm\ti\tspan\tscope\tfresh\tprice\texposure\tls\tlp\tlcost\tlparent\tlc\tlx\tly\tlz"
               "\tus\tup\tucost\tuparent\tuc\tux\tuy\tuz\n";
    }
    void record(char name,const Policy& arm) {
        U bit=1u<<names.find(name);
        U added=0,from_both=0,uphill=0,failed=0,seq=0;
        auto claim=[&](U i,U side) {
            auto [it,newly]=index.emplace(v[i].key(side),id(claims.size()));
            if(newly){++added;claims.push_back({i,side,bit});}
            else {
                auto& tag=claims[it->second].owners;
                check(!(tag&bit),"repeated purchase within arm");
                tag|=bit;
            }
        };
        for(auto block:{&arm.one,&arm.two})for(auto& q:*block) {
            auto& l=v[q.lower];auto& r=v[q.upper];
            bool crossed=q.lower!=q.upper;
            U fresh=crossed?3:l.c.fresh;
            check(!crossed||(l.middle==r.middle&&(l.c.fresh&1)&&(r.c.fresh&2)),"pair inventory");
            check((block==&arm.two)==(fresh==3),"charge type");
            if(fresh&1)claim(q.lower,0);
            if(fresh&2)claim(q.upper,1);
            from_both+=l.history!=r.history;
            uphill+=std::max(l.c.cost,r.c.cost)>629;
            failed+=q.price>629;
            ledger<<name<<'\t'<<seq<<'\t'<<q.lower<<'\t'<<q.upper<<'\t'<<fresh<<'\t'<<q.price<<'\t'<<q.weight<<'\n';
            if(seq<4||name=='C'||name=='F'||name=='M'||name=='P') {
                auto& s=data.search(q.lower);
                auto m=unite(s.label(l.c.t.x),s.label(l.c.t.z));
                origins<<name<<'\t'<<seq<<'\t'<<::name(m)<<'\t'<<data.scope(l.middle)<<'\t'<<fresh<<'\t'<<q.price<<'\t'<<q.weight;
                for(auto row:{q.lower,q.upper}) {
                    auto& o=v[row];
                    origins<<'\t'<<o.history<<'\t'<<o.c.probe<<'\t'<<o.c.cost<<'\t';
                    o.c.t.print(origins);
                }
                origins<<'\n';
            }
            ++seq;
        }
        U slots=id(arm.one.size()+2*arm.two.size());
        meta<<name<<'\t'<<arm.one.size()<<'\t'<<arm.two.size()<<'\t'<<slots<<'\t'<<added<<'\t'
            <<from_both<<'\t'<<uphill<<'\t'<<failed<<'\n'<<std::flush;
        paid+=slots;
    }
    void choose(U extra) {
        prepare();
        Policy stale,live,local_rule,common;
        U length=std::max(order[0].size(),order[1].size());
        // Shared fixed scans of the two orderings and every coherent
        // cross. Only the admission masks differ between interventions.
        for(U j=0;j<length;++j)for(U k:{1u,0u})if(j<order[k].size()) {
            U i=order[k][j];
            (k?live:stale).whole(v,i);common.whole(v,i);
        }
        for(auto i:local)local_rule.whole(v,i);
        U single=450000,two=150000;
        for(auto arm:{&stale,&live,&local_rule,&common}) {
            single=std::min(single,id(arm->one.size()));
            two=std::min(two,id(arm->two.size()));
        }
        check(single&&two>8192,"empty source arm");
        U stem=two-8192;
        common.one.resize(single);
        Policy direct,cross,blind,missing;
        direct.two.assign(common.two.begin()+stem,common.two.begin()+two);
        common.two.resize(stem);
        common.owned.clear();
        for(auto& q:common.one)common.owned.insert(v[q.lower].key(v[q.lower].c.fresh==2));
        for(auto& q:common.two) {
            common.owned.insert(v[q.lower].key(0));common.owned.insert(v[q.upper].key(1));
        }
        for(auto& q:matrix.output) {
            if(!common.available(v,q.crossed))continue;
            if(q.scope==0&&cross.two.size()<8192&&cross.available(v,q.crossed)
              &&common.available(v,q.blind)&&blind.available(v,q.blind)) {
                cross.add(v,q.crossed);
                blind.add(v,q.blind);
            }
            if(q.scope==2&&missing.two.size()<8192&&missing.available(v,q.crossed))missing.add(v,q.crossed);
        }
        U tails=std::min(id(cross.two.size()),id(missing.two.size()));
        check(tails>0,"empty matched tail");
        for(auto arm:{&direct,&cross,&blind,&missing})arm->two.resize(tails);
        for(auto arm:{&stale,&live,&local_rule}){arm->one.resize(single);arm->two.resize(stem+tails);}
        record('S',stale);record('V',live);record('L',local_rule);record('G',common);
        record('P',direct);record('C',cross);record('F',blind);record('M',missing);
        Policy additional;
        for(auto& q:matrix.output)if(additional.available(v,q.crossed))additional.add(v,q.crossed);
        record('X',additional);
        Policy further;
        U taken=0;
        auto submit=[&](U i){
            auto& q=v[i].c;U charge=std::popcount(q.fresh);
            if(taken+charge>extra)return;
            for(U k=0;k<2;++k)if((q.fresh>>k&1)&&
               (index.contains(v[i].key(k))||further.owned.contains(v[i].key(k))))return;
            for(U k=0;k<2;++k)if(q.fresh>>k&1)further.owned.insert(v[i].key(k));
            (charge==1?further.one:further.two).push_back({i,i,q.cost,q.receiver});
            taken+=charge;
        };
        for(U j=0;j<local.size()&&taken<extra;++j) {
            for(U k:{1u,0u})if(j<order[k].size())submit(order[k][j]);
            submit(local[j]);
        }
        record('E',further);
        std::ofstream work(root+"workspace.tsv");
        work<<"offers\tintact_eligible\tstale\trefreshed\tcompatible_crosses\tslots\tunique\n"
            <<v.size()<<'\t'<<local.size()<<'\t'<<order[0].size()<<'\t'<<order[1].size()
            <<'\t'<<matrix.output.size()<<'\t'<<paid<<'\t'<<claims.size()<<'\n';
        check(meta.flush()&&ledger.flush()&&origins.flush()&&work.flush(),"portfolio receipts");
    }
    void write() {
        std::ofstream rules(root+"claims.tsv"),license(root+"rights.tsv");
        rules<<"parent\tleft\tright\n";license<<"policies\n";
        for(auto& q:claims) {
            data.search(q.row).rules(v[q.row].c.t)[q.side].print(rules);
            license<<q.owners<<'\n';
        }
        check(rules.flush()&&license.flush(),"menu export");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==8,"OBS S N0 V N1 PREFIX EXTRA");
    Observations obs(argv[1]);
    History past(obs,argv[2],argv[3]),live(obs,argv[4],argv[5]);
    Pool p{past,live,argv[6]};p.read();
    Price price{p,p.v};price.run();
    Auction selection{p,price,p.v,p.root};
    selection.choose(std::stoul(argv[7]));
    selection.write();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
