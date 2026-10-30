#pragma once
#include "rs_envelope_internal.hpp"

namespace ogi_phylo::rs_joint_detail {
// Query-local root-slot records. No profile stores a class vector: the caller
// replays the full-grammar tile kernel for equality and earlier-only dominance.
// Validates BOTH entire finite four-response domains before changing result.
// This compares attached-M VALUES only; no child choice or witness is returned.
bool response_dominates(const rs_envelope_detail::message& earlier,
    const rs_envelope_detail::message& later,bool& result,error&,uint64_t class_id) noexcept;
struct profile_slot {
  uint64_t first{},count{},retained_begin{},retained_count{};
};
struct profile_alternative {
  uint64_t child{},slot{},ordinal{},hash{14695981039346656037ULL},baseline{};
  uint64_t leader{},best{};
  bool unresolved{true},same{},keep{},dominance_done{};
};
class profiles {
  memory_budget& memory_;
  buffer<profile_alternative> alternatives_;
  buffer<uint64_t> index_;
  uint64_t dominance_classes_{},dominance_collected_{};
  bool dominance_possible_{},dominance_active_{};
 public:
  buffer<profile_slot> slots;
  buffer<uint64_t> survivors;
  explicit profiles(memory_budget& memory) noexcept
    :memory_{memory},alternatives_{memory,true},index_{memory,true},slots{memory,true},survivors{memory,true}{}
  bool initialize(const rs_envelope_detail::query&,const rs_envelope_detail::node& root,
                  rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool hash_tile(const rs_tree&,uint64_t first,uint64_t count,uint64_t stride,
                 const buffer<rs_envelope_detail::message>&,rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool begin_equality(bool force_collisions,bool& compare,rs_envelope_detail::meter&) noexcept;
  bool compare_tile(uint64_t count,uint64_t stride,const buffer<rs_envelope_detail::message>&,
                    rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool end_equality(bool& remaining,rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool dominance_possible() const noexcept{return dominance_possible_;}
  bool begin_dominance(uint64_t classes,bool& compare,rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool dominance_tile(uint64_t first,uint64_t count,uint64_t stride,
      const buffer<rs_envelope_detail::message>&,rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool end_dominance(rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
  bool finish(rs_envelope_detail::meter&,rs_joint_metrics&) noexcept;
};
} // namespace ogi_phylo::rs_joint_detail
