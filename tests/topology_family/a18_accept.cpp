// Exact restricted acquisition balances on one unambiguous acceptance quotient.
// The complete native reprice costs more than any individual policy. Its
// role is an independent oracle for prospective, already frozen rankings.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <numeric>
#include <sstream>

using Menu = vector<unsigned char>;
using Order = vector<U>;

struct Offer {
    U p, m, x, y, z;
    N inside, support, parent;
};
struct Fraction {
    N top, bottom;
    bool operator>(const Fraction& r) const { return top * r.bottom > r.top * bottom; }
    bool equals(const N& n) const { return top == n * bottom; }
};
struct Observation {
    vector<N> in, out;
    vector<N> marginal;
    vector<Fraction> score;
    U one{}, one_exact{}, exact{}, available{};
    const N& total() const { return in.back(); }
};

struct Study {
    Graph g;
    vector<Offer> offers;
    vector<U> gate;
    std::array<Order,5> frozen;
    std::ofstream steps, selections, overlaps, singles;
    Wide inside_passes{}, reverse_passes{}, inside_products{}, outside_products{};
    vector<unsigned char> dynamic;

    U span(const string& label) const {
        Mask m=mask(label);
        auto it=std::lower_bound(g.spans.begin(),g.spans.end(),m,
            [](const Span& s,const Mask& key) {return s.m<key;});
        check(it!=g.spans.end() && it->m==m, "unknown offer boundary");
        return id(it-g.spans.begin());
    }

    Study(const string& prefix,const N& n) {
        g.read(prefix+"-after.q.tsv",n);
        g.reverse();
        gate.assign(g.spans.size(),none);
        std::ifstream f(prefix+".features.tsv");
        string line;
        std::getline(f,line);
        while (std::getline(f,line)) {
            U j,probe,unused;
            string p,m,x,y,z;
            N local,marked,parent;
            std::istringstream input(line);
            input>>j>>probe>>p>>m>>x>>y>>z>>unused>>unused>>unused>>unused>>unused>>local>>marked>>parent;
            check(!input.fail() && j==offers.size(), "malformed blind feature");
            U i=span(m);
            check(gate[i]==none, "repeated gate");
            gate[i]=j;
            offers.push_back({span(p),i,span(x),span(y),span(z),local,marked,parent});
        }
        check(f.eof() && !offers.empty(), "missing nominations");
        for (const auto& opt:offers)
            for (auto k:{opt.p,opt.x,opt.y,opt.z})
                check(gate[k]==none,"new clade as old boundary");
        dynamic.resize(g.nodes.size());
        for (U i=0;i<g.nodes.size();++i) {
            const auto& r=g.nodes[i];
            dynamic[i]=gate[r.span]!=none;
            for (U k=r.start;k<r.stop && !dynamic[i];++k) {
                auto [a,b]=g.arcs[k];
                dynamic[i]=dynamic[a] || dynamic[b];
            }
        }
        std::ifstream rank(prefix+".ranks.tsv");
        std::getline(rank,line);
        check(line=="first\tshuffle\tdirect\tinside\tjoint","unknown controls");
        while (std::getline(rank,line)) {
            std::istringstream input(line);
            for (auto& col:frozen) {
                U item;
                input>>item;
                check(!input.fail() && item<offers.size(),"bad policy address");
                col.push_back(item);
            }
        }
        for (const auto& col:frozen) {
            auto sorted=col;
            std::sort(sorted.begin(),sorted.end());
            check(sorted.size()==offers.size() && std::adjacent_find(sorted.begin(),sorted.end())==sorted.end(),
                  "non-permutation");
        }
        steps.open(prefix+".steps.tsv");
        steps<<"policy\tk\tnamed\tadded\tstep\tstandalone\tbatch_marginal\tbest_marginal\texterior"
             <<"\tlocal\tavailable\texact\tsingle_class\tsingle_exact\tchanged_marginals\n";
        selections.open(prefix+".selected.tsv");
        selections<<"policy\tk\toffer\tmarginal\n";
        overlaps.open(prefix+".overlaps.tsv");
        overlaps<<"policy\tk\tshared_offers\tcommon\tonly_policy\tonly_direct\tliteral\tmixed\trepriced\n";
        singles.open(prefix+".solo.tsv");
        singles<<"offer\tactual\n";
    }

