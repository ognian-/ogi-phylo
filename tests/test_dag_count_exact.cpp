#include <ogi_phylo/dag_count_exact.hpp>
#include <ogi_phylo/record_histogram_exact.hpp>
#include <ogi/type_traits.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Run4 independent external original: NOT COMPILED OR RUN BY AUTHOR.
// Ordinary public graph finalization supplies all valid count fixtures.
// Unreachable arithmetic/cost-overflow independence are SOURCE-REVIEW-ONLY:
// ROOT forbids presenting post-finalize root/payload mutations as valid graphs.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr dag_exact_count_limits limits{200000000,16};
const char* stage="setup";uint64_t count_calls{},histogram_calls{},legacy_plans{};
#define CHECK(x) do { if(!(x)) {fprintf(stderr,"dag_count_exact:%d: %s stage=%s count_calls=%llu hist_calls=%llu legacy_plans=%llu\n", \
 __LINE__,#x,stage,static_cast<unsigned long long>(count_calls), \
 static_cast<unsigned long long>(histogram_calls),static_cast<unsigned long long>(legacy_plans));abort();} } while(false)
using count_method=bool (*)(const graph&,const load_options&,dag_exact_count_limits,
  dag_exact_count&,dag_exact_count_report&,error&,ogi::stop_token) noexcept;
constexpr count_method count_exact=&count_dag_completions_exact;
static_assert(!ogi::is_constructible_v<dag_exact_count,const dag_exact_count&>);
static_assert(ogi::is_constructible_v<dag_exact_count,dag_exact_count&&>);
constexpr uint32_t one[]{1},two[]{2},three[]{3},four[]{4},six[]{6};
constexpr uint32_t power64[]{0,0,1},power128[]{0,0,0,0,1};
constexpr uint32_t power257[]{0,0,0,0,0,0,0,0,2};
load_options options(memory_budget& memory) {return {.memory=&memory,.max_nodes=4096,.max_edges=16384};}
struct ledger {
  uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};
  friend bool operator==(const ledger&,const ledger&)=default;
};
ledger observe(const memory_budget& memory) {
  return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),
    memory.scratch_current(),memory.scratch_peak()};
}
void fresh(const dag_exact_count& out) {
  CHECK(out.fresh()&&!out.ready()&&!out.value().count&&!out.value().data);
}
void value_is(const dag_exact_count& out,const uint32_t* expected,size_t size) {
  CHECK(out.ready()&&!out.fresh());const auto value=out.value();
  CHECK(value.count==size&&size&&value.data&&value.data[size-1]!=0);
  for(size_t i=0;i<size;++i)CHECK(value[i]==expected[i]);
}
void histogram_total(const record_exact_histogram& out,const uint32_t* expected,size_t size) {
  CHECK(out.ready()&&!out.fresh());const auto total=out.total();
  CHECK(total.size==size&&total.data&&total.data[size-1]!=0);
  for(size_t i=0;i<size;++i)CHECK(total.data[i]==expected[i]);
}
void work_is_actual(const dag_exact_count_report& r) {
  const uint64_t phases[]{r.index_work,r.validation_nodes,r.validation_edges,r.mark_nodes,r.mark_edges,
    r.count_nodes,r.count_clades,r.count_edges,r.row_moves,r.count_limb_work};
  uint64_t work{};for(uint64_t phase:phases)CHECK(checked_add(work,phase,work));
  CHECK(work==r.work_units&&work<=r.max_work&&r.count_limb_products<=r.count_limb_work&&
    r.count_limb_copies<=r.count_limb_work&&r.count_limb_zeroes<=r.count_limb_work&&
    r.count_limb_normalizations<=r.count_limb_work&&r.growth_copied_bytes<=r.copied_bytes);
}
bool invoke(const graph& g,const load_options& query,dag_exact_count_limits cap,
    dag_exact_count& out,dag_exact_count_report& r,error& e,ogi::stop_token stop={}) {
  ++count_calls;return count_exact(g,query,cap,out,r,e,stop);
}

