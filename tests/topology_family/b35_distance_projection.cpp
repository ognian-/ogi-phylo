// Reconstruct the B34 projections with their original donors, then
// independently build the fresh T and U proposals. Temporary current
// grammars stay live only through the pairwise intersection audit.
#include <filesystem>
#define main b32_projection_main
#include "b32_distance_projection.cpp"
#undef main

namespace {
using Menu=std::map<string,vector<Arc>>;
Menu read(const string& path) {
    std::ifstream input(path);
    string line;
    std::getline(input,line);
    Menu panels;
    while (std::getline(input,line)) {
        std::istringstream parser(line);
        string key,part;
        U i,j;
        check(bool(parser>>key>>part>>i>>j),"selection row");
        panels[key].push_back({i,j});
    }
    check(input.eof(),"invalid menu");
    return panels;
}

void previous(const string& dir,const string& source,char** args) {
    Graph v,t,old;
    v.read(args[0],N(args[1])); v.reverse();
    t.read(args[2],N(args[3])); t.reverse();
    old.read(args[4],N(args[5]));
    std::cout << "panel\tstates\timages\tnodes\trules\ttrees\n";
    for (string label:{"V","T"}) {
        const auto& base=label=="V"?v:t;
        NamedProduct p(base,old); p.intersect();
        check(p.matches.back().inside==base.total,"missing historical seed");
        auto panels=read(source+"/"+label+"-selected.tsv");
        for (auto tag:{"pair","small","optimum"}) {
            string key=label+"-"+tag;
            if (label=="V" && key!="V-optimum") continue;
            std::cout<<key<<'\t';
            substitute(base,old,p,panels.at(key),dir+"/prior/"+key+".tsv");
            std::cout<<std::endl;
        }
    }
    check(bool(std::cout.flush()),"previous output");
}
}

int main(int argc,char** argv) try {
    check(argc>=3,"expected output and mode");
    string dir=argv[1],path=dir+"/project.tmp";
    if (string(argv[2])=="legacy") {
        check(argc==10,"OUTPUT legacy SOURCE (V T B33) with counts");
        previous(dir,argv[3],argv+4);
        return 0;
    }
    check(argc==25 && string(argv[2])=="fresh","OUTPUT fresh (T U B33 B34 D E L A G O V) with counts");
    check(!std::filesystem::exists(path),"scratch file exists");
    Graph t,u,old,full,d,e,l,a,g,o,v;
    t.read(argv[3],N(argv[4])); t.reverse();
    u.read(argv[5],N(argv[6])); u.reverse();
    old.read(argv[7],N(argv[8])); full.read(argv[9],N(argv[10]));
    d.read(argv[11],N(argv[12])); e.read(argv[13],N(argv[14])); l.read(argv[15],N(argv[16]));
    a.read(argv[17],N(argv[18])); g.read(argv[19],N(argv[20]));
    o.read(argv[21],N(argv[22])); v.read(argv[23],N(argv[24]));
    std::cout << "panel\tstates\timages\tnodes\trules\ttrees\tcommon_B33\tcommon_D"
              << "\tcommon_E\tcommon_L\tcommon_duo\tcommon_final\tcommon_T34\tcommon_V34\n";
    std::map<string,Graph> graphs;
    for (string label:{"T","U"}) {
        const auto& base=label=="T"?t:u;
        NamedProduct p(base,full); p.intersect();
        check(p.matches.back().inside==base.total,"missing base");
        auto panels=read(dir+"/"+label+"-selected.tsv");
        check(panels.size()==(label=="T"?9:5),"missing simultaneous build");
        for (const auto& [key,selected]:panels) {
            std::cout << key << '\t';
            Graph h=substitute(base,full,p,selected,path);
            check(std::filesystem::remove(path),"scratch cleanup");
            N shared=named_intersection(h,old),prior=named_intersection(h,d);
            N E=named_intersection(h,e),L=named_intersection(h,l);
            N A=named_intersection(h,a),G=named_intersection(h,g);
            check(prior==d.total && E<=A && A<=G && E<=L && L<=shared,"wrong prior restriction");
            if (key=="duo") check(h.total==A && A==a.total && E==shared && E==e.total,"wrong pair");
            if (key=="batch") check(h.total==G && G==g.total && L==shared && L==l.total,"wrong batch");
            if (label=="U") check(G==g.total,"reopened grammar lost starts");
            std::cout << '\t' << shared << '\t' << prior << '\t' << E << '\t' << L << '\t' << A << '\t'
                      << G << '\t' << named_intersection(h,o) << '\t' << named_intersection(h,v) << std::endl;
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
            << y.total-common << '\t' << x.total+y.total-common << std::endl;
    }
    check(out.flush() && std::cout.flush(),"comparison report");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B35 simultaneous builds: " << e.what() << '\n';
    return 1;
}
