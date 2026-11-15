#pragma once

#include <ogi_phylo/radius_spr_collect.hpp>
#include "working_fitch_internal.hpp"

namespace ogi_phylo { struct radius_spr_walk_job; struct radius_spr_walk_step; }

namespace ogi_phylo::radius_spr_detail {
inline bool numeric_policy(const fitch_options& options,working_fitch_scoring scoring,error& err,uint64_t id) noexcept {
  if(!options.numeric_source_removal)return true;
  if(scoring!=working_fitch_scoring::affected_ancestors||options.trial_scoring!=fitch_trial_scoring::sparse||
     !options.source_removal_reuse||!options.numeric_source_records||options.numeric_source_records==__UINT64_MAX__||
     !options.numeric_source_bytes||options.numeric_source_bytes==__UINT64_MAX__||
     !options.numeric_source_work||options.numeric_source_work==__UINT64_MAX__)
    return fail(err,errc::invalid_graph,id,"numeric source reuse requires indexed sparse cohorts and positive finite limits");
  return true;
}
struct lateral_pair { uint64_t src{}, dst{}, lca{}; };
// One compact SOURCE epoch. Sorting groups exact sibling-leaf genomes, then
// restores logical-ID order for cursor lookup. No worker borrows these records.
class source_filter {
  struct leaf { uint64_t id{}, parent{}, order{}, fingerprint{}, dense{}; bool condensed{}; };
  buffer<leaf> leaves_;
 public:
  explicit source_filter(memory_budget& memory) noexcept : leaves_{memory,true} {}
  bool prepare(const radius_spr_parallel_job&,radius_spr_source_metrics&,ogi::stop_token,error&,bool retained=false) noexcept;
  bool excluded(uint64_t id,size_t& position) const noexcept;
  void release() noexcept { leaves_=buffer<leaf>{}; }
};
// Constant-size cursor over one restored baseline. Trial appends never enter
// its latched source bound, and every advance follows a complete rollback.
class lateral_cursor {
  const working_tree& tree_;
  const uint64_t bound_, root_, radius_;
  const source_filter* filter_{};
  size_t leaf_next_{};
  uint64_t source_next_{}, src_{spr_no_id}, lca_{spr_no_id}, previous_{spr_no_id}, ascent_{};
  uint64_t sibling_{spr_no_id}, destination_{spr_no_id}, subtree_{spr_no_id}, depth_{}, remaining_{};
  uint64_t parent(uint64_t) const noexcept;
  void advance_subtree() noexcept;
 public:
  lateral_cursor(const working_tree&,uint64_t radius,const source_filter* = nullptr) noexcept;
  bool next(lateral_pair&) noexcept;
};
// Private compiled seam: same complete scan as radius-best, no winner replay.
// Optional invocation-local part filter and compact capture. CAPTURE observes
// a complete exact score while the trial is still pending, before rollback.
// No callback or pending topology view is retained by the scanner. False is
// terminal and still rolls back; completed numerical work remains reported.
struct part_capture {
  void* context{};
  bool (*eligible)(void*,const lateral_pair&) noexcept{};
  bool (*capture)(void*,const working_tree&,const spr_result&,const radius_spr_candidate&,const radius_spr_report&,error&) noexcept{};
};
bool run_scan(radius_spr_job&, ogi::stop_token,const part_capture* = nullptr,
    working_fitch_detail::scan_index* retained=nullptr) noexcept;
// Validated coordinator/range calls only. Enumeration uses the restored
// baseline and writes only pair identity. Range scoring shares the serial
// pair evaluator, takes one known baseline and never commits a trial.
bool query_baseline(radius_spr_job&, ogi::stop_token,
                    working_fitch_detail::scan_index* = nullptr,
                    const working_fitch_detail::support_row_plan* = nullptr) noexcept;
bool enumerate_pairs(radius_spr_job&, ogi::stop_token,const working_tree* logical=nullptr,
                     const source_filter* = nullptr) noexcept;
bool count_pairs(radius_spr_job&, ogi::stop_token,const working_tree* logical=nullptr,
                 const source_filter* = nullptr) noexcept;
bool score_range(radius_spr_job&, uint64_t begin, uint64_t end, ogi::stop_token,
                 const working_fitch_detail::scan_index::query_lane* = nullptr,
                 const graph* logical_coordinates=nullptr,bool reuse_scratch=false,
                 uint64_t candidate_base=0) noexcept;
// Replay one already-scored witness on the EXACT restored scan baseline. This
// concrete tail is shared by strict-best and random walk; it never rescores or
// assigns any best_* meaning to the choice. Every pending failure is resolved.
struct replay_result {
  sampling_job_status status{sampling_job_status::running};
  bool committed{}, cancelled{};
  spr_result move{};
  uint64_t validation_ns{};
};
bool replay(working_tree&, uint64_t src, uint64_t dst, uint64_t id,
            replay_result&, error&, ogi::stop_token) noexcept;
}

