#include <ogi_phylo/larch3_grammar_union_trace.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi/io/owned_temporary_file.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ogi_phylo::larch3 {
namespace {
constexpr uint64_t writer_memory = uint64_t{128} << 10;
constexpr uint64_t minimum_memory = uint64_t{1} << 20;
unsigned long long wire(uint64_t value) noexcept { return value; }

struct completed_receipt {
  char target[4096]{}, temporary[4096]{};
  ogi::io::owned_temporary_file file{};
  int fd{-1};
  ~completed_receipt() { if (fd >= 0) (void)close(fd); }

  bool open(error& err) noexcept {
    const auto count = snprintf(temporary, sizeof temporary, "%s.XXXXXX", target);
    if (count < 0 || size_t(count) >= sizeof temporary)
      return fail(err,errc::resource_limit,0,"grammar trace receipt path exceeds capacity");
    if (file.create(target,temporary))
      return fail(err,errc::io,0,"grammar trace receipt temporary creation failed");
    fd = file.release_descriptor();
    return fd >= 0 || fail(err,errc::io,0,"grammar trace receipt descriptor unavailable");
  }
  bool publish(error& err) noexcept {
    const auto result = close(fd);
    fd = -1;
    if (result) return fail(err,errc::io,0,"grammar trace receipt close failed");
    return !file.publish_no_replace() ||
      fail(err,errc::io,0,"grammar trace receipt publication failed");
  }
};

void artifact(char (&name)[96],const char* kind,uint64_t id,const char* suffix) noexcept {
  (void)snprintf(name,sizeof name,"%s-%llu%s",kind,wire(id),suffix);
}

bool arc_list(char (&out)[320],const working_tree& tree,const uint64_t* ids,uint32_t count,
    bool active,error& err) noexcept {
  if (count > 4) return fail(err,errc::invalid_graph,count,"grammar trace move arc count is invalid");
  size_t used{};
  for (uint32_t i=0;i<count;++i) {
    const auto id = ids[i];
    if (id >= tree.edge_slots() || tree.edge_at(id).active != active)
      return fail(err,errc::invalid_graph,id,"grammar trace move arc identity is invalid");
    const auto& link = tree.edge_at(id);
    const auto n = snprintf(out+used,sizeof out-used,"%s%llu:%llu:%llu",i?",":"",
      wire(id),wire(link.parent),wire(link.child));
    if (n < 0 || size_t(n) >= sizeof out-used)
      return fail(err,errc::overflow,id,"grammar trace move arc row exceeds capacity");
    used += size_t(n);
  }
  return true;
}
}

grammar_union_trace::~grammar_union_trace() { if (journal_ >= 0) (void)close(journal_); }

bool grammar_union_trace::path(const char* name,char* out,size_t capacity,error& err) noexcept {
  const auto length = snprintf(out,capacity,"%s/%s",directory_,name);
  return (length >= 0 && size_t(length) < capacity) ||
    fail(err,errc::resource_limit,serial_,"grammar trace path exceeds capacity");
}

bool grammar_union_trace::open(const char* directory,uint64_t byte_limit,uint64_t memory_bytes,error& err) noexcept {
  if (directory_ || !directory || !*directory || !byte_limit || byte_limit == __UINT64_MAX__ ||
      memory_bytes < minimum_memory || memory_bytes == __UINT64_MAX__)
    return fail(err,errc::resource_limit,0,"grammar union trace requires finite limits and at least 1 MiB of memory");
  struct stat kind{};
  if (stat(directory,&kind) || !S_ISDIR(kind.st_mode))
    return fail(err,errc::io,0,"grammar union trace requires an existing directory");
  directory_ = directory;
  byte_limit_ = byte_limit;
  memory_bytes_ = memory_bytes;
  char name[4096]{};
  if (!path("trace.tsv",name,sizeof name,err)) return false;
  journal_ = ::open(name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);
  if (journal_ < 0) return fail(err,errc::io,0,"cannot exclusively create grammar trace journal");
  return write_row(journal_,err,"trace\tversion=1\tbyte_limit=%llu\tmemory_bytes=%llu\n",
    wire(byte_limit_),wire(memory_bytes_));
}

