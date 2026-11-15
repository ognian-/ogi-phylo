// Independent concrete-observation RS consumer Original. No private cache,
// per-candidate producer journal, typed-slice helper or layout is inspected.
#include "fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>

namespace app389_rs {
using namespace app388;
constexpr uint64_t allowance=1000000000;
constexpr unsigned cap=512;
struct candidate {uint64_t score{},ua{},src{},dst{};};
struct answer {candidate rows[cap]{};unsigned count{},cuts{};objective seed{};uint64_t best{};};
inline int order(const void* left,const void* right){const auto& a=*static_cast<const candidate*>(left);const auto& b=*static_cast<const candidate*>(right);if(a.score!=b.score)return a.score<b.score?-1:1;if(a.src!=b.src)return a.src<b.src?-1:1;return a.dst<b.dst?-1:a.dst>b.dst?1:0;}
inline model data(){
 model out=small(1);out.count=out.leaves+1;for(unsigned n=0;n<max_nodes;++n){if(n>out.leaves)out.node[n]={};else {out.node[n].parent=-1;out.node[n].degree=0;}}
 out.finish(balanced(out,0,out.leaves));out.sites=16;
 for(unsigned p=0;p<10;++p){out.reference[p]=out.boundary[p]=3;for(unsigned l=0;l<out.leaves;++l)out.state[l][p]=uint8_t(l&1);}
 out.reference[10]=out.boundary[10]=3;out.reference[11]=out.boundary[11]=2;
 for(unsigned l=0;l<out.leaves;++l){out.state[l][10]=3;out.state[l][11]=0;for(unsigned p=12;p<15;++p)out.state[l][p]=uint8_t((l>>(p-12))&1);out.state[l][15]=uint8_t((l+l/2)%4);}
 for(unsigned p=12;p<16;++p)out.reference[p]=out.boundary[p]=0;
 return out;
}
inline answer exhaustive(const model& source){
 answer out{};out.seed=score(source);out.best=out.seed.total;
 for(unsigned src=0;src<source.count;++src){bool positive{};for(unsigned dst=0;dst<source.count;++dst){model trial{};if(!regraft(source,src,dst,trial))continue;A388(out.count<cap);const auto value=score(trial);out.rows[out.count++]={value.total,value.ua,src,dst};positive=true;if(value.total<out.best)out.best=value.total;}out.cuts+=positive;}
 // The complete independent neighborhood is ranked before any assertion on
 // its minimum. Model IDs are local oracle coordinates, not guessed fold IDs.
 ::qsort(out.rows,out.count,sizeof(out.rows[0]),order);A388(out.count>0&&out.cuts>1&&out.rows[0].score>=out.best);return out;
}
inline bool winning_ua(const answer& expected,uint64_t ua){if(expected.seed.total==expected.best&&expected.seed.ua==ua)return true;for(unsigned n=0;n<expected.count;++n)if(expected.rows[n].score==expected.best&&expected.rows[n].ua==ua)return true;return false;}
inline rs_spr_limits limits(bool reuse,uint64_t batch=1){rs_spr_limits out{};out.work.max_work=allowance;out.max_classes=64;out.tile_classes=1;out.max_cuts=64;out.max_moves=cap;out.reuse_inside=reuse;out.cut_batch=batch;return out;}
inline load_options output_options(memory_budget& memory){return {.memory=&memory};}
inline void carrier_alias(rs_fold& alias,memory_budget& backing,const model& input,bool input_order){
 phase="RS raw graph and original wrapper retirement";memory_budget original_graph{8*mib};graph raw{};build_graph(raw,original_graph,input);for(uint64_t n=0;n<raw.plan.edges;++n)raw.edges[n].weight=1.0F;rs_fold original{};rs_fold_metrics report{};error e{};const auto options=output_options(backing);
 const bool ok=input_order?original.initialize(raw,options,rs_normalization::input_order_left_comb,{allowance},report,e):original.initialize(raw,options,{allowance},report,e);
 A388(ok&&original.usable()&&report.prepared&&report.logical_leaves==input.leaves&&report.condensed_stars==0&&!report.root_union);
 A388(alias.share_from(original,e));
 // Both raw graph and named original wrapper retire here; backing remains.
}
inline objective current(const rs_fold& fold){memory_budget scratch{8*mib};rs_score_metrics report{};error e{};A388(fold.usable()&&fold.score({allowance},report,e,&scratch));A388(report.completed);return {report.score,report.ua_score};}
inline void same(objective a,objective b){A388(a.total==b.total&&a.ua==b.ua);}
inline void science(const rs_spr_metrics& report,const answer& expected){
 A388(report.prepared&&report.seed_verified&&report.completed&&report.verified&&!report.cancelled);
 A388(report.seed_score==expected.seed.total&&report.seed_ua_score==expected.seed.ua&&report.score==expected.best&&winning_ua(expected,report.ua_score));
 A388(report.moves==expected.count&&report.moves_scored==expected.count&&report.cuts_completed==report.cuts&&report.cuts==expected.cuts);
 A388(report.improved==(expected.best<expected.seed.total)&&report.verification.completed&&report.verification.score==report.score&&report.verification.ua_score==report.ua_score);
}
inline void cache_exercised(const rs_spr_metrics& report){
 // These are runtime premises for the real uint16 outside and actual inside
 // slice callers, not inferences from reuse_enabled or source tip count.
 A388(report.reuse_enabled&&report.reuse_positive_cuts>report.reuse_batch_capacity&&report.reuse_batches>1&&report.max_tile_classes==1);
 A388(report.frozen_cache_ready&&report.frozen_cache_hits>0&&report.frozen_cache_init_work>0&&report.frozen_cache_encode_work>0);
 A388(report.frozen_outside_cache_ready&&report.frozen_outside_cache_word_bytes==2&&report.frozen_outside_cache_init_work>0&&report.frozen_outside_cache_encode_work>0&&report.frozen_outside_reuse_cells>0);
 A388(report.frozen_node_class_cells>0&&report.reused_message_reads>0&&report.reuse_work>0);
}
struct outcome {objective value{};rs_spr_metrics report{};};
inline outcome sweep(const rs_fold& carrier,const answer& expected,bool reuse){
 phase=reuse?"RS actual frozen-row reuse":"RS direct scalar control";memory_budget output{16*mib};rs_fold result{};same(current(carrier),expected.seed);outcome out{};error e{};
 {memory_budget query{16*mib};A388(result.spr_sweep_from(carrier,output_options(output),query,limits(reuse),out.report,e));science(out.report,expected);if(reuse)cache_exercised(out.report);else A388(!out.report.reuse_enabled&&!out.report.frozen_cache_ready&&!out.report.frozen_outside_cache_ready&&out.report.frozen_outside_cache_word_bytes==0);}
 // One-shot QUERY and all temporary views have retired before this fresh score.
 out.value=current(result);same(out.value,{out.report.score,out.report.ua_score});same(current(carrier),expected.seed);
 // Bind a NEW sweep to the adopted whole. No old-cache promotion hook exists.
 memory_budget next_scalar_bytes{16*mib},next_reuse_bytes{16*mib};rs_fold next_scalar{},next_reuse{};rs_spr_metrics scalar{},shared{};
 {memory_budget query{16*mib};A388(next_scalar.spr_sweep_from(result,output_options(next_scalar_bytes),query,limits(false),scalar,e));}
 {memory_budget query{16*mib};A388(next_reuse.spr_sweep_from(result,output_options(next_reuse_bytes),query,limits(true),shared,e));}
 A388(scalar.completed&&scalar.verified&&shared.completed&&shared.verified&&scalar.seed_score==out.value.total&&shared.seed_score==out.value.total&&scalar.seed_ua_score==out.value.ua&&shared.seed_ua_score==out.value.ua);
 A388(scalar.score==shared.score&&scalar.ua_score==shared.ua_score&&scalar.selected_cut==shared.selected_cut&&scalar.selected_target==shared.selected_target&&scalar.moves_scored==shared.moves_scored);
 same(current(next_scalar),current(next_reuse));same(current(result),out.value);return out;
}
inline void unchanged_session(const rs_spr_session_metrics& a,const rs_spr_session_metrics& b){A388(a.phase==b.phase&&a.stop==b.stop&&a.next_source==b.next_source&&a.advances==b.advances&&a.completed_batches==b.completed_batches&&a.sweep.work==b.sweep.work&&a.sweep.moves_scored==b.sweep.moves_scored&&a.neighborhood_complete==b.neighborhood_complete);}
inline void session_case(const model& input,const answer& expected,bool stop_early){
 phase=stop_early?"RS stopped seed and prior-output refusal":"RS paused wrapper retirement and complete output";
 memory_budget backing{16*mib},query{16*mib},output{16*mib};rs_spr_session session{};rs_spr_session_metrics report{};rs_fold prior{},result{};error e{};
 {rs_fold wrapper{};carrier_alias(wrapper,backing,input,true);A388(prior.share_from(wrapper,e));A388(session.begin(wrapper,query,limits(true),report,e));}
 // Session and prior alias pin the provider after both carrier wrappers retire.
 const auto prior_value=current(prior);same(prior_value,expected.seed);rs_spr_session_metrics observed{};A388(session.inspect(observed,e));const auto passive=observed;A388(session.advance(0,observed,e));unchanged_session(passive,observed);
 // QUERY/output alias is a documented pre-admission refusal. Preserve the
 // already usable prior output, exact caller report bytes and session cursor.
 unsigned char report_bytes[sizeof report]{};::memcpy(report_bytes,&report,sizeof report);A388(!session.finish(prior,output_options(query),report,e));A388(::memcmp(report_bytes,&report,sizeof report)==0);same(current(prior),prior_value);A388(session.inspect(observed,e));unchanged_session(passive,observed);
 if(stop_early){ogi::stop_source stop{};A388(stop.request_stop());A388(session.advance(1,report,e,stop.get_token()));A388(report.phase==rs_spr_session_phase::stopped&&report.stop==rs_spr_session_stop::cancelled&&!report.neighborhood_complete);}
 else {for(unsigned n=0;n<=expected.cuts+1&&observed.phase==rs_spr_session_phase::paused;++n){A388(session.advance(1,report,e));A388(session.inspect(observed,e));}A388(observed.phase==rs_spr_session_phase::scanned&&observed.neighborhood_complete);
  A388(observed.sweep.prepared&&observed.sweep.seed_verified&&observed.sweep.status==rs_status::incomplete&&!observed.retained&&!observed.sweep.completed&&!observed.sweep.verified&&!observed.sweep.verification.completed);
  A388(observed.sweep.seed_score==expected.seed.total&&observed.sweep.seed_ua_score==expected.seed.ua&&observed.sweep.moves==expected.count&&observed.sweep.moves_scored==expected.count&&observed.sweep.cuts==expected.cuts&&observed.sweep.cuts_completed==expected.cuts);
  A388(observed.sweep.work<=allowance&&observed.sweep.classes<=64&&observed.sweep.cuts<=64&&observed.sweep.moves<=cap);cache_exercised(observed.sweep);same(current(prior),prior_value);
 }
 A388(session.finish(result,output_options(output),report,e)&&report.phase==rs_spr_session_phase::finished&&report.retained);
 if(stop_early){A388(report.retained_is_seed&&!report.neighborhood_complete&&report.sweep.seed_verified&&report.sweep.status==rs_status::incomplete&&!report.sweep.completed&&!report.sweep.verified&&!report.sweep.verification.completed);A388(report.retained_score==expected.seed.total&&report.retained_ua_score==expected.seed.ua);same(current(result),expected.seed);}
 else {A388(report.neighborhood_complete&&report.sweep.prepared&&report.sweep.seed_verified&&report.sweep.status==rs_status::complete&&report.sweep.completed&&report.sweep.verified&&!report.sweep.cancelled&&report.sweep.verification.completed&&report.sweep.verification.status==rs_status::complete);
  A388(report.sweep.seed_score==expected.seed.total&&report.sweep.seed_ua_score==expected.seed.ua&&report.sweep.score==expected.best&&winning_ua(expected,report.sweep.ua_score)&&report.sweep.improved==(expected.best<expected.seed.total));
  A388(report.sweep.verification.score==report.sweep.score&&report.sweep.verification.ua_score==report.sweep.ua_score&&report.retained_score==report.sweep.score&&report.retained_ua_score==report.sweep.ua_score);same(current(result),{report.retained_score,report.retained_ua_score});
 }
 const auto kept=current(result);session.reset();same(current(result),kept);same(current(prior),prior_value);
}
inline void invalid_begin(const model& input,const answer& expected){
 phase="RS public begin boundary refusal";memory_budget backing{16*mib},query{16*mib};rs_fold carrier{};carrier_alias(carrier,backing,input,true);error e{};rs_spr_session session{};rs_spr_session_metrics report{};auto operation=limits(false);
 A388(!session.begin(carrier,query,operation,report,e));same(current(carrier),expected.seed);operation=limits(true,0);A388(!session.begin(carrier,query,operation,report,e));same(current(carrier),expected.seed);operation=limits(true,65);A388(!session.begin(carrier,query,operation,report,e));same(current(carrier),expected.seed);
 // A failed admission has not consumed the owner; the valid fresh binding works.
 A388(session.begin(carrier,query,limits(true),report,e));session.reset();same(current(carrier),expected.seed);
}
} // namespace app389_rs

int main(){using namespace app389_rs;const auto input=data();phase="RS independent exhaustive four-state neighborhood";const auto expected=exhaustive(input);A388(expected.seed.ua>0&&expected.best<expected.seed.total);const bool normalizations[]{false,true};for(bool input_order:normalizations){memory_budget backing{16*mib};rs_fold carrier{};carrier_alias(carrier,backing,input,input_order);const auto scalar=sweep(carrier,expected,false),reused=sweep(carrier,expected,true);same(scalar.value,reused.value);A388(scalar.report.selected_cut==reused.report.selected_cut&&scalar.report.selected_target==reused.report.selected_target&&scalar.report.moves_scored==reused.report.moves_scored);}
 session_case(input,expected,false);session_case(input,expected,true);invalid_begin(input,expected);::puts("App389 RS Original: exhaustive scalar/reuse, actual narrow cache, currentness, stop and retirement checks passed");return 0;}
