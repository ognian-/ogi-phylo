#include "../src/genome_transfer.hpp"
#include <stdio.h>
#include <stdlib.h>

using namespace ogi_phylo;
using ogi_phylo::snapshot_detail::shared_genome_transfer;
namespace {
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s failed\n",__FILE__,__LINE__,#x); abort(); } } while (false)
constexpr uint64_t mib = uint64_t{1} << 20;
constexpr uint64_t leaf_tag = uint64_t{1} << 63;
struct fixture {
  memory_budget memory{64*mib}; storage_pool pool{}; genome_store store{}; error err{};
  void initialize(storage_backend backing, bool collisions = false, genome_mode mode = genome_mode::shared) {
    CHECK(pool.initialize(memory,backing,err) && store.initialize(memory,pool,mode,err,collisions));
  }
};
bool same(genome_handle a, genome_handle b) { return a.id==b.id && a.count==b.count; }
void entries(const genome_store& store, genome_handle root, const genome_entry* expected, size_t count) {
  auto cursor=store.begin(root); genome_entry actual{};
  for (size_t i=0;i<count;++i) CHECK(store.next(cursor,actual) && actual.position==expected[i].position && actual.base==expected[i].base);
  CHECK(!store.next(cursor,actual));
}
void equal(const genome_store& left, genome_handle a, const genome_store& right, genome_handle b) {
  int comparison=91; error e{}; CHECK(left.compare(a,right,b,comparison,e) && comparison==0);
}
void pair_entries(size_t i, genome_entry (&out)[2]) {
  out[0]={int32_t(4*i+1),int32_t(i%4)}; out[1]={int32_t(4*i+2),int32_t((i+1)%4)};
}
void pairs(fixture& owner, genome_handle* roots, size_t count) {
  for (size_t i=0;i<count;++i) {
    genome_entry expected[2]{}; pair_entries(i,expected);
    CHECK(owner.store.from_entries(expected,2,roots[i],owner.err) && roots[i].id==i+1 && roots[i].count==2);
  }
  CHECK(owner.store.stored_nodes()==count);
}

void unreachable_history_leaves_collisions_and_lifetime(storage_backend backing, bool collisions) {
  fixture target,dense; target.initialize(backing,collisions); dense.initialize(backing,collisions);
  const genome_entry old_entries[]{{60001,2},{60002,3}}; genome_handle old{};
  CHECK(target.store.from_entries(old_entries,2,old,target.err));
  genome_handle imported[6]{};
  // Source IDs3/50/69 all start in bucket0 of the private sixteen-slot map.
  // Their distinct exact keys and biological payloads must survive probing.
  const size_t selected[]{2,49,68};
  {
    fixture source; source.initialize(backing,collisions); genome_handle roots[1024]{}; pairs(source,roots,1024);
    const auto source_current=source.memory.current(), source_copies=source.memory.tracked_copy_bytes();
    const auto allocations=target.memory.allocation_count();
    shared_genome_transfer transfer,dense_transfer; error e{};
    CHECK(transfer.prepare_reachable(source.store,target.store,e) && dense_transfer.prepare(source.store,dense.store,e));
    CHECK(transfer.prepared() && transfer.bound_to(target.store) && !transfer.bound_to(source.store));
    CHECK(transfer.metrics().source_branches==1024 && !transfer.metrics().map_bytes && !transfer.metrics().map_slots && !transfer.metrics().zeroed_bytes);
    CHECK(dense_transfer.metrics().map_slots==1024 && dense_transfer.metrics().map_bytes==8192 && dense_transfer.metrics().zeroed_bytes==8192);
    const genome_handle leaf{leaf_tag | (uint64_t{17}<<2) | 3,1};
    CHECK(transfer.import({},imported[0],e) && same(imported[0],{}));
    CHECK(transfer.import(leaf,imported[1],e) && same(imported[1],leaf));
    CHECK(target.memory.allocation_count()==allocations && !target.memory.scratch_current() && !transfer.metrics().branches);
    for (size_t i=0;i<3;++i) {
      genome_handle oracle{}; CHECK(transfer.import(roots[selected[i]],imported[i+2],e) && dense_transfer.import(roots[selected[i]],oracle,e));
      genome_entry expected[2]{}; pair_entries(selected[i],expected); entries(target.store,imported[i+2],expected,2);
      equal(target.store,imported[i+2],dense.store,oracle);
    }
    CHECK(transfer.import(roots[selected[0]],imported[5],e) && same(imported[2],imported[5]));
    const auto& m=transfer.metrics();
    // Inserts inspect1+2+3 buckets; the latter two misses inspect2+3, then
    // repeating the first key inspects1. The three colliding keys stay exact.
    CHECK(m.reachable_memo && m.calls==1 && m.roots==6 && transfer.imported_roots()==6 && !m.failures && m.branches==3 && m.memo_hits==1 && m.intern_attempts==3 && m.new_branches==3 && !m.intern_hits && m.memo_entries==3 && m.memo_probes==12 && m.memo_grows==1 && !m.dense_promotions);
    CHECK(m.map_slots && m.map_bytes<8192 && m.zeroed_bytes==m.map_bytes && target.memory.scratch_current()==m.map_bytes+16);
    CHECK(source.store.stored_nodes()==1024 && source.memory.current()==source_current && source.memory.tracked_copy_bytes()==source_copies);
    entries(target.store,old,old_entries,2);
    transfer.release_workspace(); CHECK(!transfer.prepared() && !transfer.bound_to(target.store) && !transfer.valid_destination(imported[2]));
    CHECK(!target.memory.scratch_current() && transfer.imported_roots()==6 && transfer.metrics().branches==3);
  }
  entries(target.store,old,old_entries,2); entries(target.store,imported[0],nullptr,0);
  const genome_entry leaf_entry[]{ {17,3} }; entries(target.store,imported[1],leaf_entry,1);
  for (size_t i=0;i<3;++i) { genome_entry expected[2]{};pair_entries(selected[i],expected);entries(target.store,imported[i+2],expected,2); }
  CHECK(same(imported[2],imported[5]) && !target.memory.scratch_current());
  puts("reachable_transfer_history1024_three_selected_branches_empty_leaf_zero_allocation_dense_oracle_real_store_collisions_repeatedroot_sourcefree_old_destination=checked");
}

void shared_subtries_and_permutations(storage_backend backing) {
  fixture source; source.initialize(backing,true);
  const genome_entry a[]{{1,1},{2,2},{8,3},{9,1}}, b[]{{1,1},{2,2},{8,3},{9,2}};
  genome_handle left{},right{},whole{},changed{};
  CHECK(source.store.from_entries(a,2,left,source.err) && source.store.from_entries(a+2,2,right,source.err));
  CHECK(source.store.from_entries(a,4,whole,source.err) && source.store.from_entries(b,4,changed,source.err));
  CHECK(source.store.stored_nodes()==5);
  for (size_t i=0;i<512;++i) { genome_entry pair[]{{int32_t(100+4*i),0},{int32_t(101+4*i),1}};genome_handle historical{};CHECK(source.store.from_entries(pair,2,historical,source.err)); }
  const genome_handle orders[][5]{{left,whole,changed,right,whole},{whole,left,changed,right,whole}};
  for (const auto& order:orders) {
    fixture target,dense;target.initialize(backing,true);dense.initialize(backing,true);
    shared_genome_transfer transfer,control;error e{};CHECK(transfer.prepare_reachable(source.store,target.store,e)&&control.prepare(source.store,dense.store,e));
    genome_handle out[5]{};
    for (size_t i=0;i<5;++i) { genome_handle oracle{};CHECK(transfer.import(order[i],out[i],e)&&control.import(order[i],oracle,e));equal(target.store,out[i],dense.store,oracle); }
    const auto& m=transfer.metrics();CHECK(m.branches==5&&m.memo_hits==4&&m.intern_attempts==5&&m.new_branches==5&&m.roots==5&&transfer.imported_roots()==5&&m.map_bytes<517*8);
    CHECK(control.metrics().branches==m.branches&&control.metrics().memo_hits==m.memo_hits);
    entries(target.store,out[2],b,4);entries(target.store,out[4],a,4);
  }
  puts("reachable_transfer_literal_five_shared_branches_four_memohits_two_root_orders_exact_dense_outputs=checked");
}

void recursive_rehash_and_promotion(storage_backend backing) {
  for (unsigned historical=0;historical<2;++historical) {
    fixture source,target,dense;source.initialize(backing,true);target.initialize(backing,true);dense.initialize(backing,true);
    genome_entry expected[33]{};for (unsigned i=0;i<33;++i) expected[i]={int32_t(i+1),int32_t(i%4)};
    genome_handle root{};CHECK(source.store.from_entries(expected,33,root,source.err)&&source.store.stored_nodes()==32);
    if (historical) for (unsigned i=0;i<512;++i) {const genome_entry pair[]{{int32_t(100+4*i),1},{int32_t(101+4*i),2}};genome_handle unused{};CHECK(source.store.from_entries(pair,2,unused,source.err));}
    shared_genome_transfer transfer,control;error e{};genome_handle out{},oracle{},repeat{};
    CHECK(transfer.prepare_reachable(source.store,target.store,e)&&control.prepare(source.store,dense.store,e));
    CHECK(transfer.import(root,out,e)&&control.import(root,oracle,e));entries(target.store,out,expected,33);equal(target.store,out,dense.store,oracle);
    const auto& m=transfer.metrics();CHECK(m.memo_entries==32&&m.branches==32&&m.intern_attempts==32&&m.new_branches==32&&!m.failures);
    if (historical) CHECK(m.memo_grows==3&&!m.dense_promotions&&m.map_bytes==1024&&m.map_slots==64&&m.zeroed_bytes==1792&&m.memo_copy_bytes==384);
    else CHECK(m.dense_promotions==1&&m.map_bytes==256&&m.map_slots==32&&m.zeroed_bytes==256);
    CHECK(transfer.import(root,repeat,e)&&same(out,repeat)&&m.memo_hits==1&&m.memo_entries==32&&transfer.imported_roots()==2);
  }
  puts("reachable_transfer_one_root32_branches_recursive_sparse_rehashes_without_stale_slots_B32_directdense_exact_owned_dense_oracle=checked");
}

void independent_store_ids_and_growth(storage_backend backing) {
  fixture target; target.initialize(backing);genome_handle first{},second{};uint64_t numeric_id{};
  const genome_entry values[][2]{{{1,0},{2,1}},{{1,2},{2,3}}};
  for (size_t pass=0;pass<2;++pass) {
    fixture source;source.initialize(backing);genome_handle root{};CHECK(source.store.from_entries(values[pass],2,root,source.err));
    if (!pass) numeric_id=root.id;else CHECK(root.id==numeric_id);
    shared_genome_transfer transfer;error e{};CHECK(transfer.prepare_reachable(source.store,target.store,e)&&transfer.import(root,pass?second:first,e));
  }
  CHECK(first.id!=second.id);entries(target.store,first,values[0],2);entries(target.store,second,values[1],2);
  {
    fixture source;source.initialize(backing);genome_handle roots[64]{};pairs(source,roots,64);
    shared_genome_transfer transfer;error e{};genome_handle out{};CHECK(transfer.prepare_reachable(source.store,target.store,e)&&transfer.import(roots[0],out,e));
    const auto bytes=transfer.metrics().map_bytes;genome_handle extra{};const genome_entry later[]{{9001,1},{9002,2}};CHECK(source.store.from_entries(later,2,extra,source.err));
    CHECK(!transfer.prepared());genome_handle unchanged{91,92};CHECK(!transfer.import(roots[1],unchanged,e)&&e.code==errc::invalid_graph&&same(unchanged,{91,92})&&transfer.metrics().failures==1&&transfer.metrics().map_bytes==bytes&&transfer.imported_roots()==1);
    genome_entry expected[2]{};pair_entries(0,expected);entries(target.store,out,expected,2);
  }
  CHECK(!target.memory.scratch_current());entries(target.store,first,values[0],2);entries(target.store,second,values[1],2);
  puts("reachable_transfer_fresh_sessions_equal_numeric_foreign_IDs_not_ownership_growth_poison_preserves_currentroot_and_prior_outputs=checked");
}

void invalid_and_one_shot(storage_backend backing) {
  fixture source,target,copied;source.initialize(backing);target.initialize(backing);copied.initialize(backing,false,genome_mode::copied);
  genome_handle roots[64]{};pairs(source,roots,64);
  const genome_handle invalid[]{{0,1},{1,3},{65,2},{leaf_tag,1},{leaf_tag|4,2},{1,0}};
  for (auto bad:invalid) {
    shared_genome_transfer transfer;error e{};CHECK(transfer.prepare_reachable(source.store,target.store,e));genome_handle out{91,92};
    CHECK(!transfer.import(bad,out,e)&&e.code==errc::invalid_graph&&same(out,{91,92})&&!transfer.prepared()&&!transfer.bound_to(target.store)&&!transfer.valid_destination({}));
    CHECK(transfer.metrics().roots==1&&transfer.metrics().failures==1&&!transfer.metrics().branches&&!transfer.metrics().map_bytes&&!transfer.imported_roots());
    CHECK(!transfer.import(roots[0],out,e)&&same(out,{91,92})&&transfer.metrics().roots==2&&transfer.metrics().failures==1);
  }
  genome_store uninitialized{};
  for (unsigned mode=0;mode<5;++mode) {
    shared_genome_transfer transfer;error e{};
    const bool ok=mode==0?transfer.prepare_reachable(uninitialized,target.store,e):mode==1?transfer.prepare_reachable(source.store,uninitialized,e):mode==2?transfer.prepare_reachable(source.store,source.store,e):mode==3?transfer.prepare_reachable(copied.store,target.store,e):transfer.prepare_reachable(source.store,copied.store,e);
    CHECK(!ok&&!transfer.prepared()&&transfer.metrics().calls==1&&transfer.metrics().failures==1&&!transfer.metrics().map_bytes&&e.code==(mode>=3?errc::unsupported:errc::invalid_graph));
  }
  shared_genome_transfer transfer;error e{};CHECK(transfer.prepare_reachable(source.store,target.store,e)&&!transfer.prepare_reachable(source.store,target.store,e)&&!transfer.prepared()&&transfer.metrics().calls==2&&transfer.metrics().failures==1);
  puts("reachable_transfer_invalid_range_count_leaf_alias_modes_reprepare_poison_firstfailure_and_output_unchanged=checked");
}

void exact_promotion_and_overlap_quota(storage_backend backing) {
  fixture source;source.initialize(backing,true);genome_handle roots[64]{};pairs(source,roots,64);
  for (uint64_t available=799;available<=800;++available) {
    fixture target;target.initialize(backing,true);genome_handle existing[64]{};pairs(target,existing,64);
    // Every destination branch/index/chunk already exists. Only the transfer
    // map can allocate: sparse256+header16 overlaps dense512+header16=800B.
    CHECK(!target.memory.scratch_current()&&!target.memory.scratch_peak());
    const auto filler=target.memory.limit()-target.memory.current()-available;
    CHECK(target.memory.charge(filler,target.err));
    {
      shared_genome_transfer transfer;error e{};CHECK(transfer.prepare_reachable(source.store,target.store,e)&&!transfer.metrics().map_bytes);
      for (size_t i=0;i<8;++i) {genome_handle out{};CHECK(transfer.import(roots[i],out,e)&&same(out,existing[i]));}
      CHECK(transfer.metrics().map_slots==16&&transfer.metrics().map_bytes==256&&transfer.metrics().zeroed_bytes==256&&transfer.metrics().memo_entries==8&&target.memory.scratch_current()==272);
      genome_handle out{91,92};const bool okay=transfer.import(roots[8],out,e);const auto& m=transfer.metrics();
      if (available==799) {
        CHECK(!okay&&e.code==errc::resource_limit&&same(out,{91,92})&&!transfer.prepared()&&m.failures==1&&transfer.imported_roots()==8);
        CHECK(m.map_bytes==256&&m.zeroed_bytes==256&&m.memo_entries==8&&!m.dense_promotions&&target.memory.scratch_current()==272);
        CHECK(!transfer.import(roots[0],out,e)&&same(out,{91,92})&&m.failures==1);
      } else {
        CHECK(okay&&same(out,existing[8])&&transfer.prepared()&&!m.failures&&transfer.imported_roots()==9);
        CHECK(m.map_slots==64&&m.map_bytes==512&&m.zeroed_bytes==768&&m.memo_entries==9&&m.dense_promotions==1&&m.memo_copy_bytes==64);
        CHECK(target.memory.scratch_current()==528&&target.memory.scratch_peak()==800);
        for (size_t i=0;i<8;++i) {genome_handle repeated{};CHECK(transfer.import(roots[i],repeated,e)&&same(repeated,existing[i]));}
        CHECK(m.branches==9&&m.intern_attempts==9&&!m.new_branches&&m.intern_hits==9&&m.memo_hits==8);
      }
      CHECK(target.store.stored_nodes()==64&&source.store.stored_nodes()==64);
      for (size_t i=0;i<64;++i) {genome_entry expected[2]{};pair_entries(i,expected);entries(target.store,existing[i],expected,2);}
    }
    CHECK(!target.memory.scratch_current());target.memory.uncharge(filler);
  }
  // For B32, the first proposed sparse256B equals dense32*8B. It starts dense
  // on the first branch visit; empty/leaf preparation remains allocation-free.
  fixture small,target;small.initialize(backing);target.initialize(backing);genome_handle small_roots[32]{};pairs(small,small_roots,32);
  shared_genome_transfer transfer;error e{};genome_handle out{};CHECK(transfer.prepare_reachable(small.store,target.store,e)&&!transfer.metrics().map_bytes&&transfer.import(small_roots[0],out,e));
  CHECK(transfer.metrics().map_slots==32&&transfer.metrics().map_bytes==256&&transfer.metrics().zeroed_bytes==256&&transfer.metrics().dense_promotions==1&&transfer.metrics().memo_entries==1);
  genome_entry expected[2]{};pair_entries(0,expected);entries(target.store,out,expected,2);
  puts("reachable_transfer_B64_sparse256_to_equal_dense512_exact800_overlap_799_poison_rootout_unchanged_8mapped_copies64_prior_handles_B32_equality_starts_dense=checked");
}
} // namespace
int main() {
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};
  constexpr bool collision_modes[]{false,true};
  for (auto backing:backings) {
    for (bool collisions:collision_modes) unreachable_history_leaves_collisions_and_lifetime(backing,collisions);
    shared_subtries_and_permutations(backing);recursive_rehash_and_promotion(backing);independent_store_ids_and_growth(backing);invalid_and_one_shot(backing);exact_promotion_and_overlap_quota(backing);
  }
  puts("reachable genome transfer tests passed");
}
