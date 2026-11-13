#pragma once
// App381 ORIGINAL: public API plus explicitly routed CLOSED independent
// transport. Changed weights, schedules, continuation laws and tests are new.
#include "app379/fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_rs_refinement.hpp>
namespace app381 {
using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace h=app379;namespace b=app372_bootstrap;namespace base=large377;
using tree=h::tree;using members=h::members;using key=h::key;using objective=h::objective;
constexpr uint64_t none=UINT64_MAX,mib=uint64_t{1}<<20,work=4000000000ULL;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* s,int line){::fprintf(stderr,"App381 ORIGINAL:%d %s phase=%s\n",line,s,phase);::abort();}
#define A381(x) do{if(!(x))::app381::fail(#x,__LINE__);}while(false)
inline rs_context_limits calls(uint64_t cap=work,uint64_t tile=2){return {.work={cap},.max_classes=64,.tile_classes=tile};}
inline h::data data(bool invariant=false,bool neutral=false,bool deep=false){h::data d{invariant,neutral,deep};const uint64_t weights[]{2,4,8,11,14};for(unsigned i=0;i<5;++i)d.weights[i]=weights[i];A381(d.sites()==39);return d;}
// A second, newly written full-pattern DP. It uses literal masks and includes
// the original fixed-reference edge exactly once. It does not call a scorer.
struct row{uint64_t v[4]{};};
inline row states(const tree& t,const h::data& d,unsigned p,int id){const auto& n=t.nodes[size_t(id)];row out{};if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.v[s]=(d.mask(unsigned(n.leaf),p)&(1u<<s))?0:1000000;return out;}
 const auto a=app381::states(t,d,p,n.left),z=app381::states(t,d,p,n.right);for(unsigned s=0;s<4;++s){uint64_t x=1000000,y=1000000;for(unsigned q=0;q<4;++q){const auto l=a.v[q]+uint64_t(s!=q),r=z.v[q]+uint64_t(s!=q);if(l<x)x=l;if(r<y)y=r;}out.v[s]=x+y;}return out;}
inline objective score(const tree& t,const h::data& d){objective out{};for(unsigned p=0;p<5;++p){const auto r=app381::states(t,d,p,t.root);uint64_t free=1000000,total=1000000;for(unsigned s=0;s<4;++s){if(r.v[s]<free)free=r.v[s];const auto v=r.v[s]+uint64_t(s!=d.reference(p));if(v<total)total=v;}const auto ua=uint64_t(r.v[d.reference(p)]!=free);A381(total==free+ua);out.total+=(total*d.weights[p]);out.ua+=(ua*d.weights[p]);}const auto closed=h::score(t,d);A381(out.total==closed.total&&out.ua==closed.ua);return out;}
inline objective verify(const rs_fold& f,const h::data& d){h::observations(f,d);
 // Literal original bytes supplement the existing mask/class/rank oracle.
 for(unsigned leaf=0;leaf<304;++leaf){char expected_name[48]{};h::name(leaf,expected_name);const auto name=f.name(leaf);A381(name.size==::strlen(expected_name)&&!::memcmp(name.data,expected_name,name.size));}
 constexpr char identity[]="App379/ORIGINAL-H/five-weighted-patterns";const auto reference_id=f.observations().reference_identity();A381(reference_id.size==sizeof(identity)-1&&!::memcmp(reference_id.data,identity,sizeof(identity)-1));
 const auto t=h::snapshot(f);h::protected_clades(t,d.deep);const auto expected=app381::score(t,d);memory_budget scratch{64*mib};rs_score_metrics m{};error e{};A381(f.score({work},m,e,&scratch)&&m.completed&&m.score==expected.total&&m.ua_score==expected.ua&&!scratch.current());return expected;}
