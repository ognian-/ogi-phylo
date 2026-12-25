// Distinguish an authorised placement from one that reaches an accepted root.
// Trim with both messages, match every surviving child pair with the prior chart.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main

int main(int argc,char** argv)try{
    check(argc==6,"OLD COUNT NEW COUNT SCRATCH/");
    Graph old,g;
    old.read(argv[1],N(argv[2]));
    g.read(argv[3],N(argv[4]));
    Pricer p{g,argv[5],{},{none},{},{}};
    p.read();
    Rights free(p.head.size());
    free[0]=1;
    auto q=p.evaluate(free,true);
    check(q.total==old.total,"free count");
    vector<U> image(g.nodes.size(),none);
    vector<bool> seen(old.nodes.size());
    U count=0,total=0,e=0,b=0,t=0;
    std::ofstream extra(string(argv[5])+"unreached.tsv");
    extra<<"slot\tparent\tleft\tright\texterior\tleft_live\tright_live\tmask\ta\tb\n";
    for(U i=0;i<g.nodes.size();++i){
        auto v=g.nodes[i];
        auto& m=g.spans[v.span];
        vector<Arc> pairs;
        for(U j=v.start;j<v.stop;++j)if(!p.tags[j]){
            auto [x,y]=g.arcs[j];
            ++total;
            if(q.out[i]!=0 && q.in[x]!=0 && q.in[y]!=0){
                check(image[x]!=none&&image[y]!=none,"lost child");
                pairs.push_back({image[x],image[y]});
                ++count;
            }else{
                ++e;
                b+=q.in[x]==0||q.in[y]==0;
                t+=q.out[i]==0;
                extra<<j<<'\t'<<i<<'\t'<<x<<'\t'<<y<<'\t'<<(q.out[i]!=0)<<'\t'
                     <<(q.in[x]!=0)<<'\t'<<(q.in[y]!=0)<<'\t'<<m.label<<'\t'
                     <<g.spans[g.nodes[x].span].label<<'\t'<<g.spans[g.nodes[y].span].label<<'\n';
            }
        }
        if(!q.in[i]||!q.out[i])continue;
        auto found=std::lower_bound(old.spans.begin(),old.spans.end(),m.m,
            [](const Span& a,const Mask& b){return a.m<b;});
        check(found!=old.spans.end()&&found->m==m.m,"unknown span");
        std::sort(pairs.begin(),pairs.end());
        for(U s=found->first;s<found->end;++s){
            auto& w=old.nodes[s];
            if(seen[s]||w.stop-w.start!=pairs.size()||w.inside!=q.in[i])continue;
            vector<Arc> sorted(old.arcs.begin()+w.start,old.arcs.begin()+w.stop);
            std::sort(sorted.begin(),sorted.end());
            if(pairs!=sorted)continue;
            check(image[i]==none,"ambiguous matching");
            image[i]=s;
        }
        check(image[i]!=none,"unmatched state");
        seen[image[i]]=true;
    }
    check(extra.flush()&&std::count(seen.begin(),seen.end(),false)==0&&image.back()==old.nodes.size()-1&&
          total+p.places.size()==g.arcs.size()&&count==old.arcs.size()&&count+e==total,"incomplete trim");
    std::cout<<"states\tlive\tplacements\tfree\treached\tdead\tbelow\tabove\told_count\n"
        <<g.nodes.size()<<'\t'<<old.nodes.size()<<'\t'<<p.places.size()<<'\t'<<total<<'\t'
        <<count<<'\t'<<e<<'\t'<<b<<'\t'<<t<<'\t'<<q.total<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
