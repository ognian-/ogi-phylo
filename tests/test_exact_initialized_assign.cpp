#include <ogi_phylo/dag_count_exact.hpp>
#include <ogi_phylo/record_histogram_exact.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent U292 original: frozen operation/resource contract, held physical
// fixtures and source-independent width/capacity mathematics only. No new
// producer bodies or native execution were read/run by the author.
namespace {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,ample=200000000;
const char* stage="setup";uint64_t calls[3]{},histogram_calls{};
#define CHECK(x) do {if(!(x)){fprintf(stderr,"initialized_assign:%d %s stage=%s ALL=%llu min=%llu max=%llu hist=%llu\n", \
  __LINE__,#x,stage,(unsigned long long)calls[0],(unsigned long long)calls[1], \
  (unsigned long long)calls[2],(unsigned long long)histogram_calls);abort();}}while(false)
static_assert(sizeof(size_t)==8&&sizeof(uint64_t)==8&&sizeof(uint32_t)==4);
struct ledger {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};
  friend bool operator==(const ledger&,const ledger&)=default;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}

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

// This is an oracle of the frozen RECURRENCE/ownership events, not a second
// count implementation. Values and widths of this authored family are literal:
// leaves/pairs/single=1; many=2^256; chooser=2^256+1; root=(2^256+1)^2.
struct width_owner {uint64_t live{},capacity{};};
struct width_model {
  width_owner product{},sum{};uint64_t pool_size{},pool_capacity{},assign_words{},old_assign_zeroes{},old_assign_growth{},pool_growth{},clades{},edges{},nodes{};
  void replacement(width_owner& out,uint64_t width){
    CHECK(width&&width<=17);assign_words+=width;
    if(width>out.capacity){old_assign_growth+=out.live;out.capacity=width<=16?16:17;}
    if(width>out.live)old_assign_zeroes+=width-out.live;out.live=width;
  }
  void clade(uint64_t first,uint64_t second,uint64_t product_width){
    ++clades;sum.live=0;replacement(sum,first);++edges;
    if(second){replacement(sum,second);++edges;}replacement(product,product_width);
  }
  void pool(uint64_t width){
    if(pool_size+width>pool_capacity){pool_growth+=pool_size;
      if(!pool_capacity)pool_capacity=16;while(pool_capacity<pool_size+width)pool_capacity*=2;}
    pool_size+=width;
  }
};
width_model expected_events(const graph& g){
  constexpr uint64_t n=1544,first_leaf=1032;CHECK(g.nodes.size()==n&&g.edges.size()==2567&&g.topological.size()==n);
  width_model model;bool seen[n]{};
  for(uint64_t i=n;i-- >0;){const auto id=g.topological[i];CHECK(id<n&&!seen[id]);seen[id]=true;++model.nodes;
    model.replacement(model.product,1);uint64_t width=1;
    if(id==0){model.clade(17,0,17);width=17;}
    else if(id==1){model.clade(9,0,9);model.clade(9,0,17);width=17;}
    else if(id<first_leaf){const auto role=(id-2)%515;
      if(role==0){model.clade(9,9,9);width=9;}
      else if(role==1){for(uint64_t k=1;k<=256;++k)model.clade(1,1,k/32+1);width=9;}
      else if(role==2){for(uint64_t k=0;k<256;++k)model.clade(1,0,1);}
      else model.clade(1,0,1);
    }
    CHECK(model.product.live==width);model.pool(width);
  }
  CHECK(model.nodes==1544&&model.clades==2053&&model.edges==2567&&model.assign_words==8092&&
    model.old_assign_zeroes==2166&&model.old_assign_growth==9&&model.pool_size==1608&&
    model.pool_capacity==2048&&model.pool_growth==2032&&model.product.capacity==17&&model.sum.capacity==17);
  return model;
}
struct expected_resources {uint64_t all_work{},optimal_work{},copies{},growth{},limb_copies{},zeroes{},all_workspace{},optimal_workspace{},all_peak{},optimal_peak{};};
expected_resources resource_literals(const width_model& m){
  // Closed C291 same-family WORK is a frozen predecessor observation. Only
  // these independently enumerated retired operations change under U292.
  const auto final_width=uint64_t{17},removed=m.old_assign_zeroes+final_width+m.old_assign_growth;
  CHECK(removed==2192);
  expected_resources out{};out.all_work=67815-removed;out.optimal_work=78595-removed;
  out.limb_copies=m.assign_words+m.pool_size+m.pool_growth+final_width;
  out.copies=out.limb_copies*sizeof(uint32_t)+m.nodes*2*sizeof(size_t);out.growth=m.pool_growth*sizeof(uint32_t);out.zeroes=18;
  const auto index_bytes=m.nodes*(sizeof(uint64_t)+sizeof(uint8_t)+2*sizeof(size_t))+m.edges*sizeof(uint8_t);
  out.all_workspace=index_bytes+4*(m.pool_capacity+17+17+18+17);out.optimal_workspace=out.all_workspace+m.edges;
  // The pool's1024->2048 overlap occurs before the root grows the other
  // owners; product/sum/scratch each still have capacity16 then. There are
  // four index headers plus five live word allocation headers during growth.
  out.all_peak=index_bytes+4*(1024+2048+16+16+16)+9*16;
  out.optimal_peak=out.all_peak+m.edges+16;
  CHECK(out.all_work==65623&&out.optimal_work==76403&&out.limb_copies==11749&&out.copies==71700&&
    out.growth==8128&&out.all_workspace==49635&&out.optimal_workspace==52202&&out.all_peak==53791&&out.optimal_peak==56374);
  // U293 separately removes only products in seven zero outer rows of the
  // one 9x9 multiply; preserve the complete historical U292 derivation above.
  constexpr uint64_t sparse_product_delta=(9-2)*9;
  static_assert(sparse_product_delta==63);
  out.all_work-=sparse_product_delta;out.optimal_work-=sparse_product_delta;
  CHECK(out.all_work==65560&&out.optimal_work==76340);
  return out;
}

