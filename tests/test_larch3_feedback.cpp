#include "larch3_science_fixture.hpp"
#include <ogi_phylo/working_fitch_batch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"resident feedback assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t none=__UINT64_MAX__;
bool same_handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same_charge(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
struct graph_stamp {graph_metrics graph{},pool{};genome_metrics genome{};uint64_t index{};};
graph_stamp stamp(const graph& value){return {value.metrics,value.pool.metrics,value.genome_storage.metrics(),value.genome_storage.index_bytes()};}
bool same_metrics(const graph_metrics& a,const graph_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(workers_used);FIELD(worker_stack_bytes);FIELD(scan_ns);FIELD(materialize_ns);FIELD(validation_ns);FIELD(genome_ns);
  FIELD(source_records);FIELD(copied_bytes);FIELD(planned_bytes);FIELD(reserved_bytes);FIELD(metadata_bytes);FIELD(virtual_bytes);
#undef FIELD
  return true;
}
bool unchanged(graph_stamp before,const graph& value){const auto after=stamp(value);return same_metrics(before.graph,after.graph)&&same_metrics(before.pool,after.pool)&&
  before.genome.updates==after.genome.updates&&before.genome.unchanged_updates==after.genome.unchanged_updates&&before.genome.intern_hits==after.genome.intern_hits&&before.index==after.index;}
load_options load_options_for(memory_budget& memory,const larch3::workspace_options& o){return {.memory=&memory,.storage=o.storage,.workers=1,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
load_options frozen_options(memory_budget& memory,const graph& source,const larch3::workspace_options& o){auto result=load_options_for(memory,o);result.root_boundary={&source.genome_storage,source.nodes[source.root].genome};return result;}
fitch_options point_algorithm(const larch3::workspace_options& o){return {o.tile_sites,o.max_active_sites,o.max_node_site_work};}
void sentinel(larch3::object_handle (&outputs)[4]){for(unsigned i=0;i<4;++i)outputs[i]={uint32_t(90+i),700+i,nullptr};}
bool untouched(const larch3::object_handle (&outputs)[4]){for(unsigned i=0;i<4;++i)if(!same_handle(outputs[i],{uint32_t(90+i),700+i,nullptr}))return false;return true;}

// The first source has TWO balanced eight-leaf alternatives (23N/30E), not
// C40's six-node sample fixture. Later merged DAGs may exceed64 source nodes;
// this independent bounded chooser needs only the <=64 selected output nodes.
bool independent_sample(const graph& source,const graph& output,uint64_t seed,uint64_t id){
  if(source.nodes.size()>256||output.nodes.size()>64||output.edges.size()>63)return false;
  uint64_t nodes[64]{source.root},edges[63]{},count=1,edge_count{};
  auto state=seed^larch3_test::avalanche(id+0x9e3779b97f4a7c15ULL);
  for(uint64_t head=0;head<count;++head){const auto& node=source.nodes[nodes[head]];
    for(uint64_t first=0;first<node.outgoing_count;){auto end=first+1;
      while(end<node.outgoing_count&&source.edges[source.outgoing[node.outgoing_begin+end]].clade==source.edges[source.outgoing[node.outgoing_begin+first]].clade)++end;
      const auto bound=end-first;uint64_t pick{};
      if(bound>1){uint64_t draw{};do{state+=0x9e3779b97f4a7c15ULL;draw=larch3_test::avalanche(state);}while(draw<(uint64_t(0)-bound)%bound);pick=draw%bound;}
      if(count==64||edge_count==63)return false;
      const auto e=source.outgoing[node.outgoing_begin+first+pick];edges[edge_count++]=e;nodes[count++]=source.edges[e].child;first=end;}}
  if(count!=output.nodes.size()||edge_count!=output.edges.size()||output.root!=0||
      !larch3_test::same_text(source,source.reference_sequence,output,output.reference_sequence)||
      !larch3_test::same_text(source,source.reference_id,output,output.reference_id))return false;
  for(uint64_t n=0;n<count;++n)if(output.nodes[n].source_id!=int64_t(nodes[n])||!larch3_test::same_node_payload(source,nodes[n],output,n,false))return false;
  for(uint64_t e=0;e<edge_count;++e){const auto& a=source.edges[edges[e]];const auto& b=output.edges[e];
    if(b.source_id!=int64_t(edges[e])||output.nodes[b.parent].source_id!=int64_t(a.parent)||output.nodes[b.child].source_id!=int64_t(a.child)||
        !larch3_test::same_edge_payload(source,edges[e],output,e,false))return false;}
  return true;
}

uint64_t draw(uint64_t& state){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;return state*2685821657736338717ULL;}
uint64_t keyed(uint64_t seed,uint64_t id){return larch3_test::avalanche(seed+0x9e3779b97f4a7c15ULL*(id+1));}

// Independent dense tiny parent-array Sankoff/proposal model for exactly ONE
// valid trial. It neither calls working_tree nor Fitch. Native serial controls
// below separately compare all copied records, ordered edges and provenance.
struct tiny_model {
  uint64_t parent[33]{},degree[33]{},root{},count{};
  int32_t bases[33][3]{};
  bool active[33]{},leaf[33]{};
  bool initialize(const graph& source){
    if(source.nodes.size()>32||source.reference_sequence.size!=3)return false;count=source.nodes.size();root=source.root;
    for(uint64_t n=0;n<count;++n){active[n]=true;leaf[n]=source.nodes[n].kind==node_kind::leaf;degree[n]=source.nodes[n].outgoing_count;
      parent[n]=n==root?none:source.edges[source.incoming[source.nodes[n].incoming_begin]].parent;
      for(unsigned p=0;p<3;++p)bases[n][p]=larch3_test::base(source,n,int32_t(p+1));}
    return true;
  }
  bool valid(uint64_t source,uint64_t destination)const{
    if(source==root||destination==root||source==destination||parent[source]==root)return false;
    const auto p=parent[source];if(degree[p]==2&&(destination==p||parent[destination]==p))return false;
    for(auto n=destination;n!=root;n=parent[n])if(n==source)return false;return true;
  }
  bool apply(const spr_result& move){
    if(count>=33||!valid(move.src,move.dst)||move.new_parent!=count||move.old_parent!=parent[move.src]||move.old_destination_parent!=parent[move.dst]||
        move.suppressed!=(degree[parent[move.src]]==2))return false;
    const auto p=parent[move.src],dp=parent[move.dst];
    if(move.suppressed){uint64_t sibling=none;for(uint64_t n=0;n<count;++n)if(active[n]&&parent[n]==p&&n!=move.src)sibling=n;
      if(sibling!=move.bridge_child)return false;parent[sibling]=parent[p];active[p]=false;}
    active[count]=true;leaf[count]=false;parent[count]=dp;for(unsigned site=0;site<3;++site)bases[count][site]=bases[dp][site];
    parent[move.src]=parent[move.dst]=count++;return true;
  }
  bool score(uint64_t& score,uint64_t& ua)const{
    uint64_t order[33]{root},size=1;
    for(uint64_t i=0;i<size;++i)for(uint64_t n=0;n<count;++n)if(active[n]&&n!=root&&parent[n]==order[i]){if(size==33)return false;order[size++]=n;}
    uint64_t actual{};for(uint64_t n=0;n<count;++n)actual+=active[n];if(size!=actual)return false;
    score=ua=0;uint64_t costs[33][4]{};uint8_t masks[33]{};int32_t assigned[33]{};
    for(unsigned site=0;site<3;++site){
      for(uint64_t at=size;at-- >0;){const auto n=order[at];uint64_t minimum=none;uint8_t mask{};
        for(int32_t base=0;base<4;++base){uint64_t cost{};
          if(leaf[n])cost=bases[n][site]==base?0:1000000;
          else for(uint64_t child=0;child<count;++child)if(active[child]&&child!=root&&parent[child]==n){uint64_t best=none;
            for(int32_t b=0;b<4;++b){const auto value=costs[child][b]+uint64_t(base!=b);if(value<best)best=value;}cost+=best;}
          costs[n][base]=cost;if(cost<minimum){minimum=cost;mask=uint8_t(1u<<base);}else if(cost==minimum)mask|=uint8_t(1u<<base);}
        masks[n]=mask;}
      score+=costs[root][bases[root][site]];
      for(uint64_t at=0;at<size;++at){const auto n=order[at];auto base=bases[root][site];
        if(n!=root){base=assigned[parent[n]];if(!(masks[n]&(1u<<base))){base=0;while(!(masks[n]&(1u<<base)))++base;}}
        assigned[n]=base;if(n!=root&&parent[n]==root)ua+=base!=assigned[root];}}
    return true;
  }
};
bool independent_trial(const graph& source,const larch3::resident_spr_job_report& report){
  tiny_model model{};if(!model.initialize(source))return false;uint64_t initial{},initial_ua{};if(!model.score(initial,initial_ua))return false;
  auto state=keyed(2718,report.id);if(report.initial_rng_state!=state||report.initial.score!=initial||report.initial.ua_score!=initial_ua)return false;
  uint64_t src{},dst{},attempts{};do{src=draw(state)%model.count;dst=draw(state)%model.count;if(++attempts>1000)return false;}while(!model.valid(src,dst));
  const auto& trial=report.trials[0];
  if(trial.state_before!=report.initial_rng_state||trial.state_after!=state||trial.attempts!=attempts||trial.invalid_proposals+1!=attempts||trial.move.src!=src||trial.move.dst!=dst||
      trial.incumbent_score!=initial||trial.incumbent_ua_score!=initial_ua||!model.apply(trial.move))return false;
  uint64_t candidate{},candidate_ua{};if(!model.score(candidate,candidate_ua))return false;
  return trial.candidate_score==candidate&&trial.candidate_ua_score==candidate_ua&&trial.accepted==(candidate<initial)&&
    report.final_rng_state==state&&report.completed_trials==1&&report.query_count==2&&
    report.final_score==(candidate<initial?candidate:initial)&&report.final_ua_score==(candidate<initial?candidate_ua:initial_ua);
}

void projection(const fitch_projection_metrics& m,fitch_genome_access access,uint64_t capacity,uint64_t passes,uint64_t sites){
  CHECK(m.cells==passes*capacity*sites);
  if(access==fitch_genome_access::point){CHECK(m.point_lookups==m.cells&&!m.cursor_initializations&&!m.cursor_advances&&!m.cursor_entries&&
      !m.cursor_record_bytes&&!m.cursor_capacity&&!m.cursor_workspace_bytes);}
  else{CHECK(!m.point_lookups&&m.cursor_initializations==passes*capacity&&m.cursor_advances==m.cursor_entries+m.cursor_initializations&&
      m.cursor_record_bytes>0&&m.cursor_capacity==capacity&&m.cursor_workspace_bytes==capacity*m.cursor_record_bytes);}
}
void policy_metrics(const fitch_metrics& assignment,const fitch_validation_metrics& validation,fitch_genome_access access,
                    fitch_emission emission,uint64_t cap){
  const uint64_t passes=emission==fitch_emission::two_pass?2:1;
  CHECK(assignment.dp_passes==passes&&assignment.active_sites>0&&assignment.leaf_lookups==passes*assignment.leaves*assignment.active_sites);
  CHECK(assignment.node_site_cells==passes*assignment.nodes*assignment.active_sites&&assignment.edge_site_cells==passes*assignment.edges*assignment.active_sites);
  projection(assignment.leaf_projection,access,assignment.leaves,passes,assignment.active_sites);
  projection(validation.leaf_projection,access,validation.leaves,1,validation.active_sites);
  projection(validation.candidate_projection,access,validation.nodes,1,validation.active_sites);
  CHECK(!assignment.leaf_projection.event_comparisons&&!validation.leaf_projection.event_comparisons);
  if(access==fitch_genome_access::stream_events||access==fitch_genome_access::stream_bulk)CHECK(validation.candidate_projection.event_comparisons>0&&
      validation.candidate_projection.event_comparisons<=validation.candidate_projection.cells);
  else CHECK(!validation.candidate_projection.event_comparisons);
  const auto source_fill=[&](const fitch_projection_metrics& value){
    if(access==fitch_genome_access::stream_bulk)CHECK(value.reference_fill_cells==value.cells&&value.reference_fill_bytes==value.cells&&
      value.sparse_overrides==value.cursor_entries&&value.reference_template_bytes>0&&value.reference_template_bytes<=assignment.active_sites);
    else CHECK(!value.reference_fill_cells&&!value.reference_fill_bytes&&!value.sparse_overrides&&!value.reference_template_bytes);
    if(access==fitch_genome_access::point)CHECK(!value.tile_projection_ns);
  };
  source_fill(assignment.leaf_projection);source_fill(validation.leaf_projection);const auto& candidate=validation.candidate_projection;
  CHECK(!candidate.reference_fill_cells&&!candidate.reference_fill_bytes&&!candidate.sparse_overrides&&!candidate.reference_template_bytes&&!candidate.tile_projection_ns);
  const auto& journal=assignment.journal;
  if(emission==fitch_emission::two_pass)CHECK(!journal.limit&&!journal.capacity&&!journal.record_bytes&&!journal.workspace_bytes&&!journal.entries&&!journal.scattered_records);
  else{uint64_t bytes{};CHECK(journal.limit==cap&&journal.capacity==(assignment.source_score<cap?assignment.source_score:cap)&&journal.record_bytes>0&&
      checked_mul(journal.capacity,journal.record_bytes,bytes)&&journal.workspace_bytes==bytes&&assignment.workspace_bytes>=bytes&&
      journal.entries==assignment.score&&journal.scattered_records==assignment.score);}
}

bool serial_sample(const graph& source,const graph& actual,const larch3::workspace_options& o,uint64_t id,error& err){
  memory_budget memory{uint64_t{16}<<20},control{uint64_t{8}<<20};graph expected{};tree_sampler sampler{};sampling_metrics metrics{};
  return sampler.initialize(source,frozen_options(control,source,o),err)&&sampler.sample(1979,id,expected,frozen_options(memory,source,o),metrics,err)&&
    sampler.verify(expected,frozen_options(memory,source,o),err)&&larch3_test::same_graph(expected,actual)&&independent_sample(source,actual,1979,id);
}
bool serial_spr(const graph& source,const graph& actual,const larch3::resident_spr_job_report& report,const larch3::workspace_options& o,error& err){
  memory_budget working_memory{o.working_bytes},output_memory{o.output_bytes};working_tree working{};
  if(!working.initialize(source,frozen_options(working_memory,source,o),err,{.additional_node_slots=1}))return false;
  retained_spr_trial trial{};retained_spr_job search{.id=report.id,.working=&working,.memory=&output_memory,.options=load_options_for(output_memory,o),
    .algorithm=point_algorithm(o),.operation={.trials=1,.seed=2718,.attempts=1000},.leaf_access=working_fitch_leaf_access::stream,.trials=&trial,.trial_capacity=1};
  if(!run_retained_spr(search)||!larch3_test::same_trial(trial,report.trials[0])||!independent_trial(source,report)||
      search.initial_rng_state!=report.initial_rng_state||search.final_rng_state!=report.final_rng_state||search.final_score!=report.final_score||search.final_ua_score!=report.final_ua_score)return false;
  graph unassigned{},assigned{};working_fitch_job publication{.id=report.id,.input=&working,.memory=&output_memory,.options=load_options_for(output_memory,o),
    .algorithm=point_algorithm(o),.mode=working_fitch_mode::compact_snapshot,.projection=&unassigned,.output=&assigned};
  return run_working_fitch(publication)&&larch3_test::same_graph(assigned,actual)&&larch3_test::exact_assignment(unassigned,actual)&&
    publication.score==report.final_score&&publication.ua_score==report.final_ua_score;
}
bool serial_merge(const graph* (&sources)[4],const graph& actual,const larch3::workspace_options& o,error& err){
  memory_budget merge_memory{o.merge_bytes},output_memory{o.output_bytes};merge_dag merger{};graph expected{};
  if(!merger.initialize(load_options_for(merge_memory,o),err))return false;
  for(const auto* source:sources)if(!merger.add(*source,err))return false;
  return merger.snapshot(expected,load_options_for(output_memory,o),err)&&validate_semantics(expected,load_options_for(output_memory,o),err)&&larch3_test::same_graph(expected,actual);
}
uint64_t inventory(larch3::workspace& w,memory_budget& main,const larch3::workspace_options& o,uint64_t expected_count){
  error err{};larch3::workspace_snapshot snapshot{};if(!w.list_objects(snapshot,err)){check(false,__LINE__);return 0;}
  CHECK(snapshot.graph_count==expected_count&&w.object_count()==expected_count&&!snapshot.has_run&&snapshot.main_owned_bytes==main.current());
  uint64_t private_current{},private_limits{};for(uint64_t i=0;i<snapshot.graph_count;++i){const auto& row=snapshot.graphs[i];
    const auto* value=w.graph_view(row.handle,err);CHECK(value);if(row.private_budget){CHECK(value&&row.private_owned_bytes==value->memory->current()&&row.private_reserved_bytes==o.output_bytes);
      private_current+=row.private_owned_bytes;private_limits+=row.private_reserved_bytes;}}
  CHECK(snapshot.private_owned_bytes==private_current&&snapshot.private_reserved_bytes==private_limits&&snapshot.reserved_bytes==main.limit()+private_limits&&
    snapshot.owned_bytes==main.current()+private_current&&w.reserved_bytes()==snapshot.reserved_bytes&&w.owned_bytes()==snapshot.owned_bytes);
  return snapshot.reserved_bytes;
}
bool execute(larch3::command_frontend& frontend,larch3::workspace& w,const char* text,uint32_t workers,uint64_t count,error& err){
  larch3::dispatch_result result{};
  return frontend.begin({reinterpret_cast<const uint8_t*>(text),strlen(text)},err)&&frontend.refine(workers,err)==larch3::parse_status::ready&&
    frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==count;
}
bool replay(larch3::command_frontend& frontend,larch3::workspace& w,memory_budget& main,uint32_t workers,uint64_t count,error& err){
  const auto before=observe(main);const auto reserved=w.reserved_bytes(),owned=w.owned_bytes(),objects=w.object_count();
  auto* output=tmpfile();if(!output)return false;larch3::dispatch_result result{};
  const bool okay=frontend.refine(workers,err)==larch3::parse_status::ready&&frontend.dispatch(w,output,result,err)&&result.committed_commands==count&&ftell(output)==0;
  const bool closed=!fclose(output);
  return okay&&closed&&same_charge(before,observe(main))&&w.reserved_bytes()==reserved&&w.owned_bytes()==owned&&w.object_count()==objects;
}

void feedback(const char* path,storage_backend backing,uint32_t workers,fitch_genome_access access,fitch_emission emission,bool arithmetic=false,bool constants=false,bool paths=false){
  memory_budget memory{uint64_t{64}<<20},typed_memory{uint64_t{64}<<20},typed_parse{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);
  o.genome_access=access;o.emission=emission;error err{};
  {
    larch3::workspace w{memory,o},typed{typed_memory,o};larch3::object_handle dag{},typed_dag{};
    larch3::command_frontend first_round{typed_parse},second_round{typed_parse},typed_operations{typed_parse};char script[512]{};
    REQUIRE(w.load("dag0",path,dag,err));
    // The fixture path is generated by mkstemp's fixed ASCII template below.
    // Path-recipe cases retire these original literal/alias owners on the next
    // submission, while their independently loaded DAG feeds BOTH real rounds.
    snprintf(script,sizeof(script),paths?"const data=\"%s\"; const input=data; load(dag0,input);\n":"load(dag0,\"%s\");\n",path);
    REQUIRE(execute(typed_operations,typed,script,workers,1,err)&&typed.lookup("dag0",typed_dag,err));
    const auto* first=w.graph_view(dag,err);REQUIRE(first);CHECK(first->nodes.size()==23&&first->edges.size()==30);inventory(w,memory,o,1);
    inventory(typed,typed_memory,o,1);
    uint64_t peak_slots=1;
    for(unsigned round=0;round<2;++round){
      const auto start=uint64_t{12}+round*3;char samples_name[16]{},assigned_name[16]{},next_name[16]{};
      snprintf(samples_name,sizeof(samples_name),"s%u",round);snprintf(assigned_name,sizeof(assigned_name),"a%u",round);snprintf(next_name,sizeof(next_name),"dag%u",round+1);
      larch3::object_handle sampled[4]{},assigned[4]{},next{};sentinel(sampled);sentinel(assigned);
      larch3::resident_sample_report sample_report{};const auto* source=w.graph_view(dag,err);const auto* typed_source=typed.graph_view(typed_dag,err);REQUIRE(source&&typed_source);
      const auto source_charge=observe(*source->memory);const auto source_stamp=stamp(*source),typed_source_stamp=stamp(*typed_source);
      CHECK(larch3_test::same_graph(*source,*typed_source));
      REQUIRE(w.sample_trees(samples_name,dag,1979,start,3,sampled,sample_report,err));
      CHECK(sample_report.published==3&&sample_report.count==3&&sample_report.controller.current_bytes==0&&same_handle(sampled[3],{93,703,nullptr}));
      CHECK(sample_report.reserved_bytes==memory.limit()+(round?o.output_bytes:0)+o.controller_bytes+3*o.output_bytes);inventory(w,memory,o,4);
      CHECK(unchanged(source_stamp,*source));
      // A loaded source shares MAIN with newly staged owner descriptors. Only
      // a genuinely private source budget can promise unchanged budget history.
      if(source->memory!=&memory)CHECK(same_charge(source_charge,observe(*source->memory)));
      for(unsigned i=0;i<3;++i){const auto* tree=w.graph_view(sampled[i],err);REQUIRE(tree);CHECK(tree->nodes.size()==16&&tree->edges.size()==15&&
          sample_report.jobs[i].id==start+i&&sample_report.jobs[i].validation.leaves==8&&serial_sample(*source,*tree,o,start+i,err));}
      if(!round){CHECK(w.graph_view(sampled[0],err)->nodes[1].source_id==8&&w.graph_view(sampled[1],err)->nodes[1].source_id==8&&w.graph_view(sampled[2],err)->nodes[1].source_id==1);
        CHECK(!larch3_test::same_graph(*w.graph_view(sampled[0],err),*w.graph_view(sampled[2],err)));
        for(unsigned i=0;i<3;++i)CHECK(sample_report.jobs[i].sampling.choice_groups==1&&sample_report.jobs[i].sampling.rng_draws==1&&w.graph_view(sampled[i],err)->mutations.size()==19);}
      larch3::resident_spr_report search{};
      REQUIRE(w.spr_trees(assigned_name,sampled,3,2718,start,1,assigned,search,err));
      CHECK(search.published==3&&search.count==3&&search.trials==1&&search.controller.current_bytes==0&&search.search.succeeded==3&&search.publication.succeeded==3&&
        search.search.workers_used==(workers<3?workers:3)&&same_handle(assigned[3],{93,703,nullptr}));
      CHECK(search.reserved_bytes==memory.limit()+(round?4:3)*o.output_bytes+o.controller_bytes+3*(o.working_bytes+o.output_bytes));inventory(w,memory,o,7);
      for(unsigned i=0;i<3;++i){const auto* input=w.graph_view(sampled[i],err);const auto* output=w.graph_view(assigned[i],err);REQUIRE(input&&output);
        const auto& job=search.jobs[i];CHECK(job.id==start+i&&same_handle(job.source,sampled[i])&&job.initialized&&job.status==sampling_job_status::succeeded&&
          job.search_status==sampling_job_status::succeeded&&job.publication_status==sampling_job_status::succeeded&&job.accepted+job.ties+job.worse==1);
        if(!round)CHECK(job.initial.score==7&&job.initial.ua_score==1); // Independent 3-site dense optimum, not stored19.
        CHECK(serial_spr(*input,*output,search.jobs[i],o,err)&&search.jobs[i].working_budget.current_bytes==0&&search.jobs[i].output_budget.current_bytes==output->memory->current());
        policy_metrics(search.jobs[i].reassignment,search.jobs[i].validation,access,emission,o.max_journal_entries);}
      const larch3::object_handle input_handles[4]{dag,assigned[0],assigned[1],assigned[2]};larch3::resident_merge_report merge{};
      REQUIRE(w.merge_graphs(next_name,input_handles,4,next,merge,err));CHECK(merge.published==1&&merge.added==4&&merge.merge.graphs_added==4&&merge.merger.current_bytes==0&&merge.validated);
      const graph* inputs[4]{source,w.graph_view(assigned[0],err),w.graph_view(assigned[1],err),w.graph_view(assigned[2],err)};
      REQUIRE(w.graph_view(next,err));CHECK(serial_merge(inputs,*w.graph_view(next,err),o,err));
      CHECK(merge.reserved_bytes==memory.limit()+(round?7:6)*o.output_bytes+o.merge_bytes+o.output_bytes);inventory(w,memory,o,8);peak_slots=8;
      // GENUINE typed feedback, not merely typed final sampling: each accepted
      // submission executes sample_batch -> SPR -> ordered current+3 merge.
      // Its next round consumes its own merged owner after every input drops.
      CHECK(unchanged(source_stamp,*source)&&larch3_test::same_graph(*source,*typed_source));
      if(constants)snprintf(script,sizeof(script),"const seed=2000-21; const start=3*4+%u*3; const count=1+2; const spr_seed=2700+count*6; const trials=count-2; sample_batch(s%u,dag%u,seed,start,count); spr(a%u,spr_seed,start,trials,s%u_0,s%u_1,s%u_2); merge(dag%u,dag%u,a%u_0,a%u_1,a%u_2);\n",
        round,round,round,round,round,round,round,round+1,round,round,round,round);
      else if(arithmetic)snprintf(script,sizeof(script),"sample_batch(s%u,dag%u,2000-21,3*4+%u*3,1+2); spr(a%u,2700+3*6,3*4+%u*3,4-3,s%u_0,s%u_1,s%u_2); merge(dag%u,dag%u,a%u_0,a%u_1,a%u_2);\n",
        round,round,round,round,round,round,round,round,round+1,round,round,round,round);
      else snprintf(script,sizeof(script),"sample_batch(s%u,dag%u,1979,%llu,3); spr(a%u,2718,%llu,1,s%u_0,s%u_1,s%u_2); merge(dag%u,dag%u,a%u_0,a%u_1,a%u_2);\n",
        round,round,(unsigned long long)start,round,(unsigned long long)start,round,round,round,round+1,round,round,round,round);
      auto& typed_round=round?second_round:first_round;REQUIRE(execute(typed_round,typed,script,workers,3,err));inventory(typed,typed_memory,o,8);
      larch3::object_handle typed_sampled[3]{},typed_assigned[3]{},typed_next{};
      for(unsigned i=0;i<3;++i){char name[32]{};snprintf(name,sizeof(name),"s%u_%u",round,i);REQUIRE(typed.lookup(name,typed_sampled[i],err));
        snprintf(name,sizeof(name),"a%u_%u",round,i);REQUIRE(typed.lookup(name,typed_assigned[i],err));
        const auto* selected=typed.graph_view(typed_sampled[i],err);const auto* assigned_value=typed.graph_view(typed_assigned[i],err);REQUIRE(selected&&assigned_value);
        CHECK(larch3_test::same_graph(*selected,*w.graph_view(sampled[i],err))&&larch3_test::same_graph(*assigned_value,*w.graph_view(assigned[i],err)));}
      REQUIRE(typed.lookup(next_name,typed_next,err)&&typed.graph_view(typed_next,err));
      CHECK(larch3_test::same_graph(*typed.graph_view(typed_next,err),*w.graph_view(next,err))&&unchanged(typed_source_stamp,*typed_source)&&unchanged(source_stamp,*source));
      // No input owner is retained just to make the next round work. Consume
      // full controls first, then destroy all6 temporaries AND superseded DAG.
      for(unsigned i=0;i<3;++i){REQUIRE(w.drop_graph(sampled[i],err)&&w.drop_graph(assigned[i],err));CHECK(!w.graph_view(sampled[i],err)&&!w.graph_view(assigned[i],err));}
      const auto old=dag;REQUIRE(w.drop_graph(old,err));CHECK(!w.graph_view(old,err)&&w.graph_view(next,err));dag=next;inventory(w,memory,o,1);
      const larch3::object_handle retired_typed[7]{typed_dag,typed_sampled[0],typed_sampled[1],typed_sampled[2],typed_assigned[0],typed_assigned[1],typed_assigned[2]};
      snprintf(script,sizeof(script),"drop(s%u_0); drop(s%u_1); drop(s%u_2); drop(a%u_0); drop(a%u_1); drop(a%u_2); drop(dag%u);\n",round,round,round,round,round,round,round);
      REQUIRE(execute(typed_operations,typed,script,workers,7,err));typed_dag=typed_next;inventory(typed,typed_memory,o,1);
      for(auto handle:retired_typed)CHECK(!typed.graph_view(handle,err));
      snprintf(script,sizeof(script),constants?"const seed=2000-21; const id=3*6; sample(a%u_0,dag%u,seed,id);\n":
        arithmetic?"sample(a%u_0,dag%u,2000-21,3*6);\n":"sample(a%u_0,dag%u,1979,18);\n",round,round+1);REQUIRE(execute(typed_operations,typed,script,workers,1,err));
      larch3::object_handle alias{};char alias_name[16]{};snprintf(alias_name,sizeof(alias_name),"a%u_0",round);REQUIRE(typed.lookup(alias_name,alias,err));
      bool reused{};for(auto handle:retired_typed)if(handle.slot==alias.slot){reused=true;CHECK(alias.generation>handle.generation&&!typed.graph_view(handle,err));}CHECK(reused);
      CHECK(replay(typed_round,typed,typed_memory,workers,3,err)&&typed.graph_view(alias,err)&&typed.graph_view(typed_dag,err));
      snprintf(script,sizeof(script),"drop(a%u_0);\n",round);REQUIRE(execute(typed_operations,typed,script,workers,1,err));inventory(typed,typed_memory,o,1);
      CHECK(w.load_count()==1&&w.inspection_count()==0);
      CHECK(typed.load_count()==1&&typed.inspection_count()==0&&larch3_test::same_graph(*typed.graph_view(typed_dag,err),*w.graph_view(dag,err)));
    }
    CHECK(peak_slots==8);
    // The final real merged DAG is sampled through the actual command seam.
    // Its consumed submission must not execute again after name/slot ABA reuse.
    memory_budget parse_memory{uint64_t{16}<<20};larch3::command_frontend command{parse_memory};
    const char* text=constants?"const seed=2000-21; const start=3*(2+4); const count=1+2; sample_batch(final,dag2,seed,start,count);\n":
      arithmetic?"sample_batch(final,dag2,2000-21,3*(2+4),1+2);\n":"sample_batch(final,dag2,1979,18,3);\n";
    REQUIRE(command.begin({reinterpret_cast<const uint8_t*>(text),strlen(text)},err)&&command.refine(workers,err)==larch3::parse_status::ready);
    larch3::dispatch_result dispatched{};REQUIRE(command.dispatch(w,nullptr,dispatched,err));CHECK(dispatched.committed_commands==1);inventory(w,memory,o,4);
    REQUIRE(execute(typed_operations,typed,text,workers,1,err));inventory(typed,typed_memory,o,4);
    larch3::object_handle final[3]{};const auto* source=w.graph_view(dag,err);REQUIRE(source);
    for(unsigned i=0;i<3;++i){char name[16]{};snprintf(name,sizeof(name),"final_%u",i);REQUIRE(w.lookup(name,final[i],err)&&w.graph_view(final[i],err));
      larch3::object_handle typed_final{};REQUIRE(typed.lookup(name,typed_final,err)&&typed.graph_view(typed_final,err));
      CHECK(serial_sample(*source,*w.graph_view(final[i],err),o,18+i,err)&&larch3_test::same_graph(*typed.graph_view(typed_final,err),*w.graph_view(final[i],err)));}
    const auto old_source=dag,old_output=final[0];REQUIRE(w.drop_graph(old_source,err)&&w.drop_graph(old_output,err));
    larch3::object_handle new_source{},new_output{};REQUIRE(w.sample("dag2",final[1],1979,12,new_source,err)&&w.sample("final_0",final[2],1979,14,new_output,err));
    CHECK(!w.graph_view(old_source,err)&&!w.graph_view(old_output,err));
    // The lowest free slot is the dropped final_0, not necessarily the old
    // DAG's physical slot. Reusing that slot under dag2 proves real ABA.
    CHECK(new_source.slot==old_output.slot&&new_source.generation>old_output.generation);
    const auto before=observe(memory);const auto reserved=w.reserved_bytes(),owned=w.owned_bytes();auto* output=tmpfile();REQUIRE(output);
    CHECK(command.refine(workers,err)==larch3::parse_status::ready&&command.dispatch(w,output,dispatched,err)&&dispatched.committed_commands==1&&ftell(output)==0);fclose(output);
    CHECK(same_charge(before,observe(memory))&&w.reserved_bytes()==reserved&&w.owned_bytes()==owned&&w.graph_view(new_source,err)&&w.graph_view(new_output,err));
    w.clear();typed.clear();CHECK(memory.current()==0&&typed_memory.current()==0&&w.reserved_bytes()==memory.limit()&&typed.reserved_bytes()==typed_memory.limit());
  }
  CHECK(memory.current()==0&&typed_memory.current()==0&&typed_parse.current()==0);
  printf("resident_feedback storage=%s workers=%u access=%s emission=%s numeric=%s rounds=2 typed_rounds=2 peak_graph_slots=8 independent_choices_rng_dense=1 serial_full_records=1\n",
    backing==storage_backend::chain?"chain":"cdra",workers,access==fitch_genome_access::point?"point":access==fitch_genome_access::stream?"stream":
      access==fitch_genome_access::stream_events?"stream-events":"stream-bulk",emission==fitch_emission::two_pass?"two-pass":"journal",paths?"path-constants":constants?"constants":arithmetic?"expressions":"literals");
}

void propagation(const char* path,storage_backend backing,uint32_t workers,fitch_genome_access access,fitch_emission emission){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);o.genome_access=access;o.emission=emission;error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle dag{},tree{},out[4]{};
    REQUIRE(w.load("dag",path,dag,err)&&w.sample("tree",dag,1979,12,tree,err));const auto* source=w.graph_view(tree,err);REQUIRE(source);
    larch3::resident_fitch_request request{tree,"assigned"};larch3::resident_fitch_report report{};
    REQUIRE(w.fitch_trees(&request,1,out,report,err));policy_metrics(report.jobs[0].reassignment,report.jobs[0].validation,access,emission,o.max_journal_entries);
    REQUIRE(w.graph_view(out[0],err));CHECK(larch3_test::exact_assignment(*source,*w.graph_view(out[0],err)));
    {memory_budget query{o.output_bytes},prepare{o.controller_bytes};tree_fitch owner{};graph expected{};fitch_metrics m{};
      REQUIRE(owner.initialize(*source,frozen_options(prepare,*source,o),err)&&owner.reassign(expected,load_options_for(query,o),point_algorithm(o),m,err));
      CHECK(larch3_test::same_graph(expected,*w.graph_view(out[0],err)));}
    // This diagnostic run is OUTSIDE the bounded feedback inventory (8 slots).
    larch3::run_handle run{};REQUIRE(w.begin_run("run",tree,larch3_test::roots,4,1,1,2718,run,err)&&w.advance(run,err));
    const auto* session=w.search_view(run,err);REQUIRE(session);size_t n{};const auto* records=session->job_journal(n);REQUIRE(records&&n==4);
    for(unsigned i=0;i<4;++i){policy_metrics(records[i].reassignment,records[i].validation,access,emission,o.max_journal_entries);REQUIRE(session->projection(i)&&session->output(i));
      CHECK(larch3_test::exact_assignment(*session->projection(i),*session->output(i)));}
    larch3::object_handle saved{};REQUIRE(w.finish("saved",run,saved,err));larch3::run_stats finished{};REQUIRE(w.inspect(run,finished,err));CHECK(finished.phase==larch3::run_phase::finalized);
    const auto* frozen_session=w.search_view(run,err);const auto before=observe(memory);const auto reserved=w.reserved_bytes(),owned=w.owned_bytes();
    larch3::run_handle unchanged{987,nullptr};constexpr uint64_t invalid_roots[4]{0,2,3,1};
    CHECK(!w.begin_run("replacement",tree,invalid_roots,4,1,1,2718,unchanged,err)&&unchanged.generation==987&&unchanged.owner==nullptr);
    CHECK(!w.begin_run("replacement",tree,larch3_test::roots,4,0,1,2718,unchanged,err)&&unchanged.generation==987&&unchanged.owner==nullptr);
    CHECK(same_charge(before,observe(memory))&&w.reserved_bytes()==reserved&&w.owned_bytes()==owned&&w.search_view(run,err)==frozen_session&&w.graph_view(saved,err));
    REQUIRE(w.inspect(run,finished,err));CHECK(finished.phase==larch3::run_phase::finalized);REQUIRE(w.retire_run(run,err));w.clear();CHECK(memory.current()==0);
  }
}

void invalid_policy(const char* path,storage_backend backing,uint32_t workers,bool emission=false){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);
  if(emission)o.emission=static_cast<fitch_emission>(99);else o.genome_access=static_cast<fitch_genome_access>(99);error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle dag{},tree{};
    REQUIRE(w.load("dag",path,dag,err)&&w.sample("tree",dag,1979,12,tree,err));const auto* source=w.graph_view(tree,err);REQUIRE(source);
    const auto before=observe(memory),source_before=observe(*source->memory);const auto reserved=w.reserved_bytes(),owned=w.owned_bytes(),count=w.object_count();
    larch3::object_handle outputs[4]{};sentinel(outputs);larch3::resident_fitch_request request{tree,"invalid_fitch"};larch3::resident_fitch_report fitch{};fitch.published=99;
    CHECK(!w.fitch_trees(&request,1,outputs,fitch,err)&&untouched(outputs)&&fitch.published==0&&!fitch.batch.submitted&&!fitch.controller.current_bytes);
    larch3::resident_spr_report spr{};spr.published=99;
    CHECK(!w.spr_trees("invalid_spr",&tree,1,2718,12,1,outputs,spr,err)&&untouched(outputs)&&spr.published==0&&!spr.search.started&&!spr.publication.started&&!spr.controller.current_bytes);
    larch3::run_handle run{987,nullptr};CHECK(!w.begin_run("invalid_run",tree,larch3_test::roots,4,1,1,2718,run,err)&&run.generation==987&&run.owner==nullptr);
    CHECK(same_charge(before,observe(memory))&&same_charge(source_before,observe(*source->memory))&&w.reserved_bytes()==reserved&&w.owned_bytes()==owned&&w.object_count()==count&&w.graph_view(tree,err));
    w.clear();CHECK(memory.current()==0);
  }
  // Immutable constructor options make invalid-enum + an already valid run
  // unreachable without a private fault hook/setter. Above checks all3 fresh
  // invalid admissions; propagation() separately proves finalized replacement
  // rejection. Source review checks the enum guard precedes run destruction.
}

