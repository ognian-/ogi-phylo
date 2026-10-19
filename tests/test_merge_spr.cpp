#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/spr.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("working merge assertion failed at %d\n", line); ++failures; }
}
#define CHECK(value) check(bool(value), __LINE__)
constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr bool booleans[]{false, true};
constexpr uint64_t parents[]{0,0,1,1,2,2,2,3,3}, children[]{1,2,3,6,4,5,6,4,5};
constexpr uint64_t clades[]{0,0,0,1,0,1,2,0,1}, permutation[]{4,1,6,0,5,2,3};
constexpr int32_t states[7][4]{{0,1,2,3},{1,1,2,3},{0,2,2,3},{1,1,0,3},
                              {3,1,2,0},{1,3,0,3},{2,1,0,3}};
uint64_t runtime(uint64_t id, bool reorder) { return reorder ? permutation[id] : id; }
uint32_t bits(float value) { uint32_t out{}; memcpy(&out, &value, sizeof(out)); return out; }
bool fixture(graph& g, const load_options& options, error& err, bool reorder = false,
             float weight = -0.0f, bool changed_leaf = false, bool changed_reference = false) {
  auto state = [&](uint64_t id, uint64_t site) {
    if (!id && !site && (changed_reference || options.root_boundary.genome.count)) return int32_t{1};
    return id == 4 && !site && changed_leaf ? int32_t{2} : states[id][site];
  };
  uint64_t mutations{};
  for (uint64_t e=0;e<9;++e) for (uint64_t s=0;s<4;++s)
    mutations += state(parents[e],s) != state(children[e],s);
  if (!g.initialize({.nodes=7,.edges=9,.mutations=mutations,.alleles=mutations,
      .strings=19,.samples=4,.annotations=1}, options, err)) return false;
  constexpr uint8_t text[]{'A','C','G','T','r','e','f','a',0,'a','b','c','r','o','o','t','a','n','n'};
  for (uint64_t i=0;i<19;++i) g.strings[i]=text[i];
  if (changed_reference) g.strings[0]='C';
  g.reference_sequence={0,4}; g.reference_id={4,3}; g.annotations[0]={16,3};
  for (uint64_t n=0;n<7;++n) {
    auto& node=g.nodes[runtime(n,reorder)]; node.source_id=int64_t(1000+n*17);
    node.label={12,4}; node.annotation_count=1;
    if (n>=4) {
      node.samples_begin=n-4; node.sample_count=n==6?2:1;
      node.compat_sample_present=n!=5;
      node.compat_sample=n==4?text_ref{7,3}:text_ref{5+n,1};
      g.samples[n-4]=node.compat_sample;
    }
  }
  g.samples[3]={4,3};
  uint64_t offset{};
  for (uint64_t e=0;e<9;++e) {
    auto& edge=g.edges[reorder?8-e:e];
    edge={.source_id=int64_t(2000+e*31),.parent=runtime(parents[e],reorder),
      .child=runtime(children[e],reorder),.clade=clades[e],.mutation_begin=offset,.weight=weight};
    for (uint64_t s=0;s<4;++s) if (state(parents[e],s)!=state(children[e],s)) {
      g.mutations[offset]={.position=int32_t(s+1),.parent=state(parents[e],s),
        .alleles_begin=offset,.allele_count=1};
      g.alleles[offset++]=state(children[e],s); ++edge.mutation_count;
    }
  }
  return finalize_graph(g,options,err);
}
bool same_files(FILE* a, FILE* b) {
  if (!a || !b || fseek(a,0,SEEK_SET) || fseek(b,0,SEEK_SET)) return false;
  for (;;) { const auto x=fgetc(a), y=fgetc(b); if (x!=y) return false;
    if (x==EOF) return !ferror(a) && !ferror(b); }
}
bool same_output(const graph& a, const graph& b, error& err) {
  FILE* x=tmpfile(); FILE* y=tmpfile();
  bool okay=x && y && dump_graph(a,fileno(x),err) && dump_graph(b,fileno(y),err) && same_files(x,y);
  if (x) fclose(x); if (y) fclose(y);
  char directory[]="/tmp/ogi-phylo-merge-spr-XXXXXX";
  if (!mkdtemp(directory)) return false;
  char left[128]{}, right[128]{};
  snprintf(left,sizeof(left),"%s/a.pb",directory); snprintf(right,sizeof(right),"%s/b.pb",directory);
  memory_budget writer{uint64_t{1}<<20};
  okay=okay && save_native(a,left,writer,err) && save_native(b,right,writer,err);
  x=okay?fopen(left,"rb"):nullptr; y=okay?fopen(right,"rb"):nullptr;
  okay=okay && same_files(x,y); if (x) fclose(x); if (y) fclose(y);
  unlink(left); unlink(right); return !rmdir(directory) && okay && !writer.current();
}
void same_owner(const merge_dag& a, const merge_dag& b) {
  CHECK(a.node_count()==b.node_count() && a.edge_count()==b.edge_count());
  if (a.node_count()!=b.node_count() || a.edge_count()!=b.edge_count()) return;
  for (uint64_t i=0;i<a.node_count();++i) {
    const auto& x=a.node_at(i); const auto& y=b.node_at(i);
    CHECK(x.genome==y.genome && x.partition==y.partition && x.sample==y.sample &&
      x.leaves==y.leaves && x.kind==y.kind && x.source_count==y.source_count);
  }
  for (uint64_t i=0;i<a.edge_count();++i) {
    const auto& x=a.edge_at(i); const auto& y=b.edge_at(i);
    CHECK(x.parent==y.parent && x.child==y.child && bits(x.weight)==bits(y.weight) && x.source_count==y.source_count);
  }
}
// The expected leaf states come from the literal source fixture, not either
// merge implementation, the snapshot cache, a fingerprint or consumer digest.
void science(const graph& g, const load_options& options, error& err) {
  CHECK(g.finalized && validate_semantics(g,options,err) && validate_semantics_dense(g,options,err));
  bool seen[3]{};
  for (uint64_t id=0;id<g.nodes.size();++id) {
    const auto& n=g.nodes[id];
    if (n.kind==node_kind::ua) { CHECK(!n.genome.id && !n.genome.count); continue; }
    if (n.kind!=node_kind::leaf) continue;
    const auto name=n.compat_sample_present?n.compat_sample:g.samples[n.samples_begin];
    uint64_t sample=3;
    if (name.size==3 && g.strings[name.offset]=='a' && !g.strings[name.offset+1] && g.strings[name.offset+2]=='a') sample=0;
    if (name.size==1 && g.strings[name.offset]=='b') sample=1;
    if (name.size==1 && g.strings[name.offset]=='c') sample=2;
    CHECK(sample<3); if (sample>=3) continue;
    CHECK(!seen[sample]); seen[sample]=true;
    int32_t actual[]{0,1,2,3}; genome_entry entry{}; auto cursor=g.genome_storage.begin(n.genome);
    while (g.genome_storage.next(cursor,entry)) {
      CHECK(entry.position>=1 && entry.position<=4);
      if (entry.position>=1 && entry.position<=4) actual[entry.position-1]=entry.base;
    }
    for (uint64_t s=0;s<4;++s) CHECK(actual[s]==states[4+sample][s]);
  }
  CHECK(seen[0] && seen[1] && seen[2]);
}
void envelope(const merge_metrics& m) {
  CHECK(m.add_calls==m.add_successes+m.add_failures);
  CHECK(m.working_calls==m.working_successes+m.working_failures);
  CHECK(m.add_setup_ns+m.add_projection_ns+m.add_alternative_ns+m.add_samples_ns+m.add_ranks_ns+
    m.add_canonical_ns+m.add_edges_ns+m.add_cycle_ns+m.add_statistics_ns<=m.add_attempt_ns);
  CHECK(m.working_validation_ns<=m.add_setup_ns && m.working_attempt_ns<=m.add_attempt_ns);
}
void crossing(storage_backend source_pool, storage_backend owner_pool,
              genome_mode source_mode, genome_mode owner_mode, bool reorder) {
  memory_budget sm{uint64_t{64}<<20}, vm{uint64_t{64}<<20}, wm{uint64_t{64}<<20},
    dm{uint64_t{64}<<20}, cm{uint64_t{64}<<20}, om{uint64_t{64}<<20}; error err{};
  const load_options so{.memory=&sm,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=reorder};
  const load_options vo{.memory=&vm,.storage=owner_pool,.genomes=owner_mode};
  const load_options wo{.memory=&wm,.storage=owner_pool,.genomes=owner_mode};
  const load_options direct_options{.memory=&dm,.storage=owner_pool,.genomes=owner_mode,.force_hash_collisions=reorder};
  auto control_options=direct_options; control_options.memory=&cm;
  const load_options output{.memory=&om,.storage=owner_pool,.genomes=owner_mode};
  {
    merge_dag direct{}, control{};
    CHECK(direct.initialize(direct_options,err) && control.initialize(control_options,err));
    {
      graph source{}; CHECK(fixture(source,so,err,reorder)); if (!source.finalized) return;
      tree_sampler sampler{}; CHECK(sampler.initialize(source,so,err));
      const auto source_live=sm.current(), source_allocations=sm.allocation_count(), source_copies=sm.tracked_copy_bytes();
      const auto source_metrics=source.metrics; const auto genomes=source.genome_storage.metrics();
      uint64_t logical_nodes{}, logical_edges{};
      for (uint64_t id=0;id<4;++id) {
        working_tree tree{};
        CHECK(!tree.source() && !tree.memory());
        {
          sampled_tree_view view{}; sampling_metrics selected{};
          CHECK(sampler.sample_view(1979,id,view,vo,selected,err));
          CHECK(tree.initialize(view,wo,err,{.additional_node_slots=4}));
        }
        CHECK(!vm.current() && tree.source()==&source && tree.memory()==&wm);
        uint64_t random=2718+id;
        for (uint64_t move=0;move<4;++move) { spr_result accepted{}; CHECK(tree.random_step(random,1000,accepted,err)); }
        const auto snapshots=tree.metrics.snapshot_calls;
        CHECK(direct.add(tree,err)); CHECK(tree.metrics.snapshot_calls==snapshots);
        graph materialized{}; CHECK(tree.snapshot(materialized,output,err));
        CHECK(tree.verify_snapshot(materialized,err) && validate_semantics(materialized,output,err));
        CHECK(control.add(materialized,err)); same_owner(direct,control);
        CHECK(direct.add(tree,err) && control.add(materialized,err)); same_owner(direct,control);
        logical_nodes+=2*materialized.nodes.size(); logical_edges+=2*materialized.edges.size();
        CHECK(source_live==sm.current() && source_allocations==sm.allocation_count() && source_copies==sm.tracked_copy_bytes());
        CHECK(!memcmp(&source_metrics,&source.metrics,sizeof(source_metrics)) &&
          !memcmp(&genomes,&source.genome_storage.metrics(),sizeof(genomes)));
      }
      CHECK(!wm.current() && direct.metrics.graphs_added==8 && direct.metrics.source_nodes==logical_nodes && direct.metrics.source_edges==logical_edges);
      CHECK(direct.metrics.working_calls==8 && direct.metrics.working_successes==8 && !direct.metrics.working_failures);
      CHECK(!direct.metrics.add_alternative_scanned_edges && !direct.metrics.add_alternative_checks);
      CHECK(!memcmp(&direct.metrics.add_projection_work,&control.metrics.add_projection_work,sizeof(merge_add_projection_work)));
      CHECK(direct.metrics.add_genome_intern_attempts==logical_nodes-8 && direct.metrics.add_edge_intern_attempts==logical_edges);
      envelope(direct.metrics); envelope(control.metrics);
    }
    CHECK(!sm.current() && !vm.current() && !wm.current());
    graph a{}, b{}; CHECK(direct.snapshot(a,output,err) && control.snapshot(b,output,err));
    CHECK(same_output(a,b,err)); science(a,output,err); science(b,output,err);
  }
  CHECK(!sm.current() && !vm.current() && !wm.current() && !dm.current() && !cm.current() && !om.current());
}

