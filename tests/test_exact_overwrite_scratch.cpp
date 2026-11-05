#include <ogi_phylo/dag_count_exact.hpp>
#include <ogi_phylo/record_histogram_exact.hpp>
#include <ogi/owned_natural.hpp>
#include <ogi/coro/stop_token.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent U289 original. NOT COMPILED OR RUN BY AUTHOR.
// Only the frozen private declarations/contracts, held public interfaces and
// predecessor behavioral oracles were read; no new producer body was read.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,ample=200000000;
const char* stage="setup";
uint64_t dag_calls{},histogram_calls{};
#define CHECK(x) do { if(!(x)){fprintf(stderr,"exact_overwrite:%d %s stage=%s dag=%llu hist=%llu\n", \
  __LINE__,#x,stage,(unsigned long long)dag_calls,(unsigned long long)histogram_calls);abort();} } while(false)

struct counters {
  uint64_t work{},limbs{},products{},copies{},zeroes{},normalizations{},bytes{},growth{};
  bool cancelled{};
};
// Test-local policy adapter, not a producer declaration or arithmetic/storage implementation.
enum class meter_cause { none, work_limit, cancelled, copy_overflow, storage_limit, allocator_failure };
struct meter {
  memory_budget& memory; uint64_t maximum; counters& c; ogi::stop_token token;
  meter_cause cause{}; error* problem{};
  meter(memory_budget& m,uint64_t limit,counters& observed,ogi::stop_token t)
    :memory(m),maximum(limit),c(observed),token(t){}
  meter_cause failure()const{return cause;}
  bool stop(){if(token.stop_requested()){c.cancelled=true;cause=meter_cause::cancelled;return true;}return false;}
  bool room(uint64_t words){if(stop())return false;if(c.work>maximum||words>maximum-c.work){cause=meter_cause::work_limit;return false;}return true;}
  static void release(void* p,void* allocation)noexcept{static_cast<memory_budget*>(p)->deallocate(allocation);}
  static void* allocate(void* p,size_t bytes)noexcept{auto& m=*static_cast<meter*>(p);return m.memory.allocate(bytes,*m.problem,true);}
  static bool admit(void* p,ogi::natural_storage_event event,size_t words)noexcept{
    auto& m=*static_cast<meter*>(p);
    if(event==ogi::natural_storage_event::checkpoint)return !m.stop();
    if(event==ogi::natural_storage_event::copy){
      if(m.c.bytes>__UINT64_MAX__-4){m.cause=meter_cause::copy_overflow;return false;}
      if(!m.room(1))return false;++m.c.work;++m.c.limbs;++m.c.copies;return true;
    }
    if(!m.room(words))return false;
    if(words>(__UINT64_MAX__-m.c.bytes)/4||words>(__UINT64_MAX__-m.c.growth)/4){m.cause=meter_cause::copy_overflow;return false;}
    return true;
  }
  static void observe(void* p,ogi::natural_storage_event event,size_t words)noexcept{
    auto& m=*static_cast<meter*>(p);const uint64_t bytes=uint64_t(words)*4;
    if(event==ogi::natural_storage_event::growth){m.c.work+=words;m.c.limbs+=words;m.c.copies+=words;m.c.growth+=bytes;}
    m.c.bytes+=bytes;m.memory.note_copy(bytes);
  }
  ogi::natural_storage_call call(error& e){problem=&e;return {this,allocate,admit,observe};}
  bool result(ogi::expected<void,ogi::natural_storage_errc> value){
    if(value)return true;
    if(value.error()==ogi::natural_storage_errc::allocation_failure){CHECK(problem->code==errc::resource_limit);cause=meter_cause::allocator_failure;}
    else if(value.error()==ogi::natural_storage_errc::storage_limit)cause=meter_cause::storage_limit;
    else CHECK(value.error()==ogi::natural_storage_errc::interrupted);
    return false;
  }
  bool prepare(ogi::owned_natural_words& owner,size_t n,size_t cap,ogi::span<uint32_t>& out,error& e){return result(owner.prepare_overwrite(n,cap,out,call(e)));}
  bool reserve(ogi::owned_natural_words& owner,size_t n,size_t cap,error& e){return result(owner.reserve(n,cap,call(e)));}
  bool append(ogi::owned_natural_words& owner,ogi::span<const uint32_t> from,size_t& begin,error& e){return result(owner.append(from,begin,call(e)));}
  static bool natural_step(void* p,ogi::natural_step step)noexcept{
    auto& m=*static_cast<meter*>(p);if(!m.room(1))return false;++m.c.work;++m.c.limbs;
    if(step==ogi::natural_step::product)++m.c.products;
    if(step==ogi::natural_step::zero)++m.c.zeroes;
    if(step==ogi::natural_step::normalization)++m.c.normalizations;return true;
  }
};
ogi::natural_storage_release release_for(memory_budget& m){return {&m,meter::release};}

