// Optional post-selection study. Inserted inside the same centroid chart.
// Screen a final candidate bucket using only a prefix of each profile.
// Every survivor still receives the full metered vector join.
struct Index {
    std::array<std::array<Word,4>,16> masks{};
};
struct Bucket {
    Profile allowed{};
    std::vector<const Cell*> values;
    mutable std::unique_ptr<Index> index;
};
struct Accounting {
    Word rows=0, builds=0, queries=0, columns=0, lookups=0, steps=0, offered=0, excluded=0;
    ~Accounting() {
        std::cerr << "filter " << rows << ' ' << builds << ' ' << queries << ' ' << columns << ' '
                  << lookups << ' ' << steps << ' ' << offered << ' ' << excluded << '\n';
    }
} index_bill;

template<typename F>
void matches(const Bucket &w,const Profile &p,int slack,F visit_one) {
    unsigned n=w.values.size(), k=std::min(16,width*4/5);
    if (n<4 || n>64 || slack<0 || unsigned(slack)>=k) {
        for (auto v:w.values) visit_one(v);
        return;
    }
    if (!w.index) {
        pay(checks,n);
        w.index=std::make_unique<Index>();
        index_bill.rows+=n;
        for (unsigned i=0;i<n;++i) {
            Word mask=w.values[i]->p[0];
            for (unsigned j=0;j<k;++j,mask>>=4) {
                for (unsigned a=mask&15;a;a&=a-1) {
                    ++index_bill.builds;
                    w.index->masks[j][std::countr_zero(a)]|=Word{1}<<i;
                }
            }
        }
    }
    // A row enters live[h] if at most h coordinates were disjoint.
    // Once a row has exceeded the total allowance it cannot return.
    pay(probes);
    ++index_bill.queries;
    index_bill.offered+=n;
    Word live[16],mask=p[0];
    std::fill(live,live+slack+1,~Word{0}>>(64-n));
    for (unsigned j=0;j<k && live[slack];++j,mask>>=4) {
        ++index_bill.columns;
        Word hit=0;
        for (unsigned a=mask&15;a;a&=a-1) {
            ++index_bill.lookups;
            hit|=w.index->masks[j][std::countr_zero(a)];
        }
        for (int h=slack;h>0;--h) live[h]=(live[h]&hit)|live[h-1];
        live[0]&=hit;
        index_bill.steps+=slack+1;
    }
    index_bill.excluded+=n-std::popcount(live[slack]);
    for (Word z=live[slack];z;z&=z-1) visit_one(w.values[std::countr_zero(z)]);
}
