#include <ogi_phylo/dag_count_exact.hpp>
#include <ogi_phylo/record_histogram_exact.hpp>
#include <ogi/owned_natural.hpp>
#include <ogi/coro/stop_token.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent U291 original, authored from frozen contracts and held fixtures.
// No new producer body/diff or native execution was used by the author.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,ample=200000000;
const char* stage="setup";
uint64_t append_calls{},dag_calls{},histogram_calls{},optimal_calls{};
#define CHECK(x) do { if(!(x)){fprintf(stderr,"exact_pool_append:%d %s stage=%s append=%llu dag=%llu hist=%llu opt=%llu\n", \
  __LINE__,#x,stage,(unsigned long long)append_calls,(unsigned long long)dag_calls, \
  (unsigned long long)histogram_calls,(unsigned long long)optimal_calls);abort();} } while(false)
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
constexpr uint32_t first_words[]{0x13579bdfu,0u,0xffffffffu};
constexpr uint32_t later_words[]{0u,1u,2u,3u,5u,8u,13u,21u,34u,55u,89u,144u,233u,377u,610u,987u,1597u};
bool append(meter& work,ogi::owned_natural_words& pool,ogi::span<const uint32_t> from,
    size_t& begin,error& e) {
  ++append_calls;return work.append(pool,from,begin,e);
}
void pool_is(const ogi::owned_natural_words& pool,size_t first,size_t later) {
  CHECK(first<=3&&later<=17&&(!later||first==3)&&pool.size()==first+later);
  for(size_t i=0;i<first;++i)CHECK(pool.view()[i]==first_words[i]);
  for(size_t i=0;i<later;++i)CHECK(pool.view()[first+i]==later_words[i]);
}
void only_copies(const counters& c,uint64_t words,uint64_t growth_bytes) {
  CHECK(c.work==words&&c.limbs==words&&c.copies==words&&c.bytes==4*words&&c.growth==growth_bytes&&
    !c.products&&!c.zeroes&&!c.normalizations);
}
void no_word_work(const counters& c) {only_copies(c,0,0);}

void literal_growth_and_nonzero_baseline() {
  stage="real_initialized_pool_3_then17_nonzero_ledger_baseline";
  memory_budget memory{mib};error e{};
  {
    buffer<uint8_t> sentinel{memory};CHECK(sentinel.resize(5,e));
    for(size_t i=0;i<5;++i)sentinel[i]=uint8_t(71+i);
    const auto base=observe(memory);const auto header=base.current-5;CHECK(header==16);
    counters c;ogi::stop_token token;
    {
      meter work{memory,23,c,token};ogi::owned_natural_words pool{release_for(memory)};size_t begin=777;
      CHECK(append(work,pool,{first_words,3},begin,e)&&begin==0&&pool.capacity()==16);
      pool_is(pool,3,0);only_copies(c,3,0);
      CHECK(memory.current()==base.current+16*4+header&&memory.scratch_current()==16*4+header);
      CHECK(append(work,pool,{later_words,17},begin,e)&&begin==3&&pool.capacity()==32);
      pool_is(pool,3,17);only_copies(c,23,12);CHECK(work.failure()==meter_cause::none);
      const auto done=observe(memory);CHECK(done.allocations==base.allocations+2&&done.copies==base.copies+92&&
        done.current==base.current+32*4+header&&done.peak==base.current+(16+32)*4+2*header&&
        done.scratch==32*4+header&&done.scratch_peak==(16+32)*4+2*header);
      // Empty success prepares the current offset but neither allocates nor
      // pads the logical range with a value or a unit of work.
      const auto before_empty=observe(memory);begin=888;
      CHECK(append(work,pool,{nullptr,0},begin,e)&&begin==20&&observe(memory)==before_empty);
      pool_is(pool,3,17);only_copies(c,23,12);
    }
    CHECK(memory.current()==base.current&&!memory.scratch_current());
    for(size_t i=0;i<5;++i)CHECK(sentinel[i]==uint8_t(71+i));
  }
  CHECK(!memory.current()&&!memory.scratch_current());
}

