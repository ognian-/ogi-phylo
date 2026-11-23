#include "larch3_grammar_experiment.hpp"
#include <ogi_phylo/native_witness.hpp>
#include <ogi_phylo/native_context_search.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi/sort.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <string.h>

namespace grammar_experiment {
json_row::json_row(FILE* f,bool& good,const char* kind) noexcept:file{f},okay{good}{okay=(fputs("{\"kind\":",file)>=0)&&okay;string(kind);}
json_row::~json_row(){okay=(fputs("}\n",file)>=0)&&okay;}
void json_row::string(const char* value) noexcept {
 okay=(fputc('"',file)!=EOF)&&okay;
 for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value);*p;++p){
  if(*p=='"'||*p=='\\')okay=(fputc('\\',file)!=EOF&&fputc(*p,file)!=EOF)&&okay;
  else if(*p<32)okay=(fprintf(file,"\\u%04x",unsigned(*p))>=0)&&okay;
  else okay=(fputc(*p,file)!=EOF)&&okay;
 }okay=(fputc('"',file)!=EOF)&&okay;
}
void json_row::key(const char* name) noexcept {okay=(fputc(',',file)!=EOF)&&okay;string(name);okay=(fputc(':',file)!=EOF)&&okay;}
void json_row::u(const char* name,uint64_t value) noexcept {key(name);okay=(fprintf(file,"%llu",(unsigned long long)value)>=0)&&okay;}
void json_row::b(const char* name,bool value) noexcept {key(name);okay=(fputs(value?"true":"false",file)>=0)&&okay;}
void json_row::s(const char* name,const char* value) noexcept {key(name);string(value);}
report_file::~report_file(){if(stream)fclose(stream);}
bool report_file::open(const char* path,error& err) noexcept {stream=fopen(path,"wx");return stream||fail(err,errc::io,0,"cannot exclusively create experiment report");}
bool report_file::finish(error& err) noexcept {const bool good=okay&&!ferror(stream);const auto closed=fclose(stream);stream=nullptr;return (good&&!closed)||fail(err,errc::io,0,"experiment report write/close failed");}
void report_file::problem(const char* phase,const error& err) noexcept {json_row row{stream,okay,"problem"};row.s("phase",phase);row.u("code",uint64_t(err.code));row.u("offset",err.offset);row.s("message",err.message);}
namespace {
bool number(const char* p,uint64_t& value) noexcept {value=0;if(!p||!*p)return false;
 for(;*p;++p)if(*p<'0'||*p>'9'||!checked_mul(value,10,value)||!checked_add(value,uint64_t(*p-'0'),value))return false;return true;}
bool discovery_take(ledger& work,uint64_t began,const options& opt,error& err) noexcept {
 if(!(work.spent&1023)&&soft_stop(began,opt))return fail(err,errc::resource_limit,work.spent,"discovery soft deadline exhausted");return work.debit(1,err);
}
text_ref name_of(const graph& g,uint64_t id) noexcept {const auto& n=g.nodes[id];return n.compat_sample_present&&n.compat_sample.size?n.compat_sample:n.sample_count?g.samples[n.samples_begin]:text_ref{};}
bool before_name(const graph& g,uint64_t a,uint64_t b) noexcept {const auto x=name_of(g,a),y=name_of(g,b);const auto n=smaller(x.size,y.size);
 for(uint64_t i=0;i<n;++i)if(g.strings[x.offset+i]!=g.strings[y.offset+i])return g.strings[x.offset+i]<g.strings[y.offset+i];return x.size<y.size;}
bool leaf_counts(const graph& source,buffer<uint64_t>& counts,buffer<uint64_t>& groups,ledger& work,uint64_t began,const options& opt,error& err) noexcept {
 if(!counts.resize(source.nodes.size(),err)||!groups.resize(source.nodes.size(),err))return false;
 for(size_t at=source.topological.size();at;--at){if(!discovery_take(work,began,opt,err))return false;const auto id=source.topological[at-1];const auto& n=source.nodes[id];
  if(n.kind==node_kind::leaf){counts[id]=1;continue;}uint64_t last=none,total{};
  for(uint64_t j=0;j<n.outgoing_count;++j){if(!discovery_take(work,began,opt,err))return false;const auto& e=source.edges[source.outgoing[n.outgoing_begin+j]];
   if(e.clade!=last){if(!checked_add(total,counts[e.child],total))return fail(err,errc::overflow,id,"geometry leaf count overflow");last=e.clade;++groups[id];}}
  counts[id]=total;
 }return true;
}
struct geometry_order {const buffer<uint64_t>& counts;ledger& work;uint64_t began;const options& opt;error& err;};
bool compare_geometry(void* raw,uint64_t a,uint64_t b,int& answer) noexcept {
 auto& order=*static_cast<geometry_order*>(raw);if(!discovery_take(order.work,order.began,order.opt,order.err))return false;
 answer=order.counts[a]>order.counts[b]?-1:order.counts[a]<order.counts[b]?1:a<b?-1:a>b?1:0;return true;
}
bool leaf_report(const graph& local,roles& memory,report_file& out,error& err) noexcept {
 buffer<uint64_t> leaves{memory.metadata};for(uint64_t id=0;id<local.nodes.size();++id)if(local.nodes[id].kind==node_kind::leaf&&!leaves.push(id,err))return false;
 ogi::heap_sort_in_place(leaves.begin(),leaves.end(),[&](uint64_t a,uint64_t b){return before_name(local,a,b);});uint64_t signature=1469598103934665603ULL;
 for(const auto id:leaves){const auto name=name_of(local,id);char hex[8193]{};if(name.size>4096)return fail(err,errc::unsupported,name.size,"selected leaf name exceeds bounded report hex size");
  constexpr char digits[]="0123456789abcdef";for(uint64_t i=0;i<name.size;++i){const auto c=local.strings[name.offset+i];hex[2*i]=digits[c>>4];hex[2*i+1]=digits[c&15];signature^=c;signature*=1099511628211ULL;}
  signature^=255;signature*=1099511628211ULL;json_row row{out.stream,out.okay,"selected_leaf"};row.s("name_hex",hex);
 }json_row row{out.stream,out.okay,"leaf_signature"};row.u("count",leaves.size());row.u("fnv64_diagnostic",signature);row.b("list_is_exact",true);row.b("signature_is_identity_proof",false);return true;
}
bool save(const graph& g,const char* prefix,const char* suffix,roles& memory,report_file& out,error& err) noexcept {
 if(!prefix)return true;char path[4096]{};const auto length=snprintf(path,sizeof(path),"%s%s",prefix,suffix);
 if(length<0||size_t(length)>=sizeof(path))return fail(err,errc::overflow,0,"experiment output path too long");
 native_save_metrics saved{};if(!save_native(g,path,memory.writer,err,saved))return false;
 json_row row{out.stream,out.okay,"saved"};row.s("artifact",suffix);row.s("path",path);row.u("bytes",saved.bytes_written);row.u("ns",saved.total_ns);return true;
}
} // namespace
bool parse(int argc,char** argv,options& out) noexcept {
 if(argc<4)return false;
 for(int i=4;i<argc;++i){const auto* key=argv[i];if(!strcmp(key,"--spr-control-only")){out.spr_only=true;continue;}if(++i==argc)return false;
  if(!strcmp(key,"--output-prefix")){out.output_prefix=argv[i];continue;}uint64_t n{};if(!number(argv[i],n))return false;
  if(!strcmp(key,"--bank"))out.bank=n;else if(!strcmp(key,"--min-leaves"))out.min_leaves=n;else if(!strcmp(key,"--max-leaves"))out.max_leaves=n;
  else if(!strcmp(key,"--discovery-limit"))out.discovery_limit=n;else if(!strcmp(key,"--expected-score"))out.expected_score=n;
  else if(!strcmp(key,"--chart-work"))out.chart_work=n;else if(!strcmp(key,"--local-work"))out.local_work=n;else if(!strcmp(key,"--outside-work"))out.outside_work=n;
  else if(!strcmp(key,"--proposal-work"))out.proposal_work=n;else if(!strcmp(key,"--discovery-work"))out.discovery_work=n;
  else if(!strcmp(key,"--scan-seconds")){if(!checked_mul(n,1000000000,out.scan_ns))return false;}else return false;
 }
 return finite(out.bank)&&out.bank<=16&&out.min_leaves>=4&&out.min_leaves<=out.max_leaves&&out.max_leaves<=128&&finite(out.discovery_limit)&&out.discovery_limit<=256&&
  out.expected_score!=none&&finite(out.chart_work)&&finite(out.local_work)&&finite(out.outside_work)&&finite(out.proposal_work)&&finite(out.discovery_work)&&finite(out.scan_ns);
}
void usage() noexcept {fputs("usage: larch3-grammar-experiment SOURCE WITNESS REPORT [--output-prefix PREFIX] [--spr-control-only]\n"
 "  --bank N (1..16), --min-leaves N (>=4), --max-leaves N (<=128), --discovery-limit N (1..256)\n"
 "  --expected-score N (11870), --chart-work N (200B), --local-work N (200M), --outside-work N (200M)\n"
 "  --proposal-work N (3.2B cumulative), --discovery-work N (100M cumulative), --scan-seconds N (30 soft)\n"
 "REPORT and optional PREFIX.family.pb / PREFIX.context.pb / PREFIX.spr.pb are exclusive.\n",stderr);}
