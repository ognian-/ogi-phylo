#pragma once

#include "larch3_plateau_exchange.hpp"
#include "larch3_plateau_pairs.hpp"
#include "larch3_root_history.hpp"
#include "larch3_root_neutral.hpp"
#include "larch3_root_rights.hpp"
#include "larch3_root_uphill.hpp"

namespace ogi::io { class json_writer; }

namespace matsen::larch3::routing { struct pilot; }

namespace matsen::larch3::root_detail {
using plateau_detail::none;
using plateau_detail::row_span;

enum class expansion_order { direct, random, contraction, spectral, residual, temporal };
enum class gate_policy { expand, base, direction, temporal, predictive };
inline constexpr size_t direct_features = 12, feature_count = 28;
struct temporal_model {
  int64_t weights[1+feature_count]{}; // Intercept, direct, then interaction and history channels.
};
struct temporal_context {
  uint64_t epoch{}, generation{}, request{}, tick{}, preview_work{};
  uint64_t present{}, absent{}, positions{}, cut{}, previous{}, previous_ua{}, previous_gain{};
  bool nominated{}, preview_capped{};
};
struct temporal_stats {
  uint64_t lineage_work{}, probe_work{}, lookup_work{}, update_work{}, decision_work{};
  uint64_t features[feature_count]{};
  uint64_t candidate{none}, ua{none}, before_ua{none};
  bool evaluated{}, chosen{};
};
struct probe { uint64_t a{},b{},ca{},cb{},cab{}; };
struct probe_effect { uint64_t enabled{},displaced{},count{}; };
struct probe_stats { uint64_t singles{}, strict{}, positive{}, negative{}, joint_only{}; };
struct expansion_stats {
  bool residual_used{};
  const char* stop{"unused"};
  uint64_t pivot{none}, positive_pairs{}, seeds{}, neighbors{}, added{}, triples{}, iterations{};
  uint64_t before{none}, products{}, rows{}, width{}, active{}, reused{}, winner{none};
  uint64_t supports{}, best{none}, selection_work{}, mode_work{}, index_work{}, chart_work{}, frontier_work{};
};

struct limits : plateau::exchange_limits {
  routing::pilot* probe{};
  bool forced{}, skip{};
  uint64_t force_degree{3}, panel{32}, pick{none};
  retain_order retention{retain_order::triple};
  sheaf_bank* sheaf{};
  uint64_t degree{2}, contacts{4}, trials{512}, combinations{1'000'000};
  bool expand{}, cold{};
  expansion_order order{expansion_order::direct};
  bool temporal{};
  gate_policy gate{gate_policy::expand};
  temporal_model model{}, base{};
  uphill_limits uphill{};
  neutral_limits neutral{};
  retain_focus focus{retain_focus::off};
  bool seed_panel{true};
  const uint64_t* explicit_marks{};
  size_t mark_count{};
  temporal_context context{};
  history_bank* history{};
  uint64_t probes{256}, tick{};
  uint64_t additions{}, seed{799403361}, expansion_work{1'000'000'000};
  uint64_t improve_on{none}; // Shared mode skips publication of ineligible candidates.
};

const char* order_name(expansion_order) noexcept;
void expansion_fields(ogi::io::json_writer&, const limits&, const expansion_stats&) noexcept;

struct result : plateau::exchange_result {
  uint64_t partitions{}, roots{}, marks{}, baseline{none}, baseline_row{none};
  uint64_t actions{}, combinations{}, forecasts{}, priced{}, rejected{}, winner{none}, exact_row{none};
  uint64_t grammar_work{}, chart_work{}, discovery_work{}, repair_work{};
  bool truncated{};
  expansion_stats expansion{};
  history_stats history{};
  temporal_stats temporal{};
  probe_stats measured{};
  retention_stats retention{};
  uphill_stats uphill{};
  neutral_stats neutral{};
  uint64_t seed_work{}, seed_products{}, seed_rows{}, seed_width{}, seed_count{}, seed_pairs{};
  uint64_t seed_ids[128]{};
};

struct alternative { uint64_t child{}, mark{none}; };
struct partition {
  row_span slots{}, replies{};
  uint64_t rank{none}; // Terminal rank in leaves, none for internal partitions.
};
struct response {
  uint64_t node{}, cost{};
  row_span masks{}, children{}; // Original sorted one-based masks, child response IDs.
  uint64_t marks[3]{none, none, none}; // Ascending, padded by none.
  uint64_t total{none}; // UA-inclusive at roots only.
  bool pivot_used{};
};
struct patch { uint64_t parent{}, slot{}, replacement{}; }; // Local slot, new response ID.
struct proposal {
  uint64_t baseline{}, forecast{}, count{}, marks[4]{none,none,none,none};
  row_span patches{};
  uint64_t total{none}, ua{none};
  bool nested{};
};

struct problem {
  const plateau_detail::tree& source;
  const buffer<uint64_t>& leaves; // Bytewise terminal rank to literal ID.
  const limits& cap;
  result& stats;
  memory_budget& memory;
  plateau_detail::meter& work;
  error& err{work.problem};
  // Canonical D1 internal partition ranks first. Then leaves by terminal rank.
  buffer<partition> nodes{memory,true};
  buffer<row_span> slots{memory,true}; // Each slot spans alternatives.
  buffer<alternative> alternatives{memory,true};
  buffer<uint64_t> order{memory,true}, roots{memory,true}; // Bottom up, root partition IDs.
  buffer<response> rows{memory,true};
  buffer<plateau_detail::mask_entry> masks{memory,true};
  buffer<uint64_t> children{memory,true};
  buffer<patch> patches{memory,true};
  buffer<proposal> offers{memory,true};
  buffer<uint8_t> allow{memory,true};
  buffer<right> rights{memory,true};
  buffer<relation> relations{memory,true};
  buffer<lineage_id> lineage{memory,true};
  buffer<probe> probes{memory,true};
  buffer<probe_effect> effects{memory,true};
  buffer<history_read> prior{memory,true};
  probe_stats measured{};
  bool stop(const char* reason) noexcept {
    work.stop = reason;
    return fail(err, errc::resource_limit, work.spent, reason);
  }
  bool invalid(const char* reason) noexcept {
    return fail(err, errc::invalid_graph, work.spent, reason);
  }
};

struct adjacency { uint64_t slot{}, child{}; }; // Global slot ID.
struct neighbor { uint64_t id{}, direct{}, score{}; };
struct expansion {
  problem& p;
  expansion_stats& stats{p.stats.expansion};
  uint64_t degree{3};
  buffer<adjacency> catalog{p.memory,true}; // Indexed by original mark.
  buffer<uint64_t> seeds{p.memory,true};
  buffer<neighbor> menu{p.memory,true};
  buffer<uint8_t> enabled{p.memory,true}, active{p.memory,true};
  buffer<row_span> replies{p.memory,true};
  buffer<uint64_t> frontier{p.memory,true}; // Root response IDs, with optional pivot.
};

bool select_expansion(problem&, expansion&) noexcept;
bool forced_layout(problem&, uint64_t, buffer<plateau_detail::layout_node>&, buffer<uint64_t>&) noexcept;
bool price_rights(problem&) noexcept;
bool support_panel(problem&, buffer<uint64_t>&) noexcept;
bool transport(problem&) noexcept;
bool retain(problem&, buffer<plateau_detail::layout_node>&, buffer<uint64_t>&, const char*) noexcept;
const char* retention_name(retain_order) noexcept;
void retention_fields(ogi::io::json_writer&, const limits&, const result&) noexcept;
bool lineage(problem&) noexcept;
bool lineage_trace(problem&, ogi::io::json_writer&) noexcept;
bool probe_prices(problem&) noexcept;
bool probe_trace(problem&, ogi::io::json_writer&) noexcept;
bool history_lookup(problem&) noexcept;
bool history_rank(problem&, expansion&) noexcept;
bool history_update(problem&, const expansion&) noexcept;
bool history_trace(problem&, ogi::io::json_writer&) noexcept;
bool decide(problem&, const response&, bool& accept) noexcept;
const char* gate_name(gate_policy) noexcept;
bool parse_coefficients(const char*, int64_t*, size_t) noexcept;
bool parse_model(const char*, temporal_model&) noexcept;
void temporal_fields(ogi::io::json_writer&, const limits&, const result&) noexcept;
bool rank_expansion(problem&, expansion&) noexcept;
bool expansion_dependencies(problem&, expansion&) noexcept;
bool expanded_chart(problem&, expansion&) noexcept;
bool frontier(problem&, expansion&, buffer<plateau_detail::layout_node>&, buffer<uint64_t>&) noexcept;

struct join_table {
  struct support {
    int32_t margin[4][4]{};
    uint32_t count[4]{}, seen{};
    uint16_t possibilities{};
    uint8_t forced{};
    bool active{};
  };
  problem& p;
  buffer<support> votes{p.memory,true};
  buffer<int32_t> touched{p.memory,true};
  bool init() noexcept;
  bool touch(int32_t site, size_t degree) noexcept;
  bool join(const buffer<uint64_t>& children, buffer<plateau_detail::mask_entry>& out,
            uint64_t& cost) noexcept;
};

// Inputs and their leaf ranks have been checked against the first literal.
bool grammar(problem&, const graph* const*, const buffer<uint64_t>* const*, size_t count) noexcept;
// Fill rows, children, masks, node.replies, root row.total and baseline[_row].
bool chart(problem&) noexcept;
// Build the bounded ranked list of strict supports and patch recipes.
bool discover(problem&) noexcept;
// Price offers, record a winning offer, an exact marked row or the baseline.
// Emit layouts[0] as the root, stats.total and stats.ua as its exact price.
bool repair(problem&, buffer<plateau_detail::layout_node>& layouts, buffer<uint64_t>& links) noexcept;

// Frozen tree first, then up to seven optional TREE/DAG inputs. Only the
// returned verified witness is publishable. No claim is made on other trees.
inline constexpr size_t input_limit = 8;
bool solve(const char* const* paths, size_t count, const char* output, const char* trace,
           const limits&, result&, error&) noexcept;
} // namespace matsen::larch3::root_detail
