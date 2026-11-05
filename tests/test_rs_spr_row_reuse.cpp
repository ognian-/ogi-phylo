// Independent App328 public row-reuse original; selected producer body unread.
#include <stdlib.h>
#include <unistd.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include "../src/rs_context_internal.hpp" // Held record sizes only.

using namespace ogi_phylo;
namespace {
namespace oracle = rs_spr_batch_test;
namespace fixture = rs_context_test;
constexpr uint64_t none = __UINT64_MAX__, mib = uint64_t{1} << 20;
const char* stage = "start";
uint64_t successes{}, incomplete{}, geometries{}, cached_runs{}, checkpoints{}, prefix_probes{}, tie_checks{};
[[noreturn]] void failed(const char* text, int line) {
  fprintf(stderr, "SPR row reuse:%d %s stage=%s\n", line, text, stage);
  abort();
}
#define CHECK(x) do { if (!(x)) failed(#x, __LINE__); } while (false)

fixture::domain observations(unsigned variant, bool all_states = false) {
  fixture::domain out{};
  out.sites = 7;
  const uint8_t masks[4][6]{{1,2,1,2,1,2}, {3,1,2,15,4,4}, {15,15,3,3,2,1}, {1,4,8,2,6,15}};
  const unsigned primary[7]{0,0,0,1,1,2,3}, reordered[7]{3,2,1,1,0,0,0};
  CHECK(variant < 2);
  for (unsigned site = 0; site < 7; ++site) {
    const auto pattern = variant ? reordered[site] : primary[site];
    out.reference[site] = uint8_t(pattern);
    for (unsigned leaf = 0; leaf < 6; ++leaf)
      out.masks[leaf][site] = all_states ? uint8_t{15} : masks[pattern][leaf];
  }
  return out;
}

struct truth {
  oracle::numeric tree;
  oracle::optimum best{};
  uint64_t classes{}, positive{}, paths{}, roots{}, residuals{}, moves{};
  truth(const char* shape, const fixture::domain& data) : tree{oracle::authored_tree(shape)} {
    CHECK(tree.leaves >= 2 && tree.leaves <= 6 && tree.count == 2*tree.leaves-1 && tree.count <= 11);
    // This held reference enumerates all four-state internal assignments at
    // every legal numeric cut/graft. It calls no production message kernel.
    best = oracle::independent(tree, data);
    classes = oracle::class_count(data, tree.leaves);
    for (unsigned cut = 0; cut < tree.count; ++cut) {
      if (int(cut) == tree.root) continue;
      int bridge{};
      const auto remaining = oracle::residual(tree, cut, bridge);
      uint64_t nodes{}, path{};
      for (unsigned id = 0; id < remaining.count; ++id) nodes += remaining.nodes[id].live;
      if (nodes <= 1) continue;
      for (auto id = tree.nodes[unsigned(tree.nodes[cut].parent)].parent; id >= 0;
           id = tree.nodes[unsigned(id)].parent) ++path;
      ++positive;
      paths += path;
      roots += path != 0;
      residuals += nodes;
      moves += nodes-1;
    }
    CHECK(classes == 4 && positive == best.eligible_cuts && moves == best.moves && residuals == best.residual_cells);
  }
};

void check_observations(const rs_fold& fold, const truth& expected, const fixture::domain& data) {
  CHECK(fold.metrics().logical_leaves == expected.tree.leaves && fold.observations().site_count() == data.sites &&
        fold.observations().class_count() == expected.classes);
  error err{};
  for (unsigned leaf = 0; leaf < expected.tree.leaves; ++leaf) {
    char name[64]{};
    const auto size = snprintf(name, sizeof name, "%c-full-context-leaf", int('a')+int(leaf));
    CHECK(size > 0 && fold.name(leaf).size == unsigned(size) && !memcmp(fold.name(leaf).data, name, size_t(size)));
    for (uint64_t site = 0; site < data.sites; ++site) {
      uint8_t mask{};
      CHECK(fold.mask(leaf, site+1, mask, err) && mask == data.masks[leaf][site]);
    }
  }
  uint64_t total{}, distinct_weights{};
  for (uint64_t c = 0; c < expected.classes; ++c) {
    const auto* info = fold.observations().class_info(c);
    CHECK(info && info->representative_site && info->representative_site <= data.sites);
    const auto representative = info->representative_site-1;
    CHECK(info->reference == data.reference[representative]);
    uint64_t weight{};
    for (uint64_t site = 0; site < data.sites; ++site) {
      bool same = data.reference[site] == data.reference[representative];
      for (unsigned leaf = 0; leaf < expected.tree.leaves; ++leaf)
        same = same && data.masks[leaf][site] == data.masks[leaf][representative];
      if (same) { ++weight; CHECK(fold.observations().site_class(site+1) == c); }
    }
    CHECK(weight == info->weight && weight >= 1 && weight <= 3);
    distinct_weights |= uint64_t{1} << weight;
    total += weight;
  }
  CHECK(total == 7 && distinct_weights == ((uint64_t{1} << 1) | (uint64_t{1} << 2) | (uint64_t{1} << 3)));
}

void initialize(rs_fold& fold, memory_budget& owner, const char* shape, const fixture::domain& data) {
  memory_budget raw{16*mib};
  graph input{};
  error err{};
  rs_fold_metrics report{};
  CHECK(fixture::fixture(input, {.memory=&raw}, err, shape, data) &&
        fold.initialize(input, {.memory=&owner, .force_hash_collisions=true},
                        rs_normalization::input_order_left_comb, {}, report, err));
  oracle::same_topology(fold, oracle::authored_tree(shape), true);
}

void scientific_result(const rs_fold& winner, const truth& expected, const fixture::domain& data,
                       const rs_spr_metrics& r) {
  CHECK(r.status == rs_status::complete && r.prepared && r.seed_verified && r.completed && r.verified);
  CHECK(r.nodes == expected.tree.count && r.classes == expected.classes && r.sites == data.sites &&
        r.logical_leaves == expected.tree.leaves && r.seed_score == expected.best.baseline &&
        r.seed_ua_score == expected.best.baseline_ua && r.score == expected.best.score && r.ua_score == expected.best.ua);
  CHECK(r.selected_cut == expected.best.cut && r.selected_target == expected.best.target &&
        r.cuts == expected.best.cuts && r.cuts_completed == r.cuts && r.moves == expected.moves &&
        r.moves_scored == r.moves && r.target_class_cells == expected.classes*expected.moves &&
        (r.outside_node_class_cells-r.frozen_outside_node_class_cells) == expected.classes*expected.residuals);
  CHECK(r.improved == (expected.best.cut != none) && r.no_eligible == !expected.moves &&
        r.plateau == (!r.improved && expected.moves != 0) && r.winner_attempts == uint64_t(r.improved) &&
        r.winner_verified == r.winner_attempts && r.verification.completed &&
        r.verification.score == r.score && r.verification.ua_score == r.ua_score);
  CHECK(r.materialized_nodes == r.nodes && r.materialized_clade_members == oracle::clade_volume(expected.best.tree) &&
        r.topology_copy_bytes == oracle::topology_bytes(expected.best.tree));
  oracle::same_topology(winner, expected.best.tree);
  check_observations(winner, expected, data);
}

uint64_t fixture_capacity(uint64_t required) {
  uint64_t value = 16;
  while (value < required) value *= 2;
  return value;
}
struct cache_geometry { uint64_t tiles{}, batches{}, cells{}, bytes{}, buffers{}, minimum{}, fit{}; bool cached{}; };
cache_geometry storage_model(const truth& expected, rs_spr_limits limits, uint64_t query_bytes) {
  cache_geometry out{};
  if (!expected.positive) return out;
  const uint64_t n = expected.tree.count, c = expected.classes;
  const auto width = c < limits.tile_classes ? c : limits.tile_classes;
  const auto capacity = expected.positive < limits.cut_batch ? expected.positive : limits.cut_batch;
  out.tiles = (c+width-1)/width;
  out.batches = (expected.positive+capacity-1)/capacity;
  uint64_t hash_capacity = 16;
  while (n > hash_capacity/2) hash_capacity *= 2;
  const auto prior = 5*uint64_t{16} + fixture_capacity(n)*sizeof(rs_context_detail::fixed_node) +
      fixture_capacity(n-1)*sizeof(uint64_t) + hash_capacity*sizeof(uint64_t) + 2*n*sizeof(uint64_t);
  out.buffers = 10*uint64_t{16} + capacity*n*sizeof(uint64_t) + capacity*sizeof(uint64_t) +
      2*n*sizeof(uint64_t) + 3*n*width*sizeof(rs_context_detail::message) + width*sizeof(rs_context_detail::cost_row) +
      n*sizeof(rs_context_detail::fixed_node) + (n-1)*sizeof(uint64_t);
  out.minimum = 27 + prior + out.buffers; //11-byte query keeper plus its16-byte header.
  out.cells = out.tiles*n*width;
  out.bytes = 16 + out.cells*(n<=4095?2:8);
  out.fit = out.minimum + out.bytes;
  out.cached = n<=(__UINT64_MAX__>>4) && out.tiles > 1 && out.batches > 1 && query_bytes >= out.fit;
  return out;
}

uint64_t structural_copies(const truth& expected, rs_spr_limits limits) {
  const auto k = expected.positive;
  if (!k) return 0;
  const auto capacity = k < limits.cut_batch ? k : limits.cut_batch;
  const auto width = expected.classes < limits.tile_classes ? expected.classes : limits.tile_classes;
  const auto tiles = (expected.classes+width-1)/width;
  uint64_t ordinal{}, copies = k*sizeof(uint64_t);
  for (unsigned cut = 0; cut < expected.tree.count; ++cut) {
    if (int(cut) == expected.tree.root) continue;
    int bridge{};
    const auto remaining = oracle::residual(expected.tree, cut, bridge);
    uint64_t nodes{}, path{};
    for (unsigned id = 0; id < remaining.count; ++id) nodes += remaining.nodes[id].live;
    if (nodes <= 1) continue;
    for (auto id = expected.tree.nodes[unsigned(expected.tree.nodes[cut].parent)].parent; id >= 0;
         id = expected.tree.nodes[unsigned(id)].parent) ++path;
    const auto remaining_cuts = k-(ordinal/capacity)*capacity;
    const auto used = remaining_cuts < capacity ? remaining_cuts : capacity;
    copies += (used == 1 ? 1 : tiles)*(path*sizeof(uint64_t) + nodes*sizeof(rs_context_detail::fixed_node) +
                                           (nodes-1)*sizeof(uint64_t));
    ++ordinal;
  }
  CHECK(ordinal == k);
  return copies;
}

void reuse_result(const rs_spr_metrics& r, const truth& expected, rs_spr_limits limits, uint64_t query_bytes) {
  const uint64_t n = expected.tree.count, c = expected.classes, k = expected.positive;
  const auto width = c < limits.tile_classes ? c : limits.tile_classes;
  CHECK(r.reuse_enabled == limits.reuse_inside && r.max_tile_classes == width &&
        r.tiles == k*((c+width-1)/width) && r.classes_completed == (k ? c : 0));
  if (!limits.reuse_inside) {
    CHECK(!r.reuse_batches && !r.reuse_scalar_cells && !(r.reuse_buffer_bytes-r.frozen_outside_cache_bytes) && !r.frozen_cache_ready &&
          !r.frozen_cache_bytes && !(r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0)) && !r.patched_message_reads &&
          !r.reuse_copy_bytes && r.inside_node_class_cells == (n-1)*c*k);
    return;
  }
  ++geometries;
  if (!k) {
    CHECK(!r.reuse_positive_cuts && !r.reuse_batch_capacity && !r.reuse_batches && !r.reuse_scalar_cells &&
          !r.reuse_scalar_bytes && !(r.reuse_buffer_bytes-r.frozen_outside_cache_bytes) && !r.frozen_tiles && !r.frozen_node_class_cells &&
          !r.patched_node_class_cells && !r.target_class_cells && !(r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0)) &&
          !r.patched_message_reads && !r.frozen_cache_bytes && !r.frozen_cache_hits && !r.frozen_cache_ready);
    return;
  }
  const auto model = storage_model(expected, limits, query_bytes);
  const auto capacity = k < limits.cut_batch ? k : limits.cut_batch;
  CHECK(r.reuse_positive_cuts == k && r.reuse_batch_capacity == capacity && r.reuse_batches == model.batches &&
        r.reuse_scalar_cells == capacity*n && r.reuse_scalar_bytes == 16+capacity*n*sizeof(uint64_t) &&
        (r.reuse_buffer_bytes-r.frozen_outside_cache_bytes) == model.buffers+(model.cached ? model.bytes : 0));
  CHECK(r.frozen_tiles == (model.cached ? 1 : model.batches)*model.tiles &&
        r.frozen_node_class_cells == (model.cached ? 1 : model.batches)*n*c &&
        r.patched_node_class_cells == expected.paths*c &&
        r.inside_node_class_cells == r.frozen_node_class_cells+r.patched_node_class_cells &&
        (r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0)) == c*(expected.residuals+2*expected.roots) &&
        r.patched_message_reads == c*(2*expected.paths-expected.roots));
  CHECK(r.frozen_cache_ready == model.cached && r.frozen_cache_bytes == (model.cached ? model.bytes : 0) &&
        r.frozen_cache_init_work == (model.cached ? model.cells : 0) &&
        r.frozen_cache_hits == (model.cached ? (model.batches-1)*model.tiles : 0) &&
        r.reuse_plan_replays == k*model.tiles && r.reuse_copy_bytes == structural_copies(expected, limits));
  cached_runs += model.cached;
}

