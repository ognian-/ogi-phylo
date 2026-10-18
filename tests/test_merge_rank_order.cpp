#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line) {
  if (!okay) { printf("merge rank-order assertion failed at %d\n",line); ++failures; }
}
#define CHECK(value) check(bool(value),__LINE__)
constexpr storage_backend pools[]{storage_backend::chain,storage_backend::cdra};
constexpr genome_mode modes[]{genome_mode::copied,genome_mode::shared};
struct label { const uint8_t* bytes{}; size_t size{}; unsigned rank{}; int32_t base{}; };
uint8_t long_prefix[17001],long_extension[17002];
const uint8_t high[]{0xff},binary[]{'a',0,'z'},utf8[]{0xc3,0xa9},nul[]{0,'x'},a[]{'a'},
  middle[]{0x80},aa[]{'a','a'};
// Ranks are literal unsigned-byte facts, not computed by the implementation's
// text comparator or sort. The final two labels cross 16KiB byte-table chunks.
label dictionary[]{
  {high,1,8,0},{binary,3,2,1},{utf8,2,7,2},{nul,2,0,3},{a,1,1,0},
  {middle,1,6,1},{long_prefix,sizeof(long_prefix),4,2},
  {long_extension,sizeof(long_extension),5,3},{aa,2,3,0}
};
const char* generated_names[]{"<>","<>#1","<>#2","<>#3","<>#4","<>#5",
  "<>#6","<>#7","<>#8","<>#9","<>#10","<>#11"};
label generated_labels[12]{};
const uint8_t short_names[]{'e','d','c','b','a'};
label short_labels[5]{};
uint32_t bits(float value) { uint32_t result{}; memcpy(&result,&value,4); return result; }
uint64_t position(const label* names,size_t count,size_t logical) {
  uint64_t result{};
  for (size_t i=0;i<count;++i) result+=names[i].rank<names[logical].rank;
  return result;
}
bool text(const graph& g,text_ref actual,const label& wanted) {
  if (actual.size!=wanted.size || actual.offset>g.strings.size() || actual.size>g.strings.size()-actual.offset) return false;
  for (size_t i=0;i<wanted.size;++i) if (g.strings[actual.offset+i]!=wanted.bytes[i]) return false;
  return true;
}
uint64_t group_mask(bool alternate) { return alternate?5:3; }
uint64_t runtime(uint64_t logical,uint64_t count,bool permuted) { return permuted?count-1-logical:logical; }
struct link { uint64_t parent{},child{},clade{}; int32_t from{},to{}; };

// A grouped tree has C at its root and G at its two-leaf child. The second
// topology changes that child's taxa from {0,1} to {0,2}. Runtime node indices,
// edge storage order AND sibling clades really change, including a nonzero UA.
bool fixture(graph& g,const load_options& options,error& err,const label* names,size_t count,
             bool grouped=false,bool alternate=false,bool permuted=false,bool generated=false) {
  if (!count || count>12 || (grouped && count<3)) return false;
  const uint64_t offset=grouped?3:2,nodes=offset+count,edge_count=nodes-1;
  link links[16]{}; uint64_t used{};
  auto add=[&](uint64_t p,uint64_t c,uint64_t clade,int32_t from,int32_t to) {
    links[used++]={p,c,clade,from,to};
  };
  add(0,1,0,0,1);
  if (grouped) add(1,2,0,1,2);
  uint64_t outside=grouped?1:0,inside{};
  for (size_t i=0;i<count;++i) {
    const bool member=grouped && (group_mask(alternate)&(uint64_t{1}<<i));
    add(member?2:1,offset+i,member?inside++:outside++,member?2:1,names[i].base);
  }
  uint64_t changes{},strings=1;
  for (uint64_t i=0;i<used;++i) changes+=links[i].from!=links[i].to;
  if (!generated) for (size_t i=0;i<count;++i) strings+=names[i].size;
  if (used!=edge_count || !g.initialize({.nodes=nodes,.edges=edge_count,.mutations=changes,.alleles=changes,
      .strings=strings,.samples=generated?0:uint64_t(count)},options,err)) return false;
  g.reference_sequence={0,1}; g.strings[0]='A'; uint64_t cursor=1;
  for (uint64_t i=0;i<nodes;++i) g.nodes[runtime(i,nodes,permuted)].source_id=permuted?-300-int64_t(i*19):100+int64_t(i*7);
  for (size_t i=0;i<count && !generated;++i) {
    auto& n=g.nodes[runtime(offset+i,nodes,permuted)]; n.compat_sample_present=true;
    n.compat_sample={cursor,names[i].size}; n.samples_begin=i; n.sample_count=1; g.samples[i]=n.compat_sample;
    for (size_t j=0;j<names[i].size;++j) g.strings[cursor++]=names[i].bytes[j];
  }
  uint64_t written{};
  for (uint64_t i=0;i<used;++i) {
    auto e=links[permuted?used-1-i:i];
    if (permuted && e.parent) {
      const auto degree=e.parent==2?uint64_t{2}:uint64_t(count)-(grouped?1:0);
      e.clade=degree-1-e.clade;
    }
    auto& out=g.edges[i]; out={.source_id=permuted?-500-int64_t(i*13):800+int64_t(i*11),
      .parent=runtime(e.parent,nodes,permuted),.child=runtime(e.child,nodes,permuted),.clade=e.clade,
      .mutation_begin=written,.weight=0.5f};
    if (e.from!=e.to) {
      g.mutations[written]={.position=1,.parent=e.from,.alleles_begin=written,.allele_count=1};
      g.alleles[written++]=e.to; out.mutation_count=1;
    }
  }
  return cursor==strings && written==changes && finalize_graph(g,options,err);
}

