#include <ogi_phylo/record_histogram_exact.hpp>
#include <ogi/type_traits.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent external C276/App308 original. NOT COMPILED OR RUN BY AUTHOR.
// Literal physical-completion families are the count oracles. The new private
// histogram/arithmetic implementation is neither included nor used as oracle.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr record_exact_histogram_limits generous{16,200000000,16};
const char* stage="setup";
uint64_t exact_calls{},legacy_calls{};
#define CHECK(x) do { if(!(x)) { \
  fprintf(stderr,"record_histogram_exact:%d: %s stage=%s exact_calls=%llu legacy_calls=%llu\n", \
    __LINE__,#x,stage,static_cast<unsigned long long>(exact_calls), \
    static_cast<unsigned long long>(legacy_calls));abort(); \
} } while(false)

using exact_method=bool (mutation_record_plan::*)(record_exact_histogram&,
  const load_options&,record_exact_histogram_limits,record_exact_histogram_report&,
  error&,ogi::stop_token) const noexcept;
constexpr exact_method public_method=&mutation_record_plan::score_histogram_exact;
static_assert(!ogi::is_constructible_v<record_exact_histogram,const record_exact_histogram&>);
static_assert(ogi::is_constructible_v<record_exact_histogram,record_exact_histogram&&>);

constexpr uint32_t one[]{1},three[]{3};
constexpr uint32_t power63[]{0,0x80000000u};
constexpr uint32_t power64[]{0,0,1};
constexpr uint32_t power128[]{0,0,0,0,1};
constexpr uint32_t power257[]{0,0,0,0,0,0,0,0,2};
constexpr uint32_t plus64[]{1,0,1};
constexpr uint32_t square64[]{1,0,2,0,1};
struct expected_row {uint64_t score{};const uint32_t* words{};size_t size{};};

load_options options(memory_budget& memory) {
  return {.memory=&memory,.max_nodes=4096,.max_edges=16384};
}
struct ledger {
  uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};
  friend bool operator==(const ledger&,const ledger&)=default;
};
ledger observe(const memory_budget& memory) {
  return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),
    memory.scratch_current(),memory.scratch_peak()};
}
void empty_result(const record_exact_histogram& out) {
  CHECK(out.fresh()&&!out.ready()&&!out.size()&&!out.total().size&&!out.total().data);
}
void words(record_exact_count_view actual,const uint32_t* expected,size_t count) {
  CHECK(actual.size==count);
  if(count)CHECK(actual.data&&actual.data[count-1]!=0&&expected[count-1]!=0);
  for(size_t i=0;i<count;++i)CHECK(actual.data[i]==expected[i]);
}
void result_is(const record_exact_histogram& out,const expected_row* rows,size_t count,
    const uint32_t* total,size_t total_size) {
  CHECK(out.ready()&&!out.fresh()&&out.size()==count);
  for(size_t i=0;i<count;++i) {
    const auto row=out[i];CHECK(row.score==rows[i].score);
    if(i)CHECK(out[i-1].score<row.score);
    words(row.multiplicity,rows[i].words,rows[i].size);
  }
  words(out.total(),total,total_size);
}
void report_work(const record_exact_histogram_report& r) {
  const uint64_t phases[]{r.dp_nodes,r.dp_clades,r.edge_visits,r.coefficient_visits,
    r.coefficient_products,r.key_comparisons,r.row_moves,r.count_limb_work};
  uint64_t sum{};
  for(uint64_t phase:phases)CHECK(checked_add(sum,phase,sum));
  CHECK(r.work_units==sum&&r.work_units<=r.max_work);
  CHECK(r.count_limb_products<=r.count_limb_work&&r.count_limb_copies<=r.count_limb_work&&
    r.count_limb_zeroes<=r.count_limb_work&&r.count_limb_normalizations<=r.count_limb_work&&
    r.growth_copied_bytes<=r.copied_bytes);
}
bool invoke(const mutation_record_plan& plan,record_exact_histogram& out,
    const load_options& query,record_exact_histogram_limits cap,
    record_exact_histogram_report& report,error& e,ogi::stop_token stop={}) {
  ++exact_calls;return (plan.*public_method)(out,query,cap,report,e,stop);
}