rs_spr_limits policy(uint64_t batch, uint64_t width) {
  rs_spr_limits out{};
  out.reuse_inside = batch != 0;
  out.cut_batch = batch ? batch : 64;
  out.tile_classes = width;
  return out;
}
struct outcome { bool ok{}; rs_spr_metrics report{}; uint64_t query_peak{}, output_peak{}; };
outcome run(const rs_fold& source, const truth& expected, const fixture::domain& data, rs_spr_limits limits,
            uint64_t query_bytes = 16*mib, uint64_t output_bytes = 16*mib) {
  memory_budget query{query_bytes}, output{output_bytes};
  outcome out{};
  {
    buffer<uint8_t> qkeep{query}, okeep{output};
    error err{};
    CHECK(qkeep.resize(11, err) && okeep.resize(37, err));
    for (size_t i = 0; i < 11; ++i) qkeep[i] = uint8_t(29+i);
    for (size_t i = 0; i < 37; ++i) okeep[i] = uint8_t(61+i);
    const auto qb = query.current(), ob = output.current();
    {
      rs_fold winner{};
      out.ok = winner.spr_sweep_from(source, {.memory=&output}, query, limits, out.report, err);
      out.query_peak = query.peak();
      out.output_peak = output.peak();
      const auto& r = out.report;
      CHECK(r.work <= limits.work.max_work);
      if (out.ok) {
        // Independent held ABI geometry: header16,node48,message16,costrow32.
        const uint64_t oc_n=source.node_count(),oc_c=source.observations().class_count(),oc_k=expected.positive;
        uint64_t oc_i{},oc_q{},oc_charge{},oc_outside_charge{},oc_need{};bool oc_on=false;
        if(limits.reuse_inside&&oc_k){
          const auto oc_w=oc_c<limits.tile_classes?oc_c:limits.tile_classes;
          const auto oc_cap=oc_k<limits.cut_batch?oc_k:limits.cut_batch;
          const auto oc_t=(oc_c+oc_w-1)/oc_w;
          uint64_t oc_nc=16,oc_ec=16,oc_hc=16;
          while(oc_nc<oc_n)oc_nc*=2;while(oc_ec<oc_n-1)oc_ec*=2;while(oc_n>oc_hc/2)oc_hc*=2;
          const auto oc_prior=80+oc_nc*48+oc_ec*8+oc_hc*8+2*oc_n*8;
          const auto oc_buffers=160+oc_cap*oc_n*8+oc_cap*8+2*oc_n*8+3*oc_n*oc_w*16+oc_w*32+oc_n*48+(oc_n-1)*8;
          oc_i=oc_n*oc_w*oc_t;oc_q=oc_n*oc_c;oc_charge=16+oc_i*(oc_n<=4095?2:8);oc_outside_charge=16+oc_i*(oc_n<=4095?2:8);oc_need=27+oc_prior+oc_buffers+oc_charge+oc_outside_charge;
          oc_on=oc_n<=(__UINT64_MAX__>>4)&&oc_k>oc_cap&&oc_t>1&&query.limit()>=oc_need;
        }
        CHECK(r.frozen_outside_cache_bytes==(oc_on?oc_outside_charge:0)&&
              r.frozen_outside_cache_init_work==(oc_on?oc_i:0)&&
              r.frozen_outside_cache_encode_work==(oc_on?oc_q:0)&&
              r.frozen_outside_node_class_cells==(oc_on?oc_q:0)&&r.frozen_outside_cache_ready==oc_on&&
              r.frozen_outside_reuse_cells<=(oc_on?r.moves*r.classes:0));
        if(oc_on)CHECK(query.peak()>=oc_need);
        {
          uint64_t ic_batches{},ic_tiles{};bool ic_on=false;
          if(limits.reuse_inside&&oc_k){
            const auto ic_cap=oc_k<limits.cut_batch?oc_k:limits.cut_batch;
            const auto ic_w=oc_c<limits.tile_classes?oc_c:limits.tile_classes;
            ic_batches=(oc_k+ic_cap-1)/ic_cap;ic_tiles=(oc_c+ic_w-1)/ic_w;
            ic_on=oc_n<=(__UINT64_MAX__>>4)&&ic_batches>1&&ic_tiles>1&&
                  query.limit()>=oc_need-oc_outside_charge;
          }
          CHECK(r.frozen_cache_bytes==(ic_on?oc_charge:0)&&
                r.frozen_cache_init_work==(ic_on?oc_i:0)&&r.frozen_cache_ready==ic_on&&
                r.frozen_cache_hits==(ic_on?(ic_batches-1)*ic_tiles:0)&&
                r.frozen_cache_encode_work==(ic_on?oc_q:0));
        }

        ++successes;
        CHECK(err.code == errc::none && &winner.observations() == &source.observations());
        scientific_result(winner, expected, data, r);
        reuse_result(r, expected, limits, query_bytes);
      } else {
        ++incomplete;
        if (r.seed_verified)
          CHECK(r.seed_score == expected.best.baseline && r.seed_ua_score == expected.best.baseline_ua);
        CHECK(err.code == errc::resource_limit && r.status == rs_status::incomplete && !winner.usable() &&
              !r.completed && !r.verified && !r.score && !r.ua_score && !r.improved && !r.plateau &&
              !r.no_eligible && r.selected_cut == none && r.selected_target == none &&
              !r.verification.completed && !r.verification.score && !r.verification.ua_score);
      }
    }
    CHECK(query.current() == qb && output.current() == ob && !query.scratch_current());
    for (size_t i = 0; i < 11; ++i) CHECK(qkeep[i] == uint8_t(29+i));
    for (size_t i = 0; i < 37; ++i) CHECK(okeep[i] == uint8_t(61+i));
  }
  CHECK(!query.current() && !output.current());
  oracle::same_topology(source, expected.tree, true);
  check_observations(source, expected, data);
  return out;
}

