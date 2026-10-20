#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/retained_spr.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("compact snapshot assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
constexpr uint64_t parents[]{spr_no_id,0,1,2,2,3,3,4,4,1};
constexpr uint64_t sites=37;
int32_t ref(uint64_t p){return int32_t((p-1)%4);}
int32_t state(uint64_t n,uint64_t p,bool zero=false) {
  if(zero)return ref(p);
  if(n>=1&&n<=4&&(p==1||p==16||p==37))return (ref(p)+2)%4;
  if((n==5||n==7)&&(p==1||p==17||p==37))return (ref(p)+1)%4;
  if((n==6||n==8)&&(p==2||p==16||p==31))return (ref(p)+1)%4;
  return ref(p);
}
bool fixture(graph& g,const load_options& options,uint64_t padding,error& err,bool zero=false) {
  uint64_t mutations{};
  for(uint64_t n=1;n<10;++n)for(uint64_t p=1;p<=sites;++p)
    mutations+=uint64_t(state(n,p,zero)!=state(parents[n],p,zero));
  if(!g.initialize({.nodes=10,.edges=9,.mutations=mutations,.alleles=mutations,
    .strings=96+padding,.samples=8+padding,.annotations=1+padding},options,err))return false;
  for(uint64_t k=0;k<g.strings.size();++k)g.strings[k]=uint8_t('a'+k%26);
  for(uint64_t p=1;p<=sites;++p)g.strings[p-1]=uint8_t("ACGT"[ref(p)]);
  g.reference_sequence={0,sites};g.reference_id={37,3};g.newick={80,8};
  g.annotations[0]={40,4};uint64_t sample{},mutation{},clades[10]{};
  for(uint64_t n=0;n<10;++n) {
    auto& node=g.nodes[n];node.source_id=n%2?-17:991;node.label={44,2};node.annotation_count=1;
    if(n>=5) {
      g.strings[48+sample]=uint8_t('A'+sample);g.samples[sample]={48+sample,1};
      node.samples_begin=sample;node.sample_count=1;node.compat_sample_present=true;node.compat_sample=g.samples[sample++];
      if(n==5){g.samples[sample++]={60,3};++node.sample_count;}
    }
    if(!n)continue;
    auto& e=g.edges[n-1];e={.source_id=n%2?-99:711,.parent=parents[n],.child=n,
      .clade=clades[parents[n]]++,.mutation_begin=mutation,.weight=n==2?-0.0f:float(n+1)};
    for(uint64_t p=1;p<=sites;++p) {
      const auto a=state(parents[n],p,zero),b=state(n,p,zero);if(a==b)continue;
      g.mutations[mutation]={.position=int32_t(p),.parent=a,.alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++]=b;++e.mutation_count;
    }
  }
  if(!finalize_graph(g,options,err))return false;
  // Retained but unreachable source history must never size compact scratch.
  for(uint64_t k=0;k<(padding?64:0);++k) {
    genome_entry entries[3]{{1,int32_t(k%4)},{16,int32_t((k/4)%4)},{37,int32_t((k/16)%4)}};
    genome_handle unused{};if(!g.genome_storage.from_entries(entries,3,unused,err))return false;
  }
  return true;
}
bool same_genome(const graph& a,uint64_t x,const graph& b,uint64_t y,error& err) {
  int order{};return a.genome_storage.compare(a.nodes[x].genome,b.genome_storage,b.nodes[y].genome,order,err)&&!order;
}
// Independent dense four-state Sankoff over ALL reference positions. It does
// not use active-site discovery or the streamed/point projection algorithms.
bool optimum(const graph& g,uint64_t& score,uint64_t& ua,error& err) {
  memory_budget memory{uint64_t{4}<<20};buffer<uint64_t> costs{memory,true};
  if(!costs.resize(size_t(g.nodes.size()*4),err))return false;score=ua=0;
  for(uint64_t p=1;p<=g.reference_sequence.size;++p) {
    for(uint64_t k=g.nodes.size();k-- >0;) {
      const auto id=g.topological[k];const auto& node=g.nodes[id];
      for(uint64_t b=0;b<4;++b) {
        uint64_t value{};
        if(node.kind==node_kind::leaf)value=uint64_t(fitch_test::base(g,id,int32_t(p))!=int32_t(b))*1000000000;
        else for(uint64_t c=0;c<node.outgoing_count;++c) {
          const auto child=g.edges[g.outgoing[node.outgoing_begin+c]].child;uint64_t best=__UINT64_MAX__;
          for(uint64_t d=0;d<4;++d){const auto cost=costs[size_t(child*4+d)]+uint64_t(b!=d);if(cost<best)best=cost;}
          value+=best;
        }
        costs[size_t(id*4+b)]=value;
      }
    }
    const auto fixed=uint64_t(fitch_test::base(g,g.root,int32_t(p)));score+=costs[size_t(g.root*4+fixed)];
    const auto child=g.edges[g.outgoing[g.nodes[g.root].outgoing_begin]].child;uint64_t best=__UINT64_MAX__;
    for(uint64_t b=0;b<4;++b)if(costs[size_t(child*4+b)]<best)best=costs[size_t(child*4+b)];
    ua+=uint64_t(costs[size_t(child*4+fixed)]!=best);
  }
  return true;
}
void score_controls(working_tree& tree,storage_backend pool,genome_mode mode) {
  error err{};memory_budget projection_memory{uint64_t{16}<<20};graph oracle{};compact_snapshot_metrics m{};
  load_options options{.memory=&projection_memory,.storage=pool,.genomes=mode};
  CHECK(snapshot_working_tree_compact(tree,oracle,options,m,err));
  uint64_t expected{},expected_ua{};CHECK(optimum(oracle,expected,expected_ua,err));
  constexpr working_fitch_leaf_access policies[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream};
  for(auto policy:policies) {
    memory_budget memory{uint64_t{16}<<20};working_fitch_metrics direct{};
    CHECK(score_working_tree(tree,memory,{.tile_sites=16},policy,direct,err));
    CHECK(direct.score==expected&&direct.ua_score==expected_ua&&!memory.current());
  }
  constexpr working_fitch_mode controls[]{working_fitch_mode::snapshot,working_fitch_mode::compact_snapshot};
  for(auto kind:controls) {
    memory_budget memory{uint64_t{16}<<20};graph projection{},assigned{};
    working_fitch_job job{.input=&tree,.memory=&memory,.options={.memory=&memory,.storage=pool,.genomes=mode},
      .algorithm={.tile_sites=16},.mode=kind,.projection=&projection,.output=&assigned};
    CHECK(run_working_fitch(job));CHECK(job.score==expected&&job.ua_score==expected_ua);
    CHECK(job.reassignment.dp_passes==2&&job.validation.score==expected&&job.validation.ua_score==expected_ua);
    CHECK(same_genome(oracle,oracle.root,assigned,assigned.root,err));
    if(kind==working_fitch_mode::compact_snapshot)CHECK(job.compact.nodes==tree.live_node_count()&&job.compact.remap_bytes);
  }
}
void crossing(storage_backend source_pool,genome_mode source_mode,storage_backend pool,genome_mode mode,bool zero=false) {
  memory_budget sm{uint64_t{32}<<20},am{uint64_t{16}<<20},wm{uint64_t{16}<<20},om{uint64_t{16}<<20};
  graph source{},out{};error err{};load_options so{.memory=&sm,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=true};
  CHECK(fixture(source,so,4096,err,zero));fitch_test::frozen frozen{source};
  anchored_source atlas{};CHECK(atlas.initialize(source,1979,{.memory=&am},err));anchor_handle anchor{};CHECK(atlas.prepare_anchor(2,anchor,err));
  working_tree tree{};load_options wo{.memory=&wm,.storage=pool,.genomes=mode,.force_hash_collisions=true};
  CHECK(tree.initialize(anchor,wo,err,{.additional_node_slots=4}));
  load_options oo{.memory=&om,.storage=pool,.genomes=mode,.force_hash_collisions=true};compact_snapshot_metrics m{};
  const auto wm_live=wm.current(),wm_alloc=wm.allocation_count(),wm_copy=wm.tracked_copy_bytes();const auto metrics=tree.metrics;
  CHECK(snapshot_working_tree_compact(tree,out,oo,m,err));CHECK(tree.verify_snapshot(out,err));
  auto fixed=oo;fixed.root_boundary=tree.boundary();CHECK(validate_semantics(out,fixed,err));
  CHECK(out.nodes.size()==8&&out.edges.size()==7&&out.strings.size()<source.strings.size());
  CHECK(m.nodes==8&&m.edges==7&&m.samples==5&&m.annotations==7&&m.count_edges==7&&m.write_edges==7);
  CHECK(m.remap_bytes==tree.node_slots()*sizeof(uint64_t)&&m.mutations==out.mutations.size());
  CHECK(m.payload_copied_bytes==m.strings+(m.samples+m.annotations)*sizeof(text_ref));
  CHECK(out.samples.size()==5&&out.annotations.size()==7&&!out.newick.size);
  CHECK(out.nodes[out.root].kind==node_kind::ua&&!out.nodes[out.root].label.size&&!out.nodes[out.root].sample_count&&!out.nodes[out.root].annotation_count);
  CHECK(same_genome(source,1,out,out.root,err));CHECK(frozen.unchanged(source));
  // Publication itself is fully read-only; the explicit verifier above is
  // allowed to acquire/release working-budget scratch and update metrics.
  CHECK(wm.current()==wm_live&&wm.tracked_copy_bytes()==wm_copy&&wm.allocation_count()>=wm_alloc);
  CHECK(tree.metrics.accepted==metrics.accepted&&tree.metrics.node_slots==metrics.node_slots);
  score_controls(tree,pool,mode);
  if(!zero) {
    spr_result move{};spr_trial_token token{};
    CHECK(tree.begin_trial(3,6,move,token,err));score_controls(tree,pool,mode);
    CHECK(tree.rollback_trial(token,err));score_controls(tree,pool,mode);
    CHECK(tree.begin_trial(3,6,move,token,err)&&tree.commit_trial(token,err));score_controls(tree,pool,mode);
  }
  CHECK(frozen.unchanged(source));
  // Corruption checks use a still-live original snapshot and unchanged tree
  // only in zero-site crossings; other crossings changed topology above.
  if(zero) {
    auto saved=out.nodes[1].label;out.nodes[1].label.size=0;CHECK(!tree.verify_snapshot(out,err));out.nodes[1].label=saved;
    const auto weight=out.edges[0].weight;out.edges[0].weight=7;CHECK(!tree.verify_snapshot(out,err));out.edges[0].weight=weight;
    CHECK(tree.verify_snapshot(out,err));
  }
}
void bounded_padding() {
  compact_snapshot_metrics observed[2]{};
  for(unsigned padded=0;padded<2;++padded) {
    memory_budget sm{uint64_t{32}<<20},am{uint64_t{16}<<20},wm{uint64_t{16}<<20},om{uint64_t{16}<<20};
    graph source{},out{};error err{};load_options so{.memory=&sm};CHECK(fixture(source,so,padded?16384:0,err));
    anchored_source atlas{};CHECK(atlas.initialize(source,1,{.memory=&am},err));anchor_handle anchor{};CHECK(atlas.prepare_anchor(2,anchor,err));
    working_tree tree{};CHECK(tree.initialize(anchor,{.memory=&wm},err));const auto source_live=sm.current(),source_alloc=sm.allocation_count(),source_copy=sm.tracked_copy_bytes();
    const auto live=wm.current(),alloc=wm.allocation_count(),copy=wm.tracked_copy_bytes();const auto metrics=tree.metrics;
    CHECK(snapshot_working_tree_compact(tree,out,{.memory=&om},observed[padded],err));
    CHECK(source_live==sm.current()&&source_alloc==sm.allocation_count()&&source_copy==sm.tracked_copy_bytes());
    CHECK(live==wm.current()&&alloc==wm.allocation_count()&&copy==wm.tracked_copy_bytes()&&!memcmp(&metrics,&tree.metrics,sizeof(metrics)));
  }
  const auto& a=observed[0];const auto& b=observed[1];
  CHECK(a.nodes==b.nodes&&a.edges==b.edges&&a.mutations==b.mutations&&a.strings==b.strings&&a.samples==b.samples&&a.annotations==b.annotations);
  CHECK(a.remap_bytes==b.remap_bytes&&a.payload_copied_bytes==b.payload_copied_bytes);
}
void failures_and_lifetime() {
  memory_budget om{uint64_t{16}<<20};graph retained{};error err{};
  {
    memory_budget sm{uint64_t{32}<<20},am{uint64_t{16}<<20},wm{uint64_t{16}<<20};graph source{};
    CHECK(fixture(source,{.memory=&sm},4096,err));anchored_source atlas{};CHECK(atlas.initialize(source,1,{.memory=&am},err));
    anchor_handle anchor{};CHECK(atlas.prepare_anchor(2,anchor,err));working_tree tree{};CHECK(tree.initialize(anchor,{.memory=&wm},err));
    compact_snapshot_metrics m{};fitch_test::frozen frozen{source};
    {graph rejected{};load_options cap{.memory=&om,.max_nodes=7};CHECK(!snapshot_working_tree_compact(tree,rejected,cap,m,err)&&err.code==errc::resource_limit&&!rejected.memory&&!om.current());}
    {graph rejected{};load_options cap{.memory=&om,.max_edges=6};CHECK(!snapshot_working_tree_compact(tree,rejected,cap,m,err)&&!rejected.memory&&!om.current());}
    {graph rejected{};CHECK(!snapshot_working_tree_compact(tree,rejected,{.memory=&sm},m,err)&&!rejected.memory);}
    {graph rejected{};load_options invalid{.memory=&om,.genomes=static_cast<genome_mode>(99)};CHECK(!snapshot_working_tree_compact(tree,rejected,invalid,m,err)&&!rejected.memory);}
    constexpr uint64_t limits[]{0,256,4096};
    for(uint64_t limit:limits) {
      memory_budget tiny{limit};{graph rejected{};CHECK(!snapshot_working_tree_compact(tree,rejected,{.memory=&tiny},m,err));}CHECK(!tiny.current()&&!tiny.scratch_current());
    }
    CHECK(snapshot_working_tree_compact(tree,retained,{.memory=&om},m,err));
    CHECK(!snapshot_working_tree_compact(tree,retained,{.memory=&om},m,err));
    working_fitch_job invalid{.input=&tree,.memory=&om,.options={.memory=&om},.mode=working_fitch_mode::compact_snapshot,
      .leaf_access=working_fitch_leaf_access::stream};
    CHECK(!run_working_fitch(invalid)&&invalid.problem.code==errc::invalid_graph);
    CHECK(frozen.unchanged(source));
  }
  auto owned=load_options{.memory=&om};owned.root_boundary={&retained.genome_storage,retained.nodes[retained.root].genome};
  CHECK(validate_semantics(retained,owned,err)&&fitch_test::base(retained,retained.root,1)==state(1,1));
}
void retained_controls() {
  memory_budget sm{uint64_t{32}<<20},am{uint64_t{16}<<20};graph source{};error err{};
  CHECK(fixture(source,{.memory=&sm},4096,err));anchored_source atlas{};CHECK(atlas.initialize(source,1,{.memory=&am},err));
  anchor_handle anchor{};CHECK(atlas.prepare_anchor(2,anchor,err));fitch_test::frozen frozen{source};
  struct slot {memory_budget wm{uint64_t{16}<<20},qm{uint64_t{16}<<20};working_tree tree{};retained_spr_trial trials[8]{};};
  slot slots[3]{};retained_spr_job jobs[3]{};
  for(unsigned k=0;k<3;++k) {
    auto& s=slots[k];CHECK(s.tree.initialize(anchor,{.memory=&s.wm},err,{.additional_node_slots=8}));
    jobs[k]={.id=12,.working=&s.tree,.memory=&s.qm,.options={.memory=&s.qm},
      .mode=k==2?retained_spr_mode::compact_snapshot:retained_spr_mode::direct,
      .leaf_access=k==1?working_fitch_leaf_access::stream:working_fitch_leaf_access::point,
      .trials=s.trials,.trial_capacity=8};
    CHECK(run_retained_spr(jobs[k])&&jobs[k].query_count==9&&jobs[k].completed_trials==8&&!s.qm.current());
    CHECK(!s.tree.trial_pending()&&s.tree.validate(err));
  }
  for(unsigned k=1;k<3;++k) {
    CHECK(jobs[k].initial.score==jobs[0].initial.score&&jobs[k].initial.ua_score==jobs[0].initial.ua_score);
    CHECK(jobs[k].final_score==jobs[0].final_score&&jobs[k].final_ua_score==jobs[0].final_ua_score&&
      jobs[k].final_rng_state==jobs[0].final_rng_state&&jobs[k].accepted==jobs[0].accepted);
    for(unsigned t=0;t<8;++t) {
      const auto& a=slots[0].trials[t];const auto& b=slots[k].trials[t];
      CHECK(a.state_before==b.state_before&&a.state_after==b.state_after&&a.accepted==b.accepted&&
        a.candidate_score==b.candidate_score&&a.candidate_ua_score==b.candidate_ua_score);
      CHECK(a.move.src==b.move.src&&a.move.dst==b.move.dst&&a.move.new_parent==b.move.new_parent);
      if(k==2)CHECK(b.query.compact.nodes==b.candidate_nodes&&b.query.compact.edges==b.candidate_edges);
    }
  }
  CHECK(frozen.unchanged(source));
}
}
int main() {
  constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
  constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
  for(auto source_pool:pools)for(auto source_mode:modes)for(auto pool:pools)for(auto mode:modes)crossing(source_pool,source_mode,pool,mode);
  crossing(storage_backend::chain,genome_mode::shared,storage_backend::chain,genome_mode::copied,true);
  bounded_padding();failures_and_lifetime();retained_controls();
  if(!failures)printf("Compact fragment publication and fixed-boundary point/stream/control scoring passed\n");
  return failures?1:0;
}
