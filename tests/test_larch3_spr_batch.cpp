#include "larch3_science_fixture.hpp"
#include "scored_spr_fixture.hpp"
#include <ogi_phylo/retained_spr.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident SPR assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t none=__UINT64_MAX__,capacity=64,site_capacity=8;
bool same_handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
void sentinels(larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)out[i]={uint32_t(90+i),700+i,nullptr};}
bool untouched(const larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)if(!same_handle(out[i],{uint32_t(90+i),700+i,nullptr}))return false;return true;}
load_options options_for(memory_budget& memory,const larch3::workspace_options& o){return {.memory=&memory,.storage=o.storage,.workers=1,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
load_options frozen_options(memory_budget& memory,const graph& source,const larch3::workspace_options& o){auto result=options_for(memory,o);result.root_boundary={&source.genome_storage,source.nodes[source.root].genome};return result;}
fitch_options algorithm(const larch3::workspace_options& o){return {o.tile_sites,o.max_active_sites,o.max_node_site_work};}
bool read_source(const char* path,graph& output,memory_budget& memory,const larch3::workspace_options& o,error& err){input_source input{};auto options=options_for(memory,o);return input.open(path,{},memory,err)&&load_native(input.view(),options,output,err)&&finalize_graph(output,options,err);}
// Literal C41 two-choice union, not four copies of one topology.
bool choice_fixture(graph& g,const load_options& o,error& err){
  constexpr uint64_t parents[10]{0,0,1,1,2,2,3,3,4,4},children[10]{1,3,2,7,5,6,4,6,5,7},clades[10]{0,0,0,1,0,1,0,1,0,1};constexpr int32_t states[8]{0,1,2,1,2,0,0,0};
  if(!g.initialize({.nodes=8,.edges=10,.mutations=10,.alleles=10,.strings=7,.samples=3},o,err))return false;
  for(unsigned i=0;i<7;++i)g.strings[i]=uint8_t("Aabcr\0x"[i]);g.reference_sequence={0,1};g.reference_id={4,3};
  for(uint64_t n=0;n<8;++n){g.nodes[n].source_id=int64_t(n);if(n>=5){auto& node=g.nodes[n];node.samples_begin=n-5;node.sample_count=1;node.compat_sample_present=true;node.compat_sample={n-4,1};g.samples[n-5]=node.compat_sample;}}
  for(uint64_t e=0;e<10;++e){g.edges[e]={.source_id=int64_t(e),.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=e,.mutation_count=1,.weight=e==1||e>=6?1.25f:-0.0f};g.mutations[e]={.position=1,.parent=states[parents[e]],.alleles_begin=e,.allele_count=1};g.alleles[e]=states[children[e]];}
  return finalize_graph(g,o,err)&&validate_semantics(g,o,err);
}
bool polytomy_fixture(graph& g,const load_options& o,error& err){
  if(!g.initialize({.nodes=6,.edges=5,.mutations=2,.alleles=2,.strings=5,.samples=4},o,err))return false;
  for(unsigned i=0;i<5;++i)g.strings[i]=uint8_t("Aabcd"[i]);g.reference_sequence={0,1};uint64_t at{};
  for(uint64_t n=2;n<6;++n){g.samples[n-2]={n-1,1};g.nodes[n].samples_begin=n-2;g.nodes[n].sample_count=1;g.nodes[n].compat_sample_present=true;g.nodes[n].compat_sample=g.samples[n-2];}
  for(uint64_t e=0;e<5;++e){auto& edge=g.edges[e];edge={.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,.mutation_begin=at,.weight=e?float(e+1):-0.0f};if(e==2||e==4){edge.mutation_count=1;g.mutations[at]={.position=1,.parent=0,.alleles_begin=at,.allele_count=1};g.alleles[at++]=1;}}
  return finalize_graph(g,o,err)&&validate_semantics(g,o,err);
}
bool unary_fixture(graph& g,const load_options& o,error& err){
  if(!g.initialize({.nodes=3,.edges=2,.strings=2,.samples=1},o,err))return false;g.strings[0]='A';g.strings[1]='x';g.reference_sequence={0,1};g.samples[0]={1,1};g.nodes[2].sample_count=1;g.nodes[2].compat_sample_present=true;g.nodes[2].compat_sample={1,1};g.edges[0]={.parent=0,.child=1};g.edges[1]={.parent=1,.child=2};return finalize_graph(g,o,err);
}
bool zero_balanced_fixture(graph& g,const load_options& o,error& err){
  if(!g.initialize({.nodes=16,.edges=15,.mutations=9,.alleles=9,.strings=17,.samples=8},o,err))return false;g.strings[0]='A';g.reference_sequence={0,1};
  for(uint64_t n=8;n<16;++n){const auto i=n-8;g.strings[1+i*2]='L';g.strings[2+i*2]=uint8_t('0'+i);g.samples[i]={1+i*2,2};g.nodes[n].samples_begin=i;g.nodes[n].sample_count=1;g.nodes[n].compat_sample_present=true;g.nodes[n].compat_sample=g.samples[i];}
  uint64_t at{};for(uint64_t n=1;n<16;++n){const auto p=n==1?0:n/2;auto& e=g.edges[n-1];e={.parent=p,.child=n,.clade=n==1?0:n%2,.mutation_begin=at,.weight=-0.0f};if(n==1||n>=8){e.mutation_count=1;g.mutations[at]={.position=1,.parent=n==1?0:1,.alleles_begin=at,.allele_count=1};g.alleles[at++]=n==1?1:0;}}
  return at==9&&finalize_graph(g,o,err)&&validate_semantics(g,o,err);
}

// Independent representation: parent/ordered-child arrays, not native linked
// SPR records. No working_tree, proposal, score or snapshot implementation is
// called by this model. Stable IDs and draw inventory are explicit.
struct model_node {uint64_t parent{none},incoming{none},children[capacity]{},degree{};int32_t bases[site_capacity]{};node_kind kind{};bool active{};};
struct model_edge {uint64_t parent{},child{};float weight{};bool active{};};
struct model {
  model_node nodes[capacity]{};model_edge edges[256]{};uint64_t active[capacity]{},active_count{},slots{},edge_slots{},root{},sites{};
  bool initialize(const graph& source){
    if(source.nodes.size()>capacity-8||source.edges.size()>220||source.reference_sequence.size>site_capacity)return false;
    slots=source.nodes.size();edge_slots=source.edges.size();active_count=slots;root=source.root;sites=source.reference_sequence.size;
    for(uint64_t n=0;n<slots;++n){auto& out=nodes[n];out.active=true;out.kind=source.nodes[n].kind;active[n]=n;
      for(uint64_t p=0;p<sites;++p)out.bases[p]=larch3_test::base(source,n,int32_t(p+1));
      if(n!=root){out.incoming=source.incoming[source.nodes[n].incoming_begin];out.parent=source.edges[out.incoming].parent;}
      for(uint64_t e=0;e<source.nodes[n].outgoing_count;++e)out.children[out.degree++]=source.edges[source.outgoing[source.nodes[n].outgoing_begin+e]].child;}
    for(uint64_t e=0;e<edge_slots;++e)edges[e]={source.edges[e].parent,source.edges[e].child,source.edges[e].weight,true};return true;
  }
  bool valid(uint64_t src,uint64_t dst)const{
    if(src==root||dst==root||src==dst||src==nodes[root].children[0])return false;const auto parent=nodes[src].parent;
    if(nodes[parent].degree==2&&(dst==parent||nodes[dst].parent==parent))return false;
    for(auto n=dst;n!=root;n=nodes[n].parent)if(n==src)return false;return true;
  }
  void remove_child(uint64_t parent,uint64_t child){auto& n=nodes[parent];uint64_t at{};while(at<n.degree&&n.children[at]!=child)++at;CHECK(at<n.degree);for(uint64_t i=at+1;i<n.degree;++i)n.children[i-1]=n.children[i];--n.degree;}
  uint64_t add_edge(uint64_t parent,uint64_t child){const auto id=edge_slots++;edges[id]={parent,child,1.0f,true};nodes[parent].children[nodes[parent].degree++]=child;nodes[child].parent=parent;nodes[child].incoming=id;return id;}
  spr_result apply(uint64_t src,uint64_t dst){
    const auto parent=nodes[src].parent,dp=nodes[dst].parent;const bool suppress=nodes[parent].degree==2;const auto source_edge=nodes[src].incoming,dest_edge=nodes[dst].incoming;const auto graft=slots++;
    spr_result move{.src=src,.dst=dst,.old_parent=parent,.old_destination_parent=dp,.new_parent=graft,.suppressed=suppress};move.removed_edges[move.removed_count++]=source_edge;uint64_t grand=none;
    if(suppress){grand=nodes[parent].parent;move.bridge_child=nodes[parent].children[nodes[parent].children[0]==src?1:0];move.removed_edges[move.removed_count++]=nodes[parent].incoming;move.removed_edges[move.removed_count++]=nodes[move.bridge_child].incoming;}
    move.removed_edges[move.removed_count++]=dest_edge;nodes[graft]={};nodes[graft].active=true;nodes[graft].kind=node_kind::inner;for(uint64_t p=0;p<sites;++p)nodes[graft].bases[p]=nodes[dp].bases[p];
    remove_child(parent,src);remove_child(dp,dst);for(uint32_t i=0;i<move.removed_count;++i)edges[move.removed_edges[i]].active=false;
    if(suppress){remove_child(grand,parent);nodes[parent].active=false;uint64_t at{};while(active[at]!=parent)++at;active[at]=active[--active_count];move.new_edges[move.new_count++]=add_edge(grand,move.bridge_child);}
    active[active_count++]=graft;move.new_edges[move.new_count++]=add_edge(dp,graft);move.new_edges[move.new_count++]=add_edge(graft,dst);move.new_edges[move.new_count++]=add_edge(graft,src);return move;
  }
  uint64_t endpoint_score()const{uint64_t score{};for(uint64_t e=0;e<edge_slots;++e)if(edges[e].active)for(uint64_t p=0;p<sites;++p)score+=nodes[edges[e].parent].bases[p]!=nodes[edges[e].child].bases[p];return score;}
  bool score(uint64_t& total,uint64_t& ua,int32_t (&assigned)[capacity][site_capacity])const{
    uint64_t order[capacity]{root},count=1;for(uint64_t head=0;head<count;++head)for(uint64_t c=0;c<nodes[order[head]].degree;++c){if(count==capacity)return false;order[count++]=nodes[order[head]].children[c];}
    if(count!=active_count)return false;total=ua=0;uint64_t costs[capacity][4]{};uint8_t masks[capacity]{};
    for(uint64_t p=0;p<sites;++p){for(uint64_t at=count;at-- >0;){const auto n=order[at];uint64_t minimum=none;uint8_t mask{};
        for(int32_t b=0;b<4;++b){uint64_t cost{};if(nodes[n].kind==node_kind::leaf)cost=nodes[n].bases[p]==b?0:1000000;
          else for(uint64_t c=0;c<nodes[n].degree;++c){const auto child=nodes[n].children[c];uint64_t best=none;for(int32_t d=0;d<4;++d){const auto value=costs[child][d]+uint64_t(b!=d);if(value<best)best=value;}cost+=best;}
          costs[n][b]=cost;if(cost<minimum){minimum=cost;mask=uint8_t(1u<<b);}else if(cost==minimum)mask|=uint8_t(1u<<b);}masks[n]=mask;}
      const auto fixed=nodes[root].bases[p];total+=costs[root][fixed];for(uint64_t at=0;at<count;++at){const auto n=order[at];int32_t chosen=fixed;if(n!=root){chosen=assigned[nodes[n].parent][p];if(!(masks[n]&(1u<<chosen))){chosen=0;while(!(masks[n]&(1u<<chosen)))++chosen;}}assigned[n][p]=chosen;}
      for(uint64_t c=0;c<nodes[root].degree;++c)ua+=assigned[root][p]!=assigned[nodes[root].children[c]][p];}
    return true;
  }
};
uint64_t draw(uint64_t& state){if(!state)state=0x9e3779b97f4a7c15ULL;state^=state>>12;state^=state<<25;state^=state>>27;return state*2685821657736338717ULL;}
uint64_t key(uint64_t seed,uint64_t id){return larch3_test::avalanche(seed+0x9e3779b97f4a7c15ULL*(id+1));}
bool same_move(const spr_result& a,const spr_result& b){
  if(a.src!=b.src||a.dst!=b.dst||a.old_parent!=b.old_parent||a.old_destination_parent!=b.old_destination_parent||a.new_parent!=b.new_parent||a.bridge_child!=b.bridge_child||a.suppressed!=b.suppressed||a.removed_count!=b.removed_count||a.new_count!=b.new_count)return false;
  for(unsigned i=0;i<4;++i)if(a.removed_edges[i]!=b.removed_edges[i]||a.new_edges[i]!=b.new_edges[i])return false;return true;
}
bool payload(const graph& source,const node& old,const graph& output,const node& actual){
  if(old.kind!=actual.kind||old.compat_sample_present!=actual.compat_sample_present||old.sample_count!=actual.sample_count||old.annotation_count!=actual.annotation_count||!larch3_test::same_text(source,old.label,output,actual.label)||!larch3_test::same_text(source,old.compat_sample,output,actual.compat_sample))return false;
  for(uint64_t i=0;i<old.sample_count;++i)if(!larch3_test::same_text(source,source.samples[old.samples_begin+i],output,output.samples[actual.samples_begin+i]))return false;
  for(uint64_t i=0;i<old.annotation_count;++i)if(!larch3_test::same_text(source,source.annotations[old.annotations_begin+i],output,output.annotations[actual.annotations_begin+i]))return false;return true;
}
bool exact_output(const graph& source,const model& m,const graph& output,uint64_t score,uint64_t ua){
  int32_t assigned[capacity][site_capacity]{};uint64_t expected{},expected_ua{};if(!m.score(expected,expected_ua,assigned)||expected!=score||expected_ua!=ua||output.nodes.size()!=m.active_count||output.edges.size()+1!=m.active_count||output.newick.size||!larch3_test::same_text(source,source.reference_id,output,output.reference_id)||!larch3_test::same_text(source,source.reference_sequence,output,output.reference_sequence))return false;
  uint64_t remap[capacity]{},at{};for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active){remap[n]=at;const auto& actual=output.nodes[at++];if(actual.source_id!=int64_t(n)||actual.kind!=m.nodes[n].kind)return false;
    if(n<source.nodes.size()){if(!payload(source,source.nodes[n],output,actual))return false;}else if(actual.label.size||actual.compat_sample_present||actual.sample_count||actual.annotation_count)return false;
    for(uint64_t p=0;p<m.sites;++p)if(larch3_test::base(output,at-1,int32_t(p+1))!=assigned[n][p])return false;}
  if(output.root!=remap[m.root])return false;uint64_t edge_at{},mutations{};
  for(uint64_t n=0;n<m.slots;++n)if(m.nodes[n].active)for(uint64_t c=0;c<m.nodes[n].degree;++c){const auto child=m.nodes[n].children[c],id=m.nodes[child].incoming;const auto& edge=output.edges[edge_at++];if(edge.parent!=remap[n]||edge.child!=remap[child]||edge.source_id!=int64_t(id)||edge.clade!=c||larch3_test::float_bits(edge.weight)!=larch3_test::float_bits(m.edges[id].weight))return false;uint64_t cursor{};
    for(uint64_t p=0;p<m.sites;++p)if(assigned[n][p]!=assigned[child][p]){if(cursor>=edge.mutation_count)return false;const auto& mutation=output.mutations[edge.mutation_begin+cursor++];if(mutation.position!=int32_t(p+1)||mutation.parent!=assigned[n][p]||!mutation.has_reference||mutation.reference!=fitch_test::reference(source.strings[source.reference_sequence.offset+p])||mutation.allele_count!=1||output.alleles[mutation.alleles_begin]!=assigned[child][p]||mutation.chromosome.size)return false;++mutations;}if(cursor!=edge.mutation_count)return false;}
  return mutations==score&&output.mutations.size()==score&&output.alleles.size()==score;
}
bool independent(const graph& source,uint64_t seed,uint64_t id,uint64_t trials,const larch3::resident_spr_job_report& actual,const graph& output){
  model m{};if(!m.initialize(source))return false;uint64_t score{},ua{},accepted{},ties{},worse{};int32_t assigned[capacity][site_capacity]{};if(!m.score(score,ua,assigned))return false;
  uint64_t state=key(seed,id);if(actual.initial_rng_state!=state||actual.initial.score!=score||actual.initial.ua_score!=ua||actual.initial_node_slots!=m.slots||actual.initial_edge_slots!=m.edge_slots)return false;
  for(uint64_t k=0;k<trials;++k){const auto& t=actual.trials[k];if(t.state_before!=state||t.incumbent_score!=score||t.incumbent_ua_score!=ua)return false;uint64_t attempts{},src{},dst{};
    do{src=m.active[draw(state)%m.active_count];dst=m.active[draw(state)%m.active_count];++attempts;if(attempts>1000)return false;}while(!m.valid(src,dst));
    const auto before=m;const auto move=m.apply(src,dst);uint64_t candidate{},candidate_ua{};if(!m.score(candidate,candidate_ua,assigned)||!same_move(move,t.move)||t.state_after!=state||t.attempts!=attempts||t.invalid_proposals+1!=attempts||t.candidate_score!=candidate||t.candidate_ua_score!=candidate_ua||t.query.score!=candidate||t.query.ua_score!=candidate_ua||t.node_slots!=m.slots||t.edge_slots!=m.edge_slots||t.candidate_nodes!=m.active_count||t.candidate_edges+1!=m.active_count||t.accepted!=(candidate<score))return false;
    if(candidate<score){score=candidate;ua=candidate_ua;++accepted;}else{candidate==score?++ties:++worse;const auto slots=m.slots,edges=m.edge_slots;m=before;m.slots=slots;m.edge_slots=edges;}
    if(t.retained_nodes!=m.active_count||t.retained_edges+1!=m.active_count)return false;}
  return actual.completed_trials==trials&&actual.query_count==trials+1&&actual.accepted==accepted&&actual.ties==ties&&actual.worse==worse&&actual.final_score==score&&actual.final_ua_score==ua&&actual.final_rng_state==state&&actual.working.node_slots==m.slots&&actual.working.edge_slots==m.edge_slots&&actual.compact.mutations==m.endpoint_score()&&actual.reassignment.source_score==m.endpoint_score()&&actual.reassignment.score==score&&actual.validation.score==score&&actual.validation.ua_score==ua&&exact_output(source,m,output,score,ua);
}
bool serial_control(const graph& source,const larch3::workspace_options& o,uint64_t seed,uint64_t id,uint64_t trials,const larch3::resident_spr_job_report& actual,const graph& output,error& err){
  memory_budget work_memory{o.working_bytes},output_memory{o.output_bytes};working_tree tree{};if(!tree.initialize(source,frozen_options(work_memory,source,o),err,{.additional_node_slots=trials}))return false;retained_spr_trial records[8]{};
  retained_spr_job search{.id=id,.working=&tree,.memory=&output_memory,.options=options_for(output_memory,o),.algorithm=algorithm(o),.operation={.trials=trials,.seed=seed,.attempts=o.attempts},.leaf_access=working_fitch_leaf_access::stream,.trials=records,.trial_capacity=size_t(trials)};
  if(!run_retained_spr(search))return false;for(uint64_t k=0;k<trials;++k)if(!larch3_test::same_trial(records[k],actual.trials[k]))return false;
  if(search.initial_rng_state!=actual.initial_rng_state||search.final_rng_state!=actual.final_rng_state||search.initial.score!=actual.initial.score||search.final_score!=actual.final_score||search.final_ua_score!=actual.final_ua_score||search.accepted!=actual.accepted||search.ties!=actual.ties||search.worse!=actual.worse)return false;
  graph projection{},assigned{};working_fitch_job publication{.id=id,.input=&tree,.memory=&output_memory,.options=options_for(output_memory,o),.algorithm=algorithm(o),.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&assigned};return run_working_fitch(publication)&&publication.score==actual.final_score&&publication.ua_score==actual.final_ua_score&&larch3_test::same_graph(assigned,output);
}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same_charge(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_charge(anchored_budget_observation a,anchored_budget_observation b){return a.limit==b.limit&&a.current==b.current&&a.peak==b.peak&&a.scratch_peak==b.scratch_peak&&a.allocations==b.allocations&&a.copies==b.copies;}
struct graph_stamp {graph_metrics graph{},pool{};genome_metrics genome{};uint64_t index{};};
graph_stamp observe(const graph& g){return {g.metrics,g.pool.metrics,g.genome_storage.metrics(),g.genome_storage.index_bytes()};}
bool same_graph_metrics(const graph_metrics& a,const graph_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(workers_used);FIELD(worker_stack_bytes);FIELD(scan_ns);FIELD(materialize_ns);FIELD(validation_ns);FIELD(genome_ns);FIELD(source_records);FIELD(copied_bytes);FIELD(planned_bytes);FIELD(reserved_bytes);FIELD(metadata_bytes);FIELD(virtual_bytes);
#undef FIELD
  return true;
}
bool unchanged(graph_stamp a,const graph& g){const auto b=observe(g);return same_graph_metrics(a.graph,b.graph)&&same_graph_metrics(a.pool,b.pool)&&a.genome.updates==b.genome.updates&&a.genome.unchanged_updates==b.genome.unchanged_updates&&a.genome.intern_hits==b.genome.intern_hits&&a.index==b.index;}
void success_report(larch3::workspace& w,const larch3::object_handle (&outputs)[4],const larch3::resident_spr_report& r,size_t count,uint32_t workers){
  const auto used=count<workers?count:workers;CHECK(r.count==count&&r.published==count&&!r.cancelled&&r.runtime.workers_used==workers&&r.search.started&&r.publication.started&&r.search.succeeded==count&&r.publication.succeeded==count&&r.search.workers_used==used&&r.publication.workers_used==used&&r.controller.current_bytes==0);
  error err{};larch3::workspace_snapshot snapshot{};REQUIRE(w.list_objects(snapshot,err));for(size_t i=0;i<count;++i){const auto* g=w.graph_view(outputs[i],err);REQUIRE(g);const auto& j=r.jobs[i];CHECK(j.id==r.start+i&&j.initialized&&j.status==sampling_job_status::succeeded&&j.search_status==sampling_job_status::succeeded&&j.publication_status==sampling_job_status::succeeded&&j.problem==errc::none&&j.completed_trials==r.trials&&j.working_budget.current_bytes==0&&j.output_budget.current_bytes==g->memory->current()&&j.output_budget.limit_bytes==g->memory->limit()&&j.final_score==j.reassignment.score&&j.final_ua_score==j.reassignment.ua_score);
    bool found{};for(uint64_t k=0;k<snapshot.graph_count;++k)if(same_handle(snapshot.graphs[k].handle,outputs[i])){found=true;CHECK(snapshot.graphs[k].kind==larch3::object_kind::fitch_tree&&snapshot.graphs[k].private_budget);}CHECK(found);}
}
void basic(const char* choices_path,const char* nonzero_path,const char* poly_path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{64}<<20},sample_memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};graph choice_reference{},nonzero_reference{},expected_sources[4]{};REQUIRE(read_source(choices_path,choice_reference,reference_memory,o,err)&&read_source(nonzero_path,nonzero_reference,reference_memory,o,err));
  {memory_budget setup{uint64_t{8}<<20};tree_sampler sampler[2]{};REQUIRE(sampler[0].initialize(choice_reference,frozen_options(setup,choice_reference,o),err)&&sampler[1].initialize(nonzero_reference,frozen_options(setup,nonzero_reference,o),err));for(unsigned i=0;i<4;++i){const auto& original=i<2?choice_reference:nonzero_reference;auto options=frozen_options(sample_memory,original,o);sampling_metrics metrics{};REQUIRE(sampler[i/2].sample(1979,i%2?14:12,expected_sources[i],options,metrics,err));CHECK(larch3_test::independent_sample(original,expected_sources[i],1979,i%2?14:12));}}
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},trees[4]{},nonzero_parent{},outputs[4]{};REQUIRE(w.load("parent",choices_path,parent,err)&&w.sample("a",parent,1979,12,trees[0],err)&&w.sample("b",parent,1979,14,trees[1],err)&&w.load("nonzero",nonzero_path,nonzero_parent,err)&&w.sample("c",nonzero_parent,1979,12,trees[2],err)&&w.sample("d",nonzero_parent,1979,14,trees[3],err));
    REQUIRE(!larch3_test::same_graph(*w.graph_view(trees[0],err),*w.graph_view(trees[1],err)));graph_stamp stamps[4]{};for(unsigned i=0;i<4;++i){stamps[i]=observe(*w.graph_view(trees[i],err));CHECK(larch3_test::same_graph(*w.graph_view(trees[i],err),expected_sources[i]));}larch3::resident_spr_report report{};
    REQUIRE(w.spr_trees("out",trees,4,2718,12,8,outputs,report,err));success_report(w,outputs,report,4,workers);CHECK(report.reserved_bytes==memory.limit()+o.controller_bytes+4*(o.working_bytes+o.output_bytes)&&w.reserved_bytes()==memory.limit()+4*o.output_bytes);
    for(unsigned i=0;i<4;++i){const auto* source=w.graph_view(trees[i],err);const auto* output=w.graph_view(outputs[i],err);REQUIRE(source&&output);CHECK(independent(expected_sources[i],2718,12+i,8,report.jobs[i],*output)&&serial_control(expected_sources[i],o,2718,12+i,8,report.jobs[i],*output,err)&&unchanged(stamps[i],*source)&&larch3_test::same_graph(*source,expected_sources[i]));for(unsigned j=0;j<i;++j)CHECK(output->memory!=w.graph_view(outputs[j],err)->memory);}
    for(unsigned i=0;i<2;++i)CHECK(report.jobs[i].initial.score==0&&report.jobs[i].final_score==0&&report.jobs[i].accepted==0&&report.jobs[i].ties==8&&report.jobs[i].reassignment.source_score==5&&w.graph_view(outputs[i],err)->mutations.size()==0);
    REQUIRE(w.drop_graph(parent,err)&&w.drop_graph(nonzero_parent,err));for(unsigned i=0;i<4;++i){REQUIRE(w.drop_graph(trees[i],err));CHECK(independent(expected_sources[i],2718,12+i,8,report.jobs[i],*w.graph_view(outputs[i],err)));}
    // Published output is already an eligible assigned tree and can feed the
    // existing Fitch and native merge/save consumers after every input drops.
    larch3::resident_fitch_request request{outputs[0],"again"};larch3::object_handle repeated[4]{};larch3::resident_fitch_report fr{};REQUIRE(w.fitch_trees(&request,1,repeated,fr,err));CHECK(larch3_test::same_graph(*w.graph_view(outputs[0],err),*w.graph_view(repeated[0],err)));
    larch3::object_handle merge_inputs[2]{outputs[0],outputs[1]},merged{};larch3::resident_merge_report mr{};REQUIRE(w.merge_graphs("merged",merge_inputs,2,merged,mr,err));CHECK(w.graph_view(merged,err)->nodes.size()==8&&w.graph_view(merged,err)->edges.size()==10);
    if(backing==storage_backend::chain&&workers==1){char saved_path[]="/tmp/ogi-spr-batch-save-XXXXXX";const auto fd=mkstemp(saved_path);REQUIRE(fd>=0);close(fd);unlink(saved_path);memory_budget writer{uint64_t{128}<<10},reload_memory{uint64_t{32}<<20};native_save_metrics saved{};graph loaded{};REQUIRE(w.save_graph(outputs[0],saved_path,writer,err,saved)&&read_source(saved_path,loaded,reload_memory,o,err));const auto* actual=w.graph_view(outputs[0],err);CHECK(actual->nodes.size()==loaded.nodes.size()&&actual->edges.size()==loaded.edges.size()&&loaded.mutations.size()==0);for(uint64_t n=0;n<loaded.nodes.size();++n)CHECK(larch3_test::same_genome(*actual,n,loaded,n));CHECK(writer.current()==0&&writer.scratch_current()==0&&unlink(saved_path)==0);}
    w.clear();CHECK(memory.current()==0&&w.load_count()==2&&w.inspection_count()==0);
  }
  // Local search caps describe the original input, not candidate growth. Every
  // valid first move on this degree4 root is nonsuppressing and adds one node.
  {memory_budget local{uint64_t{64}<<20};auto p=o;p.max_search_nodes=6;p.max_search_leaves=4;larch3::workspace w{local,p};larch3::object_handle parent{},tree{},out[4]{};REQUIRE(w.load("parent",poly_path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));const larch3::object_handle input[1]{tree};larch3::resident_spr_report r{};REQUIRE(w.spr_trees("poly",input,1,2718,12,8,out,r,err));CHECK(!r.jobs[0].trials[0].move.suppressed&&r.jobs[0].trials[0].candidate_nodes==7&&independent(*w.graph_view(tree,err),2718,12,8,r.jobs[0],*w.graph_view(out[0],err)));w.clear();CHECK(local.current()==0);}
}
errc rejected(larch3::workspace& w,memory_budget& memory,const char* prefix,const larch3::object_handle* source,size_t count,uint64_t start=12,uint64_t trials=1){
  const auto before=observe(memory);const auto current=w.owned_bytes(),reserved=w.reserved_bytes(),objects=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();larch3::object_handle out[4]{};sentinels(out);larch3::resident_spr_report report{};report.published=99;report.search.succeeded=99;report.controller.current_bytes=99;error err{};
  CHECK(!w.spr_trees(prefix,source,count,2718,start,trials,out,report,err)&&untouched(out)&&report.published==0&&!report.search.started&&!report.publication.started&&report.controller.current_bytes==0);
  CHECK(same_charge(before,observe(memory))&&w.owned_bytes()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects&&w.load_count()==loads&&w.inspection_count()==inspections);return err.code;
}
void kinds_and_preflight(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},foreign_memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o},foreign{foreign_memory,o};larch3::object_handle parent{},tree{},stale{},other_parent{},other{},fitch[4]{},merged{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.sample("stale",parent,1979,12,stale,err)&&w.drop_graph(stale,err)&&foreign.load("parent",path,other_parent,err)&&foreign.sample("tree",other_parent,1979,12,other,err));
    larch3::resident_fitch_request request{tree,"fitch"};larch3::resident_fitch_report fr{};REQUIRE(w.fitch_trees(&request,1,fitch,fr,err));larch3::resident_merge_report mr{};REQUIRE(w.merge_graphs("merged",&tree,1,merged,mr,err));
    const larch3::object_handle inputs[4]{tree,fitch[0],tree,fitch[0]};const auto private_before=observe(*w.graph_view(fitch[0],err)->memory);larch3::object_handle outputs[4]{};larch3::resident_spr_report report{};
    REQUIRE(w.spr_trees("kinds",inputs,4,2718,12,4,outputs,report,err));success_report(w,outputs,report,4,workers);CHECK(same_charge(private_before,observe(*w.graph_view(fitch[0],err)->memory)));for(unsigned i=0;i<4;++i){CHECK(independent(*w.graph_view(inputs[i],err),2718,12+i,4,report.jobs[i],*w.graph_view(outputs[i],err)));REQUIRE(w.drop_graph(outputs[i],err));}
    rejected(w,memory,"out",nullptr,1);rejected(w,memory,"out",inputs,0);rejected(w,memory,"out",inputs,5);rejected(w,memory,"out",inputs,1,12,0);rejected(w,memory,"out",inputs,1,12,9);CHECK(rejected(w,memory,"out",inputs,2,__UINT64_MAX__)==errc::overflow);
    const char* names[]{nullptr,"","bad-name"};for(auto name:names)rejected(w,memory,name,inputs,1);char too_long[63]{};memset(too_long,'p',62);rejected(w,memory,too_long,inputs,1);
    const larch3::object_handle invalid[]{parent,merged,other,stale,{}, {99,1,&w},{tree.slot,tree.generation+1,&w}};for(auto handle:invalid)rejected(w,memory,"out",&handle,1);
    larch3::object_handle occupied{};REQUIRE(w.sample("taken_2",parent,1979,12,occupied,err));rejected(w,memory,"taken",inputs,4);REQUIRE(w.drop_graph(occupied,err));
    sentinels(outputs);REQUIRE(w.spr_trees("single",inputs,1,2718,__UINT64_MAX__,1,outputs,report,err));success_report(w,outputs,report,1,workers);CHECK(report.jobs[0].id==__UINT64_MAX__&&outputs[1].slot==91&&outputs[2].generation==702&&outputs[3].owner==nullptr&&independent(*w.graph_view(tree,err),2718,__UINT64_MAX__,1,report.jobs[0],*w.graph_view(outputs[0],err)));
    const auto old=outputs[0];REQUIRE(w.drop_graph(old,err));REQUIRE(w.spr_trees("single",inputs,1,2718,12,1,outputs,report,err));CHECK(outputs[0].slot==old.slot&&outputs[0].generation>old.generation&&!w.graph_view(old,err));REQUIRE(w.drop_graph(outputs[0],err));
    char longest[62]{};memset(longest,'x',61);REQUIRE(w.spr_trees(longest,inputs,4,2718,__UINT64_MAX__-3,1,outputs,report,err));for(unsigned i=0;i<4;++i){char name[64]{};memcpy(name,longest,61);name[61]='_';name[62]=char('0'+i);larch3::object_handle found{};REQUIRE(w.lookup(name,found,err));CHECK(same_handle(found,outputs[i])&&report.jobs[i].id==__UINT64_MAX__-3+i);REQUIRE(w.drop_graph(outputs[i],err));}
    // An unsuffixed graph name is allowed: a prefix is not an owner.
    larch3::object_handle prefix{};REQUIRE(w.sample("recipe",parent,1979,12,prefix,err));REQUIRE(w.spr_trees("recipe",inputs,1,2718,12,1,outputs,report,err));CHECK(w.graph_view(prefix,err));REQUIRE(w.drop_graph(outputs[0],err));
    while(w.object_count()<13){char name[32]{};snprintf(name,sizeof(name),"extra_%llu",(unsigned long long)w.object_count());larch3::object_handle h{};REQUIRE(w.sample(name,parent,1979,12,h,err));}rejected(w,memory,"full",inputs,4);REQUIRE(w.spr_trees("full",inputs,3,2718,12,1,outputs,report,err));CHECK(w.object_count()==16&&report.published==3);rejected(w,memory,"no_slot",inputs,1);
    w.clear();foreign.clear();CHECK(memory.current()==0&&foreign_memory.current()==0);
  }
}
void ineligible(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},outputs[4]{};REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));const auto current=memory.current(),reserved=w.reserved_bytes();const auto stamp=observe(*w.graph_view(tree,err));const larch3::object_handle inputs[1]{tree};larch3::resident_spr_report report{};sentinels(outputs);
    CHECK(!w.spr_trees("invalid",inputs,1,2718,12,1,outputs,report,err)&&untouched(outputs)&&report.published==0&&!report.search.started&&!report.jobs[0].initialized&&report.jobs[0].problem!=errc::none&&report.controller.current_bytes==0&&report.jobs[0].working_budget.current_bytes==0&&report.jobs[0].output_budget.current_bytes==0&&memory.current()==current&&w.reserved_bytes()==reserved&&unchanged(stamp,*w.graph_view(tree,err)));w.clear();CHECK(memory.current()==0);}
}
void exhaustion(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);o.attempts=1;error err{};
  {larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},outputs[4]{};REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));const larch3::object_handle inputs[4]{tree,tree,tree,tree};const auto current=memory.current(),reserved=w.reserved_bytes();const auto stamp=observe(*w.graph_view(tree,err));larch3::resident_spr_report report{};sentinels(outputs);
    CHECK(!w.spr_trees("mixed",inputs,4,2718,12,1,outputs,report,err)&&untouched(outputs)&&report.published==0&&report.search.started&&report.search.succeeded==1&&report.search.failed==3&&report.search.cancelled==0&&!report.publication.started&&report.controller.current_bytes==0);
    for(unsigned i=0;i<4;++i){const auto& j=report.jobs[i];auto state=key(2718,12+i);const auto src=draw(state)%6,dst=draw(state)%6;CHECK(j.initialized&&j.initial_rng_state==key(2718,12+i)&&j.final_rng_state==state&&j.trials[0].state_before==j.initial_rng_state&&j.trials[0].state_after==state&&j.trials[0].attempts==1&&j.working_budget.current_bytes==0&&j.output_budget.current_bytes==0);
      if(i==1)CHECK(j.search_status==sampling_job_status::succeeded&&j.completed_trials==1&&j.query_count==2&&j.ties==1&&j.exhausted==0&&((src==3&&(dst==4||dst==5))||((src==4||src==5)&&dst==3)));
      else CHECK(j.search_status==sampling_job_status::failed&&j.completed_trials==0&&j.query_count==1&&j.exhausted==1&&j.trials[0].invalid_proposals==1&&j.problem==errc::unsupported);char name[16]{};snprintf(name,sizeof(name),"mixed_%u",i);larch3::object_handle absent{};CHECK(!w.lookup(name,absent,err));}
    CHECK(memory.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==2&&unchanged(stamp,*w.graph_view(tree,err))&&w.load_count()==1&&w.inspection_count()==0);
    REQUIRE(w.spr_trees("mixed",inputs,1,2718,13,1,outputs,report,err));success_report(w,outputs,report,1,workers);CHECK(independent(*w.graph_view(tree,err),2718,13,1,report.jobs[0],*w.graph_view(outputs[0],err)));w.clear();CHECK(memory.current()==0);}
}
void publication_discard(const char* path,const char* bigger_path,storage_backend backing,uint32_t workers){
  memory_budget reference_memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};graph parents[2]{},sources[2]{};uint64_t search_peak[2]{},whole_peak[2]{};
  const char* paths[2]{path,bigger_path};for(unsigned i=0;i<2;++i){REQUIRE(read_source(paths[i],parents[i],reference_memory,o,err));memory_budget setup{uint64_t{8}<<20};tree_sampler sampler{};REQUIRE(sampler.initialize(parents[i],frozen_options(setup,parents[i],o),err));sampling_metrics sm{};auto options=frozen_options(reference_memory,parents[i],o);REQUIRE(sampler.sample(1979,12,sources[i],options,sm,err));}
  for(unsigned i=0;i<2;++i){memory_budget work{o.working_bytes},output{o.output_bytes};working_tree tree{};REQUIRE(tree.initialize(sources[i],frozen_options(work,sources[i],o),err,{.additional_node_slots=8}));retained_spr_trial trials[8]{};retained_spr_job search{.id=i?uint64_t{14}:uint64_t{12},.working=&tree,.memory=&output,.options=options_for(output,o),.algorithm=algorithm(o),.operation={.trials=8,.seed=2718,.attempts=1000},.leaf_access=working_fitch_leaf_access::stream,.trials=trials,.trial_capacity=8};REQUIRE(run_retained_spr(search));search_peak[i]=output.peak();graph projection{},assigned{};working_fitch_job publish{.id=search.id,.input=&tree,.memory=&output,.options=options_for(output,o),.algorithm=algorithm(o),.mode=working_fitch_mode::compact_snapshot,.projection=&projection,.output=&assigned};REQUIRE(run_working_fitch(publish));whole_peak[i]=output.peak();}
  printf("resident_spr_publication backing=%s workers=%u small_search=%llu small_whole=%llu big_search=%llu big_whole=%llu\n",backing==storage_backend::chain?"chain":"cdra",workers,(unsigned long long)search_peak[0],(unsigned long long)whole_peak[0],(unsigned long long)search_peak[1],(unsigned long long)whole_peak[1]);
  REQUIRE(whole_peak[0]>=search_peak[1]&&whole_peak[0]>search_peak[0]&&whole_peak[1]>whole_peak[0]);o.output_bytes=whole_peak[0];memory_budget memory{uint64_t{64}<<20};
  {larch3::workspace w{memory,o};larch3::object_handle parent{},small{},big_parent{},big{},outputs[4]{};REQUIRE(w.load("parent",path,parent,err)&&w.sample("small",parent,1979,12,small,err)&&w.load("big_parent",bigger_path,big_parent,err)&&w.sample("big",big_parent,1979,12,big,err));const larch3::object_handle input[4]{small,small,big,small};const auto current=memory.current(),reserved=w.reserved_bytes();const auto s=observe(*w.graph_view(small,err)),b=observe(*w.graph_view(big,err));sentinels(outputs);larch3::resident_spr_report report{};
    CHECK(!w.spr_trees("late",input,4,2718,12,8,outputs,report,err)&&untouched(outputs)&&report.published==0&&report.search.succeeded==4&&report.search.failed==0&&report.publication.started&&report.publication.succeeded==3&&report.publication.failed==1&&report.controller.current_bytes==0);
    for(unsigned i=0;i<4;++i){const auto& j=report.jobs[i];CHECK(j.search_status==sampling_job_status::succeeded&&j.completed_trials==8&&j.working_budget.current_bytes==0&&j.output_budget.current_bytes==0&&j.publication_status==(i==2?sampling_job_status::failed:sampling_job_status::succeeded));if(i!=2)CHECK(j.validation.nodes==6&&j.validation.score==0&&j.reassignment.dp_passes==2&&j.output_budget.peak_bytes>0);char name[16]{};snprintf(name,sizeof(name),"late_%u",i);larch3::object_handle absent{};CHECK(!w.lookup(name,absent,err));}
    CHECK(memory.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==4&&unchanged(s,*w.graph_view(small,err))&&unchanged(b,*w.graph_view(big,err)));w.clear();CHECK(memory.current()==0);}
}
void limits(const char* path,const char* poly_path,storage_backend backing,uint32_t workers){
  for(unsigned mode=0;mode<12;++mode){memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
    if(mode<2)o.aggregate_bytes=memory.limit()+o.controller_bytes+o.working_bytes+o.output_bytes-uint64_t(mode==1);
    if(mode==2){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.controller_bytes-o.working_bytes;}
    if(mode==3){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.controller_bytes-o.working_bytes+1;}
    if(mode==4){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__/2+1;}
    if(mode==5)o.output_bytes=1;if(mode==6)o.controller_bytes=1;if(mode==7)o.working_bytes=1;if(mode==8)o.max_search_nodes=5;if(mode==9)o.max_search_leaves=2;if(mode==10)o.max_nodes=6;if(mode==11)o.max_edges=5;
    {larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},outputs[4]{};REQUIRE(w.load("parent",mode>=10?poly_path:path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));const larch3::object_handle inputs[4]{tree,tree,tree,tree};larch3::resident_spr_report report{};
      if(mode==1||mode==3||mode==4)CHECK(rejected(w,memory,"out",inputs,mode==4?4:1)==(mode==1?errc::resource_limit:errc::overflow));
      else if(mode==8||mode==9)CHECK(rejected(w,memory,"out",inputs,1)==errc::resource_limit);
      else if(mode>=5){const auto current=memory.current(),reserved=w.reserved_bytes();sentinels(outputs);CHECK(!w.spr_trees("out",inputs,4,2718,12,1,outputs,report,err)&&untouched(outputs)&&report.published==0&&report.controller.current_bytes==0&&memory.current()==current&&w.reserved_bytes()==reserved);for(const auto& j:report.jobs)CHECK(j.working_budget.current_bytes==0&&j.output_budget.current_bytes==0);if(mode==5||mode>=10)CHECK(report.search.started&&report.search.failed==4);}
      else {sentinels(outputs);REQUIRE(w.spr_trees("out",inputs,1,2718,12,1,outputs,report,err));success_report(w,outputs,report,1,workers);CHECK(report.reserved_bytes==o.aggregate_bytes&&outputs[1].slot==91&&outputs[2].generation==702&&outputs[3].owner==nullptr);rejected(w,memory,"held",inputs,1);const auto old=outputs[0];const auto owned=w.owned_bytes(),private_bytes=w.graph_view(old,err)->memory->current(),main_before=memory.current();REQUIRE(w.drop_graph(old,err));CHECK(w.owned_bytes()<owned-private_bytes&&memory.current()<main_before&&w.reserved_bytes()==memory.limit());REQUIRE(w.spr_trees("out",inputs,1,2718,12,1,outputs,report,err));CHECK(outputs[0].slot==old.slot&&outputs[0].generation>old.generation&&!w.graph_view(old,err));}
      w.clear();CHECK(memory.current()==0);}
  }
}
bool same_working(const working_tree& a,const working_tree& b){
  if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()!=b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);for(;;){genome_entry u{},v{};const auto ah=a.source()->genome_storage.next(ac,u),bh=b.source()->genome_storage.next(bc,v);if(ah!=bh)return false;if(!ah)break;if(u.position!=v.position||u.base!=v.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}return true;
}
void retained(const char* path,const char* large_path,storage_backend backing,uint32_t workers,larch3::run_phase phase){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},saved_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);if(phase==larch3::run_phase::failed)o.max_node_site_work=30;error err{};graph reference{},sample{},saved{},source_reference{},source_control{};REQUIRE(read_source(large_path,reference,reference_memory,o,err)&&read_source(path,source_reference,reference_memory,o,err));
  {memory_budget setup{uint64_t{8}<<20};tree_sampler sampler[2]{};REQUIRE(sampler[0].initialize(reference,frozen_options(setup,reference,o),err)&&sampler[1].initialize(source_reference,frozen_options(setup,source_reference,o),err));sampling_metrics metrics{};auto options=frozen_options(sample_memory,reference,o);REQUIRE(sampler[0].sample(1979,12,sample,options,metrics,err));auto options2=frozen_options(sample_memory,source_reference,o);REQUIRE(sampler[1].sample(1979,12,source_control,options2,metrics,err));}
  {larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},source_parent{},source{},saved_handle{};larch3::run_handle run{};REQUIRE(w.load("parent",large_path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.load("source_parent",path,source_parent,err)&&w.sample("source",source_parent,1979,12,source,err)&&w.begin_run("reserved_0",tree,larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;REQUIRE(direct.initialize(sample,d,err));if(phase==larch3::run_phase::failed){CHECK(!w.advance(run,err));CHECK(!direct.run_wave(err));}else if(phase!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(phase==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(phase==larch3::run_phase::finalized)REQUIRE(w.finish("saved",run,saved_handle,err)&&direct.snapshot_merged(saved,options_for(saved_memory,o),err));}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==phase);const auto* resident=w.search_view(run,err);REQUIRE(resident);const graph* views[8]{};anchored_budget_observation private_before[12]{};for(unsigned i=0;i<4;++i){views[i]=resident->projection(i);views[4+i]=resident->output(i);for(unsigned p=0;p<3;++p)private_before[i*3+p]=resident->graph_budget(i,p);}
    const auto controller_before=observe(*resident->atlas()->memory());const auto merge_before=resident->metrics().merge_budget;const larch3::object_handle sources[4]{parent,tree,source_parent,source};graph_stamp stamps[4]{};for(unsigned i=0;i<4;++i)stamps[i]=observe(*w.graph_view(sources[i],err));const larch3::object_handle inputs[4]{source,source,source,source};rejected(w,memory,"reserved",inputs,4);
    larch3::object_handle outputs[4]{};larch3::resident_spr_report report{};REQUIRE(w.spr_trees("new",inputs,4,2718,12,1,outputs,report,err));success_report(w,outputs,report,4,workers);for(unsigned i=0;i<4;++i)CHECK(independent(source_control,2718,12+i,1,report.jobs[i],*w.graph_view(outputs[i],err)));
    CHECK(w.search_view(run,err)==resident&&larch3_test::same_session(*resident,direct)&&same_charge(controller_before,observe(*resident->atlas()->memory()))&&same_charge(merge_before,resident->metrics().merge_budget));for(unsigned i=0;i<4;++i)CHECK(unchanged(stamps[i],*w.graph_view(sources[i],err)));
    CHECK(larch3_test::same_graph(*w.graph_view(parent,err),reference)&&larch3_test::same_graph(*w.graph_view(tree,err),sample)&&larch3_test::same_graph(*w.graph_view(source_parent,err),source_reference)&&larch3_test::same_graph(*w.graph_view(source,err),source_control)&&w.load_count()==2&&w.inspection_count()==0);
    for(unsigned i=0;i<4;++i){CHECK(resident->projection(i)==views[i]&&resident->output(i)==views[4+i]&&larch3_test::same_graph(*views[i],*direct.projection(i))&&larch3_test::same_graph(*views[4+i],*direct.output(i))&&same_working(*resident->working(i),*direct.working(i)));for(unsigned p=0;p<3;++p)CHECK(same_charge(private_before[i*3+p],resident->graph_budget(i,p)));}if(saved_handle.owner)CHECK(larch3_test::same_graph(*w.graph_view(saved_handle,err),saved));REQUIRE(w.retire_run(run,err));w.clear();CHECK(memory.current()==0);
  }CHECK(control.current()==0);
}
void stopped(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},outputs[4]{};REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&stop.request_stop());const larch3::object_handle inputs[4]{tree,tree,tree,tree};const auto before=observe(memory);const auto reserved=w.reserved_bytes();sentinels(outputs);larch3::resident_spr_report report{};
    CHECK(!w.spr_trees("out",inputs,4,2718,12,1,outputs,report,err)&&untouched(outputs)&&report.cancelled&&report.published==0&&!report.search.started&&!report.publication.started&&report.controller.current_bytes==0&&same_charge(before,observe(memory))&&w.reserved_bytes()==reserved&&w.object_count()==2&&w.load_count()==1&&w.inspection_count()==0);w.clear();CHECK(memory.current()==0&&stop.stop_requested());}
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-resident-spr-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char paths[7][160]{};for(unsigned i=0;i<7;++i)snprintf(paths[i],sizeof(paths[i]),"%s/input-%u.pb",directory,i);
  {memory_budget memory{uint64_t{96}<<20};error err{};graph choice{},nonzero{},poly{},unary{},duplicate{},large{},balanced{};bool okay=choice_fixture(choice,{.memory=&memory},err)&&scored_spr_test::scored_fixture(nonzero,{.memory=&memory},err)&&polytomy_fixture(poly,{.memory=&memory},err)&&unary_fixture(unary,{.memory=&memory},err)&&fitch_test::fixture(duplicate,{.memory=&memory},err)&&larch3_test::fixture(large,{.memory=&memory},err)&&zero_balanced_fixture(balanced,{.memory=&memory},err);const graph* sources[7]{&choice,&nonzero,&poly,&unary,&duplicate,&large,&balanced};for(unsigned i=0;i<7&&okay;++i)okay=save_native(*sources[i],paths[i],memory,err);if(!okay){fprintf(stderr,"cannot create resident SPR fixtures: %s\n",err.message);for(auto path:paths)unlink(path);rmdir(directory);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){basic(paths[0],paths[1],paths[2],backing,count);kinds_and_preflight(paths[0],backing,count);ineligible(paths[3],backing,count);ineligible(paths[4],backing,count);exhaustion(paths[0],backing,count);publication_discard(paths[0],paths[6],backing,count);limits(paths[0],paths[2],backing,count);for(auto phase:phases)retained(paths[0],paths[5],backing,count,phase);stopped(paths[0],backing,count);}
  for(auto path:paths)unlink(path);rmdir(directory);return failures?1:0;
}