void cap_failures(const char* path,storage_backend backing,uint32_t workers,fitch_genome_access access){
  memory_budget memory{uint64_t{64}<<20},control_memory{uint64_t{64}<<20},parse_memory{uint64_t{16}<<20};
  auto o=larch3_test::options(backing,workers);o.genome_access=access;o.emission=fitch_emission::transition_journal;o.max_journal_entries=0;
  auto two_pass=o;two_pass.emission=fitch_emission::two_pass;error err{};
  {
    larch3::workspace w{memory,o},control{control_memory,two_pass};larch3::object_handle dag{},tree{},control_dag{},control_tree{};
    REQUIRE(w.load("dag",path,dag,err)&&w.sample("tree",dag,1979,12,tree,err)&&
      control.load("dag",path,control_dag,err)&&control.sample("tree",control_dag,1979,12,control_tree,err));
    const auto* source=w.graph_view(tree,err);const auto* expected=control.graph_view(control_tree,err);REQUIRE(source&&expected);
    const auto source_stamp=stamp(*source);CHECK(larch3_test::same_graph(*source,*expected));
    const auto current=memory.current(),owned=w.owned_bytes(),reserved=w.reserved_bytes(),count=w.object_count();
    larch3::object_handle outputs[4]{};sentinel(outputs);const larch3::resident_fitch_request requests[]{{tree,"bad0"},{tree,"bad1"}};
    larch3::resident_fitch_report fitch{};CHECK(!w.fitch_trees(requests,2,outputs,fitch,err)&&err.code==errc::resource_limit&&untouched(outputs));
    CHECK(fitch.published==0&&fitch.batch.failed==2&&!fitch.batch.succeeded&&!fitch.controller.current_bytes);
    for(unsigned i=0;i<2;++i)CHECK(fitch.jobs[i].status==fitch_job_status::failed&&!fitch.jobs[i].output.current_bytes&&
      fitch.jobs[i].reassignment.dp_passes==1&&fitch.jobs[i].reassignment.journal.limit==0&&fitch.jobs[i].reassignment.journal.entries==0&&
      fitch.jobs[i].reassignment.journal.scattered_records==0&&fitch.jobs[i].reassignment.journal.record_bytes>0);
    CHECK(memory.current()==current&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&w.object_count()==count&&unchanged(source_stamp,*source));
    const larch3::object_handle sources[]{tree,tree};larch3::resident_spr_report spr{};
    CHECK(!w.spr_trees("bad_spr",sources,2,2718,12,1,outputs,spr,err)&&err.code==errc::resource_limit&&untouched(outputs));
    CHECK(!spr.published&&spr.search.succeeded==2&&spr.publication.failed==2&&!spr.publication.succeeded&&!spr.controller.current_bytes);
    for(unsigned i=0;i<2;++i)CHECK(spr.jobs[i].search_status==sampling_job_status::succeeded&&spr.jobs[i].publication_status==sampling_job_status::failed&&
      !spr.jobs[i].working_budget.current_bytes&&!spr.jobs[i].output_budget.current_bytes&&spr.jobs[i].reassignment.dp_passes==1&&
      spr.jobs[i].reassignment.journal.limit==0&&!spr.jobs[i].reassignment.journal.entries&&!spr.jobs[i].reassignment.journal.scattered_records);
    CHECK(memory.current()==current&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&w.object_count()==count&&
      unchanged(source_stamp,*source)&&larch3_test::same_graph(*source,*expected));
    // Cap0 is a valid execution limit, not a rejected option. A ready retained
    // session starts normally, fails during real assignment, remains observable
    // and can release every run owner without destroying its source.
    larch3::run_handle run{};REQUIRE(w.begin_run("limited",tree,larch3_test::roots,4,1,1,2718,run,err));
    CHECK(!w.advance(run,err)&&err.code==errc::resource_limit);larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==larch3::run_phase::failed);
    const auto* session=w.search_view(run,err);REQUIRE(session);size_t n{};const auto* records=session->job_journal(n);REQUIRE(records&&n==4);uint64_t attempted{};
    for(size_t i=0;i<n;++i)if(records[i].reassignment.journal.record_bytes){++attempted;CHECK(records[i].reassignment.dp_passes==1&&
      !records[i].reassignment.journal.limit&&!records[i].reassignment.journal.entries&&!records[i].reassignment.journal.scattered_records);}
    CHECK(attempted>0);REQUIRE(w.retire_run(run,err));CHECK(!w.search_view(run,err)&&memory.current()==current&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&
      unchanged(source_stamp,*source)&&larch3_test::same_graph(*source,*expected));
    // All THREE paths also succeed with two_pass/cap0: the cap cannot silently
    // become an output-mutation cap or affect the historical control strategy.
    larch3::object_handle control_outputs[4]{};const larch3::resident_fitch_request good_requests[]{{control_tree,"good0"},{control_tree,"good1"}};
    REQUIRE(control.fitch_trees(good_requests,2,control_outputs,fitch,err));
    for(unsigned i=0;i<2;++i){policy_metrics(fitch.jobs[i].reassignment,fitch.jobs[i].validation,access,fitch_emission::two_pass,0);
      REQUIRE(control.graph_view(control_outputs[i],err));CHECK(larch3_test::exact_assignment(*expected,*control.graph_view(control_outputs[i],err)));}
    const larch3::object_handle control_sources[]{control_tree,control_tree};REQUIRE(control.spr_trees("good_spr",control_sources,2,2718,12,1,control_outputs,spr,err));
    for(unsigned i=0;i<2;++i)policy_metrics(spr.jobs[i].reassignment,spr.jobs[i].validation,access,fitch_emission::two_pass,0);
    larch3::run_handle good_run{};REQUIRE(control.begin_run("good_run",control_tree,larch3_test::roots,4,1,1,2718,good_run,err)&&control.advance(good_run,err));
    session=control.search_view(good_run,err);REQUIRE(session);records=session->job_journal(n);REQUIRE(records&&n==4);
    for(size_t i=0;i<n;++i)policy_metrics(records[i].reassignment,records[i].validation,access,fitch_emission::two_pass,0);
    REQUIRE(control.retire_run(good_run,err));
    // Runtime failure preserves the committed prefix, executes no later drop,
    // and stays consumed even when a different operation reuses its outputname.
    larch3::command_frontend command{parse_memory};constexpr char text[]="help; fitch(failed,tree,tree); drop(tree);\n";
    REQUIRE(command.begin({reinterpret_cast<const uint8_t*>(text),sizeof(text)-1},err)&&command.refine(workers,err)==larch3::parse_status::ready);
    larch3::dispatch_result dispatched{};CHECK(!command.dispatch(w,nullptr,dispatched,err)&&dispatched.committed_commands==1&&err.code==errc::resource_limit);
    const auto failure_code=err.code;const auto failure_offset=err.offset;
    larch3::object_handle alias{};CHECK(!w.lookup("failed_0",alias,err)&&w.graph_view(tree,err));REQUIRE(w.sample("failed_0",dag,1979,14,alias,err));
    const auto before=observe(memory);const auto after_owned=w.owned_bytes(),after_reserved=w.reserved_bytes(),after_count=w.object_count();auto* output=tmpfile();REQUIRE(output);
    CHECK(command.refine(workers,err)==larch3::parse_status::ready&&!command.dispatch(w,output,dispatched,err)&&dispatched.committed_commands==1&&
      err.code==failure_code&&err.offset==failure_offset&&ftell(output)==0);CHECK(fclose(output)==0);
    CHECK(same_charge(before,observe(memory))&&w.owned_bytes()==after_owned&&w.reserved_bytes()==after_reserved&&w.object_count()==after_count&&
      w.graph_view(alias,err)&&w.graph_view(tree,err)&&unchanged(source_stamp,*source)&&larch3_test::same_graph(*source,*expected));
    w.clear();control.clear();CHECK(!memory.current()&&!control_memory.current());
  }
  CHECK(!memory.current()&&!control_memory.current()&&!parse_memory.current());
}
} // namespace