// Exact snapshots cover public payload/index/metadata, not private chain layout.
struct frozen_source {
  buffer<uint8_t> bytes;
  explicit frozen_source(const graph& g,memory_budget& audit,error& e):bytes{audit} {
    uint64_t size{};
    const auto add=[&](uint64_t n,uint64_t width){uint64_t amount{};CHECK(checked_mul(n,width,amount)&&checked_add(size,amount,size));};
    add(g.nodes.size(),sizeof(node));add(g.edges.size(),sizeof(edge));
    add(g.mutations.size(),sizeof(mutation));add(g.alleles.size(),sizeof(int32_t));
    add(g.strings.size(),1);add(g.samples.size(),sizeof(text_ref));add(g.annotations.size(),sizeof(text_ref));
    add(g.outgoing.size(),sizeof(uint64_t));add(g.incoming.size(),sizeof(uint64_t));
    add(g.topological.size(),sizeof(uint64_t));
    add(1,sizeof(g.root)+sizeof(g.finalized)+sizeof(g.plan)+sizeof(g.metrics)+sizeof(g.pool.metrics)+sizeof(g.memory)+
      sizeof(g.reference_id)+sizeof(g.reference_sequence)+sizeof(g.newick)+sizeof(g.format)+
      sizeof(g.genome_storage.metrics()));
    CHECK(size<=__SIZE_MAX__&&bytes.resize(size_t(size),e));bool equal=true;transfer(g,false,equal);
  }
  template<class T> void item(const T& value,size_t& at,bool compare,bool& equal) {
    CHECK(at<=bytes.size()&&sizeof(T)<=bytes.size()-at);
    if(compare)equal=equal&&!memcmp(bytes.data()+at,&value,sizeof(T));
    else memcpy(bytes.data()+at,&value,sizeof(T));at+=sizeof(T);
  }
  template<class T> void items(const table<T>& values,size_t& at,bool compare,bool& equal) {
    for(uint64_t i=0;i<values.size();++i)item(values[i],at,compare,equal);
  }
  void transfer(const graph& g,bool compare,bool& equal) {
    size_t at{};items(g.nodes,at,compare,equal);items(g.edges,at,compare,equal);
    items(g.mutations,at,compare,equal);items(g.alleles,at,compare,equal);
    items(g.strings,at,compare,equal);items(g.samples,at,compare,equal);items(g.annotations,at,compare,equal);
    items(g.outgoing,at,compare,equal);items(g.incoming,at,compare,equal);items(g.topological,at,compare,equal);
    item(g.root,at,compare,equal);item(g.finalized,at,compare,equal);item(g.plan,at,compare,equal);
    item(g.metrics,at,compare,equal);item(g.pool.metrics,at,compare,equal);item(g.memory,at,compare,equal);
    item(g.reference_id,at,compare,equal);
    item(g.reference_sequence,at,compare,equal);item(g.newick,at,compare,equal);
    item(g.format,at,compare,equal);item(g.genome_storage.metrics(),at,compare,equal);
    CHECK(at==bytes.size());
  }
  void unchanged(const graph& g) {bool equal=true;transfer(g,true,equal);CHECK(equal);}
};
void payload(graph& g,uint64_t leaves,uint64_t first_leaf) {
  CHECK(leaves<676);g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  for(uint64_t i=0;i<leaves;++i) {
    const uint64_t at=3+3*i;g.strings[at]='L';g.strings[at+1]=uint8_t('A'+i/26);
    g.strings[at+2]=uint8_t('A'+i%26);g.samples[i]={at,3};auto& leaf=g.nodes[first_leaf+i];
    leaf.compat_sample_present=true;leaf.compat_sample=g.samples[i];leaf.samples_begin=i;leaf.sample_count=1;
  }
  for(uint64_t i=0;i<g.nodes.size();++i)g.nodes[i].source_id=int64_t(1000+i);
  for(uint64_t i=0;i<g.mutations.size();++i) {
    g.mutations[i]={.position=1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=i,.allele_count=1};
    g.alleles[i]=0;
  }
}
void edge_to(graph& g,uint64_t& used,uint64_t parent,uint64_t child,uint64_t clade,
    uint64_t mutation_begin=0,uint64_t mutation_count=0) {
  CHECK(used<g.edges.size());const auto index=used++;
  g.edges[index]={.source_id=int64_t(2000+index),.parent=parent,.child=child,.clade=clade,
    .mutation_begin=mutation_begin,.mutation_count=mutation_count,.weight=0};
}
void small_graph(graph& g,memory_budget& memory,unsigned kind,error& e) {
  if(kind==0) {
    CHECK(g.initialize({.nodes=2,.edges=1,.strings=6,.samples=1},options(memory),e));payload(g,1,1);
    uint64_t at{};edge_to(g,at,0,1,0);
  } else if(kind==1) {
    CHECK(g.initialize({.nodes=4,.edges=4,.strings=6,.samples=1},options(memory),e));payload(g,1,3);
    uint64_t at{};edge_to(g,at,0,1,0);edge_to(g,at,0,2,0);
    edge_to(g,at,1,3,0);edge_to(g,at,2,3,0);
  } else if(kind==2) {
    CHECK(g.initialize({.nodes=9,.edges=11,.strings=9,.samples=2},options(memory),e));payload(g,2,7);
    uint64_t at{};edge_to(g,at,0,1,0);
    for(uint64_t child=2;child<=3;++child){edge_to(g,at,1,child,0);edge_to(g,at,child,7,0);}
    for(uint64_t child=4;child<=6;++child){edge_to(g,at,1,child,1);edge_to(g,at,child,8,0);}
    CHECK(at==g.edges.size());
  } else {
    CHECK(kind==3&&g.initialize({.nodes=7,.edges=8,.strings=6,.samples=1},options(memory),e));payload(g,1,6);
    uint64_t at{};edge_to(g,at,0,1,0);edge_to(g,at,0,2,0);
    edge_to(g,at,1,3,0);edge_to(g,at,2,3,0);edge_to(g,at,3,4,0);
    edge_to(g,at,3,5,0);edge_to(g,at,4,6,0);edge_to(g,at,5,6,0);
  }
  CHECK(finalize_graph(g,options(memory),e));
}
void power_graph(graph& g,memory_budget& memory,uint64_t choices,error& e) {
  const uint64_t first_leaf=2+2*choices;
  CHECK(g.initialize({.nodes=2+3*choices,.edges=1+4*choices,.strings=3+3*choices,
    .samples=choices},options(memory),e));payload(g,choices,first_leaf);uint64_t at{};
  edge_to(g,at,0,1,0);
  for(uint64_t i=0;i<choices;++i){edge_to(g,at,1,2+2*i,i);edge_to(g,at,1,3+2*i,i);}
  for(uint64_t i=0;i<choices;++i){edge_to(g,at,2+2*i,first_leaf+i,0);edge_to(g,at,3+2*i,first_leaf+i,0);}
  CHECK(at==g.edges.size()&&finalize_graph(g,options(memory),e));
}
void scored_graph(graph& g,memory_budget& memory,error& e) {
  CHECK(g.initialize({.nodes=5,.edges=6,.mutations=5,.alleles=5,.strings=6,.samples=1},options(memory),e));
  payload(g,1,4);uint64_t at{};
  edge_to(g,at,0,1,0,0,3);edge_to(g,at,0,2,0,3);edge_to(g,at,0,3,0,3,2);
  for(uint64_t parent=1;parent<=3;++parent)edge_to(g,at,parent,4,0,5);
  CHECK(finalize_graph(g,options(memory),e));
}
void success(const graph& g,memory_budget& query,dag_exact_count& out,
    dag_exact_count_limits cap,const uint32_t* expected,size_t width,error& e) {
  fresh(out);const auto before=observe(query);dag_exact_count_report report{};
  CHECK(invoke(g,options(query),cap,out,report,e));value_is(out,expected,width);
  CHECK(report.attempted&&report.complete&&!report.cancelled&&report.problem==errc::none&&
    report.max_work==cap.max_work&&report.max_count_limbs==cap.max_count_limbs&&
    report.source_nodes==g.nodes.size()&&report.source_edges==g.edges.size()&&
    report.result_limbs==width&&report.work_units>0);
  work_is_actual(report);CHECK(query.tracked_copy_bytes()-before.copies==report.copied_bytes&&
    query.current()>before.current&&!query.scratch_current());
}
void failed(const graph& g,memory_budget& query,dag_exact_count_limits cap,error& e,
    errc wanted=errc::resource_limit,bool cancel=false,bool before_root=false) {
  CHECK(!query.current()&&!query.scratch_current());const auto before=observe(query);
  dag_exact_count out;dag_exact_count_report report{};ogi::stop_source stop;
  if(cancel)CHECK(stop.request_stop());
  CHECK(!invoke(g,options(query),cap,out,report,e,stop.get_token()));fresh(out);
  CHECK(report.attempted&&!report.complete&&report.cancelled==cancel&&
    e.code!=errc::none&&report.problem==e.code);
  if(!cancel)CHECK(e.code==wanted);
  work_is_actual(report);CHECK(query.tracked_copy_bytes()-before.copies==report.copied_bytes&&
    !query.current()&&!query.scratch_current());
  if(before_root)CHECK(report.count_nodes<report.source_nodes);
}
void admission(const graph& g,const load_options& query,dag_exact_count_limits cap,error& e) {
  dag_exact_count out;dag_exact_count_report r{};r.source_nodes=91;r.copied_bytes=77;
  unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);
  CHECK(!invoke(g,query,cap,out,r,e)&&e.code==errc::invalid_graph&&!memcmp(saved,&r,sizeof r));fresh(out);
}
void legacy_and_histogram_parity(const graph& g,memory_budget& prep,memory_budget& query,
    const uint32_t* expected,uint64_t expected64,error& e) {
  minimum_mutation_plan plan;minimum_mutation_report prepared{};++legacy_plans;
  CHECK(plan.initialize(g,options(prep),minimum_sampling_policy::local_edges,
    tree_count_scope::all,prepared,e)&&plan.all_trees()==expected64);
  const auto pm=observe(prep);
  {record_exact_histogram histogram;record_exact_histogram_report report{};++histogram_calls;
    CHECK(plan.score_histogram_exact(histogram,options(query),{16,limits.max_work,16},report,e));
    histogram_total(histogram,expected,1);CHECK(histogram.size()==1&&histogram[0].score==0);
  }
  CHECK(!query.current()&&observe(prep)==pm&&plan.usable());
}

