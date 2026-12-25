// Prepend B35's named-product and marked-parent helpers.
int main(int argc,char** argv) try {
    check(argc>3,"usage OUTPUT FILE COUNT ...");
    string dir=argv[1];
    int i=2;
    auto read=[&](Graph& g){
        check(i+1<argc,"incomplete graph");
        load(g,argv[i],argv[i+1]);
        i+=2;
    };
    Graph full,base,prior,pair,final;
    read(full);read(base);read(prior);read(pair);read(final);
    std::ofstream mark(dir+"/marked.tsv");
    mark<<"panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"all",mark);
    check(bool(mark.flush()),"coverage");
    unique(base);unique(prior);unique(pair);unique(final);
    subset(base,prior);subset(prior,pair);subset(pair,final);subset(final,full);
    std::ofstream parents(dir+"/parents.tsv"),steps(dir+"/overlap.tsv"),out(dir+"/history.tsv");
    parents<<"step\trelation\tmode\ttips\tparent_spans\tparent_states\told_products\tnew_products\tmatched_products"
             "\texteriors\tupdated\tinside\tfull\tbefore\tafter\n";
    steps<<"step\tstage\tbefore\tactive_old\tactive_new\tafter\tadded\texterior_growth"
            "\tcommon_prior\tcommon_duo\tnew_above_prior\n";
    Graph current;
    U k=0;
    for(U branch=0;branch<2;++branch){
        current=Graph{};
        read(current);
        check(current.total==base.total,"wrong prefix");
        subset(current,base);
        N covered=current.total;
        U length=std::stoul(argv[i++]);
        for(U j=0;j<length;++j){
            std::string name=argv[i++];
            auto m=mask(argv[i++]);
            Graph a,b,next;
            read(a);read(b);read(next);
            unique(a); unique(b); unique(next);
            subset(a,current);
            compare(a,b,m,k,0,"installed",parents);
            check(named_intersection(current,b)==a.total,"incorrect active intersection");
            subset(current,next);subset(b,next);subset(next,final);
            N added=b.total-a.total;
            check(added>0 && next.total==current.total+added,"wrong union");
            N common=named_intersection(prior,next),duo=named_intersection(pair,next);
            check(covered<=common && common-covered<=added && common<=duo,"incorrect coverage");
            check(named_intersection(prior,b)-named_intersection(prior,a)==common-covered,
                  "overlap not additive");
            N extra=0;
            if(std::stoi(argv[i++])){
                Graph x,y;
                read(x);read(y);
                unique(x);unique(y);
                compare(x,a,m,k,1,"probe_old",parents);
                compare(y,b,m,k,1,"probe_new",parents);
                subset(x,y);
                check(named_intersection(current,y)==x.total,"changed isolated conditional support");
                extra=added-y.total+x.total;
                check(extra>=0,"wrong interaction");
            }
            steps<<k<<'\t'<<name<<'\t'<<current.total<<'\t'<<a.total<<'\t'<<b.total<<'\t'
                 <<next.total<<'\t'<<added<<'\t'<<extra<<'\t'<<common<<'\t'<<duo<<'\t'
                 <<added+covered-common<<std::endl;
            covered=common;
            current=std::move(next);++k;
        }
        check(covered==prior.total && current.total==(branch?final.total:pair.total),"wrong end");
    }
    out<<"panel\ttrees\tcommon_prior\tcommon_duo\tcommon_final\tgrowth\n";
    while(i<argc){
        string name=argv[i++];
        Graph a;
        read(a);
        auto x=named_intersection(a,prior),y=named_intersection(a,pair),z=named_intersection(a,final);
        check(x<=y && y<=z,"history");
        out<<name<<'\t'<<a.total<<'\t'<<x<<'\t'<<y<<'\t'<<z<<'\t'<<z-x<<std::endl;
    }
    check(steps.flush() && out.flush() && parents.flush(),"bad receipt");
    return 0;
} catch(const std::exception& e){
    std::cerr<<"overlap: "<<e.what()<<'\n';
    return 1;
}
