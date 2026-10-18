#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line) {
  if (!okay) { printf("merge ingestion assertion failed at %d\n",line); ++failures; }
}
#define CHECK(value) check(bool(value),__LINE__)
constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
enum class shape { tree,diamond,unary,rich,unequal,overlap };
struct link { uint64_t parent{},child{},clade{}; int32_t from{},to{}; bool zero{}; };

// All expected work below comes from these explicit edges, not the counters
// under test. Every leaf returns to the reference; P is C and Q is G at site1.
bool fixture(graph& g,const load_options& options,error& err,shape which=shape::diamond,
             bool generated=false,bool changed_sample=false) {
  link edges[8]{}; size_t used{}; uint64_t nodes{},p{},q{},a{},b{};
  auto append=[&](uint64_t parent,uint64_t child,uint64_t clade,int32_t from,int32_t to,bool zero=false) {
    edges[used++]={parent,child,clade,from,to,zero};
  };
  if (which==shape::tree) {
    nodes=4; p=1; a=2; b=3;
    append(0,p,0,0,1); append(p,a,0,1,0); append(p,b,1,1,0);
  } else if (which==shape::unary) {
    nodes=6; p=2; q=3; a=4; b=5;
    append(0,1,0,0,0,true); append(1,p,0,0,1); append(1,q,0,0,2);
    append(p,a,0,1,0); append(p,b,1,1,0); append(q,a,0,2,0); append(q,b,1,2,0);
  } else if (which==shape::overlap) {
    nodes=6; p=2; q=3; a=4; b=5;
    append(0,1,0,0,0,true); append(1,p,0,0,1); append(1,q,1,0,2);
    append(p,a,0,1,0); append(p,b,1,1,0); append(q,a,0,2,0); append(q,b,1,2,0);
  } else {
    nodes=5; p=1; q=2; a=3; b=4;
    append(0,p,0,0,1); append(0,q,0,0,2); append(p,a,0,1,0);
    append(p,b,1,1,0); append(q,a,0,2,0);
    if (which!=shape::unequal) append(q,b,1,2,0);
  }
  uint64_t records{},alleles{};
  for (size_t i=0;i<used;++i) if (!edges[i].zero) { ++records; ++alleles; }
  if (which==shape::rich) { ++records; ++alleles; alleles+=2; --alleles; }
  if (!g.initialize({.nodes=nodes,.edges=used,.mutations=records,.alleles=alleles,
      .strings=3,.samples=generated?uint64_t{0}:uint64_t{2}},options,err)) return false;
  g.reference_sequence={0,1}; g.strings[0]='A'; g.strings[1]='a'; g.strings[2]='b';
  if (!generated) for (uint64_t i=0;i<2;++i) {
    auto& n=g.nodes[i?b:a]; n.compat_sample_present=true; n.compat_sample={1+i,1};
    n.samples_begin=i; n.sample_count=1; g.samples[i]=n.compat_sample;
  }
  for (uint64_t i=0;i<nodes;++i) g.nodes[i].source_id=int64_t(100+i*17);
  uint64_t written{},values{};
  for (size_t i=0;i<used;++i) {
    const auto source=edges[i]; auto& e=g.edges[i];
    e={.source_id=int64_t(900+i*19),.parent=source.parent,.child=source.child,
      .clade=source.clade,.mutation_begin=written,.weight=i?-0.0f:0.75f};
    if (source.zero) continue;
    auto emit=[&](int32_t from,int32_t to,uint64_t count) {
      g.mutations[written++]={.position=1,.parent=from,.alleles_begin=values,.allele_count=count};
      if (count) { g.alleles[values++]=to; for (uint64_t j=1;j<count;++j) g.alleles[values++]=int32_t(1+j); }
      ++e.mutation_count;
    };
    auto target=changed_sample && source.child==a?int32_t{1}:source.to;
    if (which==shape::rich && i==4) { emit(2,3,1); emit(3,target,1); }
    else emit(source.from,target,which==shape::rich && i==0?3:which==shape::rich && i==3?0:1);
  }
  return written==records && values==alleles && finalize_graph(g,options,err);
}

