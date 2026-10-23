#include "collect_all_fixture.hpp"
#include "fragment_collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace fa=fragment_all_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"novelty ALL science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t novels[3][6]{{2,3,3,3,2,3},{0,2,2,2,0,3},{0,2,1,2,0,0}},novel_sums[3]{16,9,5};
constexpr bool admit[3][6]{{false,false,false,false,false,false},{true,false,false,false,true,false},{true,false,true,false,true,true}};
constexpr uint64_t admissions[3]{0,2,4},gains[6]{1,1,2,1,1,1};
ac::projection seed(unsigned kind){ac::projection p{};for(auto a:ac::base)p.add(a);if(kind){for(auto a:ac::baseline)p.add(a);
  for(auto a:ac::alternatives[0])p.add(a);if(kind==2)for(auto a:ac::alternatives[5])p.add(a);}p.finish();return p;}
ac::projection expected(unsigned kind,bool enabled){auto p=seed(kind);for(auto a:ac::baseline)p.add(a);
  for(unsigned k=0;k<6;++k)if(!enabled||admit[kind][k])for(auto a:ac::alternatives[k])p.add(a);p.finish();return p;}
bool emit(const ac::projection& p,graph& g,const load_options& o,error& e){fa::model m{};uint64_t map[25]{};
  for(unsigned n=0;n<25;++n)if(p.present[n]){map[n]=m.nodes;const auto at=m.nodes++;m.name[at]=ac::roles[n].name;
    for(unsigned s=0;s<3;++s)m.state[at][s]=ac::roles[n].states[s];}
  for(uint64_t i=0;i<p.count;++i){const auto& a=p.edges[i];uint64_t clade{};for(auto part:ac::roles[a.parent].parts)if(part&&ac::less(part,ac::mask(a.child)))++clade;
    fa::add(m,map[a.parent],map[a.child],clade,a.weight);}return fa::emit(m,g,o,e);}
struct held{larch3::object_handle handles[16]{};size_t count{};void append(larch3::object_handle h){handles[count++]=h;}};
bool load(larch3::workspace& w,const char* name,const char* path,larch3::object_handle& h,held& keep,error& e){if(!w.load(name,path,h,e))return false;keep.append(h);return true;}
bool tree(larch3::workspace& w,const char* path,held& keep,larch3::object_handle& output,error& e){larch3::object_handle source{},sampled{},out[4]{};
  if(!load(w,"source",path,source,keep,e)||!w.sample("sampled",source,1979,12,sampled,e))return false;keep.append(sampled);
  const larch3::resident_fitch_request request{sampled,"assigned"};larch3::resident_fitch_report r{};
  if(!w.fitch_trees(&request,1,out,r,e))return false;output=out[0];keep.append(output);return true;}
bool publication(larch3::workspace& w,larch3::merger_handle h,held& keep,larch3::object_handle& out,error& e){
  for(size_t i=0;i<keep.count;++i)if(!w.drop_graph(keep.handles[i],e))return false;larch3::resident_merger_publish_report p{};
  if(!w.publish_merger("survivor",h,out,p,e))return false;larch3::resident_merger_retire_report retired{};return w.retire_merger(h,retired,e);}
