#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace wr=weighted_radii_test;namespace wt=radius_walk_test;namespace wb=weighted_best_test;namespace rf=weighted_refresh_test;namespace ac=all_collect_test;namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"authored weighted scoring science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
// Literal K4 C/G union and pure Sankoff/partition costs; physical duplicates persist.
fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
wt::model star_tree(){const auto source=star();wt::model m{};m.root=0;m.slots=m.count=m.source_nodes=10;m.edge_slots=9;
  for(uint64_t n=0;n<10;++n){m.active[n]=n;m.nodes[n].active=true;m.nodes[n].kind=n==0?node_kind::ua:n==1?node_kind::inner:node_kind::leaf;
    for(unsigned s=0;s<3;++s)m.nodes[n].bases[s]=source.state[n][s];}
  for(uint64_t e=0;e<source.edges;++e){const auto& a=source.arcs[e];m.edges[e]={a.parent,a.child,a.weight,true};m.nodes[a.parent].children[m.nodes[a.parent].degree++]=a.child;
    m.nodes[a.child].parent=a.parent;m.nodes[a.child].incoming=e;}return m;}
uint64_t partitions(const wt::model& m,wb::partition* out){uint64_t masks[wt::capacity]{},order[wt::capacity]{m.root},size=1,count{};
  for(uint64_t i=0;i<size;++i)for(uint64_t c=0;c<m.nodes[order[i]].degree;++c)order[size++]=m.nodes[order[i]].children[c];
  for(uint64_t i=size;i--;){const auto n=order[i];const auto& node=m.nodes[n];if(node.kind==node_kind::leaf)masks[n]=uint64_t{1}<<(n-2);
    else for(uint64_t c=0;c<node.degree;++c)masks[n]|=masks[node.children[c]];
    if(n==m.root||node.kind!=node_kind::inner)continue;auto& p=out[count++];p.degree=node.degree;
    for(uint64_t c=0;c<node.degree;++c)p.parts[c]=masks[node.children[c]];
    for(uint64_t a=1;a<p.degree;++a)for(uint64_t b=a;b&&p.parts[b]<p.parts[b-1];--b){const auto v=p.parts[b];p.parts[b]=p.parts[b-1];p.parts[b-1]=v;}}
  return count;}
uint64_t novelty(const wt::model& before,const wt::model& after){wb::partition a[16]{},b[16]{};const auto na=partitions(before,a),nb=partitions(after,b);uint64_t novel{};
  for(uint64_t i=0;i<nb;++i){bool found{};for(uint64_t j=0;j<na;++j)found|=wb::equal(b[i],a[j]);novel+=!found;}return novel;}
constexpr uint64_t indices[]{16,23,32,39,48,55},sources[]{4,5,6,7,8,9},destinations[]{5,4,7,6,9,8};
void literals(){const auto m=star_tree();uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(m.score(score,ua,assigned));CHECK(score==6&&!ua);
  wt::pair pairs[wt::pair_capacity]{};size_t count{};REQUIRE(m.enumerate(2,pairs,count));CHECK(count==56);uint64_t candidates{};
  for(uint64_t i=0;i<count;++i){CHECK(pairs[i].valid);if(pairs[i].score>=score)continue;REQUIRE(candidates<6);auto changed=m;changed.apply(pairs[i].src,pairs[i].dst);
    const auto novel=novelty(m,changed);CHECK(i==indices[candidates]&&pairs[i].src==sources[candidates]&&pairs[i].dst==destinations[candidates]&&pairs[i].score==5&&!pairs[i].ua&&novel==2&&
      3*(int64_t(pairs[i].score)-int64_t(score))+int64_t(novel)==-1);++candidates;}
  const auto out=star(2);uint64_t mutations{};for(uint64_t e=0;e<out.edges;++e)for(unsigned s=0;s<3;++s)mutations+=out.state[out.arcs[e].parent][s]!=out.state[out.arcs[e].child][s];
  CHECK(candidates==6&&out.nodes==14&&out.edges==29&&mutations==16);
  const auto fixed=rf::initial();wr::membership prefix{};REQUIRE(prefix.add(fixed.tree));const larch3::weighted_collect_options rejected{.parsimony_coefficient=0,.novelty_coefficient=1,.delta_ceiling=-1};
  for(unsigned s=0;s<2;++s){wb::prediction p{};REQUIRE(wr::predict(fixed.tree,uint64_t{2}<<s,prefix,rejected,p));CHECK(p.pairs==(s?32u:20u)&&p.valid==(s?24u:12u)&&p.evaluated==(s?6u:2u)&&!p.negative);}
  const auto current=ac::prefix(0);uint64_t scores[16]{},worlds{},best=__UINT64_MAX__,optima{};REQUIRE(ac::world_scores(current,0,scores,worlds));
  for(uint64_t i=0;i<worlds;++i)if(scores[i]<best){best=scores[i];optima=1;}else if(scores[i]==best)++optima;
  CHECK(current.nodes==14&&current.count==19&&current.mutations==15&&worlds==3&&best==4&&optima==1);}
