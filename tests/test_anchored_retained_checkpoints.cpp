#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/sampling_view.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Anchored checkpoint assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint64_t roots[]{2,9,1,2, 9,2,9,1, 2,2,9,9, 1,9,2,1};
struct link {uint64_t parent{},child{},clade{};float weight{};};
struct model {uint64_t nodes{},edges{};int32_t states[64][3]{};uint8_t names[64]{};link links[64]{};};
bool emit(const model& v,graph& g,const load_options& o,error& err){
  uint64_t mutations{},samples{};
  for(uint64_t n=0;n<v.nodes;++n)samples+=v.names[n]!=0;
  for(uint64_t e=0;e<v.edges;++e)for(unsigned p=0;p<3;++p)mutations+=v.states[v.links[e].parent][p]!=v.states[v.links[e].child][p];
  if(!g.initialize({.nodes=v.nodes,.edges=v.edges,.mutations=mutations,.alleles=mutations,.strings=3+samples,.samples=samples},o,err))return false;
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};uint64_t sample{},mutation{};
  for(uint64_t n=0;n<v.nodes;++n){g.nodes[n].source_id=n%2?-17:991;
    if(v.names[n]){g.strings[3+sample]=v.names[n];g.samples[sample]={3+sample,1};auto& node=g.nodes[n];
      node.compat_sample_present=true;node.compat_sample=g.samples[sample];node.samples_begin=sample++;node.sample_count=1;}}
  for(uint64_t e=0;e<v.edges;++e){const auto& in=v.links[e];auto& out=g.edges[e];
    out={.source_id=e%2?-99:711,.parent=in.parent,.child=in.child,.clade=in.clade,.mutation_begin=mutation,.weight=in.weight};
    for(unsigned p=0;p<3;++p){const auto a=v.states[in.parent][p],b=v.states[in.child][p];if(a==b)continue;
      g.mutations[mutation]={.position=int32_t(p+1),.parent=a,.reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++]=b;++out.mutation_count;}}
  return finalize_graph(g,o,err);
}
bool fixture(graph& g,const load_options& o,error& err){
  model v{};v.nodes=16;v.edges=15;
  constexpr uint64_t parents[]{none,0,1,2,3,3,2,6,6,1,9,10,10,9,13,13};
  constexpr uint64_t leaves[]{4,5,7,8,11,12,14,15};uint64_t clades[16]{};
  for(uint64_t n=1;n<16;++n){v.states[n][0]=2;v.states[n][1]=1;v.states[n][2]=3;
    v.links[n-1]={parents[n],n,clades[parents[n]]++,n==2?-0.0f:float(n+1)};}
  for(unsigned i=0;i<8;++i){const auto n=leaves[i];v.names[n]=uint8_t('a'+i);v.states[n][0]=int32_t(i%2);v.states[n][2]=0;}
  return emit(v,g,o,err);
}
anchored_retained_session_options options(memory_budget& memory,storage_backend storage=storage_backend::chain,
    genome_mode genomes=genome_mode::shared,uint32_t workers=1){
  return {.graphs={.memory=&memory,.storage=storage,.genomes=genomes,.force_hash_collisions=true},
    .algorithm={.tile_sites=2},.batch={.memory=&memory,.workers=workers,.aggregate_owned_bytes=uint64_t{512}<<20},
    .roots=roots,.root_count=16,.waves=4,.width=4,.groups=4,.trajectory_start=12,.event_start=80,.generation=17,
    .seed_bytes=uint64_t{8}<<20,.working_bytes=uint64_t{8}<<20,.score_bytes=uint64_t{8}<<20,.merge_bytes=uint64_t{32}<<20};
}
bool same_graph(const graph& a,const graph& b){
  if(fitch_test::frozen::size(a)!=fitch_test::frozen::size(b)||a.root!=b.root||a.reference_sequence.size!=b.reference_sequence.size)return false;
  fitch_test::frozen bytes{a};bool same=true;bytes.transfer(b,nullptr,same);return same;
}
bool same_working(const working_tree& a,const working_tree& b){
  if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||
      a.live_edge_count()!=b.live_edge_count()||a.trial_pending()||b.trial_pending())return false;
  for(uint64_t n=0;n<a.node_slots();++n){const auto& x=a.node_at(n);const auto& y=b.node_at(n);
    if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||
        x.child_count!=y.child_count||x.genome.id!=y.genome.id||x.genome.count!=y.genome.count||x.kind!=y.kind||x.active!=y.active)return false;}
  for(uint64_t e=0;e<a.edge_slots();++e){const auto& x=a.edge_at(e);const auto& y=b.edge_at(e);
    if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||memcmp(&x.weight,&y.weight,4))return false;}
  return true;
}
bool same_trial(const retained_spr_trial& a,const retained_spr_trial& b){
#define SAME(field) if(a.field!=b.field)return false
  SAME(state_before);SAME(state_after);SAME(attempts);SAME(invalid_proposals);SAME(incumbent_score);SAME(incumbent_ua_score);
  SAME(candidate_score);SAME(candidate_ua_score);SAME(accepted);SAME(node_slots);SAME(edge_slots);SAME(candidate_nodes);SAME(candidate_edges);
  SAME(retained_nodes);SAME(retained_edges);
#undef SAME
  const auto& x=a.move;const auto& y=b.move;
  if(x.src!=y.src||x.dst!=y.dst||x.old_parent!=y.old_parent||x.old_destination_parent!=y.old_destination_parent||
      x.new_parent!=y.new_parent||x.bridge_child!=y.bridge_child||x.suppressed!=y.suppressed||
      x.removed_count!=y.removed_count||x.new_count!=y.new_count)return false;
  for(unsigned i=0;i<4;++i)if(x.removed_edges[i]!=y.removed_edges[i]||x.new_edges[i]!=y.new_edges[i])return false;
  return true;
}
// Independent tiny full-tree splice followed by ordinary merge ingestion. Each
// policy is compared to its own selected variants, never to the other policy.
bool full_variant(const graph& source,const anchored_source& atlas,const anchor_handle& a,const graph& local,
    graph& output,const load_options& o,error& err){
  model v{};uint64_t source_map[64]{},local_map[64]{};
  auto outside=[&](uint64_t n){const auto rank=atlas.preorder_rank(n);return rank<a.preorder_begin()||rank>=a.preorder_end();};
  auto copy=[&](const graph& g,uint64_t n,uint64_t id){for(int32_t p=1;p<=3;++p)v.states[id][p-1]=fitch_test::base(g,n,p);
    if(g.nodes[n].kind==node_kind::leaf)v.names[id]=g.strings[g.nodes[n].compat_sample.offset];};
  for(uint64_t n=0;n<source.nodes.size();++n)if(outside(n)){source_map[n]=v.nodes;copy(source,n,v.nodes++);}
  for(uint64_t n=1;n<local.nodes.size();++n){local_map[n]=v.nodes;copy(local,n,v.nodes++);}
  for(uint64_t e=0;e<source.edges.size();++e){const auto& x=source.edges[e];if(outside(x.child))
    v.links[v.edges++]={source_map[x.parent],source_map[x.child],x.clade,x.weight};}
  for(uint64_t e=0;e<local.edges.size();++e){const auto& x=local.edges[e];v.links[v.edges++]={
    x.parent?local_map[x.parent]:source_map[a.source_parent()],local_map[x.child],
    x.parent?x.clade:source.edges[a.source_edge()].clade,x.weight};}
  return emit(v,output,o,err);
}
bool same_occurrences(const merge_dag& a,const merge_dag& b){
  if(a.node_count()!=b.node_count()||a.edge_count()!=b.edge_count()||a.node_count()>512)return false;uint64_t map[512]{};
  for(uint64_t i=0;i<a.node_count();++i){const auto& x=a.node_at(i);bool found{};
    for(uint64_t j=0;j<b.node_count();++j){const auto& y=b.node_at(j);if(x.kind==y.kind&&x.genome==y.genome&&x.partition==y.partition&&x.sample==y.sample&&x.leaves==y.leaves){
      if(x.source_count!=y.source_count)return false;map[i]=j;found=true;break;}}if(!found)return false;}
  for(uint64_t i=0;i<a.edge_count();++i){const auto& x=a.edge_at(i);bool found{};
    for(uint64_t j=0;j<b.edge_count();++j){const auto& y=b.edge_at(j);if(map[x.parent]==y.parent&&map[x.child]==y.child){
      if(x.source_count!=y.source_count||memcmp(&x.weight,&y.weight,4))return false;found=true;break;}}if(!found)return false;}
  return true;
}
retained_spr_trial expected_trials[512]{};
uint64_t expected_scores[64]{},expected_rng[64]{};
uint64_t improvements{};
void equivalent_search(storage_backend pool,genome_mode genomes,uint32_t workers,bool reference,bool owned=false,bool zero=false){
  memory_budget sm{uint64_t{32}<<20},all_memory{uint64_t{64}<<20},late_memory{uint64_t{64}<<20};
  memory_budget ordinary_all_memory{uint64_t{32}<<20},ordinary_late_memory{uint64_t{32}<<20};
  graph source{};error err{};CHECK(fixture(source,{.memory=&sm,.storage=pool,.genomes=genomes},err));fitch_test::frozen frozen{source};
  merge_dag ordinary_all{},ordinary_late{};load_options mo{.memory=&ordinary_all_memory,.storage=pool,.genomes=genomes,.force_hash_collisions=true};
  CHECK(ordinary_all.initialize(mo,err)&&ordinary_all.add(source,err));mo.memory=&ordinary_late_memory;
  CHECK(ordinary_late.initialize(mo,err)&&ordinary_late.add(source,err));
  {
    anchored_retained_session all{},late{};auto ao=options(all_memory,pool,genomes,1),lo=options(late_memory,pool,genomes,workers);
    if(owned)ao.initialization=lo.initialization=anchored_working_initialization::owned;
    if(zero){ao.operation.rng_start=lo.operation.rng_start=retained_spr_rng_start::continued;ao.operation.rng_state=lo.operation.rng_state=0;}
    lo.publication_stride=4;CHECK(ao.publication_stride==1&&all.initialize(source,ao,err)&&late.initialize(source,lo,err));
    CHECK(all.metrics().planned_publications==64&&late.metrics().planned_publications==16);
    const working_tree* physical[4]{};for(unsigned s=0;s<4;++s)physical[s]=late.working(s);
    for(unsigned step=0;step<16;++step){const auto group=step/4,wave=step%4;const bool checkpoint=wave==3;
      CHECK(all.run_wave(err)&&late.run_wave(err));size_t n{},count{};const auto* a=all.last_search(n);const auto* l=late.last_search(count);
      CHECK(a&&l&&n==4&&count==4);if(!a||!l)return;
      const auto* pubs=late.last_publication(n);CHECK(bool(pubs)==checkpoint&&n==(checkpoint?4:0));
      const auto* ah=all.job_journal(n);const auto* lh=late.job_journal(count);CHECK(ah&&lh&&n==count&&n==(step+1)*4);
      if(!ah||!lh)return;
      for(unsigned slot=0;slot<4;++slot){const auto index=step*4+slot;const auto& h=lh[index];
        CHECK(a[slot].status==sampling_job_status::succeeded&&l[slot].status==a[slot].status&&h.status==sampling_job_status::succeeded);
        CHECK(a[slot].initial_rng_state==l[slot].initial_rng_state&&a[slot].final_rng_state==l[slot].final_rng_state&&
          a[slot].initial.score==l[slot].initial.score&&a[slot].initial.ua_score==l[slot].initial.ua_score&&
          a[slot].final_score==l[slot].final_score&&a[slot].final_ua_score==l[slot].final_ua_score);
        if(zero&&!wave)CHECK(l[slot].initial_rng_state==0);
        CHECK(h.wave==step&&h.group==group&&h.trajectory_wave==wave&&h.physical_slot==slot&&h.trajectory_id==12+group*4+slot&&
          h.id==80+index&&h.publication_requested==checkpoint&&h.publication_eligible==checkpoint&&h.committed==checkpoint&&!h.trial_pending);
        CHECK(h.publication_phase==(checkpoint?anchored_retained_publication_phase::succeeded:anchored_retained_publication_phase::not_requested));
        CHECK(late.working(slot)==physical[slot]&&same_working(*all.working(slot),*late.working(slot)));
        if(wave)CHECK(h.initial_rng_state==lh[index-4].final_rng_state&&h.prior_score==lh[index-4].final_score&&h.prior_ua_score==lh[index-4].final_ua_score);
        if(!zero){if(reference){expected_scores[index]=h.final_score;expected_rng[index]=h.final_rng_state;}
          else CHECK(expected_scores[index]==h.final_score&&expected_rng[index]==h.final_rng_state);}
        for(unsigned t=0;t<8;++t){const auto trial=index*8+t;CHECK(same_trial(a[slot].trials[t],l[slot].trials[t]));
          if(!zero){if(reference)expected_trials[trial]=l[slot].trials[t];else CHECK(same_trial(expected_trials[trial],l[slot].trials[t]));}}
        CHECK(h.completed_trials==8&&h.query_count==9&&h.accepted+h.ties+h.worse==8);
        improvements+=h.accepted;
        memory_budget fm{uint64_t{16}<<20};graph full{};auto fo=mo;fo.memory=&fm;
        CHECK(full_variant(source,*all.atlas(),*all.active_anchor(slot),*all.output(slot),full,fo,err)&&ordinary_all.add(full,err));
        if(checkpoint){CHECK(same_graph(*all.projection(slot),*late.projection(slot))&&same_graph(*all.output(slot),*late.output(slot)));
          memory_budget lm{uint64_t{16}<<20};graph late_full{};fo.memory=&lm;
          CHECK(full_variant(source,*late.atlas(),*late.active_anchor(slot),*late.output(slot),late_full,fo,err)&&ordinary_late.add(late_full,err));
        }else{CHECK(!late.projection(slot)->memory&&!late.projection(slot)->nodes.size()&&!late.output(slot)->memory&&!late.output(slot)->nodes.size()&&
            !late.graph_budget(slot,2).current);
          CHECK(!h.graphs[1].nodes&&!h.graphs[2].nodes&&!h.publication_ns&&!h.publication_snapshot_ns&&!h.publication_verification_ns&&
            !h.publication_initialize_ns&&!h.publication_score_ns&&!h.publication_allocation_delta&&!h.publication_copy_delta&&!h.reassignment.dp_passes);}
      }
      CHECK(same_occurrences(*all.merge_owner(),ordinary_all)&&same_occurrences(*late.merge_owner(),ordinary_late));
      const auto am=all.metrics(),lm=late.metrics();const auto completed_groups=(step+1)/4;
      CHECK(am.completed_trials==lm.completed_trials&&am.query_count==lm.query_count&&am.accepted==lm.accepted&&am.ties==lm.ties&&am.worse==lm.worse);
      CHECK(lm.committed==completed_groups*4&&lm.requested_publications==lm.committed&&lm.skipped_publications==(step+1)*4-lm.committed&&
        lm.initialized_trajectories==(group+1)*4&&lm.retired_working_owners==group*4&&lm.live_working_owners==4&&lm.peak_live_working_owners==4);
      const auto* waves=late.wave_journal(n);CHECK(waves&&n==step+1&&waves[step].completed&&waves[step].publication_requested==checkpoint&&
        waves[step].committed==(checkpoint?4:0)&&waves[step].merge_graphs_after==1+completed_groups*4);
      if(!checkpoint)CHECK(!waves[step].publication_ns&&!waves[step].commit_ns&&!waves[step].publication.succeeded);
      CHECK(frozen.unchanged(source));
    }
    CHECK(all.metrics().completed_trials==512&&late.metrics().completed_trials==512&&all.metrics().query_count==576&&late.metrics().query_count==576);
    CHECK(all.metrics().committed==64&&late.metrics().committed==16&&late.metrics().skipped_publications==48&&
      all.merge_observations().graphs_added==65&&late.merge_observations().graphs_added==17&&!same_occurrences(*all.merge_owner(),*late.merge_owner()));
    memory_budget af{uint64_t{32}<<20},lf{uint64_t{32}<<20};graph ag{},lg{};mo.memory=&af;CHECK(all.snapshot_merged(ag,mo,err));
    mo.memory=&lf;CHECK(late.snapshot_merged(lg,mo,err)&&all.terminal()&&late.terminal()&&frozen.unchanged(source));
    // Canonical independently materialized bytes prove semantic graph equality
    // in addition to the separately compared occurrence counters above. Numeric
    // interning IDs alone are not a semantic comparison across merge owners.
    memory_budget aof{uint64_t{32}<<20},lof{uint64_t{32}<<20};graph aog{},log{};
    mo.memory=&aof;CHECK(ordinary_all.snapshot(aog,mo,err)&&same_graph(ag,aog));
    mo.memory=&lof;CHECK(ordinary_late.snapshot(log,mo,err)&&same_graph(lg,log));
  }
  CHECK(!all_memory.current()&&!late_memory.current());
}
void cadence_and_prefixes(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
  constexpr uint64_t strides[]{1,2,3,4,5,none};
  for(auto stride:strides)for(unsigned prefix=1;prefix<=4;++prefix){anchored_retained_session s{};auto o=options(control);
    o.groups=1;o.root_count=4;o.publication_stride=stride;CHECK(s.initialize(source,o,err));uint64_t expected{};
    for(unsigned w=1;w<=prefix;++w){CHECK(s.run_wave(err));const bool checkpoint=w%stride==0||w==4;expected+=checkpoint?4:0;
      size_t n{};const auto* waves=s.wave_journal(n);CHECK(waves&&n==w&&waves[w-1].publication_requested==checkpoint&&
        waves[w-1].committed==(checkpoint?4:0)&&s.merge_observations().graphs_added==expected+1);}
    CHECK(s.metrics().planned_publications==4*(4/stride+uint64_t(4%stride!=0))&&s.metrics().committed==expected&&
      s.metrics().requested_publications==expected&&s.metrics().skipped_publications==prefix*4-expected);
    // Finalization at a skipped prefix must not secretly publish its incumbents.
    memory_budget final_memory{uint64_t{32}<<20};graph out{};CHECK(s.snapshot_merged(out,{.memory=&final_memory},err)&&s.terminal()&&!s.run_wave(err));
    CHECK(s.metrics().committed==expected&&s.merge_observations().graphs_added==expected+1&&frozen.unchanged(source));
    if(!expected){memory_budget ordinary_memory{uint64_t{32}<<20};merge_dag ordinary{};
      CHECK(ordinary.initialize({.memory=&ordinary_memory},err)&&ordinary.add(source,err)&&same_occurrences(*s.merge_owner(),ordinary));}
  }
  CHECK(!control.current());
  for(unsigned kind=0;kind<4;++kind){anchored_retained_session s{};auto o=options(control);const auto allocations=control.allocation_count();
    if(kind==0)o.publication_stride=0;if(kind==1)o.groups=none;if(kind==2)o.event_start=none-62;if(kind==3)o.max_nodes=none;
    CHECK(!s.initialize(source,o,err)&&s.terminal()&&control.allocation_count()==allocations&&!s.metrics().requested_publications&&
      !s.merge_observations().graphs_added&&frozen.unchanged(source));}
}
void admission_preserves_checkpoint(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
  uint64_t required{};{anchored_retained_session s{};auto o=options(control);o.publication_stride=4;
    CHECK(s.initialize(source,o,err));for(unsigned w=0;w<4;++w)CHECK(s.run_wave(err));required=s.metrics().aggregate_admission_bytes;}
  {anchored_retained_session s{};auto o=options(control);o.publication_stride=4;o.batch.aggregate_owned_bytes=required+(uint64_t{1}<<20);
    CHECK(s.initialize(source,o,err));for(unsigned w=0;w<4;++w)CHECK(s.run_wave(err));
    size_t n{};const auto* history=s.job_journal(n);anchored_retained_session_job_record saved[16]{};CHECK(history&&n==16);if(!history)return;
    memcpy(saved,history,sizeof(saved));const auto* output=s.output(0);const auto* nodes=&s.working(0)->node_at(0);const auto before=s.metrics();
    sampling_consumer_metrics observed{};CHECK(consume_graph(*output,observed,err));
    void* external=control.allocate(size_t{2}<<20,err);CHECK(external);
    CHECK(!s.run_wave(err)&&err.code==errc::resource_limit&&!s.terminal()&&s.current_group()==0&&s.metrics().attempted_waves==4&&
      s.metrics().requested_publications==before.requested_publications&&s.metrics().skipped_publications==before.skipped_publications&&
      !memcmp(s.job_journal(n),saved,sizeof(saved))&&s.output(0)==output&&output->finalized&& &s.working(0)->node_at(0)==nodes);
    sampling_consumer_metrics after{};CHECK(consume_graph(*output,after,err)&&after.signature==observed.signature);
    control.deallocate(external);CHECK(s.run_wave(err)&&s.current_group()==1&&s.metrics().retired_working_owners==4&&
      !s.output(0)->memory&&s.merge_observations().graphs_added==5&&frozen.unchanged(source));
  }
  CHECK(!control.current());
}
void cancellation_and_failed_siblings(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
  for(bool checkpoint:fitch_test::booleans){ogi::stop_source stop{};anchored_retained_session s{};auto o=options(control);
    o.publication_stride=checkpoint?2:4;o.batch.cancellation=stop.get_token();CHECK(s.initialize(source,o,err)&&s.run_wave(err)&&stop.request_stop());
    CHECK(!s.run_wave(err)&&s.terminal()&&s.metrics().completed_waves==1&&!s.metrics().committed&&s.merge_observations().graphs_added==1);
    size_t n{};const auto* h=s.job_journal(n);CHECK(h&&n==8);for(unsigned i=4;h&&i<8;++i){
      CHECK(!h[i].committed&&!h[i].publication_eligible&&!h[i].trial_pending&&h[i].publication_requested==checkpoint);
      CHECK(h[i].publication_phase==(checkpoint?anchored_retained_publication_phase::cancelled:anchored_retained_publication_phase::not_requested));}
    for(unsigned i=0;i<4;++i)CHECK(!s.working(i)->trial_pending());CHECK(frozen.unchanged(source));}
  for(bool checkpoint:fitch_test::booleans){anchored_retained_session s{};auto o=options(control);o.algorithm.max_node_site_work=30;o.publication_stride=checkpoint?1:4;
    CHECK(s.initialize(source,o,err)&&!s.run_wave(err)&&s.terminal()&&!s.metrics().committed&&s.merge_observations().graphs_added==1);
    size_t n{};const auto* records=s.job_journal(n);CHECK(records&&n==4);uint64_t successful{},failed{};
    for(size_t i=0;records&&i<n;++i){const auto& h=records[i];successful+=h.search_status==sampling_job_status::succeeded;
      failed+=h.search_status==sampling_job_status::failed;CHECK(!h.committed&&!h.publication_eligible&&!h.trial_pending&&h.publication_requested==checkpoint);
      CHECK(h.publication_phase==(checkpoint?anchored_retained_publication_phase::cancelled:anchored_retained_publication_phase::not_requested));
      CHECK(!s.working(i)->trial_pending()&&s.working(i)->validate(err));}
    CHECK(successful==3&&failed==1&&frozen.unchanged(source));}
  CHECK(!control.current());
}
void partial_checkpoint_commit(){
  for(auto pool:fitch_test::pools){memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
    CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};uint64_t first_nodes{};
    {anchored_retained_session first{};auto o=options(control,pool);o.width=o.root_count=o.groups=1;o.publication_stride=4;
      CHECK(first.initialize(source,o,err));for(unsigned w=0;w<4;++w)CHECK(first.run_wave(err));first_nodes=first.merge_owner()->node_count();}
    anchored_retained_session s{};auto o=options(control,pool);o.publication_stride=4;o.graphs.max_nodes=first_nodes;
    CHECK(s.initialize(source,o,err));for(unsigned w=0;w<3;++w)CHECK(s.run_wave(err));
    CHECK(!s.run_wave(err)&&s.terminal()&&err.code==errc::resource_limit);const auto m=s.metrics();
    CHECK(m.completed_waves==3&&m.committed>=1&&m.committed<4&&m.publication_eligible==4&&m.requested_publications==4&&
      m.skipped_publications==12&&s.merge_observations().graphs_added==m.committed+1);
    size_t n{};const auto* h=s.job_journal(n);CHECK(h&&n==16);for(unsigned i=12;h&&i<16;++i)
      CHECK(h[i].publication_requested&&h[i].publication_phase==anchored_retained_publication_phase::succeeded&&h[i].publication_eligible&&
        h[i].committed==(i-12<m.committed)&&h[i].status==sampling_job_status::succeeded);
    memory_budget final_memory{uint64_t{32}<<20};graph out{};CHECK(!s.snapshot_merged(out,{.memory=&final_memory},err)&&!s.run_wave(err)&&frozen.unchanged(source));
  }
}
} // namespace
int main(){
  bool reference=true;constexpr uint32_t workers[]{1,4};
  for(auto pool:fitch_test::pools)for(auto genomes:fitch_test::modes)for(auto worker:workers){
    equivalent_search(pool,genomes,worker,reference);reference=false;}
  equivalent_search(storage_backend::chain,genome_mode::shared,4,false,true);
  equivalent_search(storage_backend::chain,genome_mode::shared,4,false,false,true);
  CHECK(improvements>0);cadence_and_prefixes();admission_preserves_checkpoint();cancellation_and_failed_siblings();partial_checkpoint_commit();
  return failures?1:0;
}