void bounds(const rs_fold& source, const truth& expected, const fixture::domain& data, const outcome& full) {
  stage = "four-class exact WORK/output/query/cache boundaries";
  CHECK(full.ok && full.report.frozen_cache_ready && full.report.work && full.output_peak > 54);
  auto exact = policy(2, 3);
  exact.work.max_work = full.report.work;
  CHECK(run(source, expected, data, exact).ok);
  --exact.work.max_work;
  CHECK(!run(source, expected, data, exact).ok);
  auto zero = policy(2, 3);
  zero.work.max_work = 0;
  const auto denied = run(source, expected, data, zero);
  CHECK(!denied.ok && !denied.report.work && !denied.report.seed_verified);
  ogi::stop_source stop{};
  CHECK(stop.request_stop());
  auto cancel = policy(2, 3);
  cancel.cancellation = stop.get_token();
  const auto stopped = run(source, expected, data, cancel);
  CHECK(!stopped.ok && stopped.report.cancelled && !stopped.report.work && !stopped.report.seed_verified);
  const auto model = storage_model(expected, policy(2, 3), 16*mib);
  CHECK(model.minimum == 4251 && model.fit == 4399 && model.bytes == 148 && model.cells == 66);
  const auto fit = run(source, expected, data, policy(2, 3), 4399);
  const auto tiled = run(source, expected, data, policy(2, 3), 4398);
  CHECK(fit.ok && fit.report.frozen_cache_ready && fit.report.frozen_cache_bytes == 148 &&
        tiled.ok && !tiled.report.frozen_cache_ready && !tiled.report.frozen_cache_bytes &&
        fit.report.frozen_node_class_cells == 44 && tiled.report.frozen_node_class_cells == 220 &&
        fit.report.reuse_copy_bytes == tiled.report.reuse_copy_bytes &&
        fit.report.reuse_plan_work == tiled.report.reuse_plan_work);
  CHECK(run(source, expected, data, policy(2, 3), 4251).ok &&
        !run(source, expected, data, policy(2, 3), 4250).ok);
  CHECK(run(source, expected, data, policy(2, 3), 16*mib, full.output_peak).ok &&
        !run(source, expected, data, policy(2, 3), 16*mib, full.output_peak-1).ok);
}

