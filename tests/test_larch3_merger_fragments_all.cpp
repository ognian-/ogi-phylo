#include "fragment_collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fa=fragment_all_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"fragment ALL science assertion at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
load_options options(memory_budget& m,storage_backend pool=storage_backend::chain){return {.memory=&m,.storage=pool,.workers=1,.max_nodes=128,.max_edges=512};}
void literal_truth(){
  const unsigned c[]{1},mix[]{1,1,0};
  for(unsigned k=0;k<=12;++k){const auto p=fa::expected(c,1,k);CHECK(p.nodes==fa::c_prefix_nodes[k]&&p.count==fa::c_prefix_edges[k]&&p.mutations==fa::c_prefix_mutations[k]);}
  const auto a=fa::expected(c,1),b=fa::expected(mix,3);
  CHECK(a.nodes==36&&a.count==75&&a.mutations==44&&a.calls==13&&a.projection_mutations==51&&
    b.nodes==37&&b.count==79&&b.mutations==48&&b.calls==33&&b.projection_mutations==123);
  CHECK(a.node_occurrences[0]==2&&a.node_occurrences[1]==1&&a.node_occurrences[2]==1&&a.node_occurrences[3]==2);
  for(uint64_t e=0;e<a.count;++e){if(a.edges[e].parent==1&&a.edges[e].child==4)CHECK(final_context_test::bits(a.edges[e].weight)==final_context_test::bits(0.0f));
    if(a.edges[e].parent==2&&a.edges[e].child==4)CHECK(final_context_test::bits(a.edges[e].weight)==final_context_test::bits(-0.0f));}
  CHECK(fa::score(1)==5&&fa::ua(1)==1&&fa::score(0)==4&&fa::ua(0)==0&&fa::ranks(1)==12&&fa::ranks(0)==6);
}
void metrics(const merge_metrics& m,const fa::projection& p){
  // TWO complete seed TREEs remain TWO complete occurrences. Fragment nodes
  // occur once/call, attachment edges twice/call; UA/outside never increment.
  CHECK(m.graphs_added==2&&m.source_nodes==24&&m.source_edges==22&&m.add_calls==2&&m.add_successes==2&&!m.add_failures&&
    m.fragment_calls==p.calls&&m.fragment_successes==p.calls&&!m.fragment_failures&&m.fragment_local_nodes==9*p.calls&&
    m.fragment_internal_edges==8*p.calls&&m.fragment_context_attachments==2*p.calls&&
    m.fragment_projection_work.edges==9*p.calls&&m.fragment_projection_work.mutation_records==p.projection_mutations&&
    m.fragment_projection_work.allele_values==p.projection_mutations&&m.duplicate_nodes==22+9*p.calls-(p.nodes-1)&&
    m.duplicate_edges==22+10*p.calls-p.count);
}
// Snapshot source_id is its sorted presentation index, not a merge-owner ID.
// Anchor the unmodified seed by its literal weighted paths, then identify each
// final owner record by genotype equivalence and leaf partitions, NEVER counts.
struct owner_identity{
  uint64_t seed[13]{};
  bool capture(const merge_dag& owner){
    if(owner.node_count()!=13||owner.edge_count()!=14)return false;
    for(auto& id:seed)id=fa::none;seed[0]=0;
    const auto path=[&](unsigned from,unsigned to,float weight){uint64_t found=fa::none;
      for(uint64_t e=0;e<owner.edge_count();++e){const auto& a=owner.edge_at(e);
        if(a.parent!=seed[from]||final_context_test::bits(a.weight)!=final_context_test::bits(weight))continue;
        if(found!=fa::none)return false;found=a.child;}
      if(found==fa::none)return false;seed[to]=found;return true;};
    if(!path(0,1,11)||!path(0,2,12)||!path(1,3,14)||!path(1,4,0.0f)||
       !path(4,5,2)||!path(4,6,3)||!path(6,7,5)||!path(6,8,4)||
       !path(8,9,7)||!path(8,10,6)||!path(10,11,8)||!path(10,12,9))return false;
    for(unsigned r=0;r<13;++r){if(seed[r]>=13)return false;
      for(unsigned s=0;s<r;++s)if(seed[r]==seed[s])return false;}
    return matches(owner,fa::base());
  }
  bool matches(const merge_dag& owner,const fa::projection& p)const{
    if(owner.node_count()!=p.nodes||owner.edge_count()!=p.count||p.nodes>fa::node_capacity||p.count>fa::edge_capacity)return false;
    uint64_t masks[fa::node_capacity]{},map[fa::node_capacity]{};bool used[37]{},seen[fa::edge_capacity]{};
    for(unsigned r=0;r<13;++r)if(fa::roles[r].name){if(seed[r]>=p.nodes)return false;masks[seed[r]]=fa::mask(r);}
    for(uint64_t e=0;e<p.count;++e)if(owner.edge_at(e).parent>=p.nodes||owner.edge_at(e).child>=p.nodes)return false;
    for(uint64_t pass=0;pass<p.nodes;++pass)for(uint64_t e=0;e<p.count;++e){const auto& a=owner.edge_at(e);masks[a.parent]|=masks[a.child];}
    for(uint64_t n=0;n<p.nodes;++n){const auto& a=owner.node_at(n);uint64_t parts[2]{},degree{};
      for(uint64_t e=0;e<p.count;++e)if(owner.edge_at(e).parent==n){const auto bits=masks[owner.edge_at(e).child];uint64_t at{};
        while(at<degree&&parts[at]!=bits)++at;if(at==degree){if(degree==2)return false;parts[degree++]=bits;}}
      uint64_t r{};for(;r<37;++r){if(used[r]||masks[n]!=fa::mask(r)||
          a.kind!=(r==0?node_kind::ua:fa::roles[r].name?node_kind::leaf:node_kind::inner)||
          degree!=uint64_t(bool(fa::roles[r].parts[0]))+bool(fa::roles[r].parts[1]))continue;
        bool partition=true;for(uint64_t k=0;k<degree;++k)partition&=parts[k]==fa::roles[r].parts[0]||parts[k]==fa::roles[r].parts[1];
        unsigned genotype=1;for(;genotype<13;++genotype){bool same=true;for(unsigned s=0;s<3;++s)same&=fa::roles[genotype].state[s]==fa::roles[r].state[s];if(same)break;}
        if(!partition||genotype==13||(r&&a.genome!=owner.node_at(seed[genotype]).genome))continue;
        if((r==0||fa::roles[r].name)&&n!=seed[r])continue;break;}
      if(r==37||a.source_count!=p.node_occurrences[r])return false;used[r]=true;map[n]=r;}
    for(uint64_t e=0;e<p.count;++e){const auto& a=owner.edge_at(e);uint64_t at{};
      while(at<p.count&&(seen[at]||p.edges[at].parent!=map[a.parent]||p.edges[at].child!=map[a.child]))++at;
      if(at==p.count||a.source_count!=p.occurrences[at]||final_context_test::bits(a.weight)!=final_context_test::bits(p.edges[at].weight))return false;seen[at]=true;}
    return true;
  }
};
void native_occurrences(storage_backend backing,const unsigned* boundaries,size_t count){
  memory_budget output_memory{32*fa::mib},validation{16*fa::mib};graph out{};error e{};
  auto p=fa::expected(boundaries,count);
  {memory_budget merge_memory{64*fa::mib};merge_dag sink{};REQUIRE(sink.initialize(options(merge_memory,backing),e));
    {memory_budget source_memory{32*fa::mib};graph c{},g{};REQUIRE(fa::emit(fa::whole(1),c,options(source_memory,backing),e)&&
      fa::emit(fa::whole(2),g,options(source_memory,backing),e)&&sink.add(c,e)&&sink.add(g,e));}
    owner_identity identity{};REQUIRE(identity.capture(sink));
    const auto ingest=[&](unsigned b,uint64_t ordinal){memory_budget memory{32*fa::mib};graph fragment{};
      return fa::emit(fa::local(b,ordinal),fragment,options(memory,backing),e)&&sink.add_fragment_contexts(fragment,e);};
    uint64_t maximum{};for(size_t i=0;i<count;++i){REQUIRE(ingest(boundaries[i],fa::none));if(fa::ranks(boundaries[i])>maximum)maximum=fa::ranks(boundaries[i]);}
    for(uint64_t k=0;k<maximum;++k)for(size_t i=0;i<count;++i)if(k<fa::ranks(boundaries[i]))REQUIRE(ingest(boundaries[i],k));
    metrics(sink.metrics,p);REQUIRE(sink.snapshot(out,options(output_memory,backing),e));
    // Full outside/leaf genotypes and EVERY native occurrence are matched by
    // independent semantic roles, not by an interner ID or native score oracle.
    CHECK(fa::science(out,p)&&identity.matches(sink,p));}
  CHECK(validate_semantics(out,options(validation,backing),e)&&fa::science(out,p));
}
struct prepared{larch3::merger_handle merger{};larch3::object_handle fragments[3]{},full{};};
bool prepare(larch3::workspace& w,const char* const* paths,const unsigned* boundaries,size_t count,prepared& in,error& e,bool full=false){
  larch3::object_handle sources[3]{};if(!w.load("seedC",paths[1],sources[1],e)||!w.load("seedG",paths[2],sources[2],e))return false;
  larch3::resident_merger_begin_report begin{};larch3::resident_merger_add_report added{};
  if(!w.begin_merger("builder",sources[1],in.merger,begin,e)||!w.add_merger(in.merger,sources[2],added,e))return false;
  bool needed[3]{};for(size_t i=0;i<count;++i)needed[boundaries[i]]=true;if(full)needed[1]=true;
  for(unsigned b=0;b<3;++b)if(needed[b]){
    if(!sources[b].owner&&!w.load("seedA",paths[b],sources[b],e))return false;
    char parent_name[16]{},fragment_name[16]{};snprintf(parent_name,sizeof parent_name,"parent%u",b);snprintf(fragment_name,sizeof fragment_name,"fragment%u",b);
    larch3::object_handle parent{};larch3::resident_extraction_report extracted{};
    if(!w.sample(parent_name,sources[b],1979,12,parent,e)||!w.extract_clade(fragment_name,parent,2,in.fragments[b],extracted,e))return false;
    if(extracted.source_parent!=1||extracted.output_nodes!=10||extracted.output_edges!=9||extracted.boundary_entries!=uint64_t(b!=0))return false;
    if(full&&b==1&&!w.extract_clade("full",parent,1,in.full,extracted,e))return false;
    if(!w.drop_graph(parent,e))return false;}
  for(auto source:sources)if(source.owner&&!w.drop_graph(source,e))return false;return true;
}
void raw_ranks(const graph& source,unsigned boundary,storage_backend backing){
  memory_budget work{32*fa::mib},scratch{16*fa::mib};working_tree tree{};error e{};
  auto o=options(work,backing);o.root_boundary={&source.genome_storage,source.nodes[0].genome};REQUIRE(tree.initialize(source,o,e,{56}));
  radius_spr_candidate candidates[28]{};radius_spr_rank ranks[28]{};auto query=options(scratch,backing);query.root_boundary=o.root_boundary;
  radius_spr_collect_job job{.id=12,.working=&tree,.memory=&scratch,.options=query,.algorithm={2,8,1000000},
    .operation={3,28,0,radius_spr_collect_acceptance::strict_profitable,radius_spr_collect_mode::all_profitable},
    .candidates=candidates,.candidate_capacity=28,.ranks=ranks,.rank_capacity=28};
  fitch_test::frozen frozen{source};REQUIRE(run_radius_spr_collect(job));const auto& s=job.report;
  CHECK(s.baseline_score==fa::score(boundary)&&s.baseline_ua_score==fa::ua(boundary)&&s.pairs==28&&s.scored_pairs==20&&s.invalid_pairs==8&&
    s.query_count==21&&s.profitable_pairs==fa::ranks(boundary)&&s.ranked_moves==fa::ranks(boundary)&&s.ties==20-fa::ranks(boundary)&&!s.worse&&
    tree.node_slots()==30&&tree.edge_slots()==89&&!tree.metrics.trial_committed&&frozen.unchanged(source)&&!scratch.current());
  for(uint64_t k=0;k<fa::ranks(boundary);++k){const auto& a=ranks[k];const auto& w=fa::move(boundary,k);
    CHECK(a.candidate_index==w.index&&a.src==w.src&&a.dst==w.dst&&a.lca==w.lca&&a.score==fa::score(boundary,k)&&a.ua_score==fa::ua(boundary,k));}
  if(boundary==1)for(unsigned i=0;i<28;++i){const bool valid=fa::c_candidate_scores[i]!=fa::none;
    CHECK(candidates[i].scored==valid);if(valid)CHECK(candidates[i].score==fa::c_candidate_scores[i]&&candidates[i].ua_score==fa::c_candidate_ua[i]);}
}
void observations(const larch3::resident_merger_fragments_all_report& r,const larch3::workspace_options& o,
                  const unsigned* boundaries,size_t count,const larch3::object_handle* handles,const graph* const* sources,
                  const fa::projection& before,const fa::projection& after,uint64_t held,uint64_t radius,uint64_t cap,bool complete){
  const bool replay=complete&&radius==3;uint64_t maximum{},source_current{},eligible_source{};size_t eligible{};
  for(size_t i=0;i<count;++i){if(fa::ranks(boundaries[i])>maximum)maximum=fa::ranks(boundaries[i]);bool duplicate{};
    for(size_t j=0;j<i;++j)duplicate|=sources[j]->memory==sources[i]->memory;if(!duplicate)source_current+=sources[i]->memory->current();}
  if(replay)for(size_t i=0;i<count;++i)if(fa::ranks(boundaries[i])==maximum){++eligible;bool duplicate{};
    for(size_t j=0;j<i;++j)if(fa::ranks(boundaries[j])==maximum)duplicate|=sources[j]->memory==sources[i]->memory;
    if(!duplicate)eligible_source+=sources[i]->memory->current();}
  const auto calls=after.calls-before.calls,records=after.projection_mutations-before.projection_mutations;
  CHECK(r.attempted&&r.completed==complete&&!r.cancelled&&r.start==12&&r.count==count&&r.radius==radius&&r.pair_cap==cap&&r.caller_report_bytes==sizeof(r)&&
    r.before.nodes==before.nodes&&r.before.edges==before.count&&r.status.nodes==after.nodes&&r.status.edges==after.count&&r.status.phase==larch3::merger_phase::ready&&
    r.reserved_bytes==held+o.controller_bytes+count*(o.working_bytes+o.output_bytes)&&r.baseline_added==count&&r.alternatives_added==calls-count&&
    r.fragment_calls==calls&&r.fragment_successes==calls&&!r.fragment_failures&&r.context_work.local_nodes==9*calls&&r.context_work.internal_edges==8*calls&&
    r.context_work.context_attachments==2*calls&&r.context_work.projection.edges==9*calls&&r.context_work.projection.mutation_records==records&&
    r.replay_batches_attempted==(replay?maximum:0)&&r.replay_batches_verified==(replay?maximum:0)&&r.replay_batches_completed==(replay?maximum:0)&&
    !r.controller.current_bytes&&!r.phase.sample_seed&&!r.phase.source_prepare_ns&&!r.phase.sampling_ns&&!r.phase.preparation.attempted&&!r.phase.preparation.prepared&&
    !r.phase.sampling.submitted&&r.phase.runtime.workers_used==o.workers&&r.baseline_score_batch.succeeded==count&&r.baseline_batch.succeeded==count&&
    r.phase.native_source_current_bytes==source_current&&r.baseline_source_current_bytes==source_current&&r.phase.search_source_current_bytes==source_current);
  CHECK(r.baseline_score_batch.aggregate_reserved_bytes==source_current+r.phase.native_controller_current_bytes+count*(o.working_bytes+o.output_bytes)&&
    r.phase.search.aggregate_reserved_bytes==source_current+r.phase.search_controller_current_bytes+count*(o.working_bytes+o.output_bytes));
  for(size_t i=0;i<count;++i){const auto b=boundaries[i];const auto& j=r.phase.jobs[i];const auto& s=j.search;const auto& a=r.baseline[i];
    const uint64_t added=replay?fa::ranks(b):0,scored=radius==1?0:cap==27?19:20;
    CHECK(equal(r.sources[i],handles[i])&&equal(j.source,handles[i])&&j.id==12+i&&j.initialized&&
      r.baseline_score_status[i]==sampling_job_status::succeeded&&r.baseline_score[i].score==fa::score(b)&&r.baseline_score[i].ua_score==fa::ua(b)&&
      r.baseline_score[i].nodes==10&&r.baseline_score[i].leaves==5&&a.attempted&&a.verified&&a.add_attempted&&a.added&&
      a.score==fa::score(b)&&a.ua_score==fa::ua(b)&&a.compact_mutations==5+uint64_t(b!=0)&&
      s.complete==complete&&s.incomplete==!complete&&s.baseline_score==fa::score(b)&&s.baseline_ua_score==fa::ua(b)&&
      s.pairs==(radius==1?8:cap)&&s.scored_pairs==scored&&s.invalid_pairs==8&&s.query_count==1+scored&&s.ranked_moves==added&&r.alternatives_added_per_row[i]==added&&
      !j.working.trial_committed&&j.working.trial_rolled_back==scored+added&&j.working.node_slots==10+scored+added&&j.working.edge_slots==9+4*(scored+added)&&
      !r.working[i].current_bytes&&!r.assigned[i].current_bytes&&r.working[i].limit_bytes==o.working_bytes&&r.assigned[i].limit_bytes==o.output_bytes&&
      !r.phase.views[i].selection.selected_nodes&&!r.phase.views[i].selection.rng_draws);
    if(replay&&fa::ranks(b)==maximum){const auto& row=r.last.jobs[i];const auto& w=fa::move(b,maximum-1);
      CHECK(row.eligible&&row.begun&&row.rolled_back&&row.selected.candidate_index==w.index&&row.selected.src==w.src&&row.selected.dst==w.dst&&
        row.selected.score==fa::score(b,maximum-1)&&row.selected.ua_score==fa::ua(b,maximum-1)&&row.assignment.verified&&row.assignment.added);}
    else CHECK(!r.last.jobs[i].eligible&&!r.last.jobs[i].begun&&!r.last.jobs[i].assignment.attempted);
    if(replay)CHECK(j.reassignment.score==fa::score(b,fa::ranks(b)-1)&&j.reassignment.ua_score==fa::ua(b,fa::ranks(b)-1));}
  if(replay)CHECK(r.last.rank==maximum-1&&r.last.eligible==eligible&&r.last.added==eligible&&r.last.batch.succeeded==eligible&&
    r.last.source_current_bytes==source_current&&r.last.batch.workers_used==(o.workers<eligible?o.workers:eligible)&&
    r.last.batch.aggregate_reserved_bytes==eligible_source+r.last.controller_current_bytes+eligible*(o.working_bytes+o.output_bytes));
  else CHECK(!r.last.eligible&&!r.last.batch.started&&!r.phase.publication.started);
  metrics(r.merge,after);
}
void scientific(const char* const* paths,storage_backend backing,uint32_t workers,const unsigned* boundaries,size_t count,
                uint64_t radius=3,uint64_t cap=28,bool full=false,bool repeat=false){
  auto o=larch3_test::options(backing,workers);memory_budget main{64*fa::mib},scratch{32*fa::mib};error e{};
  {larch3::workspace w{main,o};prepared in{};REQUIRE(prepare(w,paths,boundaries,count,in,e));
    larch3::object_handle handles[4]{};const graph* sources[4]{};
    for(size_t i=0;i<count;++i){handles[i]=in.fragments[boundaries[i]];sources[i]=w.graph_view(handles[i],e);REQUIRE(sources[i]);}
    raw_ranks(*sources[0],boundaries[0],backing);if(count>1&&boundaries[count-1]!=boundaries[0])raw_ranks(*sources[count-1],boundaries[count-1],backing);
    fitch_test::frozen first{*sources[0]},last{*sources[count-1]};larch3::object_handle held[16]{};unsigned held_count{};
    if(full)while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%u",held_count);REQUIRE(w.load(name,paths[1],held[held_count],e));++held_count;}
    const auto reservation=w.reserved_bytes(),current=main.current();auto p=fa::base();larch3::resident_merger_fragments_all_report r{};
    const unsigned batches=repeat?2:1;for(unsigned batch=0;batch<batches;++batch){const auto before=p;
      const bool complete=w.collect_merger_fragments_all(in.merger,handles,count,12,radius,cap,r,e);
      CHECK(complete==(cap==28));fa::append_batch(p,boundaries,count,radius==1||cap==27?0:fa::none);
      observations(r,o,boundaries,count,handles,sources,before,p,reservation,radius,cap,cap==28);
      CHECK(first.unchanged(*sources[0])&&last.unchanged(*sources[count-1])&&w.reserved_bytes()==reservation&&main.current()==current);}
    for(auto fragment:in.fragments)if(fragment.owner)REQUIRE(w.drop_graph(fragment,e));
    if(full&&w.object_count()==16)REQUIRE(w.drop_graph(held[--held_count],e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("out",in.merger,out,pub,e));
    for(unsigned i=0;i<held_count;++i)REQUIRE(w.drop_graph(held[i],e));const auto* g=w.graph_view(out,e);REQUIRE(g);fitch_test::frozen survivor{*g};
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(in.merger,retired,e));CHECK(survivor.unchanged(*g)&&!retired.released.current_bytes);
    CHECK(fa::science(*g,p)&&validate_semantics(*g,options(scratch,backing),e));w.clear();}
  CHECK(!main.current());
}
void poison_survivor(const char* const* paths){
  auto o=larch3_test::options(storage_backend::chain,1);memory_budget main{64*fa::mib},scratch{16*fa::mib};error e{};const unsigned b[]{1};
  {larch3::workspace w{main,o};prepared in{};REQUIRE(prepare(w,paths,b,1,in,e,true));larch3::resident_merger_fragments_all_report r{};
    REQUIRE(w.collect_merger_fragments_all(in.merger,&in.fragments[1],1,12,3,28,r,e));REQUIRE(w.drop_graph(in.fragments[1],e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};REQUIRE(w.publish_merger_prepared("prefix",in.merger,out,pub,e));
    const auto* g=w.graph_view(out,e);REQUIRE(g);fitch_test::frozen frozen{*g};
    CHECK(!w.collect_merger_fragments_all(in.merger,&in.full,1,20,3,28,r,e)&&!r.completed&&r.fragment_calls==1&&!r.fragment_successes&&r.fragment_failures==1&&
      r.baseline[0].verified&&r.baseline[0].add_attempted&&!r.baseline[0].added&&!r.baseline_added&&r.merge.graphs_added==2&&r.status.phase==larch3::merger_phase::failed);
    REQUIRE(w.drop_graph(in.full,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(in.merger,retired,e));
    CHECK(frozen.unchanged(*g)&&fa::science(*g,fa::expected(b,1))&&validate_semantics(*g,options(scratch),e));w.clear();}
  CHECK(!main.current());
}
} // namespace
int main(){
  literal_truth();char directory[]="/tmp/ogi-fragment-all-science-XXXXXX";if(!mkdtemp(directory))return 1;char names[3][256]{};const char* paths[3]{};
  for(unsigned b=0;b<3;++b){snprintf(names[b],sizeof names[b],"%s/source%u.pb",directory,b);paths[b]=names[b];memory_budget memory{32*fa::mib},writer{8*fa::mib};graph source{};error e{};
    if(!fa::emit(fa::whole(b),source,options(memory),e)||!save_native(source,paths[b],writer,e))return 1;}
  const unsigned c[]{1},mix[]{1,1,0},g[]{2};
  native_occurrences(storage_backend::chain,c,1);native_occurrences(storage_backend::cdra,mix,3);
  scientific(paths,storage_backend::chain,1,c,1);scientific(paths,storage_backend::chain,1,mix,3);
  scientific(paths,storage_backend::cdra,4,mix,3,3,28,true);scientific(paths,storage_backend::cdra,4,g,1);
  scientific(paths,storage_backend::chain,1,c,1,1);scientific(paths,storage_backend::cdra,4,mix,3,3,27);
  scientific(paths,storage_backend::chain,1,c,1,3,28,false,true);poison_survivor(paths);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("fixed CAA/AAA/GAA local ALL, two exterior contexts, complete occurrences and source-free union science passed");
  return failures?1:0;
}
