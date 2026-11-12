#pragma once
// ORIGINAL App376 tests. Reuse notice: completed App373/App375 independent
// graph transport, public-view decoding, full-state DP, byte IO and role holders
// are included below. The App376 graph, observations, schedules and laws are new.
// No current producer source, private headers, generated executable or peer
// source report was consulted. This author does not build or execute fixtures.
#include "app375/starts/start_fixture.hpp"
#include <ogi_phylo/rs_local_prepared_refinement.hpp>

namespace prep376 {
using namespace ogi_phylo;
namespace old=original373;namespace math=refine373;namespace closed=start375;
using tree=math::tree;using data=math::data;using members=math::member_set;using key=math::key;
using io_roles=old::io_roles;
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20,work=4000000000ULL,joint=12672320;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* text,int line){::fprintf(stderr,"App376 ORIGINAL:%d %s phase=%s\n",line,text,phase);::abort();}
#define A376(x) do{if(!(x))::prep376::fail(#x,__LINE__);}while(false)
inline uint64_t add(uint64_t a,uint64_t b){A376(b<=none-a);return a+b;}
inline uint64_t mul(uint64_t a,uint64_t b){A376(!a||b<=none/a);return a*b;}
inline tree literal(){tree t{};t.leaves=t.count=7;for(unsigned l=0;l<7;++l){t.nodes[l].leaf=int(l);t.global[l]=l;}
 const auto a=old::join(t,0,6),b=old::join(t,2,5);t.part=old::join(t,a,b);t.anchor=old::join(t,t.part,3);
 t.root=old::join(t,t.anchor,old::join(t,1,4));math::validate(t);return t;}
inline data input(bool neutral=false){data d{};d.count=6;
 constexpr uint64_t weights[]{19,7,1,3,11,1};constexpr uint8_t references[]{1,3,2,3,2,0};
 constexpr uint8_t masks[6][7]{{1,2,1,2,2,2,2},{4,8,4,8,8,8,8},{3,10,5,15,12,6,9},
   {4,4,4,4,4,4,4},{15,15,15,15,15,15,15},{1,2,1,4,8,1,1}};
 for(unsigned p=0;p<d.count;++p){d.weights[p]=weights[p];d.references[p]=references[p];
  constexpr uint8_t flat[]{1,2,4,8,15,3};for(unsigned l=0;l<7;++l)d.masks[p][l]=neutral?flat[p]:masks[p][l];}return d;}
inline members pair06(){members out{};out.count=2;out.values[0]=0;out.values[1]=6;return out;}
inline rs_context_limits calls(uint64_t cap=work){return {.work={cap},.max_classes=64,.tile_classes=2};}
inline rs_local_prepared_limits limits(uint64_t neighborhoods=24,uint64_t escapes=8,uint64_t retain=16,uint64_t cap=work){return {calls(cap),neighborhoods,escapes,retain};}
inline rs_chart_persistence_limits persistence(uint64_t cap=work){return old::persistence(cap);}
inline rs_local_query_basis basis(const rs_local_domain& d){return old::basis(d);}
inline uint64_t port(const rs_local_domain& d,const members& wanted){return old::port(d,wanted);}
inline rs_local_domain_metrics inspect(const rs_local_domain& d){return old::inspect(d);}
inline rs_local_prepared_metrics prepared(const rs_local_domain& d){rs_local_prepared_metrics m{};error e{};A376(d.inspect_prepared_refinement(m,e));return m;}
struct starts {rs_local_prepared_start rows[8]{};size_t count{8};};
inline starts declarations(){starts out{};out.rows[0]={rs_local_refinement_seed_kind::current,0,0};
 out.rows[1]={rs_local_refinement_seed_kind::independent,0,0};out.rows[2]={rs_local_refinement_seed_kind::perturbed,1,1};
 out.rows[3]={rs_local_refinement_seed_kind::independent,UINT64_MAX,0};out.rows[4]={rs_local_refinement_seed_kind::perturbed,UINT64_MAX,2};
 out.rows[5]={rs_local_refinement_seed_kind::independent,19,0};out.rows[6]={rs_local_refinement_seed_kind::perturbed,37,3};
 out.rows[7]={rs_local_refinement_seed_kind::current,0,0};return out;}