void row_prefixes(const rs_fold& source, const truth& expected, const fixture::domain& data, const rs_spr_metrics& complete) {
  uint64_t full_work=complete.work;
  if(complete.frozen_outside_cache_ready){
    // Actual authored domain: first cold batch owns30 of unchanged total J89.
    CHECK(complete.classes==4&&complete.frozen_outside_reuse_cells==89);
    full_work=complete.work+complete.frozen_outside_reuse_cells+3*30-complete.frozen_outside_cache_init_work-complete.frozen_outside_cache_encode_work-(6*complete.frozen_outside_node_class_cells-5*complete.classes);
  }
  // Original getter/state prefixes use the declared inside-only fit.
  stage = "cold and warm patch-left/right and incoming getter prefixes";
  const auto probe = [&](uint64_t cap) {
    auto limits = policy(2, 3);
    limits.work.max_work = cap;
    ++prefix_probes;
    const auto out = run(source, expected, data, limits, 4399);
    CHECK(!out.ok);
    return out.report;
  };
  const auto threshold = [&](bool patch, uint64_t wanted) {
    uint64_t low{}, high = full_work;
    const auto value = [&](const rs_spr_metrics& r) {
      return patch ? r.patched_node_class_cells : r.outside_node_class_cells;
    };
    while (high-low > 1) {
      const auto mid = low+(high-low)/2;
      if (value(probe(mid)) >= wanted) high = mid;
      else low = mid;
    }
    CHECK(high < full_work && value(probe(high-1)) == wanted-1 && value(probe(high)) == wanted);
    return high;
  };
  uint64_t patch_edges[6]{}, incoming_edges[6]{};
  for (unsigned i = 0; i < 6; ++i) {
    patch_edges[i] = threshold(true, i+1);
    incoming_edges[i] = threshold(false, i+4);
    if (i) CHECK(patch_edges[i]-patch_edges[i-1] == 7 && incoming_edges[i]-incoming_edges[i-1] == 6);
  }
  for (unsigned i = 0; i < 6; ++i) {
    // First ancestor has frozen b/c children. Next ancestor has the completed
    // patched abc child on the left and frozen def on the right.
    const bool second = i >= 3;
    const uint64_t col = i%3, frozen_before = second ? 6+col : 2*col, patched_before = second ? col : 0;
    const auto cell = probe(patch_edges[i]), left = probe(patch_edges[i]+1), right = probe(patch_edges[i]+2);
    CHECK(cell.seed_verified && cell.patched_node_class_cells == i+1 &&
          !cell.outside_node_class_cells && !cell.target_class_cells && !cell.moves_scored && !cell.winner_attempts);
    CHECK(cell.reused_message_reads == frozen_before && cell.patched_message_reads == patched_before &&
          left.reused_message_reads == frozen_before+uint64_t(!second) &&
          left.patched_message_reads == patched_before+uint64_t(second) &&
          right.reused_message_reads == frozen_before+(second ? 1 : 2) &&
          right.patched_message_reads == patched_before+uint64_t(second));
    // Three root columns acquire no sibling response. The first residual
    // nonroot row reads frozen def; the next reads patched abc.
    const uint64_t incoming_frozen = second ? 12 : 9+col, incoming_patched = second ? 3+col : 3;
    const auto node = probe(incoming_edges[i]), sibling = probe(incoming_edges[i]+1);
    CHECK(node.seed_verified && node.patched_node_class_cells == 6 && node.outside_node_class_cells == i+4 &&
          !node.target_class_cells && !node.moves_scored && !node.winner_attempts);
    CHECK(node.reused_message_reads == incoming_frozen && node.patched_message_reads == incoming_patched &&
          sibling.reused_message_reads == incoming_frozen+uint64_t(!second) &&
          sibling.patched_message_reads == incoming_patched+uint64_t(second));
  }
}

