#include <ogi_phylo/spr.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/working_fitch.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line) { if (!value) { printf("SPR trial assertion failed at %d\n",line); ++failures; } }
#define CHECK(value) check(bool(value),__LINE__)
constexpr auto none = spr_no_id;
constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
constexpr bool booleans[]{false,true};
constexpr uint64_t parents[]{none,0,1,1,1,2,2,3,3,3};
constexpr int32_t states[]{0,0,1,2,3,1,0,2,3,0};

bool fixture(graph& source,const load_options& options,error& err) {
  uint64_t mutations{};
  for (uint64_t i=1;i<10;++i) mutations += states[i] != states[parents[i]];
  if (!source.initialize({.nodes=10,.edges=9,.mutations=mutations,.alleles=mutations,
                         .strings=11,.samples=6},options,err)) return false;
  for (uint64_t i=0;i<11;++i) source.strings[i]=uint8_t("ACGTabcdefr"[i]);
  source.reference_sequence={0,4}; source.reference_id={10,1};
  uint64_t offset{},clades[10]{};
  for (uint64_t i=0;i<10;++i) {
    auto& node=source.nodes[i]; node.source_id=int64_t(17*i-3);
    if (i>=4) { node.samples_begin=i-4; node.sample_count=1; node.compat_sample_present=true;
      node.compat_sample={i,1}; source.samples[i-4]={i,1}; }
    if (!i) continue;
    auto& edge=source.edges[i-1];
    edge={.source_id=int64_t(71*i),.parent=parents[i],.child=i,.clade=clades[parents[i]]++,
          .mutation_begin=offset,.weight=i<=2?-0.0f:float(i+3)};
    if (states[i]!=states[parents[i]]) {
      edge.mutation_count=1;
      source.mutations[offset]={.position=1,.parent=states[parents[i]],.alleles_begin=offset,.allele_count=1};
      source.alleles[offset++]=states[i];
    }
  }
  return finalize_graph(source,options,err);
}

struct frozen {
  memory_budget memory{uint64_t{1}<<20};
  buffer<spr_node> nodes{memory}; buffer<spr_edge> edges{memory};
  buffer<const spr_node*> node_addresses{memory}; buffer<const spr_edge*> edge_addresses{memory};
  uint64_t root{},tree_root{},live_nodes{},live_edges{};
  explicit frozen(const working_tree& tree):root{tree.root()},tree_root{tree.tree_root()},
      live_nodes{tree.live_node_count()},live_edges{tree.live_edge_count()} {
    error err{};
    CHECK(nodes.resize(size_t(tree.node_slots()),err) && edges.resize(size_t(tree.edge_slots()),err));
    CHECK(node_addresses.resize(nodes.size(),err) && edge_addresses.resize(edges.size(),err));
    for (size_t i=0;i<nodes.size();++i) {
      memcpy(&nodes[i],&tree.node_at(i),sizeof(spr_node)); node_addresses[i]=&tree.node_at(i);
    }
    for (size_t i=0;i<edges.size();++i) {
      memcpy(&edges[i],&tree.edge_at(i),sizeof(spr_edge)); edge_addresses[i]=&tree.edge_at(i);
    }
  }
  bool restored(const working_tree& tree) const {
    if (tree.root()!=root || tree.tree_root()!=tree_root || tree.live_node_count()!=live_nodes ||
        tree.live_edge_count()!=live_edges || tree.node_slots()<nodes.size() || tree.edge_slots()<edges.size()) return false;
    for (size_t i=0;i<nodes.size();++i)
      if (&tree.node_at(i)!=node_addresses[i] || memcmp(&nodes[i],&tree.node_at(i),sizeof(spr_node))) return false;
    for (size_t i=0;i<edges.size();++i)
      if (&tree.edge_at(i)!=edge_addresses[i] || memcmp(&edges[i],&tree.edge_at(i),sizeof(spr_edge))) return false;
    for (uint64_t i=nodes.size();i<tree.node_slots();++i) if (tree.node_at(i).active) return false;
    for (uint64_t i=edges.size();i<tree.edge_slots();++i) if (tree.edge_at(i).active) return false;
    return true;
  }
};

