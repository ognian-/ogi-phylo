#pragma once
// Independent U336/App368 consumer fixture. Only frozen baseline public
// declarations, older original fixtures, and unrelated Libogi APIs were read.
#include "utility_closed/rs_chart_fixture.hpp"
#include "utility_closed/rs_union_fixture.hpp"
#include <ogi_phylo/rs_conditional_chart.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi/atomic.hpp>
#include <ogi/intrusive_owner.hpp>
#include <ogi/intrusive_ref_count.hpp>
#include <errno.h>
#include <pthread.h>
#include <unistd.h>

namespace utility368 {
using namespace ogi_phylo;
namespace c=rs_chart_test;
namespace b=rs_scaffold_test;
namespace u=rs_union_test;
constexpr uint64_t mib=uint64_t{1}<<20,cap=32*mib,work=1000000000,none=__UINT64_MAX__;
inline const char* phase="setup";
[[noreturn]] inline void die(const char* text,int line){fprintf(stderr,"utility368:%d %s phase=%s\n",line,text,phase);abort();}
#define U368(x) do{if(!(x))::utility368::die(#x,__LINE__);}while(false)
inline load_options output(memory_budget& m){return {.memory=&m,.force_hash_collisions=true};}
inline void retire(rs_fold& f){f.~rs_fold();::new(static_cast<void*>(&f))rs_fold{};U368(!f.usable()&&!f.reference_count());}
struct observation {uint64_t current{},peak{},allocations{},copies{},scratch{};};
inline observation observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current()};}
inline void unchanged(const memory_budget& m,observation v){U368(m.current()==v.current&&m.peak()==v.peak&&m.allocation_count()==v.allocations&&m.tracked_copy_bytes()==v.copies&&m.scratch_current()==v.scratch);}
inline void drained(const memory_budget& m){U368(!m.current()&&!m.scratch_current()&&m.peak()<=m.limit());}
// Public availability, without changing a role's fixed ceiling. All charge is
// removed before owner retirement. This is a real competing reservation.
struct pressure {
 memory_budget& memory;uint64_t held{};
 explicit pressure(memory_budget& m):memory{m},held{m.limit()-m.current()}{error e{};U368(m.charge(held,e));}
 ~pressure(){memory.uncharge(held);}
};
inline rs_part_family_limits family(){rs_part_family_limits x{};x.max_sources=8;x.kernel.work.max_work=work;x.kernel.tile_classes=1;return x;}
inline rs_context_limits calls(){return family().kernel;}
inline rs_chart_session_limits search_limits(){return {family(),100000,64};}
inline rs_chart_persistence_limits persistence(){rs_chart_persistence_limits x{};x.work.max_work=work;x.max_bytes=8*mib;x.max_record_bytes=2*mib;return x;}
inline void accounting(const rs_chart_builder_update_metrics& m){U368(m.attempted&&m.work<=work&&m.work==m.compatibility_work+m.index_work+m.selection_work+m.delta_work+m.family_work+m.compile_work+m.control_work&&m.growth_copied_bytes<=m.copied_bytes);if(m.completed&&m.after.ready){U368(m.after.domain_current_bytes&&m.after.domain_peak_bytes>=m.after.domain_current_bytes&&m.compiled_nodes_new+m.compiled_nodes_shared==m.after.compiled_nodes);if(m.before.ready)U368(m.rebuilt_families+m.reused_families==m.after.ports&&m.rebuilt_ports+m.reused_ports==m.after.ports);}}
inline void accounting(const rs_chart_session_metrics& m){const auto& r=m.search;U368(m.work==m.admission_work+r.work&&m.work<=work&&r.work==r.initial.work+r.setup_work+r.control_work+r.restore_work+r.bound_work+r.witness_work);U368(r.witness_verified&&r.verification.completed&&r.verification.score==r.upper_bound);U368(r.source_copy_bytes==r.initial.source_copy_bytes+r.extra_copy_bytes&&r.improvements<=r.whole_scores_completed&&r.whole_scores_completed<=r.witness_attempts);}
inline void accounting(const rs_conditional_chart_session_metrics& m){const auto& i=m.initial;const auto& r=m.search;U368(m.work==m.admission_work+r.work&&m.work<=work);U368(i.work==i.compatibility_work+i.plan_work+i.projection_work+i.seed_work+i.root_bound_work+i.control_work);U368(r.work==i.work+r.setup_work+r.control_work+r.restore_work+r.bound_work+r.witness_work);U368(r.witness_verified&&r.verification.completed&&r.verification.score==r.upper_bound&&r.improvements<=r.whole_scores_completed&&r.whole_scores_completed<=r.witness_attempts);}
inline rs_chart_builder_metrics inspect(const rs_chart_builder& x){error e{};rs_chart_builder_metrics m{};U368(x.inspect(m,e)&&m.ready);return m;}
inline rs_conditional_chart_metrics inspect(const rs_conditional_chart_builder& x){error e{};rs_conditional_chart_metrics m{};U368(x.inspect(m,e)&&m.owner.ready);return m;}
inline rs_chart_session_metrics inspect(const rs_chart_session& x){error e{};rs_chart_session_metrics m{};U368(x.inspect(m,e));return m;}
inline rs_conditional_chart_session_metrics inspect(const rs_conditional_chart_session& x){error e{};rs_conditional_chart_session_metrics m{};U368(x.inspect(m,e));return m;}
inline void same(const rs_chart_builder_metrics& a,const rs_chart_builder_metrics& z){U368(a.version==z.version&&a.donors==z.donors&&a.ports==z.ports&&a.partitions==z.partitions&&a.options==z.options&&a.compiled_nodes==z.compiled_nodes&&a.compiled_partitions==z.compiled_partitions&&a.compiled_slots==z.compiled_slots&&a.compiled_alternatives==z.compiled_alternatives&&a.ready==z.ready&&a.domain_current_bytes==z.domain_current_bytes);}
inline void same(const rs_conditional_chart_metrics& a,const rs_conditional_chart_metrics& z){same(a.owner,z.owner);U368(a.mandatory_ports==z.mandatory_ports&&a.optional_ports==z.optional_ports&&a.active_words_available==z.active_words_available&&a.active_words==z.active_words);}
inline void same(const rs_chart_session_metrics& a,const rs_chart_session_metrics& z){U368(a.phase==z.phase&&a.work==z.work&&a.admission_work==z.admission_work&&a.advances==z.advances&&a.prefixes_completed==z.prefixes_completed&&a.next_depth==z.next_depth&&a.next_ordinal==z.next_ordinal&&a.retained_budget==z.retained_budget);const auto& x=a.search;const auto& y=z.search;U368(x.work==y.work&&x.upper_bound==y.upper_bound&&x.lower_bound==y.lower_bound&&x.selected_derivation==y.selected_derivation&&x.selected_derivation_available==y.selected_derivation_available&&x.verification.score==y.verification.score&&x.verification.ua_score==y.verification.ua_score&&x.initial.bounds.derivations==y.initial.bounds.derivations&&x.source_copy_bytes==y.source_copy_bytes&&x.topology_copy_bytes==y.topology_copy_bytes&&x.completed==y.completed&&x.cancelled==y.cancelled);}
inline void same(const rs_conditional_chart_session_metrics& a,const rs_conditional_chart_session_metrics& z){U368(a.phase==z.phase&&a.version==z.version&&a.work==z.work&&a.admission_work==z.admission_work&&a.advances==z.advances&&a.prefixes_completed==z.prefixes_completed&&a.next_port==z.next_port&&a.next_local_selector==z.next_local_selector&&a.next_rank==z.next_rank&&a.next_rank_available==z.next_rank_available&&a.active_words==z.active_words&&a.active_words_available==z.active_words_available&&a.retained_budget==z.retained_budget);const auto& x=a.search;const auto& y=z.search;U368(x.work==y.work&&x.upper_bound==y.upper_bound&&x.lower_bound==y.lower_bound&&x.selected_derivation==y.selected_derivation&&x.selected_derivation_available==y.selected_derivation_available&&x.verification.score==y.verification.score&&x.verification.ua_score==y.verification.ua_score&&x.source_copy_bytes==y.source_copy_bytes&&x.topology_copy_bytes==y.topology_copy_bytes&&x.completed==y.completed&&x.cancelled==y.cancelled);}