bool grammar_union_trace::finish(bool complete,error& err) noexcept {
  if (journal_ < 0) return !directory_;
  error detail{};
  const bool sealed = !complete || (!stop(detail) && write_row(journal_,detail,
    "seal\tstatus=complete\tartifacts=%llu\tdonors=%llu\n",wire(serial_),wire(donor_serial_)));
  const auto result = close(journal_);
  journal_ = -1;
  if (!sealed) { err = detail; return false; }
  return !result || fail(err,errc::io,written_,"grammar trace journal close failed");
}

bool grammar_union_trace::stop(error& err) const noexcept {
  if (problem_.code != errc::none) { err = problem_; return true; }
  if (journal_ < 0) {
    (void)fail(err,errc::invalid_graph,0,"grammar union trace is closed");
    return true;
  }
  return false;
}

bool grammar_union_trace::refuse(error& err,const error& problem,bool after_add) noexcept {
  if (after_add) {
    // A completed real add is still observable even if there is no space to
    // journal its receipt or record the particular capture failure.
    error ignored{};
    (void)write_row(journal_,ignored,"capture_refused\tid=%llu\tafter_add=1\tcode=%u\toffset=%llu\n",
      wire(serial_),unsigned(problem.code),wire(problem.offset));
    (void)fail(problem_,problem.code,problem.offset,
      "grammar trace refused after native add; accepted merge prefix is retained");
    err = problem_;
    return false;
  }
  problem_ = problem;
  err = problem_;
  return false;
}

bool grammar_union_trace::next(uint64_t& out,error& err) noexcept {
  if (stop(err)) return false;
  if (serial_ == __UINT64_MAX__)
    return fail(err,errc::overflow,serial_,"grammar trace artifact identity overflow");
  out = ++serial_;
  return true;
}

bool grammar_union_trace::new_donor(grammar_union_trace_member& member,error& err) noexcept {
  if (stop(err)) return false;
  if (donor_serial_ == __UINT64_MAX__)
    return fail(err,errc::overflow,donor_serial_,"grammar trace donor identity overflow");
  member.donor = ++donor_serial_;
  return true;
}

bool grammar_union_trace::write_row(int fd,error& err,const char* format,...) noexcept {
  char row[2048]{};
  va_list arguments;
  va_start(arguments,format);
  const auto count = vsnprintf(row,sizeof row,format,arguments);
  va_end(arguments);
  if (count < 0 || size_t(count) >= sizeof row)
    return fail(err,errc::overflow,serial_,"grammar trace row exceeds capacity");
  if (uint64_t(count) > byte_limit_-written_)
    return fail(err,errc::resource_limit,written_,"grammar trace total byte capacity reached");
  size_t offset{};
  while (offset < size_t(count)) {
    const auto n = write(fd,row+offset,size_t(count)-offset);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) return fail(err,errc::io,written_,"grammar trace write failed");
    offset += size_t(n);
    written_ += uint64_t(n);
  }
  return true;
}

bool grammar_union_trace::save(const graph& owned,const char* name,memory_budget& memory,error& err) noexcept {
  char destination[4096]{};
  if (!path(name,destination,sizeof destination,err)) return false;
  if (written_ == byte_limit_)
    return fail(err,errc::resource_limit,written_,"grammar trace total byte capacity reached");
  native_save_metrics metrics{};
  const bool okay = save_native_bounded(owned,destination,byte_limit_-written_,memory,err,metrics);
  written_ += metrics.bytes_written;
  return okay;
}