// Snapshot public immutable graph payload/metadata, not private chain layout.
struct frozen_source {
  buffer<uint8_t> bytes;
  explicit frozen_source(const graph& g,memory_budget& audit,error& e):bytes{audit} {
    uint64_t count{};
    const auto add=[&](uint64_t n,uint64_t width) {uint64_t part{};CHECK(checked_mul(n,width,part)&&checked_add(count,part,count));};
    add(g.nodes.size(),sizeof(node));add(g.edges.size(),sizeof(edge));
    add(g.mutations.size(),sizeof(mutation));add(g.alleles.size(),sizeof(int32_t));
    add(g.strings.size(),sizeof(uint8_t));add(g.samples.size(),sizeof(text_ref));
    add(g.annotations.size(),sizeof(text_ref));add(g.outgoing.size(),sizeof(uint64_t));
    add(g.incoming.size(),sizeof(uint64_t));add(g.topological.size(),sizeof(uint64_t));
    add(1,sizeof(g.root)+sizeof(g.finalized)+sizeof(g.plan)+sizeof(g.metrics)+
      sizeof(g.reference_id)+sizeof(g.reference_sequence)+sizeof(g.newick)+sizeof(g.format)+
      sizeof(g.genome_storage.metrics()));
    CHECK(count<=__SIZE_MAX__&&bytes.resize(size_t(count),e));
    bool equal=true;transfer(g,false,equal);CHECK(equal);
  }
  template<class T> void item(const T& value,size_t& at,bool compare,bool& equal) {
    CHECK(at<=bytes.size()&&sizeof(T)<=bytes.size()-at);
    if(compare)equal=equal&&!memcmp(bytes.data()+at,&value,sizeof(T));
    else memcpy(bytes.data()+at,&value,sizeof(T));
    at+=sizeof(T);
  }
  template<class T> void items(const table<T>& values,size_t& at,bool compare,bool& equal) {
    for(uint64_t i=0;i<values.size();++i)item(values[i],at,compare,equal);
  }
  void transfer(const graph& g,bool compare,bool& equal) {
    size_t at{};
    items(g.nodes,at,compare,equal);items(g.edges,at,compare,equal);
    items(g.mutations,at,compare,equal);items(g.alleles,at,compare,equal);
    items(g.strings,at,compare,equal);items(g.samples,at,compare,equal);
    items(g.annotations,at,compare,equal);items(g.outgoing,at,compare,equal);
    items(g.incoming,at,compare,equal);items(g.topological,at,compare,equal);
    item(g.root,at,compare,equal);item(g.finalized,at,compare,equal);
    item(g.plan,at,compare,equal);item(g.metrics,at,compare,equal);
    item(g.reference_id,at,compare,equal);item(g.reference_sequence,at,compare,equal);
    item(g.newick,at,compare,equal);item(g.format,at,compare,equal);
    item(g.genome_storage.metrics(),at,compare,equal);CHECK(at==bytes.size());
  }
  void unchanged(const graph& g) {bool equal=true;transfer(g,true,equal);CHECK(equal);}
};

void common_payload(graph& g,uint64_t leaves,uint64_t first_leaf) {
  CHECK(leaves<676);g.strings[0]=g.strings[1]=g.strings[2]='A';
  g.reference_sequence={0,3};
  for(uint64_t i=0;i<leaves;++i) {
    const uint64_t at=3+3*i;g.strings[at]='L';
    g.strings[at+1]=uint8_t('A'+i/26);g.strings[at+2]=uint8_t('A'+i%26);
    g.samples[i]={at,3};auto& leaf=g.nodes[first_leaf+i];
    leaf.compat_sample_present=true;leaf.compat_sample=g.samples[i];
    leaf.samples_begin=i;leaf.sample_count=1;
  }
  for(uint64_t i=0;i<g.nodes.size();++i)g.nodes[i].source_id=int64_t(1000+i);
  for(uint64_t i=0;i<g.mutations.size();++i) {
    g.mutations[i]={.position=1,.parent=0,.reference=0,.has_reference=true,
      .alleles_begin=i,.allele_count=1};g.alleles[i]=0;
  }
}
void add_edge(graph& g,uint64_t& used,uint64_t parent,uint64_t child,uint64_t clade,
    uint64_t mutation_begin,uint64_t mutation_count=0) {
  CHECK(used<g.edges.size());const uint64_t i=used++;
  g.edges[i]={.source_id=int64_t(2000+i),.parent=parent,.child=child,.clade=clade,
    .mutation_begin=mutation_begin,.mutation_count=mutation_count,.weight=0};
}