struct inventory{larch3::object_handle h[16]{};};
larch3::workspace_options options(){auto o=larch3_test::options(storage_backend::chain,4);o.aggregate_bytes=2048*mib;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,inventory& held,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  if(!w.load("input",path,source,e)||!w.begin_merger("builder",source,h,r,e)||!w.drop_graph(source,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.h[i],e))return false;}return w.object_count()==16;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof saved.metrics)&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof saved.genomes);}
larch3::automatic_round_options policy(int32_t pc,unsigned stages,uint64_t k){larch3::automatic_round_options p{};
  p.sample_seed=1979;p.max_iterations=1;p.patience=4;p.source_bytes=p.initial_tree_bytes=32*mib;p.sampling_policy=minimum_sampling_policy::full_minimum_trees;
  p.selection.switch_after=__UINT64_MAX__;p.selection.selection_seed=1979;p.selection.radius=2;p.selection.pair_cap=64;
  p.radii.max_stages=stages;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;
  auto& s=p.radii.scoring;s.delta_ceiling=-1;s.max_moves=k;s.parsimony_coefficient=pc;s.novelty_coefficient=1;s.query_bytes=16*mib;s.scan_lanes=1;s.evaluation_lanes=4;s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;
  p.explicit_scan_lanes=true;p.explicit_scoring=true;return p;}
bool submit(larch3::command_frontend& f,larch3::workspace& w,const char* command,FILE* output,error& e,uint64_t count=1){larch3::dispatch_result d{};
  if(!f.begin(text(command),e)||f.refine(4,e)!=larch3::parse_status::ready||!f.dispatch(w,output,d,e)){
    fprintf(stderr,"ALL execution command failed %u/%llu %s: %s\n",unsigned(e.code),static_cast<unsigned long long>(e.offset),e.message,command);return false;}CHECK(d.committed_commands==count);return true;}
bool find(FILE* f,const char* tag,uint64_t ordinal,char (&line)[16384]){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=strlen(tag);
  while(fgets(line,sizeof line,f)){if(!strchr(line,'\n'))return false;if(!strncmp(line,tag,n)&&line[n]==' '&&!ordinal--)return true;}return false;}
