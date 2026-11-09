#pragma once
#include <ogi_phylo/rs_local_spr_session.hpp>
#include "rs_locus_trajectory_internal.hpp"
#include "rs_local_spr_execution_internal.hpp"
#include "rs_materialize_internal.hpp"

namespace ogi_phylo::rs_local_spr_session_detail {
inline constexpr uint64_t no_local_key=__UINT64_MAX__;
struct local_retention;
struct key_record {
  uint64_t first{},first_start{no_local_key},donor{no_local_key},total{},ua{};bool endpoint{};
};
// One multistart controller serves call-local and retained consumers. Prepared
// owners/providers are stable through this immovable engine; tokens are not.
struct engine {
  memory_budget& control;
  rs_local_spr* prepared{};rs_local_spr_collection* collection{};
  local_retention* local{};
  rs_local_spr working{};rs_local_spr_preparation_metrics working_preparation{};
  rs_local_spr_execution_detail::pool owned_runtime;
  rs_local_spr_execution_detail::pool* runtime{};
  rs_materialize_detail::tree next;
  buffer<key_record> records;buffer<uint64_t> words,key;
  load_options output{};rs_local_spr_search_limits limits{};
  rs_local_spr_search_metrics report{};
  uint64_t next_start{},rng{},draws{},key_words{},key_baseline{},control_copies{},scratch_copies{};
  uint64_t copied_history{};
  uint64_t finish_reserve_work{};
  rs_local_spr_protection_metrics protection_history{},protection_baseline{};
  bool ready{},terminal{},capped{},seed_reused{},reserve_publication{};
  explicit engine(memory_budget& c) noexcept:control{c},owned_runtime{c},next{c},
    records{c,true},words{c,true},key{c,true}{}
  engine(const engine&)=delete;engine& operator=(const engine&)=delete;
  rs_local_spr_outcome begin(rs_local_spr&,uint64_t,const load_options&,rs_local_spr_search_limits,
      rs_local_spr_collection&,error&,const rs_locus_trajectory_detail::seed_witness* =nullptr,
      rs_local_spr_execution_detail::pool* =nullptr,bool reserve_publication=false,local_retention* =nullptr) noexcept;
  rs_local_spr_outcome advance(uint64_t,error&,ogi::stop_token={}) noexcept;
  bool intern(bool,uint64_t&,rs_context_detail::meter&,error&) noexcept;
  bool rebuild(bool,rs_local_spr_pair,rs_context_detail::meter&,error&) noexcept;
  bool consume(uint64_t,error&) noexcept;
  bool reserve_finish(uint64_t,error&) noexcept;
  bool prepare_local(error&) noexcept;
  bool local_objective(uint64_t&,uint64_t&,rs_context_detail::meter&,error&) noexcept;
  bool finish_local(error&) noexcept;
  bool decode_local(uint64_t,rs_materialize_detail::tree&,rs_context_detail::meter&,error&) noexcept;
  rs_context_limits remaining() const noexcept;
  void observe() noexcept;
  rs_local_spr_outcome stopped(error&,rs_local_spr_start_metrics* =nullptr,uint64_t active_draws=0,
      rs_local_spr_search_stop cause=rs_local_spr_search_stop::none) noexcept;
};
struct access {
  static bool detach(const rs_local_spr&,rs_fold&,rs_context&,rs_local_spr&,
      rs_local_spr_session_budgets,const load_options&,rs_local_spr_search_limits,
      rs_local_spr_session_metrics&,error&) noexcept;
  static bool topology(const rs_local_spr&,rs_materialize_detail::tree&,uint64_t&,buffer<uint64_t>&,
      buffer<uint64_t>&,buffer<uint64_t>&,memory_budget&,rs_context_limits,uint64_t&,bool&,error&) noexcept;
  static bool rebuild_owned(const rs_fold&,const rs_materialize_detail::tree&,ogi::span<const uint64_t>,uint64_t,
      ogi::span<const uint64_t>,bool,uint64_t,rs_fold&,rs_context&,rs_local_spr&,rs_local_spr_session_budgets,
      const load_options&,rs_local_spr_search_limits,uint64_t&,uint64_t&,error&,
      rs_context_metrics* =nullptr,rs_local_spr_preparation_metrics* =nullptr) noexcept;
  static bool collection_transfer(rs_local_spr_collection&,rs_local_spr_collection&,error&) noexcept;
  static bool restore_working(engine&,const rs_materialize_detail::tree&,rs_context_limits,
      uint64_t&,bool&,error&) noexcept;
  static bool restore_donor(engine&,uint64_t,const rs_materialize_detail::tree&,uint64_t,uint64_t,
      rs_context_limits,uint64_t&,bool&,error&) noexcept;
  static bool working_topology(const engine&,rs_materialize_detail::tree&,rs_context_limits,
      uint64_t&,bool&,error&,memory_budget&) noexcept;
  static bool verify_working(engine&,rs_context_limits,uint64_t&,bool&,rs_score_metrics&,error&) noexcept;
  static bool donor_totals(const engine&,uint64_t,uint64_t&,uint64_t&,error&) noexcept;
  static rs_resolution source_policy(const rs_fold&) noexcept;
  static bool uses_provider(const rs_fold&,const memory_budget*) noexcept;
  static void set_source_metadata(rs_fold&,rs_resolution,rs_normalization) noexcept;
  static void seal_restored(engine&) noexcept;
};
}

namespace ogi_phylo {
struct rs_local_spr_session::state {
  rs_local_spr_session_budgets budgets{};load_options output{};
  rs_fold source{};rs_context context{};rs_local_spr prepared{};
  rs_local_spr_collection collection{};
  rs_local_spr_session_detail::engine search;
  rs_local_spr_session_metrics progress{};
  bool finish_attempted{};
  explicit state(rs_local_spr_session_budgets b,const load_options& o) noexcept
    :budgets{b},output{o},search{*b.control}{output.native_clade_cancellation={};}
};
}
