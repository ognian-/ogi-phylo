// Check the d10 four-site test without a solver or earlier campaign state.
// Input contains nonnegative excess variables at 180 site representatives.
// Binary columns use the 183 distinct words in the projection. Bit zero of
// each column belongs to the all-zero word of the fixed ancestor.
#include "a38_vectors.hpp"
#include <bitset>
#include <map>
#include <set>
#include <string>
#include <utility>

namespace {
using U = unsigned;
using N = std::uint64_t;
using Quad = std::array<U,4>;
using Key = std::array<std::pair<U,U>,4>;  // sorted (owner, excess) pairs
using Mask = std::bitset<183>;
template<class T> using Field = std::array<T,668>;
constexpr U rows = 6007;
constexpr U room = 628-375;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
U number(U low,U high) {
    std::int64_t n;
    require(bool(std::cin >> n) && n>=low && n<=high,"integer outside range");
    return U(n);
}
void expect(const char* label) {
    std::string s;
    require(bool(std::cin >> s) && s==label,"unexpected record");
}
U dot(Quad a,Quad b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];
}
Quad unpack(U v) {
    return {cube38::get(v,0),cube38::get(v,1),cube38::get(v,2),cube38::get(v,3)};
}
struct Row {
    U rhs;
    std::vector<std::pair<U,U>> terms;
};
struct Plan {
    Field<U> x{};
    U misses{};
    Key key{};
};
struct Price {
    Quad weights;
    U minimum;
};

struct Check {
    cube38::Catalogue cube;
    Field<U> copies{},owner{};
    Field<Mask> split{};
    std::vector<U> sites;
    std::vector<Row> bank;
    std::array<Plan,2> plans{};
    std::map<U,std::vector<Quad>> holes;
    std::set<Key> pending;
    U midpoint_supports{},incidences{},conditions{},lifts{};

    U variable() const {
        const U i=number(1,667);
        require(copies[i]>0,"unknown variable");
        return i;
    }
    void input() {
        expect("d10-quartets"); number(1,1);
        expect("copies");
        for (U j=0;j<180;++j) {
            U i=number(1,667);
            require(!copies[i],"repeated owner");
            copies[i]=number(1,4);
        }
        require(std::accumulate(copies.begin(),copies.end(),0u)==199,"objective");
        Field<U> seen{};
        for (U j=0;j<148;++j) {
            expect("column");
            U i=number(1,667),a=variable();
            require(sites.empty() || sites.back()<i,"unordered column");
            std::string s;
            require(bool(std::cin >> s) && s.size()==183 && s[0]=='0' &&
                    s.find_first_not_of("01")==std::string::npos,"bad mask");
            for (U k=0;k<s.size();++k) split[i][k]=s[k]=='1';
            require(split[i].any(),"constant column");
            U first=i;
            for (U v:sites) if (split[i]==split[v]) {first=v;break;}
            require(first==a && (a==i || !copies[i]),"wrong column owner");
            owner[i]=a;
            ++seen[a];
            sites.push_back(i);
        }
        U binary=0;
        for (U i:sites) if (owner[i]==i) {
            require(seen[i]==copies[i],"wrong multiplicity");
            ++binary;
        }
        require(binary==129,"binary owners");
        for (U k=1;k<183;++k) {
            U i=0;
            while (i<sites.size() && split[sites[i]][k-1]==split[sites[i]][k]) ++i;
            require(i<sites.size() && split[sites[i]][k],"noncanonical words");
        }
        for (U j=0;j<rows;++j) {
            expect("row");
            Row r{number(0,2201),{}};
            U n=number(0,180),previous=0;
            for (U k=0;k<n;++k) {
                U i=variable();
                require(i>previous,"repeated row term");
                previous=i;
                r.terms.emplace_back(i,number(1,23));
            }
            bank.push_back(std::move(r));
        }
        for (auto& plan:plans) {
            expect("witness");
            U n=number(1,180),bill=0;
            for (U k=0;k<n;++k) {
                U i=variable();
                require(!plan.x[i],"repeated charge");
                plan.x[i]=number(1,room);
                bill+=copies[i]*plan.x[i];
            }
            require(bill==room,"wrong witness score");
            for (const auto& r:bank) {
                U paid=0;
                for (auto [i,c]:r.terms) paid+=c*plan.x[i];
                require(paid>=r.rhs,"violated unconditional row");
            }
        }
    }

