#include "fitch_fixture.hpp"
#include <ogi_phylo/working_fitch.hpp>
#include <ogi_phylo/sampling_view.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("working Fitch stream assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
constexpr uint64_t reference_sites = 37;
constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr bool booleans[]{false, true};
constexpr working_fitch_leaf_access policies[]{working_fitch_leaf_access::point, working_fitch_leaf_access::stream};
int32_t reference(uint64_t position) { return fitch_test::reference(uint8_t("aCgTNx"[(position - 1) % 6])); }
int32_t state(uint64_t id, uint64_t position, bool boundary, bool zero, bool dense = false) {
  auto base = reference(position);
  if (!id && boundary && (position == 1 || position == 16 || position == 37)) return (base + 2) % 4;
  // Ancestral-only position 9 must never appear in leaf-driven discovery.
  if (id == 1 && position == 9) return (base + 1) % 4;
  if (dense && (id == 3 || id == 4)) return (base + 1) % 4;
  if (dense && id == 5 && position % 3 == 0) return (base + 2) % 4;
  if (!zero && ((id == 3 || id == 4) && (position == 1 || position == 17 || position == 37))) return (base + 1) % 4;
  if (!zero && id == 5 && (position == 2 || position == 16 || position == 31)) return (base + 1) % 4;
  return base;
}
bool fixture(graph& source, const load_options& options, error& err, bool boundary, bool zero, bool reordered, bool dense = false) {
  uint64_t mutations{};
  for (uint64_t edge = 0; edge < 5; ++edge)
    for (uint64_t position = 1; position <= reference_sites; ++position)
      mutations += uint64_t(state(edge ? 1 : 0, position, boundary, zero, dense) != state(edge + 1, position, boundary, zero, dense));
  if (!source.initialize({.nodes=6,.edges=5,.mutations=mutations,.alleles=mutations,
                         .strings=reference_sites+4,.samples=4}, options, err)) return false;
  for (uint64_t position = 1; position <= reference_sites; ++position)
    source.strings[position - 1] = uint8_t("aCgTNx"[(position - 1) % 6]);
  source.reference_sequence = {0, reference_sites};
  for (uint64_t sample = 0; sample < 4; ++sample) {
    source.strings[reference_sites + sample] = uint8_t('a' + sample);
    source.samples[sample] = {reference_sites + sample, 1};
    auto& node = source.nodes[fitch_test::runtime(sample + 2, reordered)];
    node.samples_begin = sample; node.sample_count = 1;
  }
  uint64_t at{};
  for (uint64_t edge = 0; edge < 5; ++edge) {
    const auto parent = edge ? uint64_t{1} : uint64_t{0}, child = edge + 1;
    auto& link = source.edges[reordered ? 4 - edge : edge];
    link = {.parent=fitch_test::runtime(parent,reordered),.child=fitch_test::runtime(child,reordered),
            .clade=edge ? edge-1 : 0,.mutation_begin=at,.weight=edge ? float(edge+1) : -0.0f};
    for (uint64_t position = 1; position <= reference_sites; ++position) {
      const auto before = state(parent, position, boundary, zero, dense), after = state(child, position, boundary, zero, dense);
      if (before == after) continue;
      source.mutations[at] = {.position=int32_t(position),.parent=before,.alleles_begin=at,.allele_count=1};
      source.alleles[at++] = after; ++link.mutation_count;
    }
  }
  return finalize_graph(source, options, err);
}