bool text_equal(const graph& g,text_ref ref,const char* bytes,size_t size) {
  if (ref.size!=size || ref.offset>g.strings.size() || ref.size>g.strings.size()-ref.offset) return false;
  for (size_t i=0;i<size;++i) if (g.strings[ref.offset+i]!=uint8_t(bytes[i])) return false;
  return true;
}
uint32_t float_bits(float value) { uint32_t out{}; memcpy(&out,&value,4); return out; }
void science(const graph& g,memory_budget& memory,error& err,shape which,bool generated=false) {
  const auto nodes=which==shape::tree?4U:which==shape::unary?6U:5U;
  const auto edges=which==shape::tree?3U:which==shape::unary?7U:6U;
  CHECK(g.finalized && g.nodes.size()==nodes && g.edges.size()==edges && g.root<g.nodes.size());
  CHECK(text_equal(g,g.reference_sequence,"A",1)); buffer<genome_entry> flat{memory,true};
  uint64_t ua{},inner_c{},inner_g{},inner_empty{},leaves{},a{},b{},root_edges{},nonroot_edges{};
  for (uint64_t i=0;i<g.nodes.size();++i) {
    const auto& n=g.nodes[i]; CHECK(materialize_genome(g,i,flat,err));
    if (n.kind==node_kind::ua) { ++ua; CHECK(flat.empty() && n.incoming_count==0); }
    else if (n.kind==node_kind::leaf) {
      ++leaves; CHECK(flat.empty() && n.outgoing_count==0);
      const auto name=n.compat_sample_present?n.compat_sample:g.samples[n.samples_begin];
      a+=text_equal(g,name,generated?"<>":"a",generated?2:1);
      b+=text_equal(g,name,generated?"<>#1":"b",generated?4:1);
    } else if (flat.empty()) { ++inner_empty; CHECK(which==shape::unary); }
    else { CHECK(flat.size()==1 && flat[0].position==1);
      inner_c+=flat[0].base==1; inner_g+=flat[0].base==2; CHECK(flat[0].base==1 || flat[0].base==2); }
  }
  CHECK(ua==1 && leaves==2 && a==1 && b==1 && inner_c==1 &&
    inner_g==uint64_t(which!=shape::tree) && inner_empty==uint64_t(which==shape::unary));
  for (uint64_t i=0;i<g.edges.size();++i) {
    const auto& e=g.edges[i]; CHECK(e.parent<g.nodes.size() && e.child<g.nodes.size());
    if (e.parent>=g.nodes.size() || e.child>=g.nodes.size()) continue;
    if (e.parent==g.root) { ++root_edges; CHECK(float_bits(e.weight)==(which==shape::diamond || which==shape::rich?
      (g.nodes[e.child].genome.count && [&] { buffer<genome_entry> x{memory}; CHECK(materialize_genome(g,e.child,x,err)); return x[0].base==1; }()?0x3f400000U:0x80000000U):0x3f400000U)); }
    else { ++nonroot_edges; CHECK(float_bits(e.weight)==0x80000000U); }
    CHECK(e.mutation_count==uint64_t(!(which==shape::unary && e.parent==g.root)));
  }
  CHECK(root_edges==(which==shape::diamond || which==shape::rich?2U:1U));
  CHECK(root_edges+nonroot_edges==edges);
  CHECK(validate_semantics(g,{.memory=&memory},err)); CHECK(validate_semantics_dense(g,{.memory=&memory},err));
}
bool same_files(FILE* a,FILE* b) {
  if (!a || !b || fseek(a,0,SEEK_SET) || fseek(b,0,SEEK_SET)) return false;
  for (;;) { const auto x=fgetc(a),y=fgetc(b); if (x!=y) return false;
    if (x==EOF) return !ferror(a)&&!ferror(b); }
}
bool same_output(const graph& a,const graph& b,error& err) {
  FILE* x=tmpfile(); FILE* y=tmpfile();
  bool okay=x && y && dump_graph(a,fileno(x),err) && dump_graph(b,fileno(y),err) && same_files(x,y);
  if (x) fclose(x); if (y) fclose(y);
  char directory[]="/tmp/ogi-phylo-ingestion-XXXXXX"; if (!mkdtemp(directory)) return false;
  char left[128],right[128]; snprintf(left,sizeof(left),"%s/a.pb",directory); snprintf(right,sizeof(right),"%s/b.pb",directory);
  memory_budget writer{uint64_t{1}<<20};
  okay=okay && save_native(a,left,writer,err) && save_native(b,right,writer,err);
  x=okay?fopen(left,"rb"):nullptr; y=okay?fopen(right,"rb"):nullptr;
  okay=okay && same_files(x,y); if (x) fclose(x); if (y) fclose(y);
  unlink(left); unlink(right); return !rmdir(directory) && okay && !writer.current();
}