bool same_result(const spr_result& a,const spr_result& b) {
  if (a.src!=b.src || a.dst!=b.dst || a.old_parent!=b.old_parent || a.old_destination_parent!=b.old_destination_parent ||
      a.new_parent!=b.new_parent || a.bridge_child!=b.bridge_child || a.removed_count!=b.removed_count ||
      a.new_count!=b.new_count || a.suppressed!=b.suppressed) return false;
  for (uint32_t i=0;i<a.removed_count;++i) if (a.removed_edges[i]!=b.removed_edges[i]) return false;
  for (uint32_t i=0;i<a.new_count;++i) if (a.new_edges[i]!=b.new_edges[i]) return false;
  return true;
}
bool same_records(const working_tree& a,const working_tree& b) {
  if (a.node_slots()!=b.node_slots() || a.edge_slots()!=b.edge_slots() ||
      a.live_node_count()!=b.live_node_count() || a.live_edge_count()!=b.live_edge_count()) return false;
  for (uint64_t i=0;i<a.node_slots();++i) {
    const auto& x=a.node_at(i); const auto& y=b.node_at(i);
    if (x.source_node!=y.source_node || x.parent_edge!=y.parent_edge || x.first_child!=y.first_child ||
        x.last_child!=y.last_child || x.child_count!=y.child_count || x.genome.id!=y.genome.id ||
        x.genome.count!=y.genome.count || x.kind!=y.kind || x.active!=y.active) return false;
  }
  for (uint64_t i=0;i<a.edge_slots();++i) {
    const auto& x=a.edge_at(i); const auto& y=b.edge_at(i); uint32_t xb{},yb{};
    memcpy(&xb,&x.weight,4); memcpy(&yb,&y.weight,4);
    if (x.parent!=y.parent || x.child!=y.child || x.previous!=y.previous || x.next!=y.next ||
        x.active!=y.active || xb!=yb) return false;
  }
  return true;
}