uint64_t roles::reservation() const noexcept {return source.limit()+witness.limit()+baseline.limit()+base_chart.limit()+repair_chart.limit()+outside.limit()+candidate0.limit()+candidate1.limit()+query.limit()+
 metadata.limit()+witness_preparation.limit()+local_graph.limit()+local_chart.limit()+local_scratch.limit()+raw.limit()+assigned.limit()+verification.limit()+writer.limit();}
void roles::budgets(report_file& out) const noexcept {
 const memory_budget* all[]={&source,&witness,&baseline,&base_chart,&repair_chart,&outside,&candidate0,&candidate1,&query,&metadata,&witness_preparation,&local_graph,&local_chart,&local_scratch,&raw,&assigned,&verification,&writer};
 const char* names[]={"source","witness","baseline","base_chart","repair_chart","outside","candidate0","candidate1","query","metadata","witness_preparation","local_graph","local_chart","local_scratch","raw","assigned","verification","writer"};
 for(size_t i=0;i<sizeof(all)/sizeof(*all);++i){json_row row{out.stream,out.okay,"budget"};row.s("role",names[i]);row.u("limit_bytes",all[i]->limit());row.u("current_bytes",all[i]->current());
  row.u("peak_bytes",all[i]->peak());row.u("scratch_peak_bytes",all[i]->scratch_peak());row.u("copy_bytes",all[i]->tracked_copy_bytes());}
}
bool roles::retired() const noexcept {return !source.current()&&!witness.current()&&!baseline.current()&&!base_chart.current()&&!repair_chart.current()&&!outside.current()&&!candidate0.current()&&!candidate1.current()&&
 !query.current()&&!metadata.current()&&!witness_preparation.current()&&!local_graph.current()&&!local_chart.current()&&!local_scratch.current()&&!raw.current()&&!assigned.current()&&!verification.current()&&!writer.current();}
