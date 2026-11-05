// Independent C319/App351 original: frozen public declarations and closed fixtures.
// No selected producer implementation/private header/diff is an input.
#include "rs_chart_optimize_fixture.hpp"
#include <ogi_phylo/rs_chart_session.hpp>
#include <ogi_phylo/rs_chart_execution.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi/new.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace g=rs_chart_optimize_test;namespace p=rs_chart_prefix_test;namespace f=rs_chart_test;namespace b=rs_scaffold_test;
constexpr uint64_t none=__UINT64_MAX__,bytes_cap=64*f::mib,work_cap=5294967296ULL;
constexpr unsigned leaves=12,sites=24;
const char* stage="setup";uint64_t full_checks{},calls{},parallel_calls{},tail_calls{},denials{},saved{},restored{};
[[noreturn]] void fail(const char*x,int line){fprintf(stderr,"chart parallel:%d %s stage=%s calls=%llu parallel=%llu tails=%llu denials=%llu\n",line,x,stage,(unsigned long long)calls,(unsigned long long)parallel_calls,(unsigned long long)tail_calls,(unsigned long long)denials);abort();}
#define CHECK(x) do{if(!(x))fail(#x,__LINE__);}while(false)
load_options output(memory_budget& m,storage_backend backend=storage_backend::chain){return {.memory=&m,.storage=backend,.force_hash_collisions=true};}
rs_chart_session_limits limits(uint64_t cap=work_cap,uint64_t prefixes=4294967396ULL,uint64_t witnesses=4294967297ULL){rs_chart_session_limits l{};l.family.kernel.work.max_work=cap;l.family.kernel.tile_classes=4;l.max_prefixes=prefixes;l.max_extra_witnesses=witnesses;return l;}
void retire(rs_fold& x){x.~rs_fold();::new(static_cast<void*>(&x))rs_fold{};CHECK(!x.usable());}
struct datum{
 uint8_t reference[sites]{},mask[leaves][sites]{};const char* identity="chart-parallel-literal24-v1";
 explicit datum(bool ambiguity=false){constexpr unsigned pair[8][2]{{0,1},{0,2},{0,3},{1,0},{1,2},{1,3},{2,0},{2,1}};
  for(unsigned k=0;k<8;++k){const auto a=pair[k][0],z=pair[k][1];for(unsigned s=0;s<3;++s){reference[3*k+s]=uint8_t(a);for(unsigned l=0;l<leaves;++l){const unsigned state=s<2?(l%3<2?z:a):(l%3?z:a);mask[l][3*k+s]=uint8_t(1u<<state);}}}
  if(ambiguity){mask[0][0]|=uint8_t(1u<<reference[0]);identity="chart-parallel-ambiguity24-v1";}
 }
};
bool graph_input(graph& out,memory_budget& memory,const b::tree&t,const datum&d){
 uint64_t strings=sites+strlen(d.identity),alleles{};char names[leaves][32]{};
 for(unsigned l=0;l<leaves;++l){b::name(l,names[l]);strings+=strlen(names[l]);for(unsigned s=0;s<sites;++s)alleles+=b::population(d.mask[l][s]);}
 error e{};CHECK(out.initialize({.nodes=t.count+1,.edges=t.count,.mutations=leaves*sites,.alleles=alleles,.strings=strings,.samples=leaves},output(memory),e));
 for(unsigned s=0;s<sites;++s)out.strings[s]=uint8_t("ACGT"[d.reference[s]]);out.reference_sequence={0,sites};uint64_t text=sites;out.reference_id={text,strlen(d.identity)};
 for(size_t i=0;i<strlen(d.identity);++i)out.strings[text++]=uint8_t(d.identity[i]);
 for(unsigned l=0;l<leaves;++l){out.samples[l]={text,strlen(names[l])};for(size_t i=0;i<strlen(names[l]);++i)out.strings[text++]=uint8_t(names[l][i]);auto&n=out.nodes[l+1];n.samples_begin=l;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=out.samples[l];}
 uint64_t edges{},mutations{},values{};auto edge=[&](unsigned parent,int child,unsigned side){auto&o=out.edges[edges];o={.source_id=int64_t(7101+17*edges),.parent=parent,.child=uint64_t(child)+1,.clade=side,.mutation_begin=mutations,.weight=11};++edges;const auto leaf=t.nodes[unsigned(child)].leaf;if(leaf<0)return;
  for(unsigned s=0;s<sites;++s){const auto mask=d.mask[unsigned(leaf)][s];out.mutations[mutations++]={.position=int32_t(s+1),.parent=int32_t(d.reference[s]),.reference=int32_t(d.reference[s]),.has_reference=true,.alleles_begin=values,.allele_count=b::population(mask)};for(unsigned state=0;state<4;++state)if(mask&(1u<<state))out.alleles[values++]=int32_t(state);++o.mutation_count;}};
 edge(0,t.root,0);for(unsigned id=t.leaves;id<t.count;++id){edge(id+1,t.nodes[id].left,0);edge(id+1,t.nodes[id].right,1);}
 CHECK(edges==t.count&&mutations==leaves*sites&&values==alleles&&text==strings);return finalize_graph(out,output(memory),e);
}
void initialize(rs_fold&out,memory_budget&m,const b::tree&t,const datum&d,storage_backend backend=storage_backend::chain){memory_budget raw{bytes_cap};graph input{};error e{};rs_fold_metrics report{};CHECK(graph_input(input,raw,t,d)&&out.initialize(input,output(m,backend),rs_normalization::input_order_left_comb,{},report,e));}
struct whole_score{uint64_t total{},ua{},closed[sites]{};};
whole_score ordinary(const b::tree&t,const datum&d){whole_score r{};constexpr uint64_t inf=uint64_t{1}<<50;
 for(unsigned s=0;s<sites;++s){uint64_t c[64][4]{};CHECK(t.count<=64);for(unsigned id=0;id<t.count;++id){const auto&n=t.nodes[id];for(unsigned state=0;state<4;++state){if(n.leaf>=0){c[id][state]=d.mask[unsigned(n.leaf)][s]&(1u<<state)?0:inf;continue;}CHECK(unsigned(n.left)<id&&unsigned(n.right)<id);uint64_t x=inf,y=inf;for(unsigned k=0;k<4;++k){const auto a=c[unsigned(n.left)][k]+uint64_t(k!=state),b=c[unsigned(n.right)][k]+uint64_t(k!=state);if(a<x)x=a;if(b<y)y=b;}c[id][state]=x+y;}}
  uint64_t minimum=inf,closed=inf;for(unsigned k=0;k<4;++k){const auto v=c[unsigned(t.root)][k];if(v<minimum)minimum=v;const auto w=v+uint64_t(k!=d.reference[s]);if(w<closed)closed=w;}r.closed[s]=closed;r.total+=closed;r.ua+=c[unsigned(t.root)][d.reference[s]]!=minimum;
 }return r;
}
unsigned observations(const rs_fold&v,const datum&d){CHECK(v.observations().leaf_count()==leaves&&v.observations().site_count()==sites);const auto id=v.observations().reference_identity();CHECK(id.size==strlen(d.identity)&&!memcmp(id.data,d.identity,id.size));
 unsigned reps[sites]{},weights[sites]{},map[sites]{},classes{};error e{};
 for(unsigned s=0;s<sites;++s){unsigned k{};for(;k<classes;++k){bool eq=d.reference[s]==d.reference[reps[k]];for(unsigned l=0;l<leaves;++l)eq=eq&&d.mask[l][s]==d.mask[l][reps[k]];if(eq)break;}if(k==classes)reps[classes++]=s;++weights[k];map[s]=k;}
 CHECK(v.observations().class_count()==classes);
 for(unsigned l=0;l<leaves;++l){char wanted[32]{};b::name(l,wanted);const auto name=v.name(l);CHECK(name.size==strlen(wanted)&&!memcmp(name.data,wanted,name.size));for(unsigned s=0;s<sites;++s){uint8_t mask{};CHECK(v.mask(l,s+1,mask,e)&&mask==d.mask[l][s]);}}
 for(unsigned k=0;k<classes;++k){const auto*c=v.observations().class_info(k);CHECK(c&&c->representative_site==reps[k]+1&&c->weight==weights[k]&&c->reference==d.reference[reps[k]]);}for(unsigned s=0;s<sites;++s)CHECK(v.observations().site_class(s+1)==map[s]);return classes;
}
void verify_whole(const rs_fold&v,const b::tree&t,const datum&d,uint64_t total,uint64_t ua){const auto score=ordinary(t,d);CHECK(score.total==total&&score.ua==ua&&v.usable()&&v.node_count()==t.count);b::topology(v,v.root(),t,t.root);observations(v,d);memory_budget q{bytes_cap};error e{};rs_score_metrics r{};CHECK(v.score({},r,e,&q)&&r.completed&&r.score==total&&r.ua_score==ua&&!q.current()&&!q.scratch_current());++full_checks;}
#define OPT_NUM(F) F(max_prefixes) F(max_extra_witnesses) F(work) F(setup_work) F(control_work) F(restore_work) F(bound_work) F(witness_work) F(prefix_transactions) F(dp_attempts) F(bounds_completed) F(pruned_prefixes) F(exact_leaves_completed) F(identity_skipped) F(max_prefix_depth) F(bound_tiles) F(bound_classes_completed) F(bound_node_class_cells) F(provisional_gains) F(witness_attempts) F(emission_attempts) F(emissions_completed) F(whole_score_attempts) F(whole_scores_completed) F(improvements) F(seed_emission_attempts) F(seed_emissions_completed) F(seed_score_attempts) F(seed_scores_completed) F(verification_work) F(lower_bound) F(upper_bound) F(selected_derivation) F(materialized_nodes) F(materialized_clade_members) F(topology_copy_bytes) F(source_copy_bytes) F(extra_copy_bytes) F(prefix_trace_rows) F(trace_copy_bytes) F(trace_capacity_bytes) F(trace_charge_bytes)
#define CHART_NUM(F) F(work) F(selection_work) F(selection_compatibility_work) F(selection_copy_bytes) F(min_leaves) F(max_leaves) F(candidates) F(common_ports) F(excluded_ports) F(maximal_ports) F(nested_ports) F(max_depth) F(covered_leaves) F(outside_leaves) F(carrier_nodes) F(source_maps) F(source_map_nodes) F(source_map_matches) F(hierarchy_work) F(source_map_work) F(context_nodes) F(child_references) F(source_copy_bytes) F(trace_copy_bytes) F(trace_capacity_bytes) F(trace_charge_bytes) F(unique_whole_count)
#define SCAFFOLD_NUM(F) F(part_count) F(parts_completed) F(source_count) F(sources_checked) F(pinned_sources) F(classes) F(sites) F(logical_leaves) F(partitions) F(slot_options) F(derivations) F(compiled_nodes) F(compiled_partitions) F(compiled_slots) F(compiled_alternatives) F(work) F(binding_work) F(compile_work) F(seed_work) F(envelope_work) F(fixed_work) F(selected_work) F(control_work) F(verification_work) F(envelope_tiles) F(envelope_classes_completed) F(envelope_node_class_cells) F(fixed_tiles) F(fixed_classes_completed) F(fixed_node_class_cells) F(max_tile_classes) F(lower_bound) F(upper_bound) F(fixed_total) F(materialized_nodes) F(materialized_clade_members) F(topology_copy_bytes) F(source_copy_bytes) F(trace_copy_bytes) F(trace_capacity_bytes) F(trace_charge_bytes)
#define SCORE_NUM(F) F(nodes) F(edges) F(physical_leaves) F(logical_leaves) F(payloads) F(sites) F(classes) F(observation_entries) F(work) F(score) F(ua_score) F(row_scan_work) F(pattern_work) F(pattern_entries) F(pattern_probes) F(pattern_comparisons) F(pattern_scratch_bytes) F(row_prepare_work) F(row_active_entries) F(row_state_updates) F(row_sort_comparisons) F(row_peak_active) F(row_state_bytes) F(row_active_bytes) F(row_snapshot_bytes)
void same_score(const rs_score_metrics&a,const rs_score_metrics&z){
#define F(n) CHECK(a.n==z.n);
 SCORE_NUM(F)
#undef F
 CHECK(a.status==z.status&&a.resolution==z.resolution&&a.prepared==z.prepared&&a.completed==z.completed);}
