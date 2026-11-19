#pragma once
#include <ogi_phylo/rs_conditional_chart.hpp>
namespace ogi_phylo::rs_local_contributor_detail {struct values;struct expression_bank;}
#include <ogi/intrusive_owner.hpp>
namespace ogi_phylo::larch3 {
struct rs_conditional_accumulation_state;
struct resident_rs_conditional_accumulation_persistence_report;
namespace detail {struct conditional_bank_binding;}
}

// Typed synchronous seam between the compiled scientific owner and its codecs.
// All view pointers borrow their live owner only for the enclosing call.
namespace ogi_phylo::rs_conditional_chart_detail {
inline constexpr uint64_t no_index=__UINT64_MAX__;
struct version;
struct version_policy {
  static bool try_retain(version*) noexcept;
  static void release(version*) noexcept;
};
using version_owner=ogi::intrusive_owner<version,version_policy>;
static_assert(sizeof(version_owner)==sizeof(version*)&&alignof(version_owner)==alignof(version*));
struct search;
struct configuration {
  rs_chart_band band{};
  rs_part_family_limits limits{};
  uint64_t number{},initial_donors{},donors{},domain_limit{},mandatory{},optional{};
};
struct output_configuration {
  storage_backend storage{storage_backend::chain};
  bool force_hash_collisions{};
  uint64_t max_nodes{100000000},max_edges{400000000};
};
struct frame {
  uint64_t port{},chosen{no_index},next{},rank{};
  bool rank_available{true},identity{true};
};
struct builder_view {
  const version* model{};
  configuration config{};
  const rs_fold* const* ordered{};
  const uint64_t* aliases{};
  size_t source_count{}; // Includes carrier0.
  // Owned by MODEL, never by mutable staging values. Borrow for this view's
  // immutable version lease; rich_reference.value is a global bank node ID.
  const rs_local_contributor_detail::expression_bank* expressions{};
};
struct session_view {
  builder_view builder{};
  const rs_fold* witness{}; // Borrowed emitted owner, separate from model roster.
  output_configuration output{};
  rs_chart_session_limits limits{};
  uint64_t primary_limit{},alternate_limit{},domain_limit{},query_limit{};
  rs_conditional_chart_session_metrics progress{};
  const frame* frames{};size_t frame_count{};
  const rs_conditional_chart_choice* last{};size_t last_count{};
  const rs_conditional_chart_choice* incumbent{};size_t incumbent_count{};
};
struct saved_lineage {
  uint64_t initial_donors{},number{},outside_revision{};
  const rs_conditional_port_metrics* ports{};size_t port_count{};
};
struct saved_plan {
  const rs_conditional_port_metrics* ports{};size_t port_count{};
  const uint64_t* member_offsets{};
  const uint64_t* members{};size_t member_count{};
};
struct saved_search {
  rs_conditional_chart_session_metrics progress{};
  const frame* frames{};size_t frame_count{};
  const rs_conditional_chart_choice* last{};size_t last_count{};
  const rs_conditional_chart_choice* incumbent{};size_t incumbent_count{};
};
struct coherent_query_metrics {
  uint64_t work{},projection_work{},tiles{},classes_completed{},node_class_cells{},total{};
  rs_conditional_compact_metrics compact{};
  bool completed{},cancelled{};
};
// One immutable grammar/version and its reusable compact full-pattern scorer.
// Complete canonical reached words only; no relaxed subtotal becomes a score.
class coherent_query {
  struct state;state* data_{};
  memory_budget& owner_;memory_budget& scratch_;
 public:
  coherent_query(memory_budget& owner,memory_budget& scratch) noexcept:owner_{owner},scratch_{scratch}{}
  ~coherent_query();
  coherent_query(const coherent_query&)=delete;coherent_query& operator=(const coherent_query&)=delete;
  bool initialize(const rs_conditional_chart_builder&,rs_context_limits,coherent_query_metrics&,error&) noexcept;
  bool canonical(const uint64_t* selectors,size_t,buffer<rs_conditional_chart_choice>&,
      rs_context_limits,coherent_query_metrics&,error&) noexcept;
  bool score(const rs_conditional_chart_choice*,size_t,rs_context_limits,coherent_query_metrics&,error&) noexcept;
};
enum class rebase_plan_policy : uint8_t {preserve_all,retire_missing_optional};
struct rebase_retirement_observer {
  void* context{};
  void (*retire_optional)(void*,uint64_t,const rs_fold&,uint64_t) noexcept{};
};
struct configuration_access {
  static bool begin_search(const rs_conditional_chart_builder&,rs_conditional_chart_session&,
      const load_options&,memory_budget& alternate,memory_budget& domain,memory_budget& query,
      rs_chart_session_limits,rs_conditional_chart_search_metrics&,error&,bool owned_serial) noexcept;
  static bool view(const rs_conditional_chart_builder&,builder_view&,error&) noexcept;
  static bool view(const rs_conditional_chart_session&,session_view&,error&) noexcept;
  static bool local_mode(const rs_conditional_chart_builder&) noexcept;
  static bool initialize_local(rs_conditional_chart_builder&,const rs_fold&,
      const rs_local_contributor_detail::values&,memory_budget& domain,memory_budget& query,
      rs_context_limits,rs_conditional_chart_update_metrics&,error&,
      const rs_conditional_chart_builder* previous=nullptr) noexcept;
  static bool fork(const rs_conditional_chart_builder&,rs_conditional_chart_builder&,error&) noexcept;
  static void exchange(rs_conditional_chart_builder&,rs_conditional_chart_builder&) noexcept;
  static bool roster(const rs_conditional_chart_builder&,const rs_fold* const*&,const uint64_t*&,size_t&,error&) noexcept;
  static bool matches_roster(const rs_conditional_chart_builder&,const rs_fold* const*,size_t,
      memory_budget&,rs_context_limits,uint64_t&,bool&,error&) noexcept;
  static bool uses_budget(const rs_conditional_chart_builder&,const memory_budget*) noexcept;
  static bool append_candidate(rs_conditional_chart_builder&,const rs_fold&,memory_budget&,rs_context_limits,
      rs_conditional_chart_update_metrics&,error&,const rs_part_family_limits* = nullptr) noexcept;
  static bool rebase_candidate(rs_conditional_chart_builder&,const rs_fold&,const rs_fold* const*,size_t,
      memory_budget&,rs_context_limits,rs_conditional_chart_update_metrics&,uint64_t& marked_ports,error&,
      const rs_part_family_limits* = nullptr,rebase_plan_policy =rebase_plan_policy::preserve_all,
      uint64_t* retired_optional=nullptr,const rebase_retirement_observer* =nullptr) noexcept;
  static bool checkpoint_archive(const rs_conditional_chart_builder&,const char*,memory_budget&,
      rs_chart_persistence_limits,rs_conditional_chart_persistence_metrics&,error&,
      const larch3::detail::conditional_bank_binding* = nullptr,const larch3::rs_conditional_accumulation_state* = nullptr) noexcept;
  static bool restore_archive(rs_conditional_chart_builder&,const rs_fold&,const rs_fold* const*,size_t,
      const rs_conditional_port_spec*,size_t,rs_chart_band,const char*,memory_budget&,memory_budget&,memory_budget&,
      rs_chart_persistence_limits,rs_conditional_chart_persistence_metrics&,error&,
      const larch3::detail::conditional_bank_binding* = nullptr,larch3::rs_conditional_accumulation_state* = nullptr,
      const rs_part_family_limits* current_ceiling = nullptr,uint64_t proposal_output_limit = 0) noexcept;
  static bool builder(const rs_conditional_chart_builder&,configuration&,error&) noexcept;
  static bool restore_ceiling(rs_conditional_chart_builder&,const rs_part_family_limits&,error&) noexcept;
  static bool session(const rs_conditional_chart_session&,configuration&,rs_chart_session_limits&,error&) noexcept;
  static bool session_costs(const rs_conditional_chart_session&,uint64_t& projection_work,
      uint64_t& projection_copy_bytes,uint64_t& shared_domain_bytes,error&) noexcept;
};

bool describe(const version&,rs_conditional_chart_metrics&,error&) noexcept;
bool port(const version&,uint64_t,rs_conditional_port_metrics&,error&) noexcept;
uint64_t port_count(const version&) noexcept;
bool plan_order(const version&,uint64_t,uint64_t&,error&) noexcept;
bool member(const version&,uint64_t,uint64_t,uint64_t&,error&) noexcept;
bool partition(const version&,uint64_t,uint64_t,rs_conditional_partition_metrics&,error&) noexcept;
// O(1) coordinate-only adapters: no word/count reduction or annotation scan.
bool partition_geometry(const version&,uint64_t,uint64_t,rs_conditional_partition_metrics&,error&) noexcept;
bool partition_member(const version&,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t&,error&) noexcept;
bool partition_member_geometry(const version&,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t&,error&) noexcept;
bool context(const version&,uint64_t,uint64_t,uint64_t,uint64_t,rs_conditional_context_metrics&,error&) noexcept;
bool context_geometry(const version&,uint64_t,uint64_t,uint64_t,uint64_t,rs_conditional_context_metrics&,error&) noexcept;
bool context_node(const version&,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,rs_conditional_annotation&,error&) noexcept;
uint64_t outside_nodes(const version&) noexcept;
bool outside_node(const version&,uint64_t,rs_conditional_annotation&,error&) noexcept;
uint64_t legacy_origins(const version&) noexcept;
bool local_model(const version&) noexcept;
bool port_expression_root(const version&,uint64_t,uint64_t&,error&) noexcept;
// revision,nodes,partitions,slots,alternatives; port==no_index means outside.
bool fragment(const version&,uint64_t,uint64_t (&)[5],error&) noexcept;
bool local_selector(const version&,const rs_conditional_chart_choice&,uint64_t&,error&) noexcept;
bool local_choice(const version&,uint64_t port,uint64_t local,rs_conditional_chart_choice&,error&) noexcept;
bool uses_budget(const version&,const memory_budget*) noexcept;
bool io_sources(const rs_fold&,const rs_fold* const*,size_t,
    const memory_budget* const*,size_t,error&) noexcept;
void release(search*&) noexcept;
} // namespace ogi_phylo::rs_conditional_chart_detail