load_options loading(memory_budget& memory) noexcept {return {.memory=&memory,.storage=storage_backend::chain,.workers=1,.max_nodes=source_nodes,.max_edges=source_edges};}
fitch_options assignment() noexcept {return {.tile_sites=16,.max_active_sites=1000000,.max_node_site_work=600000000000ULL,.genome_access=fitch_genome_access::stream_bulk,
 .emission=fitch_emission::transition_journal,.max_journal_entries=10000000};}
dag_fitch_chart_limits chart_limits(uint64_t work,bool local) noexcept {return {.max_work=work,.max_combinations=local?100000ULL:1000000ULL,.max_states=local?100000ULL:1000000ULL,
 .max_patterns=1000000,.max_nodes=local?100000ULL:source_nodes,.max_edges=local?400000ULL:source_edges,.relaxation=false};}
bool ledger::debit(uint64_t n,error& err) noexcept {if(n>remaining())return fail(err,errc::resource_limit,n,"experiment cumulative WORK exhausted");spent+=n;return true;}
bool load(const char* name,graph& g,memory_budget& memory,report_file& out,const char* label,error& err) noexcept {
 const auto begin=clock_ns();input_source file;if(!file.open(name,{.max_input_bytes=8*gib,.max_spool_bytes=8*gib},memory,err)||!load_native(file.view(),loading(memory),g,err)||!finalize_graph(g,loading(memory),err))return false;
 json_row row{out.stream,out.okay,"input"};row.s("label",label);row.u("nodes",g.nodes.size());row.u("edges",g.edges.size());row.u("columns",g.reference_sequence.size);
 row.u("file_bytes",file.metrics().source_bytes);row.u("mapped_bytes",file.metrics().mapped_bytes);row.u("ns",clock_ns()-begin);return true;
}
bool check_witness(const graph& source,const graph& witness,graph& baseline,roles& memory,const options& opt,report_file& out,error& err) noexcept {
 if(!check_native_observations(source,witness,memory.query,err))return false;tree_fitch fitch;fitch_metrics generated{};fitch_validation_metrics checked{};
 if(!fitch.initialize(witness,loading(memory.query),err)||!fitch.reassign(baseline,loading(memory.baseline),assignment(),generated,err)||
  !fitch.verify(baseline,loading(memory.verification),assignment(),err,&checked)||!check_native_observations(source,baseline,memory.query,err))return false;
 uint64_t total{},ua{};if(!native_tree_records(baseline,total,ua,err)||total!=opt.expected_score||total!=generated.score||total!=checked.score||ua!=generated.ua_score||ua!=checked.ua_score)
  return err.code!=errc::none?false:fail(err,errc::invalid_graph,total,"checked W is not the registered current frontier");
 json_row row{out.stream,out.okay,"baseline_witness"};row.u("total",total);row.u("actual_ua",ua);row.u("assignment_ns",generated.total_ns);row.u("verification_ns",checked.total_ns);
 row.b("original_observations_verified",true);row.b("whole_verified",true);row.b("source_membership_proved_by_this_caller",false);return true;
}
void chart_report(report_file& out,const char* phase,uint64_t proposal,const dag_fitch_chart_metrics& m,uint64_t ns,uint64_t delta) noexcept {
 json_row row{out.stream,out.okay,"chart"};row.s("phase",phase);row.u("proposal",proposal);row.u("ns",ns);row.u("work",m.work);row.u("work_delta",delta);row.u("status",uint64_t(m.status));row.u("stop",uint64_t(m.stop));
 row.u("score",m.best_score);row.u("patterns",m.patterns);row.u("states",m.states);row.u("products",m.combinations);row.u("owner_peak_bytes",m.owner_peak_bytes);row.u("copy_bytes",m.copy_bytes);
 row.b("initialized",m.initialized);row.b("complete",m.completed);row.b("optimal",m.optimal);row.b("adopted",m.extension.adopted);row.u("mapping_work",m.extension.mapping_work);row.u("repair_work",m.extension.repair_work);
 row.u("affected_nodes",m.extension.affected_nodes);row.u("reused_nodes",m.extension.reused_nodes);row.u("new_rows",m.extension.new_rows);row.u("cheaper_rows",m.extension.cheaper_rows);
}
bool baseline_chart(const graph& source,dag_fitch_chart& chart,memory_budget& owner,memory_budget& scratch,const options& opt,dag_fitch_chart_metrics& m,report_file& out,const char* label,error& err) noexcept {
 const auto began=clock_ns();const bool okay=chart.initialize(source,source,owner,scratch,chart_limits(opt.chart_work),m,err)&&m.initialized&&chart.solve(scratch,m,err);chart_report(out,label,none,m,clock_ns()-began,m.work);
 if(!okay)return err.code!=errc::none?false:fail(err,errc::resource_limit,0,"baseline chart unavailable");
 return (m.completed&&m.optimal&&m.pattern_descriptors_ready&&m.best_score==opt.expected_score)||fail(err,errc::invalid_graph,m.best_score,"baseline exact chart does not attain registered frontier");
}
bool soft_stop(uint64_t began,const options& opt) noexcept {return clock_ns()-began>=opt.scan_ns;}
native_chart_part_extraction_limits extraction(uint64_t work) noexcept {return {.max_source_nodes=source_nodes,.max_source_edges=source_edges,.max_part_nodes=100000,.max_part_edges=400000,.max_part_leaves=128,.max_work=work};}
bool discover(const graph& source,const native_context_witness& shared,const options& opt,roles& memory,ledger& work,uint64_t began,
 buffer<native_grammar_patch_request>& bank,uint64_t& carrier,report_file& out,error& err) noexcept {
 buffer<uint64_t> counts{memory.metadata},group_counts{memory.metadata},ranked{memory.metadata};if(!leaf_counts(source,counts,group_counts,work,began,opt,err))return false;const auto all=counts[source.root];
 for(uint64_t id=0;id<source.nodes.size();++id){if(!discovery_take(work,began,opt,err))return false;
  if(source.nodes[id].kind==node_kind::inner&&counts[id]>=opt.min_leaves&&counts[id]<=opt.max_leaves&&counts[id]<all&&group_counts[id]==2&&!ranked.push(id,err))return false;}
 geometry_order order{counts,work,began,opt,err};if(!ogi::fallible_sort_u64(ranked.data(),ranked.size(),compare_geometry,&order))return false;uint64_t attempts{};
 for(const auto root:ranked){if(soft_stop(began,opt)||!work.remaining()||attempts==opt.discovery_limit)break;const auto& r=source.nodes[root];bool nested{};
  for(uint64_t j=0;j<r.outgoing_count;++j){if(!discovery_take(work,began,opt,err))return false;const auto child=source.edges[source.outgoing[r.outgoing_begin+j]].child;nested|=source.nodes[child].kind==node_kind::inner&&group_counts[child]==2;}if(!nested)continue;++attempts;
  uint64_t chosen=none;for(uint64_t j=0;j<r.incoming_count;++j){if(!discovery_take(work,began,opt,err))return false;const auto e=source.incoming[r.incoming_begin+j];const auto& edge=source.edges[e];
   if(chosen==none||edge.parent<source.edges[chosen].parent||(edge.parent==source.edges[chosen].parent&&(edge.clade<source.edges[chosen].clade||(edge.clade==source.edges[chosen].clade&&e<chosen))))chosen=e;}if(chosen==none)continue;
  graph local;native_chart_part_extraction_report extracted{};error refused{};
  const bool emitted=extract_native_chart_part(source,root,local,loading(memory.local_graph),memory.query,extraction(work.remaining()),extracted,refused);if(!work.debit(extracted.work,err))return false;
  uint64_t matched_work{},matched=none;const bool matched_ok=emitted&&extracted.completed&&work.remaining()&&shared.match_clade(local,memory.query,work.remaining(),matched_work,matched,refused);if(!work.debit(matched_work,err))return false;
  {json_row row{out.stream,out.okay,"discovery"};row.u("attempt",attempts);row.u("root",root);row.u("leaves",counts[root]);row.u("extraction_work",extracted.work);row.u("matching_work",matched_work);
   row.b("matched",matched_ok);row.u("witness_carrier",matched);row.u("error",uint64_t(refused.code));}
  if(!matched_ok){if(refused.code==errc::overflow||refused.code==errc::malformed){err=refused;return false;}continue;}
  carrier=matched;const auto& port=source.edges[chosen];const auto& parent=source.nodes[port.parent];
  for(uint64_t p=0;p<parent.outgoing_count&&bank.size()<opt.bank&&attempts<opt.discovery_limit;++p){if(!discovery_take(work,began,opt,err))return false;const auto root_edge=source.outgoing[parent.outgoing_begin+p];const auto& alternative=source.edges[root_edge];
   if(alternative.clade!=port.clade||source.nodes[alternative.child].kind!=node_kind::inner||group_counts[alternative.child]!=2)continue;const auto& alternative_node=source.nodes[alternative.child];
   for(uint64_t j=0;j<alternative_node.outgoing_count&&bank.size()<opt.bank&&attempts<opt.discovery_limit;++j){if(!discovery_take(work,began,opt,err))return false;const auto edge=source.outgoing[alternative_node.outgoing_begin+j];const auto child=source.edges[edge].child;
    if(source.nodes[child].kind!=node_kind::inner||group_counts[child]!=2)continue;
    for(unsigned variant=0;variant<2&&bank.size()<opt.bank&&attempts<opt.discovery_limit;++variant){if(!discovery_take(work,began,opt,err))return false;++attempts;
     if(!bank.push({port.parent,port.clade,alternative.child,edge,variant?native_grammar_reassociation::b_with_c:native_grammar_reassociation::a_with_c},err))return false;}
   }
  }
  {json_row row{out.stream,out.okay,"port"};row.u("root",root);row.u("parent",port.parent);row.u("clade",port.clade);row.u("attachment_edge",chosen);row.u("leaves",counts[root]);row.u("witness_carrier",carrier);
   row.u("bank_size",bank.size());row.u("geometry_attempts",attempts);row.u("discovery_work",work.spent);row.b("exact_witness_clade",true);row.b("port_roots_enumerated_in_stored_order",true);row.b("bank_count_cap_reached",bank.size()==opt.bank);}
  return leaf_report(local,memory,out,err);
 }
 json_row row{out.stream,out.okay,"discovery_stop"};row.u("attempts",attempts);row.u("work",work.spent);row.b("deadline",soft_stop(began,opt));row.b("selected",false);return true;
}
bool local_basis(const graph& local,const buffer<dag_fitch_chart_pattern_descriptor>& patterns,buffer<uint64_t>& active,buffer<uint64_t>& terminals,buffer<uint8_t>& masks,ledger& work,error& err) noexcept {
 if(!active.resize(local.topological.size(),err))return false;for(size_t i=0;i<active.size();++i){if(!work.debit(1,err))return false;active[i]=local.topological[i];}
 for(uint64_t id=0;id<local.nodes.size();++id)if(local.nodes[id].kind==node_kind::leaf){if(!work.debit(1,err)||!terminals.push(id,err))return false;}
 uint64_t cells{};if(!checked_mul(patterns.size(),terminals.size(),cells)||cells>__SIZE_MAX__)return fail(err,errc::overflow,0,"local mask basis size overflow");
 if(cells>work.remaining())return fail(err,errc::resource_limit,cells,"local mask basis exceeds remaining proposal WORK");if(!masks.resize(size_t(cells),err))return false;
 for(size_t p=0;p<patterns.size();++p){const auto& descriptor=patterns[p];if(descriptor.representative_site>uint64_t(__INT32_MAX__))return fail(err,errc::unsupported,p,"original representative exceeds genome API");
  for(size_t t=0;t<terminals.size();++t){if(!work.debit(1,err))return false;bool present{};int32_t base{};
   if(!local.genome_storage.lookup(local.nodes[terminals[t]].genome,int32_t(descriptor.representative_site),present,base,err))return false;
   if(!present)base=descriptor.reference;if(base<0||base>3)return fail(err,errc::invalid_graph,t,"local terminal is not concrete");masks[p*terminals.size()+t]=uint8_t(1u<<base);}
 }return true;
}
bool region_edges(const dag_fitch_chart& chart,uint64_t state,const buffer<uint64_t>& edge_map,buffer<uint64_t>& selected,memory_budget& scratch,ledger& work,error& err) noexcept {
 buffer<uint64_t> pending{scratch,true};if(!pending.push(state,err))return false;
 while(!pending.empty()){const auto here=pending[pending.size()-1];pending.pop();if(!work.debit(1,err))return false;
  for(uint64_t first=0;;){dag_fitch_chart_choice_row choices[16]{};size_t copied{};if(!chart.copy_state_choices(here,first,choices,16,copied,err))return false;
   for(size_t j=0;j<copied;++j){if(!work.debit(1,err))return false;const auto& choice=choices[j];if(choice.source_edge>=edge_map.size()||edge_map[choice.source_edge]==none)
     return fail(err,errc::invalid_graph,choice.source_edge,"regional choice lacks real Source edge");
    if(!selected.push(edge_map[choice.source_edge],err)||!pending.push(choice.child_state,err))return false;}
   if(copied<16)break;first+=copied;
  }
 }return true;
}
bool witness_from_edges(const graph& source,const graph& observations,const buffer<uint64_t>& edges,uint64_t expected,roles& memory,ledger& work,const options& opt,report_file& out,error& err,uint64_t max_call_work) noexcept {
 graph raw,fresh;native_grammar_tree_report emitted{};const auto began=clock_ns();native_grammar_tree_limits limits{};limits.max_work=smaller(max_call_work,work.remaining());
 if(!finite(limits.max_work))return fail(err,errc::resource_limit,work.spent,"no remaining context emission WORK");
 const bool emitted_ok=emit_native_grammar_tree(source,edges.data(),edges.size(),raw,loading(memory.raw),memory.query,limits,emitted,err);if(!work.debit(emitted.work,err))return false;
 {json_row row{out.stream,out.okay,"context_emission"};row.b("complete",emitted.completed);row.u("work",emitted.work);row.u("ns",emitted.total_ns);row.u("edges",emitted.output_edges);}if(!emitted_ok||!emitted.completed)return false;
 {tree_sampler sampler;sampling_validation_metrics checked{};if(!sampler.initialize(source,loading(memory.query),err)||!sampler.verify(raw,loading(memory.query),err,&checked))return false;}
 uint64_t planned{};if(!checked_mul(raw.nodes.size()+raw.edges.size(),observations.reference_sequence.size,planned)||!checked_mul(planned,4,planned)||planned>work.remaining())
  return fail(err,errc::resource_limit,planned,"whole context verification exceeds remaining proposal WORK");
 tree_fitch fitch;fitch_metrics reassigned{};fitch_validation_metrics verified{};
 const bool initialized=fitch.initialize(raw,loading(memory.query),err);
 const bool assigned_ok=initialized&&fitch.reassign(fresh,loading(memory.assigned),assignment(),reassigned,err);
 const bool verified_ok=assigned_ok&&fitch.verify(fresh,loading(memory.verification),assignment(),err,&verified);const auto phase_error=err;
 uint64_t charged{};if(!checked_add(reassigned.node_site_cells,reassigned.edge_site_cells,charged)||!checked_add(charged,verified.node_site_cells,charged)||!checked_add(charged,verified.edge_site_cells,charged))return fail(err,errc::overflow,0,"context verification WORK overflow");
 if(!work.debit(charged,err))return false;
 {json_row row{out.stream,out.okay,"context_assignment"};row.b("initialized",initialized);row.b("assigned",assigned_ok);row.b("verified",verified_ok);
  row.u("work",charged);row.u("assignment_node_site_cells",reassigned.node_site_cells);row.u("assignment_edge_site_cells",reassigned.edge_site_cells);
  row.u("verification_node_site_cells",verified.node_site_cells);row.u("verification_edge_site_cells",verified.edge_site_cells);
  row.u("assignment_ns",reassigned.total_ns);row.u("verification_ns",verified.total_ns);row.u("error",uint64_t(phase_error.code));}
 if(!assigned_ok||!verified_ok){err=phase_error;return false;}
 if(!check_native_observations(observations,fresh,memory.query,err))return false;
 uint64_t literal{},ua{};if(!native_tree_records(fresh,literal,ua,err)||literal!=expected||literal!=reassigned.score||literal!=verified.score||ua!=reassigned.ua_score||ua!=verified.ua_score)
  return err.code!=errc::none?false:fail(err,errc::invalid_graph,literal,"attained query disagrees with fresh whole score");
 {json_row row{out.stream,out.okay,"context_witness"};row.u("expected",expected);row.u("total",literal);row.u("actual_ua",ua);row.u("verification_work",charged);row.u("ns",clock_ns()-began);row.b("source_member_verified",true);row.b("whole_verified",true);}
 return save(fresh,opt.output_prefix,".context.pb",memory,out,err);
}
bool save_family(const graph& source,roles& memory,const options& opt,report_file& out,error& err) noexcept {return save(source,opt.output_prefix,".family.pb",memory,out,err);}
bool run_spr(const graph& witness,const graph& observations,uint64_t carrier,uint64_t scan_begin,const options& opt,roles& memory,ledger& work,report_file& out,error& err) noexcept {
 const auto elapsed=clock_ns()-scan_begin;if(elapsed>=opt.scan_ns||!work.remaining()){json_row row{out.stream,out.okay,"spr_control"};row.b("attempted",false);row.s("stop","preparation_deadline_or_work");return true;}
 // Native publication has its own numerical counter, reserved within this
 // operation's allowance rather than granting another caller WORK refill.
 const auto publication_allowance=smaller(200000000,work.remaining()/4);
 if(!publication_allowance)return fail(err,errc::resource_limit,work.spent,"no finite SPR publication reservation");
 native_context_limits limits{};limits.seed=3907;limits.max_target_leaves=128;limits.max_work=work.remaining()-publication_allowance;limits.max_scan_ns=opt.scan_ns-elapsed;limits.sampled_targets=40;
 limits.max_publication_work=publication_allowance;limits.outcomes.max_count=1;limits.max_trials=10000000;
 graph output;native_context_report result{};const bool okay=search_native_context(witness,carrier,memory.outside,memory.query,output,loading(memory.assigned),limits,result,err);
 if(!work.debit(result.work,err)||!work.debit(result.publication_work,err))return false;
 {json_row row{out.stream,out.okay,"spr_control"};row.b("attempted",result.attempted);row.b("published",result.published);row.b("whole_verified",result.whole_verified);row.b("complete",result.completed);
  row.u("engine",uint64_t(result.engine));row.u("stop",uint64_t(result.stop));row.u("score",result.score);row.u("actual_ua",result.ua_score);row.u("target",carrier);row.u("target_leaves",result.target_leaves);
  row.u("starts_requested",result.requested_starts);row.u("starts_started",result.started);row.u("trials",result.trials);row.u("accepted",result.accepted);row.u("work",result.work);row.u("preparation_work",result.preparation_work);row.u("search_work",result.search_work);
  row.u("publication_work",result.publication_work);row.u("publication_reservation",publication_allowance);row.u("preparation_ns",result.prepare_ns);row.u("search_ns",result.search_ns);row.u("publication_ns",result.publication_ns);row.u("scan_total_ns",clock_ns()-scan_begin);row.u("seed",3907);}
 for(uint64_t i=0;i<native_context_max_starts;++i)if(result.starts[i].started){const auto& start=result.starts[i];json_row row{out.stream,out.okay,"spr_start"};row.u("start",i);row.u("seed",start.seed);row.u("start_kind",uint64_t(start.kind));
  row.u("initial",start.initial_score);row.u("final",start.final_score);row.u("trials",start.trials);row.u("rounds",start.rounds);row.u("stop",uint64_t(start.stop));row.b("complete",start.completed);}
 if(!okay)return false;if(!result.published||!result.whole_verified)return fail(err,errc::invalid_graph,0,"SPR control gave no checked endpoint");
 if(!check_native_observations(observations,output,memory.verification,err))return false;uint64_t literal{},ua{};
 if(!native_tree_records(output,literal,ua,err)||literal!=result.score||ua!=result.ua_score)return err.code!=errc::none?false:fail(err,errc::invalid_graph,literal,"SPR endpoint literal score mismatch");
 return save(output,opt.output_prefix,".spr.pb",memory,out,err);
}
} // namespace grammar_experiment