void matrix(storage_backend pool,genome_mode mode,bool collisions,bool from_view) {
  memory_budget source_memory{uint64_t{32}<<20},working_memory{uint64_t{16}<<20},other_memory{uint64_t{16}<<20};
  {
    load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode,.force_hash_collisions=collisions};
    auto options=source_options; options.memory=&working_memory;
    auto other_options=options; other_options.memory=&other_memory;
    graph source{}; error err{}; CHECK(fixture(source,source_options,err)); if (!source.finalized) return;
    working_tree tree{};
    if (from_view) {
      memory_budget selection_memory{uint64_t{4}<<20}; auto selection_options=options; selection_options.memory=&selection_memory;
      tree_sampler sampler{}; sampled_tree_view view{}; sampling_metrics selected{};
      CHECK(sampler.initialize(source,selection_options,err));
      CHECK(sampler.sample_view(1979,12,view,selection_options,selected,err));
      CHECK(tree.initialize(view,options,err,{.additional_node_slots=64}));
    } else CHECK(tree.initialize(source,options,err,{.additional_node_slots=64}));
    if (!tree.usable()) return;
    const auto source_allocations=source_memory.allocation_count(),source_live=source_memory.current();
    const auto source_copies=source_memory.tracked_copy_bytes(); const auto source_metrics=source.metrics;
    const auto source_genomes=source.genome_storage.metrics();
    frozen original{tree};
    // Full-tree sampled IDs need not equal original graph IDs; select these
    // branches through source_node provenance instead of assuming dense order.
    auto id=[&](uint64_t source_id) { for (uint64_t i=0;i<tree.node_slots();++i)
      if (tree.node_at(i).source_node==source_id) return i; return none; };
    constexpr uint64_t proposals[][2]{{5,7},{8,4},{6,1}};
    for (const auto& proposal:proposals) {
      spr_result result{}; spr_trial_token token{};
      CHECK(tree.begin_trial(id(proposal[0]),id(proposal[1]),result,token,err)); CHECK(tree.trial_pending());
      CHECK(tree.validate(err));
      memory_budget output_memory{uint64_t{16}<<20},query_memory{uint64_t{4}<<20};
      auto output_options=options; output_options.memory=&output_memory; graph snapshot{};
      CHECK(tree.snapshot(snapshot,output_options,err) && tree.verify_snapshot(snapshot,err));
      CHECK(validate_semantics(snapshot,output_options,err));
      working_fitch_metrics scored{}; CHECK(score_working_tree(tree,query_memory,{},scored,err));
      const auto before=tree.metrics;
      spr_result unchanged{.src=777,.dst=888}; spr_trial_token unused{}; uint64_t random=0;
      CHECK(!tree.apply(id(5),id(7),unchanged,err));
      CHECK(!tree.begin_trial(id(5),id(7),unchanged,unused,err));
      CHECK(!tree.random_step(random,1000,unchanged,err) && random==0);
      CHECK(!tree.random_trial(random,1000,unchanged,unused,err) && random==0);
      CHECK(unchanged.src==777 && unchanged.dst==888 && !memcmp(&before,&tree.metrics,sizeof(before)));
      const auto headroom=working_memory.limit()-working_memory.current(); CHECK(working_memory.charge(headroom,err));
      const auto allocations=working_memory.allocation_count();
      const auto copied=token; CHECK(tree.rollback_trial(copied,err));
      CHECK(!tree.trial_pending() && working_memory.allocation_count()==allocations && original.restored(tree));
      working_memory.uncharge(headroom);
      const auto resolved=tree.metrics;
      CHECK(!tree.commit_trial(token,err) && !tree.rollback_trial(token,err));
      CHECK(!memcmp(&resolved,&tree.metrics,sizeof(resolved)) && original.restored(tree));
    }
    CHECK(tree.metrics.trial_started==3 && tree.metrics.trial_rolled_back==3 && !tree.metrics.trial_committed);
    // Each fresh untouched clone has the original inventory and no tombstone
    // IDs. Exact src/dst/RNG continuation therefore tests rollback's draw order
    // independently of another call to the production rollback implementation.
    uint64_t random=1979;
    for (unsigned trial=0;trial<24;++trial) {
      working_tree untouched{};
      if (from_view) {
        memory_budget selection_memory{uint64_t{4}<<20}; auto selection_options=options; selection_options.memory=&selection_memory;
        tree_sampler sampler{}; sampled_tree_view view{}; sampling_metrics selected{};
        CHECK(sampler.initialize(source,selection_options,err));
        CHECK(sampler.sample_view(1979,12,view,selection_options,selected,err));
        CHECK(untouched.initialize(view,other_options,err));
      } else CHECK(untouched.initialize(source,other_options,err));
      auto control_random=random; spr_result candidate{},control{}; spr_trial_token token{};
      CHECK(tree.random_trial(random,1000,candidate,token,err));
      CHECK(untouched.random_step(control_random,1000,control,err));
      CHECK(random==control_random && candidate.src==control.src && candidate.dst==control.dst &&
            candidate.suppressed==control.suppressed && candidate.bridge_child==control.bridge_child);
      CHECK(candidate.new_parent>control.new_parent);
      const auto allocations=working_memory.allocation_count(); CHECK(tree.rollback_trial(token,err));
      CHECK(original.restored(tree) && working_memory.allocation_count()==allocations);
    }
    CHECK(tree.validate(err));
    // Source setup for the additional untouched clones can allocate temporary
    // validation scratch; it must leave live source owners and payloads alone.
    CHECK(source_memory.current()==source_live && source_memory.tracked_copy_bytes()==source_copies);
    CHECK(source_memory.allocation_count()>=source_allocations && !memcmp(&source_metrics,&source.metrics,sizeof(source_metrics)));
    CHECK(!memcmp(&source_genomes,&source.genome_storage.metrics(),sizeof(source_genomes)));
  }
  CHECK(!source_memory.current() && !working_memory.current() && !other_memory.current());
}

