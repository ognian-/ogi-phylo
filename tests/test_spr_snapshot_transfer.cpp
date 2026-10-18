#include <ogi_phylo/spr.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line) {
  if (!okay) { printf("SPR snapshot transfer assertion failed at %d\n",line); ++failures; }
}
#define CHECK(value) check(bool(value),__LINE__)
constexpr uint64_t none=spr_no_id;
constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
constexpr uint64_t logical_parent[]{none,0,1,1,1,2,2,3,3,3};
// This changes runtime indices, not just source labels: UA is 7 and runtime 0
// is a non-reference leaf. Neither snapshot path may special-case index zero.
constexpr uint64_t runtime[]{7,4,8,1,9,0,5,2,6,3};
constexpr int32_t reference_bases[]{0,1,2,3};
constexpr int32_t sequence[10][4]{{0,1,2,3},{1,1,2,3},{1,2,2,3},{1,1,0,3},{3,1,2,3},
  {1,3,2,3},{0,2,2,3},{1,1,0,0},{1,0,0,3},{1,1,3,3}};
constexpr uint8_t payload[]{'z','a',0,'a',0xc3,0xa9,'x',0,'y','l','o','n','g',
  'a','n','n',0,'x','i','n',0,'n','e','r','r','e','f',0};
constexpr text_ref names[]{{64,1},{65,2},{67,1},{68,2},{70,3},{73,4}};
constexpr text_ref annotation{77,5},label{82,6},reference_id{88,4};
uint32_t bits(float value) { uint32_t out{}; memcpy(&out,&value,4); return out; }
float weight(uint64_t logical) { return logical==1?-0.0f:float(logical+1); }
uint64_t edge_id(uint64_t logical) { return 9-logical; }

bool fixture(graph& g,const load_options& options,error& err,bool empty=false,bool history=false) {
  uint64_t changes{};
  for (uint64_t i=1;i<10;++i) for (size_t j=0;j<4;++j)
    changes+=!empty && sequence[i][j]!=sequence[logical_parent[i]][j];
  if (!g.initialize({.nodes=10,.edges=9,.mutations=changes,.alleles=changes,
      .strings=92,.samples=6,.annotations=1},options,err)) return false;
  for (uint64_t i=0;i<64;++i) g.strings[i]=uint8_t(i<4?"ACGT"[i]:'A');
  for (uint64_t i=0;i<sizeof(payload);++i) g.strings[64+i]=payload[i];
  g.reference_sequence={0,64}; g.reference_id=reference_id; g.annotations[0]=annotation;
  g.nodes[runtime[3]].label=label;
  g.nodes[runtime[3]].annotations_begin=0; g.nodes[runtime[3]].annotation_count=1;
  for (uint64_t i=0;i<10;++i) {
    auto& n=g.nodes[runtime[i]]; n.source_id=int64_t(900-i*23);
    if (i>=4) { n.samples_begin=i-4; n.sample_count=1; g.samples[i-4]=names[i-4];
      n.compat_sample_present=i%2; n.compat_sample=names[i-4]; }
  }
  uint64_t written{},clades[10]{};
  for (uint64_t child=1;child<10;++child) {
    auto& e=g.edges[edge_id(child)]; const auto parent=logical_parent[child];
    e={.source_id=int64_t(2000+child*31),.parent=runtime[parent],.child=runtime[child],
      .clade=clades[parent]++,.mutation_begin=written,.weight=weight(child)};
    for (size_t j=0;j<4;++j) if (!empty && sequence[child][j]!=sequence[parent][j]) {
      g.mutations[written]={.position=int32_t(j+1),.parent=sequence[parent][j],
        .alleles_begin=written,.allele_count=1};
      g.alleles[written++]=sequence[child][j]; ++e.mutation_count;
    }
  }
  if (written!=changes || !finalize_graph(g,options,err)) return false;
  if (g.root!=runtime[0] || (!empty && !g.nodes[0].genome.count)) return false;
  // Historical unreachable versions are valid source-store history, not graph
  // nodes. Make the map bound much larger than active imported branch work.
  if (history) {
    genome_handle unused{};
    for (uint64_t i=0;i<2400;++i)
      if (!g.genome_storage.update(unused,int32_t(5+i%60),int32_t(1+(i/60)%3),0,unused,err)) return false;
  }
  return true;
}

