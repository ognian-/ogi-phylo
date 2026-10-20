#include "fitch_fixture.hpp"

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line) {
  if(!value) { printf("owned Fitch stream assertion failed at %d\n",line); ++failures; }
}
#define CHECK(value) check(bool(value),__LINE__)
constexpr uint64_t roomy=uint64_t{32}<<20,sites=37;
constexpr fitch_genome_access policies[]{fitch_genome_access::point,fitch_genome_access::stream};
constexpr fitch_options legacy{1,2,3};
static_assert(legacy.genome_access==fitch_genome_access::point);

// The native query never supplies this dense test-only state. Derive a fresh
// traversal from edges and solve all reference positions, not its active list,
// projected cursors, support-mask kernel or reference-only UA assumption.
struct dense_result { int32_t assigned[16*sites]{}; uint64_t nodes{},positions{},score{},ua{}; };
bool dense_oracle(const graph& source,dense_result& result) {
  if(source.nodes.size()>16||source.reference_sequence.size>sites)return false;
  result={}; result.nodes=source.nodes.size(); result.positions=source.reference_sequence.size;
  uint64_t order[16]{},parents[16]{},count=1;order[0]=source.root;parents[source.root]=source.root;
  for(uint64_t at=0;at<count;++at) {
    const auto id=order[at];
    for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==id) {
      if(count==16)return false;const auto child=source.edges[e].child;order[count++]=child;parents[child]=id;
    }
  }
  if(count!=result.nodes)return false;
  uint64_t costs[16*4]{};uint8_t masks[16]{};
  for(uint64_t p=0;p<result.positions;++p) {
    for(uint64_t at=count;at-- >0;) {
      const auto id=order[at];uint64_t minimum=__UINT64_MAX__;uint8_t mask{};
      for(int32_t b=0;b<4;++b) {
        uint64_t value{};
        if(id!=source.root&&source.nodes[id].kind==node_kind::leaf)
          value=fitch_test::base(source,id,int32_t(p+1))==b?0:1000000000;
        else for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==id) {
          const auto child=source.edges[e].child;uint64_t best=__UINT64_MAX__;
          for(int32_t other=0;other<4;++other) {
            const auto candidate=costs[child*4+uint64_t(other)]+uint64_t(b!=other);if(candidate<best)best=candidate;
          }
          value+=best;
        }
        costs[id*4+uint64_t(b)]=value;
        if(value<minimum) {minimum=value;mask=uint8_t(1u<<b);}else if(value==minimum)mask|=uint8_t(1u<<b);
      }
      masks[id]=mask;
    }
    const auto fixed=fitch_test::base(source,source.root,int32_t(p+1));
    result.score+=costs[source.root*4+uint64_t(fixed)];
    for(uint64_t at=0;at<count;++at) {
      const auto id=order[at];int32_t chosen=fixed;
      if(id!=source.root) {
        chosen=result.assigned[parents[id]*result.positions+p];
        if(!(masks[id]&(1u<<chosen))) {chosen=0;while(!(masks[id]&(1u<<chosen)))++chosen;}
      }
      result.assigned[id*result.positions+p]=chosen;
      if(id!=source.root&&parents[id]==source.root)
        result.ua+=uint64_t(chosen!=result.assigned[source.root*result.positions+p]);
    }
  }
  return true;
}
bool exact_output(const graph& source,const graph& output,const dense_result& expected) {
  if(!fitch_test::payload(source,output)||source.strings.size()!=output.strings.size())return false;
  for(uint64_t i=0;i<source.strings.size();++i)if(source.strings[i]!=output.strings[i])return false;
  for(uint64_t n=0;n<expected.nodes;++n)for(uint64_t p=0;p<expected.positions;++p)
    if(fitch_test::base(output,n,int32_t(p+1))!=expected.assigned[n*expected.positions+p])return false;
  uint64_t changes{};
  for(uint64_t e=0;e<output.edges.size();++e) {
    const auto& edge=output.edges[e];if(edge.mutation_begin!=changes)return false;uint64_t emitted{};
    for(uint64_t p=0;p<expected.positions;++p) {
      const auto a=expected.assigned[edge.parent*expected.positions+p],b=expected.assigned[edge.child*expected.positions+p];
      if(a==b)continue;if(emitted>=edge.mutation_count||changes>=output.mutations.size())return false;
      const auto& m=output.mutations[changes];
      if(m.position!=int32_t(p+1)||m.parent!=a||!m.has_reference||
         m.reference!=fitch_test::reference(output.strings[output.reference_sequence.offset+p])||
         m.allele_count!=1||m.alleles_begin!=changes||m.chromosome.size||output.alleles[changes]!=b)return false;
      ++changes;++emitted;
    }
    if(emitted!=edge.mutation_count)return false;
  }
  return changes==expected.score&&output.mutations.size()==changes&&output.alleles.size()==changes;
}