void commits_and_tokens(storage_backend pool) {
  memory_budget source_memory{uint64_t{16}<<20},a_memory{uint64_t{8}<<20},b_memory{uint64_t{8}<<20};
  {
    load_options source_options{.memory=&source_memory,.storage=pool}; error err{}; graph source{};
    CHECK(fixture(source,source_options,err)); auto ao=source_options; ao.memory=&a_memory; auto bo=source_options; bo.memory=&b_memory;
    working_tree a{},b{}; CHECK(a.initialize(source,ao,err,{.additional_node_slots=32})); CHECK(b.initialize(source,bo,err));
    spr_trial_token empty{}; const auto initial=a.metrics;
    CHECK(!a.commit_trial(empty,err) && !a.rollback_trial(empty,err)); CHECK(!memcmp(&initial,&a.metrics,sizeof(initial)));
    uint64_t a_random=0,b_random=0; spr_trial_token stale{};
    for (unsigned i=0;i<24;++i) {
      spr_result x{},y{}; spr_trial_token token{}; CHECK(a.random_trial(a_random,1000,x,token,err));
      CHECK(b.random_step(b_random,1000,y,err)); CHECK(a_random==b_random && same_result(x,y) && same_records(a,b));
      const auto allocations=a_memory.allocation_count(); CHECK(a.commit_trial(token,err));
      CHECK(!a.trial_pending() && a_memory.allocation_count()==allocations && same_records(a,b)); stale=token;
    }
    CHECK(a.metrics.trial_started==24 && a.metrics.trial_committed==24 && !a.metrics.trial_rolled_back);
    // The most recently committed graft is the final active inventory entry.
    // Suppressing it covers swap-removal's victim==last special case exactly.
    const auto last_graft=a.node_slots()-1; frozen before_last{a}; bool found{};
    for (auto edge=a.node_at(last_graft).first_child;edge!=none && !found;edge=a.edge_at(edge).next) {
      const auto src=a.edge_at(edge).child;
      for (uint64_t dst=0;dst<a.node_slots() && !found;++dst) {
        spr_result x{},y{}; spr_trial_token ta{},tb{};
        if (!a.begin_trial(src,dst,x,ta,err)) continue;
        found=true; CHECK(x.suppressed && x.old_parent==last_graft);
        CHECK(b.begin_trial(src,dst,y,tb,err) && same_result(x,y));
        CHECK(a.rollback_trial(ta,err) && b.rollback_trial(tb,err));
        CHECK(before_last.restored(a) && same_records(a,b));
      }
    }
    CHECK(found);
    spr_result x{},y{}; spr_trial_token ta{},tb{}; CHECK(a.random_trial(a_random,1000,x,ta,err));
    CHECK(b.random_trial(b_random,1000,y,tb,err)); const auto before=a.metrics; frozen pending{a};
    CHECK(!a.commit_trial(tb,err) && !a.rollback_trial(tb,err));
    CHECK(!a.commit_trial(stale,err) && !a.rollback_trial(empty,err));
    CHECK(a.trial_pending() && b.trial_pending() && pending.restored(a) && !memcmp(&before,&a.metrics,sizeof(before)));
    CHECK(a.rollback_trial(ta,err) && b.rollback_trial(tb,err)); CHECK(same_records(a,b));
    CHECK(a.validate(err) && b.validate(err));
    // Deliberately destroy one pending owner: token destruction does nothing,
    // and owner destruction still releases all topology storage.
    { working_tree pending_owner{}; CHECK(pending_owner.initialize(source,ao,err));
      spr_trial_token token{}; spr_result result{}; CHECK(pending_owner.begin_trial(5,7,result,token,err)); }
  }
  CHECK(!source_memory.current() && !a_memory.current() && !b_memory.current());
}