bool prepare_tree(const graph& source, working_tree& tree, const load_options& options, error& err) {
  memory_budget selected_memory{uint64_t{8}<<20};
  auto selected_options=options; selected_options.memory=&selected_memory;
  tree_sampler sampler{}; sampled_tree_view view{}; sampling_metrics selected{};
  return sampler.initialize(source,selected_options,err) &&
    sampler.sample_view(1979,0,view,selected_options,selected,err) && tree.initialize(view,options,err);
}
void graph_initialized(storage_backend pool, genome_mode mode, uint64_t moves) {
  memory_budget sm{uint64_t{64}<<20}, bm{uint64_t{64}<<20}, wm{uint64_t{64}<<20},
    dm{uint64_t{64}<<20}, cm{uint64_t{64}<<20}, om{uint64_t{64}<<20}; error err{};
  const load_options source_options{.memory=&sm,.storage=pool,.genomes=mode};
  const load_options base_options{.memory=&bm,.storage=pool,.genomes=mode};
  const load_options working_options{.memory=&wm,.storage=pool,.genomes=mode};
  const load_options direct_options{.memory=&dm,.storage=pool,.genomes=mode,.force_hash_collisions=true};
  auto control_options=direct_options; control_options.memory=&cm;
  const load_options output_options{.memory=&om,.storage=pool,.genomes=mode};
  {
    merge_dag direct{}, control{};
    CHECK(direct.initialize(direct_options,err) && control.initialize(control_options,err));
    {
      graph owned{};
      {
        graph source{}; CHECK(fixture(source,source_options,err,true));
        tree_sampler sampler{}; CHECK(sampler.initialize(source,source_options,err));
        sampling_metrics selected{};
        CHECK(sampler.sample(1979,3,owned,base_options,selected,err));
        CHECK(sampler.verify(owned,base_options,err));
      }
      CHECK(!sm.current());
      working_tree tree{}; CHECK(tree.initialize(owned,working_options,err,{.additional_node_slots=moves}));
      CHECK(tree.source()==&owned && tree.memory()==&wm);
      const auto base_live=bm.current(), base_allocations=bm.allocation_count(), base_copies=bm.tracked_copy_bytes();
      const auto base_metrics=owned.metrics; const auto genomes=owned.genome_storage.metrics();
      uint64_t random=2718;
      for (uint64_t move=0;move<moves;++move) { spr_result accepted{}; CHECK(tree.random_step(random,1000,accepted,err)); }
      const auto snapshot_calls=tree.metrics.snapshot_calls;
      CHECK(direct.add(tree,err) && tree.metrics.snapshot_calls==snapshot_calls);
      graph materialized{}; CHECK(tree.snapshot(materialized,output_options,err));
      CHECK(tree.verify_snapshot(materialized,err) && validate_semantics(materialized,output_options,err));
      CHECK(control.add(materialized,err)); same_owner(direct,control);
      CHECK(direct.add(tree,err) && control.add(materialized,err)); same_owner(direct,control);
      CHECK(direct.metrics.graphs_added==2 && direct.metrics.working_successes==2);
      for (uint64_t i=0;i<direct.node_count();++i) CHECK(direct.node_at(i).source_count==2);
      for (uint64_t i=0;i<direct.edge_count();++i) CHECK(direct.edge_at(i).source_count==2);
      CHECK(!memcmp(&direct.metrics.add_projection_work,&control.metrics.add_projection_work,sizeof(merge_add_projection_work)));
      CHECK(bm.current()==base_live && bm.allocation_count()==base_allocations && bm.tracked_copy_bytes()==base_copies);
      CHECK(!memcmp(&base_metrics,&owned.metrics,sizeof(base_metrics)) &&
        !memcmp(&genomes,&owned.genome_storage.metrics(),sizeof(genomes)));
      envelope(direct.metrics); envelope(control.metrics);
    }
    CHECK(!bm.current() && !wm.current());
    graph a{}, b{}; CHECK(direct.snapshot(a,output_options,err) && control.snapshot(b,output_options,err));
    CHECK(same_output(a,b,err)); science(a,output_options,err); science(b,output_options,err);
  }
  CHECK(!sm.current() && !bm.current() && !wm.current() && !dm.current() && !cm.current() && !om.current());
}
void rejected_owner(merge_dag& owner, const working_tree& tree, const load_options& output, error& err) {
  CHECK(!owner.usable()); const auto before=owner.metrics;
  CHECK(!owner.add(tree,err) && err.code==errc::invalid_graph);
  CHECK(owner.metrics.working_calls==before.working_calls+1 && owner.metrics.working_failures==before.working_failures+1);
  CHECK(owner.metrics.add_calls==before.add_calls+1 && owner.metrics.add_failures==before.add_failures+1);
  CHECK(owner.metrics.add_projection_work.edges==before.add_projection_work.edges &&
    owner.metrics.working_node_slot_scans==before.working_node_slot_scans &&
    owner.metrics.working_edge_slot_scans==before.working_edge_slot_scans);
  graph blocked{}; CHECK(!owner.snapshot(blocked,output,err)); envelope(owner.metrics);
}
void ties_and_failures(storage_backend pool, genome_mode mode) {
  memory_budget sm{uint64_t{64}<<20}, wm{uint64_t{64}<<20}, dm{uint64_t{64}<<20},
    cm{uint64_t{64}<<20}, om{uint64_t{64}<<20}; error err{};
  load_options so{.memory=&sm,.storage=pool,.genomes=mode};
  load_options wo{.memory=&wm,.storage=pool,.genomes=mode};
  load_options direct_options{.memory=&dm,.storage=pool,.genomes=mode};
  auto control_options=direct_options; control_options.memory=&cm;
  load_options output{.memory=&om,.storage=pool,.genomes=mode};
  for (bool negative_first:booleans) {
    merge_dag direct{},control{};
    CHECK(direct.initialize(direct_options,err) && control.initialize(control_options,err));
    for (uint64_t attempt=0;attempt<4;++attempt) {
      const float weight=attempt==3?-1.0f:attempt==2?2.0f:
        (attempt==0?negative_first:!negative_first)?-0.0f:0.0f;
      graph source{}; CHECK(fixture(source,so,err,false,weight));
      working_tree tree{}; CHECK(prepare_tree(source,tree,wo,err));
      graph copied{}; CHECK(tree.snapshot(copied,output,err));
      CHECK(direct.add(tree,err) && control.add(copied,err)); same_owner(direct,control);
      for (uint64_t i=0;i<direct.edge_count();++i) {
        CHECK(direct.edge_at(i).source_count==attempt+1);
        CHECK(bits(direct.edge_at(i).weight)==bits(attempt==3?-1.0f:negative_first?-0.0f:0.0f));
      }
      for (uint64_t i=0;i<direct.node_count();++i) CHECK(direct.node_at(i).source_count==attempt+1);
    }
    graph a{},b{}; CHECK(direct.snapshot(a,output,err) && control.snapshot(b,output,err)); CHECK(same_output(a,b,err));
  }
  {
    merge_dag uninitialized{}; working_tree tree{};
    CHECK(!uninitialized.add(tree,err)); rejected_owner(uninitialized,tree,output,err);
    merge_dag owner{}; CHECK(owner.initialize(direct_options,err));
    CHECK(!owner.add(tree,err) && err.code==errc::invalid_graph); rejected_owner(owner,tree,output,err);
  }
  for (bool changed_reference:booleans) {
    merge_dag owner{}; CHECK(owner.initialize(direct_options,err));
    graph source{}; CHECK(fixture(source,so,err)); working_tree tree{}; CHECK(prepare_tree(source,tree,wo,err));
    CHECK(owner.add(tree,err));
    graph conflict{}; CHECK(fixture(conflict,so,err,false,-0.0f,!changed_reference,changed_reference));
    working_tree bad{}; CHECK(prepare_tree(conflict,bad,wo,err));
    CHECK(!owner.add(bad,err) && err.code==errc::invalid_graph); rejected_owner(owner,tree,output,err);
  }
  {
    // Reject a valid fixed nonreference UA, matching ordinary add. This seed
    // belongs to an independent store and retains original coordinates.
    storage_pool seed_pool{}; genome_store seed_store{}; genome_handle seed{};
    CHECK(seed_pool.initialize(sm,pool,err) && seed_store.initialize(sm,seed_pool,mode,err));
    const genome_entry entry{1,1}; CHECK(seed_store.from_entries(&entry,1,seed,err));
    auto fixed=so; fixed.root_boundary={&seed_store,seed};
    graph source{}; CHECK(fixture(source,fixed,err));
    auto working_options=wo; working_options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
    working_tree tree{}; CHECK(prepare_tree(source,tree,working_options,err));
    merge_dag owner{}; CHECK(owner.initialize(direct_options,err));
    CHECK(!owner.add(tree,err) && err.code==errc::unsupported); rejected_owner(owner,tree,output,err);
  }
  {
    graph source{}; CHECK(fixture(source,so,err)); working_tree tree{}; CHECK(prepare_tree(source,tree,wo,err));
    // Exercise a deterministic late failure after private state publication,
    // without depending on malloc behavior or changing any observed limit.
    auto limited=direct_options; limited.max_edges=1;
    merge_dag owner{}; CHECK(owner.initialize(limited,err));
    CHECK(!owner.add(tree,err) && err.code==errc::resource_limit); CHECK(owner.edge_count()==1);
    rejected_owner(owner,tree,output,err);
  }
  {
    graph source{}; CHECK(fixture(source,so,err)); working_tree tree{}; CHECK(prepare_tree(source,tree,wo,err));
    merge_dag owner{}; CHECK(owner.initialize(direct_options,err));
    // Validation is deliberately charged to the working owner's budget.
    const auto held=wm.limit()-wm.current(); CHECK(wm.charge(held,err));
    CHECK(!owner.add(tree,err) && err.code==errc::resource_limit);
    wm.uncharge(held); CHECK(tree.usable() && tree.validate(err));
    rejected_owner(owner,tree,output,err);
  }
  {
    graph source{}; CHECK(fixture(source,so,err));
    // Three-leaf uniqueness scratch fits in100B, but the retained working
    // implementation does not: failure occurs after its budget is latched.
    memory_budget empty{100}; auto denied=wo; denied.memory=&empty;
    working_tree failed{}; CHECK(!prepare_tree(source,failed,denied,err));
    CHECK(failed.memory()==&empty && !failed.source() && !empty.current());
    merge_dag owner{}; CHECK(owner.initialize(direct_options,err));
    CHECK(!owner.add(failed,err) && err.code==errc::invalid_graph); rejected_owner(owner,failed,output,err);
  }
  CHECK(!sm.current() && !wm.current() && !dm.current() && !cm.current() && !om.current());
}
}
int main() {
  for (auto source:pools) for (auto owner:pools) for (auto source_mode:modes)
    for (auto owner_mode:modes) for (bool reorder:booleans) crossing(source,owner,source_mode,owner_mode,reorder);
  for (auto pool:pools) for (auto mode:modes) {
    graph_initialized(pool,mode,0); graph_initialized(pool,mode,4);
    ties_and_failures(pool,mode);
  }
  return failures?1:0;
}
