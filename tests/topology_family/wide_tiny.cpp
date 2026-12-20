// Test adapter for wide_tiny.py. Use a distinct-state bound and unpaid
// pair inequalities so every candidate starts without commitments.
#include "../../src/topology_certify_conflict.hpp"
#include "../../src/topology_family_dual.hpp"
#include "../../src/topology_family_target.hpp"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

using namespace matsen;
using namespace matsen::family;

static uint8_t base() {
  unsigned x{};
  if (scanf("%u", &x) != 1 || !x || x > 8 || (x & (x - 1))) abort();
  return uint8_t(x);
}

int main() {
  size_t n{}, r{}, f{}, m{};
  uint64_t optimum{};
  while (scanf("%zu%zu%zu%zu%" SCNu64, &n, &r, &f, &m, &optimum) == 5) {
    if (n < 2 || n > 7 || r > n || f > 128 || m > 64) abort();
    memory_budget memory{64ULL << 20};
    topology_bound_meter work{500'000'000};
    error err{};
    hierarchy_plan plan{memory};
    dual_report dual{memory};
    slack_rows rows{memory, 0};
    buffer<uint64_t> prices{memory}, req{memory}, ban{memory};
    buffer<topology_bound_column> cols{memory};
    buffer<topology_bound_deviation> entries{memory};
    if (!cols.resize(m, err) || !entries.reserve(n * m, err) || !req.resize(r, err) ||
        !ban.resize(f, err) || !plan.floors.resize(m, err) || !plan.regions.resize(1, err) ||
        !prices.resize(m, err)) return 1;
    for (auto& mask : req) if (scanf("%" SCNu64, &mask) != 1) abort();
    for (auto& mask : ban) if (scanf("%" SCNu64, &mask) != 1) abort();
    for (auto& col : cols) {
      const auto ref = base();
      const auto start = entries.size();
      for (size_t t = 0; t < n; ++t) {
        const auto x = base();
        if (x != ref && !entries.push({t, x}, err)) return 1;
      }
      col = {entries.data() + start, entries.size() - start, ref};
    }

    topology_bound_input input{cols.data(), m, n};
    topology_certify_detail::conflict_basis b{memory};
    if (!topology_certify_detail::build_conflicts(input, nullptr, b, memory, work, err)) return 1;
    joint_state state{memory};
    for (const auto& group : b.groups) {
      unsigned repeated{};
      for (unsigned x = 0; x < group.count; ++x) repeated += __builtin_popcountll(group.states[x]) > 1;
      if (repeated > 1 && !state.unresolved.push(group.site, err)) return 1;
    }
    dual.denominator = 1;
    dual.numerator = b.distinct_floor;
    for (auto& x : prices) x = 1;
    rows.ready = true;
    rows.sites = m;
    for (size_t i = 0; i < m; ++i) {
      const auto a = b.site_group[i];
      if (a >= b.groups.size()) continue;
      for (size_t j = 0; j < i; ++j) {
        const auto c = b.site_group[j];
        if (c >= b.groups.size() || !(b.conflicts[a * b.graph_words + c / 64] >> (c % 64) & 1)) continue;
        if (!rows.rows.push({rows.terms.size(), 2, 1, 0}, err) ||
            !rows.terms.push({i, 1}, err) || !rows.terms.push({j, 1}, err)) return 1;
      }
    }

    const plan_prices price{dual, rows, prices, true, true};
    wide_stats individual[4]{};
    const auto probe = [&](unsigned mode, topology_bound_meter& budget) {
      wide_stats stats{};
      bool rejected{};
      if (!price_wide(input, optimum, plan, price, state, {req.data(), r}, {ban.data(), f},
                      memory, budget, ogi::io::stdio_sink(stdout), rejected, err, &stats,
                      mode & 1, mode & 2)) return false;
      if (rejected) abort();
      individual[mode] = stats;
      printf("%" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
             stats.edges, stats.triangles, stats.numerator, stats.denominator);
      return true;
    };
    for (unsigned mode = 0; mode < 4; ++mode)
      if (!probe(mode, work)) return 1;
    best_stats combined{};
    bool reject{};
    if (!price_best(input, optimum, plan, price, state, {req.data(), r}, {ban.data(), f},
                    memory, work, ogi::io::stdio_sink(stdout), reject, err, combined) || reject) return 1;
    for (unsigned mode = 0; mode < 4; ++mode)
      if (individual[mode].numerator != combined.numerator[mode] ||
          individual[mode].denominator != combined.denominator[mode]) return 1;
    printf("%u\n", combined.winner);
    topology_bound_meter short_budget{10};
    if (price_best(input, optimum, plan, price, state, {req.data(), r}, {ban.data(), f},
                   memory, short_budget, ogi::io::stdio_sink(stdout), reject, err, combined) ||
        short_budget.stop != topology_bound_stop::work_limit) return 1;
    topology_bound_meter tiny{10};
    if (probe(3, tiny) || tiny.stop != topology_bound_stop::work_limit) return 1;
  }
}
