#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wb=weighted_best_test;namespace wt=radius_walk_test;namespace cp=checkpoint_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20,leaves=32,sites=64,none=__UINT64_MAX__;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"exhaustive weighted science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
// Retained independent 32-leaf literal algebra from the App159 finite workload.
// This is a work-count test, with no timing or speed requirement.
bool emit_large(graph& g,memory_budget& memory,error& e){const load_options o{.memory=&memory,.storage=storage_backend::chain,.workers=1,.max_nodes=4096,.max_edges=32768};
  if(!g.initialize({.nodes=34,.edges=33,.mutations=1536,.alleles=1536,.strings=sites+3*leaves,.samples=leaves},o,e))return false;
  for(uint64_t s=0;s<sites;++s)g.strings[s]='A';g.reference_sequence={0,sites};
  for(uint64_t n=0;n<34;++n)g.nodes[n].source_id=int64_t(n);
  auto& root=g.edges[0];root={.source_id=0,.parent=0,.child=1,.clade=0,.mutation_begin=0,.weight=-0.0f};uint64_t at{};
  for(uint64_t i=0;i<leaves;++i){const auto n=i+2,offset=sites+3*i,color=i/8;g.strings[offset]='L';g.strings[offset+1]=uint8_t('0'+i/10);g.strings[offset+2]=uint8_t('0'+i%10);
    g.samples[i]={offset,3};auto& node=g.nodes[n];node.compat_sample_present=true;node.compat_sample=g.samples[i];node.samples_begin=i;node.sample_count=1;
    auto& edge=g.edges[i+1];edge={.source_id=int64_t(i+1),.parent=1,.child=n,.clade=i,.mutation_begin=at,.weight=float(i+2)};
    if(color)for(uint64_t s=1;s<=sites;++s){g.mutations[at]={.position=int32_t(s),.parent=0,.reference=0,.has_reference=true,.alleles_begin=at,.allele_count=1};
      g.alleles[at++]=int32_t(color);++edge.mutation_count;}}
  return at==1536&&finalize_graph(g,o,e);}
bool unchanged(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);
  return same&&frozen.live==g.memory->current()&&!memcmp(&frozen.metrics,&g.metrics,sizeof frozen.metrics)&&!memcmp(&frozen.genomes,&g.genome_storage.metrics(),sizeof frozen.genomes);}
uint64_t label(const graph& g,uint64_t n){const auto& node=g.nodes[n];const auto ref=node.compat_sample_present?node.compat_sample:node.sample_count?g.samples[node.samples_begin]:text_ref{};
  if(ref.size!=3||g.strings[ref.offset]!='L'||g.strings[ref.offset+1]<'0'||g.strings[ref.offset+1]>'9'||g.strings[ref.offset+2]<'0'||g.strings[ref.offset+2]>'9')return none;
  const auto out=uint64_t(g.strings[ref.offset+1]-'0')*10+uint64_t(g.strings[ref.offset+2]-'0');return out<leaves?out:none;}