struct fixture {
 h::roles memory{};memory_budget backing{128*mib};tree source;h::data input{};unsigned group{};members part{};rs_fold carrier{};rs_local_domain owner{};
 explicit fixture(bool invariant=false,bool neutral=false,bool deep=false,uint64_t trials=12672320):source{h::literal(deep)},input{data(invariant,neutral,deep)}{
  h::initialize_carrier(carrier,backing,source,input);h::observations(carrier,input);group=invariant?0:h::choose_group(carrier);part=h::part_set(group);
  const auto truth=app381::score(source,input);A381(truth.ua==(invariant?39u:0u));uint64_t cuts[512]{};const auto n=h::required_cuts(carrier,source,cuts);rs_locus_trajectory_limits p{};error e{};A381(rs_large_locus_policy(1,calls(),p,e));p.search.local.max_trials=trials;
  const rs_conditional_port_spec plan[]{{b::cut(carrier,h::primary_set()),rs_conditional_port_role::mandatory},{b::cut(carrier,part),rs_conditional_port_role::mandatory}};rs_local_domain_metrics m{};
  A381(owner.initialize_experiment(carrier,plan,2,{101,1300},plan[0].carrier_cut,cuts,n,197,p,{1200000000000ULL,600000000071ULL,1300000000000ULL,600000000103ULL},memory.budgets(),memory.output(),m,e)&&m.score==truth.total&&m.ua==truth.ua);
 }
 ~fixture(){owner.reset();b::retire(carrier);A381(memory.empty()&&!backing.current());}
 void retire(){b::retire(carrier);}
};
inline rs_local_query_basis basis(const rs_local_domain& d){return base::basis(d);}
inline rs_local_domain_metrics inspect(const rs_local_domain& d){return base::inspect(d);}
inline rs_local_prepared_metrics prepared(const rs_local_domain& d){return base::prepared(d);}
inline bool terminal(const rs_local_prepared_metrics& m){for(unsigned i=0;i<m.starts&&i<8;++i){const auto s=m.start[i].stop;if(s==rs_local_refinement_stop::work_limit||s==rs_local_refinement_stop::trial_limit||s==rs_local_refinement_stop::key_limit)return true;}return false;}
inline rs_local_prepared_limits limits(rs_local_prepared_spr_policy p,uint64_t neighborhoods=3,uint64_t tile=2,uint64_t cap=work){return {calls(cap,tile),neighborhoods,1,16,p};}
inline rs_local_prepared_metrics begin(fixture& f,rs_local_prepared_spr_policy p=rs_local_prepared_spr_policy::best_complete,uint64_t neighborhoods=3,uint64_t tile=2,uint64_t cap=work){rs_local_prepared_start current{};rs_local_prepared_metrics m{};error e{};A381(f.owner.begin_prepared_refinement(basis(f.owner),base::port(f.owner,f.part),&current,1,limits(p,neighborhoods,tile,cap),m,e)&&m.open&&!m.seed_evaluations&&!m.candidates_scored);return m;}
inline rs_local_prepared_metrics step(fixture& f,uint64_t neighborhoods,uint64_t cuts,uint64_t cap=work,uint64_t tile=2,bool scalar=false){rs_local_prepared_metrics m{};error e{};const auto result=scalar?f.owner.advance_prepared_refinement(basis(f.owner),neighborhoods,calls(cap,tile),m,e):f.owner.advance_prepared_refinement(basis(f.owner),rs_local_prepared_quantum{neighborhoods,cuts},calls(cap,tile),m,e);A381(result!=rs_local_refinement_outcome::unavailable&&m.open);return m;}
inline rs_local_prepared_metrics publish(fixture& f,uint64_t tile=2){rs_local_prepared_metrics m{};error e{};A381(f.owner.publish_prepared_refinement(basis(f.owner),calls(work,tile),m,e)!=rs_local_refinement_outcome::unavailable&&m.published&&!m.open);return m;}
inline rs_local_prepared_metrics discard(fixture& f){rs_local_prepared_metrics m{};error e{};A381(f.owner.discard_prepared_refinement(m,e)&&!m.open&&!m.published&&!m.adopted);return m;}
inline void epoch(const rs_local_domain_metrics& a,const rs_local_domain_metrics& z){A381(a.loci==z.loci&&a.moves==z.moves&&a.starts==z.starts&&a.next_rng==z.next_rng&&a.allowances.work_limit==z.allowances.work_limit&&a.allowances.persistence_limit==z.allowances.persistence_limit&&a.allowances.persistence_spent==z.allowances.persistence_spent);}
inline void accounting(const rs_local_prepared_metrics& m){h::subset(m);A381(m.seed_evaluations<=1&&m.spr.candidates_scored<=m.candidates_scored);if(m.spr.pending){A381(m.open&&m.spr.yielded&&m.spr.next_cut!=none&&!m.completed&&!m.start[0].spr_plateau);}}
inline void same_numerical(const rs_local_prepared_metrics& a,const rs_local_prepared_metrics& z){A381(a.completed==z.completed&&a.starts==z.starts&&a.starts_started==z.starts_started&&a.starts_completed==z.starts_completed&&a.seed_evaluations==z.seed_evaluations&&a.candidates_scored==z.candidates_scored&&a.accepted_nni==z.accepted_nni&&a.accepted_spr==z.accepted_spr&&a.retained==z.retained&&a.spr_improving_prefixes==z.spr_improving_prefixes&&a.spr.candidates_scored==z.spr.candidates_scored&&a.spr.cuts_completed==z.spr.cuts_completed);
 const auto& x=a.start[0];const auto& y=z.start[0];A381(x.seed_total==y.seed_total&&x.seed_ua==y.seed_ua&&x.endpoint_total==y.endpoint_total&&x.endpoint_ua==y.endpoint_ua&&x.nni_attempted==y.nni_attempted&&x.nni_completed==y.nni_completed&&x.spr_attempted==y.spr_attempted&&x.spr_completed==y.spr_completed&&x.stop==y.stop&&x.outcome==y.outcome&&x.generator_draws==y.generator_draws&&x.generator_edits==y.generator_edits);}
