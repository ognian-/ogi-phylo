#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line) {
  if (!okay) { printf("merge leaf reuse assertion failed at %d\n",line); ++failures; }
}
#define CHECK(value) check(bool(value),__LINE__)
constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
enum class shape { tree,diamond,alias,unequal,overlap };
struct link { uint64_t parent{},child{},clade{}; int32_t from{},to{}; };
uint32_t bits(float value) { uint32_t out{}; memcpy(&out,&value,4); return out; }

// Explicit scientific states: UA/reference leaves are A, P is C, Q is G.
// The aliased DAG has two SOURCE leaf records with the same name/state in
// different alternatives. Its canonical output has only one leaf.
bool fixture(graph& g,const load_options& options,error& err,shape which=shape::diamond,
             bool generated=false,bool reverse=false,float weight=0.75f) {
  link links[7]{}; uint64_t count{},nodes{},p{},q{},a{},b{};
  auto add=[&](uint64_t parent,uint64_t child,uint64_t clade,int32_t from,int32_t to) {
    links[count++]={parent,child,clade,from,to};
  };
  if (which==shape::tree) {
    nodes=4; p=1; a=2; b=3; add(0,p,0,0,1); add(p,a,0,1,0); add(p,b,1,1,0);
  } else if (which==shape::overlap) {
    nodes=6; p=2; q=3; a=4; b=5;
    add(0,1,0,0,0); add(1,p,0,0,1); add(1,q,1,0,2);
    add(p,a,0,1,0); add(p,b,1,1,0); add(q,a,0,2,0); add(q,b,1,2,0);
  } else {
    nodes=5; p=1; q=2; a=3; b=4; add(0,p,0,0,1); add(0,q,0,0,2);
    if (which==shape::alias) { add(p,a,0,1,0); add(q,b,0,2,0); }
    else { add(p,a,0,1,0); add(p,b,1,1,0); add(q,a,0,2,0); if (which!=shape::unequal) add(q,b,1,2,0); }
  }
  uint64_t changes{}; for (uint64_t i=0;i<count;++i) changes+=links[i].from!=links[i].to;
  if (!g.initialize({.nodes=nodes,.edges=count,.mutations=changes,.alleles=changes,.strings=3,
      .samples=generated?uint64_t{0}:uint64_t{2}},options,err)) return false;
  g.reference_sequence={0,1}; g.strings[0]='A'; g.strings[1]='a'; g.strings[2]='b';
  if (!generated) for (uint64_t i=0;i<2;++i) {
    auto& n=g.nodes[i?b:a]; n.compat_sample_present=true; n.compat_sample={which==shape::alias?1:1+i,1};
    n.samples_begin=i; n.sample_count=1; g.samples[i]=n.compat_sample;
  }
  for (uint64_t i=0;i<nodes;++i) g.nodes[i].source_id=int64_t(reverse?900-i*29:100+i*17);
  uint64_t written{};
  for (uint64_t i=0;i<count;++i) {
    const auto source=links[reverse?count-1-i:i]; auto& e=g.edges[i];
    e={.source_id=int64_t(700+i*31),.parent=source.parent,.child=source.child,
      .clade=reverse && source.parent && which!=shape::alias && which!=shape::unequal && which!=shape::overlap?
        1-source.clade:source.clade,.mutation_begin=written,.weight=weight};
    if (source.from!=source.to) {
      g.mutations[written]={.position=1,.parent=source.from,.alleles_begin=written,.allele_count=1};
      g.alleles[written++]=source.to; e.mutation_count=1;
    }
  }
  return written==changes && finalize_graph(g,options,err);
}