larch3::workspace_options options(storage_backend backing,uint32_t workers){auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;return o;}
void novelty(const larch3::resident_all_novelty_report& n,bool enabled,unsigned kind,uint64_t count){
  if(!enabled){CHECK(!n.captured&&!n.partition_prefix&&!n.queries&&!n.novel_partitions&&!n.admitted&&!n.filtered&&!n.total_ns);
    for(unsigned i=0;i<4;++i)CHECK(!n.last[i].attempted&&!n.query[i].limit_bytes&&!n.query[i].current_bytes&&!n.query[i].peak_bytes&&!n.query[i].allocations);return;}
  CHECK(n.captured&&n.partition_prefix&&n.queries==6*count&&n.novel_partitions==novel_sums[kind]*count&&
    n.admitted==admissions[kind]*count&&n.filtered==(6-admissions[kind])*count);
  for(uint64_t i=0;i<count;++i){const auto& term=n.last[i];CHECK(term.attempted&&term.admitted==admit[kind][5]&&term.parsimony_gain==1&&
      term.penalty_cost==novels[kind][5]&&term.query.complete&&term.query.partition_prefix==n.partition_prefix&&term.query.inner_nodes==4&&
      term.query.novel_partitions==novels[kind][5]&&term.query.existing_partitions==4-novels[kind][5]&&
      n.query[i].limit_bytes==16*mib&&!n.query[i].current_bytes&&n.query[i].scratch_peak_bytes&&n.query[i].peak_bytes&&n.query[i].allocations);}
}
void automatic(const char* const* paths,unsigned kind,bool enabled,uint64_t count,storage_backend backing,uint32_t workers){
  memory_budget main{64*mib};error e{};const auto o=options(backing,workers);
  {larch3::workspace w{main,o};held keep{};larch3::object_handle base{},input{};REQUIRE(load(w,"base",paths[kind],base,keep,e));
    larch3::merger_handle h{};larch3::resident_merger_begin_report began{};REQUIRE(w.begin_merger("builder",base,h,began,e)&&tree(w,paths[5],keep,input,e));
    while(keep.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(keep.count));larch3::object_handle g{};REQUIRE(load(w,name,paths[0],g,keep,e));}
    const auto* source=w.graph_view(input,e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto reserved=w.reserved_bytes();const larch3::object_handle inputs[]{input,input};
    larch3::automatic_clade_options operation{.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=3,.pair_cap=28,
      .novelty={enabled?1u:0u,enabled?16*mib:1u}};larch3::resident_merger_auto_all_report r{};
    REQUIRE(w.collect_merger_auto_all(h,inputs,size_t(count),12,operation,r,e));const auto p=expected(kind,enabled);const auto a=enabled?admissions[kind]:6;
    const auto base_seed=seed(kind);const auto graphs=1+count*(1+a),source_n=base_seed.nodes+10*count*(1+a),source_e=base_seed.count+9*count*(1+a);
    CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&w.object_count()==16&&r.status.nodes==p.nodes&&r.status.edges==p.count&&
      r.baseline_added==count&&r.alternatives_added==a*count&&r.whole_baselines_added==count&&r.whole_alternatives_added==a*count&&
      !r.fragment_baselines_added&&!r.fragment_alternatives_added&&r.replay_batches_attempted==6&&r.replay_batches_verified==6&&r.replay_batches_completed==6&&
      r.merge.graphs_added==graphs&&r.merge.source_nodes==source_n&&r.merge.source_edges==source_e&&r.merge.duplicate_nodes==source_n-graphs-(p.nodes-1)&&
      r.merge.duplicate_edges==source_e-p.count&&r.reserved_bytes==reserved+o.controller_bytes+count*(o.working_bytes+2*o.output_bytes+(enabled?16*mib:0))&&
      !r.controller.current_bytes&&!r.phase.sampling.submitted&&!r.phase.preparation.prepared&&frozen.unchanged(*source));
    novelty(r.novelty,enabled,kind,count);
    for(uint64_t i=0;i<count;++i){const auto& last=r.last.jobs[i];CHECK(r.phase.jobs[i].search.ranked_moves==6&&r.phase.jobs[i].search.profitable_pairs==6&&
      r.phase.jobs[i].search.baseline_score==4&&r.baseline[i].verified&&r.baseline[i].added&&last.begun&&last.rolled_back&&last.assignment.verified&&
      last.assignment.add_attempted==(!enabled||admit[kind][5])&&last.assignment.added==(!enabled||admit[kind][5])&&
      !r.working[i].current_bytes&&!r.assigned[i].current_bytes&&!r.extracted[i].allocations);}
    larch3::object_handle output{};REQUIRE(publication(w,h,keep,output,e));CHECK(ac::science(*w.graph_view(output,e),p));w.clear();
  }CHECK(!main.current());
}
void fragments(const char* const* paths,bool enabled,storage_backend backing,uint32_t workers){
  memory_budget main{64*mib};error e{};const auto o=options(backing,workers);
  {larch3::workspace w{main,o};held keep{};larch3::object_handle c{},g{},parent{},fragment{};
    REQUIRE(load(w,"baseC",paths[3],c,keep,e)&&load(w,"baseG",paths[4],g,keep,e));larch3::merger_handle h{};
    larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report add{};
    REQUIRE(w.begin_merger("builder",c,h,begin,e)&&w.add_merger(h,g,add,e)&&w.sample("parent",c,1979,12,parent,e));keep.append(parent);
    larch3::resident_extraction_report extraction{};REQUIRE(w.extract_clade("fragment",parent,2,fragment,extraction,e));keep.append(fragment);
    while(keep.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(keep.count));larch3::object_handle loaded{};REQUIRE(load(w,name,paths[3],loaded,keep,e));}
    const auto* source=w.graph_view(fragment,e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto reserved=w.reserved_bytes();
    larch3::resident_merger_fragments_all_report r{};
    if(enabled){const larch3::all_novelty_options policy{1,16*mib};REQUIRE(w.collect_merger_fragments_all(h,&fragment,1,12,3,28,policy,r,e));}
    else REQUIRE(w.collect_merger_fragments_all(h,&fragment,1,12,3,28,r,e));
    const unsigned boundary[]{1};const auto p=fa::expected(boundary,1,enabled?0:fa::none);
    CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&w.object_count()==16&&r.baseline_added==1&&
      r.alternatives_added==(enabled?0u:12u)&&r.status.nodes==p.nodes&&r.status.edges==p.count&&r.merge.graphs_added==2&&
      r.merge.source_nodes==24&&r.merge.source_edges==22&&r.merge.duplicate_nodes==(enabled?16u:104u)&&r.merge.duplicate_edges==(enabled?11u:77u)&&
      r.fragment_calls==(enabled?1u:13u)&&r.fragment_successes==r.fragment_calls&&!r.fragment_failures&&
      r.context_work.context_attachments==2*r.fragment_calls&&r.baseline[0].score==5&&r.baseline[0].ua_score==1&&
      r.phase.jobs[0].search.ranked_moves==12&&r.replay_batches_attempted==12&&r.replay_batches_verified==12&&r.replay_batches_completed==12&&
      r.reserved_bytes==reserved+o.controller_bytes+o.working_bytes+o.output_bytes+(enabled?16*mib:0)&&
      !r.controller.current_bytes&&!r.working[0].current_bytes&&!r.assigned[0].current_bytes&&frozen.unchanged(*source));
    if(enabled){const auto& n=r.novelty;const auto& last=n.last[0];CHECK(n.captured&&n.queries==12&&n.novel_partitions==30&&!n.admitted&&n.filtered==12&&
      last.attempted&&!last.admitted&&last.parsimony_gain==1&&last.penalty_cost==3&&last.query.novel_partitions==3&&
      last.query.existing_partitions==1&&last.query.partition_prefix==n.partition_prefix&&n.query[0].limit_bytes==16*mib&&
      !n.query[0].current_bytes&&n.query[0].allocations&&n.query[0].peak_bytes&&!r.last.jobs[0].assignment.add_attempted);}
    else novelty(r.novelty,false,0,1);
    CHECK(r.last.jobs[0].begun&&r.last.jobs[0].rolled_back&&r.last.jobs[0].assignment.verified);
    larch3::object_handle output{};REQUIRE(publication(w,h,keep,output,e));CHECK(fa::science(*w.graph_view(output,e),p));w.clear();
  }CHECK(!main.current());
}
void literals(){
  const uint64_t n[]{14,17,21},edges[]{19,26,36},mutations[]{15,18,23};
  for(unsigned kind=0;kind<3;++kind){const auto p=expected(kind,true);CHECK(p.nodes==n[kind]&&p.count==edges[kind]&&p.mutations==mutations[kind]);
    uint64_t sum{},accepted{};for(unsigned k=0;k<6;++k){sum+=novels[kind][k];accepted+=gains[k]>novels[kind][k];CHECK(admit[kind][k]==(gains[k]>novels[kind][k]));}
    CHECK(sum==novel_sums[kind]&&accepted==admissions[kind]);}
  CHECK(gains[2]==novels[1][2]&&!admit[1][2]&&gains[2]>novels[2][2]&&admit[2][2]);
}
} // namespace
int main(){
  literals();char directory[]="/tmp/ogi-novelty-science-XXXXXX";if(!mkdtemp(directory))return 1;char paths[6][512]{};const char* names[6]{};
  for(unsigned i=0;i<6;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*mib},writer{8*mib};graph source{};error e{};
    // Candidate TREE keeps the mature physical/clade traversal order; BASE
    // membership fixtures above are independently encoded canonical DAGs.
    const load_options o{.memory=&memory};const bool okay=i<3?emit(seed(i),source,o,e):i<5?fa::emit(fa::whole(i==3?1:2),source,o,e):collect_test::selected_tree(source,o,e);
    if(!okay||!save_native(source,paths[i],writer,e)){fprintf(stderr,"novelty fixture: %s\n",e.message);return 1;}}
  automatic(names,0,false,1,storage_backend::chain,1);automatic(names,0,true,1,storage_backend::chain,1);
  automatic(names,1,true,1,storage_backend::chain,1);automatic(names,2,true,2,storage_backend::chain,1);automatic(names,2,true,2,storage_backend::cdra,4);
  fragments(names,false,storage_backend::chain,1);fragments(names,true,storage_backend::chain,1);fragments(names,true,storage_backend::cdra,4);
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("literal entry-prefix novelty, strict adjusted gain and source-free filtered ALL science pass");return failures?1:0;
}