void guards_on_ordinary_shared_source(graph& g,memory_budget& source,memory_budget& query,
    memory_budget& audit,error& e) {
  stage="preadmission_roles_root_and_positive_limits";
  const auto sm=observe(source),qm=observe(query);graph unready;
  admission(unready,options(query),limits,e);const auto old_root=g.root;
  g.root=g.nodes.size();admission(g,options(query),limits,e);g.root=old_root;
  admission(g,options(source),limits,e);auto missing=options(query);missing.memory=nullptr;
  admission(g,missing,limits,e);admission(g,options(query),{0,16},e);
  admission(g,options(query),{limits.max_work,0},e);
  CHECK(observe(source)==sm&&observe(query)==qm);
  stage="work_bytes_and_requested_stop_actual_prefix";
  failed(g,query,{1,16},e);{memory_budget tiny{1};failed(g,tiny,limits,e);}
  // No delayed stop, particular private prefix or local cancellation error
  // mapping is manufactured by this public report check.
  failed(g,query,limits,e,errc::resource_limit,true);
  stage="admitted_invalid_permutation_schedule_incidence_and_ranges";
  for(unsigned kind=0;kind<6;++kind) {
    const auto top0=g.topological[0],top1=g.topological[1],last=g.topological[g.topological.size()-1];
    const auto out0=g.outgoing[0],out1=g.outgoing[1];
    const auto parent=g.edges[0].parent,child=g.edges[0].child;
    const auto root_begin=g.nodes[g.root].outgoing_begin;
    if(kind==0)g.topological[1]=top0;
    if(kind==1){g.topological[0]=last;g.topological[g.topological.size()-1]=top0;}
    if(kind==2)g.outgoing[1]=out0;
    if(kind==3)g.edges[0].parent=g.nodes.size();
    if(kind==4)g.edges[0].child=g.nodes.size();
    if(kind==5)g.nodes[g.root].outgoing_begin=g.outgoing.size()+1;
    {frozen_source bad{g,audit,e};failed(g,query,limits,e,errc::invalid_graph);bad.unchanged(g);}
    g.topological[0]=top0;g.topological[1]=top1;g.topological[g.topological.size()-1]=last;
    g.outgoing[0]=out0;g.outgoing[1]=out1;g.edges[0].parent=parent;g.edges[0].child=child;
    g.nodes[g.root].outgoing_begin=root_begin;
  }
  CHECK(observe(source)==sm);
}

