#include "fitch_fixture.hpp"

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Fitch bulk assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t roomy=uint64_t{32}<<20,reference_sites=37;
constexpr fitch_genome_access accesses[]{fitch_genome_access::point,fitch_genome_access::stream,fitch_genome_access::stream_events,fitch_genome_access::stream_bulk};
constexpr fitch_emission emissions[]{fitch_emission::two_pass,fitch_emission::transition_journal};
constexpr fitch_options old_three{4,100,10000};
static_assert(old_three.genome_access==fitch_genome_access::point&&old_three.emission==fitch_emission::two_pass&&old_three.max_journal_entries==1000000);
uint64_t journal_record_bytes{};

// A dense, independent four-state model over the ENTIRE reference, with the
// actual source UA pinned. It does not reuse active discovery, run_pass,
// projected masks, a transition journal or the native canonical verifier.
struct dense {int32_t assigned[16*reference_sites]{};uint64_t nodes{},sites{},score{},ua{},source_score{},source_ua{};};
bool oracle(const graph& source,dense& result){
  if(source.nodes.size()>16||source.reference_sequence.size>reference_sites)return false;
  result={};result.nodes=source.nodes.size();result.sites=source.reference_sequence.size;
  uint64_t order[16]{source.root},parents[16]{},count=1;
  for(uint64_t at=0;at<count;++at)for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==order[at]){
    if(count==16)return false;const auto child=source.edges[e].child;order[count++]=child;parents[child]=order[at];}
  if(count!=result.nodes)return false;
  uint64_t costs[16*4]{};uint8_t masks[16]{};
  for(uint64_t p=0;p<result.sites;++p){
    for(uint64_t at=count;at-- >0;){const auto id=order[at];uint64_t minimum=__UINT64_MAX__;uint8_t mask{};
      for(int32_t b=0;b<4;++b){uint64_t value{};
        if(id!=source.root&&source.nodes[id].kind==node_kind::leaf)value=fitch_test::base(source,id,int32_t(p+1))==b?0:1000000000;
        else for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==id){const auto child=source.edges[e].child;uint64_t best=__UINT64_MAX__;
          for(int32_t c=0;c<4;++c){const auto v=costs[child*4+uint64_t(c)]+uint64_t(b!=c);if(v<best)best=v;}value+=best;}
        costs[id*4+uint64_t(b)]=value;if(value<minimum){minimum=value;mask=uint8_t(1u<<b);}else if(value==minimum)mask|=uint8_t(1u<<b);}
      masks[id]=mask;}
    const auto fixed=fitch_test::base(source,source.root,int32_t(p+1));result.score+=costs[source.root*4+uint64_t(fixed)];
    for(uint64_t at=0;at<count;++at){const auto id=order[at];int32_t chosen=fixed;
      if(id!=source.root){chosen=result.assigned[parents[id]*result.sites+p];if(!(masks[id]&(1u<<chosen))){chosen=0;while(!(masks[id]&(1u<<chosen)))++chosen;}}
      result.assigned[id*result.sites+p]=chosen;if(id!=source.root&&parents[id]==source.root)result.ua+=uint64_t(chosen!=fixed);}
    for(uint64_t e=0;e<source.edges.size();++e){const auto& edge=source.edges[e];const auto change=uint64_t(fitch_test::base(source,edge.parent,int32_t(p+1))!=fitch_test::base(source,edge.child,int32_t(p+1)));
      result.source_score+=change;if(edge.parent==source.root)result.source_ua+=change;}
  }
  return result.score<=result.source_score;
}
bool exact(const graph& source,const graph& output,const dense& expected){
  if(!fitch_test::payload(source,output)||source.strings.size()!=output.strings.size())return false;
  for(uint64_t i=0;i<source.strings.size();++i)if(source.strings[i]!=output.strings[i])return false;
  for(uint64_t n=0;n<expected.nodes;++n)for(uint64_t p=0;p<expected.sites;++p)
    if(fitch_test::base(output,n,int32_t(p+1))!=expected.assigned[n*expected.sites+p])return false;
  uint64_t mutations{};
  for(uint64_t e=0;e<output.edges.size();++e){const auto& edge=output.edges[e];if(edge.mutation_begin!=mutations)return false;uint64_t count{};
    for(uint64_t p=0;p<expected.sites;++p){const auto a=expected.assigned[edge.parent*expected.sites+p],b=expected.assigned[edge.child*expected.sites+p];if(a==b)continue;
      if(count==edge.mutation_count||mutations==output.mutations.size())return false;const auto& m=output.mutations[mutations];
      if(m.position!=int32_t(p+1)||m.parent!=a||!m.has_reference||m.reference!=fitch_test::reference(output.strings[output.reference_sequence.offset+p])||
        m.alleles_begin!=mutations||m.allele_count!=1||m.chromosome.offset||m.chromosome.size||output.alleles[mutations]!=b)return false;++count;++mutations;}
    if(count!=edge.mutation_count)return false;}
  return mutations==expected.score&&output.mutations.size()==mutations&&output.alleles.size()==mutations;
}
struct frozen {
  fitch_test::frozen records;uint64_t peak{},scratch{},scratch_peak{};graph_metrics pool{};
  genome_entry* entries{};uint64_t offsets[17]{},nodes{};
  explicit frozen(const graph& g):records{g},peak{g.memory->peak()},scratch{g.memory->scratch_current()},scratch_peak{g.memory->scratch_peak()},pool{g.pool.metrics},nodes{g.nodes.size()}{
    CHECK(nodes<=16);if(nodes>16)return;for(uint64_t n=0;n<nodes;++n)offsets[n+1]=offsets[n]+g.nodes[n].genome.count;
    entries=static_cast<genome_entry*>(malloc(size_t((offsets[nodes]+1)*sizeof(genome_entry))));CHECK(entries);if(!entries)return;
    for(uint64_t n=0;n<nodes;++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry value{};auto at=offsets[n];
      while(g.genome_storage.next(cursor,value)){CHECK(at<offsets[n+1]);if(at<offsets[n+1])entries[at++]=value;}CHECK(at==offsets[n+1]);}}
  ~frozen(){free(entries);}
  bool unchanged(const graph& g)const{
    if(!entries||!records.unchanged(g)||peak!=g.memory->peak()||scratch!=g.memory->scratch_current()||scratch_peak!=g.memory->scratch_peak()||
      memcmp(&pool,&g.pool.metrics,sizeof(pool))||nodes!=g.nodes.size())return false;
    for(uint64_t n=0;n<nodes;++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry value{};auto at=offsets[n];
      while(g.genome_storage.next(cursor,value)){if(at==offsets[n+1]||entries[at].position!=value.position||entries[at].base!=value.base)return false;++at;}
      if(at!=offsets[n+1])return false;}return true;}
};
uint64_t leaf_count(const graph& g){uint64_t count{};for(uint64_t n=0;n<g.nodes.size();++n)count+=uint64_t(n!=g.root&&g.nodes[n].kind==node_kind::leaf);return count;}
uint64_t leaf_entries(const graph& g){uint64_t count{};for(uint64_t n=0;n<g.nodes.size();++n)if(n!=g.root&&g.nodes[n].kind==node_kind::leaf)count+=g.nodes[n].genome.count;return count;}
bool empty_journal(const fitch_journal_metrics& m){return !m.limit&&!m.capacity&&!m.record_bytes&&!m.workspace_bytes&&!m.entries&&!m.scattered_records;}
bool same_work(const genome_work& a,const genome_work& b){return a.branch_visits==b.branch_visits&&a.leaf_visits==b.leaf_visits&&
  a.shared_subtrees_skipped==b.shared_subtrees_skipped&&a.shared_entries_skipped==b.shared_entries_skipped;}
