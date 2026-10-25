#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"parallel Fitch index assertion %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
load_options options(memory_budget* memory,storage_backend storage,genome_mode mode,const graph* source=nullptr) {
  load_options out{.memory=memory,.storage=storage,.genomes=mode,.force_hash_collisions=true,.max_nodes=256,.max_edges=1024};
  if (source) out.root_boundary={&source->genome_storage,source->nodes[source->root].genome}; return out;
}
struct owner { memory_budget work{16*mib},score{8*mib}; working_tree tree{}; };
struct prediction {
  rt::pair pairs[rt::pair_capacity]{}; radius_spr_rank ranks[rt::pair_capacity]{};
  uint64_t count{},valid{},better{},ties{},worse{},ranked{},baseline{},ua{};
};
bool predict(const rt::model& model,uint64_t radius,bool all,prediction& out) {
  int32_t assigned[rt::capacity][3]{}; size_t count{};
  if (!model.score(out.baseline,out.ua,assigned) || !model.enumerate(radius,out.pairs,count)) return false; out.count=count;
  for (uint64_t i=0;i<count;++i) { const auto& p=out.pairs[i]; if (!p.valid) continue; ++out.valid;
    if (p.score<out.baseline) { ++out.better; out.ranks[out.ranked++]={i,p.src,p.dst,p.lca,p.score,p.ua}; }
    else if (p.score==out.baseline) ++out.ties; else ++out.worse;
  }
  if (!all) { for (uint64_t i=1;i<out.ranked;++i) { const auto value=out.ranks[i]; auto at=i;
      while (at) { const auto& b=out.ranks[at-1]; if (value.score>b.score || (value.score==b.score && (value.src>b.src || (value.src==b.src && value.dst>=b.dst)))) break; out.ranks[at]=b; --at; } out.ranks[at]=value;
    } if (out.ranked>4) out.ranked=4;
  } return true;
}
void records(const radius_spr_candidate* candidates,const radius_spr_rank* ranks,const prediction& p) {
  for (uint64_t i=0;i<p.count;++i) { const auto& a=candidates[i]; const auto& b=p.pairs[i];
    CHECK(a.attempted && a.src==b.src && a.dst==b.dst && a.lca==b.lca && a.valid==b.valid && a.scored==b.valid && a.problem==(b.valid?errc::none:errc::invalid_graph));
    if (b.valid) CHECK(a.score==b.score && a.ua_score==b.ua);
  }
  for (uint64_t i=0;i<p.ranked;++i) { const auto& a=ranks[i]; const auto& b=p.ranks[i]; CHECK(a.candidate_index==b.candidate_index && a.src==b.src && a.dst==b.dst && a.lca==b.lca && a.score==b.score && a.ua_score==b.ua_score); }
}
void report(const radius_spr_collect_report& r,const prediction& p) {
  CHECK(r.attempted && r.baseline_scored && r.complete && !r.incomplete && !r.cancelled && r.baseline_score==p.baseline && r.baseline_ua_score==p.ua &&
    r.pairs==p.count && r.invalid_pairs==p.count-p.valid && r.scored_pairs==p.valid && r.profitable_pairs==p.better && r.ties==p.ties && r.worse==p.worse && r.query_count==1+p.valid && r.ranked_moves==p.ranked);
}
bool restored(const working_tree& tree,const graph& source) {
  if (!tree.usable() || tree.trial_pending() || tree.root()!=source.root || tree.live_node_count()!=source.nodes.size() || tree.live_edge_count()!=source.edges.size()) return false;
  for (uint64_t n=0;n<tree.node_slots();++n) { const auto& a=tree.node_at(n); if (n>=source.nodes.size()) { if (a.active) return false; continue; } const auto& b=source.nodes[n];
    if (!a.active || a.kind!=b.kind || a.child_count!=b.outgoing_count || !source.genome_storage.exact_equal(a.genome,b.genome)) return false;
    if (n!=source.root && a.parent_edge!=source.incoming[b.incoming_begin]) return false; auto edge=a.first_child;
    for (uint64_t c=0;c<b.outgoing_count;++c) { if (edge!=source.outgoing[b.outgoing_begin+c]) return false; edge=tree.edge_at(edge).next; } if (edge!=spr_no_id) return false;
  }
  for (uint64_t e=0;e<tree.edge_slots();++e) { const auto& a=tree.edge_at(e); if (e>=source.edges.size()) { if (a.active) return false; continue; } const auto& b=source.edges[e];
    if (!a.active || a.parent!=b.parent || a.child!=b.child || memcmp(&a.weight,&b.weight,4)) return false;
  } return true;
}
bool permute(const graph& source,graph& out,const load_options& requested,error& err) {
  auto init=requested; init.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
  if (!out.initialize({.nodes=source.nodes.size(),.edges=source.edges.size(),.mutations=source.mutations.size(),.alleles=source.alleles.size(),.strings=source.strings.size(),.samples=source.samples.size(),.annotations=source.annotations.size()},init,err)) return false;
  const auto id=[&](uint64_t n) { return n?source.nodes.size()-n:0; };
  for (uint64_t i=0;i<source.strings.size();++i) out.strings[i]=source.strings[i];
  for (uint64_t i=0;i<source.samples.size();++i) out.samples[i]=source.samples[i];
  for (uint64_t i=0;i<source.annotations.size();++i) out.annotations[i]=source.annotations[i];
  for (uint64_t i=0;i<source.mutations.size();++i) out.mutations[i]=source.mutations[i];
  for (uint64_t i=0;i<source.alleles.size();++i) out.alleles[i]=source.alleles[i];
  for (uint64_t i=0;i<source.nodes.size();++i) { out.nodes[id(i)]=source.nodes[i]; out.nodes[id(i)].genome={}; }
  for (uint64_t i=0;i<source.edges.size();++i) { out.edges[i]=source.edges[i]; out.edges[i].parent=id(source.edges[i].parent); out.edges[i].child=id(source.edges[i].child); }
  out.reference_sequence=source.reference_sequence; out.reference_id=source.reference_id; return finalize_graph(out,init,err);
}
void science(storage_backend storage,genome_mode mode,working_fitch_leaf_access access,unsigned kind,unsigned workers,bool all=false,bool fixed=false,bool reordered=false) {
  memory_budget output_memory{32*mib},validation_memory{16*mib}; graph output{}; bool published{}; error err{};
  { memory_budget source_memory{32*mib},control{16*mib}; graph source{};
    if (reordered) { memory_budget temporary_memory{32*mib}; graph temporary{}; REQUIRE(collect_test::selected_tree(temporary,options(&temporary_memory,storage,mode),err)); REQUIRE(permute(temporary,source,options(&source_memory,storage,mode),err)); }
    else if (kind==4) REQUIRE(collect_test::selected_tree(source,options(&source_memory,storage,mode),err));
    else REQUIRE(rt::fixture(source,options(&source_memory,storage,mode),err,kind,fixed));
    rt::model model{}; REQUIRE(model.initialize(source)); prediction expected{}; const uint64_t radius=kind==4?3:2; REQUIRE(predict(model,radius,all,expected));
    fitch_test::frozen frozen{source}; working_fitch_metrics discovery{};
    // Both old full and serial index remain controls; histories are serial,
    // whereas parallel histories below belong only to each assigned range.
    for (unsigned indexed=0;indexed<2;++indexed) { owner serial{}; REQUIRE(serial.tree.initialize(source,options(&serial.work,storage,mode,&source),err,{2*expected.count+4}));
      if (!indexed) REQUIRE(score_working_tree(serial.tree,serial.score,{2,64,1000000},access,discovery,err));
      radius_spr_candidate candidates[rt::pair_capacity]{}; radius_spr_rank ranks[rt::pair_capacity]{};
      radius_spr_collect_job job{.working=&serial.tree,.memory=&serial.score,.options=options(&serial.score,storage,mode),.algorithm={2,64,1000000},
        .operation={radius,expected.count,all?0u:4u,radius_spr_collect_acceptance::strict_profitable,all?radius_spr_collect_mode::all_profitable:radius_spr_collect_mode::ranked,indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree},
        .leaf_access=access,.candidates=candidates,.candidate_capacity=rt::pair_capacity,.ranks=ranks,.rank_capacity=rt::pair_capacity};
      REQUIRE(run_radius_spr_collect(job)); records(candidates,ranks,expected); report(job.report,expected); CHECK(restored(serial.tree,source) && !serial.score.current() && frozen.unchanged(source));
    }
    owner owners[4]{}; radius_spr_parallel_lane lanes[4]{};
    for (unsigned i=0;i<workers;++i) { lanes[i].working=&owners[i].tree; lanes[i].working_memory=&owners[i].work; lanes[i].memory=&owners[i].score; }
    sampling_executor executor{}; REQUIRE(executor.initialize(workers,{.memory=&control,.workers=workers,.aggregate_owned_bytes=512*mib},err));
    radius_spr_candidate candidates[rt::pair_capacity]{}; radius_spr_rank ranks[rt::pair_capacity]{};
    radius_spr_parallel_job job{.source=&source,.options=options(nullptr,storage,mode,&source),.algorithm={2,64,1000000},.operation={radius,expected.count,working_fitch_scoring::affected_ancestors},
      .max_moves=all?0u:4u,.mode=all?radius_spr_collect_mode::all_profitable:radius_spr_collect_mode::ranked,.leaf_access=access,.lanes=lanes,.lane_count=workers,
      .candidates=candidates,.candidate_capacity=rt::pair_capacity,.ranks=ranks,.rank_capacity=rt::pair_capacity};
    const auto source_current=source_memory.current(),controller_current=control.current(); sampling_spr_batch_metrics batch{};
    REQUIRE(executor.run_radius_spr_parallel(job,batch,err)); records(candidates,ranks,expected); report(job.report.scan,expected);
    const auto& index=job.report.scan.index; const auto sites=discovery.active_sites;
    CHECK(index.prepared && index.active_nodes==source.nodes.size() && index.active_sites==sites && index.mask_cells==source.nodes.size()*sites && index.mask_bytes>=index.mask_cells &&
      index.baseline_node_site_cells==source.nodes.size()*sites && index.baseline_edge_site_cells==source.edges.size()*sites && index.query_attempts==expected.valid && index.queries==expected.valid);
    uint64_t covered{},queries{},attempts{},dirty{},cells{},edges{},query_workspaces{};
    for (unsigned i=0;i<workers;++i) { const auto& lane=lanes[i]; CHECK(lane.initialized && lane.begin==covered && lane.end<=expected.count && restored(owners[i].tree,source));
      covered=lane.end; uint64_t valid{}; for (uint64_t p=lane.begin;p<lane.end;++p) valid+=expected.pairs[p].valid;
      const auto& r=lane.report; const auto& x=r.index;
      CHECK(r.pairs==lane.end-lane.begin && r.scored_pairs==valid && r.query_count==valid && x.query_attempts==valid && x.queries==valid && !x.prepared && !x.mask_cells && !x.mask_bytes && !x.baseline_node_site_cells && !x.baseline_edge_site_cells);
      CHECK(!owners[i].score.current() && !owners[i].score.scratch_current() && !owners[i].tree.metrics.trial_committed && owners[i].tree.metrics.trial_rolled_back==valid);
      queries+=x.queries; attempts+=x.query_attempts; dirty+=x.affected_nodes; cells+=x.node_site_cells; edges+=x.edge_site_cells; query_workspaces+=x.query_workspace_bytes;
    }
    CHECK(covered==expected.count && queries==index.queries && attempts==index.query_attempts && dirty==index.affected_nodes && cells==index.node_site_cells && edges==index.edge_site_cells && index.query_workspace_bytes==query_workspaces && index.workspace_bytes>=index.mask_bytes+query_workspaces);
    CHECK(job.report.journal_complete && job.report.active_lanes==workers && job.report.initialized_lanes==workers && batch.succeeded==workers &&
      job.report.source_current_bytes==source_current && job.report.controller_current_bytes==controller_current && job.report.reserved_bytes==source_current+controller_current+workers*24*mib && frozen.unchanged(source));
    // Reproduce ONE independently witnessed recipe on an unrelated owner.
    if (expected.ranked) { owner replay{}; REQUIRE(replay.tree.initialize(source,options(&replay.work,storage,mode,&source),err,{1})); auto changed=model; const auto& rank=ranks[0]; const auto move=changed.apply(rank.src,rank.dst);
      spr_result actual{}; REQUIRE(replay.tree.apply(rank.src,rank.dst,actual,err)); CHECK(actual.new_parent==move.new_parent);
      graph projection{}; working_fitch_job publish{.input=&replay.tree,.memory=&output_memory,.options=options(&output_memory,storage,mode),.algorithm={2,64,1000000},.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&output};
      REQUIRE(run_working_fitch(publish)); CHECK(publish.score==rank.score && publish.ua_score==rank.ua_score && rt::exact_output(source,changed,output)); published=true;
    } CHECK(frozen.unchanged(source));
  }
  if (published) CHECK(validate_semantics(output,options(&validation_memory,storage,mode,&output),err) && validate_semantics_dense(output,options(&validation_memory,storage,mode,&output),err));
}
}
int main() {
  const storage_backend storage[]{storage_backend::chain,storage_backend::cdra}; const genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  const working_fitch_leaf_access access[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream}; const unsigned workers[]{1,4};
  for (auto pool:storage) for (auto mode:modes) for (auto projection:access) for (auto lanes:workers) {
    science(pool,mode,projection,0,lanes); science(pool,mode,projection,0,lanes,false,true); science(pool,mode,projection,1,lanes);
    science(pool,mode,projection,2,lanes); science(pool,mode,projection,3,lanes); science(pool,mode,projection,4,lanes,true); science(pool,mode,projection,4,lanes,false,false,true);
  }
  return failures?1:0;
}