struct budget_stamp {
  uint64_t current,peak,scratch,scratch_peak,allocations,copies;
  explicit budget_stamp(const memory_budget& m):current{m.current()},peak{m.peak()},scratch{m.scratch_current()},
    scratch_peak{m.scratch_peak()},allocations{m.allocation_count()},copies{m.tracked_copy_bytes()}{}
  bool unchanged(const memory_budget& m)const {
    return current==m.current()&&peak==m.peak()&&scratch==m.scratch_current()&&scratch_peak==m.scratch_peak()&&
      allocations==m.allocation_count()&&copies==m.tracked_copy_bytes();
  }
};
// Record bytes alone do not prove the persistent genome store was untouched.
// Save and compare every actual sparse entry as well, under an unrelated host
// test allocation. Queries must not charge either borrowed graph's budget.
struct frozen_graph {
  fitch_test::frozen records;budget_stamp memory;graph_metrics pool;
  genome_entry* entries{};uint64_t offsets[17]{},nodes{};const node* first{};const edge* first_edge{};
  explicit frozen_graph(const graph& g):records{g},memory{*g.memory},pool{g.pool.metrics},nodes{g.nodes.size()},
    first{g.nodes.size()?&g.nodes[0]:nullptr},first_edge{g.edges.size()?&g.edges[0]:nullptr} {
    CHECK(nodes<=16);if(nodes>16)return;
    for(uint64_t n=0;n<nodes;++n)offsets[n+1]=offsets[n]+g.nodes[n].genome.count;
    entries=static_cast<genome_entry*>(malloc(size_t((offsets[nodes]+1)*sizeof(genome_entry))));CHECK(entries);
    if(!entries)return;
    for(uint64_t n=0;n<nodes;++n) {auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry value{};auto at=offsets[n];
      while(g.genome_storage.next(cursor,value)) {CHECK(at<offsets[n+1]);if(at<offsets[n+1])entries[at++]=value;}CHECK(at==offsets[n+1]);}
  }
  ~frozen_graph(){free(entries);}
  bool unchanged(const graph& g)const {
    if(!entries||nodes!=g.nodes.size()||!records.unchanged(g)||!memory.unchanged(*g.memory)||
      memcmp(&pool,&g.pool.metrics,sizeof(pool))||first!=(g.nodes.size()?&g.nodes[0]:nullptr)||
      first_edge!=(g.edges.size()?&g.edges[0]:nullptr))return false;
    for(uint64_t n=0;n<nodes;++n) {auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry value{};auto at=offsets[n];
      while(g.genome_storage.next(cursor,value)) {
        if(at==offsets[n+1]||entries[at].position!=value.position||entries[at].base!=value.base)return false;++at;
      }
      if(at!=offsets[n+1])return false;
    }
    return true;
  }
};

