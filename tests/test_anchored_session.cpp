#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored_session.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Anchored session assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint64_t roots[]{2,3,2,3};
// Repeated, nested and disjoint clades plus a singleton; every slot changes
// anchors across waves while its four graph owners and budgets are reused.
constexpr uint64_t scheduled_roots[]{2,3,4,9, 4,2,3,2, 3,4,2,9, 2,4,3,2};
constexpr scored_spr_pair improvement{4,7};
constexpr anchored_publication_policy publication_policies[]{
  anchored_publication_policy::strict_improvement,anchored_publication_policy::collect_scored_variant};
struct link {uint64_t parent{},child{},clade{};float weight{};};
struct model {uint64_t nodes{},edges{};int32_t states[32][3]{};uint8_t names[32]{};link links[32]{};};
uint32_t bits(float x){uint32_t result{};memcpy(&result,&x,4);return result;}
bool emit(const model& value,graph& g,const load_options& options,error& err){
  uint64_t mutations{},samples{};
  for(uint64_t n=0;n<value.nodes;++n)samples+=value.names[n]!=0;
  for(uint64_t e=0;e<value.edges;++e)for(unsigned p=0;p<3;++p)
    mutations+=value.states[value.links[e].parent][p]!=value.states[value.links[e].child][p];
  if(!g.initialize({.nodes=value.nodes,.edges=value.edges,.mutations=mutations,.alleles=mutations,
      .strings=3+samples,.samples=samples},options,err))return false;
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  uint64_t sample{},mutation{};
  for(uint64_t n=0;n<value.nodes;++n){auto& out=g.nodes[n];out.source_id=int64_t(n);
    if(value.names[n]){g.strings[3+sample]=value.names[n];g.samples[sample]={3+sample,1};
      out.compat_sample_present=true;out.compat_sample=g.samples[sample];out.samples_begin=sample++;out.sample_count=1;}}
  for(uint64_t e=0;e<value.edges;++e){const auto& in=value.links[e];auto& out=g.edges[e];
    out={.source_id=int64_t(e),.parent=in.parent,.child=in.child,.clade=in.clade,.mutation_begin=mutation,.weight=in.weight};
    for(unsigned p=0;p<3;++p){const auto a=value.states[in.parent][p],b=value.states[in.child][p];if(a==b)continue;
      g.mutations[mutation]={.position=int32_t(p+1),.parent=a,.reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++]=b;++out.mutation_count;}}
  return finalize_graph(g,options,err);
}
bool fixture(graph& g,const load_options& options,error& err,bool zero=false){
  model value{};value.nodes=10;value.edges=9;
  constexpr uint64_t parent[]{none,0,1,2,2,3,3,4,4,1};
  constexpr int32_t states[10][3]{{0,0,0},{2,1,3},{2,1,3},{2,1,3},{2,1,3},
    {0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,0,0}};
  uint64_t clade[10]{};for(uint64_t n=0;n<10;++n){for(unsigned p=0;p<3;++p)value.states[n][p]=zero?0:states[n][p];
    if(n)value.links[n-1]={parent[n],n,clade[parent[n]]++,n==2?-0.0f:float(n+1)};}
  constexpr uint64_t leaves[]{5,6,7,8,9};for(unsigned i=0;i<5;++i)value.names[leaves[i]]=uint8_t('a'+i);
  return emit(value,g,options,err);
}
bool multifurcating_fixture(graph& g,const load_options& options,error& err){
  model value{};value.nodes=9;value.edges=8;
  constexpr uint64_t parent[]{none,0,1,2,3,3,2,2,1};
  constexpr int32_t states[9][3]{{0,0,0},{2,1,3},{2,1,3},{2,1,3},
    {0,1,0},{1,1,0},{0,1,0},{1,1,0},{0,0,0}};
  uint64_t clade[9]{};for(uint64_t n=0;n<9;++n){for(unsigned p=0;p<3;++p)value.states[n][p]=states[n][p];
    if(n)value.links[n-1]={parent[n],n,clade[parent[n]]++,1.0f};}
  constexpr uint64_t leaves[]{4,5,6,7,8};for(unsigned i=0;i<5;++i)value.names[leaves[i]]=uint8_t('a'+i);
  return emit(value,g,options,err);
}
// The clade's preorder IDs1..7 have topology (A,(A,(C,C))). With the
// unchanged G,C,T parent, optimum score is3. SPR{6,2} separates the C leaves
// (score4); SPR{4,2} groups A leaves and ties at3. IDs are runtime, not labels.
bool optimized_fixture(graph& g,const load_options& options,error& err){
  model value{};value.nodes=10;value.edges=9;
  constexpr uint64_t parent[]{none,0,1,2,2,4,4,6,6,1};
  constexpr int32_t states[10][3]{{0,0,0},{2,1,3},{0,1,0},{0,1,0},{0,1,0},
    {0,1,0},{1,1,0},{1,1,0},{1,1,0},{0,0,0}};
  uint64_t clade[10]{};for(uint64_t n=0;n<10;++n){for(unsigned p=0;p<3;++p)value.states[n][p]=states[n][p];
    if(n)value.links[n-1]={parent[n],n,clade[parent[n]]++,float(n+1)};}
  constexpr uint64_t leaves[]{3,5,7,8,9};for(unsigned i=0;i<5;++i)value.names[leaves[i]]=uint8_t('a'+i);
  return emit(value,g,options,err);
}
// Independent tiny full S[anchor := replacement] reconstruction: concrete
// original-reference states and source runtime node/edge maps, no merge keys.
bool full_variant(const graph& source,const anchored_source& atlas,const anchor_handle& anchor,
                  const graph& replacement,graph& out,const load_options& options,error& err){
  model value{};uint64_t source_map[32]{},local_map[32]{};
  auto outside=[&](uint64_t n){const auto rank=atlas.preorder_rank(n);return rank<anchor.preorder_begin()||rank>=anchor.preorder_end();};
  auto copy=[&](const graph& g,uint64_t n,uint64_t at){for(unsigned p=0;p<3;++p)value.states[at][p]=fitch_test::base(g,n,int32_t(p+1));
    if(g.nodes[n].kind==node_kind::leaf)value.names[at]=g.strings[g.nodes[n].compat_sample.offset];};
  for(uint64_t n=0;n<source.nodes.size();++n)if(outside(n)){source_map[n]=value.nodes;copy(source,n,value.nodes++);}
  for(uint64_t n=1;n<replacement.nodes.size();++n){local_map[n]=value.nodes;copy(replacement,n,value.nodes++);}
  for(uint64_t e=0;e<source.edges.size();++e){const auto& old=source.edges[e];if(!outside(old.child))continue;
    value.links[value.edges++]={source_map[old.parent],source_map[old.child],old.clade,old.weight};}
  for(uint64_t e=0;e<replacement.edges.size();++e){const auto& old=replacement.edges[e];
    value.links[value.edges++]={old.parent?local_map[old.parent]:source_map[anchor.source_parent()],local_map[old.child],
      old.parent?old.clade:source.edges[anchor.source_edge()].clade,old.weight};}
  return emit(value,out,options,err);
}
bool same_graph(const graph& a,const graph& b){
  if(a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||a.mutations.size()!=b.mutations.size())return false;
  for(uint64_t n=0;n<a.nodes.size();++n){if(a.nodes[n].kind!=b.nodes[n].kind||
      !fitch_test::same_text(a,a.nodes[n].compat_sample,b,b.nodes[n].compat_sample))return false;
    for(int32_t p=1;p<=3;++p)if(fitch_test::base(a,n,p)!=fitch_test::base(b,n,p))return false;}
  for(uint64_t e=0;e<a.edges.size();++e){const auto& x=a.edges[e];const auto& y=b.edges[e];
    if(x.parent!=y.parent||x.child!=y.child||x.clade!=y.clade||bits(x.weight)!=bits(y.weight)||x.mutation_count!=y.mutation_count)return false;}
  return true;
}
bool same_occurrences(const merge_dag& a,const merge_dag& b){
  if(a.node_count()!=b.node_count()||a.edge_count()!=b.edge_count())return false;uint64_t map[64]{};
  for(uint64_t i=0;i<a.node_count();++i){const auto& x=a.node_at(i);bool found{};
    for(uint64_t j=0;j<b.node_count();++j){const auto& y=b.node_at(j);if(x.kind==y.kind&&x.genome==y.genome&&
        x.partition==y.partition&&x.sample==y.sample&&x.leaves==y.leaves){if(x.source_count!=y.source_count)return false;map[i]=j;found=true;break;}}
    if(!found)return false;}
  for(uint64_t i=0;i<a.edge_count();++i){const auto& x=a.edge_at(i);bool found{};
    for(uint64_t j=0;j<b.edge_count();++j){const auto& y=b.edge_at(j);if(map[x.parent]==y.parent&&map[x.child]==y.child){
      if(x.source_count!=y.source_count||bits(x.weight)!=bits(y.weight))return false;found=true;break;}}if(!found)return false;}
  return true;
}
anchored_session_options options(memory_budget& control,storage_backend pool=storage_backend::chain,
                                  genome_mode mode=genome_mode::shared,uint32_t workers=1){
  return {.graphs={.memory=&control,.storage=pool,.genomes=mode,.force_hash_collisions=true},
    .batch={.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{512}<<20},
    .roots=roots,.root_count=4,.waves=4,.width=4,.job_start=17,.generation=81,.max_attempts=8,
    .job_bytes=uint64_t{8}<<20,.merge_bytes=uint64_t{32}<<20};
}
bool wave(anchored_session& session,error& err){anchored_session_candidate specs[4]{};
  for(auto& spec:specs)spec={&improvement,1};return session.run_wave(err,specs,4);}
