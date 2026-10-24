#include "spr_min_collect_fixture.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
#include <stdlib.h>
using namespace ogi_phylo;namespace rt=radius_test;namespace ct=collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"parallel radius science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* m,storage_backend storage,genome_mode mode,const graph* g=nullptr){
  load_options o{.memory=m,.storage=storage,.genomes=mode,.force_hash_collisions=true,.max_nodes=64,.max_edges=128};
  if(g)o.root_boundary={&g->genome_storage,g->nodes[g->root].genome};return o;
}
struct prediction{rt::pair pairs[rt::pair_capacity]{};radius_spr_rank ranks[4]{};uint64_t count{},baseline{},ua{},valid{},better{},ties{},worse{},ranked{};};
bool predict(const rt::model& m,uint64_t radius,uint64_t k,prediction& out){
  out={};int32_t assigned[rt::capacity][3]{};if(!m.score(out.baseline,out.ua,assigned))return false;size_t count{};
  if(!m.enumerate(radius,out.pairs,count))return false;out.count=count;radius_spr_rank eligible[rt::pair_capacity]{};uint64_t n{};
  for(uint64_t i=0;i<count;++i){const auto& p=out.pairs[i];if(!p.valid)continue;++out.valid;
    if(p.score==out.baseline)++out.ties;else if(p.score>out.baseline)++out.worse;else {++out.better;eligible[n++]={i,p.src,p.dst,p.lca,p.score,p.ua};}}
  const auto less=[](const radius_spr_rank& a,const radius_spr_rank& b){return a.score<b.score||(a.score==b.score&&(a.src<b.src||
    (a.src==b.src&&(a.dst<b.dst||(a.dst==b.dst&&a.candidate_index<b.candidate_index)))));};
  for(uint64_t i=1;i<n;++i){auto value=eligible[i];auto at=i;while(at&&less(value,eligible[at-1])){eligible[at]=eligible[at-1];--at;}eligible[at]=value;}
  out.ranked=n<k?n:k;for(uint64_t i=0;i<out.ranked;++i)out.ranks[i]=eligible[i];return true;
}
bool permute(const graph& source,graph& out,const load_options& requested,error& e){
  auto o=requested;o.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
  if(!out.initialize({.nodes=source.nodes.size(),.edges=source.edges.size(),.mutations=source.mutations.size(),.alleles=source.alleles.size(),
      .strings=source.strings.size(),.samples=source.samples.size(),.annotations=source.annotations.size()},o,e))return false;
  const auto map=[&](uint64_t n){return n?source.nodes.size()-n:0;};
  for(uint64_t i=0;i<source.strings.size();++i)out.strings[i]=source.strings[i];
  for(uint64_t i=0;i<source.samples.size();++i)out.samples[i]=source.samples[i];
  for(uint64_t i=0;i<source.annotations.size();++i)out.annotations[i]=source.annotations[i];
  for(uint64_t i=0;i<source.mutations.size();++i)out.mutations[i]=source.mutations[i];
  for(uint64_t i=0;i<source.alleles.size();++i)out.alleles[i]=source.alleles[i];
  for(uint64_t i=0;i<source.nodes.size();++i){out.nodes[map(i)]=source.nodes[i];out.nodes[map(i)].genome={};}
  for(uint64_t i=0;i<source.edges.size();++i){out.edges[i]=source.edges[i];out.edges[i].parent=map(source.edges[i].parent);out.edges[i].child=map(source.edges[i].child);}
  out.reference_sequence=source.reference_sequence;out.reference_id=source.reference_id;out.newick=source.newick;return finalize_graph(out,o,e);
}
void ranks_equal(const radius_spr_rank* actual,const prediction& p,uint64_t k){for(uint64_t i=0;i<k;++i){const auto& a=actual[i];const auto& b=p.ranks[i];
  CHECK(a.candidate_index==b.candidate_index&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.score==b.score&&a.ua_score==b.ua_score);}}
struct lane_owner {memory_budget work{16*mib},score{8*mib};working_tree tree{};};
bool singleton(graph& g,const load_options& o,error& e){if(!g.initialize({.nodes=2,.edges=1,.strings=4,.samples=1},o,e))return false;
  memcpy(&g.strings[0],"AAAa",4);g.reference_sequence={0,3};g.samples[0]={3,1};g.nodes[1].sample_count=1;
  g.edges[0]={.parent=0,.child=1,.weight=-0.0f};return finalize_graph(g,o,e);}