void every_real_work_boundary_and_initialized_retry() {
  stage="all24_WORK_limits_have_only_initialized_logical_prefixes";
  for(uint64_t cap=0;cap<=23;++cap) {
    memory_budget memory{mib};error e{};counters c;ogi::stop_token token;
    {
      meter work{memory,cap,c,token};ogi::owned_natural_words pool{release_for(memory)};size_t begin=777;
      const bool first=append(work,pool,{first_words,3},begin,e);CHECK(begin==0&&first==(cap>=3));
      bool complete{};
      if(first) {begin=888;complete=append(work,pool,{later_words,17},begin,e);CHECK(begin==3);}
      CHECK(complete==(cap==23));
      const uint64_t accepted=cap>=3&&cap<6?3:cap;
      const auto later=cap>=6?size_t(cap-6):size_t{0};
      pool_is(pool,first?3:size_t(cap),later);only_copies(c,accepted,cap>=6?12:0);
      CHECK(pool.capacity()==(cap>=6?32u:16u)&&memory.current()==(cap>=6?144u:80u)&&
        memory.peak()==(cap>=6?224u:80u)&&memory.scratch_current()==memory.current()&&
        memory.tracked_copy_bytes()==c.bytes&&!c.cancelled);
      CHECK(work.failure()==(complete?meter_cause::none:meter_cause::work_limit));
    }
    CHECK(!memory.current()&&!memory.scratch_current());
  }
  stage="fresh_work_retry_appends_only_remainder_of_initialized_prefix";
  memory_budget memory{mib};error e{};ogi::stop_token token;
  {
    ogi::owned_natural_words pool{release_for(memory)};counters prefix;meter limited{memory,10,prefix,token};size_t begin=777;
    CHECK(append(limited,pool,{first_words,3},begin,e));
    CHECK(!append(limited,pool,{later_words,17},begin,e)&&begin==3&&pool.capacity()==32);
    pool_is(pool,3,4);only_copies(prefix,10,12);const auto before=observe(memory);
    counters suffix;meter retry{memory,13,suffix,token};
    CHECK(append(retry,pool,{later_words+4,13},begin,e)&&begin==7);pool_is(pool,3,17);only_copies(suffix,13,0);
    CHECK(memory.allocation_count()==before.allocations&&memory.current()==before.current&&
      memory.peak()==before.peak&&memory.tracked_copy_bytes()==before.copies+52);
  }
  CHECK(!memory.current()&&!memory.scratch_current());
}