uint64_t runtime(uint64_t id,uint64_t count,bool reordered){return reordered?(id*5+3)%count:id;}
int32_t projected(uint64_t position){return fitch_test::reference(uint8_t("aCgTNx"[(position-1)%6]));}
uint64_t shape_nodes(unsigned shape){return shape==1?8:shape==2?7:shape==3?1:6;}
uint64_t parent(unsigned shape,uint64_t child) {
  constexpr uint64_t binary[]{0,0,1,1,3,3,5,5};
  if(shape==1)return binary[child];if(shape==2)return child==1?0:child==2?1:2;return child==1?0:1;
}
int leaf_ordinal(unsigned shape,uint64_t id) {
  if(shape==1)return id==2?0:id==4?1:id==6?2:id==7?3:-1;
  if(shape==2)return id>=3?int(id-3):-1;if(shape==3)return -1;return id>=2?int(id-2):-1;
}
int32_t state(unsigned shape,uint64_t id,uint64_t position,bool boundary,bool zero,bool dense) {
  const auto ref=projected(position);if(zero)return ref;
  if(!id&&boundary&&(position==1||position==16||position==37))return (ref+2)%4;
  const auto leaf=leaf_ordinal(shape,id);
  if(leaf<0) {if(id&&position==9)return (ref+1)%4;return ref;}
  if(dense&&leaf<2)return (ref+1)%4;
  if(dense&&leaf==2&&position%3==0)return (ref+2)%4;
  if(!dense&&leaf<2&&(position==1||position==17||position==37))return (ref+1)%4;
  if(!dense&&leaf==2&&(position==2||position==16||position==31))return (ref+1)%4;
  return ref;
}
bool fixture(graph& g,const load_options& options,error& err,unsigned shape,bool boundary,bool zero,bool reordered,bool dense=false) {
  const auto count=shape_nodes(shape);uint64_t mutations{};
  for(uint64_t child=1;child<count;++child)for(uint64_t p=1;p<=sites;++p)
    mutations+=uint64_t(state(shape,parent(shape,child),p,boundary,zero,dense)!=state(shape,child,p,boundary,zero,dense));
  const uint64_t leaves=shape==3?0:4;
  if(!g.initialize({.nodes=count,.edges=count-1,.mutations=mutations,.alleles=mutations,.strings=sites+8,.samples=leaves,.annotations=1},options,err))return false;
  for(uint64_t p=1;p<=sites;++p)g.strings[p-1]=uint8_t("aCgTNx"[(p-1)%6]);
  for(uint64_t i=0;i<8;++i)g.strings[sites+i]=uint8_t(i%3?('a'+i):0);
  g.reference_sequence={0,sites};g.reference_id={sites+4,3};g.newick={sites+7,1};g.annotations[0]={sites+4,3};
  for(uint64_t n=0;n<count;++n) {auto& node=g.nodes[runtime(n,count,reordered)];node.source_id=-31+int64_t(n*7);node.label={sites+4,3};node.annotation_count=1;
    const auto leaf=leaf_ordinal(shape,n);if(leaf>=0) {g.samples[uint64_t(leaf)]={sites+uint64_t(leaf),1};node.samples_begin=uint64_t(leaf);node.sample_count=1;
      node.compat_sample_present=true;node.compat_sample=g.samples[uint64_t(leaf)];}}
  uint64_t at{};
  for(uint64_t child=1;child<count;++child) {
    const auto before=parent(shape,child),logical_edge=child-1;auto& edge=g.edges[reordered?count-2-logical_edge:logical_edge];
    uint64_t clade{};for(uint64_t other=1;other<child;++other)clade+=uint64_t(parent(shape,other)==before);
    edge={.source_id=int64_t(100+logical_edge),.parent=runtime(before,count,reordered),.child=runtime(child,count,reordered),
      .clade=clade,.mutation_begin=at,.weight=logical_edge?float(logical_edge+1):-0.0f};
    for(uint64_t p=1;p<=sites;++p) {
      const auto a=state(shape,before,p,boundary,zero,dense),b=state(shape,child,p,boundary,zero,dense);if(a==b)continue;
      g.mutations[at]={.position=int32_t(p),.parent=a,.reference=projected(p),.has_reference=true,.alleles_begin=at,.allele_count=1};
      g.alleles[at++]=b;++edge.mutation_count;
    }
  }
  memory_budget seed_memory{uint64_t{1}<<20};storage_pool seed_pool{};genome_store seed{};genome_handle root{};
  auto finalized=options;
  if(boundary&&!zero) {
    if(!seed_pool.initialize(seed_memory,options.storage,err)||!seed.initialize(seed_memory,seed_pool,options.genomes,err))return false;
    genome_entry entries[]{{1,state(shape,0,1,true,false,dense)},{16,state(shape,0,16,true,false,dense)},{37,state(shape,0,37,true,false,dense)}};
    if(!seed.from_entries(entries,3,root,err))return false;finalized.root_boundary={&seed,root};
  }
  return finalize_graph(g,finalized,err);
}
uint64_t leaf_count(const graph& g){uint64_t result{};for(uint64_t n=0;n<g.nodes.size();++n)result+=uint64_t(n!=g.root&&g.nodes[n].kind==node_kind::leaf);return result;}
uint64_t entry_count(const graph& g,bool leaves_only){uint64_t result{};for(uint64_t n=0;n<g.nodes.size();++n)
  if(!leaves_only||(n!=g.root&&g.nodes[n].kind==node_kind::leaf))result+=g.nodes[n].genome.count;return result;}