// Each of four disjoint three-member ports has carrier shape1 and donor
// shape0. A real append adds shape2 at port0 alone. Thus the complete language
// has 2^4=16 ordered words, then 3*2^3=24; identity is ordinal0 throughout.
inline b::tree literal(const unsigned (&word)[4]){
 auto t=c::empty_tree(12);t.ports=4;int roots[4]{};
 for(unsigned p=0;p<4;++p){const int a=int(3*p);U368(word[p]<3);roots[p]=word[p]==0?b::join(t,b::join(t,a,a+1),a+2):word[p]==1?b::join(t,a,b::join(t,a+1,a+2)):b::join(t,b::join(t,a,a+2),a+1);}
 t.root=b::join(t,b::join(t,roots[0],roots[1]),b::join(t,roots[2],roots[3]));U368(t.count==23);return t;
}
inline c::data data(){auto d=b::observations();d.identity="independent-utility368/16-to-24/three-patterns";return d;}
inline unsigned cardinality(bool grown){return grown?24:16;}
inline void word(bool grown,unsigned ordinal,unsigned (&out)[4]){U368(ordinal<cardinality(grown));for(unsigned p=4;p;--p){const unsigned radix=grown&&p==1?3:2;const auto digit=ordinal%radix;ordinal/=radix;out[p-1]=digit==0?1:digit==1?0:2;}U368(!ordinal);}
inline b::tree literal(bool grown,unsigned ordinal){unsigned digits[4]{};word(grown,ordinal,digits);return literal(digits);}
struct optimum {b::tree tree{};c::whole_score value{};unsigned rank{};};
inline optimum truth(bool grown){optimum out{};out.value.total=none;const auto d=data();for(unsigned rank=0;rank<cardinality(grown);++rank){const auto t=literal(grown,rank);const auto v=c::oracle(t,d);if(v.total<out.value.total){out={t,v,rank};}}return out;}
inline void verify(const rs_fold& f,const b::tree& t){c::exact(f,t,data());memory_budget q{cap};error e{};rs_score_metrics m{};const auto expected=c::oracle(t,data());U368(f.score({work},m,e,&q)&&m.completed&&m.score==expected.total&&m.ua_score==expected.ua);drained(q);}
struct sources {
 memory_budget carrier_memory{cap},first_memory{cap},next_memory{cap};rs_fold carrier{},first{},next{};
 sources(){unsigned a[]{1,1,1,1},z[]{0,0,0,0},n[]{2,1,1,1};c::initialize(carrier,carrier_memory,literal(a),data());c::initialize(first,first_memory,literal(z),data());c::initialize(next,next_memory,literal(n),data());}
 void clear(){retire(carrier);retire(first);retire(next);}
 void drained_all()const{drained(carrier_memory);drained(first_memory);drained(next_memory);}
};
inline void initialize(rs_chart_builder& x,const sources& s,memory_budget& d,memory_budget& q){const rs_fold* donors[]{&s.first};rs_chart_builder_update_metrics r{};error e{};U368(x.initialize(s.carrier,donors,1,{3,3},d,q,family(),r,e));accounting(r);U368(r.completed&&r.after.version==1&&r.after.donors==1&&r.after.ports==4);drained(q);}
inline void plan(const rs_fold& f,rs_conditional_port_spec (&p)[4]){for(unsigned k=0;k<4;++k)p[k]={b::cut(f,3*k,3),rs_conditional_port_role::mandatory};}
inline void initialize(rs_conditional_chart_builder& x,const sources& s,memory_budget& d,memory_budget& q){const rs_fold* donors[]{&s.first};rs_conditional_port_spec p[4]{};plan(s.carrier,p);rs_conditional_chart_update_metrics r{};error e{};U368(x.initialize(s.carrier,donors,1,p,4,{3,3},d,q,family(),r,e));accounting(r.update);U368(r.update.completed&&r.update.after.version==1&&r.after_active_words_available&&r.after_active_words==16);drained(q);}
struct session_budgets {memory_budget primary{cap},alternate{cap},domain{cap},query{cap};void drained_all()const{drained(primary);drained(alternate);drained(domain);drained(query);}};
inline void begin(const rs_chart_builder& x,rs_chart_session& s,session_budgets& b0,uint64_t version){error e{};rs_chart_builder_search_metrics r{};U368(x.begin_search(s,output(b0.primary),b0.alternate,b0.domain,b0.query,search_limits(),r,e)&&r.completed&&r.attempted&&r.version==version&&r.projection_work&&r.projection_copy_bytes&&r.shared_domain_bytes);U368(r.session.phase==rs_chart_session_phase::paused&&r.session.search.initial.bounds.derivations==(version==1?16u:24u));accounting(r.session);}
inline void begin(const rs_conditional_chart_builder& x,rs_conditional_chart_session& s,session_budgets& b0,uint64_t version){error e{};rs_conditional_chart_search_metrics r{};U368(x.begin_search(s,output(b0.primary),b0.alternate,b0.domain,b0.query,search_limits(),r,e)&&r.completed&&r.attempted&&r.version==version&&r.projection_work&&r.projection_copy_bytes&&r.shared_domain_bytes);U368(r.session.phase==rs_chart_session_phase::paused&&r.session.active_words_available&&r.session.active_words==(version==1?16u:24u));accounting(r.session);}
inline void finish(rs_chart_session& s,bool grown,rs_fold& out){error e{};auto m=inspect(s);for(unsigned i=0;m.phase==rs_chart_session_phase::paused;++i){U368(i<128);const auto before=m;U368(s.advance(1,m,e)&&m.prefixes_completed>=before.prefixes_completed&&m.prefixes_completed-before.prefixes_completed<=1&&m.work>=before.work);accounting(m);}const auto expected=truth(grown);U368(m.phase==rs_chart_session_phase::complete&&m.search.completed&&m.search.optimal&&m.search.improved&&m.search.improvements&&m.search.upper_bound==expected.value.total&&m.search.verification.ua_score==expected.value.ua);U368(s.finish(out,m,e)&&m.phase==rs_chart_session_phase::finished);s.reset();verify(out,expected.tree);}
inline void finish(rs_conditional_chart_session& s,bool grown,rs_fold& out){error e{};auto m=inspect(s);for(unsigned i=0;m.phase==rs_chart_session_phase::paused;++i){U368(i<128);const auto before=m;U368(s.advance(1,m,e)&&m.prefixes_completed>=before.prefixes_completed&&m.prefixes_completed-before.prefixes_completed<=1&&m.work>=before.work);accounting(m);}const auto expected=truth(grown);U368(m.phase==rs_chart_session_phase::complete&&m.search.completed&&m.search.optimal&&m.search.improved&&m.search.improvements&&m.search.upper_bound==expected.value.total&&m.search.verification.ua_score==expected.value.ua);U368(s.finish(out,m,e)&&m.phase==rs_chart_session_phase::finished);s.reset();verify(out,expected.tree);}
inline void path(char (&out)[512],const char* dir,const char* stem){const auto n=snprintf(out,sizeof out,"%s/%s",dir,stem);U368(n>0&&n<int(sizeof out));}
} // namespace utility368
