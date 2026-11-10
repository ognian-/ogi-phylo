// U339 independent originals: public contracts and completed fixtures only.
// Root alone installs/commits/configures/builds/runs after clean peer review.
#include <ogi/new.hpp>
#include <ogi/external_id_index.hpp>
#include <ogi_phylo/genome.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include "u339_fault.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace ogi_phylo;
namespace u339 {
const char* phase="startup";
uint64_t assertions{},probe_cases{},rebuild_cases{},consumer_cases{},fault_cases{};
uint64_t partial_prefix_refusals{},partial_prefix_unreached{},partial_baseline_rows{};
[[noreturn]] void failure(const char* condition,int line){fprintf(stderr,"U339:%d phase=%s %s\n",line,phase,condition);abort();}
#define CHECK(x) do{++::u339::assertions;if(!(x))::u339::failure(#x,__LINE__);}while(false)
using action=ogi::external_id_index_action;
using index_error=ogi::external_id_index_errc;
using position=ogi::external_id_index_position;
constexpr uint64_t mib=uint64_t{1}<<20;

struct visit_trace {
  uint64_t ids[16]{},count{},match{},reject_at{},invalid_at{};
  bool match_zero{};
};
action visit(void* context,uint64_t id) noexcept {
  auto& trace=*static_cast<visit_trace*>(context);const auto at=++trace.count;
  if(at<=16)trace.ids[at-1]=id;
  if(at==trace.reject_at)return action::reject;
  if(at==trace.invalid_at)return static_cast<action>(99);
  if((id&&id==trace.match)||(!id&&trace.match_zero))return action::match;
  return action::next;
}
auto probe(ogi::span<const uint64_t> slots,uint64_t hash,visit_trace* trace=nullptr){
  fault::begin(0,true);
  auto answer=ogi::probe_external_ids(slots,hash,trace?ogi::external_id_index_visitor{trace,visit}:ogi::external_id_index_visitor{});
  const auto denied=fault::end();CHECK(!denied&&!fault::calls());++probe_cases;return answer;
}
void trace_is(const visit_trace& trace,const uint64_t* expected,size_t count){
  CHECK(trace.count==count);for(size_t i=0;i<count;++i)CHECK(trace.ids[i]==expected[i]);
}
void probe_error(ogi::span<const uint64_t> slots,uint64_t hash,index_error expected,visit_trace& trace){
  position published{87,91};auto answer=probe(slots,hash,&trace);if(answer)published=*answer;
  CHECK(!answer&&answer.error()==expected&&published.slot==87&&published.id==91);
}
struct hash_trace {
  uint64_t ids[16]{},count{};bool collisions{true};
};
uint64_t row_hash(const void* context,uint64_t id) noexcept {
  auto& trace=*const_cast<hash_trace*>(static_cast<const hash_trace*>(context));
  if(trace.count<16)trace.ids[trace.count]=id;++trace.count;
  return trace.collisions?7:id*5+3;
}
auto rebuild(ogi::span<uint64_t> slots,uint64_t rows,hash_trace* trace){
  fault::begin(0,true);
  auto answer=ogi::rebuild_external_ids(slots,rows,{trace,trace?row_hash:nullptr});
  const auto denied=fault::end();CHECK(!denied&&!fault::calls());++rebuild_cases;return answer;
}
void generic(){
  phase="generic-wrap-and-staged-probe";
  uint64_t slots[8]{41,17,25,0,0,0,9,33},saved[8]{};memcpy(saved,slots,sizeof slots);
  visit_trace match{};match.match=17;auto found=probe({slots,8},6,&match);
  CHECK(found&&found->slot==1&&found->id==17);const uint64_t prefix[]{9,33,41,17};trace_is(match,prefix,4);
  visit_trace absent{};auto empty=probe({slots,8},6,&absent);
  CHECK(empty&&empty->slot==3&&!empty->id);const uint64_t until_empty[]{9,33,41,17,25,0};trace_is(absent,until_empty,6);
  auto default_empty=probe({slots,8},~uint64_t{});CHECK(default_empty&&default_empty->slot==3&&!default_empty->id);
  visit_trace reject{};reject.reject_at=6;probe_error({slots,8},6,index_error::visitor_rejected,reject);trace_is(reject,until_empty,6);
  visit_trace invalid{};invalid.invalid_at=6;probe_error({slots,8},6,index_error::invalid_callback,invalid);trace_is(invalid,until_empty,6);
  visit_trace invalid_row{};invalid_row.invalid_at=2;probe_error({slots,8},6,index_error::invalid_callback,invalid_row);trace_is(invalid_row,prefix,2);
  visit_trace zero{};zero.match_zero=true;probe_error({slots,8},6,index_error::invalid_callback,zero);trace_is(zero,until_empty,6);
  visit_trace reject_row{};reject_row.reject_at=2;probe_error({slots,8},6,index_error::visitor_rejected,reject_row);trace_is(reject_row,prefix,2);
  CHECK(!memcmp(saved,slots,sizeof slots));
  uint64_t full[8]{1,2,3,4,5,6,7,8};visit_trace full_trace{};
  probe_error({full,8},7,index_error::exhausted,full_trace);const uint64_t wrap[]{8,1,2,3,4,5,6,7};trace_is(full_trace,wrap,8);
  auto full_default=probe({full,8},7);CHECK(!full_default&&full_default.error()==index_error::exhausted);
  for(unsigned i=0;i<8;++i)CHECK(full[i]==i+1);
  uint64_t singleton[]{~uint64_t{}};visit_trace last{};last.match=~uint64_t{};
  auto maximum=probe({singleton,1},0,&last);CHECK(maximum&&maximum->id==~uint64_t{}&&maximum->slot==0&&last.count==1);
  CHECK(singleton[0]==~uint64_t{});

  phase="generic-invalid-geometry-before-callback";
  alignas(uint64_t) unsigned char raw[72]{};
  const ogi::span<const uint64_t> bad_shape[]{
    {slots,0},{slots,3},{nullptr,8},{reinterpret_cast<const uint64_t*>(raw+1),8}};
  for(auto shape:bad_shape){visit_trace trace{};probe_error(shape,0,index_error::invalid_geometry,trace);CHECK(!trace.count);}
  const size_t too_many=size_t{1}<<(sizeof(size_t)*8-1);
  const auto end_overflow=reinterpret_cast<const uint64_t*>(~uintptr_t{}-7);
  const ogi::span<const uint64_t> bad_extent[]{{slots,too_many},{end_overflow,8}};
  for(auto shape:bad_extent){
    visit_trace trace{};probe_error(shape,0,index_error::extent_overflow,trace);CHECK(!trace.count);
  }
  CHECK(!memcmp(saved,slots,sizeof slots));

  phase="generic-ascending-private-rebuild";
  const uint64_t expected_collision[]{2,3,4,5,0,0,0,1};
  uint64_t destination[8]{};hash_trace hashes{};auto made=rebuild({destination,8},5,&hashes);
  CHECK(made&&!memcmp(destination,expected_collision,sizeof destination)&&hashes.count==5);
  for(uint64_t i=0;i<5;++i)CHECK(hashes.ids[i]==i+1);
  // Borrowed hash context has returned; the published result contains row IDs,
  // never a callback/context owner. Reuse it only as a plain slot table.
  hashes={};visit_trace id5{};id5.match=5;auto fifth=probe({destination,8},7,&id5);CHECK(fifth&&fifth->id==5&&fifth->slot==3&&id5.count==5);
  uint64_t spread[8]{};hash_trace spread_hash{};spread_hash.collisions=false;
  CHECK(rebuild({spread,8},5,&spread_hash));const uint64_t expected_spread[]{1,0,3,0,5,2,0,4};
  CHECK(!memcmp(spread,expected_spread,sizeof spread)&&spread_hash.count==5);
  uint64_t untouched[8]{};CHECK(rebuild({untouched,8},0,nullptr));
  hash_trace no_calls{};auto capacity=rebuild({untouched,8},8,&no_calls);
  CHECK(!capacity&&capacity.error()==index_error::exhausted&&!no_calls.count);
  auto no_hash=rebuild({untouched,8},1,nullptr);CHECK(!no_hash&&no_hash.error()==index_error::invalid_callback);
  for(auto id:untouched)CHECK(!id);
  const ogi::span<uint64_t> invalid_destination[]{
    {untouched,0},{untouched,3},{nullptr,8},{reinterpret_cast<uint64_t*>(raw+1),8}};
  for(auto shape:invalid_destination){hash_trace trace{};auto result=rebuild(shape,1,&trace);CHECK(!result&&result.error()==index_error::invalid_geometry&&!trace.count);}
  const ogi::span<uint64_t> invalid_extent[]{
    {untouched,too_many},{reinterpret_cast<uint64_t*>(~uintptr_t{}-7),8}};
  for(auto shape:invalid_extent){hash_trace trace{};auto result=rebuild(shape,1,&trace);CHECK(!result&&result.error()==index_error::extent_overflow&&!trace.count);}
  // Deliberately broken zeroed-destination precondition: partial private
  // destination is permitted. The distinct retained old index is untouched.
  uint64_t partial[8]{99,99,99,99,99,99,99,0};hash_trace partial_hash{};
  auto partial_result=rebuild({partial,8},3,&partial_hash);
  CHECK(!partial_result&&partial_result.error()==index_error::exhausted&&partial[7]==1);
  for(unsigned i=0;i<7;++i)CHECK(partial[i]==99);
  CHECK(partial_hash.count>=1&&partial_hash.count<=3);for(uint64_t i=0;i<partial_hash.count;++i)CHECK(partial_hash.ids[i]==i+1);
  CHECK(!memcmp(saved,slots,sizeof slots));
  CHECK(probe_cases==18&&rebuild_cases==12);
}

struct resources {
  uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};
};
resources observe(const memory_budget& memory){return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),memory.scratch_current(),memory.scratch_peak()};}
bool same(resources a,resources b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
void drained(const memory_budget& memory){CHECK(!memory.current()&&!memory.scratch_current());}
bool same(genome_handle a,genome_handle b){return a.id==b.id&&a.count==b.count;}
bool same(leaf_set_handle a,leaf_set_handle b){return a.id==b.id&&a.count==b.count;}
void genome_entries(const genome_store& store,genome_handle handle,const genome_entry* expected,size_t count){
  CHECK(handle.count==count);auto cursor=store.begin(handle);genome_entry value{};
  for(size_t i=0;i<count;++i)CHECK(store.next(cursor,value)&&value.position==expected[i].position&&value.base==expected[i].base);
  CHECK(!store.next(cursor,value));
}
void set_members(const leaf_set_store& store,leaf_set_handle handle,const uint64_t* expected,size_t count){
  CHECK(handle.count==count);auto cursor=store.begin(handle);uint64_t value{};
  for(size_t i=0;i<count;++i)CHECK(store.next(cursor,value)&&value==expected[i]);CHECK(!store.next(cursor,value));
}
void genome_pair(uint64_t ordinal,genome_entry (&entries)[2]){
  entries[0]={int32_t(ordinal*4+1),int32_t(ordinal%3+1)};entries[1]={int32_t(ordinal*4+2),int32_t((ordinal+1)%3+1)};
}
genome_handle add_genome(genome_store& store,uint64_t ordinal,error& problem){
  genome_entry entries[2]{};genome_pair(ordinal,entries);genome_handle out{};CHECK(store.from_entries(entries,2,out,problem));return out;
}
leaf_set_handle add_set(leaf_set_store& store,uint64_t ordinal,error& problem){
  leaf_set_handle left{},right{},out{};bool overlap=true;
  CHECK(store.singleton(ordinal*4,left,problem)&&store.singleton(ordinal*4+1,right,problem));
  CHECK(store.unite(left,right,out,overlap,problem)&&!overlap);return out;
}
void check_genomes(const genome_store& store,const genome_handle* handles,uint64_t count){
  for(uint64_t i=0;i<count;++i){genome_entry entries[2]{};genome_pair(i,entries);genome_entries(store,handles[i],entries,2);}
}
void check_sets(const leaf_set_store& store,const leaf_set_handle* handles,uint64_t count){
  for(uint64_t i=0;i<count;++i){const uint64_t members[]{i*4,i*4+1};set_members(store,handles[i],members,2);}
}
bool same(const leaf_set_metrics& a,const leaf_set_metrics& b){
  return a.union_calls==b.union_calls&&a.union_node_visits==b.union_node_visits&&a.intern_hits==b.intern_hits&&
    a.identity_shortcuts==b.identity_shortcuts&&a.disjoint_shortcuts==b.disjoint_shortcuts&&
    a.comparison_node_visits==b.comparison_node_visits&&a.comparison_shared_skips==b.comparison_shared_skips&&a.cursor_members==b.cursor_members&&
    a.multiway_calls==b.multiway_calls&&a.multiway_operands==b.multiway_operands&&a.multiway_node_visits==b.multiway_node_visits&&
    a.multiway_new_branches==b.multiway_new_branches&&a.multiway_workspace_bytes==b.multiway_workspace_bytes;
}

void genome_workflow(storage_backend backend,bool collisions){
  phase="genome-48-hit-before-growth-49-rebuild";memory_budget memory{64*mib},copied_memory{64*mib};
  {
    storage_pool pool{},copied_pool{};genome_store store{},copied{};error problem{};
    CHECK(pool.initialize(memory,backend,problem)&&store.initialize(memory,pool,genome_mode::shared,problem,collisions));
    CHECK(copied_pool.initialize(copied_memory,backend,problem)&&copied.initialize(copied_memory,copied_pool,genome_mode::copied,problem,collisions));
    genome_handle handles[49]{},copies[49]{};
    for(uint64_t i=0;i<48;++i){handles[i]=add_genome(store,i,problem);copies[i]=add_genome(copied,i,problem);CHECK(store.stored_nodes()==i+1&&store.index_bytes()==512);}
    check_genomes(store,handles,48);check_genomes(copied,copies,48);
    const auto filler=memory.limit()-memory.current();CHECK(memory.charge(filler,problem));
    const auto hit_before=observe(memory);const auto hits=store.metrics().intern_hits;
    fault::begin();auto hit=add_genome(store,17,problem);const auto denied=fault::end();
    CHECK(!denied&&!fault::calls()&&same(hit,handles[17])&&same(hit_before,observe(memory))&&store.metrics().intern_hits==hits+1&&store.index_bytes()==512&&store.stored_nodes()==48);
    memory.uncharge(filler);
    const auto before=observe(memory);fault::begin(0,false,&memory);handles[48]=add_genome(store,48,problem);CHECK(!fault::end());
    CHECK(store.stored_nodes()==49&&store.index_bytes()==1024&&fault::calls()>=1&&fault::calls()<=8);
    bool overlap_observed{};for(uint64_t n=1;n<=fault::calls();++n)if(fault::request(n)==1040){CHECK(fault::current_at(n)>=before.current&&memory.peak()>=fault::current_at(n)+1040);overlap_observed=true;}
    CHECK(overlap_observed);copies[48]=add_genome(copied,48,problem);check_genomes(store,handles,49);check_genomes(copied,copies,49);
    for(uint64_t i=0;i<49;++i){int order=9;CHECK(store.compare(handles[i],copied,copies[i],order,problem)&&!order);}
    // Public singleton/branch distinctions are checked as values, without
    // private ID tags or cross-store fingerprint assumptions.
    const genome_entry extreme[]{{__INT32_MAX__,3}};genome_handle extreme_handle{};
    CHECK(store.from_entries(extreme,1,extreme_handle,problem));genome_entries(store,extreme_handle,extreme,1);CHECK(store.stored_nodes()==49);
    CHECK(!store.exact_equal(handles[0],handles[1]));
    const genome_entry combined[]{{1,1},{2,2},{5,2},{6,3}},removed[]{{1,1},{2,2},{6,3}};
    genome_handle incremental=handles[0],literal{},copy_literal{},shortened{};
    CHECK(store.update(incremental,5,2,0,incremental,problem)&&store.update(incremental,6,3,0,incremental,problem));
    CHECK(store.from_entries(combined,4,literal,problem)&&same(literal,incremental)&&store.exact_equal(literal,incremental));
    CHECK(copied.from_entries(combined,4,copy_literal,problem));genome_entries(store,literal,combined,4);genome_entries(copied,copy_literal,combined,4);
    int order=9;CHECK(store.compare(literal,copied,copy_literal,order,problem)&&!order);
    CHECK(store.update(literal,5,0,0,shortened,problem));genome_entries(store,shortened,removed,3);
    bool present=false;int32_t base=99;CHECK(store.lookup(literal,6,present,base,problem)&&present&&base==3);
    CHECK(store.lookup(literal,7,present,base,problem)&&!present&&!base);present=true;base=99;
    CHECK(!store.lookup(literal,0,present,base,problem)&&present&&base==99);
    genome_handle unchanged=handles[0];const genome_entry bad[]{{2,1},{1,2}};
    CHECK(!store.from_entries(bad,2,unchanged,problem)&&same(unchanged,handles[0]));
    CHECK(!store.update(handles[0],1,4,0,unchanged,problem)&&same(unchanged,handles[0]));
    genome_store absent{};CHECK(!store.import_from(absent,{1,2},unchanged,problem)&&same(unchanged,handles[0]));
    check_genomes(store,handles,49);++consumer_cases;
  }
  drained(memory);drained(copied_memory);
}

void leaf_workflow(storage_backend backend,bool collisions){
  phase="leafset-48-hit-before-growth-49-rebuild";memory_budget memory{64*mib};
  {
    storage_pool pool{};leaf_set_store store{};error problem{};CHECK(pool.initialize(memory,backend,problem)&&store.initialize(memory,pool,problem,collisions));
    leaf_set_handle handles[49]{};for(uint64_t i=0;i<48;++i){handles[i]=add_set(store,i,problem);CHECK(store.stored_nodes()==i+1&&store.index_bytes()==512);}
    check_sets(store,handles,48);
    leaf_set_handle a{},b{},out{};CHECK(store.singleton(17*4,a,problem)&&store.singleton(17*4+1,b,problem));bool overlap=true;
    const auto filler=memory.limit()-memory.current();CHECK(memory.charge(filler,problem));const auto before_hit=observe(memory);const auto hits=store.metrics().intern_hits;
    fault::begin();CHECK(store.unite(b,a,out,overlap,problem));CHECK(!fault::end());
    CHECK(!fault::calls()&&!overlap&&same(out,handles[17])&&same(before_hit,observe(memory))&&store.metrics().intern_hits==hits+1&&store.stored_nodes()==48&&store.index_bytes()==512);
    memory.uncharge(filler);const auto before=observe(memory);
    fault::begin(0,false,&memory);handles[48]=add_set(store,48,problem);CHECK(!fault::end());
    CHECK(store.stored_nodes()==49&&store.index_bytes()==1024&&fault::calls()>=1&&fault::calls()<=8);
    bool overlap_observed{};for(uint64_t n=1;n<=fault::calls();++n)if(fault::request(n)==1040){CHECK(fault::current_at(n)>=before.current&&memory.peak()>=fault::current_at(n)+1040);overlap_observed=true;}
    CHECK(overlap_observed);check_sets(store,handles,49);
    CHECK(!store.exact_equal(handles[0],handles[1]));
    leaf_set_handle left{},right{},whole{},cross_left{},cross_right{},crossed{};
    CHECK(store.unite(handles[0],handles[1],left,overlap,problem)&&!overlap);
    CHECK(store.unite(handles[2],handles[3],right,overlap,problem)&&!overlap);
    CHECK(store.unite(left,right,whole,overlap,problem)&&!overlap);
    CHECK(store.unite(handles[3],handles[1],cross_right,overlap,problem)&&!overlap);
    CHECK(store.unite(handles[0],handles[2],cross_left,overlap,problem)&&!overlap);
    CHECK(store.unite(cross_right,cross_left,crossed,overlap,problem)&&!overlap&&same(crossed,whole));
    const uint64_t eight[]{0,1,4,5,8,9,12,13};set_members(store,whole,eight,8);
    CHECK(store.unite(whole,handles[1],crossed,overlap,problem)&&overlap&&same(crossed,whole));
    leaf_set_handle highest{};CHECK(store.singleton(uint64_t(__INT64_MAX__),highest,problem)&&highest.id==~uint64_t{});
    const uint64_t only_high[]{uint64_t(__INT64_MAX__)};set_members(store,highest,only_high,1);
    auto unchanged=handles[0];overlap=true;CHECK(!store.unite({1,~uint64_t{}},handles[0],unchanged,overlap,problem)&&same(unchanged,handles[0])&&overlap);
    CHECK(!store.singleton(uint64_t{1}<<63,unchanged,problem)&&same(unchanged,handles[0]));++consumer_cases;
  }
  drained(memory);
}

void readonly_lookup(storage_backend backend){
  phase="readonly-forced-collision-probes-memos-errors";memory_budget memory{64*mib},query_memory{64*mib};
  {
    storage_pool pool{},query_pool{};leaf_set_store store{},query{};error problem{};
    CHECK(pool.initialize(memory,backend,problem)&&store.initialize(memory,pool,problem,true));
    CHECK(query_pool.initialize(query_memory,backend,problem)&&query.initialize(query_memory,query_pool,problem,true));
    leaf_set_handle handles[49]{};for(uint64_t i=0;i<49;++i)handles[i]=add_set(store,i,problem);
    CHECK(store.stored_nodes()==49&&store.index_bytes()==1024);
    const auto sought=add_set(query,31,problem);CHECK(query.stored_nodes()==1);
    uint64_t memo[2]{};leaf_set_lookup_metrics work{};leaf_set_handle out{91,92};bool found=false;
    const auto before=observe(memory),query_before=observe(query_memory);const auto store_metrics=store.metrics(),query_metrics=query.metrics();
    fault::begin(0,true);CHECK(store.find_existing(query,sought,memo,1,out,found,work,problem));CHECK(!fault::end());
    CHECK(!fault::calls()&&found&&same(out,handles[31])&&work.roots==1&&work.branches==1&&!work.memo_hits&&work.index_probes==32&&!work.missing_branches);
    CHECK(store.find_existing(query,sought,memo,1,out,found,work,problem));
    CHECK(work.roots==2&&work.branches==1&&work.memo_hits==1&&work.index_probes==32&&!work.missing_branches);
    CHECK(same(before,observe(memory))&&same(query_before,observe(query_memory))&&same(store_metrics,store.metrics())&&same(query_metrics,query.metrics()));
    const auto missing=add_set(query,1000,problem);CHECK(query.stored_nodes()==2);memo[0]=memo[1]=0;work={};out=handles[0];found=true;
    const auto missing_before=observe(memory),missing_query=observe(query_memory);const auto missing_metrics=store.metrics(),missing_qmetrics=query.metrics();
    CHECK(store.find_existing(query,missing,memo,2,out,found,work,problem));
    CHECK(!found&&same(out,handles[0])&&work.roots==1&&work.branches==1&&!work.memo_hits&&work.index_probes==50&&work.missing_branches==1);
    CHECK(store.find_existing(query,missing,memo,2,out,found,work,problem));
    CHECK(!found&&same(out,handles[0])&&work.roots==2&&work.branches==1&&work.memo_hits==1&&work.index_probes==50&&work.missing_branches==1);
    CHECK(same(missing_before,observe(memory))&&same(missing_query,observe(query_memory))&&same(missing_metrics,store.metrics())&&same(missing_qmetrics,query.metrics()));
    memo[0]=memo[1]=0;auto sentinel=handles[0];found=true;
    CHECK(!store.find_existing(query,sought,nullptr,0,sentinel,found,work,problem)&&same(sentinel,handles[0])&&found&&problem.code!=errc::none);
    CHECK(!store.find_existing(query,{sought.id,99},memo,2,sentinel,found,work,problem)&&same(sentinel,handles[0])&&found&&problem.code!=errc::none);
    CHECK(same(missing_before,observe(memory))&&same(missing_query,observe(query_memory))&&same(missing_metrics,store.metrics())&&same(missing_qmetrics,query.metrics()));
    leaf_set_handle singleton{};CHECK(query.singleton(uint64_t(__INT64_MAX__),singleton,problem));
    leaf_set_lookup_metrics trivial{};sentinel=handles[0];found=false;
    // Trivial input needs no branch, but memo still spans the populated query
    // store. Reset caller scratch after the preceding error cases and per call.
    CHECK(query.stored_nodes()==2);memo[0]=memo[1]=0;
    CHECK(store.find_existing(query,singleton,memo,2,sentinel,found,trivial,problem)&&found&&same(sentinel,singleton));
    CHECK(!trivial.branches&&!trivial.memo_hits&&!trivial.index_probes&&!trivial.missing_branches);
    memo[0]=memo[1]=0;
    CHECK(store.find_existing(query,{},memo,2,sentinel,found,trivial,problem)&&found&&!sentinel.id&&!sentinel.count);
    CHECK(!trivial.branches&&!trivial.memo_hits&&!trivial.index_probes&&!trivial.missing_branches);
    CHECK(same(missing_before,observe(memory))&&same(missing_query,observe(query_memory))&&same(missing_metrics,store.metrics())&&same(missing_qmetrics,query.metrics()));
    check_sets(store,handles,49);++consumer_cases;
  }
  drained(memory);drained(query_memory);
}

// Recreate a small controlled world per failure. No failed prefix, provider
// ledger or partial output is relabeled as a clean success within that world.
void allocation_failures(storage_backend backend,bool genome,uint64_t seed_rows){
  phase=genome?"genome-initial-or-growth-row-refusals":"leafset-initial-or-growth-row-refusals";
  uint64_t attempts{};
  for(uint64_t fail_at=0;fail_at<=attempts;++fail_at){
    memory_budget memory{64*mib};
    {
      storage_pool pool{};genome_store genomes{};leaf_set_store sets{};error problem{};CHECK(pool.initialize(memory,backend,problem));
      CHECK(genome?genomes.initialize(memory,pool,genome_mode::shared,problem,true):sets.initialize(memory,pool,problem,true));
      genome_handle gh[48]{};leaf_set_handle sh[48]{};
      for(uint64_t i=0;i<seed_rows;++i){if(genome)gh[i]=add_genome(genomes,i,problem);else sh[i]=add_set(sets,i,problem);}
      CHECK((genome?genomes.stored_nodes():sets.stored_nodes())==seed_rows);
      if(seed_rows)CHECK((genome?genomes.index_bytes():sets.index_bytes())==512);
      auto gout=gh[0];auto sout=sh[0];bool overlap=true;genome_entry entries[2]{};genome_pair(seed_rows,entries);
      leaf_set_handle a{},b{};if(!genome)CHECK(sets.singleton(seed_rows*4,a,problem)&&sets.singleton(seed_rows*4+1,b,problem));
      fault::begin(fail_at);const bool okay=genome?genomes.from_entries(entries,2,gout,problem):sets.unite(a,b,sout,overlap,problem);
      const auto denied=fault::end(),calls=fault::calls();
      if(!fail_at){CHECK(okay&&!denied&&calls<=8);if(seed_rows)CHECK(calls>=1);attempts=calls;}
      else{
        CHECK(!okay&&denied==1&&calls>=fail_at&&problem.code==errc::resource_limit);
        CHECK(genome?same(gout,gh[0]):same(sout,sh[0])&&overlap);
        CHECK((genome?genomes.stored_nodes():sets.stored_nodes())==seed_rows);
        if(genome)check_genomes(genomes,gh,seed_rows);else check_sets(sets,sh,seed_rows);
        // Retry only inside this bounded independent fixture, retaining any
        // actually charged private capacity and the original valid handles.
        if(genome){CHECK(genomes.from_entries(entries,2,gout,problem));genome_entries(genomes,gout,entries,2);}
        else{CHECK(sets.unite(a,b,sout,overlap,problem)&&!overlap);const uint64_t members[]{seed_rows*4,seed_rows*4+1};set_members(sets,sout,members,2);}
        CHECK((genome?genomes.stored_nodes():sets.stored_nodes())==seed_rows+1);++fault_cases;
      }
    }
    drained(memory);
  }
}

void overlap_budget(storage_backend backend,bool genome){
  phase=genome?"genome-old-new-index-budget-overlap":"leafset-old-new-index-budget-overlap";
  memory_budget memory{64*mib};
  {
    storage_pool pool{};genome_store genomes{};leaf_set_store sets{};error problem{};CHECK(pool.initialize(memory,backend,problem));
    CHECK(genome?genomes.initialize(memory,pool,genome_mode::shared,problem,true):sets.initialize(memory,pool,problem,true));
    genome_handle gh[48]{};leaf_set_handle sh[48]{};for(uint64_t i=0;i<48;++i){if(genome)gh[i]=add_genome(genomes,i,problem);else sh[i]=add_set(sets,i,problem);}
    CHECK((genome?genomes.stored_nodes():sets.stored_nodes())==48&&(genome?genomes.index_bytes():sets.index_bytes())==512);
    genome_entry entries[2]{};genome_pair(48,entries);auto gout=gh[0];auto sout=sh[0];bool overlap=true;leaf_set_handle a{},b{};
    if(!genome)CHECK(sets.singleton(48*4,a,problem)&&sets.singleton(48*4+1,b,problem));
    // Old64 slots remain charged. New128 slots require1024+16 header bytes;
    // leave one byte less. Other existing pool/chunk charges stay in current.
    CHECK(memory.limit()-memory.current()>=1040);const auto filler=memory.limit()-memory.current()-1039;CHECK(memory.charge(filler,problem));const auto before=memory.current();
    const bool okay=genome?genomes.from_entries(entries,2,gout,problem):sets.unite(a,b,sout,overlap,problem);
    CHECK(!okay&&problem.code==errc::resource_limit&&memory.current()==before);
    CHECK((genome?genomes.stored_nodes():sets.stored_nodes())==48&&(genome?genomes.index_bytes():sets.index_bytes())==512);
    CHECK(genome?same(gout,gh[0]):same(sout,sh[0])&&overlap);memory.uncharge(filler);
    if(genome)check_genomes(genomes,gh,48);else check_sets(sets,sh,48);
    ++fault_cases;
  }
  drained(memory);
}
void partial_output_failures(storage_backend backend,bool genome){
  phase=genome?"genome-partial-private-prefix-staged-output":"leafset-partial-private-prefix-staged-output";
  uint64_t attempts{};bool retained_prefix_observed{};
  for(uint64_t fail_at=0;fail_at<=attempts;++fail_at){
    memory_budget memory{64*mib};
    {
      storage_pool pool{};genome_store genomes{};leaf_set_store sets{};error problem{};CHECK(pool.initialize(memory,backend,problem));
      CHECK(genome?genomes.initialize(memory,pool,genome_mode::shared,problem,true):sets.initialize(memory,pool,problem,true));
      genome_handle gh[47]{};leaf_set_handle sh[47]{};
      const uint64_t seeds=genome?47:45;
      for(uint64_t i=0;i<seeds;++i){if(genome)gh[i]=add_genome(genomes,i,problem);else sh[i]=add_set(sets,i,problem);}
      leaf_set_handle a{},b{};bool overlap=true;
      if(!genome){
        leaf_set_handle singles[4]{};for(uint64_t i=0;i<4;++i)CHECK(sets.singleton(200+i,singles[i],problem));
        CHECK(sets.unite(singles[0],singles[2],a,overlap,problem)&&!overlap);
        CHECK(sets.unite(singles[1],singles[3],b,overlap,problem)&&!overlap);
      }
      CHECK((genome?genomes.stored_nodes():sets.stored_nodes())==47&&(genome?genomes.index_bytes():sets.index_bytes())==512);
      const genome_entry entries[]{{200,1},{201,2},{202,3},{203,1}};auto gout=gh[0];auto sout=sh[0];overlap=true;
      fault::begin(fail_at);const bool okay=genome?genomes.from_entries(entries,4,gout,problem):sets.unite(a,b,sout,overlap,problem);
      const auto denied=fault::end(),calls=fault::calls();
      if(!fail_at){
        CHECK(okay&&!denied&&calls<=8);attempts=calls;
        const auto actual_rows=genome?genomes.stored_nodes():sets.stored_nodes();CHECK(actual_rows>47);partial_baseline_rows+=actual_rows;
        if(genome)genome_entries(genomes,gout,entries,4);else{const uint64_t members[]{200,201,202,203};set_members(sets,sout,members,4);}
      }
      else{
        CHECK(!okay&&denied==1&&calls>=fail_at&&problem.code==errc::resource_limit);
        CHECK(genome?same(gout,gh[0]):same(sout,sh[0])&&overlap);
        const auto actual_rows=genome?genomes.stored_nodes():sets.stored_nodes();CHECK(actual_rows>=47);
        if(actual_rows>47){retained_prefix_observed=true;++partial_prefix_refusals;}
        if(genome)check_genomes(genomes,gh,47);else{check_sets(sets,sh,45);const uint64_t av[]{200,202},bv[]{201,203};set_members(sets,a,av,2);set_members(sets,b,bv,2);}
        // Any retained unpublished rows and capacity stay in this ledger.
        if(genome){CHECK(genomes.from_entries(entries,4,gout,problem));genome_entries(genomes,gout,entries,4);}
        else{CHECK(sets.unite(a,b,sout,overlap,problem)&&!overlap);const uint64_t members[]{200,201,202,203};set_members(sets,sout,members,4);}
        CHECK((genome?genomes.stored_nodes():sets.stored_nodes())>=actual_rows);++fault_cases;
      }
    }
    drained(memory);
  }
  if(!retained_prefix_observed)++partial_prefix_unreached;
}
void source_lifetimes(storage_backend backend){
  phase="source-refusal-and-owned-survivors";memory_budget memory{64*mib},source_memory{64*mib};
  {
    storage_pool pool{};genome_store destination{};error problem{};CHECK(pool.initialize(memory,backend,problem)&&destination.initialize(memory,pool,genome_mode::shared,problem,true));
    genome_handle retained[48]{};for(uint64_t i=0;i<48;++i)retained[i]=add_genome(destination,i,problem);
    const genome_entry expected[]{{200,1},{201,2},{202,3},{203,1}};genome_handle imported{};
    {
      storage_pool source_pool{};genome_store source{};
      CHECK(source_pool.initialize(source_memory,backend,problem)&&source.initialize(source_memory,source_pool,genome_mode::shared,problem,true));
      genome_handle root{};CHECK(source.from_entries(expected,4,root,problem));const auto source_before=observe(source_memory);
      const auto filler=memory.limit()-memory.current();CHECK(memory.charge(filler,problem));imported=retained[0];
      CHECK(!destination.import_from(source,root,imported,problem)&&problem.code==errc::resource_limit&&same(imported,retained[0]));
      ++fault_cases;
      CHECK(same(source_before,observe(source_memory))&&destination.stored_nodes()==48&&destination.index_bytes()==512);
      genome_entries(source,root,expected,4);check_genomes(destination,retained,48);memory.uncharge(filler);
      CHECK(destination.import_from(source,root,imported,problem));genome_entries(destination,imported,expected,4);
    }
    drained(source_memory);genome_entries(destination,imported,expected,4);check_genomes(destination,retained,48);++consumer_cases;
  }
  drained(memory);drained(source_memory);
  {
    storage_pool pool{};leaf_set_store destination{};error problem{};CHECK(pool.initialize(memory,backend,problem)&&destination.initialize(memory,pool,problem,true));
    const auto root=add_set(destination,3,problem);leaf_set_handle result{};
    {
      storage_pool source_pool{};leaf_set_store query{};CHECK(source_pool.initialize(source_memory,backend,problem)&&query.initialize(source_memory,source_pool,problem,true));
      const auto input=add_set(query,3,problem);uint64_t memo{};bool found{};leaf_set_lookup_metrics work{};
      CHECK(destination.find_existing(query,input,&memo,1,result,found,work,problem)&&found&&same(root,result));
    }
    drained(source_memory);const uint64_t expected[]{12,13};set_members(destination,result,expected,2);++consumer_cases;
  }
  drained(memory);drained(source_memory);
}
void consumers(){
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};constexpr bool collision_modes[]{false,true};
  for(auto backend:backends){
    for(bool collisions:collision_modes){genome_workflow(backend,collisions);leaf_workflow(backend,collisions);}
    readonly_lookup(backend);
    for(bool genome:collision_modes){allocation_failures(backend,genome,0);allocation_failures(backend,genome,48);overlap_budget(backend,genome);partial_output_failures(backend,genome);}
    source_lifetimes(backend);
  }
  CHECK(consumer_cases==14);
}
} // namespace u339
int main(int argc,char** argv){
  if(argc!=2){fprintf(stderr,"usage: %s generic|consumers\n",argv[0]);return 2;}
  if(!strcmp(argv[1],"generic"))u339::generic();else if(!strcmp(argv[1],"consumers"))u339::consumers();else return 2;
  printf("{\"status\":\"PASS\",\"mode\":\"%s\",\"assertions\":%llu,\"probe_cases\":%llu,\"rebuild_cases\":%llu,\"consumer_cases\":%llu,\"allocation_or_budget_refusals\":%llu,\"partial_prefix_refusals\":%llu,\"partial_prefix_unreached_scopes\":%llu,\"partial_baseline_stored_rows_sum\":%llu}\n",argv[1],(unsigned long long)u339::assertions,(unsigned long long)u339::probe_cases,(unsigned long long)u339::rebuild_cases,(unsigned long long)u339::consumer_cases,(unsigned long long)u339::fault_cases,(unsigned long long)u339::partial_prefix_refusals,(unsigned long long)u339::partial_prefix_unreached,(unsigned long long)u339::partial_baseline_rows);
}