struct fixture {
 old::roles memory{};memory_budget backing{128*mib},builder_memory{64*mib},builder_query{64*mib};
 tree source{literal()};data observations{};members part{};bool protected_pair{};
 rs_fold carrier{};rs_conditional_chart_builder builder{};rs_local_domain owner{};
 explicit fixture(bool neutral=false,bool protect=false,uint64_t max_trials=joint,uint64_t cap=work):observations{input(neutral)},protected_pair{protect}{
  old::initialize(carrier,backing,source,observations);part=math::members(source,source.part);const auto root=old::cut(carrier,part);
  const rs_conditional_port_spec plan[]{{root,rs_conditional_port_role::mandatory}};rs_conditional_chart_update_metrics cm{};error e{};
  A376(builder.initialize(carrier,nullptr,0,plan,1,{4,4},builder_memory,builder_query,old::family(),cm,e)&&cm.update.completed);
  uint64_t required[]{root,protect?old::cut(carrier,pair06()):none};auto policy=old::policy();policy.search.local.max_trials=max_trials;
  rs_local_domain_metrics m{};A376(owner.initialize(builder,carrier,root,required,protect?2:1,83,policy,{cap,113,work,227},memory.budgets(),memory.output(),m,e));
  const auto expected=old::verify(*owner.carrier_view(e),observations,part);A376(m.score==expected.total&&m.ua==expected.ua);
 }
 ~fixture(){owner.reset();builder.reset();old::prior::retire(carrier);A376(memory.empty()&&!backing.current()&&!builder_memory.current()&&!builder_query.current());}
 void retire(){builder.reset();old::prior::retire(carrier);A376(!builder_memory.current()&&!builder_query.current());}
};
inline math::objective verify(fixture& f){error e{};const auto* current=f.owner.carrier_view(e);A376(current);const auto truth=old::verify(*current,f.observations,f.part);
 const auto m=inspect(f.owner);A376(truth.total==m.score&&truth.ua==m.ua);return truth;}
inline void checkpoint(fixture& f,const char* path,io_roles& io){old::checkpoint(f.owner,path,f.memory,io);}
inline rs_local_prepared_metrics begin(fixture& f,const rs_local_prepared_start* rows,size_t n,rs_local_prepared_limits policy=limits()){
 rs_local_prepared_metrics m{};error e{};A376(f.owner.begin_prepared_refinement(basis(f.owner),port(f.owner,f.part),rows,n,policy,m,e));
 A376(m.open&&!m.published&&!m.adopted&&!m.seed_evaluations&&!m.candidates_scored&&m.starts==n);return m;}
inline rs_local_prepared_metrics step(fixture& f,rs_local_query_basis b,uint64_t quanta=1,rs_context_limits policy=calls()){
 rs_local_prepared_metrics m{};error e{};A376(f.owner.advance_prepared_refinement(b,quanta,policy,m,e)!=rs_local_refinement_outcome::unavailable&&e.code==errc::none);return m;}
inline rs_local_prepared_metrics publish(fixture& f,rs_local_query_basis b,rs_context_limits policy=calls()){
 rs_local_prepared_metrics m{};error e{};A376(f.owner.publish_prepared_refinement(b,policy,m,e)!=rs_local_refinement_outcome::unavailable&&m.published&&!m.open);return m;}
inline rs_local_prepared_metrics discard(fixture& f){rs_local_prepared_metrics m{};error e{};A376(f.owner.discard_prepared_refinement(m,e)&&!m.open&&!m.published&&!m.adopted);return m;}
inline bool numerical_terminal(const rs_local_prepared_metrics& m){for(unsigned i=0;i<m.starts&&i<8;++i){const auto stop=m.start[i].stop;
 if(stop==rs_local_refinement_stop::work_limit||stop==rs_local_refinement_stop::trial_limit||stop==rs_local_refinement_stop::key_limit)return true;}return false;}
