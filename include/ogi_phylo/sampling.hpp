#pragma once

#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/fitch.hpp>
#include <ogi/coro/stop_token.hpp>

namespace ogi_phylo {
namespace rs_spr_execution_detail {struct job;}
struct rs_spr_execution_metrics;

// Per-attempt observations, reset on entry; never stored in the frozen source.
// Signature is diagnostic only, not proof of embedding/scientific equality.
struct sampling_metrics {
  uint64_t selected_nodes{}, selected_edges{}, selected_mutations{}, selected_alleles{};
  uint64_t clades{}, choice_groups{}, rng_draws{}, source_edges_examined{};
  uint64_t selection_signature{}, workspace_bytes{}, payload_copied_bytes{};
  uint64_t plan_ns{}, emit_ns{}, genome_ns{}, finalize_ns{}, total_ns{};
  // Actual selected stored-edge sum for minimum_edge_weight only. Tolerance
  // choices can make it exceed that plan's strict root minimum. Other modes
  // leave this observation zero.
  double selected_edge_weight{};
  int64_t selected_rf_sum{};
};
struct sampling_validation_metrics {
  uint64_t nodes{}, edges{}, clades{}, leaves{};
  genome_work genome{};
  uint64_t semantics_ns{}, embedding_ns{}, total_ns{};
  double selected_edge_weight{}; // Actual candidate sum in edge-weight mode.
  int64_t selected_rf_sum{};
};
// A complete deterministic read-only consumer. The signature is diagnostic;
// exact provenance maps and independent materialized proofs remain the proof.
struct sampling_consumer_metrics {
  uint64_t nodes{}, edges{}, leaves{}, samples{}, annotations{}, mutations{}, alleles{};
  uint64_t text_bytes{}, genome_entries{}, signature{}, total_ns{};
};
class sampled_tree_view;
enum class minimum_sampling_policy : uint8_t { local_edges, full_minimum_trees, full_optimal_trees = full_minimum_trees };
enum class mutation_record_root_policy : uint8_t { include_ua, exclude_ua };
enum class mutation_record_objective : uint8_t { minimum, maximum };
enum class tree_sampling_domain : uint8_t { minimum_records, all_local, all_uniform, minimum_edge_weight, minimum_rf_sum, maximum_rf_sum, maximum_records };
enum class rf_sampling_objective : uint8_t { minimum_sum, maximum_sum };
enum class tree_count_scope : uint8_t { none, minimum, all, optimal = minimum };

// One preparation attempt. payload_bytes is the uint64 cost table only;
// budget observations include all current/peak charges in its owning budget.
struct minimum_mutation_report {
  bool attempted{}, prepared{}, cancelled{};
  uint64_t source_nodes{}, source_edges{}, minimum_mutations{};
  uint64_t dp_nodes{}, dp_edges{}, dp_clades{}, payload_bytes{};
  uint64_t validation_ns{}, dp_ns{}, total_ns{};
  uint64_t budget_current_bytes{}, budget_peak_bytes{};
  errc problem{};
  uint64_t problem_offset{};
  minimum_sampling_policy policy{minimum_sampling_policy::local_edges};
  // Opt-in exact source-edge-occurrence counts, not unique topology counts.
  // Mark/count edge counters include each physical examination in those passes.
  // count_payload_bytes is the attempt's allocated table capacity; on failure
  // that candidate retires before the final owning-budget CURRENT observation.
  uint64_t minimum_trees{}, count_payload_bytes{}, count_mark_nodes{}, count_mark_edges{};
  uint64_t count_nodes{}, count_edges{}, count_clades{}, count_ns{};
  tree_count_scope count_scope{tree_count_scope::none};
  uint64_t all_trees{}; // ALL physical completions, never minimum_trees.
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  // Full-UA minimum derived from the SAME nonroot DP. Distinct from both the
  // selected-policy objective and the actual raw count of a sampled tree.
  uint64_t minimum_mutations_including_ua{};
  // Neutral observations apply to either direction. Legacy minimum_* fields
  // remain zero for maximum objectives; ALL counts remain separate.
  mutation_record_objective objective{mutation_record_objective::minimum};
  uint64_t optimal_mutations{}, optimal_mutations_including_ua{}, optimal_trees{};
};
using mutation_record_report = minimum_mutation_report;
struct minimum_edge_weight_report {
  bool attempted{}, prepared{}, cancelled{};
  uint64_t source_nodes{}, source_edges{};
  double minimum_weight{}; // Strict DP minimum, including the UA edge(s).
  uint64_t dp_nodes{}, dp_edges{}, dp_clades{}, payload_bytes{};
  uint64_t validation_ns{}, dp_ns{}, total_ns{};
  uint64_t budget_current_bytes{}, budget_peak_bytes{};
  errc problem{}; uint64_t problem_offset{};
  minimum_sampling_policy policy{minimum_sampling_policy::local_edges};
  // Exact physical completions admitted by LOCAL clade tolerance ties, not
  // unique topologies or a global epsilon around minimum_weight. Unreached
  // families are not counted. Attempt capacities remain observable on failure.
  uint64_t minimum_trees{}, count_payload_bytes{}, count_mark_nodes{}, count_mark_edges{};
  uint64_t count_nodes{}, count_edges{}, count_clades{}, count_ns{};
};
struct rf_sampling_report {
  bool attempted{}, prepared{}, cancelled{};
  rf_sampling_objective objective{rf_sampling_objective::minimum_sum};
  minimum_sampling_policy policy{minimum_sampling_policy::local_edges};
  uint64_t source_nodes{}, source_edges{}, represented_trees{}, optimal_trees{};
  int64_t shift_sum{}, optimal_unshifted_sum{}, optimal_sum{};
  uint64_t payload_bytes{}, count_payload_bytes{}, temporary_payload_bytes{};
  uint64_t leaf_set_nodes{}, leaf_set_bytes{}, leaf_set_index_bytes{};
  uint64_t dp_nodes{}, dp_edges{}, dp_clades{}, count_nodes{}, count_edges{}, count_clades{};
  uint64_t validation_ns{}, preparation_ns{}, dp_ns{}, count_ns{}, total_ns{};
  uint64_t budget_current_bytes{}, budget_peak_bytes{};
  errc problem{}; uint64_t problem_offset{};
  // External reference preparation does not count every source completion.
  // represented_trees retains its legacy self-reference meaning (external0).
  bool separate_reference{};
  uint64_t reference_nodes{}, reference_edges{}, reference_trees{};
};
struct minimum_trim_report {
  bool attempted{}, complete{}, cancelled{};
  uint64_t source_nodes{}, source_edges{}, minimum_mutations{};
  // Selected mutation/allele totals describe the retained DAG edge UNION,
  // unlike minimum_mutations, which is the policy-selected cost of EACH tree.
  // RNG/signature/choice-group fields stay zero. Text tables are copied whole.
  sampling_metrics projection{};
  uint64_t budget_current_bytes{}, budget_peak_bytes{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  mutation_record_objective objective{mutation_record_objective::minimum};
  uint64_t optimal_mutations{};
};
struct minimum_trim_validation_report {
  bool attempted{}, complete{}, cancelled{};
  uint64_t source_nodes{}, source_edges{}, minimum_mutations{};
  sampling_validation_metrics validation{};
  uint64_t source_edges_examined{}, workspace_bytes{};
  uint64_t budget_current_bytes{}, budget_peak_bytes{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  mutation_record_objective objective{mutation_record_objective::minimum};
  uint64_t optimal_mutations{};
};
using mutation_record_trim_report = minimum_trim_report;
using mutation_record_trim_validation_report = minimum_trim_validation_report;
struct record_edge_score {uint64_t constrained_min{},penalty{};};
struct record_score_count {uint64_t score{},multiplicity{};};
struct record_histogram_limits {uint64_t max_support{},max_work{};};
struct record_histogram_report {
  bool attempted{},complete{},cancelled{};
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  uint64_t max_support{},max_work{},source_nodes{},source_edges{},total_trees{},minimum_score{},maximum_score{},support{};
  uint64_t dp_nodes{},dp_clades{},edge_visits{},coefficient_visits{},coefficient_products{},key_comparisons{},row_moves{},work_units{};
  uint64_t stored_terms{},payload_bytes{},workspace_bytes{},budget_current_bytes{},budget_peak_bytes{},total_ns{};
  errc problem{errc::none};uint64_t problem_offset{};
};
class record_exact_histogram;
struct record_exact_histogram_limits;
struct record_exact_histogram_report;
class dag_exact_count;
struct dag_exact_count_limits;
struct dag_exact_count_report;
struct global_edge_penalty_report {
  bool attempted{},complete{},cancelled{};
  mutation_record_root_policy root_policy{mutation_record_root_policy::include_ua};
  uint64_t source_nodes{},source_edges{},global_minimum{},zero_penalties{},nonzero_penalties{},maximum_penalty{};
  uint64_t above_nodes{},above_clades{},edge_visits{},relaxations{},payload_bytes{},workspace_bytes{};
  uint64_t budget_current_bytes{},budget_peak_bytes{},total_ns{};
  errc problem{errc::none};uint64_t problem_offset{};
};
struct penalty_graph_report {
  bool attempted{},complete{},cancelled{};
  global_edge_penalty_report analysis{};
  uint64_t weights_checked{},copied_payload_bytes{},genome_comparisons{};
  validation_metrics validation{};
  uint64_t output_current_bytes{},output_peak_bytes{},query_current_bytes{},query_peak_bytes{},total_ns{};
  errc problem{errc::none};uint64_t problem_offset{};
};
// IEEE float32 conversion, accepting ONLY exactly representable integers.
// Inexact values fail unsupported without modifying result; no float->uint64
// round trip (UINT64_MAX would round to2^64). Zero projects to positive zero.
bool exact_edge_penalty_weight(uint64_t,float& result,error&) noexcept;
struct rf_trim_report {
  bool attempted{}, complete{}, cancelled{};
  uint64_t source_nodes{}, source_edges{};
  sampling_metrics projection{}; // Raw retained edge-union payload, not RF cost.
  uint64_t budget_current_bytes{}, budget_peak_bytes{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
  rf_sampling_objective objective{rf_sampling_objective::minimum_sum};
  int64_t optimal_rf_sum{};
};
struct rf_trim_validation_report {
  bool attempted{}, complete{}, cancelled{};
  uint64_t source_nodes{}, source_edges{};
  sampling_validation_metrics validation{};
  uint64_t source_edges_examined{}, workspace_bytes{};
  uint64_t budget_current_bytes{}, budget_peak_bytes{}, total_ns{};
  errc problem{errc::none}; uint64_t problem_offset{};
  rf_sampling_objective objective{rf_sampling_objective::minimum_sum};
  int64_t optimal_rf_sum{};
};

// Owns one cost per source node and borrows an exactly validated, immutable
// source. Both source and preparation budget outlive this owner, every bound
// sampler copy and every joined query. A failed fresh preparation is retryable.
// Cost is stored edge MUTATION RECORD count. Default includes UA records;
// exclude_ua gives zero cost only to edges whose parent is the actual source
// root. Selected raw records, payload and genomes remain unchanged. This is
// not allele count, float weight, net genome difference or fresh Fitch score.
class mutation_record_plan {
  const graph* source_{};
  memory_budget* memory_{};
  buffer<uint64_t> costs_{};
  buffer<uint64_t> counts_{};
  minimum_sampling_policy policy_{minimum_sampling_policy::local_edges};
  tree_count_scope count_scope_{tree_count_scope::none};
  mutation_record_root_policy root_policy_{mutation_record_root_policy::include_ua};
  mutation_record_objective objective_{mutation_record_objective::minimum};
  uint64_t optimal_including_ua_{};
  friend class tree_sampler;
 public:
  mutation_record_plan() noexcept = default;
  mutation_record_plan(const mutation_record_plan&) = delete;
  mutation_record_plan& operator=(const mutation_record_plan&) = delete;
  mutation_record_plan(mutation_record_plan&&) = delete;
  mutation_record_plan& operator=(mutation_record_plan&&) = delete;
  bool initialize(const graph&, const load_options&, minimum_mutation_report&,
                  error&, ogi::stop_token = {}) noexcept;
  // full_minimum_trees owns one extra uint64/source-node table. Only nodes
  // reached by root-optimal choices are counted; any exact count overflow
  // fails before publishing this plan. Invalid policy leaves report unchanged.
  bool initialize(const graph&, const load_options&, minimum_sampling_policy,
                  minimum_mutation_report&, error&, ogi::stop_token = {}) noexcept;
  // ALL reuses the optional count table without filtering by record cost.
  // Valid pairs are none/local_edges, minimum/full_minimum_trees, all/local_edges.
  // Invalid pairs leave this plan and the caller report untouched.
  bool initialize(const graph&, const load_options&, minimum_sampling_policy, tree_count_scope,
                  minimum_mutation_report&, error&, ogi::stop_token = {}) noexcept;
  // Old overloads retain include_ua. Exclusion supports local/counted
  // minimum_records only. Invalid combinations preserve owner and report.
  bool initialize(const graph&, const load_options&, mutation_record_root_policy,
                  minimum_mutation_report&, error&, ogi::stop_token = {}) noexcept;
  bool initialize(const graph&, const load_options&, mutation_record_root_policy,
                  minimum_sampling_policy, minimum_mutation_report&, error&, ogi::stop_token = {}) noexcept;
  bool initialize(const graph&, const load_options&, mutation_record_root_policy,
                  minimum_sampling_policy, tree_count_scope, minimum_mutation_report&, error&, ogi::stop_token = {}) noexcept;
  // One shared DP/count engine. Maximum supports local or counted optimal
  // choices, never an ALL count table. Old overloads always choose minimum.
  bool initialize(const graph&, const load_options&, mutation_record_objective,
                  mutation_record_root_policy, minimum_sampling_policy, tree_count_scope,
                  mutation_record_report&, error&, ogi::stop_token = {}) noexcept;
  bool usable() const noexcept { return source_ != nullptr; }
  const graph* source() const noexcept { return source_; }
  const memory_budget* memory() const noexcept { return memory_; }
  uint64_t minimum_mutations() const noexcept {
    return objective_ == mutation_record_objective::minimum ? optimal_mutations() : 0;
  }
  mutation_record_objective objective() const noexcept { return objective_; }
  uint64_t optimal_mutations() const noexcept { return source_ ? costs_[size_t(source_->root)] : 0; }
  uint64_t optimal_mutations_including_ua() const noexcept { return source_ ? optimal_including_ua_ : 0; }
  minimum_sampling_policy sampling_policy() const noexcept { return policy_; }
  mutation_record_root_policy root_policy() const noexcept { return root_policy_; }
  uint64_t minimum_mutations_including_ua() const noexcept {
    return objective_ == mutation_record_objective::minimum ? optimal_mutations_including_ua() : 0;
  }
  tree_count_scope count_scope() const noexcept { return count_scope_; }
  uint64_t minimum_trees() const noexcept {
    return objective_ == mutation_record_objective::minimum ? optimal_trees() : 0;
  }
  uint64_t optimal_trees() const noexcept {
    return source_ && count_scope_ == tree_count_scope::minimum
      ? counts_[size_t(source_->root)] : 0;
  }
  uint64_t all_trees() const noexcept {
    return source_ && count_scope_ == tree_count_scope::all ? counts_[size_t(source_->root)] : 0;
  }
  // Keep ALL root-reachable optimal edges/ties in one owned DAG, sharing each
  // reached source node once. No RNG/count table is required. Output must be
  // fresh; its private budget differs from both source and preparation budgets.
  // The actual source UA is inherited. An explicit boundary must equal it.
  // Failure may leave a destroy-only partial output. Source/plan stay frozen
  // through trim/verification; a completed output survives their retirement.
  // Report/error/options/output must not overlap borrowed owner payloads.
  bool trim(graph& fresh_output, const load_options&, minimum_trim_report&,
             error&, ogi::stop_token = {}) const noexcept;
  // Independent exact closure/ALL-tie, provenance, payload and genome proof.
  // Scratch budget is distinct from source, preparation AND candidate budgets;
  // all scratch retires before the final budget observation. It does not call
  // trim/the producer selector or enforce TREE-only N-1/repeated-child rules.
  bool verify_trim(const graph&, const load_options&, minimum_trim_validation_report&,
                    error&, ogi::stop_token = {}) const noexcept;
  // Exact physical min/MAX record-optimal family cardinality directly from
  // this prepared cost table, without trim/histogram or legacy u64 counts_.
  // Count/ownership/limits are defined in dag_count_exact.hpp. SOURCE/PREP
  // stay frozen through the call; QUERY differs from both. No sampler/rank
  // extension is implied. Existing local_edges/none preparation admits wide
  // families without first overflowing a legacy optional count table.
  bool count_optimal_completions_exact(const load_options& query,dag_exact_count_limits,
      dag_exact_count& fresh,dag_exact_count_report&,error&,ogi::stop_token = {}) const noexcept;
  // Minimum plan only: conditional full-tree minimum containing each physical
  // edge, minus global minimum. Above + sibling-exclusion DP reuses below.
  // Fresh means size==capacity==0 (default/prebound empty allowed); success
  // rebinds the exact uint64 table to QUERY. QUERY differs from SOURCE/PREP.
  // Public table stays fresh on failure; completed rows outlive plan/source.
  bool global_edge_penalties(buffer<record_edge_score>& fresh,const load_options& query,
                             global_edge_penalty_report&,error&,ogi::stop_token = {}) const noexcept;
  // Computes its OWN exact table, checks every float weight BEFORE initializing
  // the output, then copies ALL payload/runtime+source IDs/Newick and recreates
  // owned genomes under actual SOURCE UA. Only edge weights change. Their tree
  // sum is an edge objective, NOT the original tree's parsimony excess.
  // SOURCE/PREP/QUERY/OUTPUT budgets are distinct. Both public outputs start
  // fresh; table stays fresh on any failure, graph can be destroy-only partial
  // after admitted allocation/finalization failure. SOURCE/plan stay frozen.
  bool penalty_graph(graph& fresh,const load_options& output,memory_budget& query,
                     buffer<record_edge_score>& fresh_table,penalty_graph_report&,
                     error&,ogi::stop_token = {}) const noexcept;
  // ALL physical completions, regardless of this plan's min/max objective.
  // Sparse clade sums/node products use inherited UA policy and checked uint64
  // scores/counts. SUPPORT bounds each polynomial's distinct scores; WORK
  // bounds graph/coefficient visits, products, comparisons and actual row moves
  // (including successful buffer growth copies). Both limits must be positive.
  // QUERY differs from SOURCE/PREP; its byte budget covers every intermediate.
  // Fresh means size==capacity==0, default/prebound empty allowed. Failure
  // leaves it fresh; success owns sorted rows after plan/source retirement.
  bool score_histogram(buffer<record_score_count>& fresh,const load_options& query,
                       record_histogram_limits,record_histogram_report&,error&,
                       ogi::stop_token = {}) const noexcept;
  // Additive runtime-bounded natural counts; definitions/ownership contract in
  // record_histogram_exact.hpp. Scores remain checked uint64. No count-table
  // preparation, minimum-only filtering, sampler or rank extension is implied.
  bool score_histogram_exact(record_exact_histogram& fresh,const load_options& query,
                            record_exact_histogram_limits,record_exact_histogram_report&,
                            error&,ogi::stop_token = {}) const noexcept;
};
using minimum_mutation_plan = mutation_record_plan;

// Dedicated stored-edge-weight preparation: ONE double/source-node table and
// optional uint64 completion table. It does not compute mutation-record costs.
// Each clade minimizes double(edge.weight)+child minimum, then clades sum.
// Finite negative weights and signed zero are valid; all nonfinite weights
// reject preparation. A clade admits cost<=best+1e-10+1e-10*max(1,abs(best)).
// Nested admitted deviations may accumulate beyond the strict root minimum.
// Source and preparation budget outlive this plan and every bound call/join;
// failed fresh preparation publishes nothing and is retryable.
class minimum_edge_weight_plan {
  const graph* source_{};
  memory_budget* memory_{};
  buffer<double> costs_{};
  buffer<uint64_t> counts_{};
  minimum_sampling_policy policy_{minimum_sampling_policy::local_edges};
  friend class tree_sampler;
 public:
  minimum_edge_weight_plan() noexcept = default;
  minimum_edge_weight_plan(const minimum_edge_weight_plan&) = delete;
  minimum_edge_weight_plan& operator=(const minimum_edge_weight_plan&) = delete;
  minimum_edge_weight_plan(minimum_edge_weight_plan&&) = delete;
  minimum_edge_weight_plan& operator=(minimum_edge_weight_plan&&) = delete;
  bool initialize(const graph&, const load_options&, minimum_edge_weight_report&,
                  error&, ogi::stop_token = {}) noexcept;
  // Invalid policy leaves this owner and the caller report unchanged.
  bool initialize(const graph&, const load_options&, minimum_sampling_policy,
                  minimum_edge_weight_report&, error&, ogi::stop_token = {}) noexcept;
  bool usable() const noexcept { return source_ != nullptr; }
  const graph* source() const noexcept { return source_; }
  const memory_budget* memory() const noexcept { return memory_; }
  minimum_sampling_policy sampling_policy() const noexcept { return policy_; }
  double minimum_weight() const noexcept {
    return source_ ? costs_[size_t(source_->root)] : 0;
  }
  uint64_t minimum_trees() const noexcept {
    return source_ && policy_ == minimum_sampling_policy::full_minimum_trees
      ? counts_[size_t(source_->root)] : 0;
  }
};

// Exact self-reference RF over ALL physical source-edge completions. Scalar
// compatibility/first-sample leaf names must be nonempty and unique. Clades
// aggregate across genome variants. Contribution T-2*C(child) and shift SUM(C)
// include singleton and real-root clades; unary repeats can yield negative sums.
// uint64 counts and int64 contributions/DP/shift/observations are checked.
// Temporary Patricia labels/counts retire before publication. Source and budget
// outlive bound calls/joins. Failed fresh preparation publishes nothing/retries.
class rf_sampling_plan {
  const graph* source_{};
  memory_budget* memory_{};
  buffer<int64_t> contributions_{}, costs_{};
  buffer<uint64_t> counts_{};
  rf_sampling_objective objective_{rf_sampling_objective::minimum_sum};
  minimum_sampling_policy policy_{minimum_sampling_policy::local_edges};
  uint64_t represented_trees_{};
  uint64_t reference_trees_{};
  bool separate_reference_{};
  int64_t shift_sum_{};
  friend class tree_sampler;
  bool initialize_impl(const graph&, const graph&, bool, const load_options&, rf_sampling_objective,
                       minimum_sampling_policy, rf_sampling_report&, error&, ogi::stop_token) noexcept;
 public:
  rf_sampling_plan() noexcept = default;
  rf_sampling_plan(const rf_sampling_plan&) = delete;
  rf_sampling_plan& operator=(const rf_sampling_plan&) = delete;
  rf_sampling_plan(rf_sampling_plan&&) = delete;
  rf_sampling_plan& operator=(rf_sampling_plan&&) = delete;
  bool initialize(const graph&, const load_options&, rf_sampling_objective,
                  rf_sampling_report&, error&, ogi::stop_token = {}) noexcept;
  bool initialize(const graph&, const load_options&, rf_sampling_objective,
                  minimum_sampling_policy, rf_sampling_report&, error&, ogi::stop_token = {}) noexcept;
  // Exact same unique PRIMARY-name taxon set; graph IDs, genomes, references
  // and weights may differ. Sum rooted clade-OCCURRENCE RF over every physical
  // reference completion, including singleton/real-root clades. Repeated unary
  // clades can give negative values; this is not a deduplicated set metric.
  // Reference is borrowed only during preparation. Its copied contributions
  // and constant survive its death; source/budget retain normal plan lifetime.
  bool initialize(const graph& source, const graph& reference, const load_options&,
                  rf_sampling_objective, rf_sampling_report&, error&, ogi::stop_token = {}) noexcept;
  bool initialize(const graph& source, const graph& reference, const load_options&,
                  rf_sampling_objective, minimum_sampling_policy, rf_sampling_report&,
                  error&, ogi::stop_token = {}) noexcept;
  bool usable() const noexcept { return source_ != nullptr; }
  const graph* source() const noexcept { return source_; }
  const memory_budget* memory() const noexcept { return memory_; }
  rf_sampling_objective objective() const noexcept { return objective_; }
  minimum_sampling_policy sampling_policy() const noexcept { return policy_; }
  uint64_t represented_trees() const noexcept { return represented_trees_; }
  uint64_t reference_trees() const noexcept { return reference_trees_; }
  bool separate_reference() const noexcept { return separate_reference_; }
  int64_t shift_sum() const noexcept { return shift_sum_; }
  int64_t optimal_unshifted_sum() const noexcept { return source_ ? costs_[size_t(source_->root)] : 0; }
  int64_t optimal_sum() const noexcept { return source_ ? optimal_unshifted_sum()+shift_sum_ : 0; }
  uint64_t optimal_trees() const noexcept {
    return source_ && policy_ == minimum_sampling_policy::full_minimum_trees ? counts_[size_t(source_->root)] : 0;
  }
  bool trim(graph& fresh_output, const load_options&, rf_trim_report&, error&, ogi::stop_token = {}) const noexcept;
  bool verify_trim(const graph&, const load_options&, rf_trim_validation_report&, error&, ogi::stop_token = {}) const noexcept;
};

// Borrows an exactly validated, immutable source. Source and sampler must
// outlive active calls. Initialization is serial; sample/verify are read-only
// and use caller-private output/options/metrics/error. No shared query counters.
// Default choices are locally uniform per reached clade. An opt-in counted
// minimum plan instead makes complete minimum source-edge trees equiprobable.
// Fixed source bytes/runtime order + seed + logical ID fix output independently
// of worker scheduling. Arbitrary source reorderings need not keep seed choices.
class tree_sampler {
  const graph* source_{};
  const minimum_mutation_plan* minimum_{};
  const minimum_mutation_plan* all_counts_{};
  const minimum_edge_weight_plan* weight_minimum_{};
  const rf_sampling_plan* rf_{};
 public:
  bool initialize(const graph&, const load_options&, error&) noexcept;
  // Use the prepared objective and local-edge or exact full-optimal-tree policy. The plan
  // and frozen source outlive every sampler copy/call. Views retain their
  // policy and selected source IDs, not this plan; verification still requires
  // a matching live sampler/plan.
  bool initialize(const minimum_mutation_plan&, error&) noexcept;
  // Reuse the ready plan's exact source validation. all_local chooses among
  // EVERY physical clade alternative with the existing unrestricted sampler;
  // it neither reads nor borrows the plan's cost/count tables after binding.
  // Only that immutable source must then outlive the sampler and its views.
  // minimum_records retains the existing source+plan lifetime and tie policy.
  // all_uniform requires ALL counts and borrows that plan AND its source.
  bool initialize(const minimum_mutation_plan&, tree_sampling_domain, error&) noexcept;
  // Same owned/view/batch paths and keyed integer choices, with the dedicated
  // local edge-weight tie objective. No implicit mutation minimum is claimed.
  bool initialize(const minimum_edge_weight_plan&, error&) noexcept;
  bool initialize(const rf_sampling_plan&, error&) noexcept;
  bool usable() const noexcept { return source_ != nullptr; }
  const graph* source() const noexcept { return source_; }
  bool optimal_policy() const noexcept { return minimum_ || weight_minimum_ || rf_; }
  bool minimum_policy() const noexcept { return optimal_policy(); } // Legacy name, also used by maximum RF.
  bool edge_weight_policy() const noexcept { return weight_minimum_ != nullptr; }
  mutation_record_root_policy root_policy() const noexcept {
    return minimum_ ? minimum_->root_policy() : mutation_record_root_policy::include_ua;
  }
  tree_sampling_domain sampling_domain() const noexcept {
    return rf_ ? (rf_->objective() == rf_sampling_objective::maximum_sum ? tree_sampling_domain::maximum_rf_sum : tree_sampling_domain::minimum_rf_sum) :
      weight_minimum_ ? tree_sampling_domain::minimum_edge_weight :
      minimum_ ? (minimum_->objective() == mutation_record_objective::maximum ? tree_sampling_domain::maximum_records : tree_sampling_domain::minimum_records) :
      all_counts_ ? tree_sampling_domain::all_uniform : tree_sampling_domain::all_local;
  }
  minimum_sampling_policy sampling_policy() const noexcept {
    return rf_ ? rf_->sampling_policy() : weight_minimum_ ? weight_minimum_->sampling_policy() :
      minimum_ ? minimum_->sampling_policy() : minimum_sampling_policy::local_edges;
  }
  const memory_budget* preparation_memory() const noexcept {
    return rf_ ? rf_->memory() : weight_minimum_ ? weight_minimum_->memory() :
      minimum_ ? minimum_->memory() : all_counts_ ? all_counts_->memory() : nullptr;
  }
  // Fresh destination only. Output owns data independently of source/sampler;
  // its memory budget must outlive it. Destroy partial output after failure.
  bool sample(uint64_t seed, uint64_t logical_sample_id, graph& fresh_output,
              const load_options&, sampling_metrics&, error&) const noexcept;
  // Exact source embedding, payload/all-genome checks and semantic validation.
  bool verify(const graph&, const load_options&, error&,
              sampling_validation_metrics* = nullptr) const noexcept;
  // Explicit source-backed selection: the frozen source must outlive the view.
  // It is NOT a graph and cannot be passed implicitly to mutating graph APIs.
  bool sample_view(uint64_t seed, uint64_t logical_sample_id, sampled_tree_view&,
                   const load_options&, sampling_metrics&, error&) const noexcept;
  bool verify_view(const sampled_tree_view&, const load_options&, error&,
                   sampling_validation_metrics* = nullptr) const noexcept;
  // Emit the stored selection without drawing/resampling. Fresh output owns
  // everything independently; verify it explicitly before publishing it.
  bool materialize_view(const sampled_tree_view&, graph& fresh_output,
                        const load_options&, sampling_metrics&, error&) const noexcept;
};

enum class sampling_job_status { pending, running, succeeded, failed, cancelled };
enum class sampling_output_mode { owned, source_view, view_materialized };
struct sampling_stage_metrics {
  // Incremental retained bytes and allocation/copy deltas for this stage,
  // NOT an independent budget or a stage-specific peak measurement.
  uint64_t owned_live_bytes{}, allocations{}, copies{};
};
struct sampling_job {
  uint64_t id{};
  graph* output{};
  load_options options{};
  sampling_metrics sampling{};
  sampling_validation_metrics validation{};
  error problem{};
  sampling_job_status status{sampling_job_status::pending};
  sampled_tree_view* view{};
  sampling_output_mode mode{sampling_output_mode::owned};
  // Optional for owned mode; view modes always consume their verified output.
  bool consume{};
  sampling_consumer_metrics consumer{};
  sampling_metrics materialization{};
  sampling_validation_metrics projection_validation{};
  sampling_stage_metrics view_stage{}, materialization_stage{};
};
struct sampling_batch_options {
  // Exclusive controller budget, possibly also the source's budget. Each job
  // needs a DISTINCT budget, not this budget nor another job/source budget.
  // A bound minimum/count plan must use this budget or the source budget. Its
  // retained table is then included once in the existing current/peak charges.
  memory_budget* memory{};
  uint32_t workers{1};
  uint64_t aggregate_owned_bytes{uint64_t{4} << 30};
  uint64_t worker_stack_bytes{uint64_t{256} << 10};
  uint64_t maximum_frame_bytes{4096};
  // Optional caller cancellation; its stop-state owner must outlive this call.
  // It stops admission/next phase, not a synchronous kernel already running.
  ogi::stop_token cancellation{};
};
struct sampling_batch_metrics {
  uint32_t workers_requested{}, workers_used{};
  uint64_t submitted{}, succeeded{}, failed{}, cancelled{};
  // queue_capacity and queue_bytes are BOTH shared work-ring bytes, matching
  // libogi's option units, not a slot count. control_bytes includes alignment
  // slack and allocation headers for all three runtime roots.
  uint64_t queue_capacity{}, queue_bytes{}, stack_bytes{}, frame_bytes{}, scope_bytes{}, control_bytes{};
  // Admission reservation includes unique source/control live bytes, private
  // job limits and planned control roots. It is NOT an allocation/live charge.
  uint64_t aggregate_reserved_bytes{};
  uint64_t owned_live_bytes{};
  // SUM of independent budget peaks is a conservative envelope, NOT observed
  // simultaneous high-water; likewise for scratch. Includes unique budgets.
  uint64_t owned_peak_upper_bound_bytes{}, scratch_peak_upper_bound_bytes{};
  uint64_t allocation_count{}, tracked_copy_bytes{};
  // Batch-lifetime acquired backing includes the released executor roots;
  // these are not synonyms for the post-join retained owned_live_bytes.
  uint64_t planned_bytes{}, reserved_bytes{}, metadata_bytes{}, index_bytes{}, virtual_bytes{};
  uint64_t prepare_ns{}, batch_ns{};
};

struct sampling_executor_plan {
  // Runtime geometry describes the three aligned roots ONCE. The opaque
  // owner charge is additional ordinary controller storage, not arena bytes.
  sampling_batch_metrics runtime{};
  uint64_t owner_bytes{}, owned_bytes{};
};
// One coordinator query over a frozen Fitch source/candidate. Logical
// validation work combines global checks once and actual lane work; wall
// phases are separate from summed worker times. All private scratch retires
// before return. Admission deduplicates source/candidate/controller CURRENT
// and adds EVERY advertised lane LIMIT, including lanes with zero tiles.
// CURRENT/admission is refreshed after global preparation so task-phase
// CTRL includes the retained shared sites; failed global checks retain entry
// observations. A second admission denial starts no lane tasks.
// validation geometry is global once; work is SUM. Its workspace/projection
// capacities sum independent private high-water observations, an envelope
// rather than a measured simultaneous peak.
struct sampling_fitch_verification_metrics {
  bool started{}, prepared{}, completed{}, cancelled{};
  uint32_t workers_requested{}, workers_used{};
  uint64_t lanes{}, active_lanes{}, submitted{}, succeeded{}, failed{}, cancelled_lanes{};
  uint64_t aggregate_reserved_bytes{}, source_current_bytes{}, candidate_current_bytes{}, controller_current_bytes{};
  uint64_t prepare_ns{}, lane_ns{}, finish_ns{}, total_ns{};
  fitch_validation_metrics validation{};
};
// Parallel scope overrides serial scratch/timer interpretation: workspace is
// coordinator plus SUM independent lane peak payloads (an upper bound),
// count_ns sums worker DP walls, total_ns is whole-query wall, and dp_passes
// is the logical maximum0/1. Journal capacity is a physical SUM that may
// exceed the GLOBAL logical entry cap; accepted actual entries may not.
struct sampling_fitch_generation_metrics {
  bool started{}, prepared{}, lanes_completed{}, completed{}, cancelled{};
  uint32_t workers_requested{}, workers_used{};
  uint64_t lanes{}, active_lanes{}, submitted{}, succeeded{}, failed{}, cancelled_lanes{};
  uint64_t aggregate_reserved_bytes{}, source_current_bytes{}, controller_current_bytes{}, output_limit_bytes{};
  uint64_t prepare_ns{}, lane_ns{}, materialize_ns{}, total_ns{};
  fitch_metrics generation{};
};
struct sampling_executor_impl;
struct rs_chart_execution_metrics;
namespace rs_chart_execution_detail {struct job;}
namespace rs_local_spr_execution_detail {struct job;}
struct sampling_export_job;
struct sampling_export_batch_metrics;
struct sampling_spr_options;
struct sampling_spr_job;
struct sampling_spr_batch_metrics;
struct spr_merge_options;
struct spr_merge_job;
struct working_fitch_job;
struct retained_spr_job;
struct radius_spr_job;
struct radius_spr_descent_job;
struct radius_spr_collect_job;
struct radius_spr_parallel_job;
struct radius_spr_ranked_packet_job;
class working_tree;
struct radius_spr_retained_prefix_options;
struct radius_spr_retained_prefix_report;
struct radius_spr_walk_trajectory_metrics;
struct radius_spr_walk_uniform_packet_metrics;
struct radius_spr_walk_retained_packet_metrics;
enum class radius_spr_walk_cache_policy : uint8_t;
struct radius_spr_walk_job;
struct radius_spr_optimizer_job;
namespace radius_spr_optimizer_detail {struct source_job;struct access;}
struct scored_spr_job;
struct scored_spr_batch_metrics;
struct merge_preparation_job;
struct merge_preparation_batch_metrics;
struct anchored_retained_job;
struct anchored_extraction_job;
struct anchored_extraction_batch_metrics;
// Serial synchronous controller for repeated, bounded batches. One worker pool
// and frame domain survive all calls. Each call reconstructs a one-shot scope
// on the SAME scope backing, joins every accepted task AND drains deferred frame
// destruction before returning. Source, controller budget and cancellation
// owner outlive active calls; independent output graphs remain caller-owned.
class sampling_executor {
  friend struct radius_spr_optimizer_detail::access;
  memory_budget* memory_{};
  sampling_executor_impl* impl_{};
  bool run_optimizer_sources(radius_spr_optimizer_detail::source_job*,size_t,
      sampling_spr_batch_metrics&,error&) noexcept;
  bool run_working_fitch_stage(working_fitch_job*, size_t count, tree_fitch* retained,
                               sampling_spr_batch_metrics&, error&, bool source_only = false) noexcept;
 public:
  sampling_executor() noexcept = default;
  ~sampling_executor();
  sampling_executor(const sampling_executor&) = delete;
  sampling_executor& operator=(const sampling_executor&) = delete;
  static bool requirements(size_t capacity, const sampling_batch_options&,
                           sampling_executor_plan&, error&) noexcept;
  bool initialize(size_t capacity, const sampling_batch_options&, error&) noexcept;
  // Productive ordinary SPR: exact source winners, fresh CURRENT acceptance,
  // incremental promotion and one final owned publication. Distinct from K1.
  bool run_radius_spr_optimizer(radius_spr_optimizer_job&,error&) noexcept;
  // Concrete synchronous chart-column jobs. Caller preallocates all lane
  // scratch and holds narrowed grammar/source views until join and drain.
  // Accepted kernels finish their bounded tile without sibling cancellation.
  bool run_rs_chart_tiles(rs_chart_execution_detail::job*,size_t,
      rs_chart_execution_metrics&,error&) noexcept;
  // Concrete preallocated SPR column jobs on the same synchronous scope.
  bool run_rs_spr_tiles(rs_spr_execution_detail::job*,size_t,
      rs_spr_execution_metrics&,error&) noexcept;
  // Private preallocated local-context SPR column leases on the same pool.
  bool run_rs_local_spr_tiles(rs_local_spr_execution_detail::job*,size_t,
      rs_spr_execution_metrics&,error&) noexcept;
  // Prescribed/random scored candidates on this SAME prepared pool. Every
  // accepted task joins/drains; callers inspect ordered results even when a
  // later independent candidate fails. Graphs/logs/private budgets stay live.
  bool run_scored_spr(scored_spr_job*, size_t count,
                      scored_spr_batch_metrics&, error&) noexcept;
  bool run(const tree_sampler&, uint64_t seed, sampling_job*, size_t count,
           sampling_batch_metrics&, error&) noexcept;
  // Typed native/map export phase on the SAME prepared pool/frame/scope roots.
  // No sampling/genome/selection work is repeated. Records and all referenced
  // sample/source owners survive the call. Every accepted task is joined and
  // reclaimed, including independent sibling successes after an I/O failure.
  bool run_exports(const tree_sampler&, uint64_t seed, const char* prefix,
                   sampling_export_job*, size_t count,
                   sampling_export_batch_metrics&, error&) noexcept;
  // Typed source-backed/owned SPR consumer on the SAME prepared runtime.
  // Caller snapshots/transcripts remain alive through join. Private working
  // owners are destroyed by their synchronous kernels before completion.
  bool run_spr(const tree_sampler&, const sampling_spr_options&,
               sampling_spr_job*, size_t count,
               sampling_spr_batch_metrics&, error&) noexcept;
  // Prepare private retained working trees (and explicit snapshot controls)
  // on these same runtime roots. Caller owns all records, trees, transcripts
  // and budgets through join and subsequent serial ingestion. No merge owner
  // is touched by a worker. Invalid preflight leaves all caller records intact.
  bool run_spr_merge(const tree_sampler&, const spr_merge_options&,
                     spr_merge_job*, size_t count,
                     sampling_spr_batch_metrics&, error&) noexcept;
  // Read-only score queries over retained private working trees, on the same
  // prepared runtime. Each query has a distinct scoring budget; controls are
  // explicit. Invalid preflight does not change any caller job record.
  bool run_working_fitch(working_fitch_job*, size_t count,
                         sampling_spr_batch_metrics&, error&) noexcept;
  // Opt-in exact verification of ONE TREE using this SAME executor. Called
  // from the coordinator, never by a worker awaiting the same pool. The
  // initialized owner/source/candidate and distinct empty scratch budgets
  // survive join. options.memory is this executor's controller. Pending lanes
  // receive contiguous whole-tile ranges; zero-tile lanes acquire no scratch.
  // Preflight rejection preserves records/owners. Before raw/derived role
  // safety is proved (including an unprepared executor), error is untouched.
  // Invalid outputs select a
  // deterministic tile/local error before per-owner cardinality errors; that
  // offset may differ from the serial verifier. No output graph is produced.
  bool run_fitch_verification(const tree_fitch&, const graph& candidate,
      const load_options&, const fitch_options&, fitch_verify_lane*, size_t lane_count,
      sampling_fitch_verification_metrics&, error&) noexcept;
  // Snapshot/compact jobs: prepare+reassign JOIN, then sequential rows use one
  // reusable lane group and this pool for exact verification. A successful
  // preparation stays RUNNING until its verification succeeds. No public
  // bypass flag or borrowed source may escape this coordinator call.
  bool run_working_fitch(working_fitch_job*, size_t count,
      fitch_verify_lane*, size_t lane_count, sampling_spr_batch_metrics&, error&) noexcept;

