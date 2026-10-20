#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/spr.hpp>
#include <ogi_phylo/working_fitch.hpp>

using namespace fitch_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("Borrowed anchored SPR assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
constexpr uint64_t none = spr_no_id;
constexpr uint64_t parents[]{none,0,1,2,2,3,3,4,4,1};
constexpr uint64_t permutation[]{6,3,8,0,7,4,9,2,1,5};
constexpr int32_t states[10][3]{{0,0,0},{2,1,3},{2,1,3},{2,1,3},{2,1,3},
  {0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,0,0}};
constexpr uint64_t clade_order[]{2,3,5,6,4,7,8};
uint64_t runtime(uint64_t id, bool reordered) { return reordered ? permutation[id] : id; }
bool source_fixture(graph& g, const load_options& options, error& err, bool reordered) {
  uint64_t changes{};
  for (uint64_t id=1; id<10; ++id)
    for (unsigned p=0; p<3; ++p) changes += states[id][p] != states[parents[id]][p];
  if (!g.initialize({.nodes=10,.edges=9,.mutations=changes,.alleles=changes,
      .strings=256,.samples=5,.annotations=2}, options, err)) return false;
  for (uint64_t i=0; i<256; ++i) g.strings[i]=uint8_t(32+i%91);
  g.strings[0]=g.strings[1]=g.strings[2]='A';
  g.reference_sequence={0,3}; g.reference_id={3,4}; g.newick={7,4};
  g.annotations[0]={40,13}; g.annotations[1]={100,31};
  uint64_t child_count[10]{}, clade[10]{}, sample{}, mutation{};
  for (uint64_t id=1; id<10; ++id) ++child_count[parents[id]];
  for (uint64_t id=0; id<10; ++id) {
    auto& n=g.nodes[runtime(id,reordered)]; n.source_id=id%2 ? -17 : 991;
    n.label={32,7}; n.annotations_begin=id%2; n.annotation_count=1;
    if (!child_count[id]) {
      g.strings[16+sample*2]='l'; g.strings[17+sample*2]=uint8_t('0'+sample);
      g.samples[sample]={16+sample*2,2}; n.samples_begin=sample; n.sample_count=1;
      n.compat_sample_present=id!=6; n.compat_sample=g.samples[sample++];
    }
    if (!id) continue;
    auto& edge=g.edges[reordered ? 9-id : id-1];
    edge={.source_id=id%2 ? -99 : 711,.parent=runtime(parents[id],reordered),
      .child=runtime(id,reordered),.clade=clade[parents[id]]++,
      .mutation_begin=mutation,.weight=id==2 ? -0.0f : float(id+1)};
    for (unsigned p=0; p<3; ++p) if (states[id][p]!=states[parents[id]][p]) {
      g.mutations[mutation]={.position=int32_t(p+1),.parent=states[parents[id]][p],
        .reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++]=states[id][p]; ++edge.mutation_count;
    }
  }
  return finalize_graph(g,options,err);
}
bool equal_handle(genome_handle a, genome_handle b) { return a.id==b.id && a.count==b.count; }
bool equal_weight(float a, float b) {
  uint32_t x{},y{}; memcpy(&x,&a,sizeof(x)); memcpy(&y,&b,sizeof(y)); return x==y;
}
bool equal_result(const spr_result& a, const spr_result& b) {
  if (a.src!=b.src || a.dst!=b.dst || a.old_parent!=b.old_parent ||
      a.old_destination_parent!=b.old_destination_parent || a.new_parent!=b.new_parent ||
      a.bridge_child!=b.bridge_child || a.removed_count!=b.removed_count ||
      a.new_count!=b.new_count || a.suppressed!=b.suppressed) return false;
  for (uint32_t i=0; i<a.removed_count; ++i) if (a.removed_edges[i]!=b.removed_edges[i]) return false;
  for (uint32_t i=0; i<a.new_count; ++i) if (a.new_edges[i]!=b.new_edges[i]) return false;
  return true;
}
bool equal_trees(const working_tree& a, const working_tree& b, error& err) {
  if (!a.usable() || !b.usable() || a.root()!=b.root() || a.tree_root()!=b.tree_root() ||
      a.node_slots()!=b.node_slots() || a.edge_slots()!=b.edge_slots() ||
      a.live_node_count()!=b.live_node_count() || a.live_edge_count()!=b.live_edge_count()) return false;
  for (uint64_t id=0; id<a.node_slots(); ++id) {
    const auto& x=a.node_at(id); const auto& y=b.node_at(id); int order{};
    if (x.parent_edge!=y.parent_edge || x.first_child!=y.first_child || x.last_child!=y.last_child ||
        x.child_count!=y.child_count || x.kind!=y.kind || x.active!=y.active ||
        !a.source()->genome_storage.compare(x.genome,b.source()->genome_storage,y.genome,order,err) || order)
      return false;
  }
  for (uint64_t id=0; id<a.edge_slots(); ++id) {
    const auto& x=a.edge_at(id); const auto& y=b.edge_at(id);
    if (x.parent!=y.parent || x.child!=y.child || x.previous!=y.previous || x.next!=y.next ||
        x.active!=y.active || !equal_weight(x.weight,y.weight)) return false;
  }
  return true;
}
struct original_records {
  spr_node nodes[80]{}; spr_edge edges[256]{};
  uint64_t node_count{},edge_count{},live_nodes{},live_edges{};
  explicit original_records(const working_tree& tree)
      :node_count{tree.node_slots()},edge_count{tree.edge_slots()},
       live_nodes{tree.live_node_count()},live_edges{tree.live_edge_count()} {
    CHECK(node_count<=80 && edge_count<=256);
    for (uint64_t i=0; i<node_count && i<80; ++i) memcpy(&nodes[i],&tree.node_at(i),sizeof(spr_node));
    for (uint64_t i=0; i<edge_count && i<256; ++i) memcpy(&edges[i],&tree.edge_at(i),sizeof(spr_edge));
  }
  bool restored(const working_tree& tree) const {
    if (tree.live_node_count()!=live_nodes || tree.live_edge_count()!=live_edges) return false;
    for (uint64_t i=0; i<node_count; ++i) if (memcmp(&nodes[i],&tree.node_at(i),sizeof(spr_node))) return false;
    for (uint64_t i=0; i<edge_count; ++i) if (memcmp(&edges[i],&tree.edge_at(i),sizeof(spr_edge))) return false;
    for (uint64_t i=node_count; i<tree.node_slots(); ++i) if (tree.node_at(i).active) return false;
    for (uint64_t i=edge_count; i<tree.edge_slots(); ++i) if (tree.edge_at(i).active) return false;
    return true;
  }
};
struct frozen_atlas {
  const anchored_source& atlas; anchored_source_metrics metrics;
  uint64_t allocations,live,copies;
  explicit frozen_atlas(const anchored_source& value):atlas{value},metrics{value.metrics()},
    allocations{value.memory()->allocation_count()},live{value.memory()->current()},
    copies{value.memory()->tracked_copy_bytes()} {}
  bool unchanged() const {
    return !memcmp(&metrics,&atlas.metrics(),sizeof(metrics)) &&
      allocations==atlas.memory()->allocation_count() && live==atlas.memory()->current() &&
      copies==atlas.memory()->tracked_copy_bytes();
  }
};
void crossing(storage_backend source_pool, storage_backend working_pool, genome_mode mode,
              bool reordered, bool collisions) {
  memory_budget sm{uint64_t{32}<<20},am{uint64_t{32}<<20},fm{uint64_t{32}<<20},
    wm{uint64_t{32}<<20},cm{uint64_t{32}<<20},om{uint64_t{32}<<20},qm{uint64_t{32}<<20};
  {
    load_options so{.memory=&sm,.storage=source_pool,.genomes=mode,.force_hash_collisions=collisions};
    auto ao=so; ao.memory=&am; auto fo=so; fo.memory=&fm;
    auto wo=so; wo.memory=&wm; wo.storage=working_pool; wo.max_nodes=40; wo.max_edges=39;
    auto co=wo; co.memory=&cm; auto oo=wo; oo.memory=&om;
    graph source{},owned{}; error err{};
    CHECK(source_fixture(source,so,err,reordered)); if (!source.finalized) return;
    anchored_source atlas{}; CHECK(atlas.initialize(source,71,ao,err));
    anchor_handle anchor{}; CHECK(atlas.prepare_anchor(runtime(2,reordered),anchor,err));
    anchored_extraction_metrics extraction{}; CHECK(atlas.extract(anchor,owned,fo,extraction,err));
    CHECK(atlas.verify(anchor,owned,fo,err));
    frozen frozen_source{source}; frozen_atlas atlas_frozen{atlas};
    working_tree borrowed{},control{};
    const auto copies=wm.tracked_copy_bytes();
    CHECK(borrowed.initialize(anchor,wo,err,{.additional_node_slots=32}));
    co.root_boundary={&owned.genome_storage,owned.nodes[owned.root].genome};
    CHECK(control.initialize(owned,co,err,{.additional_node_slots=32}));
    if (!borrowed.usable() || !control.usable()) return;
    CHECK(borrowed.root()==0 && borrowed.tree_root()==1 && borrowed.node_slots()==8 && borrowed.edge_slots()==7);
    CHECK(borrowed.metrics.initial_nodes==8 && borrowed.metrics.initial_edges==7 &&
      borrowed.metrics.working_index_bytes==40*2*sizeof(uint64_t) && wm.tracked_copy_bytes()==copies);
    CHECK(borrowed.source()==&source && borrowed.memory()==&wm && control.anchor_provenance()==nullptr);
    const auto* identity=borrowed.anchor_provenance(); CHECK(identity);
    if (!identity) return;
    CHECK(identity->generation==71 && identity->source_node==runtime(2,reordered) &&
      identity->source_parent==runtime(1,reordered) && identity->source_edge==anchor.source_edge() &&
      identity->preorder_begin==anchor.preorder_begin() && identity->preorder_end==anchor.preorder_end());
    const auto boundary=borrowed.boundary();
    CHECK(boundary.storage==&source.genome_storage &&
      equal_handle(boundary.genome,source.nodes[runtime(1,reordered)].genome));
    CHECK(borrowed.node_at(0).source_node==none && borrowed.node_at(0).kind==node_kind::ua &&
      equal_handle(borrowed.node_at(0).genome,boundary.genome));
    for (uint64_t i=0; i<7; ++i) CHECK(borrowed.node_at(i+1).source_node==runtime(clade_order[i],reordered));
    CHECK(borrowed.validate(err) && control.validate(err) && equal_trees(borrowed,control,err));
    const auto* first_node=&borrowed.node_at(1); const auto* first_edge=&borrowed.edge_at(0);
    uint64_t bs=2718,cs=2718;
    for (unsigned step=0; step<24; ++step) {
      original_records before{borrowed}; spr_result b{},c{}; spr_trial_token bt{},ct{};
      CHECK(borrowed.random_trial(bs,512,b,bt,err)); CHECK(control.random_trial(cs,512,c,ct,err));
      CHECK(bs==cs && equal_result(b,c) && equal_trees(borrowed,control,err));
      CHECK(borrowed.validate(err) && control.validate(err));
      working_fitch_metrics point{},stream{};
      CHECK(score_working_tree(borrowed,qm,{},point,err));
      CHECK(score_working_tree(borrowed,qm,{},working_fitch_leaf_access::stream,stream,err));
      CHECK(point.score==stream.score && point.ua_score==stream.ua_score && !qm.current());
      if (step%3) {
        CHECK(borrowed.rollback_trial(bt,err) && control.rollback_trial(ct,err));
        CHECK(before.restored(borrowed));
      } else CHECK(borrowed.commit_trial(bt,err) && control.commit_trial(ct,err));
      CHECK(equal_trees(borrowed,control,err) && borrowed.anchor_provenance()==identity &&
        equal_handle(borrowed.boundary().genome,boundary.genome));
      if (step==3) borrowed.metrics={}; // Public observations never redefine boundary/provenance.
      if (step==23) {
        graph out{}; CHECK(borrowed.snapshot(out,oo,err)); CHECK(borrowed.verify_snapshot(out,err));
        auto validated=oo; validated.root_boundary=boundary;
        CHECK(validate_semantics(out,validated,err) && validate_semantics_dense(out,validated,err));
        CHECK(out.nodes[out.root].source_id==0 && out.nodes[out.root].kind==node_kind::ua &&
          out.nodes[out.root].sample_count==0 && out.nodes[out.root].annotation_count==0 &&
          out.nodes[out.root].label.size==0);
      }
    }
    CHECK(first_node==&borrowed.node_at(1) && first_edge==&borrowed.edge_at(0));
    CHECK(frozen_source.unchanged(source) && atlas_frozen.unchanged());
  }
  CHECK(!sm.current() && !am.current() && !fm.current() && !wm.current() && !cm.current() && !om.current() && !qm.current());
}
void guards(storage_backend pool) {
  memory_budget sm{uint64_t{32}<<20},am{uint64_t{32}<<20},wm{uint64_t{32}<<20};
  load_options so{.memory=&sm},ao{.memory=&am},wo{.memory=&wm,.storage=pool};
  graph source{}; error err{}; CHECK(source_fixture(source,so,err,true));
  anchored_source atlas{}; CHECK(atlas.initialize(source,9,ao,err));
  anchor_handle anchor{},blank{}; CHECK(atlas.prepare_anchor(runtime(2,true),anchor,err));
  frozen saved{source}; frozen_atlas atlas_saved{atlas};
  for (unsigned variant=0; variant<12; ++variant) {
    auto bad=wo;
    if (variant==0) bad.memory=nullptr;
    if (variant==1) bad.workers=0;
    if (variant==2) bad.workers=257;
    if (variant==3) bad.storage=storage_backend(99);
    if (variant==4) bad.genomes=genome_mode(99);
    if (variant==5) bad.max_nodes=7;
    if (variant==6) bad.max_edges=6;
    if (variant==7) bad.root_boundary.genome={1,1};
    if (variant==8) bad.memory=&sm;
    if (variant==9) bad.memory=&am;
    if (variant==10) bad.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    working_tree tree{}; const auto allocations=wm.allocation_count();
    CHECK(!tree.initialize(variant==11 ? blank : anchor,bad,err));
    CHECK(!tree.usable() && tree.memory()==nullptr && tree.node_slots()==0 &&
      tree.boundary().storage==nullptr && tree.anchor_provenance()==nullptr &&
      wm.allocation_count()==allocations);
    CHECK(tree.initialize(anchor,wo,err));
  }
  {
    working_tree tree{}; CHECK(!tree.initialize(anchor,wo,err,{.additional_node_slots=none}));
    CHECK(err.code==errc::overflow && !tree.memory() && tree.node_slots()==0);
    CHECK(tree.initialize(anchor,wo,err));
    const auto allocations=wm.allocation_count(); CHECK(!tree.initialize(anchor,wo,err));
    CHECK(tree.usable() && wm.allocation_count()==allocations);
  }
  {
    memory_budget zero{0}; auto tiny=wo; tiny.memory=&zero; working_tree tree{};
    CHECK(!tree.initialize(anchor,tiny,err)); CHECK(err.code==errc::resource_limit && !tree.usable());
    CHECK(!zero.current() && tree.memory()==&zero && tree.node_slots()==0);
    CHECK(tree.initialize(anchor,wo,err)); // Allocation failure before impl publication is retryable.
  }
  // The entire source can exceed caller caps; only selected topology is owned.
  {
    auto local=wo; local.max_nodes=2; local.max_edges=1;
    anchor_handle leaf{}; CHECK(atlas.prepare_anchor(runtime(5,true),leaf,err));
    working_tree tree{}; CHECK(tree.initialize(leaf,local,err)); CHECK(tree.validate(err));
    CHECK(tree.live_node_count()==2 && tree.live_edge_count()==1 && tree.tree_root()==1);
    uint64_t state=1979; spr_result move{}; spr_trial_token token{};
    CHECK(!tree.random_trial(state,8,move,token,err) && tree.node_slots()==2 && !tree.trial_pending());
  }
  // An empty source-parent genome remains an explicit inherited boundary.
  {
    anchor_handle all{}; CHECK(atlas.prepare_anchor(runtime(1,true),all,err));
    working_tree tree{}; CHECK(tree.initialize(all,wo,err));
    CHECK(tree.live_node_count()==10 && tree.boundary().storage==&source.genome_storage && !tree.boundary().genome.count);
    CHECK(tree.validate(err));
  }
  CHECK(saved.unchanged(source) && atlas_saved.unchanged());
}
void lifetime(storage_backend pool, genome_mode mode) {
  memory_budget output_memory{uint64_t{32}<<20};
  load_options oo{.memory=&output_memory,.storage=pool,.genomes=mode}; graph output{}; error err{};
  {
    memory_budget sm{uint64_t{32}<<20},wm{uint64_t{32}<<20},qm{uint64_t{32}<<20};
    load_options so{.memory=&sm,.storage=pool,.genomes=mode}; auto wo=so; wo.memory=&wm;
    graph source{}; CHECK(source_fixture(source,so,err,true)); working_tree tree{};
    {
      memory_budget am{uint64_t{32}<<20},external_memory{uint64_t{32}<<20};
      auto ao=so; ao.memory=&am; auto external_options=so; external_options.memory=&external_memory;
      anchored_source atlas{}; CHECK(atlas.initialize(source,19,ao,err)); anchor_handle anchor{};
      CHECK(atlas.prepare_anchor(runtime(2,true),anchor,err)); graph external{}; anchored_extraction_metrics m{};
      CHECK(atlas.extract(anchor,external,external_options,m,err));
      wo.root_boundary={&external.genome_storage,external.nodes[external.root].genome};
      CHECK(tree.initialize(anchor,wo,err,{.additional_node_slots=8}));
    }
    // Atlas, handle, and the caller's equal-but-foreign seed have all died.
    CHECK(tree.anchor_provenance() && tree.anchor_provenance()->generation==19);
    CHECK(tree.boundary().storage==&source.genome_storage && tree.validate(err));
    tree.metrics={}; working_fitch_metrics scored{};
    CHECK(score_working_tree(tree,qm,{},working_fitch_leaf_access::stream,scored,err));
    uint64_t state=71; spr_result move{}; spr_trial_token token{};
    CHECK(tree.random_trial(state,512,move,token,err)); CHECK(tree.rollback_trial(token,err));
    CHECK(tree.snapshot(output,oo,err) && tree.verify_snapshot(output,err));
  }
  // The independently owned result also survives all borrowed owners.
  auto validate=oo; validate.root_boundary={&output.genome_storage,output.nodes[output.root].genome};
  CHECK(validate_semantics(output,validate,err) && validate_semantics_dense(output,validate,err));
  CHECK(base(output,output.root,1)==2 && base(output,output.root,2)==1 && base(output,output.root,3)==3);
}
}
int main() {
  for (auto source_pool:pools) for (auto working_pool:pools) for (auto mode:modes)
    for (bool reordered:booleans) for (bool collisions:booleans)
      crossing(source_pool,working_pool,mode,reordered,collisions);
  for (auto pool:pools) { guards(pool); for (auto mode:modes) lifetime(pool,mode); }
  if (!failures) printf("Borrowed anchored SPR local ownership/boundary/trials passed\n");
  return failures ? 1 : 0;
}