void same_scaffold(const rs_scaffold_metrics&a,const rs_scaffold_metrics&z){
#define F(n) CHECK(a.n==z.n);
 SCAFFOLD_NUM(F)
#undef F
 CHECK(a.status==z.status&&a.outcome==z.outcome&&a.domain_complete==z.domain_complete&&a.count_available==z.count_available&&a.lower_bound_available==z.lower_bound_available&&a.fixed_complete==z.fixed_complete&&a.requested_identity==z.requested_identity&&a.requested_complete==z.requested_complete&&a.returned_identity==z.returned_identity&&a.witness_verified==z.witness_verified&&a.completed==z.completed&&a.equal_bounds==z.equal_bounds&&a.cancelled==z.cancelled);same_score(a.seed_verification,z.seed_verification);same_score(a.selected_verification,z.selected_verification);same_score(a.verification,z.verification);}
void same_chart(const rs_chart_metrics&a,const rs_chart_metrics&z){
#define F(n) CHECK(a.n==z.n);
 CHART_NUM(F)
#undef F
 CHECK(a.selected_by_band==z.selected_by_band&&a.selection_completed==z.selection_completed&&a.unique_whole_count_available==z.unique_whole_count_available&&a.cancelled==z.cancelled);same_scaffold(a.bounds,z.bounds);}
