#include "counted_sampling_guard_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace cg=counted_guard_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
constexpr record_histogram_limits limits{8,1000000};
void check(bool okay,int line){if(!okay){fprintf(stderr,"record histogram guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& value){memcpy(bytes,&value,sizeof value);}bool matches(const T& value)const{return !memcmp(bytes,&value,sizeof value);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
load_options options(memory_budget& memory){return {.memory=&memory,.max_nodes=512,.max_edges=2048};}
bool fresh(const buffer<record_score_count>& table){return !table.size()&&!table.capacity();}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool three_scores(graph& g,memory_budget& memory,error& e){if(!g.initialize({.nodes=6,.edges=9,.mutations=5,.alleles=5,.strings=5,.samples=2},options(memory),e))return false;
  for(unsigned i=0;i<3;++i)g.strings[i]='A';g.strings[3]='a';g.strings[4]='b';g.reference_sequence={0,3};g.samples[0]={3,1};g.samples[1]={4,1};for(unsigned n=0;n<6;++n)g.nodes[n].source_id=100+n;
  for(unsigned n=4;n<6;++n){auto& leaf=g.nodes[n];leaf.compat_sample_present=true;leaf.compat_sample=g.samples[n-4];leaf.samples_begin=n-4;leaf.sample_count=1;}
  constexpr uint64_t parent[]{0,0,0,1,1,2,2,3,3},child[]{1,2,3,4,5,4,5,4,5},clade[]{0,0,0,0,1,0,1,0,1},cost[]{0,2,3,0,0,0,0,0,0};uint64_t at{};
  for(unsigned i=0;i<9;++i){g.edges[i]={.source_id=int64_t(700+i),.parent=parent[i],.child=child[i],.clade=clade[i],.mutation_begin=at,.mutation_count=cost[i],.weight=float(i)-2.25f};for(uint64_t k=0;k<cost[i];++k){g.mutations[at]={.position=1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=0;}}
  return at==5&&finalize_graph(g,options(memory),e);}

void native_guards(){memory_budget sm{32*mib},pm{16*mib},maxm{16*mib},query{16*mib},unused{mib};error e{};
  {graph source{};REQUIRE(three_scores(source,sm,e));fitch_test::frozen fs{source};minimum_mutation_plan plan{},maximum{},unready{};minimum_mutation_report p{};REQUIRE(plan.initialize(source,options(pm),p,e)&&maximum.initialize(source,options(maxm),mutation_record_objective::maximum,mutation_record_root_policy::include_ua,minimum_sampling_policy::local_edges,tree_count_scope::none,p,e));const auto held=observe(pm),maxheld=observe(maxm);
    const auto reject=[&](const minimum_mutation_plan& owner,load_options o,record_histogram_limits cap,errc code){buffer<record_score_count> table{};record_histogram_report r{};r.total_trees=91;r.maximum_score=23;const saved before{r};const auto memory=observe(query);CHECK(!owner.score_histogram(table,o,cap,r,e)&&e.code==code&&before.matches(r)&&fresh(table)&&same(memory,observe(query))&&fs.unchanged(source));};
    reject(unready,options(query),limits,errc::invalid_graph);reject(plan,options(sm),limits,errc::invalid_graph);reject(plan,options(pm),limits,errc::invalid_graph);auto bad=options(query);bad.workers=0;reject(plan,bad,limits,errc::invalid_graph);reject(plan,options(query),{0,1000000},errc::invalid_graph);reject(plan,options(query),{8,0},errc::invalid_graph);reject(plan,options(query),{__SIZE_MAX__/sizeof(record_score_count)+1,1000000},errc::overflow);
    {buffer<record_score_count> occupied{query};REQUIRE(occupied.resize(1,e));occupied[0]={91,23};for(unsigned cleared=0;cleared<2;++cleared){if(cleared)occupied.clear();record_histogram_report r{};r.total_trees=57;const saved before{r};const auto memory=observe(query);CHECK(!plan.score_histogram(occupied,options(query),limits,r,e)&&e.code==errc::invalid_graph&&before.matches(r)&&same(memory,observe(query))&&occupied.capacity()==1&&occupied.size()==(cleared?0u:1u)&&occupied.data()[0].score==91&&occupied.data()[0].multiplicity==23);}}
    constexpr record_histogram_limits scarce[]{{1,1000000},{8,1}};for(const auto cap:scarce){buffer<record_score_count> table{};record_histogram_report r{};CHECK(!plan.score_histogram(table,options(query),cap,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&fresh(table)&&!query.current()&&!query.scratch_current()&&fs.unchanged(source));}
    {memory_budget tiny{1};buffer<record_score_count> table{};record_histogram_report r{};CHECK(!plan.score_histogram(table,options(tiny),limits,r,e)&&e.code==errc::resource_limit&&r.attempted&&!r.complete&&fresh(table)&&!tiny.current()&&!tiny.scratch_current());}
    {buffer<record_score_count> table{};record_histogram_report r{};ogi::stop_source stop{};REQUIRE(stop.request_stop());CHECK(!plan.score_histogram(table,options(query),limits,r,e,stop.get_token())&&r.attempted&&r.cancelled&&!r.complete&&fresh(table)&&!query.current());}
    // MAX preparation is still an ALL histogram, and a prebound empty table
    // acquires QUERY ownership rather than retaining the unused prior owner.
    {buffer<record_score_count> table{unused};record_histogram_report r{};REQUIRE(maximum.score_histogram(table,options(query),limits,r,e));CHECK(r.complete&&r.total_trees==3&&r.support==3&&r.minimum_score==0&&r.maximum_score==3&&r.work_units>0&&r.work_units<=r.max_work&&table.size()==3&&table[0].score==0&&table[1].score==2&&table[2].score==3&&table[0].multiplicity==1&&table[1].multiplicity==1&&table[2].multiplicity==1&&query.current()>0&&!unused.current()&&!query.scratch_current());}
    CHECK(!query.current()&&fs.unchanged(source)&&same(held,observe(pm))&&same(maxheld,observe(maxm)));
  }CHECK(!sm.current()&&!pm.current()&&!maxm.current()&&!query.current()&&!unused.current());}

// Two root wrappers each reach the SAME 2^63-completion child, with distinct
// record shifts0/1. Both coefficients fit, but summing their TOTAL does not.
bool total_family(graph& g,memory_budget& memory,error& e){constexpr uint64_t choices=63,leaf=4+2*choices;
  if(!g.initialize({.nodes=4+3*choices,.edges=4+4*choices,.mutations=1,.alleles=1,.strings=3+3*choices,.samples=choices},options(memory),e))return false;
  for(unsigned p=0;p<3;++p)g.strings[p]='A';g.reference_sequence={0,3};for(uint64_t i=0;i<choices;++i){const auto at=3+3*i;g.strings[at]='L';g.strings[at+1]=uint8_t('0'+i/10);g.strings[at+2]=uint8_t('0'+i%10);g.samples[i]={at,3};auto& n=g.nodes[leaf+i];n.compat_sample_present=true;n.compat_sample=g.samples[i];n.samples_begin=i;n.sample_count=1;}
  for(uint64_t n=0;n<g.nodes.size();++n)g.nodes[n].source_id=int64_t(1000+n);uint64_t at{};const auto add=[&](uint64_t p,uint64_t c,uint64_t clade){const auto id=at++;g.edges[id]={.source_id=int64_t(2000+id),.parent=p,.child=c,.clade=clade,.mutation_begin=id>1?1u:0u,.weight=float(id)};};
  add(0,1,0);add(0,2,0);add(1,3,0);add(2,3,0);g.edges[1].mutation_count=1;g.mutations[0]={.position=1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=0,.allele_count=1};g.alleles[0]=0;
  for(uint64_t i=0;i<choices;++i){add(3,4+2*i,i);add(3,5+2*i,i);}for(uint64_t i=0;i<choices;++i){add(4+2*i,leaf+i,0);add(5+2*i,leaf+i,0);}return at==g.edges.size()&&finalize_graph(g,options(memory),e);}
void unsigned_counts(){memory_budget sm{64*mib},pm{16*mib},query{16*mib};error e{};
  {buffer<record_score_count> retained{};{graph source{};REQUIRE(cg::emit(63,false,source,options(sm),e));fitch_test::frozen fs{source};minimum_mutation_plan plan{};minimum_mutation_report p{};REQUIRE(plan.initialize(source,options(pm),p,e));record_histogram_report r{};REQUIRE(plan.score_histogram(retained,options(query),limits,r,e));CHECK(r.complete&&r.total_trees==(uint64_t{1}<<63)&&r.support==1&&retained.size()==1&&!retained[0].score&&retained[0].multiplicity==(uint64_t{1}<<63)&&fs.unchanged(source));}CHECK(!sm.current()&&!pm.current()&&query.current()>0&&retained.size()==1&&retained[0].multiplicity==(uint64_t{1}<<63));}CHECK(!query.current());
  for(unsigned variant=0;variant<2;++variant){graph source{};REQUIRE(variant?total_family(source,sm,e):cg::emit(64,true,source,options(sm),e));fitch_test::frozen fs{source};minimum_mutation_plan plan{};minimum_mutation_report p{};REQUIRE(plan.initialize(source,options(pm),p,e));CHECK(p.minimum_mutations==0);buffer<record_score_count> table{};record_histogram_report r{};CHECK(!plan.score_histogram(table,options(query),limits,r,e)&&e.code==errc::overflow&&r.attempted&&!r.complete&&fresh(table)&&!query.current()&&!query.scratch_current()&&plan.usable()&&fs.unchanged(source));}
  CHECK(!sm.current()&&!pm.current()&&!query.current());}

struct rows{uint64_t calls{},accepted{};record_score_count values[2]{};};
bool stop_rows(void* context,const record_score_count& value,error& e)noexcept{auto& r=*static_cast<rows*>(context);++r.calls;if(r.accepted==2)return fail(e,errc::io,value.score,"test histogram row consumer stopped");r.values[r.accepted++]=value;return true;}
larch3::workspace_options resident_options(uint64_t score=16*mib){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=1;o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;o.score_bytes=score;o.output_bytes=1;o.max_nodes=512;o.max_edges=2048;return o;}
template<class Call>void rejected(larch3::workspace& w,memory_budget& main,larch3::object_handle base,Call call,errc code,bool cheap){error e{};larch3::workspace_snapshot before{},after{};REQUIRE(w.list_objects(before,e));const auto* source=w.graph_view(base,e);REQUIRE(source);fitch_test::frozen fs{*source};const auto memory=observe(main);CHECK(!call(e)&&e.code==code);CHECK(w.list_objects(after,e)&&before.graph_count==after.graph_count&&before.load_count==after.load_count&&before.reserved_bytes==after.reserved_bytes&&before.private_owned_bytes==after.private_owned_bytes&&main.current()==memory.current&&w.graph_view(base,e)==source&&payload(fs,*source));if(cheap)CHECK(same(memory,observe(main)));}
void resident_guards(const char* path,uint64_t query_bytes){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,resident_options(query_bytes)},foreign{main,resident_options(query_bytes)};larch3::object_handle base{};REQUIRE(w.load("base",path,base,e));
    const auto fail_query=[&](larch3::object_handle source,record_histogram_limits cap,errc code,bool cheap){rejected(w,main,base,[&](error& err){rows output{};larch3::resident_record_histogram_report r{};const auto okay=w.score_histogram(source,cap,{stop_rows,&output},r,err);CHECK(!r.analyzed&&!r.completed&&!r.rows_emitted&&!output.calls&&!r.controller.current_bytes&&!r.score.current_bytes);return okay;},code,cheap);};
    auto stale=base;++stale.generation;auto other=base;other.owner=&foreign;fail_query(stale,limits,errc::invalid_graph,true);fail_query(other,limits,errc::invalid_graph,true);fail_query(base,{0,1000000},errc::invalid_graph,true);fail_query(base,{8,0},errc::invalid_graph,true);fail_query(base,{__SIZE_MAX__/sizeof(record_score_count)+1,1000000},errc::overflow,true);fail_query(base,{1,1000000},errc::resource_limit,false);fail_query(base,{8,1},errc::resource_limit,false);
    if(query_bytes==1)fail_query(base,limits,errc::resource_limit,false);
    else{const auto* source=w.graph_view(base,e);REQUIRE(source);fitch_test::frozen fs{*source};rows output{};larch3::resident_record_histogram_report r{};REQUIRE(!w.score_histogram(base,limits,{stop_rows,&output},r,e)&&e.code==errc::io);CHECK(r.analyzed&&!r.completed&&r.rows_emitted==2&&output.calls==3&&output.accepted==2&&output.values[0].score==0&&output.values[1].score==2&&output.values[0].multiplicity==1&&output.values[1].multiplicity==1&&!r.controller.current_bytes&&!r.score.current_bytes&&payload(fs,*source)&&w.object_count()==1);
      for(unsigned i=0;i<15;++i){char name[32]{};snprintf(name,sizeof name,"held_%u",i);larch3::object_handle held{};REQUIRE(w.load(name,path,held,e));}CHECK(w.object_count()==16);larch3::resident_record_histogram_report complete{};REQUIRE(w.score_histogram(base,limits,{},complete,e));CHECK(complete.analyzed&&complete.completed&&!complete.rows_emitted&&complete.analysis.total_trees==3&&complete.analysis.support==3&&!complete.controller.current_bytes&&!complete.score.current_bytes&&w.object_count()==16);
    }
  }CHECK(!main.current()&&!main.scratch_current());}
}
int main(){char directory[]="/tmp/ogi-histogram-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{32*mib},writer{mib};graph source{};error e{};if(!three_scores(source,memory,e)||!save_native(source,path,writer,e))return 1;}
  native_guards();unsigned_counts();resident_guards(path,16*mib);resident_guards(path,1);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("ALL score histograms preserve staged owners, unsigned coefficients/totals, real resource limits and honest synchronous row prefixes");return failures?1:0;}
