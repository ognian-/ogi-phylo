// Point supports on a two-tip-per-bag weak star. A clade prescribes a
// two-part split, a physical daughter rule prescribes three incident parts.
// Prune displayed cherries, keeping the names of the free units in each part.
#pragma once

static Z starSupport(Index const &index,Z const &A,Z const &B) {
    auto const &root=index.bags[0];
    check(A>0 && B>=0 && (A&B)==0 && covers(root.mask,A|B),"invalid query parts");
    for (auto const &v:index.bags)
        check(v.tips[0].size()==1 && v.tips[1].size()==1 &&
              (v.parent<0 || (v.parent==0 && v.copies==1 && v.gate.show && v.gate.hide)),
              "require unrestricted paired star");
    if (B==0 && size(A)==1) return index.total;
    if (size(A)==1 && size(B)==1) {
        for (auto const &v:index.bags) if (v.parent==0 && v.mask==(A|B)) return v.shown;
    }
    int parts=B==0?2:3;
    auto part=[&](Z const &tip) {
        if ((A&tip)!=0) return 0;
        if ((B&tip)!=0) return 1;
        return parts-1;
    };
    using Blocks=std::array<std::array<int,2>,3>;
    Blocks fixed{};
    std::array<int,3> free{};
    ++fixed[parts-1][0]; // UA
    for (auto const &v:index.bags) {
        int a=part(v.tips[0][0]),b=part(v.tips[1][0]);
        if (v.parent>=0 && a==b) ++free[a];
        else { ++fixed[a][0]; ++fixed[b][1]; }
    }
    auto const &D=index.junction.D;
    auto given=[&]() -> Z {
        int mixed=-1,occupied=0,colors=0;
        Z factor=1;
        for (int i=0;i<parts;++i) {
            auto [x,y]=fixed[i];
            int m=x+y;
            if (m==0) {
                check(free[i]>0,"empty free part");
                factor*=D[free[i]];
            } else {
                ++occupied;
                factor*=D[m+free[i]]/D[m];
                if (x && y) {
                    if (mixed>=0) return 0;
                    mixed=i;
                } else {
                    colors|=x?1:2;
                    factor*=D[m];
                }
            }
        }
        if (mixed<0) return factor;
        if (colors==3) return 0;
        auto [x,y]=fixed[mixed];
        factor*=D[x]*D[y];
        if (occupied==1) return factor*(2*(x+y)-3);
        return factor*(2*(colors==1?x:y)-1);
    };
    Z answer=given();
    // Hidden intact pairs create mixed parts, so only one part can contain
    // them. Every crossing pair was forced hidden by the prescribed edge
    // or vertex, except for the singleton and cherry cases handled above.
    for (int i=0;i<parts;++i) {
        int n=free[i];
        Z scale=1;
        for (int h=1;h<=n;++h) {
            --free[i];
            ++fixed[i][0];
            ++fixed[i][1];
            scale=scale*(n-h+1)/h;
            answer+=scale*given();
        }
        fixed[i][0]-=n;
        fixed[i][1]-=n;
        free[i]=n;
    }
    check(answer>=0 && answer<=index.total,"support out of range");
    return answer;
}
