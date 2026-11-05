#include <ogi_phylo/spr.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) { if (!value) { printf("SPR assertion failed at %d\n", line); ++failures; } }
#define CHECK(value) check(bool(value), __LINE__)
constexpr uint64_t none = spr_no_id;
constexpr storage_backend backends[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied, genome_mode::shared};
constexpr uint64_t parents[10]{none, 0, 1, 1, 1, 2, 2, 3, 3, 3};
constexpr int32_t sequences[10][4]{{0,1,2,3}, {1,1,2,3}, {1,2,2,3}, {1,1,0,3}, {3,1,2,3},
                                  {1,3,2,3}, {0,2,2,3}, {1,1,0,0}, {1,0,0,3}, {1,1,3,3}};
bool fixture(graph& g, const load_options& options, error& err) {
  uint64_t changes = 0;
  for (uint64_t i = 1; i < 10; ++i) for (uint64_t site = 0; site < 4; ++site)
    changes += sequences[i][site] != sequences[parents[i]][site];
  graph_plan plan{.nodes = 10, .edges = 9, .mutations = changes, .alleles = changes,
                  .strings = 15, .samples = 6, .annotations = 1};
  if (!g.initialize(plan, options, err)) return false;
  const char text[] = "ACGTabcdefclade";
  for (uint64_t i = 0; i < 15; ++i) g.strings[i] = uint8_t(text[i]);
  g.reference_sequence = {0,4}; g.reference_id = {10,5}; g.annotations[0] = {10,5};
  g.nodes[3].annotations_begin = 0; g.nodes[3].annotation_count = 1;
  uint64_t mutations = 0, clades[10]{};
  for (uint64_t i = 0; i < 10; ++i) {
    g.nodes[i].source_id = int64_t(100 + i * 7);
    if (i >= 4) {
      g.nodes[i].sample_count = 1; g.nodes[i].samples_begin = i - 4;
      g.nodes[i].compat_sample_present = true; g.nodes[i].compat_sample = {i,1}; g.samples[i - 4] = {i,1};
    }
    if (!i) continue;
    auto& e = g.edges[i - 1];
    e = {.source_id = int64_t(1000+i), .parent = parents[i], .child = i,
          .clade = clades[parents[i]]++, .mutation_begin = mutations, .weight = float(i+1)};
    if (i == 1) e.weight = -0.0f;
    for (uint64_t site = 0; site < 4; ++site) if (sequences[i][site] != sequences[parents[i]][site]) {
      g.mutations[mutations] = {.position = int32_t(site+1), .parent = sequences[parents[i]][site],
        .alleles_begin = mutations, .allele_count = 1};
      g.alleles[mutations++] = sequences[i][site]; ++e.mutation_count;
    }
  }
  return finalize_graph(g, options, err);
}
struct oracle_node { uint64_t parent{none}; int32_t bases[4]{}; bool active{}; };
struct topology_oracle {
  oracle_node nodes[4096]{};
  topology_oracle() {
    for (uint64_t i = 0; i < 10; ++i) {
      nodes[i].parent = parents[i]; nodes[i].active = true;
      for (uint64_t j = 0; j < 4; ++j) nodes[i].bases[j] = sequences[i][j];
    }
  }
  void apply(const spr_result& move, const working_tree& tree) {
    CHECK(move.new_parent < 4096);
    const auto parent = nodes[move.src].parent, destination_parent = nodes[move.dst].parent;
    CHECK(parent == move.old_parent && destination_parent == move.old_destination_parent);
    if (move.suppressed) {
      uint64_t sibling = none;
      for (uint64_t i = 0; i < tree.node_slots(); ++i)
        if (nodes[i].active && nodes[i].parent == parent && i != move.src) sibling = i;
      CHECK(sibling == move.bridge_child);
      nodes[sibling].parent = nodes[parent].parent; nodes[parent].active = false;
    }
    auto& graft = nodes[move.new_parent]; graft.active = true; graft.parent = destination_parent;
    for (uint64_t j = 0; j < 4; ++j) graft.bases[j] = nodes[destination_parent].bases[j];
    nodes[move.src].parent = nodes[move.dst].parent = move.new_parent;
  }
  bool matches(const working_tree& tree, const graph& base, memory_budget& memory, error& err) const {
    buffer<genome_entry> entries{memory, true};
    for (uint64_t id = 0; id < tree.node_slots(); ++id) {
      const auto& actual = tree.node_at(id);
      if (id >= 4096 || actual.active != nodes[id].active) return false;
      if (!actual.active) continue;
      const auto actual_parent = actual.parent_edge == none ? none : tree.edge_at(actual.parent_edge).parent;
      if (actual_parent != nodes[id].parent) return false;
      uint64_t children = 0;
      for (uint64_t i = 0; i < tree.node_slots(); ++i) children += nodes[i].active && nodes[i].parent == id;
      if (children != actual.child_count || !base.genome_storage.materialize(actual.genome, entries, err)) return false;
      size_t cursor = 0;
      for (uint64_t site = 0; site < 4; ++site) if (nodes[id].bases[site] != int32_t(site)) {
        if (cursor >= entries.size() || entries[cursor].position != int32_t(site+1) || entries[cursor].base != nodes[id].bases[site]) return false;
        ++cursor;
      }
      if (cursor != entries.size()) return false;
    }
    return true;
  }
};
uint64_t digest(const working_tree& tree) {
  uint64_t value = 0xcbf29ce484222325ULL;
  auto mix = [&](uint64_t x) { value = (value ^ x) * 0x100000001b3ULL; };
  for (uint64_t i = 0; i < tree.node_slots(); ++i) if (tree.node_at(i).active) {
    const auto& n = tree.node_at(i); mix(i); mix(n.parent_edge); mix(n.first_child); mix(n.last_child);
    mix(n.child_count); mix(n.genome.id); mix(n.genome.count);
  }
  for (uint64_t i = 0; i < tree.edge_slots(); ++i) if (tree.edge_at(i).active) {
    const auto& e = tree.edge_at(i); mix(i); mix(e.parent); mix(e.child); mix(e.previous); mix(e.next);
    uint32_t bits{}; memcpy(&bits, &e.weight, sizeof(bits)); mix(bits);
  }
  return value;
}
void matrix(storage_backend backend, genome_mode mode, bool collisions) {
  memory_budget memory{uint64_t{128} << 20};
  {
    load_options options{.memory=&memory, .storage=backend, .genomes=mode, .force_hash_collisions=collisions};
    error err{}; graph base{}; CHECK(fixture(base, options, err)); working_tree tree{};
    CHECK(tree.initialize(base, options, err)); CHECK(tree.validate(err));
    const auto* old_node = &tree.node_at(5); const auto* old_edge = &tree.edge_at(0);
    topology_oracle oracle;
    auto step = [&](uint64_t src, uint64_t dst, bool suppressed) {
      spr_result result{}; CHECK(tree.apply(src,dst,result,err)); CHECK(result.suppressed == suppressed);
      oracle.apply(result,tree); CHECK(oracle.matches(tree,base,memory,err)); CHECK(tree.validate(err));
      graph snapshot{}; CHECK(tree.snapshot(snapshot,options,err)); CHECK(tree.verify_snapshot(snapshot,err));
      CHECK(validate_semantics(snapshot,options,err));
    };
    step(5,7,true);   // Suppress a binary source parent.
    step(8,4,false);  // Keep the source polytomy (3 -> 2 children).
    step(6,1,false);  // Regraft above its own multifurcating parent/root.
    uint64_t random = 1979;
    for (uint64_t i = 0; i < 180; ++i) {
      spr_result result{}; CHECK(tree.random_step(random,512,result,err)); oracle.apply(result,tree);
      CHECK(oracle.matches(tree,base,memory,err));
      if (i % 23 == 0) {
        CHECK(tree.validate(err)); graph snapshot{}; CHECK(tree.snapshot(snapshot,options,err));
        CHECK(tree.verify_snapshot(snapshot,err)); CHECK(validate_semantics(snapshot,options,err));
        if (!i) {
          const auto saved_root = snapshot.root;
          snapshot.root = snapshot.nodes.size(); CHECK(!tree.verify_snapshot(snapshot,err));
          snapshot.root = (saved_root+1)%snapshot.nodes.size(); CHECK(!tree.verify_snapshot(snapshot,err));
          snapshot.root = saved_root;
          const auto saved_id = snapshot.reference_id;
          snapshot.reference_id = {0,5}; CHECK(!tree.verify_snapshot(snapshot,err));
          snapshot.reference_id = saved_id; CHECK(tree.verify_snapshot(snapshot,err));
        }
        if (snapshot.edges.size()) {
          auto saved = snapshot.edges[0].weight; snapshot.edges[0].weight = 42;
          CHECK(!tree.verify_snapshot(snapshot,err)); snapshot.edges[0].weight = saved;
          CHECK(tree.verify_snapshot(snapshot,err));
        }
      }
    }
    CHECK(old_node == &tree.node_at(5) && old_edge == &tree.edge_at(0));
    CHECK(tree.metrics.accepted == 183 && tree.metrics.local_checks >= 183);
    CHECK(tree.metrics.live_nodes == tree.metrics.live_edges + 1);
    CHECK(tree.validate(err));
  }
  CHECK(memory.current() == 0 && memory.scratch_current() == 0);
}
void invalid_and_reproducible() {
  memory_budget memory{uint64_t{64}<<20};
  load_options options{.memory=&memory}; error err{}; graph base{}; CHECK(fixture(base,options,err));
  working_tree a{}, b{}; CHECK(a.initialize(base,options,err)); CHECK(b.initialize(base,options,err));
  const uint64_t invalid[][2]{{0,4},{1,4},{4,4},{2,5},{5,6},{5,2},{9999,4},{4,0}};
  for (const auto& pair : invalid) {
    const auto before=digest(a), allocations=memory.allocation_count();
    spr_result out{.src=777,.dst=888}; CHECK(!a.apply(pair[0],pair[1],out,err));
    CHECK(err.code==errc::invalid_graph && out.src==777 && out.dst==888);
    CHECK(digest(a)==before && memory.allocation_count()==allocations); CHECK(a.validate(err));
  }
  uint64_t seed_a=0,seed_b=0;
  for (uint64_t i=0;i<200;++i) {
    spr_result x{},y{}; CHECK(a.random_step(seed_a,512,x,err)); CHECK(b.random_step(seed_b,512,y,err));
    CHECK(seed_a==seed_b && x.src==y.src && x.dst==y.dst && x.new_parent==y.new_parent);
    CHECK(digest(a)==digest(b));
  }
  CHECK(a.validate(err)); CHECK(b.validate(err));
}
void high_fanout(storage_backend backend) {
  memory_budget memory{uint64_t{64}<<20};
  {
    load_options options{.memory=&memory,.storage=backend}; error err{}; graph base{};
    constexpr uint64_t leaves=2738;
    graph_plan plan{.nodes=leaves+2,.edges=leaves+1,.strings=1+leaves*8,.samples=leaves};
    CHECK(base.initialize(plan,options,err)); base.reference_sequence={0,1}; base.strings[0]='A';
    base.edges[0]={.parent=0,.child=1,.weight=2};
    for(uint64_t i=0;i<leaves;++i) {
      auto& n=base.nodes[i+2]; n.samples_begin=i; n.sample_count=1; n.compat_sample_present=true;
      n.compat_sample={1+i*8,8}; base.samples[i]=n.compat_sample;
      for(uint64_t j=0;j<8;++j) base.strings[1+i*8+j]=uint8_t("0123456789abcdef"[(i>>(j*4))&15]);
      base.edges[i+1]={.parent=1,.child=i+2,.clade=i,.weight=3};
    }
    CHECK(finalize_graph(base,options,err)); working_tree tree{}; CHECK(tree.initialize(base,options,err));
    spr_result result{}; CHECK(tree.apply(2,3,result,err)); CHECK(!result.suppressed);
    CHECK(tree.node_at(1).active && tree.node_at(1).child_count==leaves-1);
    CHECK(tree.node_at(result.new_parent).child_count==2 && tree.metrics.live_nodes==leaves+3);
    CHECK(tree.validate(err)); graph snapshot{}; CHECK(tree.snapshot(snapshot,options,err));
    CHECK(tree.verify_snapshot(snapshot,err)); CHECK(validate_semantics(snapshot,options,err));
  }
  CHECK(memory.current()==0);
}
void budget_retry(storage_backend backend, uint64_t planned = 0) {
  memory_budget source_memory{uint64_t{64}<<20}; load_options source_options{.memory=&source_memory};
  graph base{}; error err{}; CHECK(fixture(base,source_options,err));
  memory_budget memory{backend==storage_backend::chain ? 240*1024ULL : 1024*1024ULL};
  {
    load_options options{.memory=&memory,.storage=backend}; working_tree tree{};
    CHECK(tree.initialize(base,options,err,{.additional_node_slots=planned}));
    buffer<uint8_t> ballast{memory}; CHECK(ballast.resize(backend==storage_backend::chain ? 80*1024 : 256*1024,err));
    bool failed=false; uint64_t state=17;
    for(uint64_t i=0;i<2000;++i) {
      const auto before=digest(tree); spr_result out{.src=777,.dst=888};
      if(!tree.random_step(state,512,out,err)) {
        CHECK(err.code==errc::resource_limit && out.src==777 && out.dst==888 && digest(tree)==before);
        failed=true; break;
      }
    }
    CHECK(failed); ballast=buffer<uint8_t>{memory};
    CHECK(tree.validate(err)); spr_result resumed{}; CHECK(tree.random_step(state,1024,resumed,err)); CHECK(tree.validate(err));
    graph snapshot{}; CHECK(tree.snapshot(snapshot,source_options,err)); CHECK(tree.verify_snapshot(snapshot,err));
    CHECK(validate_semantics(snapshot,source_options,err));
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
void lifetime_and_snapshot_retry(storage_backend backend, genome_mode mode) {
  memory_budget memory{uint64_t{64}<<20};
  {
    load_options options{.memory=&memory,.storage=backend,.genomes=mode}; error err{}; graph saved{};
    {
      graph base{}; CHECK(fixture(base,options,err)); working_tree tree{}; CHECK(tree.initialize(base,options,err));
      spr_result move{}; CHECK(tree.apply(5,7,move,err)); CHECK(tree.snapshot(saved,options,err)); CHECK(tree.verify_snapshot(saved,err));
      memory_budget tiny{1024};
      { load_options small{.memory=&tiny,.storage=backend}; graph failed{}; CHECK(!tree.snapshot(failed,small,err)); CHECK(tree.usable()); }
      CHECK(tiny.current()==0);
      graph retry{}; CHECK(tree.snapshot(retry,options,err)); CHECK(tree.verify_snapshot(retry,err));
      CHECK(!tree.snapshot(retry,options,err)); CHECK(tree.usable()); CHECK(validate_semantics(retry,options,err));
    }
    CHECK(validate_semantics(saved,options,err));
    auto* output=tmpfile(); CHECK(output!=nullptr);
    if(output){CHECK(dump_graph(saved,fileno(output),err));CHECK(fclose(output)==0);}
  }
  CHECK(memory.current()==0);
}
void exhausted_sampler() {
  memory_budget memory{uint64_t{8}<<20}; load_options options{.memory=&memory}; error err{}; graph base{};
  CHECK(base.initialize({.nodes=2,.edges=1,.strings=2,.samples=1},options,err));
  base.strings[0]='A';base.strings[1]='a';base.reference_sequence={0,1};base.samples[0]={1,1};
  base.nodes[1].samples_begin=0;base.nodes[1].sample_count=1;base.edges[0]={.parent=0,.child=1};
  CHECK(finalize_graph(base,options,err)); working_tree tree{};CHECK(tree.initialize(base,options,err));
  uint64_t state=1; const auto before=digest(tree), allocations=memory.allocation_count();
  spr_result out{.src=777}; CHECK(!tree.random_step(state,7,out,err));
  CHECK(err.code==errc::unsupported && out.src==777 && tree.metrics.attempted==7 && tree.metrics.exhausted==1);
  CHECK(digest(tree)==before && memory.allocation_count()==allocations);
}
void identities() {
  {graph empty{};CHECK(empty.text_equal({},{}));
    CHECK(!empty.text_equal({1,0},{}));CHECK(!empty.text_equal({__UINT64_MAX__,0},{}));}
  const uint8_t a[]{'a'}, a_zero[]{'a',0}, a_zero_b[]{'a',0,'b'}, unicode[]{0xc3,0xa9};
  const byte_view names[]{{a,1},{a_zero,2},{a_zero_b,3},{unicode,2}};
  for (unsigned collisions=0;collisions<2;++collisions) for (unsigned variant=0;variant<3;++variant) {
    memory_budget memory{uint64_t{8}<<20};
    { graph retained{};
    {
      load_options options{.memory=&memory,.force_hash_collisions=collisions!=0}; error err{}; graph base{};
      graph_plan plan{.nodes=6,.edges=5,.strings=9,.samples=4};
      CHECK(base.initialize(plan,options,err)); base.strings[0]='A';base.reference_sequence={0,1};
      base.edges[0]={.parent=0,.child=1};uint64_t offset=1;
      for(uint64_t i=0;i<4;++i){
        auto text=names[i];
        if(variant==1 && i==1)text=names[0];
        if(variant==2 && i==1)text={};
        for(size_t j=0;j<text.size;++j)base.strings[offset+j]=text.data[j];
        auto& n=base.nodes[i+2];n.samples_begin=i;n.sample_count=1;
        // Exercise both resolver arms, including explicit empty compatibility
        // labels rather than silently taking a nonempty secondary name.
        n.compat_sample_present=i%2;n.compat_sample={offset,text.size};base.samples[i]={offset,text.size};
        base.edges[i+1]={.parent=1,.child=i+2,.clade=i};offset+=text.size;
      }
      CHECK(finalize_graph(base,options,err));working_tree tree{};
      if(!variant){
        const auto held=memory.current(),allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes(),peak=memory.peak();
        const auto scratch=memory.scratch_current(),scratch_peak=memory.scratch_peak();
        const uint8_t changed[]{'a',0,'z'};
        CHECK(base.text_equal(base.samples[2],{a_zero_b,3}));
        CHECK(!base.text_equal(base.samples[2],{changed,3}));
        CHECK(!base.text_equal(base.samples[2],{a_zero_b,2}));
        const auto end=base.strings.size();CHECK(base.text_equal({end,0},{}));
        CHECK(!base.text_equal({end+1,0},{}));CHECK(!base.text_equal({__UINT64_MAX__,0},{}));
        CHECK(!base.text_equal({end-1,2},{a_zero_b,2}));
        CHECK(!base.text_equal({__UINT64_MAX__,1},{a,1}));
        CHECK(!base.text_equal({0,__UINT64_MAX__},{a_zero_b,3}));
        CHECK(!base.text_equal({0,0},{a_zero_b,3}));
        CHECK(memory.current()==held&&memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies&&
          memory.peak()==peak&&memory.scratch_current()==scratch&&memory.scratch_peak()==scratch_peak);
        CHECK(tree.initialize(base,options,err));spr_result move{};CHECK(tree.apply(2,3,move,err));
        graph output{};CHECK(tree.snapshot(output,options,err));CHECK(tree.verify_snapshot(output,err));
        uint64_t binary=none;
        for(uint64_t i=0;i<output.samples.size();++i)if(output.samples[i].size==3){CHECK(binary==none);binary=i;}
        CHECK(binary!=none);
        if(binary!=none){const auto ref=output.samples[binary];
          CHECK(output.strings[ref.offset]=='a'&&output.strings[ref.offset+1]==0&&output.strings[ref.offset+2]=='b');
          output.strings[ref.offset+2]='z';err={};CHECK(!tree.verify_snapshot(output,err));
          output.strings[ref.offset+2]='b';err={};CHECK(tree.verify_snapshot(output,err));}
        const auto saved_id=output.reference_id;CHECK(!saved_id.size);
        output.reference_id={output.strings.size(),0};err={};CHECK(tree.verify_snapshot(output,err));
        output.reference_id={output.strings.size()+1,0};err={};CHECK(!tree.verify_snapshot(output,err));
        output.reference_id={__UINT64_MAX__,0};err={};CHECK(!tree.verify_snapshot(output,err));
        output.reference_id=saved_id;err={};CHECK(tree.verify_snapshot(output,err));
        CHECK(tree.snapshot(retained,options,err));CHECK(tree.verify_snapshot(retained,err));
      }else{
        CHECK(!tree.initialize(base,options,err));CHECK(!tree.usable());
        CHECK(err.code==(variant==1 ? errc::invalid_graph : errc::unsupported));
      }
    }
    if(!variant){load_options options{.memory=&memory,.force_hash_collisions=collisions!=0};error err{};
      CHECK(validate_semantics(retained,options,err));unsigned found{};
      for(uint64_t i=0;i<retained.samples.size();++i)if(retained.samples[i].size==3){
        CHECK(retained.text_equal(retained.samples[i],{a_zero_b,3}));++found;}
      CHECK(found==1);}
    }
    CHECK(memory.current()==0 && memory.scratch_current()==0);
  }
}
void same_records(const working_tree& a, const working_tree& b) {
  CHECK(a.node_slots()==b.node_slots() && a.edge_slots()==b.edge_slots());
  if(a.node_slots()!=b.node_slots() || a.edge_slots()!=b.edge_slots())return;
  for(uint64_t i=0;i<a.node_slots();++i){
    const auto& x=a.node_at(i); const auto& y=b.node_at(i);
    CHECK(x.source_node==y.source_node && x.parent_edge==y.parent_edge && x.first_child==y.first_child &&
      x.last_child==y.last_child && x.child_count==y.child_count && x.genome.id==y.genome.id &&
      x.genome.count==y.genome.count && x.kind==y.kind && x.active==y.active);
  }
  for(uint64_t i=0;i<a.edge_slots();++i){
    const auto& x=a.edge_at(i); const auto& y=b.edge_at(i);
    uint32_t xb{},yb{};memcpy(&xb,&x.weight,4);memcpy(&yb,&y.weight,4);
    CHECK(x.parent==y.parent && x.child==y.child && x.previous==y.previous && x.next==y.next &&
      xb==yb && x.active==y.active);
  }
}
void capacity_plans(storage_backend backend, genome_mode mode) {
  memory_budget memory{uint64_t{128}<<20};
  {
    load_options options{.memory=&memory,.storage=backend,.genomes=mode};error err{};graph base{};
    CHECK(fixture(base,options,err));
    constexpr uint64_t moves=64;
    working_tree plain{},planned{},short_plan{};
    CHECK(plain.initialize(base,options,err));
    CHECK(planned.initialize(base,options,err,{.additional_node_slots=moves}));
    CHECK(short_plan.initialize(base,options,err,{.additional_node_slots=1}));
    CHECK(planned.metrics.working_index_bytes==2*(base.nodes.size()+moves)*sizeof(uint64_t));
    CHECK(planned.metrics.planned_additional_node_slots==moves);
    const auto* stable_node=&planned.node_at(5);const auto* stable_edge=&planned.edge_at(0);
    uint64_t a=1979,b=1979,c=1979;
    for(uint64_t i=0;i<moves;++i){
      spr_result x{},y{},z{};
      CHECK(plain.random_step(a,1000,x,err));CHECK(planned.random_step(b,1000,y,err));CHECK(short_plan.random_step(c,1000,z,err));
      CHECK(a==b && a==c && x.src==y.src && x.src==z.src && x.dst==y.dst && x.dst==z.dst &&
        x.new_parent==y.new_parent && x.new_parent==z.new_parent && x.suppressed==y.suppressed && x.suppressed==z.suppressed);
      same_records(plain,planned);same_records(plain,short_plan);
    }
    CHECK(planned.metrics.inventory_growths==0 && planned.metrics.inventory_copied_bytes==0);
    CHECK(plain.metrics.inventory_growths>0 && plain.metrics.inventory_copied_bytes>0);
    CHECK(short_plan.metrics.inventory_growths>0 && short_plan.metrics.inventory_copied_bytes>0);
    CHECK(stable_node==&planned.node_at(5) && stable_edge==&planned.edge_at(0));
    CHECK(plain.validate(err));CHECK(planned.validate(err));CHECK(short_plan.validate(err));
    graph a_snapshot{},b_snapshot{},c_snapshot{};
    CHECK(plain.snapshot(a_snapshot,options,err));CHECK(planned.snapshot(b_snapshot,options,err));CHECK(short_plan.snapshot(c_snapshot,options,err));
    CHECK(plain.verify_snapshot(a_snapshot,err));CHECK(planned.verify_snapshot(b_snapshot,err));CHECK(short_plan.verify_snapshot(c_snapshot,err));
    CHECK(validate_semantics(a_snapshot,options,err));CHECK(validate_semantics(b_snapshot,options,err));CHECK(validate_semantics(c_snapshot,options,err));
    working_tree overflow{};auto allocations=memory.allocation_count();
    CHECK(!overflow.initialize(base,options,err,{.additional_node_slots=__UINT64_MAX__}));
    CHECK(err.code==errc::overflow && !overflow.usable() && memory.allocation_count()==allocations);
    CHECK(!overflow.initialize(base,options,err,{.additional_node_slots=uint64_t(__INT64_MAX__)}));
    CHECK(err.code==errc::overflow && memory.allocation_count()==allocations);
    memory_budget tiny{uint64_t{1}<<20};
    {
      load_options small{.memory=&tiny,.storage=backend};working_tree failed{};
      CHECK(!failed.initialize(base,small,err,{.additional_node_slots=1000000}));
      CHECK(err.code==errc::resource_limit && !failed.usable());
    }
    CHECK(tiny.current()==0 && tiny.scratch_current()==0);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
}
int main(){
  for(auto backend:backends){
    for(auto mode:modes){matrix(backend,mode,false);matrix(backend,mode,true);lifetime_and_snapshot_retry(backend,mode);capacity_plans(backend,mode);}
    high_fanout(backend);budget_retry(backend);budget_retry(backend,16);
  }
  invalid_and_reproducible();exhausted_sampler();identities();
  if(!failures)printf("multifurcating SPR tests passed\n");
  return failures?1:0;
}
