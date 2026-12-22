#pragma once

#include "topology_family_priced.hpp"
#include "topology_family_regions.hpp"

namespace matsen::larch3::family_commands {

// A separate cache keeps the A14 comparison and its audit trail intact.
struct witness_panel {
  byte_sink baselines{}, scores{}, moments{}, exteriors{};
  size_t branches{}, tests{}, equal{}, separated{}, retained{}, cancellations{}, charts{};
};

struct event_cover {
  size_t box{}, terminals{}, junctions{}, exteriors{}, forced{}, sites{}, events{}, target{};
  uint64_t base{};
  natural prior{}, estimate{}, upper{};
};

struct spectrum_bound {
  size_t box{}, arm{}, paid{}, threshold{};
  natural prior{}, low{}, high{}, upper{};
};

struct spectrum_anchor {
  size_t box{}, arm{}, site{}, color{}, a{}, b{}, limit{};
  __uint128_t owner{}, first{}, second{};
  natural mass{};
  size_t stage{};
};

struct compatible_box {
  size_t box{};
  natural prior{}, compatible{}, projected{}, upper{};
  uint64_t work{};
};
struct compatible_stage {
  size_t box{}, stage{}, site{}, target{}, maximum{}, forced{}, firm{}, cuts{};
  uint64_t debit{}, budget{}, graph{}, joins{};
  bool impossible{}, exact{};
  natural cover{}, upper{};
};
struct compatible_test {
  size_t box{}, stage{};
  __uint128_t cut{};
  size_t weight{}, omitted{}, included{};
};

struct threshold_box {
  size_t box{};
  natural prior{}, low{}, fixed{}, upper{};
  uint64_t work{}, joins{};
};
struct threshold_low {
  compatible_stage row{};
  size_t score{};
  natural previous{}, upper{};
};
struct threshold_path {
  size_t box{}, prefix{}, stage{}, target{};
  natural count[4]{};
};
struct threshold_schedule {
  size_t box{}, reorder{}, order{}, thresholds{};
  natural upper{};
};

struct single_box {
  size_t box{};
  natural prior{}, arms[4]{}, upper{};
  uint64_t work{}, joins{};
};
struct single_path {
  threshold_path row{};
  size_t arm{};
};
struct single_policy {
  threshold_schedule row{};
  size_t arm{}, peak{};
  uint64_t work{}, joins{};
};
struct single_junction {
  size_t box{}, id{}, slots{}, pivot{}, feasible{}, events{}, repeat{}, shared{}, mass{};
};

struct interface_panel {
  priced_extension& e;
  witness_panel witnesses{};
  run& job{e.job};
  buffer<event_cover> covers{job.memory};
  buffer<compatible_box> compatibility{job.memory};
  buffer<compatible_stage> stages{job.memory};
  buffer<compatible_test> removals{job.memory};
  family_math threshold_math{job.memory, e.work, job.opts.max_limbs, 0, e.err};
  buffer<threshold_box> threshold_bounds{job.memory};
  buffer<threshold_low> lows{job.memory};
  buffer<threshold_path> paths{job.memory};
  buffer<threshold_schedule> schedules{job.memory};
  buffer<single_box> singles{job.memory};
  buffer<single_path> single_paths{job.memory};
  buffer<single_policy> policies{job.memory};
  buffer<single_junction> pivots{job.memory};
  buffer<spectrum_bound> bounds{job.memory};
  buffer<spectrum_anchor> anchors{job.memory};
  regional_cache cache{job, e.input};
  buffer<uint64_t> masks{job.memory};
  buffer<size_t> common{job.memory};
  byte_sink ledger{}, prices{}, pairs{};
  natural prior{}, upper{}, split{};
  size_t boxes{}, focused{}, tests{}, equal{}, separated{};
  bool add(symbolic_masks hierarchy, const uint64_t* cut) noexcept;
  bool analyze(size_t box, bool focus, const question_set&, const symbolic_result&, const profile_report&,
               natural bound) noexcept;
  bool analyze_impl(size_t box, bool focus, const question_set&, const symbolic_result&,
                    const profile_report&, natural bound) noexcept;
  bool report(byte_sink) noexcept;
};

}  // namespace matsen::larch3::family_commands