void small_literals_and_crosschecks() {
  const uint32_t* expected[]{one,two,six,four};const uint64_t ordinary[]{1,2,6,4};
  for(unsigned kind=0;kind<4;++kind) {
    stage="leaf_OR_AND_and_shared_occurrence_literals";
    memory_budget source{64*mib},prep{32*mib},query{64*mib},histogram_query{64*mib},audit{32*mib};error e{};
    {
      graph g;small_graph(g,source,kind,e);frozen_source frozen{g,audit,e};const auto sm=observe(source);
      {dag_exact_count out;success(g,query,out,limits,expected[kind],1,e);
        dag_exact_count_report report{};report.result_limbs=77;
        unsigned char saved[sizeof report]{};memcpy(saved,&report,sizeof report);const auto q=observe(query);
        CHECK(!invoke(g,options(query),limits,out,report,e)&&e.code==errc::invalid_graph&&
          !memcmp(saved,&report,sizeof report)&&observe(query)==q);value_is(out,expected[kind],1);
      }
      legacy_and_histogram_parity(g,prep,histogram_query,expected[kind],ordinary[kind],e);
      if(kind==3)guards_on_ordinary_shared_source(g,source,query,audit,e);
      frozen.unchanged(g);CHECK(observe(source)==sm&&!query.current()&&!histogram_query.current());
    }
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!histogram_query.current()&&!audit.current());
  }
}
void wide_reachable_intermediate_caps() {
  stage="wide_physical_counts_and_reachable_intermediate_caps";
  struct row{uint64_t choices;const uint32_t* words;size_t width;};
  const row rows[]{{64,power64,3},{128,power128,5},{257,power257,9}};
  for(const auto& row:rows) {
    memory_budget source{64*mib},query{64*mib},audit{32*mib};error e{};
    {
      graph g;power_graph(g,source,row.choices,e);frozen_source frozen{g,audit,e};const auto sm=observe(source);
      {dag_exact_count out;success(g,query,out,{limits.max_work,row.width},row.words,row.width,e);}
      // The wide node is the root's proper child, so its rejected count must
      // stop the actual count prefix before the root is counted/published.
      failed(g,query,{limits.max_work,row.width-1},e,errc::resource_limit,false,true);
      frozen.unchanged(g);CHECK(observe(source)==sm);
    }
    CHECK(!source.current()&&!query.current()&&!audit.current());
  }
}
void count_has_no_histogram_SUPPORT_filter() {
  stage="genuine_three_score_SUPPORT_independence_and_group_validation";
  memory_budget source{64*mib},prep{32*mib},query{64*mib},histogram_query{64*mib},audit{32*mib};error e{};
  {
    graph g;scored_graph(g,source,e);frozen_source frozen{g,audit,e};const auto sm=observe(source);
    {dag_exact_count out;success(g,query,out,{limits.max_work,1},three,1,e);}
    mutation_record_plan plan;minimum_mutation_report prepared{};
    CHECK(plan.initialize(g,options(prep),mutation_record_root_policy::include_ua,
      minimum_sampling_policy::local_edges,tree_count_scope::none,prepared,e));
    const auto pm=observe(prep);
    {record_exact_histogram out;record_exact_histogram_report r{};++histogram_calls;
      CHECK(!plan.score_histogram_exact(out,options(histogram_query),{1,limits.max_work,1},r,e)&&
        e.code==errc::resource_limit&&r.attempted&&!r.complete&&out.fresh()&&!histogram_query.current());
    }
    {record_exact_histogram out;record_exact_histogram_report r{};++histogram_calls;
      CHECK(plan.score_histogram_exact(out,options(histogram_query),{3,limits.max_work,1},r,e));
      histogram_total(out,three,1);CHECK(out.size()==3&&out[0].score==0&&out[1].score==2&&out[2].score==3);
    }
    CHECK(observe(prep)==pm);
    const auto middle=g.outgoing[g.nodes[g.root].outgoing_begin+1];const auto old=g.edges[middle].clade;
    g.edges[middle].clade=1; // Outgoing clades become0,1,0: a split OR group.
    {frozen_source bad{g,audit,e};failed(g,query,limits,e,errc::invalid_graph);bad.unchanged(g);}
    g.edges[middle].clade=old;frozen.unchanged(g);CHECK(observe(source)==sm);
  }
  CHECK(!source.current()&&!prep.current()&&!query.current()&&!histogram_query.current()&&!audit.current());
}
void owned_result_retirement_and_moves() {
  stage="QUERY_owned_count_after_SOURCE_retirement_and_moves";
  memory_budget source{64*mib},query{64*mib},audit{32*mib};error e{};
  {dag_exact_count out;
    {graph g;power_graph(g,source,64,e);frozen_source frozen{g,audit,e};const auto sm=observe(source);
      success(g,query,out,{limits.max_work,3},power64,3,e);frozen.unchanged(g);CHECK(observe(source)==sm);
    }
    CHECK(!source.current()&&!audit.current()&&query.current()>0);value_is(out,power64,3);
    const auto q=observe(query);
    {dag_exact_count moved{static_cast<dag_exact_count&&>(out)};
      fresh(out);value_is(moved,power64,3);CHECK(observe(query)==q);
      out=static_cast<dag_exact_count&&>(moved);fresh(moved);value_is(out,power64,3);CHECK(observe(query)==q);
    }
  }
  CHECK(!query.current()&&!query.scratch_current());
}
} // namespace

int main() {
  small_literals_and_crosschecks();wide_reachable_intermediate_caps();
  count_has_no_histogram_SUPPORT_filter();owned_result_retirement_and_moves();
  CHECK(count_calls==32&&histogram_calls==6&&legacy_plans==4);
  puts("physical DAG count literals through2^257, count-only SUPPORT independence, honest prefixes and owned retirement: PASS");
}
