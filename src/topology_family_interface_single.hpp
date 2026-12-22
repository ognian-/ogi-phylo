#pragma once

// Included inside topology_family_interfaces.cpp after the A20 table.
// Each chosen outgroup makes alternative grants of the same site
// intersect. Disjoint selected children then have disjoint site sets.
struct single_credit_job {
  threshold_job& t;
  junction_cover& q{t.q};
  branch& b{q.b};
  interface_panel& panel{b.panel};
  family_math& math{t.math};
  topology_bound_meter& work{b.work};
  memory_budget& mem{b.mem};
  error& err{b.err};
  single_box result{b.box};

  struct claim {
    cut_mask cut{};
    uint32_t sites{};
  };
  struct orientation {
    size_t pivot{}, repeated{};
    uint32_t remove[5]{};
    bool usable{};
  };
  buffer<claim> claims{mem, true};
  buffer<orientation> frames{mem, true};
  size_t arm{}, prefix{}, peak{};

  static cut_mask swap(cut_mask m, size_t n, size_t pivot) noexcept {
    const auto a = cut_mask{1}<<n, c = cut_mask{1}<<pivot;
    return bool(m&a) == bool(m&c) ? m : m ^ a ^ c;
  }
  static cut_mask local(cut_mask x, size_t n, size_t pivot) noexcept {
    const auto m = swap(x,n,pivot);
    return (m>>n) ? m ^ ((cut_mask{1}<<(n+1))-1) : m;
  }
  bool prepare() noexcept {
    const auto size = q.events.size();
    if (!work.take(2*size + q.nodes.size() + q.probes.size() + q.credits.size() + t.links.size()*q.probes.size()) ||
        !claims.resize(size,err) || !frames.resize(q.nodes.size(),err)) return false;
    buffer<size_t> seen{mem,true};
    if (!seen.resize(size,err)) return false;
    for (const auto& p : q.probes) {
      if (!p.count) continue;
      const auto owner = q.events[q.credits[p.begin]].owner;
      auto& frame = frames[owner];
      uint32_t tag{};
      if (p.count > 1) {
        // Above 24 repeated sites keep charging the extra sites by
        // incidence, a conservative upper bound on the saving.
        if (frame.repeated < 24) tag = uint32_t{1} << frame.repeated;
        ++frame.repeated;
        for (const auto& v : t.links)
          if (v.site+1 == p.mark.site) frame.remove[v.group] |= tag;
      }
      for (size_t j = 0; j < p.count; ++j) {
        const auto id = q.credits[p.begin+j];
        if (q.events[id].owner != owner || (claims[id].sites & tag))
          return b.invalid("inconsistent site grant incidence");
        ++seen[id];
        claims[id].sites |= tag;
      }
    }
    for (size_t j = 0; j < size; ++j) {
      const auto& e = q.events[j];
      cut_owner chart{q,e.owner};
      if (!work.take(chart.n)) return false;
      if (seen[j] != t.weights[j]) return b.invalid("incomplete site grants");
      claims[j].cut = chart.local(e.cut);
    }
    for (size_t j = 0; j < q.nodes.size(); ++j) {
      const size_t n = q.nodes[j].arity;
      auto& frame = frames[j];
      frame.pivot = n;
      single_junction info{b.box,j,n+1,n,0,0,frame.repeated};
      size_t best = SIZE_MAX;
      if (!work.take((n+1)*(size+1)*(size+1))) return false;
      for (size_t p = 0; p <= n; ++p) {
        bool ok = true;
        size_t cost{};
        for (size_t x = 0; x < size && ok; ++x) {
          if (q.events[x].owner != j) continue;
          const auto m = local(claims[x].cut,n,p);
          cost += size_of(m);
          for (size_t y = 0; y < x; ++y)
            if (q.events[y].owner == j && (claims[x].sites & claims[y].sites) &&
                !(m & local(claims[y].cut,n,p))) ok = false;
        }
        if (!ok) continue;
        ++info.feasible;
        if (cost < best) {
          best = cost;
          frame.pivot = p;
          frame.usable = true;
        }
      }
      // Without a common outgroup the original scalar credit is safe.
      info.pivot = frame.pivot;
      for (size_t x = 0; x < size; ++x)
        if (q.events[x].owner == j) {
          ++info.events;
          if (frame.usable) info.shared += size_of(claims[x].sites);
          info.mass += size_of(local(claims[x].cut,n,frame.pivot));
        }
      if (!b.push(panel.pivots,info)) return false;
    }
    return true;
  }
  bool solve(signed_chart& chart, const spectrum_anchor* mark, size_t cap,
             natural* output) noexcept {
    const auto n = chart.n;
    const auto& frame = frames[chart.id];
    const auto pivot = frame.pivot;
    chart.stride = n+1;
    chart.target = cap;
    if (mark) {
      chart.first = swap(mark->first,n,pivot);
      chart.second = swap(mark->second,n,pivot);
    }
    uint32_t inactive{};
    if (!work.take((n+1)*(n+1) + t.count*2 + q.events.size()) ||
        !chart.colors.resize((n+1)*(n+1),err)) return false;
    for (size_t i = 0; i < t.count; ++i)
      if ((prefix>>i)&1) inactive |= frame.remove[i];
    for (size_t i = 0; i < q.events.size(); ++i) {
      const auto& event = q.events[i];
      if (event.owner != chart.id || !event.weight) continue;
      const uint32_t grants = (arm & 1) && frame.usable ? claims[i].sites & ~inactive : 0;
      const auto repeat = size_of(grants);
      if (repeat > event.weight) return b.invalid("inactive single credit");
      if (!chart.insert(local(claims[i].cut,n,pivot),event.weight-repeat,grants)) return false;
    }
    if (arm & 2) {
      // A score-one realization completes the two colored sides with
      // some subset of the indifferent slots. Every previous mark is
      // high, so no such split can be present in a surviving tree.
      for (size_t i = 0; i < t.count; ++i) {
        const auto& a = *t.groups[i].mark;
        if (!((prefix>>i)&1) || a.owner != q.nodes[chart.id].cut) continue;
        const auto free = ((cut_mask{1}<<(n+1))-1) ^ (a.first | a.second);
        if (size_of(free) > 8 || chart.length + (size_t{1}<<size_of(free)) > 127) continue;
        if (!work.take(size_t{1}<<size_of(free))) return false;
        for (auto v = free;; v = (v-1)&free) {
          auto cut = local(v|a.first,n,pivot);
          if (size_of(cut) < 2 || size_of(cut) >= n) return b.invalid("trivial excluded projection");
          if (!chart.insert(cut,0,0,true)) return false;
          if (!v) break;
        }
      }
    }
    if (!work.take(chart.length*(chart.length+1))) return false;
    for (size_t i = 0; i < chart.length; ++i) {
      auto& x = chart.edges[i];
      for (size_t j = 0; j < chart.length; ++j) {
        const auto& y = chart.edges[j];
        const auto hit = x.cut & y.cut;
        if (hit) chart.neighbors[i] |= cut_mask{1}<<j;
        if (i != j && hit == x.cut) x.above |= y.sites;
        if (!hit && (x.sites & y.sites)) return b.invalid("disjoint credit grants");
      }
      const auto width = size_of(x.sites | x.above);
      if (width > peak) peak = width;
    }
    return chart.resolve(output, mark != nullptr);
  }
  bool save(const threshold_path& path, bool fixed) noexcept {
    if (!fixed && !b.push(panel.single_paths,single_path{path,arm})) return false;
    if (arm) return true;
    if (!work.take(panel.paths.size())) return false;
    for (const auto& p : panel.paths) {
      if (p.box != b.box || p.stage != path.stage || p.prefix != path.prefix ||
          p.target != path.target) continue;
      for (size_t k = 0; k < 4; ++k) {
        int cmp{};
        if (!math.compare(p.count[k],path.count[k],cmp)) return false;
        if (cmp) return b.invalid("different common-prefix counts");
      }
      return true;
    }
    return b.push(panel.paths,path);
  }
  bool policy(size_t order, size_t mode, bool fixed, natural& bound) noexcept {
    arm = mode;
    peak = 0;
    prefix = t.full;
    const auto begin = work.used, start = t.result.joins;
    const size_t width = 2*t.links.size()+1;
    buffer<threshold_job::choice> states{mem,true};
    if (!work.take(width) || !states.resize(width,err)) return false;
    size_t max_target = t.base+width-1;
    auto stages = order;
    auto calculate = [&](size_t cap, const spectrum_anchor* mark, threshold_job::profile& profile) noexcept {
      return t.install(prefix) && t.price_with(mark,cap,profile,
        [&](signed_chart& chart, const spectrum_anchor* test, natural* output) noexcept {
          return solve(chart,test,cap,output);
        });
    };
    threshold_job::profile profile{0, buffer<natural>{mem,true}};
    if (!calculate(max_target,nullptr,profile)) return false;
    for (size_t k = 0; k < width; ++k) {
      const auto tail = profile.at(0,t.base+k);
      states[k] = threshold_job::choice{0,0,tail,true};
      if (!save(threshold_path{b.box,prefix,0,t.base+k,{tail}},fixed)) return false;
    }
    size_t power = 1;
    while (stages) {
      const auto j = stages%10;
      stages /= 10;
      if (!j || j > t.count || !((prefix>>(j-1))&1)) return b.invalid("invalid frozen order");
      prefix ^= size_t{1}<<(j-1);
      const auto& g = t.groups[j-1];
      max_target -= 2*g.size;
      if (!calculate(max_target+g.size,g.mark,profile) || !work.take(4*width)) return false;
      // All child targets are at least the parent target. Replace cells
      // in increasing order, keeping this target's old value until h=2.
      for (size_t k = 0; k <= max_target-t.base; ++k) {
        threshold_path path{b.box,prefix,j,t.base+k};
        threshold_job::choice best{};
        natural accepted{};
        for (size_t s = 1; s <= 3; ++s) {
          path.count[s] = profile.at(s,path.target+(s==3 ? g.size : 0));
          if (!math.add(accepted,path.count[s],accepted) ||
              !t.offer(best,power,j,s+1,accepted,states[k+(s-1)*g.size])) return false;
        }
        if (!save(path,fixed)) return false;
        states[k] = best;
      }
      power *= 10;
    }
    if (prefix || !states[0].valid || states[0].order != order)
      return b.invalid("incomplete frozen policy");
    bound = states[0].count;
    const auto work_used = work.used - begin, joins = t.result.joins - start;
    threshold_schedule policy{b.box,!fixed,order,states[0].thresholds,bound};
    if (!arm && !b.push(panel.schedules,policy)) return false;
    return fixed || b.push(panel.policies,single_policy{policy,arm,peak,work_used,joins});
  }
  bool run() noexcept {
    auto& old = panel.threshold_bounds[panel.threshold_bounds.size()-1];
    const auto begin = work.used;
    if (!work.take()) return false;
    if (b.box == 3 || b.box == 5) {
      // Only orders are frozen. Recompute all transfers and optimize
      // the high thresholds separately in each of the four experiments.
      const size_t order = b.box == 3 ? 12354 : 12435;
      natural fixed{};
      if (!prepare() || !policy(12345,0,true,fixed) || !policy(order,0,false,result.arms[0]) ||
          !t.smaller(old.low,fixed,old.fixed) || !t.smaller(old.fixed,result.arms[0],old.upper))
        return false;
      old.joins = t.result.joins;
      old.work += work.used-begin;
      const auto arm_start = work.used;
      for (size_t m = 1; m <= 3; ++m)
        if (!policy(order,m,false,result.arms[m])) return false;
      result.work = work.used-arm_start;
      result.joins = t.result.joins-old.joins;
      result.prior = result.upper = old.upper;
      for (auto& v : result.arms)
        if (!t.smaller(v,result.prior,v) || !t.smaller(result.upper,v,result.upper)) return false;
    } else {
      result.prior = result.upper = old.upper;
      for (auto& v : result.arms) v = old.upper;
      result.work = work.used-begin;
    }
    return b.push(panel.singles,result);
  }
};