struct model_node {
  uint64_t parent{none},edge{none},children[8]{},child_count{},logical{none};
  int32_t bases[4]{}; uint32_t weight{}; bool active{};
};
struct model {
  static constexpr size_t capacity=2048;
  model_node nodes[capacity]{};
  explicit model(bool empty=false) {
    for (uint64_t i=0;i<10;++i) {
      auto& n=nodes[runtime[i]]; n.active=true; n.logical=i;
      for (size_t j=0;j<4;++j) n.bases[j]=empty?reference_bases[j]:sequence[i][j];
      if (i) { n.parent=runtime[logical_parent[i]]; n.edge=edge_id(i); n.weight=bits(::weight(i));
        auto& p=nodes[n.parent]; p.children[p.child_count++]=runtime[i]; }
    }
  }
  uint64_t live() const { uint64_t out{}; for (const auto& n:nodes) out+=n.active; return out; }
  void remove(uint64_t child) {
    auto& p=nodes[nodes[child].parent]; uint64_t at{};
    while (at<p.child_count && p.children[at]!=child) ++at;
    CHECK(at<p.child_count);
    if (at==p.child_count) return;
    for (uint64_t i=at+1;i<p.child_count;++i) p.children[i-1]=p.children[i];
    --p.child_count; nodes[child].parent=none;
  }
  void append(uint64_t parent,uint64_t child,uint64_t edge) {
    auto& p=nodes[parent]; CHECK(p.child_count<8);
    if (p.child_count>=8) return;
    p.children[p.child_count++]=child; nodes[child].parent=parent;
    nodes[child].edge=edge; nodes[child].weight=0x3f800000U;
  }
  void apply(uint64_t src,uint64_t dst,const spr_result& actual,uint64_t old_nodes,uint64_t old_edges) {
    const auto old_parent=nodes[src].parent,destination_parent=nodes[dst].parent;
    const bool suppressed=nodes[old_parent].child_count==2;
    uint64_t bridge=none,grandparent=none;
    if (suppressed) {
      grandparent=nodes[old_parent].parent;
      bridge=nodes[old_parent].children[nodes[old_parent].children[0]==src?1:0];
    }
    CHECK(actual.src==src && actual.dst==dst && actual.old_parent==old_parent &&
      actual.old_destination_parent==destination_parent && actual.new_parent==old_nodes &&
      actual.suppressed==suppressed && actual.bridge_child==bridge);
    CHECK(actual.new_count==(suppressed?4U:3U));
    for (uint32_t i=0;i<actual.new_count;++i) CHECK(actual.new_edges[i]==old_edges+i);
    CHECK(old_nodes<capacity);
    if (old_nodes>=capacity) return;
    auto& graft=nodes[old_nodes]; graft.active=true;
    for (size_t j=0;j<4;++j) graft.bases[j]=nodes[destination_parent].bases[j];
    remove(src);
    if (suppressed) { remove(old_parent); remove(bridge); nodes[old_parent].active=false; }
    remove(dst);
    uint64_t edge=old_edges;
    if (suppressed) append(grandparent,bridge,edge++);
    append(destination_parent,old_nodes,edge++); append(old_nodes,dst,edge++); append(old_nodes,src,edge);
  }
};