inline void same_live(const rs_local_prepared_metrics& a,const rs_local_prepared_metrics& z){same_numerical(a,z);A381(a.open==z.open&&a.work==z.work&&a.copy_bytes==z.copy_bytes&&a.preparation_work==z.preparation_work&&a.search_work==z.search_work&&a.spr.pending==z.spr.pending&&a.spr.yielded==z.spr.yielded&&a.spr.neighborhood==z.spr.neighborhood&&a.spr.next_cut==z.spr.next_cut&&a.spr.neighborhood_cuts==z.spr.neighborhood_cuts&&a.spr.advances==z.spr.advances);}
struct move{uint64_t cut{},target{},total{},ua{};key endpoint{};};
struct oracle{move moves[256]{};size_t count{};uint64_t nni{},seed{},minimum{none};key best{},first{};uint64_t first_cut{none},first_pairs{},positive_cuts{};};
// Independent legal rooted SPR enumeration. Removal suppresses the old parent;
// insertion subdivides a residual edge. Exact member sets, not IDs or scores,
// map literal nodes to the public carrier's stable cut/target ordering.
inline oracle enumerate(const fixture& f){oracle out{};out.seed=app381::score(f.source,f.input).total;int parent[700]{};h::parents(f.source,parent);const auto free=base::node_for(f.source,h::part_set(f.group,0,8));
 for(size_t n=f.source.leaves;n<f.source.nodes.size();++n){const auto p=parent[n];if(p<0||!h::in_free(f.source,p,f.group))continue;const auto sibling=f.source.nodes[size_t(p)].left==int(n)?f.source.nodes[size_t(p)].right:f.source.nodes[size_t(p)].left;for(unsigned side=0;side<2;++side){auto t=f.source;auto& x=t.nodes[n];const auto child=side?x.right:x.left;(side?x.right:x.left)=sibling;h::replace(t,p,sibling,child);A381(app381::score(t,f.input).total>=out.seed);++out.nni;}}
 for(size_t cut=0;cut<f.source.nodes.size();++cut){if(int(cut)==free||!h::in_free(f.source,int(cut),f.group))continue;const auto p=parent[cut],sibling=f.source.nodes[size_t(p)].left==int(cut)?f.source.nodes[size_t(p)].right:f.source.nodes[size_t(p)].left;const auto cm=b::members(f.source,int(cut));
  for(size_t target=0;target<f.source.nodes.size();++target){if(int(target)==p||int(target)==sibling||!h::in_free(f.source,int(target),f.group))continue;const auto tm=b::members(f.source,int(target));bool inside=true;for(auto z:tm){bool found=false;for(auto c:cm)found|=c==z;inside&=found;}if(inside)continue;
   auto t=f.source;h::replace(t,parent[p],p,sibling);int current[700]{};for(auto& z:current)z=-1;const auto visit=[&](auto&& self,int id)->void{const auto& n=t.nodes[size_t(id)];if(n.leaf>=0)return;current[n.left]=current[n.right]=id;self(self,n.left);self(self,n.right);};visit(visit,t.root);A381(current[target]>=0);h::replace(t,current[target],int(target),p);t.nodes[size_t(p)].left=int(cut);t.nodes[size_t(p)].right=int(target);const auto value=app381::score(t,f.input);A381(out.count<256);out.moves[out.count++]={b::cut(f.carrier,cm),b::cut(f.carrier,tm),value.total,value.ua,h::local_key(t,f.group)};
  }}
 for(size_t i=0;i<out.count;++i)for(size_t j=i+1;j<out.count;++j)if(out.moves[j].cut<out.moves[i].cut||(out.moves[j].cut==out.moves[i].cut&&out.moves[j].target<out.moves[i].target)){const auto x=out.moves[i];out.moves[i]=out.moves[j];out.moves[j]=x;}
 for(size_t i=0;i<out.count;){size_t end=i;while(end<out.count&&out.moves[end].cut==out.moves[i].cut)++end;uint64_t best=out.seed;size_t chosen=i;for(size_t j=i;j<end;++j){if(out.moves[j].total<best){best=out.moves[j].total;chosen=j;}if(out.moves[j].total<out.minimum){out.minimum=out.moves[j].total;out.best=out.moves[j].endpoint;}}
  ++out.positive_cuts;if(out.first_cut==none&&best<out.seed){out.first_cut=out.moves[i].cut;out.first=out.moves[chosen].endpoint;out.first_pairs=end;}i=end;
 }A381(out.count&&out.nni&&out.positive_cuts>2);if(!f.input.invariant&&!f.input.neutral)A381(out.minimum<out.seed&&out.first_cut!=none);return out;
}
struct values{key keys[64]{};objective scores[64]{};size_t count{};};
inline values language(const rs_local_domain& d,unsigned group,const h::data& input){error e{};const auto* chart=d.language_view(e);A381(chart);const auto primary=base::port(d,h::primary_set()),part=base::port(d,h::part_set(group));rs_conditional_port_metrics pm{};A381(chart->inspect_port(part,pm,e)&&pm.partitions==1);rs_conditional_partition_metrics split{};A381(chart->inspect_partition(part,0,split,e)&&split.slot_leaves[0]==8&&split.slot_leaves[1]==93&&split.slot_contexts[1]==1&&split.slot_contexts[0]<=64);values out{};
 for(uint64_t n=0;n<split.slot_contexts[0];++n){memory_budget output{64*mib},scratch{64*mib};{rs_fold fold{};rs_conditional_chart_choice word[]{{primary,0,0,0},{part,0,n,0}};rs_conditional_chart_query_metrics m{};A381(chart->display(word,2,fold,{.memory=&output,.max_nodes=100000,.max_edges=400000},scratch,calls(),m,e)&&m.completed&&m.verified);out.keys[out.count]=h::local_key(h::snapshot(fold),group);out.scores[out.count]=verify(fold,input);for(size_t i=0;i<out.count;++i)A381(!base::equal(out.keys[i],out.keys[out.count]));++out.count;}A381(!output.current()&&!scratch.current());}A381(pm.active_words_available&&pm.active_words==out.count);return out;}