uint64_t branch_count(const graph& g,bool leaves_only){uint64_t result{};if(g.genome_storage.mode()!=genome_mode::shared)return 0;
  for(uint64_t n=0;n<g.nodes.size();++n)if((!leaves_only||(n!=g.root&&g.nodes[n].kind==node_kind::leaf))&&g.nodes[n].genome.count)
    result+=g.nodes[n].genome.count-1;return result;}
bool no_work(const genome_work& work){return !work.branch_visits&&!work.leaf_visits&&!work.shared_subtrees_skipped&&!work.shared_entries_skipped;}
void projection(const fitch_projection_metrics& m,const graph& graph,bool leaves_only,uint64_t passes,uint64_t active,fitch_genome_access access) {
  const auto count=leaves_only?leaf_count(graph):graph.nodes.size();CHECK(m.cells==count*passes*active);
  if(access==fitch_genome_access::point||!active) {
    CHECK(m.point_lookups==m.cells&&!m.cursor_initializations&&!m.cursor_advances&&!m.cursor_entries);
    CHECK(!m.cursor_record_bytes&&!m.cursor_capacity&&!m.cursor_workspace_bytes);
    if(!m.cells)CHECK(no_work(m.genome));return;
  }
  if(!count) {
    CHECK(!m.cells&&!m.point_lookups&&!m.cursor_initializations&&!m.cursor_advances&&!m.cursor_entries);
    CHECK(!m.cursor_capacity&&!m.cursor_workspace_bytes&&no_work(m.genome));return;
  }
  CHECK(!m.point_lookups&&m.cursor_initializations==passes*count);
  CHECK(m.cursor_entries==passes*entry_count(graph,leaves_only)&&m.cursor_advances==m.cursor_entries+m.cursor_initializations);
  CHECK(m.cursor_capacity==count&&m.cursor_record_bytes&&m.cursor_workspace_bytes==count*m.cursor_record_bytes);
  CHECK(m.genome.leaf_visits==m.cursor_entries&&m.genome.branch_visits==passes*branch_count(graph,leaves_only));
  CHECK(!m.genome.shared_subtrees_skipped&&!m.genome.shared_entries_skipped);
}
bool inclusive(const genome_work& whole,const genome_work& a,const genome_work& b={}) {
  return whole.branch_visits>=a.branch_visits+b.branch_visits&&whole.leaf_visits>=a.leaf_visits+b.leaf_visits&&
    whole.shared_subtrees_skipped>=a.shared_subtrees_skipped+b.shared_subtrees_skipped&&whole.shared_entries_skipped>=a.shared_entries_skipped+b.shared_entries_skipped;
}
bool same_work(const genome_work& a,const genome_work& b) {
  return a.branch_visits==b.branch_visits&&a.leaf_visits==b.leaf_visits&&
    a.shared_subtrees_skipped==b.shared_subtrees_skipped&&a.shared_entries_skipped==b.shared_entries_skipped;
}
genome_work outside_projection(const genome_work& whole,const genome_work& a,const genome_work& b={}) {
  auto subtract=[](uint64_t value,uint64_t first,uint64_t second) {
    CHECK(first<=value);if(first>value)return uint64_t{0};value-=first;
    CHECK(second<=value);return second<=value?value-second:uint64_t{0};
  };
  return {subtract(whole.branch_visits,a.branch_visits,b.branch_visits),subtract(whole.leaf_visits,a.leaf_visits,b.leaf_visits),
    subtract(whole.shared_subtrees_skipped,a.shared_subtrees_skipped,b.shared_subtrees_skipped),
    subtract(whole.shared_entries_skipped,a.shared_entries_skipped,b.shared_entries_skipped)};
}
void queries(const graph& source,tree_fitch& owner,const load_options& output_options,uint64_t active,const uint64_t* widths,size_t width_count) {
  dense_result expected{};CHECK(dense_oracle(source,expected));frozen_graph source_before{source};error err{};
  uint64_t source_score{},source_ua{};
  for(uint64_t e=0;e<source.edges.size();++e)for(uint64_t p=1;p<=source.reference_sequence.size;++p) {
    const auto& edge=source.edges[e];const auto changed=uint64_t(fitch_test::base(source,edge.parent,int32_t(p))!=fitch_test::base(source,edge.child,int32_t(p)));
    source_score+=changed;if(edge.parent==source.root)source_ua+=changed;
  }
  for(size_t wi=0;wi<width_count;++wi) {
    memory_budget point_memory{roomy},stream_memory{roomy};memory_budget* output_memory[]{&point_memory,&stream_memory};
    {graph outputs[2]{};genome_work reassignment_outside{};bool reassignment_seen{};
    for(unsigned pi=0;pi<2;++pi) {
      auto options=output_options;options.memory=output_memory[pi];fitch_metrics m{};
      fitch_options algorithm{.tile_sites=widths[wi],.max_active_sites=active,.max_node_site_work=source.nodes.size()*active,.genome_access=policies[pi]};
      const auto ok=owner.reassign(outputs[pi],options,algorithm,m,err);if(!ok)printf("reassign error %u: %s\n",unsigned(err.code),err.message);CHECK(ok);if(!ok)continue;
      CHECK(exact_output(source,outputs[pi],expected));CHECK(m.score==expected.score&&m.ua_score==expected.ua&&m.source_score==source_score&&m.source_ua_score==source_ua);
      const auto tile=active/widths[wi]+uint64_t(active%widths[wi]!=0);
      CHECK(m.active_sites==active&&m.nodes==source.nodes.size()&&m.edges==source.edges.size()&&m.leaves==leaf_count(source));
      CHECK(m.dp_passes==2&&m.tiles==2*tile&&m.node_site_cells==2*m.nodes*active&&m.edge_site_cells==2*m.edges*active&&m.leaf_lookups==2*m.leaves*active);
      CHECK(m.mutations==expected.score&&m.alleles==expected.score&&!output_memory[pi]->scratch_current());
      projection(m.leaf_projection,source,true,2,active,policies[pi]);CHECK(inclusive(m.genome,m.leaf_projection.genome));
      const auto outside=outside_projection(m.genome,m.leaf_projection.genome);
      if(reassignment_seen)CHECK(same_work(reassignment_outside,outside));else {reassignment_outside=outside;reassignment_seen=true;}
      CHECK(m.workspace_bytes>=m.leaf_projection.cursor_workspace_bytes);
      frozen_graph candidate_before{outputs[pi]};genome_work verification_outside{};bool verification_seen{};
      for(auto verify_access:policies) {
        memory_budget scratch{roomy};auto verify_options=options;verify_options.memory=&scratch;auto verify_algorithm=algorithm;verify_algorithm.genome_access=verify_access;
        fitch_validation_metrics v{};CHECK(owner.verify(outputs[pi],verify_options,verify_algorithm,err,&v));
        CHECK(v.score==expected.score&&v.ua_score==expected.ua&&v.active_sites==active&&v.nodes==m.nodes&&v.edges==m.edges&&v.leaves==m.leaves);
        CHECK(v.tiles==tile&&v.node_site_cells==m.nodes*active&&v.edge_site_cells==m.edges*active);
        projection(v.leaf_projection,source,true,1,active,verify_access);projection(v.candidate_projection,outputs[pi],false,1,active,verify_access);
        CHECK(inclusive(v.genome,v.leaf_projection.genome,v.candidate_projection.genome));
        // Exact same candidate/source: semantic checks, leaf equality and UA
        // reads are policy-independent. Subtraction catches counting a private
        // role twice in the inclusive total, not just missing role work.
        const auto remainder=outside_projection(v.genome,v.leaf_projection.genome,v.candidate_projection.genome);
        if(verification_seen)CHECK(same_work(verification_outside,remainder));else {verification_outside=remainder;verification_seen=true;}
        uint64_t projection_payload{};CHECK(checked_add(v.leaf_projection.cursor_workspace_bytes,v.candidate_projection.cursor_workspace_bytes,projection_payload));
        CHECK(v.workspace_bytes>=projection_payload);
        CHECK(!scratch.current()&&!scratch.scratch_current()&&candidate_before.unchanged(outputs[pi])&&source_before.unchanged(source));
      }
    }
    if(outputs[0].finalized&&outputs[1].finalized) {
      // Both must meet the same unique full-reference assignment, not merely
      // agree on a score, a fingerprint or a shared-kernel comparison.
      CHECK(exact_output(source,outputs[0],expected)&&exact_output(source,outputs[1],expected));
      CHECK(fitch_test::payload(outputs[0],outputs[1]));
    }
    }
    CHECK(!point_memory.current()&&!point_memory.scratch_current()&&!stream_memory.current()&&!stream_memory.scratch_current());
  }
  CHECK(source_before.unchanged(source));
}
void crossing() {
  constexpr uint64_t widths[]{1,4,16,__UINT64_MAX__};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(unsigned variant=0;variant<8;++variant) {
    memory_budget memory{roomy};load_options options{.memory=&memory,.storage=pool,.genomes=mode,.force_hash_collisions=bool(variant&1)};
    {graph source{};error err{};const auto shape=variant<2?0:variant==2?1:variant==3?2:variant>=6?3:0;
      const bool boundary=variant==1||variant==3||variant==7,zero=variant==4||variant==6,dense=variant==5;
      CHECK(fixture(source,options,err,unsigned(shape),boundary,zero,bool(variant&1),dense));if(!source.finalized)continue;
      auto initialize=options;if(boundary)initialize.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
      tree_fitch owner{};CHECK(owner.initialize(source,initialize,err));if(!owner.usable())continue;
      const uint64_t active=zero?0:shape==3?3:dense?sites:7;
      queries(source,owner,options,active,widths,sizeof(widths)/sizeof(*widths));
    }CHECK(!memory.current()&&!memory.scratch_current());
  }
  // Rich binary strings/17KB labels/aliases, all source/output backing pairs,
  // both genome modes, real hash collisions and nonzero runtime root.
  constexpr uint64_t rich_widths[]{1,__UINT64_MAX__};
  for(auto source_pool:fitch_test::pools)for(auto output_pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(bool reordered:fitch_test::booleans) {
    memory_budget memory{roomy};load_options options{.memory=&memory,.storage=source_pool,.genomes=mode,.force_hash_collisions=reordered};
    {graph source{};error err{};CHECK(fitch_test::fixture(source,options,err,reordered));tree_fitch owner{};CHECK(owner.initialize(source,options,err));
      auto output=options;output.storage=output_pool;output.genomes=mode==genome_mode::copied?genome_mode::shared:genome_mode::copied;
      if(owner.usable())queries(source,owner,output,6,rich_widths,sizeof(rich_widths)/sizeof(*rich_widths));
    }CHECK(!memory.current()&&!memory.scratch_current());
  }
}

// Construct policy corruptions independently with coherent endpoint records,
// so full semantic validation really succeeds before exact Fitch rejects them.
bool policy_fixture(graph& g,const load_options& options,error& err,bool assigned,int32_t extra=0,bool changed_leaf=false,bool zero=false) {
  const auto value=[&](uint64_t n,int32_t p) {
    if(!zero&&(p==2||p==17||p==31)) {if(n==1)return assigned?1:0;if(n==2)return changed_leaf&&p==17?3:1;if(n==3)return 2;}
    if(extra&&p==extra&&n==1)return 1;return 0;
  };
  uint64_t count{};for(uint64_t child=1;child<4;++child)for(int32_t p=1;p<=int32_t(sites);++p)count+=uint64_t(value(child==1?0:1,p)!=value(child,p));
  if(!g.initialize({.nodes=4,.edges=3,.mutations=count,.alleles=count,.strings=sites+1,.samples=2},options,err))return false;
  for(uint64_t p=0;p<sites;++p)g.strings[p]='A';g.strings[sites]='x';g.reference_sequence={0,sites};
  g.samples[0]=g.samples[1]={sites,1};for(uint64_t n=2;n<4;++n){g.nodes[n].samples_begin=n-2;g.nodes[n].sample_count=1;}
  uint64_t at{};for(uint64_t child=1;child<4;++child) {const auto before=child==1?0:1;auto& edge=g.edges[child-1];
    edge={.parent=uint64_t(before),.child=child,.clade=child==1?0:child-2,.mutation_begin=at};
    for(int32_t p=1;p<=int32_t(sites);++p) {const auto a=value(uint64_t(before),p),b=value(child,p);if(a==b)continue;
      g.mutations[at]={.position=p,.parent=a,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=b;++edge.mutation_count;}
  }
  return finalize_graph(g,options,err);
}
void rejected_unchanged(tree_fitch& owner,const graph& source,const graph& candidate,const load_options& base_options) {
  frozen_graph frozen_source{source},frozen_candidate{candidate};
  for(auto access:policies) {memory_budget scratch{roomy};auto options=base_options;options.memory=&scratch;
    error err{};fitch_validation_metrics v{};CHECK(!owner.verify(candidate,options,{.tile_sites=1,.genome_access=access},err,&v));
    CHECK(err.code==errc::invalid_graph&&!scratch.current()&&!scratch.scratch_current());
    CHECK(frozen_source.unchanged(source)&&frozen_candidate.unchanged(candidate));}
}
void corruptions() {
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes) {
    memory_budget source_memory{roomy},candidate_memory{roomy};load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode};
    auto candidate_options=source_options;candidate_options.memory=&candidate_memory;
    {graph source{};error err{};CHECK(policy_fixture(source,source_options,err,false));tree_fitch owner{};CHECK(owner.initialize(source,source_options,err));
      for(unsigned variant=0;variant<5;++variant) {graph candidate{};const int32_t extra=variant==1?1:variant==2?16:variant==3?37:0;
        CHECK(policy_fixture(candidate,candidate_options,err,variant!=0,extra,variant==4));
        CHECK(validate_semantics(candidate,candidate_options,err));
        if(variant<4)for(uint64_t n=2;n<4;++n)for(int32_t p=1;p<=int32_t(sites);++p)CHECK(fitch_test::base(source,n,p)==fitch_test::base(candidate,n,p));
        if(variant==0)CHECK(candidate.mutations.size()==6&&fitch_test::base(candidate,1,2)==0);
        rejected_unchanged(owner,source,candidate,candidate_options);
      }
    }CHECK(!source_memory.current()&&!candidate_memory.current());
    {graph source{},candidate{};error err{};CHECK(policy_fixture(source,source_options,err,false,0,false,true));
      CHECK(policy_fixture(candidate,candidate_options,err,true,37,false,true));CHECK(validate_semantics(candidate,candidate_options,err));
      CHECK(!source.mutations.size()&&candidate.mutations.size()==3);
      tree_fitch owner{};CHECK(owner.initialize(source,source_options,err));rejected_unchanged(owner,source,candidate,candidate_options);
    }CHECK(!source_memory.current()&&!candidate_memory.current());
    // Fully frozen actual-UA is also checked, not silently replaced by the
    // reference or exempted from candidate-node projection.
    {graph source{},candidate{};error err{};CHECK(fixture(source,source_options,err,0,true,false,true));auto init=source_options;
      init.root_boundary={&source.genome_storage,source.nodes[source.root].genome};tree_fitch owner{};CHECK(owner.initialize(source,init,err));fitch_metrics m{};
      CHECK(owner.reassign(candidate,candidate_options,{.genome_access=fitch_genome_access::stream},m,err));candidate.nodes[candidate.root].genome={};
      rejected_unchanged(owner,source,candidate,candidate_options);
    }CHECK(!source_memory.current()&&!candidate_memory.current());
  }
  for(auto pool:fitch_test::pools) {
    memory_budget source_memory{roomy},candidate_memory{roomy};load_options source_options{.memory=&source_memory,.storage=pool,
      .genomes=pool==storage_backend::chain?genome_mode::shared:genome_mode::copied};auto candidate_options=source_options;candidate_options.memory=&candidate_memory;
    {graph source{};error err{};CHECK(fitch_test::fixture(source,source_options,err));tree_fitch owner{};CHECK(owner.initialize(source,source_options,err));
      for(unsigned variant=0;variant<17;++variant) {graph candidate{};fitch_metrics m{};CHECK(owner.reassign(candidate,candidate_options,{.genome_access=fitch_genome_access::stream},m,err));
        if(variant==0)candidate.nodes[1].source_id^=1;if(variant==1)candidate.edges[0].source_id^=1;if(variant==2)candidate.edges[0].weight=99;
        if(variant==3)candidate.edges[1].clade=99;if(variant==4)candidate.edges[1].parent=0;if(variant==5)candidate.nodes[1].genome=candidate.nodes[0].genome;
        if(variant==6)candidate.nodes[2].genome=candidate.nodes[0].genome;if(variant==7)candidate.reference_id.size=0;if(variant==8)candidate.strings[0]='C';
        if(variant==9)candidate.strings[32]^=1;if(variant==10)candidate.samples[0].size=0;if(variant==11)candidate.annotations[0].size=0;
        if(variant==12)candidate.mutations[0].parent^=1;if(variant==13)candidate.mutations[0].has_reference=false;if(variant==14)candidate.mutations[0].reference^=1;
        if(variant==15)candidate.mutations[0].chromosome={19,2};if(variant==16)candidate.alleles[0]^=1;
        rejected_unchanged(owner,source,candidate,candidate_options);
      }
    }CHECK(!source_memory.current()&&!candidate_memory.current());
  }
}