struct role{node_kind kind{};uint64_t mask{},parts[32]{},degree{},leaf{none};int32_t color{};};
struct arc{uint64_t parent{},child{};float weight{};};
struct literal{role nodes[42]{};arc edges[169]{};uint64_t count{};
  void add(uint64_t p,uint64_t c,float weight){edges[count++]={p,c,weight};}
  literal(){nodes[0].kind=node_kind::ua;nodes[1].kind=node_kind::inner;add(0,1,-0.0f);
    for(uint64_t i=0;i<leaves;++i){nodes[i+2].kind=node_kind::leaf;nodes[i+2].leaf=i;nodes[i+2].color=int32_t(i/8);nodes[i+2].mask=uint64_t{1}<<i;add(1,i+2,float(i+2));}
    for(uint64_t k=0;k<4;++k){const auto root=34+2*k,graft=root+1,dst=9+k;nodes[root].kind=nodes[graft].kind=node_kind::inner;nodes[graft].color=1;add(0,root,-0.0f);
      for(uint64_t i=0;i<leaves;++i)if(i!=8&&i!=dst)add(root,i+2,float(i+2));add(root,graft,1);add(graft,10,1);add(graft,dst+2,1);}
    for(unsigned pass=0;pass<42;++pass)for(uint64_t e=0;e<count;++e)nodes[edges[e].parent].mask|=nodes[edges[e].child].mask;
    for(uint64_t e=0;e<count;++e){auto& p=nodes[edges[e].parent];const auto mask=nodes[edges[e].child].mask;uint64_t at{};
      while(at<p.degree&&p.parts[at]!=mask)++at;if(at==p.degree)p.parts[p.degree++]=mask;}}
};
bool less_mask(uint64_t a,uint64_t b){while(a&&b){const auto x=__builtin_ctzll(a),y=__builtin_ctzll(b);if(x!=y)return x<y;a&=a-1;b&=b-1;}return !a&&b;}
bool large_science(const graph& g){if(!g.finalized||g.nodes.size()!=42||g.edges.size()!=169||g.mutations.size()!=7424||g.alleles.size()!=7424||g.samples.size()!=32||
    g.reference_sequence.size!=sites||g.reference_id.size||g.newick.size||g.annotations.size())return false;
  for(uint64_t s=0;s<sites;++s)if(g.strings[g.reference_sequence.offset+s]!='A')return false;
  const literal expected{};if(expected.count!=169)return false;uint64_t masks[42]{},map[42]{};bool used[42]{},seen[169]{};
  for(uint64_t n=0;n<42;++n)if(g.nodes[n].kind==node_kind::leaf){const auto i=label(g,n);if(i==none)return false;masks[n]=uint64_t{1}<<i;}
  for(unsigned pass=0;pass<42;++pass)for(uint64_t e=0;e<169;++e){const auto& edge=g.edges[e];if(edge.parent>=42||edge.child>=42)return false;masks[edge.parent]|=masks[edge.child];}
  for(uint64_t n=0;n<42;++n){uint64_t parts[32]{},degree{};for(uint64_t e=0;e<169;++e)if(g.edges[e].parent==n){const auto mask=masks[g.edges[e].child];uint64_t at{};
      while(at<degree&&parts[at]!=mask)++at;if(at==degree){if(degree==32)return false;parts[degree++]=mask;}}
    uint64_t r{};for(;r<42;++r){const auto& role=expected.nodes[r];if(used[r]||g.nodes[n].kind!=role.kind||masks[n]!=role.mask||degree!=role.degree)continue;
      if(role.leaf!=none&&label(g,n)!=role.leaf)continue;bool equal=true;
      for(uint64_t a=0;a<degree;++a){bool found{};for(uint64_t b=0;b<degree;++b)found|=parts[a]==role.parts[b];equal&=found;}
      for(uint64_t s=1;s<=sites;++s)equal&=fitch_test::base(g,n,int32_t(s))==role.color;
      equal&=g.nodes[n].genome.count==(role.color?sites:0);if(equal)break;}
    if(r==42)return false;used[r]=true;map[n]=r;const bool leaf=expected.nodes[r].leaf!=none;
    if(g.nodes[n].sample_count!=uint64_t(leaf)||g.nodes[n].compat_sample_present!=leaf)return false;}
  for(uint64_t e=0;e<169;++e){const auto& edge=g.edges[e];const auto p=map[edge.parent],c=map[edge.child];uint64_t at{};
    while(at<169&&(seen[at]||expected.edges[at].parent!=p||expected.edges[at].child!=c))++at;if(at==169)return false;seen[at]=true;
    uint32_t actual{},wanted{};memcpy(&actual,&edge.weight,4);memcpy(&wanted,&expected.edges[at].weight,4);if(actual!=wanted)return false;
    uint64_t clade{};for(uint64_t a=0;a<expected.nodes[p].degree;++a)clade+=less_mask(expected.nodes[p].parts[a],expected.nodes[c].mask);if(edge.clade!=clade)return false;
    const auto from=expected.nodes[p].color,to=expected.nodes[c].color;if(edge.mutation_count!=(from==to?0u:sites))return false;
    for(uint64_t s=1;s<=edge.mutation_count;++s){const auto& m=g.mutations[edge.mutation_begin+s-1];if(m.position!=int32_t(s)||m.parent!=from||m.has_reference||m.reference||m.chromosome.size||
        m.allele_count!=1||g.alleles[m.alleles_begin]!=to)return false;}}
  return true;}
