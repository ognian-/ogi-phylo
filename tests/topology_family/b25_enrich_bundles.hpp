// Exploratory paired test. Cross intact two-split offers across all
// streams. "Undrawn" here means absent from the neutral two-split list.
// The chart still prices each split in all its physical realizations.
void Pricer::bundles(const Rights& owned){
    auto s=evaluate(owned,true);
    using Entry=std::pair<U,Pair>;
    vector<Entry> groups;
    for(auto& packet:packets)if(packet.q.both()&&free(owned,packet.q)){
        auto m=g.nodes[places[head[packet.q.l]].p].span;
        groups.emplace_back(m,packet.q);
    }
    std::sort(groups.begin(),groups.end());
    groups.erase(std::unique(groups.begin(),groups.end()),groups.end());
    struct Best {
        Pair q;
        N value{};
        void add(Pair candidate,const N& price){
            if(q.l==0||price>value||(price==value&&candidate<q)){q=candidate;value=price;}
        }
    };
    struct Block {U m;std::array<Best,4> choices;};
    vector<Block> blocks;
    Wide crossed=0,positive=0,interaction_only=0;
    for(U i=0,end;i<groups.size();i=end){
        end=i+1;
        U middle=groups[i].first;
        while(end<groups.size()&&groups[end].first==middle)++end;
        if(end<=i+1)continue;
        Block block{middle,{}};
        auto& choices=block.choices;
        vector<U> l,u;
        for(U j=i;j<end;++j){
            auto q=groups[j].second;
            l.push_back(q.l);u.push_back(q.u);
            choices[0].add(q,single(s,q.l)+single(s,q.u)+interaction(s,q));
        }
        auto unique=[](vector<U>& v){
            std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());
        };
        unique(l);unique(u);
        for(U a:l)for(U b:u){
            Pair q{a,b};
            if(std::binary_search(groups.begin()+i,groups.begin()+end,Entry{middle,q}))continue;
            ++crossed;
            N plain=single(s,a)+single(s,b),bonus=interaction(s,q);
            positive+=bonus>0;
            interaction_only+=bonus>0&&!plain;
            choices[1].add(q,plain);
            choices[2].add(q,plain+bonus);
            choices[3].add(q,bonus);
        }
        if(choices[3].value>0)blocks.push_back(std::move(block));
    }
    // Clade choice uses the intact control. Require disjoint purchases
    // within each arm simultaneously so all four see exactly the same m.
    std::sort(blocks.begin(),blocks.end(),[](auto& a,auto& b){
        return a.choices[0].value!=b.choices[0].value?
            a.choices[0].value>b.choices[0].value:a.m<b.m;
    });
    std::array<Menu,4> arms;
    for(auto& arm:arms)arm.owned=owned;
    const std::array<string,4> label{"matched-intact","matched-plain","matched-live","matched-bonus"};
    U trials=0,chosen=0,changed=0;
    std::ofstream details(root+"contacts.tsv");
    details<<"middle\tarm\tlower\tupper\tindividual\tinteraction\n";
    for(auto& block:blocks){
        ++trials;
        bool legal=true;
        for(U j=0;j<arms.size();++j)legal&=free(arms[j].owned,block.choices[j].q);
        if(!legal)continue;
        changed+=block.choices[1].q!=block.choices[2].q;
        for(U j=0;j<arms.size();++j){
            auto& arm=arms[j];auto q=block.choices[j].q;
            buy(arm.owned,q);arm.purchases.push_back(q);
            details<<g.spans[block.m].label<<'\t'<<label[j]<<'\t'<<q.l<<'\t'<<q.u
                   <<'\t'<<single(s,q.l)+single(s,q.u)<<'\t'<<interaction(s,q)<<'\n';
        }
        if(++chosen==25000)break;
    }
    std::ofstream out(root+"bundles.tsv");
    out<<"intact\tcrossed\tpositive_interaction\tinteraction_only\teligible_middles"
         "\tvisited_middles\tselected_middles\tpartner_changed\n"
       <<groups.size()<<'\t'<<crossed<<'\t'<<positive<<'\t'<<interaction_only<<'\t'<<blocks.size()
       <<'\t'<<trials<<'\t'<<chosen<<'\t'<<changed<<'\n';
    check(chosen&&details.flush()&&out.flush(),"bundle ledger");
    for(U j=0;j<arms.size();++j){arms[j].visited=trials;report(label[j],s,arms[j]);}
}