// Each independent named-leaf clade has exactly two distinct unary paths.
// Physical completions multiply to2^choices, irrespective of equal topologies.
void power_family(graph& g,memory_budget& source,uint64_t choices,error& e) {
  const uint64_t leaf=2+2*choices;
  CHECK(g.initialize({.nodes=2+3*choices,.edges=1+4*choices,.mutations=1,.alleles=1,
    .strings=3+3*choices,.samples=choices},options(source),e));
  common_payload(g,choices,leaf);uint64_t edge{};
  add_edge(g,edge,0,1,0,0,1);
  for(uint64_t i=0;i<choices;++i) {
    add_edge(g,edge,1,2+2*i,i,1);add_edge(g,edge,1,3+2*i,i,1);
  }
  for(uint64_t i=0;i<choices;++i) {
    add_edge(g,edge,2+2*i,leaf+i,0,1);add_edge(g,edge,3+2*i,leaf+i,0,1);
  }
  CHECK(edge==g.edges.size()&&finalize_graph(g,options(source),e));
}

// In each group an OR selects either64 binary clades or one deterministic
// completion of the SAME leaf set. Independent groups multiply(2^64+1).
void sum_product_family(graph& g,memory_budget& source,unsigned groups,error& e) {
  constexpr uint64_t choices=64,per_group=195;
  const uint64_t first_leaf=2+groups*(3+2*choices),leaves=groups*choices;
  CHECK(groups==1||groups==2);
  CHECK(g.initialize({.nodes=2+groups*per_group,.edges=1+groups*323,
    .mutations=1,.alleles=1,.strings=3+3*leaves,.samples=leaves},options(source),e));
  common_payload(g,leaves,first_leaf);uint64_t edge{};
  add_edge(g,edge,0,1,0,0,1);
  for(unsigned group=0;group<groups;++group) {
    const uint64_t chooser=2+group*(3+2*choices),many=chooser+1,single=chooser+2,pairs=chooser+3;
    const uint64_t leaf=first_leaf+group*choices;
    add_edge(g,edge,1,chooser,group,1);add_edge(g,edge,chooser,many,0,1);
    add_edge(g,edge,chooser,single,0,1);
    for(uint64_t i=0;i<choices;++i) {
      add_edge(g,edge,many,pairs+2*i,i,1);add_edge(g,edge,many,pairs+2*i+1,i,1);
      add_edge(g,edge,single,leaf+i,i,1);
      add_edge(g,edge,pairs+2*i,leaf+i,0,1);add_edge(g,edge,pairs+2*i+1,leaf+i,0,1);
    }
  }
  CHECK(edge==g.edges.size()&&finalize_graph(g,options(source),e));
}