uint64_t passes(size_t count) {
  uint64_t result{}; if (count>1) for (auto value=count-1;value;value>>=1) ++result; return result;
}
void sort_work(const merge_metrics& metrics,size_t count) {
  const auto p=passes(count),copyback=p%2?uint64_t(count):0;
  CHECK(metrics.add_rank_sort_calls==1 && metrics.add_rank_sort_failures==0 && metrics.add_rank_sort_passes==p);
  CHECK(metrics.add_rank_sort_primary_writes==(p/2)*count+copyback &&
    metrics.add_rank_sort_auxiliary_writes==((p+1)/2)*count && metrics.add_rank_sort_copyback_writes==copyback);
  CHECK(metrics.add_rank_sort_workspace_bytes==(count>1?count*sizeof(uint64_t):0));
  CHECK(count>1?metrics.add_rank_sort_comparisons>=count-1 && metrics.add_rank_sort_comparisons<=count*p:
    metrics.add_rank_sort_comparisons==0);
}
void same_sort(const merge_metrics& a,const merge_metrics& b) {
#define SAME(field) CHECK(a.field==b.field)
  SAME(add_rank_sort_calls); SAME(add_rank_sort_failures); SAME(add_rank_sort_passes); SAME(add_rank_sort_comparisons);
  SAME(add_rank_sort_primary_writes); SAME(add_rank_sort_auxiliary_writes); SAME(add_rank_sort_copyback_writes);
  SAME(add_rank_sort_workspace_bytes);
#undef SAME
}
uint64_t first_rank(uint64_t mask,const label* names,size_t count) {
  uint64_t result=__UINT64_MAX__;
  for (size_t i=0;i<count;++i) if (mask&(uint64_t{1}<<i)) {
    const auto rank=position(names,count,i); if (rank<result) result=rank;
  }
  return result;
}

