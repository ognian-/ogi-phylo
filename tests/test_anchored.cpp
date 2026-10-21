#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored.hpp>

using namespace fitch_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Anchored assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
constexpr uint64_t none=__UINT64_MAX__;
// UA -> boundary(GCT) -> balanced A/C/A/C clade, plus an exterior leaf.
// Site2 is inherited solely from the boundary; site3 normalizes 4 -> 1.
constexpr uint64_t parents[]{none,0,1,2,2,3,3,4,4,1};
constexpr int32_t states[10][3]{{0,0,0},{2,1,3},{2,1,3},{2,1,3},{2,1,3},
  {0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,0,0}};
bool anchor_fixture(graph& g,const load_options& o,error& err){
  uint64_t changes{};for(uint64_t n=1;n<10;++n)for(unsigned p=0;p<3;++p)changes+=states[n][p]!=states[parents[n]][p];
  if(!g.initialize({.nodes=10,.edges=9,.mutations=changes,.alleles=changes,.strings=64,.samples=5,.annotations=1},o,err))return false;
  for(unsigned i=0;i<64;++i)g.strings[i]=uint8_t(i+32);g.strings[0]=g.strings[1]=g.strings[2]='A';
  g.reference_sequence={0,3};g.reference_id={3,4};g.newick={7,4};g.annotations[0]={40,8};
  uint64_t child_count[10]{},clade[10]{},sample{},m{};for(uint64_t n=1;n<10;++n)++child_count[parents[n]];
  for(uint64_t n=0;n<10;++n){auto& v=g.nodes[n];v.source_id=n%2?-17:991;v.label={32,7};v.annotation_count=1;
    if(!child_count[n]){g.strings[16+sample*2]='l';g.strings[17+sample*2]=uint8_t('0'+sample);g.samples[sample]={16+sample*2,2};
      v.samples_begin=sample;v.sample_count=1;v.compat_sample_present=true;v.compat_sample=g.samples[sample++];}
    if(!n)continue;auto& e=g.edges[n-1];e={.source_id=n%2?-99:711,.parent=parents[n],.child=n,.clade=clade[parents[n]]++,
      .mutation_begin=m,.weight=n==2?-0.0f:float(n+1)};
    for(unsigned p=0;p<3;++p)if(states[n][p]!=states[parents[n]][p]){g.mutations[m]={.position=int32_t(p+1),.parent=states[parents[n]][p],
      .reference=0,.has_reference=true,.alleles_begin=m,.allele_count=1};g.alleles[m++]=states[n][p];++e.mutation_count;}}
  return finalize_graph(g,o,err);
}
bool genome_equal(const graph& a,uint64_t x,const graph& b,uint64_t y){
  if(a.nodes[x].genome.count!=b.nodes[y].genome.count)return false;
  auto ac=a.genome_storage.begin(a.nodes[x].genome),bc=b.genome_storage.begin(b.nodes[y].genome);genome_entry ae{},be{};
  for(;;){const bool av=a.genome_storage.next(ac,ae),bv=b.genome_storage.next(bc,be);if(av!=bv)return false;if(!av)return true;
    if(ae.position!=be.position||ae.base!=be.base)return false;}
}
bool atlas_phases_fit(const anchored_source& atlas){
  const auto& m=atlas.metrics();
  // Successful phases are disjoint subsets of total. Subtract only after
  // checking the first bound, so a bad observation cannot wrap the assertion.
  return m.validation_ns<=m.total_ns&&m.plan_ns<=m.total_ns-m.validation_ns;
}
uint64_t score(const graph& g){uint64_t answer{};for(uint64_t e=0;e<g.edges.size();++e)for(int32_t p=1;p<=3;++p)
  answer+=base(g,g.edges[e].parent,p)!=base(g,g.edges[e].child,p);return answer;}