inline rs_local_prepared_metrics complete(fixture& f,rs_local_query_basis b,uint64_t quantum){rs_local_prepared_metrics m=prepared(f.owner);
 // A terminal incomplete numerical prefix must publish or discard; it is not
 // an unfinished whole-neighborhood quantum that can be advanced again.
 for(unsigned i=0;!m.completed&&!numerical_terminal(m)&&i<1024;++i)m=step(f,b,quantum);A376(m.open&&(m.completed||numerical_terminal(m)));return m;}
inline void epoch(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b){closed::epoch(a,b);}
inline void accounting(const rs_local_domain_metrics& before,const rs_local_prepared_metrics& m,const fixture& f){const auto after=inspect(f.owner);
 A376(m.work==after.allowances.work_spent-before.allowances.work_spent&&after.allowances.work_spent<=after.allowances.work_limit);
 A376(add(add(m.preparation_work,m.search_work),add(add(m.staging_work,m.verification_work),m.control_work))<=m.work);
 epoch(before,after);A376(m.candidates_scored<=joint&&m.seed_evaluations<=joint-m.candidates_scored&&m.retained<=16);
 if(m.published){A376(m.summary.last.published&&m.summary.last.work==m.work&&m.summary.last.after_work==after.allowances.work_spent);
  A376(m.round.completed&&m.final.completed);if(m.adopted)A376(m.winner.completed&&after.score<before.score);else A376(after.score==before.score&&after.ua==before.ua);}
}
inline closed::values language(const fixture& f){return closed::language(f.owner,f.observations,f.part);}
inline void distinct(const closed::values& v){for(unsigned i=0;i<v.count;++i)for(unsigned j=0;j<i;++j)A376(!math::equal(v.local[i],v.local[j]));}
inline closed::keys legal_keys(const tree& source,bool protect){const auto all=closed::all_keys((1u<<0)|(1u<<2)|(1u<<5)|(1u<<6));A376(all.count==15);
 closed::keys out{};for(unsigned i=0;i<all.count;++i){const auto candidate=closed::replace_part(source,all.values[i]);if(!protect||closed::has(candidate,pair06()))out.values[out.count++]=all.values[i];}
 A376(out.count==(protect?3u:15u));return out;}
inline math::state_row colors(const tree& t,const data& d,unsigned p){A376(t.leaves==7);int indices[math::max_nodes]{},ids[6]{};
 for(auto& n:indices)n=-1;unsigned count{};for(unsigned n=0;n<t.count;++n)if(t.nodes[n].leaf<0){A376(count<6);ids[count]=int(n);indices[n]=int(count++);}A376(count==6);
 math::state_row out{};for(auto& v:out.state)v=math::infinity;
 for(unsigned assignment=0;assignment<4096;++assignment){unsigned colors_[6]{},bits=assignment;for(unsigned i=0;i<6;++i){colors_[i]=bits&3;bits>>=2;}uint64_t cost{};
  for(unsigned i=0;i<6;++i){const auto& n=t.nodes[unsigned(ids[i])];for(unsigned side=0;side<2;++side){const int child=side?n.right:n.left;const auto& c=t.nodes[unsigned(child)];
   cost+=c.leaf>=0?uint64_t(!(d.masks[p][unsigned(c.leaf)]&(1u<<colors_[i]))):uint64_t(colors_[i]!=colors_[unsigned(indices[unsigned(child)])]);}}
  const auto root=colors_[unsigned(indices[unsigned(t.root)])];if(cost<out.state[root])out.state[root]=cost;}return out;}
