// SOURCE-BLIND Original: public SDK and independently authored trees only.
#include <ogi_phylo/rs_local_construction.hpp>
#include <ogi_phylo/fasta_newick.hpp>
#include "original_tree_oracle.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace ogi_phylo;
using namespace original;
namespace {
constexpr uint64_t absent=UINT64_MAX,roomy=uint64_t{64}<<20;
uint64_t checks{},constructions{},state_assignments{};
[[noreturn]] void die(const char* expression,int line,const error* err=nullptr){
  std::fprintf(stderr,"Original construction failed at line %d: %s",line,expression);
  if(err)std::fprintf(stderr," (error %d: %s)",int(err->code),err->message);
  std::fputc('\n',stderr);std::exit(1);
}
#define REQUIRE(x) do{++checks;if(!(x))die(#x,__LINE__);}while(false)
#define API(x) do{++checks;if(!(x))die(#x,__LINE__,&err);}while(false)
byte_view view(const std::string& s){return{reinterpret_cast<const uint8_t*>(s.data()),s.size(),0};}
std::string text(byte_view s){return std::string(reinterpret_cast<const char*>(s.data),s.size);}
unsigned count(uint64_t x){unsigned n{};for(;x;x&=x-1)++n;return n;}
uint8_t base(char c){if(c=='A'||c=='a')return 0;if(c=='C'||c=='c')return 1;if(c=='G'||c=='g')return 2;REQUIRE(c=='T'||c=='t');return 3;}

// Build raw observations through public graph tables. Complete sample lists
// deliberately disagree with compatibility views, which must add no terminal.
void load_graph(const Tree& t,memory_budget& provider,graph& g){
  graph_plan p{};p.nodes=t.nodes.size();p.strings=t.reference.size()+t.reference_id.size();
  for(const auto& n:t.nodes){p.edges+=n.children.size();p.strings+=4;if(n.kind!=node_kind::leaf)continue;
    if(!n.fallback){p.samples+=n.names.size();p.strings+=11;}for(const auto& name:n.names)p.strings+=name.size();
    for(size_t site=0;site<t.reference.size();++site)if(n.masks[site]!=(uint8_t{1}<<base(t.reference[site]))){++p.mutations;p.alleles+=count(n.masks[site]);}}
  error err{};load_options options{};options.memory=&provider;API(g.initialize(p,options,err));
  uint64_t strings{},samples{},edges{},mutations{},alleles{};
  auto store=[&](const std::string& s){text_ref r{strings,s.size()};for(unsigned char c:s)g.strings[strings++]=c;return r;};
  g.reference_sequence=store(t.reference);g.reference_id=store(t.reference_id);g.root=t.ua;
  for(size_t i=0;i<t.nodes.size();++i){const auto& authored=t.nodes[i];node n{};n.source_id=authored.id;n.kind=authored.kind;n.label=store("node");
    if(n.kind==node_kind::leaf){n.compat_sample_present=true;if(authored.fallback){REQUIRE(authored.names.size()==1);n.compat_sample=store(authored.names[0]);}
      else{n.compat_sample=store("compat-only");n.samples_begin=samples;n.sample_count=authored.names.size();for(const auto& name:authored.names)g.samples[samples++]=store(name);}}
    g.nodes[i]=n;
    for(size_t slot=0;slot<authored.children.size();++slot){auto child=authored.children[slot];edge e{};e.source_id=int64_t(1300+edges*17);e.parent=i;e.child=child;e.clade=slot;e.mutation_begin=mutations;
      if(t.nodes[child].kind==node_kind::leaf)for(size_t site=0;site<t.reference.size();++site){auto mask=t.nodes[child].masks[site];REQUIRE(mask&&!(mask&0xf0));auto ref=base(t.reference[site]);if(mask==(uint8_t{1}<<ref))continue;
        mutation m{};m.position=int32_t(site+1);m.parent=ref;m.reference=ref;m.has_reference=true;m.alleles_begin=alleles;
        for(int32_t a=0;a!=4;++a)if(mask&(1u<<a)){g.alleles[alleles++]=a;++m.allele_count;}g.mutations[mutations++]=m;++e.mutation_count;}
      g.edges[edges++]=e;}}
  REQUIRE(strings==p.strings&&samples==p.samples&&edges==p.edges&&mutations==p.mutations&&alleles==p.alleles);
  API(finalize_graph(g,options,err));API(validate_semantics(g,options,err));
}

uint64_t clade(const rs_fold& f,uint64_t form){REQUIRE(f.node(form));uint64_t set{},rank{};auto cursor=f.begin_clade(form);
  while(f.next_clade(cursor,rank)){REQUIRE(rank<63&&!(set&(uint64_t{1}<<rank)));set|=uint64_t{1}<<rank;}return set;}
std::vector<bool> live_forms(const rs_fold& f){
  std::vector<bool> live(size_t(f.node_count()));
  auto visit=[&](auto&& self,uint64_t id)->void{REQUIRE(id<f.node_count()&&!live[id]);live[id]=true;const auto* n=f.node(id);REQUIRE(n);
    for(uint64_t k=0;k<n->partition_count;++k){const auto* p=f.partition(n->partitions_begin+k);REQUIRE(p);
      for(uint64_t s=0;s<p->slot_count;++s){const auto* slot=f.slot(p->slots_begin+s);REQUIRE(slot);
        for(uint64_t a=0;a<slot->alternative_count;++a)self(self,f.alternative(slot->alternatives_begin+a));}}};
  visit(visit,f.root());return live;
}

void observations(const rs_fold& f,const Tree& t,const Facts& facts){
  error err{};const auto& o=f.observations();
  REQUIRE(text(o.reference_identity())==t.reference_id&&o.site_count()==t.reference.size()&&o.leaf_count()==facts.names.size());
  uint64_t physical{};for(const auto& n:t.nodes)physical+=n.kind==node_kind::leaf;REQUIRE(o.physical_leaf_count()==physical);
  for(size_t rank=0;rank<facts.names.size();++rank){REQUIRE(text(f.name(rank))==facts.names[rank]);
    for(size_t site=0;site<t.reference.size();++site){uint8_t mask{};API(f.mask(rank,site+1,mask,err));REQUIRE(mask==facts.masks[rank][site]);}}
  // Exact independent per-site reference/mask grouping. Class IDs are opaque.
  std::vector<std::string> keys;
  for(size_t site=0;site<t.reference.size();++site){std::string key(1,char(base(t.reference[site])));for(const auto& row:facts.masks)key.push_back(char(row[site]));keys.push_back(key);}
  auto unique=keys;std::sort(unique.begin(),unique.end());unique.erase(std::unique(unique.begin(),unique.end()),unique.end());REQUIRE(o.class_count()==unique.size());
  for(size_t site=0;site<keys.size();++site){auto id=o.site_class(site+1);const auto* c=o.class_info(id);
    REQUIRE(c&&c->representative_site>=1&&c->representative_site<=t.reference.size());
    REQUIRE(keys[c->representative_site-1]==keys[site]&&c->reference==base(t.reference[site]));
    REQUIRE(c->weight==uint64_t(std::count(keys.begin(),keys.end(),keys[site])));
    for(size_t other=0;other<keys.size();++other)REQUIRE((id==o.site_class(other+1))==(keys[site]==keys[other]));}
}
void carrier(const rs_fold& f,const Tree& t,const Facts& facts,const Binary& binary,Score score){
  error err{};REQUIRE(f.usable());observations(f,t,facts);
  std::vector<uint64_t> actual,expected;std::vector<bool> visited(size_t(f.node_count()));
  auto visit=[&](auto&& self,uint64_t id)->void{REQUIRE(id<f.node_count()&&!visited[id]);visited[id]=true;const auto* n=f.node(id);REQUIRE(n);actual.push_back(clade(f,id));
    if(n->logical_leaf!=absent){REQUIRE(n->logical_leaf<facts.names.size()&&n->logical_leaf<64);REQUIRE(n->partition_count==0&&clade(f,id)==(uint64_t{1}<<n->logical_leaf));return;}
    REQUIRE(n->partition_count==1);const auto* p=f.partition(n->partitions_begin);REQUIRE(p&&p->slot_count==2);
    for(uint64_t side=0;side!=2;++side){const auto* s=f.slot(p->slots_begin+side);REQUIRE(s&&s->alternative_count==1);self(self,f.alternative(s->alternatives_begin));}};
  visit(visit,f.root());for(const auto& n:binary.nodes)expected.push_back(n.members);
  std::sort(actual.begin(),actual.end());std::sort(expected.begin(),expected.end());REQUIRE(actual==expected);
  rs_score_metrics s{};API(f.score(rs_limits{100000000},s,err));REQUIRE(s.completed&&s.score==score.total&&s.ua_score==score.ua);
}
rs_local_construction_metrics construct(const graph& source,rs_local_construction& c,memory_budget& budget,
  rs_normalization policy,rs_chart_band band,rs_context_limits limits={}){
  error err{};load_options options{};options.memory=&budget;rs_local_construction_metrics m{};++constructions;
  API(c.initialize(source,options,policy,band,limits,m,err));
  REQUIRE(m.normalization.normalization==policy&&m.band.min_leaves==band.min_leaves&&m.band.max_leaves==band.max_leaves);return m;
}
void no_views(const rs_local_construction& c){
  REQUIRE(!c.usable()&&c.carrier_view()==nullptr&&c.plan()==nullptr&&c.plan_count()==0&&c.primary_cut()==absent);
  REQUIRE(c.original_ua()==absent&&c.original_root()==absent&&c.original_node(0)==nullptr);
  REQUIRE(c.original_children()==nullptr&&c.original_members()==nullptr&&c.selected_original_node(0)==absent);
  REQUIRE(c.frozen_members()==nullptr&&c.frozen_count()==0);
}
void plan(const rs_local_construction& c,const Tree& t,const Facts& facts,rs_chart_band band,const rs_local_construction_metrics& m){
  const auto selected=expected_parts(t,facts,band);const auto* f=c.carrier_view();REQUIRE(f&&c.original_ua()==t.ua&&c.original_root()==t.root);
  const auto live=live_forms(*f);
  REQUIRE(m.original_nodes==t.nodes.size()&&m.original_edges+1==t.nodes.size()&&m.logical_leaves==facts.names.size());
  REQUIRE(m.parts==selected.size()&&m.attempted&&m.completed&&m.original_unresolved&&m.identity_verified);
  REQUIRE(c.band().min_leaves==band.min_leaves&&c.band().max_leaves==band.max_leaves);
  for(size_t i=0;i<t.nodes.size();++i){const auto* n=c.original_node(i);REQUIRE(n&&n->source_id==t.nodes[i].id&&n->kind==t.nodes[i].kind);
    REQUIRE(n->parent==facts.parent[i]&&n->children_count==t.nodes[i].children.size()&&n->logical_count==facts.members[i].size());
    for(size_t k=0;k<t.nodes[i].children.size();++k)REQUIRE(c.original_children()[n->children_begin+k]==t.nodes[i].children[k]);
    for(size_t k=0;k<facts.members[i].size();++k)REQUIRE(c.original_members()[n->logical_begin+k]==facts.members[i][k]);
    if(i==t.ua)REQUIRE(n->normalized_form==absent);else{REQUIRE(n->normalized_form<live.size()&&live[n->normalized_form]);REQUIRE(clade(*f,n->normalized_form)==facts.sets[i]);}}
  REQUIRE(c.original_node(t.nodes.size())==nullptr&&c.original_node(t.root)->normalized_form==f->root());
  REQUIRE(c.plan_count()==selected.size()&&m.no_ports==selected.empty());uint64_t covered{};
  for(size_t i=0;i<selected.size();++i){auto n=selected[i];REQUIRE(c.selected_original_node(i)==n);
    REQUIRE(c.plan()[i].role==rs_conditional_port_role::mandatory&&c.plan()[i].carrier_cut==c.original_node(n)->normalized_form);
    REQUIRE(clade(*f,c.plan()[i].carrier_cut)==facts.sets[n]&&!(covered&facts.sets[n]));covered|=facts.sets[n];}
  REQUIRE(c.selected_original_node(selected.size())==absent&&c.primary_cut()==(selected.empty()?absent:c.plan()[0].carrier_cut));
  uint64_t frozen{};for(size_t i=0;i<c.frozen_count();++i){auto rank=c.frozen_members()[i];REQUIRE(rank<facts.names.size()&&!(frozen&(uint64_t{1}<<rank)));frozen|=uint64_t{1}<<rank;}
  REQUIRE(!(covered&frozen)&&(covered|frozen)==facts.sets[t.root]);
  REQUIRE(m.covered_leaves==count(covered)&&m.frozen_leaves==count(frozen)&&c.frozen_count()==count(frozen));
  error err{};rs_local_construction_metrics inspected{};API(c.inspect(inspected,err));REQUIRE(inspected.completed&&inspected.parts==m.parts&&inspected.work==m.work);
}

// Exact membership retrieval and all-port unchanged substitution establish
// liveness. Complete rooted topology is checked as well as whole-tree score.
void identity_graft(const rs_local_construction& c,const Tree& t,const Facts& facts,const Binary& binary,Score score){
  error err{};memory_budget domain{roomy},query{roomy},output{roomy};rs_conditional_chart_builder builder;
  rs_conditional_chart_update_metrics built{};
  API(builder.initialize(*c.carrier_view(),nullptr,0,c.plan(),c.plan_count(),c.band(),domain,query,{},built,err));
  std::vector<rs_conditional_chart_choice> choices;std::vector<bool> matched(c.plan_count());
  for(size_t i=0;i<c.plan_count();++i){rs_conditional_port_metrics p{};API(builder.inspect_port(i,p,err));
    std::vector<uint64_t> actual;
    for(uint64_t k=0;k<p.leaves;++k){uint64_t rank{};API(builder.inspect_member(i,k,rank,err));actual.push_back(rank);}
    std::sort(actual.begin(),actual.end());size_t selected=c.plan_count();
    for(size_t part=0;part<c.plan_count();++part){auto expected=facts.members[size_t(c.selected_original_node(part))];std::sort(expected.begin(),expected.end());
      if(actual==expected){REQUIRE(selected==c.plan_count());selected=part;}}
    REQUIRE(selected<c.plan_count()&&!matched[selected]);matched[selected]=true;
    REQUIRE(p.carrier_cut==c.plan()[selected].carrier_cut&&p.role==rs_conditional_port_role::mandatory);
    choices.push_back({i,0,0,0});}
  REQUIRE(std::count(matched.begin(),matched.end(),true)==int(c.plan_count()));
  rs_conditional_chart_query_metrics bound{};
  API(builder.bound_prefix(choices.data(),choices.size(),query,{},bound,err));
  REQUIRE(bound.completed&&bound.prefix.present&&bound.prefix.lower_bound==score.total);
  rs_fold joined;load_options options{};options.memory=&output;rs_conditional_chart_query_metrics shown{};
  API(builder.display(choices.data(),choices.size(),joined,options,query,{},shown,err));
  REQUIRE(shown.completed&&shown.verified&&shown.total==score.total&&shown.ua==score.ua);carrier(joined,t,facts,binary,score);
}
void enumerate_bands(const Tree& t,rs_normalization policy,uint64_t literal_total,uint64_t literal_ua){
  const Facts facts(t);const auto binary=expected_binary(t,facts,policy);const auto score=exhaustive_score(binary,t,facts);state_assignments+=score.assignments;
  REQUIRE(score.total==literal_total&&score.ua==literal_ua);
  memory_budget source_budget{roomy};{
    graph source;load_graph(t,source_budget,source);
    for(uint64_t low=2;low<=facts.names.size()+1;++low)for(uint64_t high=low;high<=facts.names.size()+1;++high){
      memory_budget output_budget{roomy};{
        rs_local_construction c;auto m=construct(source,c,output_budget,policy,{low,high});plan(c,t,facts,{low,high},m);
        REQUIRE(m.identity.completed&&m.identity.score==score.total&&m.identity.ua_score==score.ua);carrier(*c.carrier_view(),t,facts,binary,score);
        // This band must retrieve the highest unary original and, in the
        // alias fixture, the three-name ORIGINAL physical leaf's full clade.
        if(low==3&&high==3&&c.plan_count())identity_graft(c,t,facts,binary,score);
      }REQUIRE(output_budget.current()==0);
    }
  }REQUIRE(source_budget.current()==0);
}

void failure_caps(){
  const auto t=alias_tree();const Facts facts(t);memory_budget source_budget{roomy};graph source;load_graph(t,source_budget,source);
  uint64_t work{},peak{};
  {memory_budget budget{roomy};{rs_local_construction c;auto m=construct(source,c,budget,rs_normalization::lexical_left_comb,{3,3});work=m.work;peak=budget.peak();
      REQUIRE(work>1&&peak>1&&m.normalization_work>0&&m.selection_work>0&&m.binding_work>0&&m.verification_work>0);}
    REQUIRE(budget.current()==0);}
  for(auto cap:{uint64_t{0},work-1}){memory_budget budget{roomy};{
    rs_local_construction c;load_options options{};options.memory=&budget;rs_context_limits limits{};limits.work.max_work=cap;
    rs_local_construction_metrics m{};error err{};++constructions;
    REQUIRE(!c.initialize(source,options,rs_normalization::lexical_left_comb,{3,3},limits,m,err));
    REQUIRE(err.code==errc::resource_limit&&m.attempted&&!m.completed&&m.work<=cap);no_views(c);
  }REQUIRE(budget.current()==0);}
  {memory_budget budget{roomy};rs_local_construction c;rs_context_limits limits{};limits.work.max_work=work;
    auto m=construct(source,c,budget,rs_normalization::lexical_left_comb,{3,3},limits);REQUIRE(m.work==work);plan(c,t,facts,{3,3},m);}
  // Tiny memory caps cannot own even one complete original-node record.
  // An implementation may legitimately choose another exact path near its
  // observed peak, so no minimal-memory threshold is inferred from that peak.
  for(auto cap:{uint64_t{0},uint64_t(sizeof(rs_local_original_node)-1)}){memory_budget budget{cap};{
    rs_local_construction c;load_options options{};options.memory=&budget;rs_local_construction_metrics m{};error err{};++constructions;
    REQUIRE(!c.initialize(source,options,rs_normalization::lexical_left_comb,{3,3},{},m,err));
    REQUIRE(err.code==errc::resource_limit&&!m.completed&&budget.peak()<=cap);no_views(c);
  }REQUIRE(budget.current()==0);}
  {memory_budget budget{peak};rs_local_construction c;auto m=construct(source,c,budget,rs_normalization::lexical_left_comb,{3,3});REQUIRE(m.completed&&budget.peak()==peak);}
  {memory_budget budget{roomy};{
    rs_local_construction c;load_options options{};options.memory=&budget;rs_context_limits limits{};limits.max_classes=0;
    rs_local_construction_metrics m{};error err{};++constructions;
    REQUIRE(!c.initialize(source,options,rs_normalization::lexical_left_comb,{3,3},limits,m,err));REQUIRE(!m.completed);no_views(c);
  }REQUIRE(budget.current()==0);}
  {memory_budget budget{roomy};{
    ogi::stop_source stop;REQUIRE(stop.request_stop());rs_context_limits limits{};limits.cancellation=stop.get_token();
    rs_local_construction c;load_options options{};options.memory=&budget;rs_local_construction_metrics m{};error err{};++constructions;
    REQUIRE(!c.initialize(source,options,rs_normalization::lexical_left_comb,{3,3},limits,m,err));
    REQUIRE(m.attempted&&m.cancelled&&!m.completed);no_views(c);
  }REQUIRE(budget.current()==0);}
}

void retirement_and_alias(){
  const auto t=alias_tree();const Facts facts(t);const auto binary=expected_binary(t,facts,rs_normalization::input_order_left_comb);
  const auto score=exhaustive_score(binary,t,facts);state_assignments+=score.assignments;
  memory_budget construction_budget{roomy},domain{roomy},query{roomy},joined_budget{roomy};{
    rs_fold alias;rs_conditional_chart_builder builder;std::vector<rs_conditional_chart_choice> choices;
    {rs_local_construction c;
      {memory_budget source_budget{roomy};{graph source;load_graph(t,source_budget,source);
        auto m=construct(source,c,construction_budget,rs_normalization::input_order_left_comb,{3,3});plan(c,t,facts,{3,3},m);
      }REQUIRE(source_budget.current()==0);} // original graph AND provider retired
      error err{};rs_local_construction_metrics inspected{};API(c.inspect(inspected,err));plan(c,t,facts,{3,3},inspected);
      carrier(*c.carrier_view(),t,facts,binary,score);API(alias.share_from(*c.carrier_view(),err));
      rs_conditional_chart_update_metrics built{};API(builder.initialize(*c.carrier_view(),nullptr,0,c.plan(),c.plan_count(),c.band(),domain,query,{},built,err));
      for(size_t i=0;i<c.plan_count();++i)choices.push_back({i,0,0,0});
    } // construction wrapper retired; public owning alias/domain retain backing
    carrier(alias,t,facts,binary,score);
    rs_fold joined;load_options options{};options.memory=&joined_budget;rs_conditional_chart_query_metrics shown{};error err{};
    API(builder.display(choices.data(),choices.size(),joined,options,query,{},shown,err));
    REQUIRE(shown.completed&&shown.verified&&shown.total==score.total&&shown.ua==score.ua);
    builder.reset();carrier(joined,t,facts,binary,score);
  }REQUIRE(construction_budget.current()==0&&domain.current()==0&&query.current()==0&&joined_budget.current()==0);
}

// A second public intake route ensures the original tree can come from the
// documented loader. Its 3-way root and 3-way child have no 2-name clade.
void public_loader_control(){
  const std::string fasta=">z\nAACC\n>a\nCCCC\n>b\nAAGG\n>c\nCCTT\n>d\nAATT\n";
  const std::string nw="((z,a,b),c,d);",reference=">loader-ref\nAACC\n";
  memory_budget source_budget{roomy},output_budget{roomy};rs_local_construction c;
  {graph source;load_options options{};options.memory=&source_budget;error err{};
    API(load_fasta_newick(view(fasta),view(nw),view(reference),options,source,err));
    auto m=construct(source,c,output_budget,rs_normalization::lexical_left_comb,{2,2});
    REQUIRE(m.completed&&m.no_ports&&m.parts==0&&m.covered_leaves==0&&m.frozen_leaves==5);
    REQUIRE(c.plan_count()==0&&c.primary_cut()==absent&&c.carrier_view());
    unsigned multifurcations{};for(uint64_t i=0;i<m.original_nodes;++i)multifurcations+=c.original_node(i)->children_count>2;
    REQUIRE(multifurcations==2);
  }REQUIRE(source_budget.current()==0);
  Tree expected;expected.reference="AACC";expected.reference_id="loader-ref";
  expected.nodes={
    {node_kind::ua,0,{1},{},{},false},{node_kind::inner,1,{2,6,7},{},{},false},
    {node_kind::inner,2,{3,4,5},{},{},false},
    {node_kind::leaf,3,{}, {"z"},{1,1,2,2},false},
    {node_kind::leaf,4,{}, {"a"},{2,2,2,2},false},
    {node_kind::leaf,5,{}, {"b"},{1,1,4,4},false},
    {node_kind::leaf,6,{}, {"c"},{2,2,8,8},false},
    {node_kind::leaf,7,{}, {"d"},{1,1,8,8},false}};
  const Facts facts(expected);const auto binary=expected_binary(expected,facts,rs_normalization::lexical_left_comb);
  const auto score=exhaustive_score(binary,expected,facts);state_assignments+=score.assignments;
  carrier(*c.carrier_view(),expected,facts,binary,score);
}
} // namespace
int main(){
  {const auto t=alias_tree();const Facts f(t);
    REQUIRE((expected_parts(t,f,{2,4})==std::vector<uint64_t>{8,7}));
    REQUIRE((expected_parts(t,f,{3,3})==std::vector<uint64_t>{7,11}));
    REQUIRE(expected_parts(t,f,{2,2}).empty());}
  {const auto t=small_tree();const Facts f(t);
    REQUIRE((expected_parts(t,f,{2,3})==std::vector<uint64_t>{3,6}));
    REQUIRE((expected_parts(t,f,{2,2})==std::vector<uint64_t>{1,6}));}
  enumerate_bands(alias_tree(),rs_normalization::lexical_left_comb,22,0);
  enumerate_bands(alias_tree(),rs_normalization::input_order_left_comb,20,0);
  enumerate_bands(small_tree(),rs_normalization::lexical_left_comb,22,2);
  enumerate_bands(small_tree(),rs_normalization::input_order_left_comb,22,2);
  enumerate_bands(binary_tree(),rs_normalization::lexical_left_comb,16,0);
  enumerate_bands(singleton_tree(),rs_normalization::lexical_left_comb,2,2);
  failure_caps();retirement_and_alias();public_loader_control();
  std::printf("PASS Original construction: checks=%llu constructions=%llu exhaustive-state-assignments=%llu\n",
    (unsigned long long)checks,(unsigned long long)constructions,(unsigned long long)state_assignments);
}