void journal_shape(const fitch_metrics& m,fitch_emission emission,uint64_t cap,bool complete){
  if(emission==fitch_emission::two_pass){CHECK(empty_journal(m.journal));return;}
  CHECK(m.journal.limit==cap&&m.journal.record_bytes>0);if(!journal_record_bytes)journal_record_bytes=m.journal.record_bytes;
  CHECK(m.journal.record_bytes==journal_record_bytes&&m.journal.capacity<=(m.source_score<cap?m.source_score:cap));
  uint64_t bytes{};CHECK(checked_mul(m.journal.capacity,m.journal.record_bytes,bytes)&&m.journal.workspace_bytes==bytes);
  CHECK(m.workspace_bytes>=bytes&&m.journal.entries<=m.journal.capacity&&m.journal.scattered_records<=m.journal.entries);
  if(complete)CHECK(m.journal.capacity==(m.source_score<cap?m.source_score:cap)&&m.journal.entries==m.score&&m.journal.scattered_records==m.score);
}
void metrics(const graph& source,const dense& expected,const fitch_metrics& m,const fitch_options& options){
  const auto passes=options.emission==fitch_emission::two_pass?uint64_t{2}:uint64_t{1};
  CHECK(m.nodes==source.nodes.size()&&m.edges==source.edges.size()&&m.leaves==leaf_count(source));
  CHECK(m.dp_passes==passes&&m.score==expected.score&&m.ua_score==expected.ua&&m.source_score==expected.source_score&&m.source_ua_score==expected.source_ua);
  CHECK(m.mutations==expected.score&&m.alleles==expected.score&&m.node_site_cells==passes*m.nodes*m.active_sites&&m.edge_site_cells==passes*m.edges*m.active_sites);
  CHECK(m.tiles==passes*(m.active_sites/options.tile_sites+uint64_t(m.active_sites%options.tile_sites!=0))&&m.leaf_lookups==passes*m.leaves*m.active_sites);
  CHECK(m.leaf_projection.cells==m.leaf_lookups);
  if(options.genome_access==fitch_genome_access::point)CHECK(m.leaf_projection.point_lookups==m.leaf_lookups&&!m.leaf_projection.cursor_initializations);
  else if(m.active_sites){CHECK(!m.leaf_projection.point_lookups&&m.leaf_projection.cursor_initializations==passes*m.leaves&&
      m.leaf_projection.cursor_entries==passes*leaf_entries(source)&&m.leaf_projection.cursor_advances==m.leaf_projection.cursor_entries+m.leaf_projection.cursor_initializations);}
  else CHECK(!m.leaf_projection.cursor_initializations&&!m.leaf_projection.cursor_capacity&&!m.leaf_projection.cursor_workspace_bytes);
  journal_shape(m,options.emission,options.max_journal_entries,true);
  uint64_t bytes{};CHECK(checked_add(m.journal.workspace_bytes,m.leaf_projection.cursor_workspace_bytes,bytes)&&m.workspace_bytes>=bytes);
}

