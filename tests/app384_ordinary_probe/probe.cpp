// Optional measurement adapter. No independent scientific oracle or native run
// is supplied by this packet; every input, cap and provider is caller-declared.
#include <ogi_phylo/larch3_workspace.hpp>
#include <pthread.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace {
using namespace ogi_phylo;using namespace ogi_phylo::larch3;
struct configuration {
 const char* input{};const char* output{};const char* mode{};
 uint64_t workers{},radius{},cap{},packet{},packets{},commits{},support_rows{},max_scan_ns{};
 uint64_t main_bytes{},aggregate_bytes{},controller_bytes{},working_bytes{},score_bytes{},output_bytes{},writer_bytes{};
 uint64_t max_input_bytes{},max_spool_bytes{},read_buffer_bytes{},max_nodes{},max_edges{},max_search_nodes{},max_search_leaves{},tile_sites{},max_active_sites{},max_node_site_work{},helper_stack_bytes{},cancel_fd{};
};
struct number_option {const char* name;uint64_t configuration::*member;};
constexpr number_option numbers[]{
 {"workers",&configuration::workers},{"radius",&configuration::radius},{"cap",&configuration::cap},{"packet",&configuration::packet},{"packets",&configuration::packets},{"commits",&configuration::commits},{"support_rows",&configuration::support_rows},{"max_scan_ns",&configuration::max_scan_ns},
 {"main_bytes",&configuration::main_bytes},{"aggregate_bytes",&configuration::aggregate_bytes},{"controller_bytes",&configuration::controller_bytes},{"working_bytes",&configuration::working_bytes},{"score_bytes",&configuration::score_bytes},{"output_bytes",&configuration::output_bytes},{"writer_bytes",&configuration::writer_bytes},
 {"max_input_bytes",&configuration::max_input_bytes},{"max_spool_bytes",&configuration::max_spool_bytes},{"read_buffer_bytes",&configuration::read_buffer_bytes},{"max_nodes",&configuration::max_nodes},{"max_edges",&configuration::max_edges},{"max_search_nodes",&configuration::max_search_nodes},{"max_search_leaves",&configuration::max_search_leaves},{"tile_sites",&configuration::tile_sites},{"max_active_sites",&configuration::max_active_sites},{"max_node_site_work",&configuration::max_node_site_work},{"helper_stack_bytes",&configuration::helper_stack_bytes},{"cancel_fd",&configuration::cancel_fd}
};
constexpr size_t number_count=sizeof(numbers)/sizeof(numbers[0]);
void quoted(const char* value){::fputc('"',stdout);if(value)for(const unsigned char* p=reinterpret_cast<const unsigned char*>(value);*p;++p){if(*p=='"'||*p=='\\')::fprintf(stdout,"\\%c",*p);else if(*p<32||*p>=127)::fprintf(stdout,"\\u%04x",unsigned(*p));else ::fputc(*p,stdout);}::fputc('"',stdout);}
void u(const char* name,uint64_t value){::fprintf(stdout,",\"%s\":%llu",name,(unsigned long long)value);}
void b(const char* name,bool value){u(name,uint64_t(value));}
void row(const char* type,const char* label){::fputs("{\"type\":",stdout);quoted(type);::fputs(",\"label\":",stdout);quoted(label);}
void end(){::fputs("}\n",stdout);}
void error_row(const char* phase,bool ok,const error& e){row("native_result",phase);b("ok",ok);u("error_code",uint64_t(e.code));u("error_offset",e.offset);::fputs(",\"error_message\":",stdout);quoted(e.message);end();}
bool decimal(const char* text,uint64_t& out){if(!text||!*text)return false;uint64_t value{};for(const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;++p){if(*p<'0'||*p>'9'||value>(UINT64_MAX-uint64_t(*p-'0'))/10)return false;value=value*10+uint64_t(*p-'0');}out=value;return true;}
bool name_equal(const char* at,size_t count,const char* expected){return ::strlen(expected)==count&&!::memcmp(at,expected,count);}
void usage(){::fputs("Every option is required exactly once as --name=value.\n  --input=PATH --output=no-save|freshPATH --mode=sparse|dense_control\n",stderr);for(const auto& option:numbers)::fprintf(stderr,"  --%s=DECIMAL\n",option.name);}
bool parse(int argc,char** argv,configuration& out){
 static_assert(number_count+3<64);uint64_t seen{};
 for(int a=1;a<argc;++a){const char* text=argv[a];if(::strncmp(text,"--",2))return false;const char* equal=::strchr(text+2,'=');if(!equal||!equal[1])return false;const auto length=size_t(equal-(text+2));size_t index=number_count+3;
  for(size_t n=0;n<number_count;++n)if(name_equal(text+2,length,numbers[n].name)){index=n;break;}
  if(index<number_count){if(!decimal(equal+1,out.*numbers[index].member))return false;}
  else if(name_equal(text+2,length,"input")){index=number_count;out.input=equal+1;}
  else if(name_equal(text+2,length,"output")){index=number_count+1;out.output=equal+1;}
  else if(name_equal(text+2,length,"mode")){index=number_count+2;out.mode=equal+1;}
  else return false;
  if(seen&(uint64_t{1}<<index))return false;seen|=uint64_t{1}<<index;
 }
 if(seen!=((uint64_t{1}<<(number_count+3))-1)||(out.workers!=1&&out.workers!=4)||out.cancel_fd>INT_MAX||out.read_buffer_bytes>SIZE_MAX||out.helper_stack_bytes>SIZE_MAX)return false;
 if(::strcmp(out.mode,"sparse")&&::strcmp(out.mode,"dense_control"))return false;
 return true;
}
void requested(const configuration& c){row("request","caller_explicit");::fputs(",\"input\":",stdout);quoted(c.input);::fputs(",\"output\":",stdout);quoted(c.output);::fputs(",\"mode\":",stdout);quoted(c.mode);for(const auto& option:numbers)u(option.name,c.*option.member);end();}