// Public output verifies BOTH directions of the private rank mapping: each
// explicitly ranked name owns its expected leaf suffix position and genotype,
// while independently specified clades still contain the correct named taxa.
void science(const graph& g,const label* names,size_t count,memory_budget& oracle,error& err,
             bool grouped=false,bool combined=false) {
  const uint64_t inners=grouped?(combined?4:2):1,all=(uint64_t{1}<<count)-1;
  CHECK(g.finalized && g.root==0 && g.nodes.size()==1+inners+count);
  CHECK(g.edges.size()==(grouped?count+2:count+1)*(combined?2:1));
  if (g.nodes.size()>32) return;
  buffer<genome_entry> flat{oracle,true}; uint64_t masks[32]{},roles[32]{}; int32_t states[32]{};
  uint64_t seen[5]{};
  for (size_t logical=0;logical<count;++logical) {
    const auto id=1+inners+position(names,count,logical); CHECK(id<g.nodes.size());
    if (id>=g.nodes.size()) continue;
    const auto& n=g.nodes[id]; CHECK(n.kind==node_kind::leaf && n.sample_count==1 && n.compat_sample_present);
    CHECK(text(g,n.compat_sample,names[logical]) && text(g,g.samples[n.samples_begin],names[logical]));
    CHECK(materialize_genome(g,id,flat,err));
    CHECK(names[logical].base?flat.size()==1 && flat[0].position==1 && flat[0].base==names[logical].base:flat.empty());
    masks[id]=uint64_t{1}<<logical; roles[id]=5+logical; states[id]=names[logical].base;
  }
  for (uint64_t ti=g.topological.size();ti-- >0;) {
    const auto id=g.topological[ti]; const auto& n=g.nodes[id];
    if (n.kind==node_kind::leaf) { CHECK(id>=1+inners && !n.outgoing_count); continue; }
    CHECK(id<1+inners && materialize_genome(g,id,flat,err));
    states[id]=flat.empty()?0:flat[0].base;
    CHECK(n.kind==node_kind::ua?flat.empty():flat.size()==1 && flat[0].position==1);
    uint64_t partition[16]{},distinct{},last=__UINT64_MAX__,part{};
    for (uint64_t j=0;j<n.outgoing_count;++j) {
      const auto& e=g.edges[g.outgoing[n.outgoing_begin+j]]; masks[id]|=masks[e.child];
      if (e.clade!=last) { CHECK(e.clade==distinct); last=e.clade; part=masks[e.child]; partition[distinct++]=part; }
      else CHECK(part==masks[e.child]);
    }
    uint64_t covered{};
    for (uint64_t i=0;i<distinct;++i) {
      CHECK(!(covered&partition[i])); covered|=partition[i];
      if (i) CHECK(first_rank(partition[i-1],names,count)<first_rank(partition[i],names,count));
    }
    CHECK(covered==masks[id]);
    if (n.kind==node_kind::ua) { roles[id]=0; CHECK(id==g.root && masks[id]==all && distinct==1); }
    else if (!grouped) { roles[id]=1; CHECK(states[id]==1 && masks[id]==all && distinct==count); }
    else if (states[id]==2) {
      roles[id]=masks[id]==group_mask(false)?2:4;
      CHECK(masks[id]==group_mask(false) || (combined && masks[id]==group_mask(true)));
      CHECK(distinct==2);
    } else {
      CHECK(states[id]==1 && masks[id]==all && distinct==count-1);
      uint64_t grouped_mask{};
      for (uint64_t i=0;i<distinct;++i) if ((partition[i]&(partition[i]-1))!=0) { CHECK(!grouped_mask); grouped_mask=partition[i]; }
      roles[id]=grouped_mask==group_mask(false)?1:3;
      CHECK(grouped_mask==group_mask(false) || (combined && grouped_mask==group_mask(true)));
    }
    CHECK(roles[id]<5); if (roles[id]<5) ++seen[roles[id]];
  }
  CHECK(seen[0]==1 && seen[1]==1 && seen[2]==uint64_t(grouped) && seen[3]==uint64_t(combined) && seen[4]==uint64_t(combined));
  for (uint64_t i=0;i<g.edges.size();++i) {
    const auto& e=g.edges[i]; const auto p=roles[e.parent],c=roles[e.child]; bool allowed{};
    if (p==0) allowed=c==1 || (combined && c==3);
    else if (!grouped) allowed=p==1 && c>=5;
    else if (p==1 || p==3) allowed=c==p+1 || (c>=5 && !(group_mask(p==3)&masks[e.child]));
    else if (p==2 || p==4) allowed=c>=5 && (group_mask(p==4)&masks[e.child]);
    CHECK(allowed && bits(e.weight)==bits(0.5f));
    CHECK(e.mutation_count==uint64_t(states[e.parent]!=states[e.child]));
    if (e.mutation_count) {
      const auto& m=g.mutations[e.mutation_begin]; CHECK(m.position==1 && m.parent==states[e.parent] && m.allele_count==1);
      CHECK(g.alleles[m.alleles_begin]==states[e.child]);
    }
  }
  CHECK(validate_semantics(g,{.memory=&oracle},err) && validate_semantics_dense(g,{.memory=&oracle},err));
}
bool same_files(FILE* a,FILE* b) {
  if (!a || !b || fseek(a,0,SEEK_SET) || fseek(b,0,SEEK_SET)) return false;
  for (;;) { const int x=fgetc(a),y=fgetc(b); if (x!=y) return false; if (x==EOF) return !ferror(a)&&!ferror(b); }
}
bool same_output(const graph& a,const graph& b,error& err) {
  FILE* x=tmpfile(); FILE* y=tmpfile();
  bool equal=x && y && dump_graph(a,fileno(x),err) && dump_graph(b,fileno(y),err) && same_files(x,y);
  if (x) fclose(x); if (y) fclose(y);
  char directory[]="/tmp/ogi-phylo-rank-order-XXXXXX"; if (!mkdtemp(directory)) return false;
  char first[128],second[128]; snprintf(first,sizeof(first),"%s/a.pb",directory); snprintf(second,sizeof(second),"%s/b.pb",directory);
  memory_budget writer{uint64_t{2}<<20}; equal=equal && save_native(a,first,writer,err) && save_native(b,second,writer,err);
  x=equal?fopen(first,"rb"):nullptr; y=equal?fopen(second,"rb"):nullptr;
  equal=equal && same_files(x,y); if (x) fclose(x); if (y) fclose(y);
  unlink(first); unlink(second); return !rmdir(directory) && equal && !writer.current();
}