bool text(const graph& g,text_ref actual,text_ref expected) {
  if (actual.size!=expected.size || actual.offset>g.strings.size() || actual.size>g.strings.size()-actual.offset) return false;
  for (uint64_t i=0;i<actual.size;++i) {
    const auto at=expected.offset+i;
    const auto ch=at<64?uint8_t(at<4?"ACGT"[at]:'A'):payload[at-64];
    if (g.strings[actual.offset+i]!=ch) return false;
  }
  return true;
}
void scientific_oracle(const graph& g,const model& expected,memory_budget& oracle,error& err,
                       const graph* native_provenance=nullptr) {
  CHECK(g.finalized && g.nodes.size()==expected.live() && g.edges.size()+1==g.nodes.size());
  auto working_id=[&](int64_t id)->uint64_t {
    if (id<0) return none;
    if (!native_provenance) return uint64_t(id);
    return uint64_t(id)<native_provenance->nodes.size()?uint64_t(native_provenance->nodes[uint64_t(id)].source_id):none;
  };
  CHECK(g.root<g.nodes.size() && working_id(g.nodes[g.root].source_id)==runtime[0]);
  CHECK(text(g,g.reference_sequence,{0,64}) && text(g,g.reference_id,reference_id));
  bool seen[model::capacity]{}; buffer<genome_entry> entries{oracle,true};
  for (uint64_t i=0;i<g.nodes.size();++i) {
    const auto& n=g.nodes[i]; const auto id=working_id(n.source_id); CHECK(id<model::capacity);
    if (id>=model::capacity) continue;
    const auto& wanted=expected.nodes[id];
    CHECK(wanted.active && !seen[id]); seen[id]=true;
    CHECK(n.kind==(id==runtime[0]?node_kind::ua:wanted.child_count?node_kind::inner:node_kind::leaf));
    CHECK(n.outgoing_count==wanted.child_count && n.incoming_count==uint64_t(id!=runtime[0]));
    CHECK(materialize_genome(g,i,entries,err)); size_t cursor{};
    for (size_t site=0;site<4;++site) if (wanted.bases[site]!=reference_bases[site]) {
      CHECK(cursor<entries.size());
      if (cursor<entries.size()) CHECK(entries[cursor].position==int32_t(site+1) && entries[cursor].base==wanted.bases[site]);
      ++cursor;
    }
    CHECK(entries.size()==cursor);
    const auto logical=wanted.logical;
    CHECK(n.sample_count==uint64_t(logical!=none && logical>=4));
    CHECK(n.annotation_count==uint64_t(!native_provenance && logical==3));
    CHECK(text(g,n.label,!native_provenance && logical==3?label:text_ref{}));
    CHECK(n.compat_sample_present==(logical!=none && logical>=4 && (native_provenance || logical%2)));
    if (logical!=none && logical>=4) {
      CHECK(n.samples_begin<g.samples.size() && text(g,g.samples[n.samples_begin],names[logical-4]));
      CHECK(text(g,n.compat_sample,names[logical-4]));
    }
    if (!native_provenance && logical==3) CHECK(n.annotations_begin<g.annotations.size() && text(g,g.annotations[n.annotations_begin],annotation));
    for (uint64_t j=0;j<n.outgoing_count;++j) {
      const auto& e=g.edges[g.outgoing[n.outgoing_begin+j]];
      CHECK(e.parent==i && e.child<g.nodes.size());
      if (j>=wanted.child_count || e.child>=g.nodes.size()) continue;
      const auto child=wanted.children[j]; const auto& c=expected.nodes[child];
      const auto source_edge=native_provenance && e.source_id>=0 && uint64_t(e.source_id)<native_provenance->edges.size()?
        native_provenance->edges[uint64_t(e.source_id)].source_id:e.source_id;
      CHECK(working_id(g.nodes[e.child].source_id)==child && source_edge==int64_t(c.edge) && e.clade==j && bits(e.weight)==c.weight);
      uint64_t changes{};
      for (size_t site=0;site<4;++site) if (wanted.bases[site]!=c.bases[site]) {
        CHECK(changes<e.mutation_count);
        if (changes<e.mutation_count) {
          const auto& m=g.mutations[e.mutation_begin+changes];
          CHECK(m.position==int32_t(site+1) && m.parent==wanted.bases[site] && m.allele_count==1 &&
            g.alleles[m.alleles_begin]==c.bases[site]);
        }
        ++changes;
      }
      CHECK(e.mutation_count==changes);
    }
  }
  for (size_t i=0;i<model::capacity;++i) CHECK(seen[i]==expected.nodes[i].active);
  CHECK(validate_semantics(g,{.memory=&oracle},err)); CHECK(validate_semantics_dense(g,{.memory=&oracle},err));
}

bool same_files(FILE* a,FILE* b) {
  if (!a || !b || fseek(a,0,SEEK_SET) || fseek(b,0,SEEK_SET)) return false;
  for (;;) { const auto x=fgetc(a),y=fgetc(b); if (x!=y) return false;
    if (x==EOF) return !ferror(a)&&!ferror(b); }
}
bool same_dump(const graph& a,const graph& b,error& err) {
  FILE* x=tmpfile(); FILE* y=tmpfile();
  bool same=x && y && dump_graph(a,fileno(x),err) && dump_graph(b,fileno(y),err) && same_files(x,y);
  if (x) fclose(x); if (y) fclose(y); return same;
}
bool native_roundtrip(const graph& first,const graph* other,graph* reloaded,
                      const load_options& options,error& err) {
  char directory[]="/tmp/ogi-phylo-spr-transfer-XXXXXX"; if (!mkdtemp(directory)) return false;
  char a[128],b[128]; snprintf(a,sizeof(a),"%s/a.pb",directory); snprintf(b,sizeof(b),"%s/b.pb",directory);
  memory_budget writer{uint64_t{1}<<20}; bool okay=save_native(first,a,writer,err);
  if (other) {
    okay=okay && save_native(*other,b,writer,err);
    FILE* x=okay?fopen(a,"rb"):nullptr; FILE* y=okay?fopen(b,"rb"):nullptr;
    okay=okay && same_files(x,y); if (x) fclose(x); if (y) fclose(y);
  }
  if (okay && reloaded) {
    input_source input{}; okay=input.open(a,{},*options.memory,err) &&
      load_native(input.view(),options,*reloaded,err) && finalize_graph(*reloaded,options,err);
  }
  unlink(a); if (other) unlink(b); return !rmdir(directory) && okay && !writer.current();
}