void same_search(const rs_chart_optimize_metrics&a,const rs_chart_optimize_metrics&z){
#define F(n) CHECK(a.n==z.n);
 OPT_NUM(F)
#undef F
 CHECK(a.status==z.status&&a.outcome==z.outcome&&a.stop==z.stop&&a.stop_error.code==z.stop_error.code&&a.stop_error.offset==z.stop_error.offset&&a.selected_derivation_available==z.selected_derivation_available&&a.lower_bound_available==z.lower_bound_available&&a.returned_identity==z.returned_identity&&a.witness_verified==z.witness_verified&&a.completed==z.completed&&a.optimal==z.optimal&&a.improved==z.improved&&a.cancelled==z.cancelled);same_chart(a.initial,z.initial);same_score(a.verification,z.verification);}
void same(const rs_chart_session_metrics&a,const rs_chart_session_metrics&z,bool advances=true){CHECK(a.phase==z.phase&&a.work==z.work&&a.admission_work==z.admission_work&&a.prefixes_completed==z.prefixes_completed&&a.next_depth==z.next_depth&&a.next_ordinal==z.next_ordinal&&a.retained_budget==z.retained_budget);if(advances)CHECK(a.advances==z.advances);same_search(a.search,z.search);}
rs_chart_session_metrics inspect(const rs_chart_session&s){rs_chart_session_metrics m{};error e{};CHECK(s.inspect(m,e));return m;}
void accounting(const rs_chart_session_metrics&m,uint64_t cap=work_cap){const auto&r=m.search;CHECK(m.admission_work&&m.work==m.admission_work+r.work&&m.work<=cap);CHECK(r.work==r.initial.work+r.setup_work+r.control_work+r.restore_work+r.bound_work+r.witness_work);CHECK(r.verification_work<=r.initial.bounds.seed_work+r.witness_work);CHECK(r.witness_verified&&r.verification.completed&&r.verification.score==r.upper_bound&&m.retained_budget>=1&&m.retained_budget<=2);CHECK(!r.prefix_trace_rows&&!r.trace_copy_bytes&&!r.trace_capacity_bytes&&!r.trace_charge_bytes);CHECK(m.prefixes_completed<=r.prefix_transactions&&r.dp_attempts<=r.prefix_transactions&&r.bounds_completed<=r.dp_attempts&&r.improvements<=r.whole_scores_completed&&r.whole_scores_completed<=r.witness_attempts);CHECK(r.source_copy_bytes==r.initial.source_copy_bytes+r.extra_copy_bytes);if(m.phase==rs_chart_session_phase::paused)CHECK(m.next_depth&&m.next_depth<=r.initial.bounds.part_count&&!r.completed&&r.stop==rs_chart_optimize_stop::none);else CHECK(!m.next_depth&&!m.next_ordinal);if(r.completed)CHECK(r.optimal&&r.outcome==rs_scaffold_outcome::complete&&r.lower_bound==r.upper_bound&&(r.stop==rs_chart_optimize_stop::root_bound||r.stop==rs_chart_optimize_stop::exhausted));}