namespace ogi_phylo::radius_spr_walk_detail {
// Concrete leaves shared by the serial kernel and a validated coordinator.
// No callbacks or ownership transfer: one segment observation surrounds all
// admitted work, and the complete scored journal precedes policy/replay.
struct segment_observation {
  radius_spr_walk_job& job;
  uint64_t allocations{}, copies{}, started{};
  segment_observation(radius_spr_walk_job&, uint64_t started) noexcept;
  ~segment_observation();
};
void begin_segment(radius_spr_walk_job&) noexcept;
void begin_step(radius_spr_walk_job&, radius_spr_walk_step&) noexcept;
bool consume_scan(radius_spr_walk_job&, radius_spr_walk_step&, bool complete,
                  uint64_t step_started, ogi::stop_token) noexcept;
// Bounded uniform caller already counted eligibility, drew through select(),
// and copied its selected witness. Same budget/replay/final observation leaf.
bool consume_choice(radius_spr_walk_job&,radius_spr_walk_step&,bool complete,
                    uint64_t step_started,ogi::stop_token) noexcept;
// COMPLETE mapped scores are already joined. Publish genuine MAIN history in
// original record order; no validation/Fitch allocation or commit in this pass.
bool history_trials(radius_spr_walk_job&, radius_spr_walk_step&, ogi::stop_token) noexcept;
}

namespace ogi_phylo::radius_spr_collect_detail {
bool check_parallel(const radius_spr_parallel_job&, const sampling_spr_batch_metrics&,
                    const error& output, bool& output_safe,
                    memory_budget*, uint64_t aggregate,
                    uint64_t& admission, error&) noexcept;
bool check_ranked_packets(const radius_spr_ranked_packet_job&,const sampling_spr_batch_metrics&,
                         const error&,bool& output_safe,memory_budget*,uint64_t aggregate,
                         uint64_t& admission,error&,bool retained=false) noexcept;
bool initialize_parallel_lane(radius_spr_parallel_job&, size_t, error&) noexcept;
bool prepare_parallel(radius_spr_parallel_job&, ogi::stop_token, error&,
                      working_fitch_detail::scan_index* = nullptr,
                      radius_spr_detail::source_filter* = nullptr) noexcept;
bool prepare_ranked_packets(radius_spr_ranked_packet_job&,ogi::stop_token,error&,
                            working_fitch_detail::scan_index* = nullptr,
                            radius_spr_detail::source_filter* = nullptr,bool retained=false,
                            const working_fitch_detail::support_row_plan* = nullptr,
                            bool seed_initial_score=false) noexcept;
bool score_parallel_lane(radius_spr_parallel_job&, size_t, ogi::stop_token,
                         const working_fitch_detail::scan_index::query_lane* = nullptr,
                         uint64_t candidate_base=0,bool retained=false) noexcept;
bool finish_parallel(radius_spr_parallel_job&, bool succeeded, ogi::stop_token, error&) noexcept;
bool accumulate_parallel(radius_spr_parallel_job&,error&) noexcept;
bool rank_candidate(const radius_spr_candidate&,uint64_t ordinal,uint64_t baseline,
                    uint64_t limit,radius_spr_rank* chosen,uint64_t& selected,error&) noexcept;
bool uniform_eligible(const radius_spr_candidate&,uint64_t baseline,uint64_t threshold) noexcept;
}