bool grammar_union_trace::add(merge_dag& merger,const graph& donor,const grammar_union_trace_member& member,
    const load_options& limits,ogi::stop_token cancellation,bool& added,uint64_t& receipt,error& err) noexcept {
  added = false; receipt = 0;
  uint64_t id{};
  if (!next(id,err)) return false;
  error detail{};
  const auto attempt = [&]() noexcept {
    if (cancellation.stop_requested())
      return fail(detail,errc::unsupported,id,"grammar union trace cancelled before merger add");
    const auto retained = merger.retained_subdag_status();
    if (retained.intent_count || retained.dirty)
      return fail(detail,errc::unsupported,id,"grammar union trace requires an ordinary merger without retained root intents");
    const bool has_before = merger.metrics.graphs_added != 0;
    const auto old_revision = merger.mutation_revision();
    grammar_union_limits bound{};
    if (limits.max_nodes < bound.max_nodes) bound.max_nodes = limits.max_nodes;
    if (limits.max_edges < bound.max_edges) bound.max_edges = limits.max_edges;
    if (donor.nodes.size() > bound.max_nodes || donor.edges.size() > bound.max_edges)
      return fail(detail,errc::resource_limit,id,"grammar union trace donor exceeds the proof graph bounds");
    const auto available = memory_bytes_ - writer_memory;
    const auto private_bytes = available / 4;
    memory_budget snapshots{available-2*private_bytes}, proof_memory{private_bytes},
      query_memory{private_bytes}, writer{writer_memory};
    graph before{}, after{};
    auto snapshot_options = limits;
    snapshot_options.memory = &snapshots;
    snapshot_options.max_nodes = bound.max_nodes;
    snapshot_options.max_edges = bound.max_edges;
    char before_name[96]{}, donor_name[96]{}, after_name[96]{}, receipt_name[96]{};
    artifact(before_name,"union",id,"-before.pb");
    artifact(donor_name,"union",id,"-donor.pb");
    artifact(after_name,"union",id,"-after.pb");
    artifact(receipt_name,"union",id,".tsv");

    // Failure before the call leaves the actual merger prefix untouched.
    if ((has_before && !merger.snapshot(before,snapshot_options,detail)) ||
        (has_before && !save(before,before_name,writer,detail)) ||
        !save(donor,donor_name,writer,detail)) return false;
    if (cancellation.stop_requested())
      return fail(detail,errc::unsupported,id,"grammar union trace cancelled before merger add");
    if (!write_row(journal_,detail,"add_intent\tid=%llu\tdonor=%llu\tmerger_generation=%llu\tbefore_revision=%llu\n",
          wire(id),wire(member.donor),wire(member.merger_generation),wire(old_revision))) return false;
    added = merger.add(donor,detail);
    if (!added) {
      error ignored{};
      (void)write_row(journal_,ignored,"add_failed\tid=%llu\tmerger_usable=%u\tafter_revision=%llu\tcode=%u\toffset=%llu\n",
        wire(id),unsigned(merger.usable()),wire(merger.mutation_revision()),unsigned(detail.code),wire(detail.offset));
      return false;
    }
    if (!merger.snapshot(after,snapshot_options,detail)) return false;

    grammar_union_provenance proof{};
    grammar_union_report report{};
    // An empty merger has no preceding graph. Its actual first donor also
    // supplies the old argument for validation; the receipt emits no old rows.
    if (!proof.initialize(has_before?before:donor,after,donor,proof_memory,query_memory,
          bound,report,detail,cancellation) || !save(after,after_name,writer,detail)) return false;
    const auto view = proof.view();
    const auto role = member.role == grammar_union_trace_role::baseline ? "baseline" :
      member.role == grammar_union_trace_role::endpoint ? "endpoint" : "explicit";
    completed_receipt output{};
    if (!path(receipt_name,output.target,sizeof output.target,detail) || !output.open(detail) ||
        !write_row(output.fd,detail,
          "union\tid=%llu\trole=%s\tdonor=%llu\tmerger_generation=%llu\tstage=%llu\tsample=%llu\tseed=%llu"
          "\tbefore=%s\tdonor_tree=%s\tafter=%s\tbefore_revision=%llu\tafter_revision=%llu"
          "\tscore_available=%u\tTOTAL=%llu\tactual_ua=%llu\twork=%llu\tprovenance_work=%llu"
          "\tcopy_bytes=%llu\towner_peak_bytes=%llu\tquery_peak_bytes=%llu\tsnapshot_peak_bytes=%llu"
          "\tnodes=%llu\tgroups=%llu\tedges=%llu\tgraphs_added=%llu"
          "\told_reference_id_projected=%u\tdonor_reference_id_projected=%u\n",
          wire(id),role,wire(member.donor),wire(member.merger_generation),wire(member.stage),wire(member.sample),wire(member.seed),
          has_before?before_name:"-",donor_name,after_name,wire(old_revision),wire(merger.mutation_revision()),
          unsigned(member.score_available),wire(member.TOTAL),wire(member.actual_ua),wire(report.work),wire(report.provenance_work),
          wire(report.copy_bytes),wire(report.owner_peak_bytes),wire(report.query_peak_bytes),wire(snapshots.peak()),
          wire(view.old_map.new_nodes),wire(view.old_map.new_groups),wire(view.old_map.new_edges),wire(merger.metrics.graphs_added),
          unsigned(has_before&&report.old_map.reference_id_projected),unsigned(report.donor_map.reference_id_projected)))
      return false;
    const auto tallies = [&](const char* kind,const grammar_union_origin* entries,uint64_t count) noexcept {
      for (uint64_t i=0;i<count;++i)
        if (!write_row(output.fd,detail,"%s\t%llu\t%llu\t%llu\n",kind,wire(i),
              wire(has_before?entries[i].old_preimages:0),wire(entries[i].donor_preimages))) return false;
      return true;
    };
    const auto mappings = [&](const char* kind,const dag_fitch_chart_extension_view& map) noexcept {
      for (uint64_t i=0;i<map.old_edges;++i)
        if (!write_row(output.fd,detail,"%s\t%llu\t%llu\n",kind,wire(i),wire(map.edges[i]))) return false;
      return true;
    };
    return tallies("node",view.nodes,view.old_map.new_nodes) &&
      tallies("group",view.groups,view.old_map.new_groups) &&
      tallies("edge",view.edges,view.old_map.new_edges) &&
      (!has_before || mappings("old_edge",view.old_map)) && mappings("donor_edge",view.donor_map) &&
      output.publish(detail);
  };
  if (!attempt()) return refuse(err,detail,added);
  receipt = id;
  return true;
}

