#include "larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
bool valid_label(const char* label) noexcept {
  if (!label) return false;
  for (size_t i=0;i<64;++i) {
    const unsigned char c=label[i];
    if (!c) return i!=0;
    const bool letter=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';
    if (!letter && (!i || c<'0' || c>'9')) return false;
  }
  return false;
}
bool row(FILE* output,const char* tag,const char* builder,const number* fields,size_t count) noexcept {
  if (fprintf(output,"%s %s",tag,builder)<0) return false;
  for (size_t i=0;i<count;++i)
    if (fprintf(output," %s=%llu",fields[i].name,static_cast<unsigned long long>(fields[i].value))<0) return false;
  return fputc('\n',output)!=EOF;
}
bool progress(FILE* output,const char* builder,const automatic_run_options& operation,
              const automatic_run_progress& p) noexcept {
  const number fields[]{
    {"initialized",p.initialized},{"next_iteration",p.next_iteration},
    {"total_iterations",operation.total_iterations},{"terminal",p.terminal},{"failed",p.failed},
    {"objective_observed",p.objective_observed},{"best_objective",p.best_observed_objective},
    {"idle_iterations",p.idle_iterations},{"patience",operation.rounds.patience},
    {"patience_triggered",p.patience_triggered},{"iteration_limit_reached",p.iteration_limit_reached},
    {"pending_resume",p.pending_resume},{"attempted_iterations",p.attempted_iterations},
    {"completed_iterations",p.completed_iterations},{"public_add_attempts",p.public_add_attempts},
    {"scan_lanes",operation.rounds.radii.scoring.scan_lanes}
  };
  return row(output,"optimizer_progress",builder,fields,sizeof(fields)/sizeof(*fields));
}
}
bool write_merger_optimize_chunk_response(FILE* output,const char* builder,bool begin,
    const resident_merger_auto_chunk_report& r) noexcept {
  const auto& work=r.work.rounds;
  const auto total=r.operation.total_iterations,cap=r.operation.rounds.max_iterations;
  if (!output || ferror(output) || !valid_label(builder) || !r.count || r.count>4 ||
      !total || !cap || cap>4 || work.attempted_iterations>cap ||
      work.completed_iterations>work.attempted_iterations || r.first_iteration>total ||
      work.attempted_iterations>total-r.first_iteration || r.before.next_iteration>total ||
      r.after.next_iteration>total) return false;
  for (uint64_t i=0;i<work.attempted_iterations;++i)
    if (!work.iterations[i].attempted || work.iterations[i].iteration!=r.first_iteration+i) return false;
  const auto& selection=work.last.last.common.rows[0];
  const number summary[]{
    {"builder_generation",work.status.handle.generation},{"admitted",r.admitted},
    {"completed",r.completed},{"cancelled",r.cancelled},{"problem",uint64_t(r.problem)},
    {"problem_offset",r.problem_offset},{"first_iteration",r.first_iteration},
    {"chunk_max_iterations",cap},{"chunk_limit_reached",r.chunk_limit_reached},
    {"run_completed",r.run_completed},{"resumed_previous",r.resumed_previous},
    {"attempted_iterations",work.attempted_iterations},{"completed_iterations",work.completed_iterations},
    {"baseline_added",work.baseline_added},{"alternatives_added",work.alternatives_added},
    {"public_add_attempts",work.public_add_attempts},{"last_whole",selection.whole},
    {"last_proper",selection.proper},{"last_no_eligible",selection.no_eligible},
    {"last_selected_leaves",selection.selection.selected_leaves},{"total_ns",work.total_ns}
  };
  if (!row(output,begin?"merger_optimize_begin":"merger_optimize_step",builder,
           summary,sizeof(summary)/sizeof(*summary)) || !progress(output,builder,r.operation,r.after)) return false;
  for (uint64_t i=0;i<work.attempted_iterations;++i) {
    const auto& t=work.iterations[i];
    const number fields[]{
      {"iteration",t.iteration},{"start",t.start},{"selection_iteration",t.selection_iteration},
      {"completed",t.completed},{"objective_observed",t.objective_observed},
      {"pre_objective",t.observed_pre_iteration_objective},{"best_objective",t.best_observed_objective},
      {"idle_iterations",t.idle_iterations},{"baseline_added",t.baseline_added},
      {"alternatives_added",t.alternatives_added},{"public_add_attempts",t.public_add_attempts},
      {"problem",uint64_t(t.problem)},{"total_ns",t.total_ns}
    };
    if (!row(output,"optimizer_iteration",builder,fields,sizeof(fields)/sizeof(*fields))) return false;
  }
  return !ferror(output);
}
bool write_merger_optimize_status_response(FILE* output,const char* builder,
    const resident_merger_optimize_status_report& r) noexcept {
  if (!output || ferror(output) || !valid_label(builder) || !r.handle.owner ||
      r.initialized!=r.state.progress.initialized ||
      (r.initialized && (!r.state.operation.total_iterations || !r.state.count ||
                        r.state.count>4 || r.state.progress.next_iteration>r.state.operation.total_iterations))) return false;
  const number fields[]{
    {"builder_generation",r.handle.generation},{"initialized",r.initialized},
    {"stale",r.stale},{"ready",r.ready},{"usable",r.usable},
    {"start",r.state.start},{"count",r.state.count}
  };
  if (!row(output,"merger_optimize_status",builder,fields,sizeof(fields)/sizeof(*fields))) return false;
  return (!r.initialized || progress(output,builder,r.state.operation,r.state.progress)) && !ferror(output);
}
}
