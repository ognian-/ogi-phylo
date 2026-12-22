#pragma once

// Included inside topology_family_interfaces.cpp after the A19 controls.
// Prefix bits name the groups already charged on the high branch. The
// order-free recurrence drops paid cuts so that a prefix and threshold
// suffice, even when the previous high thresholds differed.
struct threshold_job {
  junction_cover& q;
  branch& b{q.b};
  interface_panel& panel{b.panel};
  family_math& math{panel.threshold_math};
  topology_bound_meter& work{b.work};
  memory_budget& mem{b.mem};
  error& err{b.err};
  threshold_box result{b.box};

  struct link { size_t group{}, site{}, begin{}, count{}; };
  struct group {
    const spectrum_anchor* mark{};
    size_t size{};
  };
  struct profile {
    size_t stride{};
    buffer<natural> values;
    natural at(size_t score, size_t credit) const noexcept {
      return values[score*stride+credit];
    }
  };
  struct choice {
    size_t order{}, thresholds{};
    natural count{};
    bool valid{};
  };
  struct state { choice fixed{}, best{}; };
  group groups[5]{};
  size_t count{}, full{}, base{q.result.target};
  buffer<link> links{mem, true};
  buffer<size_t> weights{mem, true};

  bool smaller(natural x, natural y, natural& out) noexcept {
    int cmp{};
    if (!math.compare(x, y, cmp)) return false;
    out = cmp < 0 ? x : y;
    return true;
  }
  bool prepare() noexcept {
    // A19 leaves event weights in their all-high state. Restore the
    // removed credits once, retaining a direct map for later subsets.
    if (!work.take(panel.anchors.size() + q.events.size()) || !weights.resize(q.events.size(), err))
      return false;
    for (size_t j = 0; j < q.events.size(); ++j) weights[j] = q.events[j].weight;
    for (const auto& m : panel.anchors) {
      if (m.box != b.box || m.arm != 3) continue;
      if (!m.stage || m.stage > 5 || m.limit != 3 || !m.site || m.site > b.sites ||
          !m.first || !m.second || (m.first & m.second))
        return b.invalid("invalid threshold group");
      if (m.stage > count) count = m.stage;
      auto& g = groups[m.stage-1];
      if (!g.mark) g.mark = &m;
      const auto& a = *g.mark;
      if (a.owner != m.owner || !((a.first == m.first && a.second == m.second) ||
                                  (a.first == m.second && a.second == m.first)))
        return b.invalid("inconsistent threshold color group");
      ++g.size;
      if (!work.take(q.probes.size() + links.size())) return false;
      for (const auto& prev : links)
        if (prev.site == m.site-1) return b.invalid("repeated threshold site");
      bool found{};
      for (const auto& p : q.probes) {
        if (p.mark.site != m.site) continue;
        if (found) return b.invalid("duplicate marked probe");
        found = true;
        if (!b.push(links, link{m.stage-1, m.site-1, p.begin, p.count})) return false;
        for (size_t k = 0; k < p.count; ++k) {
          const auto id = q.credits[p.begin+k];
          const auto& event = q.events[id];
          cut_owner owner{q, event.owner};
          if (!work.take(owner.n+1)) return false;
          const auto x = owner.local(event.cut);
          // Displaying this candidate credit forces the induced binary
          // score to one. Thus in bins two and three it cannot contribute,
          // and a single transform suffices for all three low scores.
          if (q.nodes[event.owner].cut != a.owner || !x ||
              !((!(a.first & ~x) && !(a.second & x)) || (!(a.second & ~x) && !(a.first & x))))
            return b.invalid("credit does not separate marked anchors");
          ++weights[id];
        }
      }
      if (!found) return b.invalid("missing marked probe");
    }
    full = (size_t{1} << count)-1;
    for (size_t j = 0; j < count; ++j)
      if (!groups[j].mark) return b.invalid("missing threshold stage");
    return (count && base + 2*links.size() <= 128) || b.invalid("unsupported threshold dimensions");
  }

  bool install(size_t mask) noexcept {
    if (!work.take(links.size()+weights.size()+q.credits.size())) return false;
    for (size_t j = 0; j < q.events.size(); ++j) q.events[j].weight = weights[j];
    for (const auto& v : links)
      if ((mask >> v.group) & 1)
        for (size_t j = 0; j < v.count; ++j) {
          auto& w = q.events[q.credits[v.begin+j]].weight;
          if (!w) return b.invalid("missing threshold credit");
          --w;
        }
    return true;
  }