bool grammar_union_trace::begin_donor(const grammar_union_trace_member& member,uint64_t baseline_receipt,
    uint64_t root,const radius_spr_optimizer_options& mode,error& err) noexcept {
  if (stop(err)) return false;
  char name[96]{};
  artifact(name,"union",baseline_receipt,"-donor.pb");
  error detail{};
  return write_row(journal_,detail,"donor\tid=%llu\tbaseline=%s\tunion=%llu\tstage=%llu\tsample=%llu"
      "\tseed=%llu\tTOTAL=%llu\tactual_ua=%llu\troot=%llu\tengine=%s\tneutral_seed=%llu\tradius=%llu\tmax_radius=%llu\n",
      wire(member.donor),name,
      wire(baseline_receipt),wire(member.stage),wire(member.sample),wire(member.seed),wire(member.TOTAL),
      wire(member.actual_ua),wire(root),mode.edit_mode==radius_spr_edit_mode::grammar?"grammar":"radius",
      wire(mode.neutral_seed),wire(mode.radius),wire(mode.max_radius)) ||
    refuse(err,detail,false);
}

bool grammar_union_trace::record_move(uint64_t donor,uint64_t event,const working_tree& tree,
    const radius_spr_optimizer_accepted_event& accepted,error& err) noexcept {
  if (stop(err)) return false;
  const auto& m = accepted.move;
  char removed[320]{}, added[320]{};
  error detail{};
  return (arc_list(removed,tree,m.removed_edges,m.removed_count,false,detail) &&
    arc_list(added,tree,m.new_edges,m.new_count,true,detail) &&
    write_row(journal_,detail,"move\tdonor=%llu\tevent=%llu\tordinal=%llu\tsrc=%llu\tdst=%llu"
      "\told_parent=%llu\told_destination_parent=%llu\tnew_parent=%llu\tbridge_child=%llu"
      "\tsuppressed=%u\tneutral=%u\tpulse=%llu\tbefore_TOTAL=%llu\tbefore_ua=%llu"
      "\tTOTAL=%llu\tactual_ua=%llu\telapsed_ns=%llu\tremoved=%s\tadded=%s\n",wire(donor),wire(event),
      wire(accepted.ordinal),wire(m.src),wire(m.dst),wire(m.old_parent),wire(m.old_destination_parent),
      wire(m.new_parent),wire(m.bridge_child),unsigned(m.suppressed),unsigned(accepted.neutral),wire(accepted.pulse),
      wire(accepted.before_score),wire(accepted.before_ua_score),wire(accepted.score),wire(accepted.ua_score),
      wire(accepted.elapsed_ns),removed,added)) || refuse(err,detail,false);
}

bool grammar_union_trace::record_normalization(uint64_t donor,uint64_t event,
    const radius_spr_optimizer_normalization_event& normalized,error& err) noexcept {
  if (stop(err)) return false;
  error detail{};
  return write_row(journal_,detail,"normalize\tdonor=%llu\tevent=%llu\tordinal=%llu\tretired_child=%llu"
      "\tboundary=%llu\tbefore_TOTAL=%llu\tbefore_ua=%llu\tTOTAL=%llu\tactual_ua=%llu\n",
      wire(donor),wire(event),wire(normalized.ordinal),wire(normalized.retired_child),wire(normalized.boundary),
      wire(normalized.before_score),wire(normalized.before_ua_score),wire(normalized.score),wire(normalized.ua_score)) ||
    refuse(err,detail,false);
}

