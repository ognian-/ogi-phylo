#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen {

struct graph;
namespace larch3 { struct topology_certify_combined; }

struct topology_attainment_choice { uint64_t parent{}, group{}, edge{}; };
struct topology_attainment {
  ogi::sha256_digest source_sha256{};
  uint64_t total{}, actual_ua{}, chart_work{};
  bool available{}, ua_available{}, source_pin_available{}, chart_exact{};
  topology_bound_stop chart_stop{};
};

struct topology_connector_report {
  uint64_t genomes{}, components{}, forest_edges{}, isolates{}, packed{}, lower{};
  uint64_t steiner_vertices{}, steiner_floor{};
  bool available{}, components_complete{}, packing_complete{}, steiner_complete{};
};

// Original coordinates, one based. Unused entries are zero.
struct topology_joint_block { uint64_t sites[4]{}; uint8_t count{}; };
struct topology_split_request { uint64_t site{}, round{}; };
struct topology_certify_proposals {
  const topology_joint_block* blocks{};
  size_t block_count{};
  const topology_split_request* splits{};
  size_t split_count{};
  bool supplied{};
};

struct topology_block_receipt {
  topology_joint_block block{};
  uint64_t distinct{}, floor{};
};
struct topology_forced_split {
  uint64_t site{}, round{}, weight{}, omission_floor{}, target{};
};
struct topology_backbone_round {
  uint64_t round{}, required{}, residual_floor{}, block_floor{}, cover_floor{}, conditional_floor{};
};
struct topology_split_case {
  uint64_t site{}, required{}, target{}, omission_floor{}, presence_floor{}, lower{};
};
struct topology_mixed_report {
  uint64_t lower{}, initial_lower{}, conditional_lower{}, residual_floor{}, block_floor{}, cover_floor{};
  uint64_t partitions{}, conflicts{}, cover_branches{}, force_tests{};
  bool available{}, conflicts_complete{}, cover_complete{}, target_excluded{}, completed{};
};
struct topology_mixed_certificate {
  buffer<topology_block_receipt> blocks;
  buffer<topology_forced_split> splits;
  buffer<topology_backbone_round> rounds;
  buffer<topology_split_case> cases;
  explicit topology_mixed_certificate(memory_budget& m) noexcept
      : blocks{m}, splits{m}, rounds{m}, cases{m} {}
};

struct topology_partition_trial {
  uint64_t id{}, complement_sites{}, retained_lower{}, complement_lower{}, lower{}, work{};
  bool available{}, complete{};
};

struct topology_projected_block {
  static constexpr size_t capacity = 32;
  uint64_t sites[capacity]{};
  uint8_t count{};
};

struct topology_count_block_receipt {
  topology_projected_block block{};
  uint64_t distinct{}, components{}, connectors{}, chart_gain{}, lower{};
};

struct topology_count_pair_receipt {
  uint64_t left{}, right{}, left_first{}, left_second{}, right_first{}, right_second{};
};

struct topology_multiblock_certificate {
  buffer<topology_count_block_receipt> blocks;
  buffer<topology_count_pair_receipt> pairs;
  explicit topology_multiblock_certificate(memory_budget& m) noexcept : blocks{m}, pairs{m} {}
};

enum class topology_certify_phase : uint8_t {
  intake, witness, chart, connectors, cheap, blocks, partition, multiblock, complete,
  repartition, structure, surplus, weighted, cutoff, refinement
};
enum class topology_incumbent_kind : uint8_t { none, source, witness, connector, refinement };

// Proposal policy for automatic structural discovery only. It never
// selects a proof rule or changes a supplied partition.
enum class topology_starter : uint8_t { automatic, classic, early, challenger };

struct topology_multiblock_report {
  uint64_t lower{}, connector_lower{}, split_lower{}, chart_attempts{}, chart_exclusions{};
  uint64_t trials{}, elapsed_ns{};
  topology_incumbent_kind witness{};
  bool available{}, complete{};
};

struct topology_stage_checkpoint {
  topology_certify_phase phase{};
  topology_bound_stop stop{};
  uint64_t before{}, limit{}, after{};
  uint64_t elapsed_ns{}, peak_bytes{}, lower{};
  bool lower_available{};
};

struct topology_certify_report {
  topology_bound_report bracket{};
  topology_attainment attained{};
  topology_connector_report connector{}, retained{};
  topology_mixed_report mixed{}, complement{};
  topology_multiblock_report multiblock{};
  topology_certify_phase phase{topology_certify_phase::intake};
  topology_certify_phase limited_phase{topology_certify_phase::intake};
  topology_certify_phase lower_phase{topology_certify_phase::intake};
  topology_bound_stop stage_stop{};
  topology_incumbent_kind incumbent{};
  uint64_t target{}, partition_trials{}, partition_lower{}, elapsed_ns{}, millis_limit{};
  uint64_t pre_refinement_target{};
  uint64_t first_floor_ns{}, intake_peak_bytes{};
  uint64_t chart_peak_bytes{}, source_generation{}, stage_work_stops{}, stage_memory_stops{}, plan_bytes{};
  ogi::sha256_digest plan_sha256{}, witness_sha256{};
  uint64_t witness_generation{};
  bool target_available{}, ua_available{}, completed{}, plan_available{}, witness_pin_available{};
  bool pre_refinement_target_available{};
};

struct topology_certify_certificate {
  topology_bound_certificate cheap;
  buffer<topology_attainment_choice> choices;
  buffer<uint64_t> packing, retained_packing, complement_sites;
  buffer<topology_partition_trial> trials;
  buffer<topology_stage_checkpoint> stages;
  topology_mixed_certificate mixed, complement;
  topology_multiblock_certificate multiblock;
  // Borrowed from the command for its execution and response lifetime.
  larch3::topology_certify_combined* combined{};
  topology_starter starter{topology_starter::automatic};
  explicit topology_certify_certificate(memory_budget& m) noexcept
      : cheap{m}, choices{m}, packing{m}, retained_packing{m}, complement_sites{m}, trials{m}, stages{m},
        mixed{m}, complement{m}, multiblock{m} {}
};

// Numerical stages operate on the verified concrete named basis. Optional
// site masks use original zero-based array indices with nonzero for inclusion.
bool prove_topology_connectors(topology_bound_input, const uint8_t* included, memory_budget&,
                               topology_bound_meter&, buffer<uint64_t>& packing,
                               topology_connector_report&, error&) noexcept;
bool prove_topology_mixed(topology_bound_input, const uint8_t* included, const topology_certify_proposals&,
                          bool target_available, uint64_t target, memory_budget&, topology_bound_meter&,
                          topology_mixed_certificate&, topology_mixed_report&, error&) noexcept;

// Attainment may stop with no sealed derivation. Selected edges carry their
// stable IDs on the original Source and never produce a graph.
bool attain_topology_score(const graph&, topology_bound_input, const uint64_t* named_ids,
                           memory_budget&, topology_bound_meter&, buffer<topology_attainment_choice>&,
                           topology_attainment&, uint64_t& chart_peak_bytes, error&) noexcept;

} // namespace matsen