  // The aggregate credit polynomial on unmarked junctions multiplies
  // each score bin at the marked junction. Save cumulative counts in
  // panel storage before releasing the signed transform's scratch space.
  template <class Solve>
  bool price_with(const spectrum_anchor* mark, size_t cap, profile& out, Solve solve) noexcept {
    const auto start = q.math.checkpoint();
    const auto width = cap+1;
    if (!work.take(q.nodes.size()+16*width) || !out.values.resize(4*width, err)) return false;
    out.stride = width;
    buffer<natural> plain{mem, true}, marked{mem, true};
    if (!plain.resize(width, err) || !marked.resize(4*width, err)) return false;
    plain[0] = q.factor;
    size_t owner = SIZE_MAX;
    for (size_t j = 0; j < q.nodes.size(); ++j) {
      signed_chart chart{{q,j}};
      if (mark && mark->owner == q.nodes[j].cut) {
        owner = j;
        if (!solve(chart,mark,marked.data())) return false;
      } else if (!solve(chart,nullptr,plain.data())) return false;
      result.joins += chart.joins;
    }
    if (mark && owner == SIZE_MAX) return b.invalid("missing threshold owner");
    if (mark) {
      cut_owner chart{q, owner};
      for (size_t s = 0; s <= 3; ++s)
        if (!chart.merge(marked.data()+s*width, plain.data(), cap)) return false;
    } else {
      for (size_t t = 0; t < width; ++t) marked[t] = plain[t];
    }
    for (size_t s = 0; s <= 3; ++s) {
      natural sum{};
      for (size_t t = width; t-- > 0;)
        if (!q.math.add(sum, marked[s*width+t], sum) ||
            !math.import_count(q.math, sum, out.values[s*width+t])) return false;
    }
    if (mark && out.at(0,0).count) return b.invalid("zero-cost two-color mark");
    return q.math.rewind(start);
  }

  bool price(const spectrum_anchor* mark, size_t cap, const buffer<cut_mask>& need, profile& out) noexcept {
    return price_with(mark,cap,out,[&](signed_chart& chart, const spectrum_anchor* test,
                                       natural* output) noexcept {
      return chart.count(test, cap, need, output, test != nullptr);
    });
  }

  bool pressure(paid_projection& paid, compatible_stage& row) noexcept {
    buffer<compatible_test> tests{mem, true};
    for (size_t j = 0; j < q.nodes.size(); ++j) {
      credit_chart graph{{q, j}};
      size_t root{};
      if (!graph.prepare(row.target) || !graph.solve((cut_mask{1} << graph.length)-1, root) ||
          !graph.sensitivity(root, row, tests)) return false;
    }
    if (!paid.test(row) || !work.take(tests.size())) return false;
    for (const auto& test : tests)
      if (row.maximum >= row.target && row.maximum - test.omitted < row.target) {
        ++row.forced;
        if (!b.push(paid.projected, test.cut)) return false;
      }
    if (!work.take(paid.projected.size()*paid.projected.size())) return false;
    for (auto x : paid.projected)
      for (auto y : paid.projected) row.impossible |= crosses_cut(x,y);
    return true;
  }
  bool low(const compatible_box& prior) noexcept {
    paid_projection paid{q};
    if (!paid.prepare()) return false;
    natural sum{};
    if (!math.import_count(b.math, prior.projected, sum)) return false;
    size_t target = base;
    for (size_t i = 0; i < count; ++i) {
      const auto& g = groups[i];
      const auto prefix = (size_t{1}<<i)-1;
      natural previous[4]{}, check{};
      profile scores{0, buffer<natural>{mem, true}};
      buffer<cut_mask> last{mem, true};
      for (size_t score = 1; score <= 4; ++score) {
        if (!work.take(links.size())) return false;
        for (const auto& v : links)
          if (v.group == i && paid.floors[v.site]+paid.extra[v.site] < score)
            paid.extra[v.site] = score-paid.floors[v.site];
        if (score == 4) break;
        const auto threshold = target + (score == 3 ? g.size : 0);
        compatible_stage row{b.box, i+1, g.mark->site, threshold};
        if (!install(score == 1 ? prefix : 2*prefix+1) || !pressure(paid, row)) return false;
        natural upper{};
        if (!row.impossible) {
          const auto& need = paid.projected;
          bool same = scores.stride && last.size() == need.size();
          if (!work.take(need.size())) return false;
          for (size_t k = 0; same && k < need.size(); ++k) same = need[k] == last[k];
          if (!same) {
            if (!price(g.mark, target+g.size, need, scores) || !last.resize(need.size(), err)) return false;
            for (size_t k = 0; k < need.size(); ++k) last[k] = need[k];
          }
          if (score == 1) {
            for (size_t j = 1; j <= 3; ++j) {
              previous[j] = scores.at(j,target);
              if (!math.add(check, previous[j], check)) return false;
            }
          }
          upper = scores.at(score,threshold);
        }
        int cmp{};
        if (!math.compare(upper, previous[score], cmp)) return false;
        if (cmp > 0) return b.invalid("invalid threshold subset");
        if (!math.sub(sum, previous[score], sum) || !math.add(sum, upper, sum) ||
            !b.push(panel.lows, threshold_low{row,score,previous[score],upper})) return false;
      }
      if (!work.take(panel.stages.size())) return false;
      bool found{};
      for (const auto& prior_stage : panel.stages)
        if (prior_stage.box == b.box && prior_stage.stage == i+1) {
          natural want{};
          int cmp{};
          if (!math.import_count(b.math, prior_stage.upper, want) ||
              !math.compare(want, check, cmp)) return false;
          if (cmp) return b.invalid("threshold bins disagree with marked cover");
          found = true;
        }
      if (!found) return b.invalid("missing threshold control");
      target += 2*g.size;
    }
    return smaller(sum,result.prior,result.low);
  }