void same_record(const spr_node& a,const spr_node& b) {
  CHECK(a.source_node==b.source_node && a.parent_edge==b.parent_edge && a.first_child==b.first_child &&
    a.last_child==b.last_child && a.child_count==b.child_count && a.genome.id==b.genome.id &&
    a.genome.count==b.genome.count && a.kind==b.kind && a.active==b.active);
}
void same_record(const spr_edge& a,const spr_edge& b) {
  CHECK(a.parent==b.parent && a.child==b.child && a.previous==b.previous && a.next==b.next &&
    bits(a.weight)==bits(b.weight) && a.active==b.active);
}
struct records {
  buffer<spr_node> nodes; buffer<spr_edge> edges;
  explicit records(memory_budget& memory):nodes{memory},edges{memory} {}
  void capture(const working_tree& tree,error& err) {
    CHECK(nodes.resize(size_t(tree.node_slots()),err) && edges.resize(size_t(tree.edge_slots()),err));
    for (size_t i=0;i<nodes.size();++i) nodes[i]=tree.node_at(i);
    for (size_t i=0;i<edges.size();++i) edges[i]=tree.edge_at(i);
  }
  void unchanged(const working_tree& tree,bool exact=true) const {
    CHECK(!exact || (tree.node_slots()==nodes.size() && tree.edge_slots()==edges.size()));
    for (size_t i=0;i<nodes.size();++i) same_record(nodes[i],tree.node_at(i));
    for (size_t i=0;i<edges.size();++i) same_record(edges[i],tree.edge_at(i));
  }
};
bool step(working_tree& tree,model& expected,uint64_t src,uint64_t dst,error& err,bool suppressed) {
  const auto ns=tree.node_slots(),es=tree.edge_slots(); spr_result result{};
  const bool okay=tree.apply(src,dst,result,err); CHECK(okay);
  if (!okay) return false;
  CHECK(result.suppressed==suppressed); expected.apply(src,dst,result,ns,es); return true;
}
void check_snapshot_metrics(const working_tree& tree,const spr_metrics& before,const graph& result,bool transferred,
                            uint64_t source_branches) {
  const auto& now=tree.metrics;
  CHECK(now.snapshot_calls==before.snapshot_calls+1 && now.snapshot_failures==before.snapshot_failures);
  CHECK(now.snapshot_transfer_calls==before.snapshot_transfer_calls+uint64_t(transferred));
  CHECK(now.snapshot_transfer_failures==before.snapshot_transfer_failures);
  CHECK(now.snapshot_transfer_roots==before.snapshot_transfer_roots+(transferred?result.nodes.size():0));
  CHECK(now.snapshot_output_genome_branches==result.genome_storage.stored_nodes() &&
    now.snapshot_output_genome_branch_bytes==result.genome_storage.stored_node_bytes() &&
    now.snapshot_output_genome_index_bytes==result.genome_storage.index_bytes());
  CHECK(now.snapshot_mutation_count_edges-before.snapshot_mutation_count_edges==result.edges.size());
  CHECK(now.snapshot_mutation_write_edges-before.snapshot_mutation_write_edges==result.edges.size());
  CHECK(now.snapshot_mutation_count-before.snapshot_mutation_count==result.mutations.size());
  CHECK(now.snapshot_mutation_write-before.snapshot_mutation_write==result.mutations.size());
  CHECK(now.snapshot_transfer_plan_ns<=now.snapshot_transfer_ns && now.snapshot_attempt_ns>=now.snapshot_ns);
  const auto payload=tree.node_slots()*sizeof(uint64_t)+(transferred?source_branches*sizeof(uint64_t):0);
  CHECK(now.snapshot_plan_bytes==(payload>before.snapshot_plan_bytes?payload:before.snapshot_plan_bytes));
  CHECK(now.snapshot_genome_ns-before.snapshot_genome_ns==result.metrics.genome_ns &&
    now.snapshot_structure_ns-before.snapshot_structure_ns==result.metrics.validation_ns);
  if (transferred) CHECK(result.metrics.genome_ns==0);
}
void successful_fields_unchanged(const spr_metrics&,const spr_metrics&);