uint64_t runtime(uint64_t n,uint64_t count,bool reordered){return reordered?(n*5+3)%count:n;}
uint64_t node_count(unsigned shape){return shape==1?8:shape==2?7:6;}
uint64_t parent(unsigned shape,uint64_t n){constexpr uint64_t binary[]{0,0,1,1,3,3,5,5};return shape==1?binary[n]:shape==2?(n==1?0:n==2?1:2):(n==1?0:1);}
int leaf(unsigned shape,uint64_t n){return shape==1?(n==2?0:n==4?1:n==6?2:n==7?3:-1):shape==2?(n>=3?int(n-3):-1):(n>=2?int(n-2):-1);}
int32_t reference(uint64_t p){return fitch_test::reference(uint8_t("aCgTNx"[(p-1)%6]));}
int32_t state(unsigned shape,uint64_t n,uint64_t p,bool boundary,unsigned pattern){
  const auto ref=reference(p);if(pattern==2)return ref;
  if(!n)return boundary&&(p==1||p==16||p==37)?(ref+2)%4:ref;
  const auto l=leaf(shape,n);if(l<0)return p==9?(ref+1)%4:ref;
  if(pattern==1)return ref; // Positive ancestral witness, optimum zero.
  if(pattern==3){if(l<2)return (ref+1)%4;if(l==2&&p%3==0)return (ref+2)%4;return ref;}
  if((l<2&&(p==1||p==17||p==37))||(l==2&&(p==2||p==16||p==31)))return (ref+1)%4;return ref;
}
bool fixture(graph& g,const load_options& options,error& err,unsigned shape,bool boundary,bool reordered,unsigned pattern=0){
  const auto count=node_count(shape);uint64_t mutations{};for(uint64_t n=1;n<count;++n)for(uint64_t p=1;p<=reference_sites;++p)
    mutations+=uint64_t(state(shape,parent(shape,n),p,boundary,pattern)!=state(shape,n,p,boundary,pattern));
  if(!g.initialize({.nodes=count,.edges=count-1,.mutations=mutations,.alleles=mutations,.strings=reference_sites+4,.samples=4},options,err))return false;
  for(uint64_t p=1;p<=reference_sites;++p)g.strings[p-1]=uint8_t("aCgTNx"[(p-1)%6]);g.reference_sequence={0,reference_sites};
  for(uint64_t l=0;l<4;++l){g.strings[reference_sites+l]=uint8_t('a'+l);g.samples[l]={reference_sites+l,1};}
  for(uint64_t n=0;n<count;++n){auto& node=g.nodes[runtime(n,count,reordered)];node.source_id=int64_t(n*11)-37;
    const auto l=leaf(shape,n);if(l>=0){node.samples_begin=uint64_t(l);node.sample_count=1;node.label=g.samples[uint64_t(l)];}}
  uint64_t at{};for(uint64_t n=1;n<count;++n){const auto before=parent(shape,n);uint64_t clade{};for(uint64_t other=1;other<n;++other)clade+=uint64_t(parent(shape,other)==before);
    auto& edge=g.edges[reordered?count-1-n:n-1];edge={.source_id=int64_t(n*13),.parent=runtime(before,count,reordered),.child=runtime(n,count,reordered),
      .clade=clade,.mutation_begin=at,.weight=n==1?-0.0f:float(n)};
    for(uint64_t p=1;p<=reference_sites;++p){const auto a=state(shape,before,p,boundary,pattern),b=state(shape,n,p,boundary,pattern);if(a==b)continue;
      g.mutations[at]={.position=int32_t(p),.parent=a,.reference=reference(p),.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=b;++edge.mutation_count;}}
  memory_budget seed_memory{uint64_t{1}<<20};storage_pool pool{};genome_store seed{};genome_handle handle{};auto finalized=options;
  if(boundary&&pattern!=2){if(!pool.initialize(seed_memory,options.storage,err)||!seed.initialize(seed_memory,pool,options.genomes,err))return false;
    genome_entry entries[]{{1,state(shape,0,1,true,pattern)},{16,state(shape,0,16,true,pattern)},{37,state(shape,0,37,true,pattern)}};
    if(!seed.from_entries(entries,3,handle,err))return false;finalized.root_boundary={&seed,handle};}
  return finalize_graph(g,finalized,err);
}
bool boundary_fixture(graph& g,const load_options& options,error& err,bool inherited){
  if(!g.initialize({.nodes=4,.edges=3,.mutations=inherited?uint64_t{0}:uint64_t{1},.alleles=inherited?uint64_t{0}:uint64_t{1},.strings=3,.samples=2},options,err))return false;
  g.strings[0]='A';g.strings[1]='x';g.strings[2]='y';g.reference_sequence={0,1};g.samples[0]={1,1};g.samples[1]={2,1};
  for(uint64_t n=2;n<4;++n){g.nodes[n].samples_begin=n-2;g.nodes[n].sample_count=1;}
  for(uint64_t e=0;e<3;++e)g.edges[e]={.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,
    .mutation_begin=inherited?uint64_t{0}:e?uint64_t{1}:uint64_t{0},.mutation_count=!inherited&&!e?uint64_t{1}:uint64_t{0}};
  if(!inherited){g.mutations[0]={.position=1,.parent=0,.reference=0,.has_reference=true,.allele_count=1};g.alleles[0]=1;return finalize_graph(g,options,err);}
  memory_budget seed_memory{uint64_t{1}<<20};storage_pool pool{};genome_store seed{};genome_handle handle{};genome_entry entry{1,1};
  if(!pool.initialize(seed_memory,options.storage,err)||!seed.initialize(seed_memory,pool,options.genomes,err)||!seed.from_entries(&entry,1,handle,err))return false;
  auto finalized=options;finalized.root_boundary={&seed,handle};return finalize_graph(g,finalized,err);
}
load_options frozen_options(const graph& source,load_options options,bool actual){if(actual)options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};return options;}