void actual_platform_header(){stage="explicit_current_platform_budget_geometry";memory_budget memory{64};error e{};
  auto* byte=memory.allocate(1,e);CHECK(byte&&memory.current()==17);memory.deallocate(byte);CHECK(!memory.current());}
void prepare(mutation_record_plan& plan,const graph& g,memory_budget& memory,mutation_record_objective objective,error& e){
  mutation_record_report r{};CHECK(plan.initialize(g,options(memory),objective,mutation_record_root_policy::include_ua,
    minimum_sampling_policy::local_edges,tree_count_scope::none,r,e));CHECK(plan.usable()&&plan.source()==&g&&plan.memory()==&memory);}
bool invoke(unsigned api,const graph& g,const mutation_record_plan& minimum,const mutation_record_plan& maximum,
    memory_budget& query,uint64_t work,uint64_t limbs,dag_exact_count& out,dag_exact_count_report& r,error& e,ogi::stop_token stop={}){
  CHECK(api<3);++calls[api];if(!api)return count_dag_completions_exact(g,options(query),{work,limbs},out,r,e,stop);
  return (api==1?minimum:maximum).count_optimal_completions_exact(options(query),{work,limbs},out,r,e,stop);
}
void fresh(const dag_exact_count& out){CHECK(out.fresh()&&!out.ready()&&!out.value().data&&!out.value().count);}
void one(const dag_exact_count& out){CHECK(out.ready()&&!out.fresh()&&out.value().count==1&&out.value()[0]==1);}
void tiny_graph(graph& g,memory_budget& source,error& e){
  CHECK(g.initialize({.nodes=2,.edges=1,.strings=6,.samples=1},options(source),e));
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  g.strings[3]='L';g.strings[4]='A';g.strings[5]='A';g.samples[0]={3,3};
  g.nodes[0].source_id=1000;g.nodes[1].source_id=1001;g.nodes[1].compat_sample_present=true;
  g.nodes[1].compat_sample=g.samples[0];g.nodes[1].samples_begin=0;g.nodes[1].sample_count=1;
  g.edges[0]={.source_id=2000,.parent=0,.child=1,.clade=0,.weight=0};CHECK(finalize_graph(g,options(source),e));
}
void tiny_exact_owner_and_late_final_denials(){
  stage="real_tiny_COUNT_LIMBS1_capped_owners_and_exact_final_word";
  memory_budget source{8*mib},prep_min{8*mib},prep_max{8*mib},audit{8*mib},all_owner{mib},min_owner{mib},max_owner{mib};
  memory_budget* owners[]{&all_owner,&min_owner,&max_owner};error e{};
  {
    dag_exact_count owned[3];
    {
      graph g;tiny_graph(g,source,e);mutation_record_plan minimum,maximum;
      prepare(minimum,g,prep_min,mutation_record_objective::minimum,e);prepare(maximum,g,prep_max,mutation_record_objective::maximum,e);
      frozen_source frozen{g,audit,e};const auto source_before=observe(source),pmin_before=observe(prep_min),pmax_before=observe(prep_max);
      unsigned char pmin[sizeof minimum],pmax[sizeof maximum];memcpy(pmin,&minimum,sizeof minimum);memcpy(pmax,&maximum,sizeof maximum);
      for(unsigned api=0;api<3;++api){dag_exact_count_report success{};const uint64_t peak=api?296:279;
        CHECK(invoke(api,g,minimum,maximum,*owners[api],ample,1,owned[api],success,e));one(owned[api]);report_work(success);
        CHECK(success.complete&&success.result_limbs==1&&success.payload_bytes==4&&success.workspace_bytes==(api?136u:135u)&&
          success.count_limb_copies==7&&success.count_limb_products==1&&success.count_limb_normalizations==4&&
          success.count_limb_zeroes==0&&success.count_limb_work==15&&success.copied_bytes==60&&!success.growth_copied_bytes&&
          owners[api]->current()==20&&owners[api]->peak()==peak&&owners[api]->allocation_count()==(api?10u:9u)&&!owners[api]->scratch_current());
        CHECK(success.optimal_records==(api!=0)&&success.maximum_records==(api==2)&&(!api||success.optimal_record_cost==0));
        const auto work=success.work_units;CHECK(work>1);
        stage="tiny_exact_WORK_QUERY_and_one_less_denials_are_final_not_fabricated";
        for(unsigned trial=0;trial<4;++trial){memory_budget query{trial==2?peak-1:peak};ogi::stop_source requested;
          if(trial==3)CHECK(requested.request_stop());
          {
            dag_exact_count out;dag_exact_count_report r{};const auto cap=trial==1?work-1:work;
            const bool complete=invoke(api,g,minimum,maximum,query,cap,1,out,r,e,requested.get_token());
            CHECK(complete==(trial==0)&&r.attempted&&r.complete==complete&&r.cancelled==(trial==3));report_work(r);
            if(complete){one(out);CHECK(r.work_units==work&&r.copied_bytes==60&&query.current()==20&&query.peak()==peak);}
            else{fresh(out);CHECK(e.code==(trial==3?errc::unsupported:errc::resource_limit)&&r.problem==e.code);
              if(trial==3)CHECK(!r.work_units&&!query.allocation_count()&&!query.peak());
              else CHECK(r.count_nodes==2&&r.stored_limbs==2&&r.count_limb_copies==6&&r.copied_bytes==56&&
                r.work_units==work-1&&query.peak()==(trial==2?peak-20:peak));}
            CHECK(query.tracked_copy_bytes()==r.copied_bytes&&!query.scratch_current());
          }
          CHECK(!query.current()&&!query.scratch_current());
        }
        stage="nonfresh_result_keeps_report_and_exact_owner";
        const auto before=observe(*owners[api]);unsigned char bytes[sizeof success];memcpy(bytes,&success,sizeof success);
        CHECK(!invoke(api,g,minimum,maximum,*owners[api],ample,1,owned[api],success,e)&&e.code==errc::invalid_graph&&
          !memcmp(bytes,&success,sizeof success)&&observe(*owners[api])==before);one(owned[api]);
      }
      frozen.unchanged(g);CHECK(observe(source)==source_before&&observe(prep_min)==pmin_before&&observe(prep_max)==pmax_before&&
        !memcmp(pmin,&minimum,sizeof minimum)&&!memcmp(pmax,&maximum,sizeof maximum));
    }
    CHECK(!source.current()&&!prep_min.current()&&!prep_max.current()&&!audit.current());
    for(auto& out:owned)one(out);
    const auto before=observe(all_owner);dag_exact_count moved{static_cast<dag_exact_count&&>(owned[0])};fresh(owned[0]);one(moved);
    owned[0]=static_cast<dag_exact_count&&>(moved);fresh(moved);one(owned[0]);CHECK(observe(all_owner)==before);
  }
  CHECK(!all_owner.current()&&!min_owner.current()&&!max_owner.current());
}