const char* value(const char* line,const char* key){char wanted[128]{};snprintf(wanted,sizeof wanted," %s=",key);const auto* p=strstr(line,wanted);return p?p+strlen(wanted):nullptr;}
bool number(const char* line,const char* key,uint64_t expected){const auto* p=value(line,key);if(!p||*p<'0'||*p>'9')return false;char* end{};const auto n=strtoull(p,&end,10);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool signed_number(const char* line,const char* key,int64_t expected){const auto* p=value(line,key);if(!p)return false;char* end{};const auto n=strtoll(p,&end,10);
  return n==expected&&end>p&&(!*end||*end==' '||*end=='\n');}
bool unique(const char* line,const char* key){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* p=strstr(line,needle);return p&&!strstr(p+strlen(needle),needle);}
void policy_fields(const char* line,uint64_t pc){CHECK(number(line,"explicit_scan_lanes",1)&&number(line,"scan_lanes",1)&&unique(line,"scan_lanes")&&number(line,"evaluation_lanes",4)&&
  number(line,"evaluation_work_limit_bytes",4*mib)&&number(line,"evaluation_output_limit_bytes",16*mib)&&number(line,"explicit_scoring",1)&&number(line,"parsimony_coefficient",pc)&&
  number(line,"novelty_coefficient",1)&&signed_number(line,"delta_ceiling",-1)&&number(line,"query_limit_bytes",16*mib)&&unique(line,"parsimony_coefficient"));}
void source_free(larch3::workspace& w,larch3::merger_handle h,const inventory& held,larch3::command_frontend* f,const char* directory,const fc::model* model,const ac::projection* projection,error& e){
  for(auto source:held.h)REQUIRE(w.drop_graph(source,e));static unsigned sequence{};char path[600]{},command[2048]{};snprintf(path,sizeof path,"%s/owned%u.pb",directory,sequence++);
  larch3::object_handle owned{},restored{};
  if(f){snprintf(command,sizeof command,"merger_publish(owned,builder);merger_retire(builder);save(owned,\"%s\");load(restored,\"%s\");drop(owned);validate(restored);",path,path);
    REQUIRE(submit(*f,w,command,nullptr,e,6)&&w.lookup("restored",restored,e));}
  else{larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};memory_budget writer{8*mib};native_save_metrics encoded{};
    REQUIRE(w.publish_merger_prepared("owned",h,owned,p,e)&&w.retire_merger(h,retired,e)&&!retired.released.current_bytes&&w.save_graph(owned,path,writer,e,encoded)&&
      w.load("restored",path,restored,e)&&w.drop_graph(owned,e));CHECK(!writer.current()&&encoded.encoded_bytes==encoded.bytes_written);}
  const auto* g=w.graph_view(restored,e);REQUIRE(g);memory_budget scratch{16*mib};CHECK(model?wr::science(*g,*model,scratch,e,'h'):projection&&ac::science(*g,*projection)&&
    validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));CHECK(!scratch.current()&&w.object_count()==1&&!unlink(path));}
void closed(const larch3::resident_merger_auto_rounds_report& r){const auto& d=r.last.last;const auto& c=d.common;CHECK(d.evaluation_complete&&d.captured&&d.partition_prefix&&
  !r.initial_source.current_bytes&&!r.initial_trees[0].current_bytes&&!r.last.refresh_source.current_bytes&&!c.controller.current_bytes&&!c.working[0].current_bytes&&!c.assigned[0].current_bytes&&
  !c.extracted[0].current_bytes&&d.query[0].limit_bytes==16*mib&&d.query[0].allocations&&!d.query[0].current_bytes&&!d.evaluation_waves.working.current_bytes&&
  !d.evaluation_waves.assigned.current_bytes&&!d.parallel.lanes&&!d.parallel.working.owners&&!d.parallel.scoring.owners&&d.evaluation_waves.working.owners==4&&d.evaluation_waves.assigned.owners==4);}
