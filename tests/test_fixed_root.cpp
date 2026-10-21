#include "fitch_fixture.hpp"
#include <ogi_phylo/scored_spr.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>

using namespace fitch_test;
namespace {
int failures{};
void check(bool value, int line) {
  if (!value) { printf("Fixed-root assertion failed at %d\n", line); ++failures; }
}
#define CHECK(x) check(bool(x), __LINE__)

bool seed_store(graph& g, const load_options& options, genome_handle& seed, error& err) {
  if (!g.initialize({.nodes=1,.strings=3}, options, err)) return false;
  for (uint64_t p=0;p<3;++p) g.strings[p]='A';
  g.reference_sequence={0,3};
  constexpr genome_entry entries[]{{1,2},{2,3},{3,1}};
  return finalize_graph(g, options, err) && g.genome_storage.from_entries(entries,3,seed,err);
}

bool trap(graph& g, const load_options& options, error& err) {
  if (!g.initialize({.nodes=4,.edges=3,.mutations=3,.alleles=3,.strings=12,
                     .samples=2,.annotations=1}, options, err)) return false;
  for (uint64_t p=0;p<12;++p) g.strings[p]=uint8_t("AAAxyrootann"[p]);
  g.reference_sequence={0,3}; g.reference_id={5,4};
  g.samples[0]={3,1}; g.samples[1]={4,1}; g.annotations[0]={9,3};
  for (uint64_t n=0;n<4;++n) {
    g.nodes[n].source_id=n?int64_t(30+n):-77;
    g.nodes[n].label={5,4}; g.nodes[n].annotation_count=1;
    if (n>1) { g.nodes[n].samples_begin=n-2; g.nodes[n].sample_count=1; }
  }
  g.edges[0]={.source_id=-99,.parent=0,.child=1,.weight=-0.0f};
  g.edges[1]={.source_id=17,.parent=1,.child=2,.mutation_count=2,.weight=2.0f};
  g.edges[2]={.source_id=18,.parent=1,.child=3,.clade=1,.mutation_begin=2,.mutation_count=1,.weight=3.0f};
  constexpr int32_t positions[]{1,2,2}, parents[]{2,3,3};
  for (uint64_t m=0;m<3;++m) {
    g.mutations[m]={.position=positions[m],.parent=parents[m],.reference=0,.has_reference=true,
                    .alleles_begin=m,.allele_count=1};
    g.alleles[m]=1;
  }
  return finalize_graph(g,options,err);
}

// Independent dense four-state Sankoff oracle; bounded to these tiny fixtures.
// Its DP retains full conditional costs rather than production support masks.
bool exact_fixed(const graph& source, const graph& output, uint64_t& score, uint64_t& ua) {
  if (source.nodes.size()>16 || source.reference_sequence.size>3 ||
      output.nodes.size()!=source.nodes.size() || output.edges.size()!=source.edges.size()) return false;
  int32_t assigned[16][3]{}; score=ua=0;
  constexpr uint64_t infinite=1000000;
  for (uint64_t p=0;p<source.reference_sequence.size;++p) {
    uint64_t costs[16][4]{}; uint8_t masks[16]{};
    for (uint64_t ti=source.nodes.size();ti-- >0;) {
      const auto id=source.topological[ti]; const auto& node=source.nodes[id];
      uint64_t minimum=infinite;
      for (int32_t b=0;b<4;++b) {
        uint64_t cost{};
        if (node.kind==node_kind::leaf) cost=b==base(source,id,int32_t(p+1))?0:infinite;
        else for (uint64_t j=0;j<node.outgoing_count;++j) {
          const auto child=source.edges[source.outgoing[node.outgoing_begin+j]].child;
          uint64_t best=infinite;
          for (int32_t c=0;c<4;++c) {
            const auto candidate=costs[child][c]+uint64_t(b!=c);
            if (candidate<best) best=candidate;
          }
          cost+=best;
        }
        costs[id][b]=cost;
        if (cost<minimum) { minimum=cost; masks[id]=uint8_t(1U<<b); }
        else if (cost==minimum) masks[id]|=uint8_t(1U<<b);
      }
    }
    const auto boundary=base(source,source.root,int32_t(p+1));
    score+=costs[source.root][boundary];
    for (uint64_t ti=0;ti<source.nodes.size();++ti) {
      const auto id=source.topological[ti]; int32_t chosen=boundary;
      if (id!=source.root) {
        const auto& n=source.nodes[id];
        const auto parent=source.edges[source.incoming[n.incoming_begin]].parent;
        chosen=assigned[parent][p];
        if (!(masks[id]&(1U<<chosen))) { chosen=0; while (!(masks[id]&(1U<<chosen))) ++chosen; }
      }
      assigned[id][p]=chosen;
      if (base(output,id,int32_t(p+1))!=chosen) return false;
    }
  }
  uint64_t changes{};
  for (uint64_t e=0;e<output.edges.size();++e) {
    const auto& edge=output.edges[e]; const auto& old=source.edges[e]; uint64_t at{};
    if (edge.parent!=old.parent || edge.child!=old.child) return false;
    for (uint64_t p=0;p<source.reference_sequence.size;++p) {
      const auto parent=assigned[edge.parent][p], child=assigned[edge.child][p];
      if (parent==child) continue;
      if (at>=edge.mutation_count) return false;
      const auto id=edge.mutation_begin+at++; const auto& mutation=output.mutations[id];
      if (mutation.position!=int32_t(p+1) || mutation.parent!=parent || !mutation.has_reference ||
          mutation.reference!=reference(source.strings[source.reference_sequence.offset+p]) ||
          mutation.allele_count!=1 || mutation.alleles_begin!=id || output.alleles[id]!=child) return false;
      ++changes; ua+=edge.parent==output.root;
    }
    if (at!=edge.mutation_count) return false;
  }
  return changes==score && changes==output.mutations.size() && changes==output.alleles.size();
}

load_options own_boundary(const graph& g, load_options options) {
  options.root_boundary={&g.genome_storage,g.nodes[g.root].genome}; return options;
}

void crossing(storage_backend sp, storage_backend op, genome_mode sm, genome_mode om, bool collision) {
  memory_budget seed_memory{uint64_t{16}<<20}, source_memory{uint64_t{16}<<20}, output_memory{uint64_t{16}<<20};
  load_options seed_options{.memory=&seed_memory,.storage=sp,.genomes=sm,.force_hash_collisions=collision};
  load_options source_options{.memory=&source_memory,.storage=sp,.genomes=sm,.force_hash_collisions=collision};
  load_options output_options{.memory=&output_memory,.storage=op,.genomes=om,.force_hash_collisions=collision};
  {
    graph seed{}, source{}; genome_handle boundary{}; error err{};
    CHECK(seed_store(seed,seed_options,boundary,err)); frozen seed_saved{seed};
    source_options.root_boundary={&seed.genome_storage,boundary};
    CHECK(trap(source,source_options,err)); CHECK(seed_saved.unchanged(seed));
    CHECK(validate_semantics(source,source_options,err)); CHECK(validate_semantics_dense(source,source_options,err));
    auto ordinary=source_options; ordinary.root_boundary={};
    CHECK(!validate_semantics(source,ordinary,err)); tree_fitch refused{}; CHECK(!refused.initialize(source,ordinary,err));
    frozen source_saved{source}; tree_fitch owner{};
    auto initialization_options=output_options;initialization_options.root_boundary=source_options.root_boundary;
    CHECK(owner.initialize(source,initialization_options,err));
    constexpr uint64_t widths[]{1,4,16};
    for (uint64_t width: widths) {
      graph output{}; fitch_metrics metrics{}; fitch_options algorithm{.tile_sites=width};
      // No borrowed boundary is needed after owner initialization.
      CHECK(owner.reassign(output,output_options,algorithm,metrics,err));
      uint64_t score{},ua{}; CHECK(exact_fixed(source,output,score,ua));
      CHECK(score==2 && ua==1 && metrics.score==2 && metrics.ua_score==1 && metrics.source_score==3);
      CHECK(metrics.active_sites==3 && metrics.dp_passes==2 && metrics.node_site_cells==24);
      CHECK(base(output,1,1)==2 && base(output,1,2)==1 && base(output,1,3)==1);
      CHECK(payload(source,output)); CHECK(owner.verify(output,output_options,algorithm,err));
      auto output_check=own_boundary(output,output_options);
      CHECK(validate_semantics_dense(output,output_check,err));
      CHECK(output.edges[0].mutation_count==1 && output.mutations[0].position==2 &&
            output.mutations[0].parent==3 && output.mutations[0].reference==0 && output.alleles[0]==1);
      const auto original=output.nodes[output.root].genome;
      output.nodes[output.root].genome={}; CHECK(!owner.verify(output,output_options,algorithm,err));
      output.nodes[output.root].genome=original;
      CHECK(source_saved.unchanged(source) && seed_saved.unchanged(seed));
    }
    for (unsigned kind=0;kind<2;++kind) {
      graph failed{}; fitch_metrics metrics{}; fitch_options algorithm{};
      if (kind) algorithm.max_node_site_work=11; else algorithm.max_active_sites=2;
      CHECK(!owner.reassign(failed,output_options,algorithm,metrics,err) && err.code==errc::resource_limit);
      CHECK(source_saved.unchanged(source));
    }
  }
  CHECK(seed_memory.current()==0 && source_memory.current()==0 && output_memory.current()==0);
}

void exhaustive_boundary_states() {
  for (int32_t boundary=0;boundary<4;++boundary) for (int32_t x=0;x<4;++x) for (int32_t y=0;y<4;++y) {
    memory_budget sm{uint64_t{8}<<20},om{uint64_t{8}<<20}; load_options so{.memory=&sm},oo{.memory=&om};
    graph source{},output{}; error err{};
    const uint64_t changes=uint64_t(x!=boundary)+uint64_t(y!=boundary);
    CHECK(source.initialize({.nodes=4,.edges=3,.mutations=changes,.alleles=changes,.strings=3,.samples=2},so,err));
    source.strings[0]='A';source.strings[1]='x';source.strings[2]='y';source.reference_sequence={0,1};
    source.samples[0]={1,1};source.samples[1]={2,1};source.nodes[2].sample_count=source.nodes[3].sample_count=1;source.nodes[3].samples_begin=1;
    genome_handle seed{}; CHECK(source.genome_storage.update({},1,boundary,0,seed,err));
    so.root_boundary={&source.genome_storage,seed}; uint64_t at{};
    for (uint64_t e=0;e<3;++e) {
      source.edges[e]={.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,.mutation_begin=at};
      const auto child=e==1?x:y;
      if (e && child!=boundary) {
        source.edges[e].mutation_count=1;source.mutations[at]={.position=1,.parent=boundary,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};
        source.alleles[at++]=child;
      }
    }
    CHECK(finalize_graph(source,so,err));tree_fitch owner{};CHECK(owner.initialize(source,so,err));fitch_metrics metrics{};
    CHECK(owner.reassign(output,oo,{},metrics,err));uint64_t score{},ua{};CHECK(exact_fixed(source,output,score,ua));
    uint64_t minimum=99;for(int32_t inner=0;inner<4;++inner){const auto cost=uint64_t(inner!=boundary)+uint64_t(inner!=x)+uint64_t(inner!=y);if(cost<minimum)minimum=cost;}
    CHECK(metrics.score==minimum && score==minimum && owner.verify(output,oo,{},err));
  }
}

void invalid_boundaries() {
  memory_budget sm{uint64_t{16}<<20},om{uint64_t{16}<<20};load_options so{.memory=&sm},oo{.memory=&om};
  graph seed{};genome_handle boundary{};error err{};CHECK(seed_store(seed,so,boundary,err));
  for (unsigned variant=0;variant<6;++variant) {
    graph source{};auto options=oo;options.root_boundary={&seed.genome_storage,boundary};
    if (variant==0) options.root_boundary.storage=nullptr;
    if (variant==1) options.root_boundary.genome={__UINT64_MAX__,1};
    if (variant==2) ++options.root_boundary.genome.count;
    if (variant==3 || variant==4) {
      const genome_entry entry{variant==3?4:1,variant==3?1:0};genome_handle wrong{};
      CHECK(seed.genome_storage.from_entries(&entry,1,wrong,err));options.root_boundary.genome=wrong;
    }
    if (variant==5) { options.root_boundary.genome={}; }
    const auto valid=trap(source,options,err);
    CHECK(valid==(variant==5));
    if (!valid) CHECK(err.code==errc::invalid_graph);
  }
}

bool spr_fixture(graph& g,const load_options& options,error& err) {
  if(!g.initialize({.nodes=8,.edges=7,.mutations=2,.alleles=2,.strings=14,.samples=4},options,err))return false;
  for(uint64_t p=0;p<14;++p)g.strings[p]=uint8_t("AAAabcdpayload"[p]);g.reference_sequence={0,3};
  constexpr uint64_t parents[]{0,0,1,1,2,2,3,3};uint64_t clades[8]{},at{};
  for(uint64_t n=0;n<8;++n){g.nodes[n].source_id=-int64_t(n+1);g.nodes[n].label={7,7};
    if(n>3){g.nodes[n].samples_begin=n-4;g.nodes[n].sample_count=1;g.samples[n-4]={n-1,1};}
    if(!n)continue;
    auto& e=g.edges[n-1];e={.source_id=int64_t(90+n),.parent=parents[n],.child=n,.clade=clades[parents[n]]++, .mutation_begin=at,.weight=float(n)};
    if(n==5||n==7){e.mutation_count=1;g.mutations[at]={.position=1,.parent=2,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=1;}}
  return finalize_graph(g,options,err);
}

void spr_crossing(storage_backend sp,storage_backend op,genome_mode sm,genome_mode om) {
  memory_budget bm{uint64_t{16}<<20},smemory{uint64_t{16}<<20},wm{uint64_t{16}<<20},omemory{uint64_t{16}<<20};
  load_options bo{.memory=&bm,.storage=sp,.genomes=sm},so{.memory=&smemory,.storage=sp,.genomes=sm};
  load_options wo{.memory=&wm,.storage=op,.genomes=om},oo{.memory=&omemory,.storage=op,.genomes=om};
  graph seed{},source{};genome_handle boundary{};error err{};CHECK(seed_store(seed,bo,boundary,err));
  so.root_boundary={&seed.genome_storage,boundary};CHECK(spr_fixture(source,so,err));frozen source_saved{source},seed_saved{seed};
  {
    working_tree owner{};auto init=wo;init.root_boundary=so.root_boundary;CHECK(owner.initialize(source,init,err));
    spr_result result{};CHECK(owner.apply(5,7,result,err));CHECK(owner.validate(err));graph snapshot{};
    CHECK(owner.snapshot(snapshot,wo,err));CHECK(owner.verify_snapshot(snapshot,err));auto validation_options=own_boundary(source,wo);
    CHECK(validate_semantics(snapshot,validation_options,err));CHECK(base(snapshot,snapshot.root,1)==2&&base(snapshot,snapshot.root,2)==3&&base(snapshot,snapshot.root,3)==1);
  }
  {
    graph snapshot{},output{};constexpr scored_spr_pair pair{5,7};scored_spr_proposal proposal{};
    auto init=wo;init.root_boundary=so.root_boundary;
    scored_spr_job job{.incumbent=&source,.snapshot=&snapshot,.output=&output,
      .options={.snapshot=init,.output=oo,.prescribed=&pair,.prescribed_count=1},.proposals=&proposal,.proposal_capacity=1};
    CHECK(score_spr_candidate(job,err));CHECK(job.status==scored_spr_status::scored&&job.metrics.reassignment.score==1);
    uint64_t score{},ua{};CHECK(exact_fixed(snapshot,output,score,ua)&&score==1&&ua==0);
    CHECK(job.metrics.reassignment.active_sites==3&&base(output,output.root,2)==3&&base(output,output.root,3)==1);
  }
  CHECK(source_saved.unchanged(source)&&seed_saved.unchanged(seed));
}

void seed_lifetime_and_native() {
  memory_budget sm{uint64_t{16}<<20},om{uint64_t{16}<<20};load_options so{.memory=&sm},oo{.memory=&om};
  graph source{},output{};tree_fitch owner{};error err{};
  {memory_budget bm{uint64_t{16}<<20};load_options bo{.memory=&bm};graph seed{};genome_handle boundary{};
    CHECK(seed_store(seed,bo,boundary,err));auto init=so;init.root_boundary={&seed.genome_storage,boundary};
    CHECK(trap(source,init,err));CHECK(owner.initialize(source,init,err));}
  fitch_metrics metrics{};CHECK(owner.reassign(output,oo,{},metrics,err));CHECK(owner.verify(output,oo,{},err));
  char path[]="/tmp/ogi-fixed-root-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0);if(fd<0)return;close(fd);unlink(path);
  memory_budget io{uint64_t{16}<<20},rm{uint64_t{16}<<20};load_options ro{.memory=&rm};
  native_save_metrics implicit{};
  CHECK(!save_native(output,path,io,err,implicit)&&err.code==errc::unsupported&&
        !io.current()&&!io.allocation_count()&&!implicit.nodes&&!implicit.bytes_written&&
        !implicit.encoded_bytes&&!implicit.write_calls&&access(path,F_OK)!=0);
  CHECK(save_native_with_external_boundary(output,
    {&output.genome_storage,output.nodes[output.root].genome},path,io,err));
  {input_source input{};CHECK(input.open(path,{},io,err));graph reloaded{};ro.root_boundary={&output.genome_storage,output.nodes[output.root].genome};
    CHECK(load_native(input.view(),ro,reloaded,err));CHECK(finalize_graph(reloaded,ro,err));
    CHECK(validate_semantics_dense(reloaded,ro,err));
    CHECK(reloaded.reference_sequence.size==3);
    for(uint64_t n=0;n<output.nodes.size();++n)for(int32_t p=1;p<=3;++p)CHECK(base(reloaded,n,p)==base(output,n,p));}
  CHECK(unlink(path)==0);
}
}

int main() {
  for(auto sp:pools)for(auto op:pools)for(auto sm:modes)for(auto om:modes)for(bool collision:booleans)
    crossing(sp,op,sm,om,collision);
  exhaustive_boundary_states();invalid_boundaries();seed_lifetime_and_native();
  for(auto sp:pools)for(auto op:pools)for(auto sm:modes)for(auto om:modes)spr_crossing(sp,op,sm,om);
  if(!failures)printf("Fixed-root independent boundary/Fitch/SPR/native tests passed\n");return failures?1:0;
}
