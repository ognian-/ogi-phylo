// One further round. Count its named starts and expose the two
// original gates separately. Do not add these starts to the union.
#define B31_DISTANCE_LIBRARY
#include "b31_distance_chain.cpp"

int main(int argc,char** argv) try {
    check(argc==8,"PRE N B30 N PRICED N DIR");
    Graph k,full,priced;
    k.read(argv[1],N(argv[2]));
    k.reverse();
    full.read(argv[3],N(argv[4]));
    priced.read(argv[5],N(argv[6]));
    string dir=argv[7];
    auto s=grants(k,full,{{18939,62466},{25818,113155},{1530,4301},{7458,32389},{26220,325916}});
    N total=write(s,31,0,dir+"/all.tsv");
    Graph next;
    next.read(dir+"/all.tsv",total);
    check(total>priced.total && named_intersection(priced,next)==priced.total &&
          named_intersection(next,full)==total,"incorrect projected coverage");
    std::cout << "state\timage\ttips\tmask\tactive_old\tactive_new\tfirst\tlast\tdonor_rules"
              << "\tcommon_priced\tcommon_B30\tself_pairs\n";
    for (U j=0;j<2;++j) {
        auto [x,y]=s.cuts[j];
        const auto& span=k.spans[k.nodes[x].span];
        string base=dir+"/"+std::to_string(x);
        U bit=1u<<j;
        N a=write(s,0,bit,base+"-old.tsv"),b=write(s,bit,bit,base+"-new.tsv");
        check(b>a && a*full.nodes[y].inside==b*k.nodes[x].inside,"wrong next offer");
        std::cout << x << '\t' << y << '\t' << bits(span.m) << '\t' << span.label << '\t' << a << '\t'
                  << b << '\t' << s.exterior(0,bit) << '\t' << s.exterior(28,bit) << '\t' << s.rules[bit]
                  << '\t' << priced.total << '\t' << total << '\t' << total << std::endl;
    }
    check(bool(std::cout.flush()),"look-ahead output");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B31 next round: " << e.what() << '\n';
    return 1;
}