// Include-UA gives two coefficients2^63 at scores0/1, but TOTAL is2^64.
// Excluding UA merges them into the single2^64 coefficient at score0.
void total_family(graph& g,memory_budget& source,error& e) {
  constexpr uint64_t choices=63,leaf=4+2*choices;
  CHECK(g.initialize({.nodes=4+3*choices,.edges=4+4*choices,.mutations=1,.alleles=1,
    .strings=3+3*choices,.samples=choices},options(source),e));
  common_payload(g,choices,leaf);uint64_t edge{};
  add_edge(g,edge,0,1,0,0);add_edge(g,edge,0,2,0,0,1);
  add_edge(g,edge,1,3,0,1);add_edge(g,edge,2,3,0,1);
  for(uint64_t i=0;i<choices;++i) {
    add_edge(g,edge,3,4+2*i,i,1);add_edge(g,edge,3,5+2*i,i,1);
  }
  for(uint64_t i=0;i<choices;++i) {
    add_edge(g,edge,4+2*i,leaf+i,0,1);add_edge(g,edge,5+2*i,leaf+i,0,1);
  }
  CHECK(edge==g.edges.size()&&finalize_graph(g,options(source),e));
}
void small_family(graph& g,memory_budget& source,error& e) {
  CHECK(g.initialize({.nodes=5,.edges=6,.mutations=5,.alleles=5,.strings=6,.samples=1},options(source),e));
  common_payload(g,1,4);uint64_t edge{};
  // Source order3,0,2 is deliberately different from sorted output0,2,3.
  add_edge(g,edge,0,1,0,0,3);add_edge(g,edge,0,2,0,3);add_edge(g,edge,0,3,0,3,2);
  for(uint64_t parent=1;parent<=3;++parent)add_edge(g,edge,parent,4,0,5);
  CHECK(edge==g.edges.size()&&finalize_graph(g,options(source),e));
}
void prepare(mutation_record_plan& plan,const graph& g,memory_budget& memory,
    mutation_record_root_policy policy,error& e,
    mutation_record_objective objective=mutation_record_objective::minimum) {
  mutation_record_report report{};
  CHECK(plan.initialize(g,options(memory),objective,policy,
    minimum_sampling_policy::local_edges,tree_count_scope::none,report,e));
  CHECK(plan.usable()&&plan.source()==&g&&plan.memory()==&memory&&
    plan.sampling_policy()==minimum_sampling_policy::local_edges&&
    plan.count_scope()==tree_count_scope::none&&plan.root_policy()==policy&&plan.objective()==objective);
}
void success(const mutation_record_plan& plan,const graph& g,memory_budget& query,
    record_exact_histogram& out,record_exact_histogram_limits cap,
    const expected_row* rows,size_t count,const uint32_t* total,size_t total_size,error& e) {
  empty_result(out);const auto before=observe(query);record_exact_histogram_report r{};
  CHECK(invoke(plan,out,options(query),cap,r,e));
  result_is(out,rows,count,total,total_size);
  CHECK(r.attempted&&r.complete&&!r.cancelled&&r.problem==errc::none&&
    r.root_policy==plan.root_policy()&&r.max_support==cap.max_support&&r.max_work==cap.max_work&&
    r.max_count_limbs==cap.max_count_limbs&&r.source_nodes==g.nodes.size()&&
    r.source_edges==g.edges.size()&&r.support==count&&r.total_count_limbs==total_size&&
    r.minimum_score==rows[0].score&&r.maximum_score==rows[count-1].score);
  report_work(r);CHECK(r.work_units>0&&query.tracked_copy_bytes()-before.copies==r.copied_bytes&&
    query.current()>before.current&&!query.scratch_current());
}
void failure(const mutation_record_plan& plan,memory_budget& query,
    record_exact_histogram_limits cap,error& e,bool cancel=false) {
  CHECK(!query.current()&&!query.scratch_current());
  record_exact_histogram out;record_exact_histogram_report r{};const auto before=observe(query);
  ogi::stop_source stop;if(cancel)CHECK(stop.request_stop());
  CHECK(!invoke(plan,out,options(query),cap,r,e,stop.get_token()));
  empty_result(out);CHECK(r.attempted&&!r.complete&&r.cancelled==cancel&&
    e.code!=errc::none&&r.problem==e.code);
  if(!cancel)CHECK(e.code==errc::resource_limit);
  report_work(r);CHECK(query.tracked_copy_bytes()-before.copies==r.copied_bytes&&
    !query.current()&&!query.scratch_current());
}