    // Subtree count under the selected menu. An unavailable middle span
    // receives zero. Save its ungated value for the first derivative.
    vector<N> inside(const Menu& bought,vector<N>* potential=nullptr) {
        ++inside_passes;
        vector<N> result(g.nodes.size());
        for (U i=0;i<g.nodes.size();++i) {
            const auto& r=g.nodes[i];
            if (!dynamic[i]) { result[i]=r.inside; continue; }
            U j=gate[r.span];
            inside_products+=r.stop-r.start;
            N& value=result[i];
            for (U k=r.start;k<r.stop;++k) {
                auto [x,y]=g.arcs[k];
                addmul(value,result[x],result[y]);
            }
            if (j!=none && !bought[j]) {
                if (potential) (*potential)[i]=value;
                value=0;
            }
        }
        return result;
    }

    Observation measure(const Menu& bought) {
        Observation now;
        vector<N> potential(g.nodes.size());
        now.in=inside(bought,&potential);
        now.out.resize(g.nodes.size());
        now.out.back()=1;
        now.marginal.resize(offers.size());
        vector<N> local(g.spans.size()), support(g.spans.size());
        vector<U> live(g.spans.size());
        ++reverse_passes;
        for (U i=id(g.nodes.size());i--;) {
            const auto& r=g.nodes[i];
            const auto& exterior=now.out[i];
            if (!exterior) continue;
            U j=gate[r.span];
            if (j!=none && !bought[j]) {
                addmul(now.marginal[j],exterior,potential[i]);
                continue;
            }
            if (now.in[i]) {
                ++live[r.span];
                local[r.span]+=now.in[i];
                addmul(support[r.span],exterior,now.in[i]);
            }
            // Even a zero-valued product can have a nonzero derivative.
            outside_products+=r.stop-r.start;
            for (U k=r.start;k<r.stop;++k) {
                auto [x,y]=g.arcs[k];
                addmul(now.out[x],exterior,now.in[y]);
                addmul(now.out[y],exterior,now.in[x]);
            }
        }
        N marked=0;
        for (const auto& value:support) marked+=value;
        check(marked==593*now.total(),"lost marked mass");
        for (U j=0;j<offers.size();++j) {
            const auto& o=offers[j];
            N product=local[o.x]*local[o.y]*local[o.z];
            check(product>0 && local[o.p]>0 && support[o.p]>0,"lost incumbent boundary");
            now.score.push_back({product*support[o.p],local[o.p]});
            if (!bought[j]) {
                ++now.available;
                bool one=live[o.p]==1 && live[o.x]==1 && live[o.y]==1 && live[o.z]==1;
                bool exact=now.score.back().equals(now.marginal[j]);
                now.one+=one;
                now.one_exact+=one&&exact;
                now.exact+=exact;
                check(now.marginal[j]>0,"neutral witness missing");
            }
        }
        return now;
    }

    // Count marked occurrences of surviving subtrees with new exteriors.
    // The full automaton refines all restrictions since each gate is
    // attached only to a named span. A live old class remains live.
    N exterior_gain(const Observation& old,const Observation& next) const {
        N gain=0;
        for (U i=0;i+1<g.nodes.size();++i) {
            auto& r=g.nodes[i];
            if (r.start==r.stop || !old.in[i] || !old.out[i]) continue;
            check(next.in[i]>=old.in[i] && next.out[i]>=old.out[i],"non-monotone restricted count");
            addmul(gain,old.in[i],next.out[i]-old.out[i]);
        }
        return gain;
    }

    template<class Vector>
    Order rank(const Menu& purchased,const Vector& values) const {
        Order order;
        for (U j=0;j<offers.size();++j) if (!purchased[j]) order.push_back(j);
        std::stable_sort(order.begin(),order.end(),[&](U i,U j){ return values[i]>values[j]; });
        return order;
    }

