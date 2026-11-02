#include <ogi_phylo/dag_count_exact.hpp>
#include <ogi_phylo/record_histogram_exact.hpp>
#include <ogi/type_traits.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent literal originals. No native execution by the author.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,work_cap=200000000;
constexpr dag_exact_count_limits generous{work_cap,16};
constexpr mutation_record_root_policy policies[]{mutation_record_root_policy::include_ua,
  mutation_record_root_policy::exclude_ua};
constexpr mutation_record_objective objectives[]{mutation_record_objective::minimum,
  mutation_record_objective::maximum};
constexpr uint32_t one[]{1},power64[]{0,0,1},power257[]{0,0,0,0,0,0,0,0,2};
uint64_t optimal_calls{},all_calls{},histogram_calls{},legacy_plans{};
const char* stage="setup";
#define CHECK(x) do {if(!(x)){fprintf(stderr,"optimal_count:%d %s stage=%s calls=%llu\n", \
  __LINE__,#x,stage,(unsigned long long)optimal_calls);abort();}}while(false)
using method=bool (mutation_record_plan::*)(const load_options&,dag_exact_count_limits,
  dag_exact_count&,dag_exact_count_report&,error&,ogi::stop_token) const noexcept;
constexpr method count_optimal=&mutation_record_plan::count_optimal_completions_exact;
static_assert(!ogi::is_constructible_v<dag_exact_count,const dag_exact_count&>);
static_assert(ogi::is_constructible_v<dag_exact_count,dag_exact_count&&>);
load_options options(memory_budget& memory){return {.memory=&memory,.max_nodes=4096,.max_edges=16384};}
struct ledger {
  uint64_t current,peak,allocations,copies,scratch,scratch_peak;
  friend bool operator==(const ledger&,const ledger&)=default;
};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),
  m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool invoke(const mutation_record_plan& p,const load_options& q,dag_exact_count_limits cap,
  dag_exact_count& out,dag_exact_count_report& r,error& e,ogi::stop_token stop={}) {
  ++optimal_calls;return (p.*count_optimal)(q,cap,out,r,e,stop);
}
void fresh(const dag_exact_count& out){CHECK(out.fresh()&&!out.ready()&&!out.value().data&&!out.value().count);}
void words(const dag_exact_count& out,const uint32_t* expected,size_t width) {
  CHECK(out.ready()&&!out.fresh()&&out.value().count==width&&width&&out.value().data);
  CHECK(out.value()[width-1]!=0);for(size_t i=0;i<width;++i)CHECK(out.value()[i]==expected[i]);
}
void work(const dag_exact_count_report& r) {
  const uint64_t fields[]{r.index_work,r.validation_nodes,r.validation_edges,r.mark_nodes,
    r.mark_edges,r.count_nodes,r.count_clades,r.count_edges,r.row_moves,r.count_limb_work};
  uint64_t sum{};for(auto value:fields)CHECK(checked_add(sum,value,sum));
  CHECK(sum==r.work_units&&sum<=r.max_work&&r.count_limb_products<=r.count_limb_work&&
    r.count_limb_zeroes<=r.count_limb_work&&r.count_limb_normalizations<=r.count_limb_work&&
    r.count_limb_copies<=r.count_limb_work&&r.growth_copied_bytes<=r.copied_bytes);
}
// Opaque plan representation plus its public budget; no private cost-row oracle.
struct plan_guard {
  unsigned char bytes[sizeof(mutation_record_plan)];ledger memory;
  plan_guard(const mutation_record_plan& p,memory_budget& m):memory{observe(m)}{memcpy(bytes,&p,sizeof p);}
  void unchanged(const mutation_record_plan& p,const memory_budget& m)const {
    CHECK(!memcmp(bytes,&p,sizeof p)&&observe(m)==memory&&p.usable());
  }
};
// Exact public payload/index bytes and metadata, excluding private pool layout.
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
  CHECK(leaves<676);g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  for(uint64_t i=0;i<leaves;++i){const auto at=3+3*i;g.strings[at]='L';
    g.strings[at+1]=uint8_t('A'+i/26);g.strings[at+2]=uint8_t('A'+i%26);g.samples[i]={at,3};
    auto& n=g.nodes[first_leaf+i];n.compat_sample_present=true;n.compat_sample=g.samples[i];n.samples_begin=i;n.sample_count=1;}
  for(uint64_t i=0;i<g.nodes.size();++i)g.nodes[i].source_id=int64_t(1000+i);
  for(uint64_t i=0;i<g.mutations.size();++i){g.mutations[i]={.position=1,.parent=0,.reference=0,
    .has_reference=true,.alleles_begin=i,.allele_count=1};g.alleles[i]=0;}
}
void edge_to(graph& g,uint64_t& at,uint64_t parent,uint64_t child,uint64_t clade,
  uint64_t begin=0,uint64_t count=0) {
  CHECK(at<g.edges.size());const auto index=at++;g.edges[index]={.source_id=int64_t(2000+index),
    .parent=parent,.child=child,.clade=clade,.mutation_begin=begin,.mutation_count=count,.weight=0};
}
void tiny_graph(graph& g,memory_budget& source,error& e) {
  CHECK(g.initialize({.nodes=11,.edges=14,.mutations=4,.alleles=4,.strings=9,.samples=2},options(source),e));
  payload(g,2,9);uint64_t at{};
  edge_to(g,at,0,1,0,0,2);edge_to(g,at,0,2,0,2);
  edge_to(g,at,1,3,0,4);edge_to(g,at,2,3,0,4);
  edge_to(g,at,3,4,0,2);edge_to(g,at,3,5,0,2,1);edge_to(g,at,3,6,0,3,1);
  edge_to(g,at,3,7,1,4);edge_to(g,at,3,8,1,4);
  for(uint64_t parent=4;parent<=6;++parent)edge_to(g,at,parent,9,0,4);
  for(uint64_t parent=7;parent<=8;++parent)edge_to(g,at,parent,10,0,4);
  CHECK(at==g.edges.size()&&finalize_graph(g,options(source),e));
}
// Twelve physical trees: UA2 x cladeA3 x cladeB2, including exact ties.
void literal_histogram(mutation_record_root_policy policy,uint64_t (&counts)[4]) {
  const uint64_t ua[]{2,0},a[]{0,1,1};
  for(unsigned u=0;u<2;++u)for(unsigned x=0;x<3;++x)for(unsigned b=0;b<2;++b)
    ++counts[(policy==mutation_record_root_policy::include_ua?ua[u]:0)+a[x]];
  const uint64_t include[]{2,4,2,4},exclude[]{4,8,0,0};
  for(unsigned i=0;i<4;++i)CHECK(counts[i]==(policy==mutation_record_root_policy::include_ua?include[i]:exclude[i]));
}
void power_graph(graph& g,memory_budget& source,uint64_t choices,error& e) {
  const auto first_leaf=2+2*choices;
  CHECK(g.initialize({.nodes=2+3*choices,.edges=1+4*choices,.mutations=1,.alleles=1,
    .strings=3+3*choices,.samples=choices},options(source),e));payload(g,choices,first_leaf);uint64_t at{};
  edge_to(g,at,0,1,0,0,1);
  for(uint64_t i=0;i<choices;++i){edge_to(g,at,1,2+2*i,i,1);edge_to(g,at,1,3+2*i,i,1);}
  for(uint64_t i=0;i<choices;++i){edge_to(g,at,2+2*i,first_leaf+i,0,1);edge_to(g,at,3+2*i,first_leaf+i,0,1);}
  CHECK(at==g.edges.size()&&finalize_graph(g,options(source),e));
}
// Same64-leaf set: chooser selects2^64 binary completions or one fixed tree.
// The single record penalty is BELOW UA and makes the wide branch nonoptimal.
void excluded_graph(graph& g,memory_budget& source,bool maximum,error& e) {
  CHECK(g.initialize({.nodes=197,.edges=324,.mutations=1,.alleles=1,
    .strings=195,.samples=64},options(source),e));payload(g,64,133);uint64_t at{};
  edge_to(g,at,0,1,0,1);edge_to(g,at,1,2,0,1);
  edge_to(g,at,2,3,0,maximum?1:0,maximum?0:1);
  edge_to(g,at,2,4,0,maximum?0:1,maximum?1:0);
  for(uint64_t i=0;i<64;++i){edge_to(g,at,3,5+2*i,i,1);edge_to(g,at,3,6+2*i,i,1);
    edge_to(g,at,4,133+i,i,1);edge_to(g,at,5+2*i,133+i,0,1);edge_to(g,at,6+2*i,133+i,0,1);}
  CHECK(at==g.edges.size()&&finalize_graph(g,options(source),e));
}
void prepare(mutation_record_plan& p,const graph& g,memory_budget& prep,
  mutation_record_objective objective,mutation_record_root_policy policy,error& e) {
  mutation_record_report r{};CHECK(p.initialize(g,options(prep),objective,policy,
    minimum_sampling_policy::local_edges,tree_count_scope::none,r,e));
  CHECK(p.usable()&&p.source()==&g&&p.memory()==&prep&&p.objective()==objective&&p.root_policy()==policy&&
    p.sampling_policy()==minimum_sampling_policy::local_edges&&p.count_scope()==tree_count_scope::none);
}
dag_exact_count_report success(const mutation_record_plan& p,const graph& g,memory_budget& query,
  dag_exact_count& out,dag_exact_count_limits cap,const uint32_t* expected,size_t width,uint64_t cost,error& e) {
  fresh(out);const auto q=observe(query);dag_exact_count_report r{};
  CHECK(invoke(p,options(query),cap,out,r,e));words(out,expected,width);
  CHECK(r.attempted&&r.complete&&!r.cancelled&&r.problem==errc::none&&r.optimal_records&&
    r.maximum_records==(p.objective()==mutation_record_objective::maximum)&&
    r.exclude_ua_cost==(p.root_policy()==mutation_record_root_policy::exclude_ua)&&r.optimal_record_cost==cost&&
    p.optimal_mutations()==cost&&r.source_nodes==g.nodes.size()&&r.source_edges==g.edges.size()&&
    r.max_work==cap.max_work&&r.max_count_limbs==cap.max_count_limbs&&r.result_limbs==width&&r.work_units);
  work(r);CHECK(query.tracked_copy_bytes()-q.copies==r.copied_bytes&&query.current()>q.current&&!query.scratch_current());
  return r;
}
void failure(const mutation_record_plan& p,memory_budget& query,dag_exact_count_limits cap,error& e,
  errc wanted=errc::resource_limit,bool cancel=false) {
  CHECK(!query.current()&&!query.scratch_current());const auto q=observe(query);
  dag_exact_count out;dag_exact_count_report r{};ogi::stop_source stop;if(cancel)CHECK(stop.request_stop());
  CHECK(!invoke(p,options(query),cap,out,r,e,stop.get_token()));fresh(out);
  CHECK(r.attempted&&!r.complete&&r.cancelled==cancel&&e.code!=errc::none&&r.problem==e.code);
  if(!cancel)CHECK(e.code==wanted);
  work(r);CHECK(query.tracked_copy_bytes()-q.copies==r.copied_bytes&&!query.current()&&!query.scratch_current());
}
void reject(const mutation_record_plan& p,const load_options& q,dag_exact_count_limits cap,error& e,errc wanted=errc::invalid_graph) {
  dag_exact_count out;dag_exact_count_report r{};r.source_nodes=91;r.copied_bytes=77;
  unsigned char saved[sizeof r];memcpy(saved,&r,sizeof r);
  CHECK(!invoke(p,q,cap,out,r,e)&&e.code==wanted&&!memcmp(saved,&r,sizeof r));fresh(out);
}
void guards(mutation_record_plan& p,graph& g,memory_budget& source,memory_budget& prep,
  memory_budget& query,memory_budget& audit,error& e) {
  stage="public_admission_and_failure_prefixes";const auto q=observe(query);mutation_record_plan unready;
  reject(unready,options(query),generous,e);reject(p,options(source),generous,e);reject(p,options(prep),generous,e);
  auto missing=options(query);missing.memory=nullptr;reject(p,missing,generous,e);
  reject(p,options(query),{0,16},e);reject(p,options(query),{work_cap,0},e);
  reject(p,options(query),{work_cap,__UINT64_MAX__},e,errc::overflow);CHECK(observe(query)==q);
  failure(p,query,{1,16},e);{memory_budget tiny{1};failure(p,tiny,generous,e);}
  failure(p,query,generous,e,errc::resource_limit,true);
  stage="stale_relevant_cost_is_not_a_fresh_source";
  const auto old=g.edges[4];g.edges[4].mutation_count=1; // Allocated record; node3 min changes0->1.
  {frozen_source bad{g,audit,e};failure(p,query,generous,e,errc::invalid_graph);bad.unchanged(g);}
  g.edges[4]=old;
  stage="allocated_topological_span_with_duplicate_entry";
  const auto top=g.topological[1];g.topological[1]=g.topological[0];
  {frozen_source bad{g,audit,e};failure(p,query,generous,e,errc::invalid_graph);bad.unchanged(g);}
  g.topological[1]=top;
}
void tiny_literals() {
  for(auto policy:policies)for(auto objective:objectives) {
    stage="literal_enumeration_before_producer_crosschecks";
    memory_budget source{64*mib},prep{32*mib},query{64*mib},audit{32*mib},legacy{32*mib},trim_memory{64*mib},verify{32*mib};error e{};
    {
      graph g;tiny_graph(g,source,e);uint64_t histogram[4]{};literal_histogram(policy,histogram);
      uint64_t cost=objective==mutation_record_objective::minimum?0:policy==mutation_record_root_policy::include_ua?3:1;
      const uint32_t literal[]{uint32_t(histogram[cost])};
      CHECK(literal[0]==(policy==mutation_record_root_policy::include_ua?
        (objective==mutation_record_objective::minimum?2u:4u):(objective==mutation_record_objective::minimum?4u:8u)));
      mutation_record_plan p;prepare(p,g,prep,objective,policy,e);
      // Snapshot only after successful preparation's legitimate validation allocations.
      frozen_source frozen{g,audit,e};const auto sm=observe(source);plan_guard pg{p,prep};
      {dag_exact_count out;success(p,g,query,out,{work_cap,1},literal,1,cost,e);
        dag_exact_count_report r{};r.result_limbs=93;unsigned char saved[sizeof r];memcpy(saved,&r,sizeof r);const auto q=observe(query);
        CHECK(!invoke(p,options(query),generous,out,r,e)&&e.code==errc::invalid_graph&&
          !memcmp(saved,&r,sizeof r)&&observe(query)==q);words(out,literal,1);}
      stage="held_counted_plan_trim_ALL_and_histogram_after_literal_truth";
      {mutation_record_plan counted;mutation_record_report r{};++legacy_plans;
        CHECK(counted.initialize(g,options(legacy),objective,policy,minimum_sampling_policy::full_optimal_trees,
          tree_count_scope::optimal,r,e)&&counted.optimal_trees()==literal[0]);}
      {graph trimmed;minimum_trim_report r{};minimum_trim_validation_report proof{};
        CHECK(p.trim(trimmed,options(trim_memory),r,e)&&p.verify_trim(trimmed,options(verify),proof,e));
        dag_exact_count all;dag_exact_count_report ar{};++all_calls;
        CHECK(count_dag_completions_exact(trimmed,options(query),{work_cap,1},all,ar,e));words(all,literal,1);
        CHECK(!ar.optimal_records&&!ar.maximum_records&&!ar.exclude_ua_cost&&!ar.optimal_record_cost);work(ar);}
      {record_exact_histogram h;record_exact_histogram_report r{};++histogram_calls;
        CHECK(p.score_histogram_exact(h,options(query),{4,work_cap,1},r,e));size_t row{};
        for(uint64_t score=0;score<4;++score)if(histogram[score]){CHECK(row<h.size());const auto actual=h[row++];
          CHECK(actual.score==score&&actual.multiplicity.size==1&&actual.multiplicity.data[0]==histogram[score]);}
        CHECK(row==h.size()&&h.total().size==1&&h.total().data[0]==12);}
      if(policy==mutation_record_root_policy::include_ua&&objective==mutation_record_objective::minimum)
        guards(p,g,source,prep,query,audit,e);
      frozen.unchanged(g);CHECK(observe(source)==sm);pg.unchanged(p,prep);
      CHECK(!query.current()&&!query.scratch_current()&&!legacy.current()&&!trim_memory.current()&&!verify.current());
    }
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!audit.current());
  }
}
void wide_literals() {
  struct row{uint64_t choices;const uint32_t* expected;size_t width;};
  const row rows[]{{64,power64,3},{257,power257,9}};
  for(const auto& test:rows)for(auto policy:policies)for(auto objective:objectives) {
    stage="real_optimal_power_and_normalized_limb_boundary";
    memory_budget source{64*mib},prep{32*mib},query{64*mib},audit{32*mib};error e{};
    {graph g;power_graph(g,source,test.choices,e);mutation_record_plan p;prepare(p,g,prep,objective,policy,e);
      frozen_source frozen{g,audit,e};const auto sm=observe(source);plan_guard pg{p,prep};
      {dag_exact_count out;success(p,g,query,out,{work_cap,test.width},test.expected,test.width,
        policy==mutation_record_root_policy::include_ua?1:0,e);}
      failure(p,query,{work_cap,test.width-1},e);frozen.unchanged(g);CHECK(observe(source)==sm);pg.unchanged(p,prep);}
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!query.scratch_current()&&!audit.current());
  }
}
void excluded_wide_arithmetic() {
  for(auto policy:policies)for(auto objective:objectives) {
    stage="nonoptimal_wide_branch_excluded_under_actual_one_limb_cap";
    memory_budget source{64*mib},prep{32*mib},query{64*mib},audit{32*mib};error e{};
    {graph g;const bool maximum=objective==mutation_record_objective::maximum;
      excluded_graph(g,source,maximum,e);mutation_record_plan p;prepare(p,g,prep,objective,policy,e);
      frozen_source frozen{g,audit,e};const auto sm=observe(source);plan_guard pg{p,prep};
      {dag_exact_count out;const auto r=success(p,g,query,out,{work_cap,1},one,1,maximum?1:0,e);
        CHECK(r.count_nodes<r.source_nodes&&r.validation_nodes>=r.source_nodes&&r.validation_edges>=r.source_edges);}
      // ALL needs the reachable2^64 intermediate, even though optimal count is1.
      {dag_exact_count all;dag_exact_count_report r{};++all_calls;
        CHECK(!count_dag_completions_exact(g,options(query),{work_cap,1},all,r,e)&&
          e.code==errc::resource_limit&&r.attempted&&!r.complete);fresh(all);work(r);
        CHECK(!query.current()&&!query.scratch_current());}
      frozen.unchanged(g);CHECK(observe(source)==sm);pg.unchanged(p,prep);}
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!audit.current());
  }
}
void owned_result_retirement() {
  stage="QUERY_ownership_after_SOURCE_and_PREP_retire_then_moves";
  memory_budget source{64*mib},prep{32*mib},query{64*mib};error e{};
  {dag_exact_count out;
    {graph g;power_graph(g,source,64,e);mutation_record_plan p;
      prepare(p,g,prep,mutation_record_objective::minimum,mutation_record_root_policy::include_ua,e);
      success(p,g,query,out,{work_cap,3},power64,3,1,e);}
    CHECK(!source.current()&&!prep.current()&&query.current()>0&&!query.scratch_current());words(out,power64,3);
    const auto q=observe(query);{dag_exact_count moved{static_cast<dag_exact_count&&>(out)};
      fresh(out);words(moved,power64,3);CHECK(observe(query)==q);
      out=static_cast<dag_exact_count&&>(moved);fresh(moved);words(out,power64,3);CHECK(observe(query)==q);}
  }
  CHECK(!source.current()&&!prep.current()&&!query.current()&&!query.scratch_current());
}
} // namespace
int main() {
  tiny_literals();wide_literals();excluded_wide_arithmetic();owned_result_retirement();
  CHECK(optimal_calls==41&&all_calls==8&&histogram_calls==4&&legacy_plans==4);
  puts("literal min/MAX physical counts, UA ties, exact wide caps, excluded arithmetic and QUERY ownership: PASS");
}