void matrix(storage_backend base_pool,storage_backend working_pool,storage_backend output_pool,
            genome_mode base_mode,genome_mode working_mode,genome_mode output_mode,bool collisions) {
  memory_budget base_memory{uint64_t{16}<<20},working_memory{uint64_t{16}<<20},
    output_memory{uint64_t{32}<<20},oracle_memory{uint64_t{16}<<20}; error err{};
  const load_options base_options{.memory=&base_memory,.storage=base_pool,.genomes=base_mode,.force_hash_collisions=collisions};
  const load_options working_options{.memory=&working_memory,.storage=working_pool,.genomes=working_mode,.force_hash_collisions=collisions};
  const load_options output{.memory=&output_memory,.storage=output_pool,.genomes=output_mode,.force_hash_collisions=collisions};
  const load_options copied{.memory=&oracle_memory,.storage=output_pool,.genomes=genome_mode::copied};
  {
  model expected; model saved_expected; graph saved{},initial{};
  {
    graph base{}; CHECK(fixture(base,base_options,err)); working_tree tree{};
    CHECK(tree.initialize(base,working_options,err,{.additional_node_slots=16}));
    CHECK(tree.root()==7 && base.nodes[0].genome.count!=0);
    const auto* stable_node=&tree.node_at(0); const auto* stable_edge=&tree.edge_at(0);
    auto snap=[&](graph& target) {
      records unchanged{oracle_memory}; unchanged.capture(tree,err); const auto before=tree.metrics;
      const auto owned_base=base_memory.current(),alloc_base=base_memory.allocation_count();
      const auto owned_work=working_memory.current(),alloc_work=working_memory.allocation_count();
      CHECK(tree.snapshot(target,output,err)); unchanged.unchanged(tree);
      check_snapshot_metrics(tree,before,target,base_mode==genome_mode::shared && output_mode==genome_mode::shared,
        base.genome_storage.stored_nodes());
      CHECK(base_memory.current()==owned_base && base_memory.allocation_count()==alloc_base &&
        working_memory.current()==owned_work && working_memory.allocation_count()==alloc_work);
      CHECK(output_memory.scratch_current()==0); CHECK(tree.verify_snapshot(target,err));
      scientific_oracle(target,expected,oracle_memory,err);
    };
    snap(initial); const auto initial_model=expected;
    { graph repeat{}; snap(repeat); CHECK(same_dump(initial,repeat,err) && native_roundtrip(initial,&repeat,nullptr,copied,err)); }
    // Invalid move must leave all records, the sentinel and successful metrics intact.
    {
      records unchanged{oracle_memory}; unchanged.capture(tree,err); spr_result sentinel{.src=777,.dst=888};
      CHECK(!tree.apply(tree.root(),runtime[4],sentinel,err) && err.code==errc::invalid_graph);
      CHECK(sentinel.src==777 && sentinel.dst==888); unchanged.unchanged(tree);
      graph after{}; snap(after); CHECK(same_dump(initial,after,err));
    }
    // Deterministic independent topology/genome sequence; appended IDs follow
    // from successful allocation counts, never from a node-genome readback.
    CHECK(step(tree,expected,runtime[5],runtime[7],err,true));
    CHECK(step(tree,expected,runtime[8],runtime[7],err,false)); // Parent is graft10.
    CHECK(step(tree,expected,runtime[5],runtime[4],err,true)); // Suppress graft10.
    CHECK(step(tree,expected,runtime[7],runtime[6],err,true)); // Suppress graft11.
    CHECK(step(tree,expected,runtime[8],runtime[1],err,true)); // New parent copies UA.
    CHECK(tree.validate(err)); snap(saved); saved_expected=expected;
    { graph normal{}; CHECK(tree.snapshot(normal,copied,err));
      CHECK(same_dump(saved,normal,err) && native_roundtrip(saved,&normal,nullptr,copied,err)); }
    { graph reloaded{}; CHECK(native_roundtrip(saved,nullptr,&reloaded,copied,err));
      // Native encoding deliberately renumbers provenance and projects labels/
      // annotations/compat-presence, so use the independently mapped scientific
      // oracle rather than asking the working-ID verifier to accept new IDs.
      scientific_oracle(reloaded,expected,oracle_memory,err,&saved);
      CHECK(same_dump(saved,reloaded,err) && native_roundtrip(saved,&reloaded,nullptr,copied,err)); }
    CHECK(step(tree,expected,runtime[4],runtime[9],err,true));
    { graph later{}; snap(later); }
    scientific_oracle(saved,saved_expected,oracle_memory,err);
    scientific_oracle(initial,initial_model,oracle_memory,err);
    CHECK(stable_node==&tree.node_at(0) && stable_edge==&tree.edge_at(0));
    const auto before=tree.metrics; CHECK(!tree.snapshot(saved,output,err) && err.code==errc::invalid_graph);
    CHECK(tree.metrics.snapshot_calls==before.snapshot_calls+1 && tree.metrics.snapshot_failures==before.snapshot_failures+1 &&
      tree.metrics.snapshot_attempt_ns>=before.snapshot_attempt_ns);
    successful_fields_unchanged(tree.metrics,before);
    scientific_oracle(saved,saved_expected,oracle_memory,err);
  }
  CHECK(base_memory.current()==0 && working_memory.current()==0);
  scientific_oracle(saved,saved_expected,oracle_memory,err);
  { graph reloaded{}; CHECK(native_roundtrip(saved,nullptr,&reloaded,copied,err));
    scientific_oracle(reloaded,saved_expected,oracle_memory,err,&saved);
    CHECK(same_dump(saved,reloaded,err) && native_roundtrip(saved,&reloaded,nullptr,copied,err)); }
  // Saved and initial still own their storage; owner budgets have been freed.
  CHECK(output_memory.scratch_current()==0 && base_memory.scratch_current()==0 && working_memory.scratch_current()==0);
  }
  CHECK(base_memory.current()==0 && working_memory.current()==0 && output_memory.current()==0 && oracle_memory.current()==0);
}

