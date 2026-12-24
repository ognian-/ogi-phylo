// Verify physical attainability of the two packing optima in B29.
// This calculation alone makes no radius-three statement.
#define main b29_distance_chain_main
#include "b29_distance_chain.cpp"
#undef main

int main(int argc, char** argv) try {
    check(argc==8, "V COUNT B29 COUNT CURRENT COUNT OUTPUT_DIRECTORY");
    Graph base,full,current;
    base.read(argv[1],N(argv[2]));
    base.reverse();
    full.read(argv[3],N(argv[4]));
    current.read(argv[5],N(argv[6]));
    // First four additional states, three inherited changes, then
    // the two other positive offers at the same 36-tip span.
    Choices c(base,full,{{10240,58990},{10330,59112},{16114,99595},{16115,99596},
                         {1437,4301},{5737,32389},{18444,325771},{10241,58991},{10242,58992}});
    std::cout << "model\tinstalled\ttrees\tself_pairs\tcommon_B29\tcommon_current\n";
    for (U set:{119u,511u}) {
        string label=set==119?"single_state":"all_states";
        string path=string(argv[7])+"/"+label+".tsv";
        N count=c.write(set,0,path);
        Graph panel;
        panel.read(path,count);
        N self=named_intersection(panel,panel), covered=named_intersection(panel,full);
        N shared=named_intersection(panel,current);
        check(self==count && covered==count, "packing is ambiguous or outside B29");
        check(set==119 ? (shared==count && count<current.total)
                       : (shared==current.total && current.total<count), "wrong packing interval");
        std::cout << label << '\t' << set << '\t' << count << '\t' << self << '\t'
                  << covered << '\t' << shared << std::endl;
    }
    check(bool(std::cout.flush()), "write packing receipt");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B30 packing: " << e.what() << '\n';
    return 1;
}