void literal_result(const truth& expected, const fixture::domain& data, unsigned shape) {
  CHECK(shape < 2);
  if (!shape) {
    CHECK(expected.positive == 10 && expected.paths == 12 && expected.roots == 8 && expected.residuals == 78 &&
          expected.moves == 68 && expected.best.baseline == 18 && expected.best.baseline_ua == 1 &&
          expected.best.score == 15 && expected.best.ua == 1 && expected.best.cut == 1 && expected.best.target == 3);
  } else {
    CHECK(expected.positive == 9 && expected.paths == 20 && expected.roots == 8 && expected.residuals == 69 &&
          expected.moves == 60 && expected.best.baseline == 21 && expected.best.baseline_ua == 4 &&
          expected.best.score == 18 && expected.best.ua == 4 && expected.best.cut == 1 && expected.best.target == 3);
    int bridge{};
    const auto remaining = oracle::residual(expected.tree, 2, bridge);
    CHECK(remaining.nodes[10].live && bridge != 10);
    const auto later = oracle::graft(expected.tree, remaining, 2, 10);
    const auto lower_ua_tie = oracle::full_assignments(later, data);
    CHECK(lower_ua_tie.total == 18 && lower_ua_tie.ua == 1 && expected.best.ua == 4);
    ++tie_checks; // The earlier strict-TOTAL winner retains its larger UA.
  }
}

