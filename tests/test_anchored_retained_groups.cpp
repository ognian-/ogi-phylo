#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored_retained_session.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Anchored retained groups assertion failed at %d\n",line);++failures;}}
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
    if(v.names[n]){g.strings[3+sample]=v.names[n];g.samples[sample]={3+sample,1};
      auto& node=g.nodes[n];node.compat_sample_present=true;node.compat_sample=g.samples[sample];node.samples_begin=sample++;node.sample_count=1;}}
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
anchored_retained_session_options options(memory_budget& control,storage_backend pool=storage_backend::chain,
    genome_mode genomes=genome_mode::shared,uint32_t workers=1,
    anchored_working_initialization init=anchored_working_initialization::borrowed,
    working_fitch_leaf_access access=working_fitch_leaf_access::stream){
  return {.graphs={.memory=&control,.storage=pool,.genomes=genomes,.force_hash_collisions=true},
    .algorithm={.tile_sites=2},.batch={.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{512}<<20},
    .roots=roots,.root_count=16,.waves=4,.width=4,.groups=4,.trajectory_start=12,.event_start=80,.generation=17,
    .initialization=init,.leaf_access=access,.seed_bytes=uint64_t{8}<<20,.working_bytes=uint64_t{8}<<20,
    .score_bytes=uint64_t{8}<<20,.merge_bytes=uint64_t{32}<<20};
}
bool same_graph(const graph& a,const graph& b){
  if(fitch_test::frozen::size(a)!=fitch_test::frozen::size(b)||a.root!=b.root||
      a.reference_sequence.size!=b.reference_sequence.size||a.reference_sequence.offset!=b.reference_sequence.offset)return false;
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
void successful(storage_backend pool,genome_mode genomes,anchored_working_initialization init,
    working_fitch_leaf_access access,uint32_t workers,bool continued_zero=false){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20},reference_memory{uint64_t{64}<<20},ordinary_memory{uint64_t{32}<<20};
  graph source{};error err{};CHECK(fixture(source,{.memory=&sm,.storage=pool,.genomes=genomes},err));fitch_test::frozen frozen{source};
  merge_dag ordinary{};load_options mo{.memory=&ordinary_memory,.storage=pool,.genomes=genomes,.force_hash_collisions=true};
  CHECK(ordinary.initialize(mo,err)&&ordinary.add(source,err));
  {
    anchored_retained_session session{};auto o=options(control,pool,genomes,workers,init,access);
    if(continued_zero){o.operation.rng_start=retained_spr_rng_start::continued;o.operation.rng_state=0;}
    uint64_t supplied[16]{};memcpy(supplied,roots,sizeof(roots));o.roots=supplied;
    CHECK(session.initialize(source,o,err));for(auto& r:supplied)r=0;
    size_t n{};const auto* anchors=session.anchors(n);CHECK(anchors&&n==16&&session.current_group()==0);
    anchored_retained_session_job_record saved[64]{};retained_spr_trial saved_trials[512]{};
    const working_tree* physical[4]{};const graph* seeds[4]{};memory_budget* working_budgets[4]{};
    for(unsigned s=0;s<4;++s){physical[s]=session.working(s);seeds[s]=session.seed(s);working_budgets[s]=physical[s]?physical[s]->memory():nullptr;}
    const auto controller_allocations=control.allocation_count(),controller_live=control.current();
    for(unsigned g=0;g<4;++g){
      anchored_retained_session reference{};auto ro=options(reference_memory,pool,genomes,1,init,access);
      ro.groups=1;ro.root_count=4;ro.roots=roots+g*4;ro.trajectory_start+=g*4;ro.event_start+=g*16;
      ro.operation=o.operation;CHECK(reference.initialize(source,ro,err));
      for(unsigned w=0;w<4;++w){const auto step=g*4+w;uint64_t before_allocations[12]{},before_copies[12]{};
        for(unsigned s=0;s<4;++s)for(unsigned p=0;p<3;++p){const auto b=session.graph_budget(s,p);before_allocations[s*3+p]=b.allocations;before_copies[s*3+p]=b.copies;}
        CHECK(session.run_wave(err)&&reference.run_wave(err));CHECK(control.allocation_count()==controller_allocations&&control.current()==controller_live);
        CHECK(session.current_group()==g&&session.working(4)==nullptr&&session.seed(4)==nullptr&&session.active_anchor(4)==nullptr&&session.slot_trajectory(4)==none);
        size_t count{},reference_count{};const auto* jobs=session.last_search(count);const auto* ref=reference.last_search(reference_count);
        CHECK(jobs&&ref&&count==4&&reference_count==4);const auto* history=session.job_journal(count);const auto* trials=session.trials(reference_count);
        CHECK(history&&trials&&count==(step+1)*4&&reference_count==512);
        if(!jobs||!ref||!history||!trials)return;
        CHECK(!memcmp(history,saved,step*4*sizeof(*history))&&!memcmp(trials,saved_trials,step*32*sizeof(*trials)));
        for(unsigned s=0;s<4;++s){const auto& j=jobs[s];const auto& r=ref[s];const auto& h=history[step*4+s];
          CHECK(session.working(s)==physical[s]&&session.seed(s)==seeds[s]&&physical[s]->memory()==working_budgets[s]);
          CHECK(session.slot_trajectory(s)==12+g*4+s&&session.active_anchor(s)==anchors+g*4+s);
          CHECK(j.id==12+g*4+s&&h.id==80+step*4+s&&h.wave==step&&h.group==g&&h.trajectory_wave==w&&h.physical_slot==s);
          CHECK(h.trajectory_id==j.id&&h.source_node==roots[g*4+s]&&h.committed&&h.publication_eligible&&h.trial_begin==(step*4+s)*8);
          CHECK(j.initial_rng_state==r.initial_rng_state&&j.final_rng_state==r.final_rng_state&&j.initial.score==r.initial.score&&
            j.initial.ua_score==r.initial.ua_score&&j.final_score==r.final_score&&j.final_ua_score==r.final_ua_score&&j.completed_trials==8&&j.query_count==9);
          CHECK(j.operation.rng_start==(w?retained_spr_rng_start::continued:o.operation.rng_start));
          if(!w&&continued_zero)CHECK(j.initial_rng_state==0);
          if(w)CHECK(j.initial_rng_state==history[(step-1)*4+s].final_rng_state&&h.prior_score==history[(step-1)*4+s].final_score);
          else CHECK(!h.prior_score&&!h.prior_ua_score&&j.initial_node_slots==physical[s]->metrics.initial_nodes);
          // Validate the captured operation counters BEFORE diagnostics below:
          // working_tree::validate owns scratch in the same private budget.
          for(unsigned p=0;p<3;++p){const auto b=session.graph_budget(s,p);CHECK(h.budgets[p].allocations==b.allocations&&h.budgets[p].copies==b.copies&&
            h.allocation_delta[p]==b.allocations-before_allocations[s*3+p]&&h.copy_delta[p]==b.copies-before_copies[s*3+p]);}
          CHECK(same_working(*physical[s],*reference.working(s))&&same_graph(*session.projection(s),*reference.projection(s))&&same_graph(*session.output(s),*reference.output(s)));
          CHECK(physical[s]->metrics.trial_started==(w+1)*8&&physical[s]->metrics.planned_additional_node_slots==32&&
            !physical[s]->metrics.inventory_growths&&!physical[s]->metrics.inventory_copied_bytes&&physical[s]->validate(err));
          for(unsigned t=0;t<8;++t)CHECK(j.trials+t==trials+h.trial_begin+t&&same_trial(j.trials[t],r.trials[t]));
          memory_budget fm{uint64_t{16}<<20};graph full{};auto fo=mo;fo.memory=&fm;
          CHECK(full_variant(source,*session.atlas(),anchors[g*4+s],*session.output(s),full,fo,err)&&ordinary.add(full,err));
        }
        CHECK(session.merge_owner()&&same_occurrences(*session.merge_owner(),ordinary));
        const auto* waves=session.wave_journal(count);CHECK(waves&&count==step+1&&waves[step].wave==step&&waves[step].group==g&&waves[step].trajectory_wave==w&&
          waves[step].completed&&waves[step].committed==4&&waves[step].merge_graphs_before==1+step*4&&waves[step].merge_graphs_after==5+step*4);
        if(!g||w)CHECK(!waves[step].group_prepare_ns&&!waves[step].group_retirement_ns);
        const auto m=session.metrics();CHECK(m.current_group==g&&m.initialized_trajectories==(g+1)*4&&m.retired_working_owners==g*4&&
          m.live_working_owners==4&&m.peak_live_working_owners==4&&m.completed_waves==step+1&&m.committed==(step+1)*4&&
          m.completed_trials==(step+1)*32&&m.query_count==(step+1)*36&&m.publication_eligible==m.committed);
        uint64_t live=control.current()+sm.current()+m.merge_budget.current;
        uint64_t peak=control.peak()+sm.peak()+m.merge_budget.peak;
        for(unsigned s=0;s<4;++s)for(unsigned p=0;p<3;++p){const auto b=session.graph_budget(s,p);live+=b.current;peak+=b.peak;}
        CHECK(m.owned_live_bytes==live&&m.owned_peak_upper_bound_bytes==peak&&m.acquired_index_bytes>=m.retained_index_bytes&&
          m.acquired_virtual_bytes>=m.retained_virtual_bytes&&frozen.unchanged(source));
        memcpy(saved,history,(step+1)*4*sizeof(*history));memcpy(saved_trials,trials,(step+1)*32*sizeof(*trials));
      }
    }
    CHECK(!session.run_wave(err)&&!session.terminal());
    // Acquired geometry counts each retired/current working and seed exactly
    // once, and every disposable projection/output once. Budgets are NOT summed
    // over historical trajectory owners.
    const auto m=session.metrics();uint64_t planned=source.pool.metrics.planned_bytes+m.runtime.planned_bytes+session.merge_observations().planned_bytes;
    uint64_t reserved=source.pool.metrics.reserved_bytes+m.runtime.reserved_bytes+session.merge_observations().reserved_bytes;
    uint64_t metadata=source.pool.metrics.metadata_bytes+m.runtime.metadata_bytes+session.merge_observations().metadata_bytes;
    uint64_t virt=source.pool.metrics.virtual_bytes+m.runtime.virtual_bytes+session.merge_observations().virtual_bytes;
    uint64_t index=source.genome_storage.index_bytes()+session.atlas()->metrics().index_bytes+session.merge_observations().index_bytes,working_index{};
    for(unsigned event=0;event<64;++event){const auto& h=saved[event];
      for(unsigned p=1;p<3;++p){const auto& v=h.graphs[p];planned+=v.planned_bytes;reserved+=v.reserved_bytes;metadata+=v.metadata_bytes;virt+=v.virtual_bytes;index+=v.index_bytes;}
      if(h.trajectory_wave==3){const auto& v=h.graphs[0];planned+=v.planned_bytes+h.working.planned_bytes;
        reserved+=v.reserved_bytes+h.working.reserved_bytes;metadata+=v.metadata_bytes+h.working.metadata_bytes;
        virt+=v.virtual_bytes+h.working.virtual_bytes;index+=v.index_bytes+h.working.working_index_bytes;working_index+=h.working.working_index_bytes;}}
    CHECK(m.acquired_planned_bytes==planned&&m.acquired_reserved_bytes==reserved&&m.acquired_metadata_bytes==metadata&&
      m.acquired_virtual_bytes==virt&&m.acquired_index_bytes==index&&m.acquired_working_index_bytes==working_index);
    memory_budget fm{uint64_t{32}<<20};graph output{};auto fo=mo;fo.memory=&fm;
    CHECK(session.snapshot_merged(output,fo,err)&&session.terminal()&&validate_semantics(output,fo,err)&&frozen.unchanged(source));
    CHECK(session.merge_observations().graphs_added==65);
  }
  CHECK(!control.current()&&!reference_memory.current());
}
void rejected(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
  for(unsigned kind=0;kind<12;++kind){anchored_retained_session s{};auto o=options(control);uint64_t supplied[16]{};memcpy(supplied,roots,sizeof(roots));o.roots=supplied;
    if(kind==0)o.groups=0;if(kind==1)o.groups=65;if(kind==2)o.groups=none;if(kind==3)o.root_count=15;
    if(kind==4)o.trajectory_start=none-14;if(kind==5)o.event_start=none-62;
    if(kind==6){o.groups=64;o.waves=64;o.width=64;o.root_count=4096;}
    if(kind==7)supplied[15]=0;if(kind==8)supplied[15]=source.nodes.size();
    if(kind==9){for(auto& r:supplied)r=2;supplied[15]=1;o.max_nodes=8;}
    if(kind==10){for(auto& r:supplied)r=2;supplied[15]=1;o.max_leaves=4;}
    if(kind==11)o.batch.aggregate_owned_bytes=1;
    const auto before=control.allocation_count();CHECK(!s.initialize(source,o,err)&&s.terminal());
    CHECK(!s.merge_observations().graphs_added&&!s.metrics().initialized_trajectories&&frozen.unchanged(source));
    if(kind<7||kind==11)CHECK(control.allocation_count()==before);
  }
  CHECK(!control.current());
}
void boundary_retry(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
  uint64_t required{};{anchored_retained_session s{};auto o=options(control);CHECK(s.initialize(source,o,err)&&s.run_wave(err));required=s.metrics().aggregate_admission_bytes;}
  {anchored_retained_session s{};auto o=options(control);o.batch.aggregate_owned_bytes=required+(uint64_t{1}<<20);CHECK(s.initialize(source,o,err));
    for(unsigned w=0;w<4;++w)CHECK(s.run_wave(err));
    size_t n{},count{};const auto* history=s.job_journal(n);const auto* trials=s.trials(count);anchored_retained_session_job_record saved[16]{};retained_spr_trial logs[128]{};
    CHECK(history&&n==16&&trials&&count==512);memcpy(saved,history,sizeof(saved));memcpy(logs,trials,sizeof(logs));
    const graph* outputs[4]{};const spr_node* nodes[4]{};for(unsigned p=0;p<4;++p){outputs[p]=s.output(p);nodes[p]=&s.working(p)->node_at(0);}
    const auto metrics=s.metrics();void* external=control.allocate(size_t(uint64_t{2}<<20),err);CHECK(external);
    CHECK(!s.run_wave(err)&&err.code==errc::resource_limit&&!s.terminal()&&s.current_group()==0&&s.metrics().attempted_waves==4);
    CHECK(!memcmp(s.job_journal(n),saved,sizeof(saved))&&!memcmp(s.trials(count),logs,sizeof(logs)));
    for(unsigned p=0;p<4;++p)CHECK(s.output(p)==outputs[p]&&s.output(p)->finalized&& &s.working(p)->node_at(0)==nodes[p]);
    CHECK(s.metrics().initialized_trajectories==metrics.initialized_trajectories&&!s.metrics().retired_working_owners);
    control.deallocate(external);CHECK(s.run_wave(err)&&s.current_group()==1&&s.metrics().initialized_trajectories==8&&s.metrics().retired_working_owners==4&&frozen.unchanged(source));
    CHECK(!memcmp(s.job_journal(n),saved,sizeof(saved))&&!memcmp(s.trials(count),logs,sizeof(logs)));
  }
  CHECK(!control.current());
}
void boundary_cancellation_and_init_failure(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
  {ogi::stop_source stop{};anchored_retained_session s{};auto o=options(control);o.groups=2;o.root_count=8;o.waves=1;o.batch.cancellation=stop.get_token();
    CHECK(s.initialize(source,o,err)&&s.run_wave(err)&&stop.request_stop());const auto before=s.metrics();
    CHECK(!s.run_wave(err)&&s.terminal()&&s.metrics().completed_waves==1&&s.metrics().committed==4&&s.merge_observations().graphs_added==5);
    const auto after=s.metrics();CHECK(after.initialized_trajectories==before.initialized_trajectories&&after.retired_working_owners==4&&!after.live_working_owners&&after.peak_live_working_owners==4);
    size_t n{};CHECK(s.job_journal(n)&&n==4);const auto* waves=s.wave_journal(n);CHECK(waves&&n==2&&!waves[1].completed&&!waves[1].committed&&waves[1].group==1&&!waves[1].job_count);
    for(unsigned p=0;p<4;++p)CHECK(!s.working(p)->usable()&&!s.output(p)->finalized&&!s.graph_budget(p,0).current&&!s.graph_budget(p,1).current&&!s.graph_budget(p,2).current);
    CHECK(frozen.unchanged(source));}
  CHECK(!control.current());
  // Calibrate exact seed construction high-water marks from real extractions.
  // No injection hook: only the next larger group's seed exceeds its quota.
  uint64_t small{},large{};constexpr uint64_t selected[]{2,1};
  for(unsigned i=0;i<2;++i){anchored_retained_session s{};auto o=options(control);o.groups=o.width=o.root_count=o.waves=1;o.roots=selected+i;
    o.initialization=anchored_working_initialization::owned;CHECK(s.initialize(source,o,err));if(i)large=s.graph_budget(0,0).peak;else small=s.graph_budget(0,0).peak;}
  CHECK(large>small&&small);
  {anchored_retained_session s{};auto o=options(control);o.groups=2;o.width=1;o.root_count=2;o.waves=1;o.roots=selected;o.seed_bytes=small;
    o.initialization=anchored_working_initialization::owned;CHECK(s.initialize(source,o,err)&&s.run_wave(err));
    size_t n{};const auto* history=s.job_journal(n);anchored_retained_session_job_record saved{};if(history)saved=history[0];
    CHECK(!s.run_wave(err)&&err.code==errc::resource_limit&&s.terminal());const auto m=s.metrics();
    CHECK(m.current_group==1&&m.initialized_trajectories==1&&m.retired_working_owners==1&&!m.live_working_owners&&m.peak_live_working_owners==1&&
      m.completed_waves==1&&m.attempted_waves==2&&m.committed==1&&s.merge_observations().graphs_added==2);
    history=s.job_journal(n);CHECK(history&&n==1&&!memcmp(history,&saved,sizeof(saved))&&frozen.unchanged(source));
    const auto* waves=s.wave_journal(n);CHECK(waves&&n==2&&!waves[1].job_count&&waves[1].job_begin==1);
  }
  CHECK(!control.current());
  // Public diagnostic access never grants permission to carry an unrelated
  // allocation into a replacement trajectory. All old owners retire, but a
  // leftover private charge poisons the transition rather than being hidden.
  for(bool seed_phase:fitch_test::booleans){anchored_retained_session s{};auto o=options(control);o.groups=2;o.root_count=8;o.waves=1;
    o.initialization=anchored_working_initialization::owned;CHECK(s.initialize(source,o,err)&&s.run_wave(err));
    auto* budget=seed_phase?s.seed(0)->memory:s.working(0)->memory();CHECK(budget);void* external=budget?budget->allocate(1,err):nullptr;CHECK(external);
    size_t n{};const auto* h=s.job_journal(n);anchored_retained_session_job_record saved[4]{};if(h)memcpy(saved,h,sizeof(saved));
    CHECK(!s.run_wave(err)&&err.code==errc::invalid_graph&&s.terminal());const auto m=s.metrics();
    CHECK(m.initialized_trajectories==4&&m.retired_working_owners==4&&!m.live_working_owners&&m.completed_waves==1&&m.committed==4);
    CHECK(s.job_journal(n)&&n==4&&!memcmp(s.job_journal(n),saved,sizeof(saved)));
    const auto* waves=s.wave_journal(n);CHECK(waves&&n==2&&!waves[1].job_count&&waves[1].job_begin==4);
    if(budget)budget->deallocate(external);CHECK(frozen.unchanged(source));
  }
  CHECK(!control.current());
}
void boundary_partial_publication(){
  for(auto pool:fitch_test::pools){memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
    CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
    // Ties from a repeated anchor can add no canonical nodes; use source-sized
    // cap after a complete first group, then observe an exact later prefix.
    uint64_t cap{};{anchored_retained_session s{};auto o=options(control,pool);CHECK(s.initialize(source,o,err));
      for(unsigned w=0;w<4;++w)CHECK(s.run_wave(err));cap=s.merge_owner()->node_count();}
    anchored_retained_session s{};auto o=options(control,pool);o.graphs.max_nodes=cap;CHECK(s.initialize(source,o,err));
    bool ok=true;while(ok&&!s.terminal()&&s.metrics().attempted_waves<16)ok=s.run_wave(err);
    CHECK(!ok&&s.terminal()&&err.code==errc::resource_limit&&s.metrics().completed_waves>=4);
    const auto m=s.metrics();CHECK(m.committed>=16&&s.merge_observations().graphs_added==m.committed+1&&m.live_working_owners<=4&&m.peak_live_working_owners==4);
    size_t n{};const auto* waves=s.wave_journal(n);CHECK(waves&&n==m.attempted_waves);if(waves&&n){const auto& w=waves[n-1];
      CHECK(!w.completed&&w.committed<4&&w.group>=1);size_t count{};const auto* h=s.job_journal(count);
      CHECK(h&&count==w.job_begin+w.job_count);for(uint64_t i=0;h&&i<w.job_count;++i)CHECK(h[w.job_begin+i].publication_eligible&&h[w.job_begin+i].committed==(i<w.committed));}
    CHECK(frozen.unchanged(source));
  }
}
} // namespace
int main(){
  constexpr anchored_working_initialization initializations[]{anchored_working_initialization::borrowed,anchored_working_initialization::owned};
  constexpr working_fitch_leaf_access accesses[]{working_fitch_leaf_access::point,working_fitch_leaf_access::stream};
  constexpr uint32_t worker_counts[]{1,4};
  for(auto pool:fitch_test::pools)for(auto genomes:fitch_test::modes)for(auto init:initializations)for(auto access:accesses)
    for(uint32_t workers:worker_counts)successful(pool,genomes,init,access,workers);
  successful(storage_backend::chain,genome_mode::shared,anchored_working_initialization::borrowed,working_fitch_leaf_access::stream,4,true);
  rejected();boundary_retry();boundary_cancellation_and_init_failure();boundary_partial_publication();
  return failures?1:0;
}