void actual_growth_denial_stop_and_counter_guard() {
  stage="real_growth_overlap_exact224_and_one_less223";
  const uint64_t limits[]{223,224};
  for(uint64_t bytes:limits) {
    memory_budget memory{bytes};error e{};counters c;ogi::stop_token token;
    {
      ogi::owned_natural_words pool{release_for(memory)};meter work{memory,100,c,token};size_t begin=777;
      CHECK(append(work,pool,{first_words,3},begin,e));const auto before=observe(memory);auto* pointer=pool.data();
      const bool complete=append(work,pool,{later_words,17},begin,e);CHECK(complete==(bytes==224)&&begin==3);
      if(complete){pool_is(pool,3,17);only_copies(c,23,12);CHECK(memory.current()==144&&memory.peak()==224);}
      else {pool_is(pool,3,0);only_copies(c,3,0);CHECK(pool.data()==pointer&&pool.capacity()==16&&
        observe(memory)==before&&work.failure()==meter_cause::allocator_failure&&e.code==errc::resource_limit);}
    }
    CHECK(!memory.current()&&!memory.scratch_current());
  }
  stage="requested_stop_empty_reused_and_growing_prepare_offset_without_store";
  memory_budget memory{mib};error e{};ogi::stop_token live;
  {
    ogi::owned_natural_words pool{release_for(memory)};counters initial;meter first{memory,100,initial,live};size_t begin{};
    CHECK(append(first,pool,{first_words,3},begin,e));const auto before=observe(memory);auto* pointer=pool.data();
    ogi::stop_source requested;CHECK(requested.request_stop());const auto token=requested.get_token();
    const ogi::span<const uint32_t> spans[]{{nullptr,0},{later_words,1},{later_words,17}};
    for(const auto from:spans){counters c;meter work{memory,100,c,token};begin=777;
      CHECK(!append(work,pool,from,begin,e)&&begin==3&&c.cancelled&&work.failure()==meter_cause::cancelled);
      no_word_work(c);pool_is(pool,3,0);CHECK(pool.data()==pointer&&pool.capacity()==16&&observe(memory)==before);}
    // The existing copy-byte guard is tested with one REAL source word; no
    // inaccessible huge span or guessed pool capacity is manufactured.
    counters overflow;overflow.bytes=__UINT64_MAX__-3;meter guarded{memory,100,overflow,live};begin=777;
    CHECK(!append(guarded,pool,{later_words,1},begin,e)&&begin==3&&
      guarded.failure()==meter_cause::copy_overflow&&overflow.bytes==__UINT64_MAX__-3&&
      !overflow.work&&!overflow.limbs&&!overflow.copies&&!overflow.zeroes&&!overflow.growth);
    pool_is(pool,3,0);CHECK(observe(memory)==before);
  }
  CHECK(!memory.current()&&!memory.scratch_current());
  stage="empty_fresh_pool_stop_allocates_nothing";
  {
    ogi::owned_natural_words pool{release_for(memory)};ogi::stop_source requested;CHECK(requested.request_stop());const auto token=requested.get_token();
    counters c;meter work{memory,0,c,token};size_t begin=777;
    CHECK(!append(work,pool,{nullptr,0},begin,e)&&begin==0&&!pool.size()&&!pool.capacity()&&
      c.cancelled&&work.failure()==meter_cause::cancelled&&!memory.current());no_word_work(c);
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
    record_exact_histogram& out,record_exact_histogram_report& r,error& e,ogi::stop_token token={},uint64_t support=1) {
  ++histogram_calls;return plan.score_histogram_exact(out,options(query),{support,work,limbs},r,e,token);
}


bool optimal_query(const mutation_record_plan& plan,memory_budget& query,uint64_t work,uint64_t limbs,
    dag_exact_count& out,dag_exact_count_report& r,error& e,ogi::stop_token token={}) {
  ++optimal_calls;return plan.count_optimal_completions_exact(options(query),{work,limbs},out,r,e,token);
}
void small_polynomial(graph& g,memory_budget& source,error& e) {
  CHECK(g.initialize({.nodes=8,.edges=9,.mutations=2,.alleles=2,.strings=9,.samples=2},options(source),e));
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  for(uint64_t i=0;i<2;++i){const auto at=3+3*i;g.strings[at]='L';g.strings[at+1]='A';g.strings[at+2]=uint8_t('A'+i);
    g.samples[i]={at,3};auto& leaf=g.nodes[6+i];leaf.compat_sample_present=true;leaf.compat_sample=g.samples[i];leaf.samples_begin=i;leaf.sample_count=1;
    g.mutations[i]={.position=1,.parent=0,.reference=0,.has_reference=true,.alleles_begin=i,.allele_count=1};g.alleles[i]=0;}
  for(uint64_t i=0;i<8;++i)g.nodes[i].source_id=int64_t(3000+i);
  uint64_t used{};const auto edge_to=[&](uint64_t parent,uint64_t child,uint64_t clade,uint64_t begin=2,uint64_t count=0){
    const auto at=used++;CHECK(at<9);g.edges[at]={.source_id=int64_t(4000+at),.parent=parent,.child=child,.clade=clade,.mutation_begin=begin,.mutation_count=count,.weight=0};};
  edge_to(0,1,0);edge_to(1,2,0);edge_to(1,3,0,0,1);edge_to(1,4,1);edge_to(1,5,1,1,1);
  edge_to(2,6,0);edge_to(3,6,0);edge_to(4,7,0);edge_to(5,7,0);
  CHECK(used==9&&finalize_graph(g,options(source),e));
}
void small_histogram_is(const record_exact_histogram& out) {
  const uint32_t wanted[]{1,2,1};CHECK(out.ready()&&!out.fresh()&&out.size()==3&&out.total().size==1&&out.total().data[0]==4);
  for(size_t i=0;i<3;++i){const auto row=out[i];CHECK(row.score==i&&row.multiplicity.size==1&&row.multiplicity.data[0]==wanted[i]);
    if(i)CHECK(out[i-1].score<row.score);}
}
void prepare(mutation_record_plan& plan,const graph& g,memory_budget& owner,mutation_record_objective objective,error& e) {
  mutation_record_report prepared{};CHECK(plan.initialize(g,options(owner),objective,mutation_record_root_policy::include_ua,
    minimum_sampling_policy::local_edges,tree_count_scope::none,prepared,e));
  CHECK(plan.usable()&&plan.source()==&g&&plan.memory()==&owner);
}
void small_public_sorted_polynomial_and_optimal_counts() {
  stage="physical_AND_OR_(1+x)^2_ALL4_sorted_1_2_1_minmax1";
  const mutation_record_objective objectives[]{mutation_record_objective::minimum,mutation_record_objective::maximum};
  for(const auto objective:objectives) {
    memory_budget source{8*mib},prep{8*mib},audit{8*mib},all_owner{8*mib},hist_owner{8*mib},optimal_owner{8*mib};error e{};
    {
      dag_exact_count all,optimal;record_exact_histogram histogram;
      {
        graph g;small_polynomial(g,source,e);mutation_record_plan plan;prepare(plan,g,prep,objective,e);
        frozen_source frozen{g,audit,e};const auto source_before=observe(source),prep_before=observe(prep);
        unsigned char plan_before[sizeof plan];memcpy(plan_before,&plan,sizeof plan);
        dag_exact_count_report ar{},orr{};record_exact_histogram_report hr{};
        CHECK(dag_query(g,all_owner,ample,1,all,ar,e)&&all.ready()&&all.value().count==1&&all.value()[0]==4);
        CHECK(histogram_query(plan,hist_owner,ample,1,histogram,hr,e,{},3));small_histogram_is(histogram);
        CHECK(optimal_query(plan,optimal_owner,ample,1,optimal,orr,e)&&optimal.value().count==1&&optimal.value()[0]==1&&
          orr.optimal_records&&orr.maximum_records==(objective==mutation_record_objective::maximum)&&
          orr.optimal_record_cost==(objective==mutation_record_objective::maximum?2u:0u));
        report_work(ar);report_work(hr);report_work(orr);
        CHECK(ar.copied_bytes==all_owner.tracked_copy_bytes()&&hr.copied_bytes==hist_owner.tracked_copy_bytes()&&
          orr.copied_bytes==optimal_owner.tracked_copy_bytes()&&!all_owner.scratch_current()&&
          !hist_owner.scratch_current()&&!optimal_owner.scratch_current());
        frozen.unchanged(g);CHECK(observe(source)==source_before&&observe(prep)==prep_before&&!memcmp(plan_before,&plan,sizeof plan));
      }
      CHECK(!source.current()&&!prep.current()&&!audit.current());
      CHECK(all.ready()&&all.value().count==1&&all.value()[0]==4&&optimal.ready()&&optimal.value().count==1&&optimal.value()[0]==1);
      small_histogram_is(histogram);
    }
    CHECK(!all_owner.current()&&!hist_owner.current()&&!optimal_owner.current());
  }
}

void wide_public_caps_and_retired_ownership() {
  stage="two_real_append_consumers_literal_(2^256+1)^2_and_optimal";
  memory_budget source{64*mib},prep{32*mib},audit{32*mib},all_owner{64*mib},hist_owner{64*mib},optimal_owner{64*mib};error e{};
  {
    dag_exact_count all,optimal;record_exact_histogram histogram;
    {
      graph g;wide_graph(g,source,e);mutation_record_plan plan;prepare(plan,g,prep,mutation_record_objective::minimum,e);
      frozen_source frozen{g,audit,e};const auto source_before=observe(source),prep_before=observe(prep);
      unsigned char plan_before[sizeof plan];memcpy(plan_before,&plan,sizeof plan);
      dag_exact_count_report ar{},orr{};record_exact_histogram_report hr{};
      CHECK(dag_query(g,all_owner,ample,17,all,ar,e)&&ar.complete&&ar.result_limbs==17);
      CHECK(histogram_query(plan,hist_owner,ample,17,histogram,hr,e)&&hr.complete&&hr.support==1&&hr.total_count_limbs==17);
      CHECK(optimal_query(plan,optimal_owner,ample,17,optimal,orr,e)&&orr.complete&&orr.optimal_records&&orr.optimal_record_cost==0&&orr.result_limbs==17);
      expected_wide(all.value());expected_wide(histogram);expected_wide(optimal.value());report_work(ar);report_work(hr);report_work(orr);
      CHECK(ar.count_limb_products&&hr.count_limb_products&&orr.count_limb_products&&
        ar.count_limb_zeroes&&hr.count_limb_zeroes&&orr.count_limb_zeroes&&
        ar.growth_copied_bytes&&hr.growth_copied_bytes&&orr.growth_copied_bytes);
      const uint64_t exact_work[]{ar.work_units,hr.work_units,orr.work_units};
      const uint64_t actual_copies[]{ar.copied_bytes,hr.copied_bytes,orr.copied_bytes};
      CHECK(actual_copies[0]==all_owner.tracked_copy_bytes()&&actual_copies[1]==hist_owner.tracked_copy_bytes()&&
        actual_copies[2]==optimal_owner.tracked_copy_bytes());
      stage="actual_WORK_exact_minus1_width16_stop_and_QUERY1_on_all_hist_optimal";
      for(unsigned api=0;api<3;++api)for(unsigned trial=0;trial<5;++trial) {
        CHECK(exact_work[api]>1);memory_budget query{trial==4?1u:64*mib};
        const auto cap=trial==1?exact_work[api]-1:trial==0?exact_work[api]:ample;
        const uint64_t width=trial==2?16:17;ogi::stop_source requested;if(trial==3)CHECK(requested.request_stop());
        if(api==1) {
          record_exact_histogram out;record_exact_histogram_report r{};
          const bool complete=histogram_query(plan,query,cap,width,out,r,e,requested.get_token());
          CHECK(complete==(trial==0)&&r.attempted&&r.complete==complete&&r.cancelled==(trial==3));report_work(r);
          if(complete){expected_wide(out);CHECK(r.work_units==exact_work[api]);}
          else CHECK(out.fresh()&&!out.ready()&&!out.size()&&!out.total().data&&!out.total().size&&
            e.code==(trial==3?errc::unsupported:errc::resource_limit)&&r.problem==e.code);
          CHECK(query.tracked_copy_bytes()==r.copied_bytes&&!query.scratch_current());
        }else{
          dag_exact_count out;dag_exact_count_report r{};const bool complete=api==0
            ?dag_query(g,query,cap,width,out,r,e,requested.get_token())
            :optimal_query(plan,query,cap,width,out,r,e,requested.get_token());
          CHECK(complete==(trial==0)&&r.attempted&&r.complete==complete&&r.cancelled==(trial==3));report_work(r);
          if(complete){expected_wide(out.value());CHECK(r.work_units==exact_work[api]);}
          else CHECK(out.fresh()&&!out.ready()&&!out.value().data&&!out.value().count&&
            e.code==(trial==3?errc::unsupported:errc::resource_limit)&&r.problem==e.code);
          CHECK(query.tracked_copy_bytes()==r.copied_bytes&&!query.scratch_current());
        }
        CHECK(!query.current()&&!query.scratch_current());
      }
      stage="nonfresh_public_precondition_preserves_report_and_ownership";
      const auto all_before=observe(all_owner),hist_before=observe(hist_owner),optimal_before=observe(optimal_owner);
      unsigned char saved_a[sizeof ar],saved_h[sizeof hr],saved_o[sizeof orr];
      memcpy(saved_a,&ar,sizeof ar);memcpy(saved_h,&hr,sizeof hr);memcpy(saved_o,&orr,sizeof orr);
      CHECK(!dag_query(g,all_owner,ample,17,all,ar,e)&&e.code==errc::invalid_graph&&!memcmp(saved_a,&ar,sizeof ar));
      CHECK(!histogram_query(plan,hist_owner,ample,17,histogram,hr,e)&&e.code==errc::invalid_graph&&!memcmp(saved_h,&hr,sizeof hr));
      CHECK(!optimal_query(plan,optimal_owner,ample,17,optimal,orr,e)&&e.code==errc::invalid_graph&&!memcmp(saved_o,&orr,sizeof orr));
      CHECK(observe(all_owner)==all_before&&observe(hist_owner)==hist_before&&observe(optimal_owner)==optimal_before);
      frozen.unchanged(g);CHECK(observe(source)==source_before&&observe(prep)==prep_before&&!memcmp(plan_before,&plan,sizeof plan));
      printf("public pool append exact17: ALL_work=%llu histogram_work=%llu optimal_work=%llu copies=%llu/%llu/%llu\n",
        (unsigned long long)exact_work[0],(unsigned long long)exact_work[1],(unsigned long long)exact_work[2],
        (unsigned long long)actual_copies[0],(unsigned long long)actual_copies[1],(unsigned long long)actual_copies[2]);
    }
    stage="QUERY_owned_wide_outputs_after_SOURCE_PREP_retirement_and_move";
    CHECK(!source.current()&&!prep.current()&&!audit.current());expected_wide(all.value());expected_wide(histogram);expected_wide(optimal.value());
    const auto a=observe(all_owner),h=observe(hist_owner),o=observe(optimal_owner);
    dag_exact_count moved_all{static_cast<dag_exact_count&&>(all)},moved_optimal{static_cast<dag_exact_count&&>(optimal)};
    record_exact_histogram moved_histogram{static_cast<record_exact_histogram&&>(histogram)};
    CHECK(all.fresh()&&optimal.fresh()&&histogram.fresh());
    expected_wide(moved_all.value());expected_wide(moved_histogram);expected_wide(moved_optimal.value());
    all=static_cast<dag_exact_count&&>(moved_all);optimal=static_cast<dag_exact_count&&>(moved_optimal);
    histogram=static_cast<record_exact_histogram&&>(moved_histogram);
    CHECK(moved_all.fresh()&&moved_optimal.fresh()&&moved_histogram.fresh()&&observe(all_owner)==a&&
      observe(hist_owner)==h&&observe(optimal_owner)==o);
  }
  CHECK(!all_owner.current()&&!hist_owner.current()&&!optimal_owner.current()&&
    !all_owner.scratch_current()&&!hist_owner.scratch_current()&&!optimal_owner.scratch_current());
}
} // namespace
int main() {
  literal_growth_and_nonzero_baseline();every_real_work_boundary_and_initialized_retry();
  actual_growth_denial_stop_and_counter_guard();small_public_sorted_polynomial_and_optimal_counts();
  wide_public_caps_and_retired_ownership();
  CHECK(append_calls==61&&dag_calls==9&&histogram_calls==9&&optimal_calls==9);
  puts("exact pool append: 24 work limits, literal23copy/92byte/12growth/zero0, initialized failures, sorted1/2/1 and owned17-word public counts: PASS");
}