void domain_cases() {
  const char* shapes[]{"(((a,b),c),((d,e),f))", "(((((a,b),c),d),e),f)"};
  const uint64_t batches[]{1,2,3,64};
  for (unsigned shape = 0; shape < 2; ++shape) {
    stage = shape ? "deeper mixed G/T ancestor rows" : "balanced mixed G/T row and tile tails";
    const auto data = observations(0);
    const truth expected{shapes[shape], data};
    literal_result(expected, data, shape);
    memory_budget owner{16*mib};
    {
      rs_fold source{};
      initialize(source, owner, shapes[shape], data);
      const auto baseline = owner.current();
      CHECK(run(source, expected, data, policy(0, 3)).ok);
      outcome selected{};
      for (const auto batch : batches) for (uint64_t width = 1; width <= 4; ++width) {
        const auto result = run(source, expected, data, policy(batch, width));
        CHECK(result.ok && owner.current() == baseline);
        if (batch == 2 && width == 3) selected = result;
      }
      CHECK(selected.ok && (selected.report.reused_message_reads-(selected.report.frozen_outside_node_class_cells?selected.report.frozen_outside_node_class_cells-selected.report.classes:0)) == (shape ? 340u : 376u) &&
            selected.report.patched_message_reads == (shape ? 128u : 64u));
      if (!shape) {
        bounds(source, expected, data, selected);
        row_prefixes(source, expected, data, selected.report);
      } else {
        auto exact = policy(2, 3);
        exact.work.max_work = selected.report.work;
        CHECK(run(source, expected, data, exact).ok);
        --exact.work.max_work;
        CHECK(!run(source, expected, data, exact).ok);
      }
      CHECK(owner.current() == baseline);
    }
    CHECK(!owner.current());
  }
  for (unsigned shape = 0; shape < 2; ++shape) {
    stage = "fresh reversed column order has the same complete rank";
    const auto data = observations(1);
    const truth expected{shapes[shape], data};
    literal_result(expected, data, shape);
    memory_budget owner{16*mib};
    {
      rs_fold source{};
      initialize(source, owner, shapes[shape], data);
      CHECK(run(source, expected, data, policy(0, 3)).ok && run(source, expected, data, policy(2, 3)).ok);
    }
    CHECK(!owner.current());
  }
}

