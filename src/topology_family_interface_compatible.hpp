#pragma once

// Included inside topology_family_interfaces.cpp with the A17/A18 charts.
#include "topology_family_interface_credit.hpp"
#include "topology_family_interface_paid.hpp"
#include "topology_family_interface_signed.hpp"

struct compatible_job {
  junction_cover& q;
  branch& b{q.b};
  family_math& math{q.math};
  interface_panel& panel{b.panel};
  paid_projection projection{q};
  compatible_box result{b.box};

  bool stage(size_t index, size_t target, const spectrum_anchor* mark) noexcept {
    const auto checkpoint = math.checkpoint();
    compatible_stage row{b.box, index, mark ? mark->site : 0, target};
    const auto begin = panel.removals.size();
    buffer<natural> global{b.mem, true};
    if (!b.work.take(2*(target+1)) || !global.resize(target+1, b.err)) return false;
    global[0] = q.factor;
    for (size_t j = 0; j < q.nodes.size(); ++j) {
      credit_chart graph{{q, j}};
      const auto* local = mark && mark->owner == q.nodes[j].cut ? mark : nullptr;
      if (!graph.count(local, row, global.data())) return false;
    }
    if (!b.math.import_count(math, global[target], row.cover) ||
        !b.math.add(row.cover, result.compatible, result.compatible) ||
        !projection.test(row) || !b.work.take(panel.removals.size() - begin)) return false;
    for (size_t i = begin; i < panel.removals.size(); ++i) {
      auto& item = panel.removals[i];
      item.omitted = row.maximum - item.omitted;
      item.included = row.maximum - item.included;
      if (row.maximum >= target && item.omitted < target) {
        ++row.forced;
        if (!b.push(projection.projected, item.cut)) return false;
      }
    }
    const auto& need = projection.projected;
    if (!b.work.take(need.size()*need.size())) return false;
    for (auto x : need)
      for (auto y : need) row.impossible |= crosses_cut(x, y);
    if (!math.rewind(checkpoint)) return false;
    if (!row.impossible) {
      row.upper = row.cover;
      // The A18 dominant domains and the first small compulsory-clade
      // control use the full signed transform. The remaining domains
      // retain the compatible histogram bound.
      if (b.box == 3 || b.box == 107 || b.box == 4) {
        row.exact = true;
        for (auto& x : global) x = {};
        global[0] = q.factor;
        for (size_t j = 0; j < q.nodes.size(); ++j) {
          signed_chart chart{{q,j}};
          const auto* local = mark && mark->owner == q.nodes[j].cut ? mark : nullptr;
          if (!chart.count(local, target, need, global.data())) return false;
          row.joins += chart.joins;
        }
        int cmp{};
        if (!b.math.import_count(math, global[target], row.upper) ||
            !b.math.compare(row.upper, row.cover, cmp)) return false;
        if (cmp > 0) return b.invalid("marked count exceeds compatible cover");
      }
    }
    return b.math.add(row.upper, result.projected, result.projected) &&
           b.push(panel.stages, row) && math.rewind(checkpoint);
  }

  bool run() noexcept {
    const auto begin = b.work.used;
    if (!projection.prepare() || !b.work.take(panel.bounds.size())) return false;
    size_t count{};
    for (auto& r : panel.bounds)
      if (r.box == b.box && r.arm == 3) {
        result.prior = r.upper;
        count = r.paid;
      }
    size_t target = q.result.target;
    for (size_t stage_id = 1; ; ++stage_id) {
      const spectrum_anchor* group{};
      if (!b.work.take(panel.anchors.size())) return false;
      for (const auto& m : panel.anchors)
        if (m.box == b.box && m.arm == 3 && m.stage == stage_id) { group = &m; break; }
      if (!stage(stage_id, target, group)) return false;
      if (!group) break;
      if (!b.work.take(panel.anchors.size())) return false;
      for (const auto& m : panel.anchors) {
        if (m.box != b.box || m.arm != 3 || m.stage != stage_id) continue;
        if (!count || m.limit != 3 || !m.site || m.site > b.sites) return b.invalid("invalid marked site");
        --count;
        const auto j = m.site - 1;
        if (projection.extra[j] + projection.floors[j] < 4)
          projection.extra[j] = 4 - projection.floors[j];
        target += 2;
        if (!b.work.take(q.probes.size() + q.credits.size())) return false;
        for (const auto& p : q.probes)
          if (p.mark.site == m.site)
            for (size_t k = 0; k < p.count; ++k) {
              auto& weight = q.events[q.credits[p.begin + k]].weight;
              if (!weight) return b.invalid("missing marked split");
              --weight;
            }
      }
    }
    if (count) return b.invalid("incomplete marked schedule");
    int cmp{};
    if (!b.math.compare(result.projected, result.prior, cmp)) return false;
    result.upper = cmp < 0 ? result.projected : result.prior;
    result.work = b.work.used - begin;
    return b.push(panel.compatibility, result);
  }
};
