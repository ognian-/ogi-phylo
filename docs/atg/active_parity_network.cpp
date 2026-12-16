// Advisory batch query against the existing packed projection solver.
// Inputs are the sorted unique words from one terminal projection.
#include "topology_certify_network.hpp"
#include "topology_certify_structure.hpp"
#include <stdio.h>
using namespace matsen;
int main(int argc, char **argv) {
  const bool metric_only = argc == 2 && !__builtin_strcmp(argv[1], "--metric");
  if (argc != 1 && !metric_only)
    return 1;
  unsigned n, width;
  unsigned long limit;
  while (scanf("%u%u%lu", &width, &n, &limit) == 3) {
    if (!n || n > 512 || width > 32 || !width)
      return 1;
    uint64_t rows[512];
    for (unsigned i = 0; i < n; ++i)
      if (scanf("%lu", &rows[i]) != 1)
        return 2;
    memory_budget memory;
    topology_bound_meter work{limit};
    topology_counted_block computed{memory};
    error err{};
    uint64_t result = n - 1, basic = result, metric = result;
    if (count_topology_packed_rows(rows, n, width, memory, work, computed,
                                   err) &&
        computed.names_to_row.resize(n, err)) {
      for (unsigned i = 0; i < n; ++i)
        computed.names_to_row[i] = i;
      result = basic = computed.lower;
      if (topology_structure_detail::metric_floor(computed, width, memory, work,
                                                  metric, err)) {
        if (metric > result)
          result = metric;
        while (!metric_only && result < n + topology_network_arity) {
          topology_network_decision decision{};
          topology_network_limits limits{};
          limits.unseen = topology_network_arity;
          limits.vertices = 30000;
          if (!decide_topology_network_floor(computed, width, result, memory,
                                             work, decision, err, limits) ||
              !decision.complete || !decision.excluded)
            break;
          ++result;
        }
      }
    }
    printf("%lu %lu %lu %lu %d\n", basic, metric, result, work.used,
           int(work.stop));
  }
  return 0;
}
