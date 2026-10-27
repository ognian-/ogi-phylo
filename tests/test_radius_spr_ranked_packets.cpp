#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <ogi_phylo/merge.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace ct=collect_test;namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"ranked packet science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory,const graph* source=nullptr){load_options o{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
void rank(const radius_spr_rank& actual,unsigned index){const auto& p=ct::ranked[index];CHECK(actual.candidate_index==p.index&&actual.src==p.src&&actual.dst==p.dst&&actual.lca==p.lca&&actual.score==p.score&&!actual.ua_score);}
void totals(const radius_spr_collect_report& r){CHECK(r.attempted&&r.baseline_scored&&r.complete&&!r.incomplete&&!r.cancelled&&r.baseline_score==4&&!r.baseline_ua_score&&
  r.pairs==28&&r.scored_pairs==20&&r.invalid_pairs==8&&r.profitable_pairs==6&&r.ties==14&&!r.worse&&r.query_count==21&&r.ranked_moves==4);}
void literals(){constexpr uint64_t valid[]{4,3,3,4,4,2},width[]{5,5,5,5,5,3};uint64_t begin{},scored{},strict{},sum{};ct::witness chosen[4]{};unsigned kept{};
  for(unsigned packet=0;packet<6;++packet){uint64_t actual{};for(uint64_t i=begin;i<begin+width[packet];++i){if(ct::scores[i]==ct::none)continue;++actual;if(ct::scores[i]>=4)continue;++strict;
      const ct::witness candidate{ct::scores[i],ct::src[i],ct::dst[i],i,0};unsigned at{};while(at<kept&&(chosen[at].score<candidate.score||(chosen[at].score==candidate.score&&(chosen[at].src<candidate.src||(chosen[at].src==candidate.src&&chosen[at].dst<candidate.dst)))))++at;
      if(at==4)continue;if(kept<4)++kept;for(unsigned k=kept-1;k>at;--k)chosen[k]=chosen[k-1];chosen[at]=candidate;}
    CHECK(actual==valid[packet]);scored+=actual;sum+=width[packet];begin+=width[packet];if(packet==1)CHECK(kept==2&&chosen[0].index==8&&chosen[1].index==9);if(packet==2)CHECK(kept==3&&chosen[0].index==10&&chosen[1].index==8&&chosen[2].index==9);}
  CHECK(sum==28&&scored==20&&strict==6&&kept==4);for(unsigned i=0;i<4;++i)CHECK(chosen[i].index==ct::ranked[i].index);}
struct owner{memory_budget work{8*mib},score{8*mib};working_tree tree{};};
bool restored(const working_tree& tree,const graph& source){if(!tree.usable()||tree.trial_pending()||tree.root()!=source.root||tree.node_slots()!=10||tree.edge_slots()!=9||tree.live_node_count()!=10||tree.live_edge_count()!=9)return false;
  for(uint64_t n=0;n<10;++n){const auto& a=tree.node_at(n);const auto& b=source.nodes[n];if(!a.active||a.source_node!=n||a.kind!=b.kind||a.genome.id!=b.genome.id||a.genome.count!=b.genome.count||a.child_count!=b.outgoing_count)return false;
    auto edge=a.first_child;for(uint64_t c=0;c<b.outgoing_count;++c){if(edge!=source.outgoing[b.outgoing_begin+c])return false;edge=tree.edge_at(edge).next;}if(edge!=spr_no_id)return false;}
  for(uint64_t e=0;e<9;++e){const auto& a=tree.edge_at(e);const auto& b=source.edges[e];if(!a.active||a.parent!=b.parent||a.child!=b.child||memcmp(&a.weight,&b.weight,4))return false;}return true;}
