#include "fitch_fixture.hpp"
#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi_phylo/sampling_view.hpp>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Anchored retained session assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
constexpr uint64_t none=__UINT64_MAX__,roots[]{2,9,1,2};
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
bool fixture(graph& g,const load_options& o,error& err,bool zero=false){
  model v{};v.nodes=16;v.edges=15;
  constexpr uint64_t parents[]{none,0,1,2,3,3,2,6,6,1,9,10,10,9,13,13};
  constexpr uint64_t leaves[]{4,5,7,8,11,12,14,15};uint64_t clades[16]{};
  for(uint64_t n=1;n<16;++n){v.states[n][0]=zero?0:2;v.states[n][1]=zero?0:1;v.states[n][2]=zero?0:3;
    v.links[n-1]={parents[n],n,clades[parents[n]]++,n==2?-0.0f:float(n+1)};}
  for(unsigned i=0;i<8;++i){const auto n=leaves[i];v.names[n]=uint8_t('a'+i);v.states[n][0]=zero?0:int32_t(i%2);v.states[n][2]=0;}
  return emit(v,g,o,err);
}
anchored_retained_session_options options(memory_budget& control,storage_backend pool=storage_backend::chain,
    genome_mode genomes=genome_mode::shared,uint32_t workers=1,
    anchored_working_initialization init=anchored_working_initialization::borrowed,
    working_fitch_leaf_access access=working_fitch_leaf_access::stream){
  return {.graphs={.memory=&control,.storage=pool,.genomes=genomes,.force_hash_collisions=true},
    .algorithm={.tile_sites=2},.batch={.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{512}<<20},
    .roots=roots,.root_count=4,.waves=4,.width=4,.trajectory_start=12,.event_start=80,.generation=17,
    .initialization=init,.leaf_access=access,.seed_bytes=uint64_t{8}<<20,.working_bytes=uint64_t{8}<<20,
    .score_bytes=uint64_t{8}<<20,.merge_bytes=uint64_t{32}<<20};
}
uint32_t bits(float n){uint32_t out{};memcpy(&out,&n,4);return out;}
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
// Independent full-reference Sankoff with the fragment's NONREFERENCE fixed UA.
bool exact_assignment(const graph& in,const graph& out){
  if(in.nodes.size()!=out.nodes.size()||in.edges.size()!=out.edges.size())return false;
  uint64_t score{},ua{};int32_t assigned[64]{};uint64_t costs[64][4]{};uint8_t masks[64]{};
  if(in.nodes.size()>64)return false;
  for(int32_t p=1;p<=3;++p){for(uint64_t k=in.nodes.size();k-- >0;){const auto n=in.topological[k];const auto& node=in.nodes[n];
      uint64_t minimum=none;uint8_t mask{};
      for(int32_t b=0;b<4;++b){uint64_t c{};
        if(node.kind==node_kind::leaf)c=fitch_test::base(in,n,p)==b?0:1000000;
        else for(uint64_t j=0;j<node.outgoing_count;++j){const auto child=in.edges[in.outgoing[node.outgoing_begin+j]].child;
          uint64_t best=none;for(int32_t d=0;d<4;++d){const auto v=costs[child][d]+uint64_t(b!=d);if(v<best)best=v;}c+=best;}
        costs[n][b]=c;if(c<minimum){minimum=c;mask=uint8_t(1u<<b);}else if(c==minimum)mask|=uint8_t(1u<<b);}
      masks[n]=mask;}
    const auto fixed=fitch_test::base(in,in.root,p);score+=costs[in.root][fixed];
    for(uint64_t k=0;k<in.nodes.size();++k){const auto n=in.topological[k];int32_t chosen=fixed;
      if(n!=in.root){const auto e=in.incoming[in.nodes[n].incoming_begin];chosen=assigned[in.edges[e].parent];
        if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}}
      assigned[n]=chosen;if(fitch_test::base(out,n,p)!=chosen)return false;}
    for(uint64_t e=0;e<in.edges.size();++e)if(in.edges[e].parent==in.root)ua+=assigned[in.root]!=assigned[in.edges[e].child];
  }
  uint64_t observed{},observed_ua{};for(uint64_t e=0;e<out.edges.size();++e){observed+=out.edges[e].mutation_count;
    if(out.edges[e].parent==out.root)observed_ua+=out.edges[e].mutation_count;}
  return score==observed&&ua==observed_ua;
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
      if(x.source_count!=y.source_count||bits(x.weight)!=bits(y.weight))return false;found=true;break;}}if(!found)return false;}
  return true;
}
retained_spr_trial expected_trials[128]{};uint64_t expected_scores[16]{},expected_rng[16]{};
uint64_t improvements{};
void successful(storage_backend pool,genome_mode genomes,anchored_working_initialization init,
    working_fitch_leaf_access access,uint32_t workers,bool reference,bool zero=false){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20},ordinary_memory{uint64_t{32}<<20},final_memory{uint64_t{32}<<20};
  graph source{},final{};error err{};CHECK(fixture(source,{.memory=&sm,.storage=pool,.genomes=genomes},err,zero));fitch_test::frozen frozen{source};
  merge_dag ordinary{};load_options mo{.memory=&ordinary_memory,.storage=pool,.genomes=genomes,.force_hash_collisions=true};
  CHECK(ordinary.initialize(mo,err)&&ordinary.add(source,err));
  {
    anchored_retained_session session{};auto o=options(control,pool,genomes,workers,init,access);uint64_t caller_roots[4]{};
    memcpy(caller_roots,roots,sizeof(roots));o.roots=caller_roots;CHECK(session.initialize(source,o,err));
    for(auto& r:caller_roots)r=0;
    CHECK(session.source()==&source&&!session.terminal());size_t n{};const auto* anchors=session.anchors(n);CHECK(anchors&&n==4);
    const working_tree* working[4]{};const spr_node* original_nodes[4]{};const graph* seeds[4]{};
    uint64_t allocations[12]{},copies[12]{};anchored_retained_session_job_record saved_records[16]{};retained_spr_trial saved_trials[128]{};
    for(unsigned slot=0;slot<4;++slot){working[slot]=session.working(slot);seeds[slot]=session.seed(slot);CHECK(working[slot]&&seeds[slot]);
      if(working[slot]){original_nodes[slot]=&working[slot]->node_at(0);CHECK(working[slot]->metrics.planned_additional_node_slots==32);}
      for(unsigned phase=0;phase<3;++phase){const auto b=session.graph_budget(slot,phase);allocations[slot*3+phase]=b.allocations;copies[slot*3+phase]=b.copies;}
      if(init==anchored_working_initialization::borrowed)CHECK(!seeds[slot]->memory&&!session.graph_budget(slot,0).current);
      else CHECK(seeds[slot]->finalized&&working[slot]->source()==seeds[slot]);}
    const auto controller_allocations=control.allocation_count(),controller_live=control.current();
    for(unsigned w=0;w<4;++w){
      // Native proof consumers below use the working owner's scratch budget.
      // Start each operation delta AFTER that external diagnostic work.
      for(unsigned slot=0;slot<4;++slot)for(unsigned phase=0;phase<3;++phase){const auto b=session.graph_budget(slot,phase);
        allocations[slot*3+phase]=b.allocations;copies[slot*3+phase]=b.copies;}
      CHECK(session.run_wave(err));CHECK(control.allocation_count()==controller_allocations&&control.current()==controller_live);
      const auto* jobs=session.last_search(n);CHECK(jobs&&n==4);const auto* pubs=session.last_publication(n);CHECK(pubs&&n==4);
      const auto* history=session.job_journal(n);CHECK(history&&n==(w+1)*4);size_t trial_count{};const auto* trials=session.trials(trial_count);
      CHECK(trials&&trial_count==128);if(!jobs||!pubs||!history||!trials)return;
      CHECK(!memcmp(history,saved_records,w*4*sizeof(*history))&&!memcmp(trials,saved_trials,w*32*sizeof(*trials)));
      for(unsigned slot=0;slot<4;++slot){const auto& j=jobs[slot];const auto& p=pubs[slot];const auto& h=history[w*4+slot];const auto* tree=session.working(slot);
        CHECK(tree==working[slot]&&session.seed(slot)==seeds[slot]&&tree&& &tree->node_at(0)==original_nodes[slot]);
        CHECK(j.id==12+slot&&p.id==80+w*4+slot&&j.status==sampling_job_status::succeeded&&p.status==sampling_job_status::succeeded);
        CHECK(j.operation.rng_start==(w?retained_spr_rng_start::continued:retained_spr_rng_start::keyed));
        CHECK(j.leaf_access==access&&j.completed_trials==8&&j.query_count==9&&j.accepted+j.ties+j.worse==8);
        CHECK(h.id==p.id&&h.trajectory_id==j.id&&h.wave==w&&h.committed&&h.publication_eligible&&h.trial_begin==(w*4+slot)*8&&h.trial_capacity==8);
        CHECK(h.status==sampling_job_status::succeeded&&h.search_status==j.status&&h.publication_status==p.status);
        CHECK(h.final_score==j.final_score&&h.final_ua_score==j.final_ua_score&&h.initial_rng_state==j.initial_rng_state&&h.final_rng_state==j.final_rng_state);
        CHECK(h.reassignment.dp_passes==2&&h.validation.score==j.final_score&&h.validation.ua_score==j.final_ua_score);
        CHECK(h.search_initial_score_ns==j.initial_score_ns&&h.search_trials_ns==j.trials_ns&&h.publication_snapshot_ns==p.snapshot_ns);
        if(w){const auto& previous=history[(w-1)*4+slot];CHECK(j.initial_rng_state==previous.final_rng_state&&j.initial.score==previous.final_score&&
          j.initial.ua_score==previous.final_ua_score&&h.prior_score==previous.final_score&&h.prior_ua_score==previous.final_ua_score);}
        CHECK(tree&&!tree->trial_pending()&&tree->validate(err)&&tree->verify_snapshot(*session.projection(slot),err));
        CHECK(exact_assignment(*session.projection(slot),*session.output(slot)));
        CHECK(tree->node_slots()==j.initial_node_slots+8&&tree->metrics.trial_started==(w+1)*8&&
          tree->metrics.trial_committed+tree->metrics.trial_rolled_back==(w+1)*8&&!tree->metrics.inventory_growths&&!tree->metrics.inventory_copied_bytes);
        if(init==anchored_working_initialization::borrowed)CHECK(!session.graph_budget(slot,0).allocations&&tree->source()==&source&&tree->anchor_provenance());
        for(unsigned phase=0;phase<3;++phase){const auto at=slot*3+phase;allocations[at]+=h.allocation_delta[phase];copies[at]+=h.copy_delta[phase];
          CHECK(h.budgets[phase].allocations==allocations[at]&&h.budgets[phase].copies==copies[at]);}
        if(!zero){const auto at=w*4+slot;if(reference){expected_scores[at]=j.final_score;expected_rng[at]=j.final_rng_state;}
          else CHECK(expected_scores[at]==j.final_score&&expected_rng[at]==j.final_rng_state);}
        for(unsigned t=0;t<8;++t){const auto at=(w*4+slot)*8+t;if(!zero){if(reference)expected_trials[at]=j.trials[t];else CHECK(same_trial(expected_trials[at],j.trials[t]));}
          CHECK(j.trials+t==trials+at&&j.trials[t].query.direct.dp_passes==1&&!j.trials[t].query.copy_delta);}
        improvements+=j.accepted;memory_budget fm{uint64_t{16}<<20};graph full{};auto fo=mo;fo.memory=&fm;
        CHECK(full_variant(source,*session.atlas(),anchors[slot],*session.output(slot),full,fo,err)&&ordinary.add(full,err));
      }
      CHECK(session.merge_owner()&&same_occurrences(*session.merge_owner(),ordinary));const auto* waves=session.wave_journal(n);
      CHECK(waves&&n==w+1&&waves[w].completed&&waves[w].committed==4&&waves[w].search.succeeded==4&&waves[w].publication.succeeded==4);
      CHECK(waves[w].merge_graphs_before==1+w*4&&waves[w].merge_graphs_after==5+w*4);
      const auto m=session.metrics();CHECK(m.completed_waves==w+1&&m.committed==(w+1)*4&&m.publication_eligible==m.committed&&
        m.completed_trials==(w+1)*32&&m.query_count==(w+1)*36&&m.accepted+m.ties+m.worse==m.completed_trials&&m.generation==17);
      uint64_t live=control.current()+sm.current()+m.merge_budget.current;
      for(unsigned slot=0;slot<4;++slot)for(unsigned phase=0;phase<3;++phase)live+=session.graph_budget(slot,phase).current;
      CHECK(m.owned_live_bytes==live&&m.acquired_index_bytes>=m.retained_index_bytes&&m.acquired_virtual_bytes>=m.retained_virtual_bytes&&frozen.unchanged(source));
      memcpy(saved_records,history,(w+1)*4*sizeof(*history));memcpy(saved_trials,trials,(w+1)*32*sizeof(*trials));
    }
    CHECK(!session.run_wave(err)&&!session.terminal());CHECK(!memcmp(session.job_journal(n),saved_records,sizeof(saved_records)));
    auto fo=mo;fo.memory=&final_memory;CHECK(session.snapshot_merged(final,fo,err)&&session.terminal()&&validate_semantics(final,fo,err));
    sampling_consumer_metrics consumed{};CHECK(consume_graph(final,consumed,err)&&consumed.leaves==8&&frozen.unchanged(source));
  }
  CHECK(!control.current());
}
void prefixes(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};
  for(unsigned prefix=1;prefix<=4;++prefix){anchored_retained_session s{};CHECK(s.initialize(source,options(control),err));
    for(unsigned w=0;w<prefix;++w)CHECK(s.run_wave(err));
    for(unsigned slot=0;slot<4;++slot)CHECK(s.working(slot)->metrics.planned_additional_node_slots==32);
    size_t n{};const auto* h=s.job_journal(n);CHECK(h&&n==prefix*4);
    for(unsigned i=0;h&&i<prefix*4;++i)CHECK(h[i].final_score==expected_scores[i]&&h[i].final_rng_state==expected_rng[i]);
    memory_budget fm{uint64_t{16}<<20};graph out{};CHECK(s.snapshot_merged(out,{.memory=&fm},err)&&s.terminal()&&!s.run_wave(err));
    CHECK(saved.unchanged(source));}
  CHECK(!control.current());
}
void rejected_and_cancelled(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};
  for(unsigned kind=0;kind<19;++kind){anchored_retained_session s{};auto o=options(control);uint64_t supplied[4]{};memcpy(supplied,roots,sizeof(roots));o.roots=supplied;
    if(kind==0)o.width=0;if(kind==1)o.waves=65;if(kind==2)o.root_count=3;if(kind==3)o.roots=nullptr;
    if(kind==4)o.initialization=static_cast<anchored_working_initialization>(99);if(kind==5)o.leaf_access=static_cast<working_fitch_leaf_access>(99);
    if(kind==6)o.operation.rng_start=static_cast<retained_spr_rng_start>(99);if(kind==7)o.operation.trials=65;
    if(kind==8)o.event_start=none;if(kind==9)o.trajectory_start=none;if(kind==10)o.seed_bytes=none;
    if(kind==11)o.graphs.root_boundary={&source.genome_storage,source.nodes[1].genome};
    if(kind==12)supplied[3]=0;if(kind==13)supplied[3]=source.nodes.size();
    if(kind==14)o.batch.aggregate_owned_bytes=1;if(kind==15)o.graphs.storage=static_cast<storage_backend>(99);
    if(kind==16)o.max_nodes=0;if(kind==17)o.max_leaves=0;if(kind==18)o.max_nodes=none;
    const auto allocations=control.allocation_count();CHECK(!s.initialize(source,o,err)&&s.terminal()&&!s.run_wave(err));
    if(kind!=12&&kind!=13)CHECK(control.allocation_count()==allocations);
    else CHECK(!s.metrics().merge_budget.current&&!s.merge_observations().graphs_added);
    CHECK(saved.unchanged(source));}
  CHECK(!control.current());
  for(bool later:fitch_test::booleans){ogi::stop_source stop{};anchored_retained_session s{};auto o=options(control);o.batch.cancellation=stop.get_token();
    if(!later)CHECK(stop.request_stop());
    const bool initialized=s.initialize(source,o,err);CHECK(initialized==later);
    if(later){CHECK(s.run_wave(err)&&stop.request_stop());const auto before=s.merge_observations().graphs_added;
      CHECK(!s.run_wave(err)&&s.terminal()&&s.metrics().completed_waves==1&&s.metrics().committed==4&&s.merge_observations().graphs_added==before);
      size_t n{};const auto* h=s.job_journal(n);CHECK(h&&n==8);for(unsigned i=4;h&&i<8;++i)CHECK(!h[i].committed&&!h[i].publication_eligible);
      for(unsigned slot=0;slot<4;++slot)CHECK(!s.working(slot)->trial_pending());}
    CHECK(saved.unchanged(source));}
  CHECK(!control.current());
  // Entire search-wave failure publishes no successful sibling, retains exact
  // source and resolves every tentative topology before a terminal return.
  {anchored_retained_session s{};auto o=options(control);o.algorithm.max_node_site_work=0;CHECK(s.initialize(source,o,err));
    CHECK(!s.run_wave(err)&&s.terminal()&&!s.metrics().committed&&s.merge_observations().graphs_added==1);
    for(unsigned slot=0;slot<4;++slot)CHECK(!s.working(slot)->trial_pending());CHECK(saved.unchanged(source));}
}
void independent_local_caps(){
  constexpr uint64_t small_roots[]{2,9,2,9};
  constexpr anchored_working_initialization initializations[]{anchored_working_initialization::owned,anchored_working_initialization::borrowed};
  for(auto pool:fitch_test::pools)for(auto genomes:fitch_test::modes)
    for(auto init:initializations){
      memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
      CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};
      {anchored_retained_session s{};auto o=options(control,pool,genomes,4,init);o.roots=small_roots;o.max_nodes=8;o.max_leaves=4;
        CHECK(source.nodes.size()>o.max_nodes&&s.initialize(source,o,err));
        for(unsigned w=0;w<4;++w)CHECK(s.run_wave(err));
        size_t n{};const auto* jobs=s.last_search(n);CHECK(jobs&&n==4);
        for(unsigned slot=0;jobs&&slot<4;++slot)CHECK(jobs[slot].options.max_nodes==8&&jobs[slot].options.max_edges==32&&
          s.working(slot)->live_node_count()==8&&s.working(slot)->node_slots()==40);
        CHECK(saved.unchanged(source));}
      for(bool leaf_limit:fitch_test::booleans){anchored_retained_session s{};auto o=options(control,pool,genomes,4,init);
        o.roots=small_roots;o.max_nodes=leaf_limit?8:7;o.max_leaves=leaf_limit?3:4;
        CHECK(!s.initialize(source,o,err)&&err.code==errc::resource_limit&&!s.merge_observations().graphs_added&&saved.unchanged(source));}
      CHECK(!control.current());
    }
}
void budgets(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));
  uint64_t admission{},peaks[3]{},final_peak{};
  {anchored_retained_session s{};auto o=options(control,storage_backend::chain,genome_mode::shared,1,anchored_working_initialization::owned);
    CHECK(s.initialize(source,o,err));for(unsigned w=0;w<4;++w)CHECK(s.run_wave(err));admission=s.metrics().aggregate_admission_bytes;
    for(unsigned slot=0;slot<4;++slot)for(unsigned phase=0;phase<3;++phase){const auto b=s.graph_budget(slot,phase);if(b.peak>peaks[phase])peaks[phase]=b.peak;}
    memory_budget fm{uint64_t{16}<<20};graph out{};CHECK(s.snapshot_merged(out,{.memory=&fm},err));final_peak=fm.peak();}
  for(bool short_one:fitch_test::booleans){anchored_retained_session s{};auto o=options(control,storage_backend::chain,genome_mode::shared,1,anchored_working_initialization::owned);
    o.batch.aggregate_owned_bytes=admission-uint64_t(short_one);bool ok=s.initialize(source,o,err);for(unsigned w=0;ok&&w<4;++w)ok=s.run_wave(err);
    CHECK(ok!=short_one);if(!ok)CHECK(err.code==errc::resource_limit);}
  for(unsigned phase=0;phase<3;++phase)for(bool short_one:fitch_test::booleans){anchored_retained_session s{};
    auto o=options(control,storage_backend::chain,genome_mode::shared,1,anchored_working_initialization::owned);
    if(phase==0)o.seed_bytes=peaks[phase]-uint64_t(short_one);if(phase==1)o.working_bytes=peaks[phase]-uint64_t(short_one);
    if(phase==2)o.score_bytes=peaks[phase]-uint64_t(short_one);
    bool ok=s.initialize(source,o,err);for(unsigned w=0;ok&&w<4;++w)ok=s.run_wave(err);
    CHECK(ok!=short_one);if(!ok)CHECK(err.code==errc::resource_limit);}
  for(bool short_one:fitch_test::booleans){anchored_retained_session s{};auto o=options(control,storage_backend::chain,genome_mode::shared,1,anchored_working_initialization::owned);
    CHECK(s.initialize(source,o,err));for(unsigned w=0;w<4;++w)CHECK(s.run_wave(err));
    graph out{};CHECK(!s.snapshot_merged(out,{.memory=&control},err)&&!s.terminal());
    CHECK(!s.snapshot_merged(out,{.memory=&sm},err)&&!s.terminal());
    const auto* p=s.output(0);CHECK(p&&!s.snapshot_merged(*const_cast<graph*>(p),{.memory=&sm},err)&&!s.terminal());
    memory_budget fm{final_peak-uint64_t(short_one)};CHECK(s.snapshot_merged(out,{.memory=&fm},err)!=short_one);
    CHECK(s.terminal());if(short_one)CHECK(err.code==errc::resource_limit);}
  CHECK(!control.current());
  {memory_budget common{uint64_t{128}<<20};graph input{};CHECK(fixture(input,{.memory=&common},err));const auto baseline=common.current();
    const auto allocations=common.allocation_count();
    {anchored_retained_session s{};CHECK(!s.initialize(input,options(common),err)&&s.terminal());}
    CHECK(common.allocation_count()==allocations);
    CHECK(common.current()==baseline&&validate_semantics(input,{.memory=&common},err));}
}
void partial_serial_publication(){
  // Calibrate a real canonical-node cap from a successful first publication,
  // then require a distinct later trajectory to exceed it. No test hooks.
  for(auto pool:fitch_test::pools)for(auto genomes:fitch_test::modes){memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};
    graph source{};error err{};CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen saved{source};
    uint64_t first_nodes{};{anchored_retained_session s{};auto o=options(control,pool,genomes,4);o.width=o.root_count=1;
      CHECK(s.initialize(source,o,err)&&s.run_wave(err));first_nodes=s.merge_owner()?s.merge_owner()->node_count():0;}
    CHECK(first_nodes>=source.nodes.size());
    anchored_retained_session s{};auto o=options(control,pool,genomes,4);o.graphs.max_nodes=first_nodes;
    CHECK(s.initialize(source,o,err));CHECK(!s.run_wave(err)&&s.terminal()&&err.code==errc::resource_limit);
    const auto m=s.metrics();CHECK(m.committed>=1&&m.committed<4&&!m.completed_waves&&m.publication_eligible==4&&
      s.merge_observations().graphs_added==m.committed+1);
    size_t n{};const auto* h=s.job_journal(n);CHECK(h&&n==4);for(unsigned i=0;h&&i<4;++i)
      CHECK(h[i].publication_eligible&&h[i].committed==(i<m.committed)&&h[i].status==sampling_job_status::succeeded);
    memory_budget fm{uint64_t{16}<<20};graph out{};CHECK(!s.snapshot_merged(out,{.memory=&fm},err)&&!s.run_wave(err)&&saved.unchanged(source));}
}
void retry_and_mixed_search_failure(){
  memory_budget sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph source{};error err{};
  CHECK(fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};uint64_t required{};
  {anchored_retained_session s{};CHECK(s.initialize(source,options(control),err)&&s.run_wave(err));
    required=s.metrics().aggregate_admission_bytes;}
  {anchored_retained_session s{};auto o=options(control);o.batch.aggregate_owned_bytes=required+(uint64_t{1}<<20);
    CHECK(s.initialize(source,o,err)&&s.run_wave(err));size_t n{},count{};
    const auto* history=s.job_journal(n);const auto* trials=s.trials(count);
    anchored_retained_session_job_record saved[4]{};retained_spr_trial log[32]{};
    CHECK(history&&n==4&&trials&&count==128);if(!history||!trials)return;
    memcpy(saved,history,sizeof(saved));memcpy(log,trials,sizeof(log));
    const graph* projections[4]{},*outputs[4]{};sampling_consumer_metrics before[4]{};
    for(unsigned slot=0;slot<4;++slot){projections[slot]=s.projection(slot);outputs[slot]=s.output(slot);
      CHECK(consume_graph(*outputs[slot],before[slot],err));}
    // External source-budget use can change admission between calls. A rejected
    // NEXT call must preserve already consumed/readable outcomes for retry.
    void* extra=sm.allocate(size_t{2}<<20,err);CHECK(extra);if(!extra)return;
    CHECK(!s.run_wave(err)&&err.code==errc::resource_limit&&!s.terminal());
    CHECK(s.metrics().attempted_waves==1&&s.metrics().completed_waves==1);
    CHECK(s.job_journal(n)==history&&n==4&&!memcmp(history,saved,sizeof(saved))&&!memcmp(trials,log,sizeof(log)));
    for(unsigned slot=0;slot<4;++slot){sampling_consumer_metrics after{};
      CHECK(s.projection(slot)==projections[slot]&&s.output(slot)==outputs[slot]&&outputs[slot]->finalized);
      CHECK(consume_graph(*outputs[slot],after,err)&&after.signature==before[slot].signature);}
    sm.deallocate(extra);CHECK(s.run_wave(err)&&s.metrics().completed_waves==2);
    bool same=true;frozen.transfer(source,nullptr,same);
    CHECK(same&&sm.current()==frozen.live&&sm.allocation_count()==frozen.allocations+1&&sm.tracked_copy_bytes()==frozen.copies&&
      !memcmp(&source.metrics,&frozen.metrics,sizeof(source.metrics)));
  }
  {fitch_test::frozen after_external{source};anchored_retained_session s{};auto o=options(control);o.algorithm.max_node_site_work=30;
    CHECK(s.initialize(source,o,err));CHECK(!s.run_wave(err)&&s.terminal()&&!s.metrics().committed);
    CHECK(s.merge_observations().graphs_added==1);size_t n{};const auto* records=s.job_journal(n);CHECK(records&&n==4);
    uint64_t successful{},failed{};
    for(size_t i=0;records&&i<n;++i){const auto& h=records[i];successful+=h.search_status==sampling_job_status::succeeded;
      failed+=h.search_status==sampling_job_status::failed;CHECK(!h.committed&&!h.publication_eligible&&!h.trial_pending);
      CHECK(!s.working(i)->trial_pending()&&s.working(i)->validate(err));
      if(h.search_status==sampling_job_status::succeeded)CHECK(h.completed_trials==8&&h.query_count==9);}
    CHECK(successful==3&&failed==1&&after_external.unchanged(source));
  }
  CHECK(!control.current());
}
}
int main(){
  bool first=true;constexpr anchored_working_initialization initializations[]{anchored_working_initialization::borrowed,anchored_working_initialization::owned};
  constexpr working_fitch_leaf_access accesses[]{working_fitch_leaf_access::stream,working_fitch_leaf_access::point};constexpr uint32_t workers[]{1,4};
  for(auto pool:fitch_test::pools)for(auto genomes:fitch_test::modes)for(auto init:initializations)for(auto access:accesses)for(auto count:workers){
    successful(pool,genomes,init,access,count,first);first=false;}
  CHECK(improvements>0);prefixes();
  successful(storage_backend::chain,genome_mode::shared,anchored_working_initialization::borrowed,working_fitch_leaf_access::stream,4,false,true);
  rejected_and_cancelled();independent_local_caps();budgets();partial_serial_publication();retry_and_mixed_search_failure();return failures?1:0;
}