void wave_fields(const char* line,const larch3::resident_parallel_evaluation_report& w){CHECK(number(line,"last_candidate_wave_lanes",w.lanes)&&
  number(line,"last_candidate_wave_reserved_bytes",w.lane_reserved_bytes)&&number(line,"last_candidate_wave_attempted",w.attempted)&&
  number(line,"last_candidate_wave_verified",w.verified)&&number(line,"last_candidate_wave_completed",w.completed)&&number(line,"last_candidate_wave_initialized_lanes",w.initialized_lanes)&&
  number(line,"last_candidate_wave_submitted",w.submitted)&&number(line,"last_candidate_wave_succeeded",w.succeeded)&&number(line,"last_candidate_wave_failed",w.failed)&&
  number(line,"last_candidate_wave_cancelled",w.cancelled)&&number(line,"last_candidate_wave_generated",w.generated)&&number(line,"last_candidate_wave_queries",w.queries)&&
  number(line,"last_candidate_wave_evaluated",w.evaluated)&&number(line,"last_candidate_wave_source_id",w.last_source_id)&&number(line,"last_candidate_wave_stage",w.last_stage)&&
  number(line,"last_candidate_wave_generation",w.last_generation)&&number(line,"last_candidate_wave_count",w.last_count)&&
  number(line,"last_candidate_wave_batch_started",w.last_batch.started)&&number(line,"last_candidate_wave_batch_workers_requested",w.last_batch.workers_requested)&&
  number(line,"last_candidate_wave_batch_workers_used",w.last_batch.workers_used)&&number(line,"last_candidate_wave_batch_submitted",w.last_batch.submitted)&&
  number(line,"last_candidate_wave_batch_succeeded",w.last_batch.succeeded)&&number(line,"last_candidate_wave_batch_failed",0)&&number(line,"last_candidate_wave_batch_cancelled",0)&&
  number(line,"last_candidate_wave_working_owners",w.working.owners)&&number(line,"last_candidate_wave_output_owners",w.assigned.owners)&&
  number(line,"last_candidate_wave_working_limit_bytes",w.working.limit_bytes)&&number(line,"last_candidate_wave_output_limit_bytes",w.assigned.limit_bytes)&&
  number(line,"last_candidate_wave_working_current_bytes",0)&&number(line,"last_candidate_wave_output_current_bytes",0));
  for(uint64_t i=0;i<w.last_count;++i){const auto& r=w.last[i].replay;const auto& t=w.last[i].term;char key[128]{};const auto field=[&](const char* suffix,uint64_t n){snprintf(key,sizeof key,"last_candidate_wave_lane%llu_%s",static_cast<unsigned long long>(i),suffix);return number(line,key,n);};const auto signed_field=[&](const char* suffix,int64_t n){snprintf(key,sizeof key,"last_candidate_wave_lane%llu_%s",static_cast<unsigned long long>(i),suffix);return signed_number(line,key,n);};
    CHECK(field("initialized",1)&&field("eligible",1)&&field("candidate_index",r.selected.candidate_index)&&field("src",r.selected.src)&&field("dst",r.selected.dst)&&field("lca",r.selected.lca)&&
      field("score",r.selected.score)&&field("ua_score",r.selected.ua_score)&&field("begun",1)&&field("rolled_back",1)&&field("status",uint64_t(sampling_job_status::succeeded))&&
      field("attempted",1)&&field("verified",1)&&field("assigned_score",r.assignment.score)&&field("assigned_ua_score",r.assignment.ua_score)&&field("add_attempted",0)&&field("added",0)&&
      field("problem",0)&&field("assignment_problem",0)&&field("term_attempted",1)&&field("term_complete",1)&&field("term_negative",t.negative)&&field("novel_partitions",t.query.novel_partitions)&&signed_field("parsimony_delta",t.parsimony_delta)&&signed_field("cost",t.cost));}
  if(w.last_count<4){char key[128]{};snprintf(key,sizeof key,"last_candidate_wave_lane%llu_initialized",static_cast<unsigned long long>(w.last_count));CHECK(!value(line,key));}}
void native_star(const larch3::resident_merger_auto_rounds_report& n){const auto& d=n.last.last;const auto& c=d.common;const auto& w=d.evaluation_waves;
  CHECK(n.completed&&n.operation.explicit_scoring&&n.operation.radii.scoring.parsimony_coefficient==3&&n.operation.radii.scoring.novelty_coefficient==1&&n.baseline_added==1&&n.alternatives_added==4&&
    n.status.nodes==14&&n.status.edges==29&&n.merge.graphs_added==6&&n.merge.source_nodes==64&&n.merge.source_edges==58&&d.evaluated[0]==6&&d.negative[0]==6&&d.selected_count[0]==4&&
    d.queries==6&&d.evaluation_batches_completed==2&&c.replay_batches_completed==1&&w.generated==6&&w.queries==6&&w.evaluated==6&&w.last_count==2);
  for(unsigned i=0;i<4;++i){const auto& s=d.selected[0][i];CHECK(s.move.candidate_index==indices[i]&&s.move.src==sources[i]&&s.move.dst==destinations[i]&&s.move.score==5&&!s.move.ua_score&&
    s.parsimony_delta==-1&&s.novel_partitions==2&&s.cost==-1);}
  for(unsigned i=0;i<2;++i)CHECK(w.last[i].term.complete&&w.last[i].term.negative&&w.last[i].term.cost==-1&&w.last[i].term.query.novel_partitions==2);
  closed(n);}
void inspect(larch3::workspace& w,larch3::merger_handle h,uint64_t next,error& e){larch3::resident_merger_optimize_status_report s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
  const auto& r=s.state.operation.rounds;const auto& c=r.radii.scoring;const auto& a=s.state.progress;CHECK(s.initialized&&!s.stale&&s.ready&&s.usable&&r.explicit_scoring&&r.explicit_scan_lanes&&
    r.move_policy==larch3::automatic_move_policy::weighted_best&&!c.parsimony_coefficient&&c.novelty_coefficient==1&&c.query_bytes==16*mib&&c.delta_ceiling==-1&&!c.all_scored&&
    c.max_moves==1&&c.scan_lanes==1&&c.evaluation_lanes==4&&c.evaluation_work_bytes==4*mib&&c.evaluation_output_bytes==16*mib&&s.state.operation.total_iterations==2&&
    a.next_iteration==next&&a.terminal==(next==2)&&!a.failed&&a.public_add_attempts==2*next&&a.best_observed_objective==(next==1?5u:4u)&&!a.idle_iterations);}