int main(){
  char path[]="/tmp/ogi-larch3-feedback-XXXXXX";const auto descriptor=mkstemp(path);if(descriptor<0){perror("mkstemp");return 1;}close(descriptor);unlink(path);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};
    if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){fprintf(stderr,"feedback fixture: %s\n",err.message);unlink(path);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  constexpr fitch_genome_access access[]{fitch_genome_access::point,fitch_genome_access::stream,fitch_genome_access::stream_events,fitch_genome_access::stream_bulk};
  constexpr fitch_emission emissions[]{fitch_emission::two_pass,fitch_emission::transition_journal};
  for(auto backing:backings)for(auto count:workers){for(auto mode:access){for(auto emission:emissions){feedback(path,backing,count,mode,emission);propagation(path,backing,count,mode,emission);}
      cap_failures(path,backing,count,mode);}invalid_policy(path,backing,count);invalid_policy(path,backing,count,true);}
  // Preserve the complete old literal/policy/emission matrix. Four additional
  // arithmetic workflows use the SAME independent+serial direct controls;
  // literal-vs-direct and expression-vs-direct full equality pins all three
  // without duplicating another whole policy/emission workload matrix.
  for(auto backing:backings)for(auto count:workers)feedback(path,backing,count,fitch_genome_access::stream_bulk,fitch_emission::transition_journal,true);
  // Four source-local-constant recipes add the same genuine TWO rounds, with
  // declarations contributing no commands. The existing literal/arithmetic
  // and independent direct full-record/RNG controls remain unchanged.
  for(auto backing:backings)for(auto count:workers)feedback(path,backing,count,fitch_genome_access::stream_bulk,fitch_emission::transition_journal,false,true);
  // Retain every previous numeric mode. Four extra whole-source path recipes
  // use alias LOAD and the SAME literal/direct/full-science/RNG controls;
  // path parsing is not a replacement host evaluator or a different workload.
  for(auto backing:backings)for(auto count:workers)feedback(path,backing,count,fitch_genome_access::stream_bulk,fitch_emission::transition_journal,false,true,true);
  CHECK(unlink(path)==0);return failures?1:0;
}
