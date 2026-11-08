#pragma once
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <ogi_phylo/rs_spr.hpp>

namespace ogi_phylo {
namespace rs_local_spr_session_detail {struct engine;struct access;}
enum class rs_local_spr_session_phase : uint8_t {unavailable,paused,complete,stopped,finished,invalid};
// Distinct persistent providers outlive this controller and all result aliases.
// Successful begin/restore detach the original input provider domains.
// Begin rejects any role equal to an original source/observation/context or
// prepared-owner/scratch provider. Those input providers may then retire.
struct rs_local_spr_session_budgets {
  memory_budget* observations{};memory_budget* context{};memory_budget* owner{};
  memory_budget* scratch{};memory_budget* control{};
};
struct rs_local_spr_session_metrics {
  rs_local_spr_session_phase phase{rs_local_spr_session_phase::unavailable};
  rs_local_spr_search_metrics search{};
  rs_context_metrics context{};rs_local_spr_preparation_metrics preparation{};
  rs_local_spr_search_limits limits{};
  uint64_t setup_work{},clone_work{},copy_bytes{},advances{};
};
struct rs_local_spr_persistence_metrics {
  rs_local_spr_session_metrics session{};rs_spr_persistence_metrics storage{};
  uint64_t context_work{},preparation_work{},witness_work{},provider_limits[6]{};
};
// Soft yields occur only after joined complete starts. Hard midstart stops
// retain verified output/completed RNG and all attempted work, but are terminal.
class rs_local_spr_session {
  friend struct rs_local_spr_session_detail::access;
  struct state;state* data_{};memory_budget* memory_{};
 public:
  rs_local_spr_session() noexcept=default;
  ~rs_local_spr_session();
  rs_local_spr_session(const rs_local_spr_session&)=delete;
  rs_local_spr_session& operator=(const rs_local_spr_session&)=delete;
  bool begin(const rs_local_spr&,uint64_t,rs_local_spr_session_budgets,const load_options&,
      rs_local_spr_search_limits,rs_local_spr_session_metrics&,error&) noexcept;
  bool advance(uint64_t max_complete_starts,rs_local_spr_session_metrics&,error&,ogi::stop_token={}) noexcept;
  bool inspect(rs_local_spr_session_metrics&,error&) const noexcept;
  bool finish(rs_local_spr_collection&,rs_local_spr_session_metrics&,error&,ogi::stop_token={}) noexcept;
  bool checkpoint(const char*,memory_budget& io,rs_spr_persistence_limits,
      rs_local_spr_persistence_metrics&,error&) const noexcept;
  // BASIS is an exact full-observation input borrowed only for this call;
  // every supplied role must differ from its backing/observation providers.
  // Reconstruction has a separate persistence cap; saved search is not refueled.
  bool restore(const rs_fold&,const char*,rs_local_spr_session_budgets,const load_options&,
      memory_budget& io,rs_spr_persistence_limits,rs_local_spr_persistence_metrics&,error&) noexcept;
  void reset() noexcept;
};
}
