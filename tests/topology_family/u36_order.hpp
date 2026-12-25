// Inside the pinned centroid chart. Only the order changes. Each legal
// unordered incident partition goes to exactly one last arm.
struct OrderWork {
    Word legal{}, reads{}, eligible{}, samples{}, compares{}, changed{}, peak{};
    ~OrderWork() {
        std::cerr << "order " << legal << ' ' << reads << ' ' << eligible << ' '
                  << samples << ' ' << compares << ' ' << changed << ' ' << peak << '\n';
    }
} choice;

Word estimate(Mask a, Mask b, Mask c) {
    auto &left = memo[a].cells;
    auto &right = memo[b].cells;
    Word product = left.size() * right.size();
    Word n = std::min<Word>(4,product);
    std::array<Profile,4> sample{};
    Word distinct = 0;
    for (Word i=0; i<n; ++i) {
        // Four dispersed pairs including the first. The meter charges
        // samples even when they are later repeated in the actual chart.
        Word k = (i*product)/n;
        pay(front);
        ++choice.samples;
        Profile p;
        join(left[k/right.size()].p,right[k%right.size()].p,p);
        bool seen = false;
        for (Word j=0; j<distinct; ++j) {
            ++choice.compares;
            if (sample[j]==p) { seen=true; break; }
        }
        if (!seen) sample[distinct++]=p;
    }
    // A multiple of twelve avoids rounding for sample sizes 1..4.
    return product*(12+(12/n)*distinct*memo[c].cells.size());
}

void reordered() {
    using Pair = std::pair<Mask,Mask>;
    std::vector<std::vector<Pair>> routed(full+1);
    const int n = std::popcount(full);
    for (Mask c=1; c<full; ++c) {
        int k = std::popcount(c);
        if (3*k<n || 2*k>n || (2*k==n && (c&ua))) continue;
        Mask rest = full^c;
        for (Mask a=(rest-1)&rest; a; a=(a-1)&rest) {
            Mask b = rest^a;
            if (a>=b || std::max(std::pair{std::popcount(a),a},std::pair{std::popcount(b),b})
                          >= std::pair{k,c}) continue;
            ++choice.legal;
            Mask last = c;
            const auto x=visit(a,false).size(), y=visit(b,false).size(), z=visit(c,false).size();
            choice.reads+=3;
            if (x && y && z && std::max({x*y,x*z,y*z})>64) {
                ++choice.eligible;
                Word v = estimate(a,b,c);
                Word u = estimate(a,c,b);
                Word t = estimate(b,c,a);
                if (u<v) last=b,v=u;
                if (t<v) last=a;
                if (last!=c) ++choice.changed;
            }
            Mask first = last==a ? b : a;
            Mask second = full^last^first;
            routed[last].emplace_back(std::min(first,second),std::max(first,second));
        }
    }
    choice.peak = routed.capacity()*sizeof(routed[0]);
    for (auto &row:routed) choice.peak += row.capacity()*sizeof(Pair);
    for (Mask c=1; c<full; ++c)
        if (!routed[c].empty()) center(c,routed[c]);
}