void last_packet(const radius_spr_ranked_packet_job& job,const owner (&storage)[4]){const auto& j=job.scan;const auto& p=job.packets;
  CHECK(p.enumeration_complete&&p.attempted_packets==6&&p.completed_packets==6&&p.last_begin==25&&p.last_end==28&&p.peak_packet_pairs==5&&
    p.last_batch.started&&p.last_batch.submitted==3&&p.last_batch.succeeded==3&&p.last_batch.workers_used==3&&!p.last_batch.failed&&!p.last_batch.cancelled&&
    !j.report.journal_complete&&j.report.initialized_lanes==4&&j.report.active_lanes==3&&j.report.trial_history==spr_trial_history::reuse_scratch&&j.report.scan.initial_nodes==10&&j.report.scan.initial_edges==9&&
    j.report.scan.initial_node_slots==10&&j.report.scan.initial_edge_slots==9&&!j.report.scan.node_slots&&!j.report.scan.edge_slots);
  constexpr uint64_t trials[]{7,4,6,3};for(unsigned lane=0;lane<4;++lane){const auto& a=j.lanes[lane];CHECK(a.initialized&&restored(*a.working,*j.source)&&a.working->metrics.planned_additional_node_slots==1&&
      a.working->metrics.trial_started==trials[lane]&&a.working->metrics.trial_rolled_back==trials[lane]&&!a.working->metrics.trial_committed&&!a.working->metrics.inventory_growths&&!storage[lane].score.current());
    if(lane==3){CHECK(!a.begin&&!a.end&&a.status==sampling_job_status::pending&&!a.report.attempted&&!a.report.pairs&&!a.report.scored_pairs);continue;}
    const auto i=25+lane;const auto& record=j.candidates[lane];const bool valid=ct::scores[i]!=ct::none;CHECK(a.begin==i&&a.end==i+1&&a.status==sampling_job_status::succeeded&&a.report.complete&&a.report.pairs==1&&a.report.scored_pairs==uint64_t(valid)&&a.report.query_count==uint64_t(valid)&&a.report.node_slots==10&&a.report.edge_slots==9&&
      record.attempted&&record.src==ct::src[i]&&record.dst==ct::dst[i]&&record.valid==valid&&record.scored==valid&&record.node_slots==10&&record.edge_slots==9&&record.problem==(valid?errc::none:errc::invalid_graph));
    if(valid)CHECK(record.score==ct::scores[i]&&!record.ua_score);else CHECK(record.problem_offset==ct::dst[i]);}
  for(unsigned i=3;i<5;++i)CHECK(!j.candidates[i].attempted&&!j.candidates[i].valid&&!j.candidates[i].scored);}
bool assign(const working_tree& work,const graph& source,graph& output,memory_budget& memory,uint64_t score,error& e){graph projection{};working_fitch_job job{};job.input=&work;job.memory=&memory;job.options=options(&memory,&source);job.algorithm={2,8,1000000};job.mode=working_fitch_mode::compact_snapshot;job.projection=&projection;job.output=&output;
  return run_working_fitch(job)&&job.score==score&&!job.ua_score;}
void source_free(const graph (&output)[4],const rt::model (&models)[4],const graph& merged){memory_budget scratch{16*mib};error e{};for(unsigned i=0;i<4;++i){const auto& g=output[i];const auto& m=models[i];uint64_t score{},ua{},dense{},logical[rt::capacity]{};int32_t assigned[rt::capacity][3]{};
    REQUIRE(m.score(score,ua,assigned));CHECK(score==ct::ranked[i].score&&!ua&&g.nodes.size()==m.count&&g.edges.size()+1==m.count&&g.mutations.size()==score&&g.alleles.size()==score);
    for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){logical[dense]=n;CHECK(g.nodes[dense].source_id==int64_t(n));for(unsigned p=0;p<3;++p)CHECK(fitch_test::base(g,dense,int32_t(p+1))==assigned[n][p]);++dense;}
    for(uint64_t edge=0;edge<g.edges.size();++edge){const auto& arc=g.edges[edge];uint64_t changes{};for(unsigned p=0;p<3;++p){const auto a=assigned[logical[arc.parent]][p],b=assigned[logical[arc.child]][p];if(a==b)continue;REQUIRE(changes<arc.mutation_count);const auto& mutation=g.mutations[arc.mutation_begin+changes++];CHECK(mutation.position==int32_t(p+1)&&mutation.parent==a&&mutation.has_reference&&!mutation.reference&&mutation.allele_count==1&&g.alleles[mutation.alleles_begin]==b&&!mutation.chromosome.size);}CHECK(changes==arc.mutation_count);}
    CHECK(validate_semantics(g,options(&scratch,&g),e)&&validate_semantics_dense(g,options(&scratch,&g),e));}
  CHECK(ct::science(merged,3,4)&&validate_semantics(merged,options(&scratch),e)&&validate_semantics_dense(merged,options(&scratch),e)&&!scratch.current());}