void zero_controls() {
  stage = "verified zero plateau versus complete zero no-eligible";
  const auto data = observations(0, true);
  const char* shapes[]{"(((a,b),c),((d,e),f))", "(a,b)"};
  for (unsigned which = 0; which < 2; ++which) {
    const truth expected{shapes[which], data};
    CHECK(!expected.best.baseline && !expected.best.baseline_ua && !expected.best.score &&
          !expected.best.ua && expected.best.cut == none);
    memory_budget owner{16*mib};
    {
      rs_fold source{};
      initialize(source, owner, shapes[which], data);
      CHECK(run(source, expected, data, policy(0, 3)).ok);
      const auto result = run(source, expected, data, policy(2, 3));
      CHECK(result.ok && result.report.seed_verified && !result.report.seed_score && !result.report.seed_ua_score &&
            !result.report.score && !result.report.ua_score && !result.report.improved);
      if (!which) CHECK(result.report.plateau && !result.report.no_eligible && result.report.moves_scored == 68);
      else CHECK(result.report.no_eligible && !result.report.plateau && !result.report.tiles &&
                 !result.report.target_class_cells && !result.report.reused_message_reads && !result.report.patched_message_reads);
    }
    CHECK(!owner.current());
  }
}

void owned_checkpoint() {
  stage = "four-class15/UA1 owned winner after source/query retirement and fresh checkpoint reload";
  const auto data = observations(0);
  const char* shape = "(((a,b),c),((d,e),f))";
  const truth expected{shape, data};
  memory_budget owner{16*mib}, output{16*mib}, query{16*mib}, writer{65552}, reload_graph{16*mib}, reload_fold{16*mib};
  char path[] = "/tmp/ogi-spr-weight-XXXXXX";
  const auto fd = mkstemp(path);
  CHECK(fd >= 0 && !close(fd) && !unlink(path));
  {
    buffer<uint8_t> qkeep{query}, okeep{output};
    error err{};
    CHECK(qkeep.resize(11, err) && okeep.resize(37, err));
    for (size_t i = 0; i < 11; ++i) qkeep[i] = uint8_t(101+i);
    for (size_t i = 0; i < 37; ++i) okeep[i] = uint8_t(151+i);
    const auto qb = query.current(), ob = output.current();
    {
      rs_fold winner{};
      {
        rs_fold source{};
        initialize(source, owner, shape, data);
        {
          memory_budget search{16*mib};
          rs_spr_metrics r{};
          CHECK(winner.spr_sweep_from(source, {.memory=&output}, search, policy(2, 3), r, err));
          scientific_result(winner, expected, data, r);
          CHECK(r.score == 15 && r.ua_score == 1 && r.frozen_cache_ready && r.frozen_cache_hits == 8 && !search.current());
        }
      }
      CHECK(owner.current() && output.current() > ob && query.current() == qb);
      rs_score_metrics score{};
      CHECK(winner.score({}, score, err, &query) && score.completed && score.score == 15 && score.ua_score == 1 && query.current() == qb);
      oracle::same_topology(winner, expected.best.tree);
      check_observations(winner, expected, data);
      rs_checkpoint_metrics cp{};
      CHECK(winner.checkpoint_native(path, {&writer,&reload_graph,&reload_fold,&query}, {}, cp, err) &&
            cp.completed && cp.verified && cp.published && cp.compatibility.compatible &&
            cp.source_score.score == 15 && cp.source_score.ua_score == 1 && cp.reload_score.score == 15 && cp.reload_score.ua_score == 1);
      ++checkpoints;
    }
    CHECK(!owner.current() && output.current() == ob && query.current() == qb &&
          !writer.current() && !reload_graph.current() && !reload_fold.current());
    {
      input_source file{};
      graph graph{};
      rs_fold restored{};
      rs_fold_metrics prepared{};
      const load_options load{.memory=&reload_graph};
      CHECK(file.open(path, {}, query, err) && load_native(file.view(), load, graph, err) &&
            finalize_graph(graph, load, err) && validate_semantics(graph, load, err) &&
            restored.initialize(graph, {.memory=&reload_fold}, rs_normalization::input_order_left_comb, {}, prepared, err));
      oracle::same_topology(restored, expected.best.tree);
      check_observations(restored, expected, data);
      rs_score_metrics score{};
      CHECK(restored.score({}, score, err, &query) && score.completed && score.score == 15 && score.ua_score == 1);
    }
    CHECK(!owner.current() && output.current() == ob && query.current() == qb && !query.scratch_current() &&
          !writer.current() && !reload_graph.current() && !reload_fold.current());
    for (size_t i = 0; i < 11; ++i) CHECK(qkeep[i] == uint8_t(101+i));
    for (size_t i = 0; i < 37; ++i) CHECK(okeep[i] == uint8_t(151+i));
  }
  CHECK(!owner.current() && !output.current() && !query.current() && !writer.current() &&
        !reload_graph.current() && !reload_fold.current() && !unlink(path));
}
} // namespace

int main() {
  domain_cases();
  zero_controls();
  owned_checkpoint();
  CHECK(successes == 48 && incomplete == prefix_probes+6 && geometries == 42 && cached_runs == 25 &&
        checkpoints == 1 && tie_checks == 2);
  printf("spr_row_reuse complete_cases=%llu intended_incomplete=%llu geometry=%llu cached=%llu "
         "prefix_probes=%llu owned_checkpoints=%llu strict_TOTAL_UA_ties=%llu "
         "classes=4 weights=3/2/1/1 references=A/C/G/T tile_widths=1/2/3/4 batches=1/2/3/64 "
         "balanced=18/1_to_15/1_cut1_target3 deeper=21/4_to_18/4_cut1_target3 "
         "cache_fit=4399 fallback=4398 patch_gap=7 incoming_gap=6 row_bindings=not_instrumented\n",
         static_cast<unsigned long long>(successes), static_cast<unsigned long long>(incomplete),
         static_cast<unsigned long long>(geometries), static_cast<unsigned long long>(cached_runs),
         static_cast<unsigned long long>(prefix_probes), static_cast<unsigned long long>(checkpoints),
         static_cast<unsigned long long>(tie_checks));
}