    // Rather than assume a published list of midpoint exceptions, find
    // them on each actual support. At fixed first three budgets work
    // down from the greatest inadequate fourth budget. A separating price
    // for a budget excludes every smaller one. Eight represents [8,infinity)
    // and may be used for feasibility, but a separator must ignore that
    // coordinate. 256 exceeds every minimum for prices bounded by four.
    std::vector<Quad> classify(U w) const {
        const auto& front=cube.front[w/2];
        std::vector<Quad> points;
        for (U v:front) points.push_back(unpack(v));
        std::vector<Price> tests;
        for (U max=1;max<=4;++max) {
            for (U i=0;i<=max;++i) for (U j=0;j<=max;++j)
            for (U k=0;k<=max;++k) for (U l=0;l<=max;++l) {
                Quad p{i,j,k,l};
                if (std::max({i,j,k,l})!=max ||
                    std::gcd(std::gcd(i,j),std::gcd(k,l))!=1) continue;
                U low=256;
                for (Quad x:points) low=std::min(low,dot(p,x));
                tests.push_back({p,low});
            }
        }
        std::vector<Quad> unseen;
        for (U a=1;a<=8;++a) for (U b=1;b<=8;++b) for (U c=1;c<=8;++c) {
            U need=9;
            for (Quad x:points)
                if (x[0]<=a && x[1]<=b && x[2]<=c) need=std::min(need,x[3]);
            require(need==cube.cap[w/2].need[cube38::Table::index(a,b,c)],"bad threshold");
            for (U d=need-1;d>0;--d) {
                Quad v{a,b,c,d};
                for (U& x:v) if (x==8) x=256;
                if (std::any_of(tests.begin(),tests.end(),[v](Price p) {
                    return dot(v,p.weights)<p.minimum;
                })) break;
                bool midpoint=false;
                for (Quad x:points) for (Quad y:points) {
                    bool ok=true;
                    for (U i=0;i<4;++i) ok=ok && x[i]+y[i]==2*v[i];
                    if (ok) midpoint=true;
                }
                require(midpoint,"unresolved budget");
                unseen.push_back(v);
            }
        }
        return unseen;
    }

    U support(Quad addr) const {
        std::array<Mask,16> words;
        words[0].set();
        U n=1;
        for (U i:addr) {
            for (U j=0;j<n;++j) {
                words[n+j]=words[j]&split[i];
                words[j]^=words[n+j];
            }
            n*=2;
        }
        U w=0;
        for (U j=0;j<16;++j) if (words[j].any()) w|=1u<<j;
        return w;
    }
    Key key(Quad addr,Quad cap) const {
        Key k;
        for (U j=0;j<4;++j) k[j]={owner[addr[j]],cap[j]-1};
        std::sort(k.begin(),k.end());
        for (U j=1;j<4;++j) require(k[j].first!=k[j-1].first,"aliased midpoint");
        return k;
    }
    void physical() {
        U cases=0;
        // Walk named sites, including repeated columns. For each witness
        // accept every other quartet by exhibiting an attainable budget.
        for (U i=0;i<sites.size();++i) for (U j=i+1;j<sites.size();++j)
        for (U k=j+1;k<sites.size();++k) for (U l=k+1;l<sites.size();++l) {
            const Quad addr{sites[i],sites[j],sites[k],sites[l]};
            const U w=support(addr);
            auto [entry,fresh]=holes.try_emplace(w);
            if (fresh) entry->second=classify(w);
            const auto& exceptions=entry->second;
            if (!exceptions.empty()) ++incidences;
            for (Quad cap:exceptions) {
                pending.insert(key(addr,cap));
                ++conditions;
            }
            for (auto& plan:plans) {
                Quad cap;
                for (U r=0;r<4;++r) cap[r]=1+plan.x[owner[addr[r]]];
                U ix=cube38::Table::index(cap[0],cap[1],cap[2]);
                if (std::min(cap[3],8u)>=cube.cap[w/2].need[ix]) continue;
                require(std::find(exceptions.begin(),exceptions.end(),cap)!=exceptions.end(),
                        "witness fails a linear price");
                plan.key=key(addr,cap);
                ++plan.misses;
            }
            ++cases;
        }
        for (const auto& [w,v]:holes) if (!v.empty()) ++midpoint_supports;
        require(cases==19190605 && holes.size()==7841 && midpoint_supports==22 &&
                incidences==96 && conditions==110 && pending.size()==108,"wrong projection count");
        require(plans[0].misses==1 && plans[1].misses==1 && plans[0].key!=plans[1].key,
                "witnesses must isolate two different tests");
        std::cout << cases << " physical quartets, " << holes.size() << " supports, "
                  << conditions << " midpoint incidences, " << pending.size()
                  << " distinct conditions\n";
    }