cp::union_model small_expected(bool limited,uint64_t rows=1){const auto base=wb::six();cp::union_model out{};if(!out.add(base,true))return {};
  for(uint64_t i=0;i<rows;++i)if(!out.add(base,true))return {};auto changed=base;changed.apply(limited?3:4,limited?4:3);
  for(uint64_t i=0;i<rows;++i)if(!out.add(changed,true))return {};return out;}
void literals(){const auto base=wb::six();wb::prediction exhaustive{};REQUIRE(wb::predict(base,2,0,-1,0,false,true,exhaustive));
  CHECK(exhaustive.pairs==26&&exhaustive.valid==24&&exhaustive.baseline==2&&exhaustive.ua==1&&exhaustive.evaluated==18&&exhaustive.negative==18&&
    exhaustive.best[0].index==10&&exhaustive.best[0].move.src==4&&exhaustive.best[0].move.dst==3&&exhaustive.best[0].novelty==3&&exhaustive.best[0].cost==-3);
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(base.enumerate(2,pairs,count));wb::recipe raw[wt::pair_capacity]{};uint64_t eligible{};
  for(uint64_t i=0;i<count;++i)if(pairs[i].valid&&pairs[i].score<=2){auto changed=base;changed.apply(pairs[i].src,pairs[i].dst);const auto novel=wb::novel(base,changed,true);
    wb::recipe r{pairs[i],i,novel,int64_t(pairs[i].score)-2,-int64_t(novel)};uint64_t at=eligible++;
    while(at){const auto& p=raw[at-1];const bool less=r.move.score<p.move.score||(r.move.score==p.move.score&&(r.move.src<p.move.src||
        (r.move.src==p.move.src&&(r.move.dst<p.move.dst||(r.move.dst==p.move.dst&&r.index<p.index)))));if(!less)break;raw[at]=p;--at;}raw[at]=r;}
  CHECK(eligible==18);for(unsigned i=0;i<3;++i)CHECK(raw[i].index==5+i&&raw[i].move.src==3&&raw[i].move.dst==4+i&&raw[i].move.score==2&&raw[i].novelty==2&&raw[i].cost==-2);
  CHECK(raw[3].index==10&&raw[3].cost==-3);const auto limited=small_expected(true),full=small_expected(false);
  CHECK(limited.nodes==12&&limited.edges==15&&limited.mutations()==4&&limited.inputs==3&&limited.source_nodes==30&&limited.source_edges==27&&
    full.nodes==13&&full.edges==16&&full.mutations()==4&&full.inputs==3&&full.source_nodes==31&&full.source_edges==28);
  const auto batched=small_expected(false,2);CHECK(batched.nodes==13&&batched.edges==16&&batched.mutations()==4&&batched.inputs==5&&batched.source_nodes==52&&batched.source_edges==47);
  // Equal raw scores use the declared native src/dst/index order. Reference
  // std::sort specifies no equal-score recipe order, so this is not an RNG/tie claim.
  CHECK(3*8*7==168&&32*31==992&&24*64==1536&&1536-64==1472);
  // Each of the four selected large trees has one C/C proper pair under an
  // A parent. Its64 identical sites contribute one UA change each.
  wt::model pair{};pair.slots=pair.count=pair.source_nodes=4;pair.edge_slots=3;
  for(uint64_t n=0;n<4;++n){pair.active[n]=n;pair.nodes[n].active=true;pair.nodes[n].kind=!n?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;if(n)pair.nodes[n].bases[0]=1;}
  constexpr uint64_t parent[]{0,1,1};for(uint64_t e=0;e<3;++e){pair.edges[e]={parent[e],e+1,1,true};pair.nodes[e+1].parent=parent[e];pair.nodes[e+1].incoming=e;pair.nodes[parent[e]].children[pair.nodes[parent[e]].degree++]=e+1;}
  uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(pair.score(score,ua,assigned));CHECK(score==1&&ua==1&&score*sites==64&&ua*sites==64);
  for(uint64_t s=1;s<4;++s)for(uint64_t d=0;d<4;++d)CHECK(!pair.valid(s,d));}