void successful_fields_unchanged(const spr_metrics& a,const spr_metrics& b) {
  CHECK(a.snapshot_ns==b.snapshot_ns && a.snapshot_genome_ns==b.snapshot_genome_ns &&
    a.snapshot_structure_ns==b.snapshot_structure_ns && a.genome_branch_visits==b.genome_branch_visits &&
    a.genome_leaf_visits==b.genome_leaf_visits && a.genome_shared_subtrees_skipped==b.genome_shared_subtrees_skipped &&
    a.genome_shared_entries_skipped==b.genome_shared_entries_skipped &&
    a.snapshot_output_genome_branches==b.snapshot_output_genome_branches &&
    a.snapshot_output_genome_branch_bytes==b.snapshot_output_genome_branch_bytes &&
    a.snapshot_output_genome_index_bytes==b.snapshot_output_genome_index_bytes);
}
uint64_t prefix_bytes(const graph_plan& plan,uint64_t slots,storage_backend backend,error& err) {
  memory_budget memory{uint64_t{32}<<20}; uint64_t out{};
  { buffer<uint64_t> remap{memory,true}; graph prefix{};
    CHECK(remap.resize(size_t(slots),err));
    CHECK(prefix.initialize(plan,{.memory=&memory,.storage=backend,.genomes=genome_mode::shared},err)); out=memory.current(); }
  CHECK(memory.current()==0); return out;
}
void same_attempted_work(const genome_work& after,const genome_work& before,
                         const genome_work& reference_after,const genome_work& reference_before) {
  CHECK(after.branch_visits-before.branch_visits==reference_after.branch_visits-reference_before.branch_visits &&
    after.leaf_visits-before.leaf_visits==reference_after.leaf_visits-reference_before.leaf_visits &&
    after.shared_subtrees_skipped-before.shared_subtrees_skipped==
      reference_after.shared_subtrees_skipped-reference_before.shared_subtrees_skipped &&
    after.shared_entries_skipped-before.shared_entries_skipped==
      reference_after.shared_entries_skipped-reference_before.shared_entries_skipped);
}
void budget_failures(storage_backend backend,bool empty,bool history) {
  memory_budget base_memory{uint64_t{32}<<20},working_memory{uint64_t{16}<<20},
    generous{uint64_t{32}<<20},oracle{uint64_t{16}<<20}; error err{};
  {
    load_options base_options{.memory=&base_memory,.genomes=genome_mode::shared};
    graph base{}; CHECK(fixture(base,base_options,err,empty,history)); working_tree tree{};
    CHECK(tree.initialize(base,{.memory=&working_memory,.storage=backend,.genomes=genome_mode::copied},err));
    records unchanged{oracle}; unchanged.capture(tree,err); model expected{empty};
    load_options output{.memory=&generous,.storage=backend,.genomes=genome_mode::shared}; graph reference{};
    const auto reference_before=tree.metrics; CHECK(tree.snapshot(reference,output,err)); const auto reference_after=tree.metrics;
    scientific_oracle(reference,expected,oracle,err);
    const auto peak=generous.peak(),allocs=generous.allocation_count();
    const auto prefix=prefix_bytes(reference.plan,tree.node_slots(),backend,err);
    const auto map_bytes=base.genome_storage.stored_nodes()*8;
    const uint64_t limits[]{prefix+map_bytes,prefix+map_bytes+16,peak-1,peak};
    const size_t first=empty?2:0;
    for (size_t variant=first;variant<4;++variant) {
      memory_budget bounded{limits[variant]}; const auto before=tree.metrics;
      {
        load_options requested{.memory=&bounded,.storage=backend,.genomes=genome_mode::shared}; graph partial{};
        const auto base_bytes=base_memory.current(),base_allocs=base_memory.allocation_count();
        const auto work_bytes=working_memory.current(),work_allocs=working_memory.allocation_count();
        const bool okay=tree.snapshot(partial,requested,err);
        CHECK(base_memory.current()==base_bytes && base_memory.allocation_count()==base_allocs &&
          working_memory.current()==work_bytes && working_memory.allocation_count()==work_allocs);
        // Every tested cap admits materialization and both complete difference
        // passes. Later failure must retain that actual attempted work even
        // though older successful-only aggregate observations do not advance.
        const auto& after=tree.metrics;
        CHECK(after.snapshot_mutation_count_edges-before.snapshot_mutation_count_edges==reference.edges.size() &&
          after.snapshot_mutation_write_edges-before.snapshot_mutation_write_edges==reference.edges.size() &&
          after.snapshot_mutation_count-before.snapshot_mutation_count==reference.mutations.size() &&
          after.snapshot_mutation_write-before.snapshot_mutation_write==reference.mutations.size());
        same_attempted_work(after.snapshot_mutation_count_work,before.snapshot_mutation_count_work,
          reference_after.snapshot_mutation_count_work,reference_before.snapshot_mutation_count_work);
        same_attempted_work(after.snapshot_mutation_write_work,before.snapshot_mutation_write_work,
          reference_after.snapshot_mutation_write_work,reference_before.snapshot_mutation_write_work);
        if (variant==3) {
          CHECK(okay && bounded.peak()==peak && bounded.allocation_count()==allocs);
          if (okay) { CHECK(tree.verify_snapshot(partial,err)); scientific_oracle(partial,expected,oracle,err);
            CHECK(same_dump(reference,partial,err) && native_roundtrip(reference,&partial,nullptr,output,err)); }
        } else {
          CHECK(!okay && err.code==errc::resource_limit && !partial.finalized && tree.usable());
          CHECK(tree.metrics.snapshot_failures==before.snapshot_failures+1);
          CHECK(tree.metrics.snapshot_transfer_calls==before.snapshot_transfer_calls+1);
          successful_fields_unchanged(tree.metrics,before);
          if (variant==0) {
            CHECK(tree.metrics.snapshot_transfer_failures==before.snapshot_transfer_failures+1 &&
              tree.metrics.snapshot_transfer_roots==before.snapshot_transfer_roots);
          } else if (variant==1) {
            CHECK(tree.metrics.snapshot_transfer_failures==before.snapshot_transfer_failures+1 &&
              tree.metrics.snapshot_transfer_roots>before.snapshot_transfer_roots &&
              tree.metrics.snapshot_transfer_branches>before.snapshot_transfer_branches);
          } else if (empty) {
            CHECK(tree.metrics.snapshot_transfer_failures==before.snapshot_transfer_failures &&
              tree.metrics.snapshot_transfer_roots==before.snapshot_transfer_roots+tree.metrics.live_nodes);
            CHECK(tree.metrics.snapshot_finalize_ns>before.snapshot_finalize_ns);
          }
        }
        CHECK(bounded.scratch_current()==0); unchanged.unchanged(tree);
      }
      CHECK(bounded.current()==0 && bounded.scratch_current()==0);
    }
    // Failures did not poison the owner: another edit and a fresh output work.
    CHECK(step(tree,expected,runtime[5],runtime[7],err,true)); graph later{};
    CHECK(tree.snapshot(later,output,err)); CHECK(tree.verify_snapshot(later,err)); scientific_oracle(later,expected,oracle,err);
  }
  CHECK(base_memory.current()==0 && working_memory.current()==0 && generous.current()==0 && oracle.current()==0);
}