bool root_fixture(graph& g,const load_options& options,error& err,bool boundary){
  if(!g.initialize({.nodes=1,.strings=reference_sites},options,err))return false;
  for(uint64_t p=1;p<=reference_sites;++p)g.strings[p-1]=uint8_t("aCgTNx"[(p-1)%6]);g.reference_sequence={0,reference_sites};
  if(!boundary)return finalize_graph(g,options,err);
  memory_budget seed_memory{uint64_t{1}<<20};storage_pool pool{};genome_store seed{};genome_handle handle{};genome_entry entry{2,2};
  if(!pool.initialize(seed_memory,options.storage,err)||!seed.initialize(seed_memory,pool,options.genomes,err)||!seed.from_entries(&entry,1,handle,err))return false;
  auto finalized=options;finalized.root_boundary={&seed,handle};return finalize_graph(g,finalized,err);
}


uint64_t expected_entries(const graph& source,const dense& expected){
  uint64_t count{};for(uint64_t n=0;n<expected.nodes;++n)for(uint64_t p=0;p<expected.sites;++p)
    count+=uint64_t(expected.assigned[n*expected.sites+p]!=fitch_test::reference(source.strings[source.reference_sequence.offset+p]));return count;
}
genome_work outside(const fitch_validation_metrics& value){
  auto subtract=[](uint64_t total,uint64_t a,uint64_t b){CHECK(a<=total);if(a>total)return uint64_t{0};total-=a;CHECK(b<=total);return b<=total?total-b:uint64_t{0};};
  const auto& a=value.leaf_projection.genome;const auto& b=value.candidate_projection.genome;
  return {subtract(value.genome.branch_visits,a.branch_visits,b.branch_visits),subtract(value.genome.leaf_visits,a.leaf_visits,b.leaf_visits),
    subtract(value.genome.shared_subtrees_skipped,a.shared_subtrees_skipped,b.shared_subtrees_skipped),
    subtract(value.genome.shared_entries_skipped,a.shared_entries_skipped,b.shared_entries_skipped)};
}
void fill_metrics(const fitch_projection_metrics& p,fitch_genome_access access,uint64_t leaves,uint64_t active,uint64_t passes,uint64_t width,uint64_t entries){
  if(access==fitch_genome_access::stream_bulk){const auto effective=active<width?active:width;
    CHECK(p.reference_fill_cells==passes*leaves*active&&p.reference_fill_bytes==p.reference_fill_cells&&p.sparse_overrides==passes*entries);
    CHECK(p.reference_template_bytes==(leaves?effective:0));
  }else CHECK(!p.reference_fill_cells&&!p.reference_fill_bytes&&!p.sparse_overrides&&!p.reference_template_bytes);
  if(access==fitch_genome_access::point||!active)CHECK(!p.tile_projection_ns);
  else if(leaves)CHECK(p.tile_projection_ns>0);
}
void candidate_fill_unused(const fitch_projection_metrics& p){CHECK(!p.reference_fill_cells&&!p.reference_fill_bytes&&!p.sparse_overrides&&!p.reference_template_bytes&&!p.tile_projection_ns);}
void verify_controls(tree_fitch& owner,const graph& source,const graph& candidate,const load_options& base,const dense& expected,uint64_t width){
  frozen before_source{source},before_candidate{candidate};fitch_validation_metrics observed[4]{};uint64_t peaks[4]{},allocations[4]{},copies[4]{};
  const auto events=expected_entries(source,expected);uint64_t actual_entries{};for(uint64_t n=0;n<candidate.nodes.size();++n)actual_entries+=candidate.nodes[n].genome.count;
  CHECK(actual_entries==events);
  for(unsigned index=0;index<4;++index){memory_budget scratch{roomy};auto options=base;options.memory=&scratch;error err{};auto& v=observed[index];
    const fitch_options algorithm{.tile_sites=width,.genome_access=accesses[index],.emission=fitch_emission::transition_journal,.max_journal_entries=0};
    CHECK(owner.verify(candidate,options,algorithm,err,&v));CHECK(v.score==expected.score&&v.ua_score==expected.ua&&v.nodes==source.nodes.size()&&v.edges==source.edges.size());
    CHECK(v.node_site_cells==v.nodes*v.active_sites&&v.edge_site_cells==v.edges*v.active_sites&&v.candidate_projection.cells==v.nodes*v.active_sites);
    CHECK(!v.leaf_projection.event_comparisons&&v.candidate_projection.event_comparisons==(index>=2?events:0));
    fill_metrics(v.leaf_projection,accesses[index],v.leaves,v.active_sites,1,width,leaf_entries(source));candidate_fill_unused(v.candidate_projection);
    CHECK(v.leaf_projection.tile_projection_ns<=v.policy_ns);
    CHECK(v.leaf_projection.cells==v.leaves*v.active_sites);
    if(index==0)CHECK(v.leaf_projection.point_lookups==v.leaf_projection.cells&&!v.leaf_projection.cursor_initializations);
    else if(v.active_sites)CHECK(!v.leaf_projection.point_lookups&&v.leaf_projection.cursor_initializations==v.leaves&&
      v.leaf_projection.cursor_entries==leaf_entries(source)&&v.leaf_projection.cursor_advances==leaf_entries(source)+v.leaves&&v.leaf_projection.cursor_capacity==v.leaves);
    const auto& projection=v.candidate_projection;
    if(index==0)CHECK(projection.point_lookups==projection.cells&&!projection.cursor_initializations&&!projection.cursor_entries&&!projection.cursor_workspace_bytes);
    else if(v.active_sites)CHECK(!projection.point_lookups&&projection.cursor_initializations==v.nodes&&projection.cursor_entries==events&&
      projection.cursor_advances==events+v.nodes&&projection.cursor_capacity==v.nodes&&projection.cursor_workspace_bytes==v.nodes*projection.cursor_record_bytes);
    else CHECK(!projection.cursor_initializations&&!projection.cursor_entries&&!projection.cursor_record_bytes&&!projection.cursor_workspace_bytes);
    uint64_t payload{};CHECK(checked_add(v.leaf_projection.cursor_workspace_bytes,projection.cursor_workspace_bytes,payload)&&v.workspace_bytes>=payload);
    peaks[index]=scratch.peak();allocations[index]=scratch.allocation_count();copies[index]=scratch.tracked_copy_bytes();
    CHECK(!scratch.current()&&!scratch.scratch_current()&&before_source.unchanged(source)&&before_candidate.unchanged(candidate));
  }
  CHECK(same_work(outside(observed[0]),outside(observed[1]))&&same_work(outside(observed[1]),outside(observed[2])));
  // Events remove comparisons, not a cursor traversal, DP cells or validation.
  const auto& a=observed[1];const auto& b=observed[2];
  CHECK(same_work(a.genome,b.genome)&&same_work(a.leaf_projection.genome,b.leaf_projection.genome)&&same_work(a.candidate_projection.genome,b.candidate_projection.genome));
  CHECK(a.workspace_bytes==b.workspace_bytes&&peaks[1]==peaks[2]&&allocations[1]==allocations[2]&&copies[1]==copies[2]);
  const auto& bulk=observed[3];CHECK(same_work(b.genome,bulk.genome)&&same_work(b.leaf_projection.genome,bulk.leaf_projection.genome)&&same_work(b.candidate_projection.genome,bulk.candidate_projection.genome));
  CHECK(same_work(outside(b),outside(bulk)));if(bulk.active_sites&&bulk.leaves)CHECK(allocations[3]>allocations[2]);
  // A new private template allocation/payload is real. Its lifetime may sit
  // below another peak; neither resource equality nor a peak increase is a gate.
}
void exercise(const graph& source,tree_fitch& owner,const load_options& base,uint64_t width){
  dense expected{};REQUIRE(oracle(source,expected));frozen before{source};
  for(auto access:accesses)for(auto emission:emissions){memory_budget memory{roomy};auto options=base;options.memory=&memory;error err{};
    {graph candidate{};const fitch_options algorithm{.tile_sites=width,.genome_access=access,.emission=emission};fitch_metrics m{};
      REQUIRE(owner.reassign(candidate,options,algorithm,m,err));CHECK(exact(source,candidate,expected));metrics(source,expected,m,algorithm);
      CHECK(!m.leaf_projection.event_comparisons);fill_metrics(m.leaf_projection,access,m.leaves,m.active_sites,m.dp_passes,width,leaf_entries(source));
      CHECK(m.leaf_projection.tile_projection_ns<=m.count_ns+m.emit_ns);
      verify_controls(owner,source,candidate,base,expected,width);
    }CHECK(!memory.current()&&!memory.scratch_current()&&before.unchanged(source));
  }
}
void crossing(){
  constexpr uint64_t widths[]{1,2,4,__UINT64_MAX__};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(unsigned variant=0;variant<7;++variant){
    memory_budget memory{roomy};load_options options{.memory=&memory,.storage=pool,.genomes=mode,.force_hash_collisions=bool(variant&1)};
    {graph source{};error err{};const unsigned shape=variant==1?1:variant==2?2:0;const bool boundary=variant==2||variant==6;
      const unsigned pattern=variant==3?1:variant==4?2:variant==5?3:0;
      REQUIRE(fixture(source,options,err,shape,boundary,bool(variant&1),pattern));tree_fitch owner{};REQUIRE(owner.initialize(source,frozen_options(source,options,boundary),err));
      dense expected{};REQUIRE(oracle(source,expected));if(variant==3)CHECK(!expected_entries(source,expected)&&!expected.score&&expected.source_score>0);
      for(auto width:widths)exercise(source,owner,options,width);
    }CHECK(!memory.current()&&!memory.scratch_current());
  }
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(bool reordered:fitch_test::booleans){
    memory_budget memory{roomy};load_options options{.memory=&memory,.storage=pool,.genomes=mode,.force_hash_collisions=reordered};
    {graph source{};error err{};REQUIRE(fitch_test::fixture(source,options,err,reordered));tree_fitch owner{};REQUIRE(owner.initialize(source,options,err));
      auto output=options;output.storage=pool==storage_backend::chain?storage_backend::cdra:storage_backend::chain;
      output.genomes=mode==genome_mode::shared?genome_mode::copied:genome_mode::shared;exercise(source,owner,output,4);
    }CHECK(!memory.current());
  }
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes){
    memory_budget memory{roomy};load_options options{.memory=&memory,.storage=pool,.genomes=mode};
    {graph source{};error err{};REQUIRE(boundary_fixture(source,options,err,true));tree_fitch owner{};REQUIRE(owner.initialize(source,frozen_options(source,options,true),err));
      dense expected{};REQUIRE(oracle(source,expected));CHECK(expected_entries(source,expected)==4&&!expected.score&&source.nodes[source.root].genome.count==1);exercise(source,owner,options,__UINT64_MAX__);
    }CHECK(!memory.current());
  }
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(bool boundary:fitch_test::booleans){
    memory_budget memory{roomy};load_options options{.memory=&memory,.storage=pool,.genomes=mode};
    {graph source{};error err{};REQUIRE(root_fixture(source,options,err,boundary));tree_fitch owner{};REQUIRE(owner.initialize(source,frozen_options(source,options,boundary),err));
      CHECK(!leaf_count(source));exercise(source,owner,options,__UINT64_MAX__);
    }CHECK(!memory.current()&&!memory.scratch_current());
  }
}
// Literal four-node policy fixtures have source active sites {2,17,31}.
// Wrong ancestors remain semantically valid and preserve every leaf genome.
bool policy_tree(graph& g,const load_options& options,error& err,bool optimal,int32_t wrong=0,int32_t wrong_base=0,int32_t extra=0,bool zero=false,bool no_active=false){
  auto value=[&](uint64_t n,int32_t p){if(!no_active&&(p==2||p==17||p==31)){if(n==1)return p==wrong?wrong_base:optimal?1:0;if(n==2)return zero?0:1;if(n==3)return zero?0:2;}
    if(p==extra&&n==1)return 1;return 0;};
  uint64_t count{};for(uint64_t n=1;n<4;++n)for(int32_t p=1;p<=int32_t(reference_sites);++p)count+=uint64_t(value(n==1?0:1,p)!=value(n,p));
  if(!g.initialize({.nodes=4,.edges=3,.mutations=count,.alleles=count,.strings=reference_sites+1,.samples=2},options,err))return false;
  for(uint64_t p=0;p<reference_sites;++p)g.strings[p]='A';g.strings[reference_sites]='x';g.reference_sequence={0,reference_sites};
  g.samples[0]=g.samples[1]={reference_sites,1};for(uint64_t n=2;n<4;++n){g.nodes[n].samples_begin=n-2;g.nodes[n].sample_count=1;}
  uint64_t at{};for(uint64_t n=1;n<4;++n){const auto before=n==1?uint64_t{0}:uint64_t{1};auto& edge=g.edges[n-1];edge={.parent=before,.child=n,.clade=n==1?0:n-2,.mutation_begin=at};
    for(int32_t p=1;p<=int32_t(reference_sites);++p){const auto a=value(before,p),b=value(n,p);if(a==b)continue;
      g.mutations[at]={.position=p,.parent=a,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};g.alleles[at++]=b;++edge.mutation_count;}}
  return finalize_graph(g,options,err);
}
void prefix(int32_t wrong,uint64_t width,uint64_t& cells,uint64_t& events){
  constexpr int32_t active[]{2,17,31};cells=events=0;
  for(uint64_t begin=0;begin<3;){const auto remaining=3-begin,span=width<remaining?width:remaining;
    for(uint64_t n=0;n<4;++n)for(uint64_t j=0;j<span;++j){++cells;if(n)++events;if(n==1&&active[begin+j]==wrong)return;}begin+=span;}
}
void reject(tree_fitch& owner,const graph& source,const graph& candidate,const load_options& base,uint64_t width,int32_t wrong=0,bool no_expected_events=false,bool no_active=false){
  frozen source_before{source},candidate_before{candidate};fitch_validation_metrics observed[4]{};
  for(unsigned i=0;i<4;++i){memory_budget scratch{roomy};auto options=base;options.memory=&scratch;error err{};auto& v=observed[i];
    CHECK(!owner.verify(candidate,options,{.tile_sites=width,.genome_access=accesses[i]},err,&v)&&err.code==errc::invalid_graph);
    CHECK(!scratch.current()&&!scratch.scratch_current()&&source_before.unchanged(source)&&candidate_before.unchanged(candidate));
    CHECK(!v.leaf_projection.event_comparisons);candidate_fill_unused(v.candidate_projection);
    if(wrong){uint64_t cells{},events{};prefix(wrong,width,cells,events);CHECK(v.candidate_projection.cells==cells&&v.candidate_projection.event_comparisons==(i>=2?events:0));}
    if(no_expected_events&&i>=2)CHECK(v.active_sites==3&&v.candidate_projection.cells==12&&!v.candidate_projection.event_comparisons&&v.candidate_projection.cursor_initializations==4);
    if(no_active)CHECK(!v.active_sites&&!v.candidate_projection.cells&&!v.candidate_projection.event_comparisons&&!v.candidate_projection.cursor_record_bytes&&!v.candidate_projection.cursor_capacity);
    if(i<2)CHECK(!v.candidate_projection.event_comparisons);
  }
  // A wrong actual base may consume a different lookahead before failure in
  // cellwise stream. Subtract actual roles, not their legitimately unequal
  // partial work, to test the inclusive total's once-only aggregation.
  if(wrong)CHECK(same_work(outside(observed[0]),outside(observed[1]))&&same_work(outside(observed[1]),outside(observed[2]))&&same_work(outside(observed[2]),outside(observed[3])));
}
void corruptions(){
  constexpr int32_t positions[]{2,17,31},extras[]{1,16,37},wrong_bases[]{0,2};constexpr uint64_t widths[]{1,2,__UINT64_MAX__};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes){memory_budget sm{roomy},cm{roomy};load_options options{.memory=&sm,.storage=pool,.genomes=mode};auto out=options;out.memory=&cm;
    {graph source{};error err{};REQUIRE(policy_tree(source,options,err,false));tree_fitch owner{};REQUIRE(owner.initialize(source,options,err));
      for(auto p:positions)for(auto base:wrong_bases){graph candidate{};
        REQUIRE(policy_tree(candidate,out,err,true,p,base));REQUIRE(validate_semantics(candidate,out,err));
        for(auto width:widths)reject(owner,source,candidate,out,width,p);
      }
      for(auto p:extras){graph candidate{};REQUIRE(policy_tree(candidate,out,err,true,0,0,p));REQUIRE(validate_semantics(candidate,out,err));reject(owner,source,candidate,out,2);}
      {graph candidate{};REQUIRE(policy_tree(candidate,out,err,true));genome_entry entries[]{{2,1},{9,0},{17,1},{31,1}};genome_handle handle{};
        // Deliberately violate the documented reference-normalization premise.
        // The store cannot know this graph's reference; old full semantics must
        // reject the cached entry before ANY access-policy comparison.
        REQUIRE(candidate.genome_storage.from_entries(entries,4,handle,err));candidate.nodes[1].genome=handle;
        memory_budget scratch{roomy};auto verify=out;verify.memory=&scratch;CHECK(!validate_semantics(candidate,verify,err));reject(owner,source,candidate,out,2);}
    }CHECK(!sm.current()&&!cm.current());
    {graph source{},candidate{};error err{};
      // Active ancestral mutations witness a source score, but optimal cached
      // genomes are ALL empty. Candidate has a real final nonref entry+returns.
      REQUIRE(policy_tree(source,options,err,true,0,0,0,true));REQUIRE(policy_tree(candidate,out,err,false,31,1,0,true));
      REQUIRE(validate_semantics(candidate,out,err));dense expected{};REQUIRE(oracle(source,expected));
      CHECK(!expected_entries(source,expected)&&!expected.score&&expected.source_score>0);
      // Build the wrong ancestor at one active position, all leaves stay A.
      REQUIRE(candidate.nodes.size()==4);tree_fitch owner{};REQUIRE(owner.initialize(source,options,err));
      // This semantically valid candidate's final cached entry would be missed
      // by a verifier that visits only expected events and never checks EOF.
      for(auto width:widths)reject(owner,source,candidate,out,width,0,true);
    }CHECK(!sm.current()&&!cm.current());
    {graph source{},candidate{};error err{};REQUIRE(policy_tree(source,options,err,false,0,0,0,true,true));
      REQUIRE(policy_tree(candidate,out,err,false,0,0,37,true,true)&&validate_semantics(candidate,out,err));
      tree_fitch owner{};REQUIRE(owner.initialize(source,options,err));reject(owner,source,candidate,out,__UINT64_MAX__,0,false,true);
    }CHECK(!sm.current()&&!cm.current());
  }
  for(auto pool:fitch_test::pools){memory_budget sm{roomy},cm{roomy};load_options options{.memory=&sm,.storage=pool};auto out=options;out.memory=&cm;
    {graph source{};error err{};REQUIRE(fitch_test::fixture(source,options,err));tree_fitch owner{};REQUIRE(owner.initialize(source,options,err));
      for(unsigned variant=0;variant<17;++variant){graph candidate{};fitch_metrics m{};REQUIRE(owner.reassign(candidate,out,{.genome_access=fitch_genome_access::stream_events,.emission=fitch_emission::transition_journal},m,err));
        if(variant==0)candidate.nodes[1].source_id^=1;if(variant==1)candidate.edges[0].source_id^=1;if(variant==2)candidate.edges[0].weight=99;
        if(variant==3)candidate.edges[1].clade=99;if(variant==4)candidate.edges[1].parent=0;if(variant==5)candidate.nodes[1].genome=candidate.nodes[0].genome;
        if(variant==6)candidate.nodes[2].genome=candidate.nodes[0].genome;if(variant==7)candidate.reference_id.size=0;if(variant==8)candidate.strings[0]='C';
        if(variant==9)candidate.strings[32]^=1;if(variant==10)candidate.samples[0].size=0;if(variant==11)candidate.annotations[0].size=0;
        if(variant==12)candidate.mutations[0].parent^=1;if(variant==13)candidate.mutations[0].has_reference=false;if(variant==14)candidate.mutations[0].reference^=1;
        if(variant==15)candidate.mutations[0].chromosome={19,2};if(variant==16)candidate.alleles[0]^=1;reject(owner,source,candidate,out,2);}
    }CHECK(!sm.current()&&!cm.current());
  }
}
void quotas(){
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes){memory_budget sm{roomy},cm{roomy};load_options options{.memory=&sm,.storage=pool,.genomes=mode};auto out=options;out.memory=&cm;
    {graph source{},candidate{};error err{};REQUIRE(fixture(source,options,err,1,true,true));tree_fitch owner{};REQUIRE(owner.initialize(source,frozen_options(source,options,true),err));
      const fitch_options algorithm{.tile_sites=4,.genome_access=fitch_genome_access::stream_bulk,.emission=fitch_emission::transition_journal,.max_journal_entries=0};
      auto generation=algorithm;generation.max_journal_entries=1000000;fitch_metrics m{};REQUIRE(owner.reassign(candidate,out,generation,m,err));frozen before_source{source},before_candidate{candidate};uint64_t peak{};
      {memory_budget scratch{roomy};auto verify=out;verify.memory=&scratch;fitch_validation_metrics v{};REQUIRE(owner.verify(candidate,verify,algorithm,err,&v));peak=scratch.peak();
        CHECK(v.candidate_projection.event_comparisons>0&&v.leaf_projection.reference_template_bytes==4&&!scratch.current()&&!scratch.scratch_current());}
      for(bool short_one:fitch_test::booleans){memory_budget scratch{peak-uint64_t(short_one)};auto verify=out;verify.memory=&scratch;fitch_validation_metrics v{};
        const bool okay=owner.verify(candidate,verify,algorithm,err,&v);CHECK(okay!=short_one);if(!okay)CHECK(err.code==errc::resource_limit);
        CHECK(!scratch.current()&&!scratch.scratch_current()&&before_source.unchanged(source)&&before_candidate.unchanged(candidate));}
      candidate.nodes[candidate.root].genome={};reject(owner,source,candidate,out,4);
    }CHECK(!sm.current()&&!cm.current());
  }
}
void cap_prefix(){
  constexpr uint64_t widths[]{1,2,4,__UINT64_MAX__},active[]{1,2,9,16,17,31,37};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes){memory_budget sm{roomy};load_options options{.memory=&sm,.storage=pool,.genomes=mode};
    {graph source{};error err{};REQUIRE(fixture(source,options,err,0,false,false));tree_fitch owner{};REQUIRE(owner.initialize(source,options,err));frozen before{source};
      for(auto width:widths){memory_budget memory{roomy};auto out=options;out.memory=&memory;
        {graph rejected{};fitch_metrics m{};const fitch_options algorithm{.tile_sites=width,.genome_access=fitch_genome_access::stream_bulk,
            .emission=fitch_emission::transition_journal,.max_journal_entries=0};
          CHECK(!owner.reassign(rejected,out,algorithm,m,err)&&err.code==errc::resource_limit);const auto span=width<7?width:7;
          uint64_t overrides{};for(uint64_t n=0;n<source.nodes.size();++n)if(source.nodes[n].kind==node_kind::leaf){auto cursor=source.genome_storage.begin(source.nodes[n].genome);genome_entry entry{};
            while(source.genome_storage.next(cursor,entry))overrides+=uint64_t(entry.position<=int32_t(active[span-1]));}
          CHECK(m.dp_passes==1&&m.leaf_projection.cells==4*span&&m.leaf_projection.reference_fill_cells==4*span&&
            m.leaf_projection.reference_fill_bytes==4*span&&m.leaf_projection.sparse_overrides==overrides&&m.leaf_projection.reference_template_bytes==span);
          CHECK(m.journal.limit==0&&!m.journal.entries&&!m.journal.scattered_records&&!m.payload_copied_bytes&&!rejected.memory&&!rejected.finalized);
        }CHECK(!memory.current()&&!memory.scratch_current()&&before.unchanged(source));
      }
      // DIAGNOSTIC ONLY: deliberately violate the frozen-source premise using
      // an otherwise valid ordered public genome handle. No accepted-science
      // or old-policy-equivalence claim is made for this corrupted source.
      genome_entry corrupted[]{{1,1},{5,1},{17,1},{37,1}};genome_handle handle{};
      REQUIRE(source.genome_storage.from_entries(corrupted,4,handle,err));source.nodes[2].genome=handle;
      {memory_budget validation{roomy};auto verify=options;verify.memory=&validation;CHECK(!validate_semantics(source,verify,err)&&err.code==errc::invalid_graph);}
      frozen after_corruption{source};memory_budget memory{roomy};auto out=options;out.memory=&memory;
      {graph rejected{};fitch_metrics m{};CHECK(!owner.reassign(rejected,out,{.tile_sites=4,.genome_access=fitch_genome_access::stream_bulk,
            .emission=fitch_emission::transition_journal},m,err)&&err.code==errc::invalid_graph);
        // The first leaf row was physically filled at {1,2,9,16}. Position1
        // patched successfully; position2 is a confirmed reference gap before
        // the unmapped position5. Neither a patch nor trailing cells are earned.
        CHECK(m.leaf_projection.reference_fill_cells==4&&m.leaf_projection.reference_fill_bytes==4&&m.leaf_projection.cells==2&&
          m.leaf_projection.sparse_overrides==1&&m.leaf_projection.reference_template_bytes==4&&!m.node_site_cells&&!m.leaf_lookups);
        CHECK(!rejected.memory&&!m.journal.entries&&!m.journal.scattered_records);
      }CHECK(!memory.current()&&!memory.scratch_current()&&after_corruption.unchanged(source));
    }CHECK(!sm.current()&&!sm.scratch_current());
  }
}
} // namespace
int main(){crossing();corruptions();quotas();cap_prefix();if(!failures)printf("Fitch bulk independent actual-UA/canonical/fill/patch/prefix/quota tests passed\n");return failures?1:0;}
