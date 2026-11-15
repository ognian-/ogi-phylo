#include "fixture.hpp"
namespace t=app388;using namespace ogi_phylo;
namespace {
// These are public option values, not descriptions of a private forest layout.
fitch_options algorithm(unsigned mode,uint64_t tile=3){
 A388(mode<5);auto out=t::algorithm(mode==2?1:mode==3?3:mode==4?2:0,tile);
 out.numeric_source_removal=mode==0||mode==4;
 return out;
}
struct scan {
 radius_spr_collect_report report{};radius_spr_candidate candidate[t::journal_capacity]{};
 radius_spr_rank ranks[radius_spr_rank_capacity]{};uint64_t peak{};bool success{};
 sampling_job_status status{sampling_job_status::pending};error problem{};
};
scan collect_options(const graph& g,const t::model& data,fitch_options alg,uint64_t k=50,bool nonworsening=true,uint64_t cap=t::journal_capacity,uint64_t bytes=64*t::mib,ogi::stop_token stop={},working_fitch_scoring scoring=working_fitch_scoring::affected_ancestors){
 scan out{};memory_budget working{64*t::mib},scratch{bytes};
 {working_tree tree{};error e{};
 // Keep WORK capacity identical when only the logical pair cap changes.
 A388(tree.initialize(g,t::work_options(working,g),e,{t::journal_capacity+50}));
 radius_spr_collect_job job{};job.working=&tree;job.memory=&scratch;job.options.memory=&scratch;
 job.options.root_boundary=tree.boundary();job.algorithm=alg;
 job.operation={.radius=100,.pair_cap=cap,.max_moves=k,.acceptance=nonworsening?radius_spr_collect_acceptance::nonworsening:radius_spr_collect_acceptance::strict_profitable,.scoring=scoring};
 job.candidates=out.candidate;job.candidate_capacity=t::journal_capacity;job.ranks=out.ranks;job.rank_capacity=radius_spr_rank_capacity;
 out.success=run_radius_spr_collect(job,stop);out.status=job.status;out.problem=job.problem;out.report=job.report;
 A388(!tree.trial_pending());t::same_topology(t::from_work(tree,data),data);
 if(!out.success)A388(!out.report.ranked_moves);A388(!scratch.current());out.peak=scratch.peak();
 }A388(!working.current()&&!scratch.current());return out;
}
scan collect(const graph& g,const t::model& data,unsigned mode,uint64_t k=50,bool nonworsening=true,uint64_t cap=t::journal_capacity,uint64_t bytes=64*t::mib,ogi::stop_token stop={}){
 return collect_options(g,data,algorithm(mode),k,nonworsening,cap,bytes,stop);
}
bool less(const radius_spr_rank& a,const radius_spr_rank& b){if(a.score!=b.score)return a.score<b.score;if(a.src!=b.src)return a.src<b.src;if(a.dst!=b.dst)return a.dst<b.dst;return a.candidate_index<b.candidate_index;}
unsigned reference_ranks(const scan& observed,radius_spr_rank (&all)[t::journal_capacity],bool nonworsening){unsigned count{};for(uint64_t n=0;n<observed.report.pairs;++n){const auto& c=observed.candidate[n];if(c.scored&&(nonworsening?c.score<=observed.report.baseline_score:c.score<observed.report.baseline_score))all[count++]={n,c.src,c.dst,c.lca,c.score,c.ua_score};}for(unsigned i=0;i<count;++i){unsigned best=i;for(unsigned j=i+1;j<count;++j)if(less(all[j],all[best]))best=j;const auto old=all[i];all[i]=all[best];all[best]=old;}return count;}
void same_rank(const radius_spr_rank& a,const radius_spr_rank& b){A388(a.candidate_index==b.candidate_index&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&a.score==b.score&&a.ua_score==b.ua_score);}
void rank_oracle(const scan& s,uint64_t k,bool nonworsening){radius_spr_rank ordered[t::journal_capacity]{};const auto count=reference_ranks(s,ordered,nonworsening);A388(s.report.ranked_moves==(count<k?count:k));for(uint64_t n=0;n<s.report.ranked_moves;++n)same_rank(s.ranks[n],ordered[n]);}
void same_science(const scan& a,const scan& b){A388(a.success&&b.success&&a.report.complete&&b.report.complete);A388(a.report.baseline_score==b.report.baseline_score&&a.report.baseline_ua_score==b.report.baseline_ua_score&&a.report.pairs==b.report.pairs&&a.report.invalid_pairs==b.report.invalid_pairs&&a.report.scored_pairs==b.report.scored_pairs&&a.report.profitable_pairs==b.report.profitable_pairs&&a.report.ties==b.report.ties&&a.report.worse==b.report.worse&&a.report.ranked_moves==b.report.ranked_moves);for(uint64_t n=0;n<a.report.pairs;++n){const auto& x=a.candidate[n];const auto& y=b.candidate[n];A388(x.src==y.src&&x.dst==y.dst&&x.lca==y.lca&&x.attempted==y.attempted&&x.valid==y.valid&&x.scored==y.scored&&x.problem==y.problem);if(x.scored)A388(x.score==y.score&&x.ua_score==y.ua_score);}for(uint64_t n=0;n<a.report.ranked_moves;++n)same_rank(a.ranks[n],b.ranks[n]);}
void same_journal(const scan& a,const scan& b){A388(a.success&&b.success&&a.report.complete&&b.report.complete&&a.report.baseline_score==b.report.baseline_score&&a.report.baseline_ua_score==b.report.baseline_ua_score&&a.report.pairs==b.report.pairs&&a.report.invalid_pairs==b.report.invalid_pairs&&a.report.scored_pairs==b.report.scored_pairs);for(uint64_t n=0;n<a.report.pairs;++n){const auto& x=a.candidate[n];const auto& y=b.candidate[n];A388(x.src==y.src&&x.dst==y.dst&&x.lca==y.lca&&x.attempted==y.attempted&&x.valid==y.valid&&x.scored==y.scored);if(x.scored)A388(x.score==y.score&&x.ua_score==y.ua_score);}}
void follow_public_move(const t::model& current,const spr_result& edit,t::model& next){A388(edit.src<current.count&&edit.dst<current.count);const auto parent=current.node[edit.src].parent;A388(parent>=0&&edit.old_parent==uint64_t(parent)&&edit.old_destination_parent==uint64_t(current.node[edit.dst].parent));A388(edit.suppressed==(parent!=int(current.ua)&&current.node[unsigned(parent)].degree==2));A388(t::regraft(current,edit.src,edit.dst,next));const auto local=current.count;A388(edit.new_parent>=local&&edit.new_parent<t::max_nodes);if(edit.new_parent!=local){const auto value=next.node[local];next.node[local]={};next.node[edit.new_parent]=value;next.count=unsigned(edit.new_parent+1);for(unsigned n=0;n<next.count;++n)if(next.node[n].active){if(next.node[n].parent==int(local))next.node[n].parent=int(edit.new_parent);for(unsigned c=0;c<next.node[n].degree;++c)if(next.node[n].child[c]==int(local))next.node[n].child[c]=int(edit.new_parent);}}}
struct step_tuple {uint64_t value[9]{};};
void reconstruct_steps(const t::model& initial,const radius_spr_walk_step (&steps)[3],t::model& endpoint,step_tuple (&tuple)[3]){t::model current=initial;for(unsigned n=0;n<3;++n){const auto& step=steps[n];const auto before=t::score(current);A388(step.completed&&step.selected&&step.committed&&step.scan.complete&&step.scan.baseline_score==before.total&&step.scan.baseline_ua_score==before.ua);A388(step.move.src==step.src&&step.move.dst==step.dst&&step.lca==t::lca(current,step.src,step.dst));t::model next{};follow_public_move(current,step.move,next);const auto chosen=t::score(next);A388(chosen.total==step.chosen_score&&chosen.ua==step.chosen_ua_score&&chosen.total<=before.total);tuple[n]={{step.src,step.dst,step.lca,step.chosen_ordinal,step.chosen_index,before.total,before.ua,chosen.total,chosen.ua}};current=next;}endpoint=current;}
void candidate_oracle(const graph& g,const t::model& base,const scan& s,bool& scalar_case){
 const auto baseline=t::score(base);A388(s.success&&s.report.complete&&s.report.baseline_scored&&s.report.baseline_score==baseline.total&&s.report.baseline_ua_score==baseline.ua&&s.report.pairs<=t::journal_capacity);memory_budget working{64*t::mib},scratch{64*t::mib};
 {working_tree tree{};error e{};A388(tree.initialize(g,t::work_options(working,g),e,{2}));t::trace before{};t::score(base,&before);
  for(uint64_t n=0;n<s.report.pairs;++n){const auto& c=s.candidate[n];A388(c.lca==t::lca(base,c.src,c.dst));t::model expected{};const bool valid=t::regraft(base,c.src,c.dst,expected);A388(c.valid==valid&&c.scored==valid);spr_result edit{};spr_trial_token token{};const bool applied=tree.begin_trial(c.src,c.dst,edit,token,e);A388(applied==valid);if(!valid){A388(!tree.trial_pending());continue;}t::trace after{};const auto truth=t::score(expected,&after);A388(c.score==truth.total&&c.ua_score==truth.ua);const auto actual=t::from_work(tree,base);t::same_topology(expected,actual);working_fitch_metrics control{};A388(score_working_tree(tree,scratch,t::algorithm(3),control,e)&&control.score==truth.total&&control.ua_score==truth.ua&&!scratch.current());
   for(unsigned a=1;a<base.count;++a)if(base.node[a].active)for(unsigned b=1;b<expected.count;++b)if(expected.node[b].active&&t::members(base,int(a))==t::members(expected,int(b)))for(unsigned p=0;p<base.sites;++p)scalar_case|=before.mask[a][p]==after.mask[b][p]&&before.local[a][p]!=after.local[b][p];
   const auto copied=token;A388(tree.rollback_scratch_trial(token,e)&&!tree.trial_pending());const auto restored=t::from_work(tree,base);t::same_topology(base,restored);A388(!tree.rollback_trial(copied,e)&&!tree.trial_pending());t::same_topology(base,t::from_work(tree,base));
  }
 }A388(!working.current()&&!scratch.current());
}
void numeric_zero(const working_fitch_index_metrics& m){
 A388(!m.numeric_source_builds&&!m.numeric_source_completed&&!m.numeric_source_hits&&!m.numeric_source_work);
 A388(!m.numeric_source_node_site_cells&&!m.numeric_source_edge_site_cells&&!m.numeric_source_lookups);
 A388(!m.numeric_source_rows&&!m.numeric_source_record_writes&&!m.numeric_source_peak_records);
 A388(!m.numeric_source_map_initializations&&!m.numeric_source_copy_bytes&&!m.numeric_source_payload_bytes&&!m.numeric_source_workspace_bytes&&!m.numeric_source_prepare_ns);
}
void numeric_ready(const scan& s){
 const auto& m=s.report.index;A388(s.success&&s.report.complete&&s.report.baseline_scored);
 A388(m.numeric_source_builds&&m.numeric_source_completed==m.numeric_source_builds&&m.numeric_source_work);
 A388(m.numeric_source_workspace_bytes>=m.numeric_source_payload_bytes);
}
void terminal(const scan& s,errc code){
 A388(!s.success&&s.status==sampling_job_status::failed&&s.problem.code==code&&s.problem.message&&*s.problem.message);
 A388(!s.report.complete&&!s.report.ranked_moves);
}
struct coverage {bool scalar{},suppression{},root_suppression{},bridge{},ancestor{},detached_inside{};};
void geometry(const t::model& m,const scan& s,coverage& covered){
 t::trace before{};t::score(m,&before);
 for(uint64_t n=0;n<s.report.pairs;++n){const auto& c=s.candidate[n];if(!c.scored)continue;
  const auto parent=m.node[c.src].parent;A388(parent>=0);
  const bool suppress=unsigned(parent)!=m.ua&&m.node[unsigned(parent)].degree==2;
  covered.suppression|=suppress;
  covered.root_suppression|=suppress&&m.node[unsigned(parent)].parent==int(m.ua);
  covered.ancestor|=t::descendant(m,int(c.dst),parent);
  if(suppress)for(unsigned q=0;q<2;++q){const auto sibling=m.node[unsigned(parent)].child[q];if(sibling!=int(c.src)&&sibling!=int(c.dst))covered.bridge|=t::descendant(m,sibling,int(c.dst));}
  if(m.node[c.src].degree)for(unsigned p=0;p<m.sites;++p)covered.detached_inside|=before.local[c.src][p]>0;
 }
}
t::model defaults_case(){
 auto out=t::small(2);
 for(unsigned p=0;p<out.sites;++p)for(unsigned l=0;l<out.leaves;++l)
  out.state[l][p]=l==(p*5)%out.leaves?uint8_t((out.reference[p]+1)%4):out.reference[p];
 A388(t::score(out).total==out.sites&&!t::score(out).ua);return out;
}
void differential(){
 coverage covered{};
 for(unsigned kind=0;kind<5;++kind){const auto data=kind==4?defaults_case():t::small(kind);memory_budget source{64*t::mib};
  {graph input{};t::build_graph(input,source,data);const auto held=source.current();scan result[5]{};
   for(unsigned mode=0;mode<5;++mode){result[mode]=collect(input,data,mode);A388(result[mode].success&&result[mode].report.complete);rank_oracle(result[mode],50,true);
    if(mode)same_science(result[0],result[mode]);
    if(mode==0||mode==4)numeric_ready(result[mode]);else numeric_zero(result[mode].report.index);
    if(mode==0||mode==1||mode==2)A388(result[mode].report.index.direct_sparse_build&&!result[mode].report.index.baseline_mask_bytes);
    if(mode==4)A388(!result[mode].report.index.direct_sparse_build&&result[mode].report.index.baseline_mask_bytes);
   }
   candidate_oracle(input,data,result[0],covered.scalar);geometry(data,result[0],covered);
   if(kind==2){A388(result[0].report.index.numeric_source_hits&&result[0].report.index.numeric_source_completed>1);
    t::trace masks{};t::score(data,&masks);const auto root=unsigned(data.node[data.ua].child[0]);for(unsigned mask=1;mask<16;++mask)A388(masks.mask[root][mask-1]==mask);
    for(uint64_t k:{uint64_t{1},uint64_t{2}})for(bool ties:{false,true}){const auto narrow=collect(input,data,0,k,ties);same_journal(result[0],narrow);rank_oracle(narrow,k,ties);for(unsigned i=0;i<narrow.report.ranked_moves;++i){radius_spr_rank sorted[t::journal_capacity]{};const auto count=reference_ranks(result[3],sorted,ties);A388(i<count);same_rank(narrow.ranks[i],sorted[i]);}}
   }
   if(kind==4)for(uint64_t n=0;n<result[0].report.pairs;++n)if(result[0].candidate[n].scored)A388(result[0].candidate[n].score==data.sites&&!result[0].candidate[n].ua_score);
   A388(source.current()==held);t::observations(input,data);
   const auto& m=result[0].report.index;
   ::printf("App389 numeric differential fixture=%u pairs=%llu valid=%llu builds=%llu ready=%llu hits=%llu work=%llu rows=%llu cells=%llu peak_records=%llu payload=%llu envelope=%llu score_peak=%llu dense_baseline_peak=%llu\n",kind,(unsigned long long)result[0].report.pairs,(unsigned long long)result[0].report.scored_pairs,(unsigned long long)m.numeric_source_builds,(unsigned long long)m.numeric_source_completed,(unsigned long long)m.numeric_source_hits,(unsigned long long)m.numeric_source_work,(unsigned long long)m.numeric_source_rows,(unsigned long long)m.numeric_source_node_site_cells,(unsigned long long)m.numeric_source_peak_records,(unsigned long long)m.numeric_source_payload_bytes,(unsigned long long)m.numeric_source_workspace_bytes,(unsigned long long)result[0].peak,(unsigned long long)result[4].peak);
  }A388(!source.current());
 }
 A388(covered.scalar&&covered.suppression&&covered.root_suppression&&covered.bridge&&covered.detached_inside);
}
void limits_and_cumulative_sources(){
 const auto data=t::small(2);memory_budget source{64*t::mib};
 {graph input{};t::build_graph(input,source,data);const auto complete=collect(input,data,0);numeric_ready(complete);const auto full_work=complete.report.index.numeric_source_work;
  for(unsigned field=0;field<3;++field)for(uint64_t invalid:{uint64_t{0},UINT64_MAX}){auto alg=algorithm(0);if(!field)alg.numeric_source_records=invalid;else if(field==1)alg.numeric_source_bytes=invalid;else alg.numeric_source_work=invalid;terminal(collect_options(input,data,alg),errc::invalid_graph);}
  {auto alg=algorithm(0);alg.source_removal_reuse=false;terminal(collect_options(input,data,alg),errc::invalid_graph);}
  {auto alg=algorithm(0);alg.trial_scoring=fitch_trial_scoring::dense_control;terminal(collect_options(input,data,alg),errc::invalid_graph);}
  terminal(collect_options(input,data,algorithm(0),50,true,t::journal_capacity,64*t::mib,{},working_fitch_scoring::full_tree),errc::invalid_graph);
  for(unsigned field=0;field<3;++field){auto alg=algorithm(0);if(!field)alg.numeric_source_records=1;else if(field==1)alg.numeric_source_bytes=1;else alg.numeric_source_work=1;const auto denied=collect_options(input,data,alg);terminal(denied,errc::resource_limit);A388(denied.report.index.numeric_source_work<=alg.numeric_source_work);}
  A388(full_work>1&&complete.report.index.numeric_source_completed>1);
  {auto alg=algorithm(0);alg.numeric_source_work=full_work-1;const auto denied=collect_options(input,data,alg);terminal(denied,errc::resource_limit);A388(denied.report.index.numeric_source_work<=alg.numeric_source_work&&denied.report.index.numeric_source_work&&denied.report.index.numeric_source_completed);}
  // Derive a source-boundary prefix from the public complete logical journal.
  // The WORK reservation stays identical: changing cap cannot change map geometry.
  uint64_t boundary=1;while(boundary<complete.report.pairs&&complete.candidate[boundary].src==complete.candidate[0].src)++boundary;
  A388(boundary>1&&boundary<complete.report.pairs);
  const auto first=collect(input,data,0,50,true,boundary);const auto paid=first.report.index.numeric_source_work;
  A388(!first.report.complete&&first.report.baseline_scored&&first.report.index.numeric_source_completed&&paid&&paid<full_work);
  auto alg=algorithm(0);alg.numeric_source_work=paid;
  const auto bounded=collect_options(input,data,alg);terminal(bounded,errc::resource_limit);
  A388(bounded.report.index.numeric_source_work<=paid&&bounded.report.index.numeric_source_completed);
  A388(bounded.report.pairs>=boundary);
  // Independent calls begin new lanes; a failed request does not poison a fresh one.
  same_science(complete,collect(input,data,0));
  ogi::stop_source stop{};stop.request_stop();const auto cancelled=collect(input,data,0,50,true,t::journal_capacity,64*t::mib,stop.get_token());
  A388(!cancelled.success&&!cancelled.report.complete&&!cancelled.report.ranked_moves&&cancelled.report.cancelled);
  const auto no_score=collect(input,data,0,50,true,t::journal_capacity,1);terminal(no_score,errc::resource_limit);
  t::observations(input,data);
  ::printf("App389 cumulative sources complete_work=%llu source_prefix_pairs=%llu source_prefix_work=%llu refused_pairs=%llu refused_work=%llu complete_builds=%llu refused_ready=%llu\n",(unsigned long long)full_work,(unsigned long long)boundary,(unsigned long long)paid,(unsigned long long)bounded.report.pairs,(unsigned long long)bounded.report.index.numeric_source_work,(unsigned long long)complete.report.index.numeric_source_completed,(unsigned long long)bounded.report.index.numeric_source_completed);
 }A388(!source.current());
}
void fixed_boundary_and_zero(){
 auto data=t::small(0);const uint8_t boundary[]{1,2,0,3,1,2,0,3};for(unsigned p=0;p<data.sites;++p)data.boundary[p]=boundary[p];
 memory_budget source{64*t::mib};
 {graph input{};memory_budget temporary{32*t::mib};
  {t::model donor{1,data.sites};donor.finish(1);for(unsigned p=0;p<data.sites;++p){donor.reference[p]=donor.boundary[p]=data.reference[p];donor.state[0][p]=data.boundary[p];}
   graph owner{};t::build_graph(owner,temporary,donor);t::build_graph(input,source,data,{&owner.genome_storage,owner.nodes[1].genome});
  }A388(!temporary.current());const auto reference=collect(input,data,0);bool scalar{};candidate_oracle(input,data,reference,scalar);for(unsigned mode=1;mode<5;++mode)same_science(reference,collect(input,data,mode));t::observations(input,data);
 }A388(!source.current());
 auto flat=t::small(0);for(unsigned l=0;l<flat.leaves;++l)for(unsigned p=0;p<flat.sites;++p)flat.state[l][p]=flat.reference[p];
 {graph input{};t::build_graph(input,source,flat);const auto zero=collect(input,flat,0);A388(zero.success&&zero.report.complete&&zero.report.baseline_scored&&!zero.report.baseline_score&&!zero.report.baseline_ua_score&&!zero.report.profitable_pairs);rank_oracle(zero,50,true);bool scalar{};candidate_oracle(input,flat,zero,scalar);same_science(zero,collect(input,flat,3));}
 A388(!source.current());
}
scan parallel_collect(const graph& g,const t::model& data,unsigned mode,unsigned lanes_count){
 scan out{};memory_budget controller{32*t::mib},w0{64*t::mib},w1{64*t::mib},q0{64*t::mib},q1{64*t::mib};
 {sampling_executor executor{};sampling_batch_options options{.memory=&controller,.workers=2,.aggregate_owned_bytes=uint64_t{1}<<30};error e{};A388(executor.initialize(2,options,e));working_tree work[2]{};radius_spr_parallel_lane lanes[2]{};lanes[0].working=&work[0];lanes[0].working_memory=&w0;lanes[0].memory=&q0;lanes[1].working=&work[1];lanes[1].working_memory=&w1;lanes[1].memory=&q1;radius_spr_parallel_job job{};job.source=&g;job.options.root_boundary={&g.genome_storage,g.nodes[g.root].genome};job.algorithm=algorithm(mode,2);job.operation={100,t::journal_capacity,working_fitch_scoring::affected_ancestors};job.max_moves=50;job.lanes=lanes;job.lane_count=lanes_count;job.candidates=out.candidate;job.candidate_capacity=t::journal_capacity;job.ranks=out.ranks;job.rank_capacity=50;job.trial_history=spr_trial_history::reuse_scratch;sampling_spr_batch_metrics m{};out.success=executor.run_radius_spr_parallel(job,m,e);out.report=job.report.scan;out.peak=q0.peak()+q1.peak();A388(out.success&&job.report.journal_complete&&out.report.complete&&!q0.current()&&!q1.current());for(unsigned l=0;l<lanes_count;++l)if(lanes[l].initialized){A388(!work[l].trial_pending());t::same_topology(t::from_work(work[l],data),data);}executor.stop();}
 A388(!controller.current()&&!w0.current()&&!w1.current()&&!q0.current()&&!q1.current());return out;
}
void disjoint_builds(){for(unsigned kind: {0u,2u,3u}){const auto data=t::small(kind);memory_budget source{64*t::mib};{graph input{};t::build_graph(input,source,data);const auto serial=collect(input,data,0,50,false);for(unsigned mode: {0u,1u,2u,3u,4u})for(unsigned lanes: {1u,2u}){const auto joined=parallel_collect(input,data,mode,lanes);same_science(serial,joined);rank_oracle(joined,50,false);if(mode==0||mode==4)numeric_ready(joined);else numeric_zero(joined.report.index);}}A388(!source.current());}}
void accepted_best(){const auto data=t::small(2);memory_budget source{64*t::mib};{graph input{};t::build_graph(input,source,data);const auto reference=collect(input,data,3,1,false);A388(reference.success&&reference.report.ranked_moves==1);const auto winner=reference.ranks[0];const auto baseline=t::score(data);A388(winner.score<baseline.total);for(unsigned mode=0;mode<5;++mode){memory_budget working{64*t::mib},scratch{64*t::mib},snapshot_budget{64*t::mib},assigned_budget{64*t::mib};{working_tree tree{};error e{};A388(tree.initialize(input,t::work_options(working,input),e,{t::journal_capacity+1}));radius_spr_candidate candidates[t::journal_capacity]{};radius_spr_job job{};job.working=&tree;job.memory=&scratch;job.options.memory=&scratch;job.options.root_boundary=tree.boundary();job.algorithm=algorithm(mode);job.operation={100,t::journal_capacity,working_fitch_scoring::affected_ancestors};job.candidates=candidates;job.candidate_capacity=t::journal_capacity;A388(run_radius_spr(job)&&job.report.complete&&job.report.selected&&job.report.committed&&!tree.trial_pending());A388(job.report.src==winner.src&&job.report.dst==winner.dst&&job.report.best_index==winner.candidate_index&&job.report.score==winner.score&&job.report.ua_score==winner.ua_score);t::model expected{};A388(t::regraft(data,winner.src,winner.dst,expected));t::same_topology(expected,t::from_work(tree,data));if(mode==0||mode==4)A388(job.report.index.numeric_source_completed&&job.report.index.numeric_source_work);else numeric_zero(job.report.index);const auto actual=t::score(t::from_work(tree,data));A388(actual.total==winner.score&&actual.ua==winner.ua_score);{graph projected{},assigned{};A388(tree.snapshot(projected,{.memory=&snapshot_budget},e));tree_fitch fitch{};A388(fitch.initialize(projected,{.memory=&snapshot_budget,.root_boundary={&projected.genome_storage,projected.nodes[projected.root].genome}},e));fitch_metrics generated{};A388(fitch.reassign(assigned,{.memory=&assigned_budget},t::algorithm(3),generated,e));t::observations(assigned,data);const auto fresh=t::score(t::from_graph(assigned,data));A388(fresh.total==winner.score&&fresh.ua==winner.ua_score);fitch_validation_metrics verified{};A388(fitch.verify(assigned,{.memory=&scratch},t::algorithm(3),e,&verified)&&verified.score==fresh.total&&verified.ua_score==fresh.ua);}A388(!snapshot_budget.current()&&!assigned_budget.current()&&!scratch.current());}A388(!working.current());}}A388(!source.current());}
struct walk_result {
 bool success{};error problem{};decltype(radius_spr_walk_job{}.report) report{};
 radius_spr_walk_retained_packet_metrics retained{};radius_spr_walk_step steps[3]{};
 step_tuple tuples[3]{};t::model endpoint{};t::objective objective{};
};
walk_result walk_prefix(const graph& input,const t::model& data,fitch_options alg,uint64_t requested_steps=3,unsigned lane_count=2){
 walk_result out{};memory_budget controller{32*t::mib},main_budget{64*t::mib},main_score{64*t::mib},w0{64*t::mib},w1{64*t::mib},q0{64*t::mib},q1{64*t::mib};
 {sampling_executor executor{};sampling_batch_options options{.memory=&controller,.workers=2,.aggregate_owned_bytes=uint64_t{1}<<30};error e{};
  A388(executor.initialize(2,options,e));working_tree main{};A388(main.initialize(input,t::work_options(main_budget,input),e,{4}));
  working_tree lane_work[2]{};radius_spr_parallel_lane lanes[2]{};
  lanes[0].working=&lane_work[0];lanes[0].working_memory=&w0;lanes[0].memory=&q0;
  lanes[1].working=&lane_work[1];lanes[1].working_memory=&w1;lanes[1].memory=&q1;
  radius_spr_candidate candidates[16]{};radius_spr_rank rank[1]{};radius_spr_ranked_packet_job packet{};
  packet.scan.source=&input;packet.scan.logical_work=&main;const auto initial=t::score(data);
  packet.scan.logical_score=initial.total;packet.scan.logical_ua_score=initial.ua;packet.scan.options.root_boundary=main.boundary();
  packet.scan.algorithm=alg;packet.scan.operation={100,t::journal_capacity,working_fitch_scoring::affected_ancestors};
  packet.scan.max_moves=1;packet.scan.lanes=lanes;packet.scan.lane_count=lane_count;packet.scan.candidates=candidates;
  packet.scan.candidate_capacity=16;packet.scan.ranks=rank;packet.scan.rank_capacity=1;packet.scan.trial_history=spr_trial_history::reuse_scratch;
  radius_spr_walk_job walk{};walk.working=&main;walk.memory=&main_score;walk.options.memory=&main_score;walk.options.root_boundary=main.boundary();
  walk.algorithm=alg;walk.operation={.radius=100,.pair_cap=t::journal_capacity,.max_steps=requested_steps,.move_seed=388};
  walk.candidates=candidates;walk.candidate_capacity=16;walk.steps=out.steps;walk.step_capacity=3;
  walk.scoring=working_fitch_scoring::affected_ancestors;walk.main_history=radius_spr_walk_main_history::commits_only;
  out.success=executor.run_radius_spr_walk_retained_uniform_packets(walk,packet,radius_spr_walk_cache_policy::incremental,out.retained,e);
  out.problem=e;out.report=walk.report;A388(!main.trial_pending()&&walk.report.accepted_steps<=3);
  t::model current=data;
  for(unsigned n=0;n<walk.report.accepted_steps;++n){const auto& step=out.steps[n];const auto before=t::score(current);
   A388(step.completed&&step.selected&&step.committed&&step.scan.complete&&step.scan.baseline_score==before.total&&step.scan.baseline_ua_score==before.ua);
   A388(step.move.src==step.src&&step.move.dst==step.dst&&step.lca==t::lca(current,step.src,step.dst));
   t::model next{};follow_public_move(current,step.move,next);const auto chosen=t::score(next);
   A388(chosen.total==step.chosen_score&&chosen.ua==step.chosen_ua_score&&chosen.total<=before.total);
   out.tuples[n]={{step.src,step.dst,step.lca,step.chosen_ordinal,step.chosen_index,before.total,before.ua,chosen.total,chosen.ua}};current=next;
  }
  out.endpoint=t::from_work(main,data);t::same_topology(current,out.endpoint);out.objective=t::score(out.endpoint);
  if(walk.report.accepted_steps)A388(walk.report.score_known);
  if(walk.report.score_known)A388(out.objective.total==walk.report.score&&out.objective.ua==walk.report.ua_score);
  working_fitch_metrics fresh{};A388(score_working_tree(main,main_score,t::algorithm(3),fresh,e));
  A388(fresh.score==out.objective.total&&fresh.ua_score==out.objective.ua&&!main_score.current());
  A388(!q0.current()&&!q1.current());executor.stop();
 }A388(!controller.current()&&!main_budget.current()&&!main_score.current()&&!w0.current()&&!w1.current()&&!q0.current()&&!q1.current());return out;
}
void promoted_following_query(){
 const auto data=t::small(2);memory_budget source{64*t::mib};
 {graph input{};t::build_graph(input,source,data);walk_result reference{};
  for(unsigned mode=0;mode<5;++mode){const auto actual=walk_prefix(input,data,algorithm(mode,2));
   A388(actual.success&&actual.report.accepted_steps==3&&actual.report.completed_steps==3);
   A388(actual.retained.promotions_completed>=2&&actual.retained.cache_promotions>=2&&actual.retained.cache_reuses&&actual.retained.execution.physical_queries>3);
   if(!mode)reference=actual;else {A388(actual.objective.total==reference.objective.total&&actual.objective.ua==reference.objective.ua&&actual.report.final_rng_state==reference.report.final_rng_state);t::same_topology(reference.endpoint,actual.endpoint);for(unsigned n=0;n<3;++n)for(unsigned f=0;f<9;++f)A388(actual.tuples[n].value[f]==reference.tuples[n].value[f]);}
   ::printf("App389 promotion mode=%u accepted=%llu promotions=%llu following_queries=%llu TOTAL=%llu UA=%llu\n",mode,(unsigned long long)actual.report.accepted_steps,(unsigned long long)actual.retained.promotions_completed,(unsigned long long)actual.retained.execution.physical_queries,(unsigned long long)actual.objective.total,(unsigned long long)actual.objective.ua);
  }
  // A one-lane experiment makes this ceiling belong to exactly ONE persistent
  // numerical lane. Find the adjacent successful/refused caps, never a timing
  // threshold or a payload-derived guessed allocation threshold.
  auto alg=algorithm(0,2);const auto ample=walk_prefix(input,data,alg,3,1);
  A388(ample.success&&ample.report.accepted_steps==3&&ample.retained.promotions_completed>=2);
  uint64_t low=0,high=alg.numeric_source_work;unsigned probes{};
  while(high-low>1){const auto middle=low+(high-low)/2;auto limited=alg;limited.numeric_source_work=middle;
   const auto attempt=walk_prefix(input,data,limited,3,1);++probes;
   if(attempt.success){A388(attempt.report.accepted_steps==3&&attempt.report.final_rng_state==ample.report.final_rng_state);t::same_topology(ample.endpoint,attempt.endpoint);for(unsigned n=0;n<3;++n)for(unsigned f=0;f<9;++f)A388(attempt.tuples[n].value[f]==ample.tuples[n].value[f]);high=middle;}
   else {A388(attempt.problem.code==errc::resource_limit&&attempt.problem.message&&*attempt.problem.message);low=middle;}
  }
  A388(low&&probes<=30);auto limited=alg;limited.numeric_source_work=low;
  const auto stopped=walk_prefix(input,data,limited,3,1);
  A388(!stopped.success&&stopped.problem.code==errc::resource_limit&&stopped.report.accepted_steps>0&&stopped.report.accepted_steps<3&&stopped.retained.promotions_completed);
  // walk_prefix independently reconstructs EVERY accepted move even on failure,
  // checks the actual MAIN endpoint and freshly scores it after query retirement.
  for(unsigned n=0;n<stopped.report.accepted_steps;++n)for(unsigned f=0;f<9;++f)A388(stopped.tuples[n].value[f]==ample.tuples[n].value[f]);
  ::printf("App389 cumulative promotion adjacent_work_caps=%llu/%llu probes=%u retained_commits=%llu actual_promotions=%llu retained_TOTAL=%llu retained_UA=%llu\n",(unsigned long long)low,(unsigned long long)high,probes,(unsigned long long)stopped.report.accepted_steps,(unsigned long long)stopped.retained.promotions_completed,(unsigned long long)stopped.objective.total,(unsigned long long)stopped.objective.ua);
  t::observations(input,data);
 }A388(!source.current());
}
} // namespace
int main(int argc,char**){
 A388(argc==1);t::phase="App389 numeric-source five-control journals and independent four-state";differential();
 t::phase="App389 policy, resource and cumulative-source ceilings";limits_and_cumulative_sources();
 t::phase="App389 fixed external UA owner retired, zero objective";fixed_boundary_and_zero();
 t::phase="App389 disjoint lane differential";disjoint_builds();
 t::phase="App389 actual strict BEST and fresh independently verified assignment";accepted_best();
 t::phase="App389 actual promotion followed by current queries";promoted_following_query();
 ::puts("App389 Original native PASS: numeric is a disconnected query forest; only candidate/whole DP establishes scientific scores");
}