void envelope(const merge_metrics& m) {
  const auto phases=m.add_setup_ns+m.add_projection_ns+m.add_alternative_ns+m.add_samples_ns+m.add_ranks_ns+
    m.add_canonical_ns+m.add_edges_ns+m.add_cycle_ns+m.add_statistics_ns;
  CHECK(phases<=m.add_attempt_ns && m.add_calls==m.add_successes+m.add_failures);
}
void unreached_times(const merge_metrics& after,const merge_metrics& before,unsigned entered_phase) {
  const uint64_t observed[]{after.add_setup_ns,after.add_projection_ns,after.add_alternative_ns,after.add_samples_ns,
    after.add_ranks_ns,after.add_canonical_ns,after.add_edges_ns,after.add_cycle_ns,after.add_statistics_ns};
  const uint64_t previous[]{before.add_setup_ns,before.add_projection_ns,before.add_alternative_ns,before.add_samples_ns,
    before.add_ranks_ns,before.add_canonical_ns,before.add_edges_ns,before.add_cycle_ns,before.add_statistics_ns};
  for (unsigned i=entered_phase+1;i<9;++i) CHECK(observed[i]==previous[i]);
}
void work(const merge_add_projection_work& after,const merge_add_projection_work& before,
          uint64_t edges,uint64_t records,uint64_t alleles,uint64_t updates,uint64_t batches,
          uint64_t builds=__UINT64_MAX__) {
  if (builds==__UINT64_MAX__) builds=batches;
  CHECK(after.edges-before.edges==edges && after.mutation_records-before.mutation_records==records &&
    after.allele_values-before.allele_values==alleles && after.shared_updates-before.shared_updates==updates &&
    after.copied_materializations-before.copied_materializations==batches && after.copied_builds-before.copied_builds==builds);
}
void complete(const merge_metrics& after,const merge_metrics& before,shape which,genome_mode mode,bool generated=false) {
  const bool tree=which==shape::tree,unary=which==shape::unary,rich=which==shape::rich;
  const uint64_t nodes=tree?4:unary?6:5,edges=tree?3:unary?7:6;
  const uint64_t first=nodes-1,alternatives=tree?0:2,records=tree?3:4;
  work(after.add_projection_work,before.add_projection_work,first,records,rich?5:records,
    mode==genome_mode::shared?records:0,mode==genome_mode::copied?(tree?3:4):0);
  work(after.add_alternative_work,before.add_alternative_work,alternatives,rich?3:alternatives,rich?3:alternatives,
    mode==genome_mode::shared?(rich?3:alternatives):0,mode==genome_mode::copied?alternatives:0);
  CHECK(after.add_calls==before.add_calls+1 && after.add_successes==before.add_successes+1 && after.add_failures==before.add_failures);
  CHECK(after.add_alternative_scanned_edges-before.add_alternative_scanned_edges==edges &&
    after.add_alternative_checks-before.add_alternative_checks==alternatives &&
    after.add_genome_intern_attempts-before.add_genome_intern_attempts==first);
  CHECK(after.add_samples-before.add_samples==2 && after.add_generated_names-before.add_generated_names==(generated?2U:0U));
  CHECK(after.add_rank_builds-before.add_rank_builds==uint64_t(!before.graphs_added) &&
    after.add_rank_reuses-before.add_rank_reuses==uint64_t(before.graphs_added!=0));
  CHECK(after.add_canonical_nodes-before.add_canonical_nodes==nodes && after.add_clade_edges-before.add_clade_edges==edges &&
    after.add_edge_intern_attempts-before.add_edge_intern_attempts==edges && after.add_cycle_checks-before.add_cycle_checks==1 &&
    after.add_statistics_leaf_sets-before.add_statistics_leaf_sets==3);
  CHECK(after.graphs_added==before.graphs_added+1 && after.source_nodes==before.source_nodes+nodes &&
    after.source_edges==before.source_edges+edges && after.unique_leaf_sets==3 && after.unique_partitions==4 &&
    after.unique_genomes==(tree?2U:3U) && after.unique_strings==2);
  envelope(after);
}
void unchanged_work(const merge_metrics& a,const merge_metrics& b) {
  work(a.add_projection_work,b.add_projection_work,0,0,0,0,0);
  work(a.add_alternative_work,b.add_alternative_work,0,0,0,0,0);
#define SAME(field) CHECK(a.field==b.field)
  SAME(add_setup_ns); SAME(add_projection_ns); SAME(add_alternative_ns); SAME(add_samples_ns); SAME(add_ranks_ns);
  SAME(add_canonical_ns); SAME(add_edges_ns); SAME(add_cycle_ns); SAME(add_statistics_ns);
  SAME(add_alternative_scanned_edges); SAME(add_alternative_checks); SAME(add_genome_intern_attempts);
  SAME(add_samples); SAME(add_generated_names); SAME(add_rank_builds); SAME(add_rank_reuses);
  SAME(add_canonical_nodes); SAME(add_clade_edges); SAME(add_edge_intern_attempts); SAME(add_cycle_checks); SAME(add_statistics_leaf_sets);
  SAME(graphs_added); SAME(add_ns);
#undef SAME
}
void rejected_owner(merge_dag& owner,const graph& input,const load_options& output,error& err) {
  CHECK(!owner.usable()); const auto before=owner.metrics;
  CHECK(!owner.add(input,err) && err.code==errc::invalid_graph);
  CHECK(owner.metrics.add_calls==before.add_calls+1 && owner.metrics.add_failures==before.add_failures+1 &&
    owner.metrics.add_successes==before.add_successes); unchanged_work(owner.metrics,before); envelope(owner.metrics);
  graph blocked{}; CHECK(!owner.snapshot(blocked,output,err));
}