struct inventory{larch3::object_handle held[16]{};size_t count{};void add(larch3::object_handle h){held[count++]=h;}};
larch3::workspace_options options(bool large){auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=2048*mib;
  if(large){o.max_nodes=4096;o.max_edges=32768;o.max_search_leaves=32;o.controller_bytes=128*mib;o.working_bytes=o.output_bytes=64*mib;o.score_bytes=32*mib;o.merge_bytes=128*mib;
    o.tile_sites=16;o.max_active_sites=4096;o.max_node_site_work=100000000;}return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report begin{};
  if(!w.load("input",path,source,e)||!w.begin_merger("builder",source,h,begin,e))return false;held.add(source);
  while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));larch3::object_handle g{};if(!w.load(name,path,g,e))return false;held.add(g);}return w.object_count()==16;}
larch3::automatic_round_options policy(bool large){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=(large?64:32)*mib;
  p.sampling_policy=minimum_sampling_policy::full_minimum_trees;p.selection.switch_after=__UINT64_MAX__;p.selection.radius=2;p.selection.pair_cap=large?1024:64;p.radii.max_stages=1;
  auto& s=p.radii.scoring;s.parsimony_coefficient=large?1:0;s.novelty_coefficient=large?1:-1;s.delta_ceiling=large?-1:0;s.max_moves=large?4:1;s.query_bytes=(large?64:16)*mib;
  s.scan_lanes=1;s.evaluation_lanes=4;s.evaluation_work_bytes=(large?16:4)*mib;s.evaluation_output_bytes=(large?32:16)*mib;p.explicit_scan_lanes=true;return p;}
void closed(const larch3::resident_merger_auto_best_report& d){const auto& c=d.common;CHECK(!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&
  !c.extracted[0].current_bytes&&!d.query[0].current_bytes&&!d.parallel.working.current_bytes&&!d.parallel.scoring.current_bytes&&!d.evaluation_waves.working.current_bytes&&!d.evaluation_waves.assigned.current_bytes);}
void publish(larch3::workspace& w,larch3::merger_handle h,const inventory& held,const char* directory,bool large,bool limited,error& e){for(size_t i=0;i<held.count;++i)REQUIRE(w.drop_graph(held.held[i],e));
  larch3::object_handle owned{},restored{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};memory_budget scratch{64*mib},writer{32*mib};
  REQUIRE(w.publish_merger_prepared("owned",h,owned,published,e)&&w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);const auto* g=w.graph_view(owned,e);REQUIRE(g);
  CHECK((large?large_science(*g):small_expected(limited).matches(*g))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  static unsigned sequence{};char path[600]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);native_save_metrics encoded{};
  REQUIRE(w.save_graph(owned,path,writer,e,encoded)&&w.load("restored",path,restored,e)&&w.drop_graph(owned,e));g=w.graph_view(restored,e);REQUIRE(g);
  CHECK((large?large_science(*g):small_expected(limited).matches(*g))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&
    !scratch.current()&&!writer.current()&&encoded.encoded_bytes==encoded.bytes_written&&w.object_count()==1&&!unlink(path));}