    // Fix the four excesses. A price may charge one or two new variables
    // with an equal positive coefficient q. Reprice the four real sites,
    // subtract the fixed costs and the free floors, then round up.
    Row projection(const Field<U>& fixed) const {
        Quad addr,p;
        for (U& i:addr) {
            i=variable();
            require(owner[i]==i,"price at nonbinary owner");
        }
        require(std::set<U>(addr.begin(),addr.end()).size()==4,"repeated price address");
        for (U& v:p) v=number(0,4);
        U minimum=256;
        for (U v:cube.front[support(addr)/2]) minimum=std::min(minimum,dot(p,unpack(v)));
        U q=0,base=0;
        Row row{};
        for (U i=0;i<4;++i) {
            U j=addr[i];
            base+=p[i]*(1+fixed[j]);
            if (fixed[j]) continue;
            require(p[i] && (!q || q==p[i]),"unequal free weights");
            q=p[i];
            row.terms.emplace_back(j,1);
        }
        require(q && row.terms.size()<=2 && minimum>base,"invalid projected price");
        row.rhs=(minimum-base+q-1)/q;
        return row;
    }
    void exclude() {
        expect("exclude");
        Key k;
        Field<U> fixed{};
        for (auto& [i,f]:k) {
            i=variable();
            f=number(1,2);
            fixed[i]=f;
        }
        require(pending.erase(k)==1,"foreign or repeated condition");
        U used=number(1,rows),projected=number(0,256);
        // Fewer than 6300 terms, RHS at most 2201, multipliers below
        // 2^31, row entries at most 23 and four fixed excesses <= 2.
        // The two sides below are each < 2^57, even for malformed inputs
        // satisfying the field bounds.
        Field<N> loads{};
        N total=0;
        auto pay=[&](const Row& row) {
            N y=number(1,2147483647);
            total+=y*row.rhs;
            for (auto [i,c]:row.terms) loads[i]+=y*c;
        };
        expect("packing");
        U previous=0;
        for (U i=0;i<used;++i) {
            U j=number(0,rows-1);
            require(!i || j>previous,"repeated row");
            previous=j;
            pay(bank[j]);
        }
        for (U r=0;r<projected;++r) {
            expect("price");
            pay(projection(fixed));
            ++lifts;
        }
        N den=1,charge=0,fixed_load=0;
        for (U i=1;i<copies.size();++i) if (copies[i]) {
            if (fixed[i]) {
                charge+=fixed[i]*copies[i];
                fixed_load+=fixed[i]*loads[i];
            } else {
                den=std::max(den,(loads[i]+copies[i]-1)/copies[i]);
            }
        }
        require(total+den*charge>den*room+fixed_load,"insufficient packing");
    }
    void run() {
        input();
        physical();
        for (U i=0;i<106;++i) exclude();
        expect("end");
        std::string extra;
        require(!(std::cin>>extra) && std::cin.eof(),"trailing data");
        require(pending==std::set<Key>{plans[0].key,plans[1].key},"incomplete coverage");
        std::cout << "106 integer exclusions with " << lifts << " conditional prices\n";
        for (const auto& k:pending) {
            std::cout << "require";
            bool first=true;
            for (auto [site,x]:k) {
                std::cout << (first ? " " : " or ") << "c" << site << ">" << x+1;
                first=false;
            }
            std::cout << '\n';
        }
        std::cout << "Each 628 witness allocation misses only its own quartet\n";
    }
};
}
int main() try {
    Check().run();
    return 0;
} catch (const std::exception& e) {
    std::cerr << "d10 verification failed: " << e.what() << '\n';
    return 1;
}
