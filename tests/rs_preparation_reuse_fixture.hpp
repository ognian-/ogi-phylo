#pragma once
#include "rs_part_family_fixture.hpp"
#include <ogi_phylo/rs_part_family.hpp>
#include <ogi_phylo/larch3_workspace.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent literal trees and exhaustive internal-state assignments come
// from the held fixture, never from the new preparation or reuse machinery.
namespace preparation356 {
using namespace ogi_phylo;
namespace literal = rs_part_family_test;
namespace l = larch3;
constexpr uint64_t mib = uint64_t{1} << 20;
constexpr uint64_t none = __UINT64_MAX__;
inline const char* phase = "setup";
[[noreturn]] inline void fail_at(const char* text, int line) {
  fprintf(stderr, "preparation356:%d %s phase=%s\n", line, text, phase);
  abort();
}
#define REQUIRE356(x) do { if (!(x)) ::preparation356::fail_at(#x, __LINE__); } while (false)
inline byte_view text(const char* s) {
  return {reinterpret_cast<const uint8_t*>(s), strlen(s)};
}
inline void make_fold(rs_fold& out, memory_budget& memory,
                      const literal::tree& t, const literal::data& input,
                      storage_backend storage = storage_backend::chain,
                      bool permute = false) {
  memory_budget raw{32*mib};
  {
    graph g{};
    error e{};
    rs_fold_metrics built{};
    const load_options options{.memory=&raw, .storage=storage, .force_hash_collisions=true};
    REQUIRE356(literal::fixture(g, options, e, t, input, permute));
    REQUIRE356(out.initialize(g, {.memory=&memory, .storage=storage, .force_hash_collisions=true},
      rs_normalization::input_order_left_comb, {}, built, e));
    REQUIRE356(out.usable() && out.node_count()==15 && out.observations().leaf_count()==8);
  }
  REQUIRE356(!raw.current());
}
inline int copy_literal(const rs_fold& fold, uint64_t id,
                        literal::tree& out, uint64_t& leaves) {
  const auto* n = fold.node(id);
  REQUIRE356(n);
  if (n->logical_leaf != none) {
    REQUIRE356(n->logical_leaf < 8 && !n->partition_count);
    const auto bit = uint64_t{1} << n->logical_leaf;
    REQUIRE356(!(leaves & bit));
    leaves |= bit;
    return int(n->logical_leaf);
  }
  REQUIRE356(n->partition_count == 1);
  const auto* p = fold.partition(n->partitions_begin);
  REQUIRE356(p && p->slot_count==2);
  const auto* a = fold.slot(p->slots_begin);
  const auto* b = fold.slot(p->slots_begin+1);
  REQUIRE356(a && b && a->alternative_count==1 && b->alternative_count==1);
  const int left=copy_literal(fold,fold.alternative(a->alternatives_begin),out,leaves);
  const int right=copy_literal(fold,fold.alternative(b->alternatives_begin),out,leaves);
  return literal::join(out,left,right);
}
inline literal::tree read_literal(const rs_fold& fold) {
  literal::tree out{};
  for(unsigned i=0;i<8;++i)out.nodes[i].leaf=int(i);
  uint64_t leaves{};
  out.root=copy_literal(fold,fold.root(),out,leaves);
  REQUIRE356(out.count==15 && out.root==14 && leaves==255);
  for(unsigned i=8;i<15;++i)
    if(literal::members(out,int(i))==63)out.anchor=int(i);
  return out;
}
inline bool same_tree(const literal::tree& a,int ai,const literal::tree& b,int bi) {
  const auto& x=a.nodes[unsigned(ai)];const auto& y=b.nodes[unsigned(bi)];
  if(x.leaf>=0||y.leaf>=0)return x.leaf==y.leaf;
  return same_tree(a,x.left,b,y.left)&&same_tree(a,x.right,b,y.right);
}
inline void observations(const rs_fold& fold,const literal::data& data) {
  REQUIRE356(fold.observations().leaf_count()==8 && fold.observations().site_count()==data.sites);
  const auto identity=fold.observations().reference_identity();
  REQUIRE356(identity.size==strlen(data.identity) && !memcmp(identity.data,data.identity,identity.size));
  error e{};
  for(unsigned leaf=0;leaf<8;++leaf) {
    char name[64]{};
    const int size=snprintf(name,sizeof name,"family-complete-original-leaf-%c",'a'+int(leaf));
    const auto actual=fold.name(leaf);
    REQUIRE356(size>0 && actual.size==unsigned(size) && !memcmp(actual.data,name,actual.size));
    for(uint64_t s=0;s<data.sites;++s) {
      uint8_t mask{};
      REQUIRE356(fold.mask(leaf,s+1,mask,e) && mask==data.masks[leaf][s]);
      const auto* c=fold.observations().class_info(fold.observations().site_class(s+1));
      REQUIRE356(c && c->reference==data.reference[s]);
    }
  }
  uint64_t weights{};
  for(uint64_t c=0;c<fold.observations().class_count();++c) {
    const auto* row=fold.observations().class_info(c);
    REQUIRE356(row && row->weight);
    weights+=row->weight;
  }
  REQUIRE356(weights==data.sites);
}
inline literal::objective verify(const rs_fold& fold,const literal::tree& expected,
                                 const literal::data& data) {
  const auto got=read_literal(fold);
  REQUIRE356(same_tree(got,got.root,expected,expected.root));
  observations(fold,data);
  const auto independent=literal::exhaustive(expected,data);
  memory_budget query{32*mib};error e{};rs_score_metrics score{};
  REQUIRE356(fold.score({},score,e,&query) && score.completed);
  REQUIRE356(score.score==independent.total && score.ua_score==independent.ua);
  REQUIRE356(!query.current() && !query.scratch_current());
  return independent;
}
inline l::workspace_options options(storage_backend storage=storage_backend::chain) {
  l::workspace_options o{};o.storage=storage;o.workers=1;o.aggregate_bytes=512*mib;
  o.controller_bytes=32*mib;o.seed_bytes=16*mib;o.working_bytes=16*mib;
  o.score_bytes=16*mib;o.merge_bytes=32*mib;o.output_bytes=16*mib;
  o.max_nodes=2048;o.max_edges=4096;o.max_node_site_work=1000000000;o.tile_sites=2;
  return o;
}
inline l::rs_fold_handle load(l::workspace& w,const char* name,const char* path) {
  error e{};l::object_handle raw{};l::rs_fold_handle fold{};l::resident_rs_fold_report report{};
  REQUIRE356(w.load("raw",path,raw,e));
  REQUIRE356(w.create_rs_fold(name,raw,rs_normalization::input_order_left_comb,{},fold,report,e));
  REQUIRE356(w.drop_graph(raw,e));return fold;
}
inline void write(const char* path,const literal::tree& t,const literal::data& data) {
  memory_budget memory{32*mib};
  {graph g{};error e{};REQUIRE356(literal::fixture(g,{.memory=&memory},e,t,data));
   REQUIRE356(save_native(g,path,memory,e));}
  REQUIRE356(!memory.current());
}
inline void same_bank(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b) {
  REQUIRE356(a.version==b.version && a.donor_count==b.donor_count && a.anchor_cut==b.anchor_cut);
  REQUIRE356(a.family.derivations==b.family.derivations && a.family.partition_count==b.family.partition_count);
  REQUIRE356(a.family.seed_score==b.family.seed_score && a.family.seed_ua_score==b.family.seed_ua_score);
  REQUIRE356(a.cursor_available==b.cursor_available && a.next_rng_state==b.next_rng_state && a.lineage_rounds==b.lineage_rounds);
  REQUIRE356(a.owned_bytes==b.owned_bytes && a.reserved_bytes==b.reserved_bytes);
}
} // namespace preparation356