void star_pair(const char* path,const char* directory){memory_budget typed{64*mib},script{64*mib},parse{16*mib};error e{};larch3::resident_merger_auto_rounds_report native{};const auto expected=star(2);
  {larch3::workspace w{typed,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=typed.current(),reserved=w.reserved_bytes();REQUIRE(w.collect_merger_auto_rounds(h,12,1,policy(3,1,4),native,e));native_star(native);
    CHECK(typed.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,nullptr,directory,&expected,nullptr,e);
  }CHECK(!typed.current());
  {larch3::workspace w{script,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=script.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};FILE* output=tmpfile();REQUIRE(output);
    REQUIRE(submit(f,w,"const unit=1048576;merger_optimize(builder,1900+79,3*4,1,sampling(minimum_uniform,32*unit,32*unit),rounds(1,4,1,8*8,4,execution(2-1,2+2,4*unit,16*unit,scoring(1+2,2-1,(8+8)*unit))));",output,e));
    char line[16384]{};REQUIRE(find(output,"merger_optimize",0,line));policy_fields(line,3);wave_fields(line,native.last.last.evaluation_waves);
    CHECK(number(line,"baseline_added",1)&&number(line,"alternatives_added",4)&&number(line,"cumulative_graphs_added",6)&&number(line,"cumulative_source_nodes",64)&&number(line,"cumulative_source_edges",58)&&
      !value(line,"last_all_profitable_pairs"));REQUIRE(find(output,"merger_optimize_stage",0,line));CHECK(number(line,"evaluated",6)&&number(line,"negative",6)&&number(line,"selected",4)&&number(line,"evaluation_batches",2)&&number(line,"import_batches",1));fclose(output);
    CHECK(script.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,&f,directory,&expected,nullptr,e);
  }CHECK(!script.current()&&!parse.current());}
void native_saved(const larch3::resident_merger_auto_chunk_report& r,uint64_t i){const auto& n=r.work.rounds;const auto& d=n.last.last;const auto& w=d.evaluation_waves;
  CHECK(r.completed&&r.first_iteration==i&&r.run_completed==bool(i)&&n.completed_iterations==1&&n.baseline_added==2&&!n.alternatives_added&&n.public_add_attempts==2&&n.refresh_completed==1&&
    n.iterations[0].start==12+2*i&&n.iterations[0].observed_pre_iteration_objective==(i?4u:5u)&&n.iterations[0].initial_sampled_mutations[0]==(i?4u:5u)&&n.iterations[0].initial_score[0]==4&&
    n.status.nodes==14&&n.status.edges==19&&n.last.source_generation[0]==1&&n.last.last_refresh.complete&&n.last.last_refresh.preparation.minimum_mutations==4&&n.last.last_refresh.rows[0].id==13+2*i&&
    n.last.stages[0].evaluated==2&&n.last.stages[1].evaluated==3&&!n.last.stages[0].selected&&!n.last.stages[1].selected&&d.evaluated[0]==3&&!d.negative[0]&&!d.selected_count[0]&&d.queries==3&&
    d.cost_last[0].complete&&d.cost_last[0].cost==3&&d.cost_last[0].query.novel_partitions==3&&w.generated==5&&w.queries==5&&w.evaluated==5&&w.attempted==2&&w.verified==2&&w.completed==2&&
    w.last_source_id==12+2*i&&w.last_stage==1&&w.last_generation==1&&w.last_count==3&&w.last[0].term.cost==3&&w.last[1].term.cost==2&&w.last[2].term.cost==3&&
    !w.last[0].term.negative&&!w.last[1].term.negative&&!w.last[2].term.negative&&
    n.merge.graphs_added==3+2*i&&n.merge.source_nodes==31+20*i&&n.merge.source_edges==30+18*i);
  CHECK(d.shortlist_applied&&d.shortlist_limit==3&&d.eligible_candidates[0]==6&&d.shortlisted_candidates[0]==3&&
    d.evaluation_last.rank==2&&d.evaluation_last.jobs[0].selected.candidate_index==11);
  constexpr uint64_t last_indices[]{12,10,11};for(unsigned row=0;row<3;++row)CHECK(w.last[row].replay.selected.candidate_index==last_indices[row]);closed(n);}
void progress_fields(const char* line,uint64_t next){policy_fields(line,0);CHECK(number(line,"next_iteration",next)&&number(line,"total_iterations",2)&&number(line,"terminal",next==2)&&
  number(line,"failed",0)&&number(line,"best_objective",next==1?5:4)&&number(line,"idle_iterations",0)&&number(line,"public_add_attempts",2*next)&&!value(line,"last_candidate_wave_lanes"));}
void saved_pair(const char* path,const char* directory){memory_budget typed{64*mib},script{64*mib},parse{16*mib};error e{};larch3::resident_merger_auto_chunk_report native[2]{};const auto expected=ac::prefix(0);
  {larch3::workspace w{typed,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=typed.current(),reserved=w.reserved_bytes();larch3::automatic_run_options p{};p.total_iterations=2;p.rounds=policy(0,2,1);
    for(uint64_t i=0;i<2;++i){if(!i)REQUIRE(w.begin_merger_automatic(h,12,p,native[i],e));else REQUIRE(w.step_merger_automatic(h,1,native[i],e));native_saved(native[i],i);inspect(w,h,i+1,e);}
    CHECK(typed.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));source_free(w,h,held,nullptr,directory,nullptr,&expected,e);
  }CHECK(!typed.current());
  {larch3::workspace w{script,options()};inventory held{};larch3::merger_handle h{};REQUIRE(open(w,path,h,held,e));const auto* source=w.graph_view(held.h[0],e);REQUIRE(source);
    fitch_test::frozen frozen{*source};const auto current=script.current(),reserved=w.reserved_bytes();larch3::command_frontend f{parse};
    for(uint64_t i=0;i<2;++i){FILE* output=tmpfile();REQUIRE(output);const char* command=i?"merger_optimize_step(builder,1);":
        "const unit=1048576;merger_optimize_begin(builder,1979,12,0,sampling(minimum_uniform,32*unit,32*unit),rounds(1+1,4,2,8*8,0,execution(3-2,2+2,4*unit,16*unit,scoring(0,1,(8+8)*unit))));";
      REQUIRE(submit(f,w,command,output,e));char line[16384]{};REQUIRE(find(output,i?"merger_optimize_step":"merger_optimize_begin",0,line));policy_fields(line,0);wave_fields(line,native[i].work.rounds.last.last.evaluation_waves);
      CHECK(number(line,"first_iteration",i)&&number(line,"run_completed",i)&&number(line,"baseline_added",2)&&number(line,"alternatives_added",0)&&number(line,"public_add_attempts",2));
      REQUIRE(find(output,"optimizer_progress",0,line));progress_fields(line,i+1);REQUIRE(find(output,"optimizer_iteration",0,line));CHECK(number(line,"iteration",i)&&number(line,"start",12+2*i)&&number(line,"pre_objective",i?4:5));fclose(output);
      inspect(w,h,i+1,e);const auto allocations=script.allocation_count(),copies=script.tracked_copy_bytes();output=tmpfile();REQUIRE(output&&submit(f,w,"merger_optimize_status(builder);",output,e,0));
      REQUIRE(find(output,"merger_optimize_status",0,line));policy_fields(line,0);CHECK(!value(line,"last_candidate_wave_lanes"));REQUIRE(find(output,"optimizer_progress",0,line));progress_fields(line,i+1);fclose(output);
      CHECK(script.allocation_count()==allocations&&script.tracked_copy_bytes()==copies&&script.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==16&&unchanged(frozen,*source));}
    source_free(w,h,held,&f,directory,nullptr,&expected,e);
  }CHECK(!script.current()&&!parse.current());}
} // namespace
int main(){literals();char directory[]="/tmp/ogi-weighted-scoring-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    const bool emitted=i?ac::ct::emit(g,{.memory=&memory},e):fc::emit(star(),g,{.memory=&memory},e);if(!emitted||!save_native(g,paths[i],writer,e))return 1;}
  star_pair(paths[0],directory);saved_pair(paths[1],directory);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("authored nonnegative scoring preserves literal K4 costs, saved rejection-only refresh and source-free owned payloads");return failures?1:0;}