struct ref_row{uint64_t depth{},ordinal{},lower{},after{},ua{},rank{},pruned{},exact{},gain{};};
struct reference{
 p::finite domain{};datum data;whole_score table[256]{};ref_row rows[128]{};unsigned digits[6]{};uint64_t count{},upper{},ua{},winner{},pruned{},exact{},gains{};
 explicit reference(bool ambiguous=false):data(ambiguous){domain=p::six(true);domain.swapped=true;const auto seed=ordinary(b::display(15),data);upper=seed.total;ua=seed.ua;
  for(unsigned rank=0;rank<256;++rank){unsigned d[6]{};p::decode(domain,6,rank,d);table[rank]=ordinary(g::whole(domain,d),data);}uint64_t best=none,best_rank{};for(unsigned r=0;r<256;++r)if(table[r].total<best){best=table[r].total;best_rank=r;}
  if(!ambiguous)CHECK(best_rank==51&&seed.total==112&&seed.ua==16&&best==104&&table[best_rank].ua==8);
  visit(0,0,true);CHECK(upper==best&&winner==best_rank);if(!ambiguous)CHECK(count==22&&pruned==13&&exact==2&&ua==8&&gains==1);
 }
 uint64_t lower(unsigned depth)const{uint64_t minima[sites];for(auto&v:minima)v=none;for(unsigned r=0;r<256;++r){unsigned d[6]{};p::decode(domain,6,r,d);bool matches=true;for(unsigned j=0;j<depth;++j)matches=matches&&digits[j]==d[j];if(!matches)continue;for(unsigned s=0;s<sites;++s)if(table[r].closed[s]<minima[s])minima[s]=table[r].closed[s];}uint64_t total{};for(auto v:minima){CHECK(v!=none);total+=v;}return total;}
 void visit(unsigned depth,uint64_t rank,bool identity){for(unsigned digit=0;digit<domain.radix[depth];++digit){digits[depth]=digit;const bool id=identity&&!digit,leaf=depth==5;if(id&&leaf)continue;const auto bound=lower(depth+1);CHECK(count<128);auto&r=rows[count++];r.depth=depth+1;r.ordinal=digit;r.rank=rank*domain.radix[depth]+digit;r.lower=bound;r.pruned=bound>=upper;r.exact=leaf;pruned+=r.pruned;exact+=r.exact;if(!r.pruned&&leaf){CHECK(table[r.rank].total==bound&&bound<upper);upper=bound;ua=table[r.rank].ua;winner=r.rank;r.gain=1;++gains;}r.after=upper;r.ua=ua;if(!r.pruned&&!leaf)visit(depth+1,r.rank,id);}}
 void progress(const rs_chart_session_metrics&m)const{const auto n=m.prefixes_completed;CHECK(n<=count&&m.search.prefix_transactions==n&&m.search.dp_attempts==n&&m.search.bounds_completed==n);const auto seed=ordinary(b::display(15),data);CHECK(m.search.upper_bound==(n?rows[n-1].after:seed.total)&&m.search.verification.ua_score==(n?rows[n-1].ua:seed.ua));if(n<count)CHECK(m.phase==rs_chart_session_phase::paused&&m.next_depth==rows[n].depth&&m.next_ordinal==rows[n].ordinal);else CHECK(m.phase==rs_chart_session_phase::complete&&m.search.completed&&m.search.optimal&&!m.next_depth&&!m.next_ordinal&&m.search.stop==rs_chart_optimize_stop::exhausted);}
};
struct pool{
 memory_budget& memory;sampling_executor executor{};sampling_executor_plan plan{};sampling_batch_options options{};
 pool(memory_budget&m,unsigned workers):memory(m){options.memory=&memory;options.workers=workers;options.aggregate_owned_bytes=512*f::mib;error e{};CHECK(sampling_executor::requirements(workers,options,plan,e)&&plan.owned_bytes&&executor.initialize(workers,options,e));CHECK(memory.current()==plan.owned_bytes);}
};
void execution(const rs_chart_execution_metrics&r,uint64_t charged,unsigned lanes,const pool&pool,bool want_parallel,bool nofit=false){
 CHECK(r.attempted&&r.completed&&r.workers_used<=pool.options.workers&&r.lanes_peak<=lanes&&r.peak_active_jobs<=lanes);
 CHECK(r.planning_work>=2*r.submitted&&r.planning_work+r.kernel_work+r.reduction_work+r.parallel_tiles+r.serial_tiles<=charged);
 if(r.parallel_tiles){++parallel_calls;CHECK(r.prepared&&r.workers_used==pool.options.workers&&r.lanes_peak==lanes&&r.submitted==lanes*r.parallel_tiles&&r.succeeded==r.submitted&&!r.failed&&r.peak_active_jobs&&r.joined&&r.drained&&r.joins&&r.drains&&r.kernel_work&&r.reduction_work&&r.planning_work&&r.scratch_peak_bytes);CHECK(r.runtime_control_bytes==pool.plan.owned_bytes&&r.runtime_stack_bytes==pool.plan.runtime.stack_bytes);}
 if(want_parallel)CHECK(r.parallel_tiles&&r.lanes_peak==lanes);
 if(nofit)CHECK(!r.parallel_tiles&&!r.submitted&&!r.planning_work&&r.serial_fallback);
 if(r.serial_tail_tiles)++tail_calls;
}
bool start(rs_chart_session&s,const rs_fold&c,const rs_fold*const*src,memory_budget&a,memory_budget&bmem,memory_budget&domain,memory_budget&q,pool&pool,unsigned lanes,rs_chart_session_metrics&m,rs_chart_execution_metrics&x,error&e,rs_chart_session_limits l=limits(),storage_backend backend=storage_backend::chain,uint64_t scratch=bytes_cap){++calls;return s.begin_parallel(c,src,1,{3,6},output(a,backend),bmem,domain,q,l,pool.executor,{lanes,scratch},m,x,e);}
bool step(rs_chart_session&s,uint64_t quota,pool&pool,unsigned lanes,rs_chart_session_metrics&m,rs_chart_execution_metrics&x,error&e,uint64_t scratch=bytes_cap,ogi::stop_token token={}){++calls;return s.advance_parallel(quota,pool.executor,{lanes,scratch},m,x,e,token);}
void provider(const char*dir){datum d;char path[1024]{};for(unsigned i=0;i<2;++i){memory_budget raw{bytes_cap},writer{bytes_cap};{graph in{};CHECK(graph_input(in,raw,b::display(i?0:15),d));CHECK(snprintf(path,sizeof path,"%s/%s.pb",dir,i?"donor":"carrier")>0);error e{};CHECK(save_native(in,path,writer,e));}CHECK(!raw.current()&&!writer.current());}
 CHECK(snprintf(path,sizeof path,"%s/literal-inputs.json",dir)>0);FILE*out=fopen(path,"wx");CHECK(out);fprintf(out,"{\"leaf_count\":12,\"site_count\":24,\"class_count\":16,\"reference_identity\":\"%s\",\"reference_states\":[",d.identity);for(unsigned s=0;s<sites;++s)fprintf(out,"%s%u",s?",":"",unsigned(d.reference[s]));fputs("],\"masks\":[",out);for(unsigned l=0;l<leaves;++l){fputs(l?",[":"[",out);for(unsigned s=0;s<sites;++s)fprintf(out,"%s%u",s?",":"",unsigned(d.mask[l][s]));fputc(']',out);}fputs("],\"names\":[",out);for(unsigned l=0;l<leaves;++l){char name[32]{};b::name(l,name);fprintf(out,"%s\"%s\"",l?",":"",name);}fputs("],\"carrier_bits\":15,\"donor_bits\":0}\n",out);CHECK(!fclose(out));puts("parallel literal provider24sites16classes:PASS");
}
void matrix(){
 stage="actual numeric 16columns tile4 workers1/2/4; repeated lanes and immutable source retirement";
 reference truth;constexpr unsigned lanes[]{1,2,4,4};constexpr uint64_t quotas[]{7,7,1,none};
 for(unsigned variant=0;variant<4;++variant){const auto backend=variant==3?storage_backend::cdra:storage_backend::chain;memory_budget source{bytes_cap},a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap},executor_memory{32*f::mib};
  {rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),truth.data,backend);initialize(donor,source,b::display(),truth.data,backend);CHECK(observations(carrier,truth.data)==16);const rs_fold*inputs[]{&donor};rs_chart_session s{};rs_chart_session_metrics m{};error e{};
   {pool runtime{executor_memory,lanes[variant]};rs_chart_execution_metrics x{};CHECK(start(s,carrier,inputs,a,alt,d,q,runtime,lanes[variant],m,x,e,limits(),backend));truth.progress(m);accounting(m);execution(x,m.work,lanes[variant],runtime,lanes[variant]>1);CHECK(m.search.initial.bounds.classes==16&&m.search.initial.bounds.sites==24&&m.search.initial.bounds.lower_bound==96&&m.search.initial.bounds.upper_bound==112);
    const auto before=m;const auto qc=q.current(),dc=d.current(),ec=executor_memory.current();CHECK(step(s,0,runtime,lanes[variant],m,x,e));same(m,before);CHECK(!x.parallel_tiles&&!x.submitted&&!x.kernel_work&&!x.reduction_work&&!x.planning_work&&q.current()==qc&&d.current()==dc&&executor_memory.current()==ec);
    retire(carrier);retire(donor);while(m.phase==rs_chart_session_phase::paused){const auto old=m;CHECK(step(s,quotas[variant],runtime,lanes[variant],m,x,e));CHECK(m.prefixes_completed-old.prefixes_completed<=quotas[variant]);truth.progress(m);accounting(m);execution(x,m.work-old.work,lanes[variant],runtime,lanes[variant]>1);CHECK(executor_memory.current()==runtime.plan.owned_bytes);}
    CHECK(m.search.upper_bound==104&&m.search.verification.ua_score==8&&m.search.selected_derivation_available&&m.search.selected_derivation==51&&m.search.pruned_prefixes==13&&m.search.exact_leaves_completed==2&&m.search.improvements==1&&m.retained_budget==2);
    const auto done=m;CHECK(step(s,1,runtime,lanes[variant],m,x,e));same(m,done);CHECK(!x.parallel_tiles&&!x.submitted&&!x.kernel_work&&!x.planning_work);
   }CHECK(!executor_memory.current());rs_fold out{},alias{};CHECK(s.finish(out,m,e)&&alias.share_from(out,e));s.reset();CHECK(!d.current()&&!q.current());verify_whole(out,b::display(),truth.data,104,8);retire(out);verify_whole(alias,b::display(),truth.data,104,8);retire(alias);
  }CHECK(!source.current()&&!a.current()&&!alt.current()&&!d.current()&&!q.current()&&!executor_memory.current());
 }
}
void serial_equivalence(){
 stage="old default and explicit one-lane scientific work/counters remain exact";
 reference truth;memory_budget source{bytes_cap},a{bytes_cap},bmem{bytes_cap},d{bytes_cap},q{bytes_cap},aa{bytes_cap},bb{bytes_cap},dd{bytes_cap},qq{bytes_cap},executor_memory{32*f::mib};
 {rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),truth.data);initialize(donor,source,b::display(),truth.data);const rs_fold*inputs[]{&donor};rs_chart_session old{},modern{};rs_chart_session_metrics m{},n{};rs_chart_execution_metrics x{};error e{};pool runtime{executor_memory,1};
  CHECK(old.begin(carrier,inputs,1,{3,6},output(a),bmem,d,q,limits(),m,e));CHECK(start(modern,carrier,inputs,aa,bb,dd,qq,runtime,1,n,x,e));same(m,n);CHECK(!x.planning_work&&!x.parallel_tiles&&!x.submitted);
  while(m.phase==rs_chart_session_phase::paused){CHECK(old.advance(1,m,e)&&step(modern,1,runtime,1,n,x,e));same(m,n);CHECK(!x.planning_work&&!x.parallel_tiles&&!x.submitted);}
  rs_fold out{},other{};CHECK(old.finish(out,m,e)&&modern.finish(other,n,e));old.reset();modern.reset();verify_whole(out,b::display(),truth.data,104,8);verify_whole(other,b::display(),truth.data,104,8);retire(out);retire(other);retire(carrier);retire(donor);
 }CHECK(!source.current()&&!a.current()&&!bmem.current()&&!d.current()&&!q.current()&&!aa.current()&&!bb.current()&&!dd.current()&&!qq.current()&&!executor_memory.current());
}
void controls(){
 stage="no-fit serial,invalid limits,boundary cancellation and early-owned survivor";
 reference truth;memory_budget source{bytes_cap};{rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),truth.data);initialize(donor,source,b::display(),truth.data);const rs_fold*inputs[]{&donor};
 constexpr unsigned modes[]{0,1,3,5,6,7,8};for(unsigned mode:modes){memory_budget a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap},executor_memory{32*f::mib};{
  rs_chart_session s{};rs_chart_session_metrics m{};error e{};CHECK(s.begin(carrier,inputs,1,{3,6},output(a),alt,d,q,limits(),m,e));const auto original=m;const auto qlive=q.current(),dlive=d.current();
  {pool runtime{executor_memory,4};rs_chart_execution_metrics x{};
   if(mode==0||mode==1||mode==3){rs_chart_execution_limits bad{mode==0?0u:mode==1?65u:4u,mode==3?0u:bytes_cap};m.work=77112233;const auto held=m;++calls;CHECK(!s.advance_parallel(1,runtime.executor,bad,m,x,e));same(m,held);same(inspect(s),original);CHECK(q.current()==qlive&&d.current()==dlive);++denials;}
   else if(mode==5){CHECK(step(s,1,runtime,4,m,x,e,1));truth.progress(m);execution(x,m.work-original.work,4,runtime,false,true);CHECK(!x.submitted);}
   else if(mode==6){ogi::stop_source stop{};CHECK(stop.request_stop());CHECK(step(s,none,runtime,4,m,x,e,bytes_cap,stop.get_token()));CHECK(m.phase==rs_chart_session_phase::stopped&&m.search.cancelled&&m.search.stop==rs_chart_optimize_stop::cancelled&&!x.submitted&&!m.prefixes_completed);accounting(m);}
   else if(mode==7){CHECK(step(s,1,runtime,4,m,x,e));execution(x,m.work-original.work,4,runtime,true);ogi::stop_source stop{};CHECK(stop.request_stop());const auto prefix=m.prefixes_completed;CHECK(step(s,none,runtime,4,m,x,e,bytes_cap,stop.get_token()));CHECK(m.phase==rs_chart_session_phase::stopped&&m.search.cancelled&&m.prefixes_completed==prefix&&!x.submitted);accounting(m);}
   else{CHECK(step(s,none,runtime,4,m,x,e));truth.progress(m);ogi::stop_source stop{};CHECK(stop.request_stop());rs_fold out{};CHECK(s.finish(out,m,e,stop.get_token())&&m.search.completed&&!m.search.cancelled);s.reset();verify_whole(out,b::display(),truth.data,104,8);retire(out);}
  }CHECK(!executor_memory.current());
  if(mode!=8){const auto state=inspect(s);rs_fold out{};m=state;CHECK(s.finish(out,m,e));s.reset();verify_whole(out,b::display(15),truth.data,112,16);retire(out);}
 }CHECK(!a.current()&&!alt.current()&&!d.current()&&!q.current()&&!executor_memory.current());}
 // Executor capacity/readiness are caller preconditions. Unsupported calls
 // are excluded; the unprepared one-lane positive is checked separately.
 retire(carrier);retire(donor);}CHECK(!source.current());
}
void work_tail(){
 stage="one fixed work-boundary serial tail; no adaptive probing/refuel";
 reference truth;memory_budget source{bytes_cap};{rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),truth.data);initialize(donor,source,b::display(),truth.data);const rs_fold*inputs[]{&donor};uint64_t initial{},complete{},controls{};
 {memory_budget a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap},em{32*f::mib};rs_chart_session s{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};error e{};CHECK(s.begin(carrier,inputs,1,{3,6},output(a),alt,d,q,limits(),m,e));initial=m.work;const auto before=m;{pool runtime{em,4};CHECK(step(s,1,runtime,4,m,x,e));execution(x,m.work-before.work,4,runtime,true);CHECK(x.parallel_tiles==4&&x.lanes_peak==4);complete=m.work;controls=m.search.control_work-before.search.control_work;}s.reset();}
 CHECK(complete>initial+controls+1);const uint64_t cap=complete-controls-1;
 {memory_budget a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap},em{32*f::mib};rs_chart_session s{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};error e{};CHECK(s.begin(carrier,inputs,1,{3,6},output(a),alt,d,q,limits(cap),m,e)&&m.work==initial);{pool runtime{em,4};CHECK(step(s,1,runtime,4,m,x,e));CHECK(x.serial_tail_tiles&&m.work<=cap&&m.prefixes_completed<=1);++tail_calls;if(x.submitted)CHECK(x.succeeded==x.submitted&&x.joined&&x.drained);CHECK(!m.search.improvements&&m.search.upper_bound==112);accounting(m,cap);}rs_fold out{};CHECK(s.finish(out,m,e));s.reset();verify_whole(out,b::display(15),truth.data,112,16);retire(out);}
 // Planning itself is metered: only one extra WORK cannot finish any nonempty plan.
 {memory_budget a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap},em{32*f::mib};rs_chart_session s{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};error e{};CHECK(s.begin(carrier,inputs,1,{3,6},output(a),alt,d,q,limits(initial+1),m,e));{pool runtime{em,4};CHECK(step(s,1,runtime,4,m,x,e));CHECK(m.phase==rs_chart_session_phase::stopped&&m.search.stop==rs_chart_optimize_stop::resource_limit&&!x.submitted&&m.work<=initial+1&&!m.prefixes_completed);}rs_fold out{};CHECK(s.finish(out,m,e));s.reset();verify_whole(out,b::display(15),truth.data,112,16);retire(out);}
 retire(carrier);retire(donor);}CHECK(!source.current());
}
void owned_reload(const rs_fold&out,const b::tree&tree,const datum&data,uint64_t total,uint64_t ua,const char*dir,unsigned ordinal){
 char path[1024];CHECK(snprintf(path,sizeof path,"%s/owned-%u.pb",dir,ordinal)>0);memory_budget writer{bytes_cap},rg{bytes_cap},rf{bytes_cap},query{bytes_cap};rs_checkpoint_metrics metrics{};error e{};CHECK(out.checkpoint_native(path,{&writer,&rg,&rf,&query},{},metrics,e)&&metrics.completed&&metrics.verified&&metrics.published&&metrics.source_score.score==total&&metrics.source_score.ua_score==ua&&metrics.reload_score.score==total&&metrics.reload_score.ua_score==ua);CHECK(!writer.current()&&!rg.current()&&!rf.current()&&!query.current());
 memory_budget mapping{bytes_cap};{input_source input{};graph raw{};rs_fold fold{};CHECK(input.open(path,{},mapping,e)&&load_native(input.view(),output(rg),raw,e)&&finalize_graph(raw,output(rg),e));rs_fold_metrics report{};CHECK(fold.initialize_checkpoint(raw,output(rf),rs_normalization::input_order_left_comb,{},report,e));verify_whole(fold,tree,data,total,ua);}CHECK(!mapping.current()&&!rg.current()&&!rf.current()&&!query.current()&&!unlink(path));
}
void durable(const char*dir){
 stage="quiescent v1 persistence crossworker without retained executor/replay/refuel";
 reference truth;constexpr unsigned from[]{1,4,4},to[]{4,1,2};constexpr uint64_t boundary[]{0,1,7};
 for(unsigned test=0;test<3;++test){memory_budget source{bytes_cap},fresh_source{bytes_cap},a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap},ra{bytes_cap},rb{bytes_cap},rd{bytes_cap},rq{bytes_cap},io{bytes_cap},em{32*f::mib};
  {rs_fold carrier{},donor{},fresh_carrier{},fresh_donor{};initialize(carrier,source,b::display(15),truth.data);initialize(donor,source,b::display(),truth.data);const rs_fold*inputs[]{&donor};rs_chart_session first{},second{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};error e{};
   {pool runtime{em,from[test]};CHECK(start(first,carrier,inputs,a,alt,d,q,runtime,from[test],m,x,e));if(boundary[test])CHECK(step(first,boundary[test],runtime,from[test],m,x,e));truth.progress(m);}CHECK(!em.current());const auto prefix=m;char path[1024];CHECK(snprintf(path,sizeof path,"%s/search-%u.chart",dir,test)>0);rs_chart_persistence_metrics pm{};CHECK(first.checkpoint(path,io,{},pm,e)&&pm.completed&&pm.published&&!pm.restored&&pm.work==pm.io_work+pm.identity_work+pm.structure_work+pm.rebuild_work+pm.verification_work);++saved;same(pm.session,prefix);CHECK(!io.current());first.reset();retire(carrier);retire(donor);CHECK(!source.current()&&!a.current()&&!alt.current()&&!d.current()&&!q.current());
   initialize(fresh_carrier,fresh_source,b::display(15),truth.data);initialize(fresh_donor,fresh_source,b::display(),truth.data);const rs_fold*fresh[]{&fresh_donor};CHECK(second.restore(fresh_carrier,fresh,1,path,output(ra),rb,rd,rq,io,{},pm,e)&&pm.restored&&pm.completed&&pm.snapshot_matched&&pm.integrity_checked);++restored;same(pm.session,prefix);same(inspect(second),prefix);CHECK(!io.current()&&pm.search_limits.family.kernel.work.max_work==work_cap&&pm.search_limits.max_prefixes==limits().max_prefixes&&pm.search_limits.max_extra_witnesses==limits().max_extra_witnesses);
   retire(fresh_carrier);retire(fresh_donor);{pool runtime{em,to[test]};const auto old=inspect(second);CHECK(step(second,none,runtime,to[test],m,x,e));truth.progress(m);execution(x,m.work-old.work,to[test],runtime,to[test]>1);accounting(m);}CHECK(!em.current());rs_fold out{};CHECK(second.finish(out,m,e));second.reset();verify_whole(out,b::display(),truth.data,104,8);owned_reload(out,b::display(),truth.data,104,8,dir,test);retire(out);CHECK(!unlink(path));
  }CHECK(!source.current()&&!fresh_source.current()&&!a.current()&&!alt.current()&&!d.current()&&!q.current()&&!ra.current()&&!rb.current()&&!rd.current()&&!rq.current()&&!io.current()&&!em.current());
 }
}
void ambiguity_and_old_adapter(){
 stage="ambiguous leaf masks,last1column serial tile,and live old onecall";
 reference truth{true};memory_budget source{bytes_cap},a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap},em{32*f::mib},old_output{bytes_cap},old_domain{bytes_cap},old_query{bytes_cap};
 {rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),truth.data);initialize(donor,source,b::display(),truth.data);CHECK(observations(carrier,truth.data)==17);const rs_fold*inputs[]{&donor};rs_chart_session s{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};error e{};
  {pool runtime{em,4};CHECK(start(s,carrier,inputs,a,alt,d,q,runtime,4,m,x,e));CHECK(x.parallel_tiles&&x.serial_tiles);CHECK(step(s,none,runtime,4,m,x,e));truth.progress(m);CHECK(x.parallel_tiles&&x.serial_tiles);accounting(m);}
  unsigned digits[6]{};p::decode(truth.domain,6,truth.winner,digits);const auto want=g::whole(truth.domain,digits);rs_fold out{};CHECK(s.finish(out,m,e));s.reset();verify_whole(out,want,truth.data,truth.upper,truth.ua);
  rs_fold old{};rs_chart_optimize_metrics report{};const auto l=limits();CHECK(rs_part_family::chart_optimize(carrier,inputs,1,{3,6},old,output(old_output),old_domain,old_query,l.family,l.max_prefixes,l.max_extra_witnesses,report,e)==rs_scaffold_outcome::complete);CHECK(report.upper_bound==truth.upper&&report.verification.ua_score==truth.ua&&report.selected_derivation_available&&report.selected_derivation==truth.winner&&report.prefix_transactions==truth.count);verify_whole(old,want,truth.data,truth.upper,truth.ua);retire(old);retire(out);retire(carrier);retire(donor);
 }CHECK(!source.current()&&!a.current()&&!alt.current()&&!d.current()&&!q.current()&&!em.current()&&!old_output.current()&&!old_domain.current()&&!old_query.current());
}
void one_lane_without_executor(){
 stage="explicit one-lane ignores default executor and preserves old serial work";
 reference truth;memory_budget source{bytes_cap},a{bytes_cap},alt{bytes_cap},d{bytes_cap},q{bytes_cap};
 {rs_fold carrier{},donor{};initialize(carrier,source,b::display(15),truth.data);initialize(donor,source,b::display(),truth.data);const rs_fold*inputs[]{&donor};sampling_executor none_prepared{};rs_chart_session s{};rs_chart_session_metrics m{};rs_chart_execution_metrics x{};error e{};++calls;
  CHECK(s.begin_parallel(carrier,inputs,1,{3,6},output(a),alt,d,q,limits(),none_prepared,{1,bytes_cap},m,x,e));CHECK(!x.parallel_tiles&&!x.submitted&&!x.planning_work&&!x.runtime_control_bytes&&!x.runtime_stack_bytes);
  ++calls;CHECK(s.advance_parallel(none,none_prepared,{1,bytes_cap},m,x,e));truth.progress(m);CHECK(!x.parallel_tiles&&!x.submitted&&!x.planning_work&&!x.runtime_control_bytes&&!x.runtime_stack_bytes&&x.kernel_work&&x.reduction_work);
  rs_fold out{};CHECK(s.finish(out,m,e));s.reset();verify_whole(out,b::display(),truth.data,104,8);retire(out);retire(carrier);retire(donor);
 }CHECK(!source.current()&&!a.current()&&!alt.current()&&!d.current()&&!q.current());
}
}
int main(int argc,char**argv){
 if(argc==3&&!strcmp(argv[1],"--fixtures")){provider(argv[2]);return 0;}CHECK(argc==1);
 char dir[]="/tmp/ogi-chart-parallel-XXXXXX";CHECK(mkdtemp(dir));printf("chart_parallel retained_artifacts=%s\n",dir);fflush(stdout);
 matrix();serial_equivalence();controls();work_tail();durable(dir);ambiguity_and_old_adapter();one_lane_without_executor();CHECK(!rmdir(dir));
 CHECK(calls&&parallel_calls&&tail_calls&&denials&&saved==3&&restored==3&&full_checks);
 printf("PASS chart parallel numeric24/16 worker1/2/4 calls=%llu parallel=%llu tails=%llu denials=%llu durable=%llu/%llu whole=%llu\n",(unsigned long long)calls,(unsigned long long)parallel_calls,(unsigned long long)tail_calls,(unsigned long long)denials,(unsigned long long)saved,(unsigned long long)restored,(unsigned long long)full_checks);
}