bool baseline(const working_tree& t,const graph& g){
  if(t.root()!=g.root||t.live_node_count()!=g.nodes.size()||t.live_edge_count()!=g.edges.size()||t.trial_pending())return false;
  for(uint64_t n=0;n<t.node_slots();++n){const auto& a=t.node_at(n);if(n>=g.nodes.size()){if(a.active)return false;continue;}const auto& b=g.nodes[n];
    if(!a.active||a.kind!=b.kind||a.child_count!=b.outgoing_count||!g.genome_storage.exact_equal(a.genome,b.genome))return false;
    if(n!=g.root&&a.parent_edge!=g.incoming[b.incoming_begin])return false;auto edge=a.first_child;
    for(uint64_t i=0;i<b.outgoing_count;++i){const auto wanted=g.outgoing[b.outgoing_begin+i];if(edge!=wanted)return false;edge=t.edge_at(edge).next;}
    if(edge!=spr_no_id)return false;
  }
  for(uint64_t e=0;e<t.edge_slots();++e){const auto& a=t.edge_at(e);if(e>=g.edges.size()){if(a.active)return false;continue;}const auto& b=g.edges[e];
    if(!a.active||a.parent!=b.parent||a.child!=b.child||memcmp(&a.weight,&b.weight,sizeof(float)))return false;}
  return true;
}
void compare(const radius_spr_parallel_job& j,const prediction& p,unsigned workers){const auto& r=j.report.scan;
  CHECK(j.status==sampling_job_status::succeeded&&j.report.journal_complete&&r.attempted&&r.complete&&!r.incomplete&&!r.cancelled&&r.baseline_scored&&
    r.baseline_score==p.baseline&&r.baseline_ua_score==p.ua&&r.pairs==p.count&&r.invalid_pairs==p.count-p.valid&&r.scored_pairs==p.valid&&
    r.profitable_pairs==p.better&&r.ties==p.ties&&r.worse==p.worse&&r.query_count==1+p.valid&&r.ranked_moves==p.ranked&&
    !r.initial_node_slots&&!r.initial_edge_slots&&!r.node_slots&&!r.edge_slots);
  uint64_t covered{},queries{},initialized{},valid{};
  for(unsigned lane=0;lane<workers;++lane){const auto& l=j.lanes[lane];initialized+=l.initialized;if(!l.initialized)continue;
    CHECK(l.working->usable()&&baseline(*l.working,*j.source)&&!l.working->metrics.trial_committed&&l.working->source()==j.source&&
      l.working->live_node_count()==j.source->nodes.size()&&l.working->live_edge_count()==j.source->edges.size()&&!l.memory->current());
    if(l.begin==l.end)continue;CHECK(l.begin==covered&&l.end<=p.count&&l.status==sampling_job_status::succeeded);covered=l.end;
    uint64_t v{},nodes=j.source->nodes.size(),edges=j.source->edges.size();
    for(uint64_t i=l.begin;i<l.end;++i){const auto& pair=p.pairs[i];if(pair.valid){++v;++nodes;const auto parent=j.source->edges[j.source->incoming[j.source->nodes[pair.src].incoming_begin]].parent;
        edges+=j.source->nodes[parent].outgoing_count==2?4:3;}
      CHECK(j.candidates[i].node_slots==nodes&&j.candidates[i].edge_slots==edges);}
    CHECK(l.report.pairs==l.end-l.begin&&l.report.scored_pairs==v&&l.report.query_count==v&&
      l.working->metrics.trial_started==v&&l.working->metrics.trial_rolled_back==v);queries+=l.report.query_count;valid+=v;
  }
  const auto active=p.count<workers?p.count:workers;
  CHECK(covered==p.count&&queries==p.valid&&valid==p.valid&&initialized==j.report.initialized_lanes&&j.report.active_lanes==active&&initialized==(active?active:1));
  for(uint64_t i=0;i<p.count;++i){const auto& a=j.candidates[i];const auto& b=p.pairs[i];
    CHECK(a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.attempted&&a.valid==b.valid&&a.scored==b.valid&&a.problem==(b.valid?errc::none:errc::invalid_graph));
    if(b.valid)CHECK(a.score==b.score&&a.ua_score==b.ua);
  }ranks_equal(j.ranks,p,j.max_moves);
}
void scientific(unsigned kind,bool fixed,bool reordered,unsigned workers,uint64_t k,storage_backend storage,genome_mode mode){
  memory_budget output_memory[4]{memory_budget{32*mib},memory_budget{32*mib},memory_budget{32*mib},memory_budget{32*mib}},scratch{16*mib};
  graph output[4]{};uint64_t retained{};error e{};
  {memory_budget source_memory{32*mib},control{16*mib};graph source{};rt::model original{};
    if(reordered){memory_budget temporary{32*mib};graph first{};REQUIRE(ct::selected_tree(first,options(&temporary,storage,mode),e)&&original.initialize(first)&&permute(first,source,options(&source_memory,storage,mode),e));}
    else if(kind==4)REQUIRE(ct::selected_tree(source,options(&source_memory,storage,mode),e));
    else if(kind==5)REQUIRE(singleton(source,options(&source_memory,storage,mode),e));
    else REQUIRE(rt::fixture(source,options(&source_memory,storage,mode),e,kind,fixed));
    rt::model model{};REQUIRE(model.initialize(source));const uint64_t radius=kind==4||reordered?3:2;prediction p{};REQUIRE(predict(model,radius,k,p));
    if(!reordered&&kind==0&&!fixed){CHECK(p.count==8&&p.valid==4&&p.baseline==2&&p.ua==1&&p.better==2);
      for(unsigned i=0;i<8;++i)CHECK(p.pairs[i].src==rt::r2_src[i]&&p.pairs[i].dst==rt::r2_dst[i]&&(!p.pairs[i].valid||p.pairs[i].score==rt::r2_scores[i]));}
    if(kind==0&&fixed)CHECK(p.count==8&&p.valid==4&&p.baseline==1&&!p.ua&&!p.better&&p.ties==4);
    if(kind==1)CHECK(!p.baseline&&!p.ua&&!p.better&&p.ties==p.valid);
    if(kind==5)CHECK(!p.count&&!p.valid&&!p.baseline&&!p.ua&&!p.ranked);
    if(kind==4&&!reordered){CHECK(p.count==28&&p.valid==20&&p.baseline==4&&!p.ua&&p.better==6&&p.ties==14&&!p.worse);
      for(uint64_t i=0;i<p.ranked;++i)CHECK(p.ranks[i].candidate_index==ct::ranked[i].index&&p.ranks[i].src==ct::ranked[i].src&&p.ranks[i].dst==ct::ranked[i].dst&&p.ranks[i].score==ct::ranked[i].score);}
    if(reordered){prediction before{};REQUIRE(predict(original,radius,k,before));CHECK(before.count==p.count&&before.valid==p.valid&&before.baseline==p.baseline&&before.ua==p.ua);
      for(uint64_t i=0;i<p.count;++i){const auto& a=p.pairs[i];const uint64_t src=a.src?model.source_nodes-a.src:0,dst=a.dst?model.source_nodes-a.dst:0,lca=a.lca?model.source_nodes-a.lca:0;
        bool found{};for(uint64_t x=0;x<before.count;++x){const auto& b=before.pairs[x];if(b.src==src&&b.dst==dst&&b.lca==lca){found=true;CHECK(a.valid==b.valid&&(!a.valid||(a.score==b.score&&a.ua==b.ua)));}}
        CHECK(found);}}
    fitch_test::frozen frozen{source};lane_owner owners[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[rt::pair_capacity]{};radius_spr_rank ranks[4]{};
    for(unsigned i=0;i<workers;++i){lanes[i].working=&owners[i].tree;lanes[i].working_memory=&owners[i].work;lanes[i].memory=&owners[i].score;}
    sampling_executor executor{};sampling_batch_options batch_options{.memory=&control,.workers=workers,.aggregate_owned_bytes=512*mib};REQUIRE(executor.initialize(workers,batch_options,e));
    radius_spr_parallel_job j{};j.id=19;j.source=&source;j.options=options(nullptr,storage,mode,&source);j.algorithm={2,8,1000000};j.operation={radius,p.count?p.count:1};
    j.max_moves=k;j.lanes=lanes;j.lane_count=workers;j.candidates=candidates;j.candidate_capacity=rt::pair_capacity;j.ranks=ranks;j.rank_capacity=4;
    const auto source_current=source_memory.current(),controller_current=control.current();sampling_spr_batch_metrics batch{};REQUIRE(executor.run_radius_spr_parallel(j,batch,e));compare(j,p,workers);
    CHECK(j.report.source_current_bytes==source_current&&j.report.controller_current_bytes==controller_current&&
      j.report.reserved_bytes==source_current+controller_current+workers*24*mib&&frozen.unchanged(source));
    // The old serial collector supplies an additional equal-science control.
    {lane_owner serial{};REQUIRE(serial.tree.initialize(source,options(&serial.work,storage,mode,&source),e,{p.count+k}));radius_spr_candidate records[rt::pair_capacity]{};radius_spr_rank chosen[4]{};
      radius_spr_collect_job old{};old.working=&serial.tree;old.memory=&serial.score;old.options=options(&serial.score,storage,mode,&source);old.algorithm=j.algorithm;
      old.operation={radius,p.count?p.count:1,k};old.candidates=records;old.candidate_capacity=rt::pair_capacity;old.ranks=chosen;old.rank_capacity=4;REQUIRE(run_radius_spr_collect(old));
      CHECK(old.report.query_count==j.report.scan.query_count&&old.report.scored_pairs==p.valid);ranks_equal(chosen,p,k);
      for(uint64_t i=0;i<p.count;++i)CHECK(records[i].src==candidates[i].src&&records[i].dst==candidates[i].dst&&records[i].lca==candidates[i].lca&&
        records[i].valid==candidates[i].valid&&(!records[i].valid||(records[i].score==candidates[i].score&&records[i].ua_score==candidates[i].ua_score)));}
    // Replay published recipes on a separately planned owner, outside scan work.
    lane_owner publication_owner{};auto expected=model;
    if(p.ranked)REQUIRE(publication_owner.tree.initialize(source,options(&publication_owner.work,storage,mode,&source),e,{k}));
    for(uint64_t i=0;i<p.ranked;++i){auto changed=expected;changed.apply(ranks[i].src,ranks[i].dst);spr_result move{};spr_trial_token token{};
      REQUIRE(publication_owner.tree.begin_trial(ranks[i].src,ranks[i].dst,move,token,e));CHECK(move.new_parent==changed.slots-1);
      {graph projection{};working_fitch_job publication{};publication.input=&publication_owner.tree;publication.memory=&output_memory[i];publication.options=options(&output_memory[i],storage,mode);
        publication.algorithm=j.algorithm;publication.mode=working_fitch_mode::compact_snapshot;publication.projection=&projection;publication.output=&output[i];REQUIRE(run_working_fitch(publication));
        CHECK(publication.score==ranks[i].score&&publication.ua_score==ranks[i].ua_score&&rt::exact_output(source,changed,output[i]));}
      REQUIRE(publication_owner.tree.rollback_trial(token,e));expected.slots=changed.slots;expected.edge_slots=changed.edge_slots;++retained;
    }CHECK(frozen.unchanged(source));
  }
  for(uint64_t i=0;i<retained;++i)CHECK(validate_semantics(output[i],options(&scratch,storage,mode,&output[i]),e)&&validate_semantics_dense(output[i],options(&scratch,storage,mode,&output[i]),e));
}
void integer(const char* key,uint64_t v){printf(" %s=%llu",key,static_cast<unsigned long long>(v));}
void budget(const char* name,const memory_budget& m){printf("budget %s",name);integer("limit",m.limit());integer("current",m.current());integer("peak",m.peak());
  integer("scratch_peak",m.scratch_peak());integer("allocations",m.allocation_count());integer("copies",m.tracked_copy_bytes());putchar('\n');}
load_options bench_options(memory_budget* m,const graph* g=nullptr){load_options o{.memory=m,.max_nodes=20000,.max_edges=40000};
  if(g)o.root_boundary={&g->genome_storage,g->nodes[g->root].genome};return o;}
int benchmark(int argc,char** argv){
  if(argc!=4||strcmp(argv[1],"--bench")||(strcmp(argv[3],"1")&&strcmp(argv[3],"4")))return 2;
  const unsigned workers=!strcmp(argv[3],"4")?4:1;const auto started=clock_ns();error e{};
  memory_budget full_memory{32*mib},atlas_memory{16*mib},fragment_memory{32*mib},perturb_memory{16*mib},verification{16*mib},source_memory{32*mib},control{16*mib};
  graph source{};uint64_t load_ns{},extract_ns{},perturb_ns{},preparation_ns{},positions{};
  const bool prepared=[&](){input_source input{};graph full{},fragment{};anchored_source atlas{};working_tree changed{};
    auto at=clock_ns();if(!input.open(argv[2],{},full_memory,e)||!load_native(input.view(),bench_options(&full_memory),full,e)||!finalize_graph(full,bench_options(&full_memory),e))return false;
    load_ns=clock_ns()-at;if(full.nodes.size()!=13299||full.edges.size()!=13298||full.reference_sequence.size!=29903)
      return fail(e,errc::invalid_graph,0,"parallel benchmark requires the frozen real10k TREE");
    at=clock_ns();anchor_handle anchor{};anchored_extraction_metrics extraction{};
    if(!atlas.initialize(full,1,bench_options(&atlas_memory),e)||!atlas.prepare_anchor(18,anchor,e)||
      !atlas.extract(anchor,fragment,bench_options(&fragment_memory),extraction,e)||!atlas.verify(anchor,fragment,bench_options(&verification),e))return false;
    extract_ns=clock_ns()-at;if(fragment.nodes.size()!=63||fragment.edges.size()!=62||extraction.leaves!=47||
      atlas.preorder_node(anchor.preorder_begin()+1)!=205||atlas.preorder_node(anchor.preorder_begin()+13)!=1081)
      return fail(e,errc::invalid_graph,18,"frozen real10k anchor/preorder recipe differs");
    at=clock_ns();spr_result move{};compact_snapshot_metrics projection{};
    if(!changed.initialize(fragment,bench_options(&perturb_memory,&fragment),e,{1})||!changed.apply(2,14,move,e)||
      move.old_parent!=1||move.suppressed||move.new_parent!=63||!snapshot_working_tree_compact(changed,source,bench_options(&source_memory),projection,e)||
      !validate_semantics(source,bench_options(&verification,&source),e))return false;
    perturb_ns=clock_ns()-at;return source.nodes.size()==64&&source.edges.size()==63;
  }();preparation_ns=clock_ns()-started;
  if(!prepared){fprintf(stderr,"parallel benchmark preparation: %s code%u offset%llu\n",e.message,unsigned(e.code),static_cast<unsigned long long>(e.offset));return 1;}
  uint8_t seen[29904]{};for(uint64_t n=0;n<source.nodes.size();++n)if(n==source.root||source.nodes[n].kind==node_kind::leaf){
    auto cursor=source.genome_storage.begin(source.nodes[n].genome);genome_entry entry{};while(source.genome_storage.next(cursor,entry))if(!seen[entry.position]){seen[entry.position]=1;++positions;}}
  uint64_t cleanup_begin{},cleanup_ns{};
  {buffer<radius_spr_candidate> records{control};if(!records.resize(1172,e))return 1;radius_spr_rank ranks[4]{};lane_owner owners[4]{};radius_spr_parallel_lane lanes[4]{};
    for(unsigned i=0;i<workers;++i){lanes[i].working=&owners[i].tree;lanes[i].working_memory=&owners[i].work;lanes[i].memory=&owners[i].score;}
    sampling_executor executor{};sampling_batch_options configuration{.memory=&control,.workers=workers,.aggregate_owned_bytes=512*mib};if(!executor.initialize(workers,configuration,e))return 1;
    radius_spr_parallel_job job{};job.source=&source;job.options=bench_options(nullptr,&source);job.algorithm={16,1000000,1000000000};job.operation={2,1172};job.max_moves=4;
    job.lanes=lanes;job.lane_count=workers;job.candidates=records.data();job.candidate_capacity=records.size();job.ranks=ranks;job.rank_capacity=4;
    fitch_test::frozen frozen{source};sampling_spr_batch_metrics batch{};const auto at=clock_ns();
    if(!executor.run_radius_spr_parallel(job,batch,e)){fprintf(stderr,"parallel benchmark scan: %s code%u offset%llu\n",e.message,unsigned(e.code),static_cast<unsigned long long>(e.offset));return 1;}
    const auto api_ns=clock_ns()-at;const auto& r=job.report.scan;
    if(!r.complete||!job.report.journal_complete||r.pairs!=1172||r.query_count!=1+r.scored_pairs||!frozen.unchanged(source))return 1;
    printf("parallel_radius_bench");integer("workers",workers);integer("source_nodes",source.nodes.size());integer("source_edges",source.edges.size());integer("source_mutations",source.mutations.size());
    integer("reference_bytes",source.reference_sequence.size);integer("source_ua_entries",source.nodes[source.root].genome.count);integer("leaf_ua_sparse_positions",positions);
    integer("baseline",r.baseline_score);integer("baseline_ua",r.baseline_ua_score);integer("pairs",r.pairs);integer("invalid",r.invalid_pairs);integer("scored",r.scored_pairs);
    integer("profitable",r.profitable_pairs);integer("ties",r.ties);integer("worse",r.worse);integer("queries",r.query_count);integer("ranked",r.ranked_moves);
    integer("load_ns",load_ns);integer("atlas_extract_verify_ns",extract_ns);integer("perturb_validate_ns",perturb_ns);integer("preparation_ns",preparation_ns);
    integer("api_wall_ns",api_ns);integer("kernel_total_ns",r.total_ns);integer("baseline_ns",r.baseline_ns);integer("enumeration_ns",job.report.enumeration_ns);
    integer("initialize_work_ns",job.report.initialize_ns);integer("joined_scan_ns",r.scan_ns);integer("query_work_ns",r.query_ns);integer("rank_ns",r.rank_ns);
    integer("initialized_lanes",job.report.initialized_lanes);integer("active_lanes",job.report.active_lanes);integer("source_current",job.report.source_current_bytes);
    integer("controller_current",job.report.controller_current_bytes);integer("admission",job.report.reserved_bytes);integer("batch_submitted",batch.submitted);
    integer("batch_succeeded",batch.succeeded);integer("batch_started",batch.started);integer("batch_workers_used",batch.workers_used);integer("before_report_ns",clock_ns()-started);putchar('\n');
    for(uint64_t i=0;i<r.pairs;++i){const auto& c=records[i];printf("candidate");integer("index",i);integer("src",c.src);integer("dst",c.dst);integer("lca",c.lca);
      integer("valid",c.valid);integer("scored",c.scored);integer("score",c.scored?c.score:0);integer("ua",c.scored?c.ua_score:0);putchar('\n');}
    for(uint64_t i=0;i<r.ranked_moves;++i){const auto& q=ranks[i];printf("rank");integer("index",i);integer("candidate",q.candidate_index);integer("src",q.src);integer("dst",q.dst);
      integer("lca",q.lca);integer("score",q.score);integer("ua",q.ua_score);putchar('\n');}
    for(unsigned i=0;i<workers;++i){const auto& l=lanes[i];printf("lane");integer("index",i);integer("begin",l.begin);integer("end",l.end);integer("initialized",l.initialized);
      integer("status",unsigned(l.status));integer("pairs",l.report.pairs);integer("queries",l.report.query_count);integer("scored",l.report.scored_pairs);
      integer("node_slots",l.working->node_slots());integer("edge_slots",l.working->edge_slots());integer("rolled_back",l.working->metrics.trial_rolled_back);
      integer("committed",l.working->metrics.trial_committed);integer("initialize_ns",l.initialize_ns);integer("query_ns",l.report.query_ns);
      integer("allocations",l.allocation_delta);integer("copies",l.copy_delta);putchar('\n');char name[24]{};
      snprintf(name,sizeof name,"work%u",i);budget(name,owners[i].work);snprintf(name,sizeof name,"score%u",i);budget(name,owners[i].score);}
    cleanup_begin=clock_ns();
  }cleanup_ns=clock_ns()-cleanup_begin;
  printf("cleanup");integer("lane_runtime_ns",cleanup_ns);integer("before_source_destruction_ns",clock_ns()-started);putchar('\n');
  budget("full_source",full_memory);budget("atlas",atlas_memory);budget("fragment",fragment_memory);budget("perturb",perturb_memory);budget("verification",verification);
  budget("scan_source",source_memory);budget("controller",control);
  return 0;
}
} // namespace
int main(int argc,char** argv){if(argc>1)return benchmark(argc,argv);const unsigned workers[]{1,2,4};
  for(auto w:workers){scientific(0,false,false,w,4,storage_backend::chain,genome_mode::shared);
    scientific(0,true,false,w,2,storage_backend::cdra,genome_mode::copied);
    scientific(1,false,false,w,1,storage_backend::chain,genome_mode::shared);
    scientific(2,false,false,w,4,storage_backend::cdra,genome_mode::copied);
    scientific(3,false,false,w,4,storage_backend::chain,genome_mode::shared);
    scientific(4,false,false,w,4,storage_backend::chain,genome_mode::shared);
    scientific(4,false,true,w,4,storage_backend::cdra,genome_mode::copied);
    scientific(5,false,false,w,4,storage_backend::chain,genome_mode::shared);}
  if(!failures)puts("one-TREE parallel complete journal/Sankoff/topK/IDs/UA, serial controls and source-free assigned outputs passed");return failures?1:0;
}