void scientific(working_fitch_scoring scoring){memory_budget output_memory[4]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}},merged_memory{16*mib};graph output[4]{},merged{};rt::model models[4]{};error e{};
  {memory_budget source_memory{16*mib},base_memory{16*mib},controller{16*mib},legacy_work{8*mib},legacy_score{8*mib},publish_work{8*mib},baseline_memory{16*mib},merge_memory{32*mib};graph input{},base{},baseline{};
    REQUIRE(ct::selected_tree(input,options(&source_memory),e)&&ct::emit(base,options(&base_memory),e));rt::model pure{};REQUIRE(pure.initialize(input)&&ct::literal_scan(pure));CHECK(input.mutations.size()==5);fitch_test::frozen frozen{input};
    working_tree legacy{};REQUIRE(legacy.initialize(input,options(&legacy_work,&input),e,{32}));radius_spr_candidate full[28]{};radius_spr_rank old_ranks[4]{};radius_spr_collect_job old{};old.working=&legacy;old.memory=&legacy_score;old.options=options(&legacy_score,&input);old.algorithm={2,8,1000000};old.operation={3,28,4};old.operation.scoring=scoring;old.candidates=full;old.candidate_capacity=28;old.ranks=old_ranks;old.rank_capacity=4;
    REQUIRE(run_radius_spr_collect(old));totals(old.report);for(unsigned i=0;i<4;++i)rank(old_ranks[i],i);for(unsigned i=0;i<28;++i){const bool valid=ct::scores[i]!=ct::none;CHECK(full[i].src==ct::src[i]&&full[i].dst==ct::dst[i]&&full[i].valid==valid&&full[i].scored==valid);if(valid)CHECK(full[i].score==ct::scores[i]&&full[i].ua_score==ct::uas[i]);}
    CHECK(legacy.node_slots()==30&&legacy.edge_slots()==89&&legacy.metrics.trial_started==20&&legacy.metrics.trial_rolled_back==20&&!legacy.metrics.trial_committed&&!legacy_score.current());
    owner storage[4]{};radius_spr_parallel_lane lanes[4]{};for(unsigned i=0;i<4;++i)lanes[i]={.working=&storage[i].tree,.working_memory=&storage[i].work,.memory=&storage[i].score};radius_spr_candidate packet[5]{};radius_spr_rank selected[4]{};
    static_assert(sizeof(packet)<sizeof(full));sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=512*mib},e));radius_spr_ranked_packet_job job{};auto& j=job.scan;j.id=12;j.source=&input;j.options=options(nullptr,&input);j.algorithm={2,8,1000000};j.operation={3,28,scoring};j.max_moves=4;j.lanes=lanes;j.lane_count=4;j.candidates=packet;j.candidate_capacity=5;j.ranks=selected;j.rank_capacity=4;j.trial_history=spr_trial_history::reuse_scratch;
    sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_ranked_packets(job,batch,e));CHECK(j.status==sampling_job_status::succeeded&&batch.started&&batch.submitted==23&&batch.succeeded==23&&batch.workers_requested==4&&batch.workers_used==4&&!batch.failed&&!batch.cancelled);totals(j.report.scan);last_packet(job,storage);
    CHECK(j.report.scan.index.prepared==(scoring==working_fitch_scoring::affected_ancestors));if(scoring==working_fitch_scoring::affected_ancestors)CHECK(j.report.scan.index.queries==20&&j.report.scan.index.active_nodes==10);
    for(unsigned i=0;i<4;++i){rank(selected[i],i);CHECK(selected[i].candidate_index==old_ranks[i].candidate_index&&selected[i].src==old_ranks[i].src&&selected[i].dst==old_ranks[i].dst&&selected[i].lca==old_ranks[i].lca&&selected[i].score==old_ranks[i].score&&selected[i].ua_score==old_ranks[i].ua_score);}CHECK(frozen.unchanged(input));
    working_tree publication{};REQUIRE(publication.initialize(input,options(&publish_work,&input),e,{4})&&assign(publication,input,baseline,baseline_memory,4,e)&&rt::exact_output(input,pure,baseline));merge_dag merge{};REQUIRE(merge.initialize(options(&merge_memory),e)&&merge.add(base,e)&&merge.add(baseline,e));
    auto restored=pure;for(unsigned i=0;i<4;++i){models[i]=restored;const auto move=models[i].apply(selected[i].src,selected[i].dst);spr_result actual{};spr_trial_token token{};REQUIRE(publication.begin_trial(selected[i].src,selected[i].dst,actual,token,e));CHECK(actual.new_parent==move.new_parent);
      REQUIRE(assign(publication,input,output[i],output_memory[i],selected[i].score,e));CHECK(rt::exact_output(input,models[i],output[i]));REQUIRE(merge.add(output[i],e)&&publication.rollback_trial(token,e));restored.slots=models[i].slots;restored.edge_slots=models[i].edge_slots;}
    const auto want=ct::expected(3,4);CHECK(merge.metrics.graphs_added==6&&merge.metrics.source_nodes==61&&merge.metrics.source_edges==57&&merge.node_count()==want.nodes&&merge.edge_count()==want.count&&merge.metrics.duplicate_nodes==33&&merge.metrics.duplicate_edges==16);
    REQUIRE(merge.snapshot(merged,options(&merged_memory),e));CHECK(ct::science(merged,3,4)&&frozen.unchanged(input));}
  source_free(output,models,merged);
}
} // namespace
int main(){literals();scientific(working_fitch_scoring::full_tree);scientific(working_fitch_scoring::affected_ancestors);if(!failures)puts("bounded ranked packets preserve global top-K, complete scientific work and fresh source-free payload with packet-sized candidate storage");return failures?1:0;}