struct cancellation_bridge {
 struct state {int cancellation{-1},done{-1},error{};short cancellation_revents{},done_revents{};ogi::stop_source* stop{};const char* event{"none"};bool requested{},changed{};} shared{};
 int owned_cancel{-1},done_read{-1},done_write{-1},setup_error{},attribute_error{},wake_error{},join_error{};pthread_t thread{};bool started{},joined{};
 static void request(state& s,const char* event,int problem=0){s.event=event;s.error=problem;s.requested=true;s.changed=s.stop->request_stop();}
 static void* watch(void* opaque){auto& s=*static_cast<state*>(opaque);pollfd descriptors[2]{{s.cancellation,POLLIN,0},{s.done,POLLIN,0}};
  for(;;){const int ready=::poll(descriptors,2,-1);if(ready<0){if(errno==EINTR)continue;request(s,"poll_error",errno);return nullptr;}
   s.cancellation_revents=short(s.cancellation_revents|descriptors[0].revents);s.done_revents=short(s.done_revents|descriptors[1].revents);
   if(descriptors[0].revents&POLLNVAL){request(s,"cancel_fd_invalid",EBADF);return nullptr;}
   if(descriptors[0].revents&(POLLIN|POLLHUP|POLLERR)){
    unsigned char byte{};ssize_t count;do{count=::read(s.cancellation,&byte,1);}while(count<0&&errno==EINTR);
    if(count>0){request(s,"cancel_byte");return nullptr;}if(count==0){request(s,"cancel_eof");return nullptr;}
    if(errno!=EAGAIN&&errno!=EWOULDBLOCK){request(s,"cancel_read_error",errno);return nullptr;}
   }
   if(descriptors[1].revents&(POLLIN|POLLHUP|POLLERR|POLLNVAL)){s.event="operation_done";if(descriptors[1].revents&(POLLERR|POLLNVAL))s.error=EBADF;return nullptr;}
  }
 }
 void close_owned(){if(owned_cancel>=0)::close(owned_cancel);if(done_read>=0)::close(done_read);if(done_write>=0)::close(done_write);owned_cancel=done_read=done_write=-1;}
 bool start(int supplied,size_t stack_bytes,ogi::stop_source& stop){
  const int flags=::fcntl(supplied,F_GETFL);if(flags<0||(flags&O_ACCMODE)==O_WRONLY){setup_error=flags<0?errno:EBADF;return false;}
  owned_cancel=::dup(supplied);if(owned_cancel<0){setup_error=errno;return false;}int pair[2]{};if(::pipe(pair)){setup_error=errno;close_owned();return false;}done_read=pair[0];done_write=pair[1];
  const int owned[]{owned_cancel,done_read,done_write};for(const auto fd:owned){const int old=::fcntl(fd,F_GETFD);if(old<0||::fcntl(fd,F_SETFD,old|FD_CLOEXEC)){setup_error=errno;close_owned();return false;}}
  shared.cancellation=owned_cancel;shared.done=done_read;shared.stop=&stop;pthread_attr_t attributes{};setup_error=::pthread_attr_init(&attributes);if(setup_error){close_owned();return false;}setup_error=::pthread_attr_setstacksize(&attributes,stack_bytes);if(setup_error){attribute_error=::pthread_attr_destroy(&attributes);close_owned();return false;}setup_error=::pthread_create(&thread,&attributes,watch,&shared);attribute_error=::pthread_attr_destroy(&attributes);if(setup_error){close_owned();return false;}started=true;return true;
 }
 bool finish(){
  if(!started)return true;const unsigned char byte=1;ssize_t written;do{written=::write(done_write,&byte,1);}while(written<0&&errno==EINTR);if(written!=1)wake_error=written<0?errno:EIO;
  // Main retains the read end even after early helper exit: completion cannot
  // race a closed reader/SIGPIPE. Closing the writer also wakes via HUP.
  ::close(done_write);done_write=-1;do{join_error=::pthread_join(thread,nullptr);}while(join_error==EINTR);if(join_error)return false;joined=true;close_owned();return true;
 }
 void report(bool stop_requested)const{row("cancellation_bridge","joined_transport");b("started",started);b("joined",joined);u("setup_errno",uint64_t(setup_error));u("attribute_errno",uint64_t(attribute_error));u("wake_errno",uint64_t(wake_error));u("join_errno",uint64_t(join_error));b("stop_requested",stop_requested);
  if(!started||joined){::fputs(",\"event\":",stdout);quoted(shared.event);u("helper_errno",uint64_t(shared.error));u("cancel_poll_revents",uint64_t(uint16_t(shared.cancellation_revents)));u("done_poll_revents",uint64_t(uint16_t(shared.done_revents)));b("request_stop_called",shared.requested);b("request_stop_changed",shared.changed);}end();
 }
};
void budget(const char* name,const resident_sample_budget& m){row("provider",name);u("limit_bytes",m.limit_bytes);u("current_bytes",m.current_bytes);u("peak_bytes",m.peak_bytes);u("scratch_peak_bytes",m.scratch_peak_bytes);u("allocations",m.allocations);u("tracked_copy_bytes",m.tracked_copy_bytes);end();}
void budget(const char* name,const memory_budget& m){budget(name,{m.limit(),m.current(),m.peak(),m.scratch_peak(),m.allocation_count(),m.tracked_copy_bytes()});}
void index(const char* name,const working_fitch_index_metrics& m){
 row("index_storage_preparation",name);b("prepared",m.prepared);b("sparse_prepared",m.sparse_prepared);b("query_cancelled",m.query_cancelled);u("active_nodes",m.active_nodes);u("active_sites",m.active_sites);u("mask_cells",m.mask_cells);u("baseline_mask_bytes",m.baseline_mask_bytes);u("mask_bytes",m.mask_bytes);u("sparse_records",m.sparse_records);u("sparse_bytes",m.sparse_bytes);u("sparse_capture_cells",m.sparse_capture_cells);u("sparse_capture_ns",m.sparse_capture_ns);u("prepare_ns",m.prepare_ns);u("baseline_topology_ns",m.baseline_topology_ns);u("baseline_discovery_ns",m.baseline_discovery_ns);u("baseline_dp_lane_ns_sum",m.baseline_dp_lane_ns);u("baseline_node_site_cells",m.baseline_node_site_cells);u("baseline_edge_site_cells",m.baseline_edge_site_cells);u("workspace_bytes_bound",m.workspace_bytes);u("query_workspace_bytes",m.query_workspace_bytes);end();
 row("index_query_work",name);u("query_attempts",m.query_attempts);u("queries",m.queries);u("query_ns_sum",m.query_ns);u("affected_nodes",m.affected_nodes);u("node_site_cells",m.node_site_cells);u("edge_site_cells",m.edge_site_cells);u("ancestor_visits",m.ancestor_visits);u("topology_edge_visits",m.topology_edge_visits);u("sparse_seed_sites",m.sparse_seed_sites);u("sparse_row_sites",m.sparse_row_sites);u("sparse_changed_masks",m.sparse_changed_masks);u("sparse_unchanged_masks",m.sparse_unchanged_masks);u("sparse_support_lookups",m.sparse_support_lookups);u("sparse_default_lookups",m.sparse_default_lookups);u("sparse_edge_deltas",m.sparse_edge_deltas);u("sparse_queue_pops",m.sparse_queue_pops);u("scratch_allocations",m.scratch_allocations);u("scratch_initialized_entries",m.scratch_initialized_entries);u("scratch_reset_entries",m.scratch_reset_entries);u("support_cache_rows",m.support_cache_rows);u("support_cache_bytes",m.support_cache_bytes);u("support_cache_build_cells",m.support_cache_build_cells);u("support_cache_query_cells",m.support_cache_query_cells);u("support_cache_delta_cells",m.support_cache_delta_cells);end();
}
void operation_report(const resident_spr_checkpoint_report& r){
 row("checkpoint","native_return");b("attempted",r.attempted);b("scanned",r.scanned);b("verified",r.verified);b("published",r.published);b("improved",r.improved);b("cancelled",r.cancelled);u("baseline_TOTAL",r.baseline_score);u("baseline_UA",r.baseline_ua_score);u("TOTAL",r.score);u("UA",r.ua_score);u("reserved_bytes",r.reserved_bytes);u("total_ns",r.total_ns);u("support_cache_copy_bytes",r.support_cache_copy_bytes);u("captured_trial_scoring",uint64_t(r.operation.trial_scoring));end();
 const auto& s=r.scan.scan;row("scan","last_scan");b("attempted",s.attempted);b("baseline_scored",s.baseline_scored);b("complete",s.complete);b("incomplete",s.incomplete);b("cancelled",s.cancelled);u("counted_pairs",s.pairs);u("invalid_pairs",s.invalid_pairs);u("scored_pairs",s.scored_pairs);u("profitable_pairs",s.profitable_pairs);u("ties",s.ties);u("worse",s.worse);u("query_count",s.query_count);u("ranked_moves",s.ranked_moves);u("baseline_ns",s.baseline_ns);u("scan_ns",s.scan_ns);u("rank_ns",s.rank_ns);u("query_ns_sum",s.query_ns);u("allocation_delta",s.allocation_delta);u("copy_delta_bytes",s.copy_delta);u("initial_nodes",s.initial_nodes);u("initial_edges",s.initial_edges);u("live_nodes",s.live_nodes);u("live_edges",s.live_edges);u("node_slots",s.node_slots);u("edge_slots",s.edge_slots);u("initialized_lanes",r.scan.initialized_lanes);u("active_lanes",r.scan.active_lanes);u("enumeration_ns",r.scan.enumeration_ns);end();
 const auto& p=r.packets;const auto& c=r.checkpoint;row("packets","last_scan_fence");b("enumeration_complete",p.enumeration_complete);u("attempted_packets",p.attempted_packets);u("completed_packets",p.completed_packets);u("last_begin",p.last_begin);u("last_end",p.last_end);u("peak_packet_pairs",p.peak_packet_pairs);b("checkpoint_available",c.available);b("prefix_limited",c.prefix_limited);b("neighborhood_complete",c.neighborhood_complete);b("cancelled",c.cancelled);b("soft_budget_exhausted",c.budget_exhausted);u("max_scan_ns",c.max_scan_ns);u("scan_elapsed_ns",c.scan_elapsed_ns);u("best_src",c.best.src);u("best_dst",c.best.dst);u("best_TOTAL",c.best.score);u("best_UA",c.best.ua_score);end();
 const auto& t=r.retained;const auto& cohort=t.cohort;row("retained","trajectory");b("attempted",t.attempted);b("score_known",t.score_known);b("cancelled",t.cancelled);b("converged",t.converged);b("prefix_no_improvement",t.prefix_no_improvement);b("commit_limit_reached",t.commit_limit_reached);b("soft_budget_exhausted",t.budget_exhausted);u("initial_TOTAL",t.initial_score);u("initial_UA",t.initial_ua_score);u("TOTAL",t.score);u("UA",t.ua_score);u("attempted_scans",t.attempted_scans);u("completed_scans",t.completed_scans);u("committed_moves",t.committed_moves);u("counted_pairs",t.counted_pairs);u("scored_pairs",t.scored_pairs);u("invalid_pairs",t.invalid_pairs);u("profitable_pairs",t.profitable_pairs);u("ties",t.ties);u("worse",t.worse);u("attempted_packets",t.attempted_packets);u("completed_packets",t.completed_packets);u("scan_elapsed_ns",t.scan_elapsed_ns);u("total_ns",t.total_ns);end();
 row("cohort","cache_and_promotion");u("forks_attempted",cohort.forks_attempted);u("forks_completed",cohort.forks_completed);u("fork_ns",cohort.fork_ns);u("promotions_attempted",cohort.promotions_attempted);u("promotions_completed",cohort.promotions_completed);u("promoted_lanes",cohort.promoted_lanes);u("promotion_ns",cohort.promotion_ns);b("promotion_failed",cohort.promotion_failed);u("cache_build_attempts",cohort.cache_build_attempts);u("cache_builds",cohort.cache_builds);u("cache_reuses",cohort.cache_reuses);u("cache_promotion_attempts",cohort.cache_promotion_attempts);u("cache_promotions",cohort.cache_promotions);u("failure_live_nodes",cohort.failure_live_nodes);u("failure_live_edges",cohort.failure_live_edges);u("failure_node_slots",cohort.failure_node_slots);u("failure_edge_slots",cohort.failure_edge_slots);u("maintenance_mask_write_bytes",cohort.cache_maintenance.mask_write_bytes);u("maintenance_parent_writes",cohort.cache_maintenance.parent_writes);u("maintenance_appended_rows",cohort.cache_maintenance.appended_rows);u("maintenance_reused_rows",cohort.cache_maintenance.reused_rows);u("maintenance_sparse_rows_replaced",cohort.cache_maintenance.sparse_rows_replaced);u("maintenance_sparse_records_written",cohort.cache_maintenance.sparse_records_written);end();
 index("last_scan_index",s.index);index("retained_cache_preparation",cohort.cache_preparation);index("retained_candidate_queries",t.sparse_queries);index("retained_cache_maintenance",cohort.cache_maintenance.work);
 row("final_phases","projection_assignment_verification");u("projection_nodes",r.projection.nodes);u("projection_edges",r.projection.edges);u("projection_mutations",r.projection.mutations);u("projection_remap_bytes",r.projection.remap_bytes);u("projection_payload_copied_bytes",r.projection.payload_copied_bytes);u("projection_total_ns",r.projection.total_ns);u("assignment_TOTAL",r.assignment.score);u("assignment_UA",r.assignment.ua_score);u("assignment_active_sites",r.assignment.active_sites);u("assignment_node_site_cells",r.assignment.node_site_cells);u("assignment_edge_site_cells",r.assignment.edge_site_cells);u("assignment_total_ns",r.assignment.total_ns);u("verification_TOTAL",r.verification.score);u("verification_UA",r.verification.ua_score);u("verification_node_site_cells",r.verification.node_site_cells);u("verification_edge_site_cells",r.verification.edge_site_cells);u("verification_total_ns",r.verification.total_ns);end();
 budget("controller",r.controller);budget("main_working",r.main_working);budget("published_output",r.output);for(unsigned n=0;n<4;++n){char name[40]{};::snprintf(name,sizeof name,"lane%u_working",n);budget(name,r.lane_working[n]);::snprintf(name,sizeof name,"lane%u_scoring",n);budget(name,r.lane_scoring[n]);}budget("extra_final_scoring",r.extra_scoring);
}
bool same(object_handle a,object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
workspace_options settings(const configuration& c,ogi::stop_token token){workspace_options o{};o.workers=uint32_t(c.workers);o.input={c.max_input_bytes,c.max_spool_bytes,size_t(c.read_buffer_bytes)};o.max_nodes=c.max_nodes;o.max_edges=c.max_edges;o.aggregate_bytes=c.aggregate_bytes;o.controller_bytes=c.controller_bytes;o.working_bytes=c.working_bytes;o.score_bytes=c.score_bytes;o.output_bytes=c.output_bytes;o.seed_bytes=o.merge_bytes=o.merge_preparation_bytes=o.merge_donor_bytes=0;o.max_search_nodes=c.max_search_nodes;o.max_search_leaves=c.max_search_leaves;o.attempts=0;o.tile_sites=c.tile_sites;o.max_active_sites=c.max_active_sites;o.max_node_site_work=c.max_node_site_work;o.cancellation=token;o.radius_scoring=working_fitch_scoring::affected_ancestors;o.genome_access=fitch_genome_access::point;o.emission=fitch_emission::two_pass;o.max_journal_entries=0;o.fitch_generate_lanes=o.fitch_verify_lanes=1;return o;}
spr_checkpoint_options operation(const configuration& c){spr_checkpoint_options o{};o.radius=c.radius;o.pair_cap=c.cap;o.packet_pairs=c.packet;o.max_completed_packets=c.packets;o.support_cache_rows=c.support_rows;o.max_scan_ns=c.max_scan_ns;o.max_commits=c.commits;o.trial_scoring=::strcmp(c.mode,"sparse")==0?fitch_trial_scoring::sparse:fitch_trial_scoring::dense_control;return o;}
}
int main(int argc,char** argv){
 if(argc==2&&!::strcmp(argv[1],"--help")){usage();return 0;}configuration c{};if(!parse(argc,argv,c)){row("adapter_error","configuration");::fputs(",\"message\":\"missing, duplicate, unknown or invalid explicit argument\"",stdout);end();usage();return 2;}requested(c);
 ogi::stop_source stop{};cancellation_bridge bridge{};const bool bridged=bridge.start(int(c.cancel_fd),size_t(c.helper_stack_bytes),stop);if(!bridged){row("adapter_error","bridge_setup");b("input_open_attempted",false);b("checkpoint_called",false);end();operation_report({});bridge.report(stop.stop_requested());::fflush(stdout);return 3;}
 memory_budget main_memory{c.main_bytes},writer{c.writer_bytes};bool loaded{},called{},checkpoint_ok{},save_called{},save_ok=true,cleanup_ok=true;error load_error{},checkpoint_error{},save_error{};resident_spr_checkpoint_report report{};
 {
  workspace w{main_memory,settings(c,stop.get_token())};object_handle source{},result{};loaded=w.load("measurement_source",c.input,source,load_error);if(loaded){called=true;checkpoint_ok=w.spr_checkpoint("measurement_output",source,operation(c),result,report,checkpoint_error);}
  const bool joined=bridge.finish();error_row("load",loaded,load_error);row("invocation","checkpoint_call");b("called_once",called);end();error_row("spr_checkpoint",checkpoint_ok,checkpoint_error);operation_report(report);bridge.report(stop.stop_requested());budget("main_before_retirement",main_memory);
  if(!joined){row("adapter_error","pthread_join");::fputs(",\"message\":\"helper could not be joined; no retirement suffix is claimed\"",stdout);b("retirement_completed",false);b("suffix_unknown",true);end();::fflush(stdout);::_Exit(4);}
  const bool actual_output=report.published&&result.owner&&!same(source,result);const bool consistent_output=actual_output||(!report.published&&!result.owner);cleanup_ok&=consistent_output;
  if(checkpoint_ok&&actual_output&&::strcmp(c.output,"no-save")){save_called=true;native_save_metrics saved{};save_ok=w.save_graph(result,c.output,writer,save_error,saved);error_row("save_native_projection",save_ok,save_error);row("save","exclusive_native_projection");u("encoded_bytes",saved.encoded_bytes);u("bytes_written",saved.bytes_written);u("write_calls",saved.write_calls);u("buffer_bytes",saved.buffer_bytes);u("scratch_charge_bytes",saved.scratch_charge_bytes);u("allocations",saved.allocations);u("tracked_copy_bytes",saved.tracked_copy_bytes);u("total_ns",saved.total_ns);end();}
  row("save_policy","separate_from_checkpoint");b("requested",::strcmp(c.output,"no-save")!=0);b("attempted",save_called);b("ok",save_called&&save_ok);b("checkpoint_published",report.published);b("actual_distinct_output_handle",actual_output);b("publication_handle_consistent",consistent_output);end();budget("writer",writer);
  error drop_error{};if(actual_output){const bool ok=w.drop_graph(result,drop_error);cleanup_ok&=ok;error_row("drop_output",ok,drop_error);}if(loaded){drop_error={};const bool ok=w.drop_graph(source,drop_error);cleanup_ok&=ok;error_row("drop_source",ok,drop_error);}
  workspace_snapshot inventory{};error inventory_error{};const bool inspected=w.list_objects(inventory,inventory_error);error_row("inventory_after_retirement",inspected,inventory_error);row("retirement","workspace_still_alive");b("inventory_available",inspected);u("graph_count",inventory.graph_count);u("fold_count",inventory.fold_count);u("private_owned_bytes",inventory.private_owned_bytes);u("private_reserved_bytes",inventory.private_reserved_bytes);u("main_owned_bytes",inventory.main_owned_bytes);u("main_reserved_bytes",inventory.main_reserved_bytes);end();cleanup_ok&=inspected&&!inventory.graph_count&&!inventory.fold_count&&!inventory.private_owned_bytes&&!inventory.private_reserved_bytes;
 }
 budget("main_after_workspace_destruction",main_memory);budget("writer_after_workspace_destruction",writer);row("adapter_end","measurement_only");b("load_ok",loaded);b("checkpoint_ok",checkpoint_ok);b("checkpoint_published",report.published);b("save_attempted",save_called);b("save_ok",save_ok);b("cleanup_ok",cleanup_ok);b("main_drained",!main_memory.current());b("writer_drained",!writer.current());end();const bool output_ok=::fflush(stdout)==0&&!::ferror(stdout);
 return loaded&&checkpoint_ok&&save_ok&&cleanup_ok&&!main_memory.current()&&!writer.current()&&!bridge.setup_error&&!bridge.attribute_error&&!bridge.wake_error&&!bridge.join_error&&!bridge.shared.error&&output_ok?0:1;
}