struct ledger {
  uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};
  friend bool operator==(const ledger&,const ledger&)=default;
};
ledger observe(const memory_budget& m) {return {m.current(),m.peak(),m.allocation_count(),
  m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
void literal(ogi::span<const uint32_t> actual,const uint32_t* expected,size_t count) {
  CHECK(actual.count==count&&actual.data&&count&&actual.data[count-1]);
  for(size_t i=0;i<count;++i)CHECK(actual[i]==expected[i]);
}
void poison(ogi::span<uint32_t> words) {for(size_t i=0;i<words.count;++i)words[i]=0xa5b6c7d8u;}
void no_preparation_work(const counters& c) {
  CHECK(!c.work&&!c.limbs&&!c.products&&!c.copies&&!c.zeroes&&!c.normalizations&&!c.bytes&&!c.growth);
}

void private_geometry_and_literal_kernels() {
  stage="private_growth_has_no_old_content_copy_or_value_stores";
  memory_budget memory{mib};error e{};counters c;ogi::stop_token token;
  {
    meter work{memory,1000,c,token};ogi::owned_natural_words scratch{release_for(memory)};
    uint32_t canary=7;ogi::span<uint32_t> output{&canary,1};
    CHECK(work.prepare(scratch,2,64,output,e)&&output.data==scratch.data()&&output.count==2&&scratch.capacity()==16);
    poison(output);const auto first=observe(memory);CHECK(first.allocations==1&&first.copies==0&&first.current==first.scratch);
    const auto header=first.current-16*sizeof(uint32_t);CHECK(header>0);
    CHECK(work.prepare(scratch,18,64,output,e)&&output.data==scratch.data()&&output.count==18&&scratch.capacity()==32);
    const auto grown=observe(memory);CHECK(grown.allocations==2&&!grown.copies&&grown.current==32*sizeof(uint32_t)+header&&
      grown.current==grown.scratch&&grown.peak==(16+32)*sizeof(uint32_t)+2*header&&grown.scratch_peak==grown.peak);
    no_preparation_work(c);
    // Prior contents are deliberately overwritten before every kernel; no
    // assertion reads indeterminate storage produced by prepare().
    uint32_t all[17],carry[18]{},twice[18]{};for(auto& v:all)v=0xffffffffu;
    carry[17]=1;twice[0]=0xfffffffeu;for(size_t i=1;i<17;++i)twice[i]=0xffffffffu;twice[17]=1;
    const uint32_t one[]{1},two[]{2};poison(output);
    auto value=ogi::natural_add({all,17},{one,1},output,18,{&work,meter::natural_step});
    CHECK(value&&*value==18);literal({scratch.data(),*value},carry,18);
    CHECK(c.work==19&&c.limbs==19&&!c.zeroes&&!c.products&&c.normalizations==1);
    CHECK(work.prepare(scratch,18,64,output,e));poison(output);
    value=ogi::natural_multiply({all,17},{two,1},output,18,{&work,meter::natural_step});
    CHECK(value&&*value==18);literal({scratch.data(),*value},twice,18);
    CHECK(c.work==38&&c.zeroes==0&&c.products==17&&c.normalizations==2);
    CHECK(work.prepare(scratch,18,64,output,e));poison(output);
    value=ogi::natural_multiply({all,17},{one,1},output,18,{&work,meter::natural_step});
    CHECK(value&&*value==17);literal({scratch.data(),*value},all,17);
    CHECK(c.work==58&&c.limbs==58&&c.zeroes==0&&c.products==34&&c.normalizations==4&&
      !c.copies&&!c.bytes&&!c.growth&&observe(memory)==grown);
  }
  CHECK(!memory.current()&&!memory.scratch_current());
}

void interrupted_kernels_and_preparation_failures() {
  stage="kernel_first_middle_normalization_interruptions_and_fresh_lifetimes";
  const uint64_t add_limits[]{0,9,18},multiply_limits[]{0,9,18};
  uint32_t all[17],carried[18]{},twice[18]{};for(auto& v:all)v=0xffffffffu;
  carried[17]=1;twice[0]=0xfffffffeu;for(size_t i=1;i<17;++i)twice[i]=0xffffffffu;twice[17]=1;
  const uint32_t one[]{1},two[]{2};
  for(unsigned kind=0;kind<2;++kind)for(unsigned boundary=0;boundary<3;++boundary) {
    memory_budget memory{mib};error e{};ogi::stop_token token;
    {
      ogi::owned_natural_words scratch{release_for(memory)};counters rejected;
      const auto cap=kind?multiply_limits[boundary]:add_limits[boundary];
      meter work{memory,cap,rejected,token};ogi::span<uint32_t> output;
      CHECK(work.prepare(scratch,18,64,output,e));poison(output);
      const auto value=kind?ogi::natural_multiply({all,17},{two,1},output,18,{&work,meter::natural_step})
                           :ogi::natural_add({all,17},{one,1},output,18,{&work,meter::natural_step});
      CHECK(!value&&value.error()==ogi::natural_errc::interrupted&&rejected.work==cap&&
        work.failure()==meter_cause::work_limit&&!rejected.cancelled);
      // No failed result length is consumed. A successful new preparation
      // starts fresh word lifetimes before the complete retry.
      counters accepted;meter retry{memory,1000,accepted,token};
      CHECK(retry.prepare(scratch,18,64,output,e));poison(output);
      const auto complete=kind?ogi::natural_multiply({all,17},{two,1},output,18,{&retry,meter::natural_step})
                              :ogi::natural_add({all,17},{one,1},output,18,{&retry,meter::natural_step});
      CHECK(complete&&*complete==18&&accepted.work==(kind?19u:19u));
      literal({scratch.data(),*complete},kind?twice:carried,18);
    }
    CHECK(!memory.current()&&!memory.scratch_current()&&!memory.tracked_copy_bytes());
  }
  stage="requested_stop_on_reused_capacity_and_growth_preserves_staged_span";
  memory_budget memory{mib};error e{};
  {
    counters c;ogi::stop_token token;meter first{memory,100,c,token};
    ogi::owned_natural_words scratch{release_for(memory)};ogi::span<uint32_t> prepared;
    CHECK(first.prepare(scratch,2,64,prepared,e));prepared[0]=11;prepared[1]=13;
    const auto before=observe(memory);auto* address=scratch.data();ogi::stop_source requested;
    CHECK(requested.request_stop());const auto stopped=requested.get_token();
    counters stopped_count;meter work{memory,100,stopped_count,stopped};
    uint32_t canary=19;ogi::span<uint32_t> output{&canary,1};
    CHECK(!work.prepare(scratch,2,64,output,e)&&output.data==&canary&&output.count==1&&canary==19);
    CHECK(!work.prepare(scratch,18,64,output,e)&&output.data==&canary&&output.count==1&&canary==19);
    CHECK(stopped_count.cancelled&&work.failure()==meter_cause::cancelled&&observe(memory)==before&&
      scratch.data()==address&&scratch.capacity()==16&&scratch.data()[0]==11&&scratch.data()[1]==13);
    no_preparation_work(stopped_count);
  }
  CHECK(!memory.current()&&!memory.scratch_current());
  stage="actual_growth_allocation_failure_and_capacity_failure_preserve_old_storage";
  memory_budget tight{128};
  {
    counters c;ogi::stop_token token;meter first{tight,100,c,token};
    ogi::owned_natural_words scratch{release_for(tight)};ogi::span<uint32_t> prepared;
    CHECK(first.prepare(scratch,2,64,prepared,e));prepared[0]=23;prepared[1]=29;
    const auto before=observe(tight);auto* address=scratch.data();uint32_t canary=31;
    ogi::span<uint32_t> output{&canary,1};
    CHECK(!first.prepare(scratch,18,64,output,e)&&e.code==errc::resource_limit&&
      first.failure()==meter_cause::allocator_failure&&output.data==&canary&&output.count==1);
    CHECK(observe(tight)==before&&scratch.data()==address&&scratch.capacity()==16&&
      scratch.data()[0]==23&&scratch.data()[1]==29);no_preparation_work(c);
    counters limited;meter cap{tight,100,limited,token};
    CHECK(!cap.prepare(scratch,18,17,output,e)&&cap.failure()==meter_cause::storage_limit&&
      output.data==&canary&&output.count==1&&observe(tight)==before);no_preparation_work(limited);
  }
  CHECK(!tight.current()&&!tight.scratch_current());
}

void initialized_owning_words_remain_initialized_and_copied() {
  stage="ordinary_initialized_words_and_charged_growth_copy_after_resize_adapter_retirement";
  memory_budget memory{mib};error e{};counters c;ogi::stop_token token;
  {
    meter work{memory,100,c,token};ogi::owned_natural_words owning{release_for(memory)};
    const uint32_t zeros[15]{},initial[]{5,7,11};size_t begin=777;
    // Explicit initialized setup opts out of copy metering, as former resize did.
    auto setup=work.call(e);setup.admit=nullptr;setup.observe=nullptr;
    CHECK(work.reserve(owning,3,64,e)&&owning.append({zeros,3},begin,setup)&&owning.size()==3&&begin==0);
    for(size_t i=0;i<3;++i)CHECK(!owning.view()[i]);
    CHECK(owning.assign({initial,3},64,setup));
    CHECK(work.reserve(owning,18,64,e)&&owning.append({zeros,15},begin,setup)&&owning.size()==18&&begin==3&&owning.view()[0]==5&&owning.view()[1]==7&&owning.view()[2]==11);
    for(size_t i=3;i<18;++i)CHECK(!owning.view()[i]);
    CHECK(c.work==3&&c.limbs==3&&c.zeroes==0&&c.copies==3&&c.bytes==12&&c.growth==12&&
      !c.products&&!c.normalizations&&memory.tracked_copy_bytes()==12);
  }
  CHECK(!memory.current()&&!memory.scratch_current());
}

load_options options(memory_budget& m) {return {.memory=&m,.max_nodes=4096,.max_edges=16384};}
// Exact mathematical count: two disjoint named-leaf groups. Each group chooses
// 256 binary physical paths OR one deterministic path, hence (2^256+1)^2.
// The count has17 words, with literal nonzero words at0,8,16:1,2,1.
void wide_graph(graph& g,memory_budget& source,error& e) {
  constexpr uint64_t choices=256,groups=2,leaves=choices*groups,first_leaf=2+groups*(3+2*choices);
  CHECK(g.initialize({.nodes=2+groups*(3+3*choices),.edges=1+groups*(3+5*choices),
    .strings=3+3*leaves,.samples=leaves},options(source),e));
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  for(uint64_t i=0;i<leaves;++i) {
    const auto offset=3+3*i;g.strings[offset]='L';g.strings[offset+1]=uint8_t('A'+i/26);
    g.strings[offset+2]=uint8_t('A'+i%26);g.samples[i]={offset,3};auto& leaf=g.nodes[first_leaf+i];
    leaf.compat_sample_present=true;leaf.compat_sample=g.samples[i];leaf.samples_begin=i;leaf.sample_count=1;
  }
  for(uint64_t i=0;i<g.nodes.size();++i)g.nodes[i].source_id=int64_t(1000+i);
  uint64_t used{};const auto edge_to=[&](uint64_t parent,uint64_t child,uint64_t clade) {
    CHECK(used<g.edges.size());const auto at=used++;
    g.edges[at]={.source_id=int64_t(2000+at),.parent=parent,.child=child,.clade=clade,.weight=0};
  };
  edge_to(0,1,0);
  for(uint64_t group=0;group<groups;++group) {
    const auto chooser=2+group*(3+2*choices),many=chooser+1,single=chooser+2,pairs=chooser+3,leaf=first_leaf+group*choices;
    edge_to(1,chooser,group);edge_to(chooser,many,0);edge_to(chooser,single,0);
    for(uint64_t i=0;i<choices;++i) {
      edge_to(many,pairs+2*i,i);edge_to(many,pairs+2*i+1,i);edge_to(single,leaf+i,i);
      edge_to(pairs+2*i,leaf+i,0);edge_to(pairs+2*i+1,leaf+i,0);
    }
  }
  CHECK(used==g.edges.size()&&finalize_graph(g,options(source),e));
}
struct frozen_source {
  buffer<uint8_t> bytes;
  template<class F> static void visit(const graph& g,F&& f) {
    const auto table_items=[&](const auto& table){for(uint64_t i=0;i<table.size();++i)f(table[i]);};
    table_items(g.nodes);table_items(g.edges);table_items(g.mutations);table_items(g.alleles);
    table_items(g.strings);table_items(g.samples);table_items(g.annotations);table_items(g.outgoing);
    table_items(g.incoming);table_items(g.topological);f(g.root);f(g.finalized);f(g.plan);f(g.metrics);
    f(g.pool.metrics);f(g.memory);f(g.reference_id);f(g.reference_sequence);f(g.newick);f(g.format);f(g.genome_storage.metrics());
  }
  frozen_source(const graph& g,memory_budget& audit,error& e):bytes{audit} {
    uint64_t total{};visit(g,[&](const auto& value){CHECK(checked_add(total,sizeof value,total));});
    CHECK(total<=__SIZE_MAX__&&bytes.resize(size_t(total),e));size_t at{};
    visit(g,[&](const auto& value){memcpy(bytes.data()+at,&value,sizeof value);at+=sizeof value;});CHECK(at==bytes.size());
  }
  void unchanged(const graph& g) const {
    size_t at{};visit(g,[&](const auto& value){CHECK(at<=bytes.size()&&sizeof value<=bytes.size()-at&&
      !memcmp(bytes.data()+at,&value,sizeof value));at+=sizeof value;});CHECK(at==bytes.size());
  }
};
void expected_wide(ogi::span<const uint32_t> value) {
  CHECK(value.count==17&&value.data);
  for(size_t i=0;i<17;++i)CHECK(value[i]==(i==0||i==16?1u:i==8?2u:0u));
}
void expected_wide(const record_exact_histogram& out) {
  CHECK(out.ready()&&!out.fresh()&&out.size()==1&&out[0].score==0);
  const auto row=out[0].multiplicity,total=out.total();expected_wide({row.data,row.size});expected_wide({total.data,total.size});
}
void report_work(const dag_exact_count_report& r) {
  CHECK(r.work_units==r.index_work+r.validation_nodes+r.validation_edges+r.mark_nodes+r.mark_edges+
    r.count_nodes+r.count_clades+r.count_edges+r.row_moves+r.count_limb_work&&r.work_units<=r.max_work&&
    r.count_limb_products<=r.count_limb_work&&r.count_limb_copies<=r.count_limb_work&&
    r.count_limb_zeroes<=r.count_limb_work&&r.count_limb_normalizations<=r.count_limb_work&&r.growth_copied_bytes<=r.copied_bytes);
}
void report_work(const record_exact_histogram_report& r) {
  CHECK(r.work_units==r.dp_nodes+r.dp_clades+r.edge_visits+r.coefficient_visits+r.coefficient_products+
    r.key_comparisons+r.row_moves+r.count_limb_work&&r.work_units<=r.max_work&&
    r.count_limb_products<=r.count_limb_work&&r.count_limb_copies<=r.count_limb_work&&
    r.count_limb_zeroes<=r.count_limb_work&&r.count_limb_normalizations<=r.count_limb_work&&r.growth_copied_bytes<=r.copied_bytes);
}
bool dag_query(const graph& g,memory_budget& query,uint64_t work,uint64_t limbs,dag_exact_count& out,
    dag_exact_count_report& r,error& e,ogi::stop_token token={}) {
  ++dag_calls;return count_dag_completions_exact(g,options(query),{work,limbs},out,r,e,token);
}
bool histogram_query(const mutation_record_plan& plan,memory_budget& query,uint64_t work,uint64_t limbs,
    record_exact_histogram& out,record_exact_histogram_report& r,error& e,ogi::stop_token token={}) {
  ++histogram_calls;return plan.score_histogram_exact(out,options(query),{1,work,limbs},r,e,token);
}

void public_consumers_and_owned_retirement() {
  stage="both_real_public_consumers_literal17_word_growth";
  memory_budget source{64*mib},prep{32*mib},audit{32*mib},dag_owner{64*mib},hist_owner{64*mib};error e{};
  {
    dag_exact_count owned_count;record_exact_histogram owned_histogram;
    {
      graph g;wide_graph(g,source,e);mutation_record_plan plan;mutation_record_report prepared{};
      CHECK(plan.initialize(g,options(prep),mutation_record_objective::minimum,mutation_record_root_policy::include_ua,
        minimum_sampling_policy::local_edges,tree_count_scope::none,prepared,e));
      frozen_source frozen{g,audit,e};const auto source_before=observe(source),prep_before=observe(prep);
      dag_exact_count_report dr{};record_exact_histogram_report hr{};
      CHECK(dag_query(g,dag_owner,ample,17,owned_count,dr,e)&&dr.attempted&&dr.complete&&!dr.cancelled&&dr.result_limbs==17);
      CHECK(histogram_query(plan,hist_owner,ample,17,owned_histogram,hr,e)&&hr.attempted&&hr.complete&&!hr.cancelled&&
        hr.support==1&&hr.total_count_limbs==17&&hr.minimum_score==0&&hr.maximum_score==0);
      expected_wide(owned_count.value());expected_wide(owned_histogram);report_work(dr);report_work(hr);
      CHECK(dr.count_limb_products&&hr.count_limb_products&&dr.count_limb_zeroes&&hr.count_limb_zeroes&&
        dr.growth_copied_bytes&&hr.growth_copied_bytes&&dag_owner.tracked_copy_bytes()==dr.copied_bytes&&
        hist_owner.tracked_copy_bytes()==hr.copied_bytes&&!dag_owner.scratch_current()&&!hist_owner.scratch_current());
      const uint64_t exact_work[]{dr.work_units,hr.work_units};CHECK(exact_work[0]>1&&exact_work[1]>1);
      stage="exact_WORK_one_less_normalized_width_stop_and_query_bytes";
      for(unsigned api=0;api<2;++api)for(unsigned trial=0;trial<5;++trial) {
        memory_budget query{trial==4?1u:64*mib};const auto cap=trial==1?exact_work[api]-1:trial==0?exact_work[api]:ample;
        const uint64_t width=trial==2?16:17;ogi::stop_source requested;if(trial==3)CHECK(requested.request_stop());
        if(!api) {
          dag_exact_count out;dag_exact_count_report r{};const bool complete=dag_query(g,query,cap,width,out,r,e,requested.get_token());
          CHECK(complete==(trial==0)&&r.attempted&&r.complete==complete&&r.cancelled==(trial==3));report_work(r);
          if(complete){expected_wide(out.value());CHECK(r.work_units==exact_work[api]);}
          else CHECK(out.fresh()&&!out.ready()&&!out.value().data&&!out.value().count&&e.code==(trial==3?errc::unsupported:errc::resource_limit)&&r.problem==e.code);
          CHECK(query.tracked_copy_bytes()==r.copied_bytes&&!query.scratch_current());
        } else {
          record_exact_histogram out;record_exact_histogram_report r{};
          const bool complete=histogram_query(plan,query,cap,width,out,r,e,requested.get_token());
          CHECK(complete==(trial==0)&&r.attempted&&r.complete==complete&&r.cancelled==(trial==3));report_work(r);
          if(complete){expected_wide(out);CHECK(r.work_units==exact_work[api]);}
          else CHECK(out.fresh()&&!out.ready()&&!out.size()&&!out.total().data&&!out.total().size&&
            e.code==(trial==3?errc::unsupported:errc::resource_limit)&&r.problem==e.code);
          CHECK(query.tracked_copy_bytes()==r.copied_bytes&&!query.scratch_current());
        }
        CHECK(!query.current()&&!query.scratch_current());
      }
      stage="nonfresh_preadmission_preserves_published_values_reports_and_ledgers";
      const auto dc=observe(dag_owner),hc=observe(hist_owner);dr.result_limbs=123;hr.support=456;
      unsigned char saved_d[sizeof dr],saved_h[sizeof hr];memcpy(saved_d,&dr,sizeof dr);memcpy(saved_h,&hr,sizeof hr);
      CHECK(!dag_query(g,dag_owner,ample,17,owned_count,dr,e)&&e.code==errc::invalid_graph&&!memcmp(saved_d,&dr,sizeof dr));
      CHECK(!histogram_query(plan,hist_owner,ample,17,owned_histogram,hr,e)&&e.code==errc::invalid_graph&&!memcmp(saved_h,&hr,sizeof hr));
      CHECK(observe(dag_owner)==dc&&observe(hist_owner)==hc);expected_wide(owned_count.value());expected_wide(owned_histogram);
      frozen.unchanged(g);CHECK(observe(source)==source_before&&observe(prep)==prep_before&&plan.usable()&&plan.source()==&g);
      printf("public exact17 limbs: DAG_work=%llu histogram_work=%llu DAG_copy=%llu histogram_copy=%llu\n",
        (unsigned long long)exact_work[0],(unsigned long long)exact_work[1],
        (unsigned long long)dc.copies,(unsigned long long)hc.copies);
    }
    stage="both_QUERY_owned_results_after_SOURCE_PREP_retirement_and_moves";
    CHECK(!source.current()&&!prep.current()&&!audit.current());expected_wide(owned_count.value());expected_wide(owned_histogram);
    const auto dc=observe(dag_owner),hc=observe(hist_owner);
    dag_exact_count moved_count{static_cast<dag_exact_count&&>(owned_count)};
    record_exact_histogram moved_histogram{static_cast<record_exact_histogram&&>(owned_histogram)};
    CHECK(owned_count.fresh()&&owned_histogram.fresh());expected_wide(moved_count.value());expected_wide(moved_histogram);
    owned_count=static_cast<dag_exact_count&&>(moved_count);owned_histogram=static_cast<record_exact_histogram&&>(moved_histogram);
    CHECK(moved_count.fresh()&&moved_histogram.fresh()&&observe(dag_owner)==dc&&observe(hist_owner)==hc);
    expected_wide(owned_count.value());expected_wide(owned_histogram);
  }
  CHECK(!dag_owner.current()&&!hist_owner.current()&&!dag_owner.scratch_current()&&!hist_owner.scratch_current());
}
} // namespace

int main() {
  private_geometry_and_literal_kernels();interrupted_kernels_and_preparation_failures();
  initialized_owning_words_remain_initialized_and_copied();public_consumers_and_owned_retirement();
  CHECK(dag_calls==7&&histogram_calls==7);
  puts("overwrite scratch literal kernels, actual growth/stop/work failures, two public17-word counts and owned retirement: PASS");
}