namespace ogi_phylo {
struct rs_conditional_chart_builder::state {
  memory_budget& domain;
  rs_conditional_chart_detail::version_owner current{};
  explicit state(memory_budget&) noexcept;
  ~state();
  static bool io_view(const state&,rs_conditional_chart_detail::builder_view&,error&) noexcept;
  static bool prepare_restore(const rs_fold&,const rs_fold* const*,size_t,
      const rs_conditional_port_spec*,size_t,rs_chart_band,const uint64_t* aliases,
      const rs_conditional_chart_detail::saved_plan&,
      const rs_conditional_chart_detail::configuration&,memory_budget& domain,memory_budget& query,
      rs_chart_persistence_limits,state*&,rs_conditional_chart_persistence_metrics&,error&) noexcept;
  static bool restore_lineage(state&,const rs_conditional_chart_detail::saved_lineage&,error&) noexcept;
  static void discard(state*&) noexcept;
};
struct rs_conditional_chart_session::state {
  memory_budget& primary;memory_budget& alternate;memory_budget& domain;memory_budget& query;
  rs_conditional_chart_detail::search* current{};
  state(memory_budget&,memory_budget&,memory_budget&,memory_budget&) noexcept;
  ~state();
  static bool io_view(const state&,rs_conditional_chart_detail::session_view&,error&) noexcept;
  static bool prepare_restore(const rs_fold&,const rs_fold* const*,size_t,
      const rs_conditional_port_spec*,size_t,rs_chart_band,const uint64_t* aliases,
      const rs_conditional_chart_detail::saved_plan&,
      const rs_conditional_chart_detail::configuration&,const load_options&,
      memory_budget& alternate,memory_budget& domain,memory_budget& query,rs_chart_session_limits,
      rs_chart_persistence_limits,state*&,rs_conditional_chart_persistence_metrics&,error&) noexcept;
  static bool restore_lineage(state&,const rs_conditional_chart_detail::saved_lineage&,error&) noexcept;
  static bool restore_history(state&,const rs_conditional_chart_detail::saved_search&,
      rs_chart_persistence_limits,rs_conditional_chart_persistence_metrics&,error&) noexcept;
  static void discard(state*&) noexcept;
};
} // namespace ogi_phylo