struct frozen_working {
  memory_budget own{uint64_t{1} << 20}; buffer<spr_node> nodes{own}; buffer<spr_edge> edges{own};
  uint64_t live{}, allocations{}, copies{}, peak{}, scratch_live{}, scratch_peak{};
  spr_metrics metrics{}; const spr_node* first_node{}; const spr_edge* first_edge{};
  explicit frozen_working(const working_tree& tree) {
    error err{}; CHECK(nodes.resize(size_t(tree.node_slots()), err) && edges.resize(size_t(tree.edge_slots()), err));
    for (size_t i = 0; i < nodes.size(); ++i) memcpy(&nodes[i], &tree.node_at(i), sizeof(spr_node));
    for (size_t i = 0; i < edges.size(); ++i) memcpy(&edges[i], &tree.edge_at(i), sizeof(spr_edge));
    auto& memory = *tree.memory(); live=memory.current(); allocations=memory.allocation_count(); copies=memory.tracked_copy_bytes();
    peak=memory.peak(); scratch_live=memory.scratch_current(); scratch_peak=memory.scratch_peak(); metrics=tree.metrics;
    first_node=&tree.node_at(0); first_edge=&tree.edge_at(0);
  }
  bool unchanged(const working_tree& tree) const {
    if (tree.node_slots()!=nodes.size() || tree.edge_slots()!=edges.size() || first_node!=&tree.node_at(0) || first_edge!=&tree.edge_at(0)) return false;
    for(size_t i=0;i<nodes.size();++i) if(memcmp(&nodes[i],&tree.node_at(i),sizeof(spr_node))) return false;
    for(size_t i=0;i<edges.size();++i) if(memcmp(&edges[i],&tree.edge_at(i),sizeof(spr_edge))) return false;
    auto& m=*tree.memory(); return live==m.current() && allocations==m.allocation_count() && copies==m.tracked_copy_bytes() &&
      peak==m.peak() && scratch_live==m.scratch_current() && scratch_peak==m.scratch_peak() && !memcmp(&metrics,&tree.metrics,sizeof(metrics));
  }
};
int32_t working_base(const working_tree& tree,uint64_t id,int32_t position,error& err) {
  bool present{};int32_t base{};CHECK(tree.source()->genome_storage.lookup(tree.node_at(id).genome,position,present,base,err));
  return present?base:reference(uint64_t(position));
}
// Independent four-state Sankoff over all 37 reference positions. No active
// discovery, streamed projection, mask support DP or owned graph is reused.
bool oracle(const working_tree& tree,uint64_t& score,uint64_t& ua,error& err) {
  memory_budget memory{uint64_t{1}<<20};buffer<uint64_t> order{memory},costs{memory};
  if(!order.push(tree.root(),err)||!costs.resize(size_t(tree.node_slots()*4),err))return false;
  for(size_t at=0;at<order.size();++at)
    for(auto edge=tree.node_at(order[at]).first_child;edge!=spr_no_id;edge=tree.edge_at(edge).next)
      if(!order.push(tree.edge_at(edge).child,err))return false;
  score=ua=0;
  for(uint64_t position=1;position<=reference_sites;++position) {
    for(size_t at=order.size();at-- >0;) {
      const auto id=order[at];const auto& node=tree.node_at(id);
      for(uint64_t base=0;base<4;++base) {
        uint64_t value{};
        if(node.kind==node_kind::leaf)value=uint64_t(uint64_t(working_base(tree,id,int32_t(position),err))!=base)*1000000000;
        else for(auto edge=node.first_child;edge!=spr_no_id;edge=tree.edge_at(edge).next) {
          const auto child=tree.edge_at(edge).child;uint64_t best=__UINT64_MAX__;
          for(uint64_t other=0;other<4;++other) {
            const auto candidate=costs[size_t(child*4+other)]+uint64_t(base!=other);if(candidate<best)best=candidate;
          }
          value+=best;
        }
        costs[size_t(id*4+base)]=value;
      }
    }
    const auto fixed=uint64_t(working_base(tree,tree.root(),int32_t(position),err));score+=costs[size_t(tree.root()*4+fixed)];
    const auto child=tree.edge_at(tree.node_at(tree.root()).first_child).child;uint64_t minimum=__UINT64_MAX__;
    for(uint64_t base=0;base<4;++base)if(costs[size_t(child*4+base)]<minimum)minimum=costs[size_t(child*4+base)];
    ua+=uint64_t(costs[size_t(child*4+fixed)]!=minimum);
  }
  return true;
}
void query(const working_tree& tree,const graph& source,bool zero,bool dense=false) {
  error err{};uint64_t expected{},expected_ua{};CHECK(oracle(tree,expected,expected_ua,err));
  fitch_test::frozen frozen_source{source};frozen_working frozen_tree{tree};
  const auto source_peak=source.memory->peak(),source_scratch_peak=source.memory->scratch_peak();
  uint64_t entries{},branches{};
  for(uint64_t id=0;id<tree.node_slots();++id) {
    const auto& node=tree.node_at(id);if(!node.active||node.kind!=node_kind::leaf)continue;
    entries+=node.genome.count;if(node.genome.count)branches+=node.genome.count-1;
    auto counted=source.genome_storage.begin(node.genome),ordinary=counted;genome_entry a{},b{};genome_work work{};uint64_t count{};
    while(source.genome_storage.next(counted,a,&work)) {
      CHECK(source.genome_storage.next(ordinary,b)&&a.position==b.position&&a.base==b.base);++count;
    }
    CHECK(!source.genome_storage.next(ordinary,b)&&count==node.genome.count&&work.leaf_visits==count);
    CHECK(work.branch_visits==(source.genome_storage.mode()==genome_mode::shared&&count?count-1:0));
    CHECK(!work.shared_entries_skipped&&!work.shared_subtrees_skipped);
  }
  const uint64_t expected_sites=zero?uint64_t{0}:dense?reference_sites:uint64_t{6};
  constexpr uint64_t widths[]{1,2,4,16,__UINT64_MAX__};
  for(auto width:widths)for(auto access:policies) {
    memory_budget scratch{uint64_t{1}<<20};working_fitch_metrics m{};
    const fitch_options options{.tile_sites=width,.max_active_sites=expected_sites,
      .max_node_site_work=tree.live_node_count()*expected_sites};
    CHECK(score_working_tree(tree,scratch,options,access,m,err));
    CHECK(m.score==expected&&m.ua_score==expected_ua&&m.active_sites==expected_sites);
    CHECK(m.nodes==tree.live_node_count()&&m.edges==tree.live_edge_count()&&m.leaves==4);
    CHECK(m.node_site_cells==m.nodes*m.active_sites&&m.edge_site_cells==m.edges*m.active_sites&&m.leaf_lookups==m.leaves*m.active_sites);
    CHECK(m.dp_passes==1&&m.tiles==(expected_sites/width+uint64_t(expected_sites%width!=0)));
    CHECK(m.topology_ns+m.discovery_ns+m.score_ns<=m.total_ns&&m.leaf_projection_ns+m.internal_dp_ns<=m.score_ns);
    CHECK(!scratch.current()&&!scratch.scratch_current()&&scratch.peak()==scratch.scratch_peak()&&!scratch.tracked_copy_bytes());
    if(access==working_fitch_leaf_access::stream&&!zero) {
      CHECK(!m.leaf_point_lookups&&m.leaf_cursor_initializations==4&&m.leaf_cursor_entries==entries&&m.leaf_cursor_advances==entries+4);
      CHECK(m.leaf_cursor_capacity==4&&m.leaf_cursor_record_bytes&&m.leaf_cursor_workspace_bytes==4*m.leaf_cursor_record_bytes);
      CHECK(m.workspace_bytes>=m.leaf_cursor_workspace_bytes&&m.leaf_projection_genome.leaf_visits==entries);
      CHECK(m.leaf_projection_genome.branch_visits==(source.genome_storage.mode()==genome_mode::shared?branches:0));
    } else {
      CHECK(m.leaf_point_lookups==m.leaf_lookups&&!m.leaf_cursor_initializations&&!m.leaf_cursor_advances&&!m.leaf_cursor_entries);
      CHECK(!m.leaf_cursor_capacity&&!m.leaf_cursor_record_bytes&&!m.leaf_cursor_workspace_bytes);
    }
    CHECK(!m.leaf_projection_genome.shared_entries_skipped&&!m.leaf_projection_genome.shared_subtrees_skipped);
    CHECK(m.genome.branch_visits>=m.leaf_projection_genome.branch_visits&&m.genome.leaf_visits>=m.leaf_projection_genome.leaf_visits);
    CHECK(frozen_source.unchanged(source)&&frozen_tree.unchanged(tree));
    CHECK(source.memory->peak()==source_peak&&source.memory->scratch_peak()==source_scratch_peak);
  }
}
void crossing(storage_backend source_pool,storage_backend working_pool,genome_mode mode,bool boundary,bool view,bool reordered) {
  memory_budget seed_memory{uint64_t{8}<<20},source_memory{uint64_t{8}<<20},working_memory{uint64_t{8}<<20};
  storage_pool seed_pool{};genome_store seed{};genome_handle handle{};error err{};
  CHECK(seed_pool.initialize(seed_memory,source_pool,err)&&seed.initialize(seed_memory,seed_pool,mode,err));
  genome_entry boundary_entries[]{{1,state(0,1,true,false)},{16,state(0,16,true,false)},{37,state(0,37,true,false)}};
  if(boundary)CHECK(seed.from_entries(boundary_entries,3,handle,err));
  load_options source_options{.memory=&source_memory,.storage=source_pool,.genomes=mode,.force_hash_collisions=reordered,
    .root_boundary=boundary?root_genome_boundary{&seed,handle}:root_genome_boundary{}};
  load_options working_options{.memory=&working_memory,.storage=working_pool,.genomes=mode};
  graph source{};CHECK(fixture(source,source_options,err,boundary,false,reordered));if(!source.finalized)return;
  working_tree tree{};
  if(view) {
    memory_budget view_memory{uint64_t{8}<<20};auto options=source_options;options.memory=&view_memory;
    tree_sampler sampler{};sampled_tree_view selected{};sampling_metrics sampled{};
    CHECK(sampler.initialize(source,source_options,err)&&sampler.sample_view(1979,12,selected,options,sampled,err));
    CHECK(tree.initialize(selected,working_options,err,{.additional_node_slots=4}));
  } else {
    // Owned-graph initialization keeps its explicit boundary contract; only
    // sampled views inherit a nonreference source UA from a null option.
    if(boundary)working_options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    CHECK(tree.initialize(source,working_options,err,{.additional_node_slots=4}));
  }
  if(!tree.usable())return;
  query(tree,source,false);uint64_t random=2718;spr_trial_token token{};spr_result result{};
  CHECK(tree.random_trial(random,1000,result,token,err)&&tree.trial_pending());query(tree,source,false);
  CHECK(tree.rollback_trial(token,err)&&!tree.trial_pending()&&tree.node_slots()>tree.live_node_count());query(tree,source,false);
  CHECK(tree.random_trial(random,1000,result,token,err)&&tree.commit_trial(token,err));query(tree,source,false);
}
void zero_and_limits() {
  for(auto pool:pools)for(auto mode:modes)for(bool zero:booleans) {
    memory_budget source_memory{uint64_t{8}<<20},working_memory{uint64_t{8}<<20};
    load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode};auto working_options=source_options;working_options.memory=&working_memory;
    graph source{};working_tree tree{};error err{};CHECK(fixture(source,source_options,err,false,zero,false)&&tree.initialize(source,working_options,err));
    if(!tree.usable())continue;query(tree,source,zero);fitch_test::frozen frozen_source{source};frozen_working frozen_tree{tree};
    for(auto access:policies) {
      uint64_t peak{};working_fitch_metrics m{};
      {memory_budget memory{uint64_t{1}<<20};CHECK(score_working_tree(tree,memory,{},access,m,err));peak=memory.peak();}
      const uint64_t quotas[]{0,peak-1,peak};
      for(auto quota:quotas) {
        memory_budget memory{quota};CHECK(score_working_tree(tree,memory,{},access,m,err)==(quota==peak));
        if(quota!=peak)CHECK(err.code==errc::resource_limit);
        CHECK(!memory.current()&&!memory.scratch_current());
        memory_budget retry{peak};CHECK(score_working_tree(tree,retry,{},access,m,err));CHECK(!retry.current()&&!retry.scratch_current());
        CHECK(frozen_source.unchanged(source)&&frozen_tree.unchanged(tree));
      }
      for(unsigned cap=0;cap<4;++cap) {
        memory_budget memory{uint64_t{1}<<20};fitch_options algorithm{};
        if(cap==0)algorithm.tile_sites=0;if(cap==1)algorithm.max_active_sites=zero?0:5;
        if(cap==2)algorithm.max_node_site_work=zero?0:tree.live_node_count()*6-1;
        const auto selected=cap==3?static_cast<working_fitch_leaf_access>(99):access;
        const bool success=zero&&(cap==1||cap==2);
        CHECK(score_working_tree(tree,memory,algorithm,selected,m,err)==success);
        if(!success)CHECK(err.code==(cap==3?errc::invalid_graph:errc::resource_limit));
        CHECK(!memory.current()&&!memory.scratch_current()&&frozen_source.unchanged(source)&&frozen_tree.unchanged(tree));
      }
      CHECK(!score_working_tree(tree,source_memory,{},access,m,err)&&err.code==errc::invalid_graph);
      CHECK(!score_working_tree(tree,working_memory,{},access,m,err)&&err.code==errc::invalid_graph);
    }
  }
}
void dense_projection() {
  // Two identical fully dense 37-entry leaves exceed every bounded tile width
  // used here. They exercise several matches inside a tile, carry-forward
  // lookahead across 16/32, and the final 5-site partial tile plus one EOF. The
  // remaining leaves include both an empty genome and a mixed sparse tail.
  for(auto pool:pools)for(auto mode:modes) {
    memory_budget source_memory{uint64_t{8}<<20},working_memory{uint64_t{8}<<20};
    load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode};auto working_options=source_options;working_options.memory=&working_memory;
    graph source{};working_tree tree{};error err{};
    CHECK(fixture(source,source_options,err,false,false,false,true)&&tree.initialize(source,working_options,err,{.additional_node_slots=1}));
    if(!tree.usable())continue;
    CHECK(tree.node_at(3).genome.count==reference_sites&&tree.node_at(4).genome.count==reference_sites);
    query(tree,source,false,true);
    uint64_t random=2718;spr_trial_token token{};spr_result result{};
    CHECK(tree.random_trial(random,1000,result,token,err)&&tree.trial_pending());query(tree,source,false,true);
    CHECK(tree.rollback_trial(token,err)&&!tree.trial_pending());
  }
}
}  // namespace
int main() {
  for(auto source_pool:pools)for(auto working_pool:pools)for(auto mode:modes)
    for(bool boundary:booleans)for(bool view:booleans)for(bool reordered:booleans)
      crossing(source_pool,working_pool,mode,boundary,view,reordered);
  zero_and_limits();dense_projection();
  if(!failures)printf("working Fitch streamed leaf projection exact cursor/Sankoff/immutability/budget tests passed\n");
  return failures?1:0;
}