inline void oracle_controls(const tree& source,const data& d,bool protect){const auto keys=legal_keys(source,protect);for(unsigned i=0;i<keys.count;++i){const auto candidate=closed::replace_part(source,keys.values[i]);
  for(unsigned p=0;p<d.count;++p){const auto brute=colors(candidate,d,p),dp=math::states(candidate,d,p,candidate.root);for(unsigned s=0;s<4;++s)A376(brute.state[s]==dp.state[s]);}
  A376(math::canonical_key(keys.values[i],math::members(source,source.part)));}}
inline void declared(const rs_local_prepared_metrics& m,const rs_local_prepared_start* rows,size_t count){A376(m.completed&&m.starts==count);uint64_t candidates{},seeds{},nni{},spr{};
 for(size_t i=0;i<count;++i){const auto& actual=m.start[i];const auto& expected=rows[i];
  A376(actual.seed_kind==expected.kind&&actual.generator_seed==expected.generator_seed&&actual.generator_depth==expected.generator_depth);
  if(expected.kind==rs_local_refinement_seed_kind::current)A376(!actual.generator_next_rng&&!actual.generator_draws&&!actual.generator_edits);
  else{A376(actual.generator_next_rng==expected.generator_seed+uint64_t{0x9e3779b97f4a7c15ULL}*actual.generator_draws);
   A376(actual.generator_edits<=expected.generator_depth);if(expected.kind==rs_local_refinement_seed_kind::independent)A376(!actual.generator_edits&&!actual.generator_depth);}
  candidates=add(candidates,actual.candidates_scored);seeds=add(seeds,actual.seed_evaluations);nni=add(nni,actual.accepted_nni);spr=add(spr,actual.accepted_spr);}
 A376(candidates==m.candidates_scored&&seeds==m.seed_evaluations&&nni==m.accepted_nni&&spr==m.accepted_spr);}
inline void live_diagnostic(const char* label,const rs_local_prepared_metrics& m){::fprintf(stderr,"App376 ORIGINAL live %s starts=%llu started=%llu completed_starts=%llu candidates=%llu seeds=%llu accepted_NNI=%llu accepted_SPR=%llu retained=%llu completed=%u next_SPR=%u work=%llu\n",label,(unsigned long long)m.starts,(unsigned long long)m.starts_started,(unsigned long long)m.starts_completed,(unsigned long long)m.candidates_scored,(unsigned long long)m.seed_evaluations,(unsigned long long)m.accepted_nni,(unsigned long long)m.accepted_spr,(unsigned long long)m.retained,unsigned(m.completed),unsigned(m.next_spr),(unsigned long long)m.work);}
inline void same_live(const rs_local_prepared_metrics& a,const rs_local_prepared_metrics& b){const bool same=a.starts==b.starts&&a.starts_started==b.starts_started&&a.starts_completed==b.starts_completed&&a.candidates_scored==b.candidates_scored&&a.seed_evaluations==b.seed_evaluations&&a.accepted_nni==b.accepted_nni&&a.accepted_spr==b.accepted_spr&&a.retained==b.retained&&a.completed==b.completed&&a.next_spr==b.next_spr;
 if(!same){live_diagnostic("left",a);live_diagnostic("right",b);}A376(same);
 for(unsigned i=0;i<a.starts;++i){const auto& x=a.start[i];const auto& y=b.start[i];A376(x.seed_kind==y.seed_kind&&x.seed_total==y.seed_total&&x.seed_ua==y.seed_ua&&x.endpoint_total==y.endpoint_total&&x.endpoint_ua==y.endpoint_ua&&x.candidates_scored==y.candidates_scored&&x.nni_attempted==y.nni_attempted&&x.nni_completed==y.nni_completed&&x.spr_attempted==y.spr_attempted&&x.spr_completed==y.spr_completed&&x.accepted_nni==y.accepted_nni&&x.accepted_spr==y.accepted_spr&&x.stop==y.stop&&x.outcome==y.outcome&&x.generator_seed==y.generator_seed&&x.generator_depth==y.generator_depth&&x.generator_next_rng==y.generator_next_rng&&x.generator_draws==y.generator_draws&&x.generator_edits==y.generator_edits);}}
} // namespace prep376