void small(const char* path,const char* directory,bool exhaustive,unsigned lanes,uint64_t count){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options(false)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));
    const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();auto p=policy(false);
    p.radii.scoring.evaluation_lanes=lanes;if(exhaustive)p.move_policy=larch3::automatic_move_policy::exhaustive_weighted;
    larch3::resident_merger_auto_rounds_report n{};REQUIRE(w.collect_merger_auto_rounds(h,12,count,p,n,e));const auto& d=n.last.last;const auto& c=d.common;const uint64_t evaluated=exhaustive?18:3;
    CHECK(n.completed&&n.completed_iterations==1&&n.operation.move_policy==p.move_policy&&n.observed_pre_iteration_objective==2&&n.best_observed_objective==2&&!n.idle_iterations&&
      n.baseline_added==count&&n.alternatives_added==count&&n.public_add_attempts==2*count&&d.evaluation_complete&&d.queries==evaluated*count&&
      d.evaluation_batches_completed==(lanes==4?(evaluated+3)/4:evaluated)&&c.replay_batches_completed==1&&
      d.shortlist_applied==!exhaustive&&d.shortlist_limit==(exhaustive?0u:3u));
    for(uint64_t row=0;row<count;++row){const auto& r=d.selected[row][0];CHECK(n.initial.rows[row].id==12+row&&n.initial.rows[row].score==2&&n.initial.rows[row].ua_score==1&&
        n.iterations[0].initial_score[row]==2&&n.iterations[0].initial_ua_score[row]==1&&d.evaluated[row]==evaluated&&d.negative[row]==evaluated&&d.selected_count[row]==1&&
        d.eligible_candidates[row]==(exhaustive?0u:18u)&&d.shortlisted_candidates[row]==(exhaustive?0u:3u)&&r.move.candidate_index==(exhaustive?10u:5u)&&
        r.move.src==(exhaustive?4u:3u)&&r.move.dst==(exhaustive?3u:4u)&&r.move.score==2&&r.move.ua_score==1&&!r.parsimony_delta&&r.novel_partitions==(exhaustive?3u:2u)&&r.cost==(exhaustive?-3:-2)&&
        c.last.jobs[row].assignment.add_attempted&&c.last.jobs[row].assignment.added&&!c.working[row].current_bytes&&!c.assigned[row].current_bytes&&!c.extracted[row].current_bytes&&
        !d.query[row].current_bytes&&!n.initial_trees[row].current_bytes);}
    const auto expected=small_expected(!exhaustive,count);CHECK(c.status.nodes==expected.nodes&&c.status.edges==expected.edges&&c.merge.graphs_added==expected.inputs&&
      c.merge.source_nodes==expected.source_nodes&&c.merge.source_edges==expected.source_edges&&c.merge.duplicate_nodes==expected.source_nodes-expected.inputs-(expected.nodes-1)&&
      c.merge.duplicate_edges==expected.source_edges-expected.edges&&!n.initial_source.current_bytes&&!n.last.refresh_source.current_bytes);
    if(lanes==4)CHECK(d.evaluation_waves.generated==18&&d.evaluation_waves.queries==18&&d.evaluation_waves.evaluated==18&&d.evaluation_waves.attempted==5&&
      d.evaluation_waves.completed==5&&d.evaluation_waves.last_count==2&&d.evaluation_waves.working.owners==4&&d.evaluation_waves.assigned.owners==4);
    closed(d);CHECK(main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));publish(w,h,held,directory,false,!exhaustive,e);
  }CHECK(!main.current());}