void matrix(storage_backend input_pool,storage_backend owner_pool,genome_mode input_mode,genome_mode owner_mode,bool collisions) {
  memory_budget source_memory{uint64_t{32}<<20},owner_memory{uint64_t{64}<<20},output_memory{uint64_t{64}<<20},oracle{uint64_t{16}<<20}; error err{};
  const load_options input{.memory=&source_memory,.storage=input_pool,.genomes=input_mode,.force_hash_collisions=collisions};
  const load_options owned{.memory=&owner_memory,.storage=owner_pool,.genomes=owner_mode,.force_hash_collisions=collisions};
  const load_options output{.memory=&output_memory,.storage=owner_pool,.genomes=owner_mode};
  {
    graph initial{},saved{},opposite{};
    {
      merge_dag forward{},reverse{}; CHECK(forward.initialize(owned,err) && reverse.initialize(owned,err));
      {
        graph a{},b{}; CHECK(fixture(a,input,err,dictionary,9,true) && fixture(b,input,err,dictionary,9,true,true,true));
        CHECK(a.root!=b.root && b.root!=0 && a.nodes[0].kind!=b.nodes[0].kind);
        const auto bytes=source_memory.current(),allocations=source_memory.allocation_count(),copies=source_memory.tracked_copy_bytes();
        CHECK(forward.add(a,err)); sort_work(forward.metrics,9); CHECK(forward.metrics.add_rank_builds==1);
        CHECK(forward.snapshot(initial,output,err)); science(initial,dictionary,9,oracle,err,true);
        const merge_node* stable_nodes[16]{}; const merge_edge* stable_edges[16]{}; merge_node original[16]{};
        const auto old_nodes=forward.node_count(),old_edges=forward.edge_count();
        for (uint64_t i=0;i<old_nodes;++i) { stable_nodes[i]=&forward.node_at(i); original[i]=*stable_nodes[i]; }
        for (uint64_t i=0;i<old_edges;++i) stable_edges[i]=&forward.edge_at(i);
        const auto before=forward.metrics;
        CHECK(forward.add(b,err) && forward.add(a,err)); same_sort(forward.metrics,before);
        CHECK(forward.metrics.add_rank_builds==1 && forward.metrics.add_rank_reuses==2);
        for (uint64_t i=0;i<old_nodes;++i) {
          const auto& n=forward.node_at(i); const auto& old=original[i];
          CHECK(&n==stable_nodes[i] && n.genome==old.genome && n.partition==old.partition && n.sample==old.sample && n.leaves==old.leaves && n.kind==old.kind);
        }
        for (uint64_t i=0;i<old_edges;++i) CHECK(&forward.edge_at(i)==stable_edges[i]);
        for (uint64_t i=0;i<forward.node_count();++i) if (forward.node_at(i).kind==node_kind::leaf) CHECK(forward.node_at(i).source_count==3);
        CHECK(reverse.add(b,err) && reverse.add(a,err) && reverse.add(a,err)); sort_work(reverse.metrics,9);
        CHECK(source_memory.current()==bytes && source_memory.allocation_count()==allocations && source_memory.tracked_copy_bytes()==copies);
      }
      CHECK(source_memory.current()==0 && owner_memory.scratch_current()==0);
      CHECK(forward.snapshot(saved,output,err));
      auto other_output=output; other_output.genomes=owner_mode==genome_mode::copied?genome_mode::shared:genome_mode::copied;
      CHECK(reverse.snapshot(opposite,other_output,err));
      science(saved,dictionary,9,oracle,err,true,true); science(opposite,dictionary,9,oracle,err,true,true);
      CHECK(same_output(saved,opposite,err)); science(initial,dictionary,9,oracle,err,true);
    }
    CHECK(owner_memory.current()==0); science(saved,dictionary,9,oracle,err,true,true);
    science(initial,dictionary,9,oracle,err,true); CHECK(same_output(saved,opposite,err));
  }
  CHECK(source_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

void small(storage_backend pool,genome_mode mode,size_t count,bool generated=false) {
  memory_budget memory{uint64_t{32}<<20},output_memory{uint64_t{32}<<20},oracle{uint64_t{8}<<20}; error err{};
  const auto* names=generated?generated_labels:dictionary;
  {
    graph saved{},reversed{};
    {
      const load_options options{.memory=&memory,.storage=pool,.genomes=mode,.force_hash_collisions=true}; graph source{},permuted{};
      CHECK(fixture(source,options,err,names,count,false,false,false,generated) &&
        fixture(permuted,options,err,names,count,false,false,true,generated));
      merge_dag first{},second{}; CHECK(first.initialize(options,err) && second.initialize(options,err));
      CHECK(first.add(source,err)); sort_work(first.metrics,count);
      const auto before=first.metrics; CHECK(first.add(permuted,err)); same_sort(first.metrics,before);
      CHECK(second.add(permuted,err) && second.add(source,err)); sort_work(second.metrics,count);
      const load_options output{.memory=&output_memory,.storage=pool,.genomes=mode};
      CHECK(first.snapshot(saved,output,err) && second.snapshot(reversed,output,err));
      science(saved,names,count,oracle,err); CHECK(same_output(saved,reversed,err));
      CHECK(first.metrics.add_generated_names==(generated?count*2:0) && memory.scratch_current()==0);
    }
    CHECK(memory.current()==0); science(saved,names,count,oracle,err); CHECK(same_output(saved,reversed,err));
  }
  CHECK(memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

bool alias_fixture(graph& g,const load_options& options,error& err,bool permuted) {
  if (!g.initialize({.nodes=5,.edges=4,.mutations=4,.alleles=4,.strings=2,.samples=2},options,err)) return false;
  g.reference_sequence={0,1}; g.strings[0]='A'; g.strings[1]=0xff;
  for (uint64_t i=0;i<2;++i) {
    auto& n=g.nodes[runtime(3+i,5,permuted)]; n.compat_sample_present=true; n.compat_sample={1,1};
    n.sample_count=1; n.samples_begin=i; g.samples[i]=n.compat_sample;
  }
  const link links[]{{0,1,0,0,1},{0,2,0,0,2},{1,3,0,1,0},{2,4,0,2,0}};
  for (uint64_t i=0;i<4;++i) {
    const auto e=links[permuted?3-i:i];
    g.edges[i]={.parent=runtime(e.parent,5,permuted),.child=runtime(e.child,5,permuted),.mutation_begin=i,.mutation_count=1,.weight=0.5f};
    g.mutations[i]={.position=1,.parent=e.from,.alleles_begin=i,.allele_count=1}; g.alleles[i]=e.to;
  }
  return finalize_graph(g,options,err);
}
void aliases(storage_backend pool,genome_mode mode) {
  memory_budget memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    graph saved{},reverse_output{};
    {
      load_options options{.memory=&memory,.storage=pool,.genomes=mode,.force_hash_collisions=true}; graph a{},b{};
      CHECK(alias_fixture(a,options,err,false) && alias_fixture(b,options,err,true)); merge_dag first{},reverse{};
      CHECK(first.initialize(options,err) && reverse.initialize(options,err) && first.add(a,err)); sort_work(first.metrics,1);
      CHECK(first.metrics.add_samples==2 && first.metrics.unique_strings==1 && first.metrics.add_leaf_reuse_hits==1);
      const auto before=first.metrics; CHECK(first.add(b,err)); same_sort(first.metrics,before);
      CHECK(reverse.add(b,err) && reverse.add(a,err)); sort_work(reverse.metrics,1);
      load_options output{.memory=&output_memory,.storage=pool,.genomes=mode};
      CHECK(first.snapshot(saved,output,err) && reverse.snapshot(reverse_output,output,err));
      CHECK(saved.nodes.size()==4 && saved.nodes[3].kind==node_kind::leaf && text(saved,saved.nodes[3].compat_sample,dictionary[0]));
      for (uint64_t i=0;i<first.node_count();++i) if (first.node_at(i).kind==node_kind::leaf) CHECK(first.node_at(i).source_count==4);
      CHECK(validate_semantics(saved,{.memory=&oracle},err) && validate_semantics_dense(saved,{.memory=&oracle},err));
      CHECK(same_output(saved,reverse_output,err) && memory.scratch_current()==0);
    }
    CHECK(memory.current()==0 && same_output(saved,reverse_output,err));
    CHECK(validate_semantics(saved,{.memory=&oracle},err));
  }
  CHECK(memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}

void guard(merge_dag& owner,const graph& source,const load_options& output,error& err) {
  CHECK(!owner.usable()); const auto before=owner.metrics;
  CHECK(!owner.add(source,err) && err.code==errc::invalid_graph); same_sort(owner.metrics,before);
  CHECK(owner.metrics.add_ranks_ns==before.add_ranks_ns && owner.metrics.add_rank_builds==before.add_rank_builds &&
    owner.metrics.add_rank_reuses==before.add_rank_reuses && owner.metrics.add_ns==before.add_ns && owner.metrics.graphs_added==before.graphs_added);
  graph rejected{}; CHECK(!owner.snapshot(rejected,output,err));
}
struct probe_result { bool initialized{},okay{}; errc code{}; merge_metrics metrics{}; uint64_t peak{},allocations{},copies{}; };
probe_result probe(const graph& source,storage_backend pool,genome_mode mode,uint64_t cap) {
  memory_budget memory{cap}; error err{}; probe_result result{};
  {
    merge_dag owner{}; result.initialized=owner.initialize({.memory=&memory,.storage=pool,.genomes=mode},err);
    result.okay=result.initialized && owner.add(source,err); result.code=err.code; result.metrics=owner.metrics;
    result.peak=memory.peak(); result.allocations=memory.allocation_count(); result.copies=memory.tracked_copy_bytes();
    CHECK(memory.scratch_current()==0);
  }
  CHECK(memory.current()==0); return result;
}
void failures_and_budgets(storage_backend pool,genome_mode mode) {
  memory_budget source_memory{uint64_t{16}<<20},owner_memory{uint64_t{32}<<20},output_memory{uint64_t{16}<<20},oracle{uint64_t{8}<<20}; error err{};
  {
    graph source{},different{}; const load_options input{.memory=&source_memory,.genomes=mode};
    CHECK(fixture(source,input,err,short_labels,5)); label changed[5]{};
    for (size_t i=0;i<5;++i) changed[i]=short_labels[i]; const uint8_t extra[]{'x'}; changed[0].bytes=extra;
    CHECK(fixture(different,input,err,changed,5));
    const auto complete=probe(source,pool,mode,uint64_t{32}<<20); CHECK(complete.okay); sort_work(complete.metrics,5);
    const auto exact=probe(source,pool,mode,complete.peak),shorter=probe(source,pool,mode,complete.peak-1);
    CHECK(exact.okay && exact.peak==complete.peak && exact.allocations==complete.allocations && exact.copies==complete.copies);
    CHECK(!shorter.okay && shorter.code==errc::resource_limit);
    // Find the actual current-geometry admission boundary for the sorter. This
    // is not a historical-budget or baseline allocation-parity assertion.
    uint64_t lo=0,hi=complete.peak;
    while (lo<hi) {
      const auto middle=lo+(hi-lo)/2; const auto attempted=probe(source,pool,mode,middle);
      if (attempted.metrics.add_rank_sort_calls) hi=middle; else lo=middle+1;
    }
    CHECK(lo>0); const auto before_helper=probe(source,pool,mode,lo-1);
    CHECK(before_helper.initialized && !before_helper.okay && before_helper.code==errc::resource_limit && before_helper.metrics.add_rank_builds==1);
    same_sort(before_helper.metrics,{}); CHECK(before_helper.metrics.add_canonical_nodes==0);
    const load_options output{.memory=&output_memory,.storage=pool,.genomes=mode};
    {
      memory_budget tight{lo-1}; merge_dag owner{};
      CHECK(owner.initialize({.memory=&tight,.storage=pool,.genomes=mode},err) && !owner.add(source,err));
      guard(owner,source,output,err); CHECK(tight.scratch_current()==0);
    }
    {
      merge_dag owner{}; CHECK(owner.initialize({.memory=&owner_memory,.storage=pool,.genomes=mode,.max_nodes=1},err));
      CHECK(!owner.add(source,err) && err.code==errc::resource_limit); sort_work(owner.metrics,5);
      CHECK(owner.metrics.add_canonical_nodes>0 && owner.metrics.add_successes==0 && owner.metrics.add_ns==0 && owner.metrics.graphs_added==0);
      guard(owner,source,output,err); CHECK(owner_memory.scratch_current()==0);
    }
    CHECK(owner_memory.current()==0); graph previous{};
    {
      merge_dag owner{}; CHECK(owner.initialize({.memory=&owner_memory,.storage=pool,.genomes=mode},err) && owner.add(source,err));
      CHECK(owner.snapshot(previous,output,err)); const auto before=owner.metrics;
      CHECK(!owner.add(different,err) && err.code==errc::unsupported); same_sort(owner.metrics,before);
      CHECK(owner.metrics.add_rank_reuses==before.add_rank_reuses+1 && owner.metrics.add_ns==before.add_ns && owner.metrics.graphs_added==before.graphs_added);
      guard(owner,source,output,err); CHECK(owner_memory.scratch_current()==0); science(previous,short_labels,5,oracle,err);
    }
    CHECK(owner_memory.current()==0); science(previous,short_labels,5,oracle,err);
    {
      merge_dag fresh{}; CHECK(fresh.initialize({.memory=&owner_memory,.storage=pool,.genomes=mode},err) && fresh.add(source,err));
      sort_work(fresh.metrics,5); graph result{}; CHECK(fresh.snapshot(result,output,err));
      science(result,short_labels,5,oracle,err); CHECK(same_output(previous,result,err));
    }
  }
  CHECK(source_memory.current()==0 && owner_memory.current()==0 && output_memory.current()==0 && oracle.current()==0);
}
}  // namespace

int main() {
  for (size_t i=0;i<sizeof(long_prefix);++i) long_prefix[i]=long_extension[i]='p';
  long_extension[sizeof(long_prefix)]=0xff;
  for (size_t i=0;i<12;++i) generated_labels[i]={reinterpret_cast<const uint8_t*>(generated_names[i]),strlen(generated_names[i]),
    unsigned(i<2?i:i>=10?i-8:i+2),0};
  for (size_t i=0;i<5;++i) short_labels[i]={short_names+i,1,unsigned(4-i),0};
  for (auto ip:pools) for (auto op:pools) for (auto im:modes) for (auto om:modes) for (unsigned collision=0;collision<2;++collision)
    matrix(ip,op,im,om,collision!=0);
  constexpr size_t counts[]{1,2,3,5,8,9};
  for (auto pool:pools) for (auto mode:modes) {
    for (auto count:counts) small(pool,mode,count);
    small(pool,mode,12,true); aliases(pool,mode); failures_and_budgets(pool,mode);
  }
  if (!failures) printf("independent lexical rank-order integration regressions passed\n");
  return failures?1:0;
}