void wide_literals_and_exact_widths() {
  stage="literal_powers_and_width_boundaries";
  struct power_case {uint64_t exponent;const uint32_t* words;size_t count;};
  const power_case powers[]{{64,power64,3},{128,power128,5},{257,power257,9}};
  const mutation_record_root_policy policies[]{mutation_record_root_policy::include_ua,mutation_record_root_policy::exclude_ua};
  for(const auto& test:powers)for(auto policy:policies) {
    memory_budget source{64*mib},prep{32*mib},query{64*mib},audit{32*mib};error e{};
    {
      graph g;power_family(g,source,test.exponent,e);mutation_record_plan plan;prepare(plan,g,prep,policy,e);
      frozen_source frozen{g,audit,e};const auto sm=observe(source),pm=observe(prep);
      const expected_row row{policy==mutation_record_root_policy::include_ua?1u:0u,test.words,test.count};
      {record_exact_histogram out;success(plan,g,query,out,{1,generous.max_work,test.count},&row,1,test.words,test.count,e);}
      CHECK(!query.current());failure(plan,query,{1,generous.max_work,test.count-1},e);
      frozen.unchanged(g);CHECK(observe(source)==sm&&observe(prep)==pm&&plan.usable());
    }
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!audit.current());
  }
  stage="literal_addition_and_nontrivial_multiword_product";
  for(unsigned groups=1;groups<=2;++groups)for(auto policy:policies) {
    memory_budget source{64*mib},prep{32*mib},query{64*mib},audit{32*mib};error e{};
    {
      graph g;sum_product_family(g,source,groups,e);mutation_record_plan plan;prepare(plan,g,prep,policy,e);
      frozen_source frozen{g,audit,e};const auto sm=observe(source),pm=observe(prep);
      const uint32_t* literal=groups==1?plus64:square64;const size_t width=groups==1?3:5;
      const expected_row row{policy==mutation_record_root_policy::include_ua?1u:0u,literal,width};
      {record_exact_histogram out;success(plan,g,query,out,{1,generous.max_work,width},&row,1,literal,width,e);}
      failure(plan,query,{1,generous.max_work,width-1},e);
      frozen.unchanged(g);CHECK(observe(source)==sm&&observe(prep)==pm&&plan.usable());
    }
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!audit.current());
  }
  stage="normalized_TOTAL_width_is_independent_of_row_width";
  for(auto policy:policies) {
    memory_budget source{64*mib},prep{32*mib},query{64*mib},audit{32*mib};error e{};
    {
      graph g;total_family(g,source,e);mutation_record_plan plan;prepare(plan,g,prep,policy,e);
      frozen_source frozen{g,audit,e};const auto sm=observe(source),pm=observe(prep);
      const expected_row include[]{{0,power63,2},{1,power63,2}},exclude[]{{0,power64,3}};
      {record_exact_histogram out;success(plan,g,query,out,{2,generous.max_work,3},
        policy==mutation_record_root_policy::include_ua?include:exclude,
        policy==mutation_record_root_policy::include_ua?2:1,power64,3,e);}
      failure(plan,query,{2,generous.max_work,2},e);
      frozen.unchanged(g);CHECK(observe(source)==sm&&observe(prep)==pm&&plan.usable());
    }
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!audit.current());
  }
}