bool text(const graph& g,text_ref actual,const char* wanted,size_t size) {
  if (actual.size!=size || actual.offset>g.strings.size() || actual.size>g.strings.size()-actual.offset) return false;
  for (size_t i=0;i<size;++i) if (g.strings[actual.offset+i]!=uint8_t(wanted[i])) return false;
  return true;
}
// Roles, endpoint states and allowed edges are a literal model of fixture(),
// independent of leaf handles, recipes, fingerprints and instrumentation.
void science(const graph& g,memory_budget& oracle,error& err,shape which,bool generated=false,float weight=0.5f) {
  const bool tree=which==shape::tree,alias=which==shape::alias;
  const uint64_t wanted_nodes=tree || alias?4:5,wanted_edges=tree?3:alias?4:6;
  CHECK(g.finalized && g.nodes.size()==wanted_nodes && g.edges.size()==wanted_edges);
  CHECK(text(g,g.reference_sequence,"A",1)); buffer<genome_entry> flat{oracle,true};
  uint64_t roles[8]{},seen[5]{}; constexpr uint64_t unknown=99;
  for (uint64_t i=0;i<g.nodes.size();++i) {
    const auto& n=g.nodes[i]; uint64_t role=unknown; CHECK(materialize_genome(g,i,flat,err));
    if (n.kind==node_kind::ua) { role=0; CHECK(i==g.root && flat.empty() && !n.incoming_count); }
    else if (n.kind==node_kind::leaf) {
      CHECK(flat.empty() && n.sample_count==1 && n.outgoing_count==0);
      if (text(g,n.compat_sample,generated?"<>":"a",generated?2:1)) role=1;
      else if (text(g,n.compat_sample,generated?"<>#1":"b",generated?4:1)) role=2;
      CHECK(n.incoming_count==(tree?1U:2U));
    } else {
      CHECK(flat.size()==1 && n.incoming_count==1 && n.outgoing_count==(alias?1U:2U));
      if (flat.size()==1) { CHECK(flat[0].position==1); if (flat[0].base==1) role=3; else if (flat[0].base==2) role=4; }
    }
    CHECK(role<5); roles[i]=role; if (role<5) ++seen[role];
  }
  CHECK(seen[0]==1 && seen[1]==1 && seen[2]==uint64_t(!alias) && seen[3]==1 && seen[4]==uint64_t(!tree));
  bool edges[5][5]{};
  for (uint64_t i=0;i<g.edges.size();++i) {
    const auto& e=g.edges[i]; CHECK(e.parent<g.nodes.size() && e.child<g.nodes.size());
    if (e.parent>=g.nodes.size() || e.child>=g.nodes.size()) continue;
    const auto p=roles[e.parent],c=roles[e.child]; CHECK(p<5 && c<5); if (p>=5 || c>=5) continue;
    CHECK(!edges[p][c]); edges[p][c]=true;
    CHECK((p==0 && (c==3 || (!tree && c==4))) || ((p==3 || (!tree && p==4)) && (c==1 || (!alias && c==2))));
    CHECK(e.clade==(p==0 || alias || c==1?0U:1U) && bits(e.weight)==bits(weight) && e.mutation_count==1);
    if (e.mutation_count) {
      const auto& m=g.mutations[e.mutation_begin]; const int32_t from=p==0?0:p==3?1:2,to=c==3?1:c==4?2:0;
      CHECK(m.position==1 && m.parent==from && m.allele_count==1 && g.alleles[m.alleles_begin]==to);
    }
  }
  CHECK(edges[0][3] && edges[3][1]); if (!alias) CHECK(edges[3][2]);
  if (!tree) { CHECK(edges[0][4] && edges[4][1]); if (!alias) CHECK(edges[4][2]); }
  CHECK(validate_semantics(g,{.memory=&oracle},err)); CHECK(validate_semantics_dense(g,{.memory=&oracle},err));
}
bool same_files(FILE* a,FILE* b) {
  if (!a || !b || fseek(a,0,SEEK_SET) || fseek(b,0,SEEK_SET)) return false;
  for (;;) { const auto x=fgetc(a),y=fgetc(b); if (x!=y) return false; if (x==EOF) return !ferror(a)&&!ferror(b); }
}
bool same_output(const graph& a,const graph& b,error& err) {
  FILE* x=tmpfile(); FILE* y=tmpfile();
  bool equal=x && y && dump_graph(a,fileno(x),err) && dump_graph(b,fileno(y),err) && same_files(x,y);
  if (x) fclose(x); if (y) fclose(y);
  char directory[]="/tmp/ogi-phylo-leaf-reuse-XXXXXX"; if (!mkdtemp(directory)) return false;
  char first[128],second[128]; snprintf(first,sizeof(first),"%s/a.pb",directory); snprintf(second,sizeof(second),"%s/b.pb",directory);
  memory_budget writer{uint64_t{1}<<20}; equal=equal && save_native(a,first,writer,err) && save_native(b,second,writer,err);
  x=equal?fopen(first,"rb"):nullptr; y=equal?fopen(second,"rb"):nullptr;
  equal=equal && same_files(x,y); if (x) fclose(x); if (y) fclose(y);
  unlink(first); unlink(second); return !rmdir(directory) && equal && !writer.current();
}
void occurrences(const merge_dag& owner,uint64_t rounds,bool alias=false) {
  for (uint64_t i=0;i<owner.node_count();++i)
    CHECK(owner.node_at(i).source_count==rounds*(alias && owner.node_at(i).kind==node_kind::leaf?2U:1U));
  for (uint64_t i=0;i<owner.edge_count();++i) CHECK(owner.edge_at(i).source_count==rounds);
}
void delta(const merge_metrics& a,const merge_metrics& b,uint64_t hits,uint64_t fallbacks,uint64_t n,uint64_t e) {
  CHECK(a.add_leaf_reuse_hits-b.add_leaf_reuse_hits==hits && a.add_leaf_reuse_fallbacks-b.add_leaf_reuse_fallbacks==fallbacks);
  CHECK(a.add_canonical_nodes-b.add_canonical_nodes==n && a.add_clade_edges-b.add_clade_edges==e &&
    a.add_genome_intern_attempts-b.add_genome_intern_attempts==n-1 && a.add_edge_intern_attempts-b.add_edge_intern_attempts==e &&
    a.add_samples-b.add_samples==hits+fallbacks && a.add_cycle_checks-b.add_cycle_checks==1);
  CHECK(a.add_projection_work.edges-b.add_projection_work.edges==n-1 &&
    a.add_alternative_scanned_edges-b.add_alternative_scanned_edges==e &&
    a.add_alternative_work.edges-b.add_alternative_work.edges==e-(n-1) &&
    a.add_alternative_checks-b.add_alternative_checks==e-(n-1));
}
void poisoned(merge_dag& owner,const graph& source,const load_options& output,error& err) {
  CHECK(!owner.usable()); const auto before=owner.metrics; CHECK(!owner.add(source,err) && err.code==errc::invalid_graph);
  CHECK(owner.metrics.add_leaf_reuse_hits==before.add_leaf_reuse_hits && owner.metrics.add_leaf_reuse_fallbacks==before.add_leaf_reuse_fallbacks &&
    owner.metrics.add_canonical_nodes==before.add_canonical_nodes && owner.metrics.add_projection_work.edges==before.add_projection_work.edges &&
    owner.metrics.add_ns==before.add_ns && owner.metrics.graphs_added==before.graphs_added);
  graph blocked{}; CHECK(!owner.snapshot(blocked,output,err));
}

