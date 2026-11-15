// Independent Original for the actual weighted recipe-selection consumer.
// No producer source, private journal/index, cost helper or sorting API is used.
#include "../app388_original/fixture.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <unistd.h>

namespace app388_weighted {
using namespace app388;
using namespace ogi_phylo::larch3;
constexpr unsigned pair_cap=512, small_cap=256;

template<class T> struct owned {
 T* value{};
 owned(){value=static_cast<T*>(::malloc(sizeof(T)));A388(value);::new(value) T{};}
 ~owned(){value->~T();::free(value);}
 T& operator*(){return *value;}
 T* operator->(){return value;}
 owned(const owned&)=delete;owned& operator=(const owned&)=delete;
};
struct partition {unsigned count{};uint64_t child[max_degree]{};};
inline int integer_order(const void* left,const void* right){const auto a=*static_cast<const uint64_t*>(left),b=*static_cast<const uint64_t*>(right);return a<b?-1:a>b?1:0;}
inline partition child_partition(const model& m,unsigned at){
 partition out{};out.count=m.node[at].degree;A388(out.count>=2&&out.count<=max_degree);
 for(unsigned c=0;c<out.count;++c)out.child[c]=members(m,m.node[at].child[c]);
 ::qsort(out.child,out.count,sizeof(out.child[0]),integer_order);return out;
}
inline bool equal(const partition& a,const partition& b){if(a.count!=b.count)return false;for(unsigned c=0;c<a.count;++c)if(a.child[c]!=b.child[c])return false;return true;}
inline uint64_t novelty(const model& prefix,const model& trial){
 // Partition membership is an unordered list of complete child leaf sets.
 // UA and leaves are excluded; genomes and node IDs do not enter this oracle.
 uint64_t count{};
 for(unsigned n=0;n<trial.count;++n)if(n!=trial.ua&&trial.node[n].active&&trial.node[n].leaf<0){
  const auto query=child_partition(trial,n);bool found{};
  for(unsigned p=0;p<prefix.count&&!found;++p)if(p!=prefix.ua&&prefix.node[p].active&&prefix.node[p].leaf<0)found=equal(query,child_partition(prefix,p));
  count+=!found;
 }
 return count;
}
inline int recipe_order(const void* left,const void* right){
 const auto& a=*static_cast<const resident_weighted_recipe*>(left);const auto& b=*static_cast<const resident_weighted_recipe*>(right);
 if(a.cost!=b.cost)return a.cost<b.cost?-1:1;
 if(a.move.src!=b.move.src)return a.move.src<b.move.src?-1:1;
 if(a.move.dst!=b.move.dst)return a.move.dst<b.move.dst?-1:1;
 return a.move.candidate_index<b.move.candidate_index?-1:a.move.candidate_index>b.move.candidate_index?1:0;
}
struct reference {
 resident_weighted_recipe eligible[pair_cap]{};unsigned count{},scored{},same_cost_pairs{};
 uint64_t baseline{},baseline_ua{},pairs{};
};
inline reference full_reference(const graph& source,const model& data,bool with_novelty){
 phase="weighted independent full candidate reference";
 const auto m=from_graph(source,data);const auto base=score(m);reference out{};out.baseline=base.total;out.baseline_ua=base.ua;
 memory_budget work_budget{16*mib},score_budget{32*mib};working_tree work{};error e{};
 auto options=work_options(work_budget,source);A388(work.initialize(source,options,e,{pair_cap+weighted_move_capacity}));
 radius_spr_candidate candidates[pair_cap]{};radius_spr_rank unused_ranks[weighted_move_capacity]{};
 radius_spr_collect_job job{};job.id=388;job.working=&work;job.memory=&score_budget;job.options=options;job.options.memory=&score_budget;job.algorithm=algorithm(0);
 job.operation={.radius=4,.pair_cap=pair_cap,.max_moves=weighted_move_capacity,.acceptance=radius_spr_collect_acceptance::nonworsening,.scoring=working_fitch_scoring::affected_ancestors};
 job.candidates=candidates;job.candidate_capacity=pair_cap;job.ranks=unused_ranks;job.rank_capacity=weighted_move_capacity;
 A388(run_radius_spr_collect(job));A388(job.report.complete&&!job.report.incomplete&&job.report.pairs<pair_cap);
 A388(job.report.baseline_score==base.total&&job.report.baseline_ua_score==base.ua);out.pairs=job.report.pairs;
 for(uint64_t i=0;i<out.pairs;++i){const auto& actual=candidates[i];A388(actual.attempted);model trial{};
  const bool valid=regraft(m,actual.src,actual.dst,trial);A388(actual.valid==valid);if(!valid){A388(!actual.scored);continue;}
  A388(actual.scored&&actual.lca==lca(m,actual.src,actual.dst));const auto result=score(trial);A388(actual.score==result.total&&actual.ua_score==result.ua);++out.scored;
  A388(result.total<1000000&&base.total<1000000);const auto delta=int64_t(result.total)-int64_t(base.total);
  const auto novel=with_novelty?novelty(m,trial):0;const int64_t cost=with_novelty?-int64_t(novel):delta;
  if((!with_novelty&&delta>0)||cost>=0)continue;
  A388(out.count<pair_cap);auto& row=out.eligible[out.count++];row.move={i,actual.src,actual.dst,lca(m,actual.src,actual.dst),result.total,result.ua};
  row.parsimony_delta=delta;row.cost=cost;row.novel_partitions=novel;
 }
 // A complete sort, not another bounded-insertion implementation. The final
 // ordinal makes equal-cost directed occurrences stable without relying on
 // qsort stability. Native ranked output above is deliberately never read.
 ::qsort(out.eligible,out.count,sizeof(out.eligible[0]),recipe_order);
 for(unsigned i=1;i<out.count;++i)out.same_cost_pairs+=out.eligible[i-1].cost==out.eligible[i].cost;
 A388(out.count>weighted_move_capacity&&out.same_cost_pairs>0);
 same_topology(from_work(work,data),m);return out;
}

// Exact snapshots of public scientific payloads, including every finite-site
// internal genome. Resettable metrics and opaque storage bookkeeping are not
// compared. Copies preserve padding only to detect writes to original bytes.
struct input_snapshot {
 graph_plan plan{};uint64_t root{};bool finalized{};text_ref reference_id{},reference_sequence{};
 node nodes[small_cap]{};edge edges[small_cap]{};mutation mutations[small_cap]{};
 int32_t alleles[small_cap]{};uint8_t strings[4096]{};text_ref samples[small_cap]{},annotations[small_cap]{};
 uint64_t outgoing[small_cap]{},incoming[small_cap]{},topological[small_cap]{};
 uint8_t genomes[small_cap][16]{};unsigned sites{};
 void capture(const graph& g,const model& data){
  plan=g.plan;root=g.root;finalized=g.finalized;reference_id=g.reference_id;reference_sequence=g.reference_sequence;sites=data.sites;
  A388(plan.nodes<small_cap&&plan.edges<small_cap&&plan.mutations<small_cap&&plan.alleles<small_cap&&plan.samples<small_cap&&plan.annotations<small_cap&&plan.strings<4096&&sites<=16);
  for(uint64_t n=0;n<plan.nodes;++n){::memcpy(&nodes[n],&g.nodes[n],sizeof(node));topological[n]=g.topological[n];for(unsigned p=0;p<sites;++p)genomes[n][p]=base_at(g,g.nodes[n].genome,p,data.reference[p]);}
  for(uint64_t n=0;n<plan.edges;++n){::memcpy(&edges[n],&g.edges[n],sizeof(edge));outgoing[n]=g.outgoing[n];incoming[n]=g.incoming[n];}
  for(uint64_t n=0;n<plan.mutations;++n)::memcpy(&mutations[n],&g.mutations[n],sizeof(mutation));
  for(uint64_t n=0;n<plan.alleles;++n)alleles[n]=g.alleles[n];for(uint64_t n=0;n<plan.strings;++n)strings[n]=g.strings[n];
  for(uint64_t n=0;n<plan.samples;++n)::memcpy(&samples[n],&g.samples[n],sizeof(text_ref));for(uint64_t n=0;n<plan.annotations;++n)::memcpy(&annotations[n],&g.annotations[n],sizeof(text_ref));
 }
 void unchanged(const graph& g,const model& data)const{
  A388(g.root==root&&g.finalized==finalized&&::memcmp(&g.plan,&plan,sizeof plan)==0&&::memcmp(&g.reference_id,&reference_id,sizeof reference_id)==0&&::memcmp(&g.reference_sequence,&reference_sequence,sizeof reference_sequence)==0);
  for(uint64_t n=0;n<plan.nodes;++n){A388(::memcmp(&nodes[n],&g.nodes[n],sizeof(node))==0&&topological[n]==g.topological[n]);for(unsigned p=0;p<sites;++p)A388(genomes[n][p]==base_at(g,g.nodes[n].genome,p,data.reference[p]));}
  for(uint64_t n=0;n<plan.edges;++n)A388(::memcmp(&edges[n],&g.edges[n],sizeof(edge))==0&&outgoing[n]==g.outgoing[n]&&incoming[n]==g.incoming[n]);
  for(uint64_t n=0;n<plan.mutations;++n)A388(::memcmp(&mutations[n],&g.mutations[n],sizeof(mutation))==0);
  for(uint64_t n=0;n<plan.alleles;++n)A388(alleles[n]==g.alleles[n]);for(uint64_t n=0;n<plan.strings;++n)A388(strings[n]==g.strings[n]);
  for(uint64_t n=0;n<plan.samples;++n)A388(::memcmp(&samples[n],&g.samples[n],sizeof(text_ref))==0);for(uint64_t n=0;n<plan.annotations;++n)A388(::memcmp(&annotations[n],&g.annotations[n],sizeof(text_ref))==0);
 }
};
inline bool same_handle(object_handle a,object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
inline void same_recipe(const resident_weighted_recipe& a,const resident_weighted_recipe& b){
 A388(a.move.candidate_index==b.move.candidate_index&&a.move.src==b.move.src&&a.move.dst==b.move.dst&&a.move.lca==b.move.lca&&a.move.score==b.move.score&&a.move.ua_score==b.move.ua_score);
 A388(a.parsimony_delta==b.parsimony_delta&&a.cost==b.cost&&a.novel_partitions==b.novel_partitions);
}
inline workspace_options configuration(ogi::stop_token token={}){
 workspace_options out{};out.workers=2;out.aggregate_bytes=512*mib;out.controller_bytes=16*mib;out.seed_bytes=16*mib;out.working_bytes=16*mib;out.score_bytes=32*mib;out.merge_bytes=32*mib;out.output_bytes=32*mib;
 out.max_nodes=4096;out.max_edges=16384;out.max_search_nodes=1024;out.max_search_leaves=512;out.max_active_sites=16;out.max_node_site_work=4000000;out.tile_sites=3;out.radius_scoring=working_fitch_scoring::affected_ancestors;out.cancellation=token;return out;
}
inline automatic_clade_options whole_selection(const model& data){automatic_clade_options out{};out.min_leaves=data.leaves+1;out.max_leaves=data.leaves+1;out.radius=4;out.pair_cap=pair_cap;return out;}
inline weighted_collect_options policy(bool novel,unsigned k,unsigned lanes){weighted_collect_options out{};out.parsimony_coefficient=novel?0:1;out.novelty_coefficient=novel?-1:0;out.all_scored=novel;out.delta_ceiling=0;out.max_moves=k;out.query_bytes=8*mib;out.evaluation_lanes=lanes;out.evaluation_work_bytes=16*mib;out.evaluation_output_bytes=32*mib;return out;}
inline object_handle assigned_tree(workspace& ws,const char* filename){error e{};object_handle raw{},sampled{};A388(ws.load("raw",filename,raw,e));A388(ws.sample("sampled",raw,388,0,sampled,e));resident_fitch_request request{sampled,"assigned"};object_handle result[4]{};owned<resident_fitch_report> report;A388(ws.fitch_trees(&request,1,result,*report,e));A388(report->published==1);return result[0];}
inline void same_inventory(workspace& ws,const workspace_snapshot& old){workspace_snapshot now{};error e{};A388(ws.list_objects(now,e));A388(now.graph_count==old.graph_count&&now.load_count==old.load_count);for(uint64_t i=0;i<old.graph_count;++i)A388(same_handle(now.graphs[i].handle,old.graphs[i].handle));}

inline void successful_case(const char* filename,const model& data,bool novel,unsigned k,unsigned lanes){
 phase="weighted actual collector setup";memory_budget main{32*mib};workspace ws{main,configuration()};error e{};const auto tree=assigned_tree(ws,filename);const auto* source=ws.graph_view(tree,e);A388(source);observations(*source,data);
 owned<input_snapshot> snapshot;snapshot->capture(*source,data);const auto expected=full_reference(*source,data,novel);
 merger_handle merger{};resident_merger_begin_report begin{};A388(ws.begin_merger("weighted",tree,merger,begin,e));A388(begin.base_added);
 workspace_snapshot inventory{};A388(ws.list_objects(inventory,e));object_handle trees[1]{tree};const auto selection=whole_selection(data);const auto options=policy(novel,k,lanes);owned<resident_merger_auto_best_report> report;
 phase=novel?"weighted novelty full-sort comparison":"weighted native-cost full-sort comparison";
 A388(ws.collect_merger_auto_best(merger,trees,1,388,selection,options,*report,e));A388(report->common.completed&&report->evaluation_complete&&!report->common.cancelled);
 A388(report->common.rows[0].whole&&same_handle(report->common.sources[0],tree)&&same_handle(trees[0],tree));
 A388(!report->shortlist_applied&&report->shortlist_limit==0&&report->shortlisted_candidates[0]==0);
 A388(report->selected_count[0]==k&&report->negative[0]==expected.count);A388(report->evaluated[0]==expected.scored);
 A388(report->common.baseline_added==1&&report->common.whole_baselines_added==1&&report->common.alternatives_added==k&&report->common.whole_alternatives_added==k);
 A388(report->common.baseline[0].score==expected.baseline&&report->common.baseline[0].ua_score==expected.baseline_ua);
 for(unsigned i=0;i<k;++i)same_recipe(report->selected[0][i],expected.eligible[i]);
 for(unsigned row=1;row<4;++row)A388(report->selected_count[row]==0&&report->evaluated[row]==0&&report->negative[row]==0);
 if(!novel){A388(report->queries==0&&!report->captured&&report->native_cost_attempted==expected.scored&&report->native_cost_completed==expected.scored);A388(report->evaluation_batches_attempted==0&&report->evaluation_waves.evaluated==0);A388(report->query[0].current_bytes==0);}
 else {A388(report->captured&&report->queries==expected.scored&&report->native_cost_attempted==0&&report->native_cost_completed==0);if(lanes>1){A388(report->evaluation_waves.lanes==lanes&&report->evaluation_waves.evaluated==expected.scored&&report->evaluation_waves.queries==expected.scored&&report->evaluation_waves.completed>0&&report->evaluation_waves.failed==0);}}
 if(lanes>1)A388(report->selected_waves.completed>0&&report->selected_waves.generated==k&&report->selected_waves.failed==0);
 A388(report->common.working[0].current_bytes==0&&report->common.assigned[0].current_bytes==0&&report->common.controller.current_bytes==0&&report->query[0].current_bytes==0);
 A388(report->evaluation_waves.working.current_bytes==0&&report->evaluation_waves.assigned.current_bytes==0);
 same_inventory(ws,inventory);snapshot->unchanged(*source,data);
 // Collection makes retained imports but publishes no graph. Publication is
 // an explicit subsequent operation; its independent owner survives donors.
 phase="weighted retained output publication";owned<resident_merger_publish_report> publication;object_handle output{};A388(ws.publish_merger("weighted_output",merger,output,*publication,e));A388(publication->published&&same_handle(publication->result,output));
 A388(ws.drop_graph(tree,e));object_handle raw{},sampled{};A388(ws.lookup("raw",raw,e)&&ws.lookup("sampled",sampled,e));A388(ws.drop_graph(raw,e)&&ws.drop_graph(sampled,e));resident_validation_report validation{};A388(ws.validate_graphs(&output,1,validation,e));A388(ws.graph_view(output,e));resident_merger_retire_report retired{};A388(ws.retire_merger(merger,retired,e));A388(retired.released.current_bytes==0);
}

inline void refusal_and_cancellation(const char* filename,const model& data){
 phase="weighted invalid-K and pre-cancellation";ogi::stop_source stop{};memory_budget main{32*mib};workspace ws{main,configuration(stop.get_token())};error e{};const auto tree=assigned_tree(ws,filename);const auto* source=ws.graph_view(tree,e);A388(source);owned<input_snapshot> snapshot;snapshot->capture(*source,data);
 merger_handle merger{};resident_merger_begin_report begin{};A388(ws.begin_merger("stopped",tree,merger,begin,e));workspace_snapshot inventory{};A388(ws.list_objects(inventory,e));merger_stats before{};A388(ws.inspect_merger(merger,before,e));
 const auto selection=whole_selection(data);auto options=policy(false,51,1);owned<resident_merger_auto_best_report> bad;
 A388(!ws.collect_merger_auto_best(merger,&tree,1,388,selection,options,*bad,e));A388(!bad->evaluation_complete&&bad->selected_count[0]==0&&bad->common.baseline_added==0&&bad->common.alternatives_added==0);
 merger_stats after{};A388(ws.inspect_merger(merger,after,e));A388(after.phase==before.phase&&after.nodes==before.nodes&&after.edges==before.edges&&after.merger.current_bytes==before.merger.current_bytes);
 same_inventory(ws,inventory);snapshot->unchanged(*source,data);A388(stop.request_stop());options=policy(true,2,2);owned<resident_merger_auto_best_report> cancelled;
 A388(!ws.collect_merger_auto_best(merger,&tree,1,388,selection,options,*cancelled,e));A388(cancelled->common.cancelled&&!cancelled->evaluation_complete&&cancelled->selected_count[0]==0&&cancelled->common.alternatives_added==0&&cancelled->evaluated[0]==0);
 same_inventory(ws,inventory);snapshot->unchanged(*source,data);resident_merger_retire_report retired{};A388(ws.retire_merger(merger,retired,e));A388(retired.released.current_bytes==0);
}
} // namespace app388_weighted

int main(){
 using namespace app388_weighted;phase="weighted independent concrete fixture";const auto data=small(2);memory_budget graph_budget{8*mib},writer{1*mib};graph source{};build_graph(source,graph_budget,data);
 char directory[]="/tmp/app388-weighted-original-XXXXXX";A388(::mkdtemp(directory));char filename[1024]{};path(filename,directory,"star.pb");error e{};A388(save_native(source,filename,writer,e));
 const unsigned capacities[]{1,2,50};const bool policies[]{false,true};for(bool novel:policies)for(unsigned k:capacities){successful_case(filename,data,novel,k,1);successful_case(filename,data,novel,k,2);}
 refusal_and_cancellation(filename,data);A388(::unlink(filename)==0&&::rmdir(directory)==0);::puts("App388 weighted Original: complete full-sort/NC0/novelty/wave/publication/refusal checks passed");return 0;
}
