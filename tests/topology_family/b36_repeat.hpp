// Compare every ordered first pair with a different rule on the
// identical panel(s) and a fresh repeat of that rule on other panels.
// Evaluate a meet and a union only once for their two orientations.
{
    std::ofstream repeated(p.root+"repeat.tsv");
    repeated<<"mask\tbonus\tother_mask\tother_bonus\twork_each\tcommon_rights\tleft_rights\tright_rights"
              "\tcommon_gain\tleft_only\tright_only\tmixed\tmarginal\tunion\n";
    for (U width : {1u,2u}) {
        vector<U> panels=width==1 ? vector<U>{1,2,4,8} : vector<U>{3,12};
        vector<Menu> values;
        for (auto mask:panels) for (U j=0;j<4;++j) {
            Rights a=empty;
            for (U i=0;i<groups;++i) if ((1u<<i)&mask) for (U draw:{0u,16u})
                a=join_rights(a,grants[draw+4*i+j],false);
            N value=count(a);
            values.push_back({std::move(a),value});
        }
        for (U i=0;i<values.size();++i) for (U j=0;j<i;++j) {
            if (i/4!=j/4 && i%4!=j%4) continue;
            const auto& a=values[i];
            const auto& b=values[j];
            auto meet=join_rights(a.rights,b.rights,true);
            auto pool=join_rights(a.rights,b.rights,false);
            N same=count(meet),all=count(pool);
            N extra=all+same-a.count-b.count;
            check(old<=same && same<=std::min(a.count,b.count) && extra>=0 && all<=p.g.total,"fresh repeat");
            auto emit=[&](U x,U y){
                repeated<<panels[x/4]<<'\t'<<bonus[x%4]<<'\t'<<panels[y/4]<<'\t'<<bonus[y%4]
                    <<'\t'<<44000000*width<<'\t'<<size_of(meet)<<'\t'<<size_of(values[x].rights)
                    <<'\t'<<size_of(values[y].rights)<<'\t'<<same-old<<'\t'<<values[x].count-same
                    <<'\t'<<values[y].count-same<<'\t'<<extra<<'\t'<<all-values[x].count<<'\t'<<all<<'\n';
            };
            emit(i,j);
            emit(j,i);
        }
    }
    check(bool(repeated.flush()),"repeat receipt");
}
