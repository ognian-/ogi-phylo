#include "selected_dag_prepared_fixture.hpp"
#include <ogi_phylo/merge_prepare.hpp>
#include <stdio.h>
#include <stdlib.h>
using namespace ogi_phylo;
namespace ps=selected_dag_prepared_test;
namespace {
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%s:%d: %s failed\n",__FILE__,__LINE__,#x);abort();}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
load_options options(memory_budget& memory,storage_backend backing,genome_mode mode) {
  return {.memory=&memory,.storage=backing,.genomes=mode,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=128};
}
struct slot {memory_budget memory{16*mib};merge_preparation value{};merge_preparation_report report{};};
struct prepared_inputs {
  memory_budget sources{32*mib};graph base{},a{},b{};slot donors[2]{},selected[2]{};
  void initialize(storage_backend backing,genome_mode mode,bool borrowed=true,unsigned variant=0) {
    error e{};const auto load=options(sources,backing,mode);
    CHECK(ps::fc::emit(ps::sd::base(),base,load,e)&&ps::fc::emit(ps::sd::donor(),a,load,e)&&ps::fc::emit(ps::sd::donor(variant),b,load,e));
    graph* graphs[]{&a,&b};
    for(unsigned i=0;i<2;++i) {
      if(borrowed) CHECK(donors[i].value.initialize_subdag_donor(*graphs[i],options(donors[i].memory,backing,mode),donors[i].report,e));
      CHECK(borrowed?selected[i].value.initialize_subdag(donors[i].value,1,options(selected[i].memory,backing,mode),selected[i].report,e)
                    :selected[i].value.initialize_subdag(*graphs[i],1,options(selected[i].memory,backing,mode),selected[i].report,e));
    }
  }
};
void no_retained(const prepared_subdag_context_batch_report& r,uint64_t unique) {
  CHECK(r.unique_transfer_sources==unique&&!r.transfer.attempted&&!r.transfer.prepared&&!r.transfer.poisoned&&!r.transfer.released&&!r.transfer.uses&&!r.transfer.calls&&!r.transfer.roots&&!r.transfer.map_bytes);
  for(const auto& s:r.stages)CHECK(!s.reused_transfer&&!s.transfer_branches&&!s.transfer_memo_hits&&!s.transfer_zeroed_bytes&&!s.transfer_memo_copy_bytes);
}
void retained(const prepared_subdag_context_batch_report& r,const unsigned* pattern,size_t count) {
  const auto& t=r.transfer;unsigned repeated{},uses{};size_t first{},last{};
  for(unsigned candidate=0;candidate<2;++candidate){unsigned n{};for(size_t i=0;i<count;++i)n+=pattern[i]==candidate;if(n>1){repeated=candidate;uses=n;}}
  for(size_t i=0;i<count;++i)if(pattern[i]==repeated){if(!first&&i&&pattern[0]!=repeated)first=i;last=i;}
  CHECK(t.attempted&&t.prepared&&!t.poisoned&&t.released&&t.first_input==first&&t.last_input==last&&t.uses==uses&&t.calls==1&&t.roots==8*uses);
  // Historical CCA/TCA plus transient GCA on the TCA->GAA edge; only TCA is
  // reachable from these selected roots. The append-only donor retains all3.
  CHECK(t.source_branches==3&&t.branches==1&&t.memo_hits==uses-1&&t.map_slots==3&&t.map_bytes==24&&t.zeroed_bytes==24&&!t.memo_grows&&t.dense_promotions==1&&!t.memo_copy_bytes);
  uint64_t branches{},hits{},zeroed{},copies{};bool seen{};
  for(size_t i=0;i<count;++i){const auto& s=r.stages[i];CHECK(s.transfer_roots==8&&s.transfer_map_bytes==24);
    const bool cached=pattern[i]==repeated;CHECK(s.reused_transfer==cached);
    if(cached){CHECK(s.transfer_branches==uint64_t(!seen)&&s.transfer_memo_hits==uint64_t(seen)&&s.transfer_zeroed_bytes==uint64_t(!seen)*24&&!s.transfer_memo_copy_bytes);seen=true;}
    else CHECK(!s.transfer_branches&&!s.transfer_memo_hits&&!s.transfer_zeroed_bytes&&!s.transfer_memo_copy_bytes);
    branches+=s.transfer_branches;hits+=s.transfer_memo_hits;zeroed+=s.transfer_zeroed_bytes;copies+=s.transfer_memo_copy_bytes;
  }
  CHECK(branches==t.branches&&hits==t.memo_hits&&zeroed==t.zeroed_bytes&&copies==t.memo_copy_bytes);
}
void permutations_and_request_lifetime(storage_backend backing,bool again) {
  constexpr unsigned patterns[][3]{{0,0,0},{0,0,1},{0,1,0},{1,0,0}};
  for(const auto& pattern:patterns) {
    memory_budget state{32*mib},output{16*mib},scratch{16*mib};graph owned{};error e{};ps::identity identity{};
    {
      merge_dag owner{};CHECK(owner.initialize(options(state,backing,genome_mode::shared),e));
      {
        prepared_inputs in{};in.initialize(backing,genome_mode::shared);CHECK(owner.add(in.base,e)&&identity.capture(owner));
        fitch_test::frozen base{in.base},a{in.a},b{in.b};const auto source=ps::observe(in.sources);
        const ps::charge d[]{ps::observe(in.donors[0].memory),ps::observe(in.donors[1].memory)},u[]{ps::observe(in.selected[0].memory),ps::observe(in.selected[1].memory)};
        const merge_preparation* requests[3]{};for(unsigned i=0;i<3;++i)requests[i]=&in.selected[pattern[i]].value;
        prepared_subdag_context_batch_report r{};CHECK(owner.add_subdags_prepared_final_contexts(requests,3,r,e));retained(r,pattern,3);
        CHECK(r.unique_transfer_sources==(pattern[0]==pattern[1]&&pattern[1]==pattern[2]?1u:2u)&&r.common.complete&&r.common.staged==3&&r.common.attached==3&&identity.counts(owner,false,3,0,-0.0f)&&!state.scratch_current());
        if(again){CHECK(owner.add_subdags_prepared_final_contexts(requests,3,r,e));retained(r,pattern,3);CHECK(identity.counts(owner,false,6,0,-0.0f)&&r.transfer.calls==1&&r.transfer.branches==1&&!state.scratch_current());}
        for(unsigned i=0;i<2;++i)CHECK(ps::same(d[i],ps::observe(in.donors[i].memory))&&ps::same(u[i],ps::observe(in.selected[i].memory)));
        CHECK(base.unchanged(in.base)&&a.unchanged(in.a)&&b.unchanged(in.b)&&ps::same(source,ps::observe(in.sources)));
      }
      CHECK(owner.usable()&&!state.scratch_current()&&identity.counts(owner,false,again?6:3,0,-0.0f));
      CHECK(owner.snapshot(owned,options(output,backing,genome_mode::shared),e));
    }
    CHECK(!state.current()&&ps::sd::science(owned,ps::sd::expected(-0.0f),scratch,e));
  }
  puts("transaction_memo_AAA_AAB_ABA_BAA_exactD_not_equalbytes_one_session_stage_deltas_unique_work_Noccurrences_fresh_secondrequest_sourcefree_immutable=checked");
}
void unchanged_paths(storage_backend backing,genome_mode mode,bool borrowed) {
  memory_budget state{32*mib};merge_dag owner{};prepared_inputs in{};in.initialize(backing,mode,borrowed);error e{};
  CHECK(owner.initialize(options(state,backing,mode),e)&&owner.add(in.base,e));
  const merge_preparation* repeated[]{&in.selected[0].value,&in.selected[0].value,&in.selected[0].value};
  const merge_preparation* distinct[]{&in.selected[0].value,&in.selected[1].value};prepared_subdag_context_batch_report r{};
  CHECK(owner.add_subdags_prepared_final_contexts(distinct,2,r,e));no_retained(r,borrowed&&mode==genome_mode::shared?2:0);
  CHECK(owner.add_subdags_prepared_final_contexts(repeated,1,r,e));no_retained(r,borrowed&&mode==genome_mode::shared?1:0);
  if(!borrowed||mode==genome_mode::copied){CHECK(owner.add_subdags_prepared_final_contexts(repeated,3,r,e));no_retained(r,0);}
  CHECK(owner.usable()&&!state.scratch_current());
  puts("transaction_memo_single_use_distinct_equal_D_stores_independent_default_copied_no_cache_no_hidden_crossrequest_reuse=checked");
}
void failure_intervals(storage_backend backing) {
  constexpr unsigned patterns[][3]{{1,0,0},{0,1,0},{0,0,1}};
  for(unsigned where=0;where<3;++where) {
    memory_budget state{32*mib},output{16*mib};prepared_inputs in{};in.initialize(backing,genome_mode::shared,true,1);
    merge_dag owner{};error e{};CHECK(owner.initialize(options(state,backing,genome_mode::shared),e)&&owner.add(in.base,e));
    fitch_test::frozen a{in.a},b{in.b};const auto source=ps::observe(in.sources),d0=ps::observe(in.donors[0].memory),d1=ps::observe(in.donors[1].memory);
    const merge_preparation* requests[3]{};for(unsigned i=0;i<3;++i)requests[i]=&in.selected[patterns[where][i]].value;
    prepared_subdag_context_batch_report r{};CHECK(!owner.add_subdags_prepared_final_contexts(requests,3,r,e)&&e.code==errc::invalid_graph&&!owner.usable());
    const auto& c=r.common;CHECK(c.attempted&&!c.complete&&c.stage_attempted==where+1&&c.staged==where&&!c.attach_attempted&&!c.attached&&!c.final_prefix_nodes&&c.problem==e.code);
    const auto& t=r.transfer;CHECK(r.unique_transfer_sources==2&&t.first_input==(where?0u:1u)&&t.last_input==(where==2?1u:2u)&&!t.poisoned);
    if(!where)CHECK(!t.attempted&&!t.prepared&&!t.released&&!t.calls&&!t.uses&&!t.roots);
    else CHECK(t.attempted&&t.prepared&&t.released&&t.calls==1&&t.uses==where&&t.roots==8*where&&t.branches==1&&t.memo_hits==where-1);
    CHECK(!state.scratch_current()&&owner.metrics.graphs_added==1&&a.unchanged(in.a)&&b.unchanged(in.b)&&ps::same(source,ps::observe(in.sources))&&ps::same(d0,ps::observe(in.donors[0].memory))&&ps::same(d1,ps::observe(in.donors[1].memory)));
    graph untouched{};CHECK(!owner.snapshot(untouched,options(output,backing,genome_mode::shared),e)&&!output.current()&&!untouched.nodes.size());
  }
  // All stages finish, then the second distinct-D context cannot attach. The
  // healthy cache has already retired; batch poison is not transfer poison.
  memory_budget state{32*mib};prepared_inputs in{};in.initialize(backing,genome_mode::shared,true,8);merge_dag owner{};error e{};
  CHECK(owner.initialize(options(state,backing,genome_mode::shared),e)&&owner.add(in.base,e));
  const merge_preparation* requests[]{&in.selected[0].value,&in.selected[1].value,&in.selected[0].value};prepared_subdag_context_batch_report r{};
  CHECK(!owner.add_subdags_prepared_final_contexts(requests,3,r,e)&&e.code==errc::invalid_graph&&!owner.usable());
  CHECK(r.common.stage_attempted==3&&r.common.staged==3&&r.common.attach_attempted==2&&r.common.attached==1&&r.common.final_prefix_nodes&&!r.common.complete);
  CHECK(r.transfer.prepared&&r.transfer.released&&!r.transfer.poisoned&&r.transfer.uses==2&&r.transfer.roots==16&&r.transfer.branches==1&&r.transfer.memo_hits==1&&!state.scratch_current());
  puts("transaction_memo_failure_before_first_inside_ABA_after_AA_interval_and_lateattach_truthful_prefix_cache_retired_session_poison_distinct_from_owner_poison=checked");
}
void exact_map_quota(storage_backend backing) {
  for(uint64_t room=487;room<=488;++room) {
    memory_budget state{32*mib};prepared_inputs in{};in.initialize(backing,genome_mode::shared);merge_dag owner{};error e{};
    CHECK(owner.initialize(options(state,backing,genome_mode::shared),e)&&owner.add(in.base,e));
    const auto filler=state.limit()-state.current()-room;CHECK(state.charge(filler,e));
    const merge_preparation* requests[]{&in.selected[0].value,&in.selected[1].value,&in.selected[0].value};prepared_subdag_context_batch_report r{};
    // Source-local twelve32B rows+allocation header=400; four8B ranks+header=48.
    // The first reachable map's three8B dense entries+header require another40.
    // BASE already owns genome/index capacity, so the first intern needs none.
    CHECK(!owner.add_subdags_prepared_final_contexts(requests,3,r,e)&&e.code==errc::resource_limit&&!owner.usable());
    CHECK(r.common.stage_attempted==1&&!r.common.staged&&!r.common.attach_attempted&&!r.common.attached&&r.transfer.attempted&&r.transfer.prepared&&r.transfer.released&&r.transfer.uses==1&&r.transfer.calls==1);
    if(room==487)CHECK(r.transfer.poisoned&&r.transfer.roots==1&&r.transfer.branches==1&&!r.transfer.map_bytes&&!r.transfer.zeroed_bytes);
    else CHECK(!r.transfer.poisoned&&r.transfer.roots==8&&r.transfer.branches==1&&r.transfer.map_bytes==24&&r.transfer.zeroed_bytes==24);
    CHECK(!state.scratch_current()&&owner.metrics.graphs_added==1&&owner.node_count()==11&&owner.edge_count()==12);
    state.uncharge(filler);
  }
  puts("transaction_memo_exact448_initial_scratch_plus40_map_487_transfer_poison_488_full_import_then_name_failure_no_quota_fallback_or_attached_prefix=checked");
}
void different_selectors_same_exact_donor(storage_backend backing) {
  memory_budget state{32*mib};prepared_inputs in{};in.initialize(backing,genome_mode::shared);merge_dag owner{};error e{};
  CHECK(owner.initialize(options(state,backing,genome_mode::shared),e)&&owner.add(in.base,e));
  slot alias{};CHECK(alias.value.initialize_subdag(in.donors[0].value,1,options(alias.memory,backing,genome_mode::shared),alias.report,e));
  const auto before=ps::observe(alias.memory);const merge_preparation* requests[]{&in.selected[0].value,&in.selected[1].value,&alias.value};
  prepared_subdag_context_batch_report r{};CHECK(owner.add_subdags_prepared_final_contexts(requests,3,r,e)&&r.common.complete&&r.common.staged==3&&r.common.attached==3&&r.unique_transfer_sources==2);
  const unsigned pattern[]{0,1,0};retained(r,pattern,3);CHECK(owner.usable()&&!state.scratch_current()&&ps::same(before,ps::observe(alias.memory))&&requests[0]==&in.selected[0].value&&requests[1]==&in.selected[1].value&&requests[2]==&alias.value);
  puts("transaction_memo_distinct_selector_objects_borrow_same_exact_D_store_share_session_without_aliasing_equal_independent_D=checked");
}
} // namespace
int main(){
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  for(auto backing:backings){permutations_and_request_lifetime(backing,false);permutations_and_request_lifetime(backing,true);
    unchanged_paths(backing,genome_mode::shared,true);unchanged_paths(backing,genome_mode::shared,false);unchanged_paths(backing,genome_mode::copied,true);
    failure_intervals(backing);exact_map_quota(backing);different_selectors_same_exact_donor(backing);}
  puts("subdag transfer memo guards passed");
}
