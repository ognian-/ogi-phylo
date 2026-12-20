// Private test adapter for constraints.py. No driver code is linked into larch3.
#include "../../src/topology_family_direct.hpp"
#include "../../src/topology_family_grammar_check.hpp"
#include "../../src/topology_family_grammar_query.hpp"
#include "../../src/topology_family_multiset.hpp"
#include "../../src/topology_family_projection.hpp"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;
using namespace matsen::family;

void check(bool ok, const error& err) {
  if (!ok) {
    fprintf(stderr, "constraint fixture failed: %s\n", err.message);
    exit(1);
  }
}

uint8_t base() {
  char c{};
  if (scanf(" %c", &c) != 1) abort();
  switch (c) {
    case 'A': return 1;
    case 'C': return 2;
    case 'G': return 4;
    case 'T': return 8;
    default: abort();
  }
}

struct fixture {
  memory_budget store{};
  buffer<topology_bound_column> columns{store};
  buffer<topology_bound_deviation> entries{store};
  buffer<uint64_t> required{store}, bans{store};
  buffer<forced_clade> forced{store};
  topology_bound_input input{};
  symbolic_masks needed{}, forbidden{};
  uint64_t upper{}, budget{};

  bool read() {
    size_t n{}, sites{}, positive{}, negative{};
    const int fields = scanf("%zu %zu %zu %zu %" SCNu64 " %" SCNu64,
                             &n, &sites, &positive, &negative, &upper, &budget);
    if (fields == EOF) return false;
    if (fields != 6 || n < 2 || n > 256 || sites > 512 || positive > n || negative > 1024) abort();
    error err{};
    check(columns.resize(sites, err) && entries.reserve(n * sites, err), err);
    for (auto& col : columns) {
      col.reference_mask = base();
      const auto begin = entries.size();
      for (size_t i = 0; i < n; ++i) {
        const auto mask = base();
        if (mask != col.reference_mask) check(entries.push({i, mask}, err), err);
      }
      col.deviations = entries.data() + begin;
      col.size = entries.size() - begin;
    }
    input = {columns.data(), sites, n};
    const size_t width = (n + 63) / 64;
    check(required.resize(positive * width, err) && bans.resize(negative * width, err), err);
    for (auto& word : required)
      if (scanf("%" SCNu64, &word) != 1) abort();
    for (auto& word : bans)
      if (scanf("%" SCNu64, &word) != 1) abort();
    for (size_t i = 0; i < required.size(); i += width)
      check(forced.push({required[i], 0, 0, 0, 0, width == 1 ? 0 : required[i + 1]}, err), err);
    needed = {required.data(), positive};
    forbidden = {bans.data(), negative};
    return true;
  }

  static void failure(const topology_bound_meter& work, const error& err) {
    if (work.stop == topology_bound_stop::work_limit) puts("work");
    else if (err.code == errc::invalid_graph) puts("invalid");
    else if (err.code == errc::resource_limit) puts("limit");
    else if (err.code == errc::unsupported) puts("unsupported");
    else check(false, err);
  }

  void direct(memory_budget& memory) const {
    error err{};
    topology_bound_meter work{budget};
    direct_result result{memory};
    if (!direct_chart(input, upper, forced, memory, work, result, err, forbidden)) {
      check(result.grammar.nodes.empty() && result.grammar.children.empty() && result.grammar.masks.empty(),
            err);
      return failure(work, err);
    }
    const auto& g = result.grammar;
    topology_bound_meter verify{1'000'000'000};
    family_math math{memory, verify, 4096, 0, err};
    buffer<natural> counts{memory, true};
    buffer<char> digits{memory, true};
    check(g.tips == input.leaves && check_grammar(g, memory, verify, err) &&
          grammar_count(g, {}, math, memory, verify, counts, err) &&
          math.decimal(counts[counts.size() - 1], digits), err);
    printf("%" PRIu64 " %.*s %zu %zu", result.score, int(digits.size()), digits.data(),
           result.skipped_subsets, result.bypassed_free);
    // Name ranks and descendant masks were checked above. Serialize only
    // the operations and edge lists for independent language expansion.
    for (size_t i = g.tips; i < g.nodes.size(); ++i) {
      const auto [op, begin, count] = g.nodes[i];
      const char* name = op == grammar_op::join ? "join" : op == grammar_op::refine ? "refine" : "choice";
      printf(" %s", name);
      for (size_t j = 0; j < count; ++j) printf(",%zu", g.children[begin + j]);
    }
    puts("");
  }

  // The lookahead path omits residual arithmetic and packs small factors.
  // Check its complete partition of child units, not only the maximum.
  void bounds(memory_budget& memory, uint64_t optimum) const {
    error err{};
    topology_bound_meter work{500'000'000};
    family_math math{memory, work, 4096, 0, err};
    symbolic_result tree{memory};
    profile_report full{memory}, fast{memory};
    projection_result result{memory};
    check(symbolic(input.leaves, &needed, 1, {}, math, memory, work, tree, err) &&
          profile_hierarchy(input, tree, forbidden, math, memory, work, full, err) &&
          profile_boxes(input, tree, forbidden, math, memory, work, fast, err) &&
          project_partition(input, tree, forbidden, fast, optimum, math, memory, work, result, err), err);
    int cmp{};
    check(full.residual.count && full.constant == fast.constant && full.active.size() == fast.active.size() &&
          full.group.size() == fast.group.size() && full.rows.size() == fast.rows.size() &&
          math.compare(full.max_cells, fast.max_cells, cmp) && !cmp && !result.eliminated &&
          result.bound <= optimum && result.bound >= result.constant + result.singles, err);
    for (size_t j = 0; j < full.group.size(); ++j) check(full.group[j] == fast.group[j], err);
    for (size_t j = 0; j < full.active.size(); ++j) check(full.active[j] == fast.active[j], err);
    for (size_t j = 0; j < full.rows.size(); ++j) {
      const auto& a = full.rows[j];
      const auto& b = fast.rows[j];
      check(a.types == b.types && a.largest == b.largest && a.bans == b.bans &&
            a.variable_units == b.variable_units && a.local_sites == b.local_sites &&
            math.compare(a.cells, b.cells, cmp) && !cmp, err);
    }
  }

  void multiset(memory_budget& memory) const {
    error err{};
    topology_bound_meter work{budget};
    family_math math{memory, work, 4096, 0, err};
    multiset_result result{};
    if (!multiset_chart(input, needed, upper, math, memory, work, result, err, forbidden)) {
      check(!result.count.count && result.score == UINT64_MAX, err);
      return failure(work, err);
    }
    if (!result.count.count) {
      check(result.score == UINT64_MAX, err);
      puts("empty");
      return;
    }
    bounds(memory, result.score);
    buffer<char> digits{memory, true};
    check(math.decimal(result.count, digits), err);
    printf("%" PRIu64 " %.*s %" PRIu64 "\n", result.score, int(digits.size()), digits.data(), result.pruned);
  }
};

}  // namespace

int main() {
  for (;;) {
    fixture f;
    if (!f.read()) return 0;
    memory_budget memory{uint64_t{256} << 20};
    f.direct(memory);
    if (memory.current()) abort();
    f.multiset(memory);
    if (memory.current()) abort();
  }
}