void staged_failure(storage_backend backend) {
  memory_budget base_memory{uint64_t{16}<<20},working_memory{uint64_t{32}<<20},
    output_memory{uint64_t{32}<<20},oracle{uint64_t{16}<<20}; error err{};
  {
    graph base{}; CHECK(fixture(base,{.memory=&base_memory,.genomes=genome_mode::shared},err)); working_tree tree{};
    CHECK(tree.initialize(base,{.memory=&working_memory,.storage=backend,.genomes=genome_mode::copied},err,
      {.additional_node_slots=1800})); model expected;
    const auto* stable_node=&tree.node_at(0); const auto* stable_edge=&tree.edge_at(0);
    uint64_t state=1979;
    while (tree.edge_slots()<1021) {
      const auto ns=tree.node_slots(),es=tree.edge_slots(); spr_result accepted{};
      const bool okay=tree.random_step(state,1000,accepted,err); CHECK(okay); if (!okay) return;
      expected.apply(accepted.src,accepted.dst,accepted,ns,es);
    }
    CHECK(tree.node_slots()<1024 && tree.edge_slots()<=1024);
    records unchanged{oracle}; unchanged.capture(tree,err);
    const auto old_nodes=tree.node_slots(),old_edges=tree.edge_slots(),live=tree.metrics.live_nodes;
    const auto occupied=working_memory.limit()-working_memory.current(); CHECK(working_memory.charge(occupied,err));
    spr_result sentinel{.src=777,.dst=888};
    CHECK(!tree.random_step(state,1000,sentinel,err) && err.code==errc::resource_limit);
    CHECK(sentinel.src==777 && sentinel.dst==888); working_memory.uncharge(occupied);
    // The node push succeeded but a later edge-chunk acquisition did not.
    CHECK(tree.node_slots()==old_nodes+1 && !tree.node_at(old_nodes).active &&
      tree.edge_slots()>=old_edges && tree.metrics.live_nodes==live);
    unchanged.unchanged(tree,false);
    for (uint64_t i=old_edges;i<tree.edge_slots();++i) CHECK(!tree.edge_at(i).active);
    CHECK(tree.validate(err)); load_options output{.memory=&output_memory,.storage=backend,.genomes=genome_mode::shared};
    graph snapshot{}; auto before=tree.metrics; CHECK(tree.snapshot(snapshot,output,err));
    CHECK(tree.verify_snapshot(snapshot,err)); scientific_oracle(snapshot,expected,oracle,err);
    CHECK(tree.metrics.snapshot_transfer_roots==before.snapshot_transfer_roots+live);
    const auto ns=tree.node_slots(),es=tree.edge_slots(); spr_result resumed{};
    CHECK(tree.random_step(state,1000,resumed,err)); expected.apply(resumed.src,resumed.dst,resumed,ns,es);
    graph later{}; CHECK(tree.snapshot(later,output,err)); CHECK(tree.verify_snapshot(later,err));
    scientific_oracle(later,expected,oracle,err); CHECK(stable_node==&tree.node_at(0) && stable_edge==&tree.edge_at(0));
  }
  CHECK(base_memory.current()==0 && working_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}
}
int main() {
  for (auto bp:backends) for (auto wp:backends) for (auto op:backends)
    for (auto bm:modes) for (auto wm:modes) for (auto om:modes) for (unsigned collision=0;collision<2;++collision)
      matrix(bp,wp,op,bm,wm,om,collision!=0);
  for (auto backend:backends) {
    budget_failures(backend,false,false); budget_failures(backend,false,true);
    budget_failures(backend,true,false); staged_failure(backend);
  }
  if (!failures) printf("independent SPR snapshot transfer regressions passed\n");
  return failures?1:0;
}