void growing_assign_recurrence_and_owned_wide_counts(){
  stage="real_nonempty_product9_to17_grow_and_literal_final17";
  memory_budget source{64*mib},prep_min{32*mib},prep_max{32*mib},audit{32*mib},all_owner{64*mib},min_owner{64*mib},max_owner{64*mib},hist_owner{64*mib};
  memory_budget* owners[]{&all_owner,&min_owner,&max_owner};error e{};
  {
    dag_exact_count owned[3];record_exact_histogram histogram;
    {
      graph g;wide_graph(g,source,e);const auto model=expected_events(g);const auto expected=resource_literals(model);
      mutation_record_plan minimum,maximum;prepare(minimum,g,prep_min,mutation_record_objective::minimum,e);
      prepare(maximum,g,prep_max,mutation_record_objective::maximum,e);frozen_source frozen{g,audit,e};
      const auto source_before=observe(source),pmin_before=observe(prep_min),pmax_before=observe(prep_max);
      unsigned char pmin[sizeof minimum],pmax[sizeof maximum];memcpy(pmin,&minimum,sizeof minimum);memcpy(pmax,&maximum,sizeof maximum);
      for(unsigned api=0;api<3;++api){dag_exact_count_report r{};
        CHECK(invoke(api,g,minimum,maximum,*owners[api],ample,17,owned[api],r,e));expected_wide(owned[api].value());report_work(r);
        CHECK(r.complete&&r.result_limbs==17&&r.payload_bytes==68&&r.work_units==(api?expected.optimal_work:expected.all_work)&&
          r.copied_bytes==expected.copies&&r.growth_copied_bytes==expected.growth&&r.count_limb_copies==expected.limb_copies&&
          r.count_limb_zeroes==expected.zeroes&&r.workspace_bytes==(api?expected.optimal_workspace:expected.all_workspace)&&
          owners[api]->current()==84&&owners[api]->peak()==(api?expected.optimal_peak:expected.all_peak)&&
          owners[api]->allocation_count()==(api?20u:19u)&&owners[api]->tracked_copy_bytes()==r.copied_bytes&&!owners[api]->scratch_current());
        CHECK(r.optimal_records==(api!=0)&&r.maximum_records==(api==2)&&(!api||r.optimal_record_cost==0));
        // Actual normalized capacity denial; a fresh later call already proved
        // success at17. No private indeterminate tail is exposed as a count.
        memory_budget query{64*mib};dag_exact_count out;dag_exact_count_report denied{};
        CHECK(!invoke(api,g,minimum,maximum,query,ample,16,out,denied,e)&&e.code==errc::resource_limit&&denied.attempted&&!denied.complete);
        fresh(out);report_work(denied);CHECK(!query.current()&&!query.scratch_current()&&query.tracked_copy_bytes()==denied.copied_bytes);
      }
      // Histogram's existing final owner move was already correct and is held.
      record_exact_histogram_report hr{};++histogram_calls;
      CHECK(minimum.score_histogram_exact(histogram,options(hist_owner),{1,ample,17},hr,e));expected_wide(histogram);report_work(hr);
      CHECK(hr.work_units==47008&&hr.copied_bytes==280768&&hist_owner.tracked_copy_bytes()==hr.copied_bytes&&!hist_owner.scratch_current());
      frozen.unchanged(g);CHECK(observe(source)==source_before&&observe(prep_min)==pmin_before&&observe(prep_max)==pmax_before&&
        !memcmp(pmin,&minimum,sizeof minimum)&&!memcmp(pmax,&maximum,sizeof maximum));
      printf("initialized assign wide: removed_zero=%llu removed_growth_words=%llu ALL_WORK=%llu optimal_WORK=%llu copy=%llu growth=%llu natural_zero=%llu\n",
        (unsigned long long)(model.old_assign_zeroes+17),(unsigned long long)model.old_assign_growth,
        (unsigned long long)expected.all_work,(unsigned long long)expected.optimal_work,(unsigned long long)expected.copies,
        (unsigned long long)expected.growth,(unsigned long long)expected.zeroes);
    }
    CHECK(!source.current()&&!prep_min.current()&&!prep_max.current()&&!audit.current());
    for(auto& out:owned)expected_wide(out.value());expected_wide(histogram);
    const auto before=observe(max_owner);dag_exact_count moved{static_cast<dag_exact_count&&>(owned[2])};fresh(owned[2]);expected_wide(moved.value());
    owned[2]=static_cast<dag_exact_count&&>(moved);fresh(moved);expected_wide(owned[2].value());CHECK(observe(max_owner)==before);
  }
  CHECK(!all_owner.current()&&!min_owner.current()&&!max_owner.current()&&!hist_owner.current());
}
} // namespace
int main(){actual_platform_header();tiny_exact_owner_and_late_final_denials();growing_assign_recurrence_and_owned_wide_counts();
  CHECK(calls[0]==8&&calls[1]==8&&calls[2]==8&&histogram_calls==1);
  puts("initialized assign: tiny exact279/296 QUERY and20-byte owner; real9-to17 growth, exact recurrence/copy/WORK, held histogram and retired-source owned counts: PASS");
}