  bool offer(choice& dst, size_t power, size_t group_id, size_t h,
             natural accepted, const choice& tail) noexcept {
    if (!tail.valid) return b.invalid("incomplete threshold continuation");
    choice candidate{power*group_id+tail.order, power*h+tail.thresholds, {}, true};
    if (!math.add(accepted, tail.count, candidate.count)) return false;
    int cmp{};
    if (dst.valid && !math.compare(candidate.count, dst.count, cmp)) return false;
    if (!dst.valid || cmp < 0 || (!cmp && (candidate.order < dst.order ||
         (candidate.order == dst.order && candidate.thresholds < dst.thresholds))))
      dst = candidate;
    return true;
  }
  bool optimize() noexcept {
    const auto width = 2*links.size()+1;
    buffer<state> dp{mem, true};
    buffer<cut_mask> empty{mem, true};
    if (!work.take(width*(full+1)) || !dp.resize(width*(full+1), err)) return false;
    for (size_t mask = full+1; mask-- > 0;) {
      const auto used = size_t(__builtin_popcountll(mask));
      const bool prefix = mask == (size_t{1}<<used)-1;
      size_t max_target = base, power = 1;
      if (!work.take(3*count+1) || !install(mask)) return false;
      for (size_t i = 0; i < count; ++i)
        if ((mask >> i)&1) max_target += 2*groups[i].size;
      for (size_t i = used+1; i < count; ++i) power *= 10;
      auto* dst = dp.data()+mask*width;
      if (mask == full) {
        profile scores{0, buffer<natural>{mem, true}};
        if (!price(nullptr, max_target, empty, scores) || !work.take(width)) return false;
        for (size_t t = base; t <= max_target; ++t) {
          const auto tail = scores.at(0,t);
          dst[t-base].best = dst[t-base].fixed = choice{0,0,tail,true};
          if (!b.push(panel.paths, threshold_path{b.box,mask,0,t,{tail}})) return false;
        }
        continue;
      }
      for (size_t i = 0; i < count; ++i) {
        const auto bit = size_t{1} << i;
        if (mask & bit) continue;
        const auto& g = groups[i];
        profile scores{0, buffer<natural>{mem, true}};
        if (!price(g.mark, max_target+g.size, empty, scores) ||
            !work.take(4*(max_target-base+1))) return false;
        for (size_t t = base; t <= max_target; ++t) {
          threshold_path path{b.box, mask, i+1, t};
          natural accepted{};
          auto& current = dst[t-base];
          for (size_t j = 1; j <= 3; ++j) {
            path.count[j] = scores.at(j, t + (j == 3 ? g.size : 0));
            const auto future = t-base+(j-1)*g.size;
            const auto& tail = dp[(mask | bit)*width+future];
            if (!math.add(accepted,path.count[j],accepted) ||
                !offer(current.best, power, i+1, j+1, accepted, tail.best)) return false;
            if (prefix && i == used &&
                !offer(current.fixed, power, i+1, j+1, accepted, tail.fixed)) return false;
          }
          if (!b.push(panel.paths, path)) return false;
        }
      }
    }
    const auto& fixed = dp[0].fixed;
    const auto& best = dp[0].best;
    if (!fixed.valid || !best.valid) return b.invalid("missing threshold policy");
    return b.push(panel.schedules, threshold_schedule{b.box,0,fixed.order,fixed.thresholds,fixed.count}) &&
           b.push(panel.schedules, threshold_schedule{b.box,1,best.order,best.thresholds,best.count}) &&
           smaller(result.low,fixed.count,result.fixed) && smaller(result.fixed,best.count,result.upper);
  }
  bool run(const compatible_box& prior) noexcept {
    const auto begin = work.used;
    if (!work.take() || !math.import_count(b.math, prior.upper, result.prior)) return false;
    result.low = result.prior;
    const bool priced = b.box == 3 || b.box == 4 || b.box == 107;
    const bool schedule = b.box == 3 || b.box == 5;
    if ((priced || schedule) && !prepare()) return false;
    if (priced && !low(prior)) return false;
    result.fixed = result.upper = result.low;
    if (schedule && !panel.job.opts.single_credit && !optimize()) return false;
    result.work = work.used - begin;
    return b.push(panel.threshold_bounds, result);
  }
};