inline void same_values(const values& a,const values& z){A381(a.count==z.count);for(size_t i=0;i<a.count;++i){unsigned found=0;for(size_t j=0;j<z.count;++j)found+=base::equal(a.keys[i],z.keys[j])&&a.scores[i].total==z.scores[j].total&&a.scores[i].ua==z.scores[j].ua;A381(found==1);}}
inline void report(const char* label,const rs_local_prepared_metrics& m){accounting(m);::printf("App381 %s W=%llu copies=%llu candidates=%llu seeds=%llu SPR_candidates=%llu cuts=%llu neighborhood=%llu next_cut=%llu neighborhood_cuts=%llu advances=%llu pending=%u spr_attempts=%llu nni_attempts=%llu accepted_spr=%llu\n",label,(unsigned long long)m.work,(unsigned long long)m.copy_bytes,(unsigned long long)m.candidates_scored,(unsigned long long)m.seed_evaluations,(unsigned long long)m.spr.candidates_scored,(unsigned long long)m.spr.cuts_completed,(unsigned long long)m.spr.neighborhood,(unsigned long long)m.spr.next_cut,(unsigned long long)m.spr.neighborhood_cuts,(unsigned long long)m.spr.advances,unsigned(m.spr.pending),(unsigned long long)m.start[0].spr_attempted,(unsigned long long)m.start[0].nni_attempted,(unsigned long long)m.accepted_spr);}
inline void save(fixture& f,const char* file){memory_budget writer{uint64_t{1}<<30},raw{64*mib},fold{64*mib},io{64*mib};rs_local_domain_persistence_metrics m{};error e{};A381(f.owner.checkpoint(file,{&writer,&raw,&fold,&f.memory.scratch},io,base::persistence(),m,e)&&m.published&&!writer.current()&&!raw.current()&&!fold.current()&&!io.current());}
// Actual inclusive owner J is read independently from a fully framed closed
// archive. This uses the CLOSED fresh-large reader (epoch kind2), never the
// continued-large kind3 matcher. Expected counts are caller-supplied manual
// completions, not reconstructed from the producer's report or archive.
struct joint_expected {uint64_t acquisition{},old_candidates{},old_seeds{},prepared_candidates{},prepared_seeds{};};
struct joint_receipt {uint64_t actual{},base{},old_candidates{},old_seeds{},prepared_candidates{},prepared_seeds{};};
inline joint_receipt joint_file(const char* file,joint_expected expected,const rs_local_prepared_summary* summary=nullptr){namespace w=large377_wire;w::bytes bytes{};A381(w::old::read(file,bytes));const auto l=w::parse(bytes,2);A381(l.valid&&l.version==3&&l.tag==2&&w::e(l,1)==3&&w::e(l,36)==2&&w::r(l,2)==1);
 uint64_t prepared{},base{},old{},joint{};A381(checked_add(expected.prepared_candidates,expected.prepared_seeds,prepared)&&checked_add(expected.acquisition,prepared,base)&&checked_add(expected.old_candidates,expected.old_seeds,old)&&checked_add(base,old,joint));
 A381(w::r(l,3)==base&&w::r(l,36)==expected.old_candidates&&w::r(l,91)==expected.old_seeds&&w::r(l,108)==expected.prepared_candidates&&w::r(l,109)==expected.prepared_seeds);
 uint64_t actual{};A381(checked_add(w::r(l,3),w::r(l,36),actual)&&checked_add(actual,w::r(l,91),actual)&&actual==joint&&actual<=w::e(l,25));
 // Every fixture in this packet has a fresh, acquisition-free owner. Its
 // prepared trials must never be copied into acquired-locus moves/RNG rows.
 A381(!expected.acquisition&&!w::e(l,9)&&!w::e(l,10)&&!w::e(l,11)&&!w::e(l,31));
 if(summary)A381(w::matches(l,*summary));const joint_receipt out{actual,w::r(l,3),w::r(l,36),w::r(l,91),w::r(l,108),w::r(l,109)};w::old::release(bytes);
 ::printf("App381 v2 actual inclusive owner J=%llu base_A_plus_P=%llu old_candidates=%llu old_seeds=%llu prepared_candidates=%llu prepared_seeds=%llu epoch_kind=2\n",(unsigned long long)out.actual,(unsigned long long)out.base,(unsigned long long)out.old_candidates,(unsigned long long)out.old_seeds,(unsigned long long)out.prepared_candidates,(unsigned long long)out.prepared_seeds);return out;
}
struct joint_path {char value[64]{};joint_path(){constexpr char pattern[]="/tmp/App381-v2-J-XXXXXX";::memcpy(value,pattern,sizeof pattern);const auto fd=::mkstemp(value);A381(fd>=0&&!::close(fd)&&!::unlink(value));}~joint_path(){if(*value)::unlink(value);}};
inline joint_receipt joint_checkpoint(fixture& f,joint_expected expected,const rs_local_prepared_summary* summary=nullptr){joint_path path{};save(f,path.value);return joint_file(path.value,expected,summary);}
inline workspace_options options(){auto o=b::workspace_options();o.aggregate_bytes=16ULL<<30;o.max_search_nodes=100000;return o;}
inline rs_local_domain_metrics inspect(workspace& w,rs_local_domain_handle h){resident_rs_local_domain_report r{};error e{};A381(w.inspect_rs_local_domain(h,r,e));return r.domain;}
inline rs_local_prepared_metrics prepared(workspace& w,rs_local_domain_handle h){resident_rs_local_prepared_report r{};error e{};A381(w.inspect_rs_local_prepared_refinement(h,r,e));return r.prepared;}
inline joint_receipt joint_checkpoint(workspace& w,rs_local_domain_handle owner,joint_expected expected,const rs_local_prepared_summary* summary=nullptr){joint_path path{};resident_rs_local_persistence_report m{};error e{};A381(w.checkpoint_rs_local_domain(owner,path.value,base::persistence(),m,e)&&m.persistence.published);return joint_file(path.value,expected,summary);}
inline bool script(workspace& w,const char* source,FILE* output=nullptr,uint64_t expected=1){memory_budget arena{16*mib};command_frontend frontend{arena};error e{};const byte_view text{reinterpret_cast<const uint8_t*>(source),::strlen(source),0};if(!frontend.begin(text,e)||frontend.refine(1,e)!=parse_status::ready)return false;FILE* f=output?output: ::tmpfile();A381(f);dispatch_result d{};const bool ok=frontend.dispatch(w,f,d,e);if(!output)A381(!::fclose(f));A381(d.committed_commands==expected);return ok;}
} // namespace app381