void saved(const char* path,const char* directory){memory_budget main{256*mib};error e{};
  {larch3::workspace w{main,options(true)};larch3::merger_handle h{};inventory held{};REQUIRE(open(w,path,h,held,e));
    const auto* source=w.graph_view(held.held[0],e);REQUIRE(source);fitch_test::frozen frozen{*source};const auto current=main.current(),reserved=w.reserved_bytes();
    larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(true);p.rounds.move_policy=larch3::automatic_move_policy::exhaustive_weighted;
    p.rounds.selection.switch_after=1;p.rounds.selection.min_leaves=p.rounds.selection.max_leaves=2;
    larch3::resident_merger_auto_chunk_report first{};REQUIRE(w.begin_merger_automatic(h,12,p,first,e));const auto& initial=first.work.rounds;const auto& d=initial.last.last;const auto& c=d.common;
    CHECK(first.completed&&first.chunk_limit_reached&&!first.run_completed&&first.after.next_iteration==1&&!first.after.terminal&&first.after.best_observed_objective==1536&&
      first.after.public_add_attempts==5&&initial.operation.move_policy==larch3::automatic_move_policy::exhaustive_weighted&&initial.initial.preparation.minimum_mutations==1536&&
      initial.initial.rows[0].score==1536&&!initial.initial.rows[0].ua_score&&!d.shortlist_applied&&!d.shortlist_limit&&!d.eligible_candidates[0]&&!d.shortlisted_candidates[0]&&
      d.evaluation_complete&&d.evaluated[0]==168&&d.negative[0]==168&&d.queries==168&&d.selected_count[0]==4&&d.evaluation_batches_completed==42&&
      d.evaluation_waves.generated==168&&d.evaluation_waves.queries==168&&d.evaluation_waves.evaluated==168&&d.evaluation_waves.attempted==42&&d.evaluation_waves.completed==42&&
      d.evaluation_waves.initialized_lanes==168&&d.evaluation_waves.working.owners==4&&d.evaluation_waves.assigned.owners==4&&
      c.phase.jobs[0].search.pairs==992&&c.phase.jobs[0].search.profitable_pairs==168&&c.baseline_added==1&&c.alternatives_added==4&&c.replay_batches_completed==4&&
      c.status.nodes==42&&c.status.edges==169&&c.merge.graphs_added==6&&c.merge.source_nodes==208&&c.merge.source_edges==202&&c.merge.duplicate_nodes==161&&c.merge.duplicate_edges==33&&
      !initial.initial_source.current_bytes&&!initial.initial_trees[0].current_bytes);
    for(unsigned i=0;i<4;++i){const auto& r=d.selected[0][i];CHECK(r.move.candidate_index==256+i&&r.move.src==10&&r.move.dst==11+i&&r.move.score==1472&&!r.move.ua_score&&
      r.parsimony_delta==-64&&r.novel_partitions==2&&r.cost==-62);}closed(d);
    larch3::resident_merger_auto_chunk_report next{};REQUIRE(w.step_merger_automatic(h,1,next,e));const auto& n=next.work.rounds;const auto& last=n.last.last;const auto& proper=last.common;
    CHECK(next.completed&&next.first_iteration==1&&next.run_completed&&!next.chunk_limit_reached&&next.after.next_iteration==2&&next.after.terminal&&!next.after.failed&&
      next.after.best_observed_objective==1472&&!next.after.idle_iterations&&next.after.public_add_attempts==6&&next.after.iteration_limit_reached&&!next.after.patience_triggered&&
      n.operation.move_policy==larch3::automatic_move_policy::exhaustive_weighted&&n.completed_iterations==1&&n.initial.preparation.minimum_mutations==1472&&
      n.initial.rows[0].id==13&&n.initial.rows[0].score==1472&&!n.initial.rows[0].ua_score&&n.observed_pre_iteration_objective==1472&&
      n.iterations[0].iteration==1&&n.iterations[0].start==13&&n.iterations[0].initial_score[0]==1472&&n.baseline_added==1&&!n.alternatives_added&&n.public_add_attempts==1&&
      proper.rows[0].proper&&!proper.rows[0].whole&&proper.rows[0].selection.selected_leaves==2&&!proper.rows[0].boundary_entries&&
      proper.fragment_baselines_added==1&&!proper.whole_baselines_added&&proper.baseline_score[0].score==64&&proper.baseline_score[0].ua_score==64&&
      proper.phase.jobs[0].search.baseline_score==64&&proper.phase.jobs[0].search.baseline_ua_score==64&&!last.evaluated[0]&&!last.selected_count[0]&&!last.queries&&
      !last.shortlist_applied&&!last.shortlist_limit&&!last.eligible_candidates[0]&&!last.shortlisted_candidates[0]&&
      !proper.replay_batches_completed&&!last.evaluation_waves.generated&&n.status.nodes==42&&n.status.edges==169&&n.merge.graphs_added==6&&n.merge.source_nodes==208&&n.merge.source_edges==202&&
      n.merge.fragment_calls==1&&n.merge.fragment_context_attachments==1&&!n.initial_source.current_bytes&&!n.initial_trees[0].current_bytes);closed(last);
    const auto allocations=main.allocation_count(),copies=main.tracked_copy_bytes();larch3::resident_merger_optimize_status_report status{};REQUIRE(w.inspect_merger_automatic(h,status,e));
    CHECK(status.initialized&&!status.stale&&status.ready&&status.usable&&status.state.operation.rounds.move_policy==larch3::automatic_move_policy::exhaustive_weighted&&
      status.state.operation.rounds.radii.scoring.max_moves==4&&status.state.operation.rounds.radii.scoring.novelty_coefficient==1&&status.state.operation.total_iterations==2&&
      status.state.progress.next_iteration==2&&status.state.progress.terminal&&status.state.progress.best_observed_objective==1472&&status.state.progress.public_add_attempts==6&&
      main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&main.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));
    publish(w,h,held,directory,true,false,e);
  }CHECK(!main.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-exhaustive-weighted-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{64*mib},writer{32*mib};graph g{};error e{};
    const bool emitted=i?emit_large(g,memory,e):budgeted_command_test::source(g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  small(paths[0],directory,false,1,1);small(paths[0],directory,true,1,1);small(paths[0],directory,true,4,1);small(paths[0],directory,true,1,2);saved(paths[1],directory);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("exhaustive weighted policy restores outside-window winners, full batched costs,168 strict evaluations and saved proper ownership with exact literal payloads");return failures?1:0;}