void matrix(storage_backend input_pool,storage_backend owner_pool,genome_mode input_mode,
            genome_mode owner_mode,bool collisions,shape which,bool generated=false) {
  memory_budget input_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{32}<<20},oracle{uint64_t{16}<<20}; error err{};
  const load_options input{.memory=&input_memory,.storage=input_pool,.genomes=input_mode,.force_hash_collisions=collisions};
  const load_options owned{.memory=&owner_memory,.storage=owner_pool,.genomes=owner_mode,.force_hash_collisions=collisions};
  const load_options output{.memory=&output_memory,.storage=owner_pool,.genomes=owner_mode};
  {
    graph saved{},first{};
    {
      merge_dag owner{}; CHECK(owner.initialize(owned,err));
      {
        graph source{}; CHECK(fixture(source,input,err,which,generated));
        const auto source_bytes=input_memory.current(),source_allocations=input_memory.allocation_count();
        auto before=owner.metrics; CHECK(owner.add(source,err)); complete(owner.metrics,before,which,owner_mode,generated);
        CHECK(owner.snapshot(first,output,err)); science(first,oracle,err,which,generated);
        const auto* node=&owner.node_at(1); const auto* edge=&owner.edge_at(0);
        before=owner.metrics; CHECK(owner.add(source,err)); complete(owner.metrics,before,which,owner_mode,generated);
        CHECK(owner.metrics.duplicate_nodes-before.duplicate_nodes==source.nodes.size()-1 &&
          owner.metrics.duplicate_edges-before.duplicate_edges==source.edges.size());
        CHECK(node==&owner.node_at(1) && edge==&owner.edge_at(0));
        CHECK(input_memory.current()==source_bytes && input_memory.allocation_count()==source_allocations);
      }
      CHECK(input_memory.current()==0); CHECK(owner.snapshot(saved,output,err));
      science(saved,oracle,err,which,generated); CHECK(same_output(first,saved,err));
    }
    CHECK(owner_memory.current()==0); science(first,oracle,err,which,generated); science(saved,oracle,err,which,generated);
    CHECK(same_output(first,saved,err));
  }
  CHECK(input_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

// This source's stored genome is intentionally irrelevant. Projection must
// continue to use edge records even when finalized is true and handles lie.
void handle_projection(storage_backend backend,genome_mode source_mode,genome_mode owner_mode) {
  memory_budget source_memory{uint64_t{16}<<20},foreign_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},
    output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    load_options input{.memory=&source_memory,.storage=backend,.genomes=source_mode};
    graph source{}; CHECK(source.initialize({.nodes=2,.edges=1,.mutations=2,.alleles=2,.strings=3,.samples=1},input,err));
    source.strings[0]=source.strings[1]='A'; source.strings[2]='a'; source.reference_sequence={0,2}; source.samples[0]={2,1};
    source.nodes[1].sample_count=1; source.edges[0]={.parent=0,.child=1,.mutation_count=2,.weight=1};
    for (uint64_t i=0;i<2;++i) { source.mutations[i]={.position=int32_t(i+1),.parent=0,.alleles_begin=i,.allele_count=1}; source.alleles[i]=1; }
    CHECK(finalize_graph(source,input,err));
    storage_pool foreign_pool{}; genome_store foreign{};
    CHECK(foreign_pool.initialize(foreign_memory,backend,err) && foreign.initialize(foreign_memory,foreign_pool,source_mode,err));
    genome_entry unrelated[]{{1,3},{2,2}}; genome_handle foreign_handle{};
    CHECK(foreign.from_entries(unrelated,2,foreign_handle,err));
    CHECK(foreign_handle.id==source.nodes[1].genome.id && foreign_handle.count==source.nodes[1].genome.count);
    const auto original=source.nodes[1].genome;
    for (unsigned variant=0;variant<5;++variant) {
      merge_dag owner{}; load_options owned{.memory=&owner_memory,.storage=backend,.genomes=owner_mode};
      CHECK(owner.initialize(owned,err));
      source.nodes[0].genome=variant && variant!=4?genome_handle{__UINT64_MAX__,__UINT64_MAX__}:genome_handle{};
      source.nodes[1].genome=variant==0?foreign_handle:variant==4?original:genome_handle{__UINT64_MAX__,__UINT64_MAX__};
      source.alleles[0]=variant==2 || variant==4?3:1;
      // Parent/reference fields retain existing contextual/range semantics:
      // a wrong but in-range declared parent is not newly rejected by add.
      source.mutations[0].parent=variant==3?3:0;
      CHECK(owner.add(source,err));
      work(owner.metrics.add_projection_work,{},1,2,2,owner_mode==genome_mode::shared?2:0,owner_mode==genome_mode::copied?1:0);
      CHECK(owner.metrics.add_alternative_scanned_edges==1 && owner.metrics.add_alternative_checks==0 &&
        owner.metrics.add_genome_intern_attempts==1); envelope(owner.metrics);
      graph result{}; load_options output{.memory=&output_memory,.storage=backend,.genomes=owner_mode}; CHECK(owner.snapshot(result,output,err));
      buffer<genome_entry> flat{oracle}; uint64_t leaves{};
      for (uint64_t i=0;i<result.nodes.size();++i) if (result.nodes[i].kind==node_kind::leaf) {
        ++leaves; CHECK(materialize_genome(result,i,flat,err) && flat.size()==2);
        if (flat.size()==2) CHECK(flat[0].position==1 && flat[0].base==(variant==2 || variant==4?3:1) && flat[1].position==2 && flat[1].base==1);
      }
      CHECK(leaves==1 && validate_semantics(result,{.memory=&oracle},err));
    }
  }
  CHECK(source_memory.current()==0 && foreign_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

void phase_failure(storage_backend backend,genome_mode mode,unsigned which) {
  memory_budget source_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    const load_options input{.memory=&source_memory,.genomes=genome_mode::shared};
    const load_options owned{.memory=&owner_memory,.storage=backend,.genomes=mode};
    const load_options output{.memory=&output_memory,.storage=backend,.genomes=mode}; graph previous{};
    {
      graph good{},bad{}; CHECK(fixture(good,input,err));
      CHECK(fixture(bad,input,err,which==6?shape::unequal:which==7?shape::overlap:which==8?shape::rich:shape::diamond,false,which==4));
      merge_dag owner{}; CHECK(owner.initialize(owned,err) && owner.add(good,err)); CHECK(owner.snapshot(previous,output,err));
      if (which==0) bad.finalized=false;
      if (which==1) bad.mutations[0].position=0;
      if (which==2) bad.alleles[bad.mutations[bad.edges[4].mutation_begin].alleles_begin]=1;
      if (which==3) bad.alleles[0]=4;
      if (which==5) bad.strings[2]='c';
      if (which==8) bad.alleles[1]=4;
      if (which==9) bad.edges[0].mutation_begin=bad.mutations.size()+1;
      const auto before=owner.metrics;
      CHECK(!owner.add(bad,err) && !owner.usable());
      CHECK(err.code==(which==5?errc::unsupported:errc::invalid_graph));
      const auto& after=owner.metrics;
      CHECK(after.add_calls==before.add_calls+1 && after.add_failures==before.add_failures+1 &&
        after.add_successes==before.add_successes && after.add_ns==before.add_ns && after.graphs_added==before.graphs_added);
      unreached_times(after,before,which==0?0:which==1 || which==3 || which==8 || which==9?1:
        which==2?2:which==4?3:which==5?4:5);
      if (which==0) {
        work(after.add_projection_work,before.add_projection_work,0,0,0,0,0);
        CHECK(after.add_samples==before.add_samples && after.add_canonical_nodes==before.add_canonical_nodes);
      } else if (which==1 || which==3 || which==8 || which==9) {
        work(after.add_projection_work,before.add_projection_work,1,which==9?0:1,which==8?2:which==3?1:0,0,
          mode==genome_mode::copied && which!=9?1:0,0);
        CHECK(after.add_genome_intern_attempts==before.add_genome_intern_attempts &&
          after.add_alternative_scanned_edges==before.add_alternative_scanned_edges);
        CHECK(after.add_samples==before.add_samples && after.add_rank_reuses==before.add_rank_reuses);
      } else if (which==2) {
        work(after.add_projection_work,before.add_projection_work,4,4,4,mode==genome_mode::shared?4:0,mode==genome_mode::copied?4:0);
        work(after.add_alternative_work,before.add_alternative_work,1,1,1,mode==genome_mode::shared?1:0,mode==genome_mode::copied?1:0);
        CHECK(after.add_alternative_scanned_edges-before.add_alternative_scanned_edges==5 &&
          after.add_alternative_checks-before.add_alternative_checks==1 && after.add_samples==before.add_samples);
      } else if (which==4) {
        CHECK(after.add_samples-before.add_samples==1 && after.add_rank_reuses==before.add_rank_reuses &&
          after.add_canonical_nodes==before.add_canonical_nodes);
      } else if (which==5) {
        CHECK(after.add_samples-before.add_samples==2 && after.add_rank_reuses-before.add_rank_reuses==1 &&
          after.add_canonical_nodes==before.add_canonical_nodes);
      } else {
        CHECK(after.add_canonical_nodes>before.add_canonical_nodes && after.add_clade_edges>before.add_clade_edges &&
          after.add_edge_intern_attempts==before.add_edge_intern_attempts && after.add_cycle_checks==before.add_cycle_checks);
      }
      CHECK(after.add_statistics_leaf_sets==before.add_statistics_leaf_sets); envelope(after);
      rejected_owner(owner,good,output,err); science(previous,oracle,err,shape::diamond);
      CHECK(owner_memory.scratch_current()==0);
      // A fresh owner, not the poisoned one, is the retry contract.
      merge_dag retry{}; CHECK(retry.initialize(owned,err) && retry.add(good,err)); graph result{};
      CHECK(retry.snapshot(result,output,err) && same_output(previous,result,err));
    }
    CHECK(owner_memory.current()==0 && source_memory.current()==0); science(previous,oracle,err,shape::diamond);
  }
  CHECK(source_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

struct probe_result { bool initialized{},okay{}; errc code{}; merge_metrics metrics{}; uint64_t peak{},allocations{},copies{}; };
probe_result probe(const graph& source,storage_backend backend,genome_mode mode,uint64_t limit) {
  memory_budget memory{limit}; error err{}; probe_result result{};
  {
    merge_dag owner{}; load_options options{.memory=&memory,.storage=backend,.genomes=mode};
    result.initialized=owner.initialize(options,err); result.okay=result.initialized && owner.add(source,err);
    result.metrics=owner.metrics; result.code=err.code; result.peak=memory.peak();
    result.allocations=memory.allocation_count(); result.copies=memory.tracked_copy_bytes();
    CHECK(memory.scratch_current()==0);
  }
  CHECK(memory.current()==0); return result;
}
void budgets(storage_backend backend,genome_mode mode) {
  memory_budget source_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    graph source{}; CHECK(fixture(source,{.memory=&source_memory},err,shape::unary));
    const auto success=probe(source,backend,mode,uint64_t{32}<<20); CHECK(success.okay && success.peak>0);
    const auto exact=probe(source,backend,mode,success.peak),shorter=probe(source,backend,mode,success.peak-1);
    CHECK(exact.okay && exact.peak==success.peak && exact.allocations==success.allocations && exact.copies==success.copies);
    CHECK(!shorter.okay && shorter.code==errc::resource_limit && shorter.metrics.add_ns==0 && shorter.metrics.add_successes==0);
    for (unsigned stage=0;stage<2;++stage) {
      uint64_t lo=0,hi=success.peak;
      while (lo<hi) {
        const auto middle=lo+(hi-lo)/2; const auto attempted=probe(source,backend,mode,middle);
        const bool reached=stage?attempted.metrics.add_cycle_checks!=0:attempted.metrics.add_edge_intern_attempts!=0;
        if (reached) hi=middle; else lo=middle+1;
      }
      const auto failed=probe(source,backend,mode,lo);
      CHECK(failed.initialized && !failed.okay && failed.code==errc::resource_limit);
      CHECK(failed.metrics.add_failures==1 && failed.metrics.add_ns==0 && failed.metrics.add_statistics_leaf_sets==0);
      if (stage) CHECK(failed.metrics.add_cycle_checks==1 && failed.metrics.add_edge_intern_attempts==7);
      else CHECK(failed.metrics.add_edge_intern_attempts>0 && failed.metrics.add_cycle_checks==0);
      unreached_times(failed.metrics,{},stage?7:6);
      envelope(failed.metrics);
    }
    // A later setup/workspace denial after one success retains that owner's
    // published counters but poisons it; old independently owned output lives.
    graph previous{};
    {
      merge_dag owner{}; const load_options options{.memory=&owner_memory,.storage=backend,.genomes=mode};
      const load_options output{.memory=&output_memory,.storage=backend,.genomes=mode};
      CHECK(owner.initialize(options,err) && owner.add(source,err)); CHECK(owner.snapshot(previous,output,err));
      const auto before=owner.metrics; const auto occupied=owner_memory.limit()-owner_memory.current(); CHECK(owner_memory.charge(occupied,err));
      CHECK(!owner.add(source,err) && err.code==errc::resource_limit); owner_memory.uncharge(occupied);
      CHECK(owner.metrics.add_ns==before.add_ns && owner.metrics.graphs_added==before.graphs_added);
      unreached_times(owner.metrics,before,0);
      work(owner.metrics.add_projection_work,before.add_projection_work,0,0,0,0,0);
      CHECK(owner.metrics.add_alternative_scanned_edges==before.add_alternative_scanned_edges &&
        owner.metrics.add_canonical_nodes==before.add_canonical_nodes && owner_memory.scratch_current()==0);
      rejected_owner(owner,source,output,err); science(previous,oracle,err,shape::unary);
    }
    CHECK(owner_memory.current()==0); science(previous,oracle,err,shape::unary);
  }
  CHECK(source_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

bool cyclic_source(graph& source,const load_options& options,error& err) {
  if (!source.initialize({.nodes=7,.edges=6,.mutations=3,.alleles=3,.strings=3,.samples=2},options,err)) return false;
  source.strings[0]='A'; source.strings[1]='a'; source.strings[2]='b'; source.reference_sequence={0,1};
  const int32_t from[]{0,1,2},to[]{1,2,1};
  for (uint64_t i=0;i<3;++i) { source.mutations[i]={.position=1,.parent=from[i],.alleles_begin=i,.allele_count=1}; source.alleles[i]=to[i]; }
  for (uint64_t i=0;i<4;++i) source.edges[i]={.parent=i,.child=i+1,.mutation_begin=i,.mutation_count=i<3?uint64_t{1}:0};
  source.edges[4]={.parent=4,.child=5}; source.edges[5]={.parent=4,.child=6,.clade=1};
  for (uint64_t i=0;i<2;++i) { source.nodes[5+i].sample_count=1; source.nodes[5+i].samples_begin=i; source.samples[i]={1+i,1}; }
  return finalize_graph(source,options,err);
}
void cycle_and_guards(storage_backend backend,genome_mode mode) {
  memory_budget memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20}; error err{};
  {
    load_options options{.memory=&memory,.storage=backend,.genomes=mode}; graph source{}; CHECK(cyclic_source(source,options,err));
    merge_dag uninitialized{}; const auto before=uninitialized.metrics;
    CHECK(!uninitialized.add(source,err)); CHECK(uninitialized.metrics.add_calls==1 && uninitialized.metrics.add_failures==1);
    unchanged_work(uninitialized.metrics,before); envelope(uninitialized.metrics);
    merge_dag owner{}; CHECK(owner.initialize(options,err)); CHECK(!owner.add(source,err) && err.code==errc::unsupported);
    CHECK(owner.metrics.add_cycle_checks==1 && owner.metrics.add_edge_intern_attempts==6 && owner.metrics.add_statistics_leaf_sets==0 &&
      owner.metrics.add_ns==0 && owner.metrics.graphs_added==0 && !owner.usable());
    unreached_times(owner.metrics,{},7);
    envelope(owner.metrics); rejected_owner(owner,source,{.memory=&output_memory},err);
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0 && output_memory.current()==0);
}
}
int main() {
  constexpr shape shapes[]{shape::tree,shape::diamond,shape::unary,shape::rich};
  for (auto ip:pools) for (auto op:pools) for (auto im:modes) for (auto om:modes) for (unsigned collisions=0;collisions<2;++collisions)
    for (auto which:shapes) matrix(ip,op,im,om,collisions!=0,which);
  for (auto pool:pools) for (auto mode:modes) {
    matrix(pool,pool,mode,mode,true,shape::diamond,true);
    for (auto source_mode:modes) handle_projection(pool,source_mode,mode);
    for (unsigned which=0;which<10;++which) phase_failure(pool,mode,which);
    budgets(pool,mode); cycle_and_guards(pool,mode);
  }
  if (!failures) printf("independent merge ingestion accounting regressions passed\n");
  return failures?1:0;
}