void limits() {
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes) {
    memory_budget source_memory{roomy},candidate_memory{roomy};load_options source_options{.memory=&source_memory,.storage=pool,.genomes=mode};
    auto candidate_options=source_options;candidate_options.memory=&candidate_memory;
    {graph source{},candidate{};error err{};CHECK(fixture(source,source_options,err,1,true,false,true));auto initialize=source_options;
      initialize.root_boundary={&source.genome_storage,source.nodes[source.root].genome};tree_fitch owner{};CHECK(owner.initialize(source,initialize,err));
      frozen_graph source_before{source};fitch_metrics m{};const fitch_options algorithm{.tile_sites=4,.genome_access=fitch_genome_access::stream};
      CHECK(owner.reassign(candidate,candidate_options,algorithm,m,err));frozen_graph candidate_before{candidate};
      uint64_t query_peak{},verify_peak{};
      {memory_budget probe{roomy};auto options=candidate_options;options.memory=&probe;
        {graph output{};CHECK(owner.reassign(output,options,algorithm,m,err));query_peak=probe.peak();CHECK(m.leaf_projection.cursor_workspace_bytes>0);}
        CHECK(!probe.current()&&!probe.scratch_current());}
      {memory_budget probe{roomy};auto options=candidate_options;options.memory=&probe;fitch_validation_metrics v{};
        CHECK(owner.verify(candidate,options,algorithm,err,&v));verify_peak=probe.peak();CHECK(v.candidate_projection.cursor_workspace_bytes>0);
        CHECK(!probe.current()&&!probe.scratch_current());}
      CHECK(query_peak&&verify_peak);
      // These calibrate WHOLE query/verification peaks, including graph/finalizer
      // and semantic scratch; they do not pretend to isolate a cursor allocation.
      for(bool short_one:fitch_test::booleans) {
        memory_budget query_memory{query_peak-uint64_t(short_one)},verify_memory{verify_peak-uint64_t(short_one)};
        auto qo=candidate_options;qo.memory=&query_memory;auto vo=candidate_options;vo.memory=&verify_memory;
        {graph output{};const bool ok=owner.reassign(output,qo,algorithm,m,err);CHECK(ok!=short_one);if(!ok)CHECK(err.code==errc::resource_limit);}
        fitch_validation_metrics v{};const bool ok=owner.verify(candidate,vo,algorithm,err,&v);CHECK(ok!=short_one);if(!ok)CHECK(err.code==errc::resource_limit);
        CHECK(!query_memory.current()&&!query_memory.scratch_current()&&!verify_memory.current()&&!verify_memory.scratch_current());
        CHECK(source_before.unchanged(source)&&candidate_before.unchanged(candidate));
      }
      for(unsigned variant=0;variant<6;++variant) {
        memory_budget memory{roomy};auto options=candidate_options;options.memory=&memory;auto bad=algorithm;
        if(variant==0)bad.genome_access=static_cast<fitch_genome_access>(99);
        if(variant==1)bad.tile_sites=0;if(variant==2)bad.max_active_sites=6;if(variant==3)bad.max_node_site_work=8*7-1;
        if(variant==4)options.max_nodes=7;if(variant==5)options.max_edges=6;
        {graph output{};m.nodes=999;m.leaf_projection.cells=999;CHECK(!owner.reassign(output,options,bad,m,err));
          if(variant==0||variant==1||variant>=4)CHECK(!memory.allocation_count()&&!memory.peak()&&!m.leaf_projection.cells);}
        CHECK(!memory.current()&&!memory.scratch_current());
        if(variant==0) {fitch_validation_metrics v{};v.nodes=999;v.candidate_projection.cells=999;
          CHECK(!owner.verify(candidate,options,bad,err,&v));CHECK(!memory.allocation_count()&&!memory.peak()&&!v.candidate_projection.cells);}
        CHECK(source_before.unchanged(source)&&candidate_before.unchanged(candidate));
      }
      // An invalid policy must not become valid because no cursor is needed.
      {memory_budget empty_memory{roomy},scratch{roomy};auto options=source_options;options.memory=&empty_memory;graph empty{};
        CHECK(fixture(empty,options,err,3,false,true,false));tree_fitch empty_owner{};CHECK(empty_owner.initialize(empty,options,err));
        auto out=options;out.memory=&scratch;graph rejected{};CHECK(!empty_owner.reassign(rejected,out,{.genome_access=static_cast<fitch_genome_access>(99)},m,err));
        CHECK(!scratch.current()&&!scratch.allocation_count());}
    }CHECK(!source_memory.current()&&!candidate_memory.current());
  }
}
} // namespace
int main() {
  crossing();corruptions();limits();
  if(!failures)printf("owned Fitch point/stream independent actual-UA, policy, payload and quota tests passed\n");
  return failures?1:0;
}
