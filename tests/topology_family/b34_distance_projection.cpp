// An independent simultaneous substitution verifies every proposed
// family. Only the counts are permanent. Rebuild the grammar to repeat
// any named intersection rather than retaining fourteen large copies.
#include <filesystem>
#define main b32_projection_main
#include "b32_distance_projection.cpp"
#undef main

int main(int argc,char** argv) try {
    check(argc==24,"OUTPUT (V T B32 B33 D E L A G M C) with counts");
    string dir=argv[1],path=dir+"/project.tmp";
    check(!std::filesystem::exists(path),"scratch file exists");
    Graph v,t,old,full,d,e,l,a,g,m,c;
    v.read(argv[2],N(argv[3])); v.reverse();
    t.read(argv[4],N(argv[5])); t.reverse();
    old.read(argv[6],N(argv[7])); full.read(argv[8],N(argv[9]));
    d.read(argv[10],N(argv[11])); e.read(argv[12],N(argv[13])); l.read(argv[14],N(argv[15]));
    a.read(argv[16],N(argv[17])); g.read(argv[18],N(argv[19]));
    m.read(argv[20],N(argv[21])); c.read(argv[22],N(argv[23]));
    std::cout << "panel\tstates\timages\tnodes\trules\ttrees\tcommon_B32\tcommon_D"
              << "\tcommon_E\tcommon_L\tcommon_pair\tcommon_final\tcommon_mapped\tcommon_optimum\n";
    std::map<string,Graph> graphs;
    for (string label:{"V","T"}) {
        const auto& base=label=="V"?v:t;
        NamedProduct p(base,full); p.intersect();
        check(p.matches.back().inside==base.total,"missing base");
        std::ifstream input(dir+"/"+label+"-selected.tsv");
        string line;
        std::getline(input,line);
        std::map<string,vector<Arc>> panels;
        while (std::getline(input,line)) {
            std::istringstream parser(line);
            string key,part;
            U i,j;
            check(bool(parser>>key>>part>>i>>j),"selection row");
            panels[key].push_back({i,j});
        }
        check(input.eof() && panels.size()==(label=="V"?9:5),"missing simultaneous build");
        for (const auto& [key,selected]:panels) {
            std::cout << key << '\t';
            Graph h=substitute(base,full,p,selected,path);
            check(std::filesystem::remove(path),"scratch cleanup");
            N shared=named_intersection(h,old),prior=named_intersection(h,d);
            N E=named_intersection(h,e),L=named_intersection(h,l);
            N A=named_intersection(h,a),G=named_intersection(h,g);
            check(prior==d.total && E<=A && A<=G && E<=L && L<=shared,"wrong prior restriction");
            if (key=="pair") check(h.total==A && A==a.total && E==shared && E==e.total,"wrong pair");
            if (key=="batch") check(h.total==G && G==g.total && L==shared && L==l.total,"wrong batch");
            if (label=="T") check(G==g.total,"reopened grammar lost starts");
            std::cout << '\t' << shared << '\t' << prior << '\t' << E << '\t' << L << '\t' << A << '\t'
                      << G << '\t' << named_intersection(h,m) << '\t' << named_intersection(h,c) << std::endl;
            if (key.starts_with(label+"-")) graphs.emplace(key,std::move(h));
        }
    }
    std::ofstream out(dir+"/comparison.tsv");
    out<<"first\tsecond\tcommon\tfirst_only\tsecond_only\tcombined\n";
    for (auto i=graphs.begin();i!=graphs.end();++i) for (auto j=std::next(i);j!=graphs.end();++j) {
        const auto &x=i->second,&y=j->second;
        N common=named_intersection(x,y);
        check(common>=d.total && common<=x.total && common<=y.total,"inconsistent projected intersection");
        out << i->first << '\t' << j->first << '\t' << common << '\t' << x.total-common << '\t'
            << y.total-common << '\t' << x.total+y.total-common << '\n';
    }
    check(out.flush() && std::cout.flush(),"comparison report");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B34 simultaneous builds: " << e.what() << '\n';
    return 1;
}