bool all_waves(anchored_session& session,error& err){for(unsigned i=0;i<4;++i)if(!wave(session,err))return false;return true;}
// Compare ACTUAL session canonical occurrences against independently rebuilt
// full variants ingested through the ordinary merge API, after every wave.
void successful(storage_backend pool,genome_mode mode,uint32_t workers){
  memory_budget source_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},expected_memory{uint64_t{32}<<20};
  memory_budget actual_memory{uint64_t{32}<<20},snapshot_memory{uint64_t{32}<<20};
  graph source{},actual{},expected_snapshot{};load_options source_options{.memory=&source_memory};error err{};
  CHECK(fixture(source,source_options,err));
  merge_dag ordinary{};auto eo=source_options;eo.memory=&expected_memory;eo.storage=pool;eo.genomes=mode;eo.force_hash_collisions=true;
  CHECK(ordinary.initialize(eo,err)&&ordinary.add(source,err));
  {
    anchored_session session{};auto o=options(control,pool,mode,workers);CHECK(session.initialize(source,o,err));
    CHECK(session.source()==&source&&session.atlas()&&session.metrics().generation==81);
    size_t anchor_count{};const auto* fixed=session.anchors(anchor_count);CHECK(fixed&&anchor_count==4);
    if(fixed)for(unsigned i=0;i<4;++i)CHECK(fixed[i].source_node()==roots[i]&&fixed[i].generation()==81);
    fitch_test::frozen saved{source};const graph* addresses[16]{};uint64_t cumulative_allocations[16]{},cumulative_copies[16]{};
    for(unsigned w=0;w<4;++w){CHECK(wave(session,err));size_t count{};const auto* jobs=session.last_wave(count);CHECK(count==4);
      for(size_t slot=0;jobs&&slot<count;++slot){const auto& j=jobs[slot];CHECK(j.id==17+w*4+slot&&j.anchor->generation()==81);
        CHECK(j.status==anchored_job_status::succeeded&&j.improved&&j.selected);
        CHECK(j.original_score==(slot%2?4:8)&&j.normalized_score==(slot%2?3:4)&&j.selected_score==3);
        CHECK(j.selected_candidate==!(slot%2));CHECK(!j.candidate_options.prescribed&&!j.candidate_options.prescribed_count);
        CHECK(j.candidate.initial_state==scored_spr_seed(1979,j.id));
        const graph* phases[]{j.fragment,j.normalized,j.snapshot,j.output};
        for(unsigned p=0;p<4;++p){if(w)CHECK(phases[p]==addresses[slot*4+p]);addresses[slot*4+p]=phases[p];}
        memory_budget full_memory{uint64_t{16}<<20};graph full{};auto fo=source_options;fo.memory=&full_memory;
        CHECK(full_variant(source,*session.atlas(),*j.anchor,*j.selected,full,fo,err)&&ordinary.add(full,err));
      }
      CHECK(session.merge_owner()&&same_occurrences(*session.merge_owner(),ordinary));
      const auto* history=session.job_journal(count);CHECK(count==(w+1)*4);
      for(size_t slot=0;history&&slot<4;++slot){const auto& h=history[w*4+slot];CHECK(h.wave==w&&h.id==17+w*4+slot&&h.committed&&h.generation==81);
        CHECK(h.publication_kind==(slot%2?anchored_publication_kind::normalized:anchored_publication_kind::scored_candidate));
        CHECK(h.publication_score==h.selected_score);
        CHECK(h.proposal_begin==(w*4+slot)*8&&h.proposal_capacity==8);
        for(unsigned p=0;p<4;++p){cumulative_allocations[slot*4+p]+=h.allocation_delta[p];cumulative_copies[slot*4+p]+=h.copy_delta[p];
          CHECK(h.budgets[p].allocations==cumulative_allocations[slot*4+p]&&h.budgets[p].copies==cumulative_copies[slot*4+p]);}}
      const auto* rows=session.wave_journal(count);CHECK(count==w+1&&rows&&rows[w].completed&&rows[w].committed==4);
      if(rows)CHECK(rows[w].merge_graphs_before==1+w*4&&rows[w].merge_graphs_after==5+w*4&&rows[w].batch.succeeded==4);
      const auto m=session.metrics();CHECK(m.completed_waves==w+1&&m.committed==(w+1)*4&&m.generation==81);
      CHECK(m.publication_eligible==m.committed&&m.published_better==m.committed&&!m.published_equal&&!m.published_worse&&!m.skipped_exhausted);
      CHECK(m.owned_live_bytes==control.current()+source_memory.current()+m.merge_budget.current+
        session.graph_budget(0,0).current+session.graph_budget(0,1).current+session.graph_budget(0,2).current+session.graph_budget(0,3).current+
        session.graph_budget(1,0).current+session.graph_budget(1,1).current+session.graph_budget(1,2).current+session.graph_budget(1,3).current+
        session.graph_budget(2,0).current+session.graph_budget(2,1).current+session.graph_budget(2,2).current+session.graph_budget(2,3).current+
        session.graph_budget(3,0).current+session.graph_budget(3,1).current+session.graph_budget(3,2).current+session.graph_budget(3,3).current);
      CHECK(m.acquired_index_bytes>=m.retained_index_bytes&&m.acquired_virtual_bytes>=m.retained_virtual_bytes&&saved.unchanged(source));
      CHECK(session.merge_observations().graphs_added==ordinary.metrics.graphs_added&&session.merge_observations().anchored_successes==(w+1)*4);
      CHECK(session.merge_observations().anchored_local_nodes==(w+1)*20);
      CHECK(session.merge_observations().anchored_outside_nodes==(w+1)*20);
    }
    CHECK(!session.run_wave(err)&&!session.terminal());size_t log_count{};const auto* logs=session.proposals(log_count);CHECK(logs&&log_count==128);
    if(logs)for(unsigned w=0;w<4;++w)for(unsigned slot=0;slot<4;++slot)CHECK(logs[(w*4+slot)*8].src==4&&logs[(w*4+slot)*8].dst==7);
    auto ao=eo;ao.memory=&actual_memory;CHECK(session.snapshot_merged(actual,ao,err)&&session.terminal());
    CHECK(!session.snapshot_merged(expected_snapshot,{.memory=&snapshot_memory},err));CHECK(saved.unchanged(source));
  }
  auto so=eo;so.memory=&snapshot_memory;CHECK(ordinary.snapshot(expected_snapshot,so,err));
  CHECK(same_graph(actual,expected_snapshot)&&validate_semantics(actual,{.memory=&actual_memory},err));CHECK(control.current()==0);
}
void scheduled(storage_backend pool,genome_mode mode,uint32_t workers,anchored_publication_policy policy){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20},ordinary_memory{uint64_t{32}<<20};
  memory_budget final_memory{uint64_t{32}<<20},expected_memory{uint64_t{32}<<20};
  graph source{},final{},expected{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};
  load_options ordinary_options{.memory=&ordinary_memory,.storage=pool,.genomes=mode,.force_hash_collisions=true};
  merge_dag ordinary{};CHECK(ordinary.initialize(ordinary_options,err)&&ordinary.add(source,err));
  {
    uint64_t caller_roots[16]{};memcpy(caller_roots,scheduled_roots,sizeof(caller_roots));
    anchored_session session{};auto o=options(control,pool,mode,workers);o.roots=caller_roots;o.root_count=16;
    o.root_schedule=anchored_root_schedule::wave_major;o.publication_policy=policy;
    CHECK(session.initialize(source,o,err));size_t count{};const auto* handles=session.anchors(count);CHECK(handles&&count==16);
    if(handles)for(unsigned i=0;i<16;++i){const auto& a=handles[i];
      CHECK(a.source()==session.atlas()&&a.generation()==81&&a.source_node()==scheduled_roots[i]);
      CHECK(session.atlas()->validate_anchor(a,err)&&a.preorder_end()>a.preorder_begin());}
    // The entire future schedule is owned at initialization, not borrowed or
    // resolved from caller memory when later waves start.
    for(auto& root:caller_roots)root=0;
    const graph* addresses[16]{};const memory_budget* budgets[16]{};
    uint64_t allocations[16]{},copies[16]{},committed{},exhausted{};
    for(unsigned w=0;w<4;++w){CHECK(wave(session,err));const auto* jobs=session.last_wave(count);CHECK(jobs&&count==4);
      const auto* history=session.job_journal(count);CHECK(history&&count==(w+1)*4);
      for(unsigned slot=0;jobs&&history&&handles&&slot<4;++slot){const unsigned index=w*4+slot;
        const auto root=scheduled_roots[index];const auto& j=jobs[slot];const auto& h=history[index];
        const bool scored=root==2,improved=root!=9;
        const bool publish=policy==anchored_publication_policy::strict_improvement?improved:scored;
        const auto kind=publish?(scored?anchored_publication_kind::scored_candidate:anchored_publication_kind::normalized)
                               :anchored_publication_kind::none;
        CHECK(j.anchor==handles+index&&j.anchor->source_node()==root&&j.id==17+index);
        CHECK(j.status==anchored_job_status::succeeded&&j.improved==improved&&j.selected_candidate==scored);
        CHECK(j.candidate.initial_state==scored_spr_seed(1979,j.id));
        CHECK(j.candidate_status==(scored?scored_spr_status::scored:scored_spr_status::exhausted));
        CHECK(h.id==j.id&&h.wave==w&&h.source_node==root&&h.source_parent==j.anchor->source_parent());
        CHECK(h.source_edge==j.anchor->source_edge()&&h.generation==81&&h.preorder_begin==j.anchor->preorder_begin());
        CHECK(h.preorder_end==j.anchor->preorder_end()&&h.proposal_begin==index*8&&h.proposal_capacity==8);
        CHECK(h.committed==publish&&h.publication_kind==kind&&h.publication_score==(publish?3:0));
        const graph* phases[]{j.fragment,j.normalized,j.snapshot,j.output};
        const memory_budget* phase_budgets[]{j.fragment_options.memory,j.normalization_options.memory,
          j.candidate_options.snapshot.memory,j.candidate_options.output.memory};
        for(unsigned p=0;p<4;++p){const unsigned at=slot*4+p;
          if(w)CHECK(phases[p]==addresses[at]&&phase_budgets[p]==budgets[at]);
          addresses[at]=phases[p];budgets[at]=phase_budgets[p];
          allocations[at]+=h.allocation_delta[p];copies[at]+=h.copy_delta[p];
          CHECK(h.budgets[p].allocations==allocations[at]&&h.budgets[p].copies==copies[at]);}
        exhausted+=!scored;
        if(!publish)continue;++committed;memory_budget full_memory{uint64_t{16}<<20};graph full{};
        const auto* publication=kind==anchored_publication_kind::scored_candidate?j.output:j.normalized;
        CHECK(full_variant(source,*session.atlas(),*j.anchor,*publication,full,{.memory=&full_memory},err)&&ordinary.add(full,err));
      }
      CHECK(session.anchors(count)==handles&&count==16&&session.merge_owner()&&same_occurrences(*session.merge_owner(),ordinary));
      const auto m=session.metrics();CHECK(m.completed_waves==w+1&&m.committed==committed&&m.publication_eligible==committed);
      CHECK(m.published_better==committed&&!m.published_equal&&!m.published_worse&&m.exhausted==exhausted);
      CHECK(m.skipped_exhausted==(policy==anchored_publication_policy::collect_scored_variant?exhausted:0));
      CHECK(session.merge_observations().graphs_added==1+committed&&saved.unchanged(source));
      // A malformed next invocation neither consumes a schedule row nor
      // retires the previous generation's graph views.
      if(!w){anchored_session_candidate invalid[4]{};invalid[2].prescribed_count=1;
        const auto* first=jobs?jobs[0].fragment:nullptr;
        CHECK(!session.run_wave(err,invalid,4)&&session.last_wave(count)==jobs&&count==4);
        CHECK(first&&first->finalized&&session.metrics().attempted_waves==1);}
    }
    auto fo=ordinary_options;fo.memory=&final_memory;CHECK(session.snapshot_merged(final,fo,err));
  }
  auto eo=ordinary_options;eo.memory=&expected_memory;CHECK(ordinary.snapshot(expected,eo,err));
  CHECK(same_graph(final,expected)&&validate_semantics(final,{.memory=&final_memory},err)&&saved.unchanged(source));
  CHECK(control.current()==0);
}
void collection(storage_backend pool,genome_mode mode,uint32_t workers,bool optimized){
  constexpr uint64_t repeated[]{2,2,2,2};
  constexpr scored_spr_pair worse{6,2},equal{4,2},exhausted{0,0};
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20},ordinary_memory{uint64_t{32}<<20};
  memory_budget final_memory{uint64_t{32}<<20},expected_memory{uint64_t{32}<<20};
  graph source{},final{},expected{};error err{};
  CHECK(optimized?optimized_fixture(source,{.memory=&sm},err):fixture(source,{.memory=&sm},err));
  fitch_test::frozen saved{source};anchored_session session{};auto o=options(control,pool,mode,workers);
  o.publication_policy=anchored_publication_policy::collect_scored_variant;if(optimized)o.roots=repeated;
  CHECK(session.initialize(source,o,err));
  load_options ordinary_options{.memory=&ordinary_memory,.storage=pool,.genomes=mode,.force_hash_collisions=true};
  merge_dag ordinary{};CHECK(ordinary.initialize(ordinary_options,err)&&ordinary.add(source,err));
  for(unsigned w=0;w<4;++w){anchored_session_candidate specs[4]{};
    for(unsigned slot=0;slot<4;++slot)specs[slot]={optimized?(slot==3?&exhausted:slot==1?&equal:&worse):&improvement,1};
    CHECK(session.run_wave(err,specs,4));size_t count{};const auto* jobs=session.last_wave(count);CHECK(jobs&&count==4);
    const auto* history=session.job_journal(count);CHECK(history&&count==(w+1)*4);
    for(unsigned slot=0;jobs&&history&&slot<4;++slot){const auto& j=jobs[slot];const auto& h=history[w*4+slot];
      const bool skipped=optimized?slot==3:slot%2;CHECK(j.status==anchored_job_status::succeeded);
      CHECK(h.committed==!skipped&&h.publication_kind==(skipped?anchored_publication_kind::none:anchored_publication_kind::scored_candidate));
      CHECK(h.improved==!optimized&&j.improved==!optimized);
      if(optimized){CHECK(j.original_score==3&&j.normalized_score==3&&j.selected_score==3&&!j.selected_candidate);
        CHECK(j.selected==j.normalized);}
      if(skipped){CHECK(j.candidate_status==scored_spr_status::exhausted&&!h.publication_score);continue;}
      const uint64_t score=optimized?(slot==1?3:4):3;
      CHECK(j.candidate_status==scored_spr_status::scored&&h.publication_score==score&&j.candidate.reassignment.score==score);
      memory_budget full_memory{uint64_t{16}<<20};graph full{};
      CHECK(full_variant(source,*session.atlas(),*j.anchor,*j.output,full,{.memory=&full_memory},err)&&ordinary.add(full,err));
    }
    CHECK(session.merge_owner()&&same_occurrences(*session.merge_owner(),ordinary)&&saved.unchanged(source));
    const auto m=session.metrics();const uint64_t rounds=w+1;
    CHECK(m.completed_waves==rounds&&m.committed==rounds*(optimized?3:2)&&m.publication_eligible==m.committed);
    CHECK(m.improved==rounds*(optimized?0:4)&&m.published_better==rounds*(optimized?0:2));
    CHECK(m.published_equal==rounds*(optimized?1:0)&&m.published_worse==rounds*(optimized?2:0));
    CHECK(m.skipped_exhausted==rounds*(optimized?1:2)&&m.exhausted==m.skipped_exhausted);
    CHECK(session.merge_observations().graphs_added==1+m.committed);
  }
  auto final_options=ordinary_options;final_options.memory=&final_memory;
  auto expected_options=ordinary_options;expected_options.memory=&expected_memory;
  CHECK(session.snapshot_merged(final,final_options,err)&&ordinary.snapshot(expected,expected_options,err));
  CHECK(same_graph(final,expected)&&validate_semantics(final,final_options,err)&&saved.unchanged(source));
}
void collection_zero_ties(){
  constexpr uint64_t repeated[]{2,2,2,2};
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20},ordinary_memory{uint64_t{32}<<20};
  graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err,true));fitch_test::frozen saved{source};
  anchored_session session{};auto o=options(control);o.roots=repeated;o.batch.workers=4;
  o.publication_policy=anchored_publication_policy::collect_scored_variant;CHECK(session.initialize(source,o,err));
  merge_dag ordinary{};CHECK(ordinary.initialize({.memory=&ordinary_memory},err)&&ordinary.add(source,err));
  for(unsigned w=0;w<4;++w){CHECK(wave(session,err));size_t count{};const auto* jobs=session.last_wave(count);
    const auto* history=session.job_journal(count);CHECK(jobs&&history&&count==(w+1)*4);
    for(unsigned slot=0;jobs&&history&&slot<4;++slot){const auto& j=jobs[slot];const auto& h=history[w*4+slot];
      CHECK(!j.improved&&!j.selected_candidate&&j.selected==j.normalized&&h.committed&&!h.publication_score);
      CHECK(h.publication_kind==anchored_publication_kind::scored_candidate);
      memory_budget fm{uint64_t{16}<<20};graph full{};
      CHECK(full_variant(source,*session.atlas(),*j.anchor,*j.output,full,{.memory=&fm},err)&&ordinary.add(full,err));}
    CHECK(session.merge_owner()&&same_occurrences(*session.merge_owner(),ordinary)&&saved.unchanged(source));}
  const auto m=session.metrics();CHECK(m.committed==16&&m.publication_eligible==16&&m.published_equal==16);
  CHECK(!m.improved&&!m.published_better&&!m.published_worse&&!m.skipped_exhausted&&session.merge_observations().graphs_added==17);
}
void no_winner_and_preflight(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20},fm{uint64_t{16}<<20};graph source{},final{};error err{};
  CHECK(fixture(source,{.memory=&sm},err,true));anchored_session session{};auto o=options(control);CHECK(session.initialize(source,o,err));fitch_test::frozen saved{source};
  CHECK(wave(session,err));size_t count{};const auto* jobs=session.last_wave(count);const auto* first=jobs?jobs[0].fragment:nullptr;
  anchored_session_candidate invalid[4]{};invalid[2].prescribed_count=1;
  CHECK(!session.run_wave(err,invalid,4)&&!session.terminal());CHECK(session.last_wave(count)==jobs&&count==4&&first&&first->finalized);
  CHECK(!session.run_wave(err,invalid,3)&&session.last_wave(count)==jobs&&session.metrics().attempted_waves==1);
  for(unsigned i=1;i<4;++i)CHECK(wave(session,err));CHECK(session.metrics().committed==0&&session.merge_observations().graphs_added==1);
  CHECK(!session.metrics().publication_eligible&&!session.metrics().published_better&&!session.metrics().published_equal&&!session.metrics().published_worse);
  const auto* history=session.job_journal(count);if(history)for(size_t i=0;i<count;++i)
    CHECK(history[i].publication_kind==anchored_publication_kind::none&&!history[i].publication_score);
  CHECK(session.snapshot_merged(final,{.memory=&fm},err)&&saved.unchanged(source));
  memory_budget ordinary_memory{uint64_t{16}<<20},expected_memory{uint64_t{16}<<20};merge_dag ordinary{};graph expected{};
  CHECK(ordinary.initialize({.memory=&ordinary_memory},err)&&ordinary.add(source,err)&&
    ordinary.snapshot(expected,{.memory=&expected_memory},err)&&same_graph(expected,final));
}
void failures_and_aliases(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20},fm{uint64_t{16}<<20};graph source{};error err{};
  CHECK(fixture(source,{.memory=&sm},err));
  for(unsigned kind=0;kind<13;++kind){anchored_session session{};auto o=options(control);uint64_t invalid_roots[]{2,3,0,3};
    if(kind==0)o.width=0;if(kind==1)o.width=65;if(kind==2)o.waves=65;if(kind==3)o.root_count=3;
    if(kind==4)o.roots=nullptr;if(kind==5)o.job_start=none;if(kind==6)o.max_attempts=none;if(kind==7)o.job_bytes=none;
    if(kind==8)o.batch.aggregate_owned_bytes=1;if(kind==9)o.graphs.memory=&sm;if(kind==10)o.roots=invalid_roots;
    if(kind==11)o.graphs.root_boundary={&source.genome_storage,source.nodes[1].genome};
    if(kind==12)o.publication_policy=static_cast<anchored_publication_policy>(99);
    const auto allocations=control.allocation_count();CHECK(!session.initialize(source,o,err));CHECK(!session.run_wave(err));
    if(kind==12)CHECK(control.allocation_count()==allocations);}
  CHECK(control.current()==0);
  for(auto policy:publication_policies)for(bool changing:fitch_test::booleans){ogi::stop_source stop{};anchored_session session{};
    auto o=options(control);o.batch.cancellation=stop.get_token();o.publication_policy=policy;
    if(changing){o.roots=scheduled_roots;o.root_count=16;o.root_schedule=anchored_root_schedule::wave_major;}
    const uint64_t added=policy==anchored_publication_policy::strict_improvement?(changing?3:4):(changing?1:2);
    CHECK(session.initialize(source,o,err));
    fitch_test::frozen saved{source};CHECK(wave(session,err));CHECK(stop.request_stop());CHECK(!wave(session,err)&&session.terminal());
    CHECK(session.metrics().completed_waves==1&&session.metrics().committed==added&&session.merge_observations().graphs_added==1+added);
    size_t n{};const auto* rows=session.wave_journal(n);CHECK(n==2&&rows&&!rows[1].completed&&!rows[1].committed);
    const auto* records=session.job_journal(n);CHECK(n==8&&records);if(records)for(unsigned i=0;i<8;++i){
      const auto root=changing?scheduled_roots[i]:roots[i%4];
      CHECK(records[i].source_node==root);
      CHECK(records[i].committed==(i<4&&(policy==anchored_publication_policy::strict_improvement?root!=9:root==2)));
      if(i>=4)CHECK(records[i].publication_kind==anchored_publication_kind::none&&!records[i].publication_score);}
    graph final{};CHECK(!session.snapshot_merged(final,{.memory=&fm},err)&&saved.unchanged(source));}
  {anchored_session session{};CHECK(session.initialize(source,options(control),err)&&all_waves(session,err));size_t n{};const auto* jobs=session.last_wave(n);
    graph final{};CHECK(!session.snapshot_merged(final,{.memory=&sm},err)&&!session.snapshot_merged(final,{.memory=&control},err));
    if(jobs){CHECK(!session.snapshot_merged(*jobs[0].fragment,{.memory=&fm},err));
      CHECK(!session.snapshot_merged(final,{.memory=jobs[0].fragment_options.memory},err));}
    CHECK(!session.terminal()&&session.snapshot_merged(final,{.memory=&fm},err));}
}
void budgets(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));
  uint64_t admission{},private_peak{},final_peak{};
  {anchored_session session{};CHECK(session.initialize(source,options(control),err)&&all_waves(session,err));admission=session.metrics().aggregate_admission_bytes;
    for(unsigned slot=0;slot<4;++slot)for(unsigned p=0;p<4;++p){const auto v=session.graph_budget(slot,p);if(v.peak>private_peak)private_peak=v.peak;}
    memory_budget fm{uint64_t{16}<<20};graph final{};CHECK(session.snapshot_merged(final,{.memory=&fm},err));final_peak=fm.peak();}
  for(bool short_one:fitch_test::booleans){anchored_session session{};auto o=options(control);o.batch.aggregate_owned_bytes=admission-uint64_t(short_one);
    bool success=session.initialize(source,o,err);if(success)success=all_waves(session,err);CHECK(success!=short_one);if(!success)CHECK(err.code==errc::resource_limit);}
  for(bool short_one:fitch_test::booleans){anchored_session session{};auto o=options(control);o.job_bytes=private_peak-uint64_t(short_one);
    bool success=session.initialize(source,o,err);if(success)success=all_waves(session,err);CHECK(success!=short_one);if(!success)CHECK(err.code==errc::resource_limit);}
  for(bool short_one:fitch_test::booleans){anchored_session session{};CHECK(session.initialize(source,options(control),err)&&all_waves(session,err));
    memory_budget fm{final_peak-uint64_t(short_one)};graph final{};CHECK(session.snapshot_merged(final,{.memory=&fm},err)!=short_one);
    if(short_one)CHECK(session.terminal()&&err.code==errc::resource_limit);}
  {memory_budget common{uint64_t{128}<<20};graph original{};CHECK(fixture(original,{.memory=&common},err));const auto source_live=common.current();
    {anchored_session session{};CHECK(session.initialize(original,options(common),err)&&all_waves(session,err));}
    CHECK(common.current()==source_live&&validate_semantics(original,{.memory=&common},err));}
}
void later_candidate_failure(){
  constexpr uint64_t repeated_roots[]{2,2,2,2};constexpr scored_spr_pair retained_size{3,5},growing_size{5,3};
  constexpr uint64_t changing_roots[]{2,2,2,2, 2,2,2,3, 3,2,2,3, 2,3,2,3};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(auto policy:publication_policies)
  for(bool changing:fitch_test::booleans){
    memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
    CHECK(multifurcating_fixture(source,{.memory=&sm},err));anchored_session session{};auto o=options(control,pool,mode,4);
    o.roots=repeated_roots;o.algorithm.max_node_site_work=21;
    if(changing){o.roots=changing_roots;o.root_count=16;o.root_schedule=anchored_root_schedule::wave_major;}
    o.publication_policy=policy;
    CHECK(session.initialize(source,o,err));fitch_test::frozen saved{source};anchored_session_candidate specs[4]{};
    for(auto& s:specs)s={&retained_size,1};CHECK(session.run_wave(err,specs,4));
    const auto prior_graphs=session.merge_observations().graphs_added;const auto prior_committed=session.metrics().committed;
    for(unsigned i=0;i<3;++i)specs[i]={&growing_size,1};CHECK(!session.run_wave(err,specs,4)&&session.terminal());
    CHECK(err.code==errc::resource_limit&&session.metrics().completed_waves==1&&session.metrics().committed==prior_committed);
    CHECK(session.merge_observations().graphs_added==prior_graphs);size_t count{};const auto* jobs=session.last_wave(count);CHECK(count==4);
    if(jobs){for(unsigned i=0;i<3;++i)CHECK(jobs[i].status==anchored_job_status::failed);
      CHECK(jobs[3].anchor->source_node()==(changing?3:2));
      CHECK(jobs[3].status==anchored_job_status::succeeded&&jobs[3].selected&&jobs[3].selected->finalized);}
    const auto* history=session.job_journal(count);CHECK(count==8&&history);if(history)for(unsigned i=4;i<8;++i)
      CHECK(!history[i].committed&&history[i].publication_kind==anchored_publication_kind::none&&!history[i].publication_score);
    CHECK(saved.unchanged(source));
  }
}
void serial_publication_failure(){
  // A source node cap is an exact deterministic fault boundary, not an
  // allocation-failure hook. The first smaller-clade publication succeeds;
  // the next larger, topology-changing publication requires another node.
  constexpr uint64_t ordered_roots[]{3,2,3,2};
  constexpr uint64_t changing_roots[]{3,2,3,2, 4,3,2,9};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(bool changing:fitch_test::booleans){
    memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));
    anchored_session session{};auto o=options(control,pool,mode,4);o.roots=ordered_roots;o.graphs.max_nodes=11;
    if(changing){o.roots=changing_roots;o.root_count=8;o.waves=2;o.root_schedule=anchored_root_schedule::wave_major;}
    CHECK(session.initialize(source,o,err));fitch_test::frozen saved{source};CHECK(!wave(session,err)&&session.terminal());
    CHECK(err.code==errc::resource_limit&&session.metrics().completed_waves==0&&session.metrics().committed==1);
    CHECK(session.metrics().publication_eligible==4&&session.metrics().published_better==1&&!session.metrics().published_equal&&!session.metrics().published_worse);
    CHECK(session.merge_observations().graphs_added==2&&session.merge_observations().anchored_successes==1&&session.merge_observations().anchored_failures==1);
    size_t count{};const auto* records=session.job_journal(count);CHECK(count==4&&records);
    if(records)for(unsigned i=0;i<4;++i){CHECK(records[i].status==anchored_job_status::succeeded&&records[i].committed==(i==0));
      CHECK(records[i].publication_kind==(i%2?anchored_publication_kind::scored_candidate:anchored_publication_kind::normalized));}
    const auto* rows=session.wave_journal(count);CHECK(count==1&&rows&&!rows[0].completed&&rows[0].committed==1&&rows[0].merge_graphs_after==2);
    memory_budget fm{uint64_t{16}<<20};graph final{};CHECK(!session.snapshot_merged(final,{.memory=&fm},err)&&!session.run_wave(err)&&saved.unchanged(source));
  }
}
void collection_serial_publication_failure(){
  constexpr uint64_t repeated[]{2,2,2,2};constexpr scored_spr_pair equal{4,2},worse{6,2};
  constexpr uint64_t changing_roots[]{2,2,2,2, 4,6,3,2};
  for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(bool changing:fitch_test::booleans){
    memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
    CHECK(optimized_fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};uint64_t first_nodes{};
    // Calibrate a real canonical-node fault boundary from the first equal-score
    // publication. The next, different worse topology needs at least one more.
    {anchored_session probe{};auto o=options(control,pool,mode,4);o.roots=repeated;o.root_count=o.width=o.waves=1;
      o.publication_policy=anchored_publication_policy::collect_scored_variant;CHECK(probe.initialize(source,o,err));
      anchored_session_candidate spec{&equal,1};CHECK(probe.run_wave(err,&spec,1));
      CHECK(probe.metrics().committed==1&&probe.metrics().published_equal==1);
      first_nodes=probe.merge_owner()?probe.merge_owner()->node_count():0;}
    CHECK(control.current()==0&&first_nodes>=source.nodes.size());
    anchored_session session{};auto o=options(control,pool,mode,4);o.roots=repeated;o.graphs.max_nodes=first_nodes;
    if(changing){o.roots=changing_roots;o.root_count=8;o.waves=2;o.root_schedule=anchored_root_schedule::wave_major;}
    o.publication_policy=anchored_publication_policy::collect_scored_variant;CHECK(session.initialize(source,o,err));
    anchored_session_candidate specs[4]{{&equal,1},{&worse,1},{&equal,1},{&worse,1}};
    CHECK(!session.run_wave(err,specs,4)&&session.terminal());
    const auto m=session.metrics();CHECK(err.code==errc::resource_limit&&!m.completed_waves&&m.committed==1);
    CHECK(m.publication_eligible==4&&m.published_equal==1&&!m.published_better&&!m.published_worse&&!m.improved);
    CHECK(session.merge_observations().graphs_added==2&&session.merge_observations().anchored_successes==1&&session.merge_observations().anchored_failures==1);
    size_t count{};const auto* records=session.job_journal(count);CHECK(records&&count==4);
    if(records)for(unsigned i=0;i<4;++i){CHECK(records[i].status==anchored_job_status::succeeded&&records[i].committed==(i==0));
      CHECK(records[i].publication_kind==anchored_publication_kind::scored_candidate&&records[i].publication_score==(i%2?4:3));}
    const auto* rows=session.wave_journal(count);CHECK(rows&&count==1&&!rows[0].completed&&rows[0].committed==1&&rows[0].merge_graphs_after==2);
    memory_budget fm{uint64_t{16}<<20};graph final{};
    CHECK(!session.snapshot_merged(final,{.memory=&fm},err)&&!session.run_wave(err)&&saved.unchanged(source));
  }
}
void atlas_setup_admission(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
  CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};uint64_t setup_admission{};
  auto o=options(control);o.waves=o.width=o.root_count=1;o.max_attempts=1;o.job_bytes=uint64_t{1}<<20;o.merge_bytes=uint64_t{8}<<20;
  {anchored_session probe{};CHECK(probe.initialize(source,o,err));setup_admission=probe.metrics().aggregate_admission_bytes;}
  CHECK(control.current()==0&&setup_admission>0&&setup_admission<control.limit());
  o.batch.aggregate_owned_bytes=setup_admission-1;
  {anchored_session rejected{};CHECK(!rejected.initialize(source,o,err)&&err.code==errc::resource_limit);
    CHECK(!rejected.atlas()&&!rejected.merge_owner()&&rejected.metrics().merge_budget.current==0);
    CHECK(rejected.metrics().retained_index_bytes==source.genome_storage.index_bytes());
    CHECK(control.current()+sm.current()<=o.batch.aggregate_owned_bytes&&saved.unchanged(source));}
  CHECK(control.current()==0);
}
void schedule_admission_and_rejection(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
  CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};
  for(unsigned kind=0;kind<9;++kind){
    {uint64_t supplied[16]{};memcpy(supplied,scheduled_roots,sizeof(supplied));anchored_session session{};
      auto o=options(control);o.roots=supplied;o.root_count=16;o.root_schedule=anchored_root_schedule::wave_major;
      if(kind==0)o.root_count=15;if(kind==1)o.root_count=17;if(kind==2)o.roots=nullptr;
      if(kind==3)o.root_schedule=static_cast<anchored_root_schedule>(99);
      if(kind==4)supplied[15]=source.root;if(kind==5)supplied[15]=source.nodes.size();
      if(kind==6)o.job_start=none;if(kind==7)o.max_attempts=none;if(kind==8)o.root_count=size_t(none);
      const auto allocations=control.allocation_count();CHECK(!session.initialize(source,o,err));
      if(kind<=3||kind==6||kind==8)CHECK(control.allocation_count()==allocations);
      if(kind==6||kind==7)CHECK(err.code==errc::overflow);
      if(kind==4||kind==5)CHECK(err.offset==supplied[15]&&session.metrics().merge_budget.current==0&&
        session.merge_observations().graphs_added==0);
      size_t count{};CHECK(!session.anchors(count)&&!count&&!session.metrics().attempted_waves&&session.terminal());
      CHECK(!session.run_wave(err)&&saved.unchanged(source));}
    CHECK(control.current()==0);
  }
  uint64_t repeated_live{},repeated_copies{},schedule_admission{};
  {anchored_session session{};const auto before=control.tracked_copy_bytes();CHECK(session.initialize(source,options(control),err));
    repeated_live=control.current();repeated_copies=control.tracked_copy_bytes()-before;}
  CHECK(control.current()==0);
  auto o=options(control);o.roots=scheduled_roots;o.root_count=16;o.root_schedule=anchored_root_schedule::wave_major;
  {anchored_session session{};const auto before=control.tracked_copy_bytes();CHECK(session.initialize(source,o,err));
    CHECK(control.current()==repeated_live+12*(sizeof(uint64_t)+sizeof(anchor_handle)));
    CHECK(control.tracked_copy_bytes()-before==repeated_copies+12*sizeof(uint64_t));
    CHECK(all_waves(session,err));schedule_admission=session.metrics().aggregate_admission_bytes;}
  CHECK(control.current()==0&&schedule_admission>0);
  for(bool short_one:fitch_test::booleans){anchored_session session{};o.batch.aggregate_owned_bytes=schedule_admission-uint64_t(short_one);
    bool success=session.initialize(source,o,err);if(success)success=all_waves(session,err);CHECK(success!=short_one);
    if(!success)CHECK(err.code==errc::resource_limit);}
  CHECK(control.current()==0&&saved.unchanged(source));
}
}
int main(){constexpr uint32_t workers[]{1,4};for(auto pool:fitch_test::pools)for(auto mode:fitch_test::modes)for(auto p:workers){
    successful(pool,mode,p);collection(pool,mode,p,false);collection(pool,mode,p,true);
    for(auto policy:publication_policies)scheduled(pool,mode,p,policy);}
  no_winner_and_preflight();collection_zero_ties();failures_and_aliases();budgets();later_candidate_failure();
  serial_publication_failure();collection_serial_publication_failure();atlas_setup_admission();schedule_admission_and_rejection();
  if(!failures)printf("Anchored frozen-source sessions: scheduled strict/collection waves, full variants, provenance and quotas passed\n");return failures?1:0;}
