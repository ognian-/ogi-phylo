#include "fitch_fixture.hpp"

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Fitch journal assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t roomy=uint64_t{32}<<20,reference_sites=37;
constexpr fitch_genome_access accesses[]{fitch_genome_access::point,fitch_genome_access::stream};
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

void query(const graph& source,tree_fitch& owner,const load_options& out,const dense& expected,uint64_t width,fitch_genome_access access,fitch_emission emission,uint64_t cap){
  memory_budget memory{roomy};auto options=out;options.memory=&memory;error err{};frozen source_before{source};
  {graph output{};fitch_metrics m{};const fitch_options algorithm{.tile_sites=width,.genome_access=access,.emission=emission,.max_journal_entries=cap};
    const bool okay=owner.reassign(output,options,algorithm,m,err);if(!okay)printf("journal reassign %u: %s\n",unsigned(err.code),err.message);REQUIRE(okay);
    CHECK(exact(source,output,expected));metrics(source,expected,m,algorithm);CHECK(!memory.scratch_current());frozen output_before{output};
    for(auto verify_access:accesses)for(auto verify_emission:emissions){memory_budget scratch{roomy};auto vo=out;vo.memory=&scratch;
      // A constructed nonzero candidate is still valid with generation cap0.
      const fitch_options va{.tile_sites=width,.genome_access=verify_access,.emission=verify_emission,.max_journal_entries=0};
      fitch_validation_metrics v{};CHECK(owner.verify(output,vo,va,err,&v));CHECK(v.score==expected.score&&v.ua_score==expected.ua&&v.node_site_cells==v.nodes*v.active_sites);
      CHECK(!scratch.current()&&!scratch.scratch_current()&&source_before.unchanged(source)&&output_before.unchanged(output));}
  }CHECK(!memory.current()&&!memory.scratch_current()&&source_before.unchanged(source));
}
void crossing(){
  constexpr uint64_t widths[]{1,4,__UINT64_MAX__};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(unsigned variant=0;variant<7;++variant){
    memory_budget source_memory{roomy};load_options options{.memory=&source_memory,.storage=pool,.genomes=mode,.force_hash_collisions=bool(variant&1)};
    {graph source{};error err{};const unsigned shape=variant==1?1:variant==2?2:0;const bool boundary=variant==2||variant==6;
      const unsigned pattern=variant==3?1:variant==4?2:variant==5?3:0;
      REQUIRE(fixture(source,options,err,shape,boundary,bool(variant&1),pattern));tree_fitch owner{};REQUIRE(owner.initialize(source,frozen_options(source,options,boundary),err));
      dense expected{};REQUIRE(oracle(source,expected));if(variant==3)CHECK(expected.score==0&&expected.source_score>0);if(variant==4)CHECK(!expected.source_score&&!expected.score);
      for(auto width:widths)for(auto access:accesses)for(auto emission:emissions)
        query(source,owner,options,expected,width,access,emission,emission==fitch_emission::two_pass?0:expected.score);
    }CHECK(!source_memory.current()&&!source_memory.scratch_current());
  }
  for(auto source_pool:fitch_test::pools)for(auto output_pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(bool reordered:fitch_test::booleans){
    memory_budget source_memory{roomy};load_options options{.memory=&source_memory,.storage=source_pool,.genomes=mode,.force_hash_collisions=reordered};
    {graph source{};error err{};REQUIRE(fitch_test::fixture(source,options,err,reordered));tree_fitch owner{};REQUIRE(owner.initialize(source,options,err));dense expected{};REQUIRE(oracle(source,expected));
      CHECK(expected.source_score!=source.mutations.size()&&expected.score<expected.source_score);
      auto output=options;output.storage=output_pool;output.genomes=mode==genome_mode::shared?genome_mode::copied:genome_mode::shared;
      for(auto access:accesses)for(auto emission:emissions)query(source,owner,output,expected,4,access,emission,__UINT64_MAX__);
    }CHECK(!source_memory.current());
  }
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(bool inherited:fitch_test::booleans){
    memory_budget source_memory{roomy};load_options options{.memory=&source_memory,.storage=pool,.genomes=mode};
    {graph source{};error err{};REQUIRE(boundary_fixture(source,options,err,inherited));tree_fitch owner{};REQUIRE(owner.initialize(source,frozen_options(source,options,inherited),err));
      dense expected{};REQUIRE(oracle(source,expected));CHECK(expected.score==uint64_t(!inherited)&&expected.source_score==expected.score&&expected.ua==expected.score&&expected.source_ua==expected.score);
      for(auto access:accesses)for(auto emission:emissions)query(source,owner,options,expected,__UINT64_MAX__,access,emission,inherited?0:1);
    }CHECK(!source_memory.current());
  }
}

void caps_and_quotas(){
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes){memory_budget source_memory{roomy},candidate_memory{roomy};
    load_options options{.memory=&source_memory,.storage=pool,.genomes=mode};auto output_options=options;output_options.memory=&candidate_memory;
    {graph source{},candidate{};error err{};REQUIRE(fixture(source,options,err,1,true,true));tree_fitch owner{};REQUIRE(owner.initialize(source,frozen_options(source,options,true),err));
      dense expected{};REQUIRE(oracle(source,expected));REQUIRE(expected.score>0&&expected.source_score>expected.score);frozen source_before{source};
      const fitch_options algorithm{.tile_sites=4,.genome_access=fitch_genome_access::stream,.emission=fitch_emission::transition_journal,.max_journal_entries=__UINT64_MAX__};
      fitch_metrics m{};REQUIRE(owner.reassign(candidate,output_options,algorithm,m,err));frozen candidate_before{candidate};
      const uint64_t caps[]{0,expected.score-1};for(auto access:accesses)for(uint64_t cap:caps){
        memory_budget memory{roomy};auto out=options;out.memory=&memory;auto limited=algorithm;limited.genome_access=access;limited.max_journal_entries=cap;
        {graph rejected{};CHECK(!owner.reassign(rejected,out,limited,m,err)&&err.code==errc::resource_limit);
          journal_shape(m,limited.emission,cap,false);CHECK(m.dp_passes==1&&m.journal.entries==cap&&m.score>=m.journal.entries&&m.score<=m.journal.entries+1);
          CHECK(!m.journal.scattered_records&&!rejected.memory&&!rejected.finalized);}
        CHECK(!memory.current()&&!memory.scratch_current()&&source_before.unchanged(source));}
      uint64_t peak{};
      {memory_budget memory{roomy};auto out=options;out.memory=&memory;{graph result{};REQUIRE(owner.reassign(result,out,algorithm,m,err));peak=memory.peak();}CHECK(!memory.current());}
      for(bool short_one:fitch_test::booleans){memory_budget memory{peak-uint64_t(short_one)};auto out=options;out.memory=&memory;
        {graph result{};const bool okay=owner.reassign(result,out,algorithm,m,err);CHECK(okay!=short_one);if(!okay)CHECK(err.code==errc::resource_limit);}
        CHECK(!memory.current()&&!memory.scratch_current()&&source_before.unchanged(source));}
      // Invalid policy resets metrics before any scratch, even verify and a
      // candidate whose valid generation-only cap is already zero.
      {memory_budget memory{roomy};auto out=options;out.memory=&memory;auto bad=algorithm;bad.emission=static_cast<fitch_emission>(99);graph rejected{};
        m.nodes=99;m.journal.entries=99;CHECK(!owner.reassign(rejected,out,bad,m,err)&&err.code==errc::invalid_graph&&empty_journal(m.journal));
        fitch_validation_metrics v{};v.nodes=99;CHECK(!owner.verify(candidate,out,bad,err,&v)&&err.code==errc::invalid_graph&&!v.nodes);
        CHECK(!memory.current()&&!memory.allocation_count()&&!memory.peak()&&source_before.unchanged(source)&&candidate_before.unchanged(candidate));}
      // Legacy defaults and explicit two-pass/cap0 are allocation/work
      // identical; a journal limit is not a global mutation-output cap.
      memory_budget a_memory{roomy},b_memory{roomy};
      {graph a{},b{};auto ao=options;ao.memory=&a_memory;auto bo=options;bo.memory=&b_memory;fitch_metrics a_metrics{},b_metrics{};
        fitch_options a_algorithm{4,100,10000},b_algorithm=a_algorithm;b_algorithm.emission=fitch_emission::two_pass;b_algorithm.max_journal_entries=0;
        REQUIRE(owner.reassign(a,ao,a_algorithm,a_metrics,err)&&owner.reassign(b,bo,b_algorithm,b_metrics,err));CHECK(exact(source,a,expected)&&exact(source,b,expected));
        CHECK(empty_journal(a_metrics.journal)&&empty_journal(b_metrics.journal)&&a_metrics.dp_passes==2&&b_metrics.dp_passes==2&&same_work(a_metrics.genome,b_metrics.genome));
        CHECK(a_memory.current()==b_memory.current()&&a_memory.peak()==b_memory.peak()&&a_memory.scratch_peak()==b_memory.scratch_peak()&&
          a_memory.allocation_count()==b_memory.allocation_count()&&a_memory.tracked_copy_bytes()==b_memory.tracked_copy_bytes());}
      CHECK(!a_memory.current()&&!b_memory.current()&&source_before.unchanged(source)&&candidate_before.unchanged(candidate));
    }CHECK(!source_memory.current()&&!candidate_memory.current());
  }
}
void mixed_batch(){
  constexpr uint32_t worker_counts[]{1,4};for(auto pool:fitch_test::pools)for(uint32_t workers:worker_counts){
    memory_budget source_memory{roomy},controller{roomy},m0{roomy},m1{roomy},m2{roomy},m3{roomy};memory_budget* memories[]{&m0,&m1,&m2,&m3};
    load_options options{.memory=&source_memory,.storage=pool};
    {graph sources[2]{},outputs[4]{};error err{};REQUIRE(fixture(sources[0],options,err,0,false,false,1)&&fixture(sources[1],options,err,0,false,false));
      tree_fitch owners[2]{};REQUIRE(owners[0].initialize(sources[0],options,err)&&owners[1].initialize(sources[1],options,err));frozen before0{sources[0]},before1{sources[1]};
      dense zero{};REQUIRE(oracle(sources[0],zero));CHECK(!zero.score&&zero.source_score>0);fitch_job jobs[4]{};
      for(unsigned i=0;i<4;++i){auto out=options;out.memory=memories[i];jobs[i]={.id=12+i,.owner=&owners[i?1:0],.output=&outputs[i],.options=out,
        .algorithm={.tile_sites=4,.genome_access=fitch_genome_access::stream,.emission=fitch_emission::transition_journal,.max_journal_entries=0}};}
      fitch_batch_metrics batch{};CHECK(!fitch_batch(jobs,4,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{1}<<30},batch,err)&&err.code==errc::resource_limit);
      CHECK(batch.submitted==4&&batch.succeeded==1&&batch.failed==3&&!batch.cancelled&&batch.peak_active_job_lifetimes>=1&&batch.peak_active_job_lifetimes<=workers);
      CHECK(jobs[0].status==fitch_job_status::succeeded&&exact(sources[0],outputs[0],zero)&&jobs[0].reassignment.journal.limit==0);
      for(unsigned i=1;i<4;++i)CHECK(jobs[i].status==fitch_job_status::failed&&!outputs[i].finalized&&jobs[i].reassignment.journal.entries==0&&!jobs[i].reassignment.journal.scattered_records);
      CHECK(!controller.current()&&!controller.scratch_current()&&before0.unchanged(sources[0])&&before1.unchanged(sources[1]));
    }CHECK(!source_memory.current()&&!controller.current()&&!m0.current()&&!m1.current()&&!m2.current()&&!m3.current());
  }
}
} // namespace
int main(){crossing();caps_and_quotas();mixed_batch();if(!failures)printf("Fitch journal independent actual-UA/canonical/cap/quota/mixed-batch tests passed\n");return failures?1:0;}