bool grammar_union_trace::end_donor(const grammar_union_trace_member& member,uint64_t endpoint_receipt,
    const graph& endpoint,uint64_t accepted,uint64_t normalized,error& err) noexcept {
  if (stop(err)) return false;
  char name[96]{};
  error detail{};
  if (endpoint_receipt) artifact(name,"union",endpoint_receipt,"-donor.pb");
  else {
    artifact(name,"donor",member.donor,"-endpoint.pb");
    memory_budget writer{writer_memory};
    if (!save(endpoint,name,writer,detail)) return refuse(err,detail,false);
  }
  return write_row(journal_,detail,"endpoint\tdonor=%llu\tendpoint=%s\tdisposition=%s\tunion=%llu"
      "\taccepted=%llu\tnormalized=%llu\tTOTAL=%llu\tactual_ua=%llu\tcomplete=1\n",
      wire(member.donor),name,endpoint_receipt?"added":"unchanged",wire(endpoint_receipt),
      wire(accepted),wire(normalized),wire(member.TOTAL),wire(member.actual_ua)) || refuse(err,detail,false);
}

bool grammar_union_trace::record_chart(const graph& source,const graph& winner,const uint64_t* edges,size_t count,
    const dag_fitch_chart_metrics& metrics,uint64_t TOTAL,uint64_t actual_ua,error& err) noexcept {
  uint64_t id{};
  if (!next(id,err)) return false;
  error detail{};
  const auto attempt = [&]() noexcept {
    if (!edges || count != winner.edges.size() || metrics.best_score != TOTAL)
      return fail(detail,errc::invalid_graph,id,"grammar trace chart edge/score binding is invalid");
    for (size_t i=0;i<count;++i)
      if (edges[i]>=source.edges.size())
        return fail(detail,errc::invalid_graph,edges[i],"grammar trace chart edge is out of range");
    char source_name[96]{}, winner_name[96]{}, receipt_name[96]{};
    artifact(source_name,"chart",id,"-source.pb");
    artifact(winner_name,"chart",id,"-winner.pb");
    artifact(receipt_name,"chart",id,".tsv");
    memory_budget writer{writer_memory};
    completed_receipt output{};
    if (!save(source,source_name,writer,detail) || !save(winner,winner_name,writer,detail) ||
        !path(receipt_name,output.target,sizeof output.target,detail) || !output.open(detail) ||
        !write_row(output.fd,detail,"chart\tid=%llu\tsource=%s\twinner=%s\tTOTAL=%llu\tactual_ua=%llu"
          "\texact=%u\tcomplete=%u\tverified=1\twork=%llu\tpreparation_work=%llu\tsearch_work=%llu"
          "\tmaterialization_work=%llu\tstates=%llu\tcombinations=%llu\textension_generation=%llu"
          "\textensions=%llu\textension_mapping_work=%llu\textension_remap_work=%llu\textension_repair_work=%llu"
          "\textension_reused_nodes=%llu\textension_repaired_nodes=%llu\textension_skipped_products=%llu\n",
          wire(id),source_name,winner_name,wire(TOTAL),wire(actual_ua),unsigned(metrics.optimal),unsigned(metrics.completed),
          wire(metrics.work),wire(metrics.preparation_work),wire(metrics.search_work),wire(metrics.materialization_work),
          wire(metrics.states),wire(metrics.combinations),wire(metrics.extension.generation),wire(metrics.extension.applied),
          wire(metrics.extension.mapping_work),wire(metrics.extension.remap_work),wire(metrics.extension.repair_work),
          wire(metrics.extension.reused_nodes),wire(metrics.extension.repaired_nodes),wire(metrics.extension.skipped_products)))
      return false;
    for (size_t i=0;i<count;++i)
      if (!write_row(output.fd,detail,"edge\t%llu\n",wire(edges[i]))) return false;
    return output.publish(detail);
  };
  return attempt() || refuse(err,detail,false);
}
} // namespace ogi_phylo::larch3