  // JOURNAL-only generation; options.memory is the fresh OUTPUT owner.
  // Scratch retires before return; a partial failed graph is destroy-only.
  // Success does not claim independent verification.
  bool run_fitch_generation(const tree_fitch&, graph& output,
      const load_options&, const fitch_options&, fitch_generate_lane*, size_t lane_count,
      sampling_fitch_generation_metrics&, error&) noexcept;
  // G1 delegates old generation/verification and ignores unused G records.
  // G>1: projection/init JOIN, generation/materialize, release G, then exact V.
  // Separate record arrays can share exact budgets ACROSS sequential phases;
  // every unique budget LIMIT is counted once. No owner borrow escapes.
  bool run_working_fitch(working_fitch_job*, size_t count,
      fitch_generate_lane*, size_t generation_count, fitch_verify_lane*, size_t verification_count,
      sampling_spr_batch_metrics&, error&) noexcept;

  // Bounded accept/reject trajectories on distinct retained private working
  // owners. Same prepared runtime, join/drain before subsequent publication.
  // Preflight rejection leaves caller records and topologies unchanged.
  bool run_retained_spr(retained_spr_job*, size_t count,
                        sampling_spr_batch_metrics&, error&) noexcept;
  // Complete radius-best queries on exclusive private topologies. The typed
  // kernel resolves every trial before return; all siblings join/drain before
  // caller publication. A failed batch may retain successful private winners.
  bool run_radius_spr(radius_spr_job*, size_t count,
                       sampling_spr_batch_metrics&, error&) noexcept;
  // Complete best-improvement epochs within each private trajectory; distinct
  // trajectories run on the same pool and all accepted work joins/drains.
  bool run_radius_spr_descent(radius_spr_descent_job*, size_t count,
                               sampling_spr_batch_metrics&, error&) noexcept;
  bool run_radius_spr_collect(radius_spr_collect_job*, size_t count,
                             sampling_spr_batch_metrics&, error&) noexcept;
  // Coordinator-only call, never nested inside a task on this executor. One
  // fresh TREE, global complete journal, isolated scoring lanes, joined topK.
  // Cheap admission failure preserves the job, lanes and caller spans.
  // Error storage must be disjoint from known owners/records. A rejection
  // before this can be proven (including malformed spans/roles or unprepared
  // executor) returns false with error untouched; later errors are diagnosed.
  bool run_radius_spr_parallel(radius_spr_parallel_job&,
                              sampling_spr_batch_metrics&, error&) noexcept;
  // Coordinator-only strict topK with a reusable packet independent of CAP.
  // Same owner/alias admission and pool; count fence before dispatch, one
  // baseline/cache, joined packet scopes and all-or-nothing rank publication.
  // Metrics sum packet tasks/wall time and retain peak workers/reservation.
  bool run_radius_spr_ranked_packets(radius_spr_ranked_packet_job&,
                                    sampling_spr_batch_metrics&, error&) noexcept;
  // Explicit strict K1 checkpoint at a completed-packet limit or soft budget,
  // or earlier full-neighborhood completion. The complete
  // CAP+lookahead counting fence remains before scoring. Successful prefix
  // returns true with scan.complete=false/checkpoint.prefix_limited=true;
  // only checkpoint.best is available, never an incomplete global rank span.
  // A successful fence with no improving witness sets available=false.
  // Native failure/cancellation withholds the checkpoint. The old complete
  // method retains its existing completion/failure contract unchanged.
  // Optional soft budget starts before preparation and is checked at packet
  // boundaries; full completion takes precedence. Zero disables it; at least
  // one of packet limit/budget must be positive. Soft expiry succeeds with an
  // explicit incomplete checkpoint; the caller's cancellation stays a hard
  // abort. No in-flight packet records are salvaged.
  bool run_radius_spr_ranked_prefix(radius_spr_ranked_packet_job&,uint64_t max_completed_packets,
                                   sampling_spr_batch_metrics&,error&,uint64_t max_scan_ns=0) noexcept;
  bool run_radius_spr_retained_prefix(working_tree&,radius_spr_ranked_packet_job&,
    const radius_spr_retained_prefix_options&,radius_spr_retained_prefix_report&,error&) noexcept;
  // Explicit bounded UNIFORM trajectory. WALK and packet candidates share P
  // records independent of CAP; commits_only and reuse_scratch are required.
  // Complete eligible-count scoring precedes the existing chooser draw, then
  // a second packet pass locates that ordinal using the same baseline/cache.
  // Lookup work is separate from logical scan counts; a post-draw failure
  // preserves RNG and observes one failed step without committing MAIN.
  bool run_radius_spr_walk_uniform_packets(radius_spr_walk_job&,radius_spr_ranked_packet_job&,
    graph& current,const load_options& refresh,radius_spr_walk_uniform_packet_metrics&,error&) noexcept;
  // Explicit same-ID WORK cohort. scan.source is MAIN's original frozen
  // graph (possibly a DAG), logical_work is MAIN and logical TOTAL/UA are its
  // checked entry scores. Each advertised private lane forks MAIN once after
  // the first baseline/CAP fence. Joined restored lanes promote the preceding
  // MAIN move only at the next step's start. No CURRENT or refresh owner exists.
  // Caches/filters still rebuild per step. All private WORK retire on return;
  // failed promotion retains the real MAIN prefix and previous physical LAST.
  bool run_radius_spr_walk_retained_uniform_packets(radius_spr_walk_job&,radius_spr_ranked_packet_job&,
    radius_spr_walk_retained_packet_metrics&,error&) noexcept;
  // Explicit incremental affected_ancestors cache: reserve advertised growth
  // before first fill, then promote dirty rows during next-step lane0 replay.
  // Optional support rows are selected once (first-packet request planning for
  // all_nodes), maintained after joins, and evicted if their node is suppressed.
  // Their allocated capacity remains charged until the enclosing call ends.
  // The overload above preserves rebuild policy and existing resident behavior.
  bool run_radius_spr_walk_retained_uniform_packets(radius_spr_walk_job&,radius_spr_ranked_packet_job&,
    radius_spr_walk_cache_policy,radius_spr_walk_retained_packet_metrics&,error&) noexcept;
  // Evolving complete-neighborhood nonworsening walks on distinct owners;
  // every accepted trajectory joins/drains before caller endpoint publication.
  bool run_radius_spr_walk(radius_spr_walk_job*, size_t count,
                           sampling_spr_batch_metrics&, error&) noexcept;
  // Coordinator-only ONE retained step (walk.max_steps==1). The parallel job
  // supplies a compact CURRENT source with increasing original source_id, the
  // same MAIN/candidate span, matching scan policy and actual known TOTAL/UA.
  // Its explicit WORK/SCORE lanes and rank span survive the call. Every scan
  // joins/cache-retires before the ordinary selection/budget/replay leaf.
  // Default all_trials first performs real ordered MAIN trial/rollback history
  // and preserves serial stable IDs/RNG on complete success. Explicit
  // commits_only skips that pass: original IDs/addresses stay fixed, new graft
  // IDs follow actual chosen replays, and candidate geometry stays physical.
  // Both modes report actual MAIN scan geometry; failed scans may leave
  // different private histories. No nested scope or placeholder append slots.
  // Caller CURRENT survives replay and must be refreshed before another step.
  // Preflight failures preserve records/spans/continuation; error is untouched
  // until its disjoint writable role has been established.
  bool run_radius_spr_walk_step(radius_spr_walk_job&, radius_spr_parallel_job&,
                                sampling_spr_batch_metrics&, error&) noexcept;
  // Coordinator trajectory on the same pool/bank and complete caller spans.
  // FIRST current is a frozen mapped SOURCE and exclusive mutable scratch;
  // parallel.source == &current, refresh_options.memory == current.memory.
  // Its distinct budget LIMIT counts once, independently of MAIN's original
  // source and all writable roles. Before a following step, joined lane WORK
  // retires before current is replaced by a compact snapshot (no fresh Fitch).
  // Final current is the last scan's PRECOMMIT scratch, not a final publication.
  // Prior commits/continuation survive later failure; terminal commit has no
  // following refresh or fallible boundary. Lane WORK is empty on return.
  bool run_radius_spr_walk_trajectory(radius_spr_walk_job&, radius_spr_parallel_job&,
      graph& current, const load_options& refresh_options,
      radius_spr_walk_trajectory_metrics&, error&) noexcept;
  // Real private whole-DAG projection on the SAME pool. No canonical owner is
  // touched; after COMPLETE success the caller imports in its chosen order.
  bool run_merge_preparation(merge_preparation_job*, size_t count,
                             merge_preparation_batch_metrics&, error&) noexcept;
  // Complete private anchored pipelines, including compact chosen assignment.
  // Source/atlas/anchors and distinct private owners survive join; workers do
  // not mutate a merger. Invalid preflight preserves every caller record.
  bool run_anchored_retained(anchored_retained_job*, size_t count,
                             sampling_spr_batch_metrics&, error&) noexcept;
  // Const atlas extract/verify only; one private output per job. Join and
  // drain every accepted task before any caller publishes/retires owners.
  bool run_anchored_extraction(anchored_extraction_job*, size_t count,
                                anchored_extraction_batch_metrics&, error&) noexcept;
  sampling_batch_metrics metrics() const noexcept;
  // Permanently stop idle workers; root backing remains owned until destroy.
  void stop() noexcept;
};

// Jobs/output objects/budgets are caller-owned stable records. source_view has
// a fresh view and null output; view_materialized has BOTH fresh owners under
// one private budget. Neither view nor source may be retired during the call.
// Check aggregate admission before dispatch. All accepted tasks are drained/joined before return;
// read outcomes only afterward. Successes remain independently owned if another
// job fails; failed outputs are unpublished and must be destroyed. Error picks
// the earliest failing logical ID (then original slot), not completion order.
// Cancellation is cooperative at synchronous phase boundaries, not mid-kernel.
bool sample_batch(const tree_sampler&, uint64_t seed, sampling_job*, size_t count,
                  const sampling_batch_options&, sampling_batch_metrics&, error&) noexcept;

}  // namespace ogi_phylo