void quota_staging(storage_backend pool) {
  memory_budget source_memory{uint64_t{16}<<20},memory{uint64_t{2}<<20};
  {
    load_options source_options{.memory=&source_memory}; error err{}; graph source{}; CHECK(fixture(source,source_options,err));
    load_options options{.memory=&memory,.storage=pool};
    { working_tree before_append{}; CHECK(before_append.initialize(source,options,err)); frozen original{before_append};
      const auto headroom=memory.limit()-memory.current(); CHECK(memory.charge(headroom,err));
      spr_result result{.src=777}; spr_trial_token token{};
      CHECK(!before_append.begin_trial(5,7,result,token,err) && err.code==errc::resource_limit);
      CHECK(!before_append.trial_pending() && result.src==777 && original.restored(before_append));
      CHECK(before_append.node_slots()==original.nodes.size() && before_append.edge_slots()==original.edges.size());
      memory.uncharge(headroom); CHECK(before_append.begin_trial(5,7,result,token,err));
      CHECK(before_append.rollback_trial(token,err) && before_append.validate(err)); }
    working_tree tree{}; CHECK(tree.initialize(source,options,err,{.additional_node_slots=300}));
    spr_trial_token token{};
    // 9 + 253*4 = 1021 old edge slots. The next trial stages its graft
    // and three edges in already allocated chunks, then fails acquiring the
    // fourth edge's chunk. No published records may change at that boundary.
    for (unsigned i=0;i<253;++i) { spr_result result{}; CHECK(tree.begin_trial(5,7,result,token,err));
      CHECK(tree.rollback_trial(token,err)); }
    CHECK(tree.edge_slots()==1021); frozen original{tree};
    unsigned char old_token[sizeof(token)]{}; memcpy(old_token,&token,sizeof(token));
    const auto headroom=memory.limit()-memory.current(); CHECK(memory.charge(headroom,err));
    spr_result result{.src=777,.dst=888};
    CHECK(!tree.begin_trial(5,7,result,token,err) && err.code==errc::resource_limit);
    CHECK(result.src==777 && result.dst==888 && !memcmp(old_token,&token,sizeof(token)));
    CHECK(!tree.trial_pending() && tree.node_slots()==original.nodes.size()+1 && tree.edge_slots()==1024);
    CHECK(original.restored(tree)); memory.uncharge(headroom); CHECK(tree.validate(err));
    const auto next_id=tree.node_slots(); CHECK(tree.begin_trial(5,7,result,token,err));
    CHECK(result.new_parent==next_id); CHECK(tree.rollback_trial(token,err));
    CHECK(original.restored(tree) && tree.validate(err) && tree.metrics.budget_failures==1);
  }
  CHECK(!source_memory.current() && !memory.current());
}

void exhaustion() {
  memory_budget memory{uint64_t{4}<<20}; load_options options{.memory=&memory}; error err{}; graph source{};
  CHECK(source.initialize({.nodes=2,.edges=1,.strings=2,.samples=1},options,err));
  source.strings[0]='A'; source.strings[1]='x'; source.reference_sequence={0,1}; source.samples[0]={1,1};
  source.nodes[1].sample_count=1; source.edges[0]={.parent=0,.child=1}; CHECK(finalize_graph(source,options,err));
  working_tree tree{}; CHECK(tree.initialize(source,options,err)); frozen original{tree};
  spr_trial_token token{}; spr_result result{.src=777}; uint64_t random=0;
  CHECK(!tree.random_trial(random,7,result,token,err) && err.code==errc::unsupported);
  CHECK(random!=0 && result.src==777 && tree.metrics.attempted==7 && tree.metrics.exhausted==1);
  CHECK(!tree.trial_pending() && !tree.metrics.trial_started && original.restored(tree));
}
} // namespace

int main() {
  for (auto pool:pools) for (auto mode:modes) for (bool collisions:booleans) for (bool from_view:booleans)
    matrix(pool,mode,collisions,from_view);
  for (auto pool:pools) { commits_and_tokens(pool); quota_staging(pool); }
  exhaustion(); return failures?1:0;
}
