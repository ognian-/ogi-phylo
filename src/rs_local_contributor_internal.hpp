#pragma once

#include "rs_conditional_chart_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_materialize_internal.hpp"
#include "rs_local_expression_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
inline constexpr uint64_t none=__UINT64_MAX__;
using meter=rs_context_detail::meter;

// Value coordinates only. No source/form pointer or whole-score authority is
// stored in this model. Every range is checked before it is borrowed.
struct range {uint64_t first{},count{};};
struct port {
  range members{},partitions{};
  uint64_t parent{none},depth{},preorder{},family_revision{},compiled_revision{};
  rs_conditional_port_role role{rs_conditional_port_role::mandatory};
  // Additive complete-family alternative; this root owns no synthetic PLAN row.
  uint64_t expression_root{none};
};
struct partition {range members[2]{},contexts[2]{};};
struct context {
  range nodes{};
  // Historical diagnostic coordinates only, never source-array indexes.
  uint64_t first_origin{},origin_preorder{};
};
struct metrics {
  uint64_t work{},member_work{},annotation_work{},comparison_work{},copy_bytes{};
  uint64_t ports{},partitions{},contexts{},nodes{},members{},references{};
  bool completed{},cancelled{};
};

// One complete ordered conditional language. The memory provider outlives all
// buffers; mutation/publication is confined to its synchronous coordinator.
// The original observation identity is bound by the enclosing current carrier
// and its exact observation-snapshot codec, not by these dimension fields.
struct values {
  memory_budget& memory;
  rs_chart_band band{};rs_part_family_limits limits{};
  uint64_t revision{},leaves{},sites{},classes{};
  // Historical imported DONOR slots (<=64); the carrier is separate and local
  // entries never increment this field or use it as a source lookup table.
  uint64_t legacy_origins{};
  range primary{};
  buffer<range> protected_members;
  buffer<port> ports;
  buffer<partition> partitions;
  buffer<context> contexts;
  buffer<rs_conditional_annotation> nodes,outside;
  buffer<uint64_t> members;
  expression_bank expressions;
  explicit values(memory_budget& m) noexcept
    :memory{m},protected_members{m,true},ports{m,true},partitions{m,true},
     contexts{m,true},nodes{m,true},outside{m,true},members{m,true},expressions{m}{}
  values(const values&)=delete;values& operator=(const values&)=delete;
  void clear() noexcept;
};

bool valid_range(range,uint64_t) noexcept;
bool member_view(const values&,range,ogi::span<const uint64_t>&,error&) noexcept;
bool node_view(const values&,range,ogi::span<const rs_conditional_annotation>&,error&) noexcept;
bool copy(values&,const values&,rs_context_limits,metrics&,error&) noexcept;
// Remove unreferenced expression records and remap every owned rich root.
// Query scratch is linear in numeric graph size; values remain valid on failure.
bool compact_expressions(values&,memory_budget& query,rs_context_limits,metrics&,error&) noexcept;
// Normalize appended real rich children into parent-before-descendant order.
// ORIGINAL is validated immutable input; STAGED has its old definitions plus
// appended children beginning at INSERTED_FIRST. Freeze bypassed old contexts
// and new fixed seed contexts exactly before reparenting. MAP uses pre-call
// staged ordinals and changes only on success; all graph limits are total caps.
bool normalize_nested_plan(const values& original,values& staged,uint64_t inserted_first,
    memory_budget& query,rs_induced_limits,metrics&,buffer<uint64_t>& map,error&) noexcept;
// Full ordered value equality, not a hash/count/score test. Domain observation
// identity is checked separately against the enclosing carrier snapshot.
bool equal(const values&,const values&,rs_context_limits,metrics&,bool&,error&) noexcept;
// Validates complete member coverage, hierarchy, exact side partitions,
// immediate-child annotations and every per-port option/product bound.
bool validate(const values&,memory_budget& query,rs_context_limits,metrics&,error&) noexcept;

// Synchronous legacy import. Existing source maps/whole pins are borrowed only
// here. On false OUT is private/destructible and the legacy pair is untouched.
bool capture(const rs_conditional_chart_detail::builder_view&,const rs_fold& carrier,
    uint64_t primary_cut,ogi::span<const uint64_t> protected_cuts,values& out,
    memory_budget& query,rs_context_limits,metrics&,error&) noexcept;

// Stable local endpoint words/members, with no accepted whole objective. The
// contextual numbers describe only the producer's fixed current context.
struct endpoint {
  memory_budget& memory;
  buffer<uint64_t> words,members;
  uint64_t contextual_total{},contextual_ua{};
  explicit endpoint(memory_budget& m) noexcept:memory{m},words{m,true},members{m,true}{}
  bool assign(ogi::span<const uint64_t>,ogi::span<const uint64_t>,uint64_t,uint64_t,
      rs_context_limits,uint64_t& work,bool& cancelled,error&) noexcept;
};

// A call-borrowed one-carrier/one-local replacement view. Geometry is owned in
// QUERY and released before the view's source/provider lease ends. It never
// becomes a retained full rs_fold or a checkpoint/whole-score receipt.
struct splice {
  memory_budget& memory;
  const rs_fold* carrier{};
  rs_materialize_detail::tree local;
  buffer<uint64_t> local_offsets,local_members;
  uint64_t cut{none};
  explicit splice(memory_budget& m) noexcept
    :memory{m},local{m},local_offsets{m,true},local_members{m,true}{}
  bool initialize(const rs_fold&,uint64_t,const endpoint&,rs_context_limits,
      uint64_t& work,bool& cancelled,error&) noexcept;
};
// Produce the exact normalized contribution for every existing PLAN port
// reached by the composed tree. Missing optional ports are omitted; missing
// required ports reject. OUT owns all values and retains no splice/source pin.
// Its order follows the existing PLAN and the composed ordered topology.
bool project(const values& plan,const splice&,values& out,memory_budget& query,
    rs_context_limits,metrics&,error&) noexcept;
// Normalize one complete borrowed fixed carrier against the existing PLAN.
// Stable PLAN order/metadata, policy and lineage remain owned values; only
// absent optional ports are omitted. OUT retains no whole backing or receipt.
// The caller separately binds original observations and fresh whole authority.
bool identity_from_carrier(const values& plan,const rs_fold& whole,values& out,
    memory_budget& query,rs_context_limits,metrics&,error&) noexcept;
bool merge(const values& previous,const values& incoming,values& out,memory_budget& query,
    rs_context_limits,metrics&,buffer<uint64_t>& changed_ports,bool& outside_changed,error&) noexcept;
bool rebase(const values& previous,const values& identity,values& out,memory_budget& query,
    rs_context_limits,metrics&,uint64_t& retired_ports,uint64_t& retired_contexts,error&) noexcept;

// A bounded typed value payload, separate from archive framing and exact
// observation identity. Reading allocates only under OUT.memory; callbacks and
// their IO/error state survive this call. No pointers or receipts are encoded.
struct codec {
  void* context{};bool reading{};
  // Fixed-width little-endian u64 fields. Reading requires REMAINING so exact
  // scalar extent can be admitted before allocating any decoded record bank.
  bool (*number)(void*,uint64_t&) noexcept{};
  uint64_t (*remaining)(void*) noexcept{};
  bool (*complete)(void*) noexcept{};
};
bool payload(codec,values&,memory_budget& query,rs_context_limits,metrics&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
