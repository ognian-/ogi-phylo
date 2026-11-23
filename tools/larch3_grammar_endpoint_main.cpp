#include "larch3_grammar_endpoint_experiment.hpp"
#include <string.h>
#include <ogi_phylo/save_native.hpp>
namespace grammar_endpoint {
namespace {bool number(const char* s,uint64_t& n) noexcept {n=0;if(!s||!*s)return false;for(;*s;++s)if(*s<'0'||*s>'9'||!checked_mul(n,10,n)||!checked_add(n,uint64_t(*s-'0'),n))return false;return true;}}
bool parse(int n,char** args,settings& p) noexcept {
 if(n<4)return false;for(int i=4;i<n;++i){const auto key=args[i];if(++i==n)return false;const auto v=args[i];
  if(!strcmp(key,"--source")){p.source=v;continue;}if(!strcmp(key,"--output-prefix")){p.prefix=v;continue;}
  if(!strcmp(key,"--mode")){if(!strcmp(v,"replay"))p.replay=true;else if(!strcmp(v,"structure"))p.replay=false;else return false;continue;}
  if(!strcmp(key,"--reference")){if(!strcmp(v,"on"))p.reference=true;else if(!strcmp(v,"off"))p.reference=false;else return false;continue;}
  uint64_t x{};if(!number(v,x))return false;if(!strcmp(key,"--expected-start")){if(x==none)return false;p.expected_start=x;continue;}if(!strcmp(key,"--expected-target")){if(x==none)return false;p.expected_target=x;continue;}if(!finite(x))return false;
  if(!strcmp(key,"--work"))p.work=x;else if(!strcmp(key,"--seconds")){if(!checked_mul(x,1000000000,p.ns))return false;}else if(!strcmp(key,"--discovery-work"))p.discovery=x;
  else if(!strcmp(key,"--call-work"))p.call=x;else if(!strcmp(key,"--outside-work"))p.outside=x;else if(!strcmp(key,"--max-cuts"))p.cuts=x;
  else if(!strcmp(key,"--min-leaves"))p.minimum=x;else if(!strcmp(key,"--max-leaves"))p.maximum=x;else if(!strcmp(key,"--max-macros"))p.macros=x;
  else if(!strcmp(key,"--max-candidates"))p.candidates=x;else if(!strcmp(key,"--subset-bits"))p.bits=x;else if(!strcmp(key,"--max-subsets"))p.subsets=x;else if(!strcmp(key,"--orders"))p.orders=x;else return false;
 }return p.cuts<=4&&p.minimum>=2&&p.minimum<=p.maximum&&p.maximum<=128&&p.macros<=16&&p.candidates<=256&&p.bits<=6&&p.subsets<=64&&p.orders<=2;
}
void usage() noexcept {fputs("usage: larch3-grammar-endpoint-experiment START TARGET REPORT [--source G0] [--mode structure|replay] [--output-prefix P]\n  --work N --seconds N --discovery-work N --call-work N --outside-work N\n  --max-cuts1..4 --min-leaves2..128 --max-leaves2..128 --max-macros1..16 --max-candidates1..256\n  --subset-bits1..6 --max-subsets1..64 --orders1..2 --reference on|off --expected-start N --expected-target N\n",stderr);}
bool meter::take(uint64_t n,error& e,bool discover) noexcept {
 if((!n&&!total.remaining())||n>total.remaining()||(discover&&((!n&&!discovery.remaining())||n>discovery.remaining())))return fail(e,errc::resource_limit,total.spent,"endpoint cumulative WORK exhausted");
 if(!total.debit(n,e)||(discover&&!discovery.debit(n,e)))return false;
 if(clock_ns()-began>=p.ns)return fail(e,errc::resource_limit,total.spent,"endpoint soft deadline");return true;
}
uint64_t memory::reservation() const noexcept {return common.reservation()+target.limit()+endpoint.limit()+merge.limit()+reference.limit()+facts.limit()+preparation.limit()+profiles.limit();}
bool memory::retired() const noexcept {return common.retired()&&!target.current()&&!endpoint.current()&&!merge.current()&&!reference.current()&&!facts.current()&&!preparation.current()&&!profiles.current();}
void memory::report(report_file& out) const noexcept {common.budgets(out);const memory_budget* budgets[]{&target,&endpoint,&merge,&reference,&facts,&preparation,&profiles};const char* names[]{"target","endpoint_assignment","reference_merger","reference_source","topology_facts","patch_preparation","profile_bank"};
 for(size_t i=0;i<7;++i){json_row r{out.stream,out.okay,"budget"};r.s("role",names[i]);r.u("limit_bytes",budgets[i]->limit());r.u("current_bytes",budgets[i]->current());r.u("peak_bytes",budgets[i]->peak());r.u("copy_bytes",budgets[i]->tracked_copy_bytes());}}
const char* producer(native_grammar_patch_kind k) noexcept {return k==native_grammar_patch_kind::three_block?"three":k==native_grammar_patch_kind::four_block?"four":k==native_grammar_patch_kind::donor_join?"join":"fragment";}
void request_fields(json_row& r,const native_grammar_patch_request& q) noexcept {r.s("producer",producer(q.kind));r.u("parent",q.parent);r.u("clade",q.clade);r.u("root",q.root);r.u("nested_edge",q.kind==native_grammar_patch_kind::three_block||q.kind==native_grammar_patch_kind::four_block?q.nested_edge:none);r.u("second_nested_edge",q.second_nested_edge);r.u("topology",q.topology);r.u("variant",uint64_t(q.reassociation));for(size_t i=0;i<3;++i){char key[32]{};snprintf(key,sizeof(key),"donor%u_parent",unsigned(i));r.u(key,i<(q.kind==native_grammar_patch_kind::donor_fragment?3:q.kind==native_grammar_patch_kind::donor_join?2:0)?q.donors[i].parent:none);snprintf(key,sizeof(key),"donor%u_clade",unsigned(i));r.u(key,i<(q.kind==native_grammar_patch_kind::donor_fragment?3:q.kind==native_grammar_patch_kind::donor_join?2:0)?q.donors[i].clade:none);}}
bool save(const graph& g,const char* suffix,memory& m,meter& w,error& e) noexcept {if(!w.p.prefix)return true;char path[4096]{};const auto n=snprintf(path,sizeof(path),"%s%s",w.p.prefix,suffix);if(n<0||size_t(n)>=sizeof(path))return fail(e,errc::overflow,0,"endpoint output path too long");uint64_t records=g.nodes.size();if(!checked_add(records,g.edges.size(),records)||!checked_add(records,g.mutations.size(),records)||!checked_add(records,g.alleles.size(),records)||!w.take(records,e))return false;native_save_metrics report{};const bool okay=save_native(g,path,m.common.writer,e,report);{json_row r{w.out.stream,w.out.okay,"endpoint_writer"};r.s("path",path);r.u("reserved_record_work",records);r.u("encoded_bytes",report.encoded_bytes);r.u("written_bytes",report.bytes_written);r.u("copy_bytes",report.tracked_copy_bytes);r.u("ns",report.total_ns);r.b("complete",okay);}if(!okay)return false;if(!w.take(0,e))return false;json_row r{w.out.stream,w.out.okay,"saved"};r.s("role",suffix);r.s("path",path);r.u("bytes",report.bytes_written);r.u("ns",report.total_ns);return true;}
bool input_check(const graph& original,const graph& tree,bool start,memory& m,meter& w,uint64_t& score,error& e) noexcept {
 uint64_t planned{},extent{};if(!checked_add(tree.nodes.size(),tree.edges.size(),extent)||!checked_mul(extent,tree.reference_sequence.size,planned)||!checked_mul(planned,4,planned))return fail(e,errc::overflow,0,"endpoint input assignment plan overflow");if(planned>w.available())return fail(e,errc::resource_limit,planned,"endpoint input assignment exceeds remaining WORK");
 const auto before=w.total.spent,began=clock_ns();graph assigned;tree_fitch fitch;fitch_metrics a{};fitch_validation_metrics v{};auto opts=assignment();opts.max_node_site_work=w.available();
 if(!w.take(0,e)||!fitch.initialize(tree,loading(m.common.query),e))return false;
 const bool made=fitch.reassign(assigned,loading(m.endpoint),opts,a,e);const auto first_error=e;uint64_t paid{};
 if(!checked_add(a.node_site_cells,a.edge_site_cells,paid)||!w.take(paid,e))return false;e=first_error;if(!made)return false;
 opts.max_node_site_work=w.available();const bool checked=fitch.verify(assigned,loading(m.common.verification),opts,e,&v);const auto second_error=e;
 if(!checked_add(v.node_site_cells,v.edge_site_cells,paid)||!w.take(paid,e))return false;e=second_error;if(!checked)return false;
 if(!check_native_observations(original,assigned,m.common.query,e))return false;uint64_t total{},ua{};if(!native_tree_records(assigned,total,ua,e))return false;
 if(total!=a.score||total!=v.score||ua!=a.ua_score||ua!=v.ua_score)return fail(e,errc::invalid_graph,total,"endpoint input assignment disagreement");
 const auto expected=start?w.p.expected_start:w.p.expected_target;if(expected!=none&&total!=expected)return fail(e,errc::invalid_graph,total,"endpoint expected input score differs");score=total;
 json_row r{w.out.stream,w.out.okay,"endpoint_check"};r.s("endpoint",start?"start":"target");r.u("score",total);r.u("actual_ua",ua);r.u("work",w.total.spent-before);r.u("ns",clock_ns()-began);r.b("complete",true);r.b("whole_verified",true);r.b("original_observations_verified",true);return true;
}
bool execute(const char* start_path,const char* target_path,memory& m,meter& w,error& e) noexcept {
 {json_row r{w.out.stream,w.out.okay,"endpoint_policy"};r.s("mode",w.p.replay?"replay":"structure");r.u("work_limit",w.p.work);r.u("soft_ns",w.p.ns);r.u("discovery_work",w.p.discovery);r.u("call_work",w.p.call);r.u("outside_work",w.p.outside);r.u("max_cuts",w.p.cuts);r.u("min_leaves",w.p.minimum);r.u("max_leaves",w.p.maximum);r.u("max_macros",w.p.macros);r.u("max_candidates",w.p.candidates);r.u("subset_bits",w.p.bits);r.u("max_subsets",w.p.subsets);r.u("orders",w.p.orders);r.u("reserved_bytes",m.reservation());r.b("reference",w.p.reference);r.b("target_guided",true);r.b("canonical_union",false);r.b("global_search_claim",false);}
 if(m.reservation()>=16*gib)return fail(e,errc::resource_limit,m.reservation(),"endpoint role reservation exceeds16GiB");
 graph source,start,target;
 auto input=[&](const char* path,graph& g,memory_budget& owner,const char* label) noexcept {if(!w.take(0,e))return false;const bool okay=load(path,g,owner,w.out,label,e);const auto load_error=e;uint64_t records=g.nodes.size();
  if(!checked_add(records,g.edges.size(),records)||!checked_add(records,g.mutations.size(),records)||!checked_add(records,g.alleles.size(),records)||!checked_add(records,g.strings.size(),records)||!checked_add(records,g.samples.size(),records))return fail(e,errc::overflow,0,"endpoint input records overflow");
  const auto charged=smaller(records,w.available());const bool paid=w.take(charged,e);{json_row r{w.out.stream,w.out.okay,"input_admission"};r.s("label",label);r.u("record_work",charged);r.u("observed_records",records);r.b("complete",okay);r.b("host_parser_work_counter_available",false);}if(!okay){e=load_error;return false;}if(!paid)return false;if(charged!=records)return fail(e,errc::resource_limit,records,"endpoint input record allowance exhausted");return true;};
 if(!input(w.p.source?w.p.source:start_path,source,m.common.source,"source")||!input(start_path,start,m.common.witness,"start")||!input(target_path,target,m.target,"target"))return false;
 if(!validate_semantics(source,loading(m.common.query),e))return false;
 universe named{m.facts};struct set_footer{universe& named;meter& w;~set_footer(){named.report(w);}} observed_sets{named,w};shape original{m.common.metadata},starting{m.common.metadata},ending{m.common.metadata};
 if(!named.initialize(source,w,e)||!named.build(source,original,m.common.query,w,e)||!named.build(start,starting,m.common.query,w,e,true)||!named.build(target,ending,m.common.query,w,e,true))return false;
 {membership member{original,starting,m.common.metadata,w};buffer<uint64_t> edges{m.common.metadata};if(!member.initialize(e)||!member.report("source_start",0,start.root,&edges,w.out,e))return false;if(edges.empty())return fail(e,errc::unsupported,0,"START has no coherent initial Source derivation");
  bool grouped=false;for(uint64_t id=0;id<source.nodes.size();++id)grouped=grouped||(source.nodes[id].kind==node_kind::leaf&&source.nodes[id].sample_count>1);
  if(!grouped){if(!w.take(0,e))return false;graph raw;native_grammar_tree_report report{};native_grammar_tree_limits limits{};limits.max_work=w.call();const bool made=emit_native_grammar_tree(source,edges.data(),edges.size(),raw,loading(m.common.raw),m.common.query,limits,report,e);if(!w.take(report.work,e)||!made||!report.completed||!report.observations_preserved)return false;}
 }
 w.source_member=true;bool grouped=false;for(uint64_t i=0;i<source.nodes.size();++i)grouped=grouped||(source.nodes[i].kind==node_kind::leaf&&source.nodes[i].sample_count>1);uint64_t a=none,b=none;if(!grouped){if(!input_check(source,start,true,m,w,a,e)||!input_check(source,target,false,m,w,b,e))return false;}else{const char* labels[2]{"start","target"};for(const auto* label:labels){json_row r{w.out.stream,w.out.okay,"endpoint_check"};r.s("endpoint",label);r.u("score",none);r.u("actual_ua",none);r.u("work",0);r.u("ns",0);r.b("complete",false);r.b("whole_verified",false);r.b("original_observations_verified",true);r.s("reason","exact grouped observations retained; numeric SDK singleton lane unsupported");}}
 w.start_score=a;w.target_score=b;return replay(source,start,target,named,original,ending,m,w,e);
}
}
int main(int argc,char** argv) {
 using namespace grammar_endpoint;settings p;if(!grammar_endpoint::parse(argc,argv,p)){grammar_endpoint::usage();return 2;}report_file out;error e{};if(!out.open(argv[3],e)){fprintf(stderr,"%s\n",e.message);return 1;}
 memory m;meter work{p,out};bool okay=execute(argv[1],argv[2],m,work,e);
 if(!okay){out.problem("endpoint",e);const bool bounded=e.code==errc::resource_limit||e.code==errc::unsupported;
  {json_row r{out.stream,out.okay,"endpoint_summary"};r.s("stop",e.code==errc::unsupported?"unsupported":bounded?"resource_cap":"invalid");r.u("work",work.total.spent);r.u("ns",clock_ns()-work.began);r.b("complete",false);r.b("capped",e.code==errc::resource_limit);r.b("search_exhausted",false);r.u("recipes",work.recipe_count);r.u("cuts",work.cut_count);r.u("subsets",work.subset_count);r.u("orders",work.order_count);r.u("initial_value",work.initial_value);r.u("final_value",work.final_value);r.u("lower",work.lower);r.u("upper",work.upper);r.b("source_start_member",work.source_member);r.b("reference_member",work.reference_member);r.b("value_exact",work.value_exact);r.b("target_member",work.target_member);}if(bounded)okay=true;
 }
 m.report(out);const bool retired=m.retired();{json_row r{out.stream,out.okay,"retirement"};r.b("execute_succeeded",okay);r.b("all_owned_roles_retired",retired);}
 if(!retired)fail(e,errc::invalid_graph,0,"endpoint owned roles did not retire");const bool written=out.finish(e);if(!okay||!retired||!written){fprintf(stderr,"endpoint failed: %s\n",e.message);return 1;}return 0;
}