void admission_reject(const mutation_record_plan& plan,const load_options& query,
    record_exact_histogram_limits cap,error& e) {
  record_exact_histogram out;record_exact_histogram_report r{};
  r.support=91;r.maximum_score=23;r.copied_bytes=77;
  unsigned char saved[sizeof r]{};memcpy(saved,&r,sizeof r);
  CHECK(!invoke(plan,out,query,cap,r,e)&&e.code==errc::invalid_graph&&
    !memcmp(saved,&r,sizeof r));empty_result(out);
}
void small_parity_and_public_failures() {
  const mutation_record_root_policy policies[]{mutation_record_root_policy::include_ua,mutation_record_root_policy::exclude_ua};
  const mutation_record_objective objectives[]{mutation_record_objective::minimum,mutation_record_objective::maximum};
  for(auto policy:policies)for(auto objective:objectives) {
    stage="tiny_literal_support_and_held_legacy_parity";
    memory_budget source{64*mib},prep{32*mib},query{64*mib},legacy{32*mib},audit{32*mib};error e{};
    {
      graph g;small_family(g,source,e);mutation_record_plan plan;prepare(plan,g,prep,policy,e,objective);
      frozen_source frozen{g,audit,e};const auto sm=observe(source),pm=observe(prep);
      const expected_row include[]{{0,one,1},{2,one,1},{3,one,1}},exclude[]{{0,three,1}};
      {
        record_exact_histogram out;success(plan,g,query,out,generous,
          policy==mutation_record_root_policy::include_ua?include:exclude,
          policy==mutation_record_root_policy::include_ua?3:1,three,1,e);
        buffer<record_score_count> old;record_histogram_report old_report{};++legacy_calls;
        CHECK(plan.score_histogram(old,options(legacy),{16,generous.max_work},old_report,e)&&
          old_report.complete&&old_report.total_trees==3&&old.size()==out.size());
        for(size_t i=0;i<out.size();++i) {
          CHECK(old[i].score==out[i].score&&out[i].multiplicity.size==1&&
            old[i].multiplicity==out[i].multiplicity.data[0]);
        }
        stage="ready_result_is_not_a_fresh_output";
        record_exact_histogram_report rejected{};rejected.support=56;
        unsigned char saved[sizeof rejected]{};memcpy(saved,&rejected,sizeof rejected);
        const auto q=observe(query);
        CHECK(!invoke(plan,out,options(query),generous,rejected,e)&&e.code==errc::invalid_graph&&
          !memcmp(saved,&rejected,sizeof rejected)&&observe(query)==q);
        result_is(out,policy==mutation_record_root_policy::include_ua?include:exclude,
          policy==mutation_record_root_policy::include_ua?3:1,three,1);
      }
      CHECK(!query.current()&&!legacy.current());
      if(policy==mutation_record_root_policy::include_ua&&objective==mutation_record_objective::minimum) {
        stage="pre_admission_role_option_and_positive_limit_guards";
        const auto q=observe(query);mutation_record_plan unready;
        admission_reject(unready,options(query),generous,e);
        admission_reject(plan,options(source),generous,e);
        admission_reject(plan,options(prep),generous,e);
        auto bad=options(query);bad.workers=0;admission_reject(plan,bad,generous,e);
        bad=options(query);bad.memory=nullptr;admission_reject(plan,bad,generous,e);
        admission_reject(plan,options(query),{0,generous.max_work,16},e);
        admission_reject(plan,options(query),{16,0,16},e);
        admission_reject(plan,options(query),{16,generous.max_work,0},e);
        CHECK(observe(query)==q&&observe(source)==sm&&observe(prep)==pm);
        stage="support_work_allocation_and_already_requested_stop";
        failure(plan,query,{1,generous.max_work,16},e);
        failure(plan,query,{16,1,16},e);
        {memory_budget tiny{1};failure(plan,tiny,generous,e);}
        failure(plan,query,generous,e,true);
      }
      frozen.unchanged(g);CHECK(observe(source)==sm&&observe(prep)==pm&&plan.usable());
    }
    CHECK(!source.current()&&!prep.current()&&!query.current()&&!legacy.current()&&!audit.current());
  }
}

void owned_result_survives_SOURCE_PREP_and_moves() {
  stage="owned_wide_result_after_SOURCE_PREP_retirement";
  memory_budget query{64*mib},source{64*mib},prep{32*mib},audit{32*mib};error e{};
  {
    record_exact_histogram out;const expected_row row{1,power64,3};
    {
      graph g;power_family(g,source,64,e);mutation_record_plan plan;
      prepare(plan,g,prep,mutation_record_root_policy::include_ua,e);
      frozen_source frozen{g,audit,e};const auto sm=observe(source),pm=observe(prep);
      success(plan,g,query,out,{1,generous.max_work,3},&row,1,power64,3,e);
      frozen.unchanged(g);CHECK(observe(source)==sm&&observe(prep)==pm);
    }
    CHECK(!source.current()&&!prep.current()&&!audit.current()&&query.current()>0);
    result_is(out,&row,1,power64,3);const auto q=observe(query);
    {record_exact_histogram moved{static_cast<record_exact_histogram&&>(out)};
      empty_result(out);result_is(moved,&row,1,power64,3);CHECK(observe(query)==q);
      out=static_cast<record_exact_histogram&&>(moved);
      empty_result(moved);result_is(out,&row,1,power64,3);CHECK(observe(query)==q);
    }
  }
  CHECK(!query.current()&&!query.scratch_current());
}
} // namespace

int main() {
  wide_literals_and_exact_widths();
  small_parity_and_public_failures();
  owned_result_survives_SOURCE_PREP_and_moves();
  CHECK(exact_calls==45&&legacy_calls==4);
  puts("exact histogram literal limbs through2^257, sum/product/TOTAL bounds, public failure freshness and owned retirement: PASS");
}
