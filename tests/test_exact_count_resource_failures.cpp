#include <ogi_phylo/dag_count_exact.hpp>
#include <ogi_phylo/record_histogram_exact.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent public-consumer originals. The private resource helper is not included.
namespace allocation_fault {
using ogi_phylo::memory_budget;
struct trace {
  uint64_t attempts{},successes{},failures{},failed_ordinal{};
  uint64_t prefix_allocations{},prefix_live{},prefix_copies{};
};
bool armed{};uint64_t fail_at{},outside_forwarded{};memory_budget* query{};trace observed{};
void begin(memory_budget& memory,uint64_t ordinal) {
  query=&memory;fail_at=ordinal;observed={};armed=true;
}
trace end(){armed=false;query=nullptr;return observed;}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes) {
  using namespace allocation_fault;
  if(!armed){++outside_forwarded;return __real_malloc(bytes);}
  ++observed.attempts;
  if(fail_at&&observed.attempts==fail_at) {
    ++observed.failures;observed.failed_ordinal=observed.attempts;
    observed.prefix_allocations=query->allocation_count();observed.prefix_live=query->current();
    observed.prefix_copies=query->tracked_copy_bytes();return nullptr;
  }
  auto* result=__real_malloc(bytes);if(result)++observed.successes;return result;
}
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,ample_work=200000000;
constexpr uint32_t one[]{1},three[]{3},power64[]{0,0,1};
enum class api {histogram,all,optimal};
const char* stage="setup";uint64_t query_calls{},succeeded{},work_rejections{},malloc_rejections{};
#define CHECK(x) do {if(!(x)){fprintf(stderr,"exact_resource:%d %s stage=%s calls=%llu\n", \
  __LINE__,#x,stage,(unsigned long long)query_calls);abort();}}while(false)
load_options options(memory_budget& m){return {.memory=&m,.max_nodes=4096,.max_edges=16384};}
struct ledger {
  uint64_t current,peak,allocations,copies,scratch,scratch_peak;
  friend bool operator==(const ledger&,const ledger&)=default;
};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),
  m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