namespace ogi_phylo::larch3 {
class workspace;
struct rs_part_bank_handle;
struct rs_conditional_chart_builder_handle;
struct rs_conditional_chart_session_handle;
struct resident_rs_conditional_builder_report;
struct resident_rs_conditional_persistence_report;
struct resident_rs_conditional_accumulation_report;
namespace detail {
// Authored PLAN coordinates are deliberately distinct from native form IDs.
struct conditional_preorder_spec {
  uint64_t preorder{};rs_conditional_port_role role{rs_conditional_port_role::mandatory};
};
struct conditional_plan_access {
  static bool begin_accumulation(workspace&,rs_conditional_chart_builder_handle,uint64_t,uint64_t,rs_chart_band,uint64_t,
      resident_rs_conditional_accumulation_report&,error&) noexcept;
  static bool begin(workspace&,const char*,rs_part_bank_handle,const conditional_preorder_spec*,size_t,
      rs_chart_band,rs_part_family_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_builder_report&,error&) noexcept;
  static bool restore_builder(workspace&,const char*,rs_part_bank_handle,const conditional_preorder_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_persistence_report&,error&) noexcept;
  static bool restore_session(workspace&,const char*,rs_part_bank_handle,const conditional_preorder_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_session_handle&,
      resident_rs_conditional_persistence_report&,error&) noexcept;
  static bool restore_accumulation(workspace&,const char*,rs_part_bank_handle,const conditional_preorder_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_accumulation_persistence_report&,error&) noexcept;
};
} // namespace detail
} // namespace ogi_phylo::larch3