// Dense tiny four-state oracle, independent of both atlas and Fitch kernels.
bool optimum(const graph& in,const graph& out,uint64_t& total){
  total=0;if(in.nodes.size()!=out.nodes.size()||in.edges.size()!=out.edges.size())return false;
  for(int32_t p=1;p<=3;++p){uint64_t cost[32][4]{};uint8_t mask[32]{};int32_t chosen[32]{};
    if(in.nodes.size()>32)return false;
    for(uint64_t j=in.nodes.size();j-- >0;){const auto n=in.topological[j];uint64_t minimum=none;
      for(int32_t b=0;b<4;++b){uint64_t c{};if(in.nodes[n].kind==node_kind::leaf)c=base(in,n,p)==b?0:1000000;
        else for(uint64_t k=0;k<in.nodes[n].outgoing_count;++k){const auto child=in.edges[in.outgoing[in.nodes[n].outgoing_begin+k]].child;
          uint64_t best=none;for(int32_t d=0;d<4;++d){auto v=cost[child][d]+uint64_t(b!=d);if(v<best)best=v;}c+=best;}
        cost[n][b]=c;if(c<minimum){minimum=c;mask[n]=uint8_t(1u<<b);}else if(c==minimum)mask[n]|=uint8_t(1u<<b);}}
    total+=cost[in.root][base(in,in.root,p)];
    for(uint64_t j=0;j<in.nodes.size();++j){const auto n=in.topological[j];int32_t b=base(in,in.root,p);
      if(n!=in.root){b=chosen[in.edges[in.incoming[in.nodes[n].incoming_begin]].parent];if(!(mask[n]&(1u<<b))){b=0;while(!(mask[n]&(1u<<b)))++b;}}
      chosen[n]=b;if(base(out,n,p)!=b)return false;}}
  return score(out)==total;
}
struct record {
  memory_budget fm{uint64_t{16}<<20},nm{uint64_t{16}<<20},sm{uint64_t{16}<<20},om{uint64_t{16}<<20};
  graph fragment{},normalized{},snapshot{},output{};scored_spr_proposal proposals[8]{};
};
constexpr scored_spr_pair improve{4,7};
anchored_job make_job(record& r,const anchor_handle& h,uint64_t id,storage_backend pool,genome_mode mode){
  return {.id=id,.anchor=&h,.fragment=&r.fragment,.normalized=&r.normalized,.snapshot=&r.snapshot,.output=&r.output,
    .fragment_options={.memory=&r.fm,.storage=pool,.genomes=mode,.force_hash_collisions=true},
    .normalization_options={.memory=&r.nm,.storage=pool,.genomes=mode,.force_hash_collisions=true},
    .candidate_options={.snapshot={.memory=&r.sm,.storage=pool,.genomes=mode,.force_hash_collisions=true},
      .output={.memory=&r.om,.storage=pool,.genomes=mode,.force_hash_collisions=true},
      .seed=scored_spr_seed(1979,id),.max_attempts=8,.prescribed=&improve,.prescribed_count=1},
    .proposals=r.proposals,.proposal_capacity=8};
}
void extraction(storage_backend pool,genome_mode mode){
  memory_budget source_memory{uint64_t{32}<<20},atlas_memory{uint64_t{32}<<20},out_memory{uint64_t{16}<<20};
  load_options so{.memory=&source_memory};graph source{};error err{};CHECK(anchor_fixture(source,so,err));frozen saved{source};
  anchored_source atlas{};load_options ao{.memory=&atlas_memory,.storage=pool,.genomes=mode};CHECK(atlas.initialize(source,17,ao,err));
  CHECK(atlas.source()==&source&&atlas.generation()==17&&atlas.metrics().nodes==10&&atlas.metrics().leaves==5);
  CHECK(atlas_phases_fit(atlas));
  // Exercise warm successful teardown boundaries on both existing storage
  // backends/genome modes, without a clock hook or a minimum timing threshold.
  const auto atlas_owned=atlas_memory.current();
  for(unsigned repeat=0;repeat<32;++repeat){
    anchored_source warm{};CHECK(warm.initialize(source,100+repeat,ao,err));CHECK(atlas_phases_fit(warm));
  }
  CHECK(atlas_memory.current()==atlas_owned&&!atlas_memory.scratch_current()&&saved.unchanged(source));
  anchor_handle h{};CHECK(atlas.prepare_anchor(2,h,err)&&atlas.validate_anchor(h,err));
  CHECK(h.source_node()==2&&h.source_parent()==1&&h.source_edge()==1&&h.generation()==17);
  CHECK(atlas.subtree_nodes(2)==7&&atlas.subtree_leaves(2)==4&&h.preorder_end()-h.preorder_begin()==7);
  constexpr uint64_t expected[]{2,3,5,6,4,7,8};for(uint64_t i=0;i<7;++i){CHECK(atlas.preorder_node(h.preorder_begin()+i)==expected[i]);CHECK(atlas.preorder_rank(expected[i])==h.preorder_begin()+i);}
  graph out{};anchored_extraction_metrics m{};load_options oo{.memory=&out_memory,.storage=pool,.genomes=mode};
  CHECK(atlas.extract(h,out,oo,m,err)&&atlas.verify(h,out,oo,err));CHECK(m.nodes==8&&m.edges==7&&m.leaves==4&&out.root==0);
  CHECK(genome_equal(source,1,out,0)&&out.edges[0].clade==0&&score(out)==8);
  for(uint64_t i=0;i<7;++i){const auto original=expected[i];CHECK(genome_equal(source,original,out,i+1));
    CHECK(out.nodes[i+1].source_id==source.nodes[original].source_id&&same_text(source,source.nodes[original].label,out,out.nodes[i+1].label));}
  CHECK(out.nodes[0].kind==node_kind::ua&&base(out,0,2)==1);auto fixed=oo;fixed.root_boundary={&out.genome_storage,out.nodes[0].genome};CHECK(validate_semantics(out,fixed,err));
  anchor_handle bad{};CHECK(!atlas.prepare_anchor(source.root,bad,err)&&!atlas.prepare_anchor(10,bad,err)&&!atlas.validate_anchor(bad,err));
  anchored_source foreign{};CHECK(foreign.initialize(source,18,ao,err)&&!foreign.validate_anchor(h,err));
  CHECK(atlas_phases_fit(foreign));
  auto old=out.edges[0].clade;out.edges[0].clade=1;CHECK(!atlas.verify(h,out,oo,err));out.edges[0].clade=old;
  anchor_handle other{};CHECK(atlas.prepare_anchor(3,other,err)&&!atlas.verify(other,out,oo,err));CHECK(saved.unchanged(source));
}
void batch(storage_backend pool,genome_mode mode,uint32_t workers){
  memory_budget source_memory{uint64_t{32}<<20},atlas_memory{uint64_t{32}<<20},control{uint64_t{16}<<20};
  load_options so{.memory=&source_memory},ao{.memory=&atlas_memory,.storage=pool,.genomes=mode};graph source{};error err{};CHECK(anchor_fixture(source,so,err));
  anchored_source atlas{};CHECK(atlas.initialize(source,17,ao,err));anchor_handle h{};CHECK(atlas.prepare_anchor(2,h,err));frozen saved{source};
  record r[4]{};anchored_job jobs[4]{};for(unsigned i=0;i<4;++i)jobs[i]=make_job(r[i],h,3-i,pool,mode);
  anchored_batch_options o{.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{512}<<20};anchored_batch_metrics m{};
  CHECK(anchored_batch(atlas,jobs,4,o,m,err));CHECK(m.submitted==4&&m.succeeded==4&&m.improved==4&&!m.failed&&!m.cancelled&&m.workers_used==workers);
  for(unsigned i=0;i<4;++i){auto& j=jobs[i];uint64_t a{},b{};CHECK(j.status==anchored_job_status::succeeded&&j.candidate_status==scored_spr_status::scored);
    CHECK(j.original_score==8&&j.normalized_score==4&&j.selected_score==3&&j.improved&&j.selected_candidate&&j.selected==&r[i].output);
    CHECK(optimum(r[i].fragment,r[i].normalized,a)&&a==4&&optimum(r[i].snapshot,r[i].output,b)&&b==3);
    CHECK(genome_equal(source,1,r[i].normalized,0)&&genome_equal(source,1,r[i].output,0));}
  CHECK(control.current()==0&&saved.unchanged(source));
}
void failures_and_admission(){
  memory_budget source_memory{uint64_t{32}<<20},atlas_memory{uint64_t{32}<<20};load_options so{.memory=&source_memory},ao{.memory=&atlas_memory};
  graph source{};error err{};CHECK(anchor_fixture(source,so,err));anchored_source atlas{},foreign{};CHECK(atlas.initialize(source,17,ao,err)&&foreign.initialize(source,18,ao,err));
  anchor_handle h{},wrong{};CHECK(atlas.prepare_anchor(2,h,err)&&foreign.prepare_anchor(2,wrong,err));frozen saved{source};
  for(unsigned kind=0;kind<15;++kind){memory_budget control{uint64_t{16}<<20},tiny{1};record r[2]{};anchored_job jobs[]{make_job(r[0],h,0,storage_backend::chain,genome_mode::shared),make_job(r[1],h,1,storage_backend::chain,genome_mode::shared)};
    anchored_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{256}<<20};
    if(kind==0)jobs[0].anchor=&wrong;if(kind==1)jobs[0].anchor=nullptr;if(kind==2)jobs[1].id=0;if(kind==3)jobs[0].normalized=jobs[0].fragment;
    if(kind==4)jobs[1].output=jobs[0].fragment;if(kind==5)jobs[1].fragment_options.memory=&r[0].om;if(kind==6)jobs[0].normalization_options.memory=&source_memory;
    if(kind==7)jobs[0].candidate_options.snapshot.memory=&atlas_memory;if(kind==8)jobs[0].candidate_options.output.memory=&control;
    if(kind==9)jobs[1].proposals=jobs[0].proposals;if(kind==10)o.aggregate_owned_bytes=1;if(kind==11)o.workers=0;
    if(kind==12)jobs[0].fragment_options.memory=&tiny;if(kind==13)jobs[0].candidate_options.algorithm.max_node_site_work=0;
    if(kind==14)jobs[0].candidate_options.max_attempts=0;
    anchored_batch_metrics m{};CHECK(!anchored_batch(atlas,jobs,2,o,m,err));CHECK(control.current()==0&&saved.unchanged(source));
    for(const auto& j:jobs)CHECK(j.status!=anchored_job_status::running);}
  uint64_t reserved{};
  {memory_budget control{uint64_t{16}<<20};record r{};auto j=make_job(r,h,0,storage_backend::chain,genome_mode::shared);anchored_batch_metrics m{};
    anchored_batch_options o{.memory=&control,.aggregate_owned_bytes=uint64_t{128}<<20};CHECK(anchored_batch(atlas,&j,1,o,m,err));reserved=m.aggregate_reserved_bytes;}
  for(bool short_one:booleans){memory_budget control{uint64_t{16}<<20};record r{};auto j=make_job(r,h,0,storage_backend::chain,genome_mode::shared);anchored_batch_metrics m{};
    anchored_batch_options o{.memory=&control,.aggregate_owned_bytes=reserved-uint64_t(short_one)};CHECK(anchored_batch(atlas,&j,1,o,m,err)!=short_one);
    if(short_one)CHECK(!m.submitted&&err.code==errc::resource_limit&&!r.fm.current()&&!r.nm.current()&&!r.sm.current()&&!r.om.current());}
  {memory_budget control{uint64_t{16}<<20};record r{};auto j=make_job(r,h,0,storage_backend::chain,genome_mode::shared);ogi::stop_source stop{};CHECK(stop.request_stop());
    anchored_batch_options o{.memory=&control,.aggregate_owned_bytes=uint64_t{128}<<20,.cancellation=stop.get_token()};anchored_batch_metrics m{};
    CHECK(!anchored_batch(atlas,&j,1,o,m,err)&&m.cancelled==1&&!m.succeeded&&control.current()==0);}
}
void exhausted_and_lifetime(){record retained{};error err{};
  {memory_budget sm{uint64_t{32}<<20},am{uint64_t{32}<<20},control{uint64_t{16}<<20};load_options so{.memory=&sm},ao{.memory=&am};graph source{};CHECK(anchor_fixture(source,so,err));
    anchored_source atlas{};CHECK(atlas.initialize(source,17,ao,err));anchor_handle leaf{};CHECK(atlas.prepare_anchor(5,leaf,err));
    auto j=make_job(retained,leaf,0,storage_backend::chain,genome_mode::shared);j.candidate_options.prescribed=nullptr;j.candidate_options.prescribed_count=0;
    anchored_batch_options o{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};anchored_batch_metrics m{};
    CHECK(anchored_batch(atlas,&j,1,o,m,err)&&m.exhausted==1&&j.candidate_status==scored_spr_status::exhausted);
    CHECK(!j.improved&&!j.selected_candidate&&j.selected==&retained.normalized&&j.original_score==2&&j.selected_score==2);}
  auto o=load_options{.memory=&retained.nm};o.root_boundary={&retained.normalized.genome_storage,retained.normalized.nodes[0].genome};
  CHECK(validate_semantics(retained.normalized,o,err)&&base(retained.normalized,0,2)==1&&base(retained.normalized,1,1)==0);
}
}
int main(){constexpr uint32_t worker_counts[]{1,4};for(auto pool:pools)for(auto mode:modes){extraction(pool,mode);for(uint32_t workers:worker_counts)batch(pool,mode,workers);}
  failures_and_admission();exhausted_and_lifetime();if(!failures)printf("Anchored atlas/extraction/planned jobs independent science passed\n");return failures?1:0;}
