// Prepend the B35 physical grammar product routines.
int main(int argc,char** argv) try {
    string dir=argv[1];
    auto selected=mask(argv[2]);
    int i=3;
    auto read=[&](Graph& g){
        check(i+1<argc,"incomplete graph");
        load(g,argv[i],argv[i+1]);
        i+=2;
    };
    Graph full,control,common,major,both,left,right,base;
    read(full);read(control);read(common);read(major);read(both);read(left);read(right);read(base);
    unique(control);unique(common);unique(major);unique(both);unique(left);unique(right);unique(base);
    subset(control,both);subset(major,both);subset(both,full);subset(common,control);subset(common,major);
    subset(left,control);subset(right,both);subset(base,both);
    std::ofstream parents(dir+"/parents.tsv"),history(dir+"/history.tsv");
    parents<<"step\trelation\tmode\ttips\tparent_spans\tparent_states\told_products\tnew_products\tmatched_products"
             "\texteriors\tupdated\tinside\tfull\tbefore\tafter\n";
    compare(left,right,selected,0,0,"installed",parents);
    check(named_intersection(control,right)==left.total &&
          both.total-control.total==right.total-left.total,"uncovered increment");
    check(named_intersection(control,major)==common.total,"unexpected intersection");
    history<<"panel\ttrees\tshared_control\tshared_both\n";
    while(i<argc){
        string label=argv[i++];
        Graph g;
        read(g);
        auto u=named_intersection(g,control), v=named_intersection(g,both);
        // The two large B34 projections were measured but never priced.
        // Every *priced* historical intersection must remain unchanged.
        check(u<=v && v<=g.total,"invalid historical intersection");
        if(label!="opt34" && label!="V34")check(u==v,"growth intersects priced panel");
        history<<label<<'\t'<<g.total<<'\t'<<u<<'\t'<<v<<'\n';
    }
    check(parents.flush()&&history.flush(),"bad audit");
    std::cout<<"before\tcommon\tmajor\tafter\tactive_old\tactive_new\tprefix\tfull\n"
             <<control.total<<'\t'<<common.total<<'\t'<<major.total<<'\t'<<both.total<<'\t'
             <<left.total<<'\t'<<right.total<<'\t'<<base.total<<'\t'<<full.total<<'\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"B38 union "<<e.what()<<'\n';
    return 1;
}