    void run(const N& incumbent) {
        struct Baseline { Menu selected; N total; };
        std::map<U,Baseline> direct;
        const Menu empty(offers.size());
        const auto initial=measure(empty);
        check(initial.total()==incumbent,"failed incumbent projection");
        check(frozen[4]==rank(empty,initial.score),"static decision leak");
        for (U i=0;i<offers.size();++i) {
            auto& o=offers[i];
            check(initial.score[i].top==o.inside*o.support && initial.score[i].bottom==o.parent,
                  "old ranking cannot be reconstructed");
            singles<<i<<'\t'<<initial.marginal[i]<<'\n';
        }
        std::array<string,7> names={"first","shuffle","direct","inside","joint","updated","oracle"};
        for (U arm: {2u,0u,1u,3u,4u,5u,6u}) {
            const string& name=names[arm];
            Menu bought=empty;
            Observation previous;
            U begin=0;
            N total_solo=0;
            for (U goal:{16u,64u,256u,1024u}) {
                U k=std::min(goal,id(offers.size()));
                if (k==begin) break;
                const auto& old=begin ? previous : initial;
                auto ideal=rank(bought,old.marginal);
                auto adaptive=rank(bought,old.score);
                U changed=0;
                for (U j:ideal) changed+=old.marginal[j]!=initial.marginal[j];
                N batch=0,best=0;
                for (U offset=0;offset<k-begin;++offset) {
                    U j=arm<5 ? frozen[arm][begin+offset] : arm==5 ? adaptive[offset] : ideal[offset];
                    check(!bought[j],"second purchase");
                    bought[j]=1;
                    total_solo+=initial.marginal[j];
                    batch+=old.marginal[j];
                    best+=old.marginal[ideal[offset]];
                    selections<<name<<'\t'<<k<<'\t'<<j<<'\t'<<old.marginal[j]<<'\n';
                }
                auto now=measure(bought);
                const N& n=now.total();
                N added=n-incumbent, step=n-old.total();
                N gain=exterior_gain(old,now);
                check(added>=total_solo && step>=batch && best>=batch && gain<=295*step,"gain decomposition");
                steps<<name<<'\t'<<k<<'\t'<<n<<'\t'<<added<<'\t'<<step<<'\t'<<total_solo<<'\t'
                     <<batch<<'\t'<<best<<'\t'<<gain<<'\t'<<295*step-gain<<'\t'<<old.available<<'\t'
                     <<old.exact<<'\t'<<old.one<<'\t'<<old.one_exact<<'\t'<<changed<<'\n';
                if (arm==2) direct[k]={bought,n};
                const auto& control=direct.at(k);
                Menu both=empty,either=empty;
                U shared=0;
                for (U j=0;j<offers.size();++j) {
                    shared+=both[j]=bought[j] && control.selected[j];
                    either[j]=bought[j] || control.selected[j];
                }
                N common=inside(both).back(), mixed=inside(either).back();
                N literal=n+control.total-common;
                check(common>=incumbent && common<=n && common<=control.total && mixed>=literal && mixed<=g.total,
                      "invalid literal overlap");
                overlaps<<name<<'\t'<<k<<'\t'<<shared<<'\t'<<common<<'\t'<<n-common<<'\t'<<control.total-common
                        <<'\t'<<literal<<'\t'<<mixed-literal<<'\t'<<mixed<<'\n';
                previous=std::move(now);
                begin=k;
            }
            std::cerr<<name<<" complete\n";
        }
        for (auto* f:{&steps,&selections,&overlaps,&singles}) {
            f->close();
            check(!f->fail(),"write failure");
        }
        std::cout<<inside_passes<<'\t'<<reverse_passes<<'\t'<<inside_products<<'\t'<<outside_products<<'\n';
    }
};

int main(int argc,char** argv) try {
    check(argc==4,"expected PREFIX INCUMBENT FULL");
    Study test(argv[1],N{argv[3]});
    test.run(N{argv[2]});
    return 0;
} catch (const std::exception& e) {
    std::cerr<<"A18 acquisition audit: "<<e.what()<<'\n';
    return 1;
}