void matrix(storage_backend input_pool,storage_backend owner_pool,genome_mode input_mode,genome_mode owner_mode,
            bool collisions,shape which,bool generated=false) {
  memory_budget input_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{32}<<20},oracle{uint64_t{16}<<20}; error err{};
  const load_options input{.memory=&input_memory,.storage=input_pool,.genomes=input_mode,.force_hash_collisions=collisions};
  const load_options owned{.memory=&owner_memory,.storage=owner_pool,.genomes=owner_mode,.force_hash_collisions=collisions};
  const load_options output{.memory=&output_memory,.storage=owner_pool,.genomes=owner_mode};
  const bool alias=which==shape::alias; const uint64_t n=which==shape::tree?4:5,e=which==shape::tree?3:alias?4:6;
  {
    graph first{},saved{},opposite{};
    {
      merge_dag owner{},reverse{}; CHECK(owner.initialize(owned,err) && reverse.initialize(owned,err));
      {
        graph a{},b{}; CHECK(fixture(a,input,err,which,generated,false,0.75f)); CHECK(fixture(b,input,err,which,generated,true,0.5f));
        const auto source_bytes=input_memory.current(),source_allocations=input_memory.allocation_count();
        auto before=owner.metrics; CHECK(owner.add(a,err)); delta(owner.metrics,before,alias?1:0,alias?1:2,n,e);
        occurrences(owner,1,alias); CHECK(owner.metrics.duplicate_nodes==uint64_t(alias));
        CHECK(owner.snapshot(first,output,err)); science(first,oracle,err,which,generated,0.75f);
        const merge_node* nodes[8]{}; const merge_edge* edges[8]{}; merge_node values[8]{};
        for (uint64_t i=0;i<owner.node_count();++i) { nodes[i]=&owner.node_at(i); values[i]=*nodes[i]; }
        for (uint64_t i=0;i<owner.edge_count();++i) edges[i]=&owner.edge_at(i);
        before=owner.metrics; CHECK(owner.add(b,err)); delta(owner.metrics,before,2,0,n,e); occurrences(owner,2,alias);
        CHECK(owner.metrics.duplicate_nodes-before.duplicate_nodes==n-1 && owner.metrics.duplicate_edges-before.duplicate_edges==e);
        before=owner.metrics; CHECK(owner.add(a,err)); delta(owner.metrics,before,2,0,n,e); occurrences(owner,3,alias);
        for (uint64_t i=0;i<owner.node_count();++i) {
          const auto& v=owner.node_at(i); CHECK(nodes[i]==&v && v.genome==values[i].genome && v.partition==values[i].partition &&
            v.sample==values[i].sample && v.leaves==values[i].leaves && v.kind==values[i].kind);
        }
        for (uint64_t i=0;i<owner.edge_count();++i) CHECK(edges[i]==&owner.edge_at(i) && bits(owner.edge_at(i).weight)==bits(0.5f));
        CHECK(reverse.add(b,err) && reverse.add(a,err) && reverse.add(a,err)); occurrences(reverse,3,alias);
        CHECK(input_memory.current()==source_bytes && input_memory.allocation_count()==source_allocations);
      }
      CHECK(input_memory.current()==0 && owner_memory.scratch_current()==0);
      CHECK(owner.snapshot(saved,output,err) && reverse.snapshot(opposite,output,err));
      science(saved,oracle,err,which,generated); CHECK(same_output(saved,opposite,err));
      science(first,oracle,err,which,generated,0.75f);
    }
    CHECK(owner_memory.current()==0); science(saved,oracle,err,which,generated); science(first,oracle,err,which,generated,0.75f);
    CHECK(same_output(saved,opposite,err));
  }
  CHECK(input_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

bool topology(graph& g,const load_options& options,error& err,bool alternate=false) {
  if (!g.initialize({.nodes=6,.edges=5,.mutations=4,.alleles=4,.strings=4,.samples=3},options,err)) return false;
  for (uint64_t i=0;i<4;++i) g.strings[i]=uint8_t("Aabc"[i]); g.reference_sequence={0,1};
  for (uint64_t i=0;i<3;++i) { auto& n=g.nodes[3+i]; n.sample_count=1; n.samples_begin=i; n.compat_sample_present=true;
    n.compat_sample={1+i,1}; g.samples[i]=n.compat_sample; }
  const uint64_t outside=alternate?4:5,inside=alternate?5:4;
  g.edges[0]={.parent=0,.child=1,.mutation_count=1,.weight=1};
  g.edges[1]={.parent=1,.child=2,.weight=1};
  g.edges[2]={.parent=1,.child=outside,.clade=1,.mutation_begin=1,.mutation_count=1,.weight=1};
  g.edges[3]={.parent=2,.child=3,.mutation_begin=2,.mutation_count=1,.weight=1};
  g.edges[4]={.parent=2,.child=inside,.clade=1,.mutation_begin=3,.mutation_count=1,.weight=1};
  for (uint64_t i=0;i<4;++i) { g.mutations[i]={.position=1,.parent=i?1:0,.alleles_begin=i,.allele_count=1}; g.alleles[i]=i?0:1; }
  return finalize_graph(g,options,err);
}
void topology_science(const graph& g,memory_budget& oracle,error& err,bool combined) {
  CHECK(g.nodes.size()==(combined?8U:6U) && g.edges.size()==(combined?10U:5U));
  uint64_t masks[8]{},parts[8]{},samples[4]{}; buffer<genome_entry> flat{oracle};
  for (uint64_t ti=g.nodes.size();ti-- >0;) {
    const auto id=g.topological[ti]; const auto& n=g.nodes[id]; CHECK(materialize_genome(g,id,flat,err));
    if (n.kind==node_kind::leaf) {
      CHECK(flat.empty()); const auto label=n.compat_sample; uint64_t bit{};
      if (text(g,label,"a",1)) bit=1; else if (text(g,label,"b",1)) bit=2; else if (text(g,label,"c",1)) bit=4;
      CHECK(bit!=0); masks[id]=bit; ++samples[bit==1?0:bit==2?1:2];
    } else {
      CHECK(n.kind==node_kind::ua?flat.empty():flat.size()==1 && flat[0].position==1 && flat[0].base==1);
      uint64_t previous=__UINT64_MAX__,clade_mask{};
      for (uint64_t j=0;j<n.outgoing_count;++j) {
        const auto& e=g.edges[g.outgoing[n.outgoing_begin+j]]; CHECK(bits(e.weight)==bits(1.0f));
        masks[id]|=masks[e.child];
        if (e.clade!=previous) { previous=e.clade; clade_mask=masks[e.child]; parts[id]|=uint64_t{1}<<clade_mask; }
        else CHECK(clade_mask==masks[e.child]);
      }
    }
  }
  CHECK(samples[0]==1 && samples[1]==1 && samples[2]==1 && masks[g.root]==7);
  uint64_t ra{},rb{},ia{},ib{};
  for (uint64_t i=0;i<g.nodes.size();++i) if (g.nodes[i].kind==node_kind::inner) {
    if (parts[i]==((uint64_t{1}<<3)|(uint64_t{1}<<4))) ++ra;
    else if (parts[i]==((uint64_t{1}<<2)|(uint64_t{1}<<5))) ++rb;
    else if (parts[i]==((uint64_t{1}<<1)|(uint64_t{1}<<2))) ++ia;
    else if (parts[i]==((uint64_t{1}<<1)|(uint64_t{1}<<4))) ++ib;
    else CHECK(false);
  }
  CHECK(ra==1 && ia==1 && rb==uint64_t(combined) && ib==uint64_t(combined));
  CHECK(validate_semantics(g,{.memory=&oracle},err) && validate_semantics_dense(g,{.memory=&oracle},err));
}
void different_topologies(storage_backend pool,genome_mode mode) {
  memory_budget source_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{32}<<20},oracle{uint64_t{16}<<20}; error err{};
  {
    graph initial{},saved{},reverse_output{};
    {
      load_options input{.memory=&source_memory,.genomes=mode},owned{.memory=&owner_memory,.storage=pool,.genomes=mode},output{.memory=&output_memory,.storage=pool,.genomes=mode};
      graph a{},b{}; CHECK(topology(a,input,err) && topology(b,input,err,true)); merge_dag forward{},reverse{};
      CHECK(forward.initialize(owned,err) && reverse.initialize(owned,err));
      CHECK(forward.add(a,err)); CHECK(forward.metrics.add_leaf_reuse_fallbacks==3 && forward.metrics.add_leaf_reuse_hits==0);
      CHECK(forward.snapshot(initial,output,err)); topology_science(initial,oracle,err,false);
      auto before=forward.metrics; CHECK(forward.add(b,err)); CHECK(forward.metrics.add_leaf_reuse_hits-before.add_leaf_reuse_hits==3 &&
        forward.metrics.add_leaf_reuse_fallbacks==before.add_leaf_reuse_fallbacks && forward.metrics.duplicate_nodes-before.duplicate_nodes==3);
      CHECK(forward.add(a,err) && reverse.add(b,err) && reverse.add(a,err) && reverse.add(a,err));
      for (uint64_t i=0;i<forward.node_count();++i) if (forward.node_at(i).kind==node_kind::leaf) CHECK(forward.node_at(i).source_count==3);
      CHECK(forward.snapshot(saved,output,err) && reverse.snapshot(reverse_output,output,err));
      topology_science(saved,oracle,err,true); CHECK(same_output(saved,reverse_output,err));
    }
    CHECK(owner_memory.current()==0 && source_memory.current()==0); topology_science(initial,oracle,err,false);
    topology_science(saved,oracle,err,true); CHECK(same_output(saved,reverse_output,err));
  }
  CHECK(owner_memory.current()==0 && source_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

void failures_after_warming(storage_backend pool,genome_mode mode,unsigned which) {
  memory_budget source_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    graph previous{};
    {
      load_options input{.memory=&source_memory,.genomes=mode},owned{.memory=&owner_memory,.storage=pool,.genomes=mode},output{.memory=&output_memory,.storage=pool,.genomes=mode};
      graph good{},bad{}; CHECK(fixture(good,input,err));
      CHECK(fixture(bad,input,err,which==3?shape::unequal:which==4?shape::overlap:shape::diamond));
      merge_dag owner{}; CHECK(owner.initialize(owned,err) && owner.add(good,err) && owner.snapshot(previous,output,err));
      if (which==0) {
        // Both incoming records agree on a NEW state while every stored source
        // handle remains OLD and VALID. Reuse must not bypass registration.
        bad.alleles[2]=bad.alleles[4]=1;
      } else if (which==1) bad.alleles[4]=1;
      else if (which==2) bad.strings[2]='c';
      const auto before=owner.metrics; CHECK(!owner.add(bad,err));
      CHECK(err.code==(which==2?errc::unsupported:errc::invalid_graph) && !owner.usable());
      CHECK(owner.metrics.add_ns==before.add_ns && owner.metrics.graphs_added==before.graphs_added &&
        owner.metrics.add_successes==before.add_successes && owner.metrics.add_failures==before.add_failures+1 &&
        owner.metrics.add_leaf_reuse_fallbacks==before.add_leaf_reuse_fallbacks);
      if (which<3) CHECK(owner.metrics.add_leaf_reuse_hits==before.add_leaf_reuse_hits && owner.metrics.add_canonical_nodes==before.add_canonical_nodes);
      else {
        CHECK(owner.metrics.add_leaf_reuse_hits-before.add_leaf_reuse_hits==2 && owner.metrics.add_edge_intern_attempts==before.add_edge_intern_attempts);
        // Partial occurrences are NOT rolled back after internal rejection.
        for (uint64_t i=0;i<owner.node_count();++i) if (owner.node_at(i).kind==node_kind::leaf) CHECK(owner.node_at(i).source_count==2);
        CHECK(owner.metrics.duplicate_nodes-before.duplicate_nodes>=2);
      }
      if (which==0) CHECK(owner.metrics.add_projection_work.edges-before.add_projection_work.edges==4 &&
        owner.metrics.add_alternative_checks-before.add_alternative_checks==2 && owner.metrics.add_samples-before.add_samples==1);
      if (which==1) CHECK(owner.metrics.add_alternative_checks-before.add_alternative_checks==1 && owner.metrics.add_samples==before.add_samples);
      if (which==2) CHECK(owner.metrics.add_rank_reuses-before.add_rank_reuses==1);
      poisoned(owner,good,output,err); CHECK(owner_memory.scratch_current()==0); science(previous,oracle,err,shape::diamond,false,0.75f);
      merge_dag fresh{}; CHECK(fresh.initialize(owned,err) && fresh.add(good,err));
      CHECK(fresh.metrics.add_leaf_reuse_hits==0 && fresh.metrics.add_leaf_reuse_fallbacks==2);
      graph retry{}; CHECK(fresh.snapshot(retry,output,err) && same_output(previous,retry,err));
    }
    CHECK(source_memory.current()==0 && owner_memory.current()==0); science(previous,oracle,err,shape::diamond,false,0.75f);
  }
  CHECK(source_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

bool history(graph& g,const load_options& options,error& err,bool reverse=false) {
  if (!g.initialize({.nodes=6,.edges=5,.mutations=3,.alleles=3,.strings=3,.samples=2},options,err)) return false;
  g.reference_sequence={0,1}; for (uint64_t i=0;i<3;++i) g.strings[i]=uint8_t("Aab"[i]);
  const int32_t first=reverse?2:1,second=reverse?1:2;
  for (uint64_t i=0;i<3;++i) { g.mutations[i]={.position=1,.parent=!i?0:i==1?first:second,.alleles_begin=i,.allele_count=1};
    g.alleles[i]=!i?first:i==1?second:0; g.edges[i]={.parent=i,.child=i+1,.mutation_begin=i,.mutation_count=1,.weight=1}; }
  for (uint64_t i=0;i<2;++i) { g.edges[3+i]={.parent=3,.child=4+i,.clade=i,.weight=1};
    g.nodes[4+i].sample_count=1; g.nodes[4+i].samples_begin=i; g.samples[i]={1+i,1}; }
  return finalize_graph(g,options,err);
}
void history_science(const graph& g,memory_budget& oracle,error& err) {
  CHECK(g.nodes.size()==6 && g.edges.size()==5); uint64_t id=g.root; buffer<genome_entry> flat{oracle};
  for (unsigned step=0;step<4;++step) {
    CHECK(id<g.nodes.size()); if (id>=g.nodes.size()) return;
    CHECK(materialize_genome(g,id,flat,err));
    if (step==1 || step==2) CHECK(flat.size()==1 && flat[0].position==1 && flat[0].base==int32_t(step)); else CHECK(flat.empty());
    CHECK(g.nodes[id].outgoing_count==(step==3?2U:1U));
    if (step<3) id=g.edges[g.outgoing[g.nodes[id].outgoing_begin]].child;
  }
  CHECK(validate_semantics(g,{.memory=&oracle},err) && validate_semantics_dense(g,{.memory=&oracle},err));
}
void cycle_after_hits(storage_backend pool,genome_mode mode) {
  memory_budget source_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    graph previous{};
    {
      const load_options input{.memory=&source_memory,.genomes=mode},owned{.memory=&owner_memory,.storage=pool,.genomes=mode},output{.memory=&output_memory,.storage=pool,.genomes=mode};
      graph a{},b{}; CHECK(history(a,input,err) && history(b,input,err,true)); merge_dag owner{};
      CHECK(owner.initialize(owned,err) && owner.add(a,err) && owner.snapshot(previous,output,err));
      const auto before=owner.metrics; CHECK(!owner.add(b,err) && err.code==errc::unsupported);
      CHECK(owner.metrics.add_leaf_reuse_hits-before.add_leaf_reuse_hits==2 && owner.metrics.add_leaf_reuse_fallbacks==before.add_leaf_reuse_fallbacks &&
        owner.metrics.add_cycle_checks-before.add_cycle_checks==1 && owner.metrics.add_statistics_leaf_sets==before.add_statistics_leaf_sets && owner.metrics.add_ns==before.add_ns);
      for (uint64_t i=0;i<owner.node_count();++i) if (owner.node_at(i).kind==node_kind::leaf) CHECK(owner.node_at(i).source_count==2);
      poisoned(owner,a,output,err); CHECK(owner_memory.scratch_current()==0); history_science(previous,oracle,err);
    }
    CHECK(owner_memory.current()==0 && source_memory.current()==0); history_science(previous,oracle,err);
  }
  CHECK(owner_memory.current()==0 && source_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

struct probe_result { bool initialized{},okay{}; errc code{}; uint64_t peak{},allocations{},copies{},live{},planned{},reserved{}; merge_metrics metrics{}; };
probe_result probe(const graph& source,storage_backend pool,genome_mode mode,uint64_t cap) {
  memory_budget memory{cap}; error err{}; probe_result result{};
  {
    merge_dag owner{}; load_options options{.memory=&memory,.storage=pool,.genomes=mode};
    result.initialized=owner.initialize(options,err); result.okay=result.initialized && owner.add(source,err) && owner.add(source,err);
    result.code=err.code; result.metrics=owner.metrics; result.peak=memory.peak(); result.allocations=memory.allocation_count();
    result.copies=memory.tracked_copy_bytes(); result.live=memory.current(); result.planned=owner.metrics.planned_bytes; result.reserved=owner.metrics.reserved_bytes;
    CHECK(memory.scratch_current()==0);
  }
  CHECK(memory.current()==0); return result;
}
void budgets(storage_backend pool,genome_mode mode) {
  memory_budget source_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    const load_options input{.memory=&source_memory,.genomes=mode},output{.memory=&output_memory,.storage=pool,.genomes=mode}; graph source{};
    CHECK(fixture(source,input,err)); const auto success=probe(source,pool,mode,uint64_t{32}<<20);
    CHECK(success.okay && success.metrics.add_leaf_reuse_fallbacks==2 && success.metrics.add_leaf_reuse_hits==2);
    const auto exact=probe(source,pool,mode,success.peak),shorter=probe(source,pool,mode,success.peak-1);
    CHECK(exact.okay && exact.peak==success.peak && exact.allocations==success.allocations && exact.copies==success.copies &&
      exact.live==success.live && exact.planned==success.planned && exact.reserved==success.reserved);
    CHECK(!shorter.okay && shorter.code==errc::resource_limit && shorter.metrics.add_failures==1);
    // This is a CURRENT-geometry boundary, never a claim that 24-byte records
    // fit the former 16-byte record cap or have equal chain/CDRA backing.
    {
      merge_dag partial{}; load_options limited{.memory=&owner_memory,.storage=pool,.genomes=mode,.max_nodes=1};
      CHECK(partial.initialize(limited,err) && !partial.add(source,err) && err.code==errc::resource_limit);
      CHECK(partial.metrics.add_leaf_reuse_fallbacks==1 && partial.metrics.add_leaf_reuse_hits==0 &&
        partial.metrics.add_edge_intern_attempts==0 && partial.metrics.add_successes==0);
      poisoned(partial,source,output,err); CHECK(owner_memory.scratch_current()==0);
    }
    CHECK(owner_memory.current()==0);
    {
      merge_dag fresh{}; CHECK(fresh.initialize({.memory=&owner_memory,.storage=pool,.genomes=mode},err) && fresh.add(source,err));
      CHECK(fresh.metrics.add_leaf_reuse_hits==0 && fresh.metrics.add_leaf_reuse_fallbacks==2); graph result{};
      CHECK(fresh.snapshot(result,output,err)); science(result,oracle,err,shape::diamond,false,0.75f);
    }
    // New topology needs new canonical edges despite all three leaf hits.
    graph a{},b{}; CHECK(topology(a,input,err) && topology(b,input,err,true)); graph previous{};
    {
      merge_dag owner{}; load_options limited{.memory=&owner_memory,.storage=pool,.genomes=mode,.max_edges=5};
      CHECK(owner.initialize(limited,err) && owner.add(a,err) && owner.snapshot(previous,output,err));
      const auto before=owner.metrics; CHECK(!owner.add(b,err) && err.code==errc::resource_limit);
      CHECK(owner.metrics.add_leaf_reuse_hits-before.add_leaf_reuse_hits==3 && owner.metrics.add_leaf_reuse_fallbacks==before.add_leaf_reuse_fallbacks &&
        owner.metrics.add_edge_intern_attempts>before.add_edge_intern_attempts && owner.metrics.add_cycle_checks==before.add_cycle_checks && owner.metrics.add_ns==before.add_ns);
      poisoned(owner,a,output,err); CHECK(owner_memory.scratch_current()==0); topology_science(previous,oracle,err,false);
    }
    CHECK(owner_memory.current()==0); topology_science(previous,oracle,err,false);
  }
  CHECK(owner_memory.current()==0 && source_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}
void zero_weights(storage_backend pool,genome_mode mode) {
  memory_budget memory{uint64_t{32}<<20}; error err{};
  {
    load_options options{.memory=&memory,.storage=pool,.genomes=mode}; graph negative{},positive{};
    CHECK(fixture(negative,options,err,shape::diamond,false,false,-0.0f) && fixture(positive,options,err,shape::diamond,false,false,0.0f));
    for (unsigned order=0;order<2;++order) {
      merge_dag owner{}; CHECK(owner.initialize(options,err) && owner.add(order?positive:negative,err) && owner.add(order?negative:positive,err));
      CHECK(owner.metrics.add_leaf_reuse_fallbacks==2 && owner.metrics.add_leaf_reuse_hits==2); occurrences(owner,2);
      graph result{}; CHECK(owner.snapshot(result,options,err)); science(result,memory,err,shape::diamond,false,order?0.0f:-0.0f);
    }
  }
  CHECK(memory.current()==0 && memory.scratch_current()==0);
}
}
int main() {
  for (auto ip:pools) for (auto op:pools) for (auto im:modes) for (auto om:modes) for (unsigned collision=0;collision<2;++collision) {
    matrix(ip,op,im,om,collision!=0,shape::tree); matrix(ip,op,im,om,collision!=0,shape::diamond);
    matrix(ip,op,im,om,collision!=0,shape::alias);
  }
  for (auto pool:pools) for (auto mode:modes) {
    matrix(pool,pool,mode,mode,true,shape::diamond,true); different_topologies(pool,mode);
    for (unsigned failure=0;failure<5;++failure) failures_after_warming(pool,mode,failure);
    cycle_after_hits(pool,mode); budgets(pool,mode); zero_weights(pool,mode);
  }
  if (!failures) printf("independent merge-owned leaf recipe regressions passed\n");
  return failures?1:0;
}