struct frozen_source {
  buffer<uint8_t> bytes;
  frozen_source(const graph& g,memory_budget& audit,error& e):bytes{audit} {
    uint64_t size{};const auto add=[&](uint64_t n,uint64_t width){uint64_t part{};
      CHECK(checked_mul(n,width,part)&&checked_add(size,part,size));};
    add(g.nodes.size(),sizeof(node));add(g.edges.size(),sizeof(edge));
    add(g.mutations.size(),sizeof(mutation));add(g.alleles.size(),sizeof(int32_t));
    add(g.strings.size(),1);add(g.samples.size(),sizeof(text_ref));add(g.annotations.size(),sizeof(text_ref));
    add(g.incoming.size(),sizeof(uint64_t));add(g.outgoing.size(),sizeof(uint64_t));add(g.topological.size(),sizeof(uint64_t));
    add(1,sizeof(g.root)+sizeof(g.finalized)+sizeof(g.plan)+sizeof(g.metrics)+sizeof(g.pool.metrics)+
      sizeof(g.memory)+sizeof(g.reference_id)+sizeof(g.reference_sequence)+sizeof(g.newick)+sizeof(g.format)+
      sizeof(g.genome_storage.metrics()));
    CHECK(size<=__SIZE_MAX__&&bytes.resize(size_t(size),e));bool equal=true;transfer(g,false,equal);
  }
  template<class T>void item(const T& value,size_t& at,bool compare,bool& equal) {
    CHECK(at<=bytes.size()&&sizeof(T)<=bytes.size()-at);
    if(compare)equal=equal&&!memcmp(bytes.data()+at,&value,sizeof value);
    else memcpy(bytes.data()+at,&value,sizeof value);at+=sizeof value;
  }
  template<class T>void items(const table<T>& values,size_t& at,bool compare,bool& equal) {
    for(uint64_t i=0;i<values.size();++i)item(values[i],at,compare,equal);
  }
  void transfer(const graph& g,bool compare,bool& equal) {
    size_t at{};items(g.nodes,at,compare,equal);items(g.edges,at,compare,equal);
    items(g.mutations,at,compare,equal);items(g.alleles,at,compare,equal);items(g.strings,at,compare,equal);
    items(g.samples,at,compare,equal);items(g.annotations,at,compare,equal);
    items(g.incoming,at,compare,equal);items(g.outgoing,at,compare,equal);items(g.topological,at,compare,equal);
    item(g.root,at,compare,equal);item(g.finalized,at,compare,equal);item(g.plan,at,compare,equal);
    item(g.metrics,at,compare,equal);item(g.pool.metrics,at,compare,equal);item(g.memory,at,compare,equal);
    item(g.reference_id,at,compare,equal);item(g.reference_sequence,at,compare,equal);item(g.newick,at,compare,equal);
    item(g.format,at,compare,equal);item(g.genome_storage.metrics(),at,compare,equal);CHECK(at==bytes.size());
  }
  void unchanged(const graph& g){bool equal=true;transfer(g,true,equal);CHECK(equal);}
};
void payload(graph& g,uint64_t leaves,uint64_t first_leaf) {
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  for(uint64_t i=0;i<leaves;++i){const auto at=3+3*i;g.strings[at]='L';
    g.strings[at+1]=uint8_t('A'+i/26);g.strings[at+2]=uint8_t('A'+i%26);g.samples[i]={at,3};
    auto& n=g.nodes[first_leaf+i];n.compat_sample_present=true;n.compat_sample=g.samples[i];n.samples_begin=i;n.sample_count=1;}
  for(uint64_t i=0;i<g.nodes.size();++i)g.nodes[i].source_id=int64_t(1000+i);
  for(uint64_t i=0;i<g.mutations.size();++i){g.mutations[i]={.position=1,.parent=0,.reference=0,
    .has_reference=true,.alleles_begin=i,.allele_count=1};g.alleles[i]=0;}
}
void edge_to(graph& g,uint64_t& at,uint64_t parent,uint64_t child,uint64_t clade,uint64_t begin,uint64_t count=0) {
  CHECK(at<g.edges.size());const auto index=at++;g.edges[index]={.source_id=int64_t(2000+index),
    .parent=parent,.child=child,.clade=clade,.mutation_begin=begin,.mutation_count=count,.weight=0};
}
void fixture(graph& g,memory_budget& source,bool wide,error& e) {
  uint64_t at{};
  if(!wide) {
    CHECK(g.initialize({.nodes=5,.edges=6,.mutations=5,.alleles=5,.strings=6,.samples=1},options(source),e));
    payload(g,1,4);edge_to(g,at,0,1,0,0,3);edge_to(g,at,0,2,0,3);edge_to(g,at,0,3,0,3,2);
    for(uint64_t parent=1;parent<=3;++parent)edge_to(g,at,parent,4,0,5);
  } else {
    //64 independent two-path clades: exactly2^64 physical completions, score1.
    CHECK(g.initialize({.nodes=194,.edges=257,.mutations=1,.alleles=1,.strings=195,.samples=64},options(source),e));
    payload(g,64,130);edge_to(g,at,0,1,0,0,1);
    for(uint64_t i=0;i<64;++i){edge_to(g,at,1,2+2*i,i,1);edge_to(g,at,1,3+2*i,i,1);}
    for(uint64_t i=0;i<64;++i){edge_to(g,at,2+2*i,130+i,0,1);edge_to(g,at,3+2*i,130+i,0,1);}
  }
  CHECK(at==g.edges.size()&&finalize_graph(g,options(source),e));
}
void words(const uint32_t* data,size_t count,const uint32_t* expected,size_t width) {
  CHECK(data&&count==width&&width&&data[width-1]);for(size_t i=0;i<width;++i)CHECK(data[i]==expected[i]);
}
void literal(const record_exact_histogram& out,bool wide) {
  CHECK(out.ready()&&!out.fresh());
  if(wide){CHECK(out.size()==1&&out[0].score==1);words(out[0].multiplicity.data,out[0].multiplicity.size,power64,3);
    words(out.total().data,out.total().size,power64,3);
  }else{const uint64_t scores[]{0,2,3};CHECK(out.size()==3);
    for(size_t i=0;i<3;++i){CHECK(out[i].score==scores[i]);words(out[i].multiplicity.data,out[i].multiplicity.size,one,1);}
    words(out.total().data,out.total().size,three,1);}
}
void literal(const dag_exact_count& out,bool wide,api which) {
  CHECK(out.ready()&&!out.fresh());words(out.value().data,out.value().count,
    wide?power64:which==api::all?three:one,wide?3:1);
}
void identity(const record_exact_histogram_report& r) {
  const uint64_t fields[]{r.dp_nodes,r.dp_clades,r.edge_visits,r.coefficient_visits,
    r.coefficient_products,r.key_comparisons,r.row_moves,r.count_limb_work};uint64_t sum{};
  for(auto value:fields)CHECK(checked_add(sum,value,sum));CHECK(sum==r.work_units);
}
void identity(const dag_exact_count_report& r) {
  const uint64_t fields[]{r.index_work,r.validation_nodes,r.validation_edges,r.mark_nodes,
    r.mark_edges,r.count_nodes,r.count_clades,r.count_edges,r.row_moves,r.count_limb_work};uint64_t sum{};
  for(auto value:fields)CHECK(checked_add(sum,value,sum));CHECK(sum==r.work_units);
}
struct observation {
  uint64_t work{},copied{},growth{},allocations{};allocation_fault::trace mallocs{};
};
template<class R>void report(const R& r,const graph& g,memory_budget& query,uint64_t limit,bool okay,error& e) {
  CHECK(r.attempted&&r.complete==okay&&!r.cancelled&&r.max_work==limit&&r.work_units<=limit&&
    r.source_nodes==g.nodes.size()&&r.source_edges==g.edges.size());identity(r);
  CHECK(r.count_limb_products<=r.count_limb_work&&r.count_limb_zeroes<=r.count_limb_work&&
    r.count_limb_normalizations<=r.count_limb_work&&r.count_limb_copies<=r.count_limb_work&&
    r.growth_copied_bytes<=r.copied_bytes&&r.copied_bytes==query.tracked_copy_bytes());
  if(okay)CHECK(r.problem==errc::none&&query.current()>0&&!query.scratch_current());
  else CHECK(e.code==errc::resource_limit&&r.problem==e.code&&r.problem_offset==e.offset&&
    r.work_units>0&&!query.current()&&!query.scratch_current());
}
observation run(const graph& g,const mutation_record_plan& plan,api which,bool wide,
  uint64_t limit,uint64_t fail_at,bool expected_success) {
  memory_budget query{64*mib};error e{};observation out{};++query_calls;
  {
    record_exact_histogram h;dag_exact_count count;record_exact_histogram_report hr{};dag_exact_count_report cr{};
    allocation_fault::begin(query,fail_at);bool okay{};
    if(which==api::histogram)okay=plan.score_histogram_exact(h,options(query),{4,limit,4},hr,e);
    else if(which==api::all)okay=count_dag_completions_exact(g,options(query),{limit,4},count,cr,e);
    else okay=plan.count_optimal_completions_exact(options(query),{limit,4},count,cr,e);
    out.mallocs=allocation_fault::end();CHECK(okay==expected_success);
    CHECK(query.allocation_count()==out.mallocs.successes);out.allocations=query.allocation_count();
    if(which==api::histogram) {
      report(hr,g,query,limit,okay,e);out.work=hr.work_units;out.copied=hr.copied_bytes;out.growth=hr.growth_copied_bytes;
      if(okay)literal(h,wide);else CHECK(h.fresh()&&!h.ready()&&!h.size()&&!h.total().data&&!h.total().size);
    }else{
      report(cr,g,query,limit,okay,e);out.work=cr.work_units;out.copied=cr.copied_bytes;out.growth=cr.growth_copied_bytes;
      CHECK(cr.optimal_records==(which==api::optimal));
      if(okay){literal(count,wide,which);CHECK(!cr.maximum_records&&!cr.exclude_ua_cost&&
        cr.optimal_record_cost==(which==api::optimal&&wide?1u:0u));}
      else CHECK(count.fresh()&&!count.ready()&&!count.value().data&&!count.value().count);
    }
    if(okay){++succeeded;CHECK(!out.mallocs.failures&&out.mallocs.attempts==out.mallocs.successes);}
    else if(fail_at){++malloc_rejections;CHECK(out.mallocs.failures==1&&out.mallocs.failed_ordinal==fail_at&&
      fail_at>1&&out.mallocs.prefix_allocations>0&&out.mallocs.prefix_live>0&&e.offset==0&&!strcmp(e.message,"allocation failed"));}
    else {++work_rejections;CHECK(!out.mallocs.failures);}
  }
  CHECK(!query.current()&&!query.scratch_current()&&!allocation_fault::armed);return out;
}
void exercise(bool wide) {
  memory_budget source{64*mib},prep{32*mib},audit{32*mib};error e{};
  {
    graph g;fixture(g,source,wide,e);mutation_record_plan plan;mutation_record_report prepared{};
    CHECK(plan.initialize(g,options(prep),mutation_record_objective::minimum,mutation_record_root_policy::include_ua,
      minimum_sampling_policy::local_edges,tree_count_scope::none,prepared,e));
    // Setup validation legitimately allocates: freeze only the query interval.
    frozen_source frozen{g,audit,e};const auto sm=observe(source),pm=observe(prep);
    unsigned char plan_bytes[sizeof plan];memcpy(plan_bytes,&plan,sizeof plan);
    const api queries[]{api::histogram,api::all,api::optimal};
    for(auto which:queries) {
      stage=wide?"wide_literal_positive_growth_control":"tiny_literal_three_score_control";
      const auto reference=run(g,plan,which,wide,ample_work,0,true);
      CHECK(reference.work>1&&reference.mallocs.attempts>=3&&reference.copied>0);
      if(wide)CHECK(reference.growth>0);
      stage="same_fresh_input_exact_WORK_success";
      const auto exact=run(g,plan,which,wide,reference.work,0,true);
      CHECK(exact.work==reference.work&&exact.copied==reference.copied&&exact.growth==reference.growth&&
        exact.mallocs.attempts==reference.mallocs.attempts);
      stage="same_fresh_input_WORK_minus_one_rejection";
      (void)run(g,plan,which,wide,reference.work-1,0,false);
      // Observed public-query ordinals, without attributing a private growth site.
      const uint64_t ordinals[]{reference.mallocs.attempts-1,reference.mallocs.attempts};
      observation failed[2]{};
      for(unsigned i=0;i<2;++i){stage="observed_late_and_last_malloc_rejections";
        failed[i]=run(g,plan,which,wide,ample_work,ordinals[i],false);
        CHECK(failed[i].work<=reference.work&&failed[i].copied<=reference.copied&&failed[i].growth<=reference.growth);}
      frozen.unchanged(g);CHECK(observe(source)==sm&&observe(prep)==pm&&
        !memcmp(plan_bytes,&plan,sizeof plan)&&plan.usable()&&plan.source()==&g&&plan.memory()==&prep);
      const char* names[]{"histogram","ALL","optimal"};
      printf("family=%s api=%s WORK=%llu growth=%llu mallocs=%llu late=%llu/%llu last=%llu/%llu\n",
        wide?"2^64":"three-score",names[unsigned(which)],(unsigned long long)reference.work,
        (unsigned long long)reference.growth,(unsigned long long)reference.mallocs.attempts,
        (unsigned long long)ordinals[0],(unsigned long long)failed[0].work,
        (unsigned long long)ordinals[1],(unsigned long long)failed[1].work);
    }
  }
  CHECK(!source.current()&&!source.scratch_current()&&!prep.current()&&!prep.scratch_current()&&!audit.current());
}
} // namespace
int main() {
  exercise(false);exercise(true);
  CHECK(query_calls==30&&succeeded==12&&work_rejections==6&&malloc_rejections==12);
  CHECK(allocation_fault::outside_forwarded>0&&!allocation_fault::armed);
  puts("public exact counts: literal growth, exact WORK boundaries and observed late allocation failures: PASS");
}
